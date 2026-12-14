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

// 1. Registry SSOT, session-parked flag, reset hook, RgbPanel presets, and DisplayBacklight union
{
    Assert(NuttXFamilyRegistry.IsSupported("display") &&
           NuttXFamilyRegistry.MapCFamilyEnumMacro("display") == "OS_FAMILY_DISPLAY" &&
           NuttXFamilyRegistry.IsSessionParked("display") &&
           NuttXFamilyRegistry.MapResetFunction("display") == "os_display_family_reset" &&
           NuttXFamilyRegistry.TryGetPackage(DisplayFamily.Ref, out var pkg) &&
           ReferenceEquals(pkg, DisplayFamily.Package),
        "DisplayFamily must be registered in NuttXFamilyRegistry with SessionParked=true and os_display_family_reset.");

    Assert(TestPanels.Panel800x480.Width == 800 && TestPanels.Panel800x480.Height == 480 &&
           TestPanels.Panel480x272.Width == 480 && TestPanels.Panel480x272.Height == 272 &&
           TestPanels.Panel480x272.DefaultFormat == DisplayPixelFormat.Rgb565,
        "RgbPanel record geometry and defaults mismatch.");

    var fmt565 = DisplayFamily.MapPixelFormat(DisplayPixelFormat.Rgb565);
    var fmt888 = DisplayFamily.MapPixelFormat(DisplayPixelFormat.Rgb888);
    var fmtXrgb = DisplayFamily.MapPixelFormat(DisplayPixelFormat.Xrgb8888);
    var fmtArgb = DisplayFamily.MapPixelFormat(DisplayPixelFormat.Argb8888);
    Assert(fmt565.Name == "OS_PIXEL_FMT_RGB565" && fmt565.NumericValue == 1UL &&
           fmt565.Header == "<nuttx/typed/surface.h>" &&
           fmt888.Name == "OS_PIXEL_FMT_RGB888" && fmt888.NumericValue == 2UL &&
           fmtXrgb.Name == "OS_PIXEL_FMT_XRGB8888" && fmtXrgb.NumericValue == 3UL &&
           fmtArgb.Name == "OS_PIXEL_FMT_ARGB8888" && fmtArgb.NumericValue == 4UL,
        "DisplayFamily.MapPixelFormat must emit OS_PIXEL_FMT_* from <nuttx/typed/surface.h> with preserved values 1..4.");

    var blNone = DisplayBacklight.None;
    Assert(blNone.Kind == DisplayBacklightKind.None && blNone.Device is null, "DisplayBacklight.None mismatch.");

    // Non-scanout display: PixelClockHz == 0 omits "@ 0.00 MHz" and UsesDmaTransport defaults to false
    var spiDisp = new FakeSpiLcdNode("oled0");
    Assert(!spiDisp.UsesHardwareScanout && !spiDisp.UsesDmaTransport && spiDisp.PixelClockHz == 0u,
        "Non-scanout DisplayNodeBase must default UsesDmaTransport=false and PixelClockHz=0.");
    string? spiDesc = DisplayFamily.Package.DescribeDevice(spiDisp);
    Assert(spiDesc is not null && !spiDesc.Contains("0.00 MHz", StringComparison.Ordinal) &&
           spiDesc.Contains("128x64 Rgb565", StringComparison.Ordinal),
        $"Non-scanout DescribeDevice must omit '@ 0.00 MHz' (got: '{spiDesc}').");
}

// 2. Positive: 32-bit SDRAM @ 100 MHz + 1024x600 RGB888 (59% bandwidth) + PWM backlight + Derived board with GPIO reset & 480x272
{
    var mainBoard = new DisplayMainBoard(sdramWidthBits: 32u, sdramClockHz: 100_000_000UL, panel: TestPanels.Panel1024x600);
    var derivedBoard = new DisplayDerivedBoardWithReset();
    var profile = HardwareProfile.From(mainBoard, [(derivedBoard, "devicetree/derived/panel_480.cs")]);

    var temp = Directory.CreateTempSubdirectory("csconfig-display-test-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string genDir = Path.Combine(temp.FullName, "generated", "typed");
        string fwC = File.ReadAllText(Path.Combine(genDir, "typed_firmware.c"));
        string devH = File.ReadAllText(Path.Combine(genDir, "devices.h"));
        byte[] mainDtb = File.ReadAllBytes(Path.Combine(genDir, "board.dtb"));
        byte[] derivedDtb = File.ReadAllBytes(Path.Combine(genDir, "displayderivedboardwithreset.dtb"));

        // Verify typed_firmware.c emits .name + OS_FAMILY_DISPLAY with OS_FAMILY_FLAG_SESSION_PARKED, reset, dev_pool, REF_NODE fields,
        // and teardown-safe ordering (GPIO -> PWM -> DISPLAY in g_os_families[] so reverse-order teardown resets DISPLAY first)!
        Assert(fwC.Contains(".name = \"gpio\"", StringComparison.Ordinal) &&
               fwC.Contains(".name = \"pwm\"", StringComparison.Ordinal) &&
               fwC.Contains(".name = \"display\"", StringComparison.Ordinal) &&
               fwC.Contains("OS_FAMILY_DISPLAY", StringComparison.Ordinal) &&
               fwC.Contains("OS_FAMILY_FLAG_SESSION_PARKED", StringComparison.Ordinal) &&
               fwC.Contains("os_display_family_reset", StringComparison.Ordinal) &&
               fwC.Contains("g_os_display_devs[1u]", StringComparison.Ordinal) &&
               fwC.Contains("OS_FIELD(os_display_family_config_t, reset_gpio_dev, REF_NODE)", StringComparison.Ordinal) &&
               fwC.Contains("OS_FIELD(os_display_family_config_t, backlight_dev, REF_NODE)", StringComparison.Ordinal) &&
               fwC.Contains("OS_DTB_FIELD_REF_NODE", StringComparison.Ordinal),
            "typed_firmware.c missing expected OS_FAMILY_DISPLAY emission.");

        int famTblStart = fwC.IndexOf("g_os_families[]", StringComparison.Ordinal);
        int idxGpioFam = fwC.IndexOf(".name = \"gpio\"", famTblStart, StringComparison.Ordinal);
        int idxPwmFam = fwC.IndexOf(".name = \"pwm\"", famTblStart, StringComparison.Ordinal);
        int idxDispFam = fwC.IndexOf(".name = \"display\"", famTblStart, StringComparison.Ordinal);
        Assert(famTblStart >= 0 && idxGpioFam > famTblStart && idxPwmFam > idxGpioFam && idxDispFam > idxPwmFam,
            "g_os_families[] must order gpio < pwm < display so reverse-order boot.c teardown resets display before pwm/gpio.");

        Assert(devH.Contains("OS_ALIAS_DISPLAY", StringComparison.Ordinal) &&
               devH.Contains("os_display_alias", StringComparison.Ordinal) &&
               devH.Contains("<nuttx/typed/display.h>", StringComparison.Ordinal),
            "devices.h missing expected OS_ALIAS_DISPLAY declaration.");

        // Verify firmware fingerprint invariance across main (reset=null, 1024x600) and derived (reset=lcd_rst, 480x272)
        using var mainDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(mainDtb));
        using var derivedDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(derivedDtb));
        string mainFp = mainDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        string derivedFp = derivedDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        Assert(mainFp == derivedFp, "Main and derived DTBs must share exact firmware-fingerprint.");

        // Verify derived board DTB encodes non-empty phandle for reset_gpio_dev while main board encodes empty (CNull)
        var mainLcdFam = mainDoc.RootElement.GetProperty("root").GetProperty("nodes")
            .GetProperty("devices").GetProperty("nodes").GetProperty("lcd0")
            .GetProperty("nodes").GetProperty("family-config").GetProperty("properties");
        Assert(mainLcdFam.GetProperty("reset_gpio_dev").GetProperty("type").GetString() == "empty" &&
               mainLcdFam.GetProperty("backlight_dev").GetProperty("type").GetString() == "u32",
            "Main board lcd0 must encode null reset_gpio_dev (empty) and non-null PWM backlight_dev (u32 phandle).");

        var derivedLcdFam = derivedDoc.RootElement.GetProperty("root").GetProperty("nodes")
            .GetProperty("devices").GetProperty("nodes").GetProperty("lcd0")
            .GetProperty("nodes").GetProperty("family-config").GetProperty("properties");
        Assert(derivedLcdFam.GetProperty("reset_gpio_dev").GetProperty("type").GetString() == "u32" &&
               derivedLcdFam.GetProperty("backlight_dev").GetProperty("type").GetString() == "u32",
            "Derived board lcd0 must encode both reset_gpio_dev and backlight_dev as u32 phandles.");

        // Verify CONFIG_OS_DISPLAY & CONFIG_OS_DMA are derived read-only requirements!
        Assert(profile.ConfigRequirements.Any(r => r.Symbol == "OS_DISPLAY" && r.Required) &&
               profile.ConfigRequirements.Any(r => r.Symbol == "OS_DMA" && r.Required),
            "HardwareProfile must require OS_DISPLAY and OS_DMA.");
    }
    finally
    {
        temp.Delete(recursive: true);
    }
}

// 3. Compile-time SDRAM Bandwidth Auto-Discovery Gate (OSCFG_DISPLAY_BANDWIDTH)
{
    // 3a. 16-bit SDRAM @ 100 MHz (130 MB/s effective) + 1024x600 RGB888 (153.6 MB/s -> 118% > 90%) => ERROR!
    bool threw = false;
    try
    {
        _ = HardwareProfile.From(new DisplayMainBoard(sdramWidthBits: 16u, sdramClockHz: 100_000_000UL, panel: TestPanels.Panel1024x600));
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_DISPLAY_BANDWIDTH", StringComparison.Ordinal))
    {
        threw = true;
    }
    Assert(threw, "16-bit SDRAM + 1024x600 RGB888 must fail with OSCFG_DISPLAY_BANDWIDTH.");

    // 3b. 32-bit SDRAM @ 100 MHz (260 MB/s effective) + 1024x600 XRGB8888 (204.8 MB/s -> 78.8%, in (75%, 90%]) => WARNING (passes without error!)
    var xrgbPanel = TestPanels.Panel1024x600 with { DefaultFormat = DisplayPixelFormat.Xrgb8888 };
    var warnBoard = new DisplayMainBoard(sdramWidthBits: 32u, sdramClockHz: 100_000_000UL, panel: xrgbPanel);
    var warnProfile = HardwareProfile.From(warnBoard);
    var warnCtx = new ValidationContext();
    warnProfile.MainPlatform.Validate(warnCtx);
    Assert(!warnCtx.HasErrors &&
           warnCtx.Warnings.Count(w => w.Category == "OSCFG_DISPLAY_BANDWIDTH") == 1,
        "32-bit SDRAM + 1024x600 XRGB8888 (78.8%) must emit exactly one OSCFG_DISPLAY_BANDWIDTH warning without error.");

    // 3c. Explicit IChip.CompileBoardDevices() SDRAM auto-discovery (non-IExternalRamBandwidthProvider SDRAM node)
    var customChipBoard = new CustomCompileBoardDevicesBandwidthBoard();
    bool customThrew = false;
    try
    {
        _ = HardwareProfile.From(customChipBoard);
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_DISPLAY_BANDWIDTH", StringComparison.Ordinal))
    {
        customThrew = true;
    }
    Assert(customThrew, "IChip.CompileBoardDevices() bandwidth check must report OSCFG_DISPLAY_BANDWIDTH.");
}

// 4. Negative validation: invalid RgbPanel (VFP == 0) & invalid brightness
{
    var badPanel = TestPanels.Panel480x272 with { Vfp = 0 };
    bool threwVfp = false;
    try
    {
        _ = HardwareProfile.From(new DisplayMainBoard(sdramWidthBits: 32u, sdramClockHz: 100_000_000UL, panel: badPanel));
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("VFP must be >= 1", StringComparison.Ordinal))
    {
        threwVfp = true;
    }
    Assert(threwVfp, "Panel with VFP == 0 must be rejected.");
}

// 5. DAG Topological Probe Ordering for CRefNode ("z_pwm_bl0" MUST be emitted BEFORE "a_lcd0" in DTB!)
{
    var dagProfile = HardwareProfile.From(new ReverseAlphaBacklightBoard());
    var orderedNames = dagProfile.MainPlatform.Devices.Select(d => d.Name).ToArray();
    int idxBlPlatform = Array.IndexOf(orderedNames, "z_pwm_bl0");
    int idxLcdPlatform = Array.IndexOf(orderedNames, "a_lcd0");
    Assert(idxBlPlatform >= 0 && idxLcdPlatform > idxBlPlatform,
        $"MainPlatform.Devices must order CRefNode target 'z_pwm_bl0' before consumer 'a_lcd0', got [{string.Join(", ", orderedNames)}].");

    byte[] dtb = PlatformDtbWriter.Write(dagProfile.MainPlatform, new byte[PlatformDtbWriter.FingerprintSize]);
    using var doc = JsonDocument.Parse(FdtDecoder.DecodeToJson(dtb));
    var dtbDeviceNames = doc.RootElement.GetProperty("root").GetProperty("nodes")
        .GetProperty("devices").GetProperty("nodes").EnumerateObject()
        .Select(p => p.Name)
        .ToArray();
    int idxBlDtb = Array.IndexOf(dtbDeviceNames, "z_pwm_bl0");
    int idxLcdDtb = Array.IndexOf(dtbDeviceNames, "a_lcd0");
    Assert(idxBlDtb >= 0 && idxLcdDtb > idxBlDtb,
        $"DTB /devices must emit 'z_pwm_bl0' BEFORE 'a_lcd0', got [{string.Join(", ", dtbDeviceNames)}].");
}

// 6. Negative DAG checks: CRefNode cycle detection & CRefNode InitLevel inversion (OSCFG_TOPOLOGY)
{
    bool cycleThrew = false;
    try
    {
        _ = HardwareProfile.From(new CyclicCRefBoard());
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal) &&
                                          ex.Message.Contains("Cyclic", StringComparison.OrdinalIgnoreCase))
    {
        cycleThrew = true;
    }
    Assert(cycleThrew, "Cyclic CRefNode dependency must fail with OSCFG_TOPOLOGY.");

    bool levelThrew = false;
    try
    {
        _ = HardwareProfile.From(new InvertedInitLevelCRefBoard());
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal) &&
                                          ex.Message.Contains("cannot precede referenced device", StringComparison.Ordinal))
    {
        levelThrew = true;
    }
    Assert(levelThrew, "CRefNode targeting higher InitLevel must fail with OSCFG_TOPOLOGY.");
}

// 7. DisplayFamily.Support() must unconditionally emit OS_DMA (display depends on surface/DMA core)
//    while leaving RequestedTransports null when driver.SupportsDma == false
{
    var nonDmaSpiLcdDriver = new DriverRef(
        "fake_nodma_spilcd", "test,fake-nodma-spilcd", "<stdint.h>", "FAKE_NODMA_SPILCD", DisplayFamily.Ref,
        SupportsDma: false);
    var nonDmaSupport = DisplayFamily.Support(nonDmaSpiLcdDriver);
    Assert(nonDmaSupport.ExtraConfigSymbols is not null &&
           nonDmaSupport.ExtraConfigSymbols.Contains("OS_DMA", StringComparer.Ordinal) &&
           nonDmaSupport.RequestedTransports is null,
        "DisplayFamily.Support() must emit OS_DMA unconditionally while leaving RequestedTransports null when driver.SupportsDma == false.");

    var dmaSupport = DisplayFamily.Support(FakeLtdcNode.LtdcDriver);
    Assert(dmaSupport.ExtraConfigSymbols is not null &&
           dmaSupport.ExtraConfigSymbols.Contains("OS_DMA", StringComparer.Ordinal),
        "DisplayFamily.Support() must emit OS_DMA when driver.SupportsDma == true.");
}

// 8. Multi-layer MaxLayers ABI bounds, DescribeDevice formatting, non-scanout rejection, and fingerprint invariance
{
    Assert(DisplayFamily.MaxLayersAbi == 32, "DisplayFamily.MaxLayersAbi must be 32.");

    var defaultSpi = new FakeSpiLcdNode("oled_default");
    Assert(defaultSpi.MaxLayers == 1, "DisplayNodeBase.MaxLayers must default to 1.");
    string? defaultSpiDesc = DisplayFamily.Package.DescribeDevice(defaultSpi);
    Assert(defaultSpiDesc is not null && !defaultSpiDesc.Contains("layers", StringComparison.Ordinal),
        $"Single-layer DescribeDevice must omit layer suffix (got: '{defaultSpiDesc}').");

    var dualScanout = new FakeLtdcNode("lcd_dual", TestPanels.Panel480x272, DisplayBacklight.None) { MaxLayers = 2 };
    string? dualDesc = DisplayFamily.Package.DescribeDevice(dualScanout);
    Assert(dualDesc is not null && dualDesc.Contains(", 2 layers", StringComparison.Ordinal),
        $"Multi-layer DescribeDevice must append ', 2 layers' (got: '{dualDesc}').");
    var validCtx = new ValidationContext();
    dualScanout.Validate(validCtx);
    Assert(!validCtx.HasErrors, "Hardware-scanout display with MaxLayers = 2 must validate cleanly.");

    var zeroLayers = new FakeLtdcNode("lcd_zero", TestPanels.Panel480x272, DisplayBacklight.None) { MaxLayers = 0 };
    var zeroCtx = new ValidationContext();
    zeroLayers.Validate(zeroCtx);
    Assert(zeroCtx.Errors.Count == 1 &&
           zeroCtx.Errors[0].Category == "OSCFG_VALUE_RANGE" &&
           zeroCtx.Errors[0].Description.Contains("[1..32]", StringComparison.Ordinal),
        "MaxLayers = 0 must emit a single OSCFG_VALUE_RANGE error referencing [1..32].");

    var overAbiLayers = new FakeLtdcNode("lcd_over", TestPanels.Panel480x272, DisplayBacklight.None) { MaxLayers = 33 };
    var overCtx = new ValidationContext();
    overAbiLayers.Validate(overCtx);
    Assert(overCtx.Errors.Count == 1 &&
           overCtx.Errors[0].Category == "OSCFG_VALUE_RANGE" &&
           overCtx.Errors[0].Description.Contains("[1..32]", StringComparison.Ordinal),
        "MaxLayers = 33 must emit a single OSCFG_VALUE_RANGE error referencing [1..32].");

    var badSpi = new FakeSpiLcdNode("oled_bad") { MaxLayers = 2 };
    var badSpiCtx = new ValidationContext();
    badSpi.Validate(badSpiCtx);
    Assert(badSpiCtx.Errors.Count == 1 &&
           badSpiCtx.Errors[0].Category == "OSCFG_VALUE_RANGE" &&
           badSpiCtx.Errors[0].Description.Contains("does not support MaxLayers > 1", StringComparison.Ordinal),
        "Non-scanout display with MaxLayers = 2 must emit a single OSCFG_VALUE_RANGE error.");

    // Main board (MaxLayers = 2) and derived board (MaxLayers = 1) must share exact firmware-fingerprint!
    var dualMain = new DisplayMainBoard(sdramWidthBits: 32u, sdramClockHz: 100_000_000UL, panel: TestPanels.Panel1024x600, maxLayers: 2);
    var singleDerived = new DisplayDerivedSingleLayerBoard();
    var multiLayerProfile = HardwareProfile.From(dualMain, [(singleDerived, "devicetree/derived/single_layer.cs")]);
    var temp = Directory.CreateTempSubdirectory("csconfig-display-ovl-test-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, multiLayerProfile);
        string genDir = Path.Combine(temp.FullName, "generated", "typed");
        byte[] mainDtb = File.ReadAllBytes(Path.Combine(genDir, "board.dtb"));
        byte[] derivedDtb = File.ReadAllBytes(Path.Combine(genDir, "displayderivedsinglelayerboard.dtb"));
        using var mainDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(mainDtb));
        using var derivedDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(derivedDtb));
        string mainFp = mainDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        string derivedFp = derivedDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        Assert(mainFp == derivedFp,
            "Main (MaxLayers=2) and derived (MaxLayers=1) boards must share exact firmware-fingerprint.");
    }
    finally
    {
        temp.Delete(recursive: true);
    }
}

Console.WriteLine("All DisplayFamilyChecks passed.");
return 0;

static void Assert(bool condition, string message)
{
    if (!condition)
        throw new InvalidOperationException("Assertion failed: " + message);
}

sealed class FakeDisplayChip : IChip
{
    public static FakeDisplayChip Instance { get; } = new();
    public string Name => "FAKE_DISPLAY_SOC";
    public string Architecture => "arm";
    public IReadOnlyDictionary<string, string> Identity => new Dictionary<string, string>
    {
        ["part"] = "FAKE_DISPLAY_SOC",
        ["nuttx_part"] = "FAKE_DISPLAY_SOC",
        ["package"] = "BGA240",
        ["cpu"] = "cortex-m7",
        ["arch_family"] = "armv7-m",
        ["chip_id"] = "fake",
        ["isa"] = "thumb2",
        ["cpu_flags"] = "-mcpu=cortex-m7",
        ["flash_bytes"] = "2097152"
    };
    public IReadOnlyList<MemoryWindow> MemoryWindows { get; } =
    [
        new("AXI_SRAM", 0x24000000UL, 0x24000000UL, 512UL * 1024UL, (1UL << 1) | (1UL << 10), MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32u)
    ];
    public IReadOnlyList<IProviderNode> Providers => [];
}

sealed class CustomCompileBoardDevicesChip : IChip
{
    public string Name => "FAKE_CUSTOM_CHIP";
    public string Architecture => "arm";
    public IReadOnlyDictionary<string, string> Identity => FakeDisplayChip.Instance.Identity;
    public IReadOnlyList<MemoryWindow> MemoryWindows => FakeDisplayChip.Instance.MemoryWindows;
    public IReadOnlyList<IProviderNode> Providers => [];
    public void CompileBoardDevices(IPlatform platform, ValidationContext ctx)
    {
        foreach (var d in platform.Devices.OfType<IDisplayNode>())
        {
            DisplayFamily.ValidateDisplayBandwidth(d, ramBusWidthBits: 16u, ramClockHz: 100_000_000UL, ctx);
        }
    }
}

sealed class FakeClockPlan : IClockPlan
{
    public ulong SystemClockHz => 480_000_000UL;
    public CValue Config => new CStruct(new CType("fake_clk_t", "<stdint.h>"), [new CField("sys_hz", new CInt(SystemClockHz, CIntKind.U64))]);
    public void Validate(ValidationContext ctx, IChip chip) { }
}

sealed class FakeSdramNode(string name, uint busWidthBits, ulong clockHz)
    : IDeviceNode, IExternalRamBandwidthProvider, IMemoryWindowContributor
{
    private static readonly DriverRef SdramDriver = new(
        "fake_sdram_driver", "test,fake-sdram", "<stdint.h>", "FAKE_SDRAM", NoneFamily.Ref,
        ConfigSchema: new CStruct(new CType("fake_sdram_driver_config_t", "<stdint.h>"), [new CField("width", new CInt(32u, CIntKind.U32))]));

    public string Name { get; } = name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => NoneFamily.Ref;
    public DriverRef Driver => SdramDriver;
    public SourceRef Source => new("board.cs", Name);
    public InitLevel Level => InitLevel.SocCore;
    public IEnumerable<ResourceUse> Resources => [];
    public CValue HwConfig => new CStruct(SdramDriver.ConfigType, [new CField("width", new CInt(RamBusWidthBits, CIntKind.U32))]);
    public CValue FamilyConfig => CNull.Value;
    public IEnumerable<StorageRequest> Storage => [];
    public uint RamBusWidthBits { get; } = busWidthBits;
    public ulong RamClockHz { get; } = clockHz;
    public IEnumerable<MemoryWindow> MemoryWindows =>
    [
        new("FMC_SDRAM2", 0xD0000000UL, 0xD0000000UL, 32UL * 1024UL * 1024UL, (1UL << 1) | (1UL << 10), MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32u)
    ];
    public void Validate(ValidationContext ctx) { }
}

sealed record FakePwmChannelNode : PwmChannelNodeBase
{
    public static readonly DriverRef PwmDriver = new(
        "fake_pwm_driver", "test,fake-pwm", "<stdint.h>", "FAKE_PWM", PwmFamily.Ref,
        ConfigSchema: new CStruct(new CType("fake_pwm_driver_config_t", "<stdint.h>"), [new CField("ch", new CInt(3u, CIntKind.U32))]));

    public FakePwmChannelNode(string name) : base(name) { }

    public override ulong InitialPeriodNs => PwmFamily.FreqHz(20_000);
    public override PwmPeriodPolicy PeriodPolicy => PwmPeriodPolicy.Fixed;
    public override DriverRef Driver => PwmDriver;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => new CStruct(PwmDriver.ConfigType, [new CField("ch", new CInt(3u, CIntKind.U32))]);
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed record FakeGpioPinNode : GpioNodeBase
{
    public static readonly DriverRef GpioDriver = new(
        "fake_gpio_driver", "test,fake-gpio", "<stdint.h>", "FAKE_GPIO", GpioFamily.Ref,
        ConfigSchema: new CStruct(new CType("fake_gpio_driver_config_t", "<stdint.h>"), [new CField("pin", new CInt(5u, CIntKind.U32))]));

    public FakeGpioPinNode(string name) : base(name) { }

    public override GpioDirection Direction => GpioDirection.Output;
    public override GpioDrive Drive => GpioDrive.PushPull;
    public override GpioPull Pull => GpioPull.None;
    public override GpioLevel InitialLevel => GpioLevel.Inactive;
    public override bool ActiveLow => true;
    public override bool EnableIrq => false;
    public override uint DebounceMs => 0u;
    public override DriverRef Driver => GpioDriver;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => new CStruct(GpioDriver.ConfigType, [new CField("pin", new CInt(5u, CIntKind.U32))]);
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed record FakeLtdcNode : DisplayNodeBase
{
    public static readonly DriverRef LtdcDriver = new(
        "fake_ltdc_driver", "test,fake-ltdc", "<stdint.h>", "FAKE_LTDC", DisplayFamily.Ref,
        ConfigSchema: new CStruct(new CType("fake_ltdc_driver_config_t", "<stdint.h>"),
        [
            new CField("width", new CInt(1024u, CIntKind.U16)),
            new CField("max_layers", new CInt(2u, CIntKind.U8))
        ]));

    public FakeLtdcNode(
        string name,
        RgbPanel panel,
        DisplayBacklight backlight,
        IGpioNode? resetPin = null)
        : base(name)
    {
        Panel = panel;
        Width = panel.Width;
        Height = panel.Height;
        PixelClockHz = panel.PclkTypHz;
        DefaultFormat = panel.DefaultFormat;
        UsesHardwareScanout = true;
        Backlight = backlight;
        ResetPin = resetPin;
        ResetPulseMs = panel.ResetPulseMs;
        ResetSettleMs = panel.ResetSettleMs;
        PowerOnBlankFrames = panel.PowerOnBlankFrames;
    }

    public RgbPanel Panel { get; init; }
    public override DriverRef Driver => LtdcDriver;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => new CStruct(LtdcDriver.ConfigType,
    [
        new CField("width", new CInt(Panel.Width, CIntKind.U16)),
        new CField("max_layers", new CInt(MaxLayers, CIntKind.U8))
    ]);
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
    public override void Validate(ValidationContext ctx)
    {
        base.Validate(ctx);
        Panel.Validate(ctx, Source, Name);
    }
}

sealed record FakeSpiLcdNode : DisplayNodeBase
{
    public static readonly DriverRef SpiLcdDriver = new(
        "fake_spilcd_driver", "test,fake-spilcd", "<stdint.h>", "FAKE_SPILCD", DisplayFamily.Ref,
        ConfigSchema: new CStruct(new CType("fake_spilcd_driver_config_t", "<stdint.h>"), [new CField("width", new CInt(128u, CIntKind.U16))]));

    public FakeSpiLcdNode(string name) : base(name)
    {
        Width = 128;
        Height = 64;
        PixelClockHz = 0u;
        DefaultFormat = DisplayPixelFormat.Rgb565;
        UsesHardwareScanout = false;
    }

    public override DriverRef Driver => SpiLcdDriver;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => new CStruct(SpiLcdDriver.ConfigType, [new CField("width", new CInt(Width, CIntKind.U16))]);
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

static class TestPanels
{
    public static RgbPanel Panel1024x600 { get; } = new(
        Name: "Generic1024x600",
        Width: 1024,
        Height: 600,
        Hsw: 20,
        Hbp: 140,
        Hfp: 160,
        Vsh: 3,
        Vbp: 20,
        Vfp: 12,
        PclkMinHz: 40_800_000u,
        PclkTypHz: 51_200_000u,
        PclkMaxHz: 67_200_000u,
        DefaultFormat: DisplayPixelFormat.Rgb888,
        HsyncPolarity: DisplaySignalPolarity.ActiveLow,
        VsyncPolarity: DisplaySignalPolarity.ActiveLow,
        DePolarity: DisplaySignalPolarity.ActiveLow,
        PixelClockEdge: DisplayPixelClockEdge.SampleRising,
        ResetPulseMs: 10,
        ResetSettleMs: 120,
        PowerOnBlankFrames: 2);

    public static RgbPanel Panel800x480 { get; } = new(
        Name: "Panel800x480",
        Width: 800,
        Height: 480,
        Hsw: 1,
        Hbp: 46,
        Hfp: 210,
        Vsh: 1,
        Vbp: 23,
        Vfp: 22,
        PclkMinHz: 26_400_000u,
        PclkTypHz: 33_000_000u,
        PclkMaxHz: 46_800_000u,
        DefaultFormat: DisplayPixelFormat.Rgb888,
        HsyncPolarity: DisplaySignalPolarity.ActiveLow,
        VsyncPolarity: DisplaySignalPolarity.ActiveLow,
        DePolarity: DisplaySignalPolarity.ActiveLow,
        PixelClockEdge: DisplayPixelClockEdge.SampleRising,
        ResetPulseMs: 10,
        ResetSettleMs: 120,
        PowerOnBlankFrames: 2);

    public static RgbPanel Panel480x272 { get; } = new(
        Name: "Panel480x272",
        Width: 480,
        Height: 272,
        Hsw: 1,
        Hbp: 40,
        Hfp: 5,
        Vsh: 1,
        Vbp: 8,
        Vfp: 8,
        PclkMinHz: 5_000_000u,
        PclkTypHz: 9_000_000u,
        PclkMaxHz: 12_000_000u,
        DefaultFormat: DisplayPixelFormat.Rgb565,
        HsyncPolarity: DisplaySignalPolarity.ActiveLow,
        VsyncPolarity: DisplaySignalPolarity.ActiveLow,
        DePolarity: DisplaySignalPolarity.ActiveLow,
        PixelClockEdge: DisplayPixelClockEdge.SampleRising,
        ResetPulseMs: 10,
        ResetSettleMs: 120,
        PowerOnBlankFrames: 2);
}

sealed class DisplayMainBoard(uint sdramWidthBits, ulong sdramClockHz, RgbPanel panel, byte maxLayers = 1) : BoardDefinition
{
    public DisplayMainBoard() : this(32u, 100_000_000UL, TestPanels.Panel1024x600, 1) { }

    public override IChip Chip => FakeDisplayChip.Instance;
    public override IClockPlan Clock => new FakeClockPlan();

    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var sdram = new FakeSdramNode("sdram0", sdramWidthBits, sdramClockHz);
            var bl = new FakePwmChannelNode("bl0");
            var lcd = new FakeLtdcNode("lcd0", panel, DisplayBacklight.Pwm(bl)) { MaxLayers = maxLayers };
            yield return sdram;
            yield return bl;
            yield return lcd;
        }
    }

    public override Aliases Aliases => [Alias.Required("display", "lcd0")];

    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x081E0000UL, 0x20000UL),
        AlsoSupport = [GpioFamily.Support(FakeGpioPinNode.GpioDriver, maxDevices: 1)]
    };
}

sealed class DisplayDerivedSingleLayerBoard : DerivedBoard<DisplayMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var sdram = new FakeSdramNode("sdram0", 32u, 100_000_000UL);
            var bl = new FakePwmChannelNode("bl0");
            var rst = new FakeGpioPinNode("lcd_rst");
            var lcd = new FakeLtdcNode("lcd0", TestPanels.Panel1024x600, DisplayBacklight.Pwm(bl), resetPin: rst) { MaxLayers = 1 };
            yield return sdram;
            yield return bl;
            yield return rst;
            yield return lcd;
        }
    }
}

sealed class DisplayDerivedBoardWithReset : DerivedBoard<DisplayMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var sdram = new FakeSdramNode("sdram0", 32u, 100_000_000UL);
            var bl = new FakePwmChannelNode("bl0");
            var rst = new FakeGpioPinNode("lcd_rst");
            var lcd = new FakeLtdcNode("lcd0", TestPanels.Panel480x272, DisplayBacklight.Pwm(bl), resetPin: rst);
            yield return sdram;
            yield return bl;
            yield return rst;
            yield return lcd;
        }
    }
}

sealed class CustomCompileBoardDevicesBandwidthBoard : BoardDefinition
{
    public override IChip Chip => new CustomCompileBoardDevicesChip();
    public override IClockPlan Clock => new FakeClockPlan();
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeLtdcNode("lcd0", TestPanels.Panel1024x600, DisplayBacklight.None)
    ];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x081E0000UL, 0x20000UL)
    };
}

sealed class ReverseAlphaBacklightBoard : BoardDefinition
{
    public override IChip Chip => FakeDisplayChip.Instance;
    public override IClockPlan Clock => new FakeClockPlan();
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var sdram = new FakeSdramNode("sdram0", 32u, 100_000_000UL);
            var bl = new FakePwmChannelNode("z_pwm_bl0");
            var lcd = new FakeLtdcNode("a_lcd0", TestPanels.Panel480x272, DisplayBacklight.Pwm(bl));
            // Deliberately yield consumer ("a_lcd0") BEFORE dependency ("z_pwm_bl0"), both InitLevel.Bus!
            yield return sdram;
            yield return lcd;
            yield return bl;
        }
    }
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x081E0000UL, 0x20000UL)
    };
}

sealed class MutableCRefNode(string name, InitLevel level = InitLevel.Bus) : IDeviceNode
{
    private static readonly DriverRef PeerDriver = new(
        "fake_peer_driver", "test,fake-peer", "<stdint.h>", "FAKE_PEER", NoneFamily.Ref,
        ConfigSchema: new CStruct(new CType("fake_peer_driver_config_t", "<stdint.h>"),
            [new CField("peer", CNull.Value)]));

    public IDeviceNode? Peer { get; set; }
    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => NoneFamily.Ref;
    public DriverRef Driver => PeerDriver;
    public SourceRef Source => new("board.cs", nameof(BoardDefinition.Devices));
    public InitLevel Level => level;
    public IEnumerable<ResourceUse> Resources => [];
    public CValue HwConfig => new CStruct(PeerDriver.ConfigType,
        [new CField("peer", Peer is not null ? new CRefNode(Peer) : CNull.Value)]);
    public CValue FamilyConfig => CNull.Value;
    public IEnumerable<StorageRequest> Storage => [];
    public void Validate(ValidationContext ctx) { }
}

sealed class CyclicCRefBoard : BoardDefinition
{
    public override IChip Chip => FakeDisplayChip.Instance;
    public override IClockPlan Clock => new FakeClockPlan();
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var a = new MutableCRefNode("a_node");
            var b = new MutableCRefNode("b_node");
            a.Peer = b;
            b.Peer = a;
            return [a, b];
        }
    }
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x081E0000UL, 0x20000UL)
    };
}

sealed class InvertedInitLevelCRefBoard : BoardDefinition
{
    public override IChip Chip => FakeDisplayChip.Instance;
    public override IClockPlan Clock => new FakeClockPlan();
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var busDep = new MutableCRefNode("bus_dep", InitLevel.Bus);
            var earlyConsumer = new MutableCRefNode("early_consumer", InitLevel.SocInfra) { Peer = busDep };
            return [earlyConsumer, busDep];
        }
    }
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x081E0000UL, 0x20000UL)
    };
}
