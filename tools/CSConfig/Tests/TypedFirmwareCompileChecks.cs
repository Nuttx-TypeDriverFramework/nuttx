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
    VerifyArtifactsAndDeterminism(realDirA, realDirB, realProfile, ["debug", "modbus"]);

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

    // 2b. Fixture C: IRQ-only main board + AlsoSupport(useDma: true) + DMA-enabled derived board (1D-SCHEMA-BUG & 1B-Headroom)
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
    Assert(File.ReadAllBytes(Path.Combine(irqMainOnlyDir, "generated", "typed", "typed_firmware.c"))
            .SequenceEqual(File.ReadAllBytes(Path.Combine(dmaSupDir, "generated", "typed", "typed_firmware.c"))),
        "typed_firmware.c must be byte-identical with or without DerivedBoards (I39).");

    string dmaSupFwC = File.ReadAllText(Path.Combine(dmaSupDir, "generated", "typed", "typed_firmware.c"));
    Assert(dmaSupFwC.Contains("g_os_fields_type_stm32h7_dma_route_hw_config", StringComparison.Ordinal),
        "IrqMainWithDmaSupportBoard must emit stm32h7_dma_route_hw_config decode table for rx_dma/tx_dma.");
    Assert(!dmaSupFwC.Contains("\"rx_dma\",\n    .kind = OS_DTB_FIELD_PTR_OR_NULL", StringComparison.Ordinal),
        "rx_dma must emit _Generic struct/ptr decode entry, not bare OS_DTB_FIELD_PTR_OR_NULL with subfields=NULL.");
    Assert(!dmaSupFwC.Contains(".symbol = \"stm32h7_dma\",\n    .provider = &stm32h7_dma.base,\n    .cfg_fields = NULL", StringComparison.Ordinal),
        "stm32h7_dma provider must emit non-NULL cfg_fields.");
    Assert(dmaSupFwC.Contains("g_os_uart_rx_pool_d2_sram1[512u] __attribute__((section(\".bss.dma_nc_d2_sram1\")))", StringComparison.Ordinal) &&
           dmaSupFwC.Contains("g_os_uart_rx_headroom[512u] __attribute__((section(\".bss.dma_nc_d2_sram1_2\")))", StringComparison.Ordinal) &&
           dmaSupFwC.Contains(".name = \"g_os_uart_rx_pool_d2_sram1\",\n    .memory_domain = \"D2_SRAM1\",\n    .buffer = g_os_uart_rx_pool_d2_sram1,\n    .bytes = 512u,\n    .align = 32u,\n    .master_mask = 0x00000000000001acULL", StringComparison.Ordinal) &&
           dmaSupFwC.Contains(".name = \"g_os_uart_rx_headroom\",\n    .memory_domain = \"D2_SRAM1\",\n    .buffer = g_os_uart_rx_headroom,\n    .bytes = 512u,\n    .align = 32u,\n    .master_mask = 0x00000000000001acULL", StringComparison.Ordinal),
        "Both g_os_uart_rx_pool_d2_sram1 and g_os_uart_rx_headroom must reside in .bss.dma_nc_d2_sram1* with non-zero master_mask when OS_DMA is required.");

    // 2c. Fixture C2: IRQ-only main board + AlsoSupport(rxBytes: 0, useDma: true) -> main pool routed to DMA-NC D2_SRAM1
    var zeroRxBoard = new IrqMainWithZeroRxDmaSupportTestBoard();
    var zeroRxDerived = new DmaDerivedWithZeroRxSupportTestBoard();
    var zeroRxProfile = HardwareProfile.From(zeroRxBoard, [(zeroRxDerived, "devicetree/derived/zero_rx_derived.cs")]);
    string zeroRxDir = Path.Combine(work.FullName, "irq-zero-rx-dma-sup");
    PlatformArtifacts.Write(zeroRxDir, zeroRxProfile);
    string zeroRxFwC = File.ReadAllText(Path.Combine(zeroRxDir, "generated", "typed", "typed_firmware.c"));
    Assert(zeroRxFwC.Contains("g_os_uart_rx_pool_d2_sram1[512u] __attribute__((section(\".bss.dma_nc_d2_sram1\")))", StringComparison.Ordinal) &&
           zeroRxFwC.Contains(".name = \"g_os_uart_rx_pool_d2_sram1\",\n    .memory_domain = \"D2_SRAM1\",\n    .buffer = g_os_uart_rx_pool_d2_sram1,\n    .bytes = 512u,\n    .align = 32u,\n    .master_mask = 0x00000000000001acULL", StringComparison.Ordinal) &&
           !zeroRxFwC.Contains(".memory_domain = NULL", StringComparison.Ordinal),
        "IrqMainWithZeroRxDmaSupportTestBoard must place g_os_uart_rx_pool_d2_sram1 in .bss.dma_nc_d2_sram1 with master_mask=0x1ac.");
    CompileWithArmGcc(armGcc, repoRoot, realHeaderRoot, zeroRxDir, Path.Combine(work.FullName, "obj-zero-rx.o"));

    // 2d. 2E-OVERFLOW: Remaining free capacity checks (D2_SRAM1 16KB partial fill -> D2_SRAM2 -> AXI_SRAM -> reject)
    var partialD2Board = new PartialFillD2Sram1TestBoard();
    var partialD2Profile = HardwareProfile.From(partialD2Board);
    string partialD2Dir = Path.Combine(work.FullName, "partial-d2-overflow");
    PlatformArtifacts.Write(partialD2Dir, partialD2Profile);
    string partialD2FwC = File.ReadAllText(Path.Combine(partialD2Dir, "generated", "typed", "typed_firmware.c"));
    Assert(partialD2FwC.Contains("g_os_uart_rx_pool_d2_sram1[12288u] __attribute__((section(\".bss.dma_nc_d2_sram1\")))", StringComparison.Ordinal) &&
           partialD2FwC.Contains("g_os_uart_rx_headroom[8192u] __attribute__((section(\".bss.dma_nc_d2_sram2\")))", StringComparison.Ordinal) &&
           partialD2FwC.Contains(".name = \"g_os_uart_rx_headroom\",\n    .memory_domain = \"D2_SRAM2\"", StringComparison.Ordinal),
        "PartialFillD2Sram1TestBoard must not overflow 16KB D2_SRAM1 and must place headroom in D2_SRAM2.");

    var axiFallbackBoard = new PartialFillD2BothFallbackAxiTestBoard();
    var axiFallbackProfile = HardwareProfile.From(axiFallbackBoard);
    string axiFallbackDir = Path.Combine(work.FullName, "partial-d2-axi-fallback");
    PlatformArtifacts.Write(axiFallbackDir, axiFallbackProfile);
    string axiFallbackFwC = File.ReadAllText(Path.Combine(axiFallbackDir, "generated", "typed", "typed_firmware.c"));
    Assert(axiFallbackFwC.Contains("g_os_uart_rx_headroom[8192u] __attribute__((section(\".bss.dma_nc_axi_sram\")))", StringComparison.Ordinal) &&
           axiFallbackFwC.Contains(".name = \"g_os_uart_rx_headroom\",\n    .memory_domain = \"AXI_SRAM\"", StringComparison.Ordinal) &&
           axiFallbackFwC.Contains(".master_mask = 0x00000000000001ecULL", StringComparison.Ordinal),
        "PartialFillD2BothFallbackAxiTestBoard must fall back to AXI_SRAM (.bss.dma_nc_axi_sram) when D2_SRAM1/2 lack free headroom space.");
    CompileWithArmGcc(armGcc, repoRoot, realHeaderRoot, axiFallbackDir, Path.Combine(work.FullName, "obj-axi-fallback.o"));

    bool budgetRejected = false;
    try
    {
        var impossibleProfile = HardwareProfile.From(new ImpossibleDmaBudgetTestBoard());
        PlatformArtifacts.Write(Path.Combine(work.FullName, "impossible-budget"), impossibleProfile);
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_DMA_DOMAIN", StringComparison.Ordinal))
    {
        budgetRejected = true;
    }
    Assert(budgetRejected, "Exceeding all DMA-writable memory windows must throw OSCFG_DMA_DOMAIN.");

    // 2e. 2F-MASTER-MASK: BDMA-only CachePolicy.None window (0x10) must be skipped in favor of DMA1|DMA2 window (0x0c)
    var multiNcProfile = HardwareProfile.From(new MultiNcMasterMaskTestBoard());
    string multiNcDir = Path.Combine(work.FullName, "multi-nc-master-mask");
    PlatformArtifacts.Write(multiNcDir, multiNcProfile);
    string multiNcFwC = File.ReadAllText(Path.Combine(multiNcDir, "generated", "typed", "typed_firmware.c"));
    Assert(multiNcFwC.Contains(".name = \"g_os_uart_rx_pool_d2_sram1\",\n    .memory_domain = \"D2_SRAM1\"", StringComparison.Ordinal) &&
           multiNcFwC.Contains(".name = \"g_os_uart_rx_headroom\",\n    .memory_domain = \"D2_SRAM1\"", StringComparison.Ordinal) &&
           multiNcFwC.Contains(".master_mask = 0x000000000000000cULL", StringComparison.Ordinal) &&
           !multiNcFwC.Contains(".memory_domain = \"D3_NC\"", StringComparison.Ordinal) &&
           !multiNcFwC.Contains("dma_nc_d3_nc", StringComparison.Ordinal),
        "ResolveHeadroomMemoryDomain must exclude BDMA-only CachePolicy.None window (0x10) and select DMA1|DMA2 D2_SRAM1 (0x0c).");

    string multiFwC = File.ReadAllText(Path.Combine(multiDirA, "generated", "typed", "typed_firmware.c"));
    Assert(multiFwC.Contains(".name = \"g_os_uart_rx_headroom\",\n    .memory_domain = \"D2_SRAM1\"", StringComparison.Ordinal) &&
           multiFwC.Contains(".bss.dma_nc_d2_sram1", StringComparison.Ordinal) &&
           !multiFwC.Contains(".name = \"g_os_uart_rx_headroom\",\n    .memory_domain = NULL", StringComparison.Ordinal),
        "MultiInstanceUartTestBoard g_os_uart_rx_headroom must use a DMA-capable memory_domain.");

    // 3. §8.1 Test 2 Positive: arm-none-eabi-gcc -Wall -Wextra -Werror on all 3 fixtures + consumer TU
    CompileWithArmGcc(armGcc, repoRoot, realHeaderRoot, realDirA, Path.Combine(work.FullName, "obj-real.o"));
    CompileWithArmGcc(armGcc, repoRoot, realHeaderRoot, multiDirA, Path.Combine(work.FullName, "obj-multi.o"));
    CompileWithArmGcc(armGcc, repoRoot, realHeaderRoot, dmaSupDir, Path.Combine(work.FullName, "obj-dma-sup.o"));
    CompileConsumerWithArmGcc(armGcc, repoRoot, realHeaderRoot, multiDirA, work.FullName);

    // 4. §8.1 Test 2 Negative: deleted-field compilation failures (Gate 4)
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
        "  uint32_t request;\n",
        "request");

    // 4a-extra. §6.1 / §8.3: Direct inclusion of <nuttx/typed/backend/*_storage.h> outside generated/family code MUST fail compile!
    {
        string badStorageC = Path.Combine(work.FullName, "illegal_storage_include.c");
        string badStorageO = Path.Combine(work.FullName, "illegal_storage_include.o");
        File.WriteAllText(badStorageC, "#include <nuttx/typed/backend/uart_storage.h>\nint illegal_probe(void) { return 0; }\n");
        var badRes = RunArmGccCompile(armGcc, repoRoot, Path.Combine(repoRoot, "nuttx", "include"), realDirA, badStorageC, badStorageO);
        Assert(badRes.ExitCode != 0 && badRes.Stderr.Contains("may only be included by generated firmware code", StringComparison.Ordinal),
            "Expected direct inclusion of <nuttx/typed/backend/uart_storage.h> to fail compilation.");
    }

    // 4b. FirmwareLayoutEmitter linker checks (arm-none-eabi-ld): _eronly fallback + .data/.ramfunc flash LMA overlap
    VerifyFirmwareLayoutLinkerChecks(armLd, armGcc, Path.Combine(realDirA, "generated", "typed", "firmware_layout.ld"), work.FullName);

    // 5. §8.1 Test 3: Real NuttXTwoStageDtbEmitter roundtrip + HEX + malformed rejections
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
        "devices.h",
        "firmware_fingerprint.h",
        "firmware_layout.ld",
        "typed_firmware.c"
    };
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
    Assert(fpH.Contains("OS_DTB_FORMAT_VERSION 1u", StringComparison.Ordinal), "Missing OS_DTB_FORMAT_VERSION.");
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
    string objFile)
{
    string halInc = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "hal", "STM32H7xx_HAL_Driver", "Inc");
    string cmsisCore = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "hal", "CMSIS", "Core", "Include");
    string cmsisDev = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "hal", "CMSIS", "Device", "ST", "STM32H7xx", "Include");

    return RunProcess(armGcc,
    [
        "-c",
        "-mcpu=cortex-m7",
        "-mthumb",
        "-std=c11",
        "-Wall",
        "-Wextra",
        "-Werror",
        "-DUSE_HAL_DRIVER",
        "-DSTM32H723xx",
        "-I", v2IncludeDir,
        "-I", outDir,
        "-I", halInc,
        "-I", cmsisCore,
        "-I", cmsisDev,
        cFile,
        "-o", objFile
    ]);
}

static void CompileWithArmGcc(string armGcc, string repoRoot, string v2IncludeDir, string outDir, string objFile)
{
    string cFile = Path.Combine(outDir, "generated", "typed", "typed_firmware.c");
    var (rc, stdout, stderr) = RunArmGccCompile(armGcc, repoRoot, v2IncludeDir, outDir, cFile, objFile);
    Assert(rc == 0 && string.IsNullOrWhiteSpace(stderr),
        $"arm-none-eabi-gcc failed for {cFile} (rc={rc}):\n{stdout}\n{stderr}");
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

static string StageRealHeaders(string repoRoot, string dstDir)
{
    Directory.CreateDirectory(dstDir);
    CopyDirectory(
        Path.Combine(repoRoot, "nuttx", "include", "nuttx", "typed"),
        Path.Combine(dstDir, "nuttx", "typed"));
    CopyDirectory(
        Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "native", "include"),
        Path.Combine(dstDir, "arch", "chip"));
    string w25Inc = Path.Combine(repoRoot, "modules", "Winbond", "devices", "w25qxx", "native", "include");
    if (Directory.Exists(w25Inc))
        CopyDirectory(w25Inc, dstDir);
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

    var csEarly = csRoot.GetProperty("earlyHeader");
    var cEarly = cRoot.GetProperty("earlyHeader");
    Assert(csEarly.GetProperty("magic").GetString() == "0x5444534f" &&
           cEarly.GetProperty("magic").GetString() == "0x5444534f", "Early magic mismatch.");
    Assert(csEarly.GetProperty("firmwareFingerprint").GetString() == expectedFpHex &&
           cEarly.GetProperty("firmwareFingerprint").GetString() == expectedFpHex,
        "earlyHeader.firmwareFingerprint mismatch against firmware_fingerprint.h.");
    Assert(csEarly.GetProperty("crc32").GetString() == cEarly.GetProperty("crc32").GetString(), "crc32 parity failed.");

    var csHdr = csRoot.GetProperty("header");
    var cHdr = cRoot.GetProperty("fdtHeader");
    foreach (string field in new[] { "magic", "totalSize", "version", "lastCompVersion", "offDtStruct", "sizeDtStruct", "offDtStrings", "sizeDtStrings", "offMemRsvmap" })
    {
        Assert(csHdr.GetProperty(field).ToString() == cHdr.GetProperty(field).ToString(),
            $"FDT header field '{field}' mismatch.");
    }

    AssertNodeTreeParity(csRoot.GetProperty("root"), cRoot.GetProperty("root"));

    var cNodes = cRoot.GetProperty("root").GetProperty("nodes");
    if (!string.IsNullOrWhiteSpace(platform.Chosen.Console))
    {
        Assert(cNodes.GetProperty("chosen").GetProperty("properties").GetProperty("console").GetProperty("string").GetString() == platform.Chosen.Console,
            "chosen.console mismatch.");
    }
    var cAliases = cNodes.GetProperty("aliases").GetProperty("properties");
    foreach (var (alias, target) in platform.Aliases)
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
    string stdout = proc.StandardOutput.ReadToEnd();
    string stderr = proc.StandardError.ReadToEnd();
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
}

sealed class MultiInstanceUartTestBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });

    public override string Name => "multi-uart-main";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;

    public override IEnumerable<IDeviceNode> Devices =>
    [
        Stm32H7Uart.Create("uart0", H723, Clk, H723.USART1, H723.PA9, H723.PA10,
            UartFamily.Line(115200), UartRx.Raw(512),
            useDma: true, rxDma: H723.DMA1.Stream0, txDma: H723.DMA1.Stream1, rxMemoryDomain: "D2_SRAM1"),
        Stm32H7Uart.Create("uart1", H723, Clk, H723.USART2, H723.PD5, H723.PA3,
            UartFamily.Line(9600, UartParity.Even), UartRx.Delimited(256, 4, UartRxDelimiter.CrLf),
            useDma: false),
        Stm32H7Uart.Create("uart2", H723, Clk, H723.USART3, H723.PB10, H723.PB11,
            UartFamily.Line(460800, UartParity.Odd), UartRx.Delimited(512, 2, UartRxDelimiter.Cr),
            useDma: true, rxDma: H723.DMA1.Stream2, txDma: null),
        Stm32H7Uart.Create("uart3", H723, Clk, H723.UART4, H723.PD1, H723.PD0,
            UartFamily.Line(115200), UartRx.Raw(256),
            useDma: false)
    ];

    public override Aliases Aliases => new()
    {
        ["debug"] = "uart0",
        ["modbus"] = "uart1",
        ["aux-link"] = "uart2"
    };

    public override Chosen Chosen => new() { Console = "uart0" };

    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        OptionalAliases = [("spare_uart", UartFamily.Ref)],
        Capacity = [UartFamily.Max(devices: 5, rxBytes: 4096)]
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
    public override Aliases Aliases => new()
    {
        ["debug"] = "uart0",
        ["modbus"] = "uart2",
        ["aux-link"] = "uart3",
        ["spare_uart"] = "uart3"
    };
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
    private static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });

    public override string Name => "irq-main-dma-support-compile";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Stm32H7Uart.Create("uart0", H723, Clk, H723.USART1, H723.PA9, H723.PA10,
            UartFamily.Line(115200), UartRx.Raw(512), useDma: false)
    ];
    public override Aliases Aliases => new() { ["debug"] = "uart0" };
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        AlsoSupport =
        [
            UartFamily.Support(Stm32H7UartNode.DriverRef, maxDevices: 1, rxBytes: 512, useDma: true)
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
            var clk = (Stm32H7ClockPlanAdapter)Clock;
            return
            [
                Stm32H7Uart.Create("uart0", h7, clk, h7.USART1, h7.PA9, h7.PA10,
                    UartFamily.Line(115200), UartRx.Raw(512),
                    useDma: true, rxDma: h7.DMA1.Stream0, txDma: h7.DMA1.Stream1)
            ];
        }
    }
    public override Aliases Aliases => new() { ["debug"] = "uart0" };
}

sealed class IrqMainWithZeroRxDmaSupportTestBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });

    public override string Name => "irq-main-zero-rx-dma-support";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Stm32H7Uart.Create("uart0", H723, Clk, H723.USART1, H723.PA9, H723.PA10,
            UartFamily.Line(115200), UartRx.Raw(512), useDma: false)
    ];
    public override Aliases Aliases => new() { ["debug"] = "uart0" };
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        AlsoSupport =
        [
            UartFamily.Support(Stm32H7UartNode.DriverRef, maxDevices: 1, rxBytes: 0, useDma: true)
        ]
    };
}

sealed class DmaDerivedWithZeroRxSupportTestBoard : DerivedBoard<IrqMainWithZeroRxDmaSupportTestBoard>
{
    public override string Name => "dma-derived-zero-rx-ok";
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var h7 = (PartSelection)Chip;
            var clk = (Stm32H7ClockPlanAdapter)Clock;
            return
            [
                Stm32H7Uart.Create("uart0", h7, clk, h7.USART1, h7.PA9, h7.PA10,
                    UartFamily.Line(115200), UartRx.Raw(512),
                    useDma: true, rxDma: h7.DMA1.Stream0, txDma: h7.DMA1.Stream1)
            ];
        }
    }
    public override Aliases Aliases => new() { ["debug"] = "uart0" };
}

sealed class PartialFillD2Sram1TestBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });

    public override string Name => "partial-d2-sram1";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Stm32H7Uart.Create("uart0", H723, Clk, H723.USART1, H723.PA9, H723.PA10,
            UartFamily.Line(115200), UartRx.Raw(12288),
            useDma: true, rxDma: H723.DMA1.Stream0, txDma: H723.DMA1.Stream1, rxMemoryDomain: "D2_SRAM1")
    ];
    public override Aliases Aliases => new() { ["debug"] = "uart0" };
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        Capacity = [UartFamily.Max(devices: 2, rxBytes: 20480)]
    };
}

sealed class PartialFillD2BothFallbackAxiTestBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });

    public override string Name => "partial-d2-both-axi";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Stm32H7Uart.Create("uart0", H723, Clk, H723.USART1, H723.PA9, H723.PA10,
            UartFamily.Line(115200), UartRx.Raw(12288),
            useDma: true, rxDma: H723.DMA1.Stream0, txDma: H723.DMA1.Stream1, rxMemoryDomain: "D2_SRAM1"),
        Stm32H7Uart.Create("uart1", H723, Clk, H723.USART2, H723.PD5, H723.PA3,
            UartFamily.Line(115200), UartRx.Raw(12288),
            useDma: true, rxDma: H723.DMA1.Stream2, txDma: H723.DMA1.Stream3, rxMemoryDomain: "D2_SRAM2")
    ];
    public override Aliases Aliases => new() { ["debug"] = "uart0", ["modbus"] = "uart1" };
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        Capacity = [UartFamily.Max(devices: 3, rxBytes: 32768)]
    };
}

sealed class ImpossibleDmaBudgetTestBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });

    public override string Name => "impossible-dma-budget";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Stm32H7Uart.Create("uart0", H723, Clk, H723.USART1, H723.PA9, H723.PA10,
            UartFamily.Line(115200), UartRx.Raw(512), useDma: false)
    ];
    public override Aliases Aliases => new() { ["debug"] = "uart0" };
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        AlsoSupport = [UartFamily.Support(Stm32H7UartNode.DriverRef, maxDevices: 1, rxBytes: 512 * 1024, useDma: true)]
    };
}

sealed class MultiNcMasterMaskTestBoard : BoardDefinition
{
    private sealed class MultiNcChipWrapper(IChip inner) : IChip
    {
        public string Name => inner.Name;
        public string Architecture => inner.Architecture;
        public IReadOnlyDictionary<string, string> Identity => inner.Identity;
        public IReadOnlyList<IProviderNode> Providers => inner.Providers;
        public IReadOnlyList<MemoryWindow> MemoryWindows { get; } =
        [
            new("D3_NC",    0x38000000UL, 0x38000000UL, 16UL * 1024UL, 1UL << 4,              MemoryAccess.ReadWrite, CachePolicy.None,      32u),
            new("D2_SRAM1", 0x30000000UL, 0x30000000UL, 16UL * 1024UL, (1UL << 2) | (1UL << 3), MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32u),
        ];
    }

    private sealed class DelegatingClockPlan(IClockPlan inner, IChip realChip) : IClockPlan
    {
        public ulong SystemClockHz => inner.SystemClockHz;
        public CValue Config => inner.Config;
        public byte[]? EncodeEarlyClockBlob() => inner.EncodeEarlyClockBlob();
        public void Validate(ValidationContext ctx, IChip chip) => inner.Validate(ctx, realChip);
    }

    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });

    public override string Name => "multi-nc-master-mask";
    public override IChip Chip => new MultiNcChipWrapper(H723);
    public override IClockPlan Clock => new DelegatingClockPlan(Clk, H723);
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Stm32H7Uart.Create("uart0", H723, Clk, H723.USART1, H723.PA9, H723.PA10,
            UartFamily.Line(115200), UartRx.Raw(512), useDma: false)
    ];
    public override Aliases Aliases => new() { ["debug"] = "uart0" };
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        AlsoSupport = [UartFamily.Support(Stm32H7UartNode.DriverRef, maxDevices: 1, rxBytes: 512, useDma: true)]
    };
}
