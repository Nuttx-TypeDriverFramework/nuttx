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

// 1. Reflection auto-discovery, SSOT metadata, and TeardownOrder == 50
{
    Assert(NuttXFamilyRegistry.IsSupported("crc") &&
           NuttXFamilyRegistry.MapCFamilyEnumMacro("crc") == "OS_FAMILY_CRC" &&
           NuttXFamilyRegistry.IsSessionParked("crc") &&
           NuttXFamilyRegistry.MapResetFunction("crc") == "os_crc_family_reset" &&
           NuttXFamilyRegistry.TryGetPackage(CrcFamily.Ref, out var pkg) &&
           ReferenceEquals(pkg, CrcFamily.Package) &&
           pkg.TeardownOrder == 50,
        "CrcFamily must be auto-discovered with OS_FAMILY_CRC, SessionParked=true, os_crc_family_reset, and TeardownOrder=50.");

    Assert(CrcFamily.Ref.ConfigSymbol == "OS_CRC" &&
           CrcFamily.Ref.PublicHeader == "<nuttx/typed/crc.h>" &&
           CrcFamily.Ref.StorageHeader == "<nuttx/typed/backend/crc_storage.h>" &&
           CrcFamily.Ref.DeviceType.Name == "os_crc_dev",
        "CrcFamily.Ref metadata mismatch.");

    var orderedNames = NuttXFamilyRegistry.All.Select(p => p.Family.Name).ToList();
    int idxGfx2d = orderedNames.IndexOf("gfx2d");
    int idxCrc = orderedNames.IndexOf("crc");
    Assert(idxGfx2d >= 0 && idxCrc > idxGfx2d,
        $"Expected gfx2d (45) < crc (50), got [{string.Join(", ", orderedNames)}].");

    var nodeA = new FakeCrcNode("crc0");
    var nodeB = new FakeCrcNode("crc0");
    Assert(nodeA.Level == InitLevel.Bus &&
           CrcFamily.Package.DescribeDevice(nodeA) == "hardware CRC accelerator" &&
           CrcFamily.Package.DescribeDevice(new FakeNonCrcDisplayNode("lcd0")) is null &&
           nodeA.GetHashCode() == RuntimeHelpers.GetHashCode(nodeA) &&
           nodeB.GetHashCode() == RuntimeHelpers.GetHashCode(nodeB),
        "CrcNodeBase defaults, DescribeDevice, or reference-identity GetHashCode mismatch.");
}

// 2. Kernel CSConfig.cs & Kconfig menu contract for CONFIG_OS_CRC_SLICE_BYTES (default 4096, range 64..65536)
{
    string repoRoot = ResolveRepoRoot();
    string crcCsConfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "crc", "CSConfig.cs"));
    string crcKconfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "crc", "Kconfig"));
    string typedCsConfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "CSConfig.cs"));
    string typedKconfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "Kconfig"));

    Assert(crcCsConfig.Contains("\"OS_CRC\"", StringComparison.Ordinal) &&
           crcCsConfig.Contains("\"OS_CRC_SLICE_BYTES\"", StringComparison.Ordinal) &&
           crcCsConfig.Contains(".Default(4096)", StringComparison.Ordinal) &&
           crcCsConfig.Contains("RuleValue.From(\"64\")", StringComparison.Ordinal) &&
           crcCsConfig.Contains("RuleValue.From(\"65536\")", StringComparison.Ordinal),
        "nuttx/drivers/typed/crc/CSConfig.cs must declare OS_CRC and OS_CRC_SLICE_BYTES (default 4096, range 64..65536).");

    Assert(crcKconfig.Contains("config OS_CRC", StringComparison.Ordinal) &&
           crcKconfig.Contains("config OS_CRC_SLICE_BYTES", StringComparison.Ordinal) &&
           crcKconfig.Contains("default 4096", StringComparison.Ordinal) &&
           crcKconfig.Contains("range 64 65536", StringComparison.Ordinal),
        "nuttx/drivers/typed/crc/Kconfig must declare OS_CRC and OS_CRC_SLICE_BYTES (default 4096, range 64..65536).");

    Assert(typedCsConfig.Contains("Nuttx.Drivers.Typed.Crc.CrcMenu", StringComparison.Ordinal) &&
           typedKconfig.Contains("source \"drivers/typed/crc/Kconfig\"", StringComparison.Ordinal),
        "nuttx/drivers/typed/{CSConfig.cs,Kconfig} must include crc menu.");
}

// 3. Positive main board + derived board omitting optional crc0 (exact firmware-fingerprint invariance)
{
    var mainBoard = new CrcMainBoard();
    var derivedNoCrc = new CrcDerivedOmittedBoard();
    var profile = HardwareProfile.From(mainBoard, [(derivedNoCrc, "devicetree/derived/no_crc.cs")]);

    var temp = Directory.CreateTempSubdirectory("csconfig-crc-main-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string genDir = Path.Combine(temp.FullName, "generated", "typed");
        string fwC = File.ReadAllText(Path.Combine(genDir, "typed_firmware.c"));
        string devH = File.ReadAllText(Path.Combine(genDir, "devices.h"));
        byte[] mainDtb = File.ReadAllBytes(Path.Combine(genDir, "board.dtb"));
        byte[] derivedDtb = File.ReadAllBytes(Path.Combine(genDir, "crcderivedomittedboard.dtb"));

        Assert(fwC.Contains(".name = \"crc\"", StringComparison.Ordinal) &&
               fwC.Contains("OS_FAMILY_CRC", StringComparison.Ordinal) &&
               fwC.Contains("OS_FAMILY_FLAG_SESSION_PARKED", StringComparison.Ordinal) &&
               fwC.Contains("os_crc_family_reset", StringComparison.Ordinal) &&
               fwC.Contains("g_os_crc_devs[1u]", StringComparison.Ordinal) &&
               fwC.Contains("<nuttx/typed/backend/crc_storage.h>", StringComparison.Ordinal) &&
               fwC.Contains("OS_FIELD(os_crc_family_config_t, flags, U32)", StringComparison.Ordinal),
            "typed_firmware.c missing expected OS_FAMILY_CRC emission.");

        Assert(devH.Contains("OS_ALIAS_CRC", StringComparison.Ordinal) &&
               devH.Contains("os_crc_alias", StringComparison.Ordinal) &&
               devH.Contains("<nuttx/typed/crc.h>", StringComparison.Ordinal),
            "devices.h missing expected OS_ALIAS_CRC declaration.");

        Assert(profile.ConfigRequirements.Any(r => r.Symbol == "OS_CRC" && r.Required) &&
               !profile.ConfigRequirements.Any(r => r.Symbol == "OS_DMA" && r.Required),
            "Standalone CRC board must require OS_CRC without pulling in OS_DMA.");

        using var mainDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(mainDtb));
        using var derivedDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(derivedDtb));
        string mainFp = mainDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        string derivedFp = derivedDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        Assert(mainFp == derivedFp, "Main and derived DTBs must share exact firmware-fingerprint when crc0 is omitted.");

        var famProps = mainDoc.RootElement.GetProperty("root").GetProperty("nodes")
            .GetProperty("devices").GetProperty("nodes").GetProperty("crc0")
            .GetProperty("nodes").GetProperty("family-config").GetProperty("properties");
        Assert(famProps.GetProperty("flags").GetProperty("type").GetString() == "u32" &&
               famProps.GetProperty("flags").GetProperty("value").GetUInt32() == 0u,
            "crc0 DTB family-config.flags must decode to u32 0.");
    }
    finally
    {
        temp.Delete(recursive: true);
    }
}

// 4. Positive AlsoSupport pre-reservation & explicit CrcFamily.Max()
{
    var profile = HardwareProfile.From(
        new AlsoSupportCrcMainBoard(),
        [(new AlsoSupportCrcDerivedBoard(), "devicetree/derived/with_crc.cs")]);

    var temp = Directory.CreateTempSubdirectory("csconfig-crc-alsosupport-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string fwC = File.ReadAllText(Path.Combine(temp.FullName, "generated", "typed", "typed_firmware.c"));
        Assert(fwC.Contains("g_os_crc_devs[2u]", StringComparison.Ordinal) &&
               profile.ConfigRequirements.Any(r => r.Symbol == "OS_CRC" && r.Required) &&
               !profile.ConfigRequirements.Any(r => r.Symbol == "OS_DMA" && r.Required),
            "AlsoSupport + CrcFamily.Max(2) must reserve g_os_crc_devs[2u] and require OS_CRC without OS_DMA.");
    }
    finally
    {
        temp.Delete(recursive: true);
    }
}

// 5. Negative gates
{
    // 5a. CrcFamily.Support rejects wrong family driver
    AssertThrows<ArgumentException>(
        () => CrcFamily.Support(FakeNonCrcDisplayNode.DisplayDriver),
        "SupportWrongFamily");

    // 5b. CrcFamily.Support rejects maxDevices == 0
    AssertThrows<ArgumentOutOfRangeException>(
        () => CrcFamily.Support(FakeCrcNode.CrcDriver, maxDevices: 0),
        "SupportZeroDevices");

    // 5c. Non-zero reserved flags -> OSCFG_VALUE_RANGE
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomCrcBoard([new FakeCrcNode("crc0", flags: 1u)])),
        "OSCFG_VALUE_RANGE",
        "reserved flags",
        "NonZeroFlags");

    // 5d. MergeCapacity ulong overflow protection -> OSCFG_VALUE_RANGE (no unhandled OverflowException)
    {
        var ctx = new ValidationContext();
        var merged = CrcFamily.Package.MergeCapacity(
            mainDevices: [new FakeCrcNode("crc0")],
            alsoSupport: [CrcFamily.Support(FakeCrcNode.CrcDriver, maxDevices: uint.MaxValue)],
            explicitCapacities: [],
            ctx: ctx);
        Assert(ctx.Errors.Any(e => e.Category == "OSCFG_VALUE_RANGE") &&
               merged[CrcFamily.DevicesBudgetKey] == uint.MaxValue,
            "MergeCapacity must report OSCFG_VALUE_RANGE on uint32 overflow rather than throwing OverflowException.");
    }

    // 5e. Explicit capacity smaller than main board usage -> OSCFG_CONFIG_MISSING
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomCrcBoard(
            [new FakeCrcNode("crc0"), new FakeCrcNode("crc1", instanceId: 1u)],
            capacities: [CrcFamily.Max(devices: 1)])),
        "OSCFG_CONFIG_MISSING",
        "cannot be less than",
        "CapacityTooSmall");

    // 5f. Unknown capacity budget key -> OSCFG_CONFIG_MISSING
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomCrcBoard(
            [new FakeCrcNode("crc0")],
            capacities: [new FamilyCapacity(CrcFamily.Ref, new Dictionary<string, uint> { ["bogus"] = 2u })])),
        "OSCFG_CONFIG_MISSING",
        "Unknown CRC capacity budget key",
        "UnknownBudgetKey");

    // 5g. Derived board exceeding firmware capacity -> OSCFG_CONFIG_MISSING
    ExpectOscfgError(
        () => HardwareProfile.From(
            new CrcMainBoard(),
            [(new TwoCrcDerivedBoard(), "devicetree/derived/two_crc.cs")]),
        "OSCFG_CONFIG_MISSING",
        "exceeding firmware capacity",
        "DerivedExceedsCapacity");

    // 5h. Duplicate hardware peripheral resource conflict
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomCrcBoard(
            [new FakeCrcNode("crc0", instanceId: 0u), new FakeCrcNode("crc1", instanceId: 0u)])),
        "OSCFG_",
        "CRC_0",
        "DuplicatePeripheralResource");

    // 5i. Invalid C device identifier name -> OSCFG_TOPOLOGY
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomCrcBoard([new FakeCrcNode("0bad-crc")])),
        "OSCFG_TOPOLOGY",
        "valid C identifier",
        "BadDeviceName");
}

Console.WriteLine("PASS: CrcFamilyChecks (all positive & negative gates passed)");

static void Assert(bool cond, string message)
{
    if (!cond)
        throw new InvalidOperationException("CrcFamilyChecks failed: " + message);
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
        if (File.Exists(Path.Combine(dir.FullName, "nuttx", "drivers", "typed", "crc", "CSConfig.cs")))
            return dir.FullName;
        dir = dir.Parent;
    }

    throw new DirectoryNotFoundException("Could not locate repository root containing nuttx/drivers/typed/crc/CSConfig.cs.");
}

sealed class FakeCrcChip : IChip
{
    public static FakeCrcChip Instance { get; } = new();
    public string Name => "FAKE_CRC_SOC";
    public string Architecture => "generic";
    public IReadOnlyDictionary<string, string> Identity => new Dictionary<string, string>
    {
        ["part"] = "FAKE_CRC_SOC",
        ["nuttx_part"] = "FAKE_CRC_SOC",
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
    public IReadOnlyList<IProviderNode> Providers => [FakeCrcNode.ClockProvider];
}

sealed class FakeCrcClockProvider : IProviderNode
{
    public string Symbol => "fake_crc_clk";
    public string Header => "<stdint.h>";
    public ResourceKind Kind => ResourceKind.Clock;
    public CValue? ConfigSchema => new CStruct(
        new CType("fake_crc_clk_config_t", "<stdint.h>"),
        [new CField("id", new CInt(0UL, CIntKind.U32))]);
}

sealed class FakeCrcClockPlan : IClockPlan
{
    public ulong SystemClockHz => 200_000_000UL;
    public CValue Config => new CStruct(new CType("fake_clk_t", "<stdint.h>"),
        [new CField("sys_hz", new CInt(SystemClockHz, CIntKind.U64))]);
    public void Validate(ValidationContext ctx, IChip chip) { }
}

sealed record FakeCrcNode : CrcNodeBase
{
    public static readonly IProviderNode ClockProvider = new FakeCrcClockProvider();

    public static readonly DriverRef CrcDriver = new(
        "fake_crc_driver",
        "test,fake-crc",
        "<stdint.h>",
        "FAKE_CRC",
        CrcFamily.Ref,
        SupportsPoll: true,
        SupportsIrq: false,
        SupportsDma: false,
        ConfigSchema: new CStruct(
            new CType("fake_crc_driver_config_t", "<stdint.h>"),
            [new CField("instance_id", new CInt(0UL, CIntKind.U32))]));

    private readonly uint instanceId;

    public FakeCrcNode(string name, uint instanceId = 0u, uint flags = 0u) : base(name)
    {
        this.instanceId = instanceId;
        Flags = flags;
    }

    public override DriverRef Driver => CrcDriver;

    public override IEnumerable<ResourceUse> Resources =>
    [
        new ResourceUse(
            ClockProvider,
            new CStruct(
                new CType("fake_crc_clk_config_t", "<stdint.h>"),
                [new CField("id", new CInt(instanceId, CIntKind.U32))]),
            [new ResourceKey("peripheral", $"CRC_{instanceId}")])
    ];

    public override CValue HwConfig => new CStruct(
        CrcDriver.ConfigType,
        [new CField("instance_id", new CInt(instanceId, CIntKind.U32))]);

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed record FakeNonCrcDisplayNode : DisplayNodeBase
{
    public static readonly DriverRef DisplayDriver = new(
        "fake_disp_driver",
        "test,fake-disp",
        "<stdint.h>",
        "FAKE_DISP",
        DisplayFamily.Ref,
        ConfigSchema: new CStruct(
            new CType("fake_disp_driver_config_t", "<stdint.h>"),
            [new CField("width", new CInt(128UL, CIntKind.U16))]));

    public FakeNonCrcDisplayNode(string name) : base(name)
    {
        Width = 128;
        Height = 64;
        UsesHardwareScanout = false;
    }

    public override DriverRef Driver => DisplayDriver;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => new CStruct(
        DisplayDriver.ConfigType,
        [new CField("width", new CInt(Width, CIntKind.U16))]);
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed class CrcMainBoard : BoardDefinition
{
    public override IChip Chip => FakeCrcChip.Instance;
    public override IClockPlan Clock => new FakeCrcClockPlan();
    public override IEnumerable<IDeviceNode> Devices => [new FakeCrcNode("crc0")];
    public override Aliases Aliases => [Alias.Optional("crc", "crc0")];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL)
    };
}

sealed class CrcDerivedOmittedBoard : DerivedBoard<CrcMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices => [];
    public override Aliases Aliases => Aliases.Empty;
}

sealed class TwoCrcDerivedBoard : DerivedBoard<CrcMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeCrcNode("crc0", instanceId: 0u),
        new FakeCrcNode("crc1", instanceId: 1u)
    ];
}

sealed class AlsoSupportCrcMainBoard : BoardDefinition
{
    public override IChip Chip => FakeCrcChip.Instance;
    public override IClockPlan Clock => new FakeCrcClockPlan();
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL),
        AlsoSupport = [CrcFamily.Support(FakeCrcNode.CrcDriver, maxDevices: 1)],
        Capacity = [CrcFamily.Max(devices: 2)],
        OptionalAliases = [("crc", CrcFamily.Ref)]
    };
}

sealed class AlsoSupportCrcDerivedBoard : DerivedBoard<AlsoSupportCrcMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices => [new FakeCrcNode("crc0")];
    public override Aliases Aliases => [Alias.Bind("crc", "crc0")];
}

sealed class CustomCrcBoard(
    IReadOnlyList<IDeviceNode> devices,
    IReadOnlyList<FamilyCapacity>? capacities = null) : BoardDefinition
{
    public override IChip Chip => FakeCrcChip.Instance;
    public override IClockPlan Clock => new FakeCrcClockPlan();
    public override IEnumerable<IDeviceNode> Devices => devices;
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL),
        Capacity = capacities ?? []
    };
}
