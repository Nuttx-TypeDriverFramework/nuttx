#:property PublishAot=false
#:project ../Config/CSConfig.Config.csproj
#:project ../Hardware/CSConfig.Hardware.csproj
#:project ../Hosting/CSConfig.Hosting.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:project ../../../../modules/ST/soc/stm32/h7/host/Stm32H7Host.csproj
using System.Reflection;
using System.Text.Json;
using CSConfig.Hardware;
using CSConfig.Hosting;
using CSConfig.NuttX;
using CSConfig.NuttX.Families;
using ST.STM32.STM32H7;
using ST.STM32.STM32H7.Host;
using ST.STM32.STM32H7.STM32H723;
using ST.STM32.STM32H7.STM32H743;

string nuttxRoot = args.Length > 0
    ? Path.GetFullPath(args[0])
    : Path.GetFullPath(Path.Combine(Directory.GetCurrentDirectory(), "nuttx"));
string repoRoot = Path.GetFullPath(Path.Combine(nuttxRoot, ".."));
var h743 = STM32H743XIH6.Chip;
var h723 = STM32H723ZGT6.Chip;

// 0. Vendor & sub-series orthogonality + DSL v3 contracts
{
    string stQspiHost = File.ReadAllText(Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "host", "QspiFlash.cs"));
    Check(!stQspiHost.Contains("W25Q", StringComparison.OrdinalIgnoreCase) &&
          !stQspiHost.Contains("Winbond", StringComparison.OrdinalIgnoreCase) &&
          !stQspiHost.Contains("0x00EF4019", StringComparison.OrdinalIgnoreCase),
        "QspiFlash.cs must be vendor-neutral and contain no Winbond/W25Q/JEDEC references.");

    string w25Host = File.ReadAllText(Path.Combine(repoRoot, "modules", "Winbond", "devices", "w25qxx", "host", "W25qxx.cs"));
    Check(!w25Host.Contains("ST.", StringComparison.Ordinal) &&
          !w25Host.Contains("stm32", StringComparison.OrdinalIgnoreCase) &&
          !w25Host.Contains("HAL_", StringComparison.OrdinalIgnoreCase),
        "W25qxx.cs must contain zero ST/stm32/HAL references.");

    Check(w25Host.Contains("public static QuadNorSpec W25Q256JV", StringComparison.Ordinal) &&
          w25Host.Contains("ExpectedJedecId: 0x00EF4019u", StringComparison.Ordinal) &&
          w25Host.Contains("TotalBytes: 32u * 1024u * 1024u", StringComparison.Ordinal) &&
          w25Host.Contains("QuadReadCmd: 0x6C", StringComparison.Ordinal) &&
          w25Host.Contains("QuadProgCmd: 0x34", StringComparison.Ordinal) &&
          w25Host.Contains("SectorEraseCmd: 0x21", StringComparison.Ordinal) &&
          w25Host.Contains("BlockEraseCmd: 0xDC", StringComparison.Ordinal) &&
          w25Host.Contains("MaxHz: 104_000_000u", StringComparison.Ordinal),
        "W25qxx.cs must define chip-independent QuadNorSpec W25Q256JV (32 MiB, 0x00EF4019, 104 MHz).");

    // DSL v3 T2: GetHashCode() must be overridden on QspiFlash
    var getHash = typeof(QspiFlash).GetMethod(nameof(object.GetHashCode), BindingFlags.Public | BindingFlags.Instance | BindingFlags.DeclaredOnly);
    Check(getHash is not null, "QspiFlash must override GetHashCode() per DSL v3 T2.");

    // Emitter v3: ConfigSchema must have zero fake peripheral CIdents
    var schema = (CStruct)QspiFlash.DriverRef.ConfigSchema!;
    foreach (string fieldName in new[] { "reg_base", "xip_base", "flash_mode", "mpu_region", "irqn" })
    {
        var field = schema.Fields.Single(f => f.Name == fieldName);
        Check(field.Value is CInt && field.Value is not CIdent,
            $"QspiFlash ConfigSchema field '{fieldName}' must use CInt (no fake peripheral CIdent).");
    }

    // Sub-series isolation: H743 has QUADSPI; H723 does not
    Check(h743.LineProfile.HasQuadspi, "H743 LineProfile.HasQuadspi must be true.");
    Check(!h723.LineProfile.HasQuadspi, "H723 LineProfile.HasQuadspi must be false.");

    bool h723QspiThrew = false;
    try
    {
        _ = h723.QUADSPI;
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal))
    {
        h723QspiThrew = true;
    }
    Check(h723QspiThrew, "Accessing H723.QUADSPI must throw InvalidDataException with OSCFG_TOPOLOGY.");

    // H723 Firmware.AlsoSupport = [QspiFlash.Support()] must fail OSCFG_TOPOLOGY
    ExpectError("H723-AlsoSupport-QspiFlash", new H723AlsoSupportQspiBoard(), "OSCFG_TOPOLOGY");
}

// 1. Positive: H743 Core Board V1.1 10-pin Dual-Flash 64 MB (2 x W25Q256JV) + DTB & typed_firmware.c
{
    // Verify exact H743 QUADSPI pin AF table entries
    Check(h743.PG6.AlternateFunction("QUADSPI_BK1_NCS") == 10u, "PG6 QUADSPI_BK1_NCS AF must be 10.");
    Check(h743.PF10.AlternateFunction("QUADSPI_CLK") == 9u, "PF10 QUADSPI_CLK AF must be 9.");
    Check(h743.PF8.AlternateFunction("QUADSPI_BK1_IO0") == 10u, "PF8 QUADSPI_BK1_IO0 AF must be 10.");
    Check(h743.PF9.AlternateFunction("QUADSPI_BK1_IO1") == 10u, "PF9 QUADSPI_BK1_IO1 AF must be 10.");
    Check(h743.PF7.AlternateFunction("QUADSPI_BK1_IO2") == 9u, "PF7 QUADSPI_BK1_IO2 AF must be 9.");
    Check(h743.PF6.AlternateFunction("QUADSPI_BK1_IO3") == 9u, "PF6 QUADSPI_BK1_IO3 AF must be 9.");
    Check(h743.PH2.AlternateFunction("QUADSPI_BK2_IO0") == 9u, "PH2 QUADSPI_BK2_IO0 AF must be 9.");
    Check(h743.PH3.AlternateFunction("QUADSPI_BK2_IO1") == 9u, "PH3 QUADSPI_BK2_IO1 AF must be 9.");
    Check(h743.PG9.AlternateFunction("QUADSPI_BK2_IO2") == 9u, "PG9 QUADSPI_BK2_IO2 AF must be 9.");
    Check(h743.PG14.AlternateFunction("QUADSPI_BK2_IO3") == 9u, "PG14 QUADSPI_BK2_IO3 AF must be 9.");
    Check(h743.PC11.AlternateFunction("QUADSPI_BK2_NCS") == 9u, "PC11 QUADSPI_BK2_NCS AF must be 9.");

    var board = new H743DualQspiMainBoard();
    var derived = new DerivedH743NoQspiBoard();
    var profile = HardwareProfile.From(board, derivedBoards: [(derived, "derived_no_qspi.cs")], mainSourceFile: "board.cs");
    profile.Validate();

    var qspi0 = profile.MainPlatform.Devices.OfType<QspiFlash>().Single();
    Check(qspi0.IsDualFlash && qspi0.FlashMode == QspiFlashMode.DualFlash, "qspi0 must be DualFlash.");
    Check(qspi0.EffectiveTotalBytes == 64u * 1024u * 1024u, $"Expected 64 MiB, got {qspi0.EffectiveTotalBytes}.");
    Check(qspi0.EffectiveEraseSize == 8192u, $"Expected 8192 B erase, got {qspi0.EffectiveEraseSize}.");
    Check(qspi0.EffectiveBlockEraseSize == 131072u, $"Expected 131072 B block erase, got {qspi0.EffectiveBlockEraseSize}.");
    Check(qspi0.EffectivePageSize == 512u, $"Expected 512 B page, got {qspi0.EffectivePageSize}.");
    Check(qspi0.EffectiveClockDivider == 2u, $"Expected divider 2, got {qspi0.EffectiveClockDivider}.");
    Check(qspi0.ActualClockHz == 100_000_000u, $"Expected 100 MHz, got {qspi0.ActualClockHz}.");
    Check(qspi0.EffectiveCsHighTimeCycles == 6, $"Expected CSHT 6 cycles at 100 MHz, got {qspi0.EffectiveCsHighTimeCycles}.");
    Check(qspi0.EffectiveFsizeReg == 26, $"Expected FSIZE 26 for 64 MiB (ES0392), got {qspi0.EffectiveFsizeReg}.");
    Check(qspi0.EffectiveAddressSizeBits == 32, $"Expected 32-bit addressing, got {qspi0.EffectiveAddressSizeBits}.");

    // Automatic IMemoryWindowContributor check
    var qspiWin = profile.MainPlatform.MemoryWindows.Single(w => w.Name == "QUADSPI");
    ulong expectedMasters =
        (1UL << (int)PartSelection.MdmaMasterId) |
        (1UL << (int)PartSelection.Dma2dMasterId) |
        (1UL << (int)PartSelection.LtdcMasterId);
    Check(qspiWin.CpuBase == 0x90000000UL &&
          qspiWin.DmaBase == 0x90000000UL &&
          qspiWin.Size == 64UL * 1024UL * 1024UL &&
          qspiWin.MasterMask == expectedMasters &&
          qspiWin.Access == MemoryAccess.ReadExecute &&
          qspiWin.CachePolicy == CachePolicy.WriteThrough &&
          qspiWin.CacheLineBytes == 32u,
        "qspi0 must contribute QUADSPI 0x90000000 64 MiB Mdma|Dma2d|Ltdc ReadExecute WT 32B window.");

    var derivedBoard = profile.DerivedBoards.Single();
    Check(!derivedBoard.Platform.MemoryWindows.Any(w => w.Name == "QUADSPI"),
        "Derived board without qspi0 must NOT include QUADSPI memory window.");

    var temp = Directory.CreateTempSubdirectory("csconfig-qspi-h743-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string genDir = Path.Combine(temp.FullName, "generated", "typed");
        byte[] mainDtb = File.ReadAllBytes(Path.Combine(genDir, "board.dtb"));
        byte[] derivedDtb = File.ReadAllBytes(Path.Combine(genDir, "derived-h743-no-qspi.dtb"));
        string fwC = File.ReadAllText(Path.Combine(genDir, "typed_firmware.c"));

        using var mainDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(mainDtb));
        using var derivedDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(derivedDtb));

        string mainFp = mainDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        string derivedFp = derivedDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        Check(mainFp == derivedFp, "Main and derived H743 DTBs must share exact firmware-fingerprint (I39).");

        var qspiNode = mainDoc.RootElement.GetProperty("root").GetProperty("nodes")
            .GetProperty("devices").GetProperty("nodes").GetProperty("qspi0");
        var qspiProps = qspiNode.GetProperty("properties");
        var qspiHw = qspiNode.GetProperty("nodes").GetProperty("hw-config").GetProperty("properties");
        var qspiRes = qspiNode.GetProperty("nodes").GetProperty("resources").GetProperty("nodes");

        Check(qspiProps.GetProperty("compatible").GetProperty("value").GetString() == "st,stm32h7-qspi-flash" &&
              qspiProps.GetProperty("family").GetProperty("value").GetString() == "mtd" &&
              qspiProps.GetProperty("init-level").GetProperty("value").GetUInt32() == (uint)InitLevel.Bus,
            "qspi0 must be st,stm32h7-qspi-flash / mtd / InitLevel.Bus.");

        Check(qspiHw.GetProperty("reg_base").GetProperty("value").GetUInt64() == 0x52005000UL &&
              qspiHw.GetProperty("xip_base").GetProperty("value").GetUInt64() == 0x90000000UL &&
              qspiHw.GetProperty("total_bytes").GetProperty("value").GetUInt32() == 64u * 1024u * 1024u &&
              qspiHw.GetProperty("erase_size").GetProperty("value").GetUInt32() == 8192u &&
              qspiHw.GetProperty("block_erase_size").GetProperty("value").GetUInt32() == 131072u &&
              qspiHw.GetProperty("page_size").GetProperty("value").GetUInt32() == 512u &&
              qspiHw.GetProperty("expected_jedec_id").GetProperty("value").GetUInt32() == 0x00EF4019u &&
              qspiHw.GetProperty("clock_divider").GetProperty("value").GetUInt32() == 2u &&
              qspiHw.GetProperty("flash_mode").GetProperty("value").GetUInt32() == (uint)QspiFlashMode.DualFlash &&
              qspiHw.GetProperty("mpu_region").GetProperty("value").GetUInt32() == 12u &&
              qspiHw.GetProperty("fsize_reg").GetProperty("value").GetUInt32() == 26u &&
              qspiHw.GetProperty("cs_high_time_cycles").GetProperty("value").GetUInt32() == 6u &&
              qspiHw.GetProperty("address_size_bits").GetProperty("value").GetUInt32() == 32u &&
              qspiHw.GetProperty("quad_read_cmd").GetProperty("value").GetUInt32() == 0x6Cu &&
              qspiHw.GetProperty("quad_read_dummy").GetProperty("value").GetUInt32() == 8u &&
              qspiHw.GetProperty("quad_prog_cmd").GetProperty("value").GetUInt32() == 0x34u &&
              qspiHw.GetProperty("sector_erase_cmd").GetProperty("value").GetUInt32() == 0x21u &&
              qspiHw.GetProperty("block_erase_cmd").GetProperty("value").GetUInt32() == 0xDCu &&
              qspiHw.GetProperty("transport_mode").GetProperty("value").GetUInt32() == (uint)TransportMode.Irq &&
              qspiHw.GetProperty("irqn").GetProperty("value").GetInt32() == 92 &&
              qspiHw.GetProperty("sample_shift_half").GetProperty("value").GetUInt32() == 1u &&
              qspiHw.GetProperty("allow_xip_execute").GetProperty("value").GetUInt32() == 1u &&
              qspiHw.GetProperty("volatile_qe_write").GetProperty("value").GetUInt32() == 1u,
            "qspi0 Dual-Flash hw-config mismatch.");

        // 3 resources: QUADSPI RCC, 10-pin GPIO, QUADSPI_IRQn (92)
        Check(qspiRes.EnumerateObject().Count() == 3,
            "qspi0 IRQ mode must emit 3 resources (QUADSPI RCC + 10-pin GPIO + IRQ92).");

        Check(fwC.Contains("static stm32h7_qspi_flash_priv_storage g_os_drv_priv_stm32h7_qspi_flash_driver[1u];", StringComparison.Ordinal) &&
              fwC.Contains("&stm32h7_qspi_flash_driver", StringComparison.Ordinal) &&
              fwC.Contains(".ospi_source = STM32H7_OSPI_CLK_PLL2R", StringComparison.Ordinal) &&
              fwC.Contains("QSPI_R_BASE", StringComparison.Ordinal) &&
              fwC.Contains("QSPI_BASE", StringComparison.Ordinal) &&
              fwC.Contains("QUADSPI_IRQn", StringComparison.Ordinal) &&
              fwC.Contains("MPU_REGION_NUMBER12", StringComparison.Ordinal) &&
              fwC.Contains("LL_AHB3_GRP1_PERIPH_QSPI", StringComparison.Ordinal) &&
              fwC.Contains("RCC_PERIPHCLK_QSPI", StringComparison.Ordinal) &&
              fwC.Contains("STM32H7_QSPI_MODE_DUAL_FLASH", StringComparison.Ordinal),
            "typed_firmware.c must emit stm32h7_qspi_flash_driver, QSPI clock config, priv pool [1u], and HAL/LL assertions.");
    }
    finally
    {
        if (temp.Exists) temp.Delete(recursive: true);
    }
}

// 2. Positive: Single-Bank Bank1 (Poll) & Bank2 (AllowXipExecute=false) & 3-Byte Dual-Flash (2 x 16 MiB = 32 MiB)
{
    var clk = MakeH743ClockPlan(QspiClockSource.Pll2R);

    // 2a. Single-Bank Bank1, Poll mode
    var bank1Board = new H743QspiTestBoard(clk, () =>
    [
        new QspiFlash("qspi0", h743.QUADSPI)
        {
            Ncs = h743.PG6, Clk = h743.PF10,
            Wiring = QspiFlashWiring.Bank1([h743.PF8, h743.PF9, h743.PF7, h743.PF6]),
            Profile = QspiFixtures.TestNor32Mb,
            Transfer = Io.Poll
        },
        MakeConsoleUart(h743)
    ]);
    var b1Profile = HardwareProfile.From(bank1Board, mainSourceFile: "bank1.cs");
    b1Profile.Validate();
    var b1Node = b1Profile.MainPlatform.Devices.OfType<QspiFlash>().Single();
    Check(!b1Node.IsDualFlash && b1Node.FlashMode == QspiFlashMode.Bank1, "Bank1 mode expected.");
    Check(b1Node.EffectiveTotalBytes == 32u * 1024u * 1024u &&
          b1Node.EffectiveEraseSize == 4096u &&
          b1Node.EffectiveBlockEraseSize == 65536u &&
          b1Node.EffectivePageSize == 256u &&
          b1Node.EffectiveFsizeReg == 25,
        "Single-Bank Bank1 geometry must not double (32 MiB / 4 KB / 64 KB / 256 B / FSIZE=25).");
    Check(b1Node.Resources.Count() == 2, "Poll mode Bank1 must emit 2 resources (RCC + 6-pin GPIO, no IRQ).");

    // 2b. Single-Bank Bank2 (QUADSPI_BK2_NCS = PC11), AllowXipExecute=false -> MemoryAccess.Read
    var bank2Board = new H743QspiTestBoard(clk, () =>
    [
        new QspiFlash("qspi0", h743.QUADSPI)
        {
            Ncs = h743.PC11, Clk = h743.PF10,
            Wiring = QspiFlashWiring.Bank2([h743.PH2, h743.PH3, h743.PG9, h743.PG14]),
            Profile = QspiFixtures.TestNor32Mb,
            AllowXipExecute = false
        },
        MakeConsoleUart(h743)
    ]);
    var b2Profile = HardwareProfile.From(bank2Board, mainSourceFile: "bank2.cs");
    b2Profile.Validate();
    var b2Node = b2Profile.MainPlatform.Devices.OfType<QspiFlash>().Single();
    Check(b2Node.FlashMode == QspiFlashMode.Bank2 && b2Node.EffectiveFsizeReg == 25, "Bank2 mode & FSIZE=25 expected.");
    var b2Win = b2Profile.MainPlatform.MemoryWindows.Single(w => w.Name == "QUADSPI");
    Check(b2Win.Access == MemoryAccess.Read && b2Win.Size == 32UL * 1024UL * 1024UL,
        "Bank2 AllowXipExecute=false must yield MemoryAccess.Read and 32 MiB window.");

    // 2c. 3-Byte Dual-Flash (2 x 16 MiB = 32 MiB) with 0xEB (1-4-4) & 0x6B (1-1-4): per-chip <= 16 MiB must pass!
    var dual3BBoard = new H743QspiTestBoard(clk, () =>
    [
        new QspiFlash("qspi0", h743.QUADSPI)
        {
            Ncs = h743.PG6, Clk = h743.PF10,
            Wiring = QspiFlashWiring.DualFlash(
                bank1: [h743.PF8, h743.PF9, h743.PF7, h743.PF6],
                bank2: [h743.PH2, h743.PH3, h743.PG9, h743.PG14]),
            Profile = QspiFixtures.TestNor16Mb3Byte144
        },
        MakeConsoleUart(h743)
    ]);
    var d3Profile = HardwareProfile.From(dual3BBoard, mainSourceFile: "dual3b.cs");
    d3Profile.Validate();
    var d3Node = d3Profile.MainPlatform.Devices.OfType<QspiFlash>().Single();
    Check(d3Node.EffectiveTotalBytes == 32u * 1024u * 1024u &&
          d3Node.EffectiveAddressSizeBits == 24 &&
          d3Node.EffectiveFsizeReg == 25,
        "3-Byte Dual-Flash 2x16 MiB must pass with 32 MiB logical capacity, 24-bit addressing, FSIZE=25.");

    // 2d. H743 Firmware.AlsoSupport = [QspiFlash.Support()] must pass
    var alsoBoard = new H743AlsoSupportQspiBoard();
    var alsoProfile = HardwareProfile.From(alsoBoard, mainSourceFile: "h743_also.cs");
    alsoProfile.Validate();
}

// 3. Negative matrix: Pins, null guards, geometry/capacity/ES0392 limits, opcodes, clocks, NVIC priority
{
    var clk = MakeH743ClockPlan(QspiClockSource.Pll2R); // 200 MHz

    // 3a. Wrong pin AF (PA0 does not support QUADSPI_CLK)
    ExpectError("Pin-WrongAF", new H743QspiTestBoard(clk, () =>
    [
        new QspiFlash("qspi0", h743.QUADSPI)
        {
            Ncs = h743.PG6, Clk = h743.PA0,
            Wiring = QspiFlashWiring.Bank1([h743.PF8, h743.PF9, h743.PF7, h743.PF6]),
            Profile = QspiFixtures.TestNor32Mb
        },
        MakeConsoleUart(h743)
    ]), "OSCFG_PIN_CONFLICT");

    // 3b. Duplicate GPIO line inside QspiFlash
    ExpectError("Pin-Duplicate", new H743QspiTestBoard(clk, () =>
    [
        new QspiFlash("qspi0", h743.QUADSPI)
        {
            Ncs = h743.PG6, Clk = h743.PF10,
            Wiring = QspiFlashWiring.Bank1([h743.PF8, h743.PF8, h743.PF7, h743.PF6]),
            Profile = QspiFixtures.TestNor32Mb
        },
        MakeConsoleUart(h743)
    ]), "OSCFG_PIN_CONFLICT");

    // 3c. Cross-device GPIO collision
    ExpectError("Pin-CrossDeviceCollision", new H743QspiTestBoard(clk, () =>
    [
        MakeDualFlashNode(h743),
        new Gpio("clash", h743.PH2.ActiveHigh(), GpioMode.Output()),
        MakeConsoleUart(h743)
    ]), "OSCFG_PIN_CONFLICT");

    // 3d. Null Wiring & wrong pin count (must report structured diagnostic, never NRE)
    ExpectError("Null-Wiring", new H743QspiTestBoard(clk, () =>
    [
        new QspiFlash("qspi0", h743.QUADSPI)
        {
            Ncs = h743.PG6, Clk = h743.PF10,
            Wiring = null!,
            Profile = QspiFixtures.TestNor32Mb
        },
        MakeConsoleUart(h743)
    ]), "OSCFG_CONFIG_MISSING");

    ExpectError("Short-PinList", new H743QspiTestBoard(clk, () =>
    [
        new QspiFlash("qspi0", h743.QUADSPI)
        {
            Ncs = h743.PG6, Clk = h743.PF10,
            Wiring = QspiFlashWiring.Bank1([h743.PF8, h743.PF9, h743.PF7]),
            Profile = QspiFixtures.TestNor32Mb
        },
        MakeConsoleUart(h743)
    ]), "OSCFG_PIN_CONFLICT");

    // 3e. ES0392 128 MiB ceiling: Dual-Flash 2 x 128 MiB = 256 MiB must be rejected!
    ExpectError("Capacity-Dual256MiB-ES0392", new H743QspiTestBoard(clk, () =>
    [
        new QspiFlash("qspi0", h743.QUADSPI)
        {
            Ncs = h743.PG6, Clk = h743.PF10,
            Wiring = QspiFlashWiring.DualFlash(
                bank1: [h743.PF8, h743.PF9, h743.PF7, h743.PF6],
                bank2: [h743.PH2, h743.PH3, h743.PG9, h743.PG14]),
            Profile = QspiFixtures.TestNor128Mb
        },
        MakeConsoleUart(h743)
    ]), "OSCFG_VALUE_RANGE");

    // 3f. Dual-Flash effective page > 512 B (2 x 512 B = 1024 B)
    ExpectError("Page-Dual1024B", new H743QspiTestBoard(clk, () =>
    [
        new QspiFlash("qspi0", h743.QUADSPI)
        {
            Ncs = h743.PG6, Clk = h743.PF10,
            Wiring = QspiFlashWiring.DualFlash(
                bank1: [h743.PF8, h743.PF9, h743.PF7, h743.PF6],
                bank2: [h743.PH2, h743.PH3, h743.PG9, h743.PG14]),
            Profile = QspiFixtures.TestNor32MbPage512
        },
        MakeConsoleUart(h743)
    ]), "OSCFG_VALUE_RANGE");

    // 3g. 3-Byte opcode with per-chip > 16 MiB (32 MiB die)
    ExpectError("Opcode-3ByteOn32MiB", new H743QspiTestBoard(clk, () =>
    [
        new QspiFlash("qspi0", h743.QUADSPI)
        {
            Ncs = h743.PG6, Clk = h743.PF10,
            Wiring = QspiFlashWiring.Bank1([h743.PF8, h743.PF9, h743.PF7, h743.PF6]),
            Profile = QspiFixtures.TestNor32MbBad3Byte
        },
        MakeConsoleUart(h743)
    ]), "OSCFG_VALUE_RANGE");

    // 3h. 0xEC / 0xEB with QuadReadDummy < 2
    ExpectError("Opcode-144-DummyTooSmall", new H743QspiTestBoard(clk, () =>
    [
        new QspiFlash("qspi0", h743.QUADSPI)
        {
            Ncs = h743.PG6, Clk = h743.PF10,
            Wiring = QspiFlashWiring.Bank1([h743.PF8, h743.PF9, h743.PF7, h743.PF6]),
            Profile = QspiFixtures.TestNor32MbBadDummy1
        },
        MakeConsoleUart(h743)
    ]), "OSCFG_VALUE_RANGE");

    // 3i. BlockEraseSize != 0 && BlockEraseCmd == 0
    ExpectError("BlockEraseCmd-Zero", new H743QspiTestBoard(clk, () =>
    [
        new QspiFlash("qspi0", h743.QUADSPI)
        {
            Ncs = h743.PG6, Clk = h743.PF10,
            Wiring = QspiFlashWiring.Bank1([h743.PF8, h743.PF9, h743.PF7, h743.PF6]),
            Profile = QspiFixtures.TestNor32MbMissingBlockCmd
        },
        MakeConsoleUart(h743)
    ]), "OSCFG_VALUE_RANGE");

    // 3j. Requested MaxHz exceeds profile 104 MHz ceiling
    ExpectError("Clock-ExceedsProfile104MHz", new H743QspiTestBoard(clk, () =>
    [
        new QspiFlash("qspi0", h743.QUADSPI)
        {
            Ncs = h743.PG6, Clk = h743.PF10,
            Wiring = QspiFlashWiring.Bank1([h743.PF8, h743.PF9, h743.PF7, h743.PF6]),
            Profile = QspiFixtures.TestNor32Mb,
            MaxHz = 120_000_000u
        },
        MakeConsoleUart(h743)
    ]), "OSCFG_CLOCK_CONFLICT");

    // 3k. Actual clock exceeds STM32H743 DS12110 133 MHz SDR ceiling
    ExpectError("Clock-ExceedsH743Sdr133MHz", new H743QspiTestBoard(clk, () =>
    [
        new QspiFlash("qspi0", h743.QUADSPI)
        {
            Ncs = h743.PG6, Clk = h743.PF10,
            Wiring = QspiFlashWiring.Bank1([h743.PF8, h743.PF9, h743.PF7, h743.PF6]),
            Profile = QspiFixtures.TestNorFast160Mhz,
            MaxHz = 160_000_000u,
            ClockDivider = 1 // 200 MHz > 133 MHz DS12110 ceiling (and > 160 MHz)
        },
        MakeConsoleUart(h743)
    ]), "OSCFG_CLOCK_CONFLICT");

    // 3l. Actual clock 140 MHz (between 133 MHz H743 limit and 160 MHz profile) must still be rejected!
    var clk140 = new H743ClockPlan
    {
        HseCrystalHz = 25_000_000,
        SupplyMode = H743SupplyMode.LdoOnly,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 5, Pll1N = 192, Pll1P = 2, Pll1Q = 4,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2,
        Pll2M = 5, Pll2N = 56, Pll2R = 2, // 5 MHz * 56 = 280 MHz / 2 = 140 MHz
        QspiSource = QspiClockSource.Pll2R
    };
    ExpectError("Clock-140MHzExceeds133MHz", new H743QspiTestBoard(clk140, () =>
    [
        new QspiFlash("qspi0", h743.QUADSPI)
        {
            Ncs = h743.PG6, Clk = h743.PF10,
            Wiring = QspiFlashWiring.Bank1([h743.PF8, h743.PF9, h743.PF7, h743.PF6]),
            Profile = QspiFixtures.TestNorFast160Mhz,
            MaxHz = 150_000_000u,
            ClockDivider = 1 // 140 MHz <= 150 MHz target, but > 133 MHz H743 SDR limit!
        },
        MakeConsoleUart(h743)
    ]), "OSCFG_CLOCK_CONFLICT");

    // 3m. Illegal NVIC priority (< 8 or > 15)
    ExpectError("IrqPriority-TooLow", new H743QspiTestBoard(clk, () =>
    [
        new QspiFlash("qspi0", h743.QUADSPI)
        {
            Ncs = h743.PG6, Clk = h743.PF10,
            Wiring = QspiFlashWiring.Bank1([h743.PF8, h743.PF9, h743.PF7, h743.PF6]),
            Profile = QspiFixtures.TestNor32Mb,
            NvicPriority = 7
        },
        MakeConsoleUart(h743)
    ]), "OSCFG_IRQ_CONFLICT");

    ExpectError("IrqPriority-TooHigh", new H743QspiTestBoard(clk, () =>
    [
        new QspiFlash("qspi0", h743.QUADSPI)
        {
            Ncs = h743.PG6, Clk = h743.PF10,
            Wiring = QspiFlashWiring.Bank1([h743.PF8, h743.PF9, h743.PF7, h743.PF6]),
            Profile = QspiFixtures.TestNor32Mb,
            NvicPriority = 16
        },
        MakeConsoleUart(h743)
    ]), "OSCFG_IRQ_CONFLICT");
}

// 4. Optional live real-board check once Wave 2 wires qspi0 into ics-stm32h743xi/devicetree/board.cs
{
    string h743Manifest = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h743xi", "module.json");
    string socManifest = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "module.json");
    string h743Baseline = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h743xi", "configs", "nsh.csconfig");
    var realProfile = BoardTreeLoader.Load(h743Manifest, socManifest);
    realProfile.Validate();

    var maybeQspi0 = realProfile.MainPlatform.Devices.FirstOrDefault(d => d.Name == "qspi0");
    if (maybeQspi0 is not null)
    {
        dynamic qspiNode = maybeQspi0;
        Check((uint)qspiNode.EffectiveTotalBytes == 64u * 1024u * 1024u &&
              (uint)qspiNode.EffectiveEraseSize == 8192u &&
              (uint)qspiNode.EffectivePageSize == 512u &&
              (uint)qspiNode.EffectiveClockDivider == 2u &&
              (byte)qspiNode.EffectiveCsHighTimeCycles == 6 &&
              (byte)qspiNode.EffectiveFsizeReg == 26,
            "Real ics-stm32h743xi qspi0 derived geometry/timing mismatch.");

        var cfg = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h743xi:nsh", realProfile, baseline: h743Baseline);
        Check(cfg.Find("OS_MTD").Value == "y" && !cfg.Find("OS_MTD").Editable,
            "Real ics-stm32h743xi must derive OS_MTD='y' (read-only).");
        Check(cfg.Find("STM32H7_QSPI_FLASH").Value == "y" && !cfg.Find("STM32H7_QSPI_FLASH").Editable,
            "Real ics-stm32h743xi must derive STM32H7_QSPI_FLASH='y' (read-only).");
    }
}

Console.WriteLine("QspiFlashChecks passed.");
return 0;

static void Check(bool condition, string message)
{
    if (!condition)
        throw new InvalidOperationException("QspiFlashChecks FAILED: " + message);
}

static void ExpectError(string label, BoardDefinition board, string expectedTag)
{
    try
    {
        var profile = HardwareProfile.From(board, mainSourceFile: "board.cs");
        profile.Validate();
    }
    catch (InvalidDataException ex) when (ex.Message.Contains(expectedTag, StringComparison.Ordinal))
    {
        return;
    }
    catch (InvalidDataException ex)
    {
        throw new InvalidOperationException(
            $"[{label}] expected error containing '{expectedTag}', got: {ex.Message}");
    }

    throw new InvalidOperationException($"[{label}] expected validation error '{expectedTag}', but succeeded.");
}

static H743ClockPlan MakeH743ClockPlan(QspiClockSource qspiSrc) => new()
{
    HseCrystalHz = 25_000_000,
    SupplyMode = H743SupplyMode.LdoOnly,
    Pll1Source = Pll1ClockSource.HseCrystal,
    Pll1M = 5, Pll1N = 192, Pll1P = 2, Pll1Q = 4,
    Pll2M = qspiSrc == QspiClockSource.Pll2R ? 5u : 0u,
    Pll2N = qspiSrc == QspiClockSource.Pll2R ? 80u : 0u,
    Pll2R = qspiSrc == QspiClockSource.Pll2R ? 2u : 0u,
    QspiSource = qspiSrc,
    SystemSource = SystemClockSource.Pll1P,
    CpuDivider = 1, AhbDivider = 2,
    Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
};

static Uart MakeConsoleUart(PartSelection chip) =>
    new("uart0", chip.USART1) { Tx = chip.PA9, Rx = chip.PA10 };

static QspiFlash MakeDualFlashNode(PartSelection chip) =>
    new("qspi0", chip.QUADSPI)
    {
        Ncs = chip.PG6,
        Clk = chip.PF10,
        Wiring = QspiFlashWiring.DualFlash(
            bank1: [chip.PF8, chip.PF9, chip.PF7, chip.PF6],
            bank2: [chip.PH2, chip.PH3, chip.PG9, chip.PG14]),
        Profile = QspiFixtures.TestNor32Mb
    };

static class QspiFixtures
{
    public static QuadNorSpec TestNor32Mb { get; } = new(
        Name: "TestNor32Mb",
        ExpectedJedecId: 0x00EF4019u,
        TotalBytes: 32u * 1024u * 1024u,
        EraseSize: 4096u,
        BlockEraseSize: 65536u,
        PageSize: 256u,
        QuadReadCmd: 0x6C,
        QuadReadDummy: 8,
        QuadProgCmd: 0x34,
        SectorEraseCmd: 0x21,
        BlockEraseCmd: 0xDC,
        VolatileQeWrite: true,
        MaxHz: 104_000_000u);
    public static QuadNorSpec TestNor16Mb3Byte144 { get; } = new(
        Name: "TestNor16Mb3B",
        ExpectedJedecId: 0x00EF4018u,
        TotalBytes: 16u * 1024u * 1024u,
        EraseSize: 4096u,
        BlockEraseSize: 65536u,
        PageSize: 256u,
        QuadReadCmd: 0xEB,
        QuadReadDummy: 6,
        QuadProgCmd: 0x32,
        SectorEraseCmd: 0x20,
        BlockEraseCmd: 0xD8,
        VolatileQeWrite: true,
        MaxHz: 104_000_000u);

    public static QuadNorSpec TestNor128Mb { get; } = new(
        Name: "TestNor128Mb",
        ExpectedJedecId: 0x00EF4021u,
        TotalBytes: 128u * 1024u * 1024u,
        EraseSize: 4096u,
        BlockEraseSize: 65536u,
        PageSize: 256u,
        QuadReadCmd: 0x6C,
        QuadReadDummy: 8,
        QuadProgCmd: 0x34,
        SectorEraseCmd: 0x21,
        BlockEraseCmd: 0xDC,
        VolatileQeWrite: true,
        MaxHz: 104_000_000u);

    public static QuadNorSpec TestNor32MbPage512 { get; } = new(
        Name: "TestNor32MbPage512",
        ExpectedJedecId: 0x00EF4019u,
        TotalBytes: 32u * 1024u * 1024u,
        EraseSize: 4096u,
        BlockEraseSize: 65536u,
        PageSize: 512u,
        QuadReadCmd: 0x6C,
        QuadReadDummy: 8,
        QuadProgCmd: 0x34,
        SectorEraseCmd: 0x21,
        BlockEraseCmd: 0xDC,
        VolatileQeWrite: true,
        MaxHz: 104_000_000u);

    public static QuadNorSpec TestNor32MbBad3Byte { get; } = new(
        Name: "TestNor32MbBad3Byte",
        ExpectedJedecId: 0x00EF4019u,
        TotalBytes: 32u * 1024u * 1024u,
        EraseSize: 4096u,
        BlockEraseSize: 65536u,
        PageSize: 256u,
        QuadReadCmd: 0x6B,
        QuadReadDummy: 8,
        QuadProgCmd: 0x32,
        SectorEraseCmd: 0x20,
        BlockEraseCmd: 0xD8,
        VolatileQeWrite: true,
        MaxHz: 104_000_000u);

    public static QuadNorSpec TestNor32MbBadDummy1 { get; } = new(
        Name: "TestNor32MbBadDummy1",
        ExpectedJedecId: 0x00EF4019u,
        TotalBytes: 32u * 1024u * 1024u,
        EraseSize: 4096u,
        BlockEraseSize: 65536u,
        PageSize: 256u,
        QuadReadCmd: 0xEC,
        QuadReadDummy: 1,
        QuadProgCmd: 0x34,
        SectorEraseCmd: 0x21,
        BlockEraseCmd: 0xDC,
        VolatileQeWrite: true,
        MaxHz: 104_000_000u);

    public static QuadNorSpec TestNor32MbMissingBlockCmd { get; } = new(
        Name: "TestNor32MbMissingBlockCmd",
        ExpectedJedecId: 0x00EF4019u,
        TotalBytes: 32u * 1024u * 1024u,
        EraseSize: 4096u,
        BlockEraseSize: 65536u,
        PageSize: 256u,
        QuadReadCmd: 0x6C,
        QuadReadDummy: 8,
        QuadProgCmd: 0x34,
        SectorEraseCmd: 0x21,
        BlockEraseCmd: 0x00,
        VolatileQeWrite: true,
        MaxHz: 104_000_000u);

    public static QuadNorSpec TestNorFast160Mhz { get; } = new(
        Name: "TestNorFast160Mhz",
        ExpectedJedecId: 0x00EF4019u,
        TotalBytes: 32u * 1024u * 1024u,
        EraseSize: 4096u,
        BlockEraseSize: 65536u,
        PageSize: 256u,
        QuadReadCmd: 0x6C,
        QuadReadDummy: 8,
        QuadProgCmd: 0x34,
        SectorEraseCmd: 0x21,
        BlockEraseCmd: 0xDC,
        VolatileQeWrite: true,
        MaxHz: 160_000_000u);
}

sealed class H743QspiTestBoard(H743ClockPlan clk, Func<IEnumerable<IDeviceNode>> devicesFactory) : BoardDefinition
{
    public override string Name => "h743-qspi-test";
    public override IChip Chip => STM32H743XIH6.Chip;
    public override IClockPlan Clock => clk;
    public override IEnumerable<IDeviceNode> Devices => devicesFactory();
    public override Aliases Aliases => [Alias.Required("debug", "uart0"), Alias.Optional("storage", "qspi0")];
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x081E0000, 128 * 1024)
    };
}

sealed class H743DualQspiMainBoard : BoardDefinition
{
    private static readonly PartSelection H743 = STM32H743XIH6.Chip;

    public override string Name => "h743-dual-qspi-main";
    public override IChip Chip => H743;
    public override IClockPlan Clock => new H743ClockPlan
    {
        HseCrystalHz = 25_000_000,
        SupplyMode = H743SupplyMode.LdoOnly,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 5, Pll1N = 192, Pll1P = 2, Pll1Q = 4,
        Pll2M = 5, Pll2N = 80, Pll2R = 2,
        QspiSource = QspiClockSource.Pll2R,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new QspiFlash("qspi0", H743.QUADSPI)
        {
            Ncs = H743.PG6,
            Clk = H743.PF10,
            Wiring = QspiFlashWiring.DualFlash(
                bank1: [H743.PF8, H743.PF9, H743.PF7, H743.PF6],
                bank2: [H743.PH2, H743.PH3, H743.PG9, H743.PG14]),
            Profile = QspiFixtures.TestNor32Mb
        },
        new Uart("uart0", H743.USART1) { Tx = H743.PA9, Rx = H743.PA10 }
    ];
    public override Aliases Aliases => [Alias.Required("debug", "uart0"), Alias.Optional("storage", "qspi0")];
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x081E0000, 128 * 1024)
    };
}

sealed class DerivedH743NoQspiBoard : DerivedBoard<H743DualQspiMainBoard>
{
    public override string Name => "derived-h743-no-qspi";
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Base.Device("uart0")
    ];
    public override Aliases Aliases => [Alias.Bind("debug", "uart0")];
    public override Chosen Chosen => new() { Console = "uart0" };
}

sealed class H743AlsoSupportQspiBoard : BoardDefinition
{
    private static readonly PartSelection H743 = STM32H743XIH6.Chip;

    public override string Name => "h743-also-qspi";
    public override IChip Chip => H743;
    public override IClockPlan Clock => new H743ClockPlan
    {
        HseCrystalHz = 25_000_000,
        SupplyMode = H743SupplyMode.LdoOnly,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 5, Pll1N = 192, Pll1P = 2, Pll1Q = 4,
        Pll2M = 5, Pll2N = 80, Pll2R = 2,
        QspiSource = QspiClockSource.Pll2R,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Uart("uart0", H743.USART1) { Tx = H743.PA9, Rx = H743.PA10 }
    ];
    public override Aliases Aliases => [Alias.Required("debug", "uart0")];
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x081E0000, 128 * 1024),
        AlsoSupport = [QspiFlash.Support()]
    };
}

sealed class H723AlsoSupportQspiBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;

    public override string Name => "h723-also-qspi";
    public override IChip Chip => H723;
    public override IClockPlan Clock => new H723ClockPlan
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        Pll2M = 4, Pll2N = 200, Pll2R = 2,
        OspiSource = OspiClockSource.Pll2R,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Uart("uart0", H723.USART1) { Tx = H723.PA9, Rx = H723.PA10 }
    ];
    public override Aliases Aliases => [Alias.Required("debug", "uart0")];
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 64 * 1024),
        AlsoSupport = [QspiFlash.Support()]
    };
}
