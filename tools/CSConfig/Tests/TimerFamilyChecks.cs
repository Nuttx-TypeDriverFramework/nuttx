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
using ST.STM32.STM32H7.STM32H743;
using Timer = ST.STM32.STM32H7.Host.Timer;

// 1. Reflection discovery, SSOT metadata, and TeardownOrder == 49 (between gfx2d=45 and crc=50)
{
    Assert(NuttXFamilyRegistry.IsSupported("timer") &&
           NuttXFamilyRegistry.MapCFamilyEnumMacro("timer") == "OS_FAMILY_TIMER" &&
           NuttXFamilyRegistry.IsSessionParked("timer") &&
           NuttXFamilyRegistry.MapResetFunction("timer") == "os_timer_family_reset" &&
           NuttXFamilyRegistry.TryGetPackage(TimerFamily.Ref, out var pkg) &&
           ReferenceEquals(pkg, TimerFamily.Package) &&
           pkg.TeardownOrder == 49,
        "TimerFamily must be auto-discovered with OS_FAMILY_TIMER, SessionParked=true, os_timer_family_reset, and TeardownOrder=49.");

    Assert(TimerFamily.Ref.ConfigSymbol == "OS_TIMER" &&
           TimerFamily.Ref.PublicHeader == "<nuttx/typed/timer.h>" &&
           TimerFamily.Ref.StorageHeader == "<nuttx/typed/backend/timer_storage.h>" &&
           TimerFamily.Ref.DeviceType.Name == "os_timer_dev" &&
           TimerFamily.FreqHz(10_000u) == 100_000UL,
        "TimerFamily.Ref metadata or FreqHz mismatch.");

    // Pure ConfigSchema: zero CIdent macros in family & STM32H7 driver schema prototypes
    Assert(!ContainsCIdent(TimerFamily.Ref.ConfigSchema) &&
           !ContainsCIdent(Timer.DriverRef.ConfigSchema),
        "TimerFamily and STM32H7 Timer ConfigSchema must be pure (zero CIdent macros).");

    var orderedNames = NuttXFamilyRegistry.All.Select(p => p.Family.Name).ToList();
    int idxGfx2d = orderedNames.IndexOf("gfx2d");
    int idxTimer = orderedNames.IndexOf("timer");
    int idxCrc = orderedNames.IndexOf("crc");
    Assert(idxGfx2d >= 0 && idxTimer > idxGfx2d && (idxCrc < 0 || idxTimer < idxCrc),
        $"Expected gfx2d (45) < timer (49) < crc (50), got [{string.Join(", ", orderedNames)}].");

    var cntNode = new FakeTimerNode("timer0", instanceId: 5u, mode: TimerModeKind.Periodic, periodNs: 1_000_000UL, mutable: true);
    var encNode = new FakeTimerNode("enc0", instanceId: 4u, mode: TimerModeKind.Encoder, encScale: TimerEncoderScale.X4, filter: 4);
    var capNode = new FakeTimerNode("cap0", instanceId: 15u, mode: TimerModeKind.Capture, capMode: TimerCaptureMode.PwmInput, capEdge: TimerCaptureEdge.Rising, capTickHz: 1_000_000u, capCh: 1, prescaler: 1);

    Assert(!typeof(IDmaTransportNode).IsAssignableFrom(cntNode.GetType()) &&
           cntNode.Level == InitLevel.Bus &&
           TimerFamily.Package.DescribeDevice(cntNode) == "counter 1000 us, mutable" &&
           TimerFamily.Package.DescribeDevice(encNode) == "encoder x4, filter=4" &&
           TimerFamily.Package.DescribeDevice(capNode) == "capture pwm-in ch1, 1 MHz" &&
           TimerFamily.Package.DescribeDevice(new FakeNonTimerNode("pwm0")) is null,
        "TimerNodeBase defaults, non-DMA contract, or DescribeDevice mismatch.");
}

// 2. Kernel timer exclusive manifests check
{
    string repoRoot = ResolveRepoRoot();
    string timerCsConfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "timer", "CSConfig.cs"));
    string timerKconfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "timer", "Kconfig"));
    string timerCmake = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "timer", "family.cmake"));

    Assert(timerCsConfig.Contains("\"OS_TIMER\"", StringComparison.Ordinal) &&
           timerKconfig.Contains("config OS_TIMER", StringComparison.Ordinal) &&
           timerCmake.Contains("CONFIG_OS_TIMER", StringComparison.Ordinal) &&
           timerCmake.Contains("CONFIG_SENSORS_QENCODER", StringComparison.Ordinal),
        "nuttx/drivers/typed/timer/{CSConfig.cs,Kconfig,family.cmake} contract mismatch.");
}

// 3. Positive tri-mode board (Counter + Encoder + Capture) + derived board omitting optional aliases
{
    var mainBoard = new TriModeTimerMainBoard();
    var derivedCounterOnly = new CounterOnlyDerivedBoard();
    var profile = HardwareProfile.From(mainBoard, [(derivedCounterOnly, "devicetree/derived/counter_only.cs")]);

    var temp = Directory.CreateTempSubdirectory("csconfig-timer-trimode-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string genDir = Path.Combine(temp.FullName, "generated", "typed");
        string fwC = File.ReadAllText(Path.Combine(genDir, "typed_firmware.c"));
        string devH = File.ReadAllText(Path.Combine(genDir, "devices.h"));
        byte[] mainDtb = File.ReadAllBytes(Path.Combine(genDir, "board.dtb"));
        byte[] derivedDtb = File.ReadAllBytes(Path.Combine(genDir, "counteronlyderivedboard.dtb"));

        Assert(fwC.Contains(".name = \"timer\"", StringComparison.Ordinal) &&
               fwC.Contains("OS_FAMILY_TIMER", StringComparison.Ordinal) &&
               fwC.Contains("OS_FAMILY_FLAG_SESSION_PARKED", StringComparison.Ordinal) &&
               fwC.Contains("os_timer_family_reset", StringComparison.Ordinal) &&
               fwC.Contains("g_os_timer_devs[3u]", StringComparison.Ordinal) &&
               fwC.Contains("<nuttx/typed/backend/timer_storage.h>", StringComparison.Ordinal) &&
               fwC.Contains("OS_FIELD(os_timer_family_config_t, initial_period_ns, U64)", StringComparison.Ordinal) &&
               fwC.Contains("OS_FIELD(os_timer_family_config_t, capture_tick_hz, U32)", StringComparison.Ordinal) &&
               fwC.Contains("OS_FIELD(os_timer_family_config_t, ch_b_inverted, BOOL)", StringComparison.Ordinal),
            "typed_firmware.c missing expected OS_FAMILY_TIMER emission.");

        Assert(devH.Contains("OS_ALIAS_TIMER", StringComparison.Ordinal) &&
               devH.Contains("OS_ALIAS_ENC0", StringComparison.Ordinal) &&
               devH.Contains("OS_ALIAS_CAP0", StringComparison.Ordinal) &&
               devH.Contains("os_timer_alias", StringComparison.Ordinal) &&
               devH.Contains("<nuttx/typed/timer.h>", StringComparison.Ordinal),
            "devices.h missing expected OS_ALIAS_TIMER / OS_ALIAS_ENC0 / OS_ALIAS_CAP0 declarations.");

        Assert(profile.ConfigRequirements.Any(r => r.Symbol == "OS_TIMER" && r.Required) &&
               !profile.ConfigRequirements.Any(r => r.Symbol == "OS_DMA" && r.Required),
            "Timer board must require OS_TIMER without pulling in OS_DMA.");

        using var mainDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(mainDtb));
        using var derivedDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(derivedDtb));
        string mainFp = mainDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        string derivedFp = derivedDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        Assert(mainFp == derivedFp, "Main and derived DTBs must share exact firmware-fingerprint.");

        var devNodes = mainDoc.RootElement.GetProperty("root").GetProperty("nodes")
            .GetProperty("devices").GetProperty("nodes");
        var encProps = devNodes.GetProperty("enc0").GetProperty("nodes")
            .GetProperty("family-config").GetProperty("properties");
        Assert(encProps.GetProperty("mode").GetProperty("value").GetUInt32() == 3u &&
               encProps.GetProperty("encoder_scale").GetProperty("value").GetUInt32() == 4u &&
               encProps.GetProperty("input_filter").GetProperty("value").GetUInt32() == 4u,
            "enc0 DTB family-config mismatch.");

        var capProps = devNodes.GetProperty("cap0").GetProperty("nodes")
            .GetProperty("family-config").GetProperty("properties");
        Assert(capProps.GetProperty("mode").GetProperty("value").GetUInt32() == 4u &&
               capProps.GetProperty("capture_mode").GetProperty("value").GetUInt32() == 3u &&
               capProps.GetProperty("capture_tick_hz").GetProperty("value").GetUInt32() == 1_000_000u,
            "cap0 DTB family-config mismatch.");
    }
    finally
    {
        temp.Delete(recursive: true);
    }
}

// 4. Positive AlsoSupport pre-reservation (Gate 1)
{
    var profile = HardwareProfile.From(
        new AlsoSupportTimerMainBoard(),
        [(new AlsoSupportTimerDerivedBoard(), "devicetree/derived/with_timer.cs")]);

    var temp = Directory.CreateTempSubdirectory("csconfig-timer-alsosupport-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string fwC = File.ReadAllText(Path.Combine(temp.FullName, "generated", "typed", "typed_firmware.c"));
        Assert(fwC.Contains("g_os_timer_devs[2u]", StringComparison.Ordinal) &&
               profile.ConfigRequirements.Any(r => r.Symbol == "OS_TIMER" && r.Required),
            "AlsoSupport must reserve g_os_timer_devs[2u] and require OS_TIMER.");
    }
    finally
    {
        temp.Delete(recursive: true);
    }
}

// 5. Negative gates
{
    // 5a. Wrong family driver
    AssertThrows<ArgumentException>(
        () => TimerFamily.Support(FakeNonTimerNode.PwmDriver),
        "SupportWrongFamily");

    // 5b. Zero maxDevices / zero FreqHz
    AssertThrows<ArgumentOutOfRangeException>(
        () => TimerFamily.Support(FakeTimerNode.TimerDriver, maxDevices: 0),
        "SupportZeroDevices");
    AssertThrows<ArgumentOutOfRangeException>(
        () => TimerFamily.FreqHz(0u),
        "FreqZero");

    // 5c. MergeCapacity uint32 overflow & zero maxDevices
    {
        var ctx = new ValidationContext();
        TimerFamily.Package.MergeCapacity([], [new DriverSupport(FakeTimerNode.TimerDriver, 0u)], [], ctx);
        Assert(ctx.Errors.Any(e => e.Category == "OSCFG_CONFIG_MISSING"),
            "MergeCapacity must reject MaxDevices == 0.");
    }
    {
        var ctx = new ValidationContext();
        TimerFamily.Package.MergeCapacity(
            [],
            [new DriverSupport(FakeTimerNode.TimerDriver, uint.MaxValue),
             new DriverSupport(FakeTimerNode.TimerDriver, 1u)],
            [],
            ctx);
        Assert(ctx.Errors.Any(e => e.Category == "OSCFG_VALUE_RANGE"),
            "MergeCapacity must guard uint32 overflow.");
    }

    // 5d. Counter zero period
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomTimerBoard([new FakeTimerNode("t0", periodNs: 0UL)])),
        "OSCFG_VALUE_RANGE",
        "initialPeriodNs",
        "ZeroPeriod");

    // 5e. Filter > 15
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomTimerBoard([new FakeTimerNode("e0", mode: TimerModeKind.Encoder, encScale: TimerEncoderScale.X4, filter: 16)])),
        "OSCFG_VALUE_RANGE",
        "inputFilter",
        "FilterTooLarge");

    // 5f. Capture PWM_INPUT with Both edge
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomTimerBoard([
            new FakeTimerNode("c0", mode: TimerModeKind.Capture, capMode: TimerCaptureMode.PwmInput, capEdge: TimerCaptureEdge.Both, capTickHz: 1_000_000u, capCh: 1, prescaler: 1)])),
        "OSCFG_VALUE_RANGE",
        "CaptureMode.Edge",
        "PwmInputBothEdge");

    // 5g. Capture EDGE with invalid prescaler 3
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomTimerBoard([
            new FakeTimerNode("c0", mode: TimerModeKind.Capture, capMode: TimerCaptureMode.Edge, capEdge: TimerCaptureEdge.Rising, capTickHz: 1_000_000u, capCh: 1, prescaler: 3)])),
        "OSCFG_VALUE_RANGE",
        "inputPrescaler",
        "BadEdgePrescaler");

    // 5h. Capacity smaller than main usage / unknown budget key
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomTimerBoard(
            [new FakeTimerNode("t0", instanceId: 5u), new FakeTimerNode("t1", instanceId: 7u)],
            capacities: [TimerFamily.Max(devices: 1)])),
        "OSCFG_CONFIG_MISSING",
        "cannot be less than",
        "CapacityTooSmall");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomTimerBoard(
            [new FakeTimerNode("t0")],
            capacities: [new FamilyCapacity(TimerFamily.Ref, new Dictionary<string, uint> { ["bogus"] = 2u })])),
        "OSCFG_CONFIG_MISSING",
        "Unknown Timer capacity budget key",
        "UnknownBudgetKey");

    // 5i. Derived board exceeding firmware capacity
    ExpectOscfgError(
        () => HardwareProfile.From(
            new AlsoSupportTimerMainBoard(),
            [(new ThreeTimersDerivedBoard(), "devicetree/derived/three_timers.cs")]),
        "OSCFG_CONFIG_MISSING",
        "exceeding firmware capacity",
        "DerivedExceedsCapacity");

    // 5j. Shared TIM & shared IRQ resource conflict
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomTimerBoard(
            [new FakeTimerNode("t0", instanceId: 3u, irqNum: 29),
             new FakeTimerNode("t1", instanceId: 3u, irqNum: 29)])),
        "OSCFG_",
        "TIM3",
        "DuplicateTimResource");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomTimerBoard(
            [new FakeTimerNode("tim8", instanceId: 8u, irqNum: 44),
             new FakeTimerNode("tim13", instanceId: 13u, irqNum: 44)])),
        "OSCFG_",
        "IRQ:44",
        "SharedIrqConflict");

    // 5k. Invalid C device name
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomTimerBoard([new FakeTimerNode("0bad-tim")])),
        "OSCFG_TOPOLOGY",
        "valid C identifier",
        "BadDeviceName");
}

// 6. STM32H7 Timer host integration, cross-family conflict, split CC IRQ, and timing solver checks
{
    // 6a. Tim (PWM/Trigger) vs Timer conflict on TIM3 -> OSCFG_RESOURCE_CONFLICT
    ExpectOscfgError(
        () => HardwareProfile.From(new H743TimVsTimerConflictBoard()),
        "OSCFG_RESOURCE_CONFLICT",
        "TIM3",
        "H743TimVsTimerConflict");

    // 6b. TIM6 (Timer) + DAC(Dma=...) -> IRQ:54 conflict
    ExpectOscfgError(
        () => HardwareProfile.From(new H743Tim6AndDmaDacIrq54ConflictBoard()),
        "OSCFG_",
        "IRQ:54",
        "H743Tim6AndDmaDacIrq54Conflict");

    // 6c. TIM6 (Timer) + single-shot DAC(Dma=null) -> zero conflict
    {
        var profile = HardwareProfile.From(new H743Tim6AndSingleShotDacCoexistBoard());
        Assert(profile.ConfigRequirements.Any(r => r.Symbol == "OS_TIMER" && r.Required) &&
               profile.ConfigRequirements.Any(r => r.Symbol == "OS_DAC" && r.Required) &&
               !profile.ConfigRequirements.Any(r => r.Symbol == "OS_DMA" && r.Required),
            "TIM6 Timer + single-shot DAC must coexist with zero conflict and no OS_DMA.");
    }

    // 6d. TIM8 + TIM13 -> IRQ:44 conflict
    ExpectOscfgError(
        () => HardwareProfile.From(new H743Tim8AndTim13Irq44ConflictBoard()),
        "OSCFG_",
        "IRQ:44",
        "H743Tim8AndTim13Irq44Conflict");

    // 6e. TIM1/TIM8 split CC IRQ emitted in BOTH Encoder and Capture modes (and absent in Counter mode)
    {
        var profile = HardwareProfile.From(new H743SplitCcIrqBoard());
        var timers = profile.MainBoard.Devices.OfType<Timer>().ToDictionary(t => t.Name);

        static int IrqResourceCount(Timer t) =>
            t.Resources.Count(r => r.Provider.Kind == ResourceKind.Irq);
        static bool HasSplitCcFlag(Timer t) =>
            ((CBool)((CStruct)t.HwConfig).Fields.Single(f => f.Name == "has_split_cc_irq").Value).Value;

        Assert(IrqResourceCount(timers["tim1_enc"]) == 2 &&
               HasSplitCcFlag(timers["tim1_enc"]) &&
               IrqResourceCount(timers["tim8_cap"]) == 2 &&
               HasSplitCcFlag(timers["tim8_cap"]),
            "TIM1 Encoder and TIM8 Capture must emit 2 IRQ resources (UP + CC) and has_split_cc_irq == true.");

        var profile2 = HardwareProfile.From(new H743SplitCcIrqReverseBoard());
        var timers2 = profile2.MainBoard.Devices.OfType<Timer>().ToDictionary(t => t.Name);
        Assert(IrqResourceCount(timers2["tim1_cap"]) == 2 &&
               HasSplitCcFlag(timers2["tim1_cap"]) &&
               IrqResourceCount(timers2["tim8_enc"]) == 2 &&
               HasSplitCcFlag(timers2["tim8_enc"]) &&
               IrqResourceCount(timers2["tim5_cnt"]) == 1 &&
               !HasSplitCcFlag(timers2["tim5_cnt"]),
            "TIM1 Capture and TIM8 Encoder must emit split CC IRQ; TIM5 Counter must emit single IRQ.");
    }

    // 6f. Basic timers TIM6/TIM7 rejected for Encoder and Capture
    ExpectOscfgError(
        () => HardwareProfile.From(new H743CustomBoard([
            new Timer("bad_enc6", STM32H743XIH6.Chip.TIM6,
                TimerMode.Encoder(STM32H743XIH6.Chip.PB6, STM32H743XIH6.Chip.PB7))])),
        "OSCFG_TOPOLOGY",
        "encoder",
        "Tim6EncoderRejected");

    ExpectOscfgError(
        () => HardwareProfile.From(new H743CustomBoard([
            new Timer("bad_enc7", STM32H743XIH6.Chip.TIM7,
                TimerMode.Encoder(STM32H743XIH6.Chip.PB6, STM32H743XIH6.Chip.PB7))])),
        "OSCFG_TOPOLOGY",
        "encoder",
        "Tim7EncoderRejected");

    ExpectOscfgError(
        () => HardwareProfile.From(new H743CustomBoard([
            new Timer("bad_cap6", STM32H743XIH6.Chip.TIM6,
                TimerMode.Capture(TimChannel.Ch1, STM32H743XIH6.Chip.PA6, TimerCaptureMode.Edge))])),
        "OSCFG_TOPOLOGY",
        "basic timer",
        "Tim6CaptureRejected");

    ExpectOscfgError(
        () => HardwareProfile.From(new H743CustomBoard([
            new Timer("bad_cap7", STM32H743XIH6.Chip.TIM7,
                TimerMode.Capture(TimChannel.Ch1, STM32H743XIH6.Chip.PA6, TimerCaptureMode.Edge))])),
        "OSCFG_TOPOLOGY",
        "basic timer",
        "Tim7CaptureRejected");

    // 6g. TIM13/TIM16 & CH3/CH4 rejected for PWM Input
    ExpectOscfgError(
        () => HardwareProfile.From(new H743CustomBoard([
            new Timer("bad_pwm13", STM32H743XIH6.Chip.TIM13,
                TimerMode.Capture(TimChannel.Ch1, STM32H743XIH6.Chip.PA6, TimerCaptureMode.PwmInput))])),
        "OSCFG_TOPOLOGY",
        "PWM Input",
        "Tim13PwmInputRejected");

    ExpectOscfgError(
        () => HardwareProfile.From(new H743CustomBoard([
            new Timer("bad_pwm16", STM32H743XIH6.Chip.TIM16,
                TimerMode.Capture(TimChannel.Ch1, STM32H743XIH6.Chip.PB8, TimerCaptureMode.PwmInput))])),
        "OSCFG_TOPOLOGY",
        "PWM Input",
        "Tim16PwmInputRejected");

    ExpectOscfgError(
        () => HardwareProfile.From(new H743CustomBoard([
            new Timer("bad_pwm_ch3", STM32H743XIH6.Chip.TIM4,
                TimerMode.Capture(TimChannel.Ch3, STM32H743XIH6.Chip.PB8, TimerCaptureMode.PwmInput))])),
        "OSCFG_VALUE_RANGE",
        "Ch1 or Ch2",
        "Tim4Ch3PwmInputRejected");

    ExpectOscfgError(
        () => HardwareProfile.From(new H743CustomBoard([
            new Timer("bad_pwm_ch4", STM32H743XIH6.Chip.TIM4,
                TimerMode.Capture(TimChannel.Ch4, STM32H743XIH6.Chip.PD15, TimerCaptureMode.PwmInput))])),
        "OSCFG_VALUE_RANGE",
        "Ch1 or Ch2",
        "Tim4Ch4PwmInputRejected");

    // 6h. Timer.TrySolveCounterTiming() 16-bit & 32-bit math verification
    {
        // 240 MHz, 1 ms (1_000_000 ns):
        // 32-bit: 240,000 ticks fits in ARR with PSC = 0, ARR = 239,999, exact 0 ppm error
        Assert(Timer.TrySolveCounterTiming(240_000_000u, 1_000_000UL, is32Bit: true,
                   out uint psc32, out uint arr32, out ulong actual32, out uint err32, out _) &&
               psc32 == 0u && arr32 == 239_999u && actual32 == 1_000_000UL && err32 == 0u,
            $"32-bit 1 ms solve mismatch: PSC={psc32} ARR={arr32} actual={actual32} err={err32}.");

        // 16-bit: 240,000 ticks requires minDiv = ceil(240000 / 65536) = 4 -> PSC = 3, ARR = 59,999, exact 0 ppm
        Assert(Timer.TrySolveCounterTiming(240_000_000u, 1_000_000UL, is32Bit: false,
                   out uint psc16, out uint arr16, out ulong actual16, out uint err16, out _) &&
               psc16 == 3u && arr16 == 59_999u && actual16 == 1_000_000UL && err16 == 0u,
            $"16-bit 1 ms solve mismatch: PSC={psc16} ARR={arr16} actual={actual16} err={err16}.");

        // 240 MHz, 20 s: 4.8e9 ticks exceeds 16-bit max (65536 * 65536 = 4.2949e9) -> fails 16-bit, succeeds 32-bit
        Assert(!Timer.TrySolveCounterTiming(240_000_000u, 20_000_000_000UL, is32Bit: false,
                   out _, out _, out _, out _, out string? reason16) &&
               reason16 is not null && reason16.Contains("16-bit", StringComparison.Ordinal),
            "20 s at 240 MHz must fail 16-bit counter solver.");

        Assert(Timer.TrySolveCounterTiming(240_000_000u, 20_000_000_000UL, is32Bit: true,
                   out uint psc32Long, out uint arr32Long, out ulong actual32Long, out uint err32Long, out _) &&
               psc32Long == 1u && arr32Long == 2_399_999_999u &&
               actual32Long == 20_000_000_000UL && err32Long == 0u,
            $"32-bit 20 s solve mismatch: PSC={psc32Long} ARR={arr32Long} actual={actual32Long} err={err32Long}.");

        // Below MinCounterSteps (2 ticks) & zero arguments must fail
        Assert(!Timer.TrySolveCounterTiming(240_000_000u, 4UL, is32Bit: true, out _, out _, out _, out _, out _) &&
               !Timer.TrySolveCounterTiming(0u, 1_000_000UL, is32Bit: true, out _, out _, out _, out _, out _) &&
               !Timer.TrySolveCounterTiming(240_000_000u, 0UL, is32Bit: true, out _, out _, out _, out _, out _),
            "TrySolveCounterTiming must reject < 2 ticks, 0 Hz clock, and 0 ns period.");
    }
}

Console.WriteLine("PASS: TimerFamilyChecks (all positive & negative gates passed)");

static void Assert(bool cond, string message)
{
    if (!cond)
        throw new InvalidOperationException("TimerFamilyChecks failed: " + message);
}

static bool ContainsCIdent(CValue? val) => val switch
{
    null => false,
    CIdent => true,
    CStruct s => s.Fields.Any(f => ContainsCIdent(f.Value)),
    CArray a => a.Items.Any(ContainsCIdent),
    _ => false
};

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
        if (File.Exists(Path.Combine(dir.FullName, "nuttx", "drivers", "typed", "timer", "CSConfig.cs")))
            return dir.FullName;
        dir = dir.Parent;
    }

    throw new DirectoryNotFoundException("Could not locate repository root containing nuttx/drivers/typed/timer/CSConfig.cs.");
}

sealed class FakeTimerChip : IChip
{
    public static FakeTimerChip Instance { get; } = new();
    public string Name => "FAKE_TIMER_SOC";
    public string Architecture => "generic";
    public IReadOnlyDictionary<string, string> Identity => new Dictionary<string, string>
    {
        ["part"] = "FAKE_TIMER_SOC",
        ["nuttx_part"] = "FAKE_TIMER_SOC",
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
    public IReadOnlyList<IProviderNode> Providers => [FakeTimerNode.ClkProvider, FakeTimerNode.IrqProvider];
}

sealed class FakeTimerProvider(string sym, ResourceKind kind) : IProviderNode
{
    public string Symbol => sym;
    public string Header => "<stdint.h>";
    public ResourceKind Kind => kind;
    public CValue? ConfigSchema => new CStruct(
        new CType($"{sym}_config_t", "<stdint.h>"),
        [new CField("id", new CInt(0UL, CIntKind.U32))]);
}

sealed class FakeTimerClockPlan : IClockPlan
{
    public ulong SystemClockHz => 240_000_000UL;
    public CValue Config => new CStruct(new CType("fake_clk_t", "<stdint.h>"),
        [new CField("sys_hz", new CInt(SystemClockHz, CIntKind.U64))]);
    public void Validate(ValidationContext ctx, IChip chip) { }
}

sealed record FakeTimerNode : TimerNodeBase
{
    public static readonly IProviderNode ClkProvider = new FakeTimerProvider("fake_timer_clk", ResourceKind.Clock);
    public static readonly IProviderNode IrqProvider = new FakeTimerProvider("fake_timer_irq", ResourceKind.Irq);

    public static readonly DriverRef TimerDriver = new(
        "fake_timer_driver",
        "test,fake-timer",
        "<stdint.h>",
        "FAKE_TIMER",
        TimerFamily.Ref,
        ConfigSchema: new CStruct(
            new CType("fake_timer_driver_config_t", "<stdint.h>"),
            [new CField("instance_id", new CInt(0UL, CIntKind.U32))]));

    private readonly uint instanceId;
    private readonly int irqNum;
    private readonly TimerModeKind mode;
    private readonly ulong periodNs;
    private readonly uint capTickHz;
    private readonly TimerTrgo trgo;
    private readonly TimerEncoderScale encScale;
    private readonly TimerCaptureMode capMode;
    private readonly TimerCaptureEdge capEdge;
    private readonly byte capCh;
    private readonly byte filter;
    private readonly byte prescaler;
    private readonly bool mutable;

    public FakeTimerNode(
        string name,
        uint instanceId = 5u,
        int irqNum = -1,
        TimerModeKind mode = TimerModeKind.Periodic,
        ulong periodNs = 1_000_000UL,
        uint capTickHz = 0u,
        TimerTrgo trgo = TimerTrgo.None,
        TimerEncoderScale encScale = TimerEncoderScale.None,
        TimerCaptureMode capMode = TimerCaptureMode.None,
        TimerCaptureEdge capEdge = TimerCaptureEdge.None,
        byte capCh = 0,
        byte filter = 0,
        byte prescaler = 0,
        bool mutable = true) : base(name)
    {
        this.instanceId = instanceId;
        this.irqNum = irqNum >= 0 ? irqNum : (int)(50 + instanceId);
        this.mode = mode;
        this.periodNs = periodNs;
        this.capTickHz = capTickHz;
        this.trgo = trgo;
        this.encScale = encScale;
        this.capMode = capMode;
        this.capEdge = capEdge;
        this.capCh = capCh;
        this.filter = filter;
        this.prescaler = prescaler;
        this.mutable = mutable;
    }

    public override TimerModeKind TimerMode => mode;
    public override ulong InitialPeriodNs => periodNs;
    public override uint CaptureTickHz => capTickHz;
    public override TimerTrgo Trgo => trgo;
    public override TimerEncoderScale EncoderScale => encScale;
    public override TimerCaptureMode CaptureMode => capMode;
    public override TimerCaptureEdge CaptureEdge => capEdge;
    public override byte CaptureChannel => capCh;
    public override byte InputFilter => filter;
    public override byte InputPrescaler => prescaler;
    public override bool PeriodMutable => mutable;
    public override DriverRef Driver => TimerDriver;

    public override IEnumerable<ResourceUse> Resources =>
    [
        new ResourceUse(
            ClkProvider,
            new CStruct(new CType("fake_timer_clk_config_t", "<stdint.h>"),
                [new CField("id", new CInt(instanceId, CIntKind.U32))]),
            [new ResourceKey("tim", $"TIM{instanceId}")]),
        new ResourceUse(
            IrqProvider,
            new CStruct(new CType("fake_timer_irq_config_t", "<stdint.h>"),
                [new CField("id", new CInt((uint)irqNum, CIntKind.U32))]),
            [new ResourceKey("irq", $"IRQ:{irqNum}")])
    ];

    public override CValue HwConfig => new CStruct(
        TimerDriver.ConfigType,
        [new CField("instance_id", new CInt(instanceId, CIntKind.U32))]);

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed record FakeNonTimerNode : PwmChannelNodeBase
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

    public FakeNonTimerNode(string name) : base(name) { }

    public override ulong InitialPeriodNs => 1_000_000UL;
    public override PwmPeriodPolicy PeriodPolicy => PwmPeriodPolicy.Fixed;
    public override DriverRef Driver => PwmDriver;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => new CStruct(
        PwmDriver.ConfigType,
        [new CField("channel", new CInt(0UL, CIntKind.U8))]);
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed class TriModeTimerMainBoard : BoardDefinition
{
    public override IChip Chip => FakeTimerChip.Instance;
    public override IClockPlan Clock => new FakeTimerClockPlan();
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeTimerNode("timer0", instanceId: 5u, irqNum: 50, mode: TimerModeKind.Periodic, periodNs: 1_000_000UL, mutable: true),
        new FakeTimerNode("enc0", instanceId: 4u, irqNum: 30, mode: TimerModeKind.Encoder, periodNs: 0UL, encScale: TimerEncoderScale.X4, filter: 4, mutable: false),
        new FakeTimerNode("cap0", instanceId: 15u, irqNum: 116, mode: TimerModeKind.Capture, periodNs: 0UL, capTickHz: 1_000_000u, capMode: TimerCaptureMode.PwmInput, capEdge: TimerCaptureEdge.Rising, capCh: 1, prescaler: 1, mutable: false)
    ];
    public override Aliases Aliases =>
    [
        Alias.Optional("timer", "timer0"),
        Alias.Optional("enc0", "enc0"),
        Alias.Optional("cap0", "cap0")
    ];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL)
    };
}

sealed class CounterOnlyDerivedBoard : DerivedBoard<TriModeTimerMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeTimerNode("timer0", instanceId: 7u, irqNum: 55, mode: TimerModeKind.Periodic, periodNs: 500_000UL, mutable: true)
    ];
    public override Aliases Aliases => [Alias.Bind("timer", "timer0")];
}

sealed class AlsoSupportTimerMainBoard : BoardDefinition
{
    public override IChip Chip => FakeTimerChip.Instance;
    public override IClockPlan Clock => new FakeTimerClockPlan();
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL),
        AlsoSupport = [TimerFamily.Support(FakeTimerNode.TimerDriver, maxDevices: 2)],
        OptionalAliases = [("timer", TimerFamily.Ref)]
    };
}

sealed class AlsoSupportTimerDerivedBoard : DerivedBoard<AlsoSupportTimerMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeTimerNode("timer0", instanceId: 5u, irqNum: 50),
        new FakeTimerNode("timer1", instanceId: 7u, irqNum: 55)
    ];
    public override Aliases Aliases => [Alias.Bind("timer", "timer0")];
}

sealed class ThreeTimersDerivedBoard : DerivedBoard<AlsoSupportTimerMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeTimerNode("timer0", instanceId: 5u, irqNum: 50),
        new FakeTimerNode("timer1", instanceId: 7u, irqNum: 55),
        new FakeTimerNode("timer2", instanceId: 2u, irqNum: 28)
    ];
    public override Aliases Aliases => [Alias.Bind("timer", "timer0")];
}

sealed class CustomTimerBoard(
    IReadOnlyList<IDeviceNode> devices,
    IReadOnlyList<FamilyCapacity>? capacities = null) : BoardDefinition
{
    public override IChip Chip => FakeTimerChip.Instance;
    public override IClockPlan Clock => new FakeTimerClockPlan();
    public override IEnumerable<IDeviceNode> Devices => devices;
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL),
        Capacity = capacities ?? []
    };
}

static class H7TimerTestClocks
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
}

sealed class H743CustomBoard(IReadOnlyList<IDeviceNode> devices) : BoardDefinition
{
    public override IChip Chip => STM32H743XIH6.Chip;
    public override IClockPlan Clock => H7TimerTestClocks.H743Default();
    public override IEnumerable<IDeviceNode> Devices => devices;
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x081E0000UL, 0x20000UL) };
}

sealed class H743TimVsTimerConflictBoard : BoardDefinition
{
    public override IChip Chip => STM32H743XIH6.Chip;
    public override IClockPlan Clock => H7TimerTestClocks.H743Default();
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Tim.Trigger("tim3_trig", STM32H743XIH6.Chip.TIM3, sampleHz: 10_000),
        new Timer("tim3_drv", STM32H743XIH6.Chip.TIM3)
    ];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x081E0000UL, 0x20000UL) };
}

sealed class H743Tim6AndDmaDacIrq54ConflictBoard : BoardDefinition
{
    private readonly Tim tim7 = Tim.Trigger("tim7", STM32H743XIH6.Chip.TIM7, sampleHz: 48_000);
    public override IChip Chip => STM32H743XIH6.Chip;
    public override IClockPlan Clock => H7TimerTestClocks.H743Default();
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Timer("timer6", STM32H743XIH6.Chip.TIM6),
        tim7,
        new Dac("dac0", STM32H743XIH6.Chip.DAC1)
        {
            Channels = [DacChannelSpec.Buffered(STM32H743XIH6.Chip.PA4)],
            Trigger = DacTrigger.TimTrgo(tim7),
            Dma = STM32H743XIH6.Chip.DMA1.Stream4
        }
    ];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x081E0000UL, 0x20000UL) };
}

sealed class H743Tim6AndSingleShotDacCoexistBoard : BoardDefinition
{
    public override IChip Chip => STM32H743XIH6.Chip;
    public override IClockPlan Clock => H7TimerTestClocks.H743Default();
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Timer("timer6", STM32H743XIH6.Chip.TIM6),
        new Dac("dac0", STM32H743XIH6.Chip.DAC1)
        {
            Channels = [DacChannelSpec.Buffered(STM32H743XIH6.Chip.PA4)]
        }
    ];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x081E0000UL, 0x20000UL) };
}

sealed class H743Tim8AndTim13Irq44ConflictBoard : BoardDefinition
{
    public override IChip Chip => STM32H743XIH6.Chip;
    public override IClockPlan Clock => H7TimerTestClocks.H743Default();
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Timer("timer8", STM32H743XIH6.Chip.TIM8),
        new Timer("timer13", STM32H743XIH6.Chip.TIM13)
    ];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x081E0000UL, 0x20000UL) };
}

sealed class H743SplitCcIrqBoard : BoardDefinition
{
    public override IChip Chip => STM32H743XIH6.Chip;
    public override IClockPlan Clock => H7TimerTestClocks.H743Default();
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Timer("tim1_enc", STM32H743XIH6.Chip.TIM1,
            TimerMode.Encoder(STM32H743XIH6.Chip.PA8, STM32H743XIH6.Chip.PA9)),
        new Timer("tim8_cap", STM32H743XIH6.Chip.TIM8,
            TimerMode.Capture(TimChannel.Ch1, STM32H743XIH6.Chip.PC6, TimerCaptureMode.PwmInput))
    ];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x081E0000UL, 0x20000UL) };
}

sealed class H743SplitCcIrqReverseBoard : BoardDefinition
{
    public override IChip Chip => STM32H743XIH6.Chip;
    public override IClockPlan Clock => H7TimerTestClocks.H743Default();
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Timer("tim1_cap", STM32H743XIH6.Chip.TIM1,
            TimerMode.Capture(TimChannel.Ch1, STM32H743XIH6.Chip.PA8, TimerCaptureMode.Edge)),
        new Timer("tim8_enc", STM32H743XIH6.Chip.TIM8,
            TimerMode.Encoder(STM32H743XIH6.Chip.PC6, STM32H743XIH6.Chip.PC7)),
        new Timer("tim5_cnt", STM32H743XIH6.Chip.TIM5)
    ];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x081E0000UL, 0x20000UL) };
}
