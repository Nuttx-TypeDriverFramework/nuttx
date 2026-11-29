#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:project ../../../../modules/ST/soc/stm32/h7/host/Stm32H7Host.csproj
#:property PublishAot=false
using System.Text.RegularExpressions;
using CSConfig.Hardware;
using CSConfig.NuttX;
using CSConfig.NuttX.Families;
using ST.STM32.STM32H7;
using ST.STM32.STM32H7.Host;
using ST.STM32.STM32H7.STM32H723;

string repoRoot = args.Length >= 1 && Directory.Exists(Path.Combine(args[0], "modules"))
    ? Path.GetFullPath(args[0])
    : Directory.GetCurrentDirectory();
string boardManifest = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "module.json");
string socManifest = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "module.json");

var output = Directory.CreateTempSubdirectory("stm32h7-graph-");
try
{
    var baseProfile = BoardTreeLoader.Load(boardManifest, socManifest);
    if (baseProfile.MainPlatform.Devices.Count != 2)
        throw new ArgumentException("This fixture requires two UARTs on main board.");

    var chip = STM32H723ZGT6.Chip;
    var clk = (Stm32H7ClockPlanAdapter)baseProfile.MainPlatform.Clock;

    // 1. Conflicting selections must be rejected by HardwareProfile.From / IPlatform.Validate.
    ExpectError("duplicate device name", new CustomH7Board(
        [
            Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw()),
            Stm32H7Uart.Create("uart0", chip, clk, chip.USART2, chip.PD5, chip.PA3, UartFamily.Line(115200), UartRx.Raw())
        ],
        new() { ["debug"] = "uart0" }, new() { Console = "uart0" }), "OSCFG_TOPOLOGY");

    ExpectError("duplicate pin", new CustomH7Board(
        [
            Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw()),
            Stm32H7Uart.Create("uart1", chip, clk, chip.USART2, chip.PA10, chip.PA3, UartFamily.Line(115200), UartRx.Raw())
        ],
        new() { ["debug"] = "uart0" }, new() { Console = "uart0" }), "OSCFG_PIN_CONFLICT");

    ExpectError("duplicate UART instance", new CustomH7Board(
        [
            Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw()),
            Stm32H7Uart.Create("uart1", chip, clk, chip.USART1, chip.PB6, chip.PB7, UartFamily.Line(115200), UartRx.Raw())
        ],
        new() { ["debug"] = "uart0" }, new() { Console = "uart0" }), "OSCFG_CLOCK_CONFLICT");

    ExpectError("duplicate DMA stream", new CustomH7Board(
        [
            Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw(),
                txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, rxDma: chip.DMA1.Stream0, txDma: chip.DMA1.Stream1),
            Stm32H7Uart.Create("uart1", chip, clk, chip.USART2, chip.PD5, chip.PA3, UartFamily.Line(115200), UartRx.Raw(),
                txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, rxDma: chip.DMA1.Stream2, txDma: chip.DMA1.Stream0)
        ],
        new() { ["debug"] = "uart0" }, new() { Console = "uart0" }), "OSCFG_DMA_EXHAUSTED");

    ExpectError("invalid alias target", new CustomH7Board(
        [
            Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())
        ],
        new() { ["debug"] = "uart99" }, new() { Console = "uart0" }), ":Aliases OSCFG_TOPOLOGY:");

    ExpectError("missing chosen console", new CustomH7Board(
        [
            Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())
        ],
        new() { ["debug"] = "uart0" }, new() { Console = "uart_missing" }), ":Chosen OSCFG_TOPOLOGY:");

    ExpectError("non-UART chosen console", new CustomH7Board(
        [
            Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw()),
            Stm32H7Spi.Create("spi4", chip, clk, chip.SPI4, sck: chip.PE2, miso: chip.PE5, mosi: chip.PE6)
        ],
        new() { ["debug"] = "uart0" }, new() { Console = "spi4" }), ":Chosen OSCFG_TOPOLOGY:");

    // 2. Non-DMA UART (Irq / Poll) must not claim DMA streams, allowing another DMA UART to reuse them.
    var reused = HardwareProfile.From(new CustomH7Board(
        [
            Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw(),
                txTransport: TransportMode.Irq, rxTransport: TransportMode.Poll, rxDma: chip.DMA1.Stream0, txDma: chip.DMA1.Stream1),
            Stm32H7Uart.Create("uart1", chip, clk, chip.USART2, chip.PD5, chip.PA3, UartFamily.Line(115200), UartRx.Raw(),
                txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, rxDma: chip.DMA1.Stream0, txDma: chip.DMA1.Stream1)
        ],
        new() { ["debug"] = "uart0", ["modbus"] = "uart1" }, new() { Console = "uart0" }));
    reused.Validate();

    // 2b. TX-only UART (UartRx.Disabled) with stray rxDma must be rejected across ALL txTransport modes (Dma, Irq, Poll).
    foreach (var txMode in new[] { TransportMode.Dma, TransportMode.Irq, TransportMode.Poll })
    {
        ExpectError($"TX-only UART with stray rxDma ({txMode})", new CustomH7Board(
            [
                Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Disabled,
                    txTransport: txMode, rxDma: chip.DMA1.Stream0, txDma: txMode == TransportMode.Dma ? chip.DMA1.Stream1 : null)
            ],
            new() { ["debug"] = "uart0" }, new() { Console = "uart0" }), "OSCFG_CONFIG_MISSING");
    }

    // 3. Derived board capacity subset & driver inclusion checks (pass + fail).
    var mainBoard = new MainH723TestBoard();
    var validDerived = new ValidDerivedH723Board();
    var withValidDerived = HardwareProfile.From(mainBoard, [(validDerived, "devicetree/derived/board_b.cs")]);
    PlatformArtifacts.Write(output.FullName, withValidDerived);
    string genDir = Path.Combine(output.FullName, "generated", "typed");
    string mainDtb = Path.Combine(genDir, "board.dtb");
    string derivedDtb = Path.Combine(genDir, "ics-stm32h723zg-b.dtb");
    string derivedHex = Path.Combine(genDir, "ics-stm32h723zg-b-dtb.hex");
    foreach (string reqFile in new[] { mainDtb, Path.Combine(genDir, "board-dtb.hex"), derivedDtb, derivedHex, Path.Combine(genDir, "typed_firmware.c"), Path.Combine(genDir, "devices.h"), Path.Combine(genDir, "firmware_fingerprint.h"), Path.Combine(genDir, "firmware_layout.ld") })
    {
        if (!File.Exists(reqFile))
            throw new Exception($"Expected emitted artifact missing: {reqFile}");
    }
    using (var mainDoc = System.Text.Json.JsonDocument.Parse(FdtDecoder.DecodeToJson(File.ReadAllBytes(mainDtb))))
    using (var derivedDoc = System.Text.Json.JsonDocument.Parse(FdtDecoder.DecodeToJson(File.ReadAllBytes(derivedDtb))))
    {
        string? mainFp = mainDoc.RootElement.GetProperty("root").GetProperty("properties").GetProperty("firmware-fingerprint").GetProperty("hex").GetString();
        string? derivedFp = derivedDoc.RootElement.GetProperty("root").GetProperty("properties").GetProperty("firmware-fingerprint").GetProperty("hex").GetString();
        if (string.IsNullOrEmpty(mainFp) || mainFp != derivedFp)
            throw new Exception($"Derived board DTB firmware-fingerprint '{derivedFp}' must equal main board '{mainFp}' (I39).");
    }

    // Also verify Roslyn BoardTreeLoader loads a real DerivedBoard<IcsStm32H723ZgBoard>.
    var roslynDir = Directory.CreateTempSubdirectory("stm32h7-derived-roslyn-");
    try
    {
        string roslynManifest = Path.Combine(roslynDir.FullName, "module.json");
        string roslynDt = Path.Combine(roslynDir.FullName, "devicetree");
        string roslynDerived = Path.Combine(roslynDt, "derived");
        Directory.CreateDirectory(roslynDerived);
        File.Copy(boardManifest, roslynManifest);
        File.Copy(Path.Combine(Path.GetDirectoryName(boardManifest)!, "devicetree", "board.cs"),
            Path.Combine(roslynDt, "board.cs"));
        File.WriteAllText(Path.Combine(roslynDerived, "board_b.cs"), """
            using CSConfig.Hardware;
            using CSConfig.NuttX.Families;
            using ST.STM32.STM32H7;
            using ST.STM32.STM32H7.Host;

            namespace ICS.Boards;

            public sealed class IcsH723BoardB : DerivedBoard<IcsStm32H723ZgBoard>
            {
                public override string Name => "ics-stm32h723zg-b";
                public override IEnumerable<IDeviceNode> Devices
                {
                    get
                    {
                        var h7 = (PartSelection)Chip;
                        var clk = (Stm32H7ClockPlanAdapter)Clock;
                        return
                        [
                            Base.Device("uart0"),
                            Stm32H7Uart.Create("uart2", h7, clk, h7.USART3, h7.PB10, h7.PB11,
                                UartFamily.Line(9600, UartParity.Even), UartRx.Raw(),
                                txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq)
                        ];
                    }
                }
                public override Aliases Aliases => new() { ["debug"] = "uart0", ["modbus"] = "uart2" };
            }
            """);
        var loadedWithDerived = BoardTreeLoader.Load(roslynManifest, socManifest);
        if (loadedWithDerived.DerivedBoards.Count != 1 ||
            loadedWithDerived.DerivedBoards[0].Platform.BoardName != "ics-stm32h723zg-b")
            throw new Exception("Roslyn BoardTreeLoader did not load DerivedBoard<IcsStm32H723ZgBoard>.");
    }
    finally
    {
        roslynDir.Delete(true);
    }

    // Derived board exceeding device count capacity (3 UARTs > 2) must fail OSCFG_CONFIG_MISSING.
    ExpectActionError("derived exceeds UART device capacity",
        () => HardwareProfile.From(mainBoard, [(new OverDeviceBudgetDerivedBoard(), "devicetree/derived/over_dev.cs")]),
        "devicetree/derived/over_dev.cs:Devices OSCFG_CONFIG_MISSING:");

    // Derived board missing required main-board alias ("modbus") must fail OSCFG_CONFIG_MISSING.
    ExpectActionError("derived missing required alias",
        () => HardwareProfile.From(mainBoard, [(new MissingAliasDerivedBoard(), "devicetree/derived/no_alias.cs")]),
        "devicetree/derived/no_alias.cs:Aliases OSCFG_CONFIG_MISSING:");

    // Derived board declaring undeclared extra alias must fail OSCFG_CONFIG_MISSING.
    ExpectActionError("derived undeclared extra alias",
        () => HardwareProfile.From(mainBoard, [(new ExtraAliasDerivedBoard(), "devicetree/derived/extra_alias.cs")]),
        "devicetree/derived/extra_alias.cs:Aliases OSCFG_CONFIG_MISSING:");

    // Invalid alias characters (whitespace, '/') in MainBoard.Aliases and Firmware.OptionalAliases must fail OSCFG_TOPOLOGY.
    foreach (string badAlias in new[] { "foo bar", "foo/bar" })
    {
        ExpectActionError("main alias invalid chars: " + badAlias,
            () => HardwareProfile.From(new CustomH7Board(
                [Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())],
                new() { [badAlias] = "uart0" }, new() { Console = "uart0" })),
            ":Aliases OSCFG_TOPOLOGY:");
        ExpectActionError("optional alias invalid chars: " + badAlias,
            () => HardwareProfile.From(new InvalidOptionalAliasMainBoard(badAlias)),
            ":OptionalAliases OSCFG_TOPOLOGY:");
    }

    // OptionalAliases on main board: omitting optional alias passes, binding optional alias to matching family passes, mismatch fails.
    var optMain = new OptionalAliasMainBoard();
    HardwareProfile.From(optMain, [(new OptionalAliasOmittedDerivedBoard(), "devicetree/derived/opt_omitted.cs")]).Validate();
    HardwareProfile.From(optMain, [(new OptionalAliasBoundDerivedBoard(), "devicetree/derived/opt_bound.cs")]).Validate();
    ExpectActionError("derived optional alias wrong family",
        () => HardwareProfile.From(optMain, [(new OptionalAliasWrongFamilyDerivedBoard(), "devicetree/derived/opt_wrong_fam.cs")]),
        "devicetree/derived/opt_wrong_fam.cs:Aliases OSCFG_CONFIG_MISSING:");

    // Derived board using unincluded driver must fail OSCFG_CONFIG_MISSING.
    ExpectActionError("derived unincluded driver",
        () => HardwareProfile.From(mainBoard, [(new UnincludedDriverDerivedBoard(), "devicetree/derived/unincluded.cs")]),
        "devicetree/derived/unincluded.cs:uart1 OSCFG_CONFIG_MISSING:");

    // IRQ-only main board (no OS_DMA) paired with DMA-enabled derived board must fail OSCFG_CONFIG_MISSING citing OS_DMA / AlsoSupport.
    var irqOnlyMain = new IrqOnlyMainBoard();
    ExpectActionErrorAll("derived TransportMode.Dma without OS_DMA in main board",
        () => HardwareProfile.From(irqOnlyMain, [(new DmaEnabledDerivedBoard(), "devicetree/derived/dma_derived.cs")]),
        "OSCFG_CONFIG_MISSING:", "OS_DMA", "AlsoSupport");

    // Same IRQ-only main board with UartFamily.Support(..., txTransport: Dma, rxTransport: Dma) in AlsoSupport must succeed and require OS_DMA.
    var irqMainWithDmaSupport = new IrqMainWithDmaSupportBoard();
    var dmaSupportProfile = HardwareProfile.From(
        irqMainWithDmaSupport,
        [(new DmaEnabledDerivedWithSupportBoard(), "devicetree/derived/dma_derived.cs")]);
    if (!dmaSupportProfile.RequiresDma ||
        !dmaSupportProfile.ConfigRequirements.Any(r => r.Symbol == "OS_DMA" && r.Required))
    {
        throw new Exception("IRQ-only main board with UartFamily.Support(txTransport: Dma, rxTransport: Dma) must require OS_DMA.");
    }

    // Derived board with mismatched Chip must fail OSCFG_TOPOLOGY.
    ExpectActionErrorAll("derived mismatched chip",
        () => HardwareProfile.From(mainBoard, [(new MismatchedChipDerivedBoard(), "devicetree/derived/wrong_chip.cs")]),
        "devicetree/derived/wrong_chip.cs:Chip OSCFG_TOPOLOGY:", "chip");

    // 1B-5: AlsoSupport-only driver (0 main instances) validates DerivedBoard ConfigSchema & CArray.MaxCount.
    var alsoSchemaMain = new AlsoSchemaMainBoard();
    HardwareProfile.From(alsoSchemaMain, [(new AlsoSchemaValidDerivedBoard(), "devicetree/derived/also_ok.cs")]).Validate();
    ExpectActionError("derived AlsoSupport-only mismatched ConfigSchema field",
        () => HardwareProfile.From(alsoSchemaMain, [(new AlsoSchemaMismatchFieldDerivedBoard(), "devicetree/derived/also_bad_field.cs")]),
        "derived.cs:uart_also OSCFG_CONFIG_MISSING:");
    ExpectActionError("derived AlsoSupport-only CArray exceeding max_count",
        () => HardwareProfile.From(alsoSchemaMain, [(new AlsoSchemaOverMaxCountDerivedBoard(), "devicetree/derived/also_over_arr.cs")]),
        "derived.cs:uart_also OSCFG_CONFIG_MISSING:");
    ExpectActionError("derived mismatched FamilyConfig schema",
        () => HardwareProfile.From(alsoSchemaMain, [(new AlsoSchemaBadFamilyDerivedBoard(), "devicetree/derived/also_bad_fam.cs")]),
        "derived.cs:uart_also OSCFG_CONFIG_MISSING:");
    ExpectActionError("derived mismatched Resource Config schema",
        () => HardwareProfile.From(alsoSchemaMain, [(new AlsoSchemaBadResourceDerivedBoard(), "devicetree/derived/also_bad_res.cs")]),
        "derived.cs:uart_also OSCFG_CONFIG_MISSING:");

    // §8.1 Tests 5 & 7 via real Roslyn BoardTreeLoader
    RunRoslynTest5HostValidation(boardManifest, socManifest);
    RunRoslynTest7DerivedBoardMatching(boardManifest, socManifest);

    Console.WriteLine("STM32H7 graph: conflicts rejected, DMA stream reuse allowed, derived capacity/inclusion/OS_DMA/chip pass & fail, and Roslyn §8.1 Tests 5 & 7 verified.");
}
finally
{
    output.Delete(recursive: true);
}

static void ExpectError(string label, BoardDefinition board, string expectedCategory) =>
    ExpectActionError(label, () => HardwareProfile.From(board), expectedCategory);

static void ExpectActionError(string label, Action action, string expectedCategory) =>
    ExpectActionErrorAll(label, action, expectedCategory);

static void ExpectActionErrorAll(string label, Action action, params string[] expectedSubstrings)
{
    try
    {
        action();
    }
    catch (InvalidDataException ex) when (expectedSubstrings.All(s => ex.Message.Contains(s, StringComparison.Ordinal)))
    {
        return;
    }
    catch (InvalidDataException ex)
    {
        throw new Exception(
            $"Expected [{string.Join(", ", expectedSubstrings)}] for '{label}', but got: {ex.Message}");
    }
    throw new Exception($"Expected [{string.Join(", ", expectedSubstrings)}] for '{label}', but validation succeeded.");
}

static void RunRoslynTest5HostValidation(string boardManifestTemplate, string socManifest)
{
    static string MakeBoardCs(
        string devicesBody,
        string chipExpr = "STM32H723ZGT6.Chip",
        string clockExpr = """
            Stm32H7Clock.From(new H723ClockPlan
            {
                HseCrystalHz = 8_000_000,
                Pll1Source = Pll1ClockSource.HseCrystal,
                Pll1M = 4, Pll1N = 275, Pll1P = 1,
                SystemSource = SystemClockSource.Pll1P,
                CpuDivider = 1, AhbDivider = 2,
                Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
            })
            """,
        string aliasesExpr = """new() { ["debug"] = "uart0" }""",
        string chosenExpr = """new() { Console = "uart0" }""",
        string firmwareExpr = """new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) }""",
        string extraTypes = "",
        string? devicesExpr = null)
    {
        string devicesBlock = devicesExpr is not null
            ? $"return {devicesExpr};"
            : $$"""
                    var h7 = H723;
                    var clk = (Stm32H7ClockPlanAdapter)Clock;
                    return
                    [
                        {{devicesBody}}
                    ];
                """;
        return $$"""
        using System;
        using System.Collections.Generic;
        using CSConfig.Hardware;
        using CSConfig.NuttX.Families;
        using ST.STM32.STM32H7;
        using ST.STM32.STM32H7.Host;
        using ST.STM32.STM32H7.STM32H723;

        namespace ICS.Boards;

        {{extraTypes}}

        public sealed class Test5Board : BoardDefinition
        {
            private static readonly PartSelection H723 = {{chipExpr}};
            public override string Name => "test5-board";
            public override IChip Chip => H723;
            public override IClockPlan Clock => {{clockExpr}};
            public override IEnumerable<IDeviceNode> Devices
            {
                get
                {
                    {{devicesBlock}}
                }
            }
            public override Aliases Aliases => {{aliasesExpr}};
            public override Chosen Chosen => {{chosenExpr}};
            public override FirmwareDecl Firmware => {{firmwareExpr}};
        }
        """;
    }

    const string DefaultUart0 = """
        Stm32H7Uart.Create("uart0", h7, clk, h7.USART1, h7.PA9, h7.PA10,
            UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq)
        """;

    // 5.1 Unbonded pin (LQFP100 VGT6 PG11)
    ExpectRoslynBoardError("5.1 unbonded pin VGT6.PG11", boardManifestTemplate, socManifest,
        new() { ["devicetree/board.cs"] = MakeBoardCs(
            chipExpr: "STM32H723VGT6.Chip",
            devicesBody: """
                Stm32H7Uart.Create("uart0", h7, clk, h7.USART10, h7.PE3, h7.PG11,
                    UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq)
                """) },
        "devicetree/board.cs", "Devices", "OSCFG_PIN_CONFLICT", "PG11");

    // 5.2 Swapped AF (PA10/PA9 on USART1)
    ExpectRoslynBoardError("5.2 swapped AF PA10/PA9", boardManifestTemplate, socManifest,
        new() { ["devicetree/board.cs"] = MakeBoardCs(
            devicesBody: """
                Stm32H7Uart.Create("uart0", h7, clk, h7.USART1, h7.PA10, h7.PA9,
                    UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq)
                """) },
        "devicetree/board.cs", "Devices", "OSCFG_PIN_CONFLICT");

    // 5.3a Duplicate pin PA10
    ExpectRoslynBoardError("5.3a duplicate pin PA10", boardManifestTemplate, socManifest,
        new() { ["devicetree/board.cs"] = MakeBoardCs(
            devicesBody: """
                Stm32H7Uart.Create("uart0", h7, clk, h7.USART1, h7.PA9, h7.PA10, UartFamily.Line(115200), UartRx.Raw()),
                Stm32H7Uart.Create("uart1", h7, clk, h7.USART2, h7.PA10, h7.PA3, UartFamily.Line(115200), UartRx.Raw())
                """) },
        "devicetree/board.cs", "Devices", "OSCFG_PIN_CONFLICT", "PA10");

    // 5.3b Tx == Rx
    ExpectRoslynBoardError("5.3b Tx == Rx", boardManifestTemplate, socManifest,
        new() { ["devicetree/board.cs"] = MakeBoardCs(
            devicesBody: """
                Stm32H7Uart.Create("uart0", h7, clk, h7.USART1, h7.PA9, h7.PA9, UartFamily.Line(115200), UartRx.Raw())
                """) },
        "devicetree/board.cs", "Devices", "OSCFG_PIN_CONFLICT", "PA9");

    // 5.4 Out-of-range PLL/VCO
    ExpectRoslynBoardError("5.4 out-of-range PLL/VCO", boardManifestTemplate, socManifest,
        new() { ["devicetree/board.cs"] = MakeBoardCs(
            devicesBody: DefaultUart0,
            clockExpr: """
                Stm32H7Clock.From(new H723ClockPlan
                {
                    HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
                    Pll1M = 4, Pll1N = 500, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
                    CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
                })
                """) },
        "devicetree/board.cs", "Clock", "OSCFG_CLOCK_CONFLICT");

    // 5.5a Zero divider Pll1M = 0 (must not throw DivideByZeroException)
    ExpectRoslynBoardError("5.5a zero divider Pll1M=0", boardManifestTemplate, socManifest,
        new() { ["devicetree/board.cs"] = MakeBoardCs(
            devicesBody: DefaultUart0,
            clockExpr: """
                Stm32H7Clock.From(new H723ClockPlan
                {
                    HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
                    Pll1M = 0, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
                    CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
                })
                """) },
        "devicetree/board.cs", "Clock", "OSCFG_CLOCK_CONFLICT");

    // 5.5b Zero divider CpuDivider = 0 (must not throw DivideByZeroException)
    ExpectRoslynBoardError("5.5b zero divider CpuDivider=0", boardManifestTemplate, socManifest,
        new() { ["devicetree/board.cs"] = MakeBoardCs(
            devicesBody: DefaultUart0,
            clockExpr: """
                Stm32H7Clock.From(new H723ClockPlan
                {
                    HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
                    Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
                    CpuDivider = 0, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
                })
                """) },
        "devicetree/board.cs", "Clock", "OSCFG_CLOCK_CONFLICT");

    // 5.6 Baudrate error > 2%
    ExpectRoslynBoardError("5.6 baudrate error > 2%", boardManifestTemplate, socManifest,
        new() { ["devicetree/board.cs"] = MakeBoardCs(
            devicesBody: """
                Stm32H7Uart.Create("uart0", h7, clk, h7.USART2, h7.PD5, h7.PA3,
                    UartFamily.Line(8_300_000), UartRx.Raw(), txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq)
                """) },
        "devicetree/board.cs", "Devices", "OSCFG_CLOCK_CONFLICT", "2%");

    // 5.7a NVIC priority < 8
    ExpectRoslynBoardError("5.7a NVIC priority < 8", boardManifestTemplate, socManifest,
        new() { ["devicetree/board.cs"] = MakeBoardCs(
            devicesBody: """
                Stm32H7Uart.Create("uart0", h7, clk, h7.USART1, h7.PA9, h7.PA10,
                    UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq, nvic: new UartNvic(Uart: 7))
                """) },
        "devicetree/board.cs", "Devices", "OSCFG_CLOCK_CONFLICT", "8..15");

    // 5.7b NVIC priority > 15
    ExpectRoslynBoardError("5.7b NVIC priority > 15", boardManifestTemplate, socManifest,
        new() { ["devicetree/board.cs"] = MakeBoardCs(
            devicesBody: """
                Stm32H7Uart.Create("uart0", h7, clk, h7.USART1, h7.PA9, h7.PA10,
                    UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma,
                    rxDma: h7.DMA1.Stream0, txDma: h7.DMA1.Stream1, nvic: new UartNvic(RxDma: 16))
                """) },
        "devicetree/board.cs", "Devices", "OSCFG_CLOCK_CONFLICT", "8..15");

    // 5.8a Shared RCC mux conflict Usart16910
    ExpectRoslynBoardError("5.8a shared RCC mux Usart16910", boardManifestTemplate, socManifest,
        new() { ["devicetree/board.cs"] = MakeBoardCs(
            devicesBody: """
                Stm32H7Uart.Create("uart0", h7, clk, h7.USART1, h7.PA9, h7.PA10,
                    UartFamily.Line(115200), UartRx.Raw(), kernelSource: UartClockSource.Pclk2),
                Stm32H7Uart.Create("uart1", h7, clk, h7.USART6, h7.PC6, h7.PC7,
                    UartFamily.Line(115200), UartRx.Raw(), kernelSource: UartClockSource.Hsi)
                """) },
        "devicetree/board.cs", "Devices", "OSCFG_CLOCK_CONFLICT", "Usart16910");

    // 5.8b Shared RCC mux conflict Usart234578
    ExpectRoslynBoardError("5.8b shared RCC mux Usart234578", boardManifestTemplate, socManifest,
        new() { ["devicetree/board.cs"] = MakeBoardCs(
            devicesBody: """
                Stm32H7Uart.Create("uart0", h7, clk, h7.USART2, h7.PD5, h7.PA3,
                    UartFamily.Line(115200), UartRx.Raw(), kernelSource: UartClockSource.Pclk1),
                Stm32H7Uart.Create("uart1", h7, clk, h7.USART3, h7.PB10, h7.PB11,
                    UartFamily.Line(115200), UartRx.Raw(), kernelSource: UartClockSource.Hsi)
                """) },
        "devicetree/board.cs", "Devices", "OSCFG_CLOCK_CONFLICT", "Usart234578");

    // 5.9 IRQ ResourceKey conflict
    ExpectRoslynBoardError("5.9 IRQ ResourceKey conflict", boardManifestTemplate, socManifest,
        new() { ["devicetree/board.cs"] = MakeBoardCs(
            extraTypes: """
                internal sealed class IrqCollisionDevice(string name, int irqn) : IDeviceNode
                {
                    private static readonly DriverRef FakeDrv = Stm32H7UartNode.DriverRef;
                    public string Name => name;
                    public IDeviceNode? Parent => null;
                    public FamilyRef Family => UartFamily.Ref;
                    public DriverRef Driver => FakeDrv;
                    public SourceRef Source => new("devicetree/board.cs", nameof(BoardDefinition.Devices));
                    public InitLevel Level => InitLevel.Bus;
                    public IEnumerable<ResourceUse> Resources =>
                    [
                        new ResourceUse(
                            Stm32H7Providers.Irq,
                            new CStruct(Stm32H7Providers.Irq.ConfigType,
                            [
                                new CField("irqn", new CInt((ulong)irqn, CIntKind.I32)),
                                new CField("priority", new CInt(8, CIntKind.U8))
                            ]),
                            [new ResourceKey("irq", $"IRQ:{irqn}")])
                    ];
                    public CValue HwConfig => CNull.Value;
                    public CValue FamilyConfig => CNull.Value;
                    public IEnumerable<StorageRequest> Storage => [];
                    public void Validate(ValidationContext ctx) { }
                }
                """,
            devicesBody: """
                Stm32H7Uart.Create("uart0", h7, clk, h7.USART1, h7.PA9, h7.PA10, UartFamily.Line(115200), UartRx.Raw()),
                new IrqCollisionDevice("irq_dup", 37)
                """) },
        "devicetree/board.cs", "Devices", "OSCFG_CLOCK_CONFLICT", "IRQ:37");

    // 5.10a Duplicate DMA1.Stream0
    ExpectRoslynBoardError("5.10a duplicate DMA stream", boardManifestTemplate, socManifest,
        new() { ["devicetree/board.cs"] = MakeBoardCs(
            devicesBody: """
                Stm32H7Uart.Create("uart0", h7, clk, h7.USART1, h7.PA9, h7.PA10, UartFamily.Line(115200), UartRx.Raw(),
                    txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, rxDma: h7.DMA1.Stream0, txDma: h7.DMA1.Stream1),
                Stm32H7Uart.Create("uart1", h7, clk, h7.USART2, h7.PD5, h7.PA3, UartFamily.Line(115200), UartRx.Raw(),
                    txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, rxDma: h7.DMA1.Stream2, txDma: h7.DMA1.Stream0)
                """) },
        "devicetree/board.cs", "Devices", "OSCFG_DMA_EXHAUSTED", "DMA1.S0");

    // 5.10b RxDma == TxDma
    ExpectRoslynBoardError("5.10b RxDma == TxDma", boardManifestTemplate, socManifest,
        new() { ["devicetree/board.cs"] = MakeBoardCs(
            devicesBody: """
                Stm32H7Uart.Create("uart0", h7, clk, h7.USART1, h7.PA9, h7.PA10, UartFamily.Line(115200), UartRx.Raw(),
                    txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, rxDma: h7.DMA1.Stream0, txDma: h7.DMA1.Stream0)
                """) },
        "devicetree/board.cs", "Devices", "OSCFG_DMA_EXHAUSTED");

    // 5.10c 8 full-duplex DMA UARTs (16 streams) + 9th UART colliding
    ExpectRoslynBoardError("5.10c 16 DMA streams exhausted + 9th UART", boardManifestTemplate, socManifest,
        new() { ["devicetree/board.cs"] = MakeBoardCs(
            devicesBody: """
                Stm32H7Uart.Create("uart0", h7, clk, h7.USART1, h7.PA9, h7.PA10, UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, rxDma: h7.DMA1.Stream0, txDma: h7.DMA1.Stream1),
                Stm32H7Uart.Create("uart1", h7, clk, h7.USART2, h7.PD5, h7.PA3, UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, rxDma: h7.DMA1.Stream2, txDma: h7.DMA1.Stream3),
                Stm32H7Uart.Create("uart2", h7, clk, h7.USART3, h7.PB10, h7.PB11, UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, rxDma: h7.DMA1.Stream4, txDma: h7.DMA1.Stream5),
                Stm32H7Uart.Create("uart3", h7, clk, h7.UART4, h7.PD1, h7.PD0, UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, rxDma: h7.DMA1.Stream6, txDma: h7.DMA1.Stream7),
                Stm32H7Uart.Create("uart4", h7, clk, h7.UART5, h7.PC12, h7.PD2, UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, rxDma: h7.DMA2.Stream0, txDma: h7.DMA2.Stream1),
                Stm32H7Uart.Create("uart5", h7, clk, h7.USART6, h7.PC6, h7.PC7, UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, rxDma: h7.DMA2.Stream2, txDma: h7.DMA2.Stream3),
                Stm32H7Uart.Create("uart6", h7, clk, h7.UART7, h7.PE8, h7.PE7, UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, rxDma: h7.DMA2.Stream4, txDma: h7.DMA2.Stream5),
                Stm32H7Uart.Create("uart7", h7, clk, h7.UART8, h7.PE1, h7.PE0, UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, rxDma: h7.DMA2.Stream6, txDma: h7.DMA2.Stream7),
                Stm32H7Uart.Create("uart8", h7, clk, h7.UART9, h7.PD15, h7.PD14, UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, rxDma: h7.DMA1.Stream0, txDma: h7.DMA1.Stream1)
                """) },
        "devicetree/board.cs", "Devices", "OSCFG_DMA_EXHAUSTED");

    // 5.11a ADR-005 TransportMode.Dma without any bound DMA stream
    ExpectRoslynBoardError("5.11a TransportMode.Dma without streams", boardManifestTemplate, socManifest,
        new() { ["devicetree/board.cs"] = MakeBoardCs(
            devicesBody: """
                Stm32H7Uart.Create("uart0", h7, clk, h7.USART1, h7.PA9, h7.PA10,
                    UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, rxDma: null, txDma: null)
                """) },
        "devicetree/board.cs", "Devices", "OSCFG_DMA_DOMAIN");

    // 5.11b ADR-005 unsupported DMA master ID against DriverRef.SupportedMasterMask
    ExpectRoslynBoardError("5.11b unsupported DMA master ID", boardManifestTemplate, socManifest,
        new() { ["devicetree/board.cs"] = MakeBoardCs(
            extraTypes: """
                internal sealed class BadMasterUartNode(IChip chip)
                    : UartNodeBase("uart0", UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Irq, rxTransport: TransportMode.Dma, source: new SourceRef("devicetree/board.cs", nameof(BoardDefinition.Devices)))
                {
                    public override DriverRef Driver => Stm32H7UartNode.DriverRef;
                    public override IEnumerable<ResourceUse> Resources => [];
                    public override CValue HwConfig => CNull.Value;
                    protected override IChip? Chip => chip;
                    protected override uint? RxDmaMasterId => 4u; // BDMA not in SupportedMasterMask
                }
                """,
            devicesBody: """new BadMasterUartNode(h7)""") },
        "devicetree/board.cs", "Devices", "OSCFG_DMA_DOMAIN", "SupportedMasterMask");

    // 5.11c ADR-005 DMA-only driver used in Irq mode
    ExpectRoslynBoardError("5.11c DMA-only driver used in Irq mode", boardManifestTemplate, socManifest,
        new() { ["devicetree/board.cs"] = MakeBoardCs(
            extraTypes: """
                internal sealed class DmaOnlyUartNode(string name)
                    : UartNodeBase(name, UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq, source: new SourceRef("devicetree/board.cs", nameof(BoardDefinition.Devices)))
                {
                    private static readonly DriverRef DmaOnlyDrv = new(
                        "dma_only_drv", "test,dma-only-uart", "<dma_only.h>", "DMA_ONLY_UART", UartFamily.Ref,
                        SupportsPoll: false, SupportsIrq: false, SupportsDma: true);
                    public override DriverRef Driver => DmaOnlyDrv;
                    public override IEnumerable<ResourceUse> Resources => [];
                    public override CValue HwConfig => CNull.Value;
                }
                """,
            devicesBody: """new DmaOnlyUartNode("uart0")""") },
        "devicetree/board.cs", "Devices", "OSCFG_CONFIG_MISSING", "SupportsIrq=false");

    // 5.11c-poll ADR-005 SupportsPoll=false driver used with TransportMode.Poll
    ExpectRoslynBoardError("5.11c-poll SupportsPoll=false driver used in Poll mode", boardManifestTemplate, socManifest,
        new() { ["devicetree/board.cs"] = MakeBoardCs(
            extraTypes: """
                internal sealed class NoPollUartNode(string name)
                    : UartNodeBase(name, UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Poll, rxTransport: TransportMode.Poll, source: new SourceRef("devicetree/board.cs", nameof(BoardDefinition.Devices)))
                {
                    private static readonly DriverRef NoPollDrv = new(
                        "no_poll_drv", "test,no-poll-uart", "<no_poll.h>", "NO_POLL_UART", UartFamily.Ref,
                        SupportsPoll: false, SupportsIrq: true, SupportsDma: true);
                    public override DriverRef Driver => NoPollDrv;
                    public override IEnumerable<ResourceUse> Resources => [];
                    public override CValue HwConfig => CNull.Value;
                }
                """,
            devicesBody: """new NoPollUartNode("uart0")""") },
        "devicetree/board.cs", "Devices", "OSCFG_CONFIG_MISSING", "SupportsPoll=false");

    // 5.11d ADR-005 Firmware.AlsoSupport requesting DMA on SupportsDma=false driver emits normalized relative path
    ExpectRoslynBoardError("5.11d AlsoSupport SupportsDma=false normalized relative path", boardManifestTemplate, socManifest,
        new() { ["devicetree/board.cs"] = MakeBoardCs(
            extraTypes: """
                internal static class CpuOnlyContracts
                {
                    public static readonly DriverRef Drv = new(
                        "cpu_only_drv", "test,cpu-only-uart", "<cpu_only.h>", "CPU_ONLY_UART", UartFamily.Ref,
                        SupportsPoll: true, SupportsIrq: true, SupportsDma: false);
                }
                """,
            devicesBody: DefaultUart0,
            firmwareExpr: """
                new()
                {
                    Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
                    AlsoSupport = [UartFamily.Support(CpuOnlyContracts.Drv, maxDevices: 1, txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma)]
                }
                """) },
        "devicetree/board.cs", "Firmware", "OSCFG_CONFIG_MISSING", "SupportsDma=false");

    // 5.11e ADR-005 Firmware.AlsoSupport requesting TransportMode.Poll on SupportsPoll=false driver fails OSCFG_CONFIG_MISSING
    ExpectRoslynBoardError("5.11e AlsoSupport SupportsPoll=false normalized relative path", boardManifestTemplate, socManifest,
        new() { ["devicetree/board.cs"] = MakeBoardCs(
            extraTypes: """
                internal static class NoPollAlsoContracts
                {
                    public static readonly DriverRef Drv = new(
                        "no_poll_also_drv", "test,no-poll-uart", "<no_poll.h>", "NO_POLL_UART", UartFamily.Ref,
                        SupportsPoll: false, SupportsIrq: true, SupportsDma: false);
                }
                """,
            devicesBody: DefaultUart0,
            firmwareExpr: """
                new()
                {
                    Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
                    AlsoSupport = [UartFamily.Support(NoPollAlsoContracts.Drv, maxDevices: 1, txTransport: TransportMode.Poll, rxTransport: TransportMode.Irq)]
                }
                """) },
        "devicetree/board.cs", "Firmware", "OSCFG_CONFIG_MISSING", "SupportsPoll=false");

    // 5.12 DTB size > Firmware.Dtb.Size
    ExpectRoslynBoardError("5.12 DTB exceeds Firmware.Dtb.Size", boardManifestTemplate, socManifest,
        new() { ["devicetree/board.cs"] = MakeBoardCs(
            devicesBody: DefaultUart0,
            firmwareExpr: """new() { Dtb = DtbPartition.Flash(0x080E0000, 256) }""") },
        "devicetree/board.cs", "Firmware", "OSCFG_CONFIG_MISSING", "256");

    // 5.13a Cyclic parent
    ExpectRoslynBoardError("5.13a cyclic parent", boardManifestTemplate, socManifest,
        new() { ["devicetree/board.cs"] = MakeBoardCs(
            devicesBody: "",
            extraTypes: """
                internal sealed class MutableTopoNode(string name, InitLevel level = InitLevel.Bus) : IDeviceNode
                {
                    public static IDeviceNode[] MakeCycle()
                    {
                        var a = new MutableTopoNode("uart0");
                        var b = new MutableTopoNode("uart1");
                        a.MutableParent = b;
                        b.MutableParent = a;
                        return [a, b];
                    }
                    public IDeviceNode? MutableParent { get; set; }
                    public string Name => name;
                    public IDeviceNode? Parent => MutableParent;
                    public FamilyRef Family => UartFamily.Ref;
                    public DriverRef Driver => Stm32H7UartNode.DriverRef;
                    public SourceRef Source => new("devicetree/board.cs", nameof(BoardDefinition.Devices));
                    public InitLevel Level => level;
                    public IEnumerable<ResourceUse> Resources => [];
                    public CValue HwConfig => CNull.Value;
                    public CValue FamilyConfig => CNull.Value;
                    public IEnumerable<StorageRequest> Storage => [];
                    public void Validate(ValidationContext ctx) { }
                }
                """,
            devicesExpr: "MutableTopoNode.MakeCycle()") },
        "devicetree/board.cs", "Devices", "OSCFG_TOPOLOGY", "Cyclic");

    // 5.13b Missing parent
    ExpectRoslynBoardError("5.13b missing parent", boardManifestTemplate, socManifest,
        new() { ["devicetree/board.cs"] = MakeBoardCs(
            extraTypes: """
                internal sealed class MissingParentNode(string name, IDeviceNode? parent) : IDeviceNode
                {
                    public string Name => name;
                    public IDeviceNode? Parent => parent;
                    public FamilyRef Family => UartFamily.Ref;
                    public DriverRef Driver => Stm32H7UartNode.DriverRef;
                    public SourceRef Source => new("devicetree/board.cs", nameof(BoardDefinition.Devices));
                    public InitLevel Level => InitLevel.Bus;
                    public IEnumerable<ResourceUse> Resources => [];
                    public CValue HwConfig => CNull.Value;
                    public CValue FamilyConfig => CNull.Value;
                    public IEnumerable<StorageRequest> Storage => [];
                    public void Validate(ValidationContext ctx) { }
                }
                """,
            devicesBody: """new MissingParentNode("uart0", new MissingParentNode("unattached", null))""") },
        "devicetree/board.cs", "Devices", "OSCFG_TOPOLOGY", "unattached");

    // 5.13c InitLevel inversion (parent Bus=30, child SocInfra=20)
    ExpectRoslynBoardError("5.13c InitLevel inversion", boardManifestTemplate, socManifest,
        new() { ["devicetree/board.cs"] = MakeBoardCs(
            devicesBody: "",
            extraTypes: """
                internal sealed class LevelNode(string name, InitLevel level, IDeviceNode? parent) : IDeviceNode
                {
                    public static IDeviceNode[] MakeInverted()
                    {
                        var p = new LevelNode("uart0", InitLevel.Bus, null);
                        var c = new LevelNode("uart1", InitLevel.SocInfra, p);
                        return [p, c];
                    }
                    public string Name => name;
                    public IDeviceNode? Parent => parent;
                    public FamilyRef Family => UartFamily.Ref;
                    public DriverRef Driver => Stm32H7UartNode.DriverRef;
                    public SourceRef Source => new("devicetree/board.cs", nameof(BoardDefinition.Devices));
                    public InitLevel Level => level;
                    public IEnumerable<ResourceUse> Resources => [];
                    public CValue HwConfig => CNull.Value;
                    public CValue FamilyConfig => CNull.Value;
                    public IEnumerable<StorageRequest> Storage => [];
                    public void Validate(ValidationContext ctx) { }
                }
                """,
            devicesExpr: "LevelNode.MakeInverted()") },
        "devicetree/board.cs", "Devices", "OSCFG_TOPOLOGY", "InitLevel");

    // 5.13d Unknown IProviderNode not in Chip.Providers
    ExpectRoslynBoardError("5.13d unknown IProviderNode", boardManifestTemplate, socManifest,
        new() { ["devicetree/board.cs"] = MakeBoardCs(
            extraTypes: """
                internal sealed record RogueProvider(string Symbol, string Header, ResourceKind Kind) : IProviderNode;
                internal sealed class RogueProviderDevice(string name) : IDeviceNode
                {
                    private static readonly IProviderNode Rogue = new RogueProvider("rogue_prov", "<rogue.h>", ResourceKind.Clock);
                    public string Name => name;
                    public IDeviceNode? Parent => null;
                    public FamilyRef Family => UartFamily.Ref;
                    public DriverRef Driver => Stm32H7UartNode.DriverRef;
                    public SourceRef Source => new("devicetree/board.cs", nameof(BoardDefinition.Devices));
                    public InitLevel Level => InitLevel.Bus;
                    public IEnumerable<ResourceUse> Resources => [new ResourceUse(Rogue, CNull.Value, [])];
                    public CValue HwConfig => CNull.Value;
                    public CValue FamilyConfig => CNull.Value;
                    public IEnumerable<StorageRequest> Storage => [];
                    public void Validate(ValidationContext ctx) { }
                }
                """,
            devicesBody: """new RogueProviderDevice("uart0")""") },
        "devicetree/board.cs", "Devices", "OSCFG_TOPOLOGY", "rogue_prov");

    // 5.13e Custom deviceTreeAuthor = devicetree/lab.cs
    ExpectRoslynBoardAuthorError("5.13e custom deviceTreeAuthor devicetree/lab.cs", boardManifestTemplate, socManifest,
        new() { ["devicetree/lab.cs"] = MakeBoardCs(
            devicesBody: DefaultUart0,
            aliasesExpr: """new() { ["debug"] = "missing_lab_uart" }""") },
        "devicetree/lab.cs", "Aliases", "OSCFG_TOPOLOGY",
        authorRelPath: "devicetree/lab.cs");

    // 5.13f Base.Device("missing") in derived board
    ExpectRoslynBoardError("5.13f Base.Device missing", boardManifestTemplate, socManifest,
        new()
        {
            ["devicetree/board.cs"] = MakeBoardCs(devicesBody: DefaultUart0),
            ["devicetree/derived/bad_dev.cs"] = """
                using System.Collections.Generic;
                using CSConfig.Hardware;

                namespace ICS.Boards;

                public sealed class BadDeviceDerived : DerivedBoard<Test5Board>
                {
                    public override string Name => "bad-dev-derived";
                    public override IEnumerable<IDeviceNode> Devices => [Base.Device("missing_dev")];
                }
                """
        },
        "devicetree/derived/bad_dev.cs", "Devices", "OSCFG_TOPOLOGY", "missing_dev");
}

static void RunRoslynTest7DerivedBoardMatching(string boardManifestTemplate, string socManifest)
{
    string mainCs = """
        using System.Collections.Generic;
        using CSConfig.Hardware;
        using CSConfig.NuttX.Families;
        using ST.STM32.STM32H7;
        using ST.STM32.STM32H7.Host;
        using ST.STM32.STM32H7.STM32H723;

        namespace ICS.Boards;

        public static class Test7Contracts
        {
            public static readonly FamilyRef SpiFamily = new(
                "spi", "OS_SPI",
                new CType("os_spi_dev", "<nuttx/typed/spi.h>"),
                new CType("os_spi_cfg_t", "<nuttx/typed/spi.h>"),
                "<nuttx/typed/spi.h>", "<nuttx/typed/spi.h>");

            public static readonly DriverRef IncludedSpiDriver = new(
                "test_spi_driver", "test,spi-v1", "<test_spi.h>", "TEST_SPI", SpiFamily);

            public static readonly DriverRef UnlistedUartDriver = new(
                "other_uart_driver", "other,uart-v1", "<other_uart.h>", "OTHER_UART", UartFamily.Ref);
        }

        public sealed class TestSpiNode(string name, string sourceFile, string sourceMember) : IDeviceNode
        {
            public string Name => name;
            public IDeviceNode? Parent => null;
            public FamilyRef Family => Test7Contracts.SpiFamily;
            public DriverRef Driver => Test7Contracts.IncludedSpiDriver;
            public SourceRef Source => new(sourceFile, sourceMember);
            public InitLevel Level => InitLevel.Bus;
            public IEnumerable<ResourceUse> Resources => [];
            public CValue HwConfig => CNull.Value;
            public CValue FamilyConfig => CNull.Value;
            public IEnumerable<StorageRequest> Storage => [];
            public void Validate(ValidationContext ctx) { }
        }

        public sealed class UnlistedUartNode(string name, string sourceFile, string sourceMember)
            : UartNodeBase(name, UartFamily.Line(115200), UartRx.Raw(), source: new SourceRef(sourceFile, sourceMember))
        {
            public override DriverRef Driver => Test7Contracts.UnlistedUartDriver;
            public override IEnumerable<ResourceUse> Resources => [];
            public override CValue HwConfig => CNull.Value;
        }

        public sealed class Test7MainBoard : BoardDefinition
        {
            private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
            private static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
            {
                HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
                Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
                CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
            });

            public override string Name => "test7-main";
            public override IChip Chip => H723;
            public override IClockPlan Clock => Clk;
            public override IEnumerable<IDeviceNode> Devices =>
            [
                Stm32H7Uart.Create("uart0", H723, Clk, H723.USART1, H723.PA9, H723.PA10,
                    UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq),
                Stm32H7Uart.Create("uart1", H723, Clk, H723.USART2, H723.PD5, H723.PA3,
                    UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq)
            ];
            public override Aliases Aliases => new() { ["debug"] = "uart0", ["modbus"] = "uart1" };
            public override Chosen Chosen => new() { Console = "uart0" };
            public override FirmwareDecl Firmware => new()
            {
                Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
                AlsoSupport = [new DriverSupport(Test7Contracts.IncludedSpiDriver, MaxDevices: 1)],
                OptionalAliases = [("aux", UartFamily.Ref)],
                Capacity = [UartFamily.Max(devices: 2)]
            };
        }
        """;

    // 7.0 Positive match + identical firmwareFingerprint
    {
        var profile = LoadRoslynBoard(boardManifestTemplate, socManifest, new()
        {
            ["devicetree/board.cs"] = mainCs,
            ["devicetree/derived/board_b.cs"] = """
                using System.Collections.Generic;
                using CSConfig.Hardware;
                using CSConfig.NuttX.Families;
                using ST.STM32.STM32H7;
                using ST.STM32.STM32H7.Host;

                namespace ICS.Boards;

                public sealed class Test7BoardB : DerivedBoard<Test7MainBoard>
                {
                    public override string Name => "test7-board-b";
                    public override IEnumerable<IDeviceNode> Devices
                    {
                        get
                        {
                            var h7 = (PartSelection)Chip;
                            var clk = (Stm32H7ClockPlanAdapter)Clock;
                            return
                            [
                                Base.Device("uart0"),
                                Stm32H7Uart.Create("uart2", h7, clk, h7.USART3, h7.PB10, h7.PB11,
                                    UartFamily.Line(9600, UartParity.Even), UartRx.Raw(), txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq)
                            ];
                        }
                    }
                    public override Aliases Aliases => new() { ["debug"] = "uart2", ["modbus"] = "uart0" };
                }
                """
        });
        var artOut = Directory.CreateTempSubdirectory("test7-pos-");
        try
        {
            PlatformArtifacts.Write(artOut.FullName, profile);
            string gen = Path.Combine(artOut.FullName, "generated", "typed");
            using var mainDoc = System.Text.Json.JsonDocument.Parse(FdtDecoder.DecodeToJson(File.ReadAllBytes(Path.Combine(gen, "board.dtb"))));
            using var bDoc = System.Text.Json.JsonDocument.Parse(FdtDecoder.DecodeToJson(File.ReadAllBytes(Path.Combine(gen, "test7-board-b.dtb"))));
            string? mainFp = mainDoc.RootElement.GetProperty("root").GetProperty("properties").GetProperty("firmware-fingerprint").GetProperty("hex").GetString();
            string? bFp = bDoc.RootElement.GetProperty("root").GetProperty("properties").GetProperty("firmware-fingerprint").GetProperty("hex").GetString();
            if (string.IsNullOrEmpty(mainFp) || mainFp != bFp)
                throw new Exception($"Test 7.0: derived firmware-fingerprint '{bFp}' != main '{mainFp}'.");
        }
        finally
        {
            artOut.Delete(true);
        }
    }

    // 7.1 Unlisted driver
    ExpectRoslynBoardError("7.1 unlisted driver", boardManifestTemplate, socManifest,
        new()
        {
            ["devicetree/board.cs"] = mainCs,
            ["devicetree/derived/unlisted_drv.cs"] = """
                using System.Collections.Generic;
                using CSConfig.Hardware;

                namespace ICS.Boards;

                public sealed class UnlistedDrvBoard : DerivedBoard<Test7MainBoard>
                {
                    public override string Name => "unlisted-drv";
                    public override IEnumerable<IDeviceNode> Devices =>
                    [
                        Base.Device("uart0"),
                        new UnlistedUartNode("uart1", "devicetree/derived/unlisted_drv.cs", nameof(Devices))
                    ];
                }
                """
        },
        "devicetree/derived/unlisted_drv.cs", "Devices", "OSCFG_CONFIG_MISSING", "OTHER_UART");

    // 7.2a Capacity devices > Max (3 > 2)
    ExpectRoslynBoardError("7.2a capacity devices > Max", boardManifestTemplate, socManifest,
        new()
        {
            ["devicetree/board.cs"] = mainCs,
            ["devicetree/derived/over_dev.cs"] = """
                using System.Collections.Generic;
                using CSConfig.Hardware;
                using CSConfig.NuttX.Families;
                using ST.STM32.STM32H7;
                using ST.STM32.STM32H7.Host;

                namespace ICS.Boards;

                public sealed class OverDevBoard : DerivedBoard<Test7MainBoard>
                {
                    public override string Name => "over-dev";
                    public override IEnumerable<IDeviceNode> Devices
                    {
                        get
                        {
                            var h7 = (PartSelection)Chip;
                            var clk = (Stm32H7ClockPlanAdapter)Clock;
                            return
                            [
                                Base.Device("uart0"),
                                Base.Device("uart1"),
                                Stm32H7Uart.Create("uart2", h7, clk, h7.USART3, h7.PB10, h7.PB11,
                                    UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq)
                            ];
                        }
                    }
                }
                """
        },
        "devicetree/derived/over_dev.cs", "Devices", "OSCFG_CONFIG_MISSING");

    // 7.2b Derived board using DMA when main board has OS_DMA=n -> OSCFG_CONFIG_MISSING
    ExpectRoslynBoardError("7.2b derived uses DMA without OS_DMA in main board", boardManifestTemplate, socManifest,
        new()
        {
            ["devicetree/board.cs"] = mainCs,
            ["devicetree/derived/over_rx.cs"] = """
                using System.Collections.Generic;
                using CSConfig.Hardware;
                using CSConfig.NuttX.Families;
                using ST.STM32.STM32H7;
                using ST.STM32.STM32H7.Host;

                namespace ICS.Boards;

                public sealed class OverRxBoard : DerivedBoard<Test7MainBoard>
                {
                    public override string Name => "over-rx";
                    public override IEnumerable<IDeviceNode> Devices
                    {
                        get
                        {
                            var h7 = (PartSelection)Chip;
                            var clk = (Stm32H7ClockPlanAdapter)Clock;
                            return
                            [
                                Base.Device("uart0"),
                                Stm32H7Uart.Create("uart2", h7, clk, h7.USART3, h7.PB10, h7.PB11,
                                    UartFamily.Line(115200), UartRx.Raw(),
                                    txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, rxDma: h7.DMA1.Stream0, txDma: h7.DMA1.Stream1)
                            ];
                        }
                    }
                    public override Aliases Aliases => new() { ["debug"] = "uart0", ["modbus"] = "uart2" };
                }
                """
        },
        "devicetree/derived/over_rx.cs", "Devices", "OSCFG_CONFIG_MISSING");

    // 7.3 Missing required alias
    ExpectRoslynBoardError("7.3 missing required alias", boardManifestTemplate, socManifest,
        new()
        {
            ["devicetree/board.cs"] = mainCs,
            ["devicetree/derived/missing_alias.cs"] = """
                using System.Collections.Generic;
                using CSConfig.Hardware;

                namespace ICS.Boards;

                public sealed class MissingAliasBoard : DerivedBoard<Test7MainBoard>
                {
                    public override string Name => "missing-alias";
                    public override IEnumerable<IDeviceNode> Devices => [Base.Device("uart0")];
                    public override Aliases Aliases => new() { ["debug"] = "uart0" };
                }
                """
        },
        "devicetree/derived/missing_alias.cs", "Aliases", "OSCFG_CONFIG_MISSING", "modbus");

    // 7.4a Required main-board alias wrong FamilyRef
    ExpectRoslynBoardError("7.4a required alias wrong FamilyRef", boardManifestTemplate, socManifest,
        new()
        {
            ["devicetree/board.cs"] = mainCs,
            ["devicetree/derived/req_wrong_fam.cs"] = """
                using System.Collections.Generic;
                using CSConfig.Hardware;

                namespace ICS.Boards;

                public sealed class ReqWrongFamBoard : DerivedBoard<Test7MainBoard>
                {
                    public override string Name => "req-wrong-fam";
                    public override IEnumerable<IDeviceNode> Devices =>
                    [
                        Base.Device("uart0"),
                        new TestSpiNode("spi0", "devicetree/derived/req_wrong_fam.cs", nameof(Devices))
                    ];
                    public override Aliases Aliases => new() { ["debug"] = "uart0", ["modbus"] = "spi0" };
                }
                """
        },
        "devicetree/derived/req_wrong_fam.cs", "Aliases", "OSCFG_CONFIG_MISSING", "modbus");

    // 7.4b OptionalAliases wrong FamilyRef
    ExpectRoslynBoardError("7.4b optional alias wrong FamilyRef", boardManifestTemplate, socManifest,
        new()
        {
            ["devicetree/board.cs"] = mainCs,
            ["devicetree/derived/opt_wrong_fam.cs"] = """
                using System.Collections.Generic;
                using CSConfig.Hardware;

                namespace ICS.Boards;

                public sealed class OptWrongFamBoard : DerivedBoard<Test7MainBoard>
                {
                    public override string Name => "opt-wrong-fam";
                    public override IEnumerable<IDeviceNode> Devices =>
                    [
                        Base.Device("uart0"),
                        Base.Device("uart1"),
                        new TestSpiNode("spi0", "devicetree/derived/opt_wrong_fam.cs", nameof(Devices))
                    ];
                    public override Aliases Aliases => new() { ["debug"] = "uart0", ["modbus"] = "uart1", ["aux"] = "spi0" };
                }
                """
        },
        "devicetree/derived/opt_wrong_fam.cs", "Aliases", "OSCFG_CONFIG_MISSING", "aux");

    // 7.5a Extra undeclared alias
    ExpectRoslynBoardError("7.5a extra undeclared alias", boardManifestTemplate, socManifest,
        new()
        {
            ["devicetree/board.cs"] = mainCs,
            ["devicetree/derived/extra_alias.cs"] = """
                using System.Collections.Generic;
                using CSConfig.Hardware;

                namespace ICS.Boards;

                public sealed class ExtraAliasBoard : DerivedBoard<Test7MainBoard>
                {
                    public override string Name => "extra-alias";
                    public override IEnumerable<IDeviceNode> Devices => [Base.Device("uart0"), Base.Device("uart1")];
                    public override Aliases Aliases => new() { ["debug"] = "uart0", ["modbus"] = "uart1", ["extra"] = "uart0" };
                }
                """
        },
        "devicetree/derived/extra_alias.cs", "Aliases", "OSCFG_CONFIG_MISSING", "extra");

    // 7.5b Missing Chosen.Console
    ExpectRoslynBoardError("7.5b missing Chosen.Console", boardManifestTemplate, socManifest,
        new()
        {
            ["devicetree/board.cs"] = mainCs,
            ["devicetree/derived/no_chosen.cs"] = """
                using System.Collections.Generic;
                using CSConfig.Hardware;

                namespace ICS.Boards;

                public sealed class NoChosenBoard : DerivedBoard<Test7MainBoard>
                {
                    public override string Name => "no-chosen";
                    public override Chosen Chosen => new() { Console = null };
                }
                """
        },
        "devicetree/derived/no_chosen.cs", "Chosen", "OSCFG_CONFIG_MISSING");

    // 7.6a Derived DMA stream missing error where reused Base.Device sorts after derived device
    ExpectRoslynBoardError("7.6a derived DMA error with Base.Device sorting last", boardManifestTemplate, socManifest,
        new()
        {
            ["devicetree/board.cs"] = """
                using System.Collections.Generic;
                using CSConfig.Hardware;
                using CSConfig.NuttX.Families;
                using ST.STM32.STM32H7;
                using ST.STM32.STM32H7.Host;
                using ST.STM32.STM32H7.STM32H723;

                namespace ICS.Boards;

                public sealed class SortOvfMainBoard : BoardDefinition
                {
                    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
                    private static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
                    {
                        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
                        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
                        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
                    });

                    public override string Name => "sort-ovf-main";
                    public override IChip Chip => H723;
                    public override IClockPlan Clock => Clk;
                    public override IEnumerable<IDeviceNode> Devices =>
                    [
                        Stm32H7Uart.Create("uart0", H723, Clk, H723.USART1, H723.PA9, H723.PA10,
                            UartFamily.Line(115200), UartRx.Raw(),
                            txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, rxDma: H723.DMA1.Stream0, txDma: H723.DMA1.Stream1),
                        Stm32H7Uart.Create("uart1", H723, Clk, H723.USART2, H723.PD5, H723.PA3,
                            UartFamily.Line(115200), UartRx.Raw(),
                            txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, rxDma: H723.DMA1.Stream2, txDma: H723.DMA1.Stream3)
                    ];
                    public override Aliases Aliases => new() { ["debug"] = "uart0", ["modbus"] = "uart1" };
                    public override Chosen Chosen => new() { Console = "uart0" };
                    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
                }
                """,
            ["devicetree/derived/ovf_sort.cs"] = """
                using System.Collections.Generic;
                using CSConfig.Hardware;
                using CSConfig.NuttX.Families;
                using ST.STM32.STM32H7;
                using ST.STM32.STM32H7.Host;

                namespace ICS.Boards;

                public sealed class SortOvfDerivedBoard : DerivedBoard<SortOvfMainBoard>
                {
                    public override string Name => "sort-ovf-derived";
                    public override IEnumerable<IDeviceNode> Devices
                    {
                        get
                        {
                            var h7 = (PartSelection)Chip;
                            var clk = (Stm32H7ClockPlanAdapter)Clock;
                            return
                            [
                                Stm32H7Uart.Create("uart0_d", h7, clk, h7.USART1, h7.PA9, h7.PA10,
                                    UartFamily.Line(115200), UartRx.Raw(),
                                    txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, rxDma: null, txDma: null),
                                Base.Device("uart1")
                            ];
                        }
                    }
                    public override Aliases Aliases => new() { ["debug"] = "uart0_d", ["modbus"] = "uart1" };
                    public override Chosen Chosen => new() { Console = "uart0_d" };
                }
                """
        },
        "devicetree/derived/ovf_sort.cs", "Devices", "OSCFG_DMA_DOMAIN");

    // 7.6b Derived board DTB > Firmware.Dtb.Size while main board fits must blame derived file, not board.cs
    {
        string makeTightMainCs(ulong dtbSize) => $$"""
            using System.Collections.Generic;
            using CSConfig.Hardware;
            using CSConfig.NuttX.Families;
            using ST.STM32.STM32H7;
            using ST.STM32.STM32H7.Host;
            using ST.STM32.STM32H7.STM32H723;

            namespace ICS.Boards;

            public sealed class TightDtbMainBoard : BoardDefinition
            {
                private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
                private static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
                {
                    HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
                    Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
                    CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
                });

                public override string Name => "tight-dtb-main";
                public override IChip Chip => H723;
                public override IClockPlan Clock => Clk;
                public override IEnumerable<IDeviceNode> Devices =>
                [
                    Stm32H7Uart.Create("uart0", H723, Clk, H723.USART1, H723.PA9, H723.PA10,
                        UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq)
                ];
                public override Aliases Aliases => new() { ["debug"] = "uart0" };
                public override Chosen Chosen => new() { Console = "uart0" };
                public override FirmwareDecl Firmware => new()
                {
                    Dtb = DtbPartition.Flash(0x080E0000, {{dtbSize}}),
                    Capacity = [UartFamily.Max(devices: 3)]
                };
            }
            """;
        var mainOnly = LoadRoslynBoard(boardManifestTemplate, socManifest, new() { ["devicetree/board.cs"] = makeTightMainCs(16 * 1024) });
        byte[] mainDtbBytes = PlatformDtbWriter.Write(mainOnly.MainPlatform, new byte[PlatformDtbWriter.FingerprintSize]);
        ulong tightLimit = (ulong)mainDtbBytes.Length + 32UL;

        ExpectRoslynBoardError("7.6c derived board shadows Clock", boardManifestTemplate, socManifest,
            new()
            {
                ["devicetree/board.cs"] = makeTightMainCs(16 * 1024),
                ["devicetree/derived/shadow_clock.cs"] = """
                    using CSConfig.Hardware;
                    using ST.STM32.STM32H7;
                    using ST.STM32.STM32H7.Host;
                    using ST.STM32.STM32H7.STM32H723;

                    namespace ICS.Boards;

                    public sealed class ShadowClockDerived : DerivedBoard<TightDtbMainBoard>
                    {
                        public override string Name => "shadow-clock-derived";
                        public new IClockPlan Clock => Stm32H7Clock.From(new H723ClockPlan
                        {
                            HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
                            Pll1M = 4, Pll1N = 200, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
                            CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
                        });
                    }
                    """
            },
            "devicetree/derived/shadow_clock.cs", "Clock", "OSCFG_TOPOLOGY");

        try
        {
            _ = LoadRoslynBoard(boardManifestTemplate, socManifest, new()
            {
                ["devicetree/board.cs"] = makeTightMainCs(tightLimit),
                ["devicetree/derived/over_dtb.cs"] = """
                    using System.Collections.Generic;
                    using CSConfig.Hardware;
                    using CSConfig.NuttX.Families;
                    using ST.STM32.STM32H7;
                    using ST.STM32.STM32H7.Host;

                    namespace ICS.Boards;

                    public sealed class OverDtbDerivedBoard : DerivedBoard<TightDtbMainBoard>
                    {
                        public override string Name => "over-dtb-derived";
                        public override IEnumerable<IDeviceNode> Devices
                        {
                            get
                            {
                                var h7 = (PartSelection)Chip;
                                var clk = (Stm32H7ClockPlanAdapter)Clock;
                                return
                                [
                                    Base.Device("uart0"),
                                    Stm32H7Uart.Create("uart1", h7, clk, h7.USART2, h7.PD5, h7.PA3,
                                        UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq),
                                    Stm32H7Uart.Create("uart2", h7, clk, h7.USART3, h7.PB10, h7.PB11,
                                        UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq)
                                ];
                            }
                        }
                        public override Aliases Aliases => new() { ["debug"] = "uart0" };
                    }
                    """
            });
            throw new Exception("Expected derived DTB budget error for '7.6b', but load succeeded.");
        }
        catch (InvalidDataException ex)
        {
            AssertDiagnostic("7.6b derived DTB exceeds Firmware.Dtb.Size", ex.Message,
                "devicetree/derived/over_dtb.cs", "Devices", "OSCFG_CONFIG_MISSING", "over-dtb-derived");
            if (ex.Message.Contains("board.cs", StringComparison.Ordinal))
                throw new Exception($"7.6b derived DTB overflow must not blame board.cs, got:\n{ex.Message}");
        }
    }

    // 7.6c Base.Device("") / whitespace in DerivedBoard<T> must emit OSCFG_TOPOLOGY (no raw ArgumentException)
    foreach (string emptyArg in new[] { "\"\"", "\"   \"" })
    {
        ExpectRoslynBoardError($"7.6c Base.Device({emptyArg})", boardManifestTemplate, socManifest,
            new()
            {
                ["devicetree/board.cs"] = mainCs,
                ["devicetree/derived/empty_dev.cs"] = $$"""
                    using System.Collections.Generic;
                    using CSConfig.Hardware;

                    namespace ICS.Boards;

                    public sealed class EmptyDevDerivedBoard : DerivedBoard<Test7MainBoard>
                    {
                        public override string Name => "empty-dev-derived";
                        public override IEnumerable<IDeviceNode> Devices => [Base.Device({{emptyArg}})];
                    }
                    """
            },
            "devicetree/derived/empty_dev.cs", "Devices", "OSCFG_TOPOLOGY");
    }

    // 7.6d Two consecutive BoardTreeLoader.Load runs from two different temp directories sharing CSCONFIG_CACHE_DIR
    {
        foreach (string oldCache in Directory.EnumerateDirectories(Path.GetTempPath(), "csconfig-shared-cache-*"))
        {
            try { Directory.Delete(oldCache, recursive: true); }
            catch (IOException) { }
            catch (UnauthorizedAccessException) { }
        }
        var sharedCache = Directory.CreateTempSubdirectory("csconfig-shared-cache-");
        var dirA = Directory.CreateTempSubdirectory("csconfig-shared-runA-");
        var dirB = Directory.CreateTempSubdirectory("csconfig-shared-runB-");
        string? prevCacheDir = Environment.GetEnvironmentVariable("CSCONFIG_CACHE_DIR");
        try
        {
            Environment.SetEnvironmentVariable("CSCONFIG_CACHE_DIR", sharedCache.FullName);
            string staleCheckBoardCs = """
                using System.Collections.Generic;
                using CSConfig.Hardware;
                using CSConfig.NuttX.Families;
                using ST.STM32.STM32H7;
                using ST.STM32.STM32H7.Host;
                using ST.STM32.STM32H7.STM32H723;

                namespace ICS.Boards;

                public sealed class SharedCacheBoard : BoardDefinition
                {
                    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
                    private static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
                    {
                        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
                        Pll1M = 0, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
                        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
                    });

                    public override string Name => "shared-cache-board";
                    public override IChip Chip => H723;
                    public override IClockPlan Clock => Clk;
                    public override IEnumerable<IDeviceNode> Devices =>
                    [
                        Stm32H7Uart.Create("uart0", H723, Clk, H723.USART1, H723.PA9, H723.PA10,
                            UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq)
                    ];
                    public override Aliases Aliases => new() { ["debug"] = "uart0" };
                    public override Chosen Chosen => new() { Console = "uart0" };
                    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
                }
                """;

            string LoadErrorFromDir(DirectoryInfo dir)
            {
                string manifestPath = Path.Combine(dir.FullName, "module.json");
                File.Copy(boardManifestTemplate, manifestPath);
                string dtDir = Path.Combine(dir.FullName, "devicetree");
                Directory.CreateDirectory(dtDir);
                File.WriteAllText(Path.Combine(dtDir, "board.cs"), staleCheckBoardCs);
                try
                {
                    _ = BoardTreeLoader.Load(manifestPath, socManifest);
                    throw new Exception($"Expected BoardTreeLoader error in '{dir.FullName}'.");
                }
                catch (InvalidDataException ex)
                {
                    return ex.Message;
                }
            }

            string errA = LoadErrorFromDir(dirA);
            string errB = LoadErrorFromDir(dirB);
            AssertDiagnostic("7.6d shared cache run A", errA, "devicetree/board.cs", "Clk", "OSCFG_CLOCK_CONFLICT");
            AssertDiagnostic("7.6d shared cache run B", errB, "devicetree/board.cs", "Clk", "OSCFG_CLOCK_CONFLICT");
            if (errA.Contains(dirA.Name, StringComparison.Ordinal) || errB.Contains(dirA.Name, StringComparison.Ordinal) ||
                errB.Contains(dirB.Name, StringComparison.Ordinal))
            {
                throw new Exception($"7.6d stale temp directory leaked into diagnostics:\nA: {errA}\nB: {errB}");
            }
        }
        finally
        {
            Environment.SetEnvironmentVariable("CSCONFIG_CACHE_DIR", prevCacheDir);
            dirA.Delete(recursive: true);
            dirB.Delete(recursive: true);
            try { sharedCache.Delete(recursive: true); }
            catch (IOException) { }
            catch (UnauthorizedAccessException) { }
        }
    }

    // 7.6e Derived board conflicting numeric CIdent within derived devices
    ExpectRoslynBoardError("7.6e derived numeric CIdent conflict", boardManifestTemplate, socManifest,
        new()
        {
            ["devicetree/board.cs"] = mainCs,
            ["devicetree/derived/bad_cident.cs"] = """
                using System.Collections.Generic;
                using CSConfig.Hardware;
                using CSConfig.NuttX.Families;
                using ST.STM32.STM32H7.Host;

                namespace ICS.Boards;

                public sealed class NumericCIdentUartNode(string name, ulong kVal)
                    : UartNodeBase(name, UartFamily.Line(115200), UartRx.Raw(), source: new SourceRef("devicetree/derived/bad_cident.cs", nameof(BoardDefinition.Devices)))
                {
                    public override DriverRef Driver => Stm32H7UartNode.DriverRef;
                    public override IEnumerable<ResourceUse> Resources => [];
                    public override CValue HwConfig => new CStruct(
                        Stm32H7UartNode.DriverRef.ConfigType,
                        [new CField("k", new CIdent("SHARED_DERIVED_K", "<k.h>", kVal, CIntKind.U32))]);
                }

                public sealed class BadCIdentDerivedBoard : DerivedBoard<Test7MainBoard>
                {
                    public override string Name => "bad-cident-derived";
                    public override IEnumerable<IDeviceNode> Devices =>
                    [
                        Base.Device("uart0"),
                        new NumericCIdentUartNode("uart_c1", 2),
                        new NumericCIdentUartNode("uart_c2", 3)
                    ];
                    public override Aliases Aliases => new() { ["debug"] = "uart0", ["modbus"] = "uart_c1" };
                }
                """
        },
        "devicetree/derived/bad_cident.cs", "Devices", "OSCFG_CONFIG_MISSING", "SHARED_DERIVED_K");
}

static HardwareProfile LoadRoslynBoard(
    string boardManifestTemplate,
    string socManifest,
    Dictionary<string, string> filesMap,
    string authorRelPath = "devicetree/board.cs")
{
    var dir = Directory.CreateTempSubdirectory("csconfig-roslyn-graph-");
    try
    {
        string manifestText = File.ReadAllText(boardManifestTemplate);
        if (authorRelPath != "devicetree/board.cs")
            manifestText = manifestText.Replace("devicetree/board.cs", authorRelPath, StringComparison.Ordinal);
        string manifestPath = Path.Combine(dir.FullName, "module.json");
        File.WriteAllText(manifestPath, manifestText);

        foreach (var (relPath, content) in filesMap)
        {
            string fullPath = Path.Combine(dir.FullName, relPath.Replace('/', Path.DirectorySeparatorChar));
            Directory.CreateDirectory(Path.GetDirectoryName(fullPath)!);
            File.WriteAllText(fullPath, content);
        }

        return BoardTreeLoader.Load(manifestPath, socManifest);
    }
    finally
    {
        dir.Delete(recursive: true);
    }
}

static void ExpectRoslynBoardError(
    string label,
    string boardManifestTemplate,
    string socManifest,
    Dictionary<string, string> filesMap,
    string expectedRelFile,
    string expectedMember,
    string expectedCategory,
    params string[] extraSubstrings)
{
    try
    {
        _ = LoadRoslynBoard(boardManifestTemplate, socManifest, filesMap);
    }
    catch (InvalidDataException ex)
    {
        AssertDiagnostic(label, ex.Message, expectedRelFile, expectedMember, expectedCategory, extraSubstrings);
        return;
    }
    throw new Exception($"Expected Roslyn board error '{expectedRelFile}:{expectedMember} {expectedCategory}' for '{label}', but load succeeded.");
}

static void ExpectRoslynBoardAuthorError(
    string label,
    string boardManifestTemplate,
    string socManifest,
    Dictionary<string, string> filesMap,
    string expectedRelFile,
    string expectedMember,
    string expectedCategory,
    string authorRelPath,
    params string[] extraSubstrings)
{
    try
    {
        _ = LoadRoslynBoard(boardManifestTemplate, socManifest, filesMap, authorRelPath);
    }
    catch (InvalidDataException ex)
    {
        AssertDiagnostic(label, ex.Message, expectedRelFile, expectedMember, expectedCategory, extraSubstrings);
        return;
    }
    throw new Exception($"Expected Roslyn board error '{expectedRelFile}:{expectedMember} {expectedCategory}' for '{label}', but load succeeded.");
}

static void AssertDiagnostic(
    string label,
    string message,
    string expectedRelFile,
    string expectedMember,
    string expectedCategory,
    params string[] extraSubstrings)
{
    var lineRegex = new Regex(
        @"^(?![A-Za-z]:)(?![/\\])[^:\\\r\n]+:[^:\s]+\sOSCFG_(PIN_CONFLICT|CLOCK_CONFLICT|DMA_EXHAUSTED|DMA_DOMAIN|CONFIG_MISSING|TOPOLOGY):\s+\S",
        RegexOptions.CultureInvariant);
    string[] lines = message.Split(["\r\n", "\n"], StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries);
    if (lines.Length == 0)
        throw new Exception($"Empty diagnostic message for '{label}'.");

    foreach (string line in lines)
    {
        if (!lineRegex.IsMatch(line))
            throw new Exception($"Diagnostic line for '{label}' does not match strict '<file>:<member> OSCFG_<category>: <desc>' contract:\n{line}\nFull:\n{message}");
    }

    var expectedPattern = new Regex(
        $@"(?:^|\n){Regex.Escape(expectedRelFile)}:{Regex.Escape(expectedMember)} {Regex.Escape(expectedCategory)}:\s",
        RegexOptions.CultureInvariant);
    if (!expectedPattern.IsMatch(message))
    {
        throw new Exception(
            $"Expected '{expectedRelFile}:{expectedMember} {expectedCategory}:' for '{label}', got:\n{message}");
    }

    foreach (string extra in extraSubstrings)
    {
        if (!message.Contains(extra, StringComparison.Ordinal))
            throw new Exception($"Expected substring '{extra}' in diagnostic for '{label}', got:\n{message}");
    }
}

sealed class CustomH7Board : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });
    private readonly IReadOnlyList<IDeviceNode> devices;
    private readonly Aliases aliases;
    private readonly Chosen chosen;

    public CustomH7Board(IReadOnlyList<IDeviceNode> devices, Aliases aliases, Chosen chosen)
    {
        this.devices = devices;
        this.aliases = aliases;
        this.chosen = chosen;
    }

    public override string Name => "custom-h7";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices => devices;
    public override Aliases Aliases => aliases;
    public override Chosen Chosen => chosen;
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

sealed class MainH723TestBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });

    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Stm32H7Uart.Create("uart0", H723, Clk, H723.USART1, H723.PA9, H723.PA10,
            UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, rxDma: H723.DMA1.Stream0, txDma: H723.DMA1.Stream1),
        Stm32H7Uart.Create("uart1", H723, Clk, H723.USART2, H723.PD5, H723.PA3,
            UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq)
    ];
    public override Aliases Aliases => new() { ["debug"] = "uart0", ["modbus"] = "uart1" };
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        Baseline = "configs/nsh/defconfig"
    };
}

sealed class ValidDerivedH723Board : DerivedBoard<MainH723TestBoard>
{
    public override string Name => "ics-stm32h723zg-b";
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var h7 = (PartSelection)Chip;
            var clk = (Stm32H7ClockPlanAdapter)Clock;
            return
            [
                Base.Device("uart0"),
                Stm32H7Uart.Create("uart2", h7, clk, h7.USART3, h7.PB10, h7.PB11,
                    UartFamily.Line(9600, UartParity.Even), UartRx.Raw(), txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq)
            ];
        }
    }
    public override Aliases Aliases => new() { ["debug"] = "uart0", ["modbus"] = "uart2" };
}

sealed class OverDeviceBudgetDerivedBoard : DerivedBoard<MainH723TestBoard>
{
    public override string Name => "over-dev";
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var h7 = (PartSelection)Chip;
            var clk = (Stm32H7ClockPlanAdapter)Clock;
            return
            [
                Base.Device("uart0"),
                Base.Device("uart1"),
                Stm32H7Uart.Create("uart2", h7, clk, h7.USART3, h7.PB10, h7.PB11,
                    UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq)
            ];
        }
    }
}

sealed class MissingAliasDerivedBoard : DerivedBoard<MainH723TestBoard>
{
    public override string Name => "no-alias";
    public override IEnumerable<IDeviceNode> Devices => [Base.Device("uart0")];
    public override Aliases Aliases => new() { ["debug"] = "uart0" };
}

sealed class ExtraAliasDerivedBoard : DerivedBoard<MainH723TestBoard>
{
    public override string Name => "extra-alias";
    public override IEnumerable<IDeviceNode> Devices => [Base.Device("uart0"), Base.Device("uart1")];
    public override Aliases Aliases => new() { ["debug"] = "uart0", ["modbus"] = "uart1", ["undeclared_extra"] = "uart0" };
}

sealed class OptionalAliasMainBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });
    public override string Name => "opt-alias-main";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Stm32H7Uart.Create("uart0", H723, Clk, H723.USART1, H723.PA9, H723.PA10, UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq),
        Stm32H7Uart.Create("uart1", H723, Clk, H723.USART2, H723.PD5, H723.PA3, UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq)
    ];
    public override Aliases Aliases => new() { ["debug"] = "uart0" };
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        AlsoSupport = [new DriverSupport(OptionalAliasWrongFamilyDerivedBoard.OtherDriver, MaxDevices: 1)],
        OptionalAliases = [("aux", UartFamily.Ref)]
    };
}

sealed class OptionalAliasOmittedDerivedBoard : DerivedBoard<OptionalAliasMainBoard>
{
    public override string Name => "opt-omitted";
    public override IEnumerable<IDeviceNode> Devices => [Base.Device("uart0")];
    public override Aliases Aliases => new() { ["debug"] = "uart0" };
}

sealed class OptionalAliasBoundDerivedBoard : DerivedBoard<OptionalAliasMainBoard>
{
    public override string Name => "opt-bound";
    public override IEnumerable<IDeviceNode> Devices => [Base.Device("uart0"), Base.Device("uart1")];
    public override Aliases Aliases => new() { ["debug"] = "uart0", ["aux"] = "uart1" };
}

sealed class OptionalAliasWrongFamilyDerivedBoard : DerivedBoard<OptionalAliasMainBoard>
{
    internal static readonly FamilyRef OtherFamily = new("spi", "OS_SPI", new CType("os_spi_dev", "<nuttx/typed/spi.h>"), new CType("os_spi_cfg_t", "<nuttx/typed/spi.h>"), "<nuttx/typed/spi.h>", "<nuttx/typed/spi.h>");
    internal static readonly DriverRef OtherDriver = new("other_spi_drv", "other,spi-v1", "<other_spi.h>", "OTHER_SPI", OtherFamily);
    private sealed class SyntheticSpiNode(string name) : IDeviceNode
    {
        public string Name => name;
        public IDeviceNode? Parent => null;
        public FamilyRef Family => OtherFamily;
        public DriverRef Driver => OtherDriver;
        public SourceRef Source => new("board.cs", name);
        public InitLevel Level => InitLevel.Bus;
        public IEnumerable<ResourceUse> Resources => [];
        public CValue HwConfig => CNull.Value;
        public CValue FamilyConfig => CNull.Value;
        public IEnumerable<StorageRequest> Storage => [];
        public void Validate(ValidationContext ctx) { }
    }
    public override string Name => "opt-wrong-fam";
    public override IEnumerable<IDeviceNode> Devices => [Base.Device("uart0"), new SyntheticSpiNode("spi0")];
    public override Aliases Aliases => new() { ["debug"] = "uart0", ["aux"] = "spi0" };
}

sealed class UnincludedDriverDerivedBoard : DerivedBoard<MainH723TestBoard>
{
    private static readonly DriverRef UnincludedUartDriver = new(
        "other_uart_driver", "other,uart-v1", "<other_uart.h>", "OTHER_UART", UartFamily.Ref);

    private sealed class SyntheticUartNode(string name)
        : UartNodeBase(name, UartFamily.Line(115200), UartRx.Raw(), source: new SourceRef("devicetree/derived/unincluded.cs", name))
    {
        public override DriverRef Driver => UnincludedUartDriver;
        public override IEnumerable<ResourceUse> Resources => [];
        public override CValue HwConfig => CNull.Value;
    }

    public override string Name => "unincluded-drv";
    public override IEnumerable<IDeviceNode> Devices => [Base.Device("uart0"), new SyntheticUartNode("uart1")];
}

sealed class IrqOnlyMainBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });

    public override string Name => "irq-only-main";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Stm32H7Uart.Create("uart0", H723, Clk, H723.USART1, H723.PA9, H723.PA10,
            UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq)
    ];
    public override Aliases Aliases => new() { ["debug"] = "uart0" };
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        Baseline = "configs/nsh/defconfig"
    };
}

sealed class IrqMainWithDmaSupportBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });

    public override string Name => "irq-main-dma-support";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Stm32H7Uart.Create("uart0", H723, Clk, H723.USART1, H723.PA9, H723.PA10,
            UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq)
    ];
    public override Aliases Aliases => new() { ["debug"] = "uart0" };
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        AlsoSupport =
        [
            UartFamily.Support(Stm32H7UartNode.DriverRef, maxDevices: 2, txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma)
        ],
        Baseline = "configs/nsh/defconfig"
    };
}

sealed class DmaEnabledDerivedBoard : DerivedBoard<IrqOnlyMainBoard>
{
    public override string Name => "dma-derived-fail";
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var h7 = (PartSelection)Chip;
            var clk = (Stm32H7ClockPlanAdapter)Clock;
            return
            [
                Stm32H7Uart.Create("uart0", h7, clk, h7.USART1, h7.PA9, h7.PA10,
                    UartFamily.Line(115200), UartRx.Raw(),
                    txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, rxDma: h7.DMA1.Stream0, txDma: h7.DMA1.Stream1)
            ];
        }
    }
    public override Aliases Aliases => new() { ["debug"] = "uart0" };
}

sealed class DmaEnabledDerivedWithSupportBoard : DerivedBoard<IrqMainWithDmaSupportBoard>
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
                    UartFamily.Line(115200), UartRx.Raw(),
                    txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma, rxDma: h7.DMA1.Stream0, txDma: h7.DMA1.Stream1)
            ];
        }
    }
    public override Aliases Aliases => new() { ["debug"] = "uart0" };
}

sealed class MismatchedChipDerivedBoard : DerivedBoard<MainH723TestBoard>
{
    private sealed class MismatchedChip(IChip inner) : IChip
    {
        public string Name => "STM32H743ZIT6";
        public string Architecture => inner.Architecture;
        public IReadOnlyDictionary<string, string> Identity => inner.Identity;
        public IReadOnlyList<MemoryWindow> MemoryWindows => inner.MemoryWindows;
        public IReadOnlyList<IProviderNode> Providers => inner.Providers;
    }

    public override string Name => "wrong-chip-derived";
    public override IChip Chip => new MismatchedChip(Base.Chip);
    public override IEnumerable<IDeviceNode> Devices => [Base.Device("uart0")];
    public override Aliases Aliases => new() { ["debug"] = "uart0", ["modbus"] = "uart0" };
}

sealed class InvalidOptionalAliasMainBoard(string badOptAlias) : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });

    public override string Name => "invalid-opt-alias-main";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Stm32H7Uart.Create("uart0", H723, Clk, H723.USART1, H723.PA9, H723.PA10, UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq)
    ];
    public override Aliases Aliases => new() { ["debug"] = "uart0" };
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        OptionalAliases = [(badOptAlias, UartFamily.Ref)]
    };
}

sealed class AlsoSchemaMainBoard : BoardDefinition
{
    internal static readonly CType AlsoCfgType = new("also_test_uart_driver_config_t", "<also_test_uart.h>");
    internal static readonly CType U32Type = new("uint32_t", "<stdint.h>");

    internal static readonly CStruct ProtoHwConfig = new(
        AlsoCfgType,
        [
            new CField("baud", new CInt(115200, CIntKind.U32)),
            new CField("items", new CArray(U32Type, [new CInt(1, CIntKind.U32)]))
        ]);

    internal static readonly DriverRef AlsoDriver = new(
        Symbol: "also_test_uart_driver",
        Compatible: "test,also-uart",
        Header: "<also_test_uart.h>",
        ConfigSymbol: "ALSO_TEST_UART",
        Family: UartFamily.Ref,
        ConfigSchema: ProtoHwConfig);

    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });

    public override string Name => "also-schema-main";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Stm32H7Uart.Create("uart0", H723, Clk, H723.USART1, H723.PA9, H723.PA10, UartFamily.Line(115200), UartRx.Raw(), txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq)
    ];
    public override Aliases Aliases => new() { ["debug"] = "uart0" };
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        AlsoSupport = [UartFamily.Support(AlsoDriver, maxDevices: 1)]
    };
}

sealed class SyntheticAlsoUartNode(
    string name,
    CValue hwConfig,
    CValue? familyConfigOverride = null,
    IReadOnlyList<ResourceUse>? resourcesOverride = null) : IDeviceNode
{
    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => UartFamily.Ref;
    public DriverRef Driver => AlsoSchemaMainBoard.AlsoDriver;
    public SourceRef Source => new("derived.cs", name);
    public InitLevel Level => InitLevel.Bus;
    public IEnumerable<ResourceUse> Resources => resourcesOverride ?? [];
    public CValue HwConfig => hwConfig;
    public CValue FamilyConfig => familyConfigOverride ?? new CStruct(
        UartFamily.Ref.FamilyConfigType,
        [
            new CField("initial_line", new CStruct(new CType("os_uart_line", "<nuttx/typed/uart.h>"),
            [
                new CField("baudrate", new CInt(115200, CIntKind.U32)),
                new CField("data_bits", new CInt(8, CIntKind.U8)),
                new CField("parity", new CInt(0, CIntKind.U32)),
                new CField("stop_half_bits", new CInt(2, CIntKind.U8))
            ])),
            new CField("rx_ring", CNull.Value),
            new CField("rx_ring_bytes", new CInt(0, CIntKind.U32)),
            new CField("rx_mode", new CInt(0, CIntKind.U32)),
            new CField("delimiter", new CInt(0, CIntKind.U32)),
            new CField("max_packet_bytes", new CInt(0, CIntKind.U32)),
            new CField("dma", FamilyDmaCaps.SchemaPrototype)
        ]);
    public IEnumerable<StorageRequest> Storage => [];
    public void Validate(ValidationContext ctx) { }
}

sealed class AlsoSchemaValidDerivedBoard : DerivedBoard<AlsoSchemaMainBoard>
{
    public override string Name => "also-schema-valid";
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Base.Device("uart0"),
        new SyntheticAlsoUartNode("uart_also", AlsoSchemaMainBoard.ProtoHwConfig)
    ];
    public override Aliases Aliases => new() { ["debug"] = "uart0" };
}

sealed class AlsoSchemaMismatchFieldDerivedBoard : DerivedBoard<AlsoSchemaMainBoard>
{
    public override string Name => "also-schema-bad-field";
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Base.Device("uart0"),
        new SyntheticAlsoUartNode("uart_also", new CStruct(
            AlsoSchemaMainBoard.AlsoCfgType,
            [
                new CField("baud_DIFFERENT", new CBool(true)),
                new CField("items", new CArray(AlsoSchemaMainBoard.U32Type, [new CInt(1, CIntKind.U32)]))
            ]))
    ];
    public override Aliases Aliases => new() { ["debug"] = "uart0" };
}

sealed class AlsoSchemaOverMaxCountDerivedBoard : DerivedBoard<AlsoSchemaMainBoard>
{
    public override string Name => "also-schema-over-max";
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Base.Device("uart0"),
        new SyntheticAlsoUartNode("uart_also", new CStruct(
            AlsoSchemaMainBoard.AlsoCfgType,
            [
                new CField("baud", new CInt(115200, CIntKind.U32)),
                new CField("items", new CArray(AlsoSchemaMainBoard.U32Type,
                [
                    new CInt(1, CIntKind.U32),
                    new CInt(2, CIntKind.U32),
                    new CInt(3, CIntKind.U32)
                ]))
            ]))
    ];
    public override Aliases Aliases => new() { ["debug"] = "uart0" };
}

sealed class AlsoSchemaBadFamilyDerivedBoard : DerivedBoard<AlsoSchemaMainBoard>
{
    public override string Name => "also-schema-bad-fam";
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Base.Device("uart0"),
        new SyntheticAlsoUartNode(
            "uart_also",
            AlsoSchemaMainBoard.ProtoHwConfig,
            familyConfigOverride: new CStruct(UartFamily.Ref.FamilyConfigType, [new CField("wrong_field", new CInt(0, CIntKind.U32))]))
    ];
    public override Aliases Aliases => new() { ["debug"] = "uart0" };
}

sealed class AlsoSchemaBadResourceDerivedBoard : DerivedBoard<AlsoSchemaMainBoard>
{
    public override string Name => "also-schema-bad-res";
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Base.Device("uart0"),
        new SyntheticAlsoUartNode(
            "uart_also",
            AlsoSchemaMainBoard.ProtoHwConfig,
            resourcesOverride:
            [
                new ResourceUse(
                    Stm32H7Providers.Irq,
                    new CStruct(Stm32H7Providers.Irq.ConfigType, [new CField("wrong_irq", new CInt(1, CIntKind.I32))]),
                    [])
            ])
    ];
    public override Aliases Aliases => new() { ["debug"] = "uart0" };
}
