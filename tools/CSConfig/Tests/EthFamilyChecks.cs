#:project ../Config/CSConfig.Config.csproj
#:project ../Hardware/CSConfig.Hardware.csproj
#:project ../Hosting/CSConfig.Hosting.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:project ../../../../modules/ST/soc/stm32/h7/host/Stm32H7Host.csproj
#:property PublishAot=false
using System.Text.Json;
using CSConfig.Hardware;
using CSConfig.Hosting;
using CSConfig.NuttX;
using CSConfig.NuttX.Families;
using ST.STM32.STM32H7;
using ST.STM32.STM32H7.Host;
using ST.STM32.STM32H7.STM32H723;

string nuttxRoot = args.Length > 0
    ? Path.GetFullPath(args[0])
    : Path.GetFullPath(Path.Combine(Directory.GetCurrentDirectory(), "nuttx"));
string repoRoot = Path.GetFullPath(Path.Combine(nuttxRoot, ".."));
string boardManifest = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "module.json");
string socManifest = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "module.json");
string ytRoot = Path.Combine(repoRoot, "modules", "Network", "devices", "yt8512h");
string ytManifest = Path.Combine(ytRoot, "module.json");
string baseBaseline = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "configs", "nsh.csconfig");
var h723 = STM32H723ZGT6.Chip;

// 0. Zero .csproj boilerplate in Network.yt8512h & zero SoC assembly coupling via Roslyn BoardTreeLoader
Check(!Directory.EnumerateFiles(Path.Combine(ytRoot, "host"), "*.csproj").Any(),
    "Network.yt8512h host/ must contain zero .csproj files (BoardTreeLoader compiles host/*.cs directly via Roslyn).");
var ytAsm = BoardTreeLoader.LoadDeviceAssembly(ytManifest);
var ytAsmRefs = ytAsm.GetReferencedAssemblies().Select(a => a.Name ?? "").ToArray();
Check(!ytAsmRefs.Any(n => n.Contains("Stm32", StringComparison.OrdinalIgnoreCase) || n.Contains("Soc", StringComparison.OrdinalIgnoreCase)),
    $"Network.yt8512h Roslyn assembly must not reference any SoC assembly, got [{string.Join(", ", ytAsmRefs)}]");

HardwareProfile LoadYtTestBoard(string boardCs, string? derivedCs = null)
{
    var dir = Directory.CreateTempSubdirectory("csconfig-eth-board-");
    try
    {
        Directory.CreateDirectory(Path.Combine(dir.FullName, "devicetree"));
        Directory.CreateDirectory(Path.Combine(dir.FullName, "configs"));
        Directory.CreateDirectory(Path.Combine(dir.FullName, "native", "scripts"));
        File.WriteAllText(Path.Combine(dir.FullName, "module.json"), """
            {
              "id": "Test.eth-board",
              "kind": "board",
              "depends": [
                "ST.stm32h7",
                "Network.yt8512h"
              ]
            }
            """);
        File.WriteAllText(Path.Combine(dir.FullName, "configs", "nsh.csconfig"), "{}");
        File.WriteAllText(Path.Combine(dir.FullName, "native", "scripts", "flash.ld"), "/* test */\n");
        File.WriteAllText(Path.Combine(dir.FullName, "devicetree", "board.cs"), boardCs);
        if (derivedCs != null)
        {
            Directory.CreateDirectory(Path.Combine(dir.FullName, "devicetree", "derived"));
            File.WriteAllText(Path.Combine(dir.FullName, "devicetree", "derived", "eth_derived.cs"), derivedCs);
        }
        return BoardTreeLoader.Load(
            Path.Combine(dir.FullName, "module.json"),
            socManifest,
            extraModuleManifests: [ytManifest]);
    }
    finally
    {
        dir.Delete(recursive: true);
    }
}

// 1. Positive: Real ICS V1.3 board (33 devices: +eth0 Stage 30 + phy0 Stage 40 + ospi0) & board_b identical fingerprint
{
    var profile = BoardTreeLoader.Load(boardManifest, socManifest);
    var temp = Directory.CreateTempSubdirectory("csconfig-eth-v13-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string genDir = Path.Combine(temp.FullName, "generated", "typed");
        byte[] mainDtb = File.ReadAllBytes(Path.Combine(genDir, "board.dtb"));
        byte[] boardBDtb = File.ReadAllBytes(Path.Combine(genDir, "ics-stm32h723zg-b.dtb"));
        string fwC = File.ReadAllText(Path.Combine(genDir, "typed_firmware.c"));
        string devH = File.ReadAllText(Path.Combine(genDir, "devices.h"));

        using var mainDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(mainDtb));
        using var boardBDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(boardBDtb));

        string mainFp = mainDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        string boardBFp = boardBDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        Check(mainFp == boardBFp, "board.dtb and ics-stm32h723zg-b.dtb must share exact firmware-fingerprint.");

        var devicesNode = mainDoc.RootElement.GetProperty("root").GetProperty("nodes").GetProperty("devices");
        Check(devicesNode.GetProperty("properties").GetProperty("count").GetProperty("value").GetUInt32() == 43u,
            "V1.3 board must decode 43 devices (39 prior + tim7, dac0, timer0, cap0).");

        var nodes = devicesNode.GetProperty("nodes");

        // Verify eth0 DTB encoding
        var ethNode = nodes.GetProperty("eth0");
        var ethProps = ethNode.GetProperty("properties");
        var ethFam = ethNode.GetProperty("nodes").GetProperty("family-config").GetProperty("properties");
        var ethHw = ethNode.GetProperty("nodes").GetProperty("hw-config").GetProperty("properties");
        var ethRes = ethNode.GetProperty("nodes").GetProperty("resources").GetProperty("nodes");

        Check(ethProps.GetProperty("compatible").GetProperty("value").GetString() == "st,stm32h7-eth" &&
              ethProps.GetProperty("family").GetProperty("value").GetString() == "eth" &&
              ethProps.GetProperty("init-level").GetProperty("value").GetUInt32() == (uint)InitLevel.Bus &&
              ethFam.GetProperty("netif_prefix").GetProperty("value").GetString() == "eth" &&
              ethFam.GetProperty("has_mac").GetProperty("value").GetUInt32() == 0u &&
              ethFam.GetProperty("rmii").GetProperty("value").GetUInt32() == 1u &&
              ethFam.GetProperty("mtu").GetProperty("value").GetUInt32() == 1500u &&
              ethFam.GetProperty("tx_desc_count").GetProperty("value").GetUInt32() == 4u &&
              ethFam.GetProperty("rx_desc_count").GetProperty("value").GetUInt32() == 8u &&
              ethHw.GetProperty("instance").GetProperty("value").GetUInt64() == 0x40028000UL &&
              ethHw.GetProperty("dma_master_id").GetProperty("value").GetUInt32() == PartSelection.EthDmaMasterId &&
              ethHw.GetProperty("rmii").GetProperty("value").GetUInt32() == 1u,
            "V1.3 eth0 DTB encoding mismatch.");

        // Verify all 3 AHB1 ETH clocks (0x00008000 | 0x00010000 | 0x00020000 = 0x00038000) & 9 RMII pins
        ulong rccMask = 0UL;
        uint pinCount = 0u;
        bool foundEthIrq = false;
        foreach (var r in ethRes.EnumerateObject())
        {
            uint kind = r.Value.GetProperty("properties").GetProperty("kind").GetProperty("value").GetUInt32();
            var cfgProps = r.Value.GetProperty("nodes").GetProperty("config").GetProperty("properties");
            if (kind == (uint)ResourceKind.Clock)
            {
                rccMask |= cfgProps.GetProperty("ll_bus_periph").GetProperty("value").GetUInt64();
            }
            else if (kind == (uint)ResourceKind.Pin)
            {
                pinCount = cfgProps.GetProperty("pin_count").GetProperty("value").GetUInt32();
            }
            else if (kind == (uint)ResourceKind.Irq)
            {
                foundEthIrq = cfgProps.GetProperty("irqn").GetProperty("value").GetUInt32() == 61u;
            }
        }
        Check(rccMask == 0x00038000UL, $"V1.3 eth0 RCC AHB1 mask must be 0x00038000, got 0x{rccMask:X}.");
        Check(pinCount == 9u, $"V1.3 eth0 must configure 9 RMII pins, got {pinCount}.");
        Check(foundEthIrq, "V1.3 eth0 must claim ETH_IRQn (61).");

        // Verify D2_SRAM budget = (8 + 4) * (32 + 1536) = 18,816 B
        var ethDeviceObj = (IDmaRegionConsumer)profile.MainPlatform.Devices.Single(d => d.Name == "eth0");
        Check((uint)((dynamic)ethDeviceObj).DmaBudgetBytes == 18_816u &&
              ethDeviceObj.DmaRegionBudgets.Count == 1 &&
              ethDeviceObj.DmaRegionBudgets[0].MasterId == PartSelection.EthDmaMasterId &&
              ethDeviceObj.DmaRegionBudgets[0].Bytes == 18_816u &&
              ethDeviceObj.DmaRegionBudgets[0].AlignBytes == 32u,
            "V1.3 eth0 D2_SRAM DmaRegionBudget must be exactly 18,816 B (32B aligned).");

        // Verify phy0 (Stage 40, OS_FAMILY_NONE, parent_eth=eth0, reset_pin.gpio=phy_rst, phy_addr=1)
        uint ethPhandle = ethProps.GetProperty("phandle").GetProperty("value").GetUInt32();
        uint phyRstPhandle = nodes.GetProperty("phy_rst").GetProperty("properties")
            .GetProperty("phandle").GetProperty("value").GetUInt32();

        var phyNode = nodes.GetProperty("phy0");
        var phyProps = phyNode.GetProperty("properties");
        var phyHwProps = phyNode.GetProperty("nodes").GetProperty("hw-config").GetProperty("properties");
        var phyResetGpio = phyNode.GetProperty("nodes").GetProperty("hw-config").GetProperty("nodes")
            .GetProperty("reset_pin").GetProperty("properties").GetProperty("gpio").GetProperty("value").GetUInt32();

        Check(phyProps.GetProperty("compatible").GetProperty("value").GetString() == "motorcomm,yt8512h" &&
              phyProps.GetProperty("family").GetProperty("value").GetString() == "none" &&
              phyProps.GetProperty("init-level").GetProperty("value").GetUInt32() == (uint)InitLevel.External &&
              phyProps.GetProperty("parent").GetProperty("value").GetUInt32() == ethPhandle &&
              phyHwProps.GetProperty("parent_eth").GetProperty("value").GetUInt32() == ethPhandle &&
              phyResetGpio == phyRstPhandle &&
              phyHwProps.GetProperty("phy_addr").GetProperty("value").GetUInt32() == 1u &&
              phyHwProps.GetProperty("poll_interval_ms").GetProperty("value").GetUInt32() == 500u &&
              phyHwProps.GetProperty("auto_negotiate").GetProperty("value").GetUInt32() == 1u,
            "V1.3 phy0 DTB encoding mismatch.");

        // Verify typed_firmware.c static ETH device pool & zero custom sections
        Check(fwC.Contains("g_os_eth_devs[1u]", StringComparison.Ordinal) &&
              fwC.Contains("OS_FAMILY_ETH", StringComparison.Ordinal) &&
              fwC.Contains("stm32h7_eth_driver", StringComparison.Ordinal) &&
              fwC.Contains("yt8512h_driver", StringComparison.Ordinal) &&
              fwC.Contains("ETH_BASE", StringComparison.Ordinal) &&
              fwC.Contains("ETH_IRQn", StringComparison.Ordinal) &&
              fwC.Contains("LL_AHB1_GRP1_PERIPH_ETH1MAC", StringComparison.Ordinal) &&
              fwC.Contains("LL_AHB1_GRP1_PERIPH_ETH1TX", StringComparison.Ordinal) &&
              fwC.Contains("LL_AHB1_GRP1_PERIPH_ETH1RX", StringComparison.Ordinal) &&
              !fwC.Contains("__attribute__((section", StringComparison.Ordinal),
            "typed_firmware.c missing ETH/YT8512H descriptors, LL clock assertions, or contains custom linker section.");

        Check(devH.Contains("OS_ALIAS_ETH0", StringComparison.Ordinal), "devices.h missing OS_ALIAS_ETH0.");

        // Verify CSConfig derivation and baseline IOB/test symbols
        var cfg = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", profile, baseline: baseBaseline);
        Check(cfg.Find("OS_ETH").Value == "y" && !cfg.Find("OS_ETH").Editable &&
              cfg.Find("STM32H7_ETH").Value == "y" && !cfg.Find("STM32H7_ETH").Editable &&
              cfg.Find("YT8512H").Value == "y" && !cfg.Find("YT8512H").Editable &&
              cfg.Find("IOB_NBUFFERS").Value == "96" &&
              cfg.Find("IOB_NCHAINS").Value == "96" &&
              cfg.Find("TESTING_TYPED_ETH_TEST").Value == "y",
            "V1.3 CSConfig must derive read-only OS_ETH/STM32H7_ETH/YT8512H=y, IOB=96, TESTING_TYPED_ETH_TEST=y.");

        Console.WriteLine($"[INFO] V1.3 33-device board.dtb = {mainDtb.Length} B, board_b.dtb = {boardBDtb.Length} B.");
    }
    finally
    {
        temp.Delete(true);
    }
}

// 2. Positive: Chip-independence of YT8512H (zero ST/STM32 references in source & works with non-ST IEthMacNode + null resetPin)
{
    foreach (string file in Directory.EnumerateFiles(ytRoot, "*.*", SearchOption.AllDirectories))
    {
        if (file.Contains($"{Path.DirectorySeparatorChar}bin{Path.DirectorySeparatorChar}", StringComparison.OrdinalIgnoreCase) ||
            file.Contains($"{Path.DirectorySeparatorChar}obj{Path.DirectorySeparatorChar}", StringComparison.OrdinalIgnoreCase))
            continue;

        string text = File.ReadAllText(file);
        Check(!text.Contains("STM32", StringComparison.OrdinalIgnoreCase) &&
              !text.Contains("ST.STM32", StringComparison.OrdinalIgnoreCase) &&
              !text.Contains("stm32h7", StringComparison.OrdinalIgnoreCase),
            $"Chip-independent YT8512H file '{file}' must not reference STM32/ST.");
    }

    var fakeProf = LoadYtTestBoard("""
        using System.Collections.Generic;
        using System.Runtime.CompilerServices;
        using CSConfig.Hardware;
        using CSConfig.NuttX.Families;
        using Network.Devices.Yt8512h;
        using ST.STM32.STM32H7;
        using ST.STM32.STM32H7.Host;
        using ST.STM32.STM32H7.STM32H723;

        sealed record FakeEthMacNode : EthMacNodeBase
        {
            private static readonly CStruct Schema = new(
                new CType("fake_eth_driver_config_t", "<fake_eth.h>"),
                [new CField("dummy", new CInt(0u, CIntKind.U32))]);

            private static readonly DriverRef FakeDriver = new(
                Symbol: "fake_eth_driver",
                Compatible: "vendor,fake-eth",
                Header: "<fake_eth.h>",
                ConfigSymbol: "FAKE_ETH",
                Family: EthFamily.Ref,
                ConfigSchema: Schema,
                SupportsDma: true);

            public FakeEthMacNode(string name) : base(name)
            {
                MacAddress = "02:AA:BB:CC:DD:EE";
            }

            public override DriverRef Driver => FakeDriver;
            public override IEnumerable<ResourceUse> Resources => [];
            public override CValue HwConfig => Schema;
            public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
        }

        public sealed class FakeMacYtBoard : BoardDefinition
        {
            private static readonly H723ClockPlan Clk = new()
            {
                HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal, Pll1M = 4, Pll1N = 275, Pll1P = 1,
                SystemSource = SystemClockSource.Pll1P, CpuDivider = 1, AhbDivider = 2,
                Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
            };

            public override string Name => "eth-test-board";
            public override IChip Chip => STM32H723ZGT6.Chip;
            public override IClockPlan Clock => Clk;
            public override IEnumerable<IDeviceNode> Devices
            {
                get
                {
                    var fakeMac = new FakeEthMacNode("fake_eth0");
                    var standalonePhy = new Yt8512h("fake_phy0") { Parent = fakeMac, PhyAddress = 3, ResetPin = null, AutoNegotiate = false, PollIntervalMs = 250 };
                    return [fakeMac, standalonePhy];
                }
            }
            public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 32 * 1024) };
        }
        """);
    fakeProf.Validate();
    byte[] dtb = PlatformDtbWriter.Write(fakeProf.MainPlatform, FirmwareFingerprintEmitter.ComputeBytes(fakeProf));
    using var doc = JsonDocument.Parse(FdtDecoder.DecodeToJson(dtb));
    var phyHw = doc.RootElement.GetProperty("root").GetProperty("nodes").GetProperty("devices")
        .GetProperty("nodes").GetProperty("fake_phy0").GetProperty("nodes").GetProperty("hw-config").GetProperty("properties");
    Check(phyHw.GetProperty("phy_addr").GetProperty("value").GetUInt32() == 3u &&
          phyHw.GetProperty("auto_negotiate").GetProperty("value").GetUInt32() == 0u &&
          phyHw.GetProperty("poll_interval_ms").GetProperty("value").GetUInt32() == 250u &&
          phyHw.GetProperty("reset_pin").GetProperty("value").ValueKind == JsonValueKind.True,
        "YT8512H with non-ST IEthMacNode and null resetPin must encode cleanly.");
}

// 3. Negative: D2_SRAM budget > 32 KB -> OSCFG_MEMORY_BUDGET
{
    var clk = CreateH723EthClockPlan();
    // (16 + 16) * (32 + 1536) = 50,176 B > 32,768 B D2_SRAM
    ExpectProfileError("ETH descriptors exceeding 32 KB D2_SRAM", new CustomEthBoard(clk,
    [
        CreateValidV13Eth("eth_huge", rxDesc: 16, txDesc: 16)
    ]), "OSCFG_MEMORY_BUDGET");
}

// 4. Negative: Illegal RMII pin AF -> OSCFG_PIN_CONFLICT
{
    var clk = CreateH723EthClockPlan();
    ExpectProfileError("ETH illegal MDC pin PA9", new CustomEthBoard(clk,
    [
        new Eth("eth_bad_pin", h723.ETH)
        {
            Mdc = h723.PA9, Mdio = h723.PA2, RefClk = h723.PA1, CrsDv = h723.PA7,
            Rxd0 = h723.PC4, Rxd1 = h723.PC5, TxEn = h723.PB11, Txd0 = h723.PG13, Txd1 = h723.PG14
        }
    ]), "OSCFG_PIN_CONFLICT");
}

// 5. Negative: Duplicate ETH peripheral instance -> OSCFG_RESOURCE_CONFLICT
{
    var clk = CreateH723EthClockPlan();
    ExpectProfileError("Duplicate ETH instance", new CustomEthBoard(clk,
    [
        CreateValidV13Eth("eth0"),
        new Eth("eth1", h723.ETH)
        {
            Mdc = h723.PC1, Mdio = h723.PA2, RefClk = h723.PA1, CrsDv = h723.PA7,
            Rxd0 = h723.PC4, Rxd1 = h723.PC5, TxEn = h723.PG11, Txd0 = h723.PB12, Txd1 = h723.PB13
        }
    ]), "OSCFG_RESOURCE_CONFLICT");
}

// 6. Negative: phyAddress > 31 and invalid MAC / descriptor counts -> OSCFG_VALUE_RANGE
{
    bool caughtBadPhy = false;
    try
    {
        _ = LoadYtTestBoard("""
            using System.Collections.Generic;
            using CSConfig.Hardware;
            using CSConfig.NuttX.Families;
            using Network.Devices.Yt8512h;
            using ST.STM32.STM32H7;
            using ST.STM32.STM32H7.Host;
            using ST.STM32.STM32H7.STM32H723;

            public sealed class BadPhyAddrBoard : BoardDefinition
            {
                private static readonly PartSelection H7 = STM32H723ZGT6.Chip;
                private static readonly H723ClockPlan Clk = new()
                {
                    HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal, Pll1M = 4, Pll1N = 275, Pll1P = 1,
                    SystemSource = SystemClockSource.Pll1P, CpuDivider = 1, AhbDivider = 2,
                    Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
                };

                public override string Name => "eth-bad-phy";
                public override IChip Chip => H7;
                public override IClockPlan Clock => Clk;
                public override IEnumerable<IDeviceNode> Devices =>
                [
                    new Eth("eth0", H7.ETH)
                    {
                        Mdc = H7.PC1, Mdio = H7.PA2, RefClk = H7.PA1, CrsDv = H7.PA7,
                        Rxd0 = H7.PC4, Rxd1 = H7.PC5, TxEn = H7.PB11, Txd0 = H7.PG13, Txd1 = H7.PG14,
                        Phy = new Yt8512h("phy_bad") { PhyAddress = 32 }
                    }
                ];
                public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 32 * 1024) };
            }
            """);
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_VALUE_RANGE", StringComparison.Ordinal))
    {
        caughtBadPhy = true;
    }
    Check(caughtBadPhy, "Expected OSCFG_VALUE_RANGE for YT8512H phyAddress=32 > 31.");

    var clk = CreateH723EthClockPlan();
    ExpectProfileError("Multicast MAC address", new CustomEthBoard(clk,
    [
        CreateValidV13Eth("eth_mcast", macAddress: "01:00:5E:00:00:01")
    ]), "OSCFG_VALUE_RANGE");

    ExpectProfileError("Descriptor count < 2", new CustomEthBoard(clk,
    [
        CreateValidV13Eth("eth_desc1", rxDesc: 1, txDesc: 4)
    ]), "OSCFG_VALUE_RANGE");
}

// 7. Positive: Firmware.AlsoSupport(Eth.Support() + Yt8512h.Support()) + Derived board adding eth0/phy0
{
    const string reservedMainCs = """
        using System.Collections.Generic;
        using CSConfig.Hardware;
        using CSConfig.NuttX.Families;
        using Network.Devices.Yt8512h;
        using ST.STM32.STM32H7;
        using ST.STM32.STM32H7.Host;
        using ST.STM32.STM32H7.STM32H723;

        public class ReservedEthMainBoard : BoardDefinition
        {
            internal static readonly PartSelection H723 = STM32H723ZGT6.Chip;
            internal static readonly H723ClockPlan Clk = new()
            {
                HseCrystalHz = 8_000_000,
                Pll1Source = Pll1ClockSource.HseCrystal,
                Pll1M = 4, Pll1N = 275, Pll1P = 1,
                SystemSource = SystemClockSource.Pll1P,
                CpuDivider = 1, AhbDivider = 2,
                Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
            };

            public override string Name => "ics-stm32h723zg";
            public override IChip Chip => H723;
            public override IClockPlan Clock => Clk;
            public override IEnumerable<IDeviceNode> Devices =>
            [
                new Uart("uart0", H723.USART1) { Tx = H723.PA9, Rx = H723.PA10 }
            ];
            public override Aliases Aliases => [Alias.Required("debug", "uart0")];
            public override Chosen Chosen => new() { Console = "uart0" };
            public override FirmwareDecl Firmware => new()
            {
                Dtb = DtbPartition.Flash(0x080E0000, 32 * 1024),
                AlsoSupport =
                [
                    Gpio.Support(maxDevices: 1),
                    Eth.Support(maxDevices: 1),
                    Yt8512h.Support(maxDevices: 1)
                ],
                OptionalAliases =
                [
                    ("eth0", EthFamily.Ref)
                ]
            };
        }
        """;

    const string reservedDerivedCs = """
        using System.Collections.Generic;
        using CSConfig.Hardware;
        using CSConfig.NuttX.Families;
        using Network.Devices.Yt8512h;
        using ST.STM32.STM32H7;
        using ST.STM32.STM32H7.Host;

        public sealed class DerivedReservedEthBoard : DerivedBoard<ReservedEthMainBoard>
        {
            public override string Name => "eth-derived-reserved";
            public override IEnumerable<IDeviceNode> Devices
            {
                get
                {
                    var h7 = ReservedEthMainBoard.H723;
                    var phyRst = Gpio.Reset("phy_rst", h7.PF10.ActiveLow());
                    var eth0 = new Eth("eth0", h7.ETH)
                    {
                        Mdc = h7.PC1, Mdio = h7.PA2, RefClk = h7.PA1, CrsDv = h7.PA7,
                        Rxd0 = h7.PC4, Rxd1 = h7.PC5, TxEn = h7.PB11, Txd0 = h7.PG13, Txd1 = h7.PG14,
                        Phy = new Yt8512h("phy0") { PhyAddress = 1, ResetPin = phyRst }
                    };
                    return [Base.Device("uart0"), phyRst, eth0];
                }
            }

            public override Aliases Aliases =>
            [
                Alias.Bind("debug", "uart0"),
                Alias.Bind("eth0", "eth0")
            ];
        }
        """;

    var mainOnlyProf = LoadYtTestBoard(reservedMainCs);
    var fullProf = LoadYtTestBoard(reservedMainCs, reservedDerivedCs);
    fullProf.Validate();

    Check(FirmwareFingerprintEmitter.ComputeHex(mainOnlyProf) == FirmwareFingerprintEmitter.ComputeHex(fullProf),
        "AlsoSupport reserved ETH firmware fingerprint must be invariant when derived board adds eth0 + phy0.");

    var cfg = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", fullProf, baseline: baseBaseline);
    Check(cfg.Find("OS_ETH").Value == "y" && !cfg.Find("OS_ETH").Editable &&
          cfg.Find("STM32H7_ETH").Value == "y" && !cfg.Find("STM32H7_ETH").Editable &&
          cfg.Find("YT8512H").Value == "y" && !cfg.Find("YT8512H").Editable &&
          cfg.Find("OS_DMA").Value == "y" && !cfg.Find("OS_DMA").Editable,
        "Reserved ETH + YT8512H via AlsoSupport must derive read-only OS_ETH/STM32H7_ETH/YT8512H/OS_DMA=y.");
}

// 8. [GB1 #5] EthFamily.Support() preserves OS_DMA when extraConfigSymbols is supplied,
//    and BoardProfiles.DeriveRequirements() derives OS_DMA from RequestedTransports.Contains(Dma).
{
    var mergedSupport = EthFamily.Support(
        Eth.DriverRef,
        maxDevices: 1,
        extraConfigSymbols: ["NET_IGMP"]);
    Check(mergedSupport.ExtraConfigSymbols is not null &&
          mergedSupport.ExtraConfigSymbols.Contains("OS_DMA", StringComparer.Ordinal) &&
          mergedSupport.ExtraConfigSymbols.Contains("NET_IGMP", StringComparer.Ordinal),
        "EthFamily.Support() with caller extraConfigSymbols must merge OS_DMA.");

    var dmaOnlySupport = new DriverSupport(
        Eth.DriverRef,
        1u,
        new Dictionary<string, uint>(StringComparer.Ordinal) { [EthFamily.DevicesBudgetKey] = 1u },
        ExtraConfigSymbols: null,
        Source: new SourceRef("EthFamilyChecks.cs", "DmaTransportSupport"),
        RequestedTransports: [TransportMode.Dma]);
    var dmaOnlyProfile = HardwareProfile.From(new CustomEthSupportBoard(CreateH723EthClockPlan(), [dmaOnlySupport]));
    Check(dmaOnlyProfile.ConfigRequirements.Any(r => r.Symbol == "OS_DMA" && r.Required),
        "BoardProfiles.DeriveRequirements() must derive OS_DMA when DriverSupport.RequestedTransports includes TransportMode.Dma.");
}

Console.WriteLine("EthFamilyChecks passed.");

static H723ClockPlan CreateH723EthClockPlan() => new()
{
    HseCrystalHz = 8_000_000,
    Pll1Source = Pll1ClockSource.HseCrystal,
    Pll1M = 4, Pll1N = 275, Pll1P = 1,
    SystemSource = SystemClockSource.Pll1P,
    CpuDivider = 1, AhbDivider = 2,
    Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
};

static Eth CreateValidV13Eth(
    string name,
    byte rxDesc = 8,
    byte txDesc = 4,
    string? macAddress = null)
{
    var h7 = STM32H723ZGT6.Chip;
    return new Eth(name, h7.ETH)
    {
        Mdc = h7.PC1, Mdio = h7.PA2, RefClk = h7.PA1, CrsDv = h7.PA7,
        Rxd0 = h7.PC4, Rxd1 = h7.PC5, TxEn = h7.PB11, Txd0 = h7.PG13, Txd1 = h7.PG14,
        RxDescriptors = rxDesc, TxDescriptors = txDesc, MacAddress = macAddress
    };
}

static void ExpectProfileError(string label, BoardDefinition board, string expectedCategory)
{
    try
    {
        _ = HardwareProfile.From(board);
    }
    catch (InvalidDataException ex) when (ex.Message.Contains(expectedCategory, StringComparison.Ordinal))
    {
        return;
    }
    throw new InvalidDataException($"Expected {expectedCategory} for scenario '{label}'.");
}

static void Check(bool condition, string message)
{
    if (!condition)
        throw new InvalidDataException(message);
}

sealed class CustomEthBoard(H723ClockPlan clock, IReadOnlyList<IDeviceNode> devices) : BoardDefinition
{
    public override string Name => "eth-test-board";
    public override IChip Chip => STM32H723ZGT6.Chip;
    public override IClockPlan Clock => clock;
    public override IEnumerable<IDeviceNode> Devices => devices;
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 32 * 1024) };
}

sealed class CustomEthSupportBoard(H723ClockPlan clock, IReadOnlyList<DriverSupport> alsoSupport) : BoardDefinition
{
    public override string Name => "eth-support-board";
    public override IChip Chip => STM32H723ZGT6.Chip;
    public override IClockPlan Clock => clock;
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 32 * 1024),
        AlsoSupport = alsoSupport
    };
}
