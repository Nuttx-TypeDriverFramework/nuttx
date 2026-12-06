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

// 1. Positive: Real ICS V1.3 board (275 MHz TIM3 Fixed 20 kHz + TIM4 Mutable 1 kHz) & derived board_b exact fingerprint
{
    var profile = BoardTreeLoader.Load(boardManifest, socManifest);
    var temp = Directory.CreateTempSubdirectory("csconfig-pwm-v13-");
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

        var nodes = devicesNode.GetProperty("nodes");

        // Verify tim3: 20 kHz @ 275 MHz -> PSC = 0, ARR = 13749 (exact 0% error, 13750 steps)
        var tim3 = nodes.GetProperty("tim3");
        var tim3Props = tim3.GetProperty("properties");
        var tim3Hw = tim3.GetProperty("nodes").GetProperty("hw-config").GetProperty("properties");
        Check(tim3Props.GetProperty("compatible").GetProperty("value").GetString() == "st,stm32h7-tim" &&
              tim3Props.GetProperty("family").GetProperty("value").GetString() == "none" &&
              tim3Props.GetProperty("init-level").GetProperty("value").GetUInt32() == (uint)InitLevel.SocInfra &&
              tim3Hw.GetProperty("instance_number").GetProperty("value").GetUInt32() == 3u &&
              tim3Hw.GetProperty("initial_period_ns").GetProperty("value").GetUInt64() == 50_000UL &&
              tim3Hw.GetProperty("initial_psc").GetProperty("value").GetUInt32() == 0u &&
              tim3Hw.GetProperty("initial_arr").GetProperty("value").GetUInt32() == 13_749u &&
              tim3Hw.GetProperty("apb_bus").GetProperty("value").GetUInt32() == 1u &&
              tim3Hw.GetProperty("is_32bit").GetProperty("value").GetUInt32() == 0u &&
              tim3Hw.GetProperty("has_bdtr").GetProperty("value").GetUInt32() == 0u &&
              tim3Hw.GetProperty("period_mutable").GetProperty("value").GetUInt32() == 0u &&
              tim3Hw.GetProperty("trgo_update").GetProperty("value").GetUInt32() == 0u,
            "V1.3 tim3 (20 kHz @ 275 MHz) DTB encoding mismatch.");

        // Verify tim4: 1 kHz @ 275 MHz -> 275000 ticks -> PSC = 4, ARR = 54999 (5 * 55000 = 275000 exact)
        var tim4 = nodes.GetProperty("tim4");
        var tim4Hw = tim4.GetProperty("nodes").GetProperty("hw-config").GetProperty("properties");
        Check(tim4Hw.GetProperty("instance_number").GetProperty("value").GetUInt32() == 4u &&
              tim4Hw.GetProperty("initial_period_ns").GetProperty("value").GetUInt64() == 1_000_000UL &&
              tim4Hw.GetProperty("initial_psc").GetProperty("value").GetUInt32() == 4u &&
              tim4Hw.GetProperty("initial_arr").GetProperty("value").GetUInt32() == 54_999u &&
              tim4Hw.GetProperty("period_mutable").GetProperty("value").GetUInt32() == 1u &&
              tim4Hw.GetProperty("trgo_update").GetProperty("value").GetUInt32() == 0u,
            "V1.3 tim4 (1 kHz @ 275 MHz) DTB encoding mismatch.");

        // Verify pwm0, pwm1 (children of tim3, Fixed) and pwm2 (child of tim4, Mutable)
        foreach (var (pwmName, parentName, ch, periodNs, mutable) in new (string, string, uint, ulong, uint)[]
        {
            ("pwm0", "tim3", 1u, 50_000UL, 0u),
            ("pwm1", "tim3", 2u, 50_000UL, 0u),
            ("pwm2", "tim4", 2u, 1_000_000UL, 1u)
        })
        {
            uint expectedParentPhandle = nodes.GetProperty(parentName)
                .GetProperty("properties").GetProperty("phandle").GetProperty("value").GetUInt32();
            var p = nodes.GetProperty(pwmName);
            var pProps = p.GetProperty("properties");
            var pFam = p.GetProperty("nodes").GetProperty("family-config").GetProperty("properties");
            var pHw = p.GetProperty("nodes").GetProperty("hw-config").GetProperty("properties");
            Check(pProps.GetProperty("compatible").GetProperty("value").GetString() == "st,stm32h7-pwm" &&
                  pProps.GetProperty("family").GetProperty("value").GetString() == "pwm" &&
                  pProps.GetProperty("init-level").GetProperty("value").GetUInt32() == (uint)InitLevel.Bus &&
                  pProps.GetProperty("parent").GetProperty("value").GetUInt32() == expectedParentPhandle &&
                  pFam.GetProperty("initial_period_ns").GetProperty("value").GetUInt64() == periodNs &&
                  pFam.GetProperty("initial_duty_ppm").GetProperty("value").GetUInt32() == 0u &&
                  pFam.GetProperty("polarity").GetProperty("value").GetUInt32() == 0u &&
                  pFam.GetProperty("idle_level").GetProperty("value").GetUInt32() == 0u &&
                  pFam.GetProperty("period_mutable").GetProperty("value").GetUInt32() == mutable &&
                  pHw.GetProperty("channel").GetProperty("value").GetUInt32() == ch,
                $"V1.3 PWM node '{pwmName}' DTB encoding mismatch.");
        }

        Check(fwC.Contains("g_os_pwm_devs[3u]", StringComparison.Ordinal) &&
              fwC.Contains("stm32h7_tim_driver", StringComparison.Ordinal) &&
              fwC.Contains("stm32h7_pwm_driver", StringComparison.Ordinal) &&
              fwC.Contains("OS_FAMILY_PWM", StringComparison.Ordinal) &&
              fwC.Contains("TIM3_BASE", StringComparison.Ordinal) &&
              fwC.Contains("TIM4_BASE", StringComparison.Ordinal),
            "typed_firmware.c must emit g_os_pwm_devs[3u], stm32h7_tim_driver, stm32h7_pwm_driver, OS_FAMILY_PWM, TIM3_BASE, TIM4_BASE.");

        foreach (string macro in new[] { "OS_ALIAS_PWM0", "OS_ALIAS_PWM1", "OS_ALIAS_PWM2" })
            Check(devH.Contains(macro, StringComparison.Ordinal), $"devices.h missing {macro}.");

        var cfg = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", profile, baseline: baseBaseline);
        Check(cfg.Find("OS_PWM").Value == "y" && !cfg.Find("OS_PWM").Editable &&
              cfg.Find("STM32H7_TIM").Value == "y" && !cfg.Find("STM32H7_TIM").Editable &&
              cfg.Find("STM32H7_PWM").Value == "y" && !cfg.Find("STM32H7_PWM").Editable &&
              cfg.Find("TESTING_TYPED_PWM_TEST").Value == "y",
            "V1.3 CSConfig must derive read-only OS_PWM=y, STM32H7_TIM=y, STM32H7_PWM=y, and TESTING_TYPED_PWM_TEST=y.");

        Console.WriteLine($"[INFO] V1.3 22-device board.dtb = {mainDtb.Length} B, board_b.dtb = {boardBDtb.Length} B.");
    }
    finally
    {
        temp.Delete(true);
    }
}

// 2. ARR_MAX = 65534 (0xFFFE) boundary for glitch-free 100% duty (CCR = ARR + 1 <= 65535)
{
    // Exact 65535 ticks at 65.535 MHz with 1 ms period -> PSC=0, ARR=65534 (== ARR_MAX)
    Check(Tim.TrySolveTiming(65_535_000u, 1_000_000UL, is32Bit: false, trgoUpdate: false,
          out uint psc1, out uint arr1, out _, out _, out _),
        "65535 ticks on 16-bit TIM must solve cleanly.");
    Check(psc1 == 0u && arr1 == 65_534u,
        $"Expected PSC=0, ARR=65534 for 65535 ticks on 16-bit TIM, got PSC={psc1}, ARR={arr1}.");

    // 65536 ticks -> must bump PSC to 1 (div=2) so ARR = 32767 <= 65534 (never 65535!)
    Check(Tim.TrySolveTiming(65_536_000u, 1_000_000UL, is32Bit: false, trgoUpdate: false,
          out uint psc2, out uint arr2, out _, out _, out _),
        "65536 ticks on 16-bit TIM must solve cleanly.");
    Check(psc2 == 1u && arr2 == 32_767u && arr2 <= Tim.ArrMax16Bit,
        $"Expected PSC=1, ARR=32767 for 65536 ticks on 16-bit TIM, got PSC={psc2}, ARR={arr2}.");

    // Resolution < 100 steps rejected for PWM, accepted for TRGO trigger
    Check(!Tim.TrySolveTiming(275_000_000u, 100UL, is32Bit: false, trgoUpdate: false,
          out _, out _, out _, out _, out _),
        "PWM with < 100 resolution steps must fail timing solver.");
    Check(Tim.TrySolveTiming(275_000_000u, 200UL, is32Bit: false, trgoUpdate: true,
          out uint pscTrgo, out uint arrTrgo, out _, out _, out _) && pscTrgo == 0u && arrTrgo == 54u,
        "TRGO trigger timer with 55 ticks (5 MHz) must pass timing solver.");
}

// 3. Positive: 4-channel shared Fixed TIM3 (PC6/PC7/PC8/PC9)
{
    var clk = CreateH723ClockPlan();
    var tim3 = new Tim("tim3", h723.TIM3)
    {
        PeriodNs = PwmFamily.FreqHz(20_000),
        PeriodPolicy = PwmPeriodPolicy.Fixed,
        Channels =
        [
            new Pwm("pwm_ch1", TimChannel.Ch1, h723.PC6),
            new Pwm("pwm_ch2", TimChannel.Ch2, h723.PC7),
            new Pwm("pwm_ch3", TimChannel.Ch3, h723.PC8),
            new Pwm("pwm_ch4", TimChannel.Ch4, h723.PC9),
        ]
    };
    var p = HardwareProfile.From(new CustomPwmBoard(clk, [tim3]));
    p.Validate();
}

// 4. Negative: Multi-channel sharing PeriodPolicy.Mutable TIM -> OSCFG_RESOURCE_CONFLICT
{
    var clk = CreateH723ClockPlan();
    var tim4 = new Tim("tim4", h723.TIM4)
    {
        PeriodNs = PwmFamily.FreqHz(1_000),
        PeriodPolicy = PwmPeriodPolicy.Mutable,
        Channels =
        [
            new Pwm("pwm_a", TimChannel.Ch1, h723.PD12),
            new Pwm("pwm_b", TimChannel.Ch2, h723.PD13),
        ]
    };
    ExpectProfileError("Multi-channel on Mutable TIM4", new CustomPwmBoard(clk, [tim4]), "OSCFG_RESOURCE_CONFLICT");
}

// 5. Negative: Basic timer TIM6/TIM7 forbidden for PWM; Tim.Trigger TIM6 valid alone, forbidden for PWM
{
    var clk = CreateH723ClockPlan();
    var tim6Pwm = new Tim("tim6", h723.TIM6) { PeriodNs = PwmFamily.FreqHz(10_000) };
    ExpectProfileError("PWM on basic timer TIM6", new CustomPwmBoard(clk,
    [
        tim6Pwm,
        new Pwm("bad_tim6_pwm", TimChannel.Ch1, h723.PC6) { Parent = tim6Pwm }
    ]), "OSCFG_TOPOLOGY");

    var tim6Trgo = Tim.Trigger("tim6", h723.TIM6, sampleHz: 20_000);
    var trgoProfile = HardwareProfile.From(new CustomPwmBoard(clk, [tim6Trgo]));
    trgoProfile.Validate();

    var tim3Trgo = Tim.Trigger("tim3_trgo", h723.TIM3, sampleHz: 20_000);
    ExpectProfileError("PWM on Tim.Trigger TIM3", new CustomPwmBoard(clk,
    [
        tim3Trgo,
        new Pwm("bad_trgo_pwm", TimChannel.Ch1, h723.PC6) { Parent = tim3Trgo }
    ]), "OSCFG_TOPOLOGY");

    // TIM13/14/16/17 lack TRGO master mode (IS_TIM_MASTER_INSTANCE == false) -> must fail OSCFG_TOPOLOGY
    foreach (var noTrgoTim in new[] { h723.TIM13, h723.TIM14, h723.TIM16, h723.TIM17 })
    {
        Check(!noTrgoTim.HasTrgo, $"{noTrgoTim.Name} must report HasTrgo == false on STM32H723.");
        ExpectProfileError($"Tim.Trigger on non-TRGO {noTrgoTim.Name}", new CustomPwmBoard(clk,
        [
            Tim.Trigger($"trgo_{noTrgoTim.Name.ToLowerInvariant()}", noTrgoTim, sampleHz: 10_000)
        ]), "OSCFG_TOPOLOGY");
    }

    foreach (var trgoTim in new[] { h723.TIM1, h723.TIM2, h723.TIM6, h723.TIM7, h723.TIM12, h723.TIM15, h723.TIM23, h723.TIM24 })
    {
        Check(trgoTim.HasTrgo, $"{trgoTim.Name} must report HasTrgo == true on STM32H723.");
    }
}

// 6. Negative: Same TIM same channel conflict + channel out of range + duplicate TIM host
{
    var clk = CreateH723ClockPlan();
    var tim3 = new Tim("tim3", h723.TIM3) { PeriodNs = PwmFamily.FreqHz(20_000), PeriodPolicy = PwmPeriodPolicy.Fixed };
    ExpectProfileError("Duplicate TIM3.CH1 on PC6 and PA6", new CustomPwmBoard(clk,
    [
        tim3,
        new Pwm("pwm_a", TimChannel.Ch1, h723.PC6) { Parent = tim3 },
        new Pwm("pwm_b", TimChannel.Ch1, h723.PA6) { Parent = tim3 },
    ]), "OSCFG_RESOURCE_CONFLICT");

    var tim15 = new Tim("tim15", h723.TIM15) { PeriodNs = PwmFamily.FreqHz(1_000), PeriodPolicy = PwmPeriodPolicy.Fixed };
    ExpectProfileError("TIM15 CH3 out of range (max 2)", new CustomPwmBoard(clk,
    [
        tim15,
        new Pwm("bad_ch3", TimChannel.Ch3, h723.PE5) { Parent = tim15 }
    ]), "OSCFG_VALUE_RANGE");

    ExpectProfileError("Duplicate TIM3 host", new CustomPwmBoard(clk,
    [
        new Tim("tim3_a", h723.TIM3) { PeriodNs = PwmFamily.FreqHz(20_000) },
        new Tim("tim3_b", h723.TIM3) { PeriodNs = PwmFamily.FreqHz(10_000) },
    ]), "OSCFG_RESOURCE_CONFLICT");
}

// 7. Positive: TIM23 & TIM24 32-bit APB1_GRP2 (RCC_APB1HENR) with AF13 / AF14
{
    var clk = CreateH723ClockPlan();
    var tim23 = new Tim("tim23", h723.TIM23)
    {
        PeriodNs = 1_000_000_000UL,
        PeriodPolicy = PwmPeriodPolicy.Fixed,
        Channels = [new Pwm("pwm23", TimChannel.Ch1, h723.PF0)]
    };
    var tim24 = new Tim("tim24", h723.TIM24)
    {
        PeriodNs = 1_000_000_000UL,
        PeriodPolicy = PwmPeriodPolicy.Mutable,
        Channels = [new Pwm("pwm24", TimChannel.Ch1, h723.PF11)]
    };

    var profile = HardwareProfile.From(new CustomPwmBoard(clk, [tim23, tim24]));
    profile.Validate();

    var fp = FirmwareFingerprintEmitter.ComputeBytes(profile);
    var dtb = PlatformDtbWriter.Write(profile.MainPlatform, fp);
    string fwC = TypedFirmwareEmitter.Emit(profile, (uint)dtb.Length);
    using var doc = JsonDocument.Parse(FdtDecoder.DecodeToJson(dtb));
    var nodes = doc.RootElement.GetProperty("root").GetProperty("nodes").GetProperty("devices").GetProperty("nodes");

    var t23Hw = nodes.GetProperty("tim23").GetProperty("nodes").GetProperty("hw-config").GetProperty("properties");
    Check(t23Hw.GetProperty("is_32bit").GetProperty("value").GetUInt32() == 1u &&
          t23Hw.GetProperty("initial_psc").GetProperty("value").GetUInt32() == 0u &&
          t23Hw.GetProperty("initial_arr").GetProperty("value").GetUInt32() == 274_999_999u,
        "TIM23 32-bit 1 Hz @ 275 MHz must solve to PSC=0, ARR=274999999.");

    Check(fwC.Contains("STM32H7_LL_BUS_APB1_GRP2", StringComparison.Ordinal) &&
          fwC.Contains("LL_APB1_GRP2_PERIPH_TIM23", StringComparison.Ordinal) &&
          fwC.Contains("LL_APB1_GRP2_PERIPH_TIM24", StringComparison.Ordinal) &&
          fwC.Contains("TIM23_BASE", StringComparison.Ordinal) &&
          fwC.Contains("TIM24_BASE", StringComparison.Ordinal),
        "TIM23/TIM24 must emit APB1_GRP2 RCC clock gating macros.");

    Check(h723.PF0.AlternateFunction("TIM23_CH1") == 13u &&
          h723.PF11.AlternateFunction("TIM24_CH1") == 14u &&
          h723.PC12.AlternateFunction("TIM15_CH1") == 2u &&
          h723.PE5.AlternateFunction("TIM15_CH1") == 4u,
        "TIM23/TIM24/TIM15 AF lookup mismatch.");
}

// 8. Positive + Negative: Tim.Max (DriverCapacity) + PwmFamily.Max for derived board expansion
{
    var mainWithCap = new ExpandableTimMainBoard(timCap: 2, pwmCap: 2);
    var derived2 = new DerivedTwoTimBoard();
    var okProfile = HardwareProfile.From(mainWithCap, [(derived2, "derived/two_tim.cs")], mainSourceFile: "devicetree/board.cs");
    okProfile.Validate();

    var mainNoCap = new ExpandableTimMainBoard(timCap: null, pwmCap: 2);
    bool failedNoDriverCap = false;
    try
    {
        _ = HardwareProfile.From(mainNoCap, [(derived2, "derived/two_tim.cs")], mainSourceFile: "devicetree/board.cs");
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_CONFIG_MISSING", StringComparison.Ordinal) &&
                                          ex.Message.Contains("stm32h7_tim_driver", StringComparison.Ordinal))
    {
        failedNoDriverCap = true;
    }
    Check(failedNoDriverCap, "Derived board adding second TIM without Tim.Max(2) DriverCapacity must fail OSCFG_CONFIG_MISSING.");
}

// 9. Positive: Firmware.AlsoSupport(Tim.Support(1), Pwm.Support(2)) CSConfig derivation & provenance
{
    var mainReserved = new ReservedPwmMainBoard();
    var derivedPwm = new DerivedReservedPwmBoard();
    var prof = HardwareProfile.From(mainReserved, [(derivedPwm, "derived/pwm_reserved.cs")], mainSourceFile: "devicetree/board.cs");
    prof.Validate();

    var cfg = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", prof, baseline: baseBaseline);
    Check(cfg.Find("STM32H7_TIM").Value == "y" &&
          cfg.Find("STM32H7_TIM").ReadOnlyReason.Contains("Firmware.AlsoSupport[0] (STM32H7_TIM)", StringComparison.Ordinal) &&
          cfg.Find("OS_PWM").Value == "y" &&
          cfg.Find("OS_PWM").ReadOnlyReason.Contains("Firmware.AlsoSupport[1] (STM32H7_PWM)", StringComparison.Ordinal) &&
          cfg.Find("STM32H7_PWM").Value == "y" &&
          cfg.Find("STM32H7_PWM").ReadOnlyReason.Contains("Firmware.AlsoSupport[1] (STM32H7_PWM)", StringComparison.Ordinal),
        "Reserved TIM + PWM via AlsoSupport must derive OS_PWM=y, STM32H7_TIM=y, STM32H7_PWM=y with provenance.");
}

// 10. v3 Invariant: Tim.Bind preserves HadNestedChannels across RemapOnly so TRGO-only TIM with Channels is still rejected
{
    var clk = CreateH723ClockPlan();
    var badTrgoTim = Tim.Trigger("tim3", h723.TIM3, sampleHz: 20_000) with
    {
        Channels = [new Pwm("pwm0", TimChannel.Ch1, h723.PC6)]
    };

    // (a) Direct Bind + RemapOnly check
    var bindCtx = new ValidationContext();
    var bound = PlatformGraphBinder.Bind([badTrgoTim], h723, clk, "board.cs", null, bindCtx);
    Check(bound is { Count: 2 } && bindCtx.Errors.Count == 0,
        "Initial Bind of TRGO TIM with nested Channels must succeed before Validate().");
    var boundTim = (Tim)bound![0];
    var remapCtx = new NodeBindContext(h723, clk, null, new Dictionary<IDeviceNode, IDeviceNode>(ReferenceEqualityComparer.Instance), bindCtx, isRemapOnly: true);
    var remappedTim = (Tim)boundTim.Bind(remapCtx);
    var valCtx = new ValidationContext();
    remappedTim.Validate(valCtx);
    Check(valCtx.Errors.Any(e => e.Category == "OSCFG_TOPOLOGY" &&
                                 e.Format().Contains("TRGO-only trigger timer must not declare PWM Channels", StringComparison.Ordinal)),
        $"Tim.Bind(RemapOnly) must preserve HadNestedChannels and still reject TRGO timer with Channels; got [{string.Join("; ", valCtx.Errors.Select(e => e.Format()))}].");

    // (b) Full HardwareProfile.From pipeline (including PosixVfs.Block RemapOnly)
    ExpectProfileError("TRGO TIM with nested PWM Channels across full pipeline", new CustomPwmBoard(clk,
    [
        Tim.Trigger("tim3", h723.TIM3, sampleHz: 20_000) with
        {
            Channels = [new Pwm("pwm0", TimChannel.Ch1, h723.PC6)]
        }
    ]), "OSCFG_TOPOLOGY");
}

Console.WriteLine("PwmFamilyChecks passed.");

static H723ClockPlan CreateH723ClockPlan() => new()
{
    HseCrystalHz = 8_000_000,
    Pll1Source = Pll1ClockSource.HseCrystal,
    Pll1M = 4, Pll1N = 275, Pll1P = 1,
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

sealed class CustomPwmBoard(H723ClockPlan clock, IReadOnlyList<IDeviceNode> devices) : BoardDefinition
{
    public override string Name => "pwm-test-board";
    public override IChip Chip => STM32H723ZGT6.Chip;
    public override IClockPlan Clock => clock;
    public override IEnumerable<IDeviceNode> Devices => devices;
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 32 * 1024) };
}

sealed class ExpandableTimMainBoard : BoardDefinition
{
    private readonly int? timCap;
    private readonly int pwmCap;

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

    public ExpandableTimMainBoard() : this(timCap: 2, pwmCap: 2) { }

    public ExpandableTimMainBoard(int? timCap, int pwmCap)
    {
        this.timCap = timCap;
        this.pwmCap = pwmCap;
    }

    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Uart("uart0", H723.USART1) { Tx = H723.PA9, Rx = H723.PA10 },
        new Tim("tim3", H723.TIM3)
        {
            PeriodNs = PwmFamily.FreqHz(20_000),
            Channels = [new Pwm("pwm0", TimChannel.Ch1, H723.PC6)]
        }
    ];

    public override Aliases Aliases => [Alias.Required("debug", "uart0"), Alias.Required("pwm0", "pwm0")];
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 32 * 1024),
        Capacity = [PwmFamily.Max(pwmCap)],
        DriverCapacity = timCap.HasValue ? [Tim.Max(timCap.Value)] : [],
        OptionalAliases = [("pwm1", PwmFamily.Ref)]
    };
}

sealed class DerivedTwoTimBoard : DerivedBoard<ExpandableTimMainBoard>
{
    public override string Name => "pwm-derived-two-tim";

    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var h7 = ExpandableTimMainBoard.H723;
            return
            [
                Base.Device("uart0"),
                new Tim("tim3", h7.TIM3)
                {
                    PeriodNs = PwmFamily.FreqHz(20_000),
                    Channels = [new Pwm("pwm0", TimChannel.Ch1, h7.PC6)]
                },
                new Tim("tim4", h7.TIM4)
                {
                    PeriodNs = PwmFamily.FreqHz(1_000),
                    PeriodPolicy = PwmPeriodPolicy.Mutable,
                    Channels = [new Pwm("pwm1", TimChannel.Ch2, h7.PD13)]
                }
            ];
        }
    }

    public override Aliases Aliases =>
    [
        Alias.Bind("debug", "uart0"),
        Alias.Bind("pwm0", "pwm0"),
        Alias.Bind("pwm1", "pwm1")
    ];
}

sealed class ReservedPwmMainBoard : BoardDefinition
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
        AlsoSupport = [Tim.Support(1), Pwm.Support(2)],
        OptionalAliases = [("pwm0", PwmFamily.Ref)]
    };
}

sealed class DerivedReservedPwmBoard : DerivedBoard<ReservedPwmMainBoard>
{
    public override string Name => "pwm-derived-reserved";
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var h7 = ReservedPwmMainBoard.H723;
            return
            [
                Base.Device("uart0"),
                new Tim("tim3", h7.TIM3)
                {
                    PeriodNs = PwmFamily.FreqHz(20_000),
                    Channels =
                    [
                        new Pwm("pwm0", TimChannel.Ch1, h7.PC6),
                        new Pwm("pwm1", TimChannel.Ch2, h7.PC7)
                    ]
                }
            ];
        }
    }
    public override Aliases Aliases => [Alias.Bind("debug", "uart0"), Alias.Bind("pwm0", "pwm0")];
}
