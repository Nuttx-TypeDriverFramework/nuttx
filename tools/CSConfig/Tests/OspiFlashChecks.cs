#:project ../Config/CSConfig.Config.csproj
#:project ../Hardware/CSConfig.Hardware.csproj
#:project ../Hosting/CSConfig.Hosting.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:project ../../../../modules/ST/soc/stm32/h7/host/Stm32H7Host.csproj
using System.Diagnostics;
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

// 0. Vendor orthogonality: ST OSPI host node must have zero Winbond/W25Q coupling,
//    and Winbond NOR spec in modules/Winbond must have zero ST/stm32/HAL_ coupling.
{
    string stOspiHost = File.ReadAllText(Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "host", "Stm32H7OspiFlashNode.cs"));
    Check(!stOspiHost.Contains("W25Q", StringComparison.OrdinalIgnoreCase) &&
          !stOspiHost.Contains("Winbond", StringComparison.OrdinalIgnoreCase) &&
          !stOspiHost.Contains("0x00EF4020", StringComparison.OrdinalIgnoreCase),
        "Stm32H7OspiFlashNode.cs must be vendor-neutral and contain no Winbond/W25Q512JV preset or JEDEC ID.");

    string w25SpecPath = Path.Combine(repoRoot, "modules", "Winbond", "devices", "w25qxx", "host", "W25qxxNorSpec.cs");
    Check(File.Exists(w25SpecPath), $"Missing Winbond NOR spec file: {w25SpecPath}");
    string w25Spec = File.ReadAllText(w25SpecPath);
    Check(!w25Spec.Contains("ST.", StringComparison.Ordinal) &&
          !w25Spec.Contains("stm32", StringComparison.OrdinalIgnoreCase) &&
          !w25Spec.Contains("HAL_", StringComparison.OrdinalIgnoreCase),
        "W25qxxNorSpec.cs must contain zero ST/stm32/HAL references.");
}

// 1. Positive: Real ICS V1.3 board (33 devices: +ospi0 Stage 30) & board_b identical fingerprint
{
    var profile = BoardTreeLoader.Load(boardManifest, socManifest);
    profile.Validate();

    dynamic ospi0Node = profile.MainPlatform.Devices.Single(d => d.Name == "ospi0");
    Check((uint)ospi0Node.EffectiveClockPrescaler == 2u, $"V1.3 ospi0 ClockPrescaler expected 2, got {ospi0Node.EffectiveClockPrescaler}.");
    Check((uint)ospi0Node.ActualClockHz == 100_000_000u, $"V1.3 ospi0 ActualClockHz expected 100 MHz, got {ospi0Node.ActualClockHz} Hz.");
    Check((byte)ospi0Node.DeviceSizePow2 == 26, $"V1.3 ospi0 DeviceSizePow2 expected 26 (64 MB), got {ospi0Node.DeviceSizePow2}.");

    // Automatic IMemoryWindowContributor check: OCTOSPI1 present on main board, absent on board_b
    var mainOspiWin = profile.MainPlatform.MemoryWindows.Single(w => w.Name == "OCTOSPI1");
    Check(mainOspiWin.CpuBase == 0x90000000UL &&
          mainOspiWin.DmaBase == 0x90000000UL &&
          mainOspiWin.Size == 64UL * 1024UL * 1024UL &&
          mainOspiWin.MasterMask == ((1UL << (int)PartSelection.MdmaMasterId) | (1UL << (int)PartSelection.Dma2dMasterId)) &&
          mainOspiWin.Access == MemoryAccess.ReadExecute &&
          mainOspiWin.CachePolicy == CachePolicy.WriteThrough &&
          mainOspiWin.CacheLineBytes == 32u,
        "V1.3 ospi0 must automatically contribute OCTOSPI1 0x90000000 64 MB MDMA ReadExecute WT 32B memory window.");

    var boardB = profile.DerivedBoards.Single(d => d.Platform.BoardName == "ics-stm32h723zg-b");
    Check(!boardB.Platform.Devices.Any(d => d.Driver.Compatible == "st,stm32h7-ospi-flash"),
        "derived board_b must not declare ospi0.");
    Check(!boardB.Platform.MemoryWindows.Any(w => w.Name == "OCTOSPI1"),
        "derived board_b must NOT contain OCTOSPI1 after deleting manual ExternalMemoryWindows['OCTOSPI1'].");

    var temp = Directory.CreateTempSubdirectory("csconfig-ospi-v13-");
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
            "V1.3 board must decode 34 devices (33 prior + gfx0).");

        // Verify ospi0 DTB encoding
        var ospiNode = devicesNode.GetProperty("nodes").GetProperty("ospi0");
        var ospiProps = ospiNode.GetProperty("properties");
        var ospiHw = ospiNode.GetProperty("nodes").GetProperty("hw-config").GetProperty("properties");
        var ospiRes = ospiNode.GetProperty("nodes").GetProperty("resources").GetProperty("nodes");

        Check(ospiProps.GetProperty("compatible").GetProperty("value").GetString() == "st,stm32h7-ospi-flash" &&
              ospiProps.GetProperty("family").GetProperty("value").GetString() == "mtd" &&
              ospiProps.GetProperty("init-level").GetProperty("value").GetUInt32() == (uint)InitLevel.Bus,
            "ospi0 must be st,stm32h7-ospi-flash / mtd / InitLevel.Bus (Stage 30).");

        Check(ospiHw.GetProperty("reg_base").GetProperty("value").GetUInt64() == 0x52005000UL &&
              ospiHw.GetProperty("xip_base").GetProperty("value").GetUInt64() == 0x90000000UL &&
              ospiHw.GetProperty("total_bytes").GetProperty("value").GetUInt32() == 64u * 1024u * 1024u &&
              ospiHw.GetProperty("erase_size").GetProperty("value").GetUInt32() == 4096u &&
              ospiHw.GetProperty("block_erase_size").GetProperty("value").GetUInt32() == 65536u &&
              ospiHw.GetProperty("page_size").GetProperty("value").GetUInt32() == 256u &&
              ospiHw.GetProperty("expected_jedec_id").GetProperty("value").GetUInt32() == 0x00EF4020u &&
              ospiHw.GetProperty("clock_prescaler").GetProperty("value").GetUInt32() == 2u &&
              ospiHw.GetProperty("io_port").GetProperty("value").GetUInt32() == 1u &&
              ospiHw.GetProperty("mpu_region").GetProperty("value").GetUInt32() == 12u &&
              ospiHw.GetProperty("device_size_pow2").GetProperty("value").GetUInt32() == 26u &&
              ospiHw.GetProperty("quad_read_cmd").GetProperty("value").GetUInt32() == 0x6Cu &&
              ospiHw.GetProperty("quad_read_dummy").GetProperty("value").GetUInt32() == 8u &&
              ospiHw.GetProperty("quad_prog_cmd").GetProperty("value").GetUInt32() == 0x34u &&
              ospiHw.GetProperty("sector_erase_cmd").GetProperty("value").GetUInt32() == 0x21u &&
              ospiHw.GetProperty("block_erase_cmd").GetProperty("value").GetUInt32() == 0xDCu &&
              ospiHw.GetProperty("transport_mode").GetProperty("value").GetUInt32() == (uint)TransportMode.Irq &&
              ospiHw.GetProperty("irqn").GetProperty("value").GetInt32() == 92 &&
              ospiHw.GetProperty("sample_shift_half").GetProperty("value").GetUInt32() == 1u &&
              ospiHw.GetProperty("allow_xip_execute").GetProperty("value").GetUInt32() == 1u &&
              ospiHw.GetProperty("volatile_qe_write").GetProperty("value").GetUInt32() == 1u,
            "ospi0 hw-config mismatch.");

        // 4 resources: OSPI1 RCC, OCTOSPIM RCC, 6-pin GPIO, OCTOSPI1_IRQn
        Check(ospiRes.EnumerateObject().Count() == 4,
            "ospi0 must emit 4 resources (OSPI1 RCC + OCTOSPIM RCC + 6-pin GPIO + IRQ92).");

        // Verify /memory-windows in main DTB vs board_b DTB
        var mainWinNames = mainDoc.RootElement.GetProperty("root").GetProperty("nodes")
            .GetProperty("memory-windows").GetProperty("nodes").EnumerateObject()
            .Select(p => p.Value.GetProperty("properties").GetProperty("name").GetProperty("value").GetString())
            .ToHashSet(StringComparer.Ordinal);
        Check(mainWinNames.Contains("OCTOSPI1"), "board.dtb /memory-windows must include OCTOSPI1.");

        var bWinNames = boardBDoc.RootElement.GetProperty("root").GetProperty("nodes")
            .GetProperty("memory-windows").GetProperty("nodes").EnumerateObject()
            .Select(p => p.Value.GetProperty("properties").GetProperty("name").GetProperty("value").GetString())
            .ToHashSet(StringComparer.Ordinal);
        Check(!bWinNames.Contains("OCTOSPI1"), "ics-stm32h723zg-b.dtb /memory-windows must exclude OCTOSPI1.");

        // Verify exact multi-driver MTD drv_priv quotas (1 ospi0 + AlsoSupport(w25qxx, 1) -> [1u] each, not [2u]!)
        Check(fwC.Contains("static os_mtd_dev g_os_mtd_devs[2u];", StringComparison.Ordinal) &&
              fwC.Contains("static stm32h7_ospi_flash_priv_storage g_os_drv_priv_stm32h7_ospi_flash_driver[1u];", StringComparison.Ordinal) &&
              fwC.Contains("static w25qxx_priv_storage g_os_drv_priv_w25qxx_driver[1u];", StringComparison.Ordinal),
            "V1.3 typed_firmware.c must emit exact per-driver MTD priv pools: ospi[1u] and w25qxx[1u] (no double-quota).");

        // Verify generated firmware artifacts
        Check(fwC.Contains("&stm32h7_ospi_flash_driver", StringComparison.Ordinal) &&
              fwC.Contains(".ospi_source = STM32H7_OSPI_CLK_PLL2R", StringComparison.Ordinal) &&
              fwC.Contains("OCTOSPI1_R_BASE", StringComparison.Ordinal) &&
              fwC.Contains("OCTOSPI1_BASE", StringComparison.Ordinal) &&
              fwC.Contains("OCTOSPI1_IRQn", StringComparison.Ordinal) &&
              fwC.Contains("MPU_REGION_NUMBER12", StringComparison.Ordinal) &&
              fwC.Contains("LL_AHB3_GRP1_PERIPH_OSPI1", StringComparison.Ordinal) &&
              fwC.Contains("LL_AHB3_GRP1_PERIPH_OCTOSPIM", StringComparison.Ordinal) &&
              fwC.Contains("RCC_PERIPHCLK_OSPI", StringComparison.Ordinal),
            "typed_firmware.c must emit stm32h7_ospi_flash_driver, OSPI clock config, and HAL/LL assertions.");

        Check(devH.Contains("#define OS_ALIAS_OSPI0 (&g_os_alias_ospi0)", StringComparison.Ordinal),
            "devices.h must emit OS_ALIAS_OSPI0.");

        // Verify CSConfig derivation
        var cfg = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", profile, baseline: baseBaseline);
        Check(cfg.Find("OS_MTD").Value == "y" && !cfg.Find("OS_MTD").Editable,
            "OS_MTD must be derived 'y' and read-only.");
        Check(cfg.Find("STM32H7_OSPI_FLASH").Value == "y" && !cfg.Find("STM32H7_OSPI_FLASH").Editable,
            "STM32H7_OSPI_FLASH must be derived 'y' and read-only.");
        Check(cfg.Find("TESTING_TYPED_OSPI_TEST").Value == "y",
            "TESTING_TYPED_OSPI_TEST must be enabled in V1.3 defconfig.");

        Console.WriteLine($"[INFO] V1.3 33-device board.dtb = {mainDtb.Length} B, board_b.dtb = {boardBDtb.Length} B.");
    }
    finally
    {
        if (temp.Exists) temp.Delete(recursive: true);
    }
}

// 2. Negative: Pin conflict (duplicate pin or unsupported AF pin)
{
    var clk = MakeClockPlan(OspiClockSource.Pll2R);

    ExpectError("PinConflict-DuplicatePin", new OspiTestBoard(h723, clk, () =>
    [
        Stm32H7OspiFlash.CreateQuad(
            "ospi0", h723, clk, h723.OCTOSPI1,
            ncs: h723.PG6, clk: h723.PB2,
            io0: h723.PF8, io1: h723.PF8, io2: h723.PF7, io3: h723.PF6,
            profile: OspiFixtures.TestNor64Mb, maxHz: 100_000_000),
        MakeConsoleUart(h723, clk)
    ]), "OSCFG_PIN_CONFLICT");

    ExpectError("PinConflict-WrongSignalPin", new OspiTestBoard(h723, clk, () =>
    [
        Stm32H7OspiFlash.CreateQuad(
            "ospi0", h723, clk, h723.OCTOSPI1,
            ncs: h723.PG6, clk: h723.PA0, // PA0 does not carry OCTOSPIM_P1_CLK
            io0: h723.PF8, io1: h723.PF9, io2: h723.PF7, io3: h723.PF6,
            profile: OspiFixtures.TestNor64Mb, maxHz: 100_000_000),
        MakeConsoleUart(h723, clk)
    ]), "OSCFG_PIN_CONFLICT");

    ExpectError("PinConflict-CrossDeviceCollision", new OspiTestBoard(h723, clk, () =>
    [
        Stm32H7OspiFlash.CreateQuad(
            "ospi0", h723, clk, h723.OCTOSPI1,
            ncs: h723.PG6, clk: h723.PB2,
            io0: h723.PF8, io1: h723.PF9, io2: h723.PF7, io3: h723.PF6,
            profile: OspiFixtures.TestNor64Mb, maxHz: 100_000_000),
        Stm32H7Gpio.Output("clash", h723, h723.PF8),
        MakeConsoleUart(h723, clk)
    ]), "OSCFG_PIN_CONFLICT");
}

// 3. Negative: Illegal prescaler & frequency bounds
{
    var clk = MakeClockPlan(OspiClockSource.Pll2R); // 200 MHz kernel

    ExpectError("Prescaler-Zero", new OspiTestBoard(h723, clk, () =>
    [
        Stm32H7OspiFlash.CreateQuad(
            "ospi0", h723, clk, h723.OCTOSPI1,
            ncs: h723.PG6, clk: h723.PB2,
            io0: h723.PF8, io1: h723.PF9, io2: h723.PF7, io3: h723.PF6,
            profile: OspiFixtures.TestNor64Mb, maxHz: 100_000_000,
            clockPrescalerOverride: 0),
        MakeConsoleUart(h723, clk)
    ]), "OSCFG_CLOCK_CONFLICT");

    ExpectError("Prescaler-Over256", new OspiTestBoard(h723, clk, () =>
    [
        Stm32H7OspiFlash.CreateQuad(
            "ospi0", h723, clk, h723.OCTOSPI1,
            ncs: h723.PG6, clk: h723.PB2,
            io0: h723.PF8, io1: h723.PF9, io2: h723.PF7, io3: h723.PF6,
            profile: OspiFixtures.TestNor64Mb, maxHz: 100_000_000,
            clockPrescalerOverride: 257),
        MakeConsoleUart(h723, clk)
    ]), "OSCFG_CLOCK_CONFLICT");

    ExpectError("Prescaler-AutoExceeds256", new OspiTestBoard(h723, clk, () =>
    [
        Stm32H7OspiFlash.CreateQuad(
            "ospi0", h723, clk, h723.OCTOSPI1,
            ncs: h723.PG6, clk: h723.PB2,
            io0: h723.PF8, io1: h723.PF9, io2: h723.PF7, io3: h723.PF6,
            profile: OspiFixtures.TestNor64Mb, maxHz: 500_000), // 200M/256 = 781.25 kHz > 500 kHz
        MakeConsoleUart(h723, clk)
    ]), "OSCFG_CLOCK_CONFLICT");

    ExpectError("MaxHz-ExceedsProfile", new OspiTestBoard(h723, clk, () =>
    [
        Stm32H7OspiFlash.CreateQuad(
            "ospi0", h723, clk, h723.OCTOSPI1,
            ncs: h723.PG6, clk: h723.PB2,
            io0: h723.PF8, io1: h723.PF9, io2: h723.PF7, io3: h723.PF6,
            profile: OspiFixtures.TestNor64Mb, maxHz: 120_000_000), // W25Q512JV ceiling is 104 MHz
        MakeConsoleUart(h723, clk)
    ]), "OSCFG_CLOCK_CONFLICT");

    ExpectError("Prescaler-ManualExceedsTarget", new OspiTestBoard(h723, clk, () =>
    [
        Stm32H7OspiFlash.CreateQuad(
            "ospi0", h723, clk, h723.OCTOSPI1,
            ncs: h723.PG6, clk: h723.PB2,
            io0: h723.PF8, io1: h723.PF9, io2: h723.PF7, io3: h723.PF6,
            profile: OspiFixtures.TestNor64Mb, maxHz: 100_000_000,
            clockPrescalerOverride: 1), // 200 MHz / 1 = 200 MHz > 100 MHz
        MakeConsoleUart(h723, clk)
    ]), "OSCFG_CLOCK_CONFLICT");
}

// 4. Negative: TransportMode.Dma & illegal NVIC priority
{
    var clk = MakeClockPlan(OspiClockSource.Pll2R);

    ExpectError("Transport-DmaUnsupported", new OspiTestBoard(h723, clk, () =>
    [
        Stm32H7OspiFlash.CreateQuad(
            "ospi0", h723, clk, h723.OCTOSPI1,
            ncs: h723.PG6, clk: h723.PB2,
            io0: h723.PF8, io1: h723.PF9, io2: h723.PF7, io3: h723.PF6,
            profile: OspiFixtures.TestNor64Mb, maxHz: 100_000_000,
            transport: TransportMode.Dma),
        MakeConsoleUart(h723, clk)
    ]), "OSCFG_DMA_DOMAIN");

    ExpectError("IrqPriority-TooLow", new OspiTestBoard(h723, clk, () =>
    [
        Stm32H7OspiFlash.CreateQuad(
            "ospi0", h723, clk, h723.OCTOSPI1,
            ncs: h723.PG6, clk: h723.PB2,
            io0: h723.PF8, io1: h723.PF9, io2: h723.PF7, io3: h723.PF6,
            profile: OspiFixtures.TestNor64Mb, maxHz: 100_000_000,
            nvicPriority: 7),
        MakeConsoleUart(h723, clk)
    ]), "OSCFG_IRQ_CONFLICT");
}

// 5. Positive: Poll transport mode + AllowXipExecute=false -> Read-only MemoryWindow & 3 resources (no IRQ)
{
    var clk = MakeClockPlan(OspiClockSource.D1Hclk); // 275 MHz HCLK -> prescaler 3 -> 91.67 MHz
    var board = new OspiTestBoard(h723, clk, () =>
    [
        Stm32H7OspiFlash.CreateQuad(
            "ospi0", h723, clk, h723.OCTOSPI1,
            ncs: h723.PG6, clk: h723.PB2,
            io0: h723.PF8, io1: h723.PF9, io2: h723.PF7, io3: h723.PF6,
            profile: OspiFixtures.TestNor64Mb, maxHz: 100_000_000,
            allowXipExecute: false,
            transport: TransportMode.Poll),
        MakeConsoleUart(h723, clk)
    ]);
    var profile = HardwareProfile.From(board, mainSourceFile: "board.cs");
    profile.Validate();

    var node = profile.MainPlatform.Devices.OfType<Stm32H7OspiFlashNode>().Single();
    Check(node.EffectiveClockPrescaler == 3u, $"D1Hclk 275 MHz / 100 MHz must solve prescaler=3, got {node.EffectiveClockPrescaler}.");
    Check(node.Resources.Count() == 3, "Poll mode ospi0 must emit 3 resources (OSPI1 RCC + OCTOSPIM RCC + GPIO, no IRQ).");

    var win = profile.MainPlatform.MemoryWindows.Single(w => w.Name == "OCTOSPI1");
    Check(win.Access == MemoryAccess.Read, "AllowXipExecute=false must yield MemoryAccess.Read (no Execute bit).");
}

// 6. Positive + Negative + Cross-Compile: Dual OCTOSPI1 (Port 1 / R12) + OCTOSPI2 (Port 2 / R13)
{
    var clk = MakeClockPlan(OspiClockSource.Pll2R); // 200 MHz kernel

    // Verify exact H723 OCTOSPIM_P2 AF numbers (PG12 NCS = AF3, PG10 IO6 = AF3, PF0..5/PF12/PG0/PG1/PG7/PG11/PG15 = AF9)
    Check(h723.PG12.AlternateFunction("OCTOSPIM_P2_NCS") == 3u, "PG12 OCTOSPIM_P2_NCS AF must be 3.");
    Check(h723.PF4.AlternateFunction("OCTOSPIM_P2_CLK") == 9u, "PF4 OCTOSPIM_P2_CLK AF must be 9.");
    Check(h723.PF5.AlternateFunction("OCTOSPIM_P2_NCLK") == 9u, "PF5 OCTOSPIM_P2_NCLK AF must be 9.");
    Check(h723.PF0.AlternateFunction("OCTOSPIM_P2_IO0") == 9u, "PF0 OCTOSPIM_P2_IO0 AF must be 9.");
    Check(h723.PF1.AlternateFunction("OCTOSPIM_P2_IO1") == 9u, "PF1 OCTOSPIM_P2_IO1 AF must be 9.");
    Check(h723.PF2.AlternateFunction("OCTOSPIM_P2_IO2") == 9u, "PF2 OCTOSPIM_P2_IO2 AF must be 9.");
    Check(h723.PF3.AlternateFunction("OCTOSPIM_P2_IO3") == 9u, "PF3 OCTOSPIM_P2_IO3 AF must be 9.");
    Check(h723.PG0.AlternateFunction("OCTOSPIM_P2_IO4") == 9u, "PG0 OCTOSPIM_P2_IO4 AF must be 9.");
    Check(h723.PG1.AlternateFunction("OCTOSPIM_P2_IO5") == 9u, "PG1 OCTOSPIM_P2_IO5 AF must be 9.");
    Check(h723.PG10.AlternateFunction("OCTOSPIM_P2_IO6") == 3u, "PG10 OCTOSPIM_P2_IO6 AF must be 3.");
    Check(h723.PG11.AlternateFunction("OCTOSPIM_P2_IO7") == 9u, "PG11 OCTOSPIM_P2_IO7 AF must be 9.");
    Check(h723.PF12.AlternateFunction("OCTOSPIM_P2_DQS") == 9u, "PF12 OCTOSPIM_P2_DQS AF must be 9.");
    Check(h723.PG7.AlternateFunction("OCTOSPIM_P2_DQS") == 9u, "PG7 OCTOSPIM_P2_DQS AF must be 9.");
    Check(h723.PG15.AlternateFunction("OCTOSPIM_P2_DQS") == 9u, "PG15 OCTOSPIM_P2_DQS AF must be 9.");

    // Negative: OCTOSPI2 rejects OCTOSPIM_P1 pins
    ExpectError("Ospi2-WrongPort1Pins", new DualOspiTestBoard(h723, clk, () =>
    [
        Stm32H7OspiFlash.CreateQuad(
            "ospi0", h723, clk, h723.OCTOSPI1,
            ncs: h723.PG6, clk: h723.PB2,
            io0: h723.PF8, io1: h723.PF9, io2: h723.PF7, io3: h723.PF6,
            profile: OspiFixtures.TestNor64Mb, maxHz: 100_000_000),
        Stm32H7OspiFlash.CreateQuad(
            "ospi1", h723, clk, h723.OCTOSPI2,
            ncs: h723.PB6, clk: h723.PF10, // Port 1 pins, NOT Port 2!
            io0: h723.PD11, io1: h723.PD12, io2: h723.PE2, io3: h723.PD13,
            profile: OspiFixtures.TestNor64Mb, maxHz: 100_000_000),
        MakeConsoleUart(h723, clk)
    ]), "OSCFG_PIN_CONFLICT");

    // Positive: Dual OCTOSPI1 + OCTOSPI2 board
    var dualBoard = new DualOspiTestBoard(h723, clk, () =>
    [
        Stm32H7OspiFlash.CreateQuad(
            "ospi0", h723, clk, h723.OCTOSPI1,
            ncs: h723.PG6, clk: h723.PB2,
            io0: h723.PF8, io1: h723.PF9, io2: h723.PF7, io3: h723.PF6,
            profile: OspiFixtures.TestNor64Mb, maxHz: 100_000_000),
        Stm32H7OspiFlash.CreateQuad(
            "ospi1", h723, clk, h723.OCTOSPI2,
            ncs: h723.PG12, clk: h723.PF4,
            io0: h723.PF0, io1: h723.PF1, io2: h723.PF2, io3: h723.PF3,
            profile: OspiFixtures.TestNor64Mb, maxHz: 100_000_000),
        MakeConsoleUart(h723, clk)
    ]);

    var dualProfile = HardwareProfile.From(dualBoard, mainSourceFile: "dual_ospi_board.cs");
    dualProfile.Validate();

    var ospiNodes = dualProfile.MainPlatform.Devices.OfType<Stm32H7OspiFlashNode>().ToDictionary(d => d.Name, StringComparer.Ordinal);
    Check(ospiNodes.Count == 2, "Dual OSPI board must have exactly 2 Stm32H7OspiFlashNode instances.");
    Check(ospiNodes["ospi0"].IoPort == 1 && ospiNodes["ospi0"].MpuRegion == 12, "ospi0 must map to io_port=1, mpu_region=12.");
    Check(ospiNodes["ospi1"].IoPort == 2 && ospiNodes["ospi1"].MpuRegion == 13, "ospi1 must map to io_port=2, mpu_region=13.");

    var win1 = dualProfile.MainPlatform.MemoryWindows.Single(w => w.Name == "OCTOSPI1");
    var win2 = dualProfile.MainPlatform.MemoryWindows.Single(w => w.Name == "OCTOSPI2");
    Check(win1.CpuBase == 0x90000000UL && win1.DmaBase == 0x90000000UL &&
          win1.Size == 64UL * 1024UL * 1024UL && win1.Access == MemoryAccess.ReadExecute &&
          win1.CachePolicy == CachePolicy.WriteThrough && win1.CacheLineBytes == 32u,
        "Dual OSPI must auto-contribute OCTOSPI1 (0x90000000) memory window.");
    Check(win2.CpuBase == 0x70000000UL && win2.DmaBase == 0x70000000UL &&
          win2.Size == 64UL * 1024UL * 1024UL && win2.Access == MemoryAccess.ReadExecute &&
          win2.CachePolicy == CachePolicy.WriteThrough && win2.CacheLineBytes == 32u,
        "Dual OSPI must auto-contribute OCTOSPI2 (0x70000000) memory window.");

    // Source guard on stm32h7_ospi_flash.c: zero single-instance OCTOSPI1/R12 runtime hardcoding,
    // plus paired Gate-6 validation for both OCTOSPI1 (R12) and OCTOSPI2 (R13).
    string ospiSrc = File.ReadAllText(Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "native", "chip", "typed", "stm32h7_ospi_flash.c"));
    Check(!ospiSrc.Contains("OCTOSPI1_R_BASE", StringComparison.Ordinal) &&
          !ospiSrc.Contains("OCTOSPI1_BASE", StringComparison.Ordinal),
        "stm32h7_ospi_flash.c must not hardcode OCTOSPI1_R_BASE or OCTOSPI1_BASE.");
    Check(ospiSrc.Contains("stm32h7_mpu_config_external_flash(st->cfg->mpu_region", StringComparison.Ordinal) &&
          ospiSrc.Contains("stm32h7_mpu_disable_region(st->cfg->mpu_region", StringComparison.Ordinal),
        "stm32h7_ospi_flash.c must drive MPU enable/disable dynamically from st->cfg->mpu_region.");
    Check(ospiSrc.Contains("MPU_REGION_NUMBER12", StringComparison.Ordinal) &&
          ospiSrc.Contains("MPU_REGION_NUMBER13", StringComparison.Ordinal) &&
          ospiSrc.Contains("OCTOSPI1_IRQn", StringComparison.Ordinal) &&
          ospiSrc.Contains("OCTOSPI2_IRQn", StringComparison.Ordinal),
        "stm32h7_ospi_flash.c must validate paired OCTOSPI1/R12/IRQ1 and OCTOSPI2/R13/IRQ2 bindings.");
    Check(ospiSrc.Contains("HAL_OSPIM_IOPORT_1_LOW", StringComparison.Ordinal) &&
          ospiSrc.Contains("HAL_OSPIM_IOPORT_2_LOW", StringComparison.Ordinal),
        "stm32h7_ospi_flash.c must select HAL_OSPIM_IOPORT_1_LOW / HAL_OSPIM_IOPORT_2_LOW from cfg->io_port.");

    var dualTemp = Directory.CreateTempSubdirectory("csconfig-ospi-dual-");
    try
    {
        PlatformArtifacts.Write(dualTemp.FullName, dualProfile);
        string genDir = Path.Combine(dualTemp.FullName, "generated", "typed");
        byte[] dualDtb = File.ReadAllBytes(Path.Combine(genDir, "board.dtb"));
        string dualFwC = File.ReadAllText(Path.Combine(genDir, "typed_firmware.c"));

        Check(dualFwC.Contains("g_os_drv_priv_stm32h7_ospi_flash_driver[2u]", StringComparison.Ordinal),
            "Dual OSPI typed_firmware.c must generate g_os_drv_priv_stm32h7_ospi_flash_driver[2u].");
        Check(dualFwC.Contains("OCTOSPI1_R_BASE", StringComparison.Ordinal) &&
              dualFwC.Contains("OCTOSPI2_R_BASE", StringComparison.Ordinal) &&
              dualFwC.Contains("OCTOSPI1_BASE", StringComparison.Ordinal) &&
              dualFwC.Contains("OCTOSPI2_BASE", StringComparison.Ordinal) &&
              dualFwC.Contains("OCTOSPI1_IRQn", StringComparison.Ordinal) &&
              dualFwC.Contains("OCTOSPI2_IRQn", StringComparison.Ordinal) &&
              dualFwC.Contains("MPU_REGION_NUMBER12", StringComparison.Ordinal) &&
              dualFwC.Contains("MPU_REGION_NUMBER13", StringComparison.Ordinal) &&
              dualFwC.Contains("LL_AHB3_GRP1_PERIPH_OSPI1", StringComparison.Ordinal) &&
              dualFwC.Contains("LL_AHB3_GRP1_PERIPH_OSPI2", StringComparison.Ordinal) &&
              dualFwC.Contains("LL_AHB3_GRP1_PERIPH_OCTOSPIM", StringComparison.Ordinal),
            "Dual OSPI typed_firmware.c must emit HAL/LL assertions for both OCTOSPI1 and OCTOSPI2.");

        using var dualDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(dualDtb));
        var dualWinMap = dualDoc.RootElement.GetProperty("root").GetProperty("nodes")
            .GetProperty("memory-windows").GetProperty("nodes").EnumerateObject()
            .ToDictionary(
                p => p.Value.GetProperty("properties").GetProperty("name").GetProperty("value").GetString()!,
                p => p.Value.GetProperty("properties"),
                StringComparer.Ordinal);
        Check(dualWinMap.ContainsKey("OCTOSPI1") &&
              dualWinMap["OCTOSPI1"].GetProperty("cpu-base").GetProperty("value").GetUInt64() == 0x90000000UL,
            "Dual OSPI DTB /memory-windows must include OCTOSPI1 @ 0x90000000.");
        Check(dualWinMap.ContainsKey("OCTOSPI2") &&
              dualWinMap["OCTOSPI2"].GetProperty("cpu-base").GetProperty("value").GetUInt64() == 0x70000000UL,
            "Dual OSPI DTB /memory-windows must include OCTOSPI2 @ 0x70000000.");

        var dualDevs = dualDoc.RootElement.GetProperty("root").GetProperty("nodes").GetProperty("devices").GetProperty("nodes");
        var hw0 = dualDevs.GetProperty("ospi0").GetProperty("nodes").GetProperty("hw-config").GetProperty("properties");
        var hw1 = dualDevs.GetProperty("ospi1").GetProperty("nodes").GetProperty("hw-config").GetProperty("properties");
        Check(hw0.GetProperty("reg_base").GetProperty("value").GetUInt64() == 0x52005000UL &&
              hw0.GetProperty("xip_base").GetProperty("value").GetUInt64() == 0x90000000UL &&
              hw0.GetProperty("io_port").GetProperty("value").GetUInt32() == 1u &&
              hw0.GetProperty("mpu_region").GetProperty("value").GetUInt32() == 12u &&
              hw0.GetProperty("irqn").GetProperty("value").GetInt32() == 92,
            "Dual OSPI ospi0 hw-config mismatch.");
        Check(hw1.GetProperty("reg_base").GetProperty("value").GetUInt64() == 0x5200A000UL &&
              hw1.GetProperty("xip_base").GetProperty("value").GetUInt64() == 0x70000000UL &&
              hw1.GetProperty("io_port").GetProperty("value").GetUInt32() == 2u &&
              hw1.GetProperty("mpu_region").GetProperty("value").GetUInt32() == 13u &&
              hw1.GetProperty("irqn").GetProperty("value").GetInt32() == 150,
            "Dual OSPI ospi1 hw-config mismatch.");

        // Cross-compile dual-OSPI typed_firmware.c + stm32h7_ospi_flash.c + stm32h7_start.c + stm32h7xx_hal_ospi.c
        CrossCompileDualOspi(repoRoot, dualTemp.FullName, Path.Combine(genDir, "typed_firmware.c"));
    }
    finally
    {
        if (dualTemp.Exists) dualTemp.Delete(recursive: true);
    }

    // Negative: Main board has 1 ospi0 + AlsoSupport(w25qxx, 1) (MTD family cap=2, per-driver ospi cap=1) ->
    //           Derived board declaring 2 ospi devices must fail OSCFG_CONFIG_MISSING!
    bool dualDerivedRejected = false;
    try
    {
        _ = HardwareProfile.From(
            new SingleOspiPlusW25qSupportBoard(),
            derivedBoards: [(new DerivedDualOspiOverQuotaBoard(), "derived_dual_ospi.cs")],
            mainSourceFile: "single_ospi_main.cs");
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_CONFIG_MISSING", StringComparison.Ordinal) &&
                                          ex.Message.Contains("stm32h7_ospi_flash_driver", StringComparison.Ordinal))
    {
        dualDerivedRejected = true;
    }
    Check(dualDerivedRejected,
        "Derived board declaring 2 OSPI devices when firmware only provisioned 1 OSPI + 1 W25Qxx must fail OSCFG_CONFIG_MISSING.");
}

Console.WriteLine("OspiFlashChecks passed.");
return 0;

static void CrossCompileDualOspi(string repoRoot, string workDir, string fwCPath)
{
    string incStage = Path.Combine(workDir, "stage_inc");
    Directory.CreateDirectory(Path.Combine(incStage, "nuttx"));
    Directory.CreateDirectory(Path.Combine(incStage, "arch", "chip"));
    Directory.CreateDirectory(Path.Combine(incStage, "arch", "board"));
    CopyDirectoryRecursive(Path.Combine(repoRoot, "nuttx", "arch", "arm", "include"), Path.Combine(incStage, "arch"));
    CopyDirectoryRecursive(Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "native", "include"), Path.Combine(incStage, "arch", "chip"));
    File.Copy(Path.Combine(repoRoot, "nuttx", "include", "nuttx", "lib", "math.h"), Path.Combine(incStage, "math.h"), overwrite: true);
    File.WriteAllText(Path.Combine(incStage, "arch", "board", "board.h"), "#pragma once\n");
    File.WriteAllText(Path.Combine(incStage, "nuttx", "config.h"), """
        #pragma once
        #define CONFIG_ARCH_ARM 1
        #define CONFIG_ARCH_ARMV7M 1
        #define CONFIG_ARCH_CORTEXM7 1
        #define CONFIG_ARCH_CHIP_STM32H7 1
        #define CONFIG_ARCH_CHIP_STM32H723ZG 1
        #define CONFIG_ARCH_FPU 1
        #define CONFIG_ARCH_DPFPU 1
        #define CONFIG_ARMV7M_ICACHE 1
        #define CONFIG_ARMV7M_DCACHE 1
        #define CONFIG_ARMV7M_DTCM 1
        #define CONFIG_ARMV7M_SYSTICK 1
        #define CONFIG_TIMER 1
        #define CONFIG_TIMER_ARCH 1
        #define CONFIG_LIBC_ARCH_ATOMIC 1
        #define CONFIG_IDLETHREAD_STACKSIZE 2048
        #define CONFIG_MAX_TASKS 16
        #define CONFIG_NFILE_DESCRIPTORS_PER_BLOCK 8
        #define CONFIG_LIBC_MAX_EXITFUNS 1
        #define CONFIG_LIBC_OPEN_MAX 256
        #define CONFIG_LIBC_MUTEX_BACKTRACE 0
        #define CONFIG_MM_BACKTRACE -1
        #define CONFIG_MM_HEAP_MEMPOOL_THRESHOLD 0
        #define CONFIG_MM_DEFAULT_ALIGNMENT 8
        #define CONFIG_FORTIFY_SOURCE 0
        #define CONFIG_TLS_NCLEANUP 0
        #define CONFIG_TLS_TASK_NELEM 0
        #define CONFIG_FS_LOCK_BUCKET_SIZE 0
        #define CONFIG_FS_BACKTRACE 0
        #define CONFIG_RR_INTERVAL 200
        #define CONFIG_SCHED_STACK_RECORD 0
        #define CONFIG_TASK_NAME_SIZE 31
        #define CONFIG_PTHREAD_MUTEX_ROBUST 1
        #define CONFIG_TYPED_DRIVER_FRAMEWORK 1
        #define CONFIG_OS_DMA 1
        #define CONFIG_OS_UART 1
        #define CONFIG_OS_MTD 1
        #define CONFIG_STM32H7_UART 1
        #define CONFIG_STM32H7_OSPI_FLASH 1
        """);

    string gccInc = RunToolCapture("arm-none-eabi-gcc", ["-print-file-name=include"]).Trim();
    string h7Root = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7");
    string halSrc = Path.Combine(h7Root, "hal", "STM32H7xx_HAL_Driver", "Src");
    string[] baseArgs =
    [
        "-c", "-mcpu=cortex-m7", "-mthumb", "-mfpu=fpv5-d16", "-mfloat-abi=hard",
        "-Og", "-std=c11", "--param=min-pagesize=0",
        "-ffunction-sections", "-fdata-sections",
        "-D__NuttX__", "-D__KERNEL__", "-DUSE_HAL_DRIVER", "-DSTM32H723xx",
        "-nostdinc",
        "-include", Path.Combine(h7Root, "native", "chip", "stm32h7_cmsis.h"),
        "-I" + workDir,
        "-I" + incStage,
        "-I" + Path.Combine(repoRoot, "nuttx"),
        "-I" + Path.Combine(repoRoot, "nuttx", "include"),
        "-I" + Path.Combine(h7Root, "native", "chip"),
        "-I" + Path.Combine(h7Root, "native", "include"),
        "-I" + Path.Combine(h7Root, "hal", "STM32H7xx_HAL_Driver", "Inc"),
        "-I" + Path.Combine(h7Root, "hal", "CMSIS", "Core", "Include"),
        "-I" + Path.Combine(h7Root, "hal", "CMSIS", "Device", "ST", "STM32H7xx", "Include"),
        "-isystem", gccInc
    ];
    string[] ownFlags = [..baseArgs, "-Wundef", "-Wshadow", "-Wstrict-prototypes", "-Wall", "-Wextra", "-Werror"];
    string[] vendorFlags = [..baseArgs, "-Wall", "-Werror"];

    RunToolCapture("arm-none-eabi-gcc", [..ownFlags, fwCPath, "-o", Path.Combine(workDir, "typed_firmware.o")]);
    RunToolCapture("arm-none-eabi-gcc", [..ownFlags, Path.Combine(h7Root, "native", "chip", "typed", "stm32h7_ospi_flash.c"), "-o", Path.Combine(workDir, "stm32h7_ospi_flash.o")]);
    RunToolCapture("arm-none-eabi-gcc", [..ownFlags, Path.Combine(h7Root, "native", "chip", "stm32h7_start.c"), "-o", Path.Combine(workDir, "stm32h7_start.o")]);
    RunToolCapture("arm-none-eabi-gcc", [..vendorFlags, Path.Combine(halSrc, "stm32h7xx_hal_ospi.c"), "-o", Path.Combine(workDir, "stm32h7xx_hal_ospi.o")]);
}

static void CopyDirectoryRecursive(string srcDir, string dstDir)
{
    Directory.CreateDirectory(dstDir);
    foreach (string file in Directory.GetFiles(srcDir))
        File.Copy(file, Path.Combine(dstDir, Path.GetFileName(file)), overwrite: true);
    foreach (string dir in Directory.GetDirectories(srcDir))
        CopyDirectoryRecursive(dir, Path.Combine(dstDir, Path.GetFileName(dir)));
}

static string RunToolCapture(string exe, string[] toolArgs)
{
    var psi = new ProcessStartInfo(exe)
    {
        RedirectStandardOutput = true,
        RedirectStandardError = true,
        UseShellExecute = false
    };
    foreach (string a in toolArgs)
        psi.ArgumentList.Add(a);
    using var proc = Process.Start(psi) ?? throw new InvalidOperationException($"Failed to launch '{exe}'.");
    var stderrTask = proc.StandardError.ReadToEndAsync();
    string stdout = proc.StandardOutput.ReadToEnd();
    string stderr = stderrTask.GetAwaiter().GetResult();
    proc.WaitForExit();
    if (proc.ExitCode != 0)
        throw new InvalidOperationException($"'{exe}' exited with code {proc.ExitCode}:\n{stdout}\n{stderr}");
    return stdout;
}

static void Check(bool condition, string message)
{
    if (!condition)
        throw new InvalidOperationException("OspiFlashChecks FAILED: " + message);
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

static Stm32H7ClockPlanAdapter MakeClockPlan(OspiClockSource ospiSrc) => Stm32H7Clock.From(new H723ClockPlan
{
    HseCrystalHz = 8_000_000,
    Pll1Source = Pll1ClockSource.HseCrystal,
    Pll1M = 4,
    Pll1N = 275,
    Pll1P = 1,
    Pll2M = ospiSrc == OspiClockSource.Pll2R ? 4u : 0u,
    Pll2N = ospiSrc == OspiClockSource.Pll2R ? 200u : 0u,
    Pll2R = ospiSrc == OspiClockSource.Pll2R ? 2u : 0u,
    OspiSource = ospiSrc,
    SystemSource = SystemClockSource.Pll1P,
    CpuDivider = 1,
    AhbDivider = 2,
    Apb1Divider = 2,
    Apb2Divider = 2,
    Apb3Divider = 2,
    Apb4Divider = 2
});

static Stm32H7UartNode MakeConsoleUart(PartSelection chip, Stm32H7ClockPlanAdapter clk) =>
    Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw());

static class OspiFixtures
{
    public static OspiNorProfile TestNor64Mb { get; } = new(
        Name: "TestNor64Mb",
        ExpectedJedecId: 0x00EF4020u,
        TotalBytes: 64u * 1024u * 1024u,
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
}

sealed class OspiTestBoard(PartSelection chip, Stm32H7ClockPlanAdapter clk, Func<IEnumerable<IDeviceNode>> devicesFactory) : BoardDefinition
{
    public override string Name => "ospi-test";
    public override IChip Chip => chip;
    public override IClockPlan Clock => clk;
    public override IEnumerable<IDeviceNode> Devices => devicesFactory();
    public override Aliases Aliases => new() { ["debug"] = "uart0", ["ospi0"] = "ospi0" };
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 64 * 1024)
    };
}

sealed class DualOspiTestBoard(PartSelection chip, Stm32H7ClockPlanAdapter clk, Func<IEnumerable<IDeviceNode>> devicesFactory) : BoardDefinition
{
    public override string Name => "dual-ospi-test";
    public override IChip Chip => chip;
    public override IClockPlan Clock => clk;
    public override IEnumerable<IDeviceNode> Devices => devicesFactory();
    public override Aliases Aliases => new() { ["debug"] = "uart0", ["ospi0"] = "ospi0", ["ospi1"] = "ospi1" };
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 64 * 1024)
    };
}

sealed class SingleOspiPlusW25qSupportBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    internal static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        Pll2M = 4, Pll2N = 200, Pll2P = 8, Pll2Q = 5, Pll2R = 2,
        OspiSource = OspiClockSource.Pll2R,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });

    internal static readonly DriverRef SyntheticW25qxxDriver = new(
        Symbol: "w25qxx_driver",
        Compatible: "winbond,w25qxx",
        Header: "<w25qxx/w25qxx.h>",
        ConfigSymbol: "W25QXX",
        Family: MtdFamily.Ref,
        ConfigSchema: new CStruct(new CType("w25qxx_driver_config_t", "<w25qxx/w25qxx.h>"), [new CField("max_hz", new CInt(20_000_000u, CIntKind.U32))]),
        PrivStateType: new CType("w25qxx_priv_storage", "<w25qxx/w25qxx.h>"));

    public override string Name => "single-ospi-plus-w25q";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Stm32H7Uart.Create("uart0", H723, Clk, H723.USART1, H723.PA9, H723.PA10,
            UartFamily.Line(115200), UartRx.Raw()),
        Stm32H7OspiFlash.CreateQuad(
            "ospi0", H723, Clk, H723.OCTOSPI1,
            ncs: H723.PG6, clk: H723.PB2,
            io0: H723.PF8, io1: H723.PF9, io2: H723.PF7, io3: H723.PF6,
            profile: OspiFixtures.TestNor64Mb, maxHz: 100_000_000)
    ];
    public override Aliases Aliases => new() { ["debug"] = "uart0" };
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        AlsoSupport = [MtdFamily.Support(SyntheticW25qxxDriver, maxDevices: 1)]
    };
}

sealed class DerivedDualOspiOverQuotaBoard : DerivedBoard<SingleOspiPlusW25qSupportBoard>
{
    public override string Name => "derived-dual-ospi-over";
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var h7 = (PartSelection)Chip;
            var clk = (Stm32H7ClockPlanAdapter)Clock;
            return
            [
                Base.Device("uart0"),
                Stm32H7OspiFlash.CreateQuad(
                    "ospi0", h7, clk, h7.OCTOSPI1,
                    ncs: h7.PG6, clk: h7.PB2,
                    io0: h7.PF8, io1: h7.PF9, io2: h7.PF7, io3: h7.PF6,
                    profile: OspiFixtures.TestNor64Mb, maxHz: 100_000_000),
                Stm32H7OspiFlash.CreateQuad(
                    "ospi1", h7, clk, h7.OCTOSPI2,
                    ncs: h7.PG12, clk: h7.PF4,
                    io0: h7.PF0, io1: h7.PF1, io2: h7.PF2, io3: h7.PF3,
                    profile: OspiFixtures.TestNor64Mb, maxHz: 100_000_000)
            ];
        }
    }
    public override Aliases Aliases => new() { ["debug"] = "uart0" };
    public override Chosen Chosen => new() { Console = "uart0" };
}
