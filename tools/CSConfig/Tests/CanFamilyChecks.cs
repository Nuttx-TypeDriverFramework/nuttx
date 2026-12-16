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

// 1. Positive: Real ICS V1.3 board (dual can0/can1 @ 80 MHz PLL2Q, 500k/5M FD+BRS, shared 10 KB Message RAM)
//    & derived board_b identical firmware-fingerprint
{
    var profile = BoardTreeLoader.Load(boardManifest, socManifest);
    var temp = Directory.CreateTempSubdirectory("csconfig-can-v13-");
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

        Check(fwC.Contains(".pll2_q = 5u", StringComparison.Ordinal) &&
              fwC.Contains(".fdcan_source = STM32H7_FDCAN_CLK_PLL2Q", StringComparison.Ordinal),
            "V1.3 g_stm32h7_clock_config must emit pll2_q=5u (80 MHz) and fdcan_source=STM32H7_FDCAN_CLK_PLL2Q.");

        var devicesNode = mainDoc.RootElement.GetProperty("root").GetProperty("nodes").GetProperty("devices");
        Check(devicesNode.GetProperty("properties").GetProperty("count").GetProperty("value").GetUInt32() == 43u,
            "V1.3 board must decode 43 devices.");

        var nodes = devicesNode.GetProperty("nodes");

        // Verify can0 (FDCAN1, offset=0, words=928) and can1 (FDCAN2, offset=928, words=928)
        foreach (var (devName, instNum, expectedOffset) in new (string, uint, uint)[]
        {
            ("can0", 1u, 0u),
            ("can1", 2u, 928u)
        })
        {
            var canNode = nodes.GetProperty(devName);
            var props = canNode.GetProperty("properties");
            var fam = canNode.GetProperty("nodes").GetProperty("family-config").GetProperty("properties");
            var hwNode = canNode.GetProperty("nodes").GetProperty("hw-config");
            var hw = hwNode.GetProperty("properties");
            var hwSub = hwNode.GetProperty("nodes");
            var stdShadow = hwSub.GetProperty("std_filter_shadow").GetProperty("properties");
            var extShadow = hwSub.GetProperty("ext_filter_shadow").GetProperty("properties");

            Check(stdShadow.GetProperty("storage-name").GetProperty("value").GetString() == $"{devName}_std_filters" &&
                  stdShadow.GetProperty("bytes").GetProperty("value").GetUInt32() == 128u &&
                  stdShadow.GetProperty("align").GetProperty("value").GetUInt32() == 4u &&
                  extShadow.GetProperty("storage-name").GetProperty("value").GetString() == $"{devName}_ext_filters" &&
                  extShadow.GetProperty("bytes").GetProperty("value").GetUInt32() == 128u &&
                  extShadow.GetProperty("align").GetProperty("value").GetUInt32() == 4u,
                $"V1.3 '{devName}' DTB filter shadow StorageRequest mismatch.");

            Check(props.GetProperty("compatible").GetProperty("value").GetString() == "st,stm32h7-fdcan" &&
                  props.GetProperty("family").GetProperty("value").GetString() == "can" &&
                  props.GetProperty("init-level").GetProperty("value").GetUInt32() == (uint)InitLevel.Bus &&
                  fam.GetProperty("nominal_bps").GetProperty("value").GetUInt32() == 500_000u &&
                  fam.GetProperty("data_bps").GetProperty("value").GetUInt32() == 2_000_000u &&
                  fam.GetProperty("std_filter_capacity").GetProperty("value").GetUInt32() == 32u &&
                  fam.GetProperty("ext_filter_capacity").GetProperty("value").GetUInt32() == 16u &&
                  fam.GetProperty("sw_rx_ring_frames").GetProperty("value").GetUInt32() == 64u &&
                  fam.GetProperty("max_payload_bytes").GetProperty("value").GetUInt32() == 64u &&
                  fam.GetProperty("initial_mode").GetProperty("value").GetUInt32() == 0u &&
                  fam.GetProperty("fd_enabled").GetProperty("value").GetUInt32() == 1u &&
                  fam.GetProperty("brs_enabled").GetProperty("value").GetUInt32() == 1u &&
                  hw.GetProperty("instance_number").GetProperty("value").GetUInt32() == instNum &&
                  hw.GetProperty("msg_ram_offset").GetProperty("value").GetUInt32() == expectedOffset &&
                  hw.GetProperty("msg_ram_words").GetProperty("value").GetUInt32() == 928u &&
                  hw.GetProperty("std_filters").GetProperty("value").GetUInt32() == 32u &&
                  hw.GetProperty("ext_filters").GetProperty("value").GetUInt32() == 16u &&
                  hw.GetProperty("hw_rx_fifo0_depth").GetProperty("value").GetUInt32() == 32u &&
                  hw.GetProperty("hw_tx_fifo_depth").GetProperty("value").GetUInt32() == 16u &&
                  hw.GetProperty("max_payload_bytes").GetProperty("value").GetUInt32() == 64u &&
                  hw.GetProperty("transport_mode").GetProperty("value").GetUInt32() == 1u &&
                  hw.GetProperty("tdc_enable").GetProperty("value").GetUInt32() == 1u &&
                  hw.GetProperty("data_prescaler").GetProperty("value").GetUInt32() <= 2u &&
                  hw.GetProperty("tdc_offset").GetProperty("value").GetUInt32() <= 127u &&
                  hw.GetProperty("iso_mode").GetProperty("value").GetUInt32() == 1u,
                $"V1.3 '{devName}' DTB encoding mismatch.");
        }

        // Verify typed_firmware.c registers CAN family & FDCAN1/2 dynamically without static pools
        Check(!fwC.Contains("g_os_can_devs", StringComparison.Ordinal) &&
              !fwC.Contains("g_os_can_rx_ring_pool", StringComparison.Ordinal) &&
              fwC.Contains(".dev_stride = (uint32_t)sizeof(os_can_dev)", StringComparison.Ordinal) &&
              fwC.Contains("OS_FAMILY_CAN", StringComparison.Ordinal) &&
              fwC.Contains("stm32h7_fdcan_driver", StringComparison.Ordinal) &&
              fwC.Contains("FDCAN1_BASE", StringComparison.Ordinal) &&
              fwC.Contains("FDCAN2_BASE", StringComparison.Ordinal),
            "typed_firmware.c missing CAN family metadata or FDCAN1/2 driver descriptors, or emitted obsolete static pools.");

        foreach (string macro in new[] { "OS_ALIAS_CAN0", "OS_ALIAS_CAN1" })
            Check(devH.Contains(macro, StringComparison.Ordinal), $"devices.h missing {macro}.");

        var cfg = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", profile, baseline: baseBaseline);
        Check(cfg.Find("OS_CAN").Value == "y" && !cfg.Find("OS_CAN").Editable &&
              cfg.Find("STM32H7_FDCAN").Value == "y" && !cfg.Find("STM32H7_FDCAN").Editable &&
              cfg.Find("TESTING_TYPED_CAN_TEST").Value == "y",
            "V1.3 CSConfig must derive read-only OS_CAN=y, STM32H7_FDCAN=y and TESTING_TYPED_CAN_TEST=y.");

        Console.WriteLine($"[INFO] V1.3 30-device board.dtb = {mainDtb.Length} B, board_b.dtb = {boardBDtb.Length} B.");
    }
    finally
    {
        temp.Delete(true);
    }
}

// 2. Positive: 80 MHz Bit-Timing & TDC Solver exhaustive accuracy (0.00% error)
{
    foreach (uint nomBps in new uint[] { 125_000u, 250_000u, 500_000u, 1_000_000u })
    {
        bool ok = Stm32H7FdcanBitTimingSolver.TrySolve(
            kernelHz: 80_000_000u,
            nominalBps: nomBps,
            dataBps: nomBps,
            fdEnabled: false,
            brsEnabled: false,
            nominalSamplePointPermille: 800u,
            dataSamplePointPermille: 750u,
            out var sol,
            out string err,
            out _);

        Check(ok && sol.ActualNominalBps == nomBps && sol.NominalErrorPercent == 0.0 &&
              sol.ActualNominalSamplePointPermille is >= 750u and <= 875u &&
              !sol.TdcEnable,
            $"80 MHz Classic {nomBps} bps solve failed or drifted: {err}");
    }

    foreach (uint dataBps in new uint[] { 1_000_000u, 2_000_000u, 4_000_000u, 5_000_000u })
    {
        bool ok = Stm32H7FdcanBitTimingSolver.TrySolve(
            kernelHz: 80_000_000u,
            nominalBps: 500_000u,
            dataBps: dataBps,
            fdEnabled: true,
            brsEnabled: true,
            nominalSamplePointPermille: 800u,
            dataSamplePointPermille: 750u,
            out var sol,
            out string err,
            out _);

        bool expectTdc = dataBps >= 2_000_000u;
        Check(ok &&
              sol.ActualNominalBps == 500_000u &&
              sol.ActualDataBps == dataBps &&
              sol.DataErrorPercent == 0.0 &&
              sol.TdcEnable == expectTdc &&
              (!expectTdc || (sol.DataPrescaler <= 2 &&
                              sol.TdcOffset == sol.DataTimeSeg1 * sol.DataPrescaler &&
                              sol.TdcOffset <= 127)),
            $"80 MHz FD+BRS 500k/{dataBps} solve failed: {err}");
    }
}

// 3. Positive & Negative: 3-instance shared 10 KB Message RAM layout (<= 2559 words accepted in FDCAN1->2->3 order; > 2559 rejected)
{
    var clk = CreateH723FdcanClockPlan();

    // Positive: Declared in reverse order (FDCAN3, FDCAN1, FDCAN2); each 752 words (total 2256 <= 2559)
    var can2 = new Fdcan("can2", h723.FDCAN3)
    {
        Tx = h723.PF7, Rx = h723.PF6,
        BitRate = CanBitRate.FdBrs(500_000, dataBps: 2_000_000, maxPayloadBytes: 64),
        StdFilters = 16, ExtFilters = 8, HwRxFifo0Depth = 24, HwTxFifoDepth = 16
    };
    // Verify uncompiled EffectiveMessageRamWords fallback returns computed 752 words (never 0!)
    Check(can2.EffectiveMessageRamWords == 752u && can2.MessageRamWords == 752u,
        $"Uncompiled Fdcan.EffectiveMessageRamWords must return computed 752 words, got {can2.EffectiveMessageRamWords}.");

    var can0 = new Fdcan("can0", h723.FDCAN1)
    {
        Tx = h723.PB9, Rx = h723.PB8,
        BitRate = CanBitRate.FdBrs(500_000, dataBps: 2_000_000, maxPayloadBytes: 64),
        StdFilters = 16, ExtFilters = 8, HwRxFifo0Depth = 24, HwTxFifoDepth = 16
    };
    var can1 = new Fdcan("can1", h723.FDCAN2)
    {
        Tx = h723.PB13, Rx = h723.PB12,
        BitRate = CanBitRate.FdBrs(500_000, dataBps: 2_000_000, maxPayloadBytes: 64),
        StdFilters = 16, ExtFilters = 8, HwRxFifo0Depth = 24, HwTxFifoDepth = 16
    };

    var prof3 = HardwareProfile.From(new CustomCanBoard(clk, [can2, can0, can1]));
    prof3.Validate();
    var dtb3 = PlatformDtbWriter.Write(prof3.MainPlatform, FirmwareFingerprintEmitter.ComputeBytes(prof3));
    using var doc3 = JsonDocument.Parse(FdtDecoder.DecodeToJson(dtb3));
    var dev3 = doc3.RootElement.GetProperty("root").GetProperty("nodes").GetProperty("devices").GetProperty("nodes");

    Check(dev3.GetProperty("can0").GetProperty("nodes").GetProperty("hw-config").GetProperty("properties")
              .GetProperty("msg_ram_offset").GetProperty("value").GetUInt32() == 0u &&
          dev3.GetProperty("can1").GetProperty("nodes").GetProperty("hw-config").GetProperty("properties")
              .GetProperty("msg_ram_offset").GetProperty("value").GetUInt32() == 752u &&
          dev3.GetProperty("can2").GetProperty("nodes").GetProperty("hw-config").GetProperty("properties")
              .GetProperty("msg_ram_offset").GetProperty("value").GetUInt32() == 1504u,
        "3-instance Message RAM auto-layout must pack in FDCAN1 -> FDCAN2 -> FDCAN3 order (0, 752, 1504).");

    // Negative: 3 full-size 928-word instances = 2784 > 2559 -> OSCFG_MEMORY_BUDGET
    ExpectProfileError("3 full-size FDCAN instances exceeding 2559 words", new CustomCanBoard(clk,
    [
        new Fdcan("can0", h723.FDCAN1)
        {
            Tx = h723.PB9, Rx = h723.PB8,
            BitRate = CanBitRate.FdBrs(500_000, dataBps: 5_000_000, maxPayloadBytes: 64),
            StdFilters = 32, ExtFilters = 16, HwRxFifo0Depth = 32, HwTxFifoDepth = 16
        },
        new Fdcan("can1", h723.FDCAN2)
        {
            Tx = h723.PB13, Rx = h723.PB12,
            BitRate = CanBitRate.FdBrs(500_000, dataBps: 5_000_000, maxPayloadBytes: 64),
            StdFilters = 32, ExtFilters = 16, HwRxFifo0Depth = 32, HwTxFifoDepth = 16
        },
        new Fdcan("can2", h723.FDCAN3)
        {
            Tx = h723.PF7, Rx = h723.PF6,
            BitRate = CanBitRate.FdBrs(500_000, dataBps: 5_000_000, maxPayloadBytes: 64),
            StdFilters = 32, ExtFilters = 16, HwRxFifo0Depth = 32, HwTxFifoDepth = 16
        }
    ]), "OSCFG_MEMORY_BUDGET");
}

// 4. Positive: TransportMode.Poll accepted & CanBitRate Classic / Fd / FdBrs algebraic variants
{
    var rClassic = CanBitRate.Classic(500_000);
    Check(!rClassic.FdEnabled && !rClassic.BrsEnabled && rClassic.NominalBps == 500_000u &&
          rClassic.DataBps == 500_000u && rClassic.MaxPayloadBytes == 8 && rClassic.DataSamplePointPermille == 750u,
        "CanBitRate.Classic mismatch.");

    var rFd = CanBitRate.Fd(500_000);
    Check(rFd.FdEnabled && !rFd.BrsEnabled && rFd.NominalBps == 500_000u &&
          rFd.DataBps == 500_000u && rFd.MaxPayloadBytes == 64,
        "CanBitRate.Fd mismatch.");

    var rFdBrs = CanBitRate.FdBrs(500_000, dataBps: 2_000_000);
    Check(rFdBrs.FdEnabled && rFdBrs.BrsEnabled && rFdBrs.NominalBps == 500_000u &&
          rFdBrs.DataBps == 2_000_000u && rFdBrs.MaxPayloadBytes == 64,
        "CanBitRate.FdBrs mismatch.");

    var rFdBrsEqual = CanBitRate.FdBrs(500_000, dataBps: 500_000);
    Check(rFdBrsEqual.FdEnabled && rFdBrsEqual.BrsEnabled && rFdBrsEqual.DataBps == 500_000u,
        "CanBitRate.FdBrs with equal nominal/data bps must preserve BrsEnabled=true.");

    var clk = CreateH723FdcanClockPlan();

    var pollBoard = new CustomCanBoard(clk,
    [
        new Fdcan("can_poll", h723.FDCAN1)
        {
            Tx = h723.PB9, Rx = h723.PB8,
            BitRate = CanBitRate.Classic(500_000),
            Transfer = Io.Poll
        }
    ]);
    var pollProf = HardwareProfile.From(pollBoard);
    pollProf.Validate();
    var pollDtb = PlatformDtbWriter.Write(pollProf.MainPlatform, FirmwareFingerprintEmitter.ComputeBytes(pollProf));
    using var pollDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(pollDtb));
    var pollHw = pollDoc.RootElement.GetProperty("root").GetProperty("nodes").GetProperty("devices")
        .GetProperty("nodes").GetProperty("can_poll").GetProperty("nodes").GetProperty("hw-config")
        .GetProperty("properties");
    Check(pollHw.GetProperty("transport_mode").GetProperty("value").GetUInt32() == 0u,
        "TransportMode.Poll must encode transport_mode=0.");
}

// 5. Negative: Clock plan errors (FdcanSource=None, FdcanKerHz > 100 MHz) -> OSCFG_CLOCK_CONFLICT
{
    var noFdcanClk = new H723ClockPlan
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    ExpectProfileError("FDCAN node with FdcanSource=None", new CustomCanBoard(noFdcanClk,
    [
        new Fdcan("can0", h723.FDCAN1) { Tx = h723.PB9, Rx = h723.PB8 }
    ]), "OSCFG_CLOCK_CONFLICT");

    var tooFastClk = new H723ClockPlan
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        Pll2M = 4, Pll2N = 200, Pll2Q = 2, // 200 MHz > 100 MHz FDCAN max!
        FdcanSource = FdcanClockSource.Pll2Q,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    ExpectProfileError("FDCAN kernel clock 200 MHz > 100 MHz", new CustomCanBoard(tooFastClk,
    [
        new Fdcan("can0", h723.FDCAN1) { Tx = h723.PB9, Rx = h723.PB8 }
    ]), "OSCFG_CLOCK_CONFLICT");
}

// 6. Negative: Illegal pin AF & duplicate FDCAN instance
{
    var clk = CreateH723FdcanClockPlan();

    ExpectProfileError("FDCAN1 illegal TX pin PA9", new CustomCanBoard(clk,
    [
        new Fdcan("bad_pin", h723.FDCAN1) { Tx = h723.PA9, Rx = h723.PB8 }
    ]), "OSCFG_PIN_CONFLICT");

    ExpectProfileError("Duplicate FDCAN1 instance", new CustomCanBoard(clk,
    [
        new Fdcan("can0", h723.FDCAN1) { Tx = h723.PB9, Rx = h723.PB8 },
        new Fdcan("can0_dup", h723.FDCAN1) { Tx = h723.PD1, Rx = h723.PD0 }
    ]), "OSCFG_RESOURCE_CONFLICT");
}

// 7. Negative: Value range errors (dataBps < nominalBps, invalid maxPayloadBytes) -> OSCFG_VALUE_RANGE
{
    var clk = CreateH723FdcanClockPlan();

    ExpectProfileError("dataBps < nominalBps", new CustomCanBoard(clk,
    [
        new Fdcan("bad_rate", h723.FDCAN1)
        {
            Tx = h723.PB9, Rx = h723.PB8,
            BitRate = CanBitRate.FdBrs(500_000, dataBps: 250_000)
        }
    ]), "OSCFG_VALUE_RANGE");

    ExpectProfileError("Invalid maxPayloadBytes=10", new CustomCanBoard(clk,
    [
        new Fdcan("bad_len", h723.FDCAN1)
        {
            Tx = h723.PB9, Rx = h723.PB8,
            BitRate = CanBitRate.FdBrs(500_000, dataBps: 2_000_000, maxPayloadBytes: 10)
        }
    ]), "OSCFG_VALUE_RANGE");
}

// 8. Positive & Negative: Firmware.AlsoSupport + Cross-clock FdcanSource consistency
{
    var mainBoard = new ReservedCanMainBoard();
    var derivedValid = new DerivedReservedCanBoard();
    var prof = HardwareProfile.From(mainBoard, [(derivedValid, "derived/can_reserved.cs")],
        mainSourceFile: "devicetree/board.cs");
    prof.Validate();

    var cfg = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", prof, baseline: baseBaseline);
    Check(cfg.Find("OS_CAN").Value == "y" && !cfg.Find("OS_CAN").Editable &&
          cfg.Find("STM32H7_FDCAN").Value == "y" && !cfg.Find("STM32H7_FDCAN").Editable,
        "Reserved CAN via AlsoSupport must derive read-only OS_CAN=y and STM32H7_FDCAN=y.");

    // Negative: FDCAN bound to HSE clock validated against Pll2Q firmware clock plan -> OSCFG_CLOCK_CONFLICT
    var mismatchedClk = new H723ClockPlan
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        FdcanSource = FdcanClockSource.Hse,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    var canOnHse = new Fdcan("can0", h723.FDCAN1)
    {
        Tx = h723.PB9, Rx = h723.PB8,
        BitRate = CanBitRate.Classic(500_000)
    }.Bind(h723, mismatchedClk);
    var mismatchCtx = new ValidationContext();
    ((IStm32H7ClockConsumer)canOnHse).ValidateAgainstClockPlan(ReservedCanMainBoard.Clk, mismatchCtx);
    Check(mismatchCtx.Errors.Any(e => e.Category == "OSCFG_CLOCK_CONFLICT"),
        "IStm32H7ClockConsumer on Fdcan must detect cross-board FdcanSource mismatch.");

    // Negative: Main board declares AlsoSupport(Fdcan) with FdcanSource=None -> OSCFG_CLOCK_CONFLICT
    ExpectProfileError("AlsoSupport FDCAN with FdcanSource=None", new ReservedCanNoClockMainBoard(), "OSCFG_CLOCK_CONFLICT");
}

// 9. Positive: Zero-filter FDCAN allocates 0 shadow bytes (CNull), and odd stdFilters keeps dual-instance pool aligned
{
    var clk = CreateH723FdcanClockPlan();

    var zeroBoard = new CustomCanBoard(clk,
    [
        new Fdcan("can_nofilt", h723.FDCAN1)
        {
            Tx = h723.PB9, Rx = h723.PB8,
            BitRate = CanBitRate.Classic(500_000),
            StdFilters = 0, ExtFilters = 0, SwRxRingFrames = 64
        }
    ]);
    var zeroProf = HardwareProfile.From(zeroBoard);
    zeroProf.Validate();
    var tempZero = Directory.CreateTempSubdirectory("csconfig-can-nofilt-");
    try
    {
        PlatformArtifacts.Write(tempZero.FullName, zeroProf);
        string zeroFwC = File.ReadAllText(Path.Combine(tempZero.FullName, "generated", "typed", "typed_firmware.c"));
        byte[] zeroDtb = File.ReadAllBytes(Path.Combine(tempZero.FullName, "generated", "typed", "board.dtb"));
        Check(!zeroFwC.Contains("g_os_can_rx_ring_pool", StringComparison.Ordinal) &&
              zeroProf.MainPlatform.Devices.Single().Storage.Count() == 1 &&
              zeroProf.MainPlatform.Devices.Single().Storage.Single().Bytes == 5632u,
            "Zero-filter FDCAN must request only the RX ring storage slice (exact 64*88 = 5632 B) with zero filter shadow slices.");
        using var zeroDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(zeroDtb));
        var zeroHwNode = zeroDoc.RootElement.GetProperty("root").GetProperty("nodes").GetProperty("devices")
            .GetProperty("nodes").GetProperty("can_nofilt").GetProperty("nodes").GetProperty("hw-config");
        var zeroHwSub = zeroHwNode.GetProperty("nodes");
        Check(!zeroHwSub.TryGetProperty("std_filter_shadow", out _) &&
              !zeroHwSub.TryGetProperty("ext_filter_shadow", out _) &&
              zeroHwNode.GetProperty("properties").TryGetProperty("std_filter_shadow", out _) &&
              zeroHwNode.GetProperty("properties").TryGetProperty("ext_filter_shadow", out _),
            "Zero-filter FDCAN must emit empty DTB properties (CNull) rather than StorageRequest subnodes.");
    }
    finally
    {
        tempZero.Delete(true);
    }

    var oddBoard = new CustomCanBoard(clk,
    [
        new Fdcan("can0", h723.FDCAN1)
        {
            Tx = h723.PB9, Rx = h723.PB8,
            BitRate = CanBitRate.Classic(500_000),
            StdFilters = 1, ExtFilters = 0, SwRxRingFrames = 64
        },
        new Fdcan("can1", h723.FDCAN2)
        {
            Tx = h723.PB13, Rx = h723.PB12,
            BitRate = CanBitRate.Classic(500_000),
            StdFilters = 3, ExtFilters = 0, SwRxRingFrames = 64
        }
    ]);
    var oddProf = HardwareProfile.From(oddBoard);
    oddProf.Validate();
}

Console.WriteLine("CanFamilyChecks passed.");

static H723ClockPlan CreateH723FdcanClockPlan() => new()
{
    HseCrystalHz = 8_000_000,
    Pll1Source = Pll1ClockSource.HseCrystal,
    Pll1M = 4, Pll1N = 275, Pll1P = 1,
    Pll2M = 4, Pll2N = 200, Pll2Q = 5, // 400 MHz / 5 = 80 MHz FDCAN kernel
    FdcanSource = FdcanClockSource.Pll2Q,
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

sealed class CustomCanBoard(H723ClockPlan clock, IReadOnlyList<IDeviceNode> devices) : BoardDefinition
{
    public override string Name => "can-test-board";
    public override IChip Chip => STM32H723ZGT6.Chip;
    public override IClockPlan Clock => clock;
    public override IEnumerable<IDeviceNode> Devices => devices;
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 32 * 1024) };
}

sealed class ReservedCanMainBoard : BoardDefinition
{
    internal static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    internal static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        Pll2M = 4, Pll2N = 200, Pll2Q = 5,
        FdcanSource = FdcanClockSource.Pll2Q,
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
        AlsoSupport =
        [
            Fdcan.Support()
        ],
        OptionalAliases =
        [
            ("can0", CanFamily.Ref),
            ("can1", CanFamily.Ref)
        ]
    };
}

sealed class DerivedReservedCanBoard : DerivedBoard<ReservedCanMainBoard>
{
    public override string Name => "can-derived-reserved";
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var h7 = ReservedCanMainBoard.H723;
            return
            [
                Base.Device("uart0"),
                new Fdcan("can0", h7.FDCAN1)
                {
                    Tx = h7.PB9, Rx = h7.PB8,
                    BitRate = CanBitRate.FdBrs(500_000, dataBps: 5_000_000),
                    SwRxRingFrames = 64
                },
                new Fdcan("can1", h7.FDCAN2)
                {
                    Tx = h7.PB13, Rx = h7.PB12,
                    BitRate = CanBitRate.FdBrs(500_000, dataBps: 5_000_000),
                    SwRxRingFrames = 64
                }
            ];
        }
    }

    public override Aliases Aliases =>
    [
        Alias.Bind("debug", "uart0"),
        Alias.Bind("can0", "can0"),
        Alias.Bind("can1", "can1")
    ];
}

sealed class ReservedCanNoClockMainBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan NoCanClk = new()
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };

    public override string Name => "can-reserved-noclk";
    public override IChip Chip => H723;
    public override IClockPlan Clock => NoCanClk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Uart("uart0", H723.USART1) { Tx = H723.PA9, Rx = H723.PA10 }
    ];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 32 * 1024),
        AlsoSupport = [Fdcan.Support()]
    };
}
