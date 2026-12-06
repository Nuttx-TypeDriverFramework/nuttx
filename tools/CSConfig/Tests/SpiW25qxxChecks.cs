#:project ../Config/CSConfig.Config.csproj
#:project ../Hardware/CSConfig.Hardware.csproj
#:project ../Codegen/CSConfig.Codegen.csproj
#:project ../Hosting/CSConfig.Hosting.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:project ../../../../modules/ST/soc/stm32/h7/host/Stm32H7Host.csproj
#:property PublishAot=false
using System.Diagnostics;
using System.Text;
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
string w25Root = Path.Combine(repoRoot, "modules", "Winbond", "devices", "w25qxx");
string w25Manifest = Path.Combine(w25Root, "module.json");
string socManifest = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "module.json");

static void Check(bool cond, string msg)
{
    if (!cond)
        throw new InvalidOperationException("SPI/W25Qxx check failed: " + msg);
}

// 1. WP9 Criterion (2): Zero .csproj boilerplate & zero ST./stm32/HAL_ references in W25Qxx package
Check(!File.Exists(Path.Combine(w25Root, "host", "WinbondW25qxxHost.csproj")),
    "WinbondW25qxxHost.csproj must be deleted (BoardTreeLoader compiles host/*.cs directly via Roslyn).");

Check(!File.Exists(Path.Combine(w25Root, "native", "CMakeLists.txt")),
    "native/CMakeLists.txt must be deleted (unified into 3-line root CMakeLists.txt).");

foreach (string relPath in new[]
{
    "module.json",
    Path.Combine("host", "W25qxxNode.cs"),
    Path.Combine("native", "include", "w25qxx", "w25qxx.h"),
    Path.Combine("native", "w25qxx.c"),
    "CMakeLists.txt",
    "CSConfig.cs"
})
{
    string full = Path.Combine(w25Root, relPath);
    Check(File.Exists(full), $"Missing W25Qxx package file: {full}");
    string content = File.ReadAllText(full);
    Check(!content.Contains("ST.", StringComparison.Ordinal), $"{relPath} must not reference 'ST.'");
    Check(!content.Contains("stm32", StringComparison.OrdinalIgnoreCase), $"{relPath} must not reference 'stm32'");
    Check(!content.Contains("HAL_", StringComparison.OrdinalIgnoreCase), $"{relPath} must not reference 'HAL_'");
}

// Compile Winbond.w25qxx via BoardTreeLoader (Roslyn) without any .csproj and verify zero SoC coupling
var w25Asm = BoardTreeLoader.LoadDeviceAssembly(w25Manifest);
var w25AsmRefs = w25Asm.GetReferencedAssemblies().Select(a => a.Name ?? "").ToArray();
Check(!w25AsmRefs.Any(n => n.Contains("Stm32", StringComparison.OrdinalIgnoreCase) || n.Contains("Soc", StringComparison.OrdinalIgnoreCase)),
    $"Winbond.w25qxx Roslyn assembly must not reference any SoC assembly, got [{string.Join(", ", w25AsmRefs)}]");

// 2. WP9 Criterion (3): CS pin conflict detection with exact dual-owner SourceRef reporting (via BoardTreeLoader)
HardwareProfile LoadW25TestBoard(string boardCs, string? derivedCs = null)
{
    var dir = Directory.CreateTempSubdirectory("csconfig-w25-board-");
    try
    {
        Directory.CreateDirectory(Path.Combine(dir.FullName, "devicetree"));
        Directory.CreateDirectory(Path.Combine(dir.FullName, "configs"));
        Directory.CreateDirectory(Path.Combine(dir.FullName, "native", "scripts"));
        File.WriteAllText(Path.Combine(dir.FullName, "module.json"), """
            {
              "id": "Test.w25qxx-board",
              "kind": "board",
              "depends": [
                "ST.stm32h7",
                "Winbond.w25qxx"
              ]
            }
            """);
        File.WriteAllText(Path.Combine(dir.FullName, "configs", "nsh.csconfig"), "{}");
        File.WriteAllText(Path.Combine(dir.FullName, "native", "scripts", "flash.ld"), "/* test */\n");
        File.WriteAllText(Path.Combine(dir.FullName, "devicetree", "board.cs"), boardCs);
        if (derivedCs != null)
        {
            Directory.CreateDirectory(Path.Combine(dir.FullName, "devicetree", "derived"));
            File.WriteAllText(Path.Combine(dir.FullName, "devicetree", "derived", "board_b.cs"), derivedCs);
        }
        return BoardTreeLoader.Load(
            Path.Combine(dir.FullName, "module.json"),
            socManifest,
            extraModuleManifests: [w25Manifest]);
    }
    finally
    {
        dir.Delete(recursive: true);
    }
}

const string ClockSnippet = """
    static readonly PartSelection H7 = STM32H723ZGT6.Chip;
    static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4,
        Pll1N = 275,
        Pll1P = 1,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1,
        AhbDivider = 2,
        Apb1Divider = 2,
        Apb2Divider = 2,
        Apb3Divider = 2,
        Apb4Divider = 2
    });
    """;

// 2a. Two W25Qxx slaves claiming the same CS pin PE4
{
    bool caught = false;
    try
    {
        _ = LoadW25TestBoard($$"""
            using System.Collections.Generic;
            using CSConfig.Hardware;
            using CSConfig.NuttX.Families;
            using ST.STM32.STM32H7;
            using ST.STM32.STM32H7.Host;
            using ST.STM32.STM32H7.STM32H723;
            using Winbond.Devices.W25qxx;

            public sealed class DuplicateCsPinBoard : BoardDefinition
            {
                {{ClockSnippet}}
                private Stm32H7SpiNode SpiBus => Stm32H7Spi.Create("spi4", H7, Clk, H7.SPI4, H7.PE2, H7.PE5, H7.PE6);
                private W25qxxNode FlashPrimary(ISpiBus bus) => W25qxx.Create("flash0", bus, cs: H7.PE4);
                private W25qxxNode FlashSecondary(ISpiBus bus) => W25qxx.Create("flash1", bus, cs: H7.PE4);

                public override string Name => "dup-cs-board";
                public override IChip Chip => H7;
                public override IClockPlan Clock => Clk;
                public override IEnumerable<IDeviceNode> Devices
                {
                    get
                    {
                        var bus = SpiBus;
                        return
                        [
                            Stm32H7Uart.Create("uart0", H7, Clk, H7.USART1, H7.PA9, H7.PA10, UartFamily.Line(115200), UartRx.Raw()),
                            bus,
                            FlashPrimary(bus),
                            FlashSecondary(bus)
                        ];
                    }
                }
                public override Aliases Aliases => new() { ["debug"] = "uart0" };
                public override Chosen Chosen => new() { Console = "uart0" };
                public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
            }
            """);
    }
    catch (InvalidDataException ex)
    {
        caught = true;
        Check(ex.Message.Contains("OSCFG_PIN_CONFLICT", StringComparison.Ordinal),
            $"Expected OSCFG_PIN_CONFLICT, got: {ex.Message}");
        Check(ex.Message.Contains("PE4", StringComparison.Ordinal),
            $"Expected conflicting pin PE4 in diagnostic, got: {ex.Message}");
        Check(ex.Message.Contains("FlashPrimary", StringComparison.Ordinal) &&
              ex.Message.Contains("FlashSecondary", StringComparison.Ordinal),
            $"Expected both conflicting CS pin owner members (FlashPrimary & FlashSecondary) in diagnostic, got: {ex.Message}");
    }
    Check(caught, "Duplicate CS pin PE4 between two SPI slaves must be rejected.");
}

// 2b. W25Qxx CS pin conflicting with UART0 TX pin PA9
{
    bool caught = false;
    try
    {
        _ = LoadW25TestBoard($$"""
            using System.Collections.Generic;
            using CSConfig.Hardware;
            using CSConfig.NuttX.Families;
            using ST.STM32.STM32H7;
            using ST.STM32.STM32H7.Host;
            using ST.STM32.STM32H7.STM32H723;
            using Winbond.Devices.W25qxx;

            public sealed class CsConflictsWithUartBoard : BoardDefinition
            {
                {{ClockSnippet}}
                private Stm32H7UartNode ConsoleUart =>
                    Stm32H7Uart.Create("uart0", H7, Clk, H7.USART1, H7.PA9, H7.PA10, UartFamily.Line(115200), UartRx.Raw());
                private W25qxxNode FlashBadCs(ISpiBus bus) => W25qxx.Create("flash0", bus, cs: H7.PA9);

                public override string Name => "uart-cs-conflict-board";
                public override IChip Chip => H7;
                public override IClockPlan Clock => Clk;
                public override IEnumerable<IDeviceNode> Devices
                {
                    get
                    {
                        var bus = Stm32H7Spi.Create("spi4", H7, Clk, H7.SPI4, H7.PE2, H7.PE5, H7.PE6);
                        return [ConsoleUart, bus, FlashBadCs(bus)];
                    }
                }
                public override Aliases Aliases => new() { ["debug"] = "uart0" };
                public override Chosen Chosen => new() { Console = "uart0" };
                public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
            }
            """);
    }
    catch (InvalidDataException ex)
    {
        caught = true;
        Check(ex.Message.Contains("OSCFG_PIN_CONFLICT", StringComparison.Ordinal) &&
              ex.Message.Contains("PA9", StringComparison.Ordinal) &&
              ex.Message.Contains("ConsoleUart", StringComparison.Ordinal) &&
              ex.Message.Contains("FlashBadCs", StringComparison.Ordinal),
            $"Expected PA9 conflict citing both ConsoleUart and FlashBadCs, got: {ex.Message}");
    }
    Check(caught, "W25Qxx CS pin conflicting with UART TX pin PA9 must be rejected.");
}

// 2c. Two W25Qxx slaves on the SAME SPI4 bus with distinct CS pins (PE4 & PE3) must validate cleanly!
{
    var dualSlaveProfile = LoadW25TestBoard($$"""
        using System.Collections.Generic;
        using CSConfig.Hardware;
        using CSConfig.NuttX.Families;
        using ST.STM32.STM32H7;
        using ST.STM32.STM32H7.Host;
        using ST.STM32.STM32H7.STM32H723;
        using Winbond.Devices.W25qxx;

        public sealed class ValidDualSlaveBoard : BoardDefinition
        {
            {{ClockSnippet}}
            public override string Name => "valid-dual-slave";
            public override IChip Chip => H7;
            public override IClockPlan Clock => Clk;
            public override IEnumerable<IDeviceNode> Devices
            {
                get
                {
                    var bus = Stm32H7Spi.Create("spi4", H7, Clk, H7.SPI4, H7.PE2, H7.PE5, H7.PE6,
                        transport: TransportMode.Dma, rxDma: H7.DMA1.Stream4, txDma: H7.DMA1.Stream5);
                    return
                    [
                        Stm32H7Uart.Create("uart0", H7, Clk, H7.USART1, H7.PA9, H7.PA10, UartFamily.Line(115200), UartRx.Raw()),
                        bus,
                        W25qxx.Create("flash0", bus, cs: H7.PE4),
                        W25qxx.Create("flash1", bus, cs: H7.PE3)
                    ];
                }
            }
            public override Aliases Aliases => new() { ["debug"] = "uart0", ["storage"] = "flash0" };
            public override Chosen Chosen => new() { Console = "uart0" };
            public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
        }
        """);
    dualSlaveProfile.Validate();
    Check(dualSlaveProfile.MainPlatform.Devices.Count == 4, "ValidDualSlaveBoard must contain uart0, spi4, flash0, flash1.");

    var h7 = STM32H723ZGT6.Chip;
    var clk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });

    // Pure-Poll SPI4 bus omits IRQ and DMA resources cleanly
    var pollSpi = Stm32H7Spi.Create("spi4_poll", h7, clk, h7.SPI4, h7.PE2, h7.PE5, h7.PE6,
        maxHz: 20_000_000, transport: TransportMode.Poll);
    var pollCtx = new ValidationContext();
    pollSpi.Validate(pollCtx);
    Check(!pollCtx.HasErrors, $"Poll SPI4 must validate cleanly, got: {string.Join("; ", pollCtx.Errors)}");
    Check(!pollSpi.Resources.Any(r => Equals(r.Provider, Stm32H7Providers.Irq) || Equals(r.Provider, Stm32H7Providers.Dma)),
        "Poll SPI4 must emit zero IRQ and zero DMA resources.");

    // Invalid DMA priority enum value on Stm32H7Spi must be rejected with OSCFG_DMA_EXHAUSTED
    var badPrioSpi = Stm32H7Spi.Create("spi4_bad_prio", h7, clk, h7.SPI4, h7.PE2, h7.PE5, h7.PE6,
        maxHz: 20_000_000, transport: TransportMode.Irq, rxDmaPriority: (Stm32H7DmaPriority)99);
    var badPrioCtx = new ValidationContext();
    badPrioSpi.Validate(badPrioCtx);
    Check(badPrioCtx.Errors.Any(e => e.Category == "OSCFG_DMA_EXHAUSTED"),
        "Invalid Stm32H7Spi DMA priority must emit OSCFG_DMA_EXHAUSTED.");
}

// 3. DEC-8 Driver Inclusion & Promptless W25QXX discovery
var discovered = BoardProfiles.DiscoverPromptlessDriverSymbols(repoRoot)
    .ToDictionary(x => x.Symbol, x => x.LogicalSource, StringComparer.Ordinal);
Check(discovered.TryGetValue("W25QXX", out string? w25Src) &&
      w25Src == "modules/Winbond/devices/w25qxx/CSConfig.cs",
    $"Expected promptless W25QXX in modules/Winbond/devices/w25qxx/CSConfig.cs, got '{w25Src ?? "<missing>"}'");

string baseBaseline = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "configs", "nsh.csconfig");

var multiProfile = LoadW25TestBoard(
    $$"""
    using System.Collections.Generic;
    using CSConfig.Hardware;
    using CSConfig.NuttX.Families;
    using ST.STM32.STM32H7;
    using ST.STM32.STM32H7.Host;
    using ST.STM32.STM32H7.STM32H723;
    using Winbond.Devices.W25qxx;

    public class ReservedSpiW25qMainBoard : BoardDefinition
    {
        internal static readonly PartSelection H7 = STM32H723ZGT6.Chip;
        internal static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
        {
            HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal, Pll1M = 4, Pll1N = 275, Pll1P = 1,
            SystemSource = SystemClockSource.Pll1P, CpuDivider = 1, AhbDivider = 2,
            Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
        });

        public override string Name => "ics-stm32h723zg";
        public override IChip Chip => H7;
        public override IClockPlan Clock => Clk;
        public override IEnumerable<IDeviceNode> Devices =>
        [
            Stm32H7Uart.Create("uart0", H7, Clk, H7.USART1, H7.PA9, H7.PA10, UartFamily.Line(115200), UartRx.Raw(),
                txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, rxDma: H7.DMA1.Stream0, txDma: H7.DMA1.Stream1),
            Stm32H7Uart.Create("uart1", H7, Clk, H7.USART2, H7.PD5, H7.PA3, UartFamily.Line(115200), UartRx.Raw(),
                txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, rxDma: H7.DMA1.Stream2, txDma: H7.DMA1.Stream3)
        ];
        public override Aliases Aliases => new() { ["debug"] = "uart0", ["modbus"] = "uart1" };
        public override Chosen Chosen => new() { Console = "uart0" };
        public override FirmwareDecl Firmware => new()
        {
            Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
            AlsoSupport =
            [
                Stm32H7Spi.Support(maxDevices: 1, transport: TransportMode.Dma),
                W25qxx.Support(maxDevices: 1)
            ],
            OptionalAliases = [("storage", MtdFamily.Ref)]
        };
    }
    """,
    """
    using System.Collections.Generic;
    using CSConfig.Hardware;
    using CSConfig.NuttX.Families;
    using ST.STM32.STM32H7;
    using ST.STM32.STM32H7.Host;
    using Winbond.Devices.W25qxx;

    public sealed class DerivedSpiW25qBoardB : DerivedBoard<ReservedSpiW25qMainBoard>
    {
        public override string Name => "spi-test-board-b";
        public override IEnumerable<IDeviceNode> Devices
        {
            get
            {
                var h7 = ReservedSpiW25qMainBoard.H7;
                var clk = ReservedSpiW25qMainBoard.Clk;
                var spi4 = Stm32H7Spi.Create("spi4", h7, clk, h7.SPI4, h7.PE2, h7.PE5, h7.PE6,
                    maxHz: 20_000_000, transport: TransportMode.Dma, rxDma: h7.DMA1.Stream4, txDma: h7.DMA1.Stream5);
                return
                [
                    Stm32H7Uart.Create("uart0", h7, clk, h7.USART1, h7.PA9, h7.PA10, UartFamily.Line(115200), UartRx.Raw(),
                        txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, rxDma: h7.DMA1.Stream0, txDma: h7.DMA1.Stream1),
                    Stm32H7Uart.Create("uart1", h7, clk, h7.USART2, h7.PD5, h7.PA3, UartFamily.Line(115200), UartRx.Raw(),
                        txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, rxDma: h7.DMA1.Stream2, txDma: h7.DMA1.Stream3),
                    spi4,
                    W25qxx.Create("flash0", spi4, cs: h7.PE4, maxHz: 20_000_000)
                ];
            }
        }
        public override Aliases Aliases => new()
        {
            ["debug"] = "uart1",
            ["modbus"] = "uart0",
            ["storage"] = "flash0"
        };
        public override Chosen Chosen => new() { Console = "uart0" };
    }
    """);

var cfgModel = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", multiProfile, baseline: baseBaseline);
Check(cfgModel.Find("W25QXX").Value == "y" && !cfgModel.Find("W25QXX").Editable,
    "DEC-8: W25QXX must be 'y' and read-only when included in Firmware.AlsoSupport");
Check(cfgModel.Find("OS_SPI").Value == "y" && cfgModel.Find("STM32H7_SPI").Value == "y" && cfgModel.Find("OS_MTD").Value == "y",
    "DEC-8: OS_SPI, STM32H7_SPI, OS_MTD must all be 'y'");
Check(cfgModel.Find("W25QXX_DEBUG").Visible && cfgModel.Find("W25QXX_DEBUG").Editable,
    "W25QXX_DEBUG tuning symbol must be visible and editable when W25QXX=y");

var tempWs = Directory.CreateTempSubdirectory("csconfig-spi-w25q-");
try
{
    PlatformArtifacts.Write(tempWs.FullName, multiProfile);
    string genDir = Path.Combine(tempWs.FullName, "generated", "typed");
    string fwC = File.ReadAllText(Path.Combine(genDir, "typed_firmware.c"));
    string devH = File.ReadAllText(Path.Combine(genDir, "devices.h"));

    Check(fwC.Contains("#include <arch/chip/stm32h7_spi.h>", StringComparison.Ordinal), "typed_firmware.c must include stm32h7_spi.h");
    Check(fwC.Contains("#include <w25qxx/w25qxx.h>", StringComparison.Ordinal), "typed_firmware.c must include w25qxx/w25qxx.h");
    Check(fwC.Contains("g_os_spi_devs[1u]", StringComparison.Ordinal), "typed_firmware.c must allocate g_os_spi_devs[1u]");
    Check(fwC.Contains("g_os_mtd_devs[1u]", StringComparison.Ordinal), "typed_firmware.c must allocate g_os_mtd_devs[1u]");
    Check(!fwC.Contains("dma_nc_", StringComparison.Ordinal), "ADR-005 typed_firmware.c must emit zero dma_nc_ sections");
    Check(devH.Contains("#define OS_ALIAS_STORAGE (&g_os_alias_storage)", StringComparison.Ordinal), "devices.h must emit OS_ALIAS_STORAGE");
    Check(File.Exists(Path.Combine(genDir, "board.dtb")) &&
          File.Exists(Path.Combine(genDir, "spi-test-board-b.dtb")),
        "Both main board.dtb and derived spi-test-board-b.dtb must be emitted.");

    // Cross-compile generated typed_firmware.c + w25qxx.c with arm-none-eabi-gcc -Wall -Wextra -Werror!
    string stagedInc = Path.Combine(tempWs.FullName, "inc");
    CopyDir(Path.Combine(nuttxRoot, "include", "nuttx", "typed"), Path.Combine(stagedInc, "nuttx", "typed"));
    CopyDir(Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "native", "include"), Path.Combine(stagedInc, "arch", "chip"));
    CopyDir(Path.Combine(w25Root, "native", "include"), stagedInc);
    File.Copy(Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "native", "chip", "stm32h7xx_hal_conf.h"),
        Path.Combine(stagedInc, "stm32h7xx_hal_conf.h"), overwrite: true);
    Directory.CreateDirectory(Path.Combine(stagedInc, "nuttx"));
    File.WriteAllText(Path.Combine(stagedInc, "nuttx", "config.h"), "#define CONFIG_TYPED_DRIVER_FRAMEWORK 1\n#define CONFIG_W25QXX 1\n", new UTF8Encoding(false));

    string halRoot = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "hal");
    RunChecked("arm-none-eabi-gcc",
    [
        "-c", "-mcpu=cortex-m7", "-mthumb", "-std=c11",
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

    // Also compile w25qxx.c with ZERO STM32 headers on the include path to prove hardware independence at C compile time!
    string pureInc = Path.Combine(tempWs.FullName, "pure-inc");
    CopyDir(Path.Combine(nuttxRoot, "include", "nuttx", "typed"), Path.Combine(pureInc, "nuttx", "typed"));
    CopyDir(Path.Combine(w25Root, "native", "include"), pureInc);
    File.WriteAllText(Path.Combine(pureInc, "nuttx", "config.h"), "#define CONFIG_TYPED_DRIVER_FRAMEWORK 1\n#define CONFIG_W25QXX 1\n", new UTF8Encoding(false));

    RunChecked("arm-none-eabi-gcc",
    [
        "-c", "-mcpu=cortex-m7", "-mthumb", "-std=c11",
        "-Wall", "-Wextra", "-Werror",
        "-I", pureInc,
        Path.Combine(w25Root, "native", "w25qxx.c"),
        "-o", Path.Combine(tempWs.FullName, "w25qxx.o")
    ]);
}
finally
{
    tempWs.Delete(true);
}

Console.WriteLine("SpiW25qxxChecks (WP9 Host validation, zero chip coupling, CS conflict & cross-compile) passed.");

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
