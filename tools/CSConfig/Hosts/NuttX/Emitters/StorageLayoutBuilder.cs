using System.Numerics;
using CSConfig.Hardware;
using CSConfig.NuttX.Families;

namespace CSConfig.NuttX;

internal sealed record FirmwareStorageLayout(
    IReadOnlyList<(FamilyRef Family, IReadOnlyList<FamilyStoragePool> Pools)> FamilyPools,
    IReadOnlyDictionary<FamilyRef, FamilyStoragePool> DevicePoolsByFamily,
    IReadOnlyList<FamilyStoragePool> GlobalStoragePools);

internal static class StorageLayoutBuilder
{
    public static void ValidateBoardDomainBudgets(
        IPlatform platform,
        ValidationContext ctx,
        string? sourceRootDirectory = null,
        string? boardSourceFile = null)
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

        var windowsByName = new Dictionary<string, MemoryWindow>(StringComparer.OrdinalIgnoreCase);
        foreach (var w in platform.MemoryWindows)
            windowsByName.TryAdd(w.Name.Trim(), w);

        MemoryWindow? defaultRamWin = ResolveDefaultRamWindow(platform.Chip, platform.MemoryWindows);
        string? defaultDomainName = defaultRamWin?.Name.Trim();

        var usageByDomain = new Dictionary<string, (ulong TotalBytes, int DeviceCount, ulong MaxSingleBytes, SourceRef PreferredSource)>(StringComparer.OrdinalIgnoreCase);
        foreach (var dev in platform.Devices)
        {
            SourceRef devSrc = (dev.Source ?? new SourceRef(boardSourceFile ?? platform.BoardName, dev.Name)).Normalize(sourceRootDirectory);
            if (dev.Storage is null)
                continue;
            foreach (var st in dev.Storage)
            {
                if (st is null || st.Bytes == 0u)
                    continue;
                string? domain = !string.IsNullOrWhiteSpace(st.MemoryDomain)
                    ? st.MemoryDomain.Trim()
                    : defaultDomainName;
                if (string.IsNullOrEmpty(domain))
                    continue;
                if (usageByDomain.TryGetValue(domain, out var entry))
                {
                    usageByDomain[domain] = (
                        checked(entry.TotalBytes + st.Bytes),
                        entry.DeviceCount + 1,
                        Math.Max(entry.MaxSingleBytes, st.Bytes),
                        PickSource(entry.PreferredSource, devSrc));
                }
                else
                {
                    usageByDomain[domain] = (st.Bytes, 1, st.Bytes, PickSource(null, devSrc));
                }
            }
        }

        foreach (var (domain, info) in usageByDomain)
        {
            if (!windowsByName.TryGetValue(domain, out var window))
                continue;

            if (info.TotalBytes > window.Size)
            {
                ctx.Error(info.PreferredSource, "OSCFG_DMA_DOMAIN",
                    $"Combined storage for memory domain '{window.Name}' ({info.TotalBytes} bytes across {info.DeviceCount} device(s)) exceeds window size ({window.Size} bytes).");
            }
        }
    }

    public static FirmwareStorageLayout BuildFirmwareStorageLayout(
        IPlatform mainPlatform,
        Func<FamilyRef, IReadOnlyDictionary<string, uint>> getCapacity)
    {
        ArgumentNullException.ThrowIfNull(mainPlatform);
        ArgumentNullException.ThrowIfNull(getCapacity);

        var familyPools = new List<(FamilyRef Family, IReadOnlyList<FamilyStoragePool> Pools)>();
        var devicePoolsByFamily = new Dictionary<FamilyRef, FamilyStoragePool>();
        var globalStoragePools = new List<FamilyStoragePool>();

        uint dcacheLineBytes = ChipCacheGeometry.ResolveDcacheLineBytes(mainPlatform.Chip, mainPlatform.MemoryWindows);
        foreach (var pkg in NuttXFamilyRegistry.All)
        {
            var includedFam = mainPlatform.IncludedFamilies.FirstOrDefault(
                f => NuttXFamilyRegistry.TryGetPackage(f, out var p) && ReferenceEquals(p, pkg));
            if (includedFam is null)
                continue;

            var rawPools = pkg.BuildStoragePools(getCapacity(pkg.Family), mainPlatform.Devices, dcacheLineBytes);
            var normalized = new List<FamilyStoragePool>(rawPools.Count);
            foreach (var raw in rawPools)
            {
                var pool = raw with
                {
                    FamilyName = string.IsNullOrEmpty(raw.FamilyName) ? pkg.Family.Name : raw.FamilyName,
                    CFamilyEnumMacro = string.IsNullOrEmpty(raw.CFamilyEnumMacro) ? pkg.CFamilyEnumMacro : raw.CFamilyEnumMacro
                };
                normalized.Add(pool);
                if (pool.IsDevicePool)
                    devicePoolsByFamily[includedFam] = pool;
                else
                    globalStoragePools.Add(pool);
            }

            familyPools.Add((includedFam, normalized));
        }

        globalStoragePools.Sort(static (a, b) =>
        {
            int cmp = NuttXFamilyRegistry.GetInitOrder(a.FamilyName).CompareTo(NuttXFamilyRegistry.GetInitOrder(b.FamilyName));
            return cmp != 0 ? cmp : StringComparer.Ordinal.Compare(a.Symbol, b.Symbol);
        });

        return new FirmwareStorageLayout(familyPools, devicePoolsByFamily, globalStoragePools);
    }

    public static MemoryWindow? ResolveDefaultRamWindow(IChip? chip, IReadOnlyList<MemoryWindow> windows)
    {
        if (windows.Count == 0)
            return null;
        if (chip?.Identity.TryGetValue("ram_base", out string? ramBaseText) == true &&
            FlashLayoutValidator.TryParseUInt64(ramBaseText, out ulong ramBase))
        {
            return windows.FirstOrDefault(w =>
                ramBase >= w.CpuBase && w.Size > 0UL && (ramBase - w.CpuBase) < w.Size);
        }
        return null;
    }

    public static ulong ResolvePoolMasterMask(IChip? chip, IReadOnlyList<MemoryWindow> windows, string? domain)
    {
        if (!string.IsNullOrWhiteSpace(domain))
        {
            string trimmed = domain.Trim();
            for (int i = 0; i < windows.Count; i++)
            {
                if (string.Equals(windows[i].Name.Trim(), trimmed, StringComparison.OrdinalIgnoreCase))
                    return windows[i].MasterMask;
            }
            return 0UL;
        }

        return ResolveDefaultRamWindow(chip, windows)?.MasterMask ?? 0UL;
    }

    public static IReadOnlyList<IDeviceNode> OrderDevicesForDtb(
        IEnumerable<IDeviceNode> rawDevices,
        out IReadOnlyList<IDeviceNode> cyclicDevices) =>
        PlatformDtbWriter.OrderDevices(rawDevices, out cyclicDevices);

    public static IReadOnlyList<IDeviceNode> OrderDevicesForDtb(IEnumerable<IDeviceNode> rawDevices)
    {
        IReadOnlyList<IDeviceNode> ordered = PlatformDtbWriter.OrderDevices(rawDevices, out var cyclicDevices);
        if (cyclicDevices.Count > 0)
        {
            var cycleSrc = cyclicDevices[0].Source ?? new SourceRef("board.cs", nameof(BoardDefinition.Devices));
            var cycleNames = cyclicDevices
                .Select(d => d.Name)
                .OrderBy(n => n, StringComparer.Ordinal);
            throw new InvalidDataException(
                $"{cycleSrc.File}:{cycleSrc.Member} OSCFG_TOPOLOGY: Cyclic device dependency detected involving: {string.Join(", ", cycleNames)}.");
        }

        return ordered;
    }

    public static IReadOnlyList<StorageRequest> CollectDeviceCRefStoragesInDtbOrder(IDeviceNode device)
    {
        ArgumentNullException.ThrowIfNull(device);
        var list = new List<StorageRequest>();

        try
        {
            if (device.Resources is not null)
            {
                foreach (var res in device.Resources)
                {
                    if (res is not null)
                        AppendCRefStorages(res.Config, list);
                }
            }

            if (!string.IsNullOrEmpty(device.Family?.Name))
                AppendCRefStorages(device.FamilyConfig, list);

            AppendCRefStorages(device.HwConfig, list);
        }
        catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException or ArgumentException)
        {
            // Malformed CValue diagnostics are emitted by ValidateBoardCValues.
        }

        return list;
    }

    public static void AppendMergedNamedDomainPools(
        List<FamilyStoragePool> targetPools,
        IEnumerable<IDeviceNode> devices,
        Func<FamilyRef?, bool> isMatchingFamily,
        string baseSymbol,
        CType elementType,
        uint minPoolAlign,
        string familyName,
        string cFamilyEnumMacro)
    {
        ArgumentNullException.ThrowIfNull(targetPools);
        ArgumentNullException.ThrowIfNull(devices);
        ArgumentNullException.ThrowIfNull(isMatchingFamily);

        var orderedDevices = OrderDevicesForDtb(devices, out _);
        var domainGroups = new List<(string CanonicalDomain, uint MaxReqAlign, List<StorageRequest> Requests)>();
        var groupIndexByDomain = new Dictionary<string, int>(StringComparer.OrdinalIgnoreCase);

        foreach (var device in orderedDevices)
        {
            if (!isMatchingFamily(device.Family))
                continue;

            var dtbStorages = CollectDeviceCRefStoragesInDtbOrder(device);
            var seenInDtb = new HashSet<StorageRequest>(dtbStorages, ReferenceEqualityComparer.Instance);
            var combined = new List<StorageRequest>(dtbStorages);
            if (device.Storage is not null)
            {
                foreach (var st in device.Storage)
                {
                    if (st is not null && seenInDtb.Add(st))
                        combined.Add(st);
                }
            }

            foreach (var st in combined)
            {
                if (st is null || st.Bytes == 0u || string.IsNullOrWhiteSpace(st.MemoryDomain))
                    continue;

                string canonical = st.MemoryDomain.Trim();
                uint reqAlign = st.Align > 0u && BitOperations.IsPow2(st.Align) ? st.Align : 1u;
                if (!groupIndexByDomain.TryGetValue(canonical, out int grpIdx))
                {
                    grpIdx = domainGroups.Count;
                    groupIndexByDomain.Add(canonical, grpIdx);
                    domainGroups.Add((canonical, reqAlign, [st]));
                }
                else
                {
                    var cur = domainGroups[grpIdx];
                    cur.Requests.Add(st);
                    domainGroups[grpIdx] = (cur.CanonicalDomain, Math.Max(cur.MaxReqAlign, reqAlign), cur.Requests);
                }
            }
        }

        for (int i = 0; i < domainGroups.Count; i++)
        {
            var grp = domainGroups[i];
            uint poolAlign = Math.Max(minPoolAlign, grp.MaxReqAlign);
            ulong offset64 = 0UL;
            foreach (var req in grp.Requests)
            {
                uint reqAlign = req.Align > 0u && BitOperations.IsPow2(req.Align) ? req.Align : 1u;
                ulong pad = ((ulong)reqAlign - (offset64 % reqAlign)) % reqAlign;
                offset64 += pad + req.Bytes;
            }

            uint poolIdx = (uint)(i + 1);
            string sym = poolIdx == 1u ? baseSymbol : $"{baseSymbol}_{poolIdx}";
            targetPools.Add(new FamilyStoragePool(
                Symbol: sym,
                ElementType: elementType,
                Count: (uint)Math.Min(offset64, uint.MaxValue),
                Align: poolAlign,
                MemoryDomain: grp.CanonicalDomain,
                IsDevicePool: false,
                FamilyName: familyName,
                CFamilyEnumMacro: cFamilyEnumMacro));
        }
    }

    private static void AppendCRefStorages(CValue? value, List<StorageRequest> target)
    {
        switch (value)
        {
            case CRefStorage rs when rs.Storage is not null:
                target.Add(rs.Storage);
                break;

            case CStruct st:
                if (st.Fields is not null)
                {
                    foreach (var field in st.Fields)
                    {
                        if (field is not null)
                            AppendCRefStorages(field.Value, target);
                    }
                }
                break;

            case CArray arr:
                if (arr.Items is not null)
                {
                    foreach (var item in arr.Items)
                        AppendCRefStorages(item, target);
                }
                break;
        }
    }
}
