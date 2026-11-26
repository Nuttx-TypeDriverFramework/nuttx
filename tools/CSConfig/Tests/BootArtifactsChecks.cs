#:project ../Runtime/CSConfig.Runtime.csproj
#:project ../../../../modules/ST/soc/stm32/h7/host/Stm32H7Host.csproj
using CSConfig.Runtime;
using Nuttx.DeviceTree;
using ST.STM32.STM32H7.Host;

string repoRoot = args.Length >= 1 && Directory.Exists(Path.Combine(args[0], "modules"))
    ? Path.GetFullPath(args[0])
    : Path.GetFullPath(Path.Combine(AppContext.BaseDirectory, "..", "..", "..", "..", ".."));
if (!Directory.Exists(Path.Combine(repoRoot, "modules")))
    repoRoot = Directory.GetCurrentDirectory();

string boardManifest = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "module.json");
string socManifest = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "module.json");
var temp = Directory.CreateTempSubdirectory("csconfig-boot-");
var boot = Path.Combine(temp.FullName, "generated", "typed");
try
{
    var model = (PlatformHardware)BoardTreeLoader.Load(boardManifest, socManifest, "typed-base");
    string directDir = Path.Combine(temp.FullName, "direct-generated");
    model.EmitGeneratedFiles(directDir);
    if (!Directory.GetFiles(directDir).Select(Path.GetFileName).Order()
            .SequenceEqual(new[] { "platform_description.c", "product_profile.h", "stm32h7_config.h" }))
        throw new Exception("Direct EmitGeneratedFiles must emit exact 3 cohesive files.");

    if (model.EnabledNodesOfType<UartDeviceNode>().FirstOrDefault(u => u.Instance != model.Early.ConsoleInstance) is { } auxiliary)
    {
        var variant = model with
        {
            BouncePool = null,
            Nodes = model.Nodes.Select(n => n is UartDeviceNode u ? u with
            {
                RxTransport = "irq", TxTransport = u == auxiliary ? "dma" : "irq",
                RxDma = u.RxDma with { AllowBounce = false }, TxDma = u.TxDma with { AllowBounce = false }
            } : n).ToArray()
        };
        var profile = HardwareProfile.From(variant);
        if (!profile.RequiresDma || !profile.RequirementSources("OS_DMA").SequenceEqual(
                new[] { $"{auxiliary.TxTransportSource}: {auxiliary.Instance}.TxTransport=Dma" }))
            throw new Exception("The secondary UART must independently select the DMA service.");
    }

    Write(model, true, externalLocation: "bootloader:dtb");
    Expect("stm32h7_config.h", "board.dtb");
    var external = File.ReadAllBytes(Path.Combine(boot, "board.dtb"));

    // Verify FdtDecoder (decode-dtb) decodes board.dtb into complete human-readable structured JSON.
    string decodedJson = FdtDecoder.DecodeToJson(external);
    using (var decodedDoc = System.Text.Json.JsonDocument.Parse(decodedJson))
    {
        var headerJson = decodedDoc.RootElement.GetProperty("header");
        if (headerJson.GetProperty("magic").GetString() != "0xd00dfeed" ||
            headerJson.GetProperty("version").GetUInt32() != 17)
            throw new Exception("FdtDecoder did not decode expected FDT header.");
        var rootNode = decodedDoc.RootElement.GetProperty("root");
        var rootProps = rootNode.GetProperty("properties");
        if (rootNode.GetProperty("path").GetString() != "/" ||
            rootProps.GetProperty("compatible").GetProperty("value").GetString() != "nuttx,platform-hardware-v1" ||
            rootProps.GetProperty("board").GetProperty("value").GetString() != "ics-stm32h723zg" ||
            rootProps.GetProperty("part").GetProperty("value").GetString() != "STM32H723ZGT6" ||
            rootProps.GetProperty("flash-bytes").GetProperty("value").GetUInt32() != 1048576u)
            throw new Exception("FdtDecoder root properties disagree with STM32H723ZG board identity.");
        var nodesContainer = rootNode.GetProperty("nodes").GetProperty("nodes");
        if (nodesContainer.GetProperty("properties").GetProperty("count").GetProperty("value").GetUInt32() < 2)
            throw new Exception("FdtDecoder did not decode UART device nodes.");
        var uart0 = nodesContainer.GetProperty("nodes").GetProperty("item-0").GetProperty("properties");
        if (uart0.GetProperty("path").GetProperty("value").GetString() != "/dev/uart0" ||
            !uart0.TryGetProperty("st,serial-config-v1", out _))
            throw new Exception("FdtDecoder did not decode USART1 /dev/uart0 node properties.");
    }

    // Verify FdtDecoder rejects malformed DTBs cleanly with InvalidDataException.
    ExpectInvalidDtb(external[..20], "truncated header");
    ExpectInvalidDtb(MutateU32(external, 0, 0xdeadbeef), "bad magic");
    ExpectInvalidDtb(MutateU32(external, 20, 16), "version < 17");
    ExpectInvalidDtb(MutateU32(external, 24, 15), "lastCompVersion < 16");
    ExpectInvalidDtb(MutateU32(external, 24, 18), "lastCompVersion > 17");
    ExpectInvalidDtb(MutateU32(MutateU32(external, 20, 17), 24, 18), "version < lastCompVersion");
    ExpectInvalidDtb(MutateU32(external, 8, 36), "offDtStruct < 40");
    ExpectInvalidDtb(MutateU32(external, 8, 42), "unaligned offDtStruct");
    ExpectInvalidDtb(MutateU32(external, 12, 36), "offDtStrings < 40");
    ExpectInvalidDtb(MutateU32(external, 16, 32), "offMemRsvmap < 40");
    ExpectInvalidDtb(MutateU32(external, 16, 44), "unaligned offMemRsvmap");
    {
        uint structLen = System.Buffers.Binary.BinaryPrimitives.ReadUInt32BigEndian(external.AsSpan(36, 4));
        ExpectInvalidDtb(MutateU32(external, 36, structLen - 4), "missing FDT_END");

        byte[] nonEmptyRoot = BuildSyntheticDtb(
            structWords: [1u, 0x726f6f74u, 0u, 2u, 9u],
            stringsBytes: [0]);
        ExpectInvalidDtb(nonEmptyRoot, "non-empty root node name");

        byte[] emptyChild = BuildSyntheticDtb(
            structWords: [1u, 0u, 1u, 0u, 2u, 2u, 9u],
            stringsBytes: [0]);
        ExpectInvalidDtb(emptyChild, "empty child node name");

        byte[] badUtf8Node = BuildSyntheticDtb(
            structWords: [1u, 0u, 1u, 0xff000000u, 2u, 2u, 9u],
            stringsBytes: [0]);
        ExpectInvalidDtb(badUtf8Node, "invalid UTF-8 node name");

        byte[] dupChild = BuildSyntheticDtb(
            structWords: [1u, 0u, 1u, 0x61000000u, 2u, 1u, 0x61000000u, 2u, 2u, 9u],
            stringsBytes: [0]);
        ExpectInvalidDtb(dupChild, "duplicate child node");

        byte[] dupProp = BuildSyntheticDtb(
            structWords: [1u, 0u, 3u, 0u, 0u, 3u, 0u, 0u, 2u, 9u],
            stringsBytes: [(byte)'p', 0]);
        ExpectInvalidDtb(dupProp, "duplicate property");

        byte[] badUtf8Prop = BuildSyntheticDtb(
            structWords: [1u, 0u, 3u, 0u, 0u, 2u, 9u],
            stringsBytes: [0xff, 0]);
        ExpectInvalidDtb(badUtf8Prop, "invalid UTF-8 property name");
    }

    // Verify Write-If-Changed preserves exact file timestamps on unchanged re-export.
    DateTime beforeMtime = File.GetLastWriteTimeUtc(Path.Combine(boot, "board.dtb"));
    Thread.Sleep(25);
    Write(model, true, externalLocation: "bootloader:dtb");
    if (File.GetLastWriteTimeUtc(Path.Combine(boot, "board.dtb")) != beforeMtime)
        throw new Exception("PlatformArtifacts.Write rewrote an unchanged board.dtb and altered its mtime.");

    string cfg = File.ReadAllText(Path.Combine(boot, "stm32h7_config.h"));
    if (cfg != File.ReadAllText(Path.Combine(directDir, "stm32h7_config.h")))
        throw new Exception("Exported STM32H7 header differs from the direct output.");
    if (!System.Text.RegularExpressions.Regex.IsMatch(cfg, @"#define\s+DT_STM32H7_EXT_IRQ_COUNT\s+164\b") ||
        !cfg.Contains("#define DT_STM32H7_PLL1_M ", StringComparison.Ordinal) ||
        !cfg.Contains("#define DT_STM32H7_EARLY_CONSOLE_BAUD ", StringComparison.Ordinal) ||
        cfg.Contains("DT_STM32H7_FPU", StringComparison.Ordinal) ||
        cfg.Contains("DT_STM32H7_ENABLE_ITCM", StringComparison.Ordinal) ||
        cfg.Contains("DT_STM32H7_ENABLE_DTCM", StringComparison.Ordinal) ||
        cfg.Contains("DT_STM32H7_ENABLE_DCACHE", StringComparison.Ordinal) ||
        cfg.Contains("DT_STM32H7_MPU", StringComparison.Ordinal) ||
        cfg.Contains("DT_STM32H7_CONSOLE_RX_GPIO_PORT", StringComparison.Ordinal) ||
        cfg.Contains("DT_BOARD_DMA_", StringComparison.Ordinal))
        throw new Exception("stm32h7_config.h must merge CPU/Clock/Console/Board macros without dead macros or OS policies.");

    string customIrqHeader = Stm32H7ConfigEmitter.Emit(model with
    {
        VendorHal = model.VendorHal!
            .Select(v => v.Field == "cpu.ExtIrqCount" ? v with { Option = "150" } : v).ToArray()
    });
    if (!System.Text.RegularExpressions.Regex.IsMatch(customIrqHeader, @"#define\s+DT_STM32H7_EXT_IRQ_COUNT\s+150\b"))
        throw new Exception("Stm32H7ConfigEmitter did not honor silicon ExtIrqCount.");

    string directProfile = File.ReadAllText(Path.Combine(directDir, "product_profile.h"));
    if (!directProfile.Contains("#define OS_CFG_MAX_DEVICES 2u", StringComparison.Ordinal) ||
        !directProfile.Contains("#define OS_CFG_MAX_SESSIONS 4u", StringComparison.Ordinal) ||
        !directProfile.Contains("#define OS_CFG_UARTS_COUNT 2u", StringComparison.Ordinal) ||
        !directProfile.Contains("#define OS_CFG_UART_RX_POOL_BYTES 256u", StringComparison.Ordinal))
        throw new Exception("product_profile.h must emit chip-neutral static pool sizing bounds.");

    string dtb = System.Text.Encoding.Latin1.GetString(external);
    if (new[] { "pll-input-divider", "clock.PLL", "clock.SYSCLK", "clock.AHB", "clock.APB", "vendor-hal", "baud-rate" }.Any(dtb.Contains) ||
        !new[] { "clock-resource-id", "clock-provider-id", "kernel-hz", "st,serial-config-v1" }.All(dtb.Contains))
        throw new Exception("External board payload must preserve runtime clock references and peripheral options only.");

    Write(model, false);
    Expect("product_profile.h", "stm32h7_config.h", "platform_description.c");
    if (File.ReadAllText(Path.Combine(boot, "stm32h7_config.h")) != cfg)
        throw new Exception("Builtin must emit the exact same stm32h7_config.h.");

    Write(model, false, true);
    Expect("product_profile.h", "stm32h7_config.h", "platform_description.c", "board.dtb");
    if (!external.SequenceEqual(File.ReadAllBytes(Path.Combine(boot, "board.dtb"))))
        throw new Exception("External boot and standalone export produced different DTBs.");

    var enabled = model.EnabledNodesOfType<UartDeviceNode>().Single(node => node.Instance == model.Early.ConsoleInstance);
    PlatformHardware Change(UartDeviceNode node) =>
        model with { Nodes = model.Nodes.Select(n => n.Instance == node.Instance ? (IDeviceNode)node : n).ToArray() };
    Write(Change(enabled with { Compatible = "st,stm32h723-uart" }), false);
    var graph = File.ReadAllText(Path.Combine(boot, "platform_description.c"));
    if (!graph.Contains("\"st,stm32h7-uart\"") || graph.Contains("\"st,stm32h723-uart\"") ||
        !graph.Contains(".console_device_id = 1u,", StringComparison.Ordinal))
        throw new Exception("Sub-series compatible or console_device_id did not project into platform_description.c.");
    try
    {
        Write(Change(enabled with { Compatible = "example,unsupported" }), false);
        throw new Exception("Unsupported enabled compatible was bound to USART1.");
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("No STM32H7 UART driver") && !Directory.Exists(boot)) { }

    var hal = (enabled.Hal ?? model.VendorHal!).ToArray();
    var sampling = Array.FindIndex(hal, item => item.Field == "uart.Init.OneBitSampling");
    var changedOption = hal[sampling].Option == "UART_ONE_BIT_SAMPLE_DISABLE"
        ? "UART_ONE_BIT_SAMPLE_ENABLE" : "UART_ONE_BIT_SAMPLE_DISABLE";
    hal[sampling] = hal[sampling] with { Option = changedOption };
    var fifo = Array.FindIndex(hal, item => item.Field == "dma.rx.Init.FIFOMode");
    hal[fifo] = hal[fifo] with { Option = "DMA_FIFOMODE_ENABLE" };
    Write(Change(enabled with { Hal = hal, RxTransport = "dma", TxTransport = "dma" }), false);
    var dmaGraph = File.ReadAllText(Path.Combine(boot, "platform_description.c"));
    if (!dmaGraph.Contains(".OneBitSampling = " + changedOption, StringComparison.Ordinal))
        throw new Exception("Platform description did not follow the UART sampling option.");
    if (!dmaGraph.Contains("static const stm32h7_dma_route_hw_config k_uart0_rx_dma_hw", StringComparison.Ordinal) ||
        dmaGraph.Split("k_uart0_rx_dma_hw")[1].Split("};")[0].Contains("DMA_FIFOMODE_ENABLE", StringComparison.Ordinal))
        throw new Exception("Exported RX DMA policy disagrees with the driver's direct-mode requirement.");

    if (directProfile.Contains("OS_CFG_MAX_INIT_ENTRIES", StringComparison.Ordinal) ||
        directProfile.Contains("OS_CFG_MAX_DRIVERS", StringComparison.Ordinal))
        throw new Exception("product_profile.h must not emit obsolete ELF section array bounds.");

    // Verify Console = null & 0-UART board builds cleanly without artificial exceptions.
    {
        var headless = new BoardDeviceTree
        {
            BoardName = "headless-h723-test",
            Chip = ST.STM32.STM32H7.STM32H723.STM32H723ZGT6.Chip,
            Pll = new ST.STM32.STM32H7.STM32H723.H723ClockPlan
            {
                HseCrystalHz = 8_000_000,
                Pll1Source = ST.STM32.STM32H7.Pll1ClockSource.HseCrystal,
                Pll1M = 4, Pll1N = 275, Pll1P = 1,
                SystemSource = ST.STM32.STM32H7.SystemClockSource.Pll1P,
                CpuDivider = 1, AhbDivider = 2,
                Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
            }
        }.Build(new BoardBuildContext("headless", "devicetree/board.cs", BoardHeader: "stm32h7_config.h"));
        string headlessDir = Path.Combine(temp.FullName, "headless-generated");
        headless.EmitGeneratedFiles(headlessDir);
        string headlessCfg = File.ReadAllText(Path.Combine(headlessDir, "stm32h7_config.h"));
        string headlessDesc = File.ReadAllText(Path.Combine(headlessDir, "platform_description.c"));
        if (!headlessCfg.Contains("#define DT_STM32H7_EARLY_CONSOLE_ENABLED 0", StringComparison.Ordinal) ||
            !headlessDesc.Contains(".console_device_id = 0u,", StringComparison.Ordinal) ||
            !headlessDesc.Contains(".devices = NULL,", StringComparison.Ordinal) ||
            !headlessDesc.Contains(".device_count = 0u", StringComparison.Ordinal))
            throw new Exception("0-UART headless board did not emit clean empty platform_description.c / disabled early console.");
    }

    // Verify 4 heterogeneous UARTs on one board (Irq/Irq with omitted Dma, Dma/Dma, Rx=Dma/Tx=Irq, Rx=Pio/Tx=Dma reusing freed stream).
    {
        var chip = ST.STM32.STM32H7.STM32H723.STM32H723ZGT6.Chip;
        var mixed = new BoardDeviceTree
        {
            BoardName = "heterogeneous-h723-test",
            BouncePool = new(BlockBytes: 256, BlockCount: 8),
            Chip = chip,
            Pll = new ST.STM32.STM32H7.STM32H723.H723ClockPlan
            {
                HseCrystalHz = 8_000_000,
                Pll1Source = ST.STM32.STM32H7.Pll1ClockSource.HseCrystal,
                Pll1M = 4, Pll1N = 275, Pll1P = 1,
                SystemSource = ST.STM32.STM32H7.SystemClockSource.Pll1P,
                CpuDivider = 1, AhbDivider = 2,
                Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
            },
            Console = chip.USART1,
            Uarts =
            [
                new BoardUart(UartTransport.Irq)
                {
                    Instance = chip.USART1, Tx = chip.PA9, Rx = chip.PA10,
                    Path = "/dev/uart0", Line = UartDefaults.Line(115200)
                },
                new BoardUart(UartTransport.Dma)
                {
                    Instance = chip.USART2, Tx = chip.PD5, Rx = chip.PA3,
                    Path = "/dev/uart1", Line = UartDefaults.Line(115200),
                    RxAllowBounce = true, TxAllowBounce = true,
                    Dma = new(Rx: chip.DMA1.Stream0, Tx: chip.DMA1.Stream1)
                },
                new BoardUart
                {
                    Instance = chip.USART3, Tx = chip.PD8, Rx = chip.PD9,
                    Path = "/dev/uart2", Line = UartDefaults.Line(115200),
                    RxTransport = UartTransport.Dma, TxTransport = UartTransport.Irq,
                    RxAllowBounce = true,
                    Dma = new(Rx: chip.DMA1.Stream2)
                },
                new BoardUart
                {
                    Instance = chip.UART4, Tx = chip.PD1, Rx = chip.PD0,
                    Path = "/dev/uart3", Line = UartDefaults.Line(4800),
                    RxTransport = UartTransport.Pio, TxTransport = UartTransport.Dma,
                    TxAllowBounce = true,
                    Dma = new(Tx: chip.DMA1.Stream3)
                }
            ]
        }.Build(new BoardBuildContext("heterogeneous", "devicetree/board.cs", BoardHeader: "stm32h7_config.h"));
        string mixedDir = Path.Combine(temp.FullName, "mixed-generated");
        PlatformArtifacts.Write(mixedDir, mixed, false, true);
        string mixedTypedDir = Path.Combine(mixedDir, "generated", "typed");
        string mixedDesc = File.ReadAllText(Path.Combine(mixedTypedDir, "platform_description.c"));
        string mixedProf = File.ReadAllText(Path.Combine(mixedTypedDir, "product_profile.h"));
        _ = FdtDecoder.DecodeToJson(File.ReadAllBytes(Path.Combine(mixedTypedDir, "board.dtb")));
        if (!mixedDesc.Contains(".rx_mode = OS_TRANSPORT_MODE_IRQ,\n  .tx_mode = OS_TRANSPORT_MODE_IRQ,\n  .rx_dma = NULL,\n  .tx_dma = NULL", StringComparison.Ordinal) &&
            !mixedDesc.Contains(".rx_mode = OS_TRANSPORT_MODE_IRQ,\r\n  .tx_mode = OS_TRANSPORT_MODE_IRQ,\r\n  .rx_dma = NULL,\r\n  .tx_dma = NULL", StringComparison.Ordinal))
            throw new Exception("Irq/Irq UART without Dma did not emit NULL DMA links.");
        if (!mixedDesc.Contains(".rx_dma = &k_uart1_rx_dma,", StringComparison.Ordinal) ||
            !mixedDesc.Contains(".tx_dma = &k_uart1_tx_dma", StringComparison.Ordinal) ||
            !mixedDesc.Contains(".rx_dma = &k_uart2_rx_dma,", StringComparison.Ordinal) ||
            mixedDesc.Contains("k_uart2_tx_dma", StringComparison.Ordinal) ||
            mixedDesc.Contains("k_uart3_rx_dma", StringComparison.Ordinal) ||
            !mixedDesc.Contains(".tx_dma = &k_uart3_tx_dma", StringComparison.Ordinal))
            throw new Exception("Asymmetric per-direction DMA/IRQ/PIO UARTs did not emit exact directional DMA links.");
        if (!mixedProf.Contains("#define OS_CFG_UARTS_COUNT 4u", StringComparison.Ordinal) ||
            !mixedProf.Contains("#define OS_CFG_MAX_DMA_MAPPINGS 18u", StringComparison.Ordinal))
            throw new Exception("product_profile.h did not count DmaMappings solely for active DMA directions.");
    }

    try
    {
        Write(model with { FormatVersion = 0 }, true);
        throw new Exception("Invalid version accepted.");
    }
    catch (InvalidDataException) when (!Directory.Exists(boot)) { }
    Console.WriteLine("In-process BootArtifactsChecks passed.");
}
finally { temp.Delete(true); }

void Expect(params string[] names)
{
    if (!Directory.GetFiles(boot).Select(Path.GetFileName).Order().SequenceEqual(names.Order()))
        throw new Exception("Published files do not match the selected boot mode.");
}

void Write(IPlatformHardware hardware, bool external, bool dtb = false, string? externalLocation = null) =>
    PlatformArtifacts.Write(temp.FullName, hardware, external, dtb, externalLocation);

static byte[] MutateU32(byte[] source, int offset, uint value)
{
    byte[] copy = (byte[])source.Clone();
    System.Buffers.Binary.BinaryPrimitives.WriteUInt32BigEndian(copy.AsSpan(offset, 4), value);
    return copy;
}

static byte[] BuildSyntheticDtb(uint[] structWords, byte[] stringsBytes)
{
    const int headerSize = 40;
    const int rsvSize = 16;
    int structOff = headerSize + rsvSize;
    int structSize = structWords.Length * 4;
    int stringsOff = structOff + structSize;
    int totalSize = stringsOff + stringsBytes.Length;

    byte[] buf = new byte[totalSize];
    System.Buffers.Binary.BinaryPrimitives.WriteUInt32BigEndian(buf.AsSpan(0, 4), 0xd00dfeedu);
    System.Buffers.Binary.BinaryPrimitives.WriteUInt32BigEndian(buf.AsSpan(4, 4), (uint)totalSize);
    System.Buffers.Binary.BinaryPrimitives.WriteUInt32BigEndian(buf.AsSpan(8, 4), (uint)structOff);
    System.Buffers.Binary.BinaryPrimitives.WriteUInt32BigEndian(buf.AsSpan(12, 4), (uint)stringsOff);
    System.Buffers.Binary.BinaryPrimitives.WriteUInt32BigEndian(buf.AsSpan(16, 4), (uint)headerSize);
    System.Buffers.Binary.BinaryPrimitives.WriteUInt32BigEndian(buf.AsSpan(20, 4), 17u);
    System.Buffers.Binary.BinaryPrimitives.WriteUInt32BigEndian(buf.AsSpan(24, 4), 16u);
    System.Buffers.Binary.BinaryPrimitives.WriteUInt32BigEndian(buf.AsSpan(28, 4), 0u);
    System.Buffers.Binary.BinaryPrimitives.WriteUInt32BigEndian(buf.AsSpan(32, 4), (uint)stringsBytes.Length);
    System.Buffers.Binary.BinaryPrimitives.WriteUInt32BigEndian(buf.AsSpan(36, 4), (uint)structSize);
    for (int i = 0; i < structWords.Length; i++)
        System.Buffers.Binary.BinaryPrimitives.WriteUInt32BigEndian(buf.AsSpan(structOff + i * 4, 4), structWords[i]);
    stringsBytes.CopyTo(buf.AsSpan(stringsOff));
    return buf;
}

static void ExpectInvalidDtb(byte[] malformed, string label)
{
    try
    {
        FdtDecoder.DecodeToJson(malformed);
        throw new Exception($"Expected InvalidDataException for malformed DTB ({label}), but DecodeToJson succeeded.");
    }
    catch (InvalidDataException)
    {
    }
}
