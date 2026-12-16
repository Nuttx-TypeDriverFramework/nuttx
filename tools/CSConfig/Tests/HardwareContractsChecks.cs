#:project ../Hardware/CSConfig.Hardware.csproj
#:project ../Config/CSConfig.Config.csproj
#:project ../Hosting/CSConfig.Hosting.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:project ../../../../modules/ST/soc/stm32/h7/host/Stm32H7Host.csproj
#:package Microsoft.CodeAnalysis.CSharp@5.6.0
#:property PublishAot=false
using System.Buffers.Binary;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Text;
using System.Text.Json;
using CSConfig.Hardware;
using CSConfig.Hosting;
using CSConfig.NuttX;
using CSConfig.NuttX.Families;
using CSConfig.NuttX.Families.Usb;
using CSConfig.Runtime;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;
using ST.STM32.STM32H7;
using ST.STM32.STM32H7.Host;
using ST.STM32.STM32H7.STM32H723;

string nuttxRoot = args.Length > 0 && Directory.Exists(Path.Combine(args[0], "drivers"))
    ? Path.GetFullPath(args[0])
    : Path.GetFullPath(Path.Combine(Directory.GetCurrentDirectory(), "nuttx"));
string repoRoot = Path.GetFullPath(Path.Combine(nuttxRoot, ".."));

var hardwareDll = Path.Combine(AppContext.BaseDirectory, "CSConfig.Hardware.dll");
if (!File.Exists(hardwareDll))
    throw new FileNotFoundException("CSConfig.Hardware.dll not found in test output directory.", hardwareDll);
var hardwareRef = MetadataReference.CreateFromFile(hardwareDll);

TestCValueClosednessAndContracts(hardwareRef);
TestArchNeutralChipContracts();
TestBoardDefinitionAndDerivedImmutability(hardwareRef);
TestValidationContextAndResourceClaims();
TestDtbWriterAndFdtDecoderRoundTrip();
TestPlatformDtbWriterAndDecoder();
TestDeviceNodeGetHashCodeInvariant(repoRoot);
TestBoardDefinitionEnsureSnapshot();
TestPlatformGraphBinderEdgeCases();
TestRoslynCompileTimeNegatives();

Console.WriteLine("All HardwareContractsChecks passed.");
return 0;

static void Assert(bool condition, string message)
{
    if (!condition)
        throw new InvalidOperationException("Assertion failed: " + message);
}

static void TestCValueClosednessAndContracts(MetadataReference hardwareRef)
{
    Assert(typeof(CValue).IsAbstract, "CValue must be abstract.");

    var emptyCtor = typeof(CValue).GetConstructor(
        BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Instance,
        Type.EmptyTypes);
    Assert(emptyCtor is { IsFamilyAndAssembly: true }, "CValue parameterless constructor must be private protected.");

    var nonCopyExternalCtors = typeof(CValue)
        .GetConstructors(BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Instance)
        .Where(c => (c.GetParameters() is not [var p] || p.ParameterType != typeof(CValue)) &&
                    (c.IsPublic || c.IsFamily))
        .ToArray();
    Assert(nonCopyExternalCtors.Length == 0, "CValue must not expose public or protected non-copy constructors outside its assembly.");

    var expectedSubtypes = new[]
    {
        typeof(CInt), typeof(CBool), typeof(CStr), typeof(CBytes), typeof(CIdent),
        typeof(CStruct), typeof(CArray), typeof(CNull),
        typeof(CRefNode), typeof(CRefProvider), typeof(CRefStorage)
    }.OrderBy(t => t.FullName, StringComparer.Ordinal).ToArray();

    var actualSubtypes = typeof(CValue).Assembly.GetTypes()
        .Where(t => t != typeof(CValue) && typeof(CValue).IsAssignableFrom(t))
        .OrderBy(t => t.FullName, StringComparer.Ordinal)
        .ToArray();

    Assert(actualSubtypes.SequenceEqual(expectedSubtypes),
        $"Expected exact 11 CValue subclasses, got [{string.Join(", ", actualSubtypes.Select(t => t.Name))}].");
    Assert(actualSubtypes.All(t => t.IsSealed), "All CValue subclasses must be sealed.");

    // Roslyn external subclassing must fail with CS0122 (private protected ctor)
    var rogueTree = CSharpSyntaxTree.ParseText(
        """
        using CSConfig.Hardware;
        public sealed record RogueValue(int X) : CValue;
        """,
        RoslynCompiler.ParseOptions,
        path: "RogueValue.cs");

    var rogueComp = RoslynCompiler.CreateCompilation("RogueValueTest", [rogueTree], [hardwareRef]);
    var rogueErrors = rogueComp.GetDiagnostics().Where(d => d.Severity == Microsoft.CodeAnalysis.DiagnosticSeverity.Error).ToArray();
    Assert(rogueErrors.Any(d => d.Id == "CS0122"),
        $"External subclass of CValue must fail with CS0122, got [{string.Join(", ", rogueErrors.Select(d => d.Id))}].");

    // Exercise CValue constructors, CIdent positional + numeric forms, CNull, DriverRef, IProviderNode
    var family = new FamilyRef(
        Name: "serial",
        ConfigSymbol: "OS_SERIAL",
        DeviceType: new CType("serial_dev_t", "<serial.h>"),
        FamilyConfigType: new CType("serial_family_cfg_t", "<serial_cfg.h>"),
        PublicHeader: "<serial.h>",
        StorageHeader: "<serial_storage.h>");
    var driver = new DriverRef("vendor_serial_driver", "vendor,serial-v1", "<vendor_serial.h>", "VENDOR_SERIAL", family);
    Assert(driver.ConfigType == new CType("vendor_serial_driver_config_t", "<vendor_serial.h>"),
        "DriverRef.ConfigType must derive <Symbol>_config_t.");
    Assert((int)TransportMode.Poll == 0 && (int)TransportMode.Irq == 1 && (int)TransportMode.Dma == 2,
        "TransportMode enum values must match Poll=0, Irq=1, Dma=2.");
    Assert(driver.SupportsTransport(TransportMode.Poll) &&
           driver.SupportsTransport(TransportMode.Irq) &&
           driver.SupportsTransport(TransportMode.Dma),
        "Default DriverRef must support Poll, Irq, and Dma.");
    var irqOnlyDrv = driver with { SupportsPoll = false, SupportsIrq = true, SupportsDma = false };
    Assert(!irqOnlyDrv.SupportsTransport(TransportMode.Poll) &&
           irqOnlyDrv.SupportsTransport(TransportMode.Irq) &&
           !irqOnlyDrv.SupportsTransport(TransportMode.Dma),
        "DriverRef.SupportsTransport must reflect SupportsPoll/SupportsIrq/SupportsDma.");

    var provider = new StubProvider("vendor_clk", "<vendor_clk.h>", ResourceKind.Clock);
    Assert(((IProviderNode)provider).ConfigType == new CType("vendor_clk_config_t", "<vendor_clk.h>"),
        "IProviderNode.ConfigType must derive <Symbol>_config_t.");

    var storage = new StorageRequest("rx_ring", 512, 32, "D2");
    var ident1 = new CIdent("BAUD_115200", "<vendor_serial.h>");
    var ident2 = new CIdent("FLAG_FAST", "<vendor_serial.h>", 0x20, CIntKind.Hex32);
    Assert(ident1.NumericValue is null && ident2.NumericValue == 0x20 && ident2.NumericKind == CIntKind.Hex32,
        "CIdent positional and numeric forms failed.");
    Assert(ReferenceEquals(CNull.Value, CNull.Value) && new CNull() == CNull.Value,
        "CNull.Value and parameterless ctor must agree.");

    var structVal = new CStruct(driver.ConfigType,
    [
        new CField("baud", new CInt(115200, CIntKind.U32)),
        new CField("enabled", new CBool(true)),
        new CField("label", new CStr("console")),
        new CField("mode", ident1),
        new CField("clk", new CRefProvider(provider)),
        new CField("ring", new CRefStorage(storage)),
        new CField("next", CNull.Value),
        new CField("items", new CArray(new CType("uint32_t", "<stdint.h>"), [new CInt(1, CIntKind.Size), new CInt(2, CIntKind.UIntPtr)]))
    ]);
    Assert(structVal.Fields.Count == 8, "CStruct fields mismatch.");
}

static void TestArchNeutralChipContracts()
{
    Assert(IChip.DeriveArchConfigSymbol("arm") == "ARCH_ARM", "DeriveArchConfigSymbol(arm) mismatch.");
    Assert(IChip.DeriveArchConfigSymbol("risc-v") == "ARCH_RISCV", "DeriveArchConfigSymbol(risc-v) must strip hyphen.");
    Assert(IChip.DeriveArchConfigSymbol("sim") == "ARCH_SIM", "DeriveArchConfigSymbol(sim) mismatch.");
    Assert(IChip.DeriveArchConfigSymbol("x86_64") == "ARCH_X86_64", "DeriveArchConfigSymbol(x86_64) must preserve underscore.");

    IChip defaultChip = new StubChip();
    Assert(defaultChip.AddressBits == 32, "Default IChip.AddressBits must be 32.");
    Assert(defaultChip.SocCompileDefinitions.Count == 0, "Default IChip.SocCompileDefinitions must be empty.");
    Assert(defaultChip.LinkerEntrySymbol is null, "Default IChip.LinkerEntrySymbol must be null.");
    Assert(defaultChip.LinkerFlashEndSymbol is null, "Default IChip.LinkerFlashEndSymbol must be null.");

    IChip rv32Chip = new SyntheticRiscv32ContractChip();
    Assert(rv32Chip.Architecture == "risc-v" &&
           rv32Chip.ArchConfigSymbol == "ARCH_RISCV" &&
           rv32Chip.AddressBits == 32 &&
           rv32Chip.SocCompileDefinitions.SequenceEqual(["ESP32P4"]) &&
           rv32Chip.LinkerEntrySymbol == "__start" &&
           rv32Chip.LinkerFlashEndSymbol == "_etext",
        "Synthetic 32-bit RISC-V IChip contract properties mismatch.");
}

static void TestBoardDefinitionAndDerivedImmutability(MetadataReference hardwareRef)
{
    Assert((int)InitLevel.SocCore == 10 &&
           (int)InitLevel.SocInfra == 20 &&
           (int)InitLevel.Bus == 30 &&
           (int)InitLevel.External == 40 &&
           (int)InitLevel.Filesystem == 50 &&
           (int)InitLevel.Service == 60,
        "InitLevel values mismatch.");

    var main = new SampleMainBoard();
    var derived = new GoodDerivedBoard();

    Assert(ReferenceEquals(derived.Firmware, main.Firmware) || derived.Firmware.Dtb.Address == main.Firmware.Dtb.Address,
        "GoodDerivedBoard must inherit Firmware from MainBoard.");
    Assert(ReferenceEquals(derived.Clock, main.Clock) || derived.Clock.SystemClockHz == main.Clock.SystemClockHz,
        "GoodDerivedBoard must inherit Clock from MainBoard.");
    Assert(derived.Firmware.Dtb.Source is { Member: "get_Firmware" } || derived.Firmware.Dtb.Source is not null,
        "DtbPartition.Flash must capture SourceRef.");
    Assert(derived.Device("serial0").Name == "serial0", "Base.Device lookup via DerivedBoard failed.");
    Assert(derived.Aliases.TryGetValue("console", out var derivedConsole) && derivedConsole == "serial1", "Derived Aliases override failed.");
    Assert(derived.Chosen.Console == "serial1", "Derived Chosen override failed.");
    Assert(main.Chip.MemoryWindows[0].Access == MemoryAccess.ReadWrite &&
           main.Chip.MemoryWindows[0].CachePolicy == CachePolicy.WriteBack,
        "MemoryWindow contract failed.");

    Assert(!BoardDefinition.HasShadowedFirmware(typeof(SampleMainBoard)), "MainBoard must not be flagged as shadowed.");
    Assert(!BoardDefinition.HasShadowedFirmware(typeof(GoodDerivedBoard)), "GoodDerivedBoard must not be flagged as shadowed.");
    Assert(BoardDefinition.HasShadowedFirmware(typeof(ShadowDerivedBoard)), "ShadowDerivedBoard must be detected as shadowing Firmware.");
    Assert(!BoardDefinition.HasShadowedClock(typeof(SampleMainBoard)), "MainBoard Clock must not be flagged as shadowed.");
    Assert(!BoardDefinition.HasShadowedClock(typeof(GoodDerivedBoard)), "GoodDerivedBoard Clock must not be flagged as shadowed.");
    Assert(BoardDefinition.HasShadowedClock(typeof(ShadowClockDerivedBoard)), "ShadowClockDerivedBoard must be detected as shadowing Clock.");
    Assert(BoardDefinition.HasShadowedClock(typeof(ShadowClockFieldDerivedBoard)), "ShadowClockFieldDerivedBoard must be detected as shadowing Clock via field.");

    bool ctorThrew = false;
    try
    {
        _ = new ShadowDerivedBoard();
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("ShadowDerivedBoard:Firmware OSCFG_TOPOLOGY:", StringComparison.Ordinal))
    {
        ctorThrew = true;
    }
    Assert(ctorThrew, "Instantiating ShadowDerivedBoard must throw InvalidDataException with OSCFG_TOPOLOGY.");

    bool clkCtorThrew = false;
    try
    {
        _ = new ShadowClockDerivedBoard();
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("ShadowClockDerivedBoard:Clock OSCFG_TOPOLOGY:", StringComparison.Ordinal))
    {
        clkCtorThrew = true;
    }
    Assert(clkCtorThrew, "Instantiating ShadowClockDerivedBoard must throw InvalidDataException with OSCFG_TOPOLOGY.");

    var ctx = new ValidationContext();
    BoardDefinition.ValidateDerivedContract(typeof(ShadowDerivedBoard), ctx, new SourceRef("derived.cs", "Firmware"));
    Assert(ctx.HasErrors && ctx.Errors[0].Format().StartsWith("derived.cs:Firmware OSCFG_TOPOLOGY:", StringComparison.Ordinal),
        "ValidateDerivedContract must report OSCFG_TOPOLOGY to ValidationContext.");

    var clkCtx = new ValidationContext();
    BoardDefinition.ValidateDerivedContract(typeof(ShadowClockDerivedBoard), clkCtx, new SourceRef("derived.cs", "Clock"));
    Assert(clkCtx.HasErrors && clkCtx.Errors[0].Format().StartsWith("derived.cs:Clock OSCFG_TOPOLOGY:", StringComparison.Ordinal),
        "ValidateDerivedContract must report Clock shadowing OSCFG_TOPOLOGY to ValidationContext.");

    // Roslyn external compile check: attempting `override Firmware` or `override Clock` on DerivedBoard<T> must fail with CS0239
    var overrideTree = CSharpSyntaxTree.ParseText(
        """
        using System.Collections.Generic;
        using CSConfig.Hardware;
        public sealed class BaseStubBoard : BoardDefinition
        {
            public override IChip Chip => null!;
            public override IClockPlan Clock => null!;
            public override IEnumerable<IDeviceNode> Devices => [];
            public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x1000, 0x1000) };
        }
        public sealed class BadOverrideBoard : DerivedBoard<BaseStubBoard>
        {
            public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x2000, 0x1000) };
            public override IClockPlan Clock => null!;
        }
        """,
        RoslynCompiler.ParseOptions,
        path: "BadOverrideBoard.cs");

    var comp = RoslynCompiler.CreateCompilation("BadOverrideBoardTest", [overrideTree], [hardwareRef]);
    var errors = comp.GetDiagnostics().Where(d => d.Severity == Microsoft.CodeAnalysis.DiagnosticSeverity.Error).ToArray();
    Assert(errors.Count(d => d.Id == "CS0239") == 2,
        $"Overriding sealed Firmware and Clock on DerivedBoard<T> must both fail with CS0239, got [{string.Join(", ", errors.Select(d => d.Id))}].");
}

static void TestValidationContextAndResourceClaims()
{
    var ctx = new ValidationContext();
    var srcA = new SourceRef("board.cs", "Devices[0]");
    var srcB = new SourceRef("board.cs", "Devices[1]");

    ctx.Warning(srcA, "NOTE", "advisory warning");
    Assert(!ctx.HasErrors && ctx.Warnings.Count == 1, "Warning should not set HasErrors.");
    Assert(ctx.Warnings[0].Format() == "board.cs:Devices[0] OSCFG_NOTE: advisory warning",
        $"Unexpected warning format: {ctx.Warnings[0].Format()}");
    ctx.ThrowIfErrors(); // must not throw on warnings only

    Assert(ctx.Claim(new ResourceKey("pin", "P0"), srcA, "serial0"), "First claim should succeed.");
    Assert(ctx.ClaimAll([new ResourceKey("pin", "P1"), new ResourceKey("clock", "CLK0")], srcB, "serial1"),
        "Disjoint ClaimAll should succeed.");
    Assert(!ctx.HasErrors, "Disjoint claims must have zero errors.");

    // Duplicate claim must emit OSCFG_CONFLICT citing both owners
    Assert(!ctx.Claim(new ResourceKey("pin", "P0"), srcB, "serial1"), "Duplicate claim must return false.");
    Assert(ctx.HasErrors && ctx.Errors.Count == 1, "Duplicate claim must add one error.");
    string conflictMsg = ctx.Errors[0].Format();
    Assert(conflictMsg.StartsWith("board.cs:Devices[1] OSCFG_CONFLICT:", StringComparison.Ordinal) &&
           conflictMsg.Contains("serial0", StringComparison.Ordinal) &&
           conflictMsg.Contains("board.cs:Devices[0]", StringComparison.Ordinal) &&
           conflictMsg.Contains("serial1", StringComparison.Ordinal),
        $"Conflict message missing expected format or owners: {conflictMsg}");

    Assert(!ctx.Check(false, srcA, "OSCFG_TOPOLOGY", "bad topology"), "Check(false) must return false.");
    Assert(ctx.Errors[1].Format() == "board.cs:Devices[0] OSCFG_TOPOLOGY: bad topology",
        "Check should preserve existing OSCFG_ prefix.");

    bool threw = false;
    try
    {
        ctx.ThrowIfErrors();
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_CONFLICT", StringComparison.Ordinal) &&
                                          ex.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal))
    {
        threw = true;
    }
    Assert(threw, "ThrowIfErrors must throw InvalidDataException with all formatted errors.");
}

static void TestDtbWriterAndFdtDecoderRoundTrip()
{
    var writer = new DtbWriter();
    writer.BeginNode("");
    writer.Property("compatible", Encoding.UTF8.GetBytes("vendor,board-v1\0"));
    writer.Property("board", Encoding.UTF8.GetBytes("sample-board\0"));
    writer.Property("part", Encoding.UTF8.GetBytes("chip-x1\0"));
    // Empty 1-byte string property: "part" is a known string property, "vendor-opaque" / legacy tag is not.
    writer.Property("nuttx-part", [0]);

    Span<byte> u32Buf = stackalloc byte[4];
    BinaryPrimitives.WriteUInt32BigEndian(u32Buf, 0x12345678u);
    writer.Property("baudrate", u32Buf);

    Span<byte> u64Buf = stackalloc byte[8];
    BinaryPrimitives.WriteUInt64BigEndian(u64Buf, 0x0800000010000000ul);
    writer.Property("reg-window", u64Buf);

    writer.BeginNode("serial@40000000");
    writer.Property("compatible", Encoding.UTF8.GetBytes("vendor,serial-v1\0"));
    writer.Property("status", Encoding.UTF8.GetBytes("okay\0"));
    writer.Property("console", []);
    writer.EndNode();

    writer.EndNode();
    byte[] dtb = writer.Finish();

    string json = FdtDecoder.DecodeRawFdtToJson(dtb);
    using var doc = JsonDocument.Parse(json);
    var root = doc.RootElement;
    Assert(root.GetProperty("header").GetProperty("magic").GetString() == "0xd00dfeed", "DTB header magic mismatch.");
    Assert(root.GetProperty("header").GetProperty("version").GetUInt32() == 17, "DTB header version mismatch.");

    var rootProps = root.GetProperty("root").GetProperty("properties");
    Assert(rootProps.GetProperty("board").GetProperty("type").GetString() == "string" &&
           rootProps.GetProperty("board").GetProperty("value").GetString() == "sample-board",
        "Root board property mismatch.");
    Assert(rootProps.GetProperty("part").GetProperty("type").GetString() == "string" &&
           rootProps.GetProperty("part").GetProperty("value").GetString() == "chip-x1",
        "Root part property mismatch.");
    // Verify legacy part-property special-casing was removed: 1-byte [0] is decoded as bytes, not string.
    Assert(rootProps.GetProperty("nuttx-part").GetProperty("type").GetString() == "bytes",
        "Removed legacy property name must NOT be treated as a known string property.");
    Assert(rootProps.GetProperty("baudrate").GetProperty("type").GetString() == "u32" &&
           rootProps.GetProperty("baudrate").GetProperty("value").GetUInt32() == 0x12345678u,
        "u32 property mismatch.");
    Assert(rootProps.GetProperty("reg-window").GetProperty("type").GetString() == "u64" &&
           rootProps.GetProperty("reg-window").GetProperty("hex").GetString() == "0x0800000010000000",
        "u64 property mismatch.");

    var child = root.GetProperty("root").GetProperty("nodes").GetProperty("serial@40000000").GetProperty("properties");
    Assert(child.GetProperty("status").GetProperty("value").GetString() == "okay", "Child node status mismatch.");
    Assert(child.GetProperty("console").GetProperty("type").GetString() == "empty", "Child empty property mismatch.");

    // Malformed raw FDT checks
    AssertThrows<InvalidDataException>(() => FdtDecoder.DecodeRawFdtToJson(dtb.AsSpan(0, 20)), "Truncated raw FDT header must throw.");
    byte[] badMagic = dtb.ToArray();
    badMagic[0] = 0x00;
    AssertThrows<InvalidDataException>(() => FdtDecoder.DecodeRawFdtToJson(badMagic), "Bad raw FDT magic must throw.");
    byte[] truncatedBody = dtb[..^4];
    AssertThrows<InvalidDataException>(() => FdtDecoder.DecodeRawFdtToJson(truncatedBody), "Truncated raw FDT body must throw.");
    // Pure raw FDT is valid in DecodeToJson when exact length matches, and rejected when trailing padding bytes exist
    _ = FdtDecoder.DecodeToJson(dtb);
    byte[] paddedDtb = dtb.Concat(new byte[4]).ToArray();
    AssertThrows<InvalidDataException>(() => FdtDecoder.DecodeToJson(paddedDtb), "FDT with trailing bytes must be rejected by DecodeToJson.");

    // 4-byte totalsize alignment across string-table lengths producing mod 4 = 0, 1, 2, 3
    for (int extra = 0; extra < 4; extra++)
    {
        var alignedWriter = new DtbWriter();
        alignedWriter.BeginNode(string.Empty);
        alignedWriter.Property("p" + new string('x', extra), Encoding.UTF8.GetBytes("v\0"));
        alignedWriter.EndNode();
        byte[] alignedDtb = alignedWriter.Finish();
        Assert(alignedDtb.Length % 4 == 0, $"DtbWriter.Finish() totalsize must be 4-byte aligned (extra={extra}, len={alignedDtb.Length}).");
        _ = FdtDecoder.DecodeRawFdtToJson(alignedDtb);
    }
}

static void TestPlatformDtbWriterAndDecoder()
{
    var clkProvider = new StubProvider("vendor_clk", "<vendor_clk.h>", ResourceKind.Clock);
    var busParent = new TopologyDeviceNode("z_bus", InitLevel.Bus, parent: null, provider: clkProvider);
    // Same InitLevel as parent and lexicographically earlier ("a_child" < "z_bus"),
    // yet must still be sorted AFTER z_bus due to parent-before-child constraint.
    var childDev = new TopologyDeviceNode("a_child", InitLevel.Bus, parent: busParent, provider: clkProvider, peerRef: busParent);

    byte[] fingerprint = Enumerable.Range(0, PlatformDtbWriter.FingerprintSize).Select(i => (byte)(0xB0 + i)).ToArray();
    var platform = new StubPlatform(
        "standard-fdt-board",
        new StubChip(),
        new StubClockPlan(),
        [childDev, busParent],
        [clkProvider],
        [Alias.Bind("log", "z_bus"), Alias.Bind("flash", "a_child")],
        new Chosen { Console = "z_bus" });

    byte[] dtb = PlatformDtbWriter.Write(platform, fingerprint);
    byte[] dtbAgain = PlatformDtbWriter.Write(platform, fingerprint);
    Assert(dtb.SequenceEqual(dtbAgain), "PlatformDtbWriter output must be byte-identical across runs.");
    Assert(BinaryPrimitives.ReadUInt32BigEndian(dtb.AsSpan(0, 4)) == PlatformDtbWriter.FdtMagic,
        "PlatformDtbWriter output must begin directly with 0xd00dfeed at byte 0.");

    string json = FdtDecoder.DecodeToJson(dtb);
    using var doc = JsonDocument.Parse(json);
    var root = doc.RootElement;
    Assert(!root.TryGetProperty("earlyHeader", out _), "Standard FDT JSON must not contain earlyHeader.");
    var hdr = root.GetProperty("header");
    Assert(hdr.GetProperty("magic").GetString() == "0xd00dfeed", "FDT header magic mismatch.");
    Assert(hdr.GetProperty("totalSize").GetUInt32() == (uint)dtb.Length, "FDT header totalSize mismatch.");

    var fdtRoot = root.GetProperty("root");
    var rootProps = fdtRoot.GetProperty("properties");
    Assert(!rootProps.TryGetProperty("clock-config", out _) && !rootProps.TryGetProperty("system-clock-hz", out _),
        "Standard FDT must not embed clock-config or system-clock-hz.");
    Assert(rootProps.GetProperty("format-version").GetProperty("value").GetUInt32() == PlatformDtbWriter.FormatVersion,
        "Root format-version mismatch.");
    Assert(rootProps.GetProperty("crc32").GetProperty("type").GetString() == "u32",
        "Root crc32 must decode as u32.");
    Assert(rootProps.GetProperty("firmware-fingerprint").GetProperty("hex").GetString() == Convert.ToHexStringLower(fingerprint),
        "Root firmware-fingerprint mismatch.");

    var chosenProps = fdtRoot.GetProperty("nodes").GetProperty("chosen").GetProperty("properties");
    Assert(chosenProps.GetProperty("console").GetProperty("value").GetString() == "z_bus", "chosen.console mismatch.");
    uint busPhandle = chosenProps.GetProperty("console-phandle").GetProperty("value").GetUInt32();
    Assert(busPhandle != 0u, "console-phandle must be non-zero.");

    var aliasProps = fdtRoot.GetProperty("nodes").GetProperty("aliases").GetProperty("properties");
    Assert(aliasProps.GetProperty("log").GetProperty("type").GetString() == "string" &&
           aliasProps.GetProperty("log").GetProperty("value").GetString() == "z_bus",
        "/aliases/log must decode as string.");

    var devicesNodes = fdtRoot.GetProperty("nodes").GetProperty("devices").GetProperty("nodes");
    var deviceOrder = devicesNodes.EnumerateObject().Select(p => p.Name).ToArray();
    Assert(deviceOrder.SequenceEqual(["z_bus", "a_child"]),
        $"Expected parent-before-child order [z_bus, a_child], got [{string.Join(", ", deviceOrder)}].");

    var childProps = devicesNodes.GetProperty("a_child").GetProperty("properties");
    Assert(childProps.GetProperty("parent").GetProperty("value").GetUInt32() == busPhandle,
        "Child parent phandle must match parent phandle.");
    Assert(childProps.GetProperty("driver-symbol").GetProperty("type").GetString() == "string",
        "driver-symbol must decode as string.");

    var storageNode = devicesNodes.GetProperty("a_child").GetProperty("nodes").GetProperty("hw-config")
        .GetProperty("nodes").GetProperty("ring").GetProperty("properties");
    Assert(storageNode.GetProperty("storage-name").GetProperty("value").GetString() == "a_child_buf", "CRefStorage storage-name mismatch.");
    Assert(storageNode.GetProperty("bytes").GetProperty("value").GetUInt32() == 256u, "CRefStorage bytes mismatch.");
    Assert(storageNode.GetProperty("align").GetProperty("value").GetUInt32() == 32u, "CRefStorage align mismatch.");
    Assert(storageNode.GetProperty("memory-domain").GetProperty("value").GetString() == "D2_SRAM", "CRefStorage memory-domain mismatch.");

    // Malformed FDT rejections
    AssertThrows<InvalidDataException>(() => FdtDecoder.DecodeToJson(dtb.AsSpan(0, 24)), "Truncated FDT header must throw.");
    byte[] badMagic = dtb.ToArray();
    badMagic[0] = 0x00;
    AssertThrows<InvalidDataException>(() => FdtDecoder.DecodeToJson(badMagic), "Bad FDT magic must throw.");
    byte[] badCrc = dtb.ToArray();
    badCrc[^1] ^= 0xFF;
    AssertThrows<InvalidDataException>(() => FdtDecoder.DecodeToJson(badCrc), "Corrupted CRC32 must throw.");

    // Cycle and missing-parent rejections
    var cycA = new MutableParentDeviceNode("cyc_a");
    var cycB = new MutableParentDeviceNode("cyc_b");
    cycA.MutableParent = cycB;
    cycB.MutableParent = cycA;
    var cycPlatform = new StubPlatform("cyc", new StubChip(), new StubClockPlan(), [cycA, cycB], [clkProvider], Aliases.Empty, new Chosen());
    AssertThrows<InvalidDataException>(() => PlatformDtbWriter.Write(cycPlatform, fingerprint), "Cycle in device parents must throw OSCFG_TOPOLOGY.");

    var orphan = new TopologyDeviceNode("orphan", InitLevel.Bus, parent: busParent, provider: clkProvider);
    var missingParentPlatform = new StubPlatform("missing-p", new StubChip(), new StubClockPlan(), [orphan], [clkProvider], Aliases.Empty, new Chosen());
    AssertThrows<InvalidDataException>(() => PlatformDtbWriter.Write(missingParentPlatform, fingerprint), "Missing parent must throw OSCFG_TOPOLOGY.");

    // Inverted InitLevel rejection (C decoder dtb_decode.c:2988 rejects parent->init_level > dev->init_level).
    var invertedChild = new TopologyDeviceNode("inv_child", InitLevel.SocInfra, parent: busParent, provider: clkProvider);
    var invertedLevelPlatform = new StubPlatform("inv-level", new StubChip(), new StubClockPlan(), [invertedChild, busParent], [clkProvider], Aliases.Empty, new Chosen());
    AssertThrows<InvalidDataException>(() => PlatformDtbWriter.Write(invertedLevelPlatform, fingerprint), "Child InitLevel preceding parent InitLevel must throw OSCFG_TOPOLOGY.");

    // Deterministic /memory-windows sort by CpuBase on valid non-overlapping windows,
    // plus rejection of overlapping CpuBase spans (matching C dtb_decode.c:2322).
    var unsortedWindows = new MemoryWindow[]
    {
        new("WIN_Z", 0x30000000UL, 0x30000000UL, 0x10000UL, 0x1UL, MemoryAccess.ReadWrite, CachePolicy.None, 0u),
        new("WIN_B", 0x20020000UL, 0x20020000UL, 0x20000UL, 0x1UL, MemoryAccess.ReadWrite, CachePolicy.None, 0u),
        new("WIN_A", 0x20000000UL, 0x20000000UL, 0x10000UL, 0x1UL, MemoryAccess.ReadWrite, CachePolicy.None, 0u),
        new("WIN_LOW", 0x10000000UL, 0x10000000UL, 0x10000UL, 0x1UL, MemoryAccess.ReadWrite, CachePolicy.None, 0u),
    };
    var winTestDev = new TopologyDeviceNode("z_bus", InitLevel.Bus, parent: null, provider: clkProvider, memoryDomain: "WIN_Z");
    var sortedWinPlatform = new StubPlatform(
        "sorted-win-board", new StubChip(unsortedWindows), new StubClockPlan(),
        [winTestDev], [clkProvider], [Alias.Bind("log", "z_bus")], new Chosen { Console = "z_bus" });
    byte[] sortedWinDtb = PlatformDtbWriter.Write(sortedWinPlatform, fingerprint);
    Assert(sortedWinDtb.Length % 4 == 0, "PlatformDtbWriter output must be 4-byte aligned.");
    using var sortedWinDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(sortedWinDtb));
    var winNodes = sortedWinDoc.RootElement.GetProperty("root").GetProperty("nodes")
        .GetProperty("memory-windows").GetProperty("nodes").EnumerateObject()
        .Select(p => p.Value.GetProperty("properties").GetProperty("name").GetProperty("value").GetString())
        .ToArray();
    Assert(winNodes.SequenceEqual(["WIN_LOW", "WIN_A", "WIN_B", "WIN_Z"]),
        $"Expected /memory-windows sorted by CpuBase, got [{string.Join(", ", winNodes)}].");

    var overlappingWindows = new MemoryWindow[]
    {
        new("WIN_OV1", 0x20000000UL, 0x20000000UL, 0x20000UL, 0x1UL, MemoryAccess.ReadWrite, CachePolicy.None, 0u),
        new("WIN_OV2", 0x20010000UL, 0x20010000UL, 0x20000UL, 0x1UL, MemoryAccess.ReadWrite, CachePolicy.None, 0u),
    };
    var overlapWinPlatform = new StubPlatform(
        "overlap-win-board", new StubChip(overlappingWindows), new StubClockPlan(),
        [winTestDev], [clkProvider], [Alias.Bind("log", "z_bus")], new Chosen { Console = "z_bus" });
    AssertThrows<InvalidDataException>(() => PlatformDtbWriter.Write(overlapWinPlatform, fingerprint),
        "Overlapping /memory-windows CpuBase spans must throw OSCFG_DMA_DOMAIN.");

    // Direct PlatformDtbWriter.Write must reject external RW CRefStorage.MemoryDomain outside Chip.MemoryWindows
    // and fail closed when Chip.MemoryWindows is null.
    var extWin = new MemoryWindow("FMC_SDRAM1", 0xC0000000UL, 0xC0000000UL, 0x02000000UL, 0x1UL, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32u);
    var onChipStub = new StubChip();
    var extMergedWindows = onChipStub.MemoryWindows.Concat([extWin]).ToArray();
    var extStorageDev = new TopologyDeviceNode("ext_dev", InitLevel.Bus, parent: null, provider: clkProvider, memoryDomain: "FMC_SDRAM1");
    var extStoragePlatform = new StubPlatform(
        "ext-win-board", onChipStub, new StubClockPlan(),
        [extStorageDev], [clkProvider], Aliases.Empty, new Chosen(),
        memoryWindows: extMergedWindows);
    AssertThrows<InvalidDataException>(() => PlatformDtbWriter.Write(extStoragePlatform, fingerprint),
        "Base PlatformDtbWriter.Write must reject external RW CRefStorage.MemoryDomain outside Chip.MemoryWindows.");

    var nullChipWinPlatform = new StubPlatform(
        "null-chip-win-board", new NullMemoryWindowsChip(), new StubClockPlan(),
        [], [clkProvider], Aliases.Empty, new Chosen(),
        memoryWindows: []);
    AssertThrows<InvalidDataException>(() => PlatformDtbWriter.Write(nullChipWinPlatform, fingerprint),
        "Base PlatformDtbWriter.Write must fail closed when Chip.MemoryWindows is null.");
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

static void TestDeviceNodeGetHashCodeInvariant(string repoRoot)
{
    // Load the real ICS board so Memory + Network Roslyn-compiled host assemblies are loaded too.
    string boardManifest = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "module.json");
    string socManifest = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "module.json");
    var profile = BoardTreeLoader.Load(boardManifest, socManifest);

    var assemblies = new HashSet<Assembly>(AppDomain.CurrentDomain.GetAssemblies())
    {
        typeof(DeviceNode).Assembly,
        typeof(UartNodeBase).Assembly,
        typeof(Uart).Assembly
    };
    foreach (var dev in profile.MainPlatform.Devices)
        assemblies.Add(dev.GetType().Assembly);

    // Verify DeviceNode itself overrides GetHashCode() with reference identity.
    var baseGhc = typeof(DeviceNode).GetMethod(
        nameof(object.GetHashCode),
        BindingFlags.Public | BindingFlags.Instance | BindingFlags.DeclaredOnly,
        binder: null,
        types: Type.EmptyTypes,
        modifiers: null);
    Assert(baseGhc is not null, "DeviceNode must declare override int GetHashCode().");

    var discoveredTypes = new List<Type>();
    var missingOverride = new List<string>();
    foreach (var asm in assemblies)
    {
        Type[] types;
        try
        {
            types = asm.GetTypes();
        }
        catch (ReflectionTypeLoadException ex)
        {
            types = ex.Types.Where(t => t is not null).Cast<Type>().ToArray();
        }

        foreach (var t in types)
        {
            if (t == typeof(DeviceNode) || !typeof(DeviceNode).IsAssignableFrom(t))
                continue;

            discoveredTypes.Add(t);
            var declaredGhc = t.GetMethod(
                nameof(object.GetHashCode),
                BindingFlags.Public | BindingFlags.Instance | BindingFlags.DeclaredOnly,
                binder: null,
                types: Type.EmptyTypes,
                modifiers: null);
            if (declaredGhc is null || declaredGhc.IsDefined(typeof(CompilerGeneratedAttribute), inherit: false))
                missingOverride.Add($"{asm.GetName().Name}:{t.FullName}");
        }
    }

    Assert(discoveredTypes.Count >= 20,
        $"Expected >= 20 DeviceNode subtypes across Hardware/NuttX/Stm32H7/Memory/Network, found {discoveredTypes.Count}.");
    Assert(discoveredTypes.Any(t => t.Name == "W25qxx"),
        "Reflection invariant must inspect Memory W25qxx.");
    Assert(discoveredTypes.Any(t => t.Name == "Yt8512h"),
        "Reflection invariant must inspect Network Yt8512h.");
    Assert(missingOverride.Count == 0,
        "Every DeviceNode subtype (C# record) must explicitly declare `public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);`. Missing: " +
        string.Join(", ", missingOverride));

    // Verify hash stability before/after Storage access, Bind(), and Validate() on a concrete record DeviceNode.
    var h723 = STM32H723ZGT6.Chip;
    var clk = new H723ClockPlan
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    var rawUart = new Uart("uart0", h723.USART1) { Tx = h723.PA9, Rx = h723.PA10 };
    int hBefore = rawUart.GetHashCode();
    Assert(hBefore == RuntimeHelpers.GetHashCode(rawUart), "DeviceNode.GetHashCode must use RuntimeHelpers.GetHashCode.");
    _ = rawUart.Storage.ToArray();
    Assert(rawUart.GetHashCode() == hBefore, "GetHashCode must remain stable after Storage access.");
    var bindCtx = new ValidationContext();
    var bound = PlatformGraphBinder.Bind([rawUart], h723, clk, "board.cs", null, bindCtx);
    Assert(bound is { Count: 1 } && bindCtx.Errors.Count == 0, "Single UART bind must succeed.");
    var boundUart = bound![0];
    int hBoundBefore = boundUart.GetHashCode();
    Assert(hBoundBefore == RuntimeHelpers.GetHashCode(boundUart), "Bound DeviceNode.GetHashCode must use reference hash.");
    boundUart.Validate(bindCtx);
    _ = boundUart.Storage.ToArray();
    Assert(boundUart.GetHashCode() == hBoundBefore && rawUart.GetHashCode() == hBefore,
        "GetHashCode must remain stable across Bind() and Validate().");
}

static void TestBoardDefinitionEnsureSnapshot()
{
    // 1. Devices => null! rejected with canonical message.
    var nullBoard = new NullDevicesBoard();
    Assert(nullBoard.GetDeclaredDevices() is null, "GetDeclaredDevices() must return null when Devices => null!.");
    var nullCtx = new ValidationContext();
    var nullBound = PlatformGraphBinder.Bind(nullBoard.GetDeclaredDevices(), nullBoard.Chip, nullBoard.Clock, "null_board.cs", null, nullCtx);
    Assert(nullBound is null &&
           nullCtx.Errors.Any(e => e.Category == "OSCFG_TOPOLOGY" &&
                                   e.Format().Contains("BoardDefinition.Devices must not be null.", StringComparison.Ordinal)),
        $"Devices => null! must fail with 'BoardDefinition.Devices must not be null.', got [{string.Join("; ", nullCtx.Errors.Select(e => e.Format()))}].");

    // 2. Duplicate device name ambiguity -> InvalidDataException with OSCFG_TOPOLOGY (not ArgumentException).
    var dupBoard = new DuplicateNameBoard();
    bool dupThrew = false;
    try
    {
        _ = dupBoard.Device("dup");
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal) &&
                                          ex.Message.Contains("ambiguous", StringComparison.OrdinalIgnoreCase))
    {
        dupThrew = true;
    }
    Assert(dupThrew, "Duplicate device name lookup via BoardDefinition.Device must throw InvalidDataException(OSCFG_TOPOLOGY).");

    // 3. Cyclic IHasChildDevices graph must not StackOverflow in EnsureSnapshot() and must diagnose cleanly in Bind().
    var cycA = new CyclicContainerNode("cyc_a");
    var cycB = new CyclicContainerNode("cyc_b");
    cycA.Children.Add(cycB);
    cycB.Children.Add(cycA);
    var cycBoard = new CyclicContainerBoard([cycA]);
    Assert(cycBoard.GetDeclaredDevices()?.Count == 1 && ReferenceEquals(cycBoard.Device("cyc_b"), cycB),
        "EnsureSnapshot() must survive cyclic IHasChildDevices graphs without StackOverflowException.");
    var cycCtx = new ValidationContext();
    var cycBound = PlatformGraphBinder.Bind(cycBoard.GetDeclaredDevices(), cycBoard.Chip, cycBoard.Clock, "cyc.cs", null, cycCtx);
    Assert(cycBound is null &&
           cycCtx.Errors.Any(e => e.Category == "OSCFG_TOPOLOGY" &&
                                  e.Format().Contains("Cyclic nested child device declaration", StringComparison.Ordinal)),
        $"Cyclic IHasChildDevices must fail with OSCFG_TOPOLOGY, got [{string.Join("; ", cycCtx.Errors.Select(e => e.Format()))}].");

    // 4. Single-eval snapshot: Devices getter evaluated at most once and returns identical node references.
    var countingBoard = new CountingDevicesBoard();
    var d1 = countingBoard.Device("s0");
    var d2 = countingBoard.Device("s0");
    var roots = countingBoard.GetDeclaredDevices();
    Assert(countingBoard.EvalCount == 1 && ReferenceEquals(d1, d2) && roots?.Count == 1 && ReferenceEquals(roots[0], d1),
        $"BoardDefinition.EnsureSnapshot must evaluate Devices exactly once (got {countingBoard.EvalCount}).");

    // 5. Null alias key in Aliases or Firmware.OptionalAliases must fail cleanly with InvalidDataException (OSCFG_TOPOLOGY), never ArgumentNullException.
    bool nullAliasThrew = false;
    try
    {
        _ = HardwareProfile.From(new NullAliasKeyBoard(), mainSourceFile: "null_alias.cs");
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal))
    {
        nullAliasThrew = true;
    }
    Assert(nullAliasThrew, "Null alias key in Aliases must fail with InvalidDataException (OSCFG_TOPOLOGY), not ArgumentNullException.");

    bool nullOptAliasThrew = false;
    try
    {
        _ = HardwareProfile.From(new NullOptionalAliasKeyBoard(), mainSourceFile: "null_opt_alias.cs");
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal))
    {
        nullOptAliasThrew = true;
    }
    Assert(nullOptAliasThrew, "Null alias key in Firmware.OptionalAliases must fail with InvalidDataException (OSCFG_TOPOLOGY), not ArgumentNullException.");
}

static void TestPlatformGraphBinderEdgeCases()
{
    var chip = new StubChip();
    var clk = new StubClockPlan();

    // Branch (a): Pure non-IBindableDeviceNode cycle passes through Bind() unchanged (for downstream OrderDevices).
    var p1 = new MutableParentDeviceNode("plain_a");
    var p2 = new MutableParentDeviceNode("plain_b");
    p1.MutableParent = p2;
    p2.MutableParent = p1;
    var ctxPlain = new ValidationContext();
    var boundPlain = PlatformGraphBinder.Bind([p1, p2], chip, clk, "plain_cycle.cs", null, ctxPlain);
    Assert(boundPlain is { Count: 2 } &&
           ctxPlain.Errors.Count == 0 &&
           ReferenceEquals(boundPlain[0], p1) &&
           ReferenceEquals(boundPlain[1], p2),
        "Pure non-IBindableDeviceNode cycle must pass through PlatformGraphBinder.Bind() untouched.");

    // Branch (b): Cycle involving IBindableDeviceNode emits canonical OSCFG_TOPOLOGY and returns null.
    var b1 = new BindablePeerNode("bind_a");
    var b2 = new BindablePeerNode("bind_b");
    b1.Peer = b2;
    b2.Peer = b1;
    var ctxBind = new ValidationContext();
    var boundCycle = PlatformGraphBinder.Bind([b1, b2], chip, clk, "bind_cycle.cs", null, ctxBind);
    Assert(boundCycle is null &&
           ctxBind.Errors.Any(e => e.Category == "OSCFG_TOPOLOGY" &&
                                   e.Format().Contains("Cyclic device dependency detected involving: bind_a, bind_b", StringComparison.Ordinal)),
        $"IBindableDeviceNode cycle must emit canonical OSCFG_TOPOLOGY, got [{string.Join("; ", ctxBind.Errors.Select(e => e.Format()))}].");

    // External/null Parent on IBindableDeviceNode must not throw NRE/IOE during Bind().
    var externalParent = new StubDeviceNode("external_unregistered_parent");
    var childWithExtParent = new BindablePeerNode("child_ext") { Parent = externalParent };
    var childWithNullParent = new BindablePeerNode("child_null") { Parent = null };
    var ctxExt = new ValidationContext();
    var boundExt = PlatformGraphBinder.Bind([childWithExtParent, childWithNullParent], chip, clk, "ext_parent.cs", null, ctxExt);
    Assert(boundExt is { Count: 2 } &&
           ctxExt.Errors.Count == 0 &&
           ReferenceEquals(boundExt[0].Parent, externalParent) &&
           boundExt[1].Parent is null,
        "IBindableDeviceNode with external or null Parent must bind cleanly without NRE/IOE.");
}

static void TestRoslynCompileTimeNegatives()
{
    var refs = new List<MetadataReference>();
    var seenPaths = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
    void AddAsm(Assembly asm)
    {
        if (!string.IsNullOrEmpty(asm.Location) && seenPaths.Add(asm.Location))
            refs.Add(MetadataReference.CreateFromFile(asm.Location));
    }

    AddAsm(typeof(object).Assembly);
    AddAsm(typeof(Enumerable).Assembly);
    AddAsm(typeof(DeviceNode).Assembly);
    AddAsm(typeof(UartNodeBase).Assembly);
    AddAsm(typeof(Uart).Assembly);
    foreach (var asm in AppDomain.CurrentDomain.GetAssemblies())
    {
        if (!asm.IsDynamic && !string.IsNullOrEmpty(asm.Location) &&
            (asm.GetName().Name?.StartsWith("System.", StringComparison.Ordinal) == true ||
             asm.GetName().Name == "netstandard"))
        {
            AddAsm(asm);
        }
    }

    void AssertCompileFails(string caseName, string snippet, params string[] expectedDiagnosticIds)
    {
        string code = $$"""
            using CSConfig.Hardware;
            using CSConfig.NuttX.Families;
            using CSConfig.NuttX.Families.Usb;
            using ST.STM32.STM32H7;
            using ST.STM32.STM32H7.Host;
            using ST.STM32.STM32H7.STM32H723;

            public static class NegativeCase
            {
                public static void Test()
                {
                    var h7 = STM32H723ZGT6.Chip;
                    {{snippet}}
                }
            }
            """;
        var tree = CSharpSyntaxTree.ParseText(code, RoslynCompiler.ParseOptions, path: $"{caseName}.cs");
        var comp = RoslynCompiler.CreateCompilation($"Neg_{caseName}", [tree], refs);
        var errs = comp.GetDiagnostics().Where(d => d.Severity == Microsoft.CodeAnalysis.DiagnosticSeverity.Error).ToArray();
        Assert(errs.Length > 0, $"Roslyn negative case '{caseName}' unexpectedly compiled with 0 errors.");
        if (expectedDiagnosticIds.Length > 0)
        {
            Assert(errs.Any(e => expectedDiagnosticIds.Contains(e.Id, StringComparer.Ordinal)),
                $"Roslyn negative case '{caseName}' expected one of [{string.Join(", ", expectedDiagnosticIds)}], got [{string.Join(", ", errs.Select(e => $"{e.Id}: {e.GetMessage()}"))}].");
        }
    }

    AssertCompileFails("OspiFlash_Transfer_IoDma",
        """
        _ = new OspiFlash("ospi0", h7.OCTOSPI1)
        {
            Ncs = h7.PG6, Clk = h7.PB2, Data = [h7.PF8],
            Profile = default(QuadNorSpec)!,
            Transfer = Io.Dma()
        };
        """,
        "CS0029");

    AssertCompileFails("UsbPhy_UlpiHs_WithIrq",
        """
        _ = UsbPhy.UlpiHs(h7.PA5, h7.PC0, h7.PC2_C, h7.PC3_C, [h7.PA3], transfer: Io.Irq);
        """,
        "CS1739", "CS1501");

    AssertCompileFails("BarePin_To_PinSignal",
        """
        PinSignal<ChipPin> s = h7.PE3;
        _ = s;
        """,
        "CS0029");

    AssertCompileFails("UsbSerial_WrongParentType",
        """
        var u = new Uart("u0", h7.USART1) { Tx = h7.PA9, Rx = h7.PA10 };
        _ = new UsbSerial("cdc0") { Parent = u };
        """,
        "CS0029");

    AssertCompileFails("IoDma_NullUnqualified",
        """
        _ = Io.Dma(null);
        """,
        "CS0411", "CS0121", "CS1503");
}

sealed record StubProvider(string Symbol, string Header, ResourceKind Kind) : IProviderNode;

sealed class StubChip(IReadOnlyList<MemoryWindow>? memoryWindows = null) : IChip
{
    public string Name => "GenericX1";
    public string Architecture => "arm-generic";
    public IReadOnlyDictionary<string, string> Identity { get; } = new Dictionary<string, string>
    {
        ["ARCH"] = "arm",
        ["CHIP"] = "GenericX1"
    };
    public IReadOnlyList<MemoryWindow> MemoryWindows { get; } = memoryWindows ??
    [
        new MemoryWindow("SRAM0", 0x20000000, 0x20000000, 0x20000, 0b11, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32),
        new MemoryWindow("D2_SRAM", 0x30000000, 0x30000000, 0x10000, 0b11, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32)
    ];
    public IReadOnlyList<IProviderNode> Providers { get; } = [new StubProvider("vendor_clk", "<vendor_clk.h>", ResourceKind.Clock)];
}

sealed class NullMemoryWindowsChip : IChip
{
    public string Name => "NullWinChip";
    public string Architecture => "arm-generic";
    public IReadOnlyDictionary<string, string> Identity { get; } = new Dictionary<string, string>();
    public IReadOnlyList<MemoryWindow> MemoryWindows => null!;
    public IReadOnlyList<IProviderNode> Providers => [];
}

sealed class SyntheticRiscv32ContractChip : IChip
{
    public string Name => "ESP32P4";
    public string Architecture => "risc-v";
    public string ArchConfigSymbol => "ARCH_RISCV";
    public int AddressBits => 32;
    public IReadOnlyList<string> SocCompileDefinitions { get; } = ["ESP32P4"];
    public string? LinkerEntrySymbol => "__start";
    public string LinkerFlashEndSymbol => "_etext";
    public IReadOnlyDictionary<string, string> Identity { get; } = new Dictionary<string, string>
    {
        ["chip_id"] = "esp32p4",
        ["arch_family"] = "rv32imafc",
        ["flash_base"] = "0x40000000",
        ["flash_bytes"] = "16777216",
        ["ram_base"] = "0x4ff00000",
        ["ram_bytes"] = "786432"
    };
    public IReadOnlyList<MemoryWindow> MemoryWindows { get; } =
    [
        new MemoryWindow("FLASH", 0x40000000UL, 0x40000000UL, 16UL * 1024UL * 1024UL, 0x01UL, MemoryAccess.ReadExecute, CachePolicy.WriteThrough, 64),
        new MemoryWindow("HP_SRAM", 0x4FF00000UL, 0x4FF00000UL, 768UL * 1024UL, 0x03UL, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 64)
    ];
    public IReadOnlyList<IProviderNode> Providers { get; } = [new StubProvider("esp32p4_clk", "<esp32p4_clk.h>", ResourceKind.Clock)];
}

sealed class StubClockPlan : IClockPlan
{
    public ulong SystemClockHz => 100_000_000;
    public CValue Config => new CInt(SystemClockHz, CIntKind.U32);
    public void Validate(ValidationContext ctx, IChip chip) { }
}

sealed class StubDeviceNode(string name, IDeviceNode? parent = null) : IDeviceNode
{
    private static readonly FamilyRef SerialFamily = new(
        "serial",
        "OS_SERIAL",
        new CType("serial_dev_t", "<serial.h>"),
        new CType("serial_cfg_t", "<serial_cfg.h>"),
        "<serial.h>",
        "<serial_storage.h>");

    private static readonly DriverRef SerialDriver = new(
        "vendor_serial",
        "vendor,serial-v1",
        "<vendor_serial.h>",
        "VENDOR_SERIAL",
        SerialFamily);

    public string Name => name;
    public IDeviceNode? Parent => parent;
    public FamilyRef Family => SerialFamily;
    public DriverRef Driver => SerialDriver;
    public SourceRef Source => new("board.cs", name);
    public InitLevel Level => InitLevel.Bus;
    public IEnumerable<ResourceUse> Resources => [];
    public CValue HwConfig => new CRefNode(this);
    public CValue FamilyConfig => CNull.Value;
    public IEnumerable<StorageRequest> Storage => [];
    public void Validate(ValidationContext ctx) { }
}

sealed class SampleMainBoard : BoardDefinition
{
    private static readonly StubChip SharedChip = new();
    private static readonly StubClockPlan SharedClock = new();
    private static readonly IDeviceNode[] MainDevices = [new StubDeviceNode("serial0")];
    private static readonly FirmwareDecl SharedFirmware = new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024)
    };

    public override IChip Chip => SharedChip;
    public override IClockPlan Clock => SharedClock;
    public override IEnumerable<IDeviceNode> Devices => MainDevices;
    public override Aliases Aliases => [Alias.Required("console", "serial0")];
    public override Chosen Chosen => new() { Console = "serial0", Source = new SourceRef("board.cs", nameof(Chosen)) };
    public override FirmwareDecl Firmware => SharedFirmware;
}

sealed class GoodDerivedBoard : DerivedBoard<SampleMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices => [Base.Device("serial0"), new StubDeviceNode("serial1")];
    public override Aliases Aliases => [Alias.Bind("console", "serial1")];
    public override Chosen Chosen => new() { Console = "serial1", Source = new SourceRef("derived.cs", nameof(Chosen)) };
}

sealed class ShadowDerivedBoard : DerivedBoard<SampleMainBoard>
{
    public new FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080F0000, 16 * 1024) };
}

sealed class ShadowClockDerivedBoard : DerivedBoard<SampleMainBoard>
{
    public new IClockPlan Clock => new StubClockPlan();
}

sealed class ShadowClockFieldDerivedBoard : DerivedBoard<SampleMainBoard>
{
#pragma warning disable CS0414
    public new readonly IClockPlan Clock = new StubClockPlan();
#pragma warning restore CS0414
}

sealed class TopologyDeviceNode(
    string name,
    InitLevel level,
    IDeviceNode? parent,
    IProviderNode provider,
    IDeviceNode? peerRef = null,
    string memoryDomain = "D2_SRAM") : IDeviceNode
{
    private static readonly FamilyRef SerialFamily = new(
        "serial",
        "OS_SERIAL",
        new CType("serial_dev_t", "<serial.h>"),
        new CType("serial_cfg_t", "<serial_cfg.h>"),
        "<serial.h>",
        "<serial_storage.h>");

    private static readonly DriverRef SerialDriver = new(
        "vendor_serial",
        "vendor,serial-v1",
        "<vendor_serial.h>",
        "VENDOR_SERIAL",
        SerialFamily);

    private readonly StorageRequest ring = new($"{name}_buf", 256, 32, memoryDomain);

    public string Name => name;
    public IDeviceNode? Parent => parent;
    public FamilyRef Family => SerialFamily;
    public DriverRef Driver => SerialDriver;
    public SourceRef Source => new("board.cs", name);
    public InitLevel Level => level;
    public IEnumerable<ResourceUse> Resources => [new ResourceUse(provider, new CInt(1, CIntKind.U32), [])];
    public CValue HwConfig => new CStruct(
        SerialDriver.ConfigType,
        [
            new CField("ring", new CRefStorage(ring)),
            new CField("prov", new CRefProvider(provider)),
            new CField("peer", peerRef is null ? CNull.Value : new CRefNode(peerRef))
        ]);
    public CValue FamilyConfig => new CInt(42, CIntKind.U32);
    public IEnumerable<StorageRequest> Storage => [ring];
    public void Validate(ValidationContext ctx) { }
}

sealed class MutableParentDeviceNode(string name) : IDeviceNode
{
    private static readonly FamilyRef SerialFamily = new(
        "serial",
        "OS_SERIAL",
        new CType("serial_dev_t", "<serial.h>"),
        new CType("serial_cfg_t", "<serial_cfg.h>"),
        "<serial.h>",
        "<serial_storage.h>");

    private static readonly DriverRef SerialDriver = new(
        "vendor_serial",
        "vendor,serial-v1",
        "<vendor_serial.h>",
        "VENDOR_SERIAL",
        SerialFamily);

    public IDeviceNode? MutableParent { get; set; }
    public string Name => name;
    public IDeviceNode? Parent => MutableParent;
    public FamilyRef Family => SerialFamily;
    public DriverRef Driver => SerialDriver;
    public SourceRef Source => new("board.cs", name);
    public InitLevel Level => InitLevel.Bus;
    public IEnumerable<ResourceUse> Resources => [];
    public CValue HwConfig => CNull.Value;
    public CValue FamilyConfig => CNull.Value;
    public IEnumerable<StorageRequest> Storage => [];
    public void Validate(ValidationContext ctx) { }
}

sealed class StubPlatform(
    string boardName,
    IChip chip,
    IClockPlan clock,
    IReadOnlyList<IDeviceNode> devices,
    IReadOnlyList<IProviderNode> providers,
    Aliases aliases,
    Chosen chosen,
    IReadOnlyList<MemoryWindow>? memoryWindows = null) : IPlatform
{
    public string BoardName => boardName;
    public bool IsDerived => false;
    public IChip Chip => chip;
    public IClockPlan Clock => clock;
    public FirmwareDecl Firmware { get; } = new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
    public IReadOnlyList<IDeviceNode> Devices => devices;
    public IReadOnlyList<IProviderNode> Providers => providers;
    public IReadOnlyList<MemoryWindow> MemoryWindows => memoryWindows ?? chip.MemoryWindows;
    public Aliases Aliases => aliases;
    public Chosen Chosen => chosen;
    public IReadOnlyList<DriverRef> IncludedDrivers => devices.Select(d => d.Driver).Distinct().ToArray();
    public IReadOnlyList<FamilyRef> IncludedFamilies => devices.Select(d => d.Family).Distinct().ToArray();
    public void Validate(ValidationContext ctx) { }
}

sealed class NullDevicesBoard : BoardDefinition
{
    public override IChip Chip => new StubChip();
    public override IClockPlan Clock => new StubClockPlan();
    public override IEnumerable<IDeviceNode> Devices => null!;
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

sealed class DuplicateNameBoard : BoardDefinition
{
    public override IChip Chip => new StubChip();
    public override IClockPlan Clock => new StubClockPlan();
    public override IEnumerable<IDeviceNode> Devices => [new StubDeviceNode("dup"), new StubDeviceNode("dup")];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

sealed class CyclicContainerNode(string name) : IDeviceNode, IHasChildDevices
{
    private static readonly FamilyRef SerialFamily = new(
        "serial", "OS_SERIAL",
        new CType("serial_dev_t", "<serial.h>"),
        new CType("serial_cfg_t", "<serial_cfg.h>"),
        "<serial.h>", "<serial_storage.h>");
    private static readonly DriverRef SerialDriver = new(
        "vendor_serial", "vendor,serial-v1", "<vendor_serial.h>", "VENDOR_SERIAL", SerialFamily);

    public List<IDeviceNode> Children { get; } = [];
    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => SerialFamily;
    public DriverRef Driver => SerialDriver;
    public SourceRef Source => new("cyc.cs", name);
    public InitLevel Level => InitLevel.Bus;
    public IEnumerable<ResourceUse> Resources => [];
    public CValue HwConfig => CNull.Value;
    public CValue FamilyConfig => CNull.Value;
    public IEnumerable<StorageRequest> Storage => [];
    public IEnumerable<IDeviceNode> ChildDevices => Children;
    public void Validate(ValidationContext ctx) { }
}

sealed class CyclicContainerBoard(IReadOnlyList<IDeviceNode> roots) : BoardDefinition
{
    public override IChip Chip => new StubChip();
    public override IClockPlan Clock => new StubClockPlan();
    public override IEnumerable<IDeviceNode> Devices => roots;
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

sealed class CountingDevicesBoard : BoardDefinition
{
    public int EvalCount { get; private set; }
    public override IChip Chip => new StubChip();
    public override IClockPlan Clock => new StubClockPlan();
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            EvalCount++;
            return [new StubDeviceNode("s0")];
        }
    }
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

sealed class NullAliasKeyBoard : BoardDefinition
{
    public override IChip Chip => new StubChip();
    public override IClockPlan Clock => new StubClockPlan();
    public override IEnumerable<IDeviceNode> Devices => [new StubDeviceNode("s0")];
    public override Aliases Aliases => [Alias.Required(null!, "s0")];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

sealed class NullOptionalAliasKeyBoard : BoardDefinition
{
    public override IChip Chip => new StubChip();
    public override IClockPlan Clock => new StubClockPlan();
    public override IEnumerable<IDeviceNode> Devices => [new StubDeviceNode("s0")];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        OptionalAliases = [(null!, UartFamily.Ref)]
    };
}

sealed record BindablePeerNode : DeviceNode, IBindableDeviceNode
{
    private static readonly FamilyRef SerialFamily = new(
        "serial", "OS_SERIAL",
        new CType("serial_dev_t", "<serial.h>"),
        new CType("serial_cfg_t", "<serial_cfg.h>"),
        "<serial.h>", "<serial_storage.h>");
    private static readonly DriverRef SerialDriver = new(
        "vendor_serial", "vendor,serial-v1", "<vendor_serial.h>", "VENDOR_SERIAL", SerialFamily);

    public BindablePeerNode(string name) : base(name, "bind_peer.cs", name) { }

    public IDeviceNode? Parent { get; init; }
    protected override IDeviceNode? ParentNode => Parent;
    public IDeviceNode? Peer { get; set; }
    public override FamilyRef Family => SerialFamily;
    public override DriverRef Driver => SerialDriver;
    public override InitLevel Level => InitLevel.Bus;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => CNull.Value;
    public override CValue FamilyConfig => CNull.Value;
    public override IEnumerable<StorageRequest> Storage => [];
    public IEnumerable<IDeviceNode> DeclaredReferences => Peer is null ? [] : [Peer];
    public IDeviceNode Bind(NodeBindContext ctx) =>
        this with { Parent = ctx.AssignedParent ?? ctx.ResolveOrNull(Parent), Peer = ctx.ResolveOrNull(Peer) };
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
    public override void Validate(ValidationContext ctx) { }
}
