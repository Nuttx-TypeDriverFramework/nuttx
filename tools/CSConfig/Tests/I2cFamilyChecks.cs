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

// 1. TIMINGR solver @ 64 MHz HSI for 100 kHz / 400 kHz / 1 MHz + negative cases
{
    var s100 = Stm32H7I2cTimingSolver.Solve(64_000_000u, 100_000u, riseTimeNs: 100, fallTimeNs: 20, analogFilter: true, dnf: 0);
    Check(s100.TimingR != 0u && s100.ActualSpeedHz is >= 95_000u and <= 100_500u &&
          s100.SclL + 1 >= s100.SdaDel + s100.SclDel + 1,
        $"64 MHz 100 kHz TIMINGR unexpected: 0x{s100.TimingR:X8}, actual={s100.ActualSpeedHz} Hz.");

    var s400 = Stm32H7I2cTimingSolver.Solve(64_000_000u, 400_000u, riseTimeNs: 100, fallTimeNs: 20, analogFilter: true, dnf: 0);
    Check(s400.TimingR != 0u && s400.ActualSpeedHz is >= 380_000u and <= 402_000u &&
          s400.SclL + 1 >= s400.SdaDel + s400.SclDel + 1,
        $"64 MHz 400 kHz TIMINGR unexpected: 0x{s400.TimingR:X8}, actual={s400.ActualSpeedHz} Hz.");

    var s1m = Stm32H7I2cTimingSolver.Solve(64_000_000u, 1_000_000u, riseTimeNs: 60, fallTimeNs: 15, analogFilter: true, dnf: 0);
    Check(s1m.TimingR != 0u && s1m.ActualSpeedHz is >= 900_000u and <= 1_005_000u &&
          s1m.SclL + 1 >= s1m.SdaDel + s1m.SclDel + 1,
        $"64 MHz 1 MHz TIMINGR unexpected: 0x{s1m.TimingR:X8}, actual={s1m.ActualSpeedHz} Hz.");

    Console.WriteLine($"[INFO] TIMINGR @ 64 MHz HSI: 100k=0x{s100.TimingR:X8} ({s100.ActualSpeedHz} Hz), " +
                      $"400k=0x{s400.TimingR:X8} ({s400.ActualSpeedHz} Hz), " +
                      $"1M=0x{s1m.TimingR:X8} ({s1m.ActualSpeedHz} Hz).");

    Check(!Stm32H7I2cTimingSolver.TrySolve(0u, 100_000u, 100, 20, true, 0, out _, out _),
        "0 Hz kernel clock must fail TIMINGR solve.");
    Check(!Stm32H7I2cTimingSolver.TrySolve(64_000_000u, 400_000u, 500, 20, true, 0, out _, out _),
        "riseTimeNs=500 ns (>300 ns Fm limit) must fail TIMINGR solve.");
    Check(!Stm32H7I2cTimingSolver.TrySolve(4_000_000u, 1_000_000u, 50, 10, true, 0, out _, out _),
        "4 MHz CSI kernel clock at 1 MHz FM+ must fail TIMINGR solve.");
    Check(!Stm32H7I2cTimingSolver.TrySolve(64_000_000u, 100_000u, 100, 20, true, 16, out _, out _),
        "DNF=16 (>15) must fail TIMINGR solve.");
}

// 2. Positive: Real ICS V1.3 board + derived board_b sharing exact firmware fingerprint
{
    var profile = BoardTreeLoader.Load(boardManifest, socManifest);
    var temp = Directory.CreateTempSubdirectory("csconfig-i2c-v13-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string genDir = Path.Combine(temp.FullName, "generated", "typed");
        byte[] mainDtb = File.ReadAllBytes(Path.Combine(genDir, "board.dtb"));
        byte[] boardBDtb = File.ReadAllBytes(Path.Combine(genDir, "ics-stm32h723zg-b.dtb"));
        string fwC = File.ReadAllText(Path.Combine(genDir, "typed_firmware.c"));
        string devH = File.ReadAllText(Path.Combine(genDir, "devices.h"));
        string layoutLd = File.ReadAllText(Path.Combine(genDir, "firmware_layout.ld"));

        using var mainDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(mainDtb));
        using var boardBDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(boardBDtb));

        string mainFp = mainDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        string boardBFp = boardBDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        Check(mainFp == boardBFp, "board.dtb and ics-stm32h723zg-b.dtb must share exact firmware-fingerprint.");

        var devicesNode = mainDoc.RootElement.GetProperty("root").GetProperty("nodes").GetProperty("devices");
        Check(devicesNode.GetProperty("properties").GetProperty("count").GetProperty("value").GetUInt32() == 43u,
            "V1.3 board must decode 43 devices (incl. GPIO, I2C, TIM/PWM, ADC/ADC_STREAM, DAC, TIMER, FDCAN, ETH/PHY, OSPI, GFX2D, CRC, RNG, IWDG, WWDG, RTC).");

        var i2c3 = devicesNode.GetProperty("nodes").GetProperty("i2c3");
        var i2c3Props = i2c3.GetProperty("properties");
        var i2c3Fam = i2c3.GetProperty("nodes").GetProperty("family-config").GetProperty("properties");
        var i2c3Hw = i2c3.GetProperty("nodes").GetProperty("hw-config").GetProperty("properties");
        Check(i2c3Props.GetProperty("compatible").GetProperty("value").GetString() == "st,stm32h7-i2c" &&
              i2c3Props.GetProperty("family").GetProperty("value").GetString() == "i2c" &&
              i2c3Props.GetProperty("init-level").GetProperty("value").GetUInt32() == (uint)InitLevel.Bus &&
              i2c3Fam.GetProperty("speed_hz").GetProperty("value").GetUInt32() == 400_000u &&
              i2c3Fam.GetProperty("auto_recover").GetProperty("value").GetUInt32() == 1u &&
              i2c3Hw.GetProperty("instance_number").GetProperty("value").GetUInt32() == 3u &&
              i2c3Hw.GetProperty("timingr").GetProperty("value").GetUInt32() != 0u &&
              i2c3Hw.GetProperty("fm_plus").GetProperty("value").GetUInt32() == 0u,
            "i2c3 DTB encoding mismatch.");

        Check(!fwC.Contains("g_os_i2c_devs", StringComparison.Ordinal) &&
              fwC.Contains(".dev_stride = (uint32_t)sizeof(os_i2c_bus)", StringComparison.Ordinal) &&
              fwC.Contains("stm32h7_i2c_driver", StringComparison.Ordinal) &&
              fwC.Contains("OS_FAMILY_I2C", StringComparison.Ordinal) &&
              fwC.Contains("I2C3_BASE", StringComparison.Ordinal) &&
              fwC.Contains("I2C3_EV_IRQn", StringComparison.Ordinal) &&
              fwC.Contains("I2C3_ER_IRQn", StringComparison.Ordinal) &&
              fwC.Contains("DMA_REQUEST_I2C3_RX", StringComparison.Ordinal) &&
              fwC.Contains("DMA_REQUEST_I2C3_TX", StringComparison.Ordinal) &&
              fwC.Contains("STM32H7_I2C1235_CLK_HSI", StringComparison.Ordinal),
            "typed_firmware.c missing expected I2C3 driver/metadata/HAL assertions/HSI clock config.");

        Check(devH.Contains("OS_ALIAS_I2C3", StringComparison.Ordinal), "devices.h missing OS_ALIAS_I2C3.");
        Check(layoutLd.Contains("__os_dtb_size   = 0x00010000;", StringComparison.OrdinalIgnoreCase) &&
              layoutLd.Contains("__os_dtb_end    = 0x080f0000;", StringComparison.OrdinalIgnoreCase),
            "firmware_layout.ld must reflect 64 KB DTB partition size (0x080E0000..0x080F0000).");

        var cfg = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", profile, baseline: baseBaseline);
        Check(cfg.Find("OS_I2C").Value == "y" && !cfg.Find("OS_I2C").Editable &&
              cfg.Find("STM32H7_I2C").Value == "y" && !cfg.Find("STM32H7_I2C").Editable &&
              cfg.Find("TESTING_TYPED_I2C_TEST").Value == "y",
            "V1.3 CSConfig must derive read-only OS_I2C=y, STM32H7_I2C=y, and TESTING_TYPED_I2C_TEST=y.");

        Console.WriteLine($"[INFO] V1.3 22-device board.dtb = {mainDtb.Length} B (partition = 65536 B), board_b.dtb = {boardBDtb.Length} B.");
    }
    finally
    {
        temp.Delete(true);
    }
}

// 3. Positive: Dual-instance I2C3 + I2C5 concurrent board
{
    var clk = CreateI2cHsiClockPlan();
    var i2c3 = new I2c("i2c3", h723.I2C3)
    {
        Scl = h723.PA8, Sda = h723.PC9,
        SpeedHz = 400_000, PullUp = I2cPullUp.External,
        Transfer = Io.Dma(rx: h723.DMA1.Stream4, tx: h723.DMA1.Stream5)
    };
    var i2c5 = new I2c("i2c5", h723.I2C5)
    {
        Scl = h723.PC11, Sda = h723.PC10,
        SpeedHz = 100_000, PullUp = I2cPullUp.External,
        Transfer = Io.Dma(rx: h723.DMA1.Stream6, tx: h723.DMA1.Stream7)
    };

    var dualProfile = HardwareProfile.From(new CustomI2cBoard("dual-i2c-h723", clk, [i2c3, i2c5]));
    dualProfile.Validate();

    byte[] fp = FirmwareFingerprintEmitter.ComputeBytes(dualProfile);
    byte[] dtb = PlatformDtbWriter.Write(dualProfile.MainPlatform, fp);
    string fwC = TypedFirmwareEmitter.Emit(dualProfile, (uint)dtb.Length);
    Check(!fwC.Contains("g_os_i2c_devs", StringComparison.Ordinal) &&
          fwC.Contains(".dev_stride = (uint32_t)sizeof(os_i2c_bus)", StringComparison.Ordinal) &&
          fwC.Contains("I2C3_EV_IRQn", StringComparison.Ordinal) &&
          fwC.Contains("I2C5_EV_IRQn", StringComparison.Ordinal) &&
          fwC.Contains("DMA_REQUEST_I2C3_RX", StringComparison.Ordinal) &&
          fwC.Contains("DMA_REQUEST_I2C5_TX", StringComparison.Ordinal),
        "Dual I2C3+I2C5 board must register I2C family dynamically without static pools and emit both instances' IRQ/DMA constants.");
}

// 4. Negative & Positive: I2C4 + DMA1 rejected with OSCFG_DMA_DOMAIN; I2C4 + BDMA and I2C4 + Irq pass
{
    var clk = CreateI2cHsiClockPlan();
    var badI2c4Dma = new I2c("i2c4_bad", h723.I2C4)
    {
        Scl = h723.PD12, Sda = h723.PD13,
        SpeedHz = 400_000,
        Transfer = Io.Dma(rx: h723.DMA1.Stream4, tx: h723.DMA1.Stream5)
    }.Bind(h723, clk);
    var badCtx = new ValidationContext();
    badI2c4Dma.Validate(badCtx);
    Check(badCtx.Errors.Any(e => e.Category == "OSCFG_DMA_DOMAIN"),
        $"I2C4 + DMA1 TransportMode.Dma must fail OSCFG_DMA_DOMAIN, got: {string.Join("; ", badCtx.Errors)}");

    var okI2c4Bdma = new I2c("i2c4_bdma", h723.I2C4)
    {
        Scl = h723.PD12, Sda = h723.PD13,
        SpeedHz = 400_000,
        Transfer = Io.Dma(rx: h723.BDMA.Channel0, tx: h723.BDMA.Channel1)
    }.Bind(h723, clk);
    var bdmaCtx = new ValidationContext();
    okI2c4Bdma.Validate(bdmaCtx);
    Check(!bdmaCtx.HasErrors, $"I2C4 + BDMA TransportMode.Dma must pass, got: {string.Join("; ", bdmaCtx.Errors)}");

    var okI2c4Irq = new I2c("i2c4_ok", h723.I2C4)
    {
        Scl = h723.PD12, Sda = h723.PD13,
        SpeedHz = 400_000, Transfer = Io.Irq
    }.Bind(h723, clk);
    var okCtx = new ValidationContext();
    okI2c4Irq.Validate(okCtx);
    Check(!okCtx.HasErrors, $"I2C4 + TransportMode.Irq must pass, got: {string.Join("; ", okCtx.Errors)}");
}

// 5. Negative & Positive: InternalWeak pull-up forbidden above 100 kHz, permitted at 100 kHz
{
    var clk = CreateI2cHsiClockPlan();
    var badWeakFast = new I2c("i2c_weak_400k", h723.I2C3)
    {
        Scl = h723.PA8, Sda = h723.PC9,
        SpeedHz = 400_000, PullUp = I2cPullUp.InternalWeak,
        Transfer = Io.Irq
    }.Bind(h723, clk);
    var badCtx = new ValidationContext();
    badWeakFast.Validate(badCtx);
    Check(badCtx.Errors.Any(e => e.Category == "OSCFG_PIN_CONFLICT"),
        "I2cPullUp.InternalWeak at 400 kHz must fail OSCFG_PIN_CONFLICT.");

    var okWeak100k = new I2c("i2c_weak_100k", h723.I2C3)
    {
        Scl = h723.PA8, Sda = h723.PC9,
        SpeedHz = 100_000, PullUp = I2cPullUp.InternalWeak,
        Transfer = Io.Irq
    }.Bind(h723, clk);
    var okCtx = new ValidationContext();
    okWeak100k.Validate(okCtx);
    Check(!okCtx.HasErrors, $"I2cPullUp.InternalWeak at 100 kHz must pass, got: {string.Join("; ", okCtx.Errors)}");
}

// 6. Reserved / duplicate 7-bit slave address & slave maxHz < bus SpeedHz checks via II2cBus
{
    var clk = CreateI2cHsiClockPlan();
    II2cBus bus = new I2c("i2c3", h723.I2C3)
    {
        Scl = h723.PA8, Sda = h723.PC9,
        SpeedHz = 400_000, Transfer = Io.Irq
    }.Bind(h723, clk);

    // Valid distinct slaves
    var okCtx = new ValidationContext();
    bus.ValidateSlave(0x50, 400_000u, new SourceRef("board.cs", "eeprom0"), okCtx);
    bus.ValidateSlave(0x68, 400_000u, new SourceRef("board.cs", "rtc0"), okCtx);
    Check(!okCtx.HasErrors, $"Distinct valid slaves 0x50 + 0x68 must pass, got: {string.Join("; ", okCtx.Errors)}");

    // Reserved 7-bit addresses (0x00..0x07, 0x78..0x7F, >0x7F)
    foreach (ushort badAddr in new ushort[] { 0x00, 0x07, 0x78, 0x7F, 0x80 })
    {
        var rCtx = new ValidationContext();
        bus.ValidateSlave(badAddr, 400_000u, new SourceRef("board.cs", "bad"), rCtx);
        Check(rCtx.Errors.Any(e => e.Category == "OSCFG_VALUE_RANGE"),
            $"Reserved/out-of-range I2C address 0x{badAddr:X2} must fail OSCFG_VALUE_RANGE.");
    }

    // Duplicate slave address on the same bus
    var dupCtx = new ValidationContext();
    bus.ValidateSlave(0x50, 400_000u, new SourceRef("board.cs", "eeprom0"), dupCtx);
    bus.ValidateSlave(0x50, 400_000u, new SourceRef("board.cs", "eeprom1"), dupCtx);
    Check(dupCtx.Errors.Any(e => e.Category == "OSCFG_RESOURCE_CONFLICT"),
        "Duplicate 7-bit slave address 0x50 on the same II2cBus must fail OSCFG_RESOURCE_CONFLICT.");

    // Slave slower than bus nominal speed
    var slowCtx = new ValidationContext();
    bus.ValidateSlave(0x51, 100_000u, new SourceRef("board.cs", "slow_sensor"), slowCtx);
    Check(slowCtx.Errors.Any(e => e.Category == "OSCFG_CLOCK_CONFLICT"),
        "Slave maxHz=100kHz < bus SpeedHz=400kHz must fail OSCFG_CLOCK_CONFLICT.");
}

// 7. Firmware.AlsoSupport(I2c.Support) + cross-board IStm32H7ClockConsumer mismatch
{
    var clkHsi = CreateI2cHsiClockPlan();
    var clkPclk = new H723ClockPlan
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        I2c1235Source = I2c1235ClockSource.D2Pclk1,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    var i2c3 = new I2c("i2c3", h723.I2C3) { Scl = h723.PA8, Sda = h723.PC9, SpeedHz = 400_000 }.Bind(h723, clkHsi);
    var mismatchCtx = new ValidationContext();
    ((IStm32H7ClockConsumer)i2c3).ValidateAgainstClockPlan(clkPclk, mismatchCtx);
    Check(mismatchCtx.Errors.Any(e => e.Category == "OSCFG_CLOCK_CONFLICT"),
        "IStm32H7ClockConsumer on I2c must detect firmware I2C kernel clock mismatch.");
}

Console.WriteLine("I2cFamilyChecks passed.");

static H723ClockPlan CreateI2cHsiClockPlan() => new()
{
    HseCrystalHz = 8_000_000,
    Pll1Source = Pll1ClockSource.HseCrystal,
    Pll1M = 4, Pll1N = 275, Pll1P = 1,
    I2c1235Source = I2c1235ClockSource.Hsi,
    I2c4Source = I2c4ClockSource.Hsi,
    SystemSource = SystemClockSource.Pll1P,
    CpuDivider = 1, AhbDivider = 2,
    Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
};

static void Check(bool condition, string message)
{
    if (!condition)
        throw new InvalidDataException(message);
}

sealed class CustomI2cBoard(string name, H723ClockPlan clock, IReadOnlyList<IDeviceNode> devices) : BoardDefinition
{
    public override string Name => name;
    public override IChip Chip => STM32H723ZGT6.Chip;
    public override IClockPlan Clock => clock;
    public override IEnumerable<IDeviceNode> Devices => devices;
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 64 * 1024) };
}
