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

public sealed class RtcFamily : DeviceCountFamilyPackageBase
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

    public override FamilyRef Family => Ref;

    public override string CFamilyEnumMacro => "OS_FAMILY_RTC";

    protected override string DisplayName => "RTC";

    public override bool IsSessionParked => false;

    public override string? ResetFunction => "os_rtc_family_reset";

    public override string? PostBootFunction => "os_rtc_post_boot";

    public override int TeardownOrder => 28;

    public override string? DescribeDevice(IDeviceNode node)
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

    public override IReadOnlyList<IDeviceNode> CompilePlatformDevices(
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

        var resolver = new ChosenPolicyTargetResolver(devices, compileCtx);
        var boardRtcCtx = new ValidationContext();
        var result = devices.ToArray();
        int? boundIndex = null;
        string? boundName = null;

        foreach (var policy in syncPolicies)
        {
            compileCtx.MarkPolicyHandled(policy);
            var diagSrc = resolver.ResolveSource(policy.Source);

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

            if (!resolver.TryResolveTarget(policy.Target, diagSrc, "PosixClock.SyncFrom", boardRtcCtx, out int targetIndex))
                continue;

            if (result[targetIndex] is not RtcNodeBase rtcDev)
            {
                boardRtcCtx.Error(diagSrc, "OSCFG_TOPOLOGY",
                    $"PosixClock.SyncFrom target '{policy.Target}' (device '{result[targetIndex].Name}', family '{result[targetIndex].Family.Name}') is not an RTC device.");
                continue;
            }

            var updated = rtcDev.WithCompiledSyncWallClock(true);
            compileCtx.RecordReplacement(rtcDev, updated);
            result[targetIndex] = updated;
            boundIndex = targetIndex;
            boundName = rtcDev.Name;
        }

        ChosenPolicyTargetResolver.CopyDiagnostics(boardRtcCtx, ctx);

        return result;
    }

    public static bool IsRtcFamily(FamilyRef? f) =>
        IsFamilyName(f, FamilyKind);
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
