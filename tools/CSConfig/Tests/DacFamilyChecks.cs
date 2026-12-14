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

// 1. Reflection auto-discovery, SSOT metadata, and TeardownOrder == 48 (input=47 < dac=48 < crc=50)
{
    Assert(NuttXFamilyRegistry.IsSupported("dac") &&
           NuttXFamilyRegistry.MapCFamilyEnumMacro("dac") == "OS_FAMILY_DAC" &&
           NuttXFamilyRegistry.IsSessionParked("dac") &&
           NuttXFamilyRegistry.MapResetFunction("dac") == "os_dac_family_reset" &&
           NuttXFamilyRegistry.TryGetPackage(DacFamily.Ref, out var pkg) &&
           ReferenceEquals(pkg, DacFamily.Package) &&
           pkg.TeardownOrder == 48,
        "DacFamily must be auto-discovered with OS_FAMILY_DAC, SessionParked=true, os_dac_family_reset, and TeardownOrder=48.");

    Assert(DacFamily.Ref.ConfigSymbol == "OS_DAC" &&
           DacFamily.Ref.PublicHeader == "<nuttx/typed/dac.h>" &&
           DacFamily.Ref.StorageHeader == "<nuttx/typed/backend/dac_storage.h>" &&
           DacFamily.Ref.DeviceType.Name == "os_dac_dev",
        "DacFamily.Ref metadata mismatch.");

    var orderedNames = NuttXFamilyRegistry.All.Select(p => p.Family.Name).ToList();
    int idxInput = orderedNames.IndexOf("input");
    int idxDac = orderedNames.IndexOf("dac");
    int idxCrc = orderedNames.IndexOf("crc");
    Assert(idxInput >= 0 && idxDac > idxInput && idxCrc > idxDac,
        $"Expected input (47) < dac (48) < crc (50), got [{string.Join(", ", orderedNames)}].");

    Assert(DacFamily.PackOutputModes([DacOutputMode.Buffered, DacOutputMode.InternalOnly]) == 0x00000200u,
        "DacFamily.PackOutputModes must pack channel output modes little-endian with zero unused bytes.");

    var nodeA = new FakeDacNode("dac0");
    var nodeB = new FakeDacNode("dac0");
    Assert(nodeA.Level == InitLevel.Bus &&
           DacFamily.Package.DescribeDevice(nodeA) == "12-bit 1ch (buffered), 3300 mV, single-shot" &&
           DacFamily.Package.DescribeDevice(new FakeNonDacNode("other0")) is null &&
           nodeA.GetHashCode() == RuntimeHelpers.GetHashCode(nodeA) &&
           nodeB.GetHashCode() == RuntimeHelpers.GetHashCode(nodeB),
        "DacNodeBase defaults, DescribeDevice, or reference-identity GetHashCode mismatch.");
}

// 2. Kernel DAC CSConfig.cs & Kconfig menu contract
{
    string repoRoot = ResolveRepoRoot();
    string dacCsConfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "dac", "CSConfig.cs"));
    string dacKconfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "dac", "Kconfig"));
    string dacCmake = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "dac", "family.cmake"));

    Assert(dacCsConfig.Contains("\"OS_DAC\"", StringComparison.Ordinal) &&
           dacKconfig.Contains("config OS_DAC", StringComparison.Ordinal) &&
           dacCmake.Contains("dac.c", StringComparison.Ordinal),
        "nuttx/drivers/typed/dac/{CSConfig.cs,Kconfig,family.cmake} must declare OS_DAC and dac.c.");
}

// 3. Generic single-shot DacFamily board + derived omitted board (no OS_DMA, identical fingerprint)
{
    var mainBoard = new FakeDacMainBoard();
    var derivedNoDac = new FakeDacDerivedOmittedBoard();
    var profile = HardwareProfile.From(mainBoard, [(derivedNoDac, "devicetree/derived/no_dac.cs")]);

    var temp = Directory.CreateTempSubdirectory("csconfig-dac-main-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string genDir = Path.Combine(temp.FullName, "generated", "typed");
        string fwC = File.ReadAllText(Path.Combine(genDir, "typed_firmware.c"));
        string devH = File.ReadAllText(Path.Combine(genDir, "devices.h"));
        byte[] mainDtb = File.ReadAllBytes(Path.Combine(genDir, "board.dtb"));
        byte[] derivedDtb = File.ReadAllBytes(Path.Combine(genDir, "fakedacderivedomittedboard.dtb"));

        Assert(fwC.Contains(".name = \"dac\"", StringComparison.Ordinal) &&
               fwC.Contains("OS_FAMILY_DAC", StringComparison.Ordinal) &&
               fwC.Contains("OS_FAMILY_FLAG_SESSION_PARKED", StringComparison.Ordinal) &&
               fwC.Contains("os_dac_family_reset", StringComparison.Ordinal) &&
               fwC.Contains("g_os_dac_devs[1u]", StringComparison.Ordinal) &&
               fwC.Contains("<nuttx/typed/backend/dac_storage.h>", StringComparison.Ordinal) &&
               fwC.Contains("OS_FIELD(os_dac_family_config_t, output_modes_packed, U32)", StringComparison.Ordinal),
            "typed_firmware.c missing expected OS_FAMILY_DAC emission.");

        Assert(devH.Contains("OS_ALIAS_DAC", StringComparison.Ordinal) &&
               devH.Contains("os_dac_alias", StringComparison.Ordinal) &&
               devH.Contains("<nuttx/typed/dac.h>", StringComparison.Ordinal),
            "devices.h missing expected OS_ALIAS_DAC declaration.");

        Assert(profile.ConfigRequirements.Any(r => r.Symbol == "OS_DAC" && r.Required) &&
               !profile.ConfigRequirements.Any(r => r.Symbol == "OS_DMA" && r.Required),
            "Single-shot DAC board must require OS_DAC without pulling in OS_DMA.");

        Assert(ReadFingerprintHex(mainDtb) == ReadFingerprintHex(derivedDtb),
            "Main and derived DTBs must share exact firmware-fingerprint when optional dac0 is omitted.");
    }
    finally
    {
        temp.Delete(recursive: true);
    }
}

// 4. H743 external dual Buffered (PA4/PA5) + TIM6 @ 48 kHz + DMA1.Stream4 end-to-end codegen
{
    var board = new H743DacDualDmaBoard();
    var profile = HardwareProfile.From(board);

    var temp = Directory.CreateTempSubdirectory("csconfig-h743-dac-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string genDir = Path.Combine(temp.FullName, "generated", "typed");
        string fwC = File.ReadAllText(Path.Combine(genDir, "typed_firmware.c"));
        string devH = File.ReadAllText(Path.Combine(genDir, "devices.h"));

        Assert(fwC.Contains("stm32h7_dac_driver", StringComparison.Ordinal) &&
               fwC.Contains("st,stm32h7-dac", StringComparison.Ordinal) &&
               fwC.Contains("g_os_dac_devs[1u]", StringComparison.Ordinal) &&
               fwC.Contains("g_os_drv_priv_stm32h7_dac_driver[1u]", StringComparison.Ordinal) &&
               fwC.Contains("OS_FIELD(stm32h7_dac_driver_config_t, channel_count, U32)", StringComparison.Ordinal) &&
               fwC.Contains("OS_FIELD_ARRAY(stm32h7_dac_driver_config_t, channels", StringComparison.Ordinal),
            "H743 typed_firmware.c missing stm32h7_dac_driver or companion channel_count schema emission.");

        Assert(profile.ConfigRequirements.Any(r => r.Symbol == "OS_DAC" && r.Required) &&
               profile.ConfigRequirements.Any(r => r.Symbol == "STM32H7_DAC" && r.Required) &&
               profile.ConfigRequirements.Any(r => r.Symbol == "OS_DMA" && r.Required),
            "H743 DMA DAC board must require OS_DAC, STM32H7_DAC, and OS_DMA.");

        var dacNode = profile.MainBoard.Devices.OfType<Dac>().Single();
        Assert(dacNode.StreamSampleHz == 48_000u &&
               dacNode.StreamChannelMask == 0x01 &&
               dacNode.MaxStreamSamples == 65_535u &&
               (dacNode.Caps & DacCaps.Readback) != 0 &&
               (dacNode.Caps & DacCaps.DualSync) != 0 &&
               (dacNode.Caps & DacCaps.SelfCalibrate) != 0 &&
               (dacNode.Caps & DacCaps.DmaStream) != 0 &&
               (dacNode.Caps & DacCaps.DualStream) != 0 &&
               (dacNode.Caps & DacCaps.UnderrunDetect) != 0,
            "H743 dual buffered DMA DAC capabilities or sample rate mismatch.");

        // Pure ConfigSchema: zero CIdent HAL macros in schema prototypes
        Assert(!ContainsCIdent(DacFamily.Ref.ConfigSchema) &&
               !ContainsCIdent(Dac.DriverRef.ConfigSchema),
            "DacFamily and Dac.DriverRef ConfigSchema must be pure (zero CIdent HAL macros).");

        Assert(devH.Contains("OS_ALIAS_DAC", StringComparison.Ordinal),
            "H743 devices.h must expose OS_ALIAS_DAC.");
    }
    finally
    {
        temp.Delete(recursive: true);
    }
}

// 5. H723 InternalOnly(1, 2) + TIM7 @ 50 kHz + DMA1.S7 coexisting with PA4/PA5 user (zero conflict, no SelfCalibrate)
{
    var board = new H723DacInternalWithPa4Pa5GpioBoard();
    var profile = HardwareProfile.From(board);
    var dacNode = profile.MainBoard.Devices.OfType<Dac>().Single();

    Assert(dacNode.StreamSampleHz == 50_000u &&
           (dacNode.Caps & DacCaps.SelfCalibrate) == 0 &&
           (dacNode.Caps & DacCaps.DualSync) != 0 &&
           (dacNode.Caps & DacCaps.DmaStream) != 0 &&
           (dacNode.Caps & DacCaps.DualStream) != 0 &&
           DacFamily.PackOutputModes(dacNode.ChannelOutputModes) == 0x00000202u,
        "H723 InternalOnly(1,2) DAC must clear SelfCalibrate, pack 0x0202, and coexist with PA4/PA5.");
}

// 6. Coexistence & Negative Matrix
{
    // 6a. Buffered(PA4) colliding with PA4 GPIO -> OSCFG_PIN_CONFLICT
    ExpectValidationError(
        () => HardwareProfile.From(new H723DacBufferedConflictWithPa4Board()),
        "OSCFG_PIN_CONFLICT",
        "Buffered(PA4) must conflict with another PA4 owner.");

    // 6b. DMA DAC colliding with another IRQ:54 owner -> conflict on IRQ:54
    ExpectValidationError(
        () => HardwareProfile.From(new H743DacIrq54ConflictBoard()),
        "IRQ:54",
        "DMA DAC must conflict with another IRQ:54 owner.");

    // 6c. Single-shot DAC (no DMA) coexisting with IRQ:54 owner -> PASS & no OS_DMA
    {
        var profile = HardwareProfile.From(new H743SingleShotDacWithIrq54CoexistBoard());
        Assert(!profile.ConfigRequirements.Any(r => r.Symbol == "OS_DMA" && r.Required),
            "Single-shot DAC board must not pull in OS_DMA and must not claim IRQ:54.");
    }

    // 6d. Two consumers sharing the same Tim.Trigger -> OSCFG_RESOURCE_CONFLICT (tim-trgo)
    ExpectValidationError(
        () => HardwareProfile.From(new H743SharedTimTrgoConflictBoard()),
        "OSCFG_RESOURCE_CONFLICT",
        "Two consumers sharing the same Tim.Trigger must fail with OSCFG_RESOURCE_CONFLICT.");

    // 6d-real. Real AdcStream + Dac sharing the same Tim.Trigger -> OSCFG_RESOURCE_CONFLICT (tim-trgo)
    ExpectValidationError(
        () => HardwareProfile.From(new H743AdcStreamAndDacSharedTimTrgoConflictBoard()),
        "OSCFG_RESOURCE_CONFLICT",
        "AdcStream and Dac sharing the same Tim.Trigger must fail with OSCFG_RESOURCE_CONFLICT.");

    // 6e. Single-sided Trigger without Dma -> OSCFG_TOPOLOGY
    ExpectValidationError(
        () => HardwareProfile.From(new H743DacTriggerWithoutDmaBoard()),
        "OSCFG_TOPOLOGY",
        "DAC with Trigger but no Dma must fail with OSCFG_TOPOLOGY.");

    // 6f. Invalid trigger timer (TIM3) -> OSCFG_TOPOLOGY
    ExpectValidationError(
        () => HardwareProfile.From(new H743DacInvalidTim3Board()),
        "OSCFG_TOPOLOGY",
        "DAC triggered by unsupported TIM3 must fail with OSCFG_TOPOLOGY.");

    // 6g. Reversed dual channel order [CH2, CH1] -> OSCFG_TOPOLOGY
    ExpectValidationError(
        () => HardwareProfile.From(new H743DacReversedChannelsBoard()),
        "OSCFG_TOPOLOGY",
        "Dual-channel DAC with [CH2, CH1] order must fail with OSCFG_TOPOLOGY.");

    // 6h. BDMA domain rejected -> OSCFG_DMA_DOMAIN
    ExpectValidationError(
        () => HardwareProfile.From(new H743DacBdmaRejectedBoard()),
        "OSCFG_DMA_DOMAIN",
        "DAC1 with BDMA stream must fail with OSCFG_DMA_DOMAIN.");

    // 6i. Buffered sample rate > 1 MHz -> OSCFG_VALUE_RANGE
    ExpectValidationError(
        () => HardwareProfile.From(new H743DacOverRateBufferedBoard()),
        "OSCFG_VALUE_RANGE",
        "Buffered DAC sample rate > 1 MHz must fail with OSCFG_VALUE_RANGE.");
}

// 7. Gate 1 Derived Board: AlsoSupport(withDma: true) mainboard + derived dual Buffered DMA board
{
    var main = new H743AlsoSupportDacMainBoard();
    var derived = new H743AlsoSupportDacDerivedBoard();
    var profile = HardwareProfile.From(main, [(derived, "devicetree/derived/with_dac.cs")]);

    var temp = Directory.CreateTempSubdirectory("csconfig-h743-dac-gate1-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string genDir = Path.Combine(temp.FullName, "generated", "typed");
        byte[] mainDtb = File.ReadAllBytes(Path.Combine(genDir, "board.dtb"));
        byte[] derivedDtb = File.ReadAllBytes(Path.Combine(genDir, "h743alsosupportdacderivedboard.dtb"));

        Assert(ReadFingerprintHex(mainDtb) == ReadFingerprintHex(derivedDtb),
            "Gate 1: AlsoSupport(withDma: true) mainboard and DMA derived board must share identical firmware fingerprint.");
    }
    finally
    {
        temp.Delete(recursive: true);
    }
}

// 8. [D4] DacNodeBase compile-time DMA master validation (unsupported SupportedMasterMask & unreachable RW memory window)
{
    ExpectValidationError(
        () => HardwareProfile.From(new SyntheticDacDmaBoard(masterId: 5, supportedMask: 1UL << 1)),
        "OSCFG_DMA_DOMAIN",
        "DacNodeBase must reject DmaMasterId not included in Driver.SupportedMasterMask.");

    ExpectValidationError(
        () => HardwareProfile.From(new SyntheticDacDmaBoard(masterId: 7, supportedMask: 1UL << 7)),
        "OSCFG_DMA_DOMAIN",
        "DacNodeBase must reject DmaMasterId that cannot reach any read-write memory window on chip.");
}

Console.WriteLine("PASS: DacFamilyChecks");
return 0;

static void Assert(bool condition, string message)
{
    if (!condition)
        throw new InvalidOperationException($"ASSERTION FAILED: {message}");
}

static void ExpectValidationError(Action action, string expectedCode, string message)
{
    try
    {
        action();
    }
    catch (Exception ex) when (ex.Message.Contains(expectedCode, StringComparison.Ordinal))
    {
        return;
    }

    throw new InvalidOperationException($"EXPECTED {expectedCode}: {message}");
}

static bool ContainsCIdent(CValue? val) => val switch
{
    null => false,
    CIdent => true,
    CStruct s => s.Fields.Any(f => ContainsCIdent(f.Value)),
    CArray a => a.Items.Any(ContainsCIdent),
    _ => false
};

static string ReadFingerprintHex(byte[] dtb)
{
    using var doc = JsonDocument.Parse(FdtDecoder.DecodeToJson(dtb));
    return doc.RootElement.GetProperty("root").GetProperty("properties")
        .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
}

static string ResolveRepoRoot()
{
    var dir = new DirectoryInfo(Directory.GetCurrentDirectory());
    while (dir is not null)
    {
        if (File.Exists(Path.Combine(dir.FullName, "nuttx", "drivers", "typed", "dac", "CSConfig.cs")))
            return dir.FullName;
        dir = dir.Parent;
    }
    throw new DirectoryNotFoundException("Could not locate repository root.");
}

sealed class FakeDacChip : IChip
{
    public static readonly FakeDacChip Instance = new();
    public string Name => "FAKE_DAC_CHIP";
    public string Architecture => "generic";
    public IReadOnlyDictionary<string, string> Identity => new Dictionary<string, string>
    {
        ["part"] = "FAKE_DAC_CHIP",
        ["nuttx_part"] = "FAKE_DAC_CHIP",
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
        new("MAIN_RAM", 0x24000000UL, 0x24000000UL, 512UL * 1024UL,
            (1UL << 0) | (1UL << 1),
            MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32u)
    ];
    public IReadOnlyList<IProviderNode> Providers => [FakeDacNode.ClockProvider];
}

sealed class FakeDacClockPlan : IClockPlan
{
    public ulong SystemClockHz => 100_000_000UL;
    public CValue Config => new CStruct(
        new CType("fake_clk_t", "<stdint.h>"),
        [new CField("sys_hz", new CInt(SystemClockHz, CIntKind.U64))]);
    public void Validate(ValidationContext ctx, IChip chip) { }
}

sealed record FakeDacProvider(string Symbol, string Header, ResourceKind Kind, CValue? ConfigSchema = null) : IProviderNode
{
    public CType ConfigType => new($"{Symbol}_config_t", Header);
}

sealed record FakeDacNode : DacNodeBase
{
    public static readonly IProviderNode ClockProvider = new FakeDacProvider(
        "fake_dac_clk", "<stdint.h>", ResourceKind.Clock,
        new CStruct(new CType("fake_dac_clk_config_t", "<stdint.h>"), [new CField("id", new CInt(0UL, CIntKind.U32))]));

    public static readonly DriverRef DacDriver = new(
        "fake_dac_driver",
        "test,fake-dac",
        "<stdint.h>",
        "FAKE_DAC",
        DacFamily.Ref,
        ConfigSchema: new CStruct(
            new CType("fake_dac_driver_config_t", "<stdint.h>"),
            [new CField("id", new CInt(0UL, CIntKind.U32))]),
        SupportsPoll: true,
        SupportsIrq: false,
        SupportsDma: false);

    public FakeDacNode(string name) : base(name) { }

    public override DriverRef Driver => DacDriver;
    public override byte ResolutionBits => 12;
    public override byte ChannelCount => 1;
    public override uint FullScaleCode => 4095u;
    public override uint VrefMv => 3300u;
    public override DacCaps Caps => DacCaps.Readback | DacCaps.SelfCalibrate;
    public override IReadOnlyList<DacOutputMode> ChannelOutputModes => [DacOutputMode.Buffered];
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => new CStruct(DacDriver.ConfigType, [new CField("id", new CInt(0UL, CIntKind.U32))]);
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed record FakeNonDacNode : RngNodeBase
{
    public static readonly DriverRef Drv = new(
        "fake_non_dac", "test,fake-non-dac", "<stdint.h>", "FAKE_NON_DAC", RngFamily.Ref,
        ConfigSchema: new CStruct(new CType("fake_non_dac_t", "<stdint.h>"), [new CField("id", new CInt(0UL, CIntKind.U32))]));

    public FakeNonDacNode(string name) : base(name) { }
    public override DriverRef Driver => Drv;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => new CStruct(Drv.ConfigType, [new CField("id", new CInt(0UL, CIntKind.U32))]);
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed class FakeDacMainBoard : BoardDefinition
{
    public override IChip Chip => FakeDacChip.Instance;
    public override IClockPlan Clock => new FakeDacClockPlan();
    public override IEnumerable<IDeviceNode> Devices => [new FakeDacNode("dac0")];
    public override Aliases Aliases => [Alias.Optional("dac", "dac0")];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL) };
}

sealed class FakeDacDerivedOmittedBoard : DerivedBoard<FakeDacMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices => [];
    public override Aliases Aliases => Aliases.Empty;
}

sealed record SyntheticDmaDacNode : DacNodeBase
{
    private readonly DriverRef driver;
    private readonly byte masterId;

    public SyntheticDmaDacNode(string name, byte masterId, ulong supportedMask) : base(name)
    {
        this.masterId = masterId;
        driver = new DriverRef(
            Symbol: "synth_dma_dac_driver",
            Compatible: "test,synth-dma-dac",
            Header: "<stdint.h>",
            ConfigSymbol: "SYNTH_DMA_DAC",
            Family: DacFamily.Ref,
            ConfigSchema: new CStruct(new CType("synth_dma_dac_cfg_t", "<stdint.h>"), [new CField("id", new CInt(0UL, CIntKind.U32))]),
            SupportsPoll: true,
            SupportsIrq: false,
            SupportsDma: true,
            SupportedMasterMask: supportedMask);
    }

    public override DriverRef Driver => driver;
    public override byte ResolutionBits => 12;
    public override byte ChannelCount => 1;
    public override uint FullScaleCode => 4095u;
    public override uint VrefMv => 3300u;
    public override uint StreamSampleHz => 48_000u;
    public override uint MaxStreamSamples => 1024u;
    public override DacCaps Caps => DacCaps.Readback | DacCaps.DmaStream;
    public override byte StreamChannelMask => 0x01;
    public override byte DmaMasterId => masterId;
    public override IReadOnlyList<DacOutputMode> ChannelOutputModes => [DacOutputMode.Buffered];
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => new CStruct(driver.ConfigType, [new CField("id", new CInt(0UL, CIntKind.U32))]);
    protected override IChip? Chip => FakeDacChip.Instance;
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed class SyntheticDacDmaBoard(byte masterId, ulong supportedMask) : BoardDefinition
{
    public override IChip Chip => FakeDacChip.Instance;
    public override IClockPlan Clock => new FakeDacClockPlan();
    public override IEnumerable<IDeviceNode> Devices => [new SyntheticDmaDacNode("dac_dma0", masterId, supportedMask)];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL) };
}

static class H7TestClocks
{
    internal static H743ClockPlan H743Default() => new()
    {
        HseCrystalHz = 25_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 5, Pll1N = 192, Pll1P = 2,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };

    internal static H723ClockPlan H723Default() => new()
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
}

sealed class H743DacDualDmaBoard : BoardDefinition
{
    private readonly Tim tim6 = Tim.Trigger("tim6", STM32H743XIH6.Chip.TIM6, sampleHz: 48_000);

    public override IChip Chip => STM32H743XIH6.Chip;
    public override IClockPlan Clock => H7TestClocks.H743Default();
    public override IEnumerable<IDeviceNode> Devices =>
    [
        tim6,
        new Dac("dac0", STM32H743XIH6.Chip.DAC1)
        {
            Channels = [DacChannelSpec.Buffered(STM32H743XIH6.Chip.PA4), DacChannelSpec.Buffered(STM32H743XIH6.Chip.PA5)],
            Trigger = DacTrigger.TimTrgo(tim6),
            Dma = STM32H743XIH6.Chip.DMA1.Stream4
        }
    ];
    public override Aliases Aliases => [Alias.Optional("dac", "dac0")];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x081E0000UL, 0x20000UL) };
}

sealed class H723DacInternalWithPa4Pa5GpioBoard : BoardDefinition
{
    private readonly Tim tim7 = Tim.Trigger("tim7", STM32H723ZGT6.Chip.TIM7, sampleHz: 50_000);

    public override IChip Chip => STM32H723ZGT6.Chip;
    public override IClockPlan Clock => H7TestClocks.H723Default();
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Gpio("pa4_user", STM32H723ZGT6.Chip.PA4.ActiveHigh(), GpioMode.Output()),
        new Gpio("pa5_user", STM32H723ZGT6.Chip.PA5.ActiveHigh(), GpioMode.Output()),
        tim7,
        new Dac("dac0", STM32H723ZGT6.Chip.DAC1)
        {
            Channels = [DacChannelSpec.InternalOnly(1), DacChannelSpec.InternalOnly(2)],
            Trigger = DacTrigger.TimTrgo(tim7),
            Dma = STM32H723ZGT6.Chip.DMA1.Stream7
        }
    ];
    public override Aliases Aliases => [Alias.Optional("dac", "dac0")];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL) };
}

sealed class H723DacBufferedConflictWithPa4Board : BoardDefinition
{
    public override IChip Chip => STM32H723ZGT6.Chip;
    public override IClockPlan Clock => H7TestClocks.H723Default();
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Gpio("pa4_user", STM32H723ZGT6.Chip.PA4.ActiveHigh(), GpioMode.Output()),
        new Dac("dac0", STM32H723ZGT6.Chip.DAC1)
        {
            Channels = [DacChannelSpec.Buffered(STM32H723ZGT6.Chip.PA4)]
        }
    ];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL) };
}

sealed record FakeIrq54Claimant : DeviceNode
{
    public static readonly DriverRef Drv = new(
        "fake_irq54_drv", "test,fake-irq54", "<stdint.h>", "FAKE_IRQ54", NoneFamily.Ref,
        ConfigSchema: new CStruct(new CType("fake_irq54_t", "<stdint.h>"), [new CField("id", new CInt(0UL, CIntKind.U32))]));

    public FakeIrq54Claimant(string name) : base(name, "", "") { }
    public override FamilyRef Family => NoneFamily.Ref;
    public override DriverRef Driver => Drv;
    public override InitLevel Level => InitLevel.Bus;
    public override CValue FamilyConfig => CNull.Value;
    public override CValue HwConfig => new CStruct(Drv.ConfigType, [new CField("id", new CInt(0UL, CIntKind.U32))]);
    public override IEnumerable<ResourceUse> Resources =>
    [
        new ResourceUse(
            Stm32H7Providers.Irq,
            new CStruct(Stm32H7Providers.Irq.ConfigType, [new CField("irqn", new CInt(54UL, CIntKind.I32)), new CField("priority", new CInt(10UL, CIntKind.U8))]),
            [new ResourceKey("irq", "IRQ:54")])
    ];
    public override void Validate(ValidationContext ctx) { }
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed class H743DacIrq54ConflictBoard : BoardDefinition
{
    private readonly Tim tim6 = Tim.Trigger("tim6", STM32H743XIH6.Chip.TIM6, sampleHz: 48_000);
    public override IChip Chip => STM32H743XIH6.Chip;
    public override IClockPlan Clock => H7TestClocks.H743Default();
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeIrq54Claimant("irq54_other"),
        tim6,
        new Dac("dac0", STM32H743XIH6.Chip.DAC1)
        {
            Channels = [DacChannelSpec.Buffered(STM32H743XIH6.Chip.PA4)],
            Trigger = DacTrigger.TimTrgo(tim6),
            Dma = STM32H743XIH6.Chip.DMA1.Stream4
        }
    ];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x081E0000UL, 0x20000UL) };
}

sealed class H743SingleShotDacWithIrq54CoexistBoard : BoardDefinition
{
    public override IChip Chip => STM32H743XIH6.Chip;
    public override IClockPlan Clock => H7TestClocks.H743Default();
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeIrq54Claimant("irq54_other"),
        new Dac("dac0", STM32H743XIH6.Chip.DAC1)
        {
            Channels = [DacChannelSpec.Buffered(STM32H743XIH6.Chip.PA4)]
        }
    ];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x081E0000UL, 0x20000UL) };
}

sealed record FakeTimTrgoClaimant : DeviceNode
{
    public static readonly DriverRef Drv = new(
        "fake_trgo_drv", "test,fake-trgo", "<stdint.h>", "FAKE_TRGO", NoneFamily.Ref,
        ConfigSchema: new CStruct(new CType("fake_trgo_t", "<stdint.h>"), [new CField("id", new CInt(0UL, CIntKind.U32))]));

    public FakeTimTrgoClaimant(string devName, string timName) : base(devName, "", "")
    {
        TimName = timName;
    }

    public string TimName { get; }

    public override FamilyRef Family => NoneFamily.Ref;
    public override DriverRef Driver => Drv;
    public override InitLevel Level => InitLevel.Bus;
    public override CValue FamilyConfig => CNull.Value;
    public override CValue HwConfig => new CStruct(Drv.ConfigType, [new CField("id", new CInt(0UL, CIntKind.U32))]);
    public override IEnumerable<ResourceUse> Resources => [];
    public override void Validate(ValidationContext ctx)
    {
        ctx.Claim(new ResourceKey("tim-trgo", TimName), Source, Name, "OSCFG_RESOURCE_CONFLICT");
    }
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed class H743SharedTimTrgoConflictBoard : BoardDefinition
{
    private readonly Tim tim6 = Tim.Trigger("tim6", STM32H743XIH6.Chip.TIM6, sampleHz: 48_000);
    public override IChip Chip => STM32H743XIH6.Chip;
    public override IClockPlan Clock => H7TestClocks.H743Default();
    public override IEnumerable<IDeviceNode> Devices =>
    [
        tim6,
        new FakeTimTrgoClaimant("other_trgo", "tim6"),
        new Dac("dac0", STM32H743XIH6.Chip.DAC1)
        {
            Channels = [DacChannelSpec.Buffered(STM32H743XIH6.Chip.PA4)],
            Trigger = DacTrigger.TimTrgo(tim6),
            Dma = STM32H743XIH6.Chip.DMA1.Stream4
        }
    ];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x081E0000UL, 0x20000UL) };
}

sealed class H743AdcStreamAndDacSharedTimTrgoConflictBoard : BoardDefinition
{
    private readonly Tim tim6 = Tim.Trigger("tim6", STM32H743XIH6.Chip.TIM6, sampleHz: 48_000);
    public override IChip Chip => STM32H743XIH6.Chip;
    public override IClockPlan Clock { get; } = new H743ClockPlan
    {
        HseCrystalHz = 25_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 5, Pll1N = 192, Pll1P = 2,
        Pll2M = 5, Pll2N = 80, Pll2P = 8,
        AdcSource = AdcClockSource.Pll2P,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override IEnumerable<IDeviceNode> Devices =>
    [
        tim6,
        new AdcStream("adc1_wave", STM32H743XIH6.Chip.ADC1)
        {
            Resolution = AdcResolution.Bits16,
            Trigger = AdcTrigger.TimTrgo(tim6),
            Dma = STM32H743XIH6.Chip.DMA1.Stream5,
            RingFrames = 256,
            Channels = [AdcChannelSpec.SingleEnded(STM32H743XIH6.Chip.PA6)]
        },
        new Dac("dac0", STM32H743XIH6.Chip.DAC1)
        {
            Channels = [DacChannelSpec.Buffered(STM32H743XIH6.Chip.PA4)],
            Trigger = DacTrigger.TimTrgo(tim6),
            Dma = STM32H743XIH6.Chip.DMA1.Stream4
        }
    ];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x081E0000UL, 0x20000UL) };
}

sealed class H743DacTriggerWithoutDmaBoard : BoardDefinition
{
    private readonly Tim tim6 = Tim.Trigger("tim6", STM32H743XIH6.Chip.TIM6, sampleHz: 48_000);
    public override IChip Chip => STM32H743XIH6.Chip;
    public override IClockPlan Clock => H7TestClocks.H743Default();
    public override IEnumerable<IDeviceNode> Devices =>
    [
        tim6,
        new Dac("dac0", STM32H743XIH6.Chip.DAC1)
        {
            Channels = [DacChannelSpec.Buffered(STM32H743XIH6.Chip.PA4)],
            Trigger = DacTrigger.TimTrgo(tim6)
        }
    ];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x081E0000UL, 0x20000UL) };
}

sealed class H743DacInvalidTim3Board : BoardDefinition
{
    private readonly Tim tim3 = Tim.Trigger("tim3", STM32H743XIH6.Chip.TIM3, sampleHz: 48_000);
    public override IChip Chip => STM32H743XIH6.Chip;
    public override IClockPlan Clock => H7TestClocks.H743Default();
    public override IEnumerable<IDeviceNode> Devices =>
    [
        tim3,
        new Dac("dac0", STM32H743XIH6.Chip.DAC1)
        {
            Channels = [DacChannelSpec.Buffered(STM32H743XIH6.Chip.PA4)],
            Trigger = DacTrigger.TimTrgo(tim3),
            Dma = STM32H743XIH6.Chip.DMA1.Stream4
        }
    ];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x081E0000UL, 0x20000UL) };
}

sealed class H743DacReversedChannelsBoard : BoardDefinition
{
    public override IChip Chip => STM32H743XIH6.Chip;
    public override IClockPlan Clock => H7TestClocks.H743Default();
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Dac("dac0", STM32H743XIH6.Chip.DAC1)
        {
            Channels = [DacChannelSpec.Buffered(STM32H743XIH6.Chip.PA5), DacChannelSpec.Buffered(STM32H743XIH6.Chip.PA4)]
        }
    ];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x081E0000UL, 0x20000UL) };
}

sealed class H743DacBdmaRejectedBoard : BoardDefinition
{
    private readonly Tim tim6 = Tim.Trigger("tim6", STM32H743XIH6.Chip.TIM6, sampleHz: 48_000);
    public override IChip Chip => STM32H743XIH6.Chip;
    public override IClockPlan Clock => H7TestClocks.H743Default();
    public override IEnumerable<IDeviceNode> Devices =>
    [
        tim6,
        new Dac("dac0", STM32H743XIH6.Chip.DAC1)
        {
            Channels = [DacChannelSpec.Buffered(STM32H743XIH6.Chip.PA4)],
            Trigger = DacTrigger.TimTrgo(tim6),
            Dma = STM32H743XIH6.Chip.BDMA.Channel0
        }
    ];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x081E0000UL, 0x20000UL) };
}

sealed class H743DacOverRateBufferedBoard : BoardDefinition
{
    private readonly Tim tim6 = Tim.Trigger("tim6", STM32H743XIH6.Chip.TIM6, sampleHz: 1_200_000);
    public override IChip Chip => STM32H743XIH6.Chip;
    public override IClockPlan Clock => H7TestClocks.H743Default();
    public override IEnumerable<IDeviceNode> Devices =>
    [
        tim6,
        new Dac("dac0", STM32H743XIH6.Chip.DAC1)
        {
            Channels = [DacChannelSpec.Buffered(STM32H743XIH6.Chip.PA4)],
            Trigger = DacTrigger.TimTrgo(tim6),
            Dma = STM32H743XIH6.Chip.DMA1.Stream4
        }
    ];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x081E0000UL, 0x20000UL) };
}

sealed class H743AlsoSupportDacMainBoard : BoardDefinition
{
    public override IChip Chip => STM32H743XIH6.Chip;
    public override IClockPlan Clock => H7TestClocks.H743Default();
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x081E0000UL, 0x20000UL),
        AlsoSupport =
        [
            Tim.Support(maxDevices: 1),
            Dac.Support(maxDevices: 1, withDma: true)
        ],
        OptionalAliases = [("dac", DacFamily.Ref)]
    };
}

sealed class H743AlsoSupportDacDerivedBoard : DerivedBoard<H743AlsoSupportDacMainBoard>
{
    private readonly Tim tim6 = Tim.Trigger("tim6", STM32H743XIH6.Chip.TIM6, sampleHz: 48_000);
    public override IEnumerable<IDeviceNode> Devices =>
    [
        tim6,
        new Dac("dac0", STM32H743XIH6.Chip.DAC1)
        {
            Channels = [DacChannelSpec.Buffered(STM32H743XIH6.Chip.PA4), DacChannelSpec.Buffered(STM32H743XIH6.Chip.PA5)],
            Trigger = DacTrigger.TimTrgo(tim6),
            Dma = STM32H743XIH6.Chip.DMA1.Stream4
        }
    ];
    public override Aliases Aliases => [Alias.Bind("dac", "dac0")];
}
