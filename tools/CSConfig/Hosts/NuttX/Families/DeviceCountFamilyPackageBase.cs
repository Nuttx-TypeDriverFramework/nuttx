using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

/// <summary>
/// Shared <see cref="IFamilyPackage"/> base for device-count-only typed driver families.
/// Consolidates device usage aggregation, 64-bit saturating capacity merging, subset checking,
/// and device pool generation.
/// </summary>
public abstract class DeviceCountFamilyPackageBase : IFamilyPackage
{
    protected const string DefaultDevicesBudgetKey = "devices";

    public abstract FamilyRef Family { get; }

    public abstract string CFamilyEnumMacro { get; }

    protected abstract string DisplayName { get; }

    protected virtual string DevicePoolSymbol => $"g_os_{Family.Name}_devs";

    protected virtual string SubsetDeviceNoun => $"{DisplayName} device(s)";

    protected virtual string DeviceOverflowErrorCode => "OSCFG_VALUE_RANGE";

    public virtual bool IsSessionParked => false;

    public virtual bool SupportsConsole => false;

    public virtual string? ConsoleOpsSymbol => null;

    public virtual string? ConsoleOpsHeader => null;

    public virtual string? ResetFunction => null;

    public virtual string? PostBootFunction => null;

    public virtual string? PosixBridgePathFunction => null;

    public virtual string? PosixBridgePathHeader => null;

    public virtual int TeardownOrder => 50;

    public abstract string? DescribeDevice(IDeviceNode node);

    public virtual IReadOnlyList<IDeviceNode> CompilePlatformDevices(
        IReadOnlyList<IDeviceNode> devices,
        PlatformCompileContext compileCtx,
        ValidationContext ctx) =>
        devices;

    public virtual void ValidateBoard(IPlatform platform, ValidationContext ctx) { }

    protected bool MatchesFamily(FamilyRef? family) =>
        IsFamilyName(family, Family.Name);

    internal static bool IsFamilyName(FamilyRef? family, string familyName) =>
        family is not null && string.Equals(family.Name, familyName, StringComparison.OrdinalIgnoreCase);

    protected static ulong SaturatingAdd(ulong a, ulong b) =>
        a <= ulong.MaxValue - b ? a + b : ulong.MaxValue;

    protected static ulong SaturatingMul(ulong a, ulong b) =>
        a == 0UL || b == 0UL ? 0UL : (a <= ulong.MaxValue / b ? a * b : ulong.MaxValue);

    protected static ulong AlignUpSaturating(ulong value, ulong align)
    {
        if (align <= 1UL)
            return value;
        ulong rem = value % align;
        return rem == 0UL ? value : SaturatingAdd(value, align - rem);
    }

    protected ulong AggregateDeviceCount64(IEnumerable<IDeviceNode> devices)
    {
        ulong count = 0UL;
        foreach (var d in devices)
        {
            if (MatchesFamily(d.Family))
                count = SaturatingAdd(count, 1UL);
        }

        return count;
    }

    public virtual IReadOnlyDictionary<string, uint> AggregateUsage(IEnumerable<IDeviceNode> devices)
    {
        ArgumentNullException.ThrowIfNull(devices);
        ulong count64 = AggregateDeviceCount64(devices);

        return new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DefaultDevicesBudgetKey] = (uint)Math.Min(count64, uint.MaxValue)
        };
    }

    public virtual IReadOnlyDictionary<string, uint> MergeCapacity(
        IEnumerable<IDeviceNode> mainDevices,
        IEnumerable<DriverSupport> alsoSupport,
        IEnumerable<FamilyCapacity> explicitCapacities,
        ValidationContext ctx,
        SourceRef? defaultCapacitySource = null)
    {
        ArgumentNullException.ThrowIfNull(mainDevices);
        ArgumentNullException.ThrowIfNull(alsoSupport);
        ArgumentNullException.ThrowIfNull(explicitCapacities);
        ArgumentNullException.ThrowIfNull(ctx);

        var defaultSrc = defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
        ulong minDevices64 = AggregateDeviceCount64(mainDevices);

        foreach (var sup in alsoSupport)
        {
            if (!MatchesFamily(sup.Driver.Family))
                continue;

            var supSrc = sup.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.AlsoSupport");
            ulong supDevices64 = ValidateAlsoSupportDevices(sup, supSrc, ctx, storageKey: null);
            minDevices64 = SaturatingAdd(minDevices64, supDevices64);
        }

        if (minDevices64 > uint.MaxValue)
        {
            ctx.Error(defaultSrc, DeviceOverflowErrorCode,
                $"Total {DisplayName} devices requirement ({minDevices64}) exceeds 32-bit firmware capacity limit ({uint.MaxValue}).");
            minDevices64 = uint.MaxValue;
        }

        uint minDevices = (uint)minDevices64;
        uint finalDevices = minDevices;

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
                else
                {
                    ctx.Error(src, "OSCFG_CONFIG_MISSING",
                        $"Unknown {DisplayName} capacity budget key '{key}'. Expected '{DefaultDevicesBudgetKey}'.");
                }
            }
        }

        return new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DefaultDevicesBudgetKey] = finalDevices
        };
    }

    public virtual IReadOnlyDictionary<string, uint> MergeCapacity(
        IEnumerable<IDeviceNode> mainDevices,
        IEnumerable<DriverSupport> alsoSupport,
        IEnumerable<FamilyCapacity> explicitCapacities,
        ValidationContext ctx,
        SourceRef? defaultCapacitySource,
        uint cacheLineBytes) =>
        MergeCapacity(mainDevices, alsoSupport, explicitCapacities, ctx, defaultCapacitySource);

    public virtual bool CheckSubset(
        IEnumerable<IDeviceNode> boardDevices,
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        ValidationContext ctx,
        SourceRef boardSource)
    {
        ArgumentNullException.ThrowIfNull(boardDevices);
        ArgumentNullException.ThrowIfNull(firmwareCapacity);
        ArgumentNullException.ThrowIfNull(ctx);
        ArgumentNullException.ThrowIfNull(boardSource);

        ulong used = AggregateDeviceCount64(boardDevices);
        uint max = firmwareCapacity.GetValueOrDefault(DefaultDevicesBudgetKey, 0u);
        if (used > max)
        {
            ctx.Error(boardSource, "OSCFG_CONFIG_MISSING",
                $"Board uses {used} {SubsetDeviceNoun}, exceeding firmware capacity ({max}).");
            return false;
        }

        return true;
    }

    public virtual bool CheckSubset(
        IEnumerable<IDeviceNode> boardDevices,
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        ValidationContext ctx,
        SourceRef boardSource,
        uint cacheLineBytes) =>
        CheckSubset(boardDevices, firmwareCapacity, ctx, boardSource);

    public virtual IReadOnlyList<FamilyStoragePool> BuildStoragePools(
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        IEnumerable<IDeviceNode> devices)
    {
        ArgumentNullException.ThrowIfNull(firmwareCapacity);
        ArgumentNullException.ThrowIfNull(devices);

        uint maxDevices = firmwareCapacity.GetValueOrDefault(DefaultDevicesBudgetKey, 0u);
        if (maxDevices == 0u)
            return [];

        return [BuildDevicePool(maxDevices, devices)];
    }

    public virtual IReadOnlyList<FamilyStoragePool> BuildStoragePools(
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        IEnumerable<IDeviceNode> devices,
        uint cacheLineBytes) =>
        BuildStoragePools(firmwareCapacity, devices);

    protected FamilyStoragePool BuildDevicePool(uint maxDevices, IEnumerable<IDeviceNode> devices)
    {
        var devType = devices.FirstOrDefault(d => MatchesFamily(d.Family))?.Family.DeviceType ?? Family.DeviceType;
        return new FamilyStoragePool(
            Symbol: DevicePoolSymbol,
            ElementType: devType,
            Count: maxDevices,
            IsDevicePool: true,
            FamilyName: Family.Name,
            CFamilyEnumMacro: CFamilyEnumMacro);
    }

    protected ulong ValidateAlsoSupportDevices(
        DriverSupport sup,
        SourceRef supSrc,
        ValidationContext ctx,
        string? storageKey)
    {
        if (sup.MaxDevices == 0u)
        {
            ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                $"{DisplayName} Firmware.AlsoSupport MaxDevices for driver '{sup.Driver.Symbol}' must be greater than 0.");
        }

        ulong supDevices64 = sup.MaxDevices;
        if (sup.Budgets is not null)
        {
            foreach (var (key, value) in sup.Budgets)
            {
                if (key == DefaultDevicesBudgetKey)
                {
                    if (value != sup.MaxDevices)
                    {
                        ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                            $"{DisplayName} Firmware.AlsoSupport devices budget ({value}) must match MaxDevices ({sup.MaxDevices}).");
                    }
                    supDevices64 = Math.Max(supDevices64, value);
                }
                else if (storageKey is null || key != storageKey)
                {
                    string expected = storageKey is null
                        ? $"'{DefaultDevicesBudgetKey}'"
                        : $"'{DefaultDevicesBudgetKey}' or '{storageKey}'";
                    ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                        $"Unknown {DisplayName} AlsoSupport budget key '{key}'. Expected {expected}.");
                }
            }
        }

        return supDevices64;
    }
}
