using System.Globalization;
using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public sealed record WallClockSyncPolicy(
    string Target,
    SourceRef? Source = null) : IChosenPolicy;

public static class PosixClock
{
    /// <summary>
    /// Binds a typed RTC device as the NuttX POSIX <c>CLOCK_REALTIME</c> wall-clock source.
    /// <paramref name="target"/> accepts either a device name (e.g. "rtc0") or board alias (e.g. "rtc").
    /// </summary>
    public static WallClockSyncPolicy SyncFrom(
        string target,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "") =>
        new(target, new SourceRef(file, member));
}

public interface IRtcNode : IDeviceNode
{
    bool SyncWallClock { get; }
    string? ClockSummary { get; }
}

public sealed class RtcFamily : IFamilyPackage
{
    public const string FamilyKind = "rtc";
    public const string DevicesBudgetKey = "devices";

    private const string RtcPublicHeader = "<nuttx/typed/rtc.h>";
    private const string RtcBackendHeader = "<nuttx/typed/backend/rtc.h>";
    private const string RtcStorageHeader = "<nuttx/typed/backend/rtc_storage.h>";

    private static readonly CType FamilyConfigStructType =
        new("os_rtc_family_config_t", RtcBackendHeader);

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("sync_wall_clock", new CBool(false))
        ]);

    public static FamilyRef Ref { get; } = new(
        Name: FamilyKind,
        ConfigSymbol: "OS_RTC",
        DeviceType: new CType("os_rtc_dev", RtcStorageHeader),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: RtcPublicHeader,
        StorageHeader: RtcStorageHeader,
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static RtcFamily Package { get; } = new();

    private RtcFamily() { }

    public FamilyRef Family => Ref;

    public string CFamilyEnumMacro => "OS_FAMILY_RTC";

    public bool IsSessionParked => false;

    public string? ResetFunction => "os_rtc_family_reset";

    public string? PostBootFunction => "os_rtc_post_boot";

    public int TeardownOrder => 28;

    public string? DescribeDevice(IDeviceNode node)
    {
        if (node is not IRtcNode rtc)
            return null;

        string baseSummary = string.IsNullOrWhiteSpace(rtc.ClockSummary)
            ? "rtc"
            : rtc.ClockSummary;
        string wcSuffix = rtc.SyncWallClock ? ", wallclock" : string.Empty;
        return string.Create(CultureInfo.InvariantCulture, $"{baseSummary}{wcSuffix}");
    }

    public static DriverSupport Support(
        DriverRef driver,
        uint maxDevices = 1,
        IReadOnlyList<string>? extraConfigSymbols = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        ArgumentNullException.ThrowIfNull(driver);
        if (!IsRtcFamily(driver.Family))
        {
            throw new ArgumentException(
                $"Driver '{driver.Symbol}' belongs to family '{driver.Family.Name}', expected '{Ref.Name}'.",
                nameof(driver));
        }

        if (maxDevices == 0u)
        {
            throw new ArgumentOutOfRangeException(
                nameof(maxDevices),
                maxDevices,
                "OSCFG_CONFIG_MISSING: RTC DriverSupport maxDevices must be greater than 0.");
        }

        var budgets = new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = maxDevices
        };

        return new DriverSupport(
            driver,
            maxDevices,
            budgets,
            extraConfigSymbols,
            new SourceRef(file, member));
    }

    public static FamilyCapacity Max(
        uint? devices = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        var limits = new Dictionary<string, uint>(StringComparer.Ordinal);
        if (devices is uint d)
            limits[DevicesBudgetKey] = d;
        return new FamilyCapacity(Ref, limits, new SourceRef(file, member));
    }

    public IReadOnlyDictionary<string, uint> AggregateUsage(IEnumerable<IDeviceNode> devices)
    {
        ArgumentNullException.ThrowIfNull(devices);
        ulong count64 = AggregateUsage64(devices);

        return new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = (uint)Math.Min(count64, uint.MaxValue)
        };
    }

    private static ulong AggregateUsage64(IEnumerable<IDeviceNode> devices)
    {
        ulong count = 0UL;
        foreach (var device in devices)
        {
            if (IsRtcFamily(device.Family))
                count = SaturatingAdd(count, 1UL);
        }

        return count;
    }

    public IReadOnlyDictionary<string, uint> MergeCapacity(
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
        ulong minDevices64 = AggregateUsage64(mainDevices);

        foreach (var sup in alsoSupport)
        {
            if (!IsRtcFamily(sup.Driver.Family))
                continue;

            var supSrc = sup.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.AlsoSupport");
            if (sup.MaxDevices == 0u)
            {
                ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                    $"RTC Firmware.AlsoSupport MaxDevices for driver '{sup.Driver.Symbol}' must be greater than 0.");
            }

            ulong supDevices64 = sup.MaxDevices;
            if (sup.Budgets is not null && sup.Budgets.TryGetValue(DevicesBudgetKey, out uint explicitSupDevs))
            {
                if (explicitSupDevs != sup.MaxDevices)
                {
                    ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                        $"RTC Firmware.AlsoSupport devices budget ({explicitSupDevs}) must match MaxDevices ({sup.MaxDevices}).");
                }
                supDevices64 = Math.Max(supDevices64, explicitSupDevs);
            }

            minDevices64 = SaturatingAdd(minDevices64, supDevices64);

            if (sup.Budgets is not null)
            {
                foreach (var key in sup.Budgets.Keys)
                {
                    if (key != DevicesBudgetKey)
                    {
                        ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                            $"Unknown RTC AlsoSupport budget key '{key}'. Expected '{DevicesBudgetKey}'.");
                    }
                }
            }
        }

        if (minDevices64 > uint.MaxValue)
        {
            ctx.Error(defaultSrc, "OSCFG_VALUE_RANGE",
                $"Total RTC devices requirement ({minDevices64}) exceeds 32-bit firmware capacity limit ({uint.MaxValue}).");
            minDevices64 = uint.MaxValue;
        }

        uint minDevices = (uint)minDevices64;
        uint finalDevices = minDevices;

        foreach (var cap in explicitCapacities)
        {
            if (!IsRtcFamily(cap.Family) || cap.Limits is null)
                continue;

            var src = cap.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
            foreach (var (key, value) in cap.Limits)
            {
                if (key == DevicesBudgetKey)
                {
                    if (value < minDevices)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"RTC Firmware.Capacity devices ({value}) cannot be less than main board + AlsoSupport requirement ({minDevices}).");
                    }
                    else
                    {
                        finalDevices = Math.Max(finalDevices, value);
                    }
                }
                else
                {
                    ctx.Error(src, "OSCFG_CONFIG_MISSING",
                        $"Unknown RTC capacity budget key '{key}'. Expected '{DevicesBudgetKey}'.");
                }
            }
        }

        return new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = finalDevices
        };
    }

    public bool CheckSubset(
        IEnumerable<IDeviceNode> boardDevices,
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        ValidationContext ctx,
        SourceRef boardSource)
    {
        ArgumentNullException.ThrowIfNull(boardDevices);
        ArgumentNullException.ThrowIfNull(firmwareCapacity);
        ArgumentNullException.ThrowIfNull(ctx);
        ArgumentNullException.ThrowIfNull(boardSource);

        ulong usedDevices64 = AggregateUsage64(boardDevices);
        uint maxDevices = firmwareCapacity.GetValueOrDefault(DevicesBudgetKey, 0u);
        if (usedDevices64 > maxDevices)
        {
            ctx.Error(boardSource, "OSCFG_CONFIG_MISSING",
                $"Board uses {usedDevices64} RTC device(s), exceeding firmware capacity ({maxDevices}).");
            return false;
        }

        return true;
    }

    public IReadOnlyList<FamilyStoragePool> BuildStoragePools(
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        IEnumerable<IDeviceNode> devices)
    {
        ArgumentNullException.ThrowIfNull(firmwareCapacity);
        ArgumentNullException.ThrowIfNull(devices);

        var pools = new List<FamilyStoragePool>();
        uint maxDevices = firmwareCapacity.GetValueOrDefault(DevicesBudgetKey, 0u);
        if (maxDevices == 0u)
            return pools;

        var devType = devices.FirstOrDefault(d => IsRtcFamily(d.Family))?.Family.DeviceType ?? Ref.DeviceType;
        pools.Add(new FamilyStoragePool(
            Symbol: "g_os_rtc_devs",
            ElementType: devType,
            Count: maxDevices,
            IsDevicePool: true,
            FamilyName: Ref.Name,
            CFamilyEnumMacro: CFamilyEnumMacro));

        return pools;
    }

    public IReadOnlyList<IDeviceNode> CompilePlatformDevices(
        IReadOnlyList<IDeviceNode> devices,
        PlatformCompileContext compileCtx,
        ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(devices);
        ArgumentNullException.ThrowIfNull(compileCtx);
        ArgumentNullException.ThrowIfNull(ctx);

        var policies = compileCtx.Chosen.Policies;
        if (policies is null || policies.Count == 0)
            return devices;

        var syncPolicies = new List<WallClockSyncPolicy>();
        foreach (var policy in policies)
        {
            if (policy is WallClockSyncPolicy syncPolicy)
                syncPolicies.Add(syncPolicy);
        }

        if (syncPolicies.Count == 0)
            return devices;

        var indexByName = new Dictionary<string, int>(StringComparer.Ordinal);
        var ambiguousNames = new HashSet<string>(StringComparer.Ordinal);
        for (int i = 0; i < devices.Count; i++)
        {
            if (devices[i]?.Name is { Length: > 0 } devName && !indexByName.TryAdd(devName, i))
                ambiguousNames.Add(devName);
        }

        var aliasToTarget = new Dictionary<string, string>(StringComparer.Ordinal);
        var ambiguousAliases = new HashSet<string>(StringComparer.Ordinal);
        foreach (var e in compileCtx.Aliases)
        {
            if (e is null || string.IsNullOrEmpty(e.Name) || e.Target is null)
                continue;
            if (!aliasToTarget.TryAdd(e.Name, e.Target))
                ambiguousAliases.Add(e.Name);
        }

        var boardRtcCtx = new ValidationContext();
        var result = devices.ToArray();
        var fallbackSrc = new SourceRef(compileCtx.BoardSourceFile, nameof(BoardDefinition.Chosen));
        var pathCmp = OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal;
        int? boundIndex = null;
        string? boundName = null;

        foreach (var policy in syncPolicies)
        {
            compileCtx.MarkPolicyHandled(policy);

            SourceRef diagSrc;
            if (policy.Source is null || string.IsNullOrWhiteSpace(policy.Source.File))
            {
                diagSrc = fallbackSrc;
            }
            else
            {
                var normalized = DiagnosticFormatter.NormalizeSourceRef(policy.Source, compileCtx.SourceRootDirectory);
                if (compileCtx.IsDerived && !string.Equals(normalized.File, compileCtx.BoardSourceFile, pathCmp))
                    diagSrc = fallbackSrc;
                else
                    diagSrc = normalized;
            }

            if (string.IsNullOrWhiteSpace(policy.Target))
            {
                boardRtcCtx.Error(diagSrc, "OSCFG_TOPOLOGY",
                    $"PosixClock.SyncFrom target on board '{compileCtx.BoardName}' must not be empty.");
                continue;
            }

            if (boundIndex.HasValue)
            {
                boardRtcCtx.Error(diagSrc, "OSCFG_CONFIG_CONFLICT",
                    $"Multiple PosixClock.SyncFrom policies declared on board '{compileCtx.BoardName}' (already bound to '{boundName}'). Only one RTC may sync CLOCK_REALTIME.");
                continue;
            }

            string target = policy.Target;
            if (ambiguousNames.Contains(target))
            {
                boardRtcCtx.Error(diagSrc, "OSCFG_TOPOLOGY",
                    $"PosixClock.SyncFrom target '{target}' is ambiguous (duplicate device name) on board '{compileCtx.BoardName}'.");
                continue;
            }

            if (ambiguousAliases.Contains(target))
            {
                boardRtcCtx.Error(diagSrc, "OSCFG_TOPOLOGY",
                    $"PosixClock.SyncFrom target '{target}' is ambiguous (duplicate alias) on board '{compileCtx.BoardName}'.");
                continue;
            }

            bool hasName = indexByName.TryGetValue(target, out int nameIdx);
            bool hasAlias = aliasToTarget.TryGetValue(target, out string? aliasTarget);
            if (hasName && hasAlias && !string.Equals(aliasTarget, devices[nameIdx].Name, StringComparison.Ordinal))
            {
                boardRtcCtx.Error(diagSrc, "OSCFG_TOPOLOGY",
                    $"PosixClock.SyncFrom target '{target}' is ambiguous on board '{compileCtx.BoardName}': matches both device '{devices[nameIdx].Name}' and alias '{target}' -> '{aliasTarget}'.");
                continue;
            }

            int targetIndex;
            if (hasName)
            {
                targetIndex = nameIdx;
            }
            else if (hasAlias)
            {
                if (ambiguousNames.Contains(aliasTarget!))
                {
                    boardRtcCtx.Error(diagSrc, "OSCFG_TOPOLOGY",
                        $"PosixClock.SyncFrom alias '{target}' resolves to ambiguous device name '{aliasTarget}' on board '{compileCtx.BoardName}'.");
                    continue;
                }
                if (!indexByName.TryGetValue(aliasTarget!, out targetIndex))
                {
                    string hint = compileCtx.IsDerived
                        ? " If this derived board intentionally removes the device, override Chosen to update Policies."
                        : string.Empty;
                    boardRtcCtx.Error(diagSrc, "OSCFG_TOPOLOGY",
                        $"PosixClock.SyncFrom target '{target}' was not found on board '{compileCtx.BoardName}'.{hint}");
                    continue;
                }
            }
            else
            {
                string hint = compileCtx.IsDerived
                    ? " If this derived board intentionally removes the device, override Chosen to update Policies."
                    : string.Empty;
                boardRtcCtx.Error(diagSrc, "OSCFG_TOPOLOGY",
                    $"PosixClock.SyncFrom target '{target}' was not found on board '{compileCtx.BoardName}'.{hint}");
                continue;
            }

            if (result[targetIndex] is not RtcNodeBase rtcDev)
            {
                boardRtcCtx.Error(diagSrc, "OSCFG_TOPOLOGY",
                    $"PosixClock.SyncFrom target '{target}' (device '{result[targetIndex].Name}', family '{result[targetIndex].Family.Name}') is not an RTC device.");
                continue;
            }

            var updated = rtcDev.WithCompiledSyncWallClock(true);
            compileCtx.RecordReplacement(rtcDev, updated);
            result[targetIndex] = updated;
            boundIndex = targetIndex;
            boundName = rtcDev.Name;
        }

        foreach (var d in boardRtcCtx.Diagnostics)
        {
            if (d.Severity == DiagnosticSeverity.Error)
                ctx.Error(d.Source, d.Category, d.Description);
            else
                ctx.Warning(d.Source, d.Category, d.Description);
        }

        return result;
    }

    public static bool IsRtcFamily(FamilyRef? f) =>
        f is not null && string.Equals(f.Name, FamilyKind, StringComparison.OrdinalIgnoreCase);

    private static ulong SaturatingAdd(ulong a, ulong b) =>
        b > ulong.MaxValue - a ? ulong.MaxValue : a + b;
}

public abstract record RtcNodeBase : DeviceNode, IRtcNode, IBindableDeviceNode
{
    protected RtcNodeBase(
        string name,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, callerFile, callerMember, source)
    {
    }

    public override FamilyRef Family => RtcFamily.Ref;

    internal bool CompiledSyncWallClock { get; init; }

    public bool SyncWallClock => CompiledSyncWallClock;

    public virtual string? ClockSummary => null;

    internal RtcNodeBase WithCompiledSyncWallClock(bool sync) =>
        this with { CompiledSyncWallClock = sync };

    public override CValue FamilyConfig => new CStruct(
        RtcFamily.Ref.FamilyConfigType!,
        [
            new CField("sync_wall_clock", new CBool(CompiledSyncWallClock))
        ]);

    public virtual IDeviceNode Bind(NodeBindContext ctx) =>
        ctx.IsRemapOnly ? this with { } : this with { CompiledSyncWallClock = false };

    public override void Validate(ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(ctx);

        FamilyDmaValidation.ValidateStandaloneDeviceName(ctx, Source, Name);
    }

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}
