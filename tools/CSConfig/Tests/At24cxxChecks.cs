#:project ../Config/CSConfig.Config.csproj
#:project ../Hardware/CSConfig.Hardware.csproj
#:project ../Codegen/CSConfig.Codegen.csproj
#:project ../Hosting/CSConfig.Hosting.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:project ../../../../modules/ST/soc/stm32/h7/host/Stm32H7Host.csproj
#:property PublishAot=false
using System.Diagnostics;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;
using CSConfig.Hardware;
using CSConfig.Hosting;
using CSConfig.NuttX;
using CSConfig.NuttX.Families;
using ST.STM32.STM32H7;
using ST.STM32.STM32H7.Host;
using ST.STM32.STM32H7.STM32H723;

string nuttxRoot = args.Length > 0 && Directory.Exists(Path.Combine(args[0], "drivers"))
    ? Path.GetFullPath(args[0])
    : Path.GetFullPath(Path.Combine(Directory.GetCurrentDirectory(), "nuttx"));
string repoRoot = Path.GetFullPath(Path.Combine(nuttxRoot, ".."));
string memoryPkgRoot = Path.Combine(repoRoot, "modules", "Memory");
string at24Root = Path.Combine(memoryPkgRoot, "devices", "at24cxx");
string at24Manifest = Path.Combine(at24Root, "module.json");
string socManifest = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "module.json");
string baseBaseline = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "configs", "nsh.csconfig");

static void Check(bool cond, string msg)
{
    if (!cond)
        throw new InvalidOperationException("AT24Cxx check failed: " + msg);
}

// 1. Zero .csproj boilerplate, pure LF, zero ST./stm32/HAL_/LL_ references & zero SoC assembly coupling
Check(!Directory.EnumerateFiles(memoryPkgRoot, "*.csproj", SearchOption.AllDirectories).Any(),
    "modules/Memory/ must contain zero .csproj files (BoardTreeLoader compiles host/*.cs directly via Roslyn).");

foreach (string relPath in new[]
{
    "csconfig-package.json",
    "README.md",
    Path.Combine("devices", "at24cxx", "module.json"),
    Path.Combine("devices", "at24cxx", "CMakeLists.txt"),
    Path.Combine("devices", "at24cxx", "CSConfig.cs"),
    Path.Combine("devices", "at24cxx", "host", "At24cxx.cs"),
    Path.Combine("devices", "at24cxx", "native", "include", "at24cxx", "at24cxx.h"),
    Path.Combine("devices", "at24cxx", "native", "at24cxx.c"),
    Path.Combine("devices", "at24cxx", "tests", "test_at24cxx.c")
})
{
    string full = Path.Combine(memoryPkgRoot, relPath);
    Check(File.Exists(full), $"Missing Memory package file: {full}");
    string content = File.ReadAllText(full);
    Check(!content.Contains('\r'), $"{relPath} must use pure LF line endings.");
    Check(!content.Contains("ST.", StringComparison.Ordinal), $"{relPath} must not reference 'ST.'");
    Check(!content.Contains("stm32", StringComparison.OrdinalIgnoreCase), $"{relPath} must not reference 'stm32'");
    Check(!content.Contains("HAL_", StringComparison.OrdinalIgnoreCase), $"{relPath} must not reference 'HAL_'");
    Check(!Regex.IsMatch(content, @"\bLL_"), $"{relPath} must not reference vendor 'LL_*'");
    Check(!content.Contains("#include \"../", StringComparison.Ordinal), $"{relPath} must not use relative '../' includes.");
}

// Compile Memory.at24cxx via BoardTreeLoader (Roslyn) without any .csproj and verify zero SoC coupling
var at24Asm = BoardTreeLoader.LoadDeviceAssembly(at24Manifest);
var at24AsmRefs = at24Asm.GetReferencedAssemblies().Select(a => a.Name ?? "").ToArray();
Check(!at24AsmRefs.Any(n => n.Contains("Stm32", StringComparison.OrdinalIgnoreCase) || n.Contains("Soc", StringComparison.OrdinalIgnoreCase)),
    $"Memory.at24cxx Roslyn assembly must not reference any SoC assembly, got [{string.Join(", ", at24AsmRefs)}]");

var at24Type = at24Asm.GetType("Memory.Devices.At24cxx.At24cxx")
    ?? throw new InvalidOperationException("Missing Memory.Devices.At24cxx.At24cxx type.");
var specType = at24Asm.GetType("Memory.Devices.At24cxx.At24cxxSpec")
    ?? throw new InvalidOperationException("Missing Memory.Devices.At24cxx.At24cxxSpec type.");

// 2. DSL v3 GetHashCode() reference-identity reflection contract & Spec=null / Parent=null / Warning checks
{
    var getHashMethod = at24Type.GetMethod("GetHashCode", BindingFlags.Public | BindingFlags.Instance | BindingFlags.DeclaredOnly);
    Check(getHashMethod is not null, "At24cxx must explicitly declare public override int GetHashCode().");

    object bl24c16f = specType.GetProperty("BL24C16F", BindingFlags.Public | BindingFlags.Static)!.GetValue(null)!;
    object at24c16 = specType.GetProperty("AT24C16", BindingFlags.Public | BindingFlags.Static)!.GetValue(null)!;

    IDeviceNode MakeAt24(string name, object? spec, ushort addr = 0x50, II2cBus? parent = null, IGpioNode? wp = null)
    {
        var inst = (IDeviceNode)Activator.CreateInstance(at24Type, [name, "test.cs", "MakeAt24"])!;
        at24Type.GetProperty("Spec")!.SetValue(inst, spec);
        at24Type.GetProperty("Address")!.SetValue(inst, addr);
        at24Type.GetProperty("Parent")!.SetValue(inst, parent);
        at24Type.GetProperty("WpPin")!.SetValue(inst, wp);
        return inst;
    }

    var n1 = MakeAt24("eeprom0", bl24c16f);
    var n2 = MakeAt24("eeprom0", bl24c16f);
    Check(n1.GetHashCode() == RuntimeHelpers.GetHashCode(n1) &&
          n2.GetHashCode() == RuntimeHelpers.GetHashCode(n2) &&
          !n1.Equals(n2),
        "At24cxx must preserve reference-identity equality and GetHashCode.");

    // 2a. Spec=null must NOT throw NRE when accessing HwConfig, RequiredI2cSessions, or Validate()
    var nullSpecNode = MakeAt24("null_spec", null, addr: 0x05);
    _ = nullSpecNode.HwConfig;
    Check(((II2cDeviceNode)nullSpecNode).RequiredI2cSessions == 1u,
        "Null Spec RequiredI2cSessions must safely fall back to 1.");
    var nullSpecCtx = new ValidationContext();
    nullSpecNode.Validate(nullSpecCtx);
    Check(nullSpecCtx.Errors.Any(e => e.Category == "OSCFG_TOPOLOGY") &&
          nullSpecCtx.Errors.Any(e => e.Category == "OSCFG_CONFIG_MISSING") &&
          nullSpecCtx.Errors.Any(e => e.Category == "OSCFG_VALUE_RANGE"),
        $"Null Spec + null Parent + reserved addr must report TOPOLOGY, CONFIG_MISSING, VALUE_RANGE without NRE, got: {string.Join("; ", nullSpecCtx.Errors)}");

    // 2b. Parent=null with valid Spec reports OSCFG_TOPOLOGY (and standalone range check)
    var noParentNode = MakeAt24("orphan_eeprom", bl24c16f, addr: 0x50, parent: null);
    var noParentCtx = new ValidationContext();
    noParentNode.Validate(noParentCtx);
    Check(noParentCtx.Errors.Count == 1 && noParentCtx.Errors[0].Category == "OSCFG_TOPOLOGY",
        $"Valid Spec with Parent=null must report exactly 1 OSCFG_TOPOLOGY error, got: {string.Join("; ", noParentCtx.Errors)}");

    // 2c. Misaligned base address on BL24C16F (0x51) reports 1 clean alignment error, ZERO cascading self-conflicts
    var h723 = STM32H723ZGT6.Chip;
    var clkHsi = CreateI2cHsiClockPlan();
    II2cBus bus400 = new I2c("i2c3", h723.I2C3)
    {
        Scl = h723.PA8, Sda = h723.PC9, SpeedHz = 400_000, Transfer = Io.Irq
    }.Bind(h723, clkHsi);

    var misalignedNode = MakeAt24("bad_align", bl24c16f, addr: 0x51, parent: bus400);
    var alignCtx = new ValidationContext();
    misalignedNode.Validate(alignCtx);
    Check(alignCtx.Errors.Count == 1 &&
          alignCtx.Errors[0].Category == "OSCFG_VALUE_RANGE" &&
          !alignCtx.Errors.Any(e => e.Category == "OSCFG_RESOURCE_CONFLICT"),
        $"BL24C16F @ 0x51 must emit exactly 1 alignment OSCFG_VALUE_RANGE and 0 cascading conflicts, got: {string.Join("; ", alignCtx.Errors)}");

    // 2d. Invalid AddrCount (AddrBytes=1, TotalBytes=4096 -> AddrCount=16 > 8) reports OSCFG_VALUE_RANGE without crashing
    object badSpec = Activator.CreateInstance(specType, ["BAD4K", 4096u, (ushort)16, (byte)1, 400_000u, (byte)5])!;
    var badAcNode = MakeAt24("bad_ac", badSpec, addr: 0x50, parent: bus400);
    var badAcCtx = new ValidationContext();
    badAcNode.Validate(badAcCtx);
    Check(badAcCtx.Errors.Count == 1 && badAcCtx.Errors[0].Category == "OSCFG_VALUE_RANGE",
        $"Invalid AddrCount=16 must emit 1 OSCFG_VALUE_RANGE and skip multi-addr loop, got: {string.Join("; ", badAcCtx.Errors)}");

    // 2e. Single-shot clock validation: AT24C16 (MaxHz=400k, AddrCount=8) on 1 MHz bus emits EXACTLY 1 OSCFG_CLOCK_CONFLICT
    II2cBus bus1m = new I2c("i2c3_1m", h723.I2C3)
    {
        Scl = h723.PA8, Sda = h723.PC9, SpeedHz = 1_000_000, RiseTimeNs = 60, FallTimeNs = 15, Transfer = Io.Irq
    }.Bind(h723, clkHsi);
    var slowEeprom = MakeAt24("slow_16k", at24c16, addr: 0x50, parent: bus1m);
    var clkCtx = new ValidationContext();
    slowEeprom.Validate(clkCtx);
    Check(clkCtx.Errors.Count(e => e.Category == "OSCFG_CLOCK_CONFLICT") == 1,
        $"AT24C16 (8 addrs) exceeding MaxHz must emit exactly 1 OSCFG_CLOCK_CONFLICT (not 8x), got: {string.Join("; ", clkCtx.Errors)}");

    // 2f. WpPin with InitialLevel=Inactive emits Warning without Error
    IGpioNode wpInactive = new Gpio("wp0", h723.PB0.ActiveHigh(), GpioMode.Output(initialActive: false)).Bind(h723, clkHsi);
    var warnNode = MakeAt24("warn_wp", bl24c16f, addr: 0x50, parent: bus400, wp: wpInactive);
    var warnCtx = new ValidationContext();
    warnNode.Validate(warnCtx);
    Check(!warnCtx.HasErrors &&
          warnCtx.Warnings.Count == 1 &&
          warnCtx.Warnings[0].Category == "OSCFG_CONFIG_MISSING",
        $"WpPin with InitialLevel=Inactive must emit 0 errors and 1 OSCFG_CONFIG_MISSING warning, got errors=[{string.Join("; ", warnCtx.Errors)}], warnings=[{string.Join("; ", warnCtx.Warnings)}]");

    // 2g. WpPin configured as Input fails OSCFG_CONFIG_MISSING
    IGpioNode wpInput = new Gpio("wp_in", h723.PB1.ActiveHigh(), GpioMode.Input()).Bind(h723, clkHsi);
    var badWpNode = MakeAt24("bad_wp", bl24c16f, addr: 0x50, parent: bus400, wp: wpInput);
    var badWpCtx = new ValidationContext();
    badWpNode.Validate(badWpCtx);
    Check(badWpCtx.Errors.Any(e => e.Category == "OSCFG_CONFIG_MISSING"),
        $"Input WpPin must fail OSCFG_CONFIG_MISSING, got: {string.Join("; ", badWpCtx.Errors)}");
}

// 3. Promptless driver symbol discovery (global visible, scoped without Memory.at24cxx hidden)
{
    var globalSymbols = BoardProfiles.DiscoverPromptlessDriverSymbols(repoRoot)
        .ToDictionary(x => x.Symbol, x => x.LogicalSource, StringComparer.Ordinal);
    Check(globalSymbols.TryGetValue("AT24CXX", out string? at24Src) &&
          string.Equals(at24Src, "modules/Memory/devices/at24cxx/CSConfig.cs", StringComparison.Ordinal),
        $"Expected promptless AT24CXX in modules/Memory/devices/at24cxx/CSConfig.cs, got '{at24Src ?? "<missing>"}'");

    var scopedWithoutEeprom = BoardProfiles.DiscoverPromptlessDriverSymbols(
        repoRoot,
        [("modules/Memory.w25qxx", Path.Combine(repoRoot, "modules", "Memory", "devices", "w25qxx"))]);
    Check(!scopedWithoutEeprom.Any(x => x.Symbol == "AT24CXX"),
        "Scoped discovery excluding Memory.at24cxx must NOT include AT24CXX.");

    var scopedWithEeprom = BoardProfiles.DiscoverPromptlessDriverSymbols(
        repoRoot,
        [("modules/Memory.at24cxx", at24Root)]);
    Check(scopedWithEeprom.Any(x => x.Symbol == "AT24CXX"),
        "Scoped discovery including Memory.at24cxx MUST include AT24CXX.");
}

// Helper to load inline C# boards via BoardTreeLoader with Memory.at24cxx
HardwareProfile LoadAt24TestBoard(string boardCs, string? derivedCs = null)
{
    var dir = Directory.CreateTempSubdirectory("csconfig-at24-board-");
    try
    {
        Directory.CreateDirectory(Path.Combine(dir.FullName, "devicetree"));
        Directory.CreateDirectory(Path.Combine(dir.FullName, "configs"));
        Directory.CreateDirectory(Path.Combine(dir.FullName, "native", "scripts"));
        File.WriteAllText(Path.Combine(dir.FullName, "module.json"), """
            {
              "id": "Test.at24cxx-board",
              "kind": "board",
              "depends": [
                "ST.stm32h7",
                "Memory.at24cxx"
              ]
            }
            """);
        File.WriteAllText(Path.Combine(dir.FullName, "configs", "nsh.csconfig"), "{}");
        File.WriteAllText(Path.Combine(dir.FullName, "native", "scripts", "flash.ld"), "/* test */\n");
        File.WriteAllText(Path.Combine(dir.FullName, "devicetree", "board.cs"), boardCs);
        if (derivedCs is not null)
        {
            Directory.CreateDirectory(Path.Combine(dir.FullName, "devicetree", "derived"));
            File.WriteAllText(Path.Combine(dir.FullName, "devicetree", "derived", "board_b.cs"), derivedCs);
        }
        return BoardTreeLoader.Load(
            Path.Combine(dir.FullName, "module.json"),
            socManifest,
            extraModuleManifests: [at24Manifest]);
    }
    finally
    {
        dir.Delete(recursive: true);
    }
}

const string ClockSnippet = """
    public static readonly PartSelection H7 = STM32H723ZGT6.Chip;
    public static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4,
        Pll1N = 275,
        Pll1P = 1,
        I2c1235Source = I2c1235ClockSource.Hsi,
        I2c4Source = I2c4ClockSource.Hsi,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1,
        AhbDivider = 2,
        Apb1Divider = 2,
        Apb2Divider = 2,
        Apb3Divider = 2,
        Apb4Divider = 2
    };
    """;

// 4. BL24C16F 8-address exclusivity: second device at 0x51, 0x54, or 0x57 conflicts with BL24C16F @ 0x50
foreach (ushort clashAddr in new ushort[] { 0x51, 0x54, 0x57 })
{
    bool caught = false;
    try
    {
        _ = LoadAt24TestBoard($$"""
            using System.Collections.Generic;
            using CSConfig.Hardware;
            using CSConfig.NuttX.Families;
            using Memory.Devices.At24cxx;
            using ST.STM32.STM32H7;
            using ST.STM32.STM32H7.Host;
            using ST.STM32.STM32H7.STM32H723;

            public sealed class ClashBoard : BoardDefinition
            {
                {{ClockSnippet}}
                public override string Name => "clash-board";
                public override IChip Chip => H7;
                public override IClockPlan Clock => Clk;
                public override IEnumerable<IDeviceNode> Devices =>
                [
                    new Uart("uart0", H7.USART1) { Tx = H7.PA9, Rx = H7.PA10 },
                    new I2c("i2c4", H7.I2C4)
                    {
                        Scl = H7.PD12, Sda = H7.PD13, SpeedHz = 400_000, MaxSessions = 10,
                        Devices =
                        [
                            new At24cxx("eeprom0") { Spec = At24cxxSpec.BL24C16F, Address = 0x50 },
                            new At24cxx("eeprom1") { Spec = At24cxxSpec.AT24C256, Address = 0x{{clashAddr:X2}} }
                        ]
                    }
                ];
                public override Aliases Aliases => [Alias.Required("debug", "uart0")];
                public override Chosen Chosen => new() { Console = "uart0" };
                public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 64 * 1024) };
            }
            """);
    }
    catch (InvalidDataException ex)
    {
        caught = true;
        Check(ex.Message.Contains("OSCFG_RESOURCE_CONFLICT", StringComparison.Ordinal),
            $"Address clash at 0x{clashAddr:X2} must fail OSCFG_RESOURCE_CONFLICT, got: {ex.Message}");
    }
    Check(caught, $"Second slave at 0x{clashAddr:X2} must conflict with BL24C16F @ 0x50..0x57.");
}

// 5. I2cFamily.ValidateBoard(): RequiredI2cSessions sum check (8 + 1 = 9 fails at default 8, passes at 9)
{
    bool caught = false;
    try
    {
        _ = LoadAt24TestBoard($$"""
            using System.Collections.Generic;
            using CSConfig.Hardware;
            using CSConfig.NuttX.Families;
            using Memory.Devices.At24cxx;
            using ST.STM32.STM32H7;
            using ST.STM32.STM32H7.Host;
            using ST.STM32.STM32H7.STM32H723;

            public sealed class SessionOverflowBoard : BoardDefinition
            {
                {{ClockSnippet}}
                public override string Name => "session-overflow-board";
                public override IChip Chip => H7;
                public override IClockPlan Clock => Clk;
                public override IEnumerable<IDeviceNode> Devices =>
                [
                    new Uart("uart0", H7.USART1) { Tx = H7.PA9, Rx = H7.PA10 },
                    new I2c("i2c4", H7.I2C4)
                    {
                        Scl = H7.PD12, Sda = H7.PD13, SpeedHz = 400_000,
                        Devices =
                        [
                            new At24cxx("eeprom0") { Spec = At24cxxSpec.BL24C16F, Address = 0x50 },
                            new At24cxx("eeprom1") { Spec = At24cxxSpec.AT24C256, Address = 0x48 }
                        ]
                    }
                ];
                public override Aliases Aliases => [Alias.Required("debug", "uart0")];
                public override Chosen Chosen => new() { Console = "uart0" };
                public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 64 * 1024) };
            }
            """);
    }
    catch (InvalidDataException ex)
    {
        caught = true;
        Check(ex.Message.Contains("OSCFG_CONFIG_MISSING", StringComparison.Ordinal) &&
              ex.Message.Contains("MaxSessions", StringComparison.Ordinal),
            $"BL24C16F (8) + sibling (1) = 9 > default MaxSessions=8 must fail OSCFG_CONFIG_MISSING, got: {ex.Message}");
    }
    Check(caught, "BL24C16F (8) + sibling (1) on default MaxSessions=8 must be rejected by I2cFamily.ValidateBoard.");

    // Same board with MaxSessions = 9 passes cleanly
    var ok9 = LoadAt24TestBoard($$"""
        using System.Collections.Generic;
        using CSConfig.Hardware;
        using CSConfig.NuttX.Families;
        using Memory.Devices.At24cxx;
        using ST.STM32.STM32H7;
        using ST.STM32.STM32H7.Host;
        using ST.STM32.STM32H7.STM32H723;

        public sealed class SessionOk9Board : BoardDefinition
        {
            {{ClockSnippet}}
            public override string Name => "session-ok9-board";
            public override IChip Chip => H7;
            public override IClockPlan Clock => Clk;
            public override IEnumerable<IDeviceNode> Devices =>
            [
                new Uart("uart0", H7.USART1) { Tx = H7.PA9, Rx = H7.PA10 },
                new I2c("i2c4", H7.I2C4)
                {
                    Scl = H7.PD12, Sda = H7.PD13, SpeedHz = 400_000, MaxSessions = 9,
                    Devices =
                    [
                        new At24cxx("eeprom0") { Spec = At24cxxSpec.BL24C16F, Address = 0x50 },
                        new At24cxx("eeprom1") { Spec = At24cxxSpec.AT24C256, Address = 0x48 }
                    ]
                }
            ];
            public override Aliases Aliases => [Alias.Required("debug", "uart0")];
            public override Chosen Chosen => new() { Console = "uart0" };
            public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 64 * 1024) };
        }
        """);
    Check(ok9.MainPlatform.Devices.Any(d => d.Name == "eeprom0") &&
          ok9.MainPlatform.Devices.Any(d => d.Name == "eeprom1"),
        "MaxSessions = 9 board with BL24C16F (8) + AT24C256 (1) must pass.");
}

// 6. Dual devices claiming the same WpPin rejected with OSCFG_RESOURCE_CONFLICT
{
    bool caught = false;
    try
    {
        _ = LoadAt24TestBoard($$"""
            using System.Collections.Generic;
            using CSConfig.Hardware;
            using CSConfig.NuttX.Families;
            using Memory.Devices.At24cxx;
            using ST.STM32.STM32H7;
            using ST.STM32.STM32H7.Host;
            using ST.STM32.STM32H7.STM32H723;

            public sealed class DupWpBoard : BoardDefinition
            {
                {{ClockSnippet}}
                public override string Name => "dup-wp-board";
                public override IChip Chip => H7;
                public override IClockPlan Clock => Clk;
                public override IEnumerable<IDeviceNode> Devices
                {
                    get
                    {
                        var wp = new Gpio("eeprom_wp", H7.PB0.ActiveHigh(), GpioMode.Output(initialActive: true));
                        return
                        [
                            new Uart("uart0", H7.USART1) { Tx = H7.PA9, Rx = H7.PA10 },
                            wp,
                            new I2c("i2c4", H7.I2C4)
                            {
                                Scl = H7.PD12, Sda = H7.PD13, SpeedHz = 400_000,
                                Devices =
                                [
                                    new At24cxx("eeprom0") { Spec = At24cxxSpec.AT24C256, Address = 0x50, WpPin = wp },
                                    new At24cxx("eeprom1") { Spec = At24cxxSpec.AT24C256, Address = 0x51, WpPin = wp }
                                ]
                            }
                        ];
                    }
                }
                public override Aliases Aliases => [Alias.Required("debug", "uart0")];
                public override Chosen Chosen => new() { Console = "uart0" };
                public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 64 * 1024) };
            }
            """);
    }
    catch (InvalidDataException ex)
    {
        caught = true;
        Check(ex.Message.Contains("OSCFG_RESOURCE_CONFLICT", StringComparison.Ordinal),
            $"Two EEPROMs sharing one WpPin must fail OSCFG_RESOURCE_CONFLICT, got: {ex.Message}");
    }
    Check(caught, "Two EEPROMs claiming the same WpPin must be rejected.");
}

// 7. Gate 1 Single-Firmware Multi-Board:
//    7a. Main board has NO EEPROM (uses At24cxx.Support(withGpio: true)); Derived board adds AT24C256 + WpPin
//    7b. Main board has BL24C16F (WpPin=null); Derived board switches to AT24C256 + WpPin
//    + Cross-compile generated typed_firmware.c & pure-header at24cxx.c with arm-none-eabi-gcc!
{
    var gate1ReservedProfile = LoadAt24TestBoard($$"""
        using System.Collections.Generic;
        using CSConfig.Hardware;
        using CSConfig.NuttX.Families;
        using Memory.Devices.At24cxx;
        using ST.STM32.STM32H7;
        using ST.STM32.STM32H7.Host;
        using ST.STM32.STM32H7.STM32H723;

        public sealed class ReservedEepromMainBoard : BoardDefinition
        {
            {{ClockSnippet}}
            public override string Name => "ics-stm32h723zg";
            public override IChip Chip => H7;
            public override IClockPlan Clock => Clk;
            public override IEnumerable<IDeviceNode> Devices =>
            [
                new Uart("uart0", H7.USART1) { Tx = H7.PA9, Rx = H7.PA10 }
            ];
            public override Aliases Aliases => [Alias.Required("debug", "uart0")];
            public override Chosen Chosen => new() { Console = "uart0" };
            public override FirmwareDecl Firmware => new()
            {
                Dtb = DtbPartition.Flash(0x080E0000, 64 * 1024),
                AlsoSupport =
                [
                    Gpio.Support(maxDevices: 1),
                    I2c.Support(maxDevices: 1, transport: TransportMode.Irq),
                    At24cxx.Support(maxDevices: 1, withGpio: true)
                ],
                OptionalAliases = [("eeprom", MtdFamily.Ref)]
            };
        }
        """,
        """
        using System.Collections.Generic;
        using CSConfig.Hardware;
        using CSConfig.NuttX.Families;
        using Memory.Devices.At24cxx;
        using ST.STM32.STM32H7;
        using ST.STM32.STM32H7.Host;

        public sealed class DerivedEepromBoardB : DerivedBoard<ReservedEepromMainBoard>
        {
            public override string Name => "derived-eeprom-b";
            public override IEnumerable<IDeviceNode> Devices
            {
                get
                {
                    var h7 = ReservedEepromMainBoard.H7;
                    var wp = new Gpio("eeprom_wp", h7.PB0.ActiveHigh(), GpioMode.Output(initialActive: true));
                    return
                    [
                        Base.Device("uart0"),
                        wp,
                        new I2c("i2c4", h7.I2C4)
                        {
                            Scl = h7.PD12, Sda = h7.PD13, SpeedHz = 400_000,
                            Devices =
                            [
                                new At24cxx("eeprom0") { Spec = At24cxxSpec.AT24C256, Address = 0x52, WpPin = wp }
                            ]
                        }
                    ];
                }
            }
            public override Aliases Aliases =>
            [
                Alias.Bind("debug", "uart0"),
                Alias.Bind("eeprom", "eeprom0")
            ];
            public override Chosen Chosen => new() { Console = "uart0" };
        }
        """);

    var cfgModel = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", gate1ReservedProfile, baseline: baseBaseline);
    Check(cfgModel.Find("AT24CXX").Value == "y" && !cfgModel.Find("AT24CXX").Editable,
        "AT24CXX must be 'y' and read-only when included in Firmware.AlsoSupport.");
    Check(cfgModel.Find("OS_MTD").Value == "y" && !cfgModel.Find("OS_MTD").Editable &&
          cfgModel.Find("OS_I2C").Value == "y" && !cfgModel.Find("OS_I2C").Editable &&
          cfgModel.Find("OS_GPIO").Value == "y" && !cfgModel.Find("OS_GPIO").Editable,
        "OS_MTD, OS_I2C, and OS_GPIO must be 'y' and read-only for At24cxx.Support(withGpio: true).");

    var tempWs = Directory.CreateTempSubdirectory("csconfig-at24-gate1-");
    try
    {
        PlatformArtifacts.Write(tempWs.FullName, gate1ReservedProfile);
        string genDir = Path.Combine(tempWs.FullName, "generated", "typed");
        string fwC = File.ReadAllText(Path.Combine(genDir, "typed_firmware.c"));
        string devH = File.ReadAllText(Path.Combine(genDir, "devices.h"));
        byte[] mainDtb = File.ReadAllBytes(Path.Combine(genDir, "board.dtb"));
        byte[] derivedDtb = File.ReadAllBytes(Path.Combine(genDir, "derived-eeprom-b.dtb"));

        using var mainDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(mainDtb));
        using var derivedDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(derivedDtb));
        string mainFp = mainDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        string derivedFp = derivedDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        Check(mainFp == derivedFp, "Main board and derived EEPROM board must share identical firmware-fingerprint.");

        Check(fwC.Contains("#include <at24cxx/at24cxx.h>", StringComparison.Ordinal) &&
              fwC.Contains("at24cxx_driver", StringComparison.Ordinal) &&
              fwC.Contains("g_os_drv_priv_at24cxx_driver[1u]", StringComparison.Ordinal) &&
              fwC.Contains("g_os_mtd_devs[1u]", StringComparison.Ordinal) &&
              fwC.Contains("OS_FIELD(at24cxx_driver_config_t, wp_gpio_dev, REF_NODE)", StringComparison.Ordinal),
            "typed_firmware.c missing expected at24cxx_driver, priv pool, mtd pool, or REF_NODE decode field.");
        Check(devH.Contains("#define OS_ALIAS_EEPROM", StringComparison.Ordinal),
            "devices.h missing OS_ALIAS_EEPROM.");

        // Cross-compile generated typed_firmware.c with arm-none-eabi-gcc -Wall -Wextra -Werror
        string stagedInc = Path.Combine(tempWs.FullName, "inc");
        CopyDir(Path.Combine(nuttxRoot, "include", "nuttx", "typed"), Path.Combine(stagedInc, "nuttx", "typed"));
        CopyDir(Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "native", "include"), Path.Combine(stagedInc, "arch", "chip"));
        CopyDir(Path.Combine(at24Root, "native", "include"), stagedInc);
        File.Copy(Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "native", "chip", "stm32h7xx_hal_conf.h"),
            Path.Combine(stagedInc, "stm32h7xx_hal_conf.h"), overwrite: true);
        Directory.CreateDirectory(Path.Combine(stagedInc, "nuttx"));
        File.WriteAllText(Path.Combine(stagedInc, "nuttx", "config.h"),
            "#define CONFIG_TYPED_DRIVER_FRAMEWORK 1\n#define CONFIG_AT24CXX 1\n#define CONFIG_OS_GPIO 1\n",
            new UTF8Encoding(false));

        string halRoot = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "hal");
        RunChecked("arm-none-eabi-gcc",
        [
            "-c", "-mcpu=cortex-m7", "-mthumb", "-std=c11", "-fno-short-enums",
            "-Wall", "-Wextra", "-Werror",
            "-DUSE_HAL_DRIVER", "-DSTM32H723xx",
            "-I", stagedInc,
            "-I", tempWs.FullName,
            "-I", Path.Combine(halRoot, "STM32H7xx_HAL_Driver", "Inc"),
            "-I", Path.Combine(halRoot, "CMSIS", "Core", "Include"),
            "-I", Path.Combine(halRoot, "CMSIS", "Device", "ST", "STM32H7xx", "Include"),
            Path.Combine(genDir, "typed_firmware.c"),
            "-o", Path.Combine(tempWs.FullName, "typed_firmware.o")
        ]);

        // Pure-header compile of at24cxx.c with ZERO STM32/HAL include dirs
        string pureInc = Path.Combine(tempWs.FullName, "pure-inc");
        CopyDir(Path.Combine(nuttxRoot, "include", "nuttx", "typed"), Path.Combine(pureInc, "nuttx", "typed"));
        CopyDir(Path.Combine(nuttxRoot, "drivers", "typed", "tests", "host_include", "nuttx"), Path.Combine(pureInc, "nuttx"));
        CopyDir(Path.Combine(at24Root, "native", "include"), pureInc);
        File.WriteAllText(Path.Combine(pureInc, "nuttx", "config.h"),
            "#define CONFIG_TYPED_DRIVER_FRAMEWORK 1\n#define CONFIG_AT24CXX 1\n#define CONFIG_OS_GPIO 1\n",
            new UTF8Encoding(false));

        RunChecked("arm-none-eabi-gcc",
        [
            "-c", "-mcpu=cortex-m7", "-mthumb", "-std=c11", "-fno-short-enums",
            "-Wall", "-Wextra", "-Wshadow", "-Wundef", "-Werror",
            "-I", pureInc,
            Path.Combine(at24Root, "native", "at24cxx.c"),
            "-o", Path.Combine(tempWs.FullName, "at24cxx.o")
        ]);
    }
    finally
    {
        tempWs.Delete(recursive: true);
    }

    // 7b. Main board has BL24C16F (WpPin = null), derived board switches to AT24C256 with WpPin = wp0
    var wpSwitchProfile = LoadAt24TestBoard($$"""
        using System.Collections.Generic;
        using CSConfig.Hardware;
        using CSConfig.NuttX.Families;
        using Memory.Devices.At24cxx;
        using ST.STM32.STM32H7;
        using ST.STM32.STM32H7.Host;
        using ST.STM32.STM32H7.STM32H723;

        public sealed class MainBl24NoWpBoard : BoardDefinition
        {
            {{ClockSnippet}}
            public override string Name => "main-bl24-nowp";
            public override IChip Chip => H7;
            public override IClockPlan Clock => Clk;
            public override IEnumerable<IDeviceNode> Devices =>
            [
                new Uart("uart0", H7.USART1) { Tx = H7.PA9, Rx = H7.PA10 },
                new I2c("i2c4", H7.I2C4)
                {
                    Scl = H7.PD12, Sda = H7.PD13, SpeedHz = 400_000,
                    Devices =
                    [
                        new At24cxx("eeprom0") { Spec = At24cxxSpec.BL24C16F }
                    ]
                }
            ];
            public override Aliases Aliases =>
            [
                Alias.Required("debug", "uart0"),
                Alias.Optional("eeprom", "eeprom0")
            ];
            public override Chosen Chosen => new() { Console = "uart0" };
            public override FirmwareDecl Firmware => new()
            {
                Dtb = DtbPartition.Flash(0x080E0000, 64 * 1024),
                AlsoSupport = [Gpio.Support(maxDevices: 1)]
            };
        }
        """,
        """
        using System.Collections.Generic;
        using CSConfig.Hardware;
        using CSConfig.NuttX.Families;
        using Memory.Devices.At24cxx;
        using ST.STM32.STM32H7;
        using ST.STM32.STM32H7.Host;

        public sealed class DerivedAt24WithWpBoard : DerivedBoard<MainBl24NoWpBoard>
        {
            public override string Name => "derived-at24-with-wp";
            public override IEnumerable<IDeviceNode> Devices
            {
                get
                {
                    var h7 = MainBl24NoWpBoard.H7;
                    var wp = new Gpio("eeprom_wp", h7.PB0.ActiveHigh(), GpioMode.Output(initialActive: true));
                    return
                    [
                        Base.Device("uart0"),
                        wp,
                        new I2c("i2c4", h7.I2C4)
                        {
                            Scl = h7.PD12, Sda = h7.PD13, SpeedHz = 400_000,
                            Devices =
                            [
                                new At24cxx("eeprom0") { Spec = At24cxxSpec.AT24C256, Address = 0x52, WpPin = wp }
                            ]
                        }
                    ];
                }
            }
            public override Aliases Aliases =>
            [
                Alias.Bind("debug", "uart0"),
                Alias.Bind("eeprom", "eeprom0")
            ];
            public override Chosen Chosen => new() { Console = "uart0" };
        }
        """);

    byte[] fpMain = FirmwareFingerprintEmitter.ComputeBytes(wpSwitchProfile);
    byte[] dtbMain = PlatformDtbWriter.Write(wpSwitchProfile.MainPlatform, fpMain);
    byte[] dtbDerived = PlatformDtbWriter.Write(wpSwitchProfile.DerivedBoards[0].Platform, fpMain);
    using var docA = JsonDocument.Parse(FdtDecoder.DecodeToJson(dtbMain));
    using var docB = JsonDocument.Parse(FdtDecoder.DecodeToJson(dtbDerived));
    string fpA = docA.RootElement.GetProperty("root").GetProperty("properties")
        .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
    string fpB = docB.RootElement.GetProperty("root").GetProperty("properties")
        .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
    Check(fpA == fpB, "Main BL24C16F (WpPin=null) and derived AT24C256 (WpPin=wp0) must share identical firmware-fingerprint.");
}

Console.WriteLine("At24cxxChecks passed.");

static H723ClockPlan CreateI2cHsiClockPlan() => new()
{
    HseCrystalHz = 8_000_000,
    Pll1Source = Pll1ClockSource.HseCrystal,
    Pll1M = 4, Pll1N = 275, Pll1P = 1,
    I2c1235Source = I2c1235ClockSource.Hsi,
    I2c4Source = I2c4ClockSource.Hsi,
    SystemSource = SystemClockSource.Pll1P,
    CpuDivider = 1, AhbDivider = 2,
    Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
};

static void CopyDir(string src, string dst)
{
    Directory.CreateDirectory(dst);
    foreach (string d in Directory.GetDirectories(src, "*", SearchOption.AllDirectories))
        Directory.CreateDirectory(Path.Combine(dst, Path.GetRelativePath(src, d)));
    foreach (string f in Directory.GetFiles(src, "*", SearchOption.AllDirectories))
        File.Copy(f, Path.Combine(dst, Path.GetRelativePath(src, f)), overwrite: true);
}

static void RunChecked(string exe, IReadOnlyList<string> argv)
{
    var psi = new ProcessStartInfo(exe)
    {
        RedirectStandardOutput = true,
        RedirectStandardError = true,
        UseShellExecute = false
    };
    foreach (string a in argv)
        psi.ArgumentList.Add(a);
    using var p = Process.Start(psi)!;
    string so = p.StandardOutput.ReadToEnd();
    string se = p.StandardError.ReadToEnd();
    p.WaitForExit();
    Check(p.ExitCode == 0 && string.IsNullOrWhiteSpace(se), $"{exe} failed (rc={p.ExitCode}):\n{so}\n{se}");
}
