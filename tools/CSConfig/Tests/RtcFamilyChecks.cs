#:project ../Config/CSConfig.Config.csproj
#:project ../Hardware/CSConfig.Hardware.csproj
#:project ../Codegen/CSConfig.Codegen.csproj
#:project ../Hosting/CSConfig.Hosting.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:project ../../../../modules/ST/soc/stm32/h7/host/Stm32H7Host.csproj
#:property PublishAot=false
using System.Runtime.CompilerServices;
using System.Text.Json;
using CSConfig.Hardware;
using CSConfig.NuttX;
using CSConfig.NuttX.Families;
using ST.STM32.STM32H7;
using ST.STM32.STM32H7.Host;
using ST.STM32.STM32H7.STM32H723;
using ST.STM32.STM32H7.STM32H743;

// ============================================================================
// 1. Registry Auto-Discovery, Metadata, TeardownOrder=28 & GetHashCode
// ============================================================================
{
    Assert(NuttXFamilyRegistry.IsSupported("rtc") &&
           NuttXFamilyRegistry.MapCFamilyEnumMacro("rtc") == "OS_FAMILY_RTC" &&
           !NuttXFamilyRegistry.IsSessionParked("rtc") &&
           NuttXFamilyRegistry.MapResetFunction("rtc") == "os_rtc_family_reset" &&
           NuttXFamilyRegistry.MapPostBootFunction("rtc") == "os_rtc_post_boot" &&
           NuttXFamilyRegistry.TryGetPackage(RtcFamily.Ref, out var pkg) &&
           ReferenceEquals(pkg, RtcFamily.Package) &&
           pkg.TeardownOrder == 28,
        "RtcFamily must be auto-discovered with OS_FAMILY_RTC, IsSessionParked=false, reset/post_boot hooks, and TeardownOrder=28.");

    Assert(RtcFamily.Ref.ConfigSymbol == "OS_RTC" &&
           RtcFamily.Ref.PublicHeader == "<nuttx/typed/rtc.h>" &&
           RtcFamily.Ref.StorageHeader == "<nuttx/typed/backend/rtc_storage.h>" &&
           RtcFamily.Ref.DeviceType.Name == "os_rtc_dev" &&
           RtcFamily.Ref.FamilyConfigType!.Name == "os_rtc_family_config_t",
        "RtcFamily.Ref metadata mismatch.");

    var orderedNames = NuttXFamilyRegistry.All.Select(p => p.Family.Name).ToList();
    int idxGpio = orderedNames.IndexOf("gpio");
    int idxI2c = orderedNames.IndexOf("i2c");
    int idxRtc = orderedNames.IndexOf("rtc");
    int idxBlock = orderedNames.IndexOf("block");
    Assert(idxGpio >= 0 && idxI2c > idxGpio && idxRtc > idxI2c && idxBlock > idxRtc,
        $"Expected gpio (10) < i2c (22) < rtc (28) < block (31), got [{string.Join(", ", orderedNames)}].");

    var rtcNode = new Rtc("rtc0", STM32H743XIH6.Chip.RTC);
    var rtcClone = rtcNode with { };
    Assert(rtcNode.GetHashCode() == RuntimeHelpers.GetHashCode(rtcNode) &&
           rtcClone.GetHashCode() == RuntimeHelpers.GetHashCode(rtcClone) &&
           !rtcNode.Equals(rtcClone),
        "Rtc (RtcNodeBase) must preserve reference-identity equality and GetHashCode.");
}

// ============================================================================
// 2. STM32H7 HSE_DIV Exact 1 Hz Solver (8 MHz, 25 MHz, Unsolvable Prime)
// ============================================================================
{
    Assert(Rtc.TrySolveHseDiv(8_000_000u, out uint div8, out uint clk8, out ushort a8, out ushort s8) &&
           div8 == 8u && clk8 == 1_000_000u && a8 == 124u && s8 == 7999u &&
           (clk8 == (uint)(a8 + 1u) * (uint)(s8 + 1u)),
        $"Expected 8 MHz HSE_DIV -> (8, 1 MHz, 124, 7999), got ({div8}, {clk8}, {a8}, {s8}).");

    Assert(Rtc.TrySolveHseDiv(25_000_000u, out uint div25, out uint clk25, out ushort a25, out ushort s25) &&
           div25 == 25u && clk25 == 1_000_000u && a25 == 124u && s25 == 7999u &&
           (clk25 == (uint)(a25 + 1u) * (uint)(s25 + 1u)),
        $"Expected 25 MHz HSE_DIV -> (25, 1 MHz, 124, 7999), got ({div25}, {clk25}, {a25}, {s25}).");

    Assert(!Rtc.TrySolveHseDiv(13_000_003u, out _, out _, out _, out _),
        "Unsolvable prime HSE frequency must fail HSE_DIV exact 1 Hz solver.");
    Assert(!Rtc.TrySolveHseDiv(0u, out _, out _, out _, out _),
        "Zero HSE frequency must fail HSE_DIV solver.");
}

// ============================================================================
// 3. Positive H743 Main Board (LSE + PosixClock.SyncFrom) + Gate 1 Derived
//    Board Fingerprint Invariance (switching wallclock target / omitting sync)
// ============================================================================
{
    var mainBoard = new H743RtcMainBoard();
    var derivedNoWc = new H743RtcDerivedNoWallClockBoard();
    var derivedAliasWc = new H743RtcDerivedAliasWallClockBoard();

    var profile = HardwareProfile.From(
        mainBoard,
        [
            (derivedNoWc, "devicetree/derived/no_wc.cs"),
            (derivedAliasWc, "devicetree/derived/alias_wc.cs")
        ]);

    var mainRtc = profile.MainPlatform.Devices.OfType<Rtc>().Single();
    Assert(mainRtc.EffectiveClockSource == Stm32H7RtcClockSource.Lse &&
           mainRtc.SyncWallClock &&
           RtcFamily.Package.DescribeDevice(mainRtc)!.EndsWith(", wallclock", StringComparison.Ordinal),
        "Main H743 RTC must auto-select LSE and show ', wallclock' suffix.");

    var temp = Directory.CreateTempSubdirectory("csconfig-rtc-gate1-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string genDir = Path.Combine(temp.FullName, "generated", "typed");
        string fwC = File.ReadAllText(Path.Combine(genDir, "typed_firmware.c"));
        string devH = File.ReadAllText(Path.Combine(genDir, "devices.h"));
        byte[] mainDtb = File.ReadAllBytes(Path.Combine(genDir, "board.dtb"));
        byte[] noWcDtb = File.ReadAllBytes(Path.Combine(genDir, "h743rtcderivednowallclockboard.dtb"));
        byte[] aliasWcDtb = File.ReadAllBytes(Path.Combine(genDir, "h743rtcderivedaliaswallclockboard.dtb"));

        Assert(fwC.Contains(".name = \"rtc\"", StringComparison.Ordinal) &&
               fwC.Contains("OS_FAMILY_RTC", StringComparison.Ordinal) &&
               fwC.Contains("os_rtc_family_reset", StringComparison.Ordinal) &&
               fwC.Contains("os_rtc_post_boot", StringComparison.Ordinal) &&
               fwC.Contains("g_os_rtc_devs[1u]", StringComparison.Ordinal) &&
               fwC.Contains("<nuttx/typed/backend/rtc_storage.h>", StringComparison.Ordinal) &&
               fwC.Contains("OS_FIELD(os_rtc_family_config_t, sync_wall_clock, BOOL)", StringComparison.Ordinal) &&
               !fwC.Contains("OS_FIELD(os_rtc_family_config_t, reserved", StringComparison.Ordinal),
            "typed_firmware.c missing expected OS_FAMILY_RTC emission or leaked reserved field.");

        Assert(devH.Contains("OS_ALIAS_RTC", StringComparison.Ordinal) &&
               devH.Contains("os_rtc_alias", StringComparison.Ordinal) &&
               devH.Contains("<nuttx/typed/rtc.h>", StringComparison.Ordinal),
            "devices.h missing expected OS_ALIAS_RTC declaration.");

        Assert(profile.ConfigRequirements.Any(r => r.Symbol == "OS_RTC" && r.Required) &&
               profile.ConfigRequirements.Any(r => r.Symbol == "STM32H7_RTC" && r.Required),
            "H743RtcMainBoard must require OS_RTC and STM32H7_RTC.");

        using var mainDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(mainDtb));
        using var noWcDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(noWcDtb));
        using var aliasWcDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(aliasWcDtb));

        string mainFp = mainDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        string noWcFp = noWcDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        string aliasWcFp = aliasWcDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        Assert(mainFp == noWcFp && mainFp == aliasWcFp,
            "Gate 1: Derived boards changing PosixClock.SyncFrom must preserve identical firmware-fingerprint.");

        var mainSyncVal = mainDoc.RootElement.GetProperty("root").GetProperty("nodes")
            .GetProperty("devices").GetProperty("nodes").GetProperty("rtc0").GetProperty("nodes")
            .GetProperty("family-config").GetProperty("properties")
            .GetProperty("sync_wall_clock").GetProperty("value").GetUInt32();
        var noWcSyncVal = noWcDoc.RootElement.GetProperty("root").GetProperty("nodes")
            .GetProperty("devices").GetProperty("nodes").GetProperty("rtc0").GetProperty("nodes")
            .GetProperty("family-config").GetProperty("properties")
            .GetProperty("sync_wall_clock").GetProperty("value").GetUInt32();
        var aliasSyncVal = aliasWcDoc.RootElement.GetProperty("root").GetProperty("nodes")
            .GetProperty("devices").GetProperty("nodes").GetProperty("rtc0").GetProperty("nodes")
            .GetProperty("family-config").GetProperty("properties")
            .GetProperty("sync_wall_clock").GetProperty("value").GetUInt32();

        Assert(mainSyncVal == 1u && noWcSyncVal == 0u && aliasSyncVal == 1u,
            $"DTB sync_wall_clock mismatch: main={mainSyncVal}, noWc={noWcSyncVal}, alias={aliasSyncVal}.");
    }
    finally
    {
        temp.Delete(recursive: true);
    }
}

// ============================================================================
// 4. Positive H723 Auto-LSI + HSE_DIV & AlsoSupport Pre-Reservation
// ============================================================================
{
    var lsiProfile = HardwareProfile.From(new H723RtcBoard(clockSource: null));
    var lsiRtc = lsiProfile.MainPlatform.Devices.OfType<Rtc>().Single();
    Assert(lsiRtc.EffectiveClockSource == Stm32H7RtcClockSource.Lsi,
        "H723 with HasLseCrystal=false must auto-derive ClockSource=Lsi.");

    var hseProfile = HardwareProfile.From(new H723RtcBoard(clockSource: Stm32H7RtcClockSource.HseDiv));
    var hseRtc = hseProfile.MainPlatform.Devices.OfType<Rtc>().Single();
    Assert(hseRtc.EffectiveClockSource == Stm32H7RtcClockSource.HseDiv,
        "H723 explicit ClockSource=HseDiv with 8 MHz HSE must validate cleanly.");

    var alsoSupportProfile = HardwareProfile.From(
        new AlsoSupportRtcMainBoard(),
        [(new AlsoSupportRtcDerivedBoard(), "devicetree/derived/with_rtc.cs")]);
    var cap = alsoSupportProfile.GetFamilyCapacity(RtcFamily.Ref);
    Assert(cap[RtcFamily.DevicesBudgetKey] == 1u &&
           alsoSupportProfile.ConfigRequirements.Any(r => r.Symbol == "OS_RTC" && r.Required) &&
           alsoSupportProfile.ConfigRequirements.Any(r => r.Symbol == "STM32H7_RTC" && r.Required),
        "AlsoSupport(Rtc.DriverRef) must reserve 1 RTC slot and require OS_RTC + STM32H7_RTC.");
}

// ============================================================================
// 5. Negative Gates: PosixClock.SyncFrom, Clock, Pin Conflict & Capacity
// ============================================================================
{
    // 5a. PosixClock.SyncFrom empty target
    ExpectOscfgError(
        () => HardwareProfile.From(new H723RtcBoard(chosen: new() { Policies = [PosixClock.SyncFrom("")] })),
        "OSCFG_TOPOLOGY",
        "must not be empty",
        "SyncFrom-Empty");

    // 5b. PosixClock.SyncFrom missing target
    ExpectOscfgError(
        () => HardwareProfile.From(new H723RtcBoard(chosen: new() { Policies = [PosixClock.SyncFrom("rtc99")] })),
        "OSCFG_TOPOLOGY",
        "was not found",
        "SyncFrom-NotFound");

    // 5c. PosixClock.SyncFrom duplicate policies
    ExpectOscfgError(
        () => HardwareProfile.From(new H723RtcBoard(chosen: new()
        {
            Policies = [PosixClock.SyncFrom("rtc0"), PosixClock.SyncFrom("rtc0")]
        })),
        "OSCFG_CONFIG_CONFLICT",
        "Multiple PosixClock.SyncFrom",
        "SyncFrom-Duplicate");

    // 5d. PosixClock.SyncFrom targeting non-RTC device
    ExpectOscfgError(
        () => HardwareProfile.From(new H723RtcWithLedBoard(chosen: new() { Policies = [PosixClock.SyncFrom("led0")] })),
        "OSCFG_TOPOLOGY",
        "is not an RTC device",
        "SyncFrom-WrongFamily");

    // 5e. PosixClock.SyncFrom ambiguous name vs alias
    ExpectOscfgError(
        () => HardwareProfile.From(new H723RtcWithLedBoard(
            aliases: [Alias.Bind("rtc0", "led0")],
            chosen: new() { Policies = [PosixClock.SyncFrom("rtc0")] })),
        "OSCFG_TOPOLOGY",
        "ambiguous",
        "SyncFrom-NameAliasAmbiguity");

    // 5f. LSE requested when HasLseCrystal == false
    ExpectOscfgError(
        () => HardwareProfile.From(new H723RtcBoard(clockSource: Stm32H7RtcClockSource.Lse)),
        "OSCFG_CLOCK_CONFLICT",
        "HasLseCrystal is false",
        "Lse-WithoutCrystal");

    // 5g. LSE PC14/PC15 pin conflict with GPIO on PC14
    ExpectOscfgError(
        () => HardwareProfile.From(new H743RtcPinConflictBoard()),
        "OSCFG_PIN_CONFLICT",
        "PC14",
        "Lse-PC14-Conflict");

    // 5h. RM0433 Pclk4Hz < 7 * rtcClkHz (HSI 64 MHz / CpuDiv=1 / AhbDiv=8 / Apb4Div=2 -> PCLK4=4 MHz < 7*1 MHz HSE_DIV!)
    ExpectOscfgError(
        () => HardwareProfile.From(new H723LowPclk4RtcBoard()),
        "OSCFG_CLOCK_CONFLICT",
        "7 * RTCCLK",
        "RM0433-Pclk4Ratio");

    // 5i. Unsolvable HSE_DIV frequency (13 MHz -> wait: 13_000_003 Hz)
    ExpectOscfgError(
        () => HardwareProfile.From(new H723UnsolvableHseRtcBoard()),
        "OSCFG_CLOCK_CONFLICT",
        "cannot solve exact 1 Hz HSE_DIV",
        "HseDiv-Unsolvable");

    // 5j. RtcFamily.Support / Capacity validation
    AssertThrows<ArgumentException>(
        () => RtcFamily.Support(Gpio.DriverRef),
        "Support-WrongFamily");
    AssertThrows<ArgumentOutOfRangeException>(
        () => RtcFamily.Support(Rtc.DriverRef, maxDevices: 0u),
        "Support-ZeroDevices");
    ExpectOscfgError(
        () => HardwareProfile.From(new H723RtcBoard(capacities: [RtcFamily.Max(devices: 0u)])),
        "OSCFG_CONFIG_MISSING",
        "cannot be less than",
        "Capacity-BelowMin");
}

Console.WriteLine("RtcFamilyChecks: ALL PASSED");

static void Assert(bool cond, string msg)
{
    if (!cond)
        throw new InvalidOperationException("RtcFamilyChecks failed: " + msg);
}

static void AssertThrows<TException>(Action action, string caseName) where TException : Exception
{
    try
    {
        action();
    }
    catch (TException)
    {
        return;
    }

    throw new InvalidOperationException($"[{caseName}] Expected {typeof(TException).Name}, but call succeeded.");
}

static void ExpectOscfgError(Action action, string expectedCategory, string expectedSubstring, string caseName)
{
    try
    {
        action();
    }
    catch (InvalidDataException ex)
    {
        Assert(ex.Message.Contains(expectedCategory, StringComparison.Ordinal),
            $"[{caseName}] Expected category '{expectedCategory}', got:\n{ex.Message}");
        Assert(ex.Message.Contains(expectedSubstring, StringComparison.OrdinalIgnoreCase),
            $"[{caseName}] Expected message containing '{expectedSubstring}', got:\n{ex.Message}");
        return;
    }

    throw new InvalidOperationException($"[{caseName}] Expected InvalidDataException ({expectedCategory}), but validation succeeded.");
}

// ============================================================================
// Test Board Fixtures
// ============================================================================

sealed class H743RtcMainBoard : BoardDefinition
{
    private static readonly PartSelection H743 = STM32H743XIH6.Chip;

    public override string Name => "test-h743-rtc-main";
    public override IChip Chip => H743;
    public override IClockPlan Clock { get; } = new H743ClockPlan
    {
        HseCrystalHz = 25_000_000,
        SupplyMode = H743SupplyMode.LdoOnly,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 5, Pll1N = 192, Pll1P = 2, Pll1Q = 4,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2,
        HasLseCrystal = true,
    };

    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Rtc("rtc0", H743.RTC)
    ];

    public override Aliases Aliases => [Alias.Optional("rtc", "rtc0")];
    public override Chosen Chosen => new() { Policies = [PosixClock.SyncFrom("rtc0")] };
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL) };
}

sealed class H743RtcDerivedNoWallClockBoard : DerivedBoard<H743RtcMainBoard>
{
    public override Chosen Chosen => new() { Policies = [] };
}

sealed class H743RtcDerivedAliasWallClockBoard : DerivedBoard<H743RtcMainBoard>
{
    public override Chosen Chosen => new() { Policies = [PosixClock.SyncFrom("rtc")] };
}

sealed class H743RtcPinConflictBoard : BoardDefinition
{
    private static readonly PartSelection H743 = STM32H743XIH6.Chip;

    public override IChip Chip => H743;
    public override IClockPlan Clock { get; } = new H743ClockPlan
    {
        HseCrystalHz = 25_000_000,
        SupplyMode = H743SupplyMode.LdoOnly,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 5, Pll1N = 192, Pll1P = 2, Pll1Q = 4,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2,
        HasLseCrystal = true,
    };

    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Rtc("rtc0", H743.RTC),
        Gpio.Led("bad_pc14", H743.PC14.ActiveLow())
    ];

    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL) };
}

sealed class H723RtcBoard(
    Stm32H7RtcClockSource? clockSource = null,
    Chosen? chosen = null,
    IReadOnlyList<FamilyCapacity>? capacities = null) : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;

    public override IChip Chip => H723;
    public override IClockPlan Clock { get; } = new H723ClockPlan
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2,
        HasLseCrystal = false,
    };

    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Rtc("rtc0", H723.RTC) { ClockSource = clockSource }
    ];

    public override Chosen Chosen => chosen ?? new();
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL),
        Capacity = capacities ?? []
    };
}

sealed class H723RtcWithLedBoard(
    Aliases? aliases = null,
    Chosen? chosen = null) : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;

    public override IChip Chip => H723;
    public override IClockPlan Clock { get; } = new H723ClockPlan
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2,
        HasLseCrystal = false,
    };

    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Rtc("rtc0", H723.RTC),
        Gpio.Led("led0", H723.PB0.ActiveHigh())
    ];

    public override Aliases Aliases => aliases ?? [];
    public override Chosen Chosen => chosen ?? new();
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL) };
}

sealed class H723LowPclk4RtcBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;

    public override IChip Chip => H723;
    public override IClockPlan Clock { get; } = new H723ClockPlan
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.Hsi,
        Pll1M = 32, Pll1N = 200, Pll1P = 2,
        SystemSource = SystemClockSource.Hsi,
        CpuDivider = 1, AhbDivider = 8,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2,
        HasLseCrystal = false,
    };

    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Rtc("rtc0", H723.RTC) { ClockSource = Stm32H7RtcClockSource.HseDiv }
    ];

    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL) };
}

sealed class H723UnsolvableHseRtcBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;

    public override IChip Chip => H723;
    public override IClockPlan Clock { get; } = new H723ClockPlan
    {
        HseCrystalHz = 13_000_003,
        Pll1Source = Pll1ClockSource.Hsi,
        Pll1M = 32, Pll1N = 200, Pll1P = 2,
        SystemSource = SystemClockSource.Hsi,
        CpuDivider = 1, AhbDivider = 1,
        Apb1Divider = 1, Apb2Divider = 1, Apb3Divider = 1, Apb4Divider = 1,
        HasLseCrystal = false,
    };

    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Rtc("rtc0", H723.RTC) { ClockSource = Stm32H7RtcClockSource.HseDiv }
    ];

    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL) };
}

sealed class AlsoSupportRtcMainBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;

    public override IChip Chip => H723;
    public override IClockPlan Clock { get; } = new H723ClockPlan
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2,
        HasLseCrystal = false,
    };

    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL),
        AlsoSupport = [RtcFamily.Support(Rtc.DriverRef, maxDevices: 1u)],
        OptionalAliases = [("rtc", RtcFamily.Ref)]
    };
}

sealed class AlsoSupportRtcDerivedBoard : DerivedBoard<AlsoSupportRtcMainBoard>
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;

    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Rtc("rtc0", H723.RTC)
    ];

    public override Aliases Aliases => [Alias.Bind("rtc", "rtc0")];
    public override Chosen Chosen => new() { Policies = [PosixClock.SyncFrom("rtc")] };
}
