#:project ../Config/CSConfig.Config.csproj
#:project ../Hardware/CSConfig.Hardware.csproj
#:project ../Hosting/CSConfig.Hosting.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:project ../../../../modules/ST/soc/stm32/h7/host/Stm32H7Host.csproj
using System.Text.Json;
using CSConfig.Hardware;
using CSConfig.Hosting;
using CSConfig.NuttX;
using CSConfig.NuttX.Families;
using ST.STM32.STM32H7;
using ST.STM32.STM32H7.Host;
using ST.STM32.STM32H7.STM32H723;

string nuttxRoot = args.Length > 0
    ? Path.GetFullPath(args[0])
    : Path.GetFullPath(Path.Combine(Directory.GetCurrentDirectory(), "nuttx"));
string repoRoot = Path.GetFullPath(Path.Combine(nuttxRoot, ".."));
string boardManifest = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "module.json");
string socManifest = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "module.json");
string baseDefconfig = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "configs", "nsh", "defconfig");
var h723 = STM32H723ZGT6.Chip;

// 1. Positive: Real ICS V1.3 board + derived board_b sharing exact firmware fingerprint
{
    var profile = BoardTreeLoader.Load(boardManifest, socManifest);
    var temp = Directory.CreateTempSubdirectory("csconfig-gpio-v13-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string genDir = Path.Combine(temp.FullName, "generated", "typed");
        byte[] mainDtb = File.ReadAllBytes(Path.Combine(genDir, "board.dtb"));
        byte[] boardBDtb = File.ReadAllBytes(Path.Combine(genDir, "ics-stm32h723zg-b.dtb"));
        string fwC = File.ReadAllText(Path.Combine(genDir, "typed_firmware.c"));
        string devH = File.ReadAllText(Path.Combine(genDir, "devices.h"));

        using var mainDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(mainDtb));
        using var boardBDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(boardBDtb));

        string mainFp = mainDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        string boardBFp = boardBDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        Check(mainFp == boardBFp, "board.dtb and ics-stm32h723zg-b.dtb must share exact firmware-fingerprint.");

        var devicesNode = mainDoc.RootElement.GetProperty("root").GetProperty("nodes").GetProperty("devices");
        Check(devicesNode.GetProperty("properties").GetProperty("count").GetProperty("value").GetUInt32() == 33u,
            "V1.3 board must decode 33 devices (incl. GPIO, I2C, TIM/PWM, ADC/ADC_STREAM, FDCAN, ETH/PHY, OSPI).");

        var devicesMap = devicesNode.GetProperty("nodes");
        foreach (string gpioName in new[] { "led0", "led1", "led2", "key0", "phy_rst", "gpio_out0", "gpio_in0" })
        {
            var gNode = devicesMap.GetProperty(gpioName);
            var gProps = gNode.GetProperty("properties");
            Check(gProps.GetProperty("compatible").GetProperty("value").GetString() == "st,stm32h7-gpio-line" &&
                  gProps.GetProperty("family").GetProperty("value").GetString() == "gpio" &&
                  gProps.GetProperty("init-level").GetProperty("value").GetUInt32() == (uint)InitLevel.SocInfra,
                $"V1.3 GPIO node '{gpioName}' must use st,stm32h7-gpio-line / gpio / InitLevel.SocInfra(20).");
        }

        // Verify key0 EXTI2 + active_low + debounce=20ms + prio=10
        var key0 = devicesMap.GetProperty("key0").GetProperty("nodes");
        var key0Fam = key0.GetProperty("family-config").GetProperty("properties");
        var key0Hw = key0.GetProperty("hw-config").GetProperty("properties");
        uint key0PinSpec = key0.GetProperty("resources").GetProperty("nodes").GetProperty("item-0")
            .GetProperty("nodes").GetProperty("config").GetProperty("properties")
            .GetProperty("pins").GetProperty("value").GetUInt32();
        Check(key0Fam.GetProperty("active_low").GetProperty("value").GetUInt32() == 1u &&
              key0Fam.GetProperty("debounce_ms").GetProperty("value").GetUInt32() == 20u &&
              key0Fam.GetProperty("caps").GetProperty("value").GetUInt32() == (GpioFamily.CapInput | GpioFamily.CapIrq) &&
              Stm32H7PinSpec.PortIndex(key0PinSpec) == 4u && // PE
              Stm32H7PinSpec.Line(key0PinSpec) == 2u &&
              key0Hw.GetProperty("irq_priority").GetProperty("value").GetUInt32() == 10u &&
              key0Hw.GetProperty("irq_enabled").GetProperty("value").GetUInt32() == 1u,
            "key0 DTB encoding mismatch.");

        // Verify phy_rst (PF10, activeLow=true, assertedInitially=false) has initial_high=true in pin resource!
        var phyRstNode = (Stm32H7GpioNode)profile.MainPlatform.Devices.Single(d => d.Name == "phy_rst");
        Check(phyRstNode is IGpioNode, "Stm32H7GpioNode must implement chip-neutral IGpioNode.");
        uint phyPinSpec = ExtractSinglePinSpec(phyRstNode);
        Check(Stm32H7PinSpec.InitialHigh(phyPinSpec),
            "Active-low ResetPin(assertedInitially: false) must emit initial_high = true for glitch-free boot.");

        Check(fwC.Contains("g_os_gpio_devs[7u]", StringComparison.Ordinal) &&
              fwC.Contains("stm32h7_gpio_driver", StringComparison.Ordinal) &&
              fwC.Contains("OS_FAMILY_GPIO", StringComparison.Ordinal),
            "typed_firmware.c must emit g_os_gpio_devs[7u], stm32h7_gpio_driver, and OS_FAMILY_GPIO.");

        foreach (string macro in new[]
        {
            "OS_ALIAS_LED0", "OS_ALIAS_LED1", "OS_ALIAS_LED2",
            "OS_ALIAS_KEY0", "OS_ALIAS_PHY_RST", "OS_ALIAS_GPIO_OUT0", "OS_ALIAS_GPIO_IN0"
        })
        {
            Check(devH.Contains(macro, StringComparison.Ordinal), $"devices.h missing {macro}.");
        }

        // Verify CSConfig derivation on V1.3
        var cfg = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", profile, defconfig: baseDefconfig);
        Check(cfg.Find("OS_GPIO").Value == "y" && !cfg.Find("OS_GPIO").Editable &&
              cfg.Find("STM32H7_GPIO_DRIVER").Value == "y" && !cfg.Find("STM32H7_GPIO_DRIVER").Editable &&
              cfg.Find("TESTING_TYPED_GPIO_TEST").Value == "y",
            "V1.3 CSConfig must derive read-only OS_GPIO=y, STM32H7_GPIO_DRIVER=y, and TESTING_TYPED_GPIO_TEST=y.");

        Console.WriteLine($"[INFO] V1.3 board.dtb = {mainDtb.Length} B, board_b.dtb = {boardBDtb.Length} B.");
    }
    finally
    {
        temp.Delete(true);
    }
}

// 2. ResetPin polarity matrix (glitch-free initial_high truth table)
{
    var rActiveLowReleased = Stm32H7Gpio.ResetPin("r0", h723, h723.PF10, activeLow: true, assertedInitially: false);
    Check(Stm32H7PinSpec.InitialHigh(ExtractSinglePinSpec(rActiveLowReleased)),
        "ResetPin(activeLow: true, assertedInitially: false) must set initial_high=true.");

    var rActiveLowAsserted = Stm32H7Gpio.ResetPin("r1", h723, h723.PF10, activeLow: true, assertedInitially: true);
    Check(!Stm32H7PinSpec.InitialHigh(ExtractSinglePinSpec(rActiveLowAsserted)),
        "ResetPin(activeLow: true, assertedInitially: true) must set initial_high=false.");

    var rActiveHighReleased = Stm32H7Gpio.ResetPin("r2", h723, h723.PF10, activeLow: false, assertedInitially: false);
    Check(!Stm32H7PinSpec.InitialHigh(ExtractSinglePinSpec(rActiveHighReleased)),
        "ResetPin(activeLow: false, assertedInitially: false) must set initial_high=false.");

    var rActiveHighAsserted = Stm32H7Gpio.ResetPin("r3", h723, h723.PF10, activeLow: false, assertedInitially: true);
    Check(Stm32H7PinSpec.InitialHigh(ExtractSinglePinSpec(rActiveHighAsserted)),
        "ResetPin(activeLow: false, assertedInitially: true) must set initial_high=true.");
}

// 3. Negative & Positive EXTI12 cross-port conflict vs sd0 CD (PD12)
{
    var clk = CreateSdmmcClockPlan();
    var sd0 = Stm32H7Sdmmc.Create4Bit(
        "sd0", h723, clk, h723.SDMMC2,
        ck: h723.PD6, cmd: h723.PA0,
        d0: h723.PB14, d1: h723.PB15, d2: h723.PG11, d3: h723.PG12,
        cd: h723.PD12, cdActiveLow: true,
        maxHz: 50_000_000u, media: SdmmcMediaPolicy.SdOnly, transport: TransportMode.Dma, bounceSectors: 8u);

    // PE12 with enableIrq: true conflicts with PD12 (EXTI12)
    ExpectProfileError("EXTI12 conflict (PE12 vs PD12)", new CustomGpioBoard(clk,
        [sd0, Stm32H7Gpio.Input("bad_irq12", h723, h723.PE12, enableIrq: true, irqPriority: 10)]),
        "OSCFG_PIN_CONFLICT");

    // PE12 with enableIrq: false does NOT claim EXTI12 -> must pass!
    var okNoIrq = HardwareProfile.From(new CustomGpioBoard(clk,
        [sd0, Stm32H7Gpio.Input("ok_poll12", h723, h723.PE12, enableIrq: false)]));
    okNoIrq.Validate();
}

// 4. Negative: Output GPIO must not enable IRQ
{
    var badOutIrq = new Stm32H7GpioNode("bad_out_irq", h723, h723.PE3, GpioDirection.Output, enableIrq: true, irqPriority: 10);
    var ctx = new ValidationContext();
    badOutIrq.Validate(ctx);
    Check(ctx.Errors.Any(e => e.Category == "OSCFG_CONFIG_MISSING"),
        "Output GPIO with enableIrq=true must fail OSCFG_CONFIG_MISSING.");
}

// 5. Negative: Non-IRQ GPIO must not configure debounceMs > 0, and debounceMs > 60000 must fail OSCFG_VALUE_RANGE
{
    var badDebounce = Stm32H7Gpio.Input("bad_deb", h723, h723.PE3, enableIrq: false, debounceMs: 20);
    var ctx = new ValidationContext();
    badDebounce.Validate(ctx);
    Check(ctx.Errors.Any(e => e.Category == "OSCFG_CONFIG_MISSING"),
        "GPIO with enableIrq=false and debounceMs>0 must fail OSCFG_CONFIG_MISSING.");

    var overMaxDebounce = Stm32H7Gpio.Input("bad_deb_max", h723, h723.PE3, enableIrq: true, debounceMs: 60_001, irqPriority: 10);
    var ctxMax = new ValidationContext();
    overMaxDebounce.Validate(ctxMax);
    Check(ctxMax.Errors.Any(e => e.Category == "OSCFG_VALUE_RANGE"),
        "GPIO with debounceMs > 60000 must fail OSCFG_VALUE_RANGE.");

    var okMaxDebounce = Stm32H7Gpio.Input("ok_deb_max", h723, h723.PE3, enableIrq: true, debounceMs: 60_000, irqPriority: 10);
    var ctxOk = new ValidationContext();
    okMaxDebounce.Validate(ctxOk);
    Check(!ctxOk.HasErrors, "GPIO with debounceMs == 60000 must pass validation.");
}

// 6. Negative: EXTI IRQ priority outside 8..15
{
    foreach (byte badPrio in new byte[] { 0, 7, 16 })
    {
        var badIrqPrio = Stm32H7Gpio.Input("bad_prio", h723, h723.PE3, enableIrq: true, irqPriority: badPrio);
        var ctx = new ValidationContext();
        badIrqPrio.Validate(ctx);
        Check(ctx.Errors.Any(e => e.Category == "OSCFG_IRQ_CONFLICT"),
            $"GPIO EXTI irqPriority={badPrio} outside 8..15 must fail OSCFG_IRQ_CONFLICT.");
    }
}

// 7. Negative: Pin conflict between two GPIO lines (same pin PE3)
{
    var clk = CreateSdmmcClockPlan();
    ExpectProfileError("Duplicate pin PE3", new CustomGpioBoard(clk,
        [
            Stm32H7Gpio.Led("led_a", h723, h723.PE3),
            Stm32H7Gpio.Led("led_b", h723, h723.PE3)
        ]),
        "OSCFG_PIN_CONFLICT");
}

// 8. Positive + Negative: Firmware.AlsoSupport(Stm32H7Gpio.Support(maxDevices: 2)) for derived boards
{
    var mainBoard = new ReservedGpioMainBoard();
    var derivedOk = new DerivedGpioBoard(count: 2);
    var profileOk = HardwareProfile.From(mainBoard, [(derivedOk, "derived/gpio_ok.cs")], mainSourceFile: "devicetree/board.cs");
    profileOk.Validate();

    var fpMain = FirmwareFingerprintEmitter.ComputeBytes(profileOk);
    var dtbMain = PlatformDtbWriter.Write(profileOk.MainPlatform, fpMain);
    var fwC = TypedFirmwareEmitter.Emit(profileOk, dtbMain, fpMain);
    Check(fwC.Contains("g_os_gpio_devs[2u]", StringComparison.Ordinal) &&
          fwC.Contains("stm32h7_gpio_driver", StringComparison.Ordinal),
        "AlsoSupport(Stm32H7Gpio.Support(maxDevices: 2)) must allocate g_os_gpio_devs[2u] and include stm32h7_gpio_driver.");

    var cfgAlso = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", profileOk, defconfig: baseDefconfig);
    Check(cfgAlso.Find("OS_GPIO").Value == "y" &&
          cfgAlso.Find("OS_GPIO").ReadOnlyReason.Contains("Firmware.AlsoSupport[0] (STM32H7_GPIO_DRIVER)", StringComparison.Ordinal) &&
          cfgAlso.Find("STM32H7_GPIO_DRIVER").Value == "y" &&
          cfgAlso.Find("STM32H7_GPIO_DRIVER").ReadOnlyReason.Contains("Firmware.AlsoSupport[0] (STM32H7_GPIO_DRIVER)", StringComparison.Ordinal),
        "Reserved GPIO via AlsoSupport must derive OS_GPIO=y and STM32H7_GPIO_DRIVER=y with AlsoSupport[0] provenance.");

    // Derived board exceeding reserved maxDevices=2 must fail capacity subset check
    bool capacityFailed = false;
    try
    {
        _ = HardwareProfile.From(mainBoard, [(new DerivedGpioBoard(count: 3), "derived/gpio_overflow.cs")]);
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("exceeding firmware capacity (2)", StringComparison.Ordinal))
    {
        capacityFailed = true;
    }
    Check(capacityFailed, "Derived board with 3 GPIO devices exceeding AlsoSupport(maxDevices: 2) must fail.");
}

Console.WriteLine("GpioFamilyChecks passed.");

static uint ExtractSinglePinSpec(Stm32H7GpioNode node)
{
    var pinRes = node.Resources.Single(r => r.Provider.Kind == ResourceKind.Pin);
    var pinCfg = (CStruct)pinRes.Config;
    var pins = (CArray)pinCfg.Fields.Single(f => f.Name == "pins").Value;
    Check(pins.Items.Count == 1, $"GPIO node '{node.Name}' must emit exactly 1 pin spec.");
    return (uint)((CInt)pins.Items[0]).Value;
}

static Stm32H7ClockPlanAdapter CreateSdmmcClockPlan() => Stm32H7Clock.From(new H723ClockPlan
{
    HseCrystalHz = 8_000_000,
    Pll1Source = Pll1ClockSource.HseCrystal,
    Pll1M = 4, Pll1N = 275, Pll1P = 1,
    Pll2M = 4, Pll2N = 200, Pll2R = 2,
    SdmmcSource = SdmmcClockSource.Pll2R,
    SystemSource = SystemClockSource.Pll1P,
    CpuDivider = 1, AhbDivider = 2,
    Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
});

static void ExpectProfileError(string label, BoardDefinition board, string expectedCategory)
{
    try
    {
        _ = HardwareProfile.From(board);
    }
    catch (InvalidDataException ex) when (ex.Message.Contains(expectedCategory, StringComparison.Ordinal))
    {
        return;
    }
    throw new InvalidDataException($"Expected {expectedCategory} for scenario '{label}'.");
}

static void Check(bool condition, string message)
{
    if (!condition)
        throw new InvalidDataException(message);
}

sealed class CustomGpioBoard(Stm32H7ClockPlanAdapter clock, IReadOnlyList<IDeviceNode> devices) : BoardDefinition
{
    public override string Name => "gpio-test-board";
    public override IChip Chip => STM32H723ZGT6.Chip;
    public override IClockPlan Clock => clock;
    public override IEnumerable<IDeviceNode> Devices => devices;
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 32 * 1024) };
}

sealed class ReservedGpioMainBoard : BoardDefinition
{
    internal static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    internal static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });

    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Stm32H7Uart.Create("uart0", H723, Clk, H723.USART1, H723.PA9, H723.PA10, UartFamily.Line(115200), UartRx.Raw())
    ];
    public override Aliases Aliases => new() { ["debug"] = "uart0" };
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 32 * 1024),
        AlsoSupport = [Stm32H7Gpio.Support(maxDevices: 2)],
        OptionalAliases = [("status_led", GpioFamily.Ref)]
    };
}

sealed class DerivedGpioBoard(int count) : DerivedBoard<ReservedGpioMainBoard>
{
    public override string Name => $"gpio-derived-{count}";

    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var h7 = ReservedGpioMainBoard.H723;
            var list = new List<IDeviceNode> { Base.Device("uart0") };
            ChipPin[] pins = [h7.PE3, h7.PE4, h7.PE5];
            for (int i = 0; i < count; i++)
                list.Add(Stm32H7Gpio.Led($"led{i}", h7, pins[i]));
            return list;
        }
    }

    public override Aliases Aliases => new()
    {
        ["debug"] = "uart0",
        ["status_led"] = "led0"
    };
}
