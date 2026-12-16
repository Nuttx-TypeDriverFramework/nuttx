using System.Numerics;
using CSConfig.Hardware;

namespace CSConfig.NuttX;

internal static class StorageLayoutBuilder
{
    public static void ValidateBoardDomainBudgets(
        IPlatform platform,
        ValidationContext ctx,
        string? sourceRootDirectory = null,
        string? boardSourceFile = null) =>
        ValidateBoardDomainBudgetsWithManualWindows(
            platform,
            ctx,
            sourceRootDirectory,
            boardSourceFile,
            manualHeapWindowsOverride: null,
            isOverlay: false,
            firmwareRequiresDmaOverride: null);

    internal static void ValidateBoardDomainBudgetsWithManualWindows(
        IPlatform platform,
        ValidationContext ctx,
        string? sourceRootDirectory,
        string? boardSourceFile,
        IReadOnlyList<string>? manualHeapWindowsOverride,
        bool isOverlay = false,
        bool? firmwareRequiresDmaOverride = null)
    {
        ArgumentNullException.ThrowIfNull(platform);
        ArgumentNullException.ThrowIfNull(ctx);

        string? normalizedDerivedFile = platform.IsDerived && !string.IsNullOrWhiteSpace(boardSourceFile)
            ? new SourceRef(boardSourceFile, nameof(BoardDefinition.Devices)).Normalize(sourceRootDirectory).File
            : null;
        var pathCmp = OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal;

        SourceRef PickSource(SourceRef? current, SourceRef candidate)
        {
            if (!platform.IsDerived || string.IsNullOrEmpty(normalizedDerivedFile))
                return candidate;
            if (string.Equals(candidate.File, normalizedDerivedFile, pathCmp))
                return candidate;
            if (current is not null && string.Equals(current.File, normalizedDerivedFile, pathCmp))
                return current;
            return new SourceRef(normalizedDerivedFile, nameof(BoardDefinition.Devices));
        }

        IReadOnlyList<MemoryWindow> platWindows = platform.MemoryWindows ?? [];
        var windowsByName = new Dictionary<string, MemoryWindow>(StringComparer.OrdinalIgnoreCase);
        foreach (var w in platWindows)
        {
            if (w is not null && !string.IsNullOrWhiteSpace(w.Name))
                windowsByName.TryAdd(w.Name.Trim(), w);
        }

        var onChipNames = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        if (platform.Chip?.MemoryWindows is not null)
        {
            foreach (var w in platform.Chip.MemoryWindows)
            {
                if (w is not null && !string.IsNullOrWhiteSpace(w.Name))
                    onChipNames.Add(w.Name.Trim());
            }
        }

        MemoryWindow? defaultRamWin = ResolveDefaultRamWindow(platform.Chip, platWindows);
        ulong krnHeapCap = ComputeEffectiveKrnHeapCapacityBytes(platform.Chip, platWindows, defaultRamWin);

        bool effectiveFirmwareRequiresDma = firmwareRequiresDmaOverride ?? HardwareProfile.PlatformRequiresDma(platform);
        IReadOnlyList<string> effectiveManualWindows = manualHeapWindowsOverride ?? platform.Firmware?.ManualHeapWindows ?? [];
        var (_, autoManagedOnChipByName, _) = NuttXPlatform.ClassifyOnChipDmaWindows(platform.Chip, effectiveManualWindows);
        var manualWindowNames = NuttXPlatform.BuildValidManualHeapWindowSet(effectiveManualWindows);

        var usageByDomain = new Dictionary<string, (ulong TotalBytes, int SliceCount, int DeviceCount, ulong MaxSingleBytes, SourceRef PreferredSource)>(StringComparer.OrdinalIgnoreCase);
        ulong omittedTotalBytes = 0UL;
        var omittedDevices = new HashSet<IDeviceNode>(ReferenceEqualityComparer.Instance);
        SourceRef? omittedPreferredSource = null;

        var krnOnlyDevices = new HashSet<IDeviceNode>(ReferenceEqualityComparer.Instance);
        SourceRef? krnOnlyPreferredSource = null;

        foreach (var dev in platform.Devices)
        {
            if (dev is null)
                continue;

            SourceRef devSrc = (dev.Source ?? new SourceRef(boardSourceFile ?? platform.BoardName, dev.Name)).Normalize(sourceRootDirectory);
            var storages = CollectUniqueDeviceCRefStorages(dev);
            if (storages.Count == 0)
                continue;

            var countedDevForDomain = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach (var st in storages)
            {
                if (st is null ||
                    st.Bytes == 0u ||
                    string.IsNullOrWhiteSpace(st.Name) ||
                    !CValueValidation.TryValidateSingleLineStrictUtf8(st.Name, out _))
                {
                    continue;
                }
                uint align = st.Align == 0u ? 1u : st.Align;
                if (!BitOperations.IsPow2(align))
                    continue;
                if (!CValueValidation.TryNormalizeOptionalSingleLineStrictUtf8(st.MemoryDomain, out string? normalizedDomain, out _))
                    continue;

                if (normalizedDomain is null)
                {
                    omittedTotalBytes = checked(omittedTotalBytes + st.Bytes);
                    omittedDevices.Add(dev);
                    omittedPreferredSource = PickSource(omittedPreferredSource, devSrc);
                    continue;
                }

                bool isNewDevForDomain = countedDevForDomain.Add(normalizedDomain);
                if (usageByDomain.TryGetValue(normalizedDomain, out var entry))
                {
                    usageByDomain[normalizedDomain] = (
                        checked(entry.TotalBytes + st.Bytes),
                        entry.SliceCount + 1,
                        entry.DeviceCount + (isNewDevForDomain ? 1 : 0),
                        Math.Max(entry.MaxSingleBytes, st.Bytes),
                        PickSource(entry.PreferredSource, devSrc));
                }
                else
                {
                    usageByDomain[normalizedDomain] = (
                        st.Bytes,
                        1,
                        1,
                        st.Bytes,
                        PickSource(null, devSrc));
                }

                if (windowsByName.TryGetValue(normalizedDomain, out var win) &&
                    (onChipNames.Count == 0 || onChipNames.Contains(win.Name.Trim())) &&
                    IsWhollyInsideKrnHeapRange(platform.Chip, win, defaultRamWin))
                {
                    krnOnlyDevices.Add(dev);
                    krnOnlyPreferredSource = PickSource(krnOnlyPreferredSource, devSrc);
                }
            }
        }

        SourceRef fallbackSrc = new SourceRef(boardSourceFile ?? platform.BoardName, nameof(BoardDefinition.Devices))
            .Normalize(sourceRootDirectory);

        bool reportedKrnOverflow = false;
        if (krnHeapCap > 0UL && omittedTotalBytes > krnHeapCap)
        {
            reportedKrnOverflow = true;
            ctx.Error(
                omittedPreferredSource ?? fallbackSrc,
                "OSCFG_DMA_DOMAIN",
                $"Combined default-RAM storage ({omittedTotalBytes} bytes across {omittedDevices.Count} device(s)) exceeds kernel heap range capacity ({krnHeapCap} bytes).");
        }

        ulong explicitKrnOnlyTotalBytes = 0UL;
        int explicitKrnOnlyWindowCount = 0;
        bool hadKrnWindowOverflow = false;

        foreach (var (domain, info) in usageByDomain)
        {
            if (!windowsByName.TryGetValue(domain, out var window))
                continue;

            string winName = window.Name.Trim();

            // Skip domains already rejected as unbacked by BoardPlatform / ValidateStorageDomainHeapBacking
            // so multi-slice overflow on non-RW, base external, CPU-only (DTCM/ITCM), !OS_DMA non-default,
            // or base ManualHeapWindows does not emit a second cascading OSCFG_DMA_DOMAIN diagnostic.
            if ((window.Access & MemoryAccess.ReadWrite) != MemoryAccess.ReadWrite)
                continue;

            if (!isOverlay && !onChipNames.Contains(winName))
                continue;

            bool isDefaultRam = OverlapsDefaultRamRange(platform.Chip, window, defaultRamWin);
            if (!isDefaultRam)
            {
                if (window.MasterMask == 0UL ||
                    !effectiveFirmwareRequiresDma ||
                    (!isOverlay && manualWindowNames.Contains(winName)))
                {
                    continue;
                }
            }

            // Auto-managed non-default on-chip DMA windows are strictly owned by NuttXPlatform.ValidateDmaRegionBudgets
            // (OSCFG_MEMORY_BUDGET with alignment + 32 B chunk overhead); skip here to preserve single-diagnostic ownership.
            if (autoManagedOnChipByName.ContainsKey(winName))
                continue;

            bool isWhollyKrn = (onChipNames.Count == 0 || onChipNames.Contains(winName)) &&
                IsWhollyInsideKrnHeapRange(platform.Chip, window, defaultRamWin);
            if (isWhollyKrn)
            {
                explicitKrnOnlyTotalBytes = checked(explicitKrnOnlyTotalBytes + info.TotalBytes);
                explicitKrnOnlyWindowCount++;
            }

            if (info.TotalBytes > window.Size)
            {
                if (isWhollyKrn)
                    hadKrnWindowOverflow = true;

                // Single explicit-domain slice exceeding window.Size was already reported by BoardPlatform.ValidateDeviceValues.
                if (info.SliceCount == 1 && info.MaxSingleBytes > window.Size)
                    continue;

                ctx.Error(info.PreferredSource, "OSCFG_DMA_DOMAIN",
                    $"Combined storage for memory domain '{window.Name}' ({info.TotalBytes} bytes across {info.DeviceCount} device(s)) exceeds window size ({window.Size} bytes).");
            }
        }

        if (!reportedKrnOverflow &&
            !hadKrnWindowOverflow &&
            krnHeapCap > 0UL &&
            explicitKrnOnlyTotalBytes > 0UL &&
            (omittedTotalBytes > 0UL || explicitKrnOnlyWindowCount > 1))
        {
            ulong combinedKrnTotal = checked(omittedTotalBytes + explicitKrnOnlyTotalBytes);
            if (combinedKrnTotal > krnHeapCap)
            {
                var combinedDevs = new HashSet<IDeviceNode>(omittedDevices, ReferenceEqualityComparer.Instance);
                combinedDevs.UnionWith(krnOnlyDevices);
                SourceRef combinedSrc = omittedPreferredSource is not null && krnOnlyPreferredSource is not null
                    ? PickSource(omittedPreferredSource, krnOnlyPreferredSource)
                    : (omittedPreferredSource ?? krnOnlyPreferredSource ?? fallbackSrc);
                ctx.Error(
                    combinedSrc,
                    "OSCFG_DMA_DOMAIN",
                    $"Combined default-RAM storage ({combinedKrnTotal} bytes across {combinedDevs.Count} device(s)) exceeds kernel heap range capacity ({krnHeapCap} bytes).");
            }
        }
    }

    internal static bool TryGetKrnHeapRange(IChip? chip, out ulong ramBase, out ulong ramBytes)
    {
        ramBase = 0UL;
        ramBytes = 0UL;
        return chip?.Identity is not null &&
            chip.Identity.TryGetValue("ram_base", out string? ramBaseText) &&
            FlashLayoutValidator.TryParseUInt64(ramBaseText, out ramBase) &&
            chip.Identity.TryGetValue("ram_bytes", out string? ramBytesText) &&
            FlashLayoutValidator.TryParseUInt64(ramBytesText, out ramBytes) &&
            ramBytes > 0UL;
    }

    internal static ulong ComputeEffectiveKrnHeapCapacityBytes(
        IChip? chip,
        IReadOnlyList<MemoryWindow> windows,
        MemoryWindow? defaultRamWin)
    {
        if (!TryGetKrnHeapRange(chip, out ulong ramBase, out ulong ramBytes))
        {
            return defaultRamWin is not null &&
                   (defaultRamWin.Access & MemoryAccess.ReadWrite) == MemoryAccess.ReadWrite
                ? defaultRamWin.Size
                : 0UL;
        }

        IReadOnlyList<MemoryWindow> sourceWindows = chip?.MemoryWindows is { Count: > 0 } chipWins
            ? chipWins
            : windows;
        if (sourceWindows.Count == 0)
            return 0UL;

        ulong ramEndIncl = ramBase <= ulong.MaxValue - (ramBytes - 1UL)
            ? ramBase + (ramBytes - 1UL)
            : ulong.MaxValue;

        var spans = new List<(ulong Start, ulong EndIncl)>();
        foreach (var w in sourceWindows)
        {
            if (w is null || w.Size == 0UL || (w.Access & MemoryAccess.ReadWrite) != MemoryAccess.ReadWrite)
                continue;

            ulong winStart = w.CpuBase;
            ulong winEndIncl = winStart <= ulong.MaxValue - (w.Size - 1UL)
                ? winStart + (w.Size - 1UL)
                : ulong.MaxValue;

            if (winStart <= ramEndIncl && ramBase <= winEndIncl)
                spans.Add((Math.Max(winStart, ramBase), Math.Min(winEndIncl, ramEndIncl)));
        }

        if (spans.Count == 0)
            return 0UL;

        spans.Sort(static (a, b) =>
        {
            int cmp = a.Start.CompareTo(b.Start);
            return cmp != 0 ? cmp : a.EndIncl.CompareTo(b.EndIncl);
        });

        ulong total = 0UL;
        ulong curStart = spans[0].Start;
        ulong curEnd = spans[0].EndIncl;
        for (int i = 1; i < spans.Count; i++)
        {
            var (nextStart, nextEnd) = spans[i];
            if (nextStart <= curEnd || (curEnd < ulong.MaxValue && nextStart == curEnd + 1UL))
            {
                if (nextEnd > curEnd)
                    curEnd = nextEnd;
            }
            else
            {
                ulong segLen = curEnd - curStart;
                total = segLen == ulong.MaxValue ? ulong.MaxValue : checked(total + segLen + 1UL);
                curStart = nextStart;
                curEnd = nextEnd;
            }
        }

        ulong lastLen = curEnd - curStart;
        return lastLen == ulong.MaxValue ? ulong.MaxValue : checked(total + lastLen + 1UL);
    }

    internal static bool IsWhollyInsideKrnHeapRange(IChip? chip, MemoryWindow window, MemoryWindow? defaultRamWindow)
    {
        if (window.Size == 0UL || (window.Access & MemoryAccess.ReadWrite) != MemoryAccess.ReadWrite)
            return false;

        if (!TryGetKrnHeapRange(chip, out ulong ramBase, out ulong ramBytes))
            return defaultRamWindow is not null && ReferenceEquals(window, defaultRamWindow);

        ulong winStart = window.CpuBase;
        ulong winEndIncl = winStart <= ulong.MaxValue - (window.Size - 1UL)
            ? winStart + (window.Size - 1UL)
            : ulong.MaxValue;
        ulong ramEndIncl = ramBase <= ulong.MaxValue - (ramBytes - 1UL)
            ? ramBase + (ramBytes - 1UL)
            : ulong.MaxValue;
        return winStart >= ramBase && winEndIncl <= ramEndIncl;
    }

    internal static bool OverlapsDefaultRamRange(IChip? chip, MemoryWindow window, MemoryWindow? defaultRamWindow)
    {
        if (defaultRamWindow is not null && ReferenceEquals(window, defaultRamWindow))
            return true;
        if (window.Size == 0UL || !TryGetKrnHeapRange(chip, out ulong ramBase, out ulong ramBytes))
            return false;

        ulong winStart = window.CpuBase;
        ulong winEndIncl = winStart <= ulong.MaxValue - (window.Size - 1UL)
            ? winStart + (window.Size - 1UL)
            : ulong.MaxValue;
        ulong ramEndIncl = ramBase <= ulong.MaxValue - (ramBytes - 1UL)
            ? ramBase + (ramBytes - 1UL)
            : ulong.MaxValue;
        return winStart <= ramEndIncl && ramBase <= winEndIncl;
    }

    public static MemoryWindow? ResolveDefaultRamWindow(IChip? chip, IReadOnlyList<MemoryWindow> windows)
    {
        if (windows.Count == 0)
            return null;
        if (chip?.Identity.TryGetValue("ram_base", out string? ramBaseText) == true &&
            FlashLayoutValidator.TryParseUInt64(ramBaseText, out ulong ramBase))
        {
            return windows.FirstOrDefault(w =>
                w is not null && ramBase >= w.CpuBase && w.Size > 0UL && (ramBase - w.CpuBase) < w.Size);
        }
        return null;
    }

    internal static IReadOnlyList<StorageRequest> CollectUniqueDeviceCRefStorages(
        IDeviceNode device,
        bool throwOnMalformed = false)
    {
        ArgumentNullException.ThrowIfNull(device);
        var list = new List<StorageRequest>();
        var seen = new HashSet<StorageRequest>(ReferenceEqualityComparer.Instance);
        string devName = device.Name ?? "<unnamed>";

        try
        {
            if (device.Resources is not null)
            {
                foreach (var res in device.Resources)
                {
                    if (res is not null)
                        AppendUniqueCRefStorages(res.Config, list, seen, throwOnMalformed, devName);
                }
            }

            if (!string.IsNullOrEmpty(device.Family?.Name))
                AppendUniqueCRefStorages(device.FamilyConfig, list, seen, throwOnMalformed, devName);

            AppendUniqueCRefStorages(device.HwConfig, list, seen, throwOnMalformed, devName);
        }
        catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException or ArgumentException)
        {
            if (throwOnMalformed)
            {
                if (ex is InvalidDataException)
                    throw;
                throw new InvalidDataException(
                    $"OSCFG_CONFIG_MISSING: Device '{devName}' failed to collect CRefStorage entries: {ex.Message}",
                    ex);
            }
            // Malformed CValue diagnostics are emitted by ValidateBoardCValues / BoardPlatform.
        }

        return list;
    }

    private static void AppendUniqueCRefStorages(
        CValue? value,
        List<StorageRequest> target,
        HashSet<StorageRequest> seen,
        bool throwOnMalformed,
        string deviceName)
    {
        switch (value)
        {
            case CRefStorage rs:
                if (rs.Storage is null)
                {
                    if (throwOnMalformed)
                    {
                        throw new InvalidDataException(
                            $"OSCFG_CONFIG_MISSING: Device '{deviceName}' CRefStorage references a null StorageRequest.");
                    }
                    break;
                }
                if (seen.Add(rs.Storage))
                    target.Add(rs.Storage);
                break;

            case CStruct st:
                if (st.Fields is not null)
                {
                    foreach (var field in st.Fields)
                    {
                        if (field is not null)
                            AppendUniqueCRefStorages(field.Value, target, seen, throwOnMalformed, deviceName);
                    }
                }
                break;

            case CArray arr:
                if (arr.Items is not null)
                {
                    foreach (var item in arr.Items)
                        AppendUniqueCRefStorages(item, target, seen, throwOnMalformed, deviceName);
                }
                break;
        }
    }
}
