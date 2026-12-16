#:project ../Hardware/CSConfig.Hardware.csproj
#:project ../Codegen/CSConfig.Codegen.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:project ../../../../modules/ST/soc/stm32/h7/host/Stm32H7Host.csproj
#:property PublishAot=false
using System.Buffers.Binary;
using System.Diagnostics;
using System.Globalization;
using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;
using CSConfig.Hardware;
using CSConfig.NuttX;
using CSConfig.NuttX.Families;
using ST.STM32.STM32H7;
using ST.STM32.STM32H7.Host;
using ST.STM32.STM32H7.STM32H723;

string repoRoot = ResolveRepoRoot(args);
string? cliDllOverride = ReadArgOption(args, "--cli-dll");
string? roundtripExeOverride = ReadArgOption(args, "--roundtrip-exe");

string armGcc = RequireTool("arm-none-eabi-gcc");
string armLd = RequireTool("arm-none-eabi-ld");
var work = Directory.CreateTempSubdirectory("csconfig-typed-fw-");
try
{
    string cliDll = cliDllOverride ?? BuildCliDll(repoRoot, work.FullName);
    string roundtripExe = roundtripExeOverride ?? BuildRoundtripExe(repoRoot, work.FullName);
    string realHeaderRoot = StageRealHeaders(repoRoot, Path.Combine(work.FullName, "real-headers"));

    // 1. Fixture A: Real ics-stm32h723zg board
    string boardManifest = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "module.json");
    string socManifest = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "module.json");
    var realProfile = BoardTreeLoader.Load(boardManifest, socManifest);

    string realDirA = Path.Combine(work.FullName, "real-a");
    string realDirB = Path.Combine(work.FullName, "real-b");
    PlatformArtifacts.Write(realDirA, realProfile);
    PlatformArtifacts.Write(realDirB, realProfile);
    VerifyArtifactsAndDeterminism(realDirA, realDirB, realProfile, ["debug", "modbus", "sdcard"]);

    // 2. Fixture B: Multi-instance heterogeneous UART + derived board
    var multiBoard = new MultiInstanceUartTestBoard();
    var multiDerived = new MultiInstanceUartDerivedBoard();
    var multiProfile = HardwareProfile.From(multiBoard, [(multiDerived, "devicetree/derived/multi_derived.cs")]);

    string multiDirA = Path.Combine(work.FullName, "multi-a");
    string multiDirB = Path.Combine(work.FullName, "multi-b");
    PlatformArtifacts.Write(multiDirA, multiProfile);
    PlatformArtifacts.Write(multiDirB, multiProfile);
    VerifyArtifactsAndDeterminism(multiDirA, multiDirB, multiProfile, ["debug", "modbus", "aux_link", "spare_uart"]);

    // I39 Board-name / derived-board invariance of firmware fingerprint
    var renamedBoard = new RenamedMultiInstanceUartTestBoard();
    var renamedProfile = HardwareProfile.From(renamedBoard);
    Assert(FirmwareFingerprintEmitter.ComputeHex(multiProfile) == FirmwareFingerprintEmitter.ComputeHex(renamedProfile),
        "Firmware fingerprint must be invariant across board name changes and derived board additions (I39).");

    // 2b. Fixture C: IRQ-only main board + AlsoSupport(TransportMode.Dma) + DMA-enabled derived board (1D-SCHEMA-BUG & 1B-Headroom)
    var irqMainDmaSupBoard = new IrqMainWithDmaSupportTestBoard();
    var dmaDerivedWithSup = new DmaDerivedWithSupportTestBoard();
    var irqMainOnlyProfile = HardwareProfile.From(irqMainDmaSupBoard);
    var dmaSupProfile = HardwareProfile.From(irqMainDmaSupBoard, [(dmaDerivedWithSup, "devicetree/derived/dma_derived.cs")]);

    string irqMainOnlyDir = Path.Combine(work.FullName, "irq-dma-sup-main-only");
    string dmaSupDir = Path.Combine(work.FullName, "irq-dma-sup");
    PlatformArtifacts.Write(irqMainOnlyDir, irqMainOnlyProfile);
    PlatformArtifacts.Write(dmaSupDir, dmaSupProfile);
    VerifyArtifactsAndDeterminism(dmaSupDir, dmaSupDir, dmaSupProfile, ["debug"]);

    Assert(FirmwareFingerprintEmitter.ComputeHex(irqMainOnlyProfile) == FirmwareFingerprintEmitter.ComputeHex(dmaSupProfile),
        "Firmware fingerprint must not depend on DerivedBoards (I39).");
    string irqMainOnlyFwC = File.ReadAllText(Path.Combine(irqMainOnlyDir, "generated", "typed", "typed_firmware.c"));
    string dmaSupFwC = File.ReadAllText(Path.Combine(dmaSupDir, "generated", "typed", "typed_firmware.c"));
    Assert(irqMainOnlyFwC == dmaSupFwC,
        "I39: typed_firmware.c must be byte-for-byte invariant to DerivedBoards.");
    string dmaSupDerivedChecksPath = Path.Combine(dmaSupDir, "generated", "typed", "derived_constants_check.c");
    Assert(File.Exists(dmaSupDerivedChecksPath),
        "DerivedBoards introducing extra numeric CIdents must emit derived_constants_check.c.");
    Assert(!File.Exists(Path.Combine(irqMainOnlyDir, "generated", "typed", "derived_constants_check.c")),
        "Main-only board without DerivedBoards must not emit derived_constants_check.c.");
    string dmaSupDerivedChecks = File.ReadAllText(dmaSupDerivedChecksPath);
    Assert(!dmaSupFwC.Contains("DMA_REQUEST_USART1_RX", StringComparison.Ordinal) &&
           !dmaSupFwC.Contains("DMA_REQUEST_USART1_TX", StringComparison.Ordinal) &&
           dmaSupDerivedChecks.Contains("Constant mismatch: DMA_REQUEST_USART1_RX", StringComparison.Ordinal) &&
           dmaSupDerivedChecks.Contains("Constant mismatch: DMA_REQUEST_USART1_TX", StringComparison.Ordinal),
        "DerivedBoards CIdent constants must be emitted only in derived_constants_check.c (never typed_firmware.c).");

    var realMainOnlyProfile = HardwareProfile.From(realProfile.MainBoard, mainSourceFile: "devicetree/board.cs");
    string realMainOnlyDir = Path.Combine(work.FullName, "real-main-only");
    PlatformArtifacts.Write(realMainOnlyDir, realMainOnlyProfile);
    string realMainOnlyFwC = File.ReadAllText(Path.Combine(realMainOnlyDir, "generated", "typed", "typed_firmware.c"));
    string realFwC = File.ReadAllText(Path.Combine(realDirA, "generated", "typed", "typed_firmware.c"));
    Assert(realMainOnlyFwC == realFwC,
        "I39: real H723 typed_firmware.c must be byte-for-byte invariant to board_b.cs.");
    string realDerivedChecks = File.ReadAllText(Path.Combine(realDirA, "generated", "typed", "derived_constants_check.c"));
    Assert(!realFwC.Contains("SPI4_BASE", StringComparison.Ordinal) &&
           !realFwC.Contains("SPI4_IRQn", StringComparison.Ordinal) &&
           !realFwC.Contains("DMA_REQUEST_SPI4_RX", StringComparison.Ordinal) &&
           !realFwC.Contains("DMA_REQUEST_SPI4_TX", StringComparison.Ordinal) &&
           !realFwC.Contains("LL_APB2_GRP1_PERIPH_SPI4", StringComparison.Ordinal) &&
           !realFwC.Contains("RCC_PERIPHCLK_SPI4", StringComparison.Ordinal) &&
           realDerivedChecks.Contains("Constant mismatch: DMA_REQUEST_SPI4_RX", StringComparison.Ordinal) &&
           realDerivedChecks.Contains("Constant mismatch: DMA_REQUEST_SPI4_TX", StringComparison.Ordinal) &&
           realDerivedChecks.Contains("Constant mismatch: LL_APB2_GRP1_PERIPH_SPI4", StringComparison.Ordinal) &&
           realDerivedChecks.Contains("Constant mismatch: RCC_PERIPHCLK_SPI4", StringComparison.Ordinal) &&
           realDerivedChecks.Contains("Constant mismatch: SPI4_IRQn", StringComparison.Ordinal) &&
           realDerivedChecks.Contains("Constant mismatch: SPI4_BASE", StringComparison.Ordinal) &&
           realFwC.Contains("Constant mismatch: SDMMC2_BASE", StringComparison.Ordinal) &&
           realFwC.Contains("Constant mismatch: LL_AHB2_GRP1_PERIPH_SDMMC2", StringComparison.Ordinal) &&
           realFwC.Contains("Constant mismatch: SDMMC2_IRQn", StringComparison.Ordinal) &&
           !realFwC.Contains("HAL constant mismatch:", StringComparison.Ordinal) &&
           !realFwC.Contains("g_os_block_devs", StringComparison.Ordinal) &&
           !realFwC.Contains("g_os_block_bounce_pool", StringComparison.Ordinal) &&
           realFwC.Contains(".dev_stride = (uint32_t)sizeof(os_block_dev)", StringComparison.Ordinal) &&
           realFwC.Contains(".posix_bridge_path = os_block_posix_bridge_path", StringComparison.Ordinal) &&
           realFwC.Contains(".posix_bridge_path = NULL", StringComparison.Ordinal) &&
           realFwC.Contains("OS_FIELD(stm32h7_sdmmc_driver_config_t, cd_pin, U32)", StringComparison.Ordinal) &&
           realFwC.Contains("OS_FIELD(stm32h7_sdmmc_driver_config_t, wp_pin, U32)", StringComparison.Ordinal) &&
           !realFwC.Contains(", cmd_pin,", StringComparison.Ordinal) &&
           !realFwC.Contains(", ck_pin,", StringComparison.Ordinal) &&
           !realFwC.Contains(", d0_pin,", StringComparison.Ordinal) &&
           !realFwC.Contains(", d1_pin,", StringComparison.Ordinal) &&
           !realFwC.Contains(", d7_pin,", StringComparison.Ordinal),
        "Real ics-stm32h723zg typed_firmware.c / derived_constants_check.c mismatch (I39, OS_FIELD macros, SDMMC2 & SPI4 checks).");
    Assert(dmaSupFwC.Contains("g_os_fields_prov_stm32h7_dma", StringComparison.Ordinal),
        "IrqMainWithDmaSupportBoard must emit g_os_fields_prov_stm32h7_dma decode table for stm32h7_dma provider.");
    Assert(dmaSupFwC.Contains("g_os_fields_type_os_family_dma_caps", StringComparison.Ordinal),
        "ADR-005 typed_firmware.c must emit os_family_dma_caps decode table.");
    Assert(!dmaSupFwC.Contains(".symbol = \"stm32h7_dma\",\n    .provider = &stm32h7_dma.base,\n    .cfg_fields = NULL", StringComparison.Ordinal),
        "stm32h7_dma provider must emit non-NULL cfg_fields.");
    Assert(!dmaSupFwC.Contains("g_os_uart_devs", StringComparison.Ordinal) &&
           !dmaSupFwC.Contains("g_os_uart_rx_pool", StringComparison.Ordinal) &&
           dmaSupFwC.Contains(".dev_stride = (uint32_t)sizeof(os_uart_dev)", StringComparison.Ordinal) &&
           !dmaSupFwC.Contains("dma_nc_", StringComparison.Ordinal),
        "typed_firmware.c must register UART dynamically without static pools or .bss.dma_nc_* sections.");

    string multiFwC = File.ReadAllText(Path.Combine(multiDirA, "generated", "typed", "typed_firmware.c"));
    Assert(!multiFwC.Contains("g_os_uart_devs", StringComparison.Ordinal) &&
           !multiFwC.Contains("g_os_uart_rx_pool", StringComparison.Ordinal) &&
           multiFwC.Contains(".dev_stride = (uint32_t)sizeof(os_uart_dev)", StringComparison.Ordinal) &&
           multiFwC.Contains("g_os_fields_type_os_family_dma_caps", StringComparison.Ordinal) &&
           !multiFwC.Contains("dma_nc_", StringComparison.Ordinal),
        "MultiInstanceUartTestBoard must register UART dynamically with zero static pools or dma_nc_ sections.");

    // 2c. ADR-005 §3.1: DriverRef SupportsPoll / SupportsIrq / SupportsDma included in firmware fingerprint & enforced on AlsoSupport
    {
        var capAllProfile = HardwareProfile.From(new DriverCapFingerprintTestBoard(supportsPoll: true, supportsIrq: true, supportsDma: true));
        var capNoPollProfile = HardwareProfile.From(new DriverCapFingerprintTestBoard(supportsPoll: false, supportsIrq: true, supportsDma: true));
        var capDmaOnlyProfile = HardwareProfile.From(new DriverCapFingerprintTestBoard(supportsPoll: false, supportsIrq: false, supportsDma: true));
        Assert(FirmwareFingerprintEmitter.ComputeHex(capAllProfile) != FirmwareFingerprintEmitter.ComputeHex(capNoPollProfile) &&
               FirmwareFingerprintEmitter.ComputeHex(capNoPollProfile) != FirmwareFingerprintEmitter.ComputeHex(capDmaOnlyProfile) &&
               FirmwareFingerprintEmitter.ComputeHex(capAllProfile) != FirmwareFingerprintEmitter.ComputeHex(capDmaOnlyProfile),
            "ADR-005 DriverRef(SupportsPoll/SupportsIrq/SupportsDma) change must alter firmware fingerprint.");

        bool badAlsoRejected = false;
        try
        {
            _ = HardwareProfile.From(new CpuOnlyDriverBadDmaAlsoSupportTestBoard());
        }
        catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_CONFIG_MISSING", StringComparison.Ordinal))
        {
            badAlsoRejected = true;
        }
        Assert(badAlsoRejected, "AlsoSupport requesting TransportMode.Dma on a SupportsDma=false driver must fail OSCFG_CONFIG_MISSING.");
    }

    // 2d. Pure Poll + TX-only fixture: zero g_os_uart_rx_pool allocation, zero IRQ/DMA resources, compiles cleanly with arm-none-eabi-gcc
    var pollOnlyProfile = HardwareProfile.From(new PurePollAndTxOnlyTestBoard());
    string pollOnlyDir = Path.Combine(work.FullName, "poll-only");
    PlatformArtifacts.Write(pollOnlyDir, pollOnlyProfile);
    string pollOnlyFwC = File.ReadAllText(Path.Combine(pollOnlyDir, "generated", "typed", "typed_firmware.c"));
    Assert(!pollOnlyProfile.RequiresDma &&
           !pollOnlyFwC.Contains("g_os_uart_rx_pool", StringComparison.Ordinal) &&
           pollOnlyFwC.Contains("OS_TRANSPORT_POLL", StringComparison.Ordinal) &&
           pollOnlyFwC.Contains("OS_UART_RX_DISABLED", StringComparison.Ordinal),
        "PurePollAndTxOnlyTestBoard must not require OS_DMA or emit g_os_uart_rx_pool, and must emit OS_TRANSPORT_POLL / OS_UART_RX_DISABLED.");

    // 3. §8.1 Test 2 Positive: arm-none-eabi-gcc -Wall -Wextra -Werror on all 4 fixtures + consumer TU
    CompileWithArmGcc(armGcc, repoRoot, realHeaderRoot, realDirA, Path.Combine(work.FullName, "obj-real.o"));
    CompileWithArmGcc(armGcc, repoRoot, realHeaderRoot, multiDirA, Path.Combine(work.FullName, "obj-multi.o"));
    CompileWithArmGcc(armGcc, repoRoot, realHeaderRoot, dmaSupDir, Path.Combine(work.FullName, "obj-dma-sup.o"));
    CompileWithArmGcc(armGcc, repoRoot, realHeaderRoot, pollOnlyDir, Path.Combine(work.FullName, "obj-poll-only.o"));
    CompileConsumerWithArmGcc(armGcc, repoRoot, realHeaderRoot, multiDirA, work.FullName);
    CompileRealBoardBlockConsumerWithArmGcc(armGcc, repoRoot, realHeaderRoot, realDirA, work.FullName);

    // 3b. Emitter v3 P2 #8 & P3 #17: 0-resource device board (-Wpedantic, zero [0u]) + standalone firmware_fingerprint.h
    {
        var zeroResProfile = HardwareProfile.From(new ZeroResourceDeviceTestBoard());
        string zeroResDir = Path.Combine(work.FullName, "zero-res");
        PlatformArtifacts.Write(zeroResDir, zeroResProfile);
        string zeroResFwC = File.ReadAllText(Path.Combine(zeroResDir, "generated", "typed", "typed_firmware.c"));
        Assert(!zeroResFwC.Contains("[0u]", StringComparison.Ordinal) &&
               !zeroResFwC.Contains("g_os_device_descs", StringComparison.Ordinal) &&
               zeroResFwC.Contains("g_os_platform_boot_desc", StringComparison.Ordinal),
            $"0-resource board must emit zero '[0u]' arrays and zero static device pools:\n{zeroResFwC}");
        string zeroResC = Path.Combine(zeroResDir, "generated", "typed", "typed_firmware.c");
        string zeroResO = Path.Combine(work.FullName, "obj-zero-res.o");
        var (zrRc, zrOut, zrErr) = RunArmGccCompile(armGcc, repoRoot, realHeaderRoot, zeroResDir, zeroResC, zeroResO, pedantic: true);
        Assert(zrRc == 0 && string.IsNullOrWhiteSpace(zrErr),
            $"0-resource board typed_firmware.c failed -Wpedantic compile (rc={zrRc}):\n{zrOut}\n{zrErr}");

        string fpOnlyC = Path.Combine(work.FullName, "fp_standalone.c");
        File.WriteAllText(fpOnlyC,
            "#include <generated/typed/firmware_fingerprint.h>\n" +
            "const unsigned char g_fp_check[OS_FIRMWARE_FINGERPRINT_BYTES] = OS_FIRMWARE_FINGERPRINT_INIT;\n",
            new UTF8Encoding(false));
        var (fpRc, fpOut, fpErr) = RunArmGccCompile(armGcc, repoRoot, realHeaderRoot, realDirA, fpOnlyC, Path.Combine(work.FullName, "fp_standalone.o"), pedantic: true);
        Assert(fpRc == 0 && string.IsNullOrWhiteSpace(fpErr),
            $"Standalone firmware_fingerprint.h without <stdint.h> failed -Wpedantic compile (rc={fpRc}):\n{fpOut}\n{fpErr}");
    }

    // 4. §8.1 Test 2 Negative: deleted-field compilation failures (Gate 4)
    VerifyNegativeDeletedField(
        armGcc, repoRoot, realHeaderRoot, realDirA, work.FullName, "neg9-sdmmc-drv-field",
        Path.Combine("arch", "chip", "stm32h7_sdmmc.h"),
        "  stm32h7_pin_spec cd_pin;              /* STM32H7_PIN_SPEC_NONE when absent */\n",
        "cd_pin");
    VerifyNegativeDeletedField(
        armGcc, repoRoot, realHeaderRoot, realDirA, work.FullName, "neg10-block-fam-field",
        Path.Combine("nuttx", "typed", "backend", "block.h"),
        "  const char        *vfs_path;      /* 如 \"/dev/sd0\"；不导出 VFS 块节点时为 \"\" */\n",
        "vfs_path");
    VerifyNegativeDeletedField(
        armGcc, repoRoot, realHeaderRoot, multiDirA, work.FullName, "neg1-drv-field",
        Path.Combine("arch", "chip", "stm32h7_uart.h"),
        "  bool enable_fifo;\n",
        "enable_fifo");
    VerifyNegativeDeletedField(
        armGcc, repoRoot, realHeaderRoot, multiDirA, work.FullName, "neg2-fam-field",
        Path.Combine("nuttx", "typed", "backend", "uart.h"),
        "  uint32_t max_packet_bytes;\n",
        "max_packet_bytes");
    VerifyNegativeDeletedField(
        armGcc, repoRoot, realHeaderRoot, multiDirA, work.FullName, "neg3-nested-line-field",
        Path.Combine("nuttx", "typed", "uart.h"),
        "  uint8_t stop_half_bits;\n",
        "stop_half_bits");
    VerifyNegativeDeletedField(
        armGcc, repoRoot, realHeaderRoot, multiDirA, work.FullName, "neg4-prov-field",
        Path.Combine("arch", "chip", "stm32h7_irq.h"),
        "  uint8_t priority;\n",
        "priority");
    VerifyNegativeDeletedField(
        armGcc, repoRoot, realHeaderRoot, dmaSupDir, work.FullName, "neg5-dma-route-field",
        Path.Combine("arch", "chip", "stm32h7_dma.h"),
        "  uint32_t  request;\n",
        "request");
    VerifyNegativeDeletedField(
        armGcc, repoRoot, realHeaderRoot, multiDirA, work.FullName, "neg6-dma-caps-field",
        Path.Combine("nuttx", "typed", "dma.h"),
        "  uint32_t tx_max_step_bytes;\n",
        "tx_max_step_bytes");
    VerifyNegativeDeletedField(
        armGcc, repoRoot, realHeaderRoot, multiDirA, work.FullName, "neg7-clock-cfg-field",
        Path.Combine("arch", "chip", "stm32h7_clock.h"),
        "  uint32_t pll1_n;\n",
        "pll1_n");
    VerifyNegativeDeletedField(
        armGcc, repoRoot, realHeaderRoot, multiDirA, work.FullName, "neg8-early-uart-field",
        Path.Combine("arch", "chip", "stm32h7_uart_early.h"),
        "  uint32_t baudrate;\n",
        "baudrate");

    // 4a-extra. §6.1 / §8.3: Direct inclusion of <nuttx/typed/backend/*_storage.h> outside generated/family code MUST fail compile!
    {
        string badStorageC = Path.Combine(work.FullName, "illegal_storage_include.c");
        string badStorageO = Path.Combine(work.FullName, "illegal_storage_include.o");
        File.WriteAllText(badStorageC, "#include <nuttx/typed/backend/uart_storage.h>\nint illegal_probe(void) { return 0; }\n");
        var badRes = RunArmGccCompile(armGcc, repoRoot, Path.Combine(repoRoot, "nuttx", "include"), realDirA, badStorageC, badStorageO);
        Assert(badRes.ExitCode != 0 && badRes.Stderr.Contains("may only be included by generated firmware code", StringComparison.Ordinal),
            "Expected direct inclusion of <nuttx/typed/backend/uart_storage.h> to fail compilation.");

        string badBlkStorageC = Path.Combine(work.FullName, "illegal_block_storage_include.c");
        string badBlkStorageO = Path.Combine(work.FullName, "illegal_block_storage_include.o");
        File.WriteAllText(badBlkStorageC, "#include <nuttx/typed/backend/block_storage.h>\nint illegal_blk_probe(void) { return 0; }\n");
        var badBlkRes = RunArmGccCompile(armGcc, repoRoot, Path.Combine(repoRoot, "nuttx", "include"), realDirA, badBlkStorageC, badBlkStorageO);
        Assert(badBlkRes.ExitCode != 0 && badBlkRes.Stderr.Contains("may only be included by generated firmware code", StringComparison.Ordinal),
            "Expected direct inclusion of <nuttx/typed/backend/block_storage.h> to fail compilation.");
    }

    // 4b. FirmwareLayoutEmitter linker checks (arm-none-eabi-ld): _eronly fallback + .data/.ramfunc flash LMA overlap
    VerifyFirmwareLayoutLinkerChecks(armLd, armGcc, Path.Combine(realDirA, "generated", "typed", "firmware_layout.ld"), work.FullName);

    // 5. §8.1 Test 3: Real NuttXDtbEmitter standard FDT roundtrip + HEX + malformed rejections
    VerifyDtbAndHexRoundtrip(realProfile, realProfile.MainPlatform, Path.Combine(realDirA, "generated", "typed", "board.dtb"), Path.Combine(realDirA, "generated", "typed", "board-dtb.hex"), Path.Combine(realDirA, "generated", "typed", "firmware_fingerprint.h"), cliDll, roundtripExe);
    VerifyDtbAndHexRoundtrip(multiProfile, multiProfile.MainPlatform, Path.Combine(multiDirA, "generated", "typed", "board.dtb"), Path.Combine(multiDirA, "generated", "typed", "board-dtb.hex"), Path.Combine(multiDirA, "generated", "typed", "firmware_fingerprint.h"), cliDll, roundtripExe);
    VerifyDtbAndHexRoundtrip(multiProfile, multiProfile.DerivedBoards[0].Platform, Path.Combine(multiDirA, "generated", "typed", "multi-uart-derived.dtb"), Path.Combine(multiDirA, "generated", "typed", "multi-uart-derived-dtb.hex"), Path.Combine(multiDirA, "generated", "typed", "firmware_fingerprint.h"), cliDll, roundtripExe);
    VerifyDtbAndHexRoundtrip(dmaSupProfile, dmaSupProfile.MainPlatform, Path.Combine(dmaSupDir, "generated", "typed", "board.dtb"), Path.Combine(dmaSupDir, "generated", "typed", "board-dtb.hex"), Path.Combine(dmaSupDir, "generated", "typed", "firmware_fingerprint.h"), cliDll, roundtripExe);
    VerifyDtbAndHexRoundtrip(dmaSupProfile, dmaSupProfile.DerivedBoards[0].Platform, Path.Combine(dmaSupDir, "generated", "typed", "dma-derived-ok.dtb"), Path.Combine(dmaSupDir, "generated", "typed", "dma-derived-ok-dtb.hex"), Path.Combine(dmaSupDir, "generated", "typed", "firmware_fingerprint.h"), cliDll, roundtripExe);

    VerifyMalformedDtbRejections(Path.Combine(realDirA, "generated", "typed", "board.dtb"), work.FullName, cliDll, roundtripExe);

    Console.WriteLine("All TypedFirmwareCompileChecks (§8.1 Tests 2 & 3) passed.");
    return 0;
}
finally
{
    work.Delete(recursive: true);
}

static void Assert(bool condition, string message)
{
    if (!condition)
        throw new InvalidOperationException("Assertion failed: " + message);
}

static string ResolveRepoRoot(string[] argv)
{
    for (int i = 0; i < argv.Length; i++)
    {
        if (!argv[i].StartsWith("--", StringComparison.Ordinal) &&
            Directory.Exists(Path.Combine(argv[i], "modules")) &&
            Directory.Exists(Path.Combine(argv[i], "nuttx")))
        {
            return Path.GetFullPath(argv[i]);
        }
    }

    string candidate = Path.GetFullPath(Path.Combine(AppContext.BaseDirectory, "..", "..", "..", "..", ".."));
    if (Directory.Exists(Path.Combine(candidate, "modules")) && Directory.Exists(Path.Combine(candidate, "nuttx")))
        return candidate;

    candidate = Directory.GetCurrentDirectory();
    if (Directory.Exists(Path.Combine(candidate, "modules")) && Directory.Exists(Path.Combine(candidate, "nuttx")))
        return candidate;

    throw new DirectoryNotFoundException("Could not locate repository root containing 'nuttx' and 'modules'.");
}

static string? ReadArgOption(string[] argv, string name)
{
    for (int i = 0; i + 1 < argv.Length; i++)
    {
        if (string.Equals(argv[i], name, StringComparison.Ordinal))
            return Path.GetFullPath(argv[i + 1]);
    }
    return null;
}

static string RequireTool(string toolName)
{
    var psi = new ProcessStartInfo(toolName, "--version")
    {
        RedirectStandardOutput = true,
        RedirectStandardError = true,
        UseShellExecute = false
    };
    using var proc = Process.Start(psi) ?? throw new InvalidOperationException($"Required tool '{toolName}' not found on PATH.");
    proc.WaitForExit();
    if (proc.ExitCode != 0)
        throw new InvalidOperationException($"Required tool '{toolName}' failed --version check.");
    return toolName;
}

static void VerifyArtifactsAndDeterminism(
    string dirA,
    string dirB,
    HardwareProfile profile,
    IReadOnlyList<string> expectedSnakeAliases)
{
    string genA = Path.Combine(dirA, "generated", "typed");
    string genB = Path.Combine(dirB, "generated", "typed");

    var expectedFiles = new List<string>
    {
        "board-dtb.hex",
        "board.dtb",
        "default_dtb.c",
        "devices.h",
        "firmware_fingerprint.h",
        "firmware_layout.ld",
        "firmware_memory.ld",
        "onchip_heap_spec.json",
        "typed_firmware.c"
    };
    if (DerivedConstantsCheckEmitter.Emit(profile) is not null)
        expectedFiles.Add("derived_constants_check.c");
    foreach (var derived in profile.DerivedBoards)
    {
        string stem = derived.Platform.BoardName;
        expectedFiles.Add(stem + ".dtb");
        expectedFiles.Add(stem + "-dtb.hex");
    }
    expectedFiles.Sort(StringComparer.Ordinal);

    string[] actualA = Directory.GetFiles(genA).Select(Path.GetFileName).OrderBy(n => n, StringComparer.Ordinal).ToArray()!;
    string[] actualB = Directory.GetFiles(genB).Select(Path.GetFileName).OrderBy(n => n, StringComparer.Ordinal).ToArray()!;
    Assert(actualA.SequenceEqual(expectedFiles, StringComparer.Ordinal),
        $"Emitted files mismatch. Expected [{string.Join(", ", expectedFiles)}], got [{string.Join(", ", actualA)}].");
    Assert(actualB.SequenceEqual(expectedFiles, StringComparer.Ordinal),
        "Second emission file list differs.");

    foreach (string name in expectedFiles)
    {
        byte[] bytesA = File.ReadAllBytes(Path.Combine(genA, name));
        byte[] bytesB = File.ReadAllBytes(Path.Combine(genB, name));
        Assert(bytesA.SequenceEqual(bytesB), $"Non-deterministic artifact '{name}'.");
        if (!name.EndsWith(".dtb", StringComparison.Ordinal))
        {
            string text = Encoding.UTF8.GetString(bytesA);
            Assert(!text.Contains('\r'), $"Generated text file '{name}' must use LF-only line endings.");
        }
    }

    string fwC = File.ReadAllText(Path.Combine(genA, "typed_firmware.c"));
    Assert(!fwC.Contains("return ", StringComparison.Ordinal), "typed_firmware.c must contain zero function bodies.");
    Assert(!fwC.Contains("#include \"../", StringComparison.Ordinal) && !fwC.Contains("#include <../", StringComparison.Ordinal),
        "typed_firmware.c must not use parent-relative includes.");

    string devicesH = File.ReadAllText(Path.Combine(genA, "devices.h"));
    foreach (string snake in expectedSnakeAliases)
    {
        string upper = snake.ToUpperInvariant();
        Assert(devicesH.Contains($"g_os_alias_{snake};", StringComparison.Ordinal), $"devices.h missing g_os_alias_{snake}");
        Assert(devicesH.Contains($"#define OS_ALIAS_{upper} (&g_os_alias_{snake})", StringComparison.Ordinal),
            $"devices.h missing OS_ALIAS_{upper}");
    }

    string fpH = File.ReadAllText(Path.Combine(genA, "firmware_fingerprint.h"));
    Assert(fpH.Contains("OS_DTB_FORMAT_VERSION 2u", StringComparison.Ordinal), "Missing OS_DTB_FORMAT_VERSION.");
    Assert(fpH.Contains("#define OS_FIRMWARE_FINGERPRINT_BYTES 32u", StringComparison.Ordinal), "Missing OS_FIRMWARE_FINGERPRINT_BYTES.");
    Assert(fpH.Contains("#define OS_FIRMWARE_FINGERPRINT_HEX \"", StringComparison.Ordinal), "Missing OS_FIRMWARE_FINGERPRINT_HEX.");

    string ld = File.ReadAllText(Path.Combine(genA, "firmware_layout.ld"));
    Assert(ld.Contains("__os_dtb_start", StringComparison.Ordinal) &&
           ld.Contains("__os_dtb_size", StringComparison.Ordinal) &&
           ld.Contains("__os_dtb_end", StringComparison.Ordinal) &&
           ld.Contains("0x080e0000", StringComparison.OrdinalIgnoreCase),
        "firmware_layout.ld missing expected symbols.");
}

static (int ExitCode, string Stdout, string Stderr) RunArmGccCompile(
    string armGcc,
    string repoRoot,
    string v2IncludeDir,
    string outDir,
    string cFile,
    string objFile,
    bool pedantic = false)
{
    string halInc = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "hal", "STM32H7xx_HAL_Driver", "Inc");
    string cmsisCore = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "hal", "CMSIS", "Core", "Include");
    string cmsisDev = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "hal", "CMSIS", "Device", "ST", "STM32H7xx", "Include");

    var ccArgs = new List<string>
    {
        "-c",
        "-mcpu=cortex-m7",
        "-mthumb",
        "-fno-short-enums",
        "-std=c11",
        "-Wall",
        "-Wextra",
        "-Werror"
    };
    if (pedantic)
        ccArgs.Add("-Wpedantic");
    ccArgs.AddRange([
        "-DUSE_HAL_DRIVER",
        "-DSTM32H723xx",
        "-DCONFIG_STM32H7_I2C=1",
        "-DCONFIG_STM32H7_USB_DEVICE=1",
        "-DCONFIG_STM32H7_FMC_SDRAM=1",
        "-DCONFIG_STM32H7_ADC=1",
        "-DCONFIG_STM32H7_ADC_STREAM=1",
        "-DCONFIG_STM32H7_FDCAN=1",
        "-DCONFIG_STM32H7_ETH=1",
        "-DCONFIG_STM32H7_OSPI_FLASH=1",
        "-DCONFIG_STM32H7_RNG=1",
        "-DCONFIG_STM32H7_DAC=1",
        "-DCONFIG_STM32H7_TIMER=1",
        "-I", v2IncludeDir,
        "-I", outDir,
        "-I", halInc,
        "-I", cmsisCore,
        "-I", cmsisDev,
        cFile,
        "-o", objFile
    ]);
    return RunProcess(armGcc, ccArgs);
}

static void CompileWithArmGcc(string armGcc, string repoRoot, string v2IncludeDir, string outDir, string objFile)
{
    string genDir = Path.Combine(outDir, "generated", "typed");
    string cFile = Path.Combine(genDir, "typed_firmware.c");
    var (rc, stdout, stderr) = RunArmGccCompile(armGcc, repoRoot, v2IncludeDir, outDir, cFile, objFile);
    Assert(rc == 0 && string.IsNullOrWhiteSpace(stderr),
        $"arm-none-eabi-gcc failed for {cFile} (rc={rc}):\n{stdout}\n{stderr}");

    string dtbCFile = Path.Combine(genDir, "default_dtb.c");
    string dtbObj = objFile + ".default_dtb.o";
    var (dtbRc, dtbOut, dtbErr) = RunArmGccCompile(armGcc, repoRoot, v2IncludeDir, outDir, dtbCFile, dtbObj, pedantic: true);
    Assert(dtbRc == 0 && string.IsNullOrWhiteSpace(dtbErr),
        $"arm-none-eabi-gcc -Wpedantic failed for {dtbCFile} (rc={dtbRc}):\n{dtbOut}\n{dtbErr}");

    string derivedCheckC = Path.Combine(genDir, "derived_constants_check.c");
    if (File.Exists(derivedCheckC))
    {
        string derivedObj = objFile + ".derived_check.o";
        var (dcRc, dcOut, dcErr) = RunArmGccCompile(armGcc, repoRoot, v2IncludeDir, outDir, derivedCheckC, derivedObj, pedantic: true);
        Assert(dcRc == 0 && string.IsNullOrWhiteSpace(dcErr),
            $"arm-none-eabi-gcc -Wpedantic failed for {derivedCheckC} (rc={dcRc}):\n{dcOut}\n{dcErr}");
    }
}

static void CompileConsumerWithArmGcc(string armGcc, string repoRoot, string v2IncludeDir, string outDir, string workDir)
{
    string consumerC = Path.Combine(workDir, "consumer.c");
    File.WriteAllText(consumerC, """
        #include <generated/typed/devices.h>
        #include <generated/typed/firmware_fingerprint.h>
        #include <nuttx/typed/platform.h>

        const void *test_refs(void);
        const void *test_refs(void)
        {
          (void)OS_DTB_FORMAT_VERSION;
          (void)OS_FIRMWARE_FINGERPRINT_HEX;
          (void)OS_ALIAS_DEBUG;
          (void)OS_ALIAS_MODBUS;
          (void)OS_ALIAS_AUX_LINK;
          (void)OS_ALIAS_SPARE_UART;
          return &g_os_platform_boot_desc;
        }
        """, new UTF8Encoding(false));

    string consumerO = Path.Combine(workDir, "consumer.o");
    var (rc, stdout, stderr) = RunArmGccCompile(armGcc, repoRoot, v2IncludeDir, outDir, consumerC, consumerO);
    Assert(rc == 0 && string.IsNullOrWhiteSpace(stderr),
        $"arm-none-eabi-gcc failed for consumer.c (rc={rc}):\n{stdout}\n{stderr}");
}

static void CompileRealBoardBlockConsumerWithArmGcc(string armGcc, string repoRoot, string v2IncludeDir, string outDir, string workDir)
{
    string consumerC = Path.Combine(workDir, "consumer_block.c");
    File.WriteAllText(consumerC, """
        #include <generated/typed/devices.h>
        #include <generated/typed/firmware_fingerprint.h>
        #include <nuttx/typed/block.h>
        #include <nuttx/typed/backend/block.h>
        #include <nuttx/typed/backend/sdmmc.h>
        #include <nuttx/typed/platform.h>

        const void *test_block_refs(os_sdmmc_slot_caps *caps, os_block_backend_ops *ops);
        const void *test_block_refs(os_sdmmc_slot_caps *caps, os_block_backend_ops *ops)
        {
          os_block blk = { 0u };
          (void)blk;
          (void)OS_ALIAS_DEBUG;
          (void)OS_ALIAS_MODBUS;
          (void)OS_ALIAS_SDCARD;
          (void)OS_ALIAS_STORAGE;
          if (caps != (os_sdmmc_slot_caps *)0)
            {
              caps->has_card_detect_irq = false;
            }
          if (ops != (os_block_backend_ops *)0)
            {
              ops->clear_abort = 0;
            }
          return &g_os_platform_boot_desc;
        }
        """, new UTF8Encoding(false));

    string consumerO = Path.Combine(workDir, "consumer_block.o");
    var (rc, stdout, stderr) = RunArmGccCompile(armGcc, repoRoot, v2IncludeDir, outDir, consumerC, consumerO);
    Assert(rc == 0 && string.IsNullOrWhiteSpace(stderr),
        $"arm-none-eabi-gcc failed for consumer_block.c (rc={rc}):\n{stdout}\n{stderr}");
}

static string StageRealHeaders(string repoRoot, string dstDir)
{
    Directory.CreateDirectory(dstDir);
    Directory.CreateDirectory(Path.Combine(dstDir, "nuttx"));
    File.WriteAllText(
        Path.Combine(dstDir, "nuttx", "config.h"),
        "#ifndef __INCLUDE_NUTTX_CONFIG_H\n#define __INCLUDE_NUTTX_CONFIG_H\n#endif\n",
        new UTF8Encoding(false));
    CopyDirectory(
        Path.Combine(repoRoot, "nuttx", "include", "nuttx", "typed"),
        Path.Combine(dstDir, "nuttx", "typed"));
    CopyDirectory(
        Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "native", "include"),
        Path.Combine(dstDir, "arch", "chip"));
    string w25Inc = Path.Combine(repoRoot, "modules", "Memory", "devices", "w25qxx", "native", "include");
    if (Directory.Exists(w25Inc))
        CopyDirectory(w25Inc, dstDir);
    string yt8512hInc = Path.Combine(repoRoot, "modules", "Network", "devices", "yt8512h", "native", "include");
    if (Directory.Exists(yt8512hInc))
        CopyDirectory(yt8512hInc, dstDir);
    File.Copy(
        Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "native", "chip", "stm32h7xx_hal_conf.h"),
        Path.Combine(dstDir, "stm32h7xx_hal_conf.h"),
        overwrite: true);
    return dstDir;
}

static void VerifyNegativeDeletedField(
    string armGcc,
    string repoRoot,
    string srcV2,
    string outDir,
    string workDir,
    string caseName,
    string relativeHeaderPath,
    string lineToDelete,
    string expectedFieldMention)
{
    string dstV2 = Path.Combine(workDir, caseName);
    CopyDirectory(srcV2, dstV2);

    string targetHeader = Path.Combine(dstV2, relativeHeaderPath);
    string content = File.ReadAllText(targetHeader).Replace("\r\n", "\n");
    Assert(content.Contains(lineToDelete, StringComparison.Ordinal),
        $"Expected line '{lineToDelete.Trim()}' not found in {targetHeader}.");
    File.WriteAllText(targetHeader, content.Replace(lineToDelete, string.Empty, StringComparison.Ordinal), new UTF8Encoding(false));

    string cFile = Path.Combine(outDir, "generated", "typed", "typed_firmware.c");
    string objFile = Path.Combine(workDir, caseName + ".o");
    var (rc, stdout, stderr) = RunArmGccCompile(armGcc, repoRoot, dstV2, outDir, cFile, objFile);
    string combined = stdout + "\n" + stderr;
    Assert(rc != 0, $"Negative test '{caseName}' unexpectedly compiled with deleted field '{expectedFieldMention}'.");
    Assert(combined.Contains(expectedFieldMention, StringComparison.Ordinal),
        $"Negative test '{caseName}' failed compilation, but diagnostic did not mention '{expectedFieldMention}':\n{combined}");
}

static void VerifyDtbAndHexRoundtrip(
    HardwareProfile profile,
    IPlatform platform,
    string dtbPath,
    string hexPath,
    string fpHeaderPath,
    string cliDll,
    string roundtripExe)
{
    byte[] dtbBytes = File.ReadAllBytes(dtbPath);
    string hexText = File.ReadAllText(hexPath);
    Assert(!hexText.Contains('\r'), $"HEX file '{hexPath}' must use LF only.");
    Assert(hexText.EndsWith(":00000001FF\n", StringComparison.Ordinal), $"HEX file '{hexPath}' missing EOF.");
    Assert(hexText.Contains(":02000004080E", StringComparison.Ordinal), $"HEX file '{hexPath}' missing 0x080E ELA record.");
    byte[] hexDecoded = ParseIntelHex(hexText, (uint)profile.MainBoard.Firmware.Dtb.Address, dtbBytes.Length);
    Assert(hexDecoded.SequenceEqual(dtbBytes), $"HEX payload mismatch for '{hexPath}'.");

    string fpHeaderText = File.ReadAllText(fpHeaderPath);
    var fpMatch = Regex.Match(fpHeaderText, "#define OS_FIRMWARE_FINGERPRINT_HEX \"([0-9a-f]{64})\"");
    Assert(fpMatch.Success, "Failed to parse OS_FIRMWARE_FINGERPRINT_HEX from firmware_fingerprint.h.");
    string expectedFpHex = fpMatch.Groups[1].Value;
    Assert(expectedFpHex != new string('0', 64), "Firmware fingerprint must not be all zeros.");

    var (cliRc, cliOut, cliErr) = RunProcess("dotnet", [cliDll, "decode-dtb", dtbPath]);
    Assert(cliRc == 0, $"csconfig decode-dtb failed (rc={cliRc}): {cliErr}");
    var (cRc, cOut, cErr) = RunProcess(roundtripExe, [dtbPath]);
    Assert(cRc == 0, $"typed_dtb_roundtrip failed (rc={cRc}): {cErr}");

    using var csDoc = JsonDocument.Parse(cliOut);
    using var cDoc = JsonDocument.Parse(cOut);
    var csRoot = csDoc.RootElement;
    var cRoot = cDoc.RootElement;

    Assert(BinaryPrimitives.ReadUInt32BigEndian(dtbBytes.AsSpan(0, 4)) == PlatformDtbWriter.FdtMagic,
        $"'{dtbPath}' must begin with standard FDT magic 0xd00dfeed at byte 0.");
    Assert(!csRoot.TryGetProperty("earlyHeader", out _) && !cRoot.TryGetProperty("earlyHeader", out _),
        "Decoded DTB JSON must not contain earlyHeader.");

    var csHdr = csRoot.GetProperty("header");
    var cHdr = cRoot.GetProperty("header");
    foreach (string field in new[] { "magic", "totalSize", "version", "lastCompVersion", "offDtStruct", "sizeDtStruct", "offDtStrings", "sizeDtStrings", "offMemRsvmap" })
    {
        Assert(csHdr.GetProperty(field).ToString() == cHdr.GetProperty(field).ToString(),
            $"FDT header field '{field}' mismatch.");
    }

    var csRootProps = csRoot.GetProperty("root").GetProperty("properties");
    var cRootProps = cRoot.GetProperty("root").GetProperty("properties");
    Assert(!csRootProps.TryGetProperty("clock-config", out _) && !csRootProps.TryGetProperty("system-clock-hz", out _),
        "Standard FDT must not embed clock-config or system-clock-hz.");
    Assert(csRootProps.GetProperty("firmware-fingerprint").GetProperty("hex").GetString() == expectedFpHex &&
           cRootProps.GetProperty("firmware-fingerprint").GetProperty("hex").GetString() == expectedFpHex,
        "root.firmware-fingerprint mismatch against firmware_fingerprint.h.");
    Assert(csRootProps.GetProperty("crc32").GetProperty("value").GetUInt32() ==
           cRootProps.GetProperty("crc32").GetProperty("u32").GetUInt32(),
        "root.crc32 parity failed.");

    AssertNodeTreeParity(csRoot.GetProperty("root"), cRoot.GetProperty("root"));

    var cNodes = cRoot.GetProperty("root").GetProperty("nodes");
    if (!string.IsNullOrWhiteSpace(platform.Chosen.Console))
    {
        Assert(cNodes.GetProperty("chosen").GetProperty("properties").GetProperty("console").GetProperty("string").GetString() == platform.Chosen.Console,
            "chosen.console mismatch.");
    }
    var cAliases = cNodes.GetProperty("aliases").GetProperty("properties");
    foreach (var (alias, target) in platform.Aliases.Pairs)
        Assert(cAliases.GetProperty(alias).GetProperty("string").GetString() == target, $"Alias '{alias}' mismatch.");
    var cDevices = cNodes.GetProperty("devices").GetProperty("nodes");
    Assert(cNodes.GetProperty("devices").GetProperty("properties").GetProperty("count").GetProperty("u32").GetUInt32() == (uint)platform.Devices.Count,
        "devices.count mismatch.");
    foreach (var dev in platform.Devices)
        Assert(cDevices.TryGetProperty(dev.Name, out _), $"Missing device '{dev.Name}' in C decoded FDT.");
}

static void VerifyMalformedDtbRejections(string validDtbPath, string workDir, string cliDll, string roundtripExe)
{
    byte[] valid = File.ReadAllBytes(validDtbPath);
    byte[] badCrc = (byte[])valid.Clone();
    badCrc[^1] ^= 0x5A;
    byte[] truncated = valid[..128];

    foreach (var (label, bytes) in new[] { ("bad-crc", badCrc), ("truncated", truncated) })
    {
        string path = Path.Combine(workDir, $"malformed-{label}.dtb");
        File.WriteAllBytes(path, bytes);
        var (cliRc, _, _) = RunProcess("dotnet", [cliDll, "decode-dtb", path]);
        Assert(cliRc != 0, $"csconfig decode-dtb must reject {label}.");
        var (cRc, _, _) = RunProcess(roundtripExe, [path]);
        Assert(cRc != 0, $"typed_dtb_roundtrip must reject {label}.");
    }
}

static void AssertNodeTreeParity(JsonElement csNode, JsonElement cNode)
{
    Assert(csNode.GetProperty("name").GetString() == cNode.GetProperty("name").GetString(), "Node name parity failed.");
    Assert(csNode.GetProperty("path").GetString() == cNode.GetProperty("path").GetString(), "Node path parity failed.");

    var csProps = csNode.GetProperty("properties").EnumerateObject().ToDictionary(p => p.Name, p => p.Value, StringComparer.Ordinal);
    var cProps = cNode.GetProperty("properties").EnumerateObject().ToDictionary(p => p.Name, p => p.Value, StringComparer.Ordinal);
    Assert(csProps.Keys.OrderBy(k => k, StringComparer.Ordinal).SequenceEqual(cProps.Keys.OrderBy(k => k, StringComparer.Ordinal)),
        $"Property keys mismatch at '{csNode.GetProperty("path").GetString()}'.");

    foreach (var (name, csProp) in csProps)
    {
        var cProp = cProps[name];
        Assert(csProp.GetProperty("length").GetUInt32() == cProp.GetProperty("length").GetUInt32(),
            $"Property '{name}' length mismatch.");
        string csType = csProp.GetProperty("type").GetString()!;
        switch (csType)
        {
            case "string":
                Assert(csProp.GetProperty("value").GetString() == cProp.GetProperty("string").GetString(), $"String '{name}' mismatch.");
                break;
            case "u32":
                Assert(csProp.GetProperty("value").GetUInt32() == cProp.GetProperty("u32").GetUInt32(), $"u32 '{name}' mismatch.");
                break;
            case "u64":
                Assert(csProp.GetProperty("value").GetUInt64() == cProp.GetProperty("u64").GetUInt64(), $"u64 '{name}' mismatch.");
                break;
            case "empty":
                Assert(cProp.GetProperty("length").GetUInt32() == 0u, $"empty '{name}' mismatch.");
                break;
            case "cells":
            case "bytes":
                Assert(csProp.GetProperty("hex").GetString() == cProp.GetProperty("hex").GetString(), $"bytes '{name}' mismatch.");
                break;
        }
    }

    var csChildren = csNode.GetProperty("nodes").EnumerateObject().ToArray();
    var cChildren = cNode.GetProperty("nodes").EnumerateObject().ToArray();
    Assert(csChildren.Select(x => x.Name).SequenceEqual(cChildren.Select(x => x.Name)),
        $"Child node order mismatch at '{csNode.GetProperty("path").GetString()}'.");
    for (int i = 0; i < csChildren.Length; i++)
        AssertNodeTreeParity(csChildren[i].Value, cChildren[i].Value);
}

static byte[] ParseIntelHex(string hexText, uint expectedBaseAddress, int expectedLength)
{
    var result = new byte[expectedLength];
    var written = new bool[expectedLength];
    uint upper = 0;
    bool seenEof = false;

    foreach (string rawLine in hexText.Split('\n', StringSplitOptions.RemoveEmptyEntries))
    {
        Assert(rawLine.StartsWith(':'), $"Intel HEX line missing ':': {rawLine}");
        byte[] raw = Convert.FromHexString(rawLine.AsSpan(1));
        Assert(raw.Length >= 5, "Intel HEX record too short.");
        int sum = 0;
        foreach (byte b in raw) sum += b;
        Assert((sum & 0xFF) == 0, $"Intel HEX checksum failure: {rawLine}");

        byte len = raw[0];
        uint offset16 = ((uint)raw[1] << 8) | raw[2];
        byte type = raw[3];
        Assert(raw.Length == 5 + len, "Intel HEX length mismatch.");

        switch (type)
        {
            case 0x00:
            {
                uint addr = upper | offset16;
                long rel = (long)addr - expectedBaseAddress;
                Assert(rel >= 0 && rel + len <= expectedLength, $"Intel HEX address out of range: 0x{addr:x8}");
                for (int i = 0; i < len; i++)
                {
                    result[rel + i] = raw[4 + i];
                    written[rel + i] = true;
                }
                break;
            }
            case 0x01:
                seenEof = true;
                break;
            case 0x04:
                Assert(len == 2, "ELA record must be 2 bytes.");
                upper = (((uint)raw[4] << 8) | raw[5]) << 16;
                break;
            default:
                throw new InvalidOperationException($"Unexpected Intel HEX record type 0x{type:x2}.");
        }
    }

    Assert(seenEof && written.All(w => w), "Incomplete Intel HEX payload.");
    return result;
}

static void CopyDirectory(string source, string dest)
{
    Directory.CreateDirectory(dest);
    foreach (string dir in Directory.GetDirectories(source, "*", SearchOption.AllDirectories))
        Directory.CreateDirectory(Path.Combine(dest, Path.GetRelativePath(source, dir)));
    foreach (string file in Directory.GetFiles(source, "*", SearchOption.AllDirectories))
        File.Copy(file, Path.Combine(dest, Path.GetRelativePath(source, file)), overwrite: true);
}

static string BuildCliDll(string repoRoot, string workDir)
{
    string artDir = Path.Combine(workDir, "cli-art");
    string cliCsproj = Path.Combine(repoRoot, "nuttx", "tools", "CSConfig", "Cli", "CSConfig.Cli.csproj");
    var (rc, stdout, stderr) = RunProcess("dotnet", ["build", cliCsproj, "-c", "Release", "--artifacts-path", artDir, "--disable-build-servers"]);
    Assert(rc == 0, $"Building CSConfig.Cli failed:\n{stdout}\n{stderr}");
    return Path.Combine(artDir, "bin", "CSConfig.Cli", "release", "CSConfig.Cli.dll");
}

static string BuildRoundtripExe(string repoRoot, string workDir)
{
    string testsDir = Path.Combine(repoRoot, "nuttx", "drivers", "typed", "tests");
    string cBuildDir = Path.Combine(workDir, "c-build");
    var (cfgRc, cfgOut, cfgErr) = RunProcess("cmake", ["-S", testsDir, "-B", cBuildDir, "-G", "Ninja", "-DCMAKE_C_COMPILER=clang"]);
    Assert(cfgRc == 0, $"CMake configure failed:\n{cfgOut}\n{cfgErr}");
    var (bldRc, bldOut, bldErr) = RunProcess("cmake", ["--build", cBuildDir, "--target", "typed_dtb_roundtrip"]);
    Assert(bldRc == 0, $"CMake build failed:\n{bldOut}\n{bldErr}");
    string exeName = OperatingSystem.IsWindows() ? "typed_dtb_roundtrip.exe" : "typed_dtb_roundtrip";
    return Path.Combine(cBuildDir, exeName);
}

static (int ExitCode, string Stdout, string Stderr) RunProcess(string fileName, IReadOnlyList<string> arguments)
{
    var psi = new ProcessStartInfo(fileName)
    {
        RedirectStandardOutput = true,
        RedirectStandardError = true,
        UseShellExecute = false
    };
    foreach (string arg in arguments)
        psi.ArgumentList.Add(arg);

    using var proc = Process.Start(psi) ?? throw new InvalidOperationException($"Failed to start '{fileName}'.");
    Task<string> stderrTask = proc.StandardError.ReadToEndAsync();
    string stdout = proc.StandardOutput.ReadToEnd();
    string stderr = stderrTask.GetAwaiter().GetResult();
    proc.WaitForExit();
    return (proc.ExitCode, stdout, stderr);
}

static void VerifyFirmwareLayoutLinkerChecks(string armLd, string armGcc, string layoutLdPath, string workDir)
{
    string ldDir = Path.Combine(workDir, "ld-checks");
    Directory.CreateDirectory(ldDir);
    string layoutCopy = Path.Combine(ldDir, "firmware_layout.ld");
    File.Copy(layoutLdPath, layoutCopy, overwrite: true);

    string stubC = Path.Combine(ldDir, "stub_lma.c");
    File.WriteAllText(stubC, """
        #include <stdint.h>
        __attribute__((section(".text"))) const uint32_t g_text_word = 0x12345678u;
        __attribute__((section(".data.big"))) uint8_t g_data_buf[16384] = { 1u };
        __attribute__((section(".ramfunc.code"))) uint8_t g_ramfunc_buf[16384] = { 2u };
        void _start(void) { }
        """, new UTF8Encoding(false));

    string stubObj = Path.Combine(ldDir, "stub_lma.o");
    var (ccRc, ccOut, ccErr) = RunProcess(armGcc, ["-c", "-mcpu=cortex-m7", "-mthumb", "-std=c11", stubC, "-o", stubObj]);
    Assert(ccRc == 0, $"Failed to compile linker stub: {ccOut}\n{ccErr}");

    void RunLdCase(string name, string scriptBody, bool expectPass, string? expectedErr = null)
    {
        string ldPath = Path.Combine(ldDir, name + ".ld");
        string elfPath = Path.Combine(ldDir, name + ".elf");
        File.WriteAllText(ldPath, scriptBody, new UTF8Encoding(false));
        var (rc, stdout, stderr) = RunProcess(armLd, ["-T", ldPath, "-o", elfPath, stubObj]);
        string combined = stdout + "\n" + stderr;
        if (expectPass)
        {
            Assert(rc == 0, $"Linker case '{name}' unexpectedly failed (rc={rc}):\n{combined}");
        }
        else
        {
            Assert(rc != 0, $"Linker case '{name}' unexpectedly succeeded despite flash/DTB overlap.");
            if (!string.IsNullOrEmpty(expectedErr))
                Assert(combined.Contains(expectedErr, StringComparison.Ordinal),
                    $"Linker case '{name}' failed, but output lacked '{expectedErr}':\n{combined}");
        }
    }

    string layoutInclude = layoutCopy.Replace('\\', '/');

    // 1. Minimal _eronly-only linker script (pass & overlap)
    RunLdCase("eronly-pass", $$"""
        MEMORY { flash (rx) : ORIGIN = 0x08000000, LENGTH = 1024K }
        SECTIONS {
          .text : { *(.text*) *(.data*) *(.ramfunc*) _eronly = ABSOLUTE(.); } > flash
        }
        INCLUDE "{{layoutInclude}}"
        """, expectPass: true);

    RunLdCase("eronly-overlap", $$"""
        MEMORY { flash (rx) : ORIGIN = 0x08000000, LENGTH = 1024K }
        SECTIONS {
          .text : { *(.text*) *(.data*) *(.ramfunc*) . = 0x080e1000 - ORIGIN(flash); _eronly = ABSOLUTE(.); } > flash
        }
        INCLUDE "{{layoutInclude}}"
        """, expectPass: false, expectedErr: "Firmware flash image overlaps DTB partition");

    // 2. flash.ld-style with .data AT > flash (pass when before 0x080e0000, fail when .data LMA crosses 0x080e0000)
    RunLdCase("data-lma-pass", $$"""
        MEMORY { flash (rx) : ORIGIN = 0x08000000, LENGTH = 1024K sram (rwx) : ORIGIN = 0x24000000, LENGTH = 320K }
        SECTIONS {
          .text 0x08000000 : { *(.text*) _eronly = ABSOLUTE(.); } > flash
          .data : { _sdata = ABSOLUTE(.); *(.data*) _edata = ABSOLUTE(.); } > sram AT > flash
          _sidata = LOADADDR(.data);
        }
        INCLUDE "{{layoutInclude}}"
        """, expectPass: true);

    RunLdCase("data-lma-overlap", $$"""
        MEMORY { flash (rx) : ORIGIN = 0x08000000, LENGTH = 1024K sram (rwx) : ORIGIN = 0x24000000, LENGTH = 320K }
        SECTIONS {
          .text 0x080df000 : { *(.text*) . = ALIGN(4); _eronly = ABSOLUTE(.); } > flash
          .data : { _sdata = ABSOLUTE(.); *(.data*) _edata = ABSOLUTE(.); } > sram AT > flash
          _sidata = LOADADDR(.data);
        }
        INCLUDE "{{layoutInclude}}"
        """, expectPass: false, expectedErr: "Firmware flash image overlaps DTB partition");

    // 3. flash.ld-style with .data + .ramfunc AT > flash (fail when .ramfunc LMA crosses 0x080e0000)
    RunLdCase("ramfunc-lma-overlap", $$"""
        MEMORY { flash (rx) : ORIGIN = 0x08000000, LENGTH = 1024K sram (rwx) : ORIGIN = 0x24000000, LENGTH = 320K }
        SECTIONS {
          .text 0x080da000 : { *(.text*) . = ALIGN(4); _eronly = ABSOLUTE(.); } > flash
          .data : { _sdata = ABSOLUTE(.); *(.data*) _edata = ABSOLUTE(.); } > sram AT > flash
          _sidata = LOADADDR(.data);
          .ramfunc : { _sramfuncs = ABSOLUTE(.); *(.ramfunc*) _eramfuncs = ABSOLUTE(.); } > sram AT > flash
          _framfuncs = LOADADDR(.ramfunc);
        }
        INCLUDE "{{layoutInclude}}"
        """, expectPass: false, expectedErr: "Firmware flash image overlaps DTB partition");

    // 4. Reversed order: .ramfunc before .data AT > flash (fail when .data LMA crosses 0x080e0000)
    RunLdCase("reversed-ramfunc-before-data-overlap", $$"""
        MEMORY { flash (rx) : ORIGIN = 0x08000000, LENGTH = 1024K sram (rwx) : ORIGIN = 0x24000000, LENGTH = 320K }
        SECTIONS {
          .text 0x080da000 : { *(.text*) . = ALIGN(4); _eronly = ABSOLUTE(.); } > flash
          .ramfunc : { _sramfuncs = ABSOLUTE(.); *(.ramfunc*) _eramfuncs = ABSOLUTE(.); } > sram AT > flash
          _framfuncs = LOADADDR(.ramfunc);
          .data : { _sdata = ABSOLUTE(.); *(.data*) _edata = ABSOLUTE(.); } > sram AT > flash
          _sidata = LOADADDR(.data);
        }
        INCLUDE "{{layoutInclude}}"
        """, expectPass: false, expectedErr: "Firmware flash image overlaps DTB partition");

    // 4b. Emitter v3 cross-ISA linker checks: _etext-only pass, missing all RO symbols fail, custom-only __os_firmware_flash_end pass/overlap/empty
    RunLdCase("etext-only-pass", $$"""
        MEMORY { flash (rx) : ORIGIN = 0x08000000, LENGTH = 1024K }
        SECTIONS {
          .text : { *(.text*) *(.data*) *(.ramfunc*) _etext = ABSOLUTE(.); } > flash
        }
        INCLUDE "{{layoutInclude}}"
        """, expectPass: true);

    RunLdCase("missing-all-ro-fail", $$"""
        MEMORY { flash (rx) : ORIGIN = 0x08000000, LENGTH = 1024K sram (rwx) : ORIGIN = 0x24000000, LENGTH = 320K }
        SECTIONS {
          .text 0x08000000 : { *(.text*) } > flash
          .data : { _sdata = ABSOLUTE(.); *(.data*) _edata = ABSOLUTE(.); } > sram AT > flash
          _sidata = LOADADDR(.data);
        }
        INCLUDE "{{layoutInclude}}"
        """, expectPass: false, expectedErr: "Linker script must define _eronly, _etext, etext, or non-empty __os_firmware_flash_end");

    RunLdCase("custom-fw-end-pass", $$"""
        MEMORY { flash (rx) : ORIGIN = 0x08000000, LENGTH = 1024K }
        SECTIONS {
          .text : { *(.text*) *(.data*) *(.ramfunc*) } > flash
        }
        __os_firmware_flash_end = 0x08020000;
        INCLUDE "{{layoutInclude}}"
        """, expectPass: true);

    RunLdCase("custom-fw-end-overlap", $$"""
        MEMORY { flash (rx) : ORIGIN = 0x08000000, LENGTH = 1024K }
        SECTIONS {
          .text : { *(.text*) *(.data*) *(.ramfunc*) } > flash
        }
        __os_firmware_flash_end = 0x080e1000;
        INCLUDE "{{layoutInclude}}"
        """, expectPass: false, expectedErr: "Firmware flash image overlaps DTB partition");

    RunLdCase("custom-fw-end-empty", $$"""
        MEMORY { flash (rx) : ORIGIN = 0x08000000, LENGTH = 1024K }
        SECTIONS {
          .text : { *(.text*) *(.data*) *(.ramfunc*) } > flash
        }
        __os_firmware_flash_end = 0x08000000;
        INCLUDE "{{layoutInclude}}"
        """, expectPass: false, expectedErr: "Linker script must define _eronly, _etext, etext, or non-empty __os_firmware_flash_end");

    // 5. Archive link order check: libdrivers.a (W os_board_late_hook) vs custom libboard.a (T os_board_late_hook)
    {
        string armAr = RequireTool("arm-none-eabi-ar");
        string armNm = RequireTool("arm-none-eabi-nm");
        string drvC = Path.Combine(ldDir, "drv_boot.c");
        string customBoardC = Path.Combine(ldDir, "custom_board_late.c");
        string dummyBoardC = Path.Combine(ldDir, "dummy_board.c");
        string bringupC = Path.Combine(ldDir, "bringup.c");

        File.WriteAllText(drvC, """
            __attribute__((weak)) int os_board_late_hook(void) { return 0; }
            int board_late_initialize_sim(void) { return os_board_late_hook(); }
            """, new UTF8Encoding(false));
        File.WriteAllText(customBoardC, """
            volatile int g_custom_board_late_marker = 42;
            int os_board_late_hook(void) { return g_custom_board_late_marker; }
            """, new UTF8Encoding(false));
        File.WriteAllText(dummyBoardC, "", new UTF8Encoding(false));
        File.WriteAllText(bringupC, """
            int board_late_initialize_sim(void);
            void _start(void) { (void)board_late_initialize_sim(); }
            """, new UTF8Encoding(false));

        string drvO = Path.Combine(ldDir, "drv_boot.o");
        string customO = Path.Combine(ldDir, "custom_board_late.o");
        string dummyO = Path.Combine(ldDir, "dummy_board.o");
        string bringupO = Path.Combine(ldDir, "bringup.o");
        foreach (var (src, obj) in new[] { (drvC, drvO), (customBoardC, customO), (dummyBoardC, dummyO), (bringupC, bringupO) })
        {
            var (rc, so, se) = RunProcess(armGcc, ["-c", "-mcpu=cortex-m7", "-mthumb", "-ffunction-sections", "-fdata-sections", "-std=c11", src, "-o", obj]);
            Assert(rc == 0, $"Compile failed for {src}: {so}\n{se}");
        }

        string libDrivers = Path.Combine(ldDir, "libdrivers.a");
        string libBoardEmpty = Path.Combine(ldDir, "libboard_empty.a");
        string libBoardCustom = Path.Combine(ldDir, "libboard_custom.a");
        Assert(RunProcess(armAr, ["rcs", libDrivers, drvO]).ExitCode == 0, "ar libdrivers.a failed.");
        Assert(RunProcess(armAr, ["rcs", libBoardEmpty, dummyO]).ExitCode == 0, "ar libboard_empty.a failed.");
        Assert(RunProcess(armAr, ["rcs", libBoardCustom, dummyO, customO]).ExitCode == 0, "ar libboard_custom.a failed.");

        string stdElf = Path.Combine(ldDir, "std_board.elf");
        Assert(RunProcess(armLd, ["--gc-sections", "-e", "_start", "-o", stdElf, bringupO, "--start-group", libDrivers, libBoardEmpty, "--end-group"]).ExitCode == 0,
            "Linking standard zero-.c libboard_empty.a failed.");
        var (_, stdNm, _) = RunProcess(armNm, [stdElf]);
        Assert(stdNm.Contains(" W os_board_late_hook", StringComparison.Ordinal) && !stdNm.Contains("g_custom_board_late_marker", StringComparison.Ordinal),
            $"Standard zero-.c board link must retain weak W os_board_late_hook:\n{stdNm}");

        string customElf = Path.Combine(ldDir, "custom_board.elf");
        Assert(RunProcess(armLd, ["--gc-sections", "-e", "_start", "-o", customElf, bringupO, "--whole-archive", libBoardCustom, "--no-whole-archive", "--start-group", libDrivers, libBoardCustom, "--end-group"]).ExitCode == 0,
            "Linking custom libboard_custom.a failed.");
        var (_, customNm, _) = RunProcess(armNm, [customElf]);
        Assert(customNm.Contains(" T os_board_late_hook", StringComparison.Ordinal) && customNm.Contains("g_custom_board_late_marker", StringComparison.Ordinal),
            $"Custom board link with nuttx_module_native.cmake whole-archive rule must override W os_board_late_hook with T os_board_late_hook:\n{customNm}");
    }
}

sealed class MultiInstanceUartTestBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };

    public override string Name => "multi-uart-main";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;

    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Uart("uart0", H723.USART1)
        {
            Tx = H723.PA9, Rx = H723.PA10,
            RxIo = Io.Dma(H723.DMA1.Stream0), TxIo = Io.Dma(H723.DMA1.Stream1)
        },
        new Uart("uart1", H723.USART2)
        {
            Tx = H723.PD5, Rx = H723.PA3,
            Line = UartFamily.Line(9600, UartParity.Even),
            RxMode = UartRx.Delimited(256, UartRxDelimiter.CrLf)
        },
        new Uart("uart2", H723.USART3)
        {
            Tx = H723.PB10, Rx = H723.PB11,
            Line = UartFamily.Line(460800, UartParity.Odd),
            RxMode = UartRx.Delimited(512, UartRxDelimiter.Cr),
            RxIo = Io.Dma(H723.DMA1.Stream2), TxIo = Io.Irq
        },
        new Uart("uart3", H723.UART4)
        {
            Tx = H723.PD1, Rx = H723.PD0
        }
    ];

    public override Aliases Aliases =>
    [
        Alias.Required("debug", "uart0"),
        Alias.Required("modbus", "uart1"),
        Alias.Required("aux-link", "uart2")
    ];

    public override Chosen Chosen => new() { Console = "uart0" };

    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        OptionalAliases = [("spare_uart", UartFamily.Ref)]
    };
}

sealed class MultiInstanceUartDerivedBoard : DerivedBoard<MultiInstanceUartTestBoard>
{
    public override string Name => "multi-uart-derived";
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Base.Device("uart0"),
        Base.Device("uart2"),
        Base.Device("uart3")
    ];
    public override Aliases Aliases =>
    [
        Alias.Bind("debug", "uart0"),
        Alias.Bind("modbus", "uart2"),
        Alias.Bind("aux-link", "uart3"),
        Alias.Bind("spare_uart", "uart3")
    ];
}

sealed class RenamedMultiInstanceUartTestBoard : BoardDefinition
{
    private static readonly MultiInstanceUartTestBoard Inner = new();
    public override string Name => "renamed-multi-uart-main";
    public override IChip Chip => Inner.Chip;
    public override IClockPlan Clock => Inner.Clock;
    public override IEnumerable<IDeviceNode> Devices => Inner.Devices;
    public override Aliases Aliases => Inner.Aliases;
    public override Chosen Chosen => new() { Console = "uart1" };
    public override FirmwareDecl Firmware => Inner.Firmware;
}

sealed class IrqMainWithDmaSupportTestBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };

    public override string Name => "irq-main-dma-support-compile";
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
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        AlsoSupport =
        [
            UartFamily.Support(Uart.DriverRef,
                txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma)
        ]
    };
}

sealed class DmaDerivedWithSupportTestBoard : DerivedBoard<IrqMainWithDmaSupportTestBoard>
{
    public override string Name => "dma-derived-ok";
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var h7 = (PartSelection)Chip;
            return
            [
                new Uart("uart0", h7.USART1)
                {
                    Tx = h7.PA9, Rx = h7.PA10,
                    RxIo = Io.Dma(h7.DMA1.Stream0), TxIo = Io.Dma(h7.DMA1.Stream1)
                }
            ];
        }
    }
    public override Aliases Aliases => [Alias.Bind("debug", "uart0")];
}

sealed class DriverCapFingerprintTestBoard(bool supportsPoll, bool supportsIrq, bool supportsDma) : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };

    private readonly DriverRef customDriver = new(
        "cap_fp_uart_driver", "test,cap-fp-uart", "<cap_fp_uart.h>", "CAP_FP_UART", UartFamily.Ref,
        ConfigSchema: new CStruct(new CType("cap_fp_uart_driver_config_t", "<cap_fp_uart.h>"), [new CField("id", new CInt(1, CIntKind.U32))]),
        SupportsPoll: supportsPoll,
        SupportsIrq: supportsIrq,
        SupportsDma: supportsDma);

    public override string Name => "cap-fp-board";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Uart("uart0", H723.USART1)
        {
            Tx = H723.PA9, Rx = H723.PA10,
            RxIo = Io.Dma(H723.DMA1.Stream0), TxIo = Io.Dma(H723.DMA1.Stream1)
        }
    ];
    public override Aliases Aliases => [Alias.Required("debug", "uart0")];
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        AlsoSupport =
        [
            UartFamily.Support(
                customDriver,
                txTransport: supportsDma ? TransportMode.Dma : (supportsIrq ? TransportMode.Irq : TransportMode.Poll),
                rxTransport: supportsDma ? TransportMode.Dma : (supportsIrq ? TransportMode.Irq : TransportMode.Poll))
        ]
    };
}

sealed class CpuOnlyDriverBadDmaAlsoSupportTestBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    private static readonly DriverRef CpuOnlyDriver = new(
        "cpu_only_also_driver", "test,cpu-only-uart", "<cpu_only_uart.h>", "CPU_ONLY_UART", UartFamily.Ref,
        SupportsPoll: true, SupportsIrq: true, SupportsDma: false);

    public override string Name => "cpu-only-bad-also";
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
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        AlsoSupport = [UartFamily.Support(CpuOnlyDriver, txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma)]
    };
}

sealed class PurePollAndTxOnlyTestBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };

    public override string Name => "pure-poll-txonly-board";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Uart("uart0", H723.USART1) { Tx = H723.PA9, Rx = H723.PA10, RxIo = Io.Poll, TxIo = Io.Poll },
        new Uart("uart1", H723.USART2) { Tx = H723.PD5, Rx = H723.PA3, RxMode = UartRx.Disabled, RxIo = Io.Poll, TxIo = Io.Poll },
        new Spi("spi4", H723.SPI4) { Sck = H723.PE2, Miso = H723.PE5, Mosi = H723.PE6, MaxHz = 20_000_000, Transfer = Io.Poll }
    ];
    public override Aliases Aliases => [Alias.Required("debug", "uart0"), Alias.Required("tx_log", "uart1")];
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

sealed class ZeroResourceDeviceNode(string name) : IDeviceNode
{
    private static readonly DriverRef NoResDriver = new(
        Symbol: "os_usb_serial_driver",
        Compatible: "typed,zero-res-test",
        Header: "<nuttx/typed/backend/usb_serial_storage.h>",
        ConfigSymbol: "OS_USB_SERIAL",
        Family: NoneFamily.Ref,
        ConfigSchema: null);

    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => NoneFamily.Ref;
    public DriverRef Driver => NoResDriver;
    public SourceRef Source => new("zero_res.cs", name);
    public InitLevel Level => InitLevel.Bus;
    public IEnumerable<ResourceUse> Resources => [];
    public CValue HwConfig => CNull.Value;
    public CValue FamilyConfig => CNull.Value;
    public IEnumerable<StorageRequest> Storage => [];
    public void Validate(ValidationContext ctx) { }
}

sealed class ZeroResourceDeviceTestBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };

    public override string Name => "zero-res-device-board";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices => [new ZeroResourceDeviceNode("zero0")];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}
