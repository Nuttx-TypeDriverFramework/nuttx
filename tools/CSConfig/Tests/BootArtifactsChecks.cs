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
        if (uart0.GetProperty("properties").GetProperty("compatible").GetProperty("value").GetString() != "st,stm32h7-uart" ||
            uart0.GetProperty("nodes").GetProperty("family-config").GetProperty("properties").GetProperty("use_dma").GetProperty("value").GetUInt32() != 1u)
            throw new Exception("FdtDecoder did not decode uart0 compatible/family-config.");
    }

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
        typedFwC.Contains("return ", StringComparison.Ordinal))
        throw new Exception("typed_firmware.c missing expected v2 firmware tables or contains function body.");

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

    // Verify Stm32H7UartNode 10ms RX ring budget (pass + fail).
    {
        var chip = STM32H723ZGT6.Chip;
        var clk = CreateClockPlan();
        var passNode = Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10,
            UartFamily.Line(115200), UartRx.Raw(128), useDma: true, rxDma: chip.DMA1.Stream0, txDma: chip.DMA1.Stream1);
        var passCtx = new ValidationContext();
        passNode.Validate(passCtx);
        if (passCtx.HasErrors)
            throw new Exception($"128-byte ring at 115200 bps should pass 10ms budget, got: {string.Join("; ", passCtx.Errors)}");

        var failNode = Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10,
            UartFamily.Line(115200), UartRx.Raw(96), useDma: true, rxDma: chip.DMA1.Stream0, txDma: chip.DMA1.Stream1);
        var failCtx = new ValidationContext();
        failNode.Validate(failCtx);
        if (!failCtx.Errors.Any(e => e.Category == "OSCFG_CONFIG_MISSING" && e.Description.Contains("10 ms", StringComparison.Ordinal)))
            throw new Exception("96-byte ring at 115200 bps must fail OSCFG_CONFIG_MISSING 10ms check.");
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
        Stm32H7Uart.Create("uart0", H723, Clk, H723.USART1, H723.PA9, H723.PA10, UartFamily.Line(115200), UartRx.Raw(512), useDma: false),
        Stm32H7Uart.Create("uart1", H723, Clk, H723.USART2, H723.PD5, H723.PA3, UartFamily.Line(115200), UartRx.Raw(512), useDma: true, rxDma: H723.DMA1.Stream0, txDma: H723.DMA1.Stream1),
        Stm32H7Uart.Create("uart2", H723, Clk, H723.USART3, H723.PD8, H723.PD9, UartFamily.Line(9600, UartParity.Even), UartRx.Delimited(256, 4, UartRxDelimiter.CrLf), useDma: true, rxDma: H723.DMA1.Stream2),
        Stm32H7Uart.Create("uart3", H723, Clk, H723.UART4, H723.PD1, H723.PD0, UartFamily.Line(4800), UartRx.Raw(256), useDma: false),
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
        Stm32H7Uart.Create("uart0", H723, Clk, H723.USART1, H723.PA9, H723.PA10, UartFamily.Line(115200), UartRx.Raw(512), useDma: false)
    ];
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}
