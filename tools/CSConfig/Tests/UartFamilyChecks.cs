#:project ../Hardware/CSConfig.Hardware.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:property PublishAot=false
using System.Runtime.CompilerServices;
using System.Text.Json;
using CSConfig.Hardware;
using CSConfig.NuttX;
using CSConfig.NuttX.Families;

TestUartFamilyRefAndPackageContract();
TestUartNodeBaseFamilyConfigAndDmaCaps();
TestDynamicCacheLinePortability64BAndUncached();
TestC3Platform64ByteExternalMemoryWindowEndToEnd();
TestLineAndDelimitedValidationMatrix();
TestDmaDirectionMasterReachabilityAndDriverCaps();
TestCapacityAggregationAndDerivedBoardSubset();

Console.WriteLine("All UartFamilyChecks passed.");
return 0;

static void Assert(bool condition, string message)
{
    if (!condition)
        throw new InvalidOperationException("Assertion failed: " + message);
}

static void AssertThrows<TException>(Action action, string message) where TException : Exception
{
    try
    {
        action();
    }
    catch (TException)
    {
        return;
    }
    throw new InvalidOperationException("Expected exception " + typeof(TException).Name + ": " + message);
}

static void TestUartFamilyRefAndPackageContract()
{
    Assert(UartFamily.Ref.Name == "uart", "FamilyRef.Name mismatch.");
    Assert(UartFamily.Ref.ConfigSymbol == "OS_UART", "FamilyRef.ConfigSymbol mismatch.");
    Assert(UartFamily.Ref.DeviceType == new CType("os_uart_dev", "<nuttx/typed/backend/uart_storage.h>"),
        "FamilyRef.DeviceType mismatch.");
    Assert(UartFamily.Ref.FamilyConfigType == new CType("os_uart_family_config_t", "<nuttx/typed/backend/uart.h>"),
        "FamilyRef.FamilyConfigType mismatch.");
    Assert(UartFamily.Ref.PublicHeader == "<nuttx/typed/uart.h>", "FamilyRef.PublicHeader mismatch.");
    Assert(UartFamily.Ref.StorageHeader == "<nuttx/typed/backend/uart_storage.h>", "FamilyRef.StorageHeader mismatch.");

    IFamilyPackage pkg = UartFamily.Package;
    Assert(pkg.Family == UartFamily.Ref, "IFamilyPackage.Family must equal UartFamily.Ref.");

    var defaultLine = UartFamily.Line(115200);
    Assert(defaultLine.Baudrate == 115200 &&
           defaultLine.DataBits == 8 &&
           defaultLine.Parity == UartParity.None &&
           defaultLine.StopHalfBits == 2,
        "UartFamily.Line defaults mismatch.");

    var evenLine = UartFamily.Line(9600, UartParity.Even, dataBits: 7, stopHalfBits: 4);
    Assert(evenLine.Parity == UartParity.Even && evenLine.DataBits == 7 && evenLine.StopHalfBits == 4,
        "UartFamily.Line explicit values mismatch.");

    var raw = UartRx.Raw();
    Assert(raw.Kind == UartRxKind.Raw &&
           raw.Delimiter == UartRxDelimiter.None &&
           raw.MaxPacketBytes == 0 &&
           raw.RingBytes == UartRx.DefaultRingBytes,
        "UartRx.Raw mismatch.");

    var txOnly = UartRx.Disabled;
    Assert(txOnly.Kind == UartRxKind.Disabled && txOnly.RingBytes == 0,
        "UartRx.Disabled TX-only mismatch.");

    var delim = UartRx.Delimited(256, delimiter: UartRxDelimiter.CrLf);
    Assert(delim.Kind == UartRxKind.Delimited &&
           delim.MaxPacketBytes == 256 &&
           delim.Delimiter == UartRxDelimiter.CrLf &&
           delim.RingBytes == UartRx.DefaultRingBytes,
        "UartRx.Delimited mismatch.");

    var delimLarge = UartRx.Delimited(600, delimiter: UartRxDelimiter.Lf);
    Assert(delimLarge.RingBytes == 600 && !delimLarge.HasExplicitRingBytes,
        "UartRx.Delimited(>512) must defer cache-line rounding to the target chip.");
    var delimLarge32 = new StubUartNode("uart_delim_32", UartFamily.Line(115200), delimLarge);
    Assert(delimLarge32.EffectiveRxRingBytes == 608 && delimLarge32.Storage.Single().Align == 32u,
        "UartNodeBase on 32B chip must align auto-sized delimited ring up to 608 (32B multiple).");

    var uartDriver = new DriverRef("stub_uart_driver", "stub,uart", "<stub_uart.h>", "STUB_UART", UartFamily.Ref);
    var supDma = UartFamily.Support(uartDriver, maxDevices: 2, txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma);
    Assert(supDma.Driver == uartDriver &&
           supDma.MaxDevices == 2 &&
           supDma.Budgets is not null &&
           supDma.Budgets[UartFamily.RxBytesBudgetKey] == 1024u &&
           supDma.ExtraConfigSymbols is ["OS_DMA"],
        "UartFamily.Support(Dma) mismatch.");

    var supIrq = UartFamily.Support(uartDriver, maxDevices: 1, txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq);
    Assert(supIrq.ExtraConfigSymbols is null &&
           supIrq.Budgets![UartFamily.RxBytesBudgetKey] == 512u,
        "UartFamily.Support(Irq) must not add OS_DMA and must budget 512 rxBytes.");

    var supPoll = UartFamily.Support(uartDriver, maxDevices: 2, txTransport: TransportMode.Poll, rxTransport: TransportMode.Poll);
    Assert(supPoll.ExtraConfigSymbols is null &&
           supPoll.Budgets![UartFamily.RxBytesBudgetKey] == 0u,
        "UartFamily.Support(Poll RX) must reserve 0 rxBytes by default.");

    var otherFamily = new FamilyRef(
        "spi", "OS_SPI",
        new CType("os_spi_dev", "<nuttx/typed/backend/spi_storage.h>"),
        new CType("os_spi_family_config_t", "<nuttx/typed/backend/spi.h>"),
        "<nuttx/typed/spi.h>", "<nuttx/typed/backend/spi_storage.h>");
    var spiDriver = new DriverRef("stub_spi_driver", "stub,spi", "<stub_spi.h>", "STUB_SPI", otherFamily);
    AssertThrows<ArgumentException>(() => UartFamily.Support(spiDriver), "Support must reject non-UART driver.");
}

static void TestUartNodeBaseFamilyConfigAndDmaCaps()
{
    var dmaNode = new StubUartNode(
        "uart0",
        UartFamily.Line(115200),
        UartRx.Raw(),
        txTransport: TransportMode.Dma,
        rxTransport: TransportMode.Dma,
        txDmaMasterId: 1,
        rxDmaMasterId: 0,
        txAlignBytes: 4,
        rxAlignBytes: 2,
        txMaxStepBytes: 65535,
        rxMaxStepBytes: 32768,
        windows: StubUartNode.DefaultWindows);

    var stList = dmaNode.Storage.ToList();
    Assert(stList.Count == 1 &&
           stList[0].Bytes == 512u &&
           stList[0].Align == 32u &&
           stList[0].MemoryDomain is null,
        "UartNodeBase must request cache-line aligned normal SRAM storage for rx_ring.");

    var cfg = dmaNode.FamilyConfig as CStruct;
    Assert(cfg is not null && cfg.Type == UartFamily.Ref.FamilyConfigType,
        "FamilyConfig must be CStruct of os_uart_family_config_t.");

    var fields = cfg!.Fields.ToDictionary(f => f.Name, f => f.Value, StringComparer.Ordinal);
    Assert(!fields.ContainsKey("use_dma") &&
           fields["rx_ring"] is CRefStorage &&
           fields["rx_ring_bytes"] is CInt { Value: 512 },
        "FamilyConfig must emit rx_ring CRefStorage and rx_ring_bytes=512 without legacy flat use_dma.");
    Assert(fields["initial_line"] is CStruct lineStruct &&
           lineStruct.Type == new CType("os_uart_line", "<nuttx/typed/uart.h>"),
        "initial_line must be CStruct of os_uart_line.");
    Assert(fields["rx_mode"] is CIdent { Name: "OS_UART_RX_RAW", NumericValue: 0 }, "rx_mode mismatch.");
    Assert(fields["delimiter"] is CIdent { Name: "OS_UART_DELIMITER_NONE", NumericValue: 0 }, "delimiter mismatch.");
    Assert(fields["max_packet_bytes"] is CInt { Value: 0 }, "max_packet_bytes mismatch.");

    var dmaStruct = fields["dma"] as CStruct;
    Assert(dmaStruct is not null && dmaStruct.Type == FamilyDmaCaps.CStructType,
        "dma field must be CStruct of os_family_dma_caps.");
    var dmaFields = dmaStruct!.Fields.ToDictionary(f => f.Name, f => f.Value, StringComparer.Ordinal);
    Assert(dmaFields["tx_mode"] is CIdent { Name: "OS_TRANSPORT_DMA", NumericValue: 2 }, "tx_mode mismatch.");
    Assert(dmaFields["tx_master_id"] is CInt { Value: 1 }, "tx_master_id mismatch.");
    Assert(dmaFields["tx_align_bytes"] is CInt { Value: 4 }, "tx_align_bytes mismatch.");
    Assert(dmaFields["tx_max_step_bytes"] is CInt { Value: 65535 }, "tx_max_step_bytes mismatch.");
    Assert(dmaFields["rx_mode"] is CIdent { Name: "OS_TRANSPORT_DMA", NumericValue: 2 }, "rx_mode mismatch.");
    Assert(dmaFields["rx_master_id"] is CInt { Value: 0 }, "rx_master_id mismatch.");
    Assert(dmaFields["rx_align_bytes"] is CInt { Value: 2 }, "rx_align_bytes mismatch.");
    Assert(dmaFields["rx_max_step_bytes"] is CInt { Value: 32768 }, "rx_max_step_bytes mismatch.");

    var delimNode = new StubUartNode("uart_delim_cfg", UartFamily.Line(9600, UartParity.Even), UartRx.Delimited(256, UartRxDelimiter.CrLf));
    var delimFields = ((CStruct)delimNode.FamilyConfig).Fields.ToDictionary(f => f.Name, f => f.Value, StringComparer.Ordinal);
    Assert(delimFields["rx_mode"] is CIdent { Name: "OS_UART_RX_DELIMITED", NumericValue: 1 }, "Delimited rx_mode mismatch.");
    Assert(delimFields["delimiter"] is CIdent { Name: "OS_UART_DELIMITER_CRLF", NumericValue: 3 }, "Delimited delimiter mismatch.");
    Assert(delimFields["max_packet_bytes"] is CInt { Value: 256 }, "Delimited max_packet_bytes mismatch.");
    var delimDmaFields = ((CStruct)delimFields["dma"]).Fields.ToDictionary(f => f.Name, f => f.Value, StringComparer.Ordinal);
    Assert(delimDmaFields["tx_mode"] is CIdent { Name: "OS_TRANSPORT_IRQ", NumericValue: 1 } &&
           delimDmaFields["rx_mode"] is CIdent { Name: "OS_TRANSPORT_IRQ", NumericValue: 1 },
        "IRQ-mode UART must emit tx_mode=OS_TRANSPORT_IRQ and rx_mode=OS_TRANSPORT_IRQ.");

    var txOnlyNode = new StubUartNode(
        "uart_tx_only",
        UartFamily.Line(115200),
        UartRx.Disabled,
        txTransport: TransportMode.Dma,
        rxTransport: TransportMode.Poll,
        txDmaMasterId: 0,
        windows: StubUartNode.DefaultWindows);
    Assert(!txOnlyNode.Storage.Any(), "TX-only UART (UartRx.Disabled) must request zero RX ring storage.");
    var txOnlyFields = ((CStruct)txOnlyNode.FamilyConfig).Fields.ToDictionary(f => f.Name, f => f.Value, StringComparer.Ordinal);
    Assert(txOnlyFields["rx_mode"] is CIdent { Name: "OS_UART_RX_DISABLED", NumericValue: 2 } &&
           txOnlyFields["rx_ring"] is CNull &&
           txOnlyFields["rx_ring_bytes"] is CInt { Value: 0 },
        "TX-only UART must emit rx_mode=OS_UART_RX_DISABLED, rx_ring=CNull, and rx_ring_bytes=0.");
    var txOnlyDma = ((CStruct)txOnlyFields["dma"]).Fields.ToDictionary(f => f.Name, f => f.Value, StringComparer.Ordinal);
    Assert(txOnlyDma["tx_mode"] is CIdent { Name: "OS_TRANSPORT_DMA", NumericValue: 2 } &&
           txOnlyDma["rx_mode"] is CIdent { Name: "OS_TRANSPORT_POLL", NumericValue: 0 },
        "TX-only UART must emit tx_mode=OS_TRANSPORT_DMA and rx_mode=OS_TRANSPORT_POLL.");

    var pollRxNode = new StubUartNode(
        "uart_poll_rx",
        UartFamily.Line(115200),
        UartRx.Raw(),
        txTransport: TransportMode.Poll,
        rxTransport: TransportMode.Poll);
    Assert(!pollRxNode.Storage.Any() && pollRxNode.EffectiveRxRingBytes == 0u,
        "Poll RX UART must request zero RX ring storage.");
    var pollRxFields = ((CStruct)pollRxNode.FamilyConfig).Fields.ToDictionary(f => f.Name, f => f.Value, StringComparer.Ordinal);
    Assert(pollRxFields["rx_mode"] is CIdent { Name: "OS_UART_RX_RAW", NumericValue: 0 } &&
           pollRxFields["rx_ring"] is CNull &&
           pollRxFields["rx_ring_bytes"] is CInt { Value: 0 },
        "Poll RX UART must keep OS_UART_RX_RAW while emitting rx_ring=CNull and rx_ring_bytes=0.");
}

static void TestDynamicCacheLinePortability64BAndUncached()
{
    IReadOnlyList<MemoryWindow> windows64B =
    [
        new MemoryWindow("DRAM", 0x80000000UL, 0x80000000UL, 64UL * 1024 * 1024, 0b0011UL, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 64u)
    ];
    IReadOnlyList<MemoryWindow> windowsUncached =
    [
        new MemoryWindow("SRAM", 0x20000000UL, 0x20000000UL, 128UL * 1024, 0b0011UL, MemoryAccess.ReadWrite, CachePolicy.None, 0u)
    ];

    Assert(ChipCacheGeometry.ResolveDcacheLineBytes(windows64B) == 64u, "64B windows must resolve to 64u.");
    Assert(ChipCacheGeometry.ResolveDcacheLineBytes(windowsUncached) == 4u, "Uncached windows must floor to 4u.");

    // 64B Cortex-A / RISC-V chip: auto-delimited ring rounds 600 -> 640, Storage align == 64u
    var delim64 = new StubUartNode("u64_delim", UartFamily.Line(115200), UartRx.Delimited(600, UartRxDelimiter.Lf), windows: windows64B);
    Assert(delim64.EffectiveCacheLineBytes == 64u &&
           delim64.EffectiveRxRingBytes == 640u &&
           delim64.Storage.Single().Align == 64u,
        $"Expected 64B chip delim ring=640 align=64, got ring={delim64.EffectiveRxRingBytes} align={delim64.Storage.Single().Align}.");
    AssertValid(delim64);

    // 64B chip rejects 544 (multiple of 32, NOT 64) and accepts 576 (multiple of 64)
    AssertError(new StubUartNode("u64_bad32", UartFamily.Line(115200), UartRx.Raw(ringBytes: 544), windows: windows64B), "OSCFG_DMA_DOMAIN:");
    AssertValid(new StubUartNode("u64_ok64", UartFamily.Line(115200), UartRx.Raw(ringBytes: 576), windows: windows64B));

    // Uncached M4 chip (4B floor): auto-delimited 600 stays 600, align=4u, and 520 (not multiple of 32) is valid
    var delim4 = new StubUartNode("u4_delim", UartFamily.Line(115200), UartRx.Delimited(600, UartRxDelimiter.Lf), windows: windowsUncached);
    Assert(delim4.EffectiveCacheLineBytes == 4u &&
           delim4.EffectiveRxRingBytes == 600u &&
           delim4.Storage.Single().Align == 4u,
        $"Expected uncached 4B chip delim ring=600 align=4, got ring={delim4.EffectiveRxRingBytes} align={delim4.Storage.Single().Align}.");
    AssertValid(delim4);
    AssertValid(new StubUartNode("u4_ok520", UartFamily.Line(115200), UartRx.Raw(ringBytes: 520), windows: windowsUncached));
    AssertError(new StubUartNode("u4_bad522", UartFamily.Line(115200), UartRx.Raw(ringBytes: 522), windows: windowsUncached), "OSCFG_DMA_DOMAIN:");
}

static void TestC3Platform64ByteExternalMemoryWindowEndToEnd()
{
    // C3: Chip internal SRAM has 32B cache line while board ExternalMemoryWindows adds a 64B cache-line region.
    // A UartNodeBase that does NOT override Chip or MemoryWindows must resolve 64B consistently across
    // HardwareProfile.From (config.h OS_DCACHE_LINE_BYTES & capacity), NuttXDtbEmitter (board.dtb),
    // TypedFirmwareEmitter (g_os_uart_rx_pool), FirmwareFingerprintEmitter, and derived board subset checks.
    var mainBoard = new C3Board64BExtWindow();
    var derivedOk = new C3DerivedBoard64B(UartRx.Delimited(600, UartRxDelimiter.Lf));
    var profile = HardwareProfile.From(
        mainBoard,
        derivedBoards: [(derivedOk, "devicetree/derived_64b_ok.cs")],
        mainSourceFile: "devicetree/board_64b.cs");

    Assert(profile.ConfigSymbols.TryGetValue("OS_DCACHE_LINE_BYTES", out var dcSym) && dcSym.Value == "64",
        $"C3: Expected CONFIG_OS_DCACHE_LINE_BYTES=64, got '{dcSym?.Value ?? "<missing>"}'.");

    var uartCap = profile.GetFamilyCapacity(UartFamily.Ref);
    Assert(uartCap[UartFamily.RxBytesBudgetKey] == 640u,
        $"C3: Expected delimited 600B UART RX budget rounded to 64B -> 640u, got {uartCap[UartFamily.RxBytesBudgetKey]}.");

    byte[] fp = FirmwareFingerprintEmitter.ComputeBytes(profile);
    byte[] dtb = NuttXDtbEmitter.EmitDtb(profile.MainPlatform, fp);
    using var decodedDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(dtb));
    var uartDtbNode = decodedDoc.RootElement.GetProperty("root").GetProperty("nodes")
        .GetProperty("devices").GetProperty("nodes").GetProperty("uart0");
    uint dtbRxRingBytes = uartDtbNode.GetProperty("nodes").GetProperty("family-config")
        .GetProperty("properties").GetProperty("rx_ring_bytes").GetProperty("value").GetUInt32();
    Assert(dtbRxRingBytes == 640u,
        $"C3: Expected board.dtb /devices/uart0 family-config rx_ring_bytes=640 (matching 64B external window), got {dtbRxRingBytes}.");

    string fw = TypedFirmwareEmitter.Emit(profile, (uint)dtb.Length);
    Assert(fw.Contains("_Alignas(64u) static uint8_t g_os_uart_rx_pool[640u];", StringComparison.Ordinal),
        "C3: Expected typed_firmware.c to emit 64-byte aligned g_os_uart_rx_pool[640u].");

    // Derived board requesting 608B (32B-aligned, NOT 64B-aligned) must be rejected under 64B platform scope!
    var derivedBad = new C3DerivedBoard64B(UartRx.Raw(ringBytes: 608));
    AssertThrows<InvalidDataException>(
        () => HardwareProfile.From(mainBoard, derivedBoards: [(derivedBad, "devicetree/derived_64b_bad.cs")], mainSourceFile: "devicetree/board_64b.cs"),
        "C3: Derived board with 608B ring (not 64B aligned) must be rejected when board has 64B external memory window.");
}

static void TestLineAndDelimitedValidationMatrix()
{
    uint[] bauds = [1, 110, 9600, 115200, 921600, 12_000_000, uint.MaxValue];
    byte[] dataBitsSet = [7, 8];
    UartParity[] parities = [UartParity.None, UartParity.Even, UartParity.Odd];
    byte[] stopHalfBitsSet = [2, 3, 4];

    foreach (uint baud in bauds)
        foreach (byte db in dataBitsSet)
            foreach (UartParity parity in parities)
                foreach (byte shb in stopHalfBitsSet)
                    AssertValid(new StubUartNode("uart_mat", UartFamily.Line(baud, parity, db, shb), UartRx.Raw()));

    AssertError(new StubUartNode("1invalid", UartFamily.Line(115200), UartRx.Raw()), "OSCFG_TOPOLOGY:");
    AssertError(new StubUartNode("uart0", UartFamily.Line(0), UartRx.Raw()), "OSCFG_CLOCK_CONFLICT:");
    AssertError(new StubUartNode("uart0", UartFamily.Line(115200, dataBits: 6), UartRx.Raw()), "OSCFG_CONFIG_MISSING:");
    AssertError(new StubUartNode("uart0", UartFamily.Line(115200, dataBits: 9), UartRx.Raw()), "OSCFG_CONFIG_MISSING:");
    AssertError(new StubUartNode("uart0", UartFamily.Line(115200, stopHalfBits: 1), UartRx.Raw()), "OSCFG_CONFIG_MISSING:");
    AssertError(new StubUartNode("uart0", UartFamily.Line(115200, stopHalfBits: 5), UartRx.Raw()), "OSCFG_CONFIG_MISSING:");
    AssertError(new StubUartNode("uart_bad_par", UartFamily.Line(115200, (UartParity)99), UartRx.Raw()), "OSCFG_CONFIG_MISSING:");

    AssertValid(new StubUartNode("uart_delim_ok", UartFamily.Line(9600), UartRx.Delimited(256, UartRxDelimiter.Lf)));
    AssertError(new StubUartNode("uart_delim_zero", UartFamily.Line(9600), UartRx.Delimited(0, UartRxDelimiter.Lf)), "OSCFG_CONFIG_MISSING:");
    AssertError(new StubUartNode("uart_delim_none", UartFamily.Line(9600), UartRx.Delimited(256, UartRxDelimiter.None)), "OSCFG_CONFIG_MISSING:");
    AssertError(new StubUartNode("uart_bad_delim", UartFamily.Line(115200), new UartRxMode(UartRxKind.Delimited, 128, (UartRxDelimiter)99)), "OSCFG_CONFIG_MISSING:");
    AssertError(new StubUartNode("uart_bad_kind", UartFamily.Line(115200), new UartRxMode((UartRxKind)99)), "OSCFG_CONFIG_MISSING:");
    AssertError(new StubUartNode("uart_raw_delim", UartFamily.Line(9600), new UartRxMode(UartRxKind.Raw, 0, UartRxDelimiter.Lf)), "OSCFG_CONFIG_MISSING:");
    AssertError(new StubUartNode("uart_raw_maxpkt", UartFamily.Line(9600), new UartRxMode(UartRxKind.Raw, 64, UartRxDelimiter.None)), "OSCFG_CONFIG_MISSING:");
    AssertValid(new StubUartNode("uart_tx_only_ok", UartFamily.Line(115200), UartRx.Disabled));
    AssertValid(new StubUartNode("uart_poll_delim_ok", UartFamily.Line(115200), UartRx.Delimited(64, UartRxDelimiter.CrLf),
        txTransport: TransportMode.Poll, rxTransport: TransportMode.Poll));
    AssertError(new StubUartNode("uart_poll_explicit_ring", UartFamily.Line(115200), UartRx.Raw(ringBytes: 256),
        txTransport: TransportMode.Poll, rxTransport: TransportMode.Poll), "OSCFG_CONFIG_MISSING:");
    AssertError(new StubUartNode("uart_irq_zero_ring", UartFamily.Line(115200), UartRx.Raw(ringBytes: 0),
        txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq), "OSCFG_CONFIG_MISSING:");
    AssertError(new StubUartNode("uart_unaligned_ring", UartFamily.Line(115200), UartRx.Raw(ringBytes: 500)), "OSCFG_DMA_DOMAIN:");
    AssertError(new StubUartNode("uart_delim_small_ring", UartFamily.Line(115200), UartRx.Delimited(512, UartRxDelimiter.Lf, ringBytes: 256)), "OSCFG_CONFIG_MISSING:");
    AssertError(new StubUartNode("uart_delim_txonly", UartFamily.Line(115200), UartRx.Delimited(256, UartRxDelimiter.Lf, ringBytes: 0)), "OSCFG_CONFIG_MISSING:");
}

static void TestDmaDirectionMasterReachabilityAndDriverCaps()
{
    var windows = StubUartNode.DefaultWindows;

    // Pass: full-duplex DMA and asymmetric RX-only / TX-only / Poll+Dma combinations
    AssertValid(new StubUartNode("u_full", UartFamily.Line(115200), UartRx.Raw(),
        txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma,
        txDmaMasterId: 0, rxDmaMasterId: 1, windows: windows));
    AssertValid(new StubUartNode("u_rx_only", UartFamily.Line(115200), UartRx.Raw(),
        txTransport: TransportMode.Irq, rxTransport: TransportMode.Dma,
        txDmaMasterId: null, rxDmaMasterId: 2, windows: windows));
    AssertValid(new StubUartNode("u_tx_only", UartFamily.Line(115200), UartRx.Raw(),
        txTransport: TransportMode.Dma, rxTransport: TransportMode.Poll,
        txDmaMasterId: 0, rxDmaMasterId: null, windows: windows));

    // Fail: TransportMode.Dma without master bound, or Poll/Irq with stray DMA master bound
    AssertError(new StubUartNode("u_no_masters", UartFamily.Line(115200), UartRx.Raw(),
        txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma,
        txDmaMasterId: null, rxDmaMasterId: null, windows: windows),
        "OSCFG_DMA_DOMAIN:");
    AssertError(new StubUartNode("u_stray_tx_dma", UartFamily.Line(115200), UartRx.Raw(),
        txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq,
        txDmaMasterId: 0, windows: windows),
        "OSCFG_CONFIG_MISSING:");
    AssertError(new StubUartNode("u_stray_rx_dma", UartFamily.Line(115200), UartRx.Raw(),
        txTransport: TransportMode.Poll, rxTransport: TransportMode.Poll,
        rxDmaMasterId: 0, windows: windows),
        "OSCFG_CONFIG_MISSING:");

    // Fail: master 5 cannot reach any ReadWrite window in DefaultWindows (masks are 0, 0b0011, 0b0100)
    AssertError(new StubUartNode("u_unreach_rx", UartFamily.Line(115200), UartRx.Raw(),
        txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma,
        txDmaMasterId: 0, rxDmaMasterId: 5, windows: windows),
        "OSCFG_DMA_DOMAIN:");
    AssertError(new StubUartNode("u_unreach_tx", UartFamily.Line(115200), UartRx.Raw(),
        txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma,
        txDmaMasterId: 5, rxDmaMasterId: 0, windows: windows),
        "OSCFG_DMA_DOMAIN:");

    // Fail: master >= 64 and non-power-of-two alignments
    var allMaskWin = new[]
    {
        new MemoryWindow("AXI_SRAM", 0x24000000, 0x24000000, 64 * 1024, ulong.MaxValue, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32)
    };
    foreach (uint oobMaster in new uint[] { 64, 65, uint.MaxValue })
    {
        AssertError(new StubUartNode("u_oob", UartFamily.Line(115200), UartRx.Raw(),
            txTransport: TransportMode.Irq, rxTransport: TransportMode.Dma,
            rxDmaMasterId: oobMaster, windows: allMaskWin),
            "OSCFG_DMA_DOMAIN:");
    }
    AssertError(new StubUartNode("u_align0", UartFamily.Line(115200), UartRx.Raw(),
        txTransport: TransportMode.Irq, rxTransport: TransportMode.Dma,
        rxDmaMasterId: 0, rxAlignBytes: 0, windows: allMaskWin),
        "OSCFG_DMA_DOMAIN:");
    AssertError(new StubUartNode("u_align3", UartFamily.Line(115200), UartRx.Raw(),
        txTransport: TransportMode.Dma, rxTransport: TransportMode.Irq,
        txDmaMasterId: 0, txAlignBytes: 3, windows: allMaskWin),
        "OSCFG_DMA_DOMAIN:");

    // 64-bit boundary master bits 0, 31, 32, 63
    foreach (uint bit in new uint[] { 0, 31, 32, 63 })
    {
        var singleWin = new[]
        {
            new MemoryWindow("SRAM", 0x30000000, 0x30000000, 64 * 1024, 1UL << (int)bit, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32)
        };
        AssertValid(new StubUartNode("u_bit_ok", UartFamily.Line(115200), UartRx.Raw(),
            txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma,
            txDmaMasterId: bit, rxDmaMasterId: bit, windows: singleWin));
    }

    // ADR-005 §3.1: DriverRef SupportsPoll / SupportsIrq / SupportsDma three-tier enforcement
    var irqOnlyDriver = new DriverRef(
        "irq_only_uart_driver", "stub,irq-uart", "<irq_uart.h>", "IRQ_UART", UartFamily.Ref,
        SupportsPoll: false, SupportsIrq: true, SupportsDma: false);
    var dmaOnlyDriver = new DriverRef(
        "dma_only_uart_driver", "stub,dma-uart", "<dma_uart.h>", "DMA_UART", UartFamily.Ref,
        SupportsPoll: false, SupportsIrq: false, SupportsDma: true);
    var pollOnlyDriver = new DriverRef(
        "poll_only_uart_driver", "stub,poll-uart", "<poll_uart.h>", "POLL_UART", UartFamily.Ref,
        SupportsPoll: true, SupportsIrq: false, SupportsDma: false);

    AssertValid(new StubUartNode("u_irq_ok", UartFamily.Line(115200), UartRx.Raw(),
        txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq, driverOverride: irqOnlyDriver));
    AssertError(new StubUartNode("u_irq_bad_dma", UartFamily.Line(115200), UartRx.Raw(),
        txTransport: TransportMode.Irq, rxTransport: TransportMode.Dma,
        rxDmaMasterId: 0, windows: windows, driverOverride: irqOnlyDriver),
        "OSCFG_CONFIG_MISSING:");
    AssertError(new StubUartNode("u_irq_bad_poll", UartFamily.Line(115200), UartRx.Raw(),
        txTransport: TransportMode.Poll, rxTransport: TransportMode.Irq, driverOverride: irqOnlyDriver),
        "OSCFG_CONFIG_MISSING:");

    AssertValid(new StubUartNode("u_poll_ok", UartFamily.Line(115200), UartRx.Raw(),
        txTransport: TransportMode.Poll, rxTransport: TransportMode.Poll, driverOverride: pollOnlyDriver));
    AssertError(new StubUartNode("u_poll_bad_irq", UartFamily.Line(115200), UartRx.Raw(),
        txTransport: TransportMode.Irq, rxTransport: TransportMode.Poll, driverOverride: pollOnlyDriver),
        "OSCFG_CONFIG_MISSING:");

    AssertValid(new StubUartNode("u_dma_ok", UartFamily.Line(115200), UartRx.Raw(),
        txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma,
        txDmaMasterId: 0, rxDmaMasterId: 0, windows: windows, driverOverride: dmaOnlyDriver));
    AssertError(new StubUartNode("u_dma_bad_irq", UartFamily.Line(115200), UartRx.Raw(),
        txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq, driverOverride: dmaOnlyDriver),
        "OSCFG_CONFIG_MISSING:");
    AssertError(new StubUartNode("u_dma_half_irq", UartFamily.Line(115200), UartRx.Raw(),
        txTransport: TransportMode.Irq, rxTransport: TransportMode.Dma,
        txDmaMasterId: null, rxDmaMasterId: 0, windows: windows, driverOverride: dmaOnlyDriver),
        "OSCFG_CONFIG_MISSING:");
}

static void TestCapacityAggregationAndDerivedBoardSubset()
{
    IFamilyPackage pkg = UartFamily.Package;

    var mainDevices = new IDeviceNode[]
    {
        new StubUartNode("uart0", UartFamily.Line(115200), UartRx.Raw(),
            txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, txDmaMasterId: 0, rxDmaMasterId: 0),
        new StubUartNode("uart1", UartFamily.Line(9600), UartRx.Raw())
    };

    var extraUartDriver = new DriverRef("extra_uart_driver", "stub,extra-uart", "<extra_uart.h>", "EXTRA_UART", UartFamily.Ref);
    var spiFamily = new FamilyRef(
        "spi", "OS_SPI",
        new CType("os_spi_dev", "<nuttx/typed/backend/spi_storage.h>"),
        new CType("os_spi_family_config_t", "<nuttx/typed/backend/spi.h>"),
        "<nuttx/typed/spi.h>", "<nuttx/typed/backend/spi_storage.h>");
    var spiDriver = new DriverRef("stub_spi_driver", "stub,spi", "<stub_spi.h>", "STUB_SPI", spiFamily);

    var alsoSupport = new[]
    {
        UartFamily.Support(extraUartDriver, maxDevices: 1),
        new DriverSupport(spiDriver, MaxDevices: 2)
    };

    var mergeCtx = new ValidationContext();
    var merged = pkg.MergeCapacity(mainDevices, alsoSupport, [], mergeCtx);
    Assert(!mergeCtx.HasErrors, "Valid MergeCapacity must not produce errors.");
    Assert(merged.Count == 2 &&
           merged[UartFamily.DevicesBudgetKey] == 3 &&
           merged[UartFamily.RxBytesBudgetKey] == 1536,
        $"Expected merged UART capacity devices=3, rxBytes=1536; got devices={merged[UartFamily.DevicesBudgetKey]}, rxBytes={merged[UartFamily.RxBytesBudgetKey]}.");

    // Derived board at exact aggregated capacity boundary -> PASS
    var derivedExact = new IDeviceNode[]
    {
        new StubUartNode("uart0", UartFamily.Line(115200), UartRx.Raw()),
        new StubUartNode("uart1", UartFamily.Line(9600), UartRx.Raw()),
        new StubUartNode("uart2", UartFamily.Line(9600), UartRx.Raw())
    };
    var exactCtx = new ValidationContext();
    Assert(pkg.CheckSubset(derivedExact, merged, exactCtx, new SourceRef("derived.cs", "Devices")) && !exactCtx.HasErrors,
        "Derived board at exact aggregated boundary must pass.");

    // Fail: derived exceeds rxBytes within device limit
    var overRxBoard = new IDeviceNode[]
    {
        new StubUartNode("uart0", UartFamily.Line(115200), UartRx.Raw(ringBytes: 1024)),
        new StubUartNode("uart1", UartFamily.Line(9600), UartRx.Raw(ringBytes: 1024))
    };
    var overRxCtx = new ValidationContext();
    Assert(!pkg.CheckSubset(overRxBoard, merged, overRxCtx, new SourceRef("derived-rx.cs", "Devices")) &&
           overRxCtx.Errors.Any(e => e.Category == "OSCFG_CONFIG_MISSING"),
        "Derived board exceeding rxBytes capacity must fail OSCFG_CONFIG_MISSING.");

    // Raised Firmware.Capacity -> PASS (extra device slot gets automatic DefaultRingBytes headroom)
    var raisedCtx = new ValidationContext();
    var raisedCap = pkg.MergeCapacity(mainDevices, alsoSupport, [UartFamily.Max(devices: 4)], raisedCtx);
    Assert(!raisedCtx.HasErrors && raisedCap["devices"] == 4 && raisedCap["rxBytes"] == 2048,
        "Raised Firmware.Capacity mismatch.");

    // Fail: derived exceeds devices
    var overDevicesCap = new Dictionary<string, uint> { ["devices"] = 2, ["rxBytes"] = 2048 };
    var overDevicesBoard = new IDeviceNode[]
    {
        new StubUartNode("u0", UartFamily.Line(9600), UartRx.Raw()),
        new StubUartNode("u1", UartFamily.Line(9600), UartRx.Raw()),
        new StubUartNode("u2", UartFamily.Line(9600), UartRx.Raw())
    };
    var overDevicesCtx = new ValidationContext();
    Assert(!pkg.CheckSubset(overDevicesBoard, overDevicesCap, overDevicesCtx, new SourceRef("derived-b.cs", "Devices")),
        "CheckSubset must return false when device count exceeds capacity.");
    Assert(overDevicesCtx.Errors.Any(e => e.Format().StartsWith("derived-b.cs:Devices OSCFG_CONFIG_MISSING:", StringComparison.Ordinal)),
        "Derived device overflow must emit OSCFG_CONFIG_MISSING.");

    // Fail: Firmware.Capacity below main board usage + AlsoSupport, unaligned rxBytes, or unknown key
    var belowDevicesCtx = new ValidationContext();
    pkg.MergeCapacity(mainDevices, [], [UartFamily.Max(devices: 1)], belowDevicesCtx);
    Assert(belowDevicesCtx.Errors.Any(e => e.Category == "OSCFG_CONFIG_MISSING"),
        "Firmware.Capacity devices below main board must emit OSCFG_CONFIG_MISSING.");

    var belowRxCtx = new ValidationContext();
    pkg.MergeCapacity(mainDevices, [], [UartFamily.Max(rxBytes: 512)], belowRxCtx);
    Assert(belowRxCtx.Errors.Any(e => e.Category == "OSCFG_CONFIG_MISSING"),
        "Firmware.Capacity rxBytes below main board must emit OSCFG_CONFIG_MISSING.");

    var unalignedRxCtx = new ValidationContext();
    pkg.MergeCapacity(mainDevices, [], [UartFamily.Max(rxBytes: 1500)], unalignedRxCtx);
    Assert(unalignedRxCtx.Errors.Any(e => e.Category == "OSCFG_DMA_DOMAIN"),
        "Unaligned Firmware.Capacity rxBytes must emit OSCFG_DMA_DOMAIN.");

    var unalignedSupportDriver = new DriverRef("sup_uart_drv", "stub,sup-uart", "<stub_uart.h>", "STUB_UART", UartFamily.Ref);
    var unalignedSupportCtx = new ValidationContext();
    pkg.MergeCapacity(mainDevices, [UartFamily.Support(unalignedSupportDriver, rxBytes: 500)], [], unalignedSupportCtx);
    Assert(unalignedSupportCtx.Errors.Any(e => e.Category == "OSCFG_DMA_DOMAIN"),
        "Unaligned Firmware.AlsoSupport rxBytes must emit OSCFG_DMA_DOMAIN.");

    var unknownKeyCtx = new ValidationContext();
    pkg.MergeCapacity([], [], [new FamilyCapacity(UartFamily.Ref, new Dictionary<string, uint> { ["bogusKey"] = 1024 })], unknownKeyCtx);
    Assert(unknownKeyCtx.Errors.Any(e => e.Category == "OSCFG_CONFIG_MISSING"),
        "Unknown capacity key must be rejected with OSCFG_CONFIG_MISSING.");

    // BuildStoragePools emits g_os_uart_devs + cache-line-aligned g_os_uart_rx_pool in normal Cacheable SRAM (zero .bss.dma_nc_*)
    var pools = pkg.BuildStoragePools(merged, mainDevices);
    Assert(pools.Count == 2 &&
           pools[0].Symbol == "g_os_uart_devs" &&
           pools[0].Count == 3 &&
           pools[0].ElementType == UartFamily.Ref.DeviceType &&
           pools[0].MemoryDomain is null &&
           pools[1].Symbol == "g_os_uart_rx_pool" &&
           pools[1].Count == 1536 &&
           pools[1].Align == 32 &&
           pools[1].MemoryDomain is null,
        $"BuildStoragePools must emit g_os_uart_devs and 32B cache-line-aligned g_os_uart_rx_pool (got align={pools[1].Align}).");

    // Explicit 64B and 128B cache lines and uncached 4B floor propagate directly without hardcoded 64B floor
    var pools64 = pkg.BuildStoragePools(merged, mainDevices, cacheLineBytes: 64u);
    Assert(pools64.Count == 2 && pools64[1].Align == 64u,
        $"Expected 64B pool alignment for cacheLineBytes=64, got {pools64[1].Align}.");
    var pools128 = pkg.BuildStoragePools(merged, mainDevices, cacheLineBytes: 128u);
    Assert(pools128.Count == 2 && pools128[1].Align == 128u,
        $"Expected 128B pool alignment for cacheLineBytes=128, got {pools128[1].Align}.");
    var pools4 = pkg.BuildStoragePools(merged, mainDevices, cacheLineBytes: 4u);
    Assert(pools4.Count == 2 && pools4[1].Align == ChipCacheGeometry.MinDmaAlignBytes,
        $"Expected {ChipCacheGeometry.MinDmaAlignBytes}B pool alignment for uncached cacheLineBytes=4, got {pools4[1].Align}.");

    // TX-only / Poll RX firmware (rxBytes=0) omits g_os_uart_rx_pool cleanly
    var txOnlyCap = new Dictionary<string, uint> { ["devices"] = 1, ["rxBytes"] = 0 };
    var txOnlyPools = pkg.BuildStoragePools(txOnlyCap, [new StubUartNode("u_tx", UartFamily.Line(115200), UartRx.Disabled)]);
    Assert(txOnlyPools.Count == 1 && txOnlyPools[0].Symbol == "g_os_uart_devs",
        "TX-only firmware (rxBytes=0) must omit g_os_uart_rx_pool.");
}

static void AssertValid(UartNodeBase node)
{
    var ctx = new ValidationContext();
    node.Validate(ctx);
    Assert(!ctx.HasErrors, $"Expected valid node '{node.Name}', got errors: {string.Join("; ", ctx.Errors)}");
}

static void AssertError(UartNodeBase node, string expectedPrefixOrCategory)
{
    var ctx = new ValidationContext();
    node.Validate(ctx);
    Assert(ctx.HasErrors, $"Expected validation error '{expectedPrefixOrCategory}' for node '{node.Name}', but got none.");
    Assert(ctx.Errors.Any(e => e.Format().Contains(expectedPrefixOrCategory, StringComparison.Ordinal)),
        $"Expected diagnostic containing '{expectedPrefixOrCategory}', got: {string.Join("; ", ctx.Errors)}");
}

sealed record StubUartNode : UartNodeBase
{
    private static readonly DriverRef StubDriver = new(
        "stub_uart_driver", "stub,uart", "<stub_uart.h>", "STUB_UART", UartFamily.Ref);

    public static readonly IReadOnlyList<MemoryWindow> DefaultWindows =
    [
        new MemoryWindow("FLASH",    0x08000000, 0x08000000, 1024 * 1024, 0b0001UL, MemoryAccess.ReadExecute, CachePolicy.WriteThrough, 32),
        new MemoryWindow("DTCM",     0x20000000, 0x20000000,  128 * 1024, 0b0000UL, MemoryAccess.ReadWrite,   CachePolicy.None,         0),
        new MemoryWindow("D2_SRAM1", 0x30000000, 0x30000000,  128 * 1024, 0b0011UL, MemoryAccess.ReadWrite,   CachePolicy.WriteBack,    32),
        new MemoryWindow("D3_SRAM4", 0x38000000, 0x38000000,   32 * 1024, 0b0100UL, MemoryAccess.ReadWrite,   CachePolicy.WriteBack,    32)
    ];

    private readonly DriverRef driver;
    private readonly IReadOnlyList<MemoryWindow> windows;
    private readonly TransportMode txTransport;
    private readonly TransportMode rxTransport;
    private readonly uint? txDmaMasterId;
    private readonly uint? rxDmaMasterId;
    private readonly ushort txAlignBytes;
    private readonly ushort rxAlignBytes;
    private readonly uint txMaxStepBytes;
    private readonly uint rxMaxStepBytes;

    public StubUartNode(
        string name,
        UartLineConfig line,
        UartRxMode rxMode,
        TransportMode txTransport = TransportMode.Irq,
        TransportMode rxTransport = TransportMode.Irq,
        uint? txDmaMasterId = null,
        uint? rxDmaMasterId = null,
        ushort txAlignBytes = 1,
        ushort rxAlignBytes = 1,
        uint txMaxStepBytes = 65535,
        uint rxMaxStepBytes = 65535,
        IReadOnlyList<MemoryWindow>? windows = null,
        DriverRef? driverOverride = null,
        SourceRef? source = null)
        : base(name, source ?? new SourceRef("stub_board.cs", name))
    {
        Line = line;
        RxMode = rxMode;
        this.driver = driverOverride ?? StubDriver;
        this.windows = windows ?? DefaultWindows;
        this.txTransport = txTransport;
        this.rxTransport = rxTransport;
        this.txDmaMasterId = txDmaMasterId;
        this.rxDmaMasterId = rxDmaMasterId;
        this.txAlignBytes = txAlignBytes;
        this.rxAlignBytes = rxAlignBytes;
        this.txMaxStepBytes = txMaxStepBytes;
        this.rxMaxStepBytes = rxMaxStepBytes;
    }

    public override TransportMode TxTransport => txTransport;
    public override TransportMode RxTransport => rxTransport;
    public override DriverRef Driver => driver;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => new CStruct(Driver.ConfigType, []);
    protected override IReadOnlyList<MemoryWindow> MemoryWindows => windows;
    protected override uint? TxDmaMasterId => txDmaMasterId;
    protected override uint? RxDmaMasterId => rxDmaMasterId;
    protected override ushort TxDmaAlignBytes => txAlignBytes;
    protected override ushort RxDmaAlignBytes => rxAlignBytes;
    protected override uint TxDmaMaxStepBytes => txMaxStepBytes;
    protected override uint RxDmaMaxStepBytes => rxMaxStepBytes;
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed class C3Chip32BInternal : IChip
{
    public string Name => "c3_stub_32b";
    public string Architecture => "arm";
    public IReadOnlyDictionary<string, string> Identity { get; } = new Dictionary<string, string>(StringComparer.Ordinal)
    {
        ["arch_family"] = "armv7-m",
        ["chip_id"] = "c3_stub",
        ["part"] = "c3_stub_32b",
        ["core"] = "cortex-m7",
        ["isa"] = "thumb",
        ["flash_bytes"] = "1048576"
    };
    public IReadOnlyList<MemoryWindow> MemoryWindows { get; } =
    [
        new MemoryWindow("FLASH", 0x08000000UL, 0x08000000UL, 1024UL * 1024, 0b0001UL, MemoryAccess.ReadExecute, CachePolicy.WriteThrough, 32u),
        new MemoryWindow("SRAM",  0x24000000UL, 0x24000000UL,  512UL * 1024, 0b0011UL, MemoryAccess.ReadWrite,   CachePolicy.WriteBack,    32u)
    ];
    public IReadOnlyList<IProviderNode> Providers => [];
}

sealed class C3ClockPlan : IClockPlan
{
    public ulong SystemClockHz => 400_000_000UL;
    public CValue Config => new CStruct(new CType("c3_clock_cfg", "<c3_clock.h>"), [new CField("sysclk_hz", new CInt(400_000_000UL, CIntKind.U32))]);
    public void Validate(ValidationContext ctx, IChip chip) { }
}

sealed record C3ScopeUartNode : UartNodeBase
{
    private static readonly DriverRef C3UartDriver = new(
        "c3_uart_driver", "stub,c3-uart", "<c3_uart.h>", "C3_UART", UartFamily.Ref);

    public C3ScopeUartNode(string name, UartRxMode rxMode) : base(name)
    {
        Line = UartFamily.Line(115200);
        RxMode = rxMode;
    }

    // Deliberately does NOT override Chip or MemoryWindows: relies on Bind(ctx.Chip) + FamilyDmaValidation platform scope!
    public override TransportMode TxTransport => TransportMode.Dma;
    public override TransportMode RxTransport => TransportMode.Dma;
    public override DriverRef Driver => C3UartDriver;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => new CStruct(C3UartDriver.ConfigType, [new CField("base", new CInt(0x40011000UL, CIntKind.U32))]);
    protected override uint? TxDmaMasterId => 0u;
    protected override uint? RxDmaMasterId => 1u;
    protected override ushort TxDmaAlignBytes => 1;
    protected override ushort RxDmaAlignBytes => 1;
    protected override uint TxDmaMaxStepBytes => 65535u;
    protected override uint RxDmaMaxStepBytes => 65535u;
}

sealed class C3Board64BExtWindow : BoardDefinition
{
    private static readonly IChip Chip32B = new C3Chip32BInternal();
    private static readonly IClockPlan ClockObj = new C3ClockPlan();

    public override string Name => "c3-board-64b-ext";
    public override IChip Chip => Chip32B;
    public override IClockPlan Clock => ClockObj;
    public override IReadOnlyList<MemoryWindow> ExternalMemoryWindows { get; } =
    [
        new MemoryWindow("EXT_SDRAM_64B", 0xC0000000UL, 0xC0000000UL, 16UL * 1024 * 1024, 0b0011UL, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 64u)
    ];
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new C3ScopeUartNode("uart0", UartRx.Delimited(600, UartRxDelimiter.Lf))
    ];
    public override Aliases Aliases => [Alias.Required("debug", "uart0")];
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 16u * 1024u)
    };
}

sealed class C3DerivedBoard64B(UartRxMode rxMode) : DerivedBoard<C3Board64BExtWindow>
{
    public override string Name => "c3-derived-64b";
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new C3ScopeUartNode("uart0", rxMode)
    ];
}
