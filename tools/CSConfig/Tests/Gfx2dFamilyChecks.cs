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

// 1. Reflection discovery, SSOT metadata, and TeardownOrder == 45 (after usb_net == 44, display == 40)
{
    Assert(NuttXFamilyRegistry.IsSupported("gfx2d") &&
           NuttXFamilyRegistry.MapCFamilyEnumMacro("gfx2d") == "OS_FAMILY_GFX2D" &&
           NuttXFamilyRegistry.IsSessionParked("gfx2d") &&
           NuttXFamilyRegistry.MapResetFunction("gfx2d") == "os_gfx2d_family_reset" &&
           NuttXFamilyRegistry.TryGetPackage(Gfx2dFamily.Ref, out var pkg) &&
           ReferenceEquals(pkg, Gfx2dFamily.Package) &&
           pkg.FingerprintCapTag == "gfx2d_cap" &&
           pkg.TeardownOrder == 45,
        "Gfx2dFamily must be auto-discovered with OS_FAMILY_GFX2D, gfx2d_cap, SessionParked=true, os_gfx2d_family_reset, and TeardownOrder=45.");

    Assert(Gfx2dFamily.Ref.ConfigSymbol == "OS_GFX2D" &&
           Gfx2dFamily.Ref.PublicHeader == "<nuttx/typed/gfx2d.h>" &&
           Gfx2dFamily.Ref.StorageHeader == "<nuttx/typed/backend/gfx2d_storage.h>" &&
           Gfx2dFamily.Ref.DeviceType.Name == "os_gfx2d_dev",
        "Gfx2dFamily.Ref metadata mismatch.");

    var orderedNames = NuttXFamilyRegistry.All.Select(p => p.Family.Name).ToList();
    int idxDisplay = orderedNames.IndexOf("display");
    int idxUsbNet = orderedNames.IndexOf("usb_net");
    int idxGfx2d = orderedNames.IndexOf("gfx2d");
    Assert(idxDisplay >= 0 && idxUsbNet > idxDisplay && idxGfx2d == orderedNames.Count - 1 && idxGfx2d > idxUsbNet,
        $"Expected display < usb_net < gfx2d (last), got [{string.Join(", ", orderedNames)}].");

    var node = new FakeGfx2dNode("gfx0");
    Assert(node.UsesDmaTransport &&
           node.Level == InitLevel.Bus &&
           Gfx2dFamily.Package.DescribeDevice(node) == "2D raster accelerator" &&
           Gfx2dFamily.Package.DescribeDevice(new FakeNonGfxDisplayNode("lcd0")) is null,
        "Gfx2dNodeBase defaults or DescribeDevice mismatch.");
}

// 2. Kernel CSConfig.cs & Kconfig menu contract for CONFIG_OS_GFX2D_BATCH_CHUNK (default 16, range 1..64)
{
    string repoRoot = ResolveRepoRoot();
    string gfxCsConfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "gfx2d", "CSConfig.cs"));
    string gfxKconfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "gfx2d", "Kconfig"));
    string typedCsConfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "CSConfig.cs"));
    string typedKconfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "Kconfig"));

    Assert(gfxCsConfig.Contains("\"OS_GFX2D\"", StringComparison.Ordinal) &&
           gfxCsConfig.Contains("\"OS_GFX2D_BATCH_CHUNK\"", StringComparison.Ordinal) &&
           gfxCsConfig.Contains(".Default(16)", StringComparison.Ordinal) &&
           gfxCsConfig.Contains("RuleValue.From(\"1\")", StringComparison.Ordinal) &&
           gfxCsConfig.Contains("RuleValue.From(\"64\")", StringComparison.Ordinal),
        "nuttx/drivers/typed/gfx2d/CSConfig.cs must declare OS_GFX2D and OS_GFX2D_BATCH_CHUNK (default 16, range 1..64).");

    Assert(gfxKconfig.Contains("config OS_GFX2D", StringComparison.Ordinal) &&
           gfxKconfig.Contains("config OS_GFX2D_BATCH_CHUNK", StringComparison.Ordinal) &&
           gfxKconfig.Contains("default 16", StringComparison.Ordinal) &&
           gfxKconfig.Contains("range 1 64", StringComparison.Ordinal),
        "nuttx/drivers/typed/gfx2d/Kconfig must declare OS_GFX2D and OS_GFX2D_BATCH_CHUNK (default 16, range 1..64).");

    Assert(typedCsConfig.Contains("Nuttx.Drivers.Typed.Gfx2d.Gfx2dMenu", StringComparison.Ordinal) &&
           typedKconfig.Contains("source \"drivers/typed/gfx2d/Kconfig\"", StringComparison.Ordinal),
        "nuttx/drivers/typed/{CSConfig.cs,Kconfig} must include gfx2d menu.");
}

// 3. Positive headless board (no display!) + derived board omitting optional gfx0 (fingerprint invariance)
{
    var mainBoard = new HeadlessGfx2dMainBoard();
    var derivedNoGfx = new HeadlessGfx2dDerivedOmittedBoard();
    var profile = HardwareProfile.From(mainBoard, [(derivedNoGfx, "devicetree/derived/no_gfx.cs")]);

    var temp = Directory.CreateTempSubdirectory("csconfig-gfx2d-headless-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string genDir = Path.Combine(temp.FullName, "generated", "typed");
        string fwC = File.ReadAllText(Path.Combine(genDir, "typed_firmware.c"));
        string devH = File.ReadAllText(Path.Combine(genDir, "devices.h"));
        byte[] mainDtb = File.ReadAllBytes(Path.Combine(genDir, "board.dtb"));
        byte[] derivedDtb = File.ReadAllBytes(Path.Combine(genDir, "headlessgfx2dderivedomittedboard.dtb"));

        Assert(fwC.Contains(".name = \"gfx2d\"", StringComparison.Ordinal) &&
               fwC.Contains("OS_FAMILY_GFX2D", StringComparison.Ordinal) &&
               fwC.Contains("OS_FAMILY_FLAG_SESSION_PARKED", StringComparison.Ordinal) &&
               fwC.Contains("os_gfx2d_family_reset", StringComparison.Ordinal) &&
               fwC.Contains("g_os_gfx2d_devs[1u]", StringComparison.Ordinal) &&
               fwC.Contains("<nuttx/typed/backend/gfx2d_storage.h>", StringComparison.Ordinal) &&
               fwC.Contains(".name = \"flags\"", StringComparison.Ordinal),
            "typed_firmware.c missing expected OS_FAMILY_GFX2D emission.");

        Assert(devH.Contains("OS_ALIAS_GFX2D", StringComparison.Ordinal) &&
               devH.Contains("os_gfx2d_alias", StringComparison.Ordinal) &&
               devH.Contains("<nuttx/typed/gfx2d.h>", StringComparison.Ordinal),
            "devices.h missing expected OS_ALIAS_GFX2D declaration.");

        Assert(profile.ConfigRequirements.Any(r => r.Symbol == "OS_GFX2D" && r.Required) &&
               profile.ConfigRequirements.Any(r => r.Symbol == "OS_DMA" && r.Required) &&
               !profile.ConfigRequirements.Any(r => r.Symbol == "OS_DISPLAY" && r.Required),
            "Headless gfx2d board must require OS_GFX2D and OS_DMA without pulling in OS_DISPLAY.");

        using var mainDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(mainDtb));
        using var derivedDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(derivedDtb));
        string mainFp = mainDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        string derivedFp = derivedDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        Assert(mainFp == derivedFp, "Main and derived DTBs must share exact firmware-fingerprint when gfx0 is omitted.");

        var famProps = mainDoc.RootElement.GetProperty("root").GetProperty("nodes")
            .GetProperty("devices").GetProperty("nodes").GetProperty("gfx0")
            .GetProperty("nodes").GetProperty("family-config").GetProperty("properties");
        Assert(famProps.GetProperty("flags").GetProperty("type").GetString() == "u32" &&
               famProps.GetProperty("flags").GetProperty("value").GetUInt32() == 0u,
            "gfx0 DTB family-config.flags must decode to u32 0.");
    }
    finally
    {
        temp.Delete(recursive: true);
    }
}

// 4. Positive combined display + gfx2d board (g_os_families[] orders display before gfx2d for reverse teardown)
{
    var profile = HardwareProfile.From(new DisplayAndGfx2dBoard());
    var temp = Directory.CreateTempSubdirectory("csconfig-gfx2d-combo-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string fwC = File.ReadAllText(Path.Combine(temp.FullName, "generated", "typed", "typed_firmware.c"));
        int tblStart = fwC.IndexOf("g_os_families[]", StringComparison.Ordinal);
        int idxDisp = fwC.IndexOf(".name = \"display\"", tblStart, StringComparison.Ordinal);
        int idxGfx = fwC.IndexOf(".name = \"gfx2d\"", tblStart, StringComparison.Ordinal);
        Assert(tblStart >= 0 && idxDisp > tblStart && idxGfx > idxDisp,
            "g_os_families[] must emit display (40) before gfx2d (45) so boot.c reverse teardown resets gfx2d first.");
    }
    finally
    {
        temp.Delete(recursive: true);
    }
}

// 5. Positive AlsoSupport pre-reservation (no gfx0 on main board, enabled on derived board)
{
    var profile = HardwareProfile.From(
        new AlsoSupportGfx2dMainBoard(),
        [(new AlsoSupportGfx2dDerivedBoard(), "devicetree/derived/with_gfx.cs")]);

    var temp = Directory.CreateTempSubdirectory("csconfig-gfx2d-alsosupport-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string fwC = File.ReadAllText(Path.Combine(temp.FullName, "generated", "typed", "typed_firmware.c"));
        Assert(fwC.Contains("g_os_gfx2d_devs[1u]", StringComparison.Ordinal) &&
               profile.ConfigRequirements.Any(r => r.Symbol == "OS_GFX2D" && r.Required) &&
               profile.ConfigRequirements.Any(r => r.Symbol == "OS_DMA" && r.Required),
            "AlsoSupport must reserve g_os_gfx2d_devs[1u] and require OS_GFX2D + OS_DMA.");
    }
    finally
    {
        temp.Delete(recursive: true);
    }
}

// 6. Negative gates
{
    // 6a. Gfx2dFamily.Support rejects wrong family driver
    AssertThrows<ArgumentException>(
        () => Gfx2dFamily.Support(FakeNonGfxDisplayNode.DisplayDriver),
        "SupportWrongFamily");

    // 6b. Gfx2dFamily.Support rejects maxDevices == 0
    AssertThrows<ArgumentOutOfRangeException>(
        () => Gfx2dFamily.Support(FakeGfx2dNode.GfxDriver, maxDevices: 0),
        "SupportZeroDevices");

    // 6c. Non-zero reserved flags
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomGfx2dBoard([new FakeGfx2dNode("gfx0", flags: 1u)])),
        "OSCFG_VALUE_RANGE",
        "reserved flags",
        "NonZeroFlags");

    // 6d. Explicit capacity smaller than main board usage
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomGfx2dBoard(
            [new FakeGfx2dNode("gfx0"), new FakeGfx2dNode("gfx1", instanceId: 1u)],
            capacities: [Gfx2dFamily.Max(devices: 1)])),
        "OSCFG_CONFIG_MISSING",
        "cannot be less than",
        "CapacityTooSmall");

    // 6e. Unknown capacity budget key
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomGfx2dBoard(
            [new FakeGfx2dNode("gfx0")],
            capacities: [new FamilyCapacity(Gfx2dFamily.Ref, new Dictionary<string, uint> { ["bogus"] = 2u })])),
        "OSCFG_CONFIG_MISSING",
        "Unknown Gfx2d capacity budget key",
        "UnknownBudgetKey");

    // 6f. Derived board exceeding firmware capacity
    ExpectOscfgError(
        () => HardwareProfile.From(
            new HeadlessGfx2dMainBoard(),
            [(new TwoGfx2dDerivedBoard(), "devicetree/derived/two_gfx.cs")]),
        "OSCFG_CONFIG_MISSING",
        "exceeding firmware capacity",
        "DerivedExceedsCapacity");

    // 6g. Duplicate hardware peripheral resource conflict
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomGfx2dBoard(
            [new FakeGfx2dNode("gfx0", instanceId: 0u), new FakeGfx2dNode("gfx1", instanceId: 0u)])),
        "OSCFG_",
        "GFX2D_0",
        "DuplicatePeripheralResource");

    // 6h. Invalid C device identifier name
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomGfx2dBoard([new FakeGfx2dNode("0bad-gfx")])),
        "OSCFG_TOPOLOGY",
        "valid C identifier",
        "BadDeviceName");
}

Console.WriteLine("PASS: Gfx2dFamilyChecks (all positive & negative gates passed)");

static void Assert(bool cond, string message)
{
    if (!cond)
        throw new InvalidOperationException("Gfx2dFamilyChecks failed: " + message);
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
        if (File.Exists(Path.Combine(dir.FullName, "nuttx", "drivers", "typed", "gfx2d", "CSConfig.cs")))
            return dir.FullName;
        dir = dir.Parent;
    }

    throw new DirectoryNotFoundException("Could not locate repository root containing nuttx/drivers/typed/gfx2d/CSConfig.cs.");
}

sealed class FakeGfx2dChip : IChip
{
    public static FakeGfx2dChip Instance { get; } = new();
    public string Name => "FAKE_GFX2D_SOC";
    public string Architecture => "generic";
    public IReadOnlyDictionary<string, string> Identity => new Dictionary<string, string>
    {
        ["part"] = "FAKE_GFX2D_SOC",
        ["nuttx_part"] = "FAKE_GFX2D_SOC",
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
            (1UL << 0) | (1UL << 1) | (1UL << 11),
            MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32u)
    ];
    public IReadOnlyList<IProviderNode> Providers => [FakeGfx2dNode.PeripheralProvider];
}

sealed class FakeGfx2dProvider : IProviderNode
{
    public string Symbol => "fake_gfx2d_clk";
    public string Header => "<stdint.h>";
    public ResourceKind Kind => ResourceKind.Clock;
    public CValue? ConfigSchema => new CStruct(
        new CType("fake_gfx2d_clk_config_t", "<stdint.h>"),
        [new CField("id", new CInt(0UL, CIntKind.U32))]);
}

sealed class FakeGfx2dClockPlan : IClockPlan
{
    public ulong SystemClockHz => 200_000_000UL;
    public CValue Config => new CStruct(new CType("fake_clk_t", "<stdint.h>"),
        [new CField("sys_hz", new CInt(SystemClockHz, CIntKind.U64))]);
    public void Validate(ValidationContext ctx, IChip chip) { }
}

sealed record FakeGfx2dNode : Gfx2dNodeBase
{
    public static readonly IProviderNode PeripheralProvider = new FakeGfx2dProvider();

    public static readonly DriverRef GfxDriver = new(
        "fake_gfx2d_driver",
        "test,fake-gfx2d",
        "<stdint.h>",
        "FAKE_GFX2D",
        Gfx2dFamily.Ref,
        SupportsDma: true,
        ConfigSchema: new CStruct(
            new CType("fake_gfx2d_driver_config_t", "<stdint.h>"),
            [new CField("instance_id", new CInt(0UL, CIntKind.U32))]));

    private readonly uint instanceId;

    public FakeGfx2dNode(string name, uint instanceId = 0u, uint flags = 0u) : base(name)
    {
        this.instanceId = instanceId;
        Flags = flags;
    }

    public override DriverRef Driver => GfxDriver;

    public override IEnumerable<ResourceUse> Resources =>
    [
        new ResourceUse(
            PeripheralProvider,
            new CStruct(
                new CType("fake_gfx2d_clk_config_t", "<stdint.h>"),
                [new CField("id", new CInt(instanceId, CIntKind.U32))]),
            [new ResourceKey("peripheral", $"GFX2D_{instanceId}")])
    ];

    public override CValue HwConfig => new CStruct(
        GfxDriver.ConfigType,
        [new CField("instance_id", new CInt(instanceId, CIntKind.U32))]);

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed record FakeNonGfxDisplayNode : DisplayNodeBase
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

    public FakeNonGfxDisplayNode(string name) : base(name)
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

sealed class HeadlessGfx2dMainBoard : BoardDefinition
{
    public override IChip Chip => FakeGfx2dChip.Instance;
    public override IClockPlan Clock => new FakeGfx2dClockPlan();
    public override IEnumerable<IDeviceNode> Devices => [new FakeGfx2dNode("gfx0")];
    public override Aliases Aliases => [Alias.Optional("gfx2d", "gfx0")];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL)
    };
}

sealed class HeadlessGfx2dDerivedOmittedBoard : DerivedBoard<HeadlessGfx2dMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices => [];
    public override Aliases Aliases => Aliases.Empty;
}

sealed class TwoGfx2dDerivedBoard : DerivedBoard<HeadlessGfx2dMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeGfx2dNode("gfx0", instanceId: 0u),
        new FakeGfx2dNode("gfx1", instanceId: 1u)
    ];
}

sealed class DisplayAndGfx2dBoard : BoardDefinition
{
    public override IChip Chip => FakeGfx2dChip.Instance;
    public override IClockPlan Clock => new FakeGfx2dClockPlan();
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeGfx2dNode("gfx0"),
        new FakeNonGfxDisplayNode("lcd0")
    ];
    public override Aliases Aliases => [Alias.Required("gfx2d", "gfx0"), Alias.Required("display", "lcd0")];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL)
    };
}

sealed class AlsoSupportGfx2dMainBoard : BoardDefinition
{
    public override IChip Chip => FakeGfx2dChip.Instance;
    public override IClockPlan Clock => new FakeGfx2dClockPlan();
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL),
        AlsoSupport = [Gfx2dFamily.Support(FakeGfx2dNode.GfxDriver, maxDevices: 1)],
        OptionalAliases = [("gfx2d", Gfx2dFamily.Ref)]
    };
}

sealed class AlsoSupportGfx2dDerivedBoard : DerivedBoard<AlsoSupportGfx2dMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices => [new FakeGfx2dNode("gfx0")];
    public override Aliases Aliases => [Alias.Bind("gfx2d", "gfx0")];
}

sealed class CustomGfx2dBoard(
    IReadOnlyList<IDeviceNode> devices,
    IReadOnlyList<FamilyCapacity>? capacities = null) : BoardDefinition
{
    public override IChip Chip => FakeGfx2dChip.Instance;
    public override IClockPlan Clock => new FakeGfx2dClockPlan();
    public override IEnumerable<IDeviceNode> Devices => devices;
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL),
        Capacity = capacities ?? []
    };
}
