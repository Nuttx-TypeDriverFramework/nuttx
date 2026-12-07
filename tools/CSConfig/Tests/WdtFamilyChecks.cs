#:project ../Config/CSConfig.Config.csproj
#:project ../Hardware/CSConfig.Hardware.csproj
#:project ../Codegen/CSConfig.Codegen.csproj
#:project ../Hosting/CSConfig.Hosting.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:property PublishAot=false
using System.Runtime.CompilerServices;
using System.Text.Json;
using CSConfig.Hardware;
using CSConfig.NuttX;
using CSConfig.NuttX.Families;

// 1. Reflection discovery, SSOT metadata, and TeardownOrder == 52 (after gfx2d == 45)
{
    Assert(NuttXFamilyRegistry.IsSupported("wdt") &&
           NuttXFamilyRegistry.MapCFamilyEnumMacro("wdt") == "OS_FAMILY_WDT" &&
           NuttXFamilyRegistry.IsSessionParked("wdt") &&
           NuttXFamilyRegistry.MapResetFunction("wdt") == "os_wdt_family_reset" &&
           NuttXFamilyRegistry.TryGetPackage(WdtFamily.Ref, out var pkg) &&
           ReferenceEquals(pkg, WdtFamily.Package) &&
           pkg.TeardownOrder == 52,
        "WdtFamily must be auto-discovered with OS_FAMILY_WDT, SessionParked=true, os_wdt_family_reset, and TeardownOrder=52.");

    Assert(WdtFamily.Ref.ConfigSymbol == "OS_WDT" &&
           WdtFamily.Ref.PublicHeader == "<nuttx/typed/wdt.h>" &&
           WdtFamily.Ref.StorageHeader == "<nuttx/typed/backend/wdt_storage.h>" &&
           WdtFamily.Ref.DeviceType.Name == "os_wdt_dev",
        "WdtFamily.Ref metadata mismatch.");

    var orderedNames = NuttXFamilyRegistry.All.Select(p => p.Family.Name).ToList();
    int idxGfx2d = orderedNames.IndexOf("gfx2d");
    int idxWdt = orderedNames.IndexOf("wdt");
    Assert(idxGfx2d >= 0 && idxWdt > idxGfx2d,
        $"Expected gfx2d (45) < wdt (52), got [{string.Join(", ", orderedNames)}].");

    var node = new FakeWdtNode("wdt0");
    Assert(!typeof(IDmaTransportNode).IsAssignableFrom(node.GetType()) &&
           node.Level == InitLevel.Bus &&
           WdtFamily.Package.DescribeDevice(node) == "hardware watchdog" &&
           WdtFamily.Package.DescribeDevice(new FakeNonWdtNode("pwm0")) is null,
        "WdtNodeBase defaults, non-DMA contract, or DescribeDevice mismatch.");
}

// 2. Kernel CSConfig.cs & Kconfig menu contract
{
    string repoRoot = ResolveRepoRoot();
    string wdtCsConfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "wdt", "CSConfig.cs"));
    string wdtKconfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "wdt", "Kconfig"));
    string typedCsConfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "CSConfig.cs"));
    string typedKconfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "Kconfig"));

    Assert(wdtCsConfig.Contains("\"OS_WDT\"", StringComparison.Ordinal) &&
           wdtKconfig.Contains("config OS_WDT", StringComparison.Ordinal),
        "nuttx/drivers/typed/wdt/{CSConfig.cs,Kconfig} must declare OS_WDT.");

    Assert(typedCsConfig.Contains("Nuttx.Drivers.Typed.Wdt.WdtMenu", StringComparison.Ordinal) &&
           typedKconfig.Contains("source \"drivers/typed/wdt/Kconfig\"", StringComparison.Ordinal),
        "nuttx/drivers/typed/{CSConfig.cs,Kconfig} must include wdt menu.");
}

// 3. Positive dual-watchdog board + derived board omitting optional wwdt (fingerprint invariance)
{
    var mainBoard = new DualWdtMainBoard();
    var derivedSingle = new SingleWdtDerivedBoard();
    var profile = HardwareProfile.From(mainBoard, [(derivedSingle, "devicetree/derived/single_wdt.cs")]);

    var temp = Directory.CreateTempSubdirectory("csconfig-wdt-dual-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string genDir = Path.Combine(temp.FullName, "generated", "typed");
        string fwC = File.ReadAllText(Path.Combine(genDir, "typed_firmware.c"));
        string devH = File.ReadAllText(Path.Combine(genDir, "devices.h"));
        byte[] mainDtb = File.ReadAllBytes(Path.Combine(genDir, "board.dtb"));
        byte[] derivedDtb = File.ReadAllBytes(Path.Combine(genDir, "singlewdtderivedboard.dtb"));

        Assert(fwC.Contains(".name = \"wdt\"", StringComparison.Ordinal) &&
               fwC.Contains("OS_FAMILY_WDT", StringComparison.Ordinal) &&
               fwC.Contains("OS_FAMILY_FLAG_SESSION_PARKED", StringComparison.Ordinal) &&
               fwC.Contains("os_wdt_family_reset", StringComparison.Ordinal) &&
               fwC.Contains("g_os_wdt_devs[2u]", StringComparison.Ordinal) &&
               fwC.Contains("<nuttx/typed/backend/wdt_storage.h>", StringComparison.Ordinal) &&
               fwC.Contains("OS_FIELD(os_wdt_family_config_t, flags, U32)", StringComparison.Ordinal),
            "typed_firmware.c missing expected OS_FAMILY_WDT emission.");

        Assert(devH.Contains("OS_ALIAS_WDT", StringComparison.Ordinal) &&
               devH.Contains("OS_ALIAS_WWDT", StringComparison.Ordinal) &&
               devH.Contains("os_wdt_alias", StringComparison.Ordinal) &&
               devH.Contains("<nuttx/typed/wdt.h>", StringComparison.Ordinal),
            "devices.h missing expected OS_ALIAS_WDT / OS_ALIAS_WWDT declarations.");

        Assert(profile.ConfigRequirements.Any(r => r.Symbol == "OS_WDT" && r.Required) &&
               !profile.ConfigRequirements.Any(r => r.Symbol == "OS_DMA" && r.Required),
            "WDT board must require OS_WDT without pulling in OS_DMA.");

        using var mainDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(mainDtb));
        using var derivedDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(derivedDtb));
        string mainFp = mainDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        string derivedFp = derivedDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        Assert(mainFp == derivedFp, "Main and derived DTBs must share exact firmware-fingerprint.");

        var famProps = mainDoc.RootElement.GetProperty("root").GetProperty("nodes")
            .GetProperty("devices").GetProperty("nodes").GetProperty("iwdg0")
            .GetProperty("nodes").GetProperty("family-config").GetProperty("properties");
        Assert(famProps.GetProperty("flags").GetProperty("type").GetString() == "u32" &&
               famProps.GetProperty("flags").GetProperty("value").GetUInt32() == 0u,
            "iwdg0 DTB family-config.flags must decode to u32 0.");
    }
    finally
    {
        temp.Delete(recursive: true);
    }
}

// 4. Positive AlsoSupport pre-reservation (no wdt on main board, enabled on derived board)
{
    var profile = HardwareProfile.From(
        new AlsoSupportWdtMainBoard(),
        [(new AlsoSupportWdtDerivedBoard(), "devicetree/derived/with_wdt.cs")]);

    var temp = Directory.CreateTempSubdirectory("csconfig-wdt-alsosupport-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string fwC = File.ReadAllText(Path.Combine(temp.FullName, "generated", "typed", "typed_firmware.c"));
        Assert(fwC.Contains("g_os_wdt_devs[1u]", StringComparison.Ordinal) &&
               profile.ConfigRequirements.Any(r => r.Symbol == "OS_WDT" && r.Required),
            "AlsoSupport must reserve g_os_wdt_devs[1u] and require OS_WDT.");
    }
    finally
    {
        temp.Delete(recursive: true);
    }
}

// 5. Negative gates
{
    // 5a. WdtFamily.Support rejects wrong family driver
    AssertThrows<ArgumentException>(
        () => WdtFamily.Support(FakeNonWdtNode.PwmDriver),
        "SupportWrongFamily");

    // 5b. WdtFamily.Support rejects maxDevices == 0
    AssertThrows<ArgumentOutOfRangeException>(
        () => WdtFamily.Support(FakeWdtNode.WdtDriver, maxDevices: 0),
        "SupportZeroDevices");

    // 5c. MergeCapacity rejects AlsoSupport MaxDevices == 0 and uint32 overflow
    {
        var ctx = new ValidationContext();
        var zeroSup = new DriverSupport(FakeWdtNode.WdtDriver, 0u);
        WdtFamily.Package.MergeCapacity([], [zeroSup], [], ctx);
        Assert(ctx.Errors.Any(e => e.Category == "OSCFG_CONFIG_MISSING"),
            "MergeCapacity must reject AlsoSupport with MaxDevices == 0.");
    }
    {
        var ctx = new ValidationContext();
        var hugeSup1 = new DriverSupport(FakeWdtNode.WdtDriver, uint.MaxValue);
        var hugeSup2 = new DriverSupport(FakeWdtNode.WdtDriver, 1u);
        WdtFamily.Package.MergeCapacity([], [hugeSup1, hugeSup2], [], ctx);
        Assert(ctx.Errors.Any(e => e.Category == "OSCFG_VALUE_RANGE"),
            "MergeCapacity must guard uint32 overflow.");
    }

    // 5d. Non-zero reserved flags
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomWdtBoard([new FakeWdtNode("wdt0", flags: 1u)])),
        "OSCFG_VALUE_RANGE",
        "reserved flags",
        "NonZeroFlags");

    // 5e. Explicit capacity smaller than main board usage
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomWdtBoard(
            [new FakeWdtNode("wdt0", instanceId: 0u), new FakeWdtNode("wdt1", instanceId: 1u)],
            capacities: [WdtFamily.Max(devices: 1)])),
        "OSCFG_CONFIG_MISSING",
        "cannot be less than",
        "CapacityTooSmall");

    // 5f. Unknown capacity budget key
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomWdtBoard(
            [new FakeWdtNode("wdt0")],
            capacities: [new FamilyCapacity(WdtFamily.Ref, new Dictionary<string, uint> { ["bogus"] = 2u })])),
        "OSCFG_CONFIG_MISSING",
        "Unknown Wdt capacity budget key",
        "UnknownBudgetKey");

    // 5g. Derived board exceeding firmware capacity
    ExpectOscfgError(
        () => HardwareProfile.From(
            new AlsoSupportWdtMainBoard(),
            [(new TwoWdtDerivedFromAlsoSupportBoard(), "devicetree/derived/two_wdt.cs")]),
        "OSCFG_CONFIG_MISSING",
        "exceeding firmware capacity",
        "DerivedExceedsCapacity");

    // 5h. Duplicate hardware peripheral resource conflict
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomWdtBoard(
            [new FakeWdtNode("wdt0", instanceId: 0u), new FakeWdtNode("wdt1", instanceId: 0u)])),
        "OSCFG_",
        "WDT_0",
        "DuplicatePeripheralResource");

    // 5i. Invalid C device identifier name
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomWdtBoard([new FakeWdtNode("0bad-wdt")])),
        "OSCFG_TOPOLOGY",
        "valid C identifier",
        "BadDeviceName");
}

Console.WriteLine("PASS: WdtFamilyChecks (all positive & negative gates passed)");

static void Assert(bool cond, string message)
{
    if (!cond)
        throw new InvalidOperationException("WdtFamilyChecks failed: " + message);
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

    throw new InvalidOperationException($"[{caseName}] Expected {typeof(TException).Name}, but succeeded.");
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
            $"[{caseName}] Expected substring '{expectedSubstring}', got:\n{ex.Message}");
        return;
    }

    throw new InvalidOperationException($"[{caseName}] Expected InvalidDataException ({expectedCategory}), but succeeded.");
}

static string ResolveRepoRoot()
{
    var dir = new DirectoryInfo(Directory.GetCurrentDirectory());
    while (dir is not null)
    {
        if (File.Exists(Path.Combine(dir.FullName, "nuttx", "drivers", "typed", "wdt", "CSConfig.cs")))
            return dir.FullName;
        dir = dir.Parent;
    }

    throw new DirectoryNotFoundException("Could not locate repository root containing nuttx/drivers/typed/wdt/CSConfig.cs.");
}

sealed class FakeWdtChip : IChip
{
    public static FakeWdtChip Instance { get; } = new();
    public string Name => "FAKE_WDT_SOC";
    public string Architecture => "generic";
    public IReadOnlyDictionary<string, string> Identity => new Dictionary<string, string>
    {
        ["part"] = "FAKE_WDT_SOC",
        ["nuttx_part"] = "FAKE_WDT_SOC",
        ["package"] = "BGA100",
        ["cpu"] = "generic-cpu",
        ["arch_family"] = "generic",
        ["chip_id"] = "fake",
        ["isa"] = "generic",
        ["cpu_flags"] = "",
        ["flash_bytes"] = "1048576"
    };
    public IReadOnlyList<MemoryWindow> MemoryWindows { get; } =
    [
        new("MAIN_RAM", 0x20000000UL, 0x20000000UL, 512UL * 1024UL,
            (1UL << 0) | (1UL << 1),
            MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32u)
    ];
    public IReadOnlyList<IProviderNode> Providers => [FakeWdtNode.PeripheralProvider];
}

sealed class FakeWdtProvider : IProviderNode
{
    public string Symbol => "fake_wdt_clk";
    public string Header => "<stdint.h>";
    public ResourceKind Kind => ResourceKind.Clock;
    public CValue? ConfigSchema => new CStruct(
        new CType("fake_wdt_clk_config_t", "<stdint.h>"),
        [new CField("id", new CInt(0UL, CIntKind.U32))]);
}

sealed class FakeWdtClockPlan : IClockPlan
{
    public ulong SystemClockHz => 200_000_000UL;
    public CValue Config => new CStruct(new CType("fake_clk_t", "<stdint.h>"),
        [new CField("sys_hz", new CInt(SystemClockHz, CIntKind.U64))]);
    public void Validate(ValidationContext ctx, IChip chip) { }
}

sealed record FakeWdtNode : WdtNodeBase
{
    public static readonly IProviderNode PeripheralProvider = new FakeWdtProvider();

    public static readonly DriverRef WdtDriver = new(
        "fake_wdt_driver",
        "test,fake-wdt",
        "<stdint.h>",
        "FAKE_WDT",
        WdtFamily.Ref,
        ConfigSchema: new CStruct(
            new CType("fake_wdt_driver_config_t", "<stdint.h>"),
            [new CField("instance_id", new CInt(0UL, CIntKind.U32))]));

    private readonly uint instanceId;

    public FakeWdtNode(string name, uint instanceId = 0u, uint flags = 0u) : base(name)
    {
        this.instanceId = instanceId;
        Flags = flags;
    }

    public override DriverRef Driver => WdtDriver;

    public override IEnumerable<ResourceUse> Resources =>
    [
        new ResourceUse(
            PeripheralProvider,
            new CStruct(
                new CType("fake_wdt_clk_config_t", "<stdint.h>"),
                [new CField("id", new CInt(instanceId, CIntKind.U32))]),
            [new ResourceKey("peripheral", $"WDT_{instanceId}")])
    ];

    public override CValue HwConfig => new CStruct(
        WdtDriver.ConfigType,
        [new CField("instance_id", new CInt(instanceId, CIntKind.U32))]);

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed record FakeNonWdtNode : PwmChannelNodeBase
{
    public static readonly DriverRef PwmDriver = new(
        "fake_pwm_driver",
        "test,fake-pwm",
        "<stdint.h>",
        "FAKE_PWM",
        PwmFamily.Ref,
        ConfigSchema: new CStruct(
            new CType("fake_pwm_driver_config_t", "<stdint.h>"),
            [new CField("channel", new CInt(0UL, CIntKind.U8))]));

    public FakeNonWdtNode(string name) : base(name) { }

    public override ulong InitialPeriodNs => 1_000_000UL;
    public override PwmPeriodPolicy PeriodPolicy => PwmPeriodPolicy.Fixed;
    public override DriverRef Driver => PwmDriver;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => new CStruct(
        PwmDriver.ConfigType,
        [new CField("channel", new CInt(0UL, CIntKind.U8))]);
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed class DualWdtMainBoard : BoardDefinition
{
    public override IChip Chip => FakeWdtChip.Instance;
    public override IClockPlan Clock => new FakeWdtClockPlan();
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeWdtNode("iwdg0", instanceId: 0u),
        new FakeWdtNode("wwdg0", instanceId: 1u)
    ];
    public override Aliases Aliases =>
    [
        Alias.Optional("wdt", "iwdg0"),
        Alias.Optional("wwdt", "wwdg0")
    ];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL)
    };
}

sealed class SingleWdtDerivedBoard : DerivedBoard<DualWdtMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices => [new FakeWdtNode("iwdg0", instanceId: 0u)];
    public override Aliases Aliases => [Alias.Bind("wdt", "iwdg0")];
}

sealed class AlsoSupportWdtMainBoard : BoardDefinition
{
    public override IChip Chip => FakeWdtChip.Instance;
    public override IClockPlan Clock => new FakeWdtClockPlan();
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL),
        AlsoSupport = [WdtFamily.Support(FakeWdtNode.WdtDriver, maxDevices: 1)],
        OptionalAliases = [("wdt", WdtFamily.Ref)]
    };
}

sealed class AlsoSupportWdtDerivedBoard : DerivedBoard<AlsoSupportWdtMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices => [new FakeWdtNode("wdt0", instanceId: 0u)];
    public override Aliases Aliases => [Alias.Bind("wdt", "wdt0")];
}

sealed class TwoWdtDerivedFromAlsoSupportBoard : DerivedBoard<AlsoSupportWdtMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeWdtNode("wdt0", instanceId: 0u),
        new FakeWdtNode("wdt1", instanceId: 1u)
    ];
    public override Aliases Aliases => [Alias.Bind("wdt", "wdt0")];
}

sealed class CustomWdtBoard(
    IReadOnlyList<IDeviceNode> devices,
    IReadOnlyList<FamilyCapacity>? capacities = null) : BoardDefinition
{
    public override IChip Chip => FakeWdtChip.Instance;
    public override IClockPlan Clock => new FakeWdtClockPlan();
    public override IEnumerable<IDeviceNode> Devices => devices;
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL),
        Capacity = capacities ?? []
    };
}
