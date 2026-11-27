#:project ../Hardware/CSConfig.Hardware.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:property PublishAot=false
using System.Numerics;
using CSConfig.Hardware;
using CSConfig.NuttX.Families;

TestUartFamilyRefAndPackageContract();
TestUartNodeBaseFamilyConfigAndStorage();
TestTenMsRxRingBufferBudgetAndBoundaries();
TestDmaAlignmentAndMemoryDomainReachability();
TestDelimitedPacketCapValidation();
TestCapacityAggregationAndDerivedBoardSubset();
TestHighBaudrateAndFullLineMatrix();
TestDmaMasterMask64BitBoundariesAndCacheLines();
TestAccessFlagsAndNoDmaDomainValidation();
TestBuildStoragePoolsHeadroomAlignOverflowAndCollisions();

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

    var raw = UartRx.Raw(512);
    Assert(raw.Kind == UartRxKind.Raw && raw.RingBytes == 512 && raw.Delimiter == UartRxDelimiter.None && raw.MaxPacketBytes == 0,
        "UartRx.Raw mismatch.");

    var delim = UartRx.Delimited(256, packets: 4, delimiter: UartRxDelimiter.CrLf);
    Assert(delim.Kind == UartRxKind.Delimited &&
           delim.RingBytes == 1024 &&
           delim.MaxPacketBytes == 256 &&
           delim.Packets == 4 &&
           delim.Delimiter == UartRxDelimiter.CrLf,
        "UartRx.Delimited mismatch.");

    var uartDriver = new DriverRef("stub_uart_driver", "stub,uart", "<stub_uart.h>", "STUB_UART", UartFamily.Ref);
    var sup = UartFamily.Support(uartDriver, maxDevices: 2, rxBytes: 1024, useDma: true);
    Assert(sup.Driver == uartDriver &&
           sup.MaxDevices == 2 &&
           sup.Budgets?[UartFamily.RxBytesBudgetKey] == 1024 &&
           sup.ExtraConfigSymbols is ["OS_DMA"],
        "UartFamily.Support mismatch.");

    var otherFamily = new FamilyRef(
        "spi", "OS_SPI",
        new CType("os_spi_dev", "<nuttx/typed/backend/spi_storage.h>"),
        new CType("os_spi_family_config_t", "<nuttx/typed/backend/spi.h>"),
        "<nuttx/typed/spi.h>", "<nuttx/typed/backend/spi_storage.h>");
    var spiDriver = new DriverRef("stub_spi_driver", "stub,spi", "<stub_spi.h>", "STUB_SPI", otherFamily);
    AssertThrows<ArgumentException>(() => UartFamily.Support(spiDriver), "Support must reject non-UART driver.");
    AssertThrows<ArgumentException>(() => UartFamily.Max(), "Max must reject empty limits.");
}

static void TestUartNodeBaseFamilyConfigAndStorage()
{
    var dmaNode = new StubUartNode(
        "uart0",
        UartFamily.Line(115200),
        UartRx.Raw(512),
        useDma: true,
        rxMemoryDomain: "D2_SRAM1",
        rxDmaMasterId: 0,
        windows: StubUartNode.DefaultWindows);

    var storage = dmaNode.Storage.ToArray();
    Assert(storage.Length == 1, "UartNodeBase must request 1 StorageRequest.");
    Assert(storage[0] == new StorageRequest("uart0_rx_ring", 512, 32, "D2_SRAM1"),
        $"Unexpected StorageRequest: {storage[0]}.");

    var cfg = dmaNode.FamilyConfig as CStruct;
    Assert(cfg is not null && cfg.Type == UartFamily.Ref.FamilyConfigType,
        "FamilyConfig must be CStruct of os_uart_family_config_t.");

    var fields = cfg!.Fields.ToDictionary(f => f.Name, f => f.Value, StringComparer.Ordinal);
    Assert(fields["initial_line"] is CStruct lineStruct &&
           lineStruct.Type == new CType("os_uart_line", "<nuttx/typed/uart.h>"),
        "initial_line must be CStruct of os_uart_line.");
    Assert(fields["rx_ring"] is CRefStorage refStorage && ReferenceEquals(refStorage.Storage, storage[0]),
        "rx_ring must reference the exact StorageRequest instance from Storage.");
    Assert(fields["rx_ring_bytes"] is CInt { Value: 512 }, "rx_ring_bytes mismatch.");
    Assert(fields["rx_mode"] is CIdent { Name: "OS_UART_RX_RAW", NumericValue: 0 }, "rx_mode mismatch.");
    Assert(fields["delimiter"] is CIdent { Name: "OS_UART_DELIMITER_NONE", NumericValue: 0 }, "delimiter mismatch.");
    Assert(fields["max_packet_bytes"] is CInt { Value: 0 }, "max_packet_bytes mismatch.");
    Assert(fields["use_dma"] is CBool { Value: true }, "use_dma mismatch.");

    var irqNode = new StubUartNode("uart1", UartFamily.Line(9600, UartParity.Even), UartRx.Delimited(256, 4));
    var irqStorage = irqNode.Storage.Single();
    Assert(irqStorage.MemoryDomain is null && irqStorage.Align == 32,
        "Non-DMA node without domain must propagate null MemoryDomain and Align=32.");

    var wideCacheNode = new StubUartNode(
        "uart2",
        UartFamily.Line(115200),
        UartRx.Raw(512),
        cacheLineOverride: 64);
    Assert(wideCacheNode.Storage.Single().Align == 64, "CacheLineBytes override must govern Storage Align.");
}

static void TestTenMsRxRingBufferBudgetAndBoundaries()
{
    // 8N1 @ 115200: ceil(115200 * 10 / (10 * 1000)) = 116
    AssertValid(new StubUartNode("uart0", UartFamily.Line(115200), UartRx.Raw(116)));
    AssertError(new StubUartNode("uart0", UartFamily.Line(115200), UartRx.Raw(115), source: new SourceRef("board.cs", "uart0")),
        "board.cs:uart0 OSCFG_CONFIG_MISSING:");

    // 8O1 @ 115200: 11 bits/frame (22 half-bits), ceil(115200 / 1100) = 105
    AssertValid(new StubUartNode("uart0", UartFamily.Line(115200, UartParity.Odd), UartRx.Raw(105)));
    AssertError(new StubUartNode("uart0", UartFamily.Line(115200, UartParity.Odd), UartRx.Raw(104)),
        "OSCFG_CONFIG_MISSING:");

    // 8N1.5 @ 115200: 10.5 bits/frame (21 half-bits), ceil(115200 / 1050) = 110
    AssertValid(new StubUartNode("uart0", UartFamily.Line(115200, stopHalfBits: 3), UartRx.Raw(110)));
    AssertError(new StubUartNode("uart0", UartFamily.Line(115200, stopHalfBits: 3), UartRx.Raw(109)),
        "OSCFG_CONFIG_MISSING:");

    // Exact integer ceil boundaries (avoiding floating-point drift)
    AssertValid(new StubUartNode("uart0", UartFamily.Line(105000, stopHalfBits: 3), UartRx.Raw(100)));
    AssertError(new StubUartNode("uart0", UartFamily.Line(105000, stopHalfBits: 3), UartRx.Raw(99)), "OSCFG_CONFIG_MISSING:");
    AssertValid(new StubUartNode("uart0", UartFamily.Line(110000, UartParity.Odd), UartRx.Raw(100)));
    AssertError(new StubUartNode("uart0", UartFamily.Line(110000, UartParity.Odd), UartRx.Raw(99)), "OSCFG_CONFIG_MISSING:");
    AssertValid(new StubUartNode("uart0", UartFamily.Line(921600), UartRx.Raw(922)));
    AssertError(new StubUartNode("uart0", UartFamily.Line(921600), UartRx.Raw(921)), "OSCFG_CONFIG_MISSING:");

    // Line & topology validation
    AssertValid(new StubUartNode("uart_7n2", UartFamily.Line(9600, dataBits: 7, stopHalfBits: 4), UartRx.Raw(16)));
    AssertError(new StubUartNode("1invalid", UartFamily.Line(115200), UartRx.Raw(256)), "OSCFG_TOPOLOGY:");
    AssertError(new StubUartNode("uart0", UartFamily.Line(0), UartRx.Raw(256)), "OSCFG_CLOCK_CONFLICT:");
    AssertError(new StubUartNode("uart0", UartFamily.Line(115200, dataBits: 6), UartRx.Raw(256)), "OSCFG_CONFIG_MISSING:");
    AssertError(new StubUartNode("uart0", UartFamily.Line(115200, dataBits: 9), UartRx.Raw(256)), "OSCFG_CONFIG_MISSING:");
    AssertError(new StubUartNode("uart0", UartFamily.Line(115200, stopHalfBits: 1), UartRx.Raw(256)), "OSCFG_CONFIG_MISSING:");
    AssertError(new StubUartNode("uart0", UartFamily.Line(115200, stopHalfBits: 5), UartRx.Raw(256)), "OSCFG_CONFIG_MISSING:");
    AssertError(new StubUartNode("uart0", UartFamily.Line(115200), UartRx.Raw(0)), "OSCFG_CONFIG_MISSING:");
}

static void TestDmaAlignmentAndMemoryDomainReachability()
{
    var windows = StubUartNode.DefaultWindows;

    // Pass: aligned (128 % 32 == 0, >= 116) + writable + DMA1 (master 0) reachable in D2_SRAM1
    AssertValid(new StubUartNode(
        "uart0", UartFamily.Line(115200), UartRx.Raw(128),
        useDma: true, rxMemoryDomain: "D2_SRAM1", rxDmaMasterId: 0, windows: windows));

    // Pass: BDMA (master 2) reachable in D3_SRAM4
    AssertValid(new StubUartNode(
        "lpuart1", UartFamily.Line(115200), UartRx.Raw(128),
        useDma: true, rxMemoryDomain: "D3_SRAM4", rxDmaMasterId: 2, windows: windows));

    // Fail: unaligned DMA ringBytes (120 >= 116, 120 % 32 != 0)
    AssertError(new StubUartNode(
        "uart0", UartFamily.Line(115200), UartRx.Raw(120),
        useDma: true, rxMemoryDomain: "D2_SRAM1", rxDmaMasterId: 0, windows: windows),
        "OSCFG_DMA_DOMAIN:");

    // Pass: unaligned allowed when non-DMA
    AssertValid(new StubUartNode("uart0", UartFamily.Line(115200), UartRx.Raw(120), useDma: false));

    // Fail: unreachable DTCM (MasterMask == 0)
    AssertError(new StubUartNode(
        "uart0", UartFamily.Line(115200), UartRx.Raw(128),
        useDma: true, rxMemoryDomain: "DTCM", rxDmaMasterId: 0, windows: windows),
        "OSCFG_DMA_DOMAIN:");

    // Fail: DMA1 (master 0) cannot reach BDMA-only D3_SRAM4 (MasterMask = 1 << 2)
    AssertError(new StubUartNode(
        "uart0", UartFamily.Line(115200), UartRx.Raw(128),
        useDma: true, rxMemoryDomain: "D3_SRAM4", rxDmaMasterId: 0, windows: windows),
        "OSCFG_DMA_DOMAIN:");

    // Fail: missing master ID, missing domain, null domain, read-only Flash, oversized ring
    AssertError(new StubUartNode(
        "uart0", UartFamily.Line(115200), UartRx.Raw(128),
        useDma: true, rxMemoryDomain: "D2_SRAM1", rxDmaMasterId: null, windows: windows),
        "OSCFG_DMA_DOMAIN:");
    AssertError(new StubUartNode(
        "uart0", UartFamily.Line(115200), UartRx.Raw(128),
        useDma: true, rxMemoryDomain: "NO_SUCH_RAM", rxDmaMasterId: 0, windows: windows),
        "OSCFG_DMA_DOMAIN:");
    AssertError(new StubUartNode(
        "uart0", UartFamily.Line(115200), UartRx.Raw(128),
        useDma: true, rxMemoryDomain: null, rxDmaMasterId: 0, windows: windows),
        "OSCFG_DMA_DOMAIN:");
    AssertError(new StubUartNode(
        "uart0", UartFamily.Line(115200), UartRx.Raw(128),
        useDma: true, rxMemoryDomain: "FLASH", rxDmaMasterId: 0, windows: windows),
        "OSCFG_DMA_DOMAIN:");
    AssertError(new StubUartNode(
        "uart0", UartFamily.Line(115200), UartRx.Raw(64 * 1024),
        useDma: true, rxMemoryDomain: "D3_SRAM4", rxDmaMasterId: 2, windows: windows),
        "OSCFG_DMA_DOMAIN:");
}

static void TestDelimitedPacketCapValidation()
{
    AssertValid(new StubUartNode("uart0", UartFamily.Line(9600), UartRx.Delimited(256, packets: 4)));
    AssertValid(new StubUartNode("uart0", UartFamily.Line(9600), UartRx.Delimited(256, packets: 1, ringBytes: 256)));

    AssertError(new StubUartNode("uart0", UartFamily.Line(9600), UartRx.Delimited(513, packets: 4, ringBytes: 512)),
        "OSCFG_CONFIG_MISSING:");
    AssertError(new StubUartNode("uart0", UartFamily.Line(9600), UartRx.Delimited(257, packets: 1, ringBytes: 256)),
        "OSCFG_CONFIG_MISSING:");
    AssertError(new StubUartNode("uart0", UartFamily.Line(9600), UartRx.Delimited(0, packets: 4)),
        "OSCFG_CONFIG_MISSING:");
    AssertError(new StubUartNode("uart0", UartFamily.Line(9600), UartRx.Delimited(256, packets: 0)),
        "OSCFG_CONFIG_MISSING:");
    AssertError(new StubUartNode("uart0", UartFamily.Line(9600), UartRx.Delimited(256, packets: 4, delimiter: UartRxDelimiter.None)),
        "OSCFG_CONFIG_MISSING:");
}

static void TestCapacityAggregationAndDerivedBoardSubset()
{
    IFamilyPackage pkg = UartFamily.Package;

    var mainDevices = new IDeviceNode[]
    {
        new StubUartNode("uart0", UartFamily.Line(115200), UartRx.Raw(512), useDma: true, rxMemoryDomain: "D2_SRAM1", rxDmaMasterId: 0, windows: StubUartNode.DefaultWindows),
        new StubUartNode("uart1", UartFamily.Line(9600), UartRx.Raw(256))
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
        UartFamily.Support(extraUartDriver, maxDevices: 1, rxBytes: 512),
        new DriverSupport(spiDriver, MaxDevices: 2, Budgets: new Dictionary<string, uint> { ["rxBytes"] = 9999 })
    };

    var mergeCtx = new ValidationContext();
    var merged = pkg.MergeCapacity(mainDevices, alsoSupport, [], mergeCtx);
    Assert(!mergeCtx.HasErrors, "Valid MergeCapacity must not produce errors.");
    Assert(merged[UartFamily.DevicesBudgetKey] == 3 && merged[UartFamily.RxBytesBudgetKey] == 1280,
        $"Expected merged UART capacity devices=3, rxBytes=1280; got devices={merged[UartFamily.DevicesBudgetKey]}, rxBytes={merged[UartFamily.RxBytesBudgetKey]}.");

    // Derived board at exact aggregated capacity boundary -> PASS
    var derivedExact = new IDeviceNode[]
    {
        new StubUartNode("uart0", UartFamily.Line(115200), UartRx.Raw(512)),
        new StubUartNode("uart1", UartFamily.Line(9600), UartRx.Raw(256)),
        new StubUartNode("uart2", UartFamily.Line(9600), UartRx.Raw(512))
    };
    var exactCtx = new ValidationContext();
    Assert(pkg.CheckSubset(derivedExact, merged, exactCtx, new SourceRef("derived.cs", "Devices")) && !exactCtx.HasErrors,
        "Derived board at exact aggregated boundary must pass.");

    // Raised Firmware.Capacity -> PASS
    var raisedCtx = new ValidationContext();
    var raisedCap = pkg.MergeCapacity(mainDevices, alsoSupport, [UartFamily.Max(devices: 4, rxBytes: 4096)], raisedCtx);
    Assert(!raisedCtx.HasErrors && raisedCap["devices"] == 4 && raisedCap["rxBytes"] == 4096,
        "Raised Firmware.Capacity mismatch.");

    var derivedRaised = new IDeviceNode[]
    {
        new StubUartNode("u0", UartFamily.Line(115200), UartRx.Raw(1024)),
        new StubUartNode("u1", UartFamily.Line(115200), UartRx.Raw(1024)),
        new StubUartNode("u2", UartFamily.Line(115200), UartRx.Raw(1024)),
        new StubUartNode("u3", UartFamily.Line(115200), UartRx.Raw(1024))
    };
    var raisedSubsetCtx = new ValidationContext();
    Assert(pkg.CheckSubset(derivedRaised, raisedCap, raisedSubsetCtx, new SourceRef("derived.cs", "Devices")) && !raisedSubsetCtx.HasErrors,
        "Derived board within raised Firmware.Capacity must pass.");

    // Fail: derived exceeds devices
    var overDevicesCap = new Dictionary<string, uint> { ["devices"] = 2, ["rxBytes"] = 2048 };
    var overDevicesBoard = new IDeviceNode[]
    {
        new StubUartNode("u0", UartFamily.Line(9600), UartRx.Raw(256)),
        new StubUartNode("u1", UartFamily.Line(9600), UartRx.Raw(256)),
        new StubUartNode("u2", UartFamily.Line(9600), UartRx.Raw(512))
    };
    var overDevicesCtx = new ValidationContext();
    Assert(!pkg.CheckSubset(overDevicesBoard, overDevicesCap, overDevicesCtx, new SourceRef("derived-b.cs", "Devices")),
        "CheckSubset must return false when device count exceeds capacity.");
    Assert(overDevicesCtx.Errors.Any(e => e.Format().StartsWith("derived-b.cs:Devices OSCFG_CONFIG_MISSING:", StringComparison.Ordinal)),
        "Derived device overflow must emit OSCFG_CONFIG_MISSING.");

    // Fail: derived exceeds rxBytes
    var overRxCap = new Dictionary<string, uint> { ["devices"] = 4, ["rxBytes"] = 1024 };
    var overRxBoard = new IDeviceNode[]
    {
        new StubUartNode("u0", UartFamily.Line(9600), UartRx.Raw(512)),
        new StubUartNode("u1", UartFamily.Line(9600), UartRx.Raw(640))
    };
    var overRxCtx = new ValidationContext();
    Assert(!pkg.CheckSubset(overRxBoard, overRxCap, overRxCtx, new SourceRef("derived-c.cs", "Devices")),
        "CheckSubset must return false when rxBytes exceeds capacity.");
    Assert(overRxCtx.Errors.Any(e => e.Format().StartsWith("derived-c.cs:Devices OSCFG_CONFIG_MISSING:", StringComparison.Ordinal)),
        "Derived rxBytes overflow must emit OSCFG_CONFIG_MISSING.");

    // Fail: Firmware.Capacity below main board usage + AlsoSupport
    var belowDevicesCtx = new ValidationContext();
    pkg.MergeCapacity(mainDevices, [], [UartFamily.Max(devices: 1, rxBytes: 1024)], belowDevicesCtx);
    Assert(belowDevicesCtx.Errors.Any(e => e.Category == "OSCFG_CONFIG_MISSING"),
        "Firmware.Capacity devices below main board must emit OSCFG_CONFIG_MISSING.");

    var belowRxCtx = new ValidationContext();
    pkg.MergeCapacity(mainDevices, [], [UartFamily.Max(devices: 2, rxBytes: 512)], belowRxCtx);
    Assert(belowRxCtx.Errors.Any(e => e.Category == "OSCFG_CONFIG_MISSING"),
        "Firmware.Capacity rxBytes below main board must emit OSCFG_CONFIG_MISSING.");

    // Storage pools generation (B6: headroom emitted as separate g_os_uart_rx_headroom pool)
    var pools = pkg.BuildStoragePools(merged, mainDevices);
    Assert(pools.Any(p => p.Symbol == "g_os_uart_devs" && p.Count == 3 && p.ElementType == UartFamily.Ref.DeviceType),
        "BuildStoragePools must emit g_os_uart_devs.");
    Assert(pools.Any(p => p.MemoryDomain == "D2_SRAM1" && p.Section == ".bss.dma_nc_d2_sram1" && p.Align == 32 && p.Count == 512),
        "BuildStoragePools must size D2_SRAM1 pool strictly to its assigned 512 bytes.");
    Assert(pools.Any(p => p.Symbol == "g_os_uart_rx_pool" && p.MemoryDomain is null && p.Section is null && p.Align == 32 && p.Count == 256),
        "BuildStoragePools must emit default pool for null-domain UART.");
    Assert(pools.Any(p => p.Symbol == "g_os_uart_rx_headroom" && p.MemoryDomain is null && p.Section is null && p.Align == 32 && p.Count == 512),
        "BuildStoragePools must emit separate g_os_uart_rx_headroom pool for excess firmware capacity.");
}

static void TestHighBaudrateAndFullLineMatrix()
{
    uint[] bauds = [1, 110, 300, 9600, 115200, 921600, 1_500_000, 12_000_000, uint.MaxValue / 2, uint.MaxValue];
    byte[] dataBitsSet = [7, 8];
    UartParity[] parities = [UartParity.None, UartParity.Even, UartParity.Odd];
    byte[] stopHalfBitsSet = [2, 3, 4];

    foreach (uint baud in bauds)
    {
        foreach (byte db in dataBitsSet)
        {
            foreach (UartParity parity in parities)
            {
                foreach (byte shb in stopHalfBitsSet)
                {
                    BigInteger frameHalfBits = 2 * (1 + db + (parity != UartParity.None ? 1 : 0)) + shb;
                    BigInteger denom = 50 * frameHalfBits;
                    uint minBytes = (uint)((baud + denom - 1) / denom);

                    AssertValid(new StubUartNode("uart_mat", UartFamily.Line(baud, parity, db, shb), UartRx.Raw(minBytes)));
                    if (minBytes > 1)
                    {
                        AssertError(
                            new StubUartNode("uart_mat", UartFamily.Line(baud, parity, db, shb), UartRx.Raw(minBytes - 1)),
                            "OSCFG_CONFIG_MISSING:");
                    }
                }
            }
        }
    }

    AssertValid(new StubUartNode("uart_max", UartFamily.Line(uint.MaxValue), UartRx.Raw(uint.MaxValue)));
    AssertError(new StubUartNode("uart_bad_par", UartFamily.Line(115200, (UartParity)99), UartRx.Raw(512)), "OSCFG_CONFIG_MISSING:");
    AssertError(new StubUartNode("uart_bad_kind", UartFamily.Line(115200), new UartRxMode((UartRxKind)99, 512)), "OSCFG_CONFIG_MISSING:");
    AssertError(
        new StubUartNode("uart_bad_delim", UartFamily.Line(115200), new UartRxMode(UartRxKind.Delimited, 512, 128, 4, (UartRxDelimiter)99)),
        "OSCFG_CONFIG_MISSING:");

    // Raw mode invariant checks and Delimited FamilyConfig verification
    AssertError(
        new StubUartNode("uart_raw_delim", UartFamily.Line(9600), new UartRxMode(UartRxKind.Raw, 512, Delimiter: UartRxDelimiter.Lf)),
        "OSCFG_CONFIG_MISSING:");
    AssertError(
        new StubUartNode("uart_raw_maxpkt", UartFamily.Line(9600), new UartRxMode(UartRxKind.Raw, 512, MaxPacketBytes: 64)),
        "OSCFG_CONFIG_MISSING:");
    AssertError(
        new StubUartNode("uart_raw_ovf", UartFamily.Line(9600), new UartRxMode(UartRxKind.Raw, 512, Overflowed: true)),
        "OSCFG_CONFIG_MISSING:");

    // B5: Delimited overflow, Packets == 0 with explicit ringBytes, and valid custom ringBytes
    var ovfMode = UartRx.Delimited(2_147_483_648, packets: 4);
    Assert(ovfMode.Overflowed, "Delimited must mark Overflowed when maxPacket * packets exceeds uint.MaxValue.");
    AssertError(new StubUartNode("uart_delim_ovf", UartFamily.Line(9600), ovfMode), "OSCFG_CONFIG_MISSING:");
    AssertError(new StubUartNode("uart_delim_p0", UartFamily.Line(9600), UartRx.Delimited(256, packets: 0, ringBytes: 512)), "OSCFG_CONFIG_MISSING:");
    AssertValid(new StubUartNode("uart_delim_custom", UartFamily.Line(9600), UartRx.Delimited(256, packets: 4, ringBytes: 256)));

    var delimNode = new StubUartNode("uart_delim_cfg", UartFamily.Line(9600), UartRx.Delimited(256, packets: 4, delimiter: UartRxDelimiter.CrLf));
    var delimCfg = (CStruct)delimNode.FamilyConfig;
    var delimFields = delimCfg.Fields.ToDictionary(f => f.Name, f => f.Value, StringComparer.Ordinal);
    Assert(delimFields["rx_mode"] is CIdent { Name: "OS_UART_RX_DELIMITED", NumericValue: 1 }, "Delimited rx_mode mismatch.");
    Assert(delimFields["delimiter"] is CIdent { Name: "OS_UART_DELIMITER_CRLF", NumericValue: 3 }, "Delimited delimiter mismatch.");
    Assert(delimFields["max_packet_bytes"] is CInt { Value: 256 }, "Delimited max_packet_bytes mismatch.");
    Assert(delimFields["rx_ring_bytes"] is CInt { Value: 1024 }, "Delimited rx_ring_bytes mismatch.");
    Assert(delimFields["use_dma"] is CBool { Value: false }, "Delimited use_dma mismatch.");
}

static void TestDmaMasterMask64BitBoundariesAndCacheLines()
{
    uint[] masterBits = [0, 31, 32, 63];
    foreach (uint bit in masterBits)
    {
        ulong mask = 1UL << (int)bit;
        var win = new[]
        {
            new MemoryWindow("D2_SRAM1", 0x30000000, 0x30000000, 64 * 1024, mask, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32)
        };
        AssertValid(new StubUartNode("uart_m", UartFamily.Line(115200), UartRx.Raw(128), useDma: true, rxMemoryDomain: "D2_SRAM1", rxDmaMasterId: bit, windows: win));

        uint wrongBit = bit == 0 ? 1u : bit - 1u;
        AssertError(
            new StubUartNode("uart_m_bad", UartFamily.Line(115200), UartRx.Raw(128), useDma: true, rxMemoryDomain: "D2_SRAM1", rxDmaMasterId: wrongBit, windows: win),
            "OSCFG_DMA_DOMAIN:");
    }

    var allMaskWin = new[]
    {
        new MemoryWindow("D2_SRAM1", 0x30000000, 0x30000000, 64 * 1024, ulong.MaxValue, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32)
    };
    foreach (uint oobMaster in new uint[] { 64, 65, uint.MaxValue })
    {
        AssertError(
            new StubUartNode("uart_oob", UartFamily.Line(115200), UartRx.Raw(128), useDma: true, rxMemoryDomain: "D2_SRAM1", rxDmaMasterId: oobMaster, windows: allMaskWin),
            "OSCFG_DMA_DOMAIN:");
    }

    // CacheLineBytes = 0 rejected when UseDma = true
    AssertError(
        new StubUartNode("uart_cl0", UartFamily.Line(115200), UartRx.Raw(128), useDma: true, rxMemoryDomain: "D2_SRAM1", rxDmaMasterId: 0, cacheLineOverride: 0),
        "OSCFG_DMA_DOMAIN:");

    // B1: CacheLineBytes = 64 via MemoryWindow enforces 64-byte alignment and propagates to Storage + BuildStoragePools
    var win64 = new[]
    {
        new MemoryWindow("D2_SRAM1", 0x30000000, 0x30000000, 64 * 1024, 0b1UL, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 64)
    };
    AssertError(
        new StubUartNode("uart_cl64_bad", UartFamily.Line(115200), UartRx.Raw(160), useDma: true, rxMemoryDomain: "D2_SRAM1", rxDmaMasterId: 0, windows: win64),
        "OSCFG_DMA_DOMAIN:");
    var cl64Node = new StubUartNode("uart_cl64_ok", UartFamily.Line(115200), UartRx.Raw(192), useDma: true, rxMemoryDomain: "D2_SRAM1", rxDmaMasterId: 0, windows: win64);
    AssertValid(cl64Node);
    Assert(cl64Node.Storage.Single().Align == 64, "64-byte cache line window must set Storage.Align = 64.");

    var cl64Pools = UartFamily.Package.BuildStoragePools(
        new Dictionary<string, uint> { ["devices"] = 2, ["rxBytes"] = 512 },
        [cl64Node]);
    Assert(cl64Pools.Any(p => p.Symbol == "g_os_uart_rx_pool_d2_sram1" && p.Align == 64 && p.Count == 192),
        "B1: BuildStoragePools must propagate Align = 64 from StorageRequest.");
    Assert(cl64Pools.Any(p => p.Symbol == "g_os_uart_rx_headroom" && p.Align == 64 && p.Count == 320),
        "B1: BuildStoragePools must propagate max Align = 64 to headroom pool.");
}

static void TestAccessFlagsAndNoDmaDomainValidation()
{
    var rwWindows = new[]
    {
        new MemoryWindow("WRITE_ONLY", 0x30000000, 0x30000000, 32 * 1024, ulong.MaxValue, MemoryAccess.Write, CachePolicy.None, 32),
        new MemoryWindow("READ_ONLY",  0x30010000, 0x30010000, 32 * 1024, ulong.MaxValue, MemoryAccess.Read,  CachePolicy.None, 32),
        new MemoryWindow("SMALL_RW",   0x30020000, 0x30020000, 256,       ulong.MaxValue, MemoryAccess.ReadWrite, CachePolicy.None, 32)
    };

    // B2: Write-only and Read-only rejected for both UseDma = true and UseDma = false
    AssertError(
        new StubUartNode("u_wo_dma", UartFamily.Line(115200), UartRx.Raw(128), useDma: true, rxMemoryDomain: "WRITE_ONLY", rxDmaMasterId: 0, windows: rwWindows),
        "OSCFG_DMA_DOMAIN:");
    AssertError(
        new StubUartNode("u_ro_dma", UartFamily.Line(115200), UartRx.Raw(128), useDma: true, rxMemoryDomain: "READ_ONLY", rxDmaMasterId: 0, windows: rwWindows),
        "OSCFG_DMA_DOMAIN:");
    AssertError(
        new StubUartNode("u_wo_nodma", UartFamily.Line(115200), UartRx.Raw(128), useDma: false, rxMemoryDomain: "WRITE_ONLY", windows: rwWindows),
        "OSCFG_DMA_DOMAIN:");
    AssertError(
        new StubUartNode("u_ro_nodma", UartFamily.Line(115200), UartRx.Raw(128), useDma: false, rxMemoryDomain: "READ_ONLY", windows: rwWindows),
        "OSCFG_DMA_DOMAIN:");

    // B4: UseDma = false with non-empty RxMemoryDomain when MemoryWindows is empty must fail OSCFG_DMA_DOMAIN
    AssertError(
        new StubUartNode("u_nodma_empty", UartFamily.Line(115200), UartRx.Raw(128), useDma: false, rxMemoryDomain: "BOGUS", windows: []),
        "OSCFG_DMA_DOMAIN:");
    AssertError(
        new StubUartNode("u_nodma_missing", UartFamily.Line(115200), UartRx.Raw(128), useDma: false, rxMemoryDomain: "NO_SUCH", windows: rwWindows),
        "OSCFG_DMA_DOMAIN:");
    AssertError(
        new StubUartNode("u_nodma_oversize", UartFamily.Line(115200), UartRx.Raw(512), useDma: false, rxMemoryDomain: "SMALL_RW", windows: rwWindows),
        "OSCFG_DMA_DOMAIN:");

    // B4: Whitespace-padded domain name is trimmed consistently across Validate and Storage
    var paddedNode = new StubUartNode("u_nodma_trim", UartFamily.Line(115200), UartRx.Raw(128), useDma: false, rxMemoryDomain: " SMALL_RW ", windows: rwWindows);
    AssertValid(paddedNode);
    Assert(paddedNode.Storage.Single().MemoryDomain == "SMALL_RW", "StorageRequest.MemoryDomain must be trimmed.");
}

static void TestBuildStoragePoolsHeadroomAlignOverflowAndCollisions()
{
    IFamilyPackage pkg = UartFamily.Package;
    var uartDrv = new DriverRef("stub_uart_driver", "stub,uart", "<stub_uart.h>", "STUB_UART", UartFamily.Ref);
    var otherFamily = new FamilyRef(
        "spi", "OS_SPI",
        new CType("os_spi_dev", "<nuttx/typed/backend/spi_storage.h>"),
        new CType("os_spi_family_config_t", "<nuttx/typed/backend/spi.h>"),
        "<nuttx/typed/spi.h>", "<nuttx/typed/backend/spi_storage.h>");
    var spiDrv = new DriverRef("stub_spi_driver", "stub,spi", "<stub_spi.h>", "STUB_SPI", otherFamily);

    // Support(..., useDma: false), single-arg Max, multiple FamilyCapacity, non-UART FamilyCapacity, unknown key
    var noDmaSup = UartFamily.Support(uartDrv, maxDevices: 1, rxBytes: 256, useDma: false);
    Assert(noDmaSup.ExtraConfigSymbols is null, "Support(useDma: false) must not add OS_DMA.");

    var maxDevOnly = UartFamily.Max(devices: 5);
    Assert(maxDevOnly.Limits is { Count: 1 } && maxDevOnly.Limits["devices"] == 5, "Max(devices) single-arg mismatch.");
    var maxRxOnly = UartFamily.Max(rxBytes: 2048);
    Assert(maxRxOnly.Limits is { Count: 1 } && maxRxOnly.Limits["rxBytes"] == 2048, "Max(rxBytes) single-arg mismatch.");

    var multiCapCtx = new ValidationContext();
    var multiCap = pkg.MergeCapacity(
        [new StubUartNode("u0", UartFamily.Line(115200), UartRx.Raw(256))],
        [],
        [
            new FamilyCapacity(otherFamily, new Dictionary<string, uint> { ["bogus"] = 1 }),
            UartFamily.Max(devices: 3, rxBytes: 1024),
            UartFamily.Max(devices: 4, rxBytes: 2048)
        ],
        multiCapCtx);
    Assert(!multiCapCtx.HasErrors && multiCap["devices"] == 4 && multiCap["rxBytes"] == 2048,
        "MergeCapacity must ignore non-UART FamilyCapacity and take max across multiple UART FamilyCapacity entries.");

    var unknownKeyCtx = new ValidationContext();
    pkg.MergeCapacity([], [], [new FamilyCapacity(UartFamily.Ref, new Dictionary<string, uint> { ["unknown_key"] = 1 })], unknownKeyCtx);
    Assert(unknownKeyCtx.Errors.Any(e => e.Category == "OSCFG_CONFIG_MISSING"), "Unknown capacity key must emit OSCFG_CONFIG_MISSING.");

    // Empty board & mixed UART + non-UART CheckSubset
    var emptyCtx = new ValidationContext();
    Assert(pkg.CheckSubset([], multiCap, emptyCtx, new SourceRef("empty.cs", "Devices")) && !emptyCtx.HasErrors,
        "Empty board CheckSubset must pass.");

    var nonUartNode = new StubCustomStorageNode("spi0", otherFamily, spiDrv, [new StorageRequest("spi0_buf", 99999, 32)]);
    var mixedCtx = new ValidationContext();
    Assert(pkg.CheckSubset(
        [new StubUartNode("u0", UartFamily.Line(115200), UartRx.Raw(512)), nonUartNode],
        multiCap,
        mixedCtx,
        new SourceRef("mixed.cs", "Devices")) && !mixedCtx.HasErrors,
        "Mixed CheckSubset must ignore non-UART devices.");

    // B6: lpuart1 (D3_SRAM4, 512B) before usart1 (D2_SRAM1, 512B) with firmware rxBytes = 65536
    var multiDomainDevices = new IDeviceNode[]
    {
        new StubUartNode("lpuart1", UartFamily.Line(115200), UartRx.Raw(512), useDma: true, rxMemoryDomain: "D3_SRAM4", rxDmaMasterId: 2, windows: StubUartNode.DefaultWindows),
        new StubUartNode("usart1",  UartFamily.Line(115200), UartRx.Raw(512), useDma: true, rxMemoryDomain: "D2_SRAM1", rxDmaMasterId: 0, windows: StubUartNode.DefaultWindows)
    };
    var largeCap = new Dictionary<string, uint> { ["devices"] = 4, ["rxBytes"] = 65536 };
    var b6Pools = pkg.BuildStoragePools(largeCap, multiDomainDevices);
    Assert(b6Pools.Any(p => p.Symbol == "g_os_uart_rx_pool_d3_sram4" && p.Count == 512 && p.MemoryDomain == "D3_SRAM4"),
        "B6: D3_SRAM4 pool must NOT absorb firmware headroom.");
    Assert(b6Pools.Any(p => p.Symbol == "g_os_uart_rx_pool_d2_sram1" && p.Count == 512 && p.MemoryDomain == "D2_SRAM1"),
        "B6: D2_SRAM1 pool must stay at 512 bytes.");
    Assert(b6Pools.Any(p => p.Symbol == "g_os_uart_rx_headroom" && p.Count == 64512 && p.Align == 32 && p.MemoryDomain is null && p.Section is null),
        "B6: Headroom must be emitted as separate g_os_uart_rx_headroom pool.");

    // B6 optional headroomMemoryDomain parameter
    var d3Only = new IDeviceNode[]
    {
        new StubUartNode("lpuart1", UartFamily.Line(115200), UartRx.Raw(512), useDma: true, rxMemoryDomain: "D3_SRAM4", rxDmaMasterId: 2, windows: StubUartNode.DefaultWindows)
    };
    var b6WithDomain = UartFamily.Package.BuildStoragePools(largeCap, d3Only, headroomMemoryDomain: " D2_SRAM1 ");
    Assert(b6WithDomain.Any(p => p.Symbol == "g_os_uart_rx_headroom" && p.Count == 65024 && p.MemoryDomain == "D2_SRAM1" && p.Section == ".bss.dma_nc_d2_sram1"),
        "B6: Explicit headroomMemoryDomain must populate MemoryDomain and .bss.dma_nc_<sanitized> Section.");

    // Null-domain UART storage is routed into headroomMemoryDomain when headroomMemoryDomain is non-null.
    var nullDomainDevices = new IDeviceNode[]
    {
        new StubUartNode("uart_irq", UartFamily.Line(115200), UartRx.Raw(512), useDma: false, rxMemoryDomain: null)
    };
    var routedPools = UartFamily.Package.BuildStoragePools(
        new Dictionary<string, uint> { ["devices"] = 1, ["rxBytes"] = 512 },
        nullDomainDevices,
        headroomMemoryDomain: "D2_SRAM1");
    Assert(routedPools.Any(p => p.Symbol == "g_os_uart_rx_pool_d2_sram1" && p.Count == 512 && p.MemoryDomain == "D2_SRAM1" && p.Section == ".bss.dma_nc_d2_sram1"),
        "Null-domain UART storage must be routed to headroomMemoryDomain (.bss.dma_nc_d2_sram1) when headroomMemoryDomain is provided.");

    // B3: Case-variant merges while punctuation-variant disambiguates Symbol & Section
    var collisionDevices = new IDeviceNode[]
    {
        new StubUartNode("u_dash",  UartFamily.Line(115200), UartRx.Raw(128), rxMemoryDomain: "D2-SRAM1"),
        new StubUartNode("u_under", UartFamily.Line(115200), UartRx.Raw(128), rxMemoryDomain: "D2_SRAM1"),
        new StubUartNode("u_lower", UartFamily.Line(115200), UartRx.Raw(256), rxMemoryDomain: "d2_sram1")
    };
    var colPools = UartFamily.Package.BuildStoragePools(
        new Dictionary<string, uint> { ["devices"] = 4, ["rxBytes"] = 1024 },
        collisionDevices,
        headroomMemoryDomain: "D2_SRAM1");
    var colRxPools = colPools.Where(p => p.Symbol != "g_os_uart_devs").ToList();
    Assert(colRxPools.Select(p => p.Symbol).Distinct(StringComparer.Ordinal).Count() == colRxPools.Count,
        "B3: All emitted pool symbols must be distinct.");
    var colSections = colRxPools.Where(p => p.Section is not null).Select(p => p.Section!).ToList();
    Assert(colSections.Distinct(StringComparer.Ordinal).Count() == colSections.Count,
        "B3: All emitted non-null pool sections must be distinct.");
    Assert(colPools.Any(p => p.Symbol == "g_os_uart_rx_pool_d2_sram1" && p.Section == ".bss.dma_nc_d2_sram1" && p.Count == 128),
        "B3: First normalized domain keeps unsuffixed symbol/section.");
    Assert(colPools.Any(p => p.Symbol == "g_os_uart_rx_pool_d2_sram1_2" && p.Section == ".bss.dma_nc_d2_sram1_2" && p.Count == 384),
        "B3: Second normalized domain must disambiguate symbol/section with _2 and merge case-variant d2_sram1.");

    // B7: Overflow-safe storage sum in both AggregateUsage and BuildStoragePools
    var overflowNode = new StubCustomStorageNode(
        "uart_ovf",
        UartFamily.Ref,
        uartDrv,
        [
            new StorageRequest("s0", uint.MaxValue, 32, "D2_SRAM1"),
            new StorageRequest("s1", 16, 32, "D2_SRAM1")
        ]);
    AssertThrows<OverflowException>(() => pkg.AggregateUsage([overflowNode]), "AggregateUsage must throw on uint overflow.");
    AssertThrows<OverflowException>(
        () => pkg.BuildStoragePools(new Dictionary<string, uint> { ["devices"] = 1, ["rxBytes"] = 1024 }, [overflowNode]),
        "B7: BuildStoragePools must throw OverflowException instead of truncating Storage sum.");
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

sealed class StubUartNode : UartNodeBase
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

    private readonly IReadOnlyList<MemoryWindow> windows;
    private readonly uint? rxDmaMasterId;
    private readonly uint? cacheLineOverride;

    public StubUartNode(
        string name,
        UartLineConfig line,
        UartRxMode rxMode,
        bool useDma = false,
        string? rxMemoryDomain = null,
        uint? rxDmaMasterId = null,
        IReadOnlyList<MemoryWindow>? windows = null,
        uint? cacheLineOverride = null,
        SourceRef? source = null)
        : base(name, line, rxMode, useDma, rxMemoryDomain, source ?? new SourceRef("stub_board.cs", name))
    {
        this.windows = windows ?? DefaultWindows;
        this.rxDmaMasterId = rxDmaMasterId;
        this.cacheLineOverride = cacheLineOverride;
    }

    public override DriverRef Driver => StubDriver;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => new CStruct(Driver.ConfigType, []);
    protected override IReadOnlyList<MemoryWindow> MemoryWindows => windows;
    protected override uint? RxDmaMasterId => rxDmaMasterId;
    protected override uint CacheLineBytes => cacheLineOverride ?? base.CacheLineBytes;
}

sealed class StubCustomStorageNode(
    string name,
    FamilyRef family,
    DriverRef driver,
    IReadOnlyList<StorageRequest> storage) : IDeviceNode
{
    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => family;
    public DriverRef Driver => driver;
    public SourceRef Source => new("stub_custom.cs", name);
    public InitLevel Level => InitLevel.Bus;
    public IEnumerable<ResourceUse> Resources => [];
    public CValue HwConfig => new CStruct(driver.ConfigType, []);
    public CValue FamilyConfig => new CStruct(family.FamilyConfigType, []);
    public IEnumerable<StorageRequest> Storage => storage;
    public void Validate(ValidationContext ctx) { }
}
