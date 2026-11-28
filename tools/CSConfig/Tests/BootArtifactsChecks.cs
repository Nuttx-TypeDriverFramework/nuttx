#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:project ../../../../modules/ST/soc/stm32/h7/host/Stm32H7Host.csproj
using CSConfig.Hardware;
using CSConfig.NuttX;
using CSConfig.NuttX.Families;
using ST.STM32.STM32H7;
using ST.STM32.STM32H7.Host;
using ST.STM32.STM32H7.STM32H723;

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
    var profile = BoardTreeLoader.Load(boardManifest, socManifest);
    if (!profile.RequiresDma || profile.RequirementSources("OS_DMA").Count(s => s.Contains("uart0", StringComparison.Ordinal)) == 0)
        throw new Exception("uart0 with UseDma=true must require OS_DMA.");

    PlatformArtifacts.Write(temp.FullName, profile);
    Expect(
        "board-dtb.hex",
        "board.dtb",
        "devices.h",
        "firmware_fingerprint.h",
        "firmware_layout.ld",
        "ics-stm32h723zg-b-dtb.hex",
        "ics-stm32h723zg-b.dtb",
        "typed_firmware.c");
    var dtbBytes = File.ReadAllBytes(Path.Combine(boot, "board.dtb"));

    // Verify FdtDecoder (decode-dtb) decodes two-stage board.dtb into complete structured JSON.
    string decodedJson = FdtDecoder.DecodeToJson(dtbBytes);
    using (var decodedDoc = System.Text.Json.JsonDocument.Parse(decodedJson))
    {
        var earlyJson = decodedDoc.RootElement.GetProperty("earlyHeader");
        string? dtbFp = earlyJson.GetProperty("firmwareFingerprint").GetString();
        string fpHeader = File.ReadAllText(Path.Combine(boot, "firmware_fingerprint.h"));
        if (earlyJson.GetProperty("magic").GetString() != "0x5444534f" ||
            earlyJson.GetProperty("formatVersion").GetUInt32() != 1u ||
            earlyJson.GetProperty("headerSize").GetUInt32() != 224u ||
            earlyJson.GetProperty("fdtOffset").GetUInt32() != 224u ||
            earlyJson.GetProperty("totalSize").GetUInt32() != (uint)dtbBytes.Length ||
            string.IsNullOrEmpty(dtbFp) ||
            dtbFp.Length != 64 ||
            dtbFp == new string('0', 64) ||
            !fpHeader.Contains($"#define OS_FIRMWARE_FINGERPRINT_HEX \"{dtbFp}\"", StringComparison.Ordinal))
            throw new Exception("FdtDecoder did not decode expected two-stage earlyHeader.");
        var headerJson = decodedDoc.RootElement.GetProperty("header");
        if (headerJson.GetProperty("magic").GetString() != "0xd00dfeed" ||
            headerJson.GetProperty("version").GetUInt32() != 17)
            throw new Exception("FdtDecoder did not decode expected FDT header.");
        var rootNode = decodedDoc.RootElement.GetProperty("root");
        var rootProps = rootNode.GetProperty("properties");
        if (rootNode.GetProperty("path").GetString() != "/" ||
            rootProps.GetProperty("compatible").GetProperty("value").GetString() != "arm,STM32H723ZGT6" ||
            rootProps.GetProperty("board").GetProperty("value").GetString() != "ics-stm32h723zg" ||
            rootProps.GetProperty("part").GetProperty("value").GetString() != "STM32H723ZGT6")
            throw new Exception("FdtDecoder root properties disagree with STM32H723ZG board identity.");
        var chosenProps = rootNode.GetProperty("nodes").GetProperty("chosen").GetProperty("properties");
        if (chosenProps.GetProperty("console").GetProperty("value").GetString() != "uart0")
            throw new Exception("FdtDecoder did not decode chosen.console.");
        var aliasProps = rootNode.GetProperty("nodes").GetProperty("aliases").GetProperty("properties");
        if (aliasProps.GetProperty("debug").GetProperty("value").GetString() != "uart0" ||
            aliasProps.GetProperty("modbus").GetProperty("value").GetString() != "uart1")
            throw new Exception("FdtDecoder did not decode aliases.");
        var devicesNode = rootNode.GetProperty("nodes").GetProperty("devices");
        if (devicesNode.GetProperty("properties").GetProperty("count").GetProperty("value").GetUInt32() != 2)
            throw new Exception("FdtDecoder did not decode 2 UART device nodes.");
        var uart0 = devicesNode.GetProperty("nodes").GetProperty("uart0");
        var uart0Dma = uart0.GetProperty("nodes").GetProperty("family-config").GetProperty("nodes").GetProperty("dma").GetProperty("properties");
        if (uart0.GetProperty("properties").GetProperty("compatible").GetProperty("value").GetString() != "st,stm32h7-uart" ||
            uart0Dma.GetProperty("use_rx_dma").GetProperty("value").GetUInt32() != 1u ||
            uart0Dma.GetProperty("use_tx_dma").GetProperty("value").GetUInt32() != 1u)
            throw new Exception("FdtDecoder did not decode uart0 compatible/family-config/dma.");

        var memWinsNode = rootNode.GetProperty("nodes").GetProperty("memory-windows");
        var memWinNames = memWinsNode.GetProperty("nodes").EnumerateObject()
            .Select(p => p.Value.GetProperty("properties").GetProperty("name").GetProperty("value").GetString())
            .ToHashSet(StringComparer.Ordinal);
        if (memWinsNode.GetProperty("properties").GetProperty("count").GetProperty("value").GetUInt32() != 10u ||
            !memWinNames.Contains("OCTOSPI1") ||
            !memWinNames.Contains("FMC_SDRAM1") ||
            !memWinNames.Contains("FMC_SDRAM2"))
            throw new Exception("FdtDecoder did not decode 10 merged /memory-windows including OCTOSPI1, FMC_SDRAM1, and FMC_SDRAM2.");
    }

    string typedFwMainCheck = File.ReadAllText(Path.Combine(boot, "typed_firmware.c"));
    if (!typedFwMainCheck.Contains("SPI4_BASE", StringComparison.Ordinal) ||
        !typedFwMainCheck.Contains("RCC_PERIPHCLK_SPI4", StringComparison.Ordinal) ||
        !typedFwMainCheck.Contains("DMA_REQUEST_SPI4_RX", StringComparison.Ordinal) ||
        !typedFwMainCheck.Contains("SPI4_IRQn", StringComparison.Ordinal) ||
        !typedFwMainCheck.Contains("g_os_uart_rx_pool[1024u]", StringComparison.Ordinal))
        throw new Exception("typed_firmware.c missing AlsoSupport/DerivedBoard SPI4 CIdent _Static_asserts or g_os_uart_rx_pool[1024u].");

    string devicesHeader = File.ReadAllText(Path.Combine(boot, "devices.h"));
    if (!devicesHeader.Contains("OS_ALIAS_DEBUG (&g_os_alias_debug)", StringComparison.Ordinal) ||
        !devicesHeader.Contains("OS_ALIAS_MODBUS (&g_os_alias_modbus)", StringComparison.Ordinal))
        throw new Exception("devices.h did not declare expected OS_ALIAS_DEBUG/OS_ALIAS_MODBUS symbols.");

    string layoutLd = File.ReadAllText(Path.Combine(boot, "firmware_layout.ld"));
    if (!layoutLd.Contains("__os_dtb_start", StringComparison.Ordinal) ||
        !layoutLd.Contains("__os_dtb_end", StringComparison.Ordinal) ||
        !layoutLd.Contains("__os_dtb_size", StringComparison.Ordinal) ||
        !layoutLd.Contains("0x080e0000", StringComparison.OrdinalIgnoreCase))
        throw new Exception("firmware_layout.ld did not emit expected DTB partition symbols.");

    string typedFwC = File.ReadAllText(Path.Combine(boot, "typed_firmware.c"));
    if (!typedFwC.Contains("g_os_drivers", StringComparison.Ordinal) ||
        !typedFwC.Contains("g_os_providers", StringComparison.Ordinal) ||
        !typedFwC.Contains("g_os_default_dtb", StringComparison.Ordinal) ||
        !typedFwC.Contains("g_os_platform_boot_desc", StringComparison.Ordinal) ||
        !typedFwC.Contains("g_os_memory_windows", StringComparison.Ordinal) ||
        !typedFwC.Contains("_Static_assert", StringComparison.Ordinal) ||
        typedFwC.Contains("dma_nc_", StringComparison.Ordinal) ||
        typedFwC.Contains("return ", StringComparison.Ordinal))
        throw new Exception("typed_firmware.c missing expected v2 firmware tables, contains dma_nc_ section, or contains function body.");

    string boardHex = File.ReadAllText(Path.Combine(boot, "board-dtb.hex"));
    if (!boardHex.Contains(":02000004080E", StringComparison.Ordinal) ||
        !boardHex.EndsWith(":00000001FF\n", StringComparison.Ordinal))
        throw new Exception("board-dtb.hex missing expected Intel HEX records.");

    // Verify FdtDecoder rejects malformed two-stage DTBs cleanly with InvalidDataException.
    ExpectInvalidDtb(dtbBytes[..100], "truncated early header");
    ExpectInvalidDtb(MutateLeU32(dtbBytes, 0, 0xdeadbeefu), "bad early magic");
    ExpectInvalidDtb(MutateLeU32(dtbBytes, 20, 228u), "bad fdtOffset");
    ExpectInvalidDtb(MutateLeU32(dtbBytes, 12, (uint)dtbBytes.Length - 4u), "totalSize mismatch");
    {
        byte[] badCrc = (byte[])dtbBytes.Clone();
        badCrc[^1] ^= 0x5A;
        ExpectInvalidDtb(badCrc, "bad early CRC32");
    }

    // Verify DecodeRawFdtToJson rejects malformed raw FDTs cleanly with InvalidDataException.
    byte[] rawFdt = dtbBytes.AsSpan(224).ToArray();
    ExpectInvalidDtb(rawFdt, "raw FDT without early header");
    ExpectInvalidRawDtb(rawFdt[..20], "truncated raw FDT header");
    ExpectInvalidRawDtb(MutateU32(rawFdt, 0, 0xdeadbeef), "bad magic");
    ExpectInvalidRawDtb(MutateU32(rawFdt, 20, 16), "version < 17");
    ExpectInvalidRawDtb(MutateU32(rawFdt, 24, 15), "lastCompVersion < 16");
    ExpectInvalidRawDtb(MutateU32(rawFdt, 24, 18), "lastCompVersion > 17");
    ExpectInvalidRawDtb(MutateU32(MutateU32(rawFdt, 20, 17), 24, 18), "version < lastCompVersion");
    ExpectInvalidRawDtb(MutateU32(rawFdt, 8, 36), "offDtStruct < 40");
    ExpectInvalidRawDtb(MutateU32(rawFdt, 8, 42), "unaligned offDtStruct");
    ExpectInvalidRawDtb(MutateU32(rawFdt, 12, 36), "offDtStrings < 40");
    ExpectInvalidRawDtb(MutateU32(rawFdt, 16, 32), "offMemRsvmap < 40");
    ExpectInvalidRawDtb(MutateU32(rawFdt, 16, 44), "unaligned offMemRsvmap");
    {
        uint structLen = System.Buffers.Binary.BinaryPrimitives.ReadUInt32BigEndian(rawFdt.AsSpan(36, 4));
        ExpectInvalidRawDtb(MutateU32(rawFdt, 36, structLen - 4), "missing FDT_END");

        byte[] nonEmptyRoot = BuildSyntheticDtb(
            structWords: [1u, 0x726f6f74u, 0u, 2u, 9u],
            stringsBytes: [0]);
        ExpectInvalidRawDtb(nonEmptyRoot, "non-empty root node name");

        byte[] emptyChild = BuildSyntheticDtb(
            structWords: [1u, 0u, 1u, 0u, 2u, 2u, 9u],
            stringsBytes: [0]);
        ExpectInvalidRawDtb(emptyChild, "empty child node name");

        byte[] badUtf8Node = BuildSyntheticDtb(
            structWords: [1u, 0u, 1u, 0xff000000u, 2u, 2u, 9u],
            stringsBytes: [0]);
        ExpectInvalidRawDtb(badUtf8Node, "invalid UTF-8 node name");

        byte[] dupChild = BuildSyntheticDtb(
            structWords: [1u, 0u, 1u, 0x61000000u, 2u, 1u, 0x61000000u, 2u, 2u, 9u],
            stringsBytes: [0]);
        ExpectInvalidRawDtb(dupChild, "duplicate child node");

        byte[] dupProp = BuildSyntheticDtb(
            structWords: [1u, 0u, 3u, 0u, 0u, 3u, 0u, 0u, 2u, 9u],
            stringsBytes: [(byte)'p', 0]);
        ExpectInvalidRawDtb(dupProp, "duplicate property");

        byte[] badUtf8Prop = BuildSyntheticDtb(
            structWords: [1u, 0u, 3u, 0u, 0u, 2u, 9u],
            stringsBytes: [0xff, 0]);
        ExpectInvalidRawDtb(badUtf8Prop, "invalid UTF-8 property name");
    }

    // Verify Write-If-Changed preserves exact file timestamps on unchanged re-export.
    DateTime beforeMtime = File.GetLastWriteTimeUtc(Path.Combine(boot, "board.dtb"));
    Thread.Sleep(25);
    PlatformArtifacts.Write(temp.FullName, profile);
    if (File.GetLastWriteTimeUtc(Path.Combine(boot, "board.dtb")) != beforeMtime)
        throw new Exception("PlatformArtifacts.Write rewrote an unchanged board.dtb and altered its mtime.");

    // Verify Stm32H7UartNode ADR-005 validation (pass + fail).
    {
        var chip = STM32H723ZGT6.Chip;
        var clk = CreateClockPlan();
        var passNode = Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10,
            UartFamily.Line(115200), UartRx.Raw(), useDma: true, rxDma: chip.DMA1.Stream0, txDma: chip.DMA1.Stream1);
        var passCtx = new ValidationContext();
        passNode.Validate(passCtx);
        if (passCtx.HasErrors)
            throw new Exception($"Valid DMA UART node should pass validation, got: {string.Join("; ", passCtx.Errors)}");

        var failNode = Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10,
            UartFamily.Line(115200), UartRx.Delimited(0, UartRxDelimiter.Lf), useDma: false);
        var failCtx = new ValidationContext();
        failNode.Validate(failCtx);
        if (!failCtx.Errors.Any(e => e.Category == "OSCFG_CONFIG_MISSING"))
            throw new Exception("Delimited maxPacket == 0 must fail OSCFG_CONFIG_MISSING.");
    }

    // Verify headless 0-UART board builds cleanly without artificial exceptions.
    {
        var headlessProfile = HardwareProfile.From(new HeadlessH723Board());
        string headlessDir = Path.Combine(temp.FullName, "headless");
        PlatformArtifacts.Write(headlessDir, headlessProfile);
        string headlessJson = FdtDecoder.DecodeToJson(File.ReadAllBytes(Path.Combine(headlessDir, "generated", "typed", "board.dtb")));
        using var hDoc = System.Text.Json.JsonDocument.Parse(headlessJson);
        if (hDoc.RootElement.GetProperty("root").GetProperty("nodes").GetProperty("devices")
                .GetProperty("properties").GetProperty("count").GetProperty("value").GetUInt32() != 0u)
            throw new Exception("0-UART headless board did not emit count=0 devices.");
    }

    // Verify 4 heterogeneous UARTs on one board (Irq, Dma, Delimited, no-DMA optional OS_DMA).
    {
        var mixedProfile = HardwareProfile.From(new HeterogeneousH723Board());
        if (!mixedProfile.RequiresDma)
            throw new Exception("Heterogeneous board with DMA UART must require OS_DMA.");
        string mixedDir = Path.Combine(temp.FullName, "mixed");
        PlatformArtifacts.Write(mixedDir, mixedProfile);
        string mixedJson = FdtDecoder.DecodeToJson(File.ReadAllBytes(Path.Combine(mixedDir, "generated", "typed", "board.dtb")));
        using var mDoc = System.Text.Json.JsonDocument.Parse(mixedJson);
        if (mDoc.RootElement.GetProperty("root").GetProperty("nodes").GetProperty("devices")
                .GetProperty("properties").GetProperty("count").GetProperty("value").GetUInt32() != 4u)
            throw new Exception("Heterogeneous board did not emit 4 devices.");

        var irqOnlyProfile = HardwareProfile.From(new IrqOnlyH723Board());
        if (irqOnlyProfile.RequiresDma)
            throw new Exception("IRQ-only board must not require OS_DMA.");
    }

    // Verify EarlyClockBlob muxFlags for HSI UARTs, shared RCC mux conflicts, SPI clock validation, and ExternalMemoryWindows overlap rejection.
    {
        var chip = STM32H723ZGT6.Chip;
        var clk = CreateClockPlan();
        var u1Hsi = Stm32H7Uart.Create("u1", chip, clk, chip.USART1, chip.PA9, chip.PA10,
            UartFamily.Line(115200), UartRx.Raw(), kernelSource: UartClockSource.Hsi);
        var u2Hsi = Stm32H7Uart.Create("u2", chip, clk, chip.USART2, chip.PD5, chip.PA3,
            UartFamily.Line(115200), UartRx.Raw(), kernelSource: UartClockSource.Hsi);
        byte[]? blobBoth = clk.EncodeEarlyClockBlob([u1Hsi, u2Hsi]);
        if (blobBoth is null || System.Buffers.Binary.BinaryPrimitives.ReadUInt32LittleEndian(blobBoth.AsSpan(56, 4)) != 3u)
            throw new Exception("EncodeEarlyClockBlob did not encode muxFlags=3 for USART1(HSI)+USART2(HSI).");

        var u6Pclk = Stm32H7Uart.Create("u6", chip, clk, chip.USART6, chip.PC6, chip.PC7,
            UartFamily.Line(115200), UartRx.Raw(), kernelSource: UartClockSource.Pclk2);
        bool muxConflict = false;
        try { _ = clk.EncodeEarlyClockBlob([u1Hsi, u6Pclk]); }
        catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_CLOCK_CONFLICT", StringComparison.Ordinal)) { muxConflict = true; }
        if (!muxConflict)
            throw new Exception("Conflicting USART1(Hsi) + USART6(Pclk2) in EncodeEarlyClockBlob must throw OSCFG_CLOCK_CONFLICT.");

        var spiTooSlow = Stm32H7Spi.Create("spi4", chip, clk, chip.SPI4, chip.PE2, chip.PE5, chip.PE6, maxHz: 100_000);
        var spiCtx = new ValidationContext();
        spiTooSlow.Validate(spiCtx);
        if (!spiCtx.Errors.Any(e => e.Category == "OSCFG_CLOCK_CONFLICT"))
            throw new Exception("SPI4 MaxHz=100kHz (< 64MHz/256=250kHz) must fail OSCFG_CLOCK_CONFLICT.");

        bool extOverlap = false;
        try { _ = HardwareProfile.From(new OverlappingExtWindowBoard()); }
        catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_DMA_DOMAIN", StringComparison.Ordinal)) { extOverlap = true; }
        if (!extOverlap)
            throw new Exception("Overlapping ExternalMemoryWindows must fail OSCFG_DMA_DOMAIN.");

        // 32-bit top-of-address-space cached window alignment boundary:
        // CpuBase + Size == 0xFFFF_FFE0 (UINT32_MAX - 31) passes; 0xFFFF_FFE1 fails OSCFG_DMA_DOMAIN.
        var exactTopProfile = HardwareProfile.From(new TopBoundExtWindowBoard(0xFFFF_FF00UL, 0xE0UL));
        exactTopProfile.Validate();

        bool offByOneTopOverflow = false;
        try { _ = HardwareProfile.From(new TopBoundExtWindowBoard(0xFFFF_FF00UL, 0xE1UL)); }
        catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_DMA_DOMAIN", StringComparison.Ordinal)) { offByOneTopOverflow = true; }
        if (!offByOneTopOverflow)
            throw new Exception("Cached 32-bit ExternalMemoryWindow ending at 0xFFFF_FFE1 must fail OSCFG_DMA_DOMAIN.");

        var sharedGateProfile = HardwareProfile.From(new SharedClockGateBoard());
        sharedGateProfile.Validate();
    }

    Console.WriteLine("In-process BootArtifactsChecks passed.");
}
finally { temp.Delete(true); }

void Expect(params string[] names)
{
    if (!Directory.GetFiles(boot).Select(Path.GetFileName).Order().SequenceEqual(names.Order()))
        throw new Exception("Published files do not match expected v2 firmware and DTB artifacts.");
}

static Stm32H7ClockPlanAdapter CreateClockPlan() => Stm32H7Clock.From(new H723ClockPlan
{
    HseCrystalHz = 8_000_000,
    Pll1Source = Pll1ClockSource.HseCrystal,
    Pll1M = 4, Pll1N = 275, Pll1P = 1,
    SystemSource = SystemClockSource.Pll1P,
    CpuDivider = 1, AhbDivider = 2,
    Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
});

static byte[] MutateU32(byte[] source, int offset, uint value)
{
    byte[] copy = (byte[])source.Clone();
    System.Buffers.Binary.BinaryPrimitives.WriteUInt32BigEndian(copy.AsSpan(offset, 4), value);
    return copy;
}

static byte[] MutateLeU32(byte[] source, int offset, uint value)
{
    byte[] copy = (byte[])source.Clone();
    System.Buffers.Binary.BinaryPrimitives.WriteUInt32LittleEndian(copy.AsSpan(offset, 4), value);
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

static void ExpectInvalidRawDtb(byte[] malformed, string label)
{
    try
    {
        FdtDecoder.DecodeRawFdtToJson(malformed);
        throw new Exception($"Expected InvalidDataException for malformed raw FDT ({label}), but DecodeRawFdtToJson succeeded.");
    }
    catch (InvalidDataException)
    {
    }
}

sealed class HeadlessH723Board : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });
    public override string Name => "headless-h723-test";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

sealed class HeterogeneousH723Board : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });
    public override string Name => "heterogeneous-h723-test";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Stm32H7Uart.Create("uart0", H723, Clk, H723.USART1, H723.PA9, H723.PA10, UartFamily.Line(115200), UartRx.Raw(), useDma: false),
        Stm32H7Uart.Create("uart1", H723, Clk, H723.USART2, H723.PD5, H723.PA3, UartFamily.Line(115200), UartRx.Raw(), useDma: true, rxDma: H723.DMA1.Stream0, txDma: H723.DMA1.Stream1),
        Stm32H7Uart.Create("uart2", H723, Clk, H723.USART3, H723.PD8, H723.PD9, UartFamily.Line(9600, UartParity.Even), UartRx.Delimited(256, UartRxDelimiter.CrLf), useDma: true, rxDma: H723.DMA1.Stream2),
        Stm32H7Uart.Create("uart3", H723, Clk, H723.UART4, H723.PD1, H723.PD0, UartFamily.Line(4800), UartRx.Raw(), useDma: false),
    ];
    public override Aliases Aliases => new() { ["debug"] = "uart0", ["modbus"] = "uart2" };
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

sealed class IrqOnlyH723Board : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });
    public override string Name => "irq-only-h723-test";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Stm32H7Uart.Create("uart0", H723, Clk, H723.USART1, H723.PA9, H723.PA10, UartFamily.Line(115200), UartRx.Raw(), useDma: false)
    ];
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

sealed class OverlappingExtWindowBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });
    public override string Name => "overlap-ext-win-test";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IReadOnlyList<MemoryWindow> ExternalMemoryWindows =>
    [
        // Overlaps AXI_SRAM at 0x24000000
        new("BAD_EXT", 0x24000000UL, 0x24000000UL, 64UL * 1024UL, 0UL, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32u)
    ];
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

sealed class DummySharedGateNode(string name, ResourceUse sharedClockGate) : IDeviceNode
{
    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => SpiFamily.Ref;
    public DriverRef Driver => Stm32H7SpiNode.DriverRef;
    public SourceRef Source => new("board.cs", name);
    public InitLevel Level => InitLevel.Bus;
    public IEnumerable<ResourceUse> Resources => [sharedClockGate];
    public CValue FamilyConfig => SpiFamily.Ref.ConfigSchema!;
    public CValue HwConfig => Stm32H7SpiNode.DriverRef.ConfigSchema!;
    public IEnumerable<StorageRequest> Storage => [];
    public void Validate(ValidationContext ctx) { }
}

sealed class SharedClockGateBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });
    public override string Name => "shared-clock-gate-test";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var rccCfg = new CStruct(Stm32H7Providers.Rcc.ConfigType,
            [
                new CField("bus_group", new CInt(6, CIntKind.U32)),
                new CField("ll_bus_periph", new CInt(0x100, CIntKind.U32)),
                new CField("hal_periph_clk", new CInt(0, CIntKind.U64))
            ]);
            return
            [
                new DummySharedGateNode("dev_a", new ResourceUse(Stm32H7Providers.Rcc, rccCfg,
                    [new ResourceKey("clock", "FDCAN1"), new ResourceKey("clock-gate", "6:0x100")])),
                new DummySharedGateNode("dev_b", new ResourceUse(Stm32H7Providers.Rcc, rccCfg,
                    [new ResourceKey("clock", "FDCAN2"), new ResourceKey("clock-gate", "6:0x100")]))
            ];
        }
    }
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

sealed class TopBoundExtWindowBoard(ulong cpuBase, ulong size) : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });
    public override string Name => "top-bound-ext-win-test";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IReadOnlyList<MemoryWindow> ExternalMemoryWindows =>
    [
        new("TOP_EXT", cpuBase, cpuBase, size, 0UL, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32u)
    ];
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}
