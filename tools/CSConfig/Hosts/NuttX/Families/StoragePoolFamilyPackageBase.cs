using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

/// <summary>
/// Shared <see cref="IFamilyPackage"/> base for typed driver families that own both
/// a device pool and a byte-oriented storage pool (DMA rings, bounce buffers, event rings, USB buffers).
/// Consolidates 64-bit usage aggregation, cache-line-aware capacity merging, subset checking,
/// and device/storage/named-domain pool construction.
/// </summary>
public abstract class StoragePoolFamilyPackageBase : DeviceCountFamilyPackageBase
{
    private static readonly CType U8Type = new("uint8_t", "<stdint.h>");

    protected abstract string StorageBudgetKey { get; }

    protected abstract string StoragePoolSymbol { get; }

    protected virtual string NamedDomainStorageBaseSymbol => $"g_os_{Family.Name}_storage";

    protected virtual bool UsesCacheLineAlignment => true;

    protected virtual uint FixedStorageAlignBytes => ChipCacheGeometry.MinDmaAlignBytes;

    protected virtual bool AlignStorageItemsInUsage => true;

    protected virtual bool RejectStorageWithZeroDevices => true;

    protected override string DeviceOverflowErrorCode => "OSCFG_CONFIG_MISSING";

    protected virtual string StorageOverflowErrorCode =>
        UsesCacheLineAlignment ? "OSCFG_DMA_DOMAIN" : "OSCFG_CONFIG_MISSING";

    protected virtual string AlsoSupportStorageOverflowPhrase =>
        UsesCacheLineAlignment ? "exceeds 32-bit pool limit" : "exceeds 32-bit firmware pool limit";

    protected virtual string SubsetStorageNoun => $"{Family.Name} storage byte(s)";

    protected virtual string ZeroDeviceNoun => $"{DisplayName} devices";

    protected abstract uint GetDefaultStorageBytesPerDevice(uint effectiveAlign);

    protected virtual uint ResolveEffectiveStorageAlign(uint cacheLineBytes, IReadOnlyList<IDeviceNode> devices) =>
        UsesCacheLineAlignment
            ? Math.Max(ChipCacheGeometry.MinDmaAlignBytes, FamilyDmaValidation.ResolveFamilyCacheLineBytes(cacheLineBytes, devices))
            : FixedStorageAlignBytes;

    protected virtual ulong GetAlsoSupportDefaultStorageBytes(DriverSupport support, ulong supDevices64, uint effectiveAlign) =>
        SaturatingMul(supDevices64, GetDefaultStorageBytesPerDevice(effectiveAlign));

    protected virtual bool ShouldScaleStorageForExtraDevices(
        IReadOnlyList<IDeviceNode> mainDevices,
        IReadOnlyList<DriverSupport> alsoSupport,
        uint minStorageBytes) =>
        true;

    protected virtual void ValidateAlsoSupportStorageBytes(
        DriverSupport support,
        ulong supDevices64,
        ulong supStorage64,
        uint effectiveAlign,
        SourceRef supSrc,
        ValidationContext ctx)
    {
        if (supStorage64 > uint.MaxValue)
        {
            ctx.Error(supSrc, StorageOverflowErrorCode,
                $"{DisplayName} Firmware.AlsoSupport {StorageBudgetKey} ({supStorage64}) {AlsoSupportStorageOverflowPhrase} ({uint.MaxValue} bytes).");
        }
        else if (UsesCacheLineAlignment && supStorage64 > 0UL && (supStorage64 % effectiveAlign) != 0UL)
        {
            ctx.Error(supSrc, "OSCFG_DMA_DOMAIN",
                $"{DisplayName} Firmware.AlsoSupport {StorageBudgetKey} ({supStorage64}) must be a multiple of {effectiveAlign} bytes.");
        }
    }

    protected virtual bool ValidateExplicitCapacityStorageBytes(
        uint value,
        uint effectiveAlign,
        SourceRef src,
        ValidationContext ctx)
    {
        if (UsesCacheLineAlignment && value > 0u && (value % effectiveAlign) != 0u)
        {
            ctx.Error(src, "OSCFG_DMA_DOMAIN",
                $"{DisplayName} Firmware.Capacity {StorageBudgetKey} ({value}) must be a multiple of {effectiveAlign} bytes.");
            return false;
        }

        return true;
    }

    protected (ulong Devices, ulong StorageBytes) AggregateUsage64(
        IEnumerable<IDeviceNode> devices,
        uint cacheLineBytes = 0u)
    {
        ulong count = 0UL;
        ulong storageBytes = 0UL;
        ulong minAlign = UsesCacheLineAlignment
            ? Math.Max(ChipCacheGeometry.MinDmaAlignBytes, cacheLineBytes)
            : FixedStorageAlignBytes;

        foreach (var device in devices)
        {
            if (!MatchesFamily(device.Family))
                continue;

            count = SaturatingAdd(count, 1UL);
            if (device.Storage is not null)
            {
                foreach (var st in device.Storage)
                {
                    if (st is not null && st.Bytes > 0u && string.IsNullOrWhiteSpace(st.MemoryDomain))
                    {
                        ulong itemBytes = AlignStorageItemsInUsage
                            ? AlignUpSaturating(st.Bytes, Math.Max(minAlign, st.Align))
                            : st.Bytes;
                        storageBytes = SaturatingAdd(storageBytes, itemBytes);
                    }
                }
            }
        }

        return (count, storageBytes);
    }

    public override IReadOnlyDictionary<string, uint> AggregateUsage(IEnumerable<IDeviceNode> devices)
    {
        ArgumentNullException.ThrowIfNull(devices);
        var deviceList = devices as IReadOnlyList<IDeviceNode> ?? devices.ToArray();
        uint effectiveAlign = ResolveEffectiveStorageAlign(0u, deviceList);
        var (count64, storageBytes64) = AggregateUsage64(
            deviceList,
            UsesCacheLineAlignment ? effectiveAlign : 0u);

        return new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DefaultDevicesBudgetKey] = (uint)Math.Min(count64, uint.MaxValue),
            [StorageBudgetKey] = (uint)Math.Min(storageBytes64, uint.MaxValue)
        };
    }

    public override IReadOnlyDictionary<string, uint> MergeCapacity(
        IEnumerable<IDeviceNode> mainDevices,
        IEnumerable<DriverSupport> alsoSupport,
        IEnumerable<FamilyCapacity> explicitCapacities,
        ValidationContext ctx,
        SourceRef? defaultCapacitySource = null) =>
        MergeCapacity(mainDevices, alsoSupport, explicitCapacities, ctx, defaultCapacitySource, cacheLineBytes: 0u);

    public override IReadOnlyDictionary<string, uint> MergeCapacity(
        IEnumerable<IDeviceNode> mainDevices,
        IEnumerable<DriverSupport> alsoSupport,
        IEnumerable<FamilyCapacity> explicitCapacities,
        ValidationContext ctx,
        SourceRef? defaultCapacitySource,
        uint cacheLineBytes)
    {
        ArgumentNullException.ThrowIfNull(mainDevices);
        ArgumentNullException.ThrowIfNull(alsoSupport);
        ArgumentNullException.ThrowIfNull(explicitCapacities);
        ArgumentNullException.ThrowIfNull(ctx);

        var mainDeviceList = mainDevices as IReadOnlyList<IDeviceNode> ?? mainDevices.ToArray();
        var alsoSupportList = alsoSupport as IReadOnlyList<DriverSupport> ?? alsoSupport.ToArray();
        uint effectiveAlign = ResolveEffectiveStorageAlign(cacheLineBytes, mainDeviceList);

        var defaultSrc = defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
        var (minDevices64, minStorageBytes64) = AggregateUsage64(
            mainDeviceList,
            UsesCacheLineAlignment ? effectiveAlign : 0u);

        foreach (var sup in alsoSupportList)
        {
            if (!MatchesFamily(sup.Driver.Family))
                continue;

            var supSrc = sup.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.AlsoSupport");
            ulong supDevices64 = ValidateAlsoSupportDevices(sup, supSrc, ctx, StorageBudgetKey);
            minDevices64 = SaturatingAdd(minDevices64, supDevices64);

            ulong supStorage64 = sup.Budgets is not null && sup.Budgets.TryGetValue(StorageBudgetKey, out uint sb)
                ? sb
                : GetAlsoSupportDefaultStorageBytes(sup, supDevices64, effectiveAlign);

            ValidateAlsoSupportStorageBytes(sup, supDevices64, supStorage64, effectiveAlign, supSrc, ctx);
            minStorageBytes64 = SaturatingAdd(minStorageBytes64, supStorage64);
        }

        if (minDevices64 > uint.MaxValue)
        {
            ctx.Error(defaultSrc, DeviceOverflowErrorCode,
                $"Total {DisplayName} devices requirement ({minDevices64}) exceeds 32-bit firmware capacity limit ({uint.MaxValue}).");
            minDevices64 = uint.MaxValue;
        }

        if (minStorageBytes64 > uint.MaxValue)
        {
            ctx.Error(defaultSrc, StorageOverflowErrorCode,
                $"Total {DisplayName} {StorageBudgetKey} requirement ({minStorageBytes64}) exceeds 32-bit firmware pool limit ({uint.MaxValue} bytes).");
            minStorageBytes64 = uint.MaxValue;
        }

        uint minDevices = (uint)minDevices64;
        uint minStorageBytes = (uint)minStorageBytes64;
        uint finalDevices = minDevices;
        uint finalStorageBytes = minStorageBytes;
        bool hasExplicitStorage = false;

        foreach (var cap in explicitCapacities)
        {
            if (!MatchesFamily(cap.Family) || cap.Limits is null)
                continue;

            var src = cap.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
            foreach (var (key, value) in cap.Limits)
            {
                if (key == DefaultDevicesBudgetKey)
                {
                    if (value < minDevices)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"{DisplayName} Firmware.Capacity devices ({value}) cannot be less than main board + AlsoSupport requirement ({minDevices}).");
                    }
                    else
                    {
                        finalDevices = Math.Max(finalDevices, value);
                    }
                }
                else if (key == StorageBudgetKey)
                {
                    hasExplicitStorage = true;
                    if (!ValidateExplicitCapacityStorageBytes(value, effectiveAlign, src, ctx))
                    {
                        continue;
                    }

                    if (value < minStorageBytes)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"{DisplayName} Firmware.Capacity {StorageBudgetKey} ({value}) cannot be less than main board + AlsoSupport requirement ({minStorageBytes}).");
                    }
                    else
                    {
                        finalStorageBytes = Math.Max(finalStorageBytes, value);
                    }
                }
                else
                {
                    ctx.Error(src, "OSCFG_CONFIG_MISSING",
                        $"Unknown {DisplayName} capacity budget key '{key}'. Expected '{DefaultDevicesBudgetKey}' or '{StorageBudgetKey}'.");
                }
            }
        }

        if (!hasExplicitStorage && finalDevices > minDevices &&
            ShouldScaleStorageForExtraDevices(mainDeviceList, alsoSupportList, minStorageBytes))
        {
            ulong scaled64 = SaturatingAdd(
                finalStorageBytes,
                SaturatingMul((ulong)(finalDevices - minDevices), GetDefaultStorageBytesPerDevice(effectiveAlign)));
            if (scaled64 > uint.MaxValue)
            {
                ctx.Error(defaultSrc, StorageOverflowErrorCode,
                    $"Total {DisplayName} {StorageBudgetKey} requirement ({scaled64}) exceeds 32-bit firmware pool limit ({uint.MaxValue} bytes).");
                finalStorageBytes = uint.MaxValue;
            }
            else
            {
                finalStorageBytes = (uint)scaled64;
            }
        }

        if (RejectStorageWithZeroDevices && finalDevices == 0u && finalStorageBytes > 0u)
        {
            ctx.Error(defaultSrc, "OSCFG_CONFIG_MISSING",
                $"{DisplayName} Firmware.Capacity allocates {StorageBudgetKey} ({finalStorageBytes}) with 0 {ZeroDeviceNoun}.");
        }

        return new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DefaultDevicesBudgetKey] = finalDevices,
            [StorageBudgetKey] = finalStorageBytes
        };
    }

    public override bool CheckSubset(
        IEnumerable<IDeviceNode> boardDevices,
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        ValidationContext ctx,
        SourceRef boardSource) =>
        CheckSubset(boardDevices, firmwareCapacity, ctx, boardSource, cacheLineBytes: 0u);

    public override bool CheckSubset(
        IEnumerable<IDeviceNode> boardDevices,
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        ValidationContext ctx,
        SourceRef boardSource,
        uint cacheLineBytes)
    {
        ArgumentNullException.ThrowIfNull(boardDevices);
        ArgumentNullException.ThrowIfNull(firmwareCapacity);
        ArgumentNullException.ThrowIfNull(ctx);
        ArgumentNullException.ThrowIfNull(boardSource);

        var deviceList = boardDevices as IReadOnlyList<IDeviceNode> ?? boardDevices.ToArray();
        uint effectiveAlign = ResolveEffectiveStorageAlign(cacheLineBytes, deviceList);
        var (usedDevices64, usedStorageBytes64) = AggregateUsage64(
            deviceList,
            UsesCacheLineAlignment ? effectiveAlign : 0u);
        uint maxDevices = firmwareCapacity.GetValueOrDefault(DefaultDevicesBudgetKey, 0u);
        uint maxStorageBytes = firmwareCapacity.GetValueOrDefault(StorageBudgetKey, 0u);
        bool ok = true;

        if (usedDevices64 > maxDevices)
        {
            ctx.Error(boardSource, "OSCFG_CONFIG_MISSING",
                $"Board uses {usedDevices64} {SubsetDeviceNoun}, exceeding firmware capacity ({maxDevices}).");
            ok = false;
        }

        if (usedStorageBytes64 > maxStorageBytes)
        {
            ctx.Error(boardSource, "OSCFG_CONFIG_MISSING",
                $"Board uses {usedStorageBytes64} {SubsetStorageNoun}, exceeding firmware capacity ({maxStorageBytes}).");
            ok = false;
        }

        return ok;
    }

    public override IReadOnlyList<FamilyStoragePool> BuildStoragePools(
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        IEnumerable<IDeviceNode> devices) =>
        BuildStoragePools(firmwareCapacity, devices, cacheLineBytes: 0u);

    public override IReadOnlyList<FamilyStoragePool> BuildStoragePools(
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        IEnumerable<IDeviceNode> devices,
        uint cacheLineBytes)
    {
        ArgumentNullException.ThrowIfNull(firmwareCapacity);
        ArgumentNullException.ThrowIfNull(devices);

        var deviceList = devices as IReadOnlyList<IDeviceNode> ?? devices.ToArray();
        uint effectiveAlign = ResolveEffectiveStorageAlign(cacheLineBytes, deviceList);

        var pools = new List<FamilyStoragePool>();
        uint maxDevices = firmwareCapacity.GetValueOrDefault(DefaultDevicesBudgetKey, 0u);
        if (maxDevices == 0u)
            return pools;

        pools.Add(BuildDevicePool(maxDevices, deviceList));

        uint maxStorageBytes = firmwareCapacity.GetValueOrDefault(StorageBudgetKey, 0u);
        if (maxStorageBytes > 0u)
        {
            pools.Add(new FamilyStoragePool(
                Symbol: StoragePoolSymbol,
                ElementType: U8Type,
                Count: maxStorageBytes,
                Align: effectiveAlign,
                MemoryDomain: null,
                IsDevicePool: false,
                FamilyName: Family.Name,
                CFamilyEnumMacro: CFamilyEnumMacro));
        }

        StorageLayoutBuilder.AppendMergedNamedDomainPools(
            pools,
            deviceList,
            MatchesFamily,
            baseSymbol: NamedDomainStorageBaseSymbol,
            elementType: U8Type,
            minPoolAlign: effectiveAlign,
            familyName: Family.Name,
            cFamilyEnumMacro: CFamilyEnumMacro);

        return pools;
    }
}
