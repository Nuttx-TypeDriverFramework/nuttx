using System.Numerics;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

internal static class FamilyDmaValidation
{
    public static void ValidateDirectionMaster(
        ValidationContext ctx,
        SourceRef source,
        string deviceLabel,
        string dirLabel,
        DriverRef driver,
        IReadOnlyList<MemoryWindow> windows,
        uint masterId,
        ushort alignBytes)
    {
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

    public static void ValidateBufferPoolReachability(
        ValidationContext ctx,
        SourceRef source,
        string deviceLabel,
        string bufferLabel,
        IChip? chip,
        IReadOnlyList<MemoryWindow> windows,
        string? memoryDomain,
        ulong requiredMasterMask,
        string masterDesc)
    {
        if (windows.Count == 0 || requiredMasterMask == 0UL)
            return;

        MemoryWindow? defaultRamWin = null;
        if (chip?.Identity.TryGetValue("ram_base", out string? ramBaseText) == true &&
            EmitterHelpers.TryParseUInt64(ramBaseText, out ulong ramBase))
        {
            defaultRamWin = windows.FirstOrDefault(w =>
                ramBase >= w.CpuBase && w.Size > 0UL && (ramBase - w.CpuBase) < w.Size);
        }

        if (!string.IsNullOrWhiteSpace(memoryDomain))
        {
            string domain = memoryDomain.Trim();
            var win = windows.FirstOrDefault(w => string.Equals(w.Name.Trim(), domain, StringComparison.OrdinalIgnoreCase));
            if (win is null)
            {
                ctx.Error(source, "OSCFG_DMA_DOMAIN",
                    $"{deviceLabel} {bufferLabel} memory domain '{domain}' was not found in chip/board memory windows.");
                return;
            }

            if ((win.Access & MemoryAccess.ReadWrite) != MemoryAccess.ReadWrite ||
                (win.MasterMask & requiredMasterMask) != requiredMasterMask)
            {
                ctx.Error(source, "OSCFG_DMA_DOMAIN",
                    $"{deviceLabel} {masterDesc} cannot reach {bufferLabel} memory domain '{win.Name}'.");
                return;
            }

            if (defaultRamWin is not null &&
                !string.Equals(win.Name.Trim(), defaultRamWin.Name.Trim(), StringComparison.OrdinalIgnoreCase))
            {
                ctx.Error(source, "OSCFG_DMA_DOMAIN",
                    $"{deviceLabel} declares {bufferLabel} memory domain '{win.Name}', but static firmware storage pools reside in default .bss RAM window '{defaultRamWin.Name}' (0x{defaultRamWin.CpuBase:x8}) without custom linker section placement.");
            }
            return;
        }

        if (defaultRamWin is not null)
        {
            if ((defaultRamWin.Access & MemoryAccess.ReadWrite) != MemoryAccess.ReadWrite)
            {
                ctx.Error(source, "OSCFG_DMA_DOMAIN",
                    $"{deviceLabel} default RAM window '{defaultRamWin.Name}' (0x{defaultRamWin.CpuBase:x8}) is not read-write ({defaultRamWin.Access}).");
            }
            else if ((defaultRamWin.MasterMask & requiredMasterMask) != requiredMasterMask)
            {
                ctx.Error(source, "OSCFG_DMA_DOMAIN",
                    $"{deviceLabel} {masterDesc} cannot reach default RAM window '{defaultRamWin.Name}' (0x{defaultRamWin.CpuBase:x8}).");
            }
        }
    }
}
