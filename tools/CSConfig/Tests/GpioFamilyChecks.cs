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
string baseBaseline = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "configs", "nsh.csconfig");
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
        Check(devicesNode.GetProperty("properties").GetProperty("count").GetProperty("value").GetUInt32() == 34u,
            "V1.3 board must decode 34 devices (incl. GPIO, I2C, TIM/PWM, ADC/ADC_STREAM, FDCAN, ETH/PHY, OSPI, GFX2D).");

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
        var phyRstNode = profile.MainPlatform.Devices.Single(d => d.Name == "phy_rst");
        Check(phyRstNode is IGpioNode, "Gpio must implement chip-neutral IGpioNode.");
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
        var cfg = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", profile, baseline: baseBaseline);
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

// 2. Reset polarity matrix (glitch-free initial_high truth table)
{
    var rActiveLowReleased = Gpio.Reset("r0", h723.PF10.ActiveLow(), assertedInitially: false);
    Check(Stm32H7PinSpec.InitialHigh(ExtractSinglePinSpec(rActiveLowReleased)),
        "Gpio.Reset(ActiveLow, assertedInitially: false) must set initial_high=true.");

    var rActiveLowAsserted = Gpio.Reset("r1", h723.PF10.ActiveLow(), assertedInitially: true);
    Check(!Stm32H7PinSpec.InitialHigh(ExtractSinglePinSpec(rActiveLowAsserted)),
        "Gpio.Reset(ActiveLow, assertedInitially: true) must set initial_high=false.");

    var rActiveHighReleased = Gpio.Reset("r2", h723.PF10.ActiveHigh(), assertedInitially: false);
    Check(!Stm32H7PinSpec.InitialHigh(ExtractSinglePinSpec(rActiveHighReleased)),
        "Gpio.Reset(ActiveHigh, assertedInitially: false) must set initial_high=false.");

    var rActiveHighAsserted = Gpio.Reset("r3", h723.PF10.ActiveHigh(), assertedInitially: true);
    Check(Stm32H7PinSpec.InitialHigh(ExtractSinglePinSpec(rActiveHighAsserted)),
        "Gpio.Reset(ActiveHigh, assertedInitially: true) must set initial_high=true.");
}

// 2b. GpioIrq reference-record semantics (T14) & Gpio.Button 'with' Mode switch
{
    var modeDefaultIrq = (GpioMode.InputMode)GpioMode.Input(GpioPull.Down, irq: new());
    Check(modeDefaultIrq.Irq is not null && modeDefaultIrq.Irq.DebounceMs == 0u,
        "GpioMode.Input(GpioPull.Down, irq: new()) must yield non-null Irq with DebounceMs == 0.");

    var modeDebounceIrq = (GpioMode.InputMode)GpioMode.Input(GpioPull.Down, irq: new(20));
    Check(modeDebounceIrq.Irq is not null && modeDebounceIrq.Irq.DebounceMs == 20u,
        "GpioMode.Input(GpioPull.Down, irq: new(20)) must yield non-null Irq with DebounceMs == 20.");

    var modeNoIrqOmitted = (GpioMode.InputMode)GpioMode.Input(GpioPull.Down);
    var modeNoIrqNull = (GpioMode.InputMode)GpioMode.Input(GpioPull.Down, irq: null);
    Check(modeNoIrqOmitted.Irq is null && modeNoIrqNull.Irq is null,
        "GpioMode.Input with omitted or null irq must yield Irq == null.");

    var btnPolled = Gpio.Button("btn_polled", h723.PE2.ActiveLow()) with { Mode = GpioMode.Input() };
    Check(!btnPolled.EnableIrq && btnPolled.IrqPriority is null && btnPolled.EffectiveIrqPriority == 0,
        "Gpio.Button with { Mode = GpioMode.Input() } must have EnableIrq=false and IrqPriority=null.");
    var btnCtx = new ValidationContext();
    btnPolled.Validate(btnCtx);
    Check(!btnCtx.HasErrors,
        $"Gpio.Button(...) with {{ Mode = GpioMode.Input() }} must pass validation cleanly, got: {string.Join("; ", btnCtx.Errors)}");
}

// 3. Negative & Positive EXTI12 cross-port conflict vs sd0 CD (PD12)
{
    var clk = CreateSdmmcClockPlan();
    var sd0 = new Sdmmc("sd0", h723.SDMMC2)
    {
        Ck = h723.PD6, Cmd = h723.PA0,
        Data = [h723.PB14, h723.PB15, h723.PG11, h723.PG12],
        CardDetect = h723.PD12.ActiveLow(),
        MaxHz = 50_000_000u, Media = SdmmcMediaPolicy.SdOnly, Transfer = Io.Dma(), BounceSectors = 8u
    };

    // PE12 with IRQ enabled conflicts with PD12 (EXTI12)
    ExpectProfileError("EXTI12 conflict (PE12 vs PD12)", new CustomGpioBoard(clk,
        [sd0, new Gpio("bad_irq12", h723.PE12.ActiveHigh(), GpioMode.Input(irq: new())) { IrqPriority = 10 }]),
        "OSCFG_PIN_CONFLICT");

    // PE12 without IRQ does NOT claim EXTI12 -> must pass!
    var okNoIrq = HardwareProfile.From(new CustomGpioBoard(clk,
        [sd0, new Gpio("ok_poll12", h723.PE12.ActiveHigh(), GpioMode.Input())]));
    okNoIrq.Validate();
}

// 4. Negative: Non-IRQ GPIO must not specify IrqPriority
{
    var badOutPrio = new Gpio("bad_out_prio", h723.PE3.ActiveHigh(), GpioMode.Output()) { IrqPriority = 10 };
    var ctx = new ValidationContext();
    badOutPrio.Validate(ctx);
    Check(ctx.Errors.Any(e => e.Category == "OSCFG_CONFIG_MISSING"),
        "Output GPIO with IrqPriority must fail OSCFG_CONFIG_MISSING.");

    var badInPrio = new Gpio("bad_in_prio", h723.PE3.ActiveHigh(), GpioMode.Input()) { IrqPriority = 10 };
    var ctxIn = new ValidationContext();
    badInPrio.Validate(ctxIn);
    Check(ctxIn.Errors.Any(e => e.Category == "OSCFG_CONFIG_MISSING"),
        "Non-IRQ input GPIO with IrqPriority must fail OSCFG_CONFIG_MISSING.");
}

// 5. Negative & Positive: debounceMs > 60000 fails OSCFG_VALUE_RANGE, debounceMs == 60000 passes
{
    var overMaxDebounce = new Gpio("bad_deb_max", h723.PE3.ActiveHigh(), GpioMode.Input(irq: new(60_001))) { IrqPriority = 10 };
    var ctxMax = new ValidationContext();
    overMaxDebounce.Validate(ctxMax);
    Check(ctxMax.Errors.Any(e => e.Category == "OSCFG_VALUE_RANGE"),
        "GPIO with debounceMs > 60000 must fail OSCFG_VALUE_RANGE.");

    var okMaxDebounce = new Gpio("ok_deb_max", h723.PE3.ActiveHigh(), GpioMode.Input(irq: new(60_000))) { IrqPriority = 10 };
    var ctxOk = new ValidationContext();
    okMaxDebounce.Validate(ctxOk);
    Check(!ctxOk.HasErrors, "GPIO with debounceMs == 60000 must pass validation.");
}

// 6. Negative: EXTI IRQ priority outside 8..15
{
    foreach (byte badPrio in new byte[] { 0, 7, 16 })
    {
        var badIrqPrio = new Gpio("bad_prio", h723.PE3.ActiveHigh(), GpioMode.Input(irq: new())) { IrqPriority = badPrio };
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
            Gpio.Led("led_a", h723.PE3.ActiveHigh()),
            Gpio.Led("led_b", h723.PE3.ActiveHigh())
        ]),
        "OSCFG_PIN_CONFLICT");
}

// 8. Positive + Negative: Firmware.AlsoSupport(Gpio.Support(maxDevices: 2)) for derived boards
{
    var mainBoard = new ReservedGpioMainBoard();
    var derivedOk = new DerivedGpioBoard(count: 2);
    var profileOk = HardwareProfile.From(mainBoard, [(derivedOk, "derived/gpio_ok.cs")], mainSourceFile: "devicetree/board.cs");
    profileOk.Validate();

    var fpMain = FirmwareFingerprintEmitter.ComputeBytes(profileOk);
    var dtbMain = PlatformDtbWriter.Write(profileOk.MainPlatform, fpMain);
    var fwC = TypedFirmwareEmitter.Emit(profileOk, (uint)dtbMain.Length);
    Check(fwC.Contains("g_os_gpio_devs[2u]", StringComparison.Ordinal) &&
          fwC.Contains("stm32h7_gpio_driver", StringComparison.Ordinal),
        "AlsoSupport(Gpio.Support(maxDevices: 2)) must allocate g_os_gpio_devs[2u] and include stm32h7_gpio_driver.");

    var cfgAlso = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", profileOk, baseline: baseBaseline);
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

static uint ExtractSinglePinSpec(IDeviceNode node)
{
    var pinRes = node.Resources.Single(r => r.Provider.Kind == ResourceKind.Pin);
    var pinCfg = (CStruct)pinRes.Config;
    var pins = (CArray)pinCfg.Fields.Single(f => f.Name == "pins").Value;
    Check(pins.Items.Count == 1, $"GPIO node '{node.Name}' must emit exactly 1 pin spec.");
    return (uint)((CInt)pins.Items[0]).Value;
}

static H723ClockPlan CreateSdmmcClockPlan() => new()
{
    HseCrystalHz = 8_000_000,
    Pll1Source = Pll1ClockSource.HseCrystal,
    Pll1M = 4, Pll1N = 275, Pll1P = 1,
    Pll2M = 4, Pll2N = 200, Pll2R = 2,
    SdmmcSource = SdmmcClockSource.Pll2R,
    SystemSource = SystemClockSource.Pll1P,
    CpuDivider = 1, AhbDivider = 2,
    Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
};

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

sealed class CustomGpioBoard(H723ClockPlan clock, IReadOnlyList<IDeviceNode> devices) : BoardDefinition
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
    internal static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };

    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Uart("uart0", H723.USART1) { Tx = H723.PA9, Rx = H723.PA10 }
    ];
    public override Aliases Aliases => [Alias.Required("debug", "uart0")];
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 32 * 1024),
        AlsoSupport = [Gpio.Support(maxDevices: 2)],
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
                list.Add(Gpio.Led($"led{i}", pins[i].ActiveHigh()));
            return list;
        }
    }

    public override Aliases Aliases =>
    [
        Alias.Bind("debug", "uart0"),
        Alias.Bind("status_led", "led0")
    ];
}
