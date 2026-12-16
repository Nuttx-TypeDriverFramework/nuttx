#:project ../Hardware/CSConfig.Hardware.csproj
#:project ../Codegen/CSConfig.Codegen.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:project ../../../../modules/ST/soc/stm32/h7/host/Stm32H7Host.csproj
#:property PublishAot=false
using System.Buffers.Binary;
using System.Diagnostics;
using System.Globalization;
using System.Runtime.CompilerServices;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using CSConfig.Codegen;
using CSConfig.Hardware;
using CSConfig.NuttX;
using CSConfig.NuttX.Families;
using ST.STM32.STM32H7;
using ST.STM32.STM32H7.Host;
using ST.STM32.STM32H7.STM32H723;

string repoRoot = ResolveRepoRoot(args);
string? cliDllOverride = ReadArgOption(args, "--cli-dll");
string? roundtripExeOverride = ReadArgOption(args, "--roundtrip-exe");

var work = Directory.CreateTempSubdirectory("csconfig-codegen-checks-");
try
{
    TestCValueEmitter();
    TestEmitterV3Primitives();
    TestIncludeCollector();
    TestIntelHexWriter();
    TestArtifactStagingAndDeterminism(work.FullName);
    TestPlatformDtbWriterValidation();
    TestUartFamilyConfigClangCompile(repoRoot, work.FullName);

    string cliDll = cliDllOverride ?? BuildCliDll(repoRoot, work.FullName);
    string roundtripExe = roundtripExeOverride ?? BuildRoundtripExe(repoRoot, work.FullName);

    // Run typed_dtb_roundtrip self-test mode (argc == 1)
    var (selfRc, selfOut, selfErr) = RunProcess(roundtripExe, []);
    Assert(selfRc == 0 && selfOut.Contains("PASS", StringComparison.Ordinal),
        $"typed_dtb_roundtrip self-test failed (rc={selfRc}): {selfOut}\n{selfErr}");

    TestRealBoardDtbRoundtrip(repoRoot, work.FullName, cliDll, roundtripExe);
    TestMultiDeviceTopologyDtbRoundtrip(work.FullName, cliDll, roundtripExe);
    TestV3CountFieldAndDmaCaps(repoRoot);

    Console.WriteLine("All CodegenChecks (§8.1 Tests 1 & 3) passed.");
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
    throw new InvalidOperationException("Expected exception not thrown: " + message);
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

static void TestCValueEmitter()
{
    // All 12 CIntKind suffixes & edge values
    Assert(CValueEmitter.EmitInitializer(new CInt(255, CIntKind.U8)) == "255u", "U8 mismatch.");
    Assert(CValueEmitter.EmitInitializer(new CInt(unchecked((ulong)-128L), CIntKind.I8)) == "-128", "I8 min mismatch.");
    Assert(CValueEmitter.EmitInitializer(new CInt(65535, CIntKind.U16)) == "65535u", "U16 mismatch.");
    Assert(CValueEmitter.EmitInitializer(new CInt(unchecked((ulong)-32768L), CIntKind.I16)) == "-32768", "I16 min mismatch.");
    Assert(CValueEmitter.EmitInitializer(new CInt(4294967295u, CIntKind.U32)) == "4294967295u", "U32 mismatch.");
    Assert(CValueEmitter.EmitInitializer(new CInt(unchecked((ulong)int.MinValue), CIntKind.I32)) == "(-2147483647 - 1)", "INT32_MIN mismatch.");
    Assert(CValueEmitter.EmitInitializer(new CInt(unchecked((ulong)-42L), CIntKind.I32)) == "-42", "I32 negative mismatch.");
    Assert(CValueEmitter.EmitInitializer(new CInt(ulong.MaxValue, CIntKind.U64)) == "18446744073709551615ULL", "U64 mismatch.");
    Assert(CValueEmitter.EmitInitializer(new CInt(unchecked((ulong)long.MinValue), CIntKind.I64)) == "(-9223372036854775807LL - 1LL)", "INT64_MIN mismatch.");
    Assert(CValueEmitter.EmitInitializer(new CInt(4096, CIntKind.Size)) == "4096u", "Size 32-bit mismatch.");
    Assert(CValueEmitter.EmitInitializer(new CInt(1UL << 40, CIntKind.Size)) == "1099511627776ULL", "Size 64-bit mismatch.");
    Assert(CValueEmitter.EmitInitializer(new CInt(0x20001000u, CIntKind.UIntPtr)) == "0x20001000u", "UIntPtr 32-bit mismatch.");
    Assert(CValueEmitter.EmitInitializer(new CInt(0x123456789ABCDEF0UL, CIntKind.UIntPtr)) == "0x123456789abcdef0ULL", "UIntPtr 64-bit mismatch.");
    Assert(CValueEmitter.EmitInitializer(new CInt(0x40011000u, CIntKind.Hex32)) == "0x40011000u", "Hex32 mismatch.");
    Assert(CValueEmitter.EmitInitializer(new CInt(0x080E0000UL, CIntKind.Hex64)) == "0x00000000080e0000ULL", "Hex64 mismatch.");

    // Range rejections
    AssertThrows<InvalidDataException>(() => CValueEmitter.EmitInitializer(new CInt(256, CIntKind.U8)), "U8 overflow must throw.");
    AssertThrows<InvalidDataException>(() => CValueEmitter.EmitInitializer(new CInt(128, CIntKind.I8)), "I8 overflow must throw.");
    AssertThrows<InvalidDataException>(() => CValueEmitter.EmitInitializer(new CInt(1UL << 32, CIntKind.U32)), "U32 overflow must throw.");
    AssertThrows<InvalidDataException>(() => CValueEmitter.EmitInitializer(new CInt(1UL << 31, CIntKind.I32)), "I32 overflow must throw.");
    AssertThrows<InvalidDataException>(() => CValueEmitter.EmitInitializer(new CInt(1UL << 32, CIntKind.Hex32)), "Hex32 overflow must throw.");

    // CBool & CNull
    Assert(CValueEmitter.EmitInitializer(new CBool(true)) == "true", "CBool true mismatch.");
    Assert(CValueEmitter.EmitInitializer(new CBool(false)) == "false", "CBool false mismatch.");
    Assert(CValueEmitter.EmitInitializer(CNull.Value) == "NULL", "CNull mismatch.");

    // CStr strict UTF-8 octal escaping
    string escaped = CValueEmitter.EscapeStringLiteral("a\"b\\c?d\ne\rf\tg\0\x1F\x7F中文");
    Assert(escaped == "\"a\\\"b\\\\c\\?d\\ne\\rf\\tg\\000\\037\\177\\344\\270\\255\\346\\226\\207\"",
        $"Unexpected CStr escaping: {escaped}");
    AssertThrows<InvalidDataException>(() => CValueEmitter.EscapeStringLiteral("\uD800"), "Lone surrogate must throw.");

    // CIdent validation
    Assert(CValueEmitter.EmitInitializer(new CIdent("USART1", "<stm32h7xx_hal.h>")) == "USART1", "Valid CIdent mismatch.");
    AssertThrows<InvalidDataException>(() => CValueEmitter.EmitInitializer(new CIdent("1bad")), "Leading digit CIdent must throw.");
    AssertThrows<InvalidDataException>(() => CValueEmitter.EmitInitializer(new CIdent("foo()")), "Function-call CIdent must throw.");

    // CBytes emission & bounds
    var emptyBytes = new CBytes([], 64u);
    Assert(emptyBytes.ResolvedMaxBytes == 64u, "CBytes explicit MaxBytes mismatch.");
    Assert(new CBytes([]).ResolvedMaxBytes == 1u, "Empty CBytes default ResolvedMaxBytes must be 1.");
    Assert(CValueEmitter.EmitInitializer(emptyBytes) == "{ .data = NULL, .len = 0u }", "Empty CBytes emission mismatch.");
    var sampleBytes = new CBytes([0x12, 0x01, 0x00, 0x02], 18u);
    Assert(CValueEmitter.EmitInitializer(sampleBytes) == "{ .data = (const uint8_t[]){ 0x12u, 0x01u, 0x00u, 0x02u }, .len = 4u }",
        "CBytes inline emission mismatch.");
    var bytesCtx = new CValueEmitContext { ResolveBytesRef = _ => "g_blob_0" };
    Assert(CValueEmitter.EmitInitializer(sampleBytes, bytesCtx) == "{ .data = g_blob_0, .len = 4u }",
        "CBytes resolved-symbol emission mismatch.");
    string staticArr = CValueEmitter.EmitStaticByteArray("g_blob_0", sampleBytes);
    Assert(staticArr == "static const uint8_t g_blob_0[4u] =\n{\n  0x12u, 0x01u, 0x00u, 0x02u\n};",
        $"Unexpected EmitStaticByteArray output:\n{staticArr}");
    AssertThrows<InvalidDataException>(() => CValueEmitter.EmitInitializer(new CBytes(new byte[5], 4u)),
        "CBytes exceeding MaxBytes must throw.");
    AssertThrows<InvalidDataException>(() => CValueEmitter.EmitInitializer(new CBytes([1], CBytes.HardMaxBytes + 1u)),
        "CBytes exceeding HardMaxBytes must throw.");

    // CArray (non-empty + empty rejection)
    var arr = new CArray(new CType("uint32_t", "<stdint.h>"), [new CInt(1, CIntKind.U32), new CInt(2, CIntKind.U32)]);
    Assert(CValueEmitter.EmitInitializer(arr) == "{\n  1u,\n  2u\n}", "CArray emission mismatch.");
    AssertThrows<InvalidDataException>(() => CValueEmitter.EmitInitializer(new CArray(new CType("uint32_t", "<stdint.h>"), [])),
        "Empty CArray must throw.");

    // CStruct (empty { 0 }, designated initializers, duplicate/invalid field rejection)
    var emptyStruct = new CStruct(new CType("empty_t", "<empty.h>"), []);
    Assert(CValueEmitter.EmitInitializer(emptyStruct) == "{ 0 }", "Empty CStruct must emit { 0 }.");

    var dev = new TestDevice("uart0");
    var prov = new TestProvider("stm32h7_rcc", "<arch/chip/stm32h7_variant.h>", ResourceKind.Clock);
    var storage = new StorageRequest("uart0_rx_ring", 512, 32, "D2_SRAM1");
    var ctx = new CValueEmitContext
    {
        ResolveNodeRef = n => $"&g_dev_{n.Name}",
        ResolveProviderRef = p => $"&{p.Symbol}.base",
        ResolveStorageRef = s => s.Name
    };
    var fullStruct = new CStruct(
        new CType("demo_cfg_t", "<demo.h>"),
        [
            new CField("peer", new CRefNode(dev)),
            new CField("clk", new CRefProvider(prov)),
            new CField("ring", new CRefStorage(storage)),
            new CField("nested", new CStruct(new CType("sub_t", "<demo.h>"), [new CField("flag", new CBool(true))]))
        ]);
    string structC = CValueEmitter.EmitInitializer(fullStruct, ctx);
    Assert(structC == "{\n  .peer = &g_dev_uart0,\n  .clk = &stm32h7_rcc.base,\n  .ring = uart0_rx_ring,\n  .nested = {\n    .flag = true\n  }\n}",
        $"Unexpected CStruct emission:\n{structC}");
    Assert(!structC.Contains('\r') && !structC.Contains("return ", StringComparison.Ordinal),
        "Generated C initializer must use LF and contain zero function bodies.");

    AssertThrows<InvalidOperationException>(() => CValueEmitter.EmitInitializer(new CRefNode(dev)),
        "Missing ResolveNodeRef must throw.");
    AssertThrows<InvalidDataException>(() => CValueEmitter.EmitInitializer(new CStruct(new CType("dup_t", "<d.h>"),
        [new CField("x", new CInt(1)), new CField("x", new CInt(2))])),
        "Duplicate CStruct field must throw.");
}

static void TestEmitterV3Primitives()
{
    // 1. CValueValidation single source of truth
    Assert(CValueValidation.IsValidIdentifier("foo_123") &&
           CValueValidation.IsValidIdentifier("_bar") &&
           !CValueValidation.IsValidIdentifier("") &&
           !CValueValidation.IsValidIdentifier(null) &&
           !CValueValidation.IsValidIdentifier("1abc") &&
           !CValueValidation.IsValidIdentifier("a-b"),
        "CValueValidation.IsValidIdentifier mismatch.");
    Assert(CValueValidation.NormalizeIntKind(CIntKind.Hex32) == CIntKind.U32 &&
           CValueValidation.NormalizeIntKind(CIntKind.Hex64) == CIntKind.U64 &&
           CValueValidation.NormalizeIntKind(CIntKind.I16) == CIntKind.I16,
        "CValueValidation.NormalizeIntKind mismatch.");
    Assert(CValueValidation.TryValidateIntRange(255UL, CIntKind.U8, out _), "U8 max should pass.");
    Assert(!CValueValidation.TryValidateIntRange(256UL, CIntKind.U8, out _), "U8 overflow should fail.");
    Assert(CValueValidation.TryValidateIntRange(unchecked((ulong)(long)sbyte.MinValue), CIntKind.I8, out _), "I8 min should pass.");
    Assert(!CValueValidation.TryValidateIntRange(unchecked((ulong)(long)(sbyte.MinValue - 1)), CIntKind.I8, out _), "I8 underflow should fail.");
    Assert(CValueValidation.TryValidateIntRange(uint.MaxValue, CIntKind.Hex32, out _), "Hex32 max should pass.");
    Assert(!CValueValidation.TryValidateIntRange((ulong)uint.MaxValue + 1UL, CIntKind.Hex32, out _), "Hex32 overflow should fail.");

    // 2. CSourceWriter: deferred indent on empty interpolated lines & fr-FR culture invariance & macro wrapping
    var w = new CSourceWriter();
    w.PushIndent();
    w.Line($"");
    string empty = string.Empty;
    w.Line($"{empty}");
    w.Line("nonempty");
    w.PopIndent();
    Assert(w.ToString() == "\n\n  nonempty\n",
        $"CSourceWriter empty interpolated line under indent must emit zero spaces, got: {w.ToString().Replace("\n", "\\n")}");

    string RenderCultureSample()
    {
        var cw = new CSourceWriter();
        cw.SectionBanner(1, "Sample");
        cw.PushIndent();
        cw.Line($"val = {1234567u}u; hex = 0x{0xabcd1234u:x8}u; ratio = {1.5:0.00};");
        cw.WriteMacroCallWrapped("OS_FIELD_ARRAY",
            ["very_long_struct_config_type_name_t", "very_long_field_identifier_name", "very_long_element_type_name_t", "g_os_fields_type_very_long_element_table", "16u"],
            suffix: ",", maxCols: 120);
        cw.PopIndent();
        return cw.ToString();
    }

    var savedCulture = CultureInfo.CurrentCulture;
    string invOut, frOut;
    try
    {
        CultureInfo.CurrentCulture = CultureInfo.InvariantCulture;
        invOut = RenderCultureSample();
        CultureInfo.CurrentCulture = new CultureInfo("fr-FR");
        frOut = RenderCultureSample();
    }
    finally
    {
        CultureInfo.CurrentCulture = savedCulture;
    }
    Assert(invOut == frOut, $"CSourceWriter must be culture-invariant across fr-FR:\nINV:\n{invOut}\nFR:\n{frOut}");
    foreach (string line in invOut.Split('\n'))
    {
        Assert(line.Length <= 120, $"CSourceWriter wrapped line exceeded 120 cols ({line.Length}): {line}");
        Assert(!line.EndsWith(' ') && !line.EndsWith('\t'), $"CSourceWriter line has trailing whitespace: '{line}'");
    }

    // 3. CValueEmitter.AppendHexByteRows: zero trailing whitespace and single-space lineSuffix
    byte[] hexSample = Enumerable.Range(0, 20).Select(i => (byte)i).ToArray();
    var hexSb = new StringBuilder();
    CValueEmitter.AppendHexByteRows(hexSb, hexSample, bytesPerLine: 8, indent: "    ", lineSuffix: " \\");
    string hexText = hexSb.ToString();
    Assert(!hexText.Contains(",  \\", StringComparison.Ordinal), $"AppendHexByteRows must not emit ',  \\':\n{hexText}");
    Assert(hexText.Contains("0x07u, \\\n", StringComparison.Ordinal), $"AppendHexByteRows missing single-space continuation:\n{hexText}");

    // 4. IncludeCollector empty CBytes -> <stddef.h> + tiered FormatDirectives
    var emptyBytesInc = new IncludeCollector();
    emptyBytesInc.Add(new CBytes([], 16u));
    Assert(emptyBytesInc.FormatDirectives() == "#include <stddef.h>\n#include <stdint.h>\n",
        $"Empty CBytes must collect <stddef.h> and <stdint.h>, got:\n{emptyBytesInc.FormatDirectives()}");

    var tieredInc = new IncludeCollector();
    tieredInc.Add("<stdint.h>");
    tieredInc.Add("<b/hdr.h>");
    tieredInc.Add("<a/hdr.h>");
    string tiered = tieredInc.FormatDirectives(h => h.StartsWith("<std", StringComparison.Ordinal) ? 0 : 1);
    Assert(tiered == "#include <stdint.h>\n\n#include <a/hdr.h>\n#include <b/hdr.h>\n",
        $"Tiered IncludeCollector output mismatch:\n{tiered}");
}

static void TestIncludeCollector()
{
    var collector = new IncludeCollector();
    collector.Add("  <stdint.h> ");
    collector.Add("\"local/z.h\"");
    collector.Add("local/a.h");
    collector.Add("<stdbool.h>");
    collector.Add("<stdint.h>"); // duplicate
    collector.Add((string?)null);
    collector.Add("   ");
    collector.Add(new CStruct(new CType("my_t", "<my_hdr.h>"),
    [
        new CField("sz", new CInt(4, CIntKind.Size)),
        new CField("ptr", CNull.Value),
        new CField("id", new CIdent("FOO", "<foo.h>"))
    ]));

    string formatted = collector.FormatDirectives();
    string expected =
        "#include <foo.h>\n" +
        "#include <my_hdr.h>\n" +
        "#include <stdbool.h>\n" +
        "#include <stddef.h>\n" +
        "#include <stdint.h>\n" +
        "#include \"local/a.h\"\n" +
        "#include \"local/z.h\"\n";
    Assert(formatted == expected, $"Unexpected IncludeCollector output:\n{formatted}");

    // CBytes MUST collect ONLY <stdint.h> (strict open-source core boundary).
    var bytesOnlyCollector = new IncludeCollector();
    bytesOnlyCollector.Add(new CBytes([0xAA, 0xBB], 16u));
    Assert(bytesOnlyCollector.FormatDirectives() == "#include <stdint.h>\n",
        $"IncludeCollector.Add(CBytes) must emit only <stdint.h>, got:\n{bytesOnlyCollector.FormatDirectives()}");

    // FamilyRef.StorageHeader is collected only when includeStorageHeader is true.
    var testFam = new FamilyRef(
        "testfam",
        "TEST_FAM",
        new CType("test_fam_dev", "<test/fam_storage.h>"),
        new CType("test_fam_cfg", "<test/fam.h>"),
        "<test/fam.h>",
        "<test/fam_storage.h>");
    var testDrv = new DriverRef(
        "test_drv",
        "vendor,test-drv",
        "<test/drv.h>",
        "TEST_DRV",
        testFam);
    var drvPubOnly = new IncludeCollector();
    drvPubOnly.Add(testDrv, includeStorageHeader: false);
    Assert(!drvPubOnly.FormatDirectives().Contains("<test/fam_storage.h>", StringComparison.Ordinal),
        "IncludeCollector must not emit FamilyRef.StorageHeader when includeStorageHeader is false.");
    var drvWithStorage = new IncludeCollector();
    drvWithStorage.Add(testDrv, includeStorageHeader: true);
    Assert(drvWithStorage.FormatDirectives().Contains("<test/fam_storage.h>", StringComparison.Ordinal),
        "IncludeCollector must emit FamilyRef.StorageHeader when includeStorageHeader is true.");

    AssertThrows<InvalidDataException>(() => collector.Add("<unclosed.h"), "Malformed angle include must throw.");
    AssertThrows<InvalidDataException>(() => collector.Add("bad\nline.h"), "Newline in include must throw.");
}

static void TestIntelHexWriter()
{
    // Span across 64 KiB boundary (0x080EFFF0 .. 0x080F0010, 32 bytes)
    byte[] payload = Enumerable.Range(0, 37).Select(i => (byte)((i * 37 + 11) & 0xFF)).ToArray();
    const uint baseAddr = 0x080EFFFCu;
    string hex = IntelHexWriter.Format(baseAddr, payload);

    Assert(!hex.Contains('\r'), "IntelHexWriter must use LF only.");
    Assert(hex.EndsWith(":00000001FF\n", StringComparison.Ordinal), "IntelHexWriter must end with EOF record.");

    byte[] parsed = ParseIntelHex(hex, baseAddr, payload.Length);
    Assert(parsed.SequenceEqual(payload), "Intel HEX decoded bytes did not match input payload.");

    // Verify 64 KiB boundary split produced both 0x080E and 0x080F ELA records
    Assert(hex.Contains(":02000004080EE4\n", StringComparison.Ordinal), "Missing upper 0x080E ELA record.");
    Assert(hex.Contains(":02000004080FE3\n", StringComparison.Ordinal), "Missing upper 0x080F ELA record.");

    // Empty payload produces only EOF
    Assert(IntelHexWriter.Format(0x080E0000u, ReadOnlySpan<byte>.Empty) == ":00000001FF\n",
        "Empty Intel HEX must contain only EOF record.");

    AssertThrows<ArgumentOutOfRangeException>(() => IntelHexWriter.Format(0xFFFFFFFEu, new byte[4]),
        "32-bit address wrap must throw.");
}

static void TestArtifactStagingAndDeterminism(string workDir)
{
    string file = Path.Combine(workDir, "staged.c");
    Assert(ArtifactStaging.WriteIfChanged(file, "const int x = 1;\n"), "Initial write must return true.");
    DateTime mtime = File.GetLastWriteTimeUtc(file);
    Thread.Sleep(25);
    Assert(!ArtifactStaging.WriteIfChanged(file, "const int x = 1;\n"), "Unchanged write must return false.");
    Assert(File.GetLastWriteTimeUtc(file) == mtime, "Unchanged WriteIfChanged must preserve mtime.");
    Assert(ArtifactStaging.WriteIfChanged(file, "const int x = 2;\n"), "Changed write must return true.");

    // [D3-P3-2] InvalidateDirectory with a custom lockFilePath outside parent whose directory does not exist yet
    string pubDir = Path.Combine(workDir, "custom-lock-pub");
    Directory.CreateDirectory(pubDir);
    File.WriteAllText(Path.Combine(pubDir, "stale.txt"), "stale\n");
    string customLockDir = Path.Combine(workDir, "external-locks", "nested");
    string customLock = Path.Combine(customLockDir, "custom.lock");
    ArtifactStaging.InvalidateDirectory(pubDir, customLock);
    Assert(!Directory.Exists(pubDir), "InvalidateDirectory with external custom lockFilePath must retire published directory.");

    // Non-existent published directory & non-existent custom lock must be a no-op without creating customLockDir
    string missingPub = Path.Combine(workDir, "never-published");
    string missingLockDir = Path.Combine(workDir, "never-created-lock-dir");
    ArtifactStaging.InvalidateDirectory(missingPub, Path.Combine(missingLockDir, "noop.lock"));
    Assert(!Directory.Exists(missingLockDir), "InvalidateDirectory must not create external lock dir when nothing exists to retire.");
}

static void TestRealBoardDtbRoundtrip(string repoRoot, string workDir, string cliDll, string roundtripExe)
{
    string boardManifest = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "module.json");
    string socManifest = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "module.json");
    var profile = BoardTreeLoader.Load(boardManifest, socManifest);
    var platform = profile.MainPlatform;

    byte[] fp = SHA256.HashData(Encoding.UTF8.GetBytes(profile.Fingerprint()));
    byte[] dtb1 = PlatformDtbWriter.Write(platform, fp);
    byte[] dtb2 = PlatformDtbWriter.Write(platform, fp);
    Assert(dtb1.SequenceEqual(dtb2), "PlatformDtbWriter must be byte-deterministic for real H723 board.");
    Assert(BinaryPrimitives.ReadUInt32BigEndian(dtb1.AsSpan(0, 4)) == PlatformDtbWriter.FdtMagic,
        "PlatformDtbWriter output must begin directly with 0xd00dfeed at byte 0.");

    string hex1 = IntelHexWriter.Format(platform.Firmware.Dtb.Address, dtb1);
    string hex2 = IntelHexWriter.Format(platform.Firmware.Dtb.Address, dtb2);
    Assert(hex1 == hex2, "IntelHexWriter must be byte-deterministic.");
    byte[] hexDecoded = ParseIntelHex(hex1, (uint)platform.Firmware.Dtb.Address, dtb1.Length);
    Assert(hexDecoded.SequenceEqual(dtb1), "Intel HEX roundtrip mismatch for real H723 board.");

    // Also emit CValue initializers + includes for every H723 device to verify zero function bodies & valid C
    var collector = new IncludeCollector();
    var emitCtx = new CValueEmitContext
    {
        ResolveNodeRef = n => $"&g_dev_{n.Name}",
        ResolveProviderRef = p => $"&{p.Symbol}.base",
        ResolveStorageRef = s => s.Name
    };
    foreach (var dev in platform.Devices)
    {
        collector.Add(dev, includeStorageHeader: true);
        string hwC = CValueEmitter.EmitInitializer(dev.HwConfig, emitCtx);
        string famC = CValueEmitter.EmitInitializer(dev.FamilyConfig, emitCtx);
        Assert(!hwC.Contains("return ", StringComparison.Ordinal) && !famC.Contains("return ", StringComparison.Ordinal),
            "Emitted CValue must contain zero function bodies.");
    }
    string includes = collector.FormatDirectives();
    Assert(includes.Contains("#include <nuttx/typed/uart.h>\n", StringComparison.Ordinal) &&
           includes.Contains("#include <nuttx/typed/backend/uart_storage.h>\n", StringComparison.Ordinal) &&
           includes.Contains("#include <arch/chip/stm32h7_variant.h>\n", StringComparison.Ordinal),
        $"Missing expected includes:\n{includes}");

    string dtbPath = Path.Combine(workDir, "ics-stm32h723zg.dtb");
    File.WriteAllBytes(dtbPath, dtb1);

    VerifyCrossDecoderParity(platform, fp, dtb1, dtbPath, cliDll, roundtripExe);
    VerifyMalformedRejections(dtb1, workDir, cliDll, roundtripExe);
}

static void TestMultiDeviceTopologyDtbRoundtrip(string workDir, string cliDll, string roundtripExe)
{
    var clkProvider = new TestProvider("stm32h7_rcc", "<arch/chip/stm32h7_variant.h>", ResourceKind.Clock);
    var dmaProvider = new TestProvider("stm32h7_dma", "<arch/chip/stm32h7_variant.h>", ResourceKind.Dma);
    var busParent = new TestTopoDevice("spi1", InitLevel.Bus, parent: null, clkProvider);
    var childDev = new TestTopoDevice("flash0", InitLevel.Bus, parent: busParent, dmaProvider, peerRef: busParent);

    byte[] fp = Enumerable.Range(0, 32).Select(i => (byte)(0x30 + i)).ToArray();
    var platform = new TestTopoPlatform(
        "topo-test-board",
        new TestChip(),
        new TestClockPlan(),
        [childDev, busParent],
        [dmaProvider, clkProvider],
        [Alias.Bind("storage", "flash0"), Alias.Bind("bus", "spi1")],
        new Chosen { Console = "spi1" });

    byte[] dtb = PlatformDtbWriter.Write(platform, fp);
    string dtbPath = Path.Combine(workDir, "topo-test.dtb");
    File.WriteAllBytes(dtbPath, dtb);

    VerifyCrossDecoderParity(platform, fp, dtb, dtbPath, cliDll, roundtripExe);
}

static void VerifyCrossDecoderParity(
    IPlatform platform,
    byte[] expectedFingerprint,
    byte[] dtbBytes,
    string dtbPath,
    string cliDll,
    string roundtripExe)
{
    Assert(BinaryPrimitives.ReadUInt32BigEndian(dtbBytes.AsSpan(0, 4)) == PlatformDtbWriter.FdtMagic,
        "DTB must begin directly with standard FDT magic 0xd00dfeed at byte 0.");

    string directJson = FdtDecoder.DecodeToJson(dtbBytes);
    var (cliRc, cliOut, cliErr) = RunProcess("dotnet", [cliDll, "decode-dtb", dtbPath]);
    Assert(cliRc == 0, $"csconfig decode-dtb failed (rc={cliRc}): {cliErr}");
    Assert(cliOut.Replace("\r\n", "\n") == directJson.Replace("\r\n", "\n"),
        "csconfig decode-dtb JSON differs from FdtDecoder.DecodeToJson.");

    var (cRc, cOut, cErr) = RunProcess(roundtripExe, [dtbPath]);
    Assert(cRc == 0, $"typed_dtb_roundtrip failed (rc={cRc}): {cErr}");

    using var csDoc = JsonDocument.Parse(cliOut);
    using var cDoc = JsonDocument.Parse(cOut);
    var csRoot = csDoc.RootElement;
    var cRoot = cDoc.RootElement;

    Assert(!csRoot.TryGetProperty("earlyHeader", out _) && !cRoot.TryGetProperty("earlyHeader", out _),
        "Standard FDT JSON must not contain earlyHeader.");

    // 1. Standard FDT header exact parity
    var csHdr = csRoot.GetProperty("header");
    var cHdr = cRoot.GetProperty("header");
    foreach (string field in new[] { "magic", "totalSize", "version", "lastCompVersion", "offDtStruct", "sizeDtStruct", "offDtStrings", "sizeDtStrings", "offMemRsvmap" })
    {
        Assert(csHdr.GetProperty(field).ToString() == cHdr.GetProperty(field).ToString(),
            $"FDT header field '{field}' mismatch between C# and C decoders.");
    }
    Assert(csHdr.GetProperty("magic").GetString() == "0xd00dfeed" &&
           csHdr.GetProperty("totalSize").GetUInt32() == (uint)dtbBytes.Length,
        "FDT header magic or totalSize mismatch.");

    // 2. Recursive node & property parity across the entire FDT tree
    AssertNodeTreeParity(csRoot.GetProperty("root"), cRoot.GetProperty("root"));

    // 3. Root integrity & semantic parity against original IPlatform (zero clock data in DTB!)
    string expectedFpHex = Convert.ToHexStringLower(expectedFingerprint);
    var csRootProps = csRoot.GetProperty("root").GetProperty("properties");
    var cRootProps = cRoot.GetProperty("root").GetProperty("properties");
    Assert(!csRootProps.TryGetProperty("clock-config", out _) && !csRootProps.TryGetProperty("system-clock-hz", out _),
        "Standard FDT must not embed clock-config or system-clock-hz.");
    Assert(csRootProps.GetProperty("format-version").GetProperty("value").GetUInt32() == PlatformDtbWriter.FormatVersion &&
           cRootProps.GetProperty("format-version").GetProperty("u32").GetUInt32() == PlatformDtbWriter.FormatVersion,
        "format-version parity failed.");
    Assert(csRootProps.GetProperty("firmware-fingerprint").GetProperty("hex").GetString() == expectedFpHex &&
           cRootProps.GetProperty("firmware-fingerprint").GetProperty("hex").GetString() == expectedFpHex,
        "firmware-fingerprint parity failed.");
    Assert(csRootProps.GetProperty("crc32").GetProperty("value").GetUInt32() ==
           cRootProps.GetProperty("crc32").GetProperty("u32").GetUInt32(),
        "crc32 parity failed.");
    Assert(cRootProps.GetProperty("board").GetProperty("string").GetString() == platform.BoardName, "C root.board mismatch.");
    Assert(cRootProps.GetProperty("part").GetProperty("string").GetString() == platform.Chip.Name, "C root.part mismatch.");
    Assert(cRootProps.GetProperty("architecture").GetProperty("string").GetString() == platform.Chip.Architecture, "C root.architecture mismatch.");

    var cNodes = cRoot.GetProperty("root").GetProperty("nodes");
    if (!string.IsNullOrWhiteSpace(platform.Chosen.Console))
    {
        Assert(cNodes.GetProperty("chosen").GetProperty("properties").GetProperty("console").GetProperty("string").GetString() == platform.Chosen.Console,
            "C chosen.console mismatch.");
    }

    var cAliasProps = cNodes.GetProperty("aliases").GetProperty("properties");
    foreach (var (alias, target) in platform.Aliases.Pairs)
        Assert(cAliasProps.GetProperty(alias).GetProperty("string").GetString() == target, $"C alias '{alias}' mismatch.");

    var cDevices = cNodes.GetProperty("devices").GetProperty("nodes");
    Assert(cNodes.GetProperty("devices").GetProperty("properties").GetProperty("count").GetProperty("u32").GetUInt32() == (uint)platform.Devices.Count,
        "C devices.count mismatch.");
    foreach (var dev in platform.Devices)
    {
        var cDev = cDevices.GetProperty(dev.Name);
        var cDevProps = cDev.GetProperty("properties");
        Assert(cDevProps.GetProperty("compatible").GetProperty("string").GetString() == dev.Driver.Compatible, $"C device '{dev.Name}' compatible mismatch.");
        Assert(cDevProps.GetProperty("family").GetProperty("string").GetString() == dev.Family.Name, $"C device '{dev.Name}' family mismatch.");
        Assert(cDevProps.GetProperty("driver-symbol").GetProperty("string").GetString() == dev.Driver.Symbol, $"C device '{dev.Name}' driver-symbol mismatch.");
        Assert(cDevProps.GetProperty("init-level").GetProperty("u32").GetUInt32() == (uint)dev.Level, $"C device '{dev.Name}' init-level mismatch.");
    }
}

static void AssertNodeTreeParity(JsonElement csNode, JsonElement cNode)
{
    Assert(csNode.GetProperty("name").GetString() == cNode.GetProperty("name").GetString(), "Node name parity failed.");
    Assert(csNode.GetProperty("path").GetString() == cNode.GetProperty("path").GetString(), "Node path parity failed.");

    var csProps = csNode.GetProperty("properties").EnumerateObject().ToDictionary(p => p.Name, p => p.Value, StringComparer.Ordinal);
    var cProps = cNode.GetProperty("properties").EnumerateObject().ToDictionary(p => p.Name, p => p.Value, StringComparer.Ordinal);
    Assert(csProps.Keys.OrderBy(k => k, StringComparer.Ordinal).SequenceEqual(cProps.Keys.OrderBy(k => k, StringComparer.Ordinal)),
        $"Property keys mismatch at node '{csNode.GetProperty("path").GetString()}'.");

    foreach (var (name, csProp) in csProps)
    {
        var cProp = cProps[name];
        Assert(csProp.GetProperty("length").GetUInt32() == cProp.GetProperty("length").GetUInt32(),
            $"Property '{name}' length mismatch at '{csNode.GetProperty("path").GetString()}'.");

        string csType = csProp.GetProperty("type").GetString()!;
        switch (csType)
        {
            case "string":
                Assert(csProp.GetProperty("value").GetString() == cProp.GetProperty("string").GetString(),
                    $"String property '{name}' mismatch at '{csNode.GetProperty("path").GetString()}'.");
                break;
            case "u32":
                Assert(csProp.GetProperty("value").GetUInt32() == cProp.GetProperty("u32").GetUInt32(),
                    $"u32 property '{name}' mismatch at '{csNode.GetProperty("path").GetString()}'.");
                break;
            case "u64":
                Assert(csProp.GetProperty("value").GetUInt64() == cProp.GetProperty("u64").GetUInt64(),
                    $"u64 property '{name}' mismatch at '{csNode.GetProperty("path").GetString()}'.");
                break;
            case "empty":
                Assert(cProp.GetProperty("length").GetUInt32() == 0u, $"empty property '{name}' non-zero length in C.");
                break;
            case "cells":
            case "bytes":
                Assert(csProp.GetProperty("hex").GetString() == cProp.GetProperty("hex").GetString(),
                    $"raw bytes property '{name}' hex mismatch.");
                break;
        }
    }

    var csChildren = csNode.GetProperty("nodes").EnumerateObject().ToArray();
    var cChildren = cNode.GetProperty("nodes").EnumerateObject().ToArray();
    Assert(csChildren.Select(x => x.Name).SequenceEqual(cChildren.Select(x => x.Name)),
        $"Child node order/names mismatch at '{csNode.GetProperty("path").GetString()}'.");
    for (int i = 0; i < csChildren.Length; i++)
        AssertNodeTreeParity(csChildren[i].Value, cChildren[i].Value);
}

static void VerifyMalformedRejections(byte[] validDtb, string workDir, string cliDll, string roundtripExe)
{
    var cases = new List<(string Label, byte[] Bytes)>
    {
        ("truncated-header", validDtb[..24]),
        ("truncated-body", validDtb[..^8]),
    };

    byte[] badMagic = (byte[])validDtb.Clone();
    BinaryPrimitives.WriteUInt32BigEndian(badMagic.AsSpan(0, 4), 0xBAD00001u);
    cases.Add(("bad-fdt-magic", badMagic));

    byte[] badCrc = (byte[])validDtb.Clone();
    badCrc[^1] ^= 0xFF;
    cases.Add(("bad-crc32", badCrc));

    byte[] badTotalSize = (byte[])validDtb.Clone();
    BinaryPrimitives.WriteUInt32BigEndian(badTotalSize.AsSpan(4, 4), (uint)validDtb.Length + 4u);
    cases.Add(("total-size-mismatch", badTotalSize));

    byte[] overlapStruct = (byte[])validDtb.Clone();
    uint offStruct = BinaryPrimitives.ReadUInt32BigEndian(overlapStruct.AsSpan(0x08, 4));
    uint oldStructSize = BinaryPrimitives.ReadUInt32BigEndian(overlapStruct.AsSpan(0x24, 4));
    int crcSlotOff = checked((int)offStruct + 36);
    BinaryPrimitives.WriteUInt32BigEndian(overlapStruct.AsSpan(0x24, 4), oldStructSize + 4u);
    BinaryPrimitives.WriteUInt32BigEndian(overlapStruct.AsSpan(crcSlotOff, 4), PlatformDtbWriter.ComputeFdtCrc32(overlapStruct, crcSlotOff));
    cases.Add(("overlapping-struct-into-strings", overlapStruct));

    cases.Add(("trailing-word-after-fdt-end", BuildCustomRawFdt([1u, 0u, 2u, 9u, 0xDEADBEEFu], [])));
    cases.Add(("slash-in-child-node-name", BuildCustomRawFdt([1u, 0u, 1u, 0x612F6200u, 2u, 2u, 9u], [])));
    cases.Add(("empty-prop-name", BuildCustomRawFdt([1u, 0u, 3u, 4u, 0u, 7u, 2u, 9u], [0])));

    foreach (var (label, bytes) in cases)
    {
        AssertThrows<InvalidDataException>(() => FdtDecoder.DecodeToJson(bytes), $"FdtDecoder must reject {label}.");

        string badPath = Path.Combine(workDir, $"bad-{label}.dtb");
        File.WriteAllBytes(badPath, bytes);

        var (cliRc, _, _) = RunProcess("dotnet", [cliDll, "decode-dtb", badPath]);
        Assert(cliRc != 0, $"csconfig decode-dtb must reject {label}.");

        var (cRc, _, _) = RunProcess(roundtripExe, [badPath]);
        Assert(cRc != 0, $"typed_dtb_roundtrip must reject {label}.");
    }
}

static void TestPlatformDtbWriterValidation()
{
    byte[] fp = Enumerable.Range(0, PlatformDtbWriter.FingerprintSize).Select(i => (byte)i).ToArray();
    var baseDev = new TestDevice("uart0");

    var slashAliasPlatform = new TestTopoPlatform(
        "bad-alias-slash",
        new TestChip(),
        new TestClockPlan(),
        [baseDev],
        [],
        [Alias.Bind("my/alias", "uart0")],
        new Chosen());
    AssertThrows<InvalidDataException>(() => PlatformDtbWriter.Write(slashAliasPlatform, fp),
        "PlatformDtbWriter must reject alias containing '/'.");

    try
    {
        PlatformDtbWriter.Write(slashAliasPlatform, fp);
        Assert(false, "Expected OSCFG_TOPOLOGY exception for 'my/alias'.");
    }
    catch (InvalidDataException ex)
    {
        Assert(ex.Message.Contains("OSCFG_TOPOLOGY:", StringComparison.Ordinal),
            $"Alias rejection must report OSCFG_TOPOLOGY, got: {ex.Message}");
    }

    var spaceAliasPlatform = new TestTopoPlatform(
        "bad-alias-space",
        new TestChip(),
        new TestClockPlan(),
        [baseDev],
        [],
        [Alias.Bind("my alias", "uart0")],
        new Chosen());
    AssertThrows<InvalidDataException>(() => PlatformDtbWriter.Write(spaceAliasPlatform, fp),
        "PlatformDtbWriter must reject alias containing space.");

    var badIdentDev = new CustomHwConfigDevice("bad_ident_dev", new CStruct(
        new CType("bad_cfg_t", "<bad.h>"),
        [new CField("flag", new CIdent("1; system()"))]));
    var badIdentPlatform = new TestTopoPlatform(
        "bad-cident",
        new TestChip(),
        new TestClockPlan(),
        [badIdentDev],
        [],
        Aliases.Empty,
        new Chosen());
    AssertThrows<InvalidDataException>(() => PlatformDtbWriter.Write(badIdentPlatform, fp),
        "PlatformDtbWriter must reject invalid CIdent.");

    // Empty scalar CArray emits a standard 0-byte FDT cell-array property.
    var emptyScalarArrayDev = new CustomHwConfigDevice("empty_scalar_arr_dev", new CStruct(
        new CType("ok_cfg_t", "<ok.h>"),
        [new CField("items", new CArray(new CType("uint32_t", "<stdint.h>"), []))]));
    var emptyScalarArrayPlatform = new TestTopoPlatform(
        "empty-scalar-carray",
        new TestChip(),
        new TestClockPlan(),
        [emptyScalarArrayDev],
        [],
        Aliases.Empty,
        new Chosen());
    byte[] emptyScalarDtb = PlatformDtbWriter.Write(emptyScalarArrayPlatform, fp);
    using (var emptyDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(emptyScalarDtb)))
    {
        var itemsProp = emptyDoc.RootElement.GetProperty("root").GetProperty("nodes")
            .GetProperty("devices").GetProperty("nodes").GetProperty("empty_scalar_arr_dev")
            .GetProperty("nodes").GetProperty("hw-config").GetProperty("properties")
            .GetProperty("items");
        Assert(itemsProp.GetProperty("length").GetInt32() == 0,
            "Empty scalar CArray must emit a 0-byte standard FDT property.");
    }

    // Empty struct CArray (unknown struct element schema) must still be rejected.
    var emptyStructArrayDev = new CustomHwConfigDevice("empty_struct_arr_dev", new CStruct(
        new CType("bad_cfg_t", "<bad.h>"),
        [new CField("items", new CArray(new CType("struct custom_elem", "<bad.h>"), []))]));
    var emptyStructArrayPlatform = new TestTopoPlatform(
        "empty-struct-carray",
        new TestChip(),
        new TestClockPlan(),
        [emptyStructArrayDev],
        [],
        Aliases.Empty,
        new Chosen());
    AssertThrows<InvalidDataException>(() => PlatformDtbWriter.Write(emptyStructArrayPlatform, fp),
        "PlatformDtbWriter must reject empty struct CArray.");
}

static void TestUartFamilyConfigClangCompile(string repoRoot, string workDir)
{
    string boardManifest = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "module.json");
    string socManifest = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "module.json");
    var profile = BoardTreeLoader.Load(boardManifest, socManifest);
    var boardUarts = profile.MainPlatform.Devices.OfType<UartNodeBase>().ToArray();
    Assert(boardUarts.Length > 0, "Expected at least one UartNodeBase on ics-stm32h723zg.");

    var smokeNodes = new List<UartNodeBase>(boardUarts)
    {
        new SmokeUartNode("smoke_cr", UartFamily.Line(115200), UartRx.Delimited(128, UartRxDelimiter.Cr)),
        new SmokeUartNode("smoke_lf", UartFamily.Line(115200, UartParity.Even), UartRx.Delimited(128, UartRxDelimiter.Lf)),
        new SmokeUartNode("smoke_crlf", UartFamily.Line(9600, UartParity.Odd), UartRx.Delimited(128, UartRxDelimiter.CrLf)),
    };

    var collector = new IncludeCollector();
    collector.Add("<nuttx/typed/backend/uart.h>");
    var storageDecls = new StringBuilder();
    var cfgDecls = new StringBuilder();
    var ctx = new CValueEmitContext { ResolveStorageRef = s => s.Name };

    foreach (var dev in smokeNodes)
    {
        collector.Add(dev.FamilyConfig);
        foreach (var st in dev.Storage)
            storageDecls.Append($"static uint8_t {st.Name}[{st.Bytes}u];\n");

        string famInit = CValueEmitter.EmitInitializer(dev.FamilyConfig, ctx);
        Assert(famInit.Contains("OS_UART_DELIMITER_", StringComparison.Ordinal),
            $"Expected OS_UART_DELIMITER_* in emitted FamilyConfig:\n{famInit}");
        cfgDecls.Append($"const os_uart_family_config_t g_smoke_{dev.Name}_cfg = {famInit};\n");
    }

    string src = collector.FormatDirectives() + "\n" + storageDecls + "\n" + cfgDecls;
    string smokeDir = Path.Combine(workDir, "clang-uart-smoke");
    Directory.CreateDirectory(smokeDir);
    try
    {
        string incDir = Path.Combine(smokeDir, "inc");
        string srcTyped = Path.Combine(repoRoot, "nuttx", "include", "nuttx", "typed");
        string dstTyped = Path.Combine(incDir, "nuttx", "typed");
        Directory.CreateDirectory(dstTyped);
        foreach (string dir in Directory.GetDirectories(srcTyped, "*", SearchOption.AllDirectories))
            Directory.CreateDirectory(Path.Combine(dstTyped, Path.GetRelativePath(srcTyped, dir)));
        foreach (string file in Directory.GetFiles(srcTyped, "*", SearchOption.AllDirectories))
            File.Copy(file, Path.Combine(dstTyped, Path.GetRelativePath(srcTyped, file)), overwrite: true);

        string cPath = Path.Combine(smokeDir, "uart_family_smoke.c");
        string oPath = Path.Combine(smokeDir, "uart_family_smoke.o");
        File.WriteAllText(cPath, src, new UTF8Encoding(false));

        var (rc, stdout, stderr) = RunProcess("clang",
            ["-c", "-std=c11", "-Wall", "-Wextra", "-Werror", "-I", incDir, cPath, "-o", oPath]);
        Assert(rc == 0, $"clang smoke compile of UartNodeBase.FamilyConfig failed (rc={rc}):\n{stdout}\n{stderr}\nSource:\n{src}");
    }
    finally
    {
        if (Directory.Exists(smokeDir))
            Directory.Delete(smokeDir, recursive: true);
    }
}

static byte[] BuildCustomRawFdt(uint[] structWords, byte[] stringsBlock)
{
    uint structBytes = (uint)(structWords.Length * 4);
    uint stringsBytes = (uint)stringsBlock.Length;
    const uint rsvOff = 40u;
    const uint structOff = 56u;
    uint stringsOff = structOff + structBytes;
    uint totalSize = stringsOff + stringsBytes;
    byte[] fdt = new byte[totalSize];
    var span = fdt.AsSpan();
    BinaryPrimitives.WriteUInt32BigEndian(span[0x00..0x04], 0xd00dfeed);
    BinaryPrimitives.WriteUInt32BigEndian(span[0x04..0x08], totalSize);
    BinaryPrimitives.WriteUInt32BigEndian(span[0x08..0x0C], structOff);
    BinaryPrimitives.WriteUInt32BigEndian(span[0x0C..0x10], stringsOff);
    BinaryPrimitives.WriteUInt32BigEndian(span[0x10..0x14], rsvOff);
    BinaryPrimitives.WriteUInt32BigEndian(span[0x14..0x18], 17u);
    BinaryPrimitives.WriteUInt32BigEndian(span[0x18..0x1C], 16u);
    BinaryPrimitives.WriteUInt32BigEndian(span[0x1C..0x20], 0u);
    BinaryPrimitives.WriteUInt32BigEndian(span[0x20..0x24], stringsBytes);
    BinaryPrimitives.WriteUInt32BigEndian(span[0x24..0x28], structBytes);
    for (int i = 0; i < structWords.Length; i++)
        BinaryPrimitives.WriteUInt32BigEndian(span.Slice((int)structOff + i * 4, 4), structWords[i]);
    stringsBlock.CopyTo(span[(int)stringsOff..]);
    return fdt;
}

static byte[] ParseIntelHex(string hexText, uint expectedBaseAddress, int expectedLength)
{
    var result = new byte[expectedLength];
    var written = new bool[expectedLength];
    uint upper = 0;
    bool seenEof = false;

    foreach (string rawLine in hexText.Split('\n', StringSplitOptions.RemoveEmptyEntries))
    {
        Assert(rawLine.StartsWith(':'), $"Intel HEX line missing ':' prefix: {rawLine}");
        byte[] raw = Convert.FromHexString(rawLine.AsSpan(1));
        Assert(raw.Length >= 5, "Intel HEX record too short.");
        int sum = 0;
        foreach (byte b in raw) sum += b;
        Assert((sum & 0xFF) == 0, $"Intel HEX checksum failure on line: {rawLine}");

        byte len = raw[0];
        uint offset16 = ((uint)raw[1] << 8) | raw[2];
        byte type = raw[3];
        Assert(raw.Length == 5 + len, "Intel HEX record length mismatch.");

        switch (type)
        {
            case 0x00:
            {
                uint addr = upper | offset16;
                long rel = (long)addr - expectedBaseAddress;
                Assert(rel >= 0 && rel + len <= expectedLength, $"Intel HEX data out of range: 0x{addr:x8}");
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

    Assert(seenEof, "Intel HEX missing EOF record.");
    Assert(written.All(w => w), "Intel HEX did not cover entire payload.");
    return result;
}

static string BuildCliDll(string repoRoot, string workDir)
{
    string artDir = Path.Combine(workDir, "cli-art");
    string cliCsproj = Path.Combine(repoRoot, "nuttx", "tools", "CSConfig", "Cli", "CSConfig.Cli.csproj");
    var (rc, stdout, stderr) = RunProcess("dotnet", ["build", cliCsproj, "-c", "Release", "--artifacts-path", artDir, "--disable-build-servers"]);
    Assert(rc == 0, $"Building CSConfig.Cli failed:\n{stdout}\n{stderr}");
    string dll = Path.Combine(artDir, "bin", "CSConfig.Cli", "release", "CSConfig.Cli.dll");
    Assert(File.Exists(dll), $"CSConfig.Cli.dll not found at {dll}");
    return dll;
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
    string exePath = Path.Combine(cBuildDir, exeName);
    Assert(File.Exists(exePath), $"typed_dtb_roundtrip binary not found at {exePath}");
    return exePath;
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

static void TestV3CountFieldAndDmaCaps(string repoRoot)
{
    // 1. FamilyDmaCaps.AllowBounce default true + prototype + explicit false
    var defCaps = new FamilyDmaCaps();
    Assert(defCaps.AllowBounce, "FamilyDmaCaps.AllowBounce must default to true.");
    var protoBounce = FamilyDmaCaps.SchemaPrototype.Fields.Single(f => f.Name == "allow_bounce");
    Assert(protoBounce.Value is CBool { Value: true }, "SchemaPrototype allow_bounce must be true.");
    var noBounce = new FamilyDmaCaps(AllowBounce: false).ToCStruct().Fields.Single(f => f.Name == "allow_bounce");
    Assert(noBounce.Value is CBool { Value: false }, "ToCStruct(AllowBounce: false) must emit false.");

    var u32 = new CType("uint32_t", "<stdint.h>");
    var cfgType = new CType("test_cf_cfg_t", "<test_cf.h>");
    var fam = new FamilyRef("uart", "OS_UART", new CType("os_uart_dev", "<nuttx/typed/backend/uart_storage.h>"),
        new CType("os_uart_family_config_t", "<nuttx/typed/backend/uart.h>"), "<nuttx/typed/uart.h>",
        "<nuttx/typed/backend/uart_storage.h>");

    static HardwareProfile MakeProfile(params IDeviceNode[] devices) =>
        HardwareProfile.From(new CustomCfBoard(devices));

    CStruct MakeCfg(string? countField, int arrLen, ulong countVal, CIntKind countKind = CIntKind.U32, string countName = "item_count")
    {
        var items = Enumerable.Range(1, arrLen).Select(i => (CValue)new CInt((ulong)i, CIntKind.U32)).ToArray();
        return new CStruct(cfgType,
        [
            new CField("items", new CArray(u32, items, CountField: countField)),
            new CField(countName, new CInt(countVal, countKind))
        ]);
    }

    // 2. Prototype exemption (proto has 3 items with item_count=1; instance has 2 items with item_count=2)
    var proto = MakeCfg("item_count", arrLen: 3, countVal: 1);
    var drvWithCf = new DriverRef("drv_cf_a", "test,cf-a", "<test_cf.h>", "DRV_CF_A", fam, ConfigSchema: proto);
    var drvNoCf = new DriverRef("drv_cf_b", "test,cf-b", "<test_cf.h>", "DRV_CF_B", fam);
    var pWithCf = MakeProfile(new CustomDriverHwDevice("d0", drvWithCf, MakeCfg("item_count", 2, 2)));
    var pNoCf = MakeProfile(new CustomDriverHwDevice("d0", drvNoCf, MakeCfg(null, 2, 2)));

    string emittedCf = TypedFirmwareEmitter.Emit(pWithCf, 256u);
    Assert(emittedCf.Contains(".count_field_idx_plus1 = (uint16_t)(cidx1)", StringComparison.Ordinal),
        "DecodeTableEmitter must emit .count_field_idx_plus1 in OS_FIELD_RAW.");
    Assert(emittedCf.Contains(".dev_align = (uint32_t)_Alignof(os_uart_dev),", StringComparison.Ordinal),
        "RegistryTableEmitter must emit .dev_align immediately after .flags.");
    Assert(emittedCf.Contains("OS_FIELD_SARRAY(drv_cf_a_config_t, items, uint32_t, U32, 3u, 2u)", StringComparison.Ordinal),
        $"Expected cidx1=2u on items array:\n{emittedCf}");

    // 3. BuildSchemaKey deduplication isolation when CountField differs on identical CType
    var pBoth = MakeProfile(
        new CustomDriverHwDevice("d0", drvWithCf, MakeCfg("item_count", 3, 3)),
        new CustomDriverHwDevice("d1", drvNoCf, MakeCfg(null, 3, 3)));
    string emittedBoth = TypedFirmwareEmitter.Emit(pBoth, 256u);
    Assert(emittedBoth.Contains("g_os_fields_drv_drv_cf_a", StringComparison.Ordinal) &&
           emittedBoth.Contains("g_os_fields_drv_drv_cf_b", StringComparison.Ordinal),
        "Decode tables with distinct CountField annotations must not be deduplicated together.");

    // 4. FirmwareFingerprintEmitter rotates when CountField changes
    var pSameDrvWithCf = MakeProfile(new CustomDriverHwDevice("d0", drvNoCf, MakeCfg("item_count", 2, 2)));
    string fpNoCf = FirmwareFingerprintEmitter.ComputeHex(pNoCf);
    string fpWithCf = FirmwareFingerprintEmitter.ComputeHex(pSameDrvWithCf);
    Assert(fpNoCf != fpWithCf, "Firmware fingerprint must rotate when CArray.CountField changes.");

    // 5. Validation rejections: missing sibling, signed sibling, self-ref -> OSCFG_CONFIG_MISSING; mismatch -> OSCFG_VALUE_RANGE
    void ExpectEmitError(CStruct badCfg, string expectedCode, string label)
    {
        try
        {
            var p = MakeProfile(new CustomDriverHwDevice("d0", drvNoCf, badCfg));
            _ = TypedFirmwareEmitter.Emit(p, 256u);
        }
        catch (InvalidDataException ex) when (ex.Message.Contains(expectedCode, StringComparison.Ordinal))
        {
            return;
        }
        throw new InvalidOperationException($"Expected InvalidDataException({expectedCode}) for {label}.");
    }

    ExpectEmitError(MakeCfg("missing_cnt", 2, 2), "OSCFG_CONFIG_MISSING", "missing CountField sibling");
    ExpectEmitError(MakeCfg("item_count", 2, 2, CIntKind.I32), "OSCFG_CONFIG_MISSING", "signed CountField sibling");
    ExpectEmitError(MakeCfg("items", 2, 2), "OSCFG_CONFIG_MISSING", "self-referential CountField");
    ExpectEmitError(MakeCfg("item_count", 2, 3), "OSCFG_VALUE_RANGE", "mismatched runtime array count");

    // 6. Real H723 board firmware emission includes .dev_align and annotated CountField indices
    string boardManifest = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "module.json");
    string socManifest = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "module.json");
    var profile = BoardTreeLoader.Load(boardManifest, socManifest);
    string h7Fw = TypedFirmwareEmitter.Emit(profile, 4096u);
    Assert(h7Fw.Contains(".dev_align = (uint32_t)_Alignof(", StringComparison.Ordinal),
        "Real H723 firmware emission missing .dev_align.");
    Assert(h7Fw.Contains("pins, uint32_t, U32,", StringComparison.Ordinal) &&
           h7Fw.Contains(", 2u)", StringComparison.Ordinal),
        "Real H723 pins decode entry missing non-zero count_field_idx_plus1.");
}

sealed class CustomCfBoard(IReadOnlyList<IDeviceNode> devices) : BoardDefinition
{
    public override string Name => "cf-board";
    public override IChip Chip => new TestChip();
    public override IClockPlan Clock => new TestClockPlan();
    public override IEnumerable<IDeviceNode> Devices => devices;
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 64 * 1024) };
}

sealed record TestProvider(string Symbol, string Header, ResourceKind Kind) : IProviderNode;

sealed class TestDevice(string name) : IDeviceNode
{
    private static readonly FamilyRef Fam = new("uart", "OS_UART", new CType("os_uart_dev", "<nuttx/typed/backend/uart_storage.h>"), new CType("os_uart_family_config_t", "<nuttx/typed/backend/uart.h>"), "<nuttx/typed/uart.h>", "<nuttx/typed/backend/uart_storage.h>");
    private static readonly DriverRef Drv = new("test_drv", "test,drv-v1", "<test_drv.h>", "TEST_DRV", Fam);
    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => Fam;
    public DriverRef Driver => Drv;
    public SourceRef Source => new("board.cs", name);
    public InitLevel Level => InitLevel.Bus;
    public IEnumerable<ResourceUse> Resources => [];
    public CValue HwConfig => CNull.Value;
    public CValue FamilyConfig => CNull.Value;
    public IEnumerable<StorageRequest> Storage => [];
    public void Validate(ValidationContext ctx) { }
}

sealed class TestChip : IChip
{
    public string Name => "TopoChipX1";
    public string Architecture => "arm";
    public IReadOnlyDictionary<string, string> Identity { get; } = new Dictionary<string, string> { ["ARCH"] = "arm" };
    public IReadOnlyList<MemoryWindow> MemoryWindows { get; } =
    [
        new("SRAM", 0x20000000, 0x20000000, 0x20000, 0x3, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32),
        new("D2_SRAM1", 0x30000000, 0x30000000, 0x20000, 0x3, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32)
    ];
    public IReadOnlyList<IProviderNode> Providers { get; } = [];
}

sealed class TestClockPlan : IClockPlan
{
    public ulong SystemClockHz => 550_000_000;
    public CValue Config => new CStruct(new CType("test_clk_t", "<test_clk.h>"), [new CField("hz", new CInt(SystemClockHz, CIntKind.U64))]);
    public void Validate(ValidationContext ctx, IChip chip) { }
}

sealed class TestTopoDevice(
    string name,
    InitLevel level,
    IDeviceNode? parent,
    IProviderNode provider,
    IDeviceNode? peerRef = null) : IDeviceNode
{
    private static readonly FamilyRef Fam = new("spi", "OS_SPI", new CType("os_spi_dev", "<spi_s.h>"), new CType("os_spi_cfg_t", "<spi.h>"), "<spi.h>", "<spi_s.h>");
    private static readonly DriverRef Drv = new("test_spi_drv", "vendor,spi-v1", "<test_spi.h>", "TEST_SPI", Fam);
    private readonly StorageRequest buf = new($"{name}_buf", 128, 32, "D2_SRAM1");

    public string Name => name;
    public IDeviceNode? Parent => parent;
    public FamilyRef Family => Fam;
    public DriverRef Driver => Drv;
    public SourceRef Source => new("board.cs", name);
    public InitLevel Level => level;
    public IEnumerable<ResourceUse> Resources => [new ResourceUse(provider, new CInt(7, CIntKind.U32), [])];
    public CValue HwConfig => new CStruct(Drv.ConfigType,
    [
        new CField("storage", new CRefStorage(buf)),
        new CField("prov", new CRefProvider(provider)),
        new CField("peer", peerRef is null ? CNull.Value : new CRefNode(peerRef)),
        new CField("mode", new CIdent("SPI_MODE_0", "<spi.h>", 0u, CIntKind.U32))
    ]);
    public CValue FamilyConfig => new CStruct(Fam.FamilyConfigType, [new CField("max_hz", new CInt(50_000_000, CIntKind.U32))]);
    public IEnumerable<StorageRequest> Storage => [buf];
    public void Validate(ValidationContext ctx) { }
}

sealed class TestTopoPlatform(
    string boardName,
    IChip chip,
    IClockPlan clock,
    IReadOnlyList<IDeviceNode> devices,
    IReadOnlyList<IProviderNode> providers,
    Aliases aliases,
    Chosen chosen) : IPlatform
{
    public string BoardName => boardName;
    public bool IsDerived => true;
    public IChip Chip => chip;
    public IClockPlan Clock => clock;
    public FirmwareDecl Firmware { get; } = new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
    public IReadOnlyList<IDeviceNode> Devices => devices;
    public IReadOnlyList<IProviderNode> Providers => providers;
    public IReadOnlyList<MemoryWindow> MemoryWindows => chip.MemoryWindows;
    public Aliases Aliases => aliases;
    public Chosen Chosen => chosen;
    public IReadOnlyList<DriverRef> IncludedDrivers => devices.Select(d => d.Driver).Distinct().ToArray();
    public IReadOnlyList<FamilyRef> IncludedFamilies => devices.Select(d => d.Family).Distinct().ToArray();
    public void Validate(ValidationContext ctx) { }
}

sealed class CustomDriverHwDevice(string name, DriverRef drv, CValue hwConfig) : IDeviceNode
{
    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => drv.Family;
    public DriverRef Driver => drv;
    public SourceRef Source => new("board.cs", name);
    public InitLevel Level => InitLevel.Bus;
    public IEnumerable<ResourceUse> Resources => [];
    public CValue HwConfig => hwConfig;
    public CValue FamilyConfig => CNull.Value;
    public IEnumerable<StorageRequest> Storage => [];
    public void Validate(ValidationContext ctx) { }
}

sealed class CustomHwConfigDevice(string name, CValue hwConfig) : IDeviceNode
{
    private static readonly FamilyRef Fam = new("uart", "OS_UART", new CType("os_uart_dev", "<nuttx/typed/backend/uart_storage.h>"), new CType("os_uart_family_config_t", "<nuttx/typed/backend/uart.h>"), "<nuttx/typed/uart.h>", "<nuttx/typed/backend/uart_storage.h>");
    private static readonly DriverRef Drv = new("test_drv", "test,drv-v1", "<test_drv.h>", "TEST_DRV", Fam);
    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => Fam;
    public DriverRef Driver => Drv;
    public SourceRef Source => new("board.cs", name);
    public InitLevel Level => InitLevel.Bus;
    public IEnumerable<ResourceUse> Resources => [];
    public CValue HwConfig => hwConfig;
    public CValue FamilyConfig => CNull.Value;
    public IEnumerable<StorageRequest> Storage => [];
    public void Validate(ValidationContext ctx) { }
}

sealed record SmokeUartNode : UartNodeBase
{
    private static readonly DriverRef Drv = new(
        "smoke_uart_drv",
        "smoke,uart-v1",
        "<nuttx/typed/backend/uart.h>",
        "SMOKE_UART",
        UartFamily.Ref);

    public SmokeUartNode(string name, UartLineConfig line, UartRxMode rxMode) : base(name)
    {
        Line = line;
        RxMode = rxMode;
    }

    public override TransportMode TxTransport => TransportMode.Irq;
    public override TransportMode RxTransport => TransportMode.Irq;
    public override DriverRef Driver => Drv;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => CNull.Value;
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}
