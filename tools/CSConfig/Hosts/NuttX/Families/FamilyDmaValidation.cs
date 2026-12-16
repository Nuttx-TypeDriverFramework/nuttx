using System.Numerics;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public static class FamilyDmaValidation
{
    private static readonly AsyncLocal<(bool Active, IChip? PlatformChip, IReadOnlyList<MemoryWindow>? PlatformWindows)> PlatformValidationScope = new();

    internal readonly struct Scope(bool prevActive, IChip? prevChip, IReadOnlyList<MemoryWindow>? prevWindows) : IDisposable
    {
        public void Dispose() => PlatformValidationScope.Value = (prevActive, prevChip, prevWindows);
    }

    internal static Scope UsePlatformValidationScope(
        IChip? platformChip,
        IReadOnlyList<MemoryWindow> platformWindows)
    {
        var prev = PlatformValidationScope.Value;
        PlatformValidationScope.Value = (true, platformChip, platformWindows);
        return new Scope(prev.Active, prev.PlatformChip, prev.PlatformWindows);
    }

    internal static bool IsInsidePlatformValidation => PlatformValidationScope.Value.Active;

    internal static uint ResolveDcacheLineBytes(IChip? chip, IReadOnlyList<MemoryWindow>? nodeWindows = null)
    {
        var (_, platChip, platWins) = PlatformValidationScope.Value;
        uint maxLine = 0u;

        static void Scan(IReadOnlyList<MemoryWindow>? wins, ref uint currentMax)
        {
            if (wins is null)
                return;
            for (int i = 0; i < wins.Count; i++)
            {
                uint line = wins[i].CacheLineBytes;
                if (line > currentMax)
                    currentMax = line;
            }
        }

        Scan(chip?.MemoryWindows, ref maxLine);
        Scan(nodeWindows, ref maxLine);
        Scan(platChip?.MemoryWindows, ref maxLine);
        Scan(platWins, ref maxLine);
        return Math.Max(ChipCacheGeometry.MinDmaAlignBytes, maxLine);
    }

    public static void ValidateStandaloneDeviceName(
        ValidationContext ctx,
        SourceRef source,
        string? name)
    {
        if (!IsInsidePlatformValidation && !CValueValidation.IsValidIdentifier(name))
        {
            ctx.Error(source, "OSCFG_TOPOLOGY",
                $"Device name '{name}' must be a valid C identifier fragment.");
        }
    }

    private static IReadOnlyList<MemoryWindow> ResolveEffectiveWindows(IReadOnlyList<MemoryWindow> nodeWindows)
    {
        var (_, _, platWins) = PlatformValidationScope.Value;
        if (platWins is null || platWins.Count == 0)
            return nodeWindows;
        if (nodeWindows.Count == 0)
            return platWins;

        var merged = new List<MemoryWindow>(platWins.Count + nodeWindows.Count);
        var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (var w in platWins)
        {
            merged.Add(w);
            seen.Add(w.Name.Trim());
        }
        foreach (var w in nodeWindows)
        {
            if (seen.Add(w.Name.Trim()))
                merged.Add(w);
        }
        return merged;
    }

    internal static void ValidateDirectionMaster(
        ValidationContext ctx,
        SourceRef source,
        string deviceLabel,
        string dirLabel,
        DriverRef driver,
        IReadOnlyList<MemoryWindow> windows,
        uint masterId,
        ushort alignBytes)
    {
        windows = ResolveEffectiveWindows(windows);
        if (alignBytes == 0 || !BitOperations.IsPow2((uint)alignBytes))
        {
            ctx.Error(source, "OSCFG_DMA_DOMAIN",
                $"{deviceLabel} {dirLabel} DMA alignment ({alignBytes}) must be a non-zero power of two.");
        }

        if (masterId >= 64u)
        {
            ctx.Error(source, "OSCFG_DMA_DOMAIN",
                $"{deviceLabel} {dirLabel} DMA master ID ({masterId}) must be in range 0..63.");
            return;
        }

        ulong bit = 1UL << (int)masterId;
        if (driver.SupportedMasterMask != 0UL && (driver.SupportedMasterMask & bit) == 0UL)
        {
            ctx.Error(source, "OSCFG_DMA_DOMAIN",
                $"{deviceLabel} {dirLabel} DMA master ID {masterId} is not supported by driver '{driver.Symbol}' (SupportedMasterMask=0x{driver.SupportedMasterMask:X}).");
        }

        if (windows.Count > 0)
        {
            bool hasReachableRw = windows.Any(w =>
                (w.Access & MemoryAccess.ReadWrite) == MemoryAccess.ReadWrite &&
                (w.MasterMask & bit) != 0UL);
            if (!hasReachableRw)
            {
                ctx.Error(source, "OSCFG_DMA_DOMAIN",
                    $"{deviceLabel} {dirLabel} DMA master ID {masterId} cannot reach any read-write memory window on chip.");
            }
        }
    }

    internal static void ValidateBufferPoolReachability(
        ValidationContext ctx,
        SourceRef source,
        string deviceLabel,
        string bufferLabel,
        IChip? chip,
        IReadOnlyList<MemoryWindow> windows,
        string? memoryDomain,
        ulong requiredMasterMask,
        string masterDesc,
        ulong bufferBytes = 0UL)
    {
        if (!CValueValidation.TryNormalizeOptionalSingleLineStrictUtf8(memoryDomain, out string? domain, out string? utf8Err))
        {
            if (!IsInsidePlatformValidation)
            {
                ctx.Error(source, "OSCFG_CONFIG_MISSING",
                    $"{deviceLabel} {bufferLabel} memory domain {utf8Err}");
            }
            return;
        }

        windows = ResolveEffectiveWindows(windows);
        if (windows.Count == 0)
            return;

        IChip? effectiveChip = chip ?? PlatformValidationScope.Value.PlatformChip;
        MemoryWindow? defaultRamWin = StorageLayoutBuilder.ResolveDefaultRamWindow(effectiveChip, windows);

        if (domain is not null)
        {
            var win = windows.FirstOrDefault(w => string.Equals(w.Name.Trim(), domain, StringComparison.OrdinalIgnoreCase));
            if (win is null)
            {
                if (!IsInsidePlatformValidation)
                {
                    ctx.Error(source, "OSCFG_DMA_DOMAIN",
                        $"{deviceLabel} {bufferLabel} memory domain '{domain}' was not found in chip/board memory windows.");
                }
                return;
            }

            if ((win.Access & MemoryAccess.ReadWrite) != MemoryAccess.ReadWrite)
            {
                if (!IsInsidePlatformValidation)
                {
                    ctx.Error(source, "OSCFG_DMA_DOMAIN",
                        $"{deviceLabel} {bufferLabel} memory domain '{win.Name}' is not read-write ({win.Access}).");
                }
                return;
            }

            if (requiredMasterMask != 0UL &&
                (win.MasterMask & requiredMasterMask) != requiredMasterMask)
            {
                ctx.Error(source, "OSCFG_DMA_DOMAIN",
                    $"{deviceLabel} {masterDesc} cannot reach {bufferLabel} memory domain '{win.Name}'.");
                return;
            }

            if (!IsInsidePlatformValidation && bufferBytes > 0UL && bufferBytes > win.Size)
            {
                ctx.Error(source, "OSCFG_DMA_DOMAIN",
                    $"{deviceLabel} {bufferLabel} ({bufferBytes} bytes) exceeds memory domain '{win.Name}' size ({win.Size} bytes).");
            }
            return;
        }

        if (defaultRamWin is not null &&
            (defaultRamWin.Access & MemoryAccess.ReadWrite) != MemoryAccess.ReadWrite)
        {
            if (!IsInsidePlatformValidation)
            {
                ctx.Error(source, "OSCFG_DMA_DOMAIN",
                    $"{deviceLabel} default RAM window '{defaultRamWin.Name}' (0x{defaultRamWin.CpuBase:x8}) is not read-write ({defaultRamWin.Access}).");
            }
            return;
        }

        IReadOnlyList<MemoryWindow> krnSourceWindows = effectiveChip?.MemoryWindows is { Count: > 0 } chipWins
            ? chipWins
            : windows;
        var krnOverlappingRw = new List<MemoryWindow>();
        for (int i = 0; i < krnSourceWindows.Count; i++)
        {
            var w = krnSourceWindows[i];
            if (w is not null &&
                w.Size > 0UL &&
                (w.Access & MemoryAccess.ReadWrite) == MemoryAccess.ReadWrite &&
                StorageLayoutBuilder.OverlapsDefaultRamRange(effectiveChip, w, defaultRamWin))
            {
                krnOverlappingRw.Add(w);
            }
        }

        if (krnOverlappingRw.Count > 0)
        {
            if (requiredMasterMask != 0UL)
            {
                foreach (var krnWin in krnOverlappingRw)
                {
                    if ((krnWin.MasterMask & requiredMasterMask) != requiredMasterMask)
                    {
                        ctx.Error(source, "OSCFG_DMA_DOMAIN",
                            $"{deviceLabel} {masterDesc} cannot reach default RAM window '{krnWin.Name}' (0x{krnWin.CpuBase:x8}).");
                        return;
                    }
                }
            }

            if (!IsInsidePlatformValidation && bufferBytes > 0UL)
            {
                ulong krnHeapCap = StorageLayoutBuilder.ComputeEffectiveKrnHeapCapacityBytes(effectiveChip, windows, defaultRamWin);
                if (krnHeapCap > 0UL && bufferBytes > krnHeapCap)
                {
                    ctx.Error(source, "OSCFG_DMA_DOMAIN",
                        $"{deviceLabel} {bufferLabel} ({bufferBytes} bytes) exceeds default RAM range capacity ({krnHeapCap} bytes).");
                }
            }
        }
    }
}
