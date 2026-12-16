#:project ../Config/CSConfig.Config.csproj
#:project ../Hardware/CSConfig.Hardware.csproj
#:project ../Hosting/CSConfig.Hosting.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:project ../../../../modules/ST/soc/stm32/h7/host/Stm32H7Host.csproj
using System.Diagnostics;
using System.Reflection;
using System.Text.Json;
using System.Text.Json.Nodes;
using CSConfig.Config;
using CSConfig.Hardware;
using CSConfig.Hosting;
using CSConfig.NuttX;
using CSConfig.NuttX.Families;
using CSConfig.NuttX.Families.Usb;
using CSConfig.Runtime;
using ST.STM32.STM32H7;
using ST.STM32.STM32H7.Host;
using ST.STM32.STM32H7.STM32H723;

string nuttxRoot = args.Length > 0
    ? Path.GetFullPath(args[0])
    : Path.GetFullPath(Path.Combine(Directory.GetCurrentDirectory(), "nuttx"));
string repoRoot = Path.GetFullPath(Path.Combine(nuttxRoot, ".."));
string baseBaseline = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "configs", "nsh.csconfig");
string h723BoardManifest = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "module.json");
string h723SocManifest = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "module.json");
var host = new NuttXHostAdapter();

// 1. Promptless driver & family symbol placement check (§5.7)
{
    var discoveredPromptless = BoardProfiles.DiscoverPromptlessDriverSymbols(repoRoot)
        .ToDictionary(x => x.Symbol, x => x.LogicalSource, StringComparer.Ordinal);
    foreach (var (sym, expectedSource) in new (string, string)[]
    {
        ("OS_DMA", "nuttx/drivers/typed/CSConfig.cs"),
        ("OS_UART", "nuttx/drivers/typed/uart/CSConfig.cs"),
        ("OS_SPI", "nuttx/drivers/typed/spi/CSConfig.cs"),
        ("OS_I2C", "nuttx/drivers/typed/i2c/CSConfig.cs"),
        ("OS_MTD", "nuttx/drivers/typed/mtd/CSConfig.cs"),
        ("OS_BLOCK", "nuttx/drivers/typed/block/CSConfig.cs"),
        ("OS_SDMMC", "nuttx/drivers/typed/sdmmc/CSConfig.cs"),
        ("OS_GPIO", "nuttx/drivers/typed/gpio/CSConfig.cs"),
        ("OS_PWM", "nuttx/drivers/typed/pwm/CSConfig.cs"),
        ("STM32H7_UART", "modules/ST/soc/stm32/h7/CSConfig.cs"),
        ("STM32H7_SPI", "modules/ST/soc/stm32/h7/CSConfig.cs"),
        ("STM32H7_I2C", "modules/ST/soc/stm32/h7/CSConfig.cs"),
        ("STM32H7_SDMMC", "modules/ST/soc/stm32/h7/CSConfig.cs"),
        ("STM32H7_FMC_SDRAM", "modules/ST/soc/stm32/h7/CSConfig.cs"),
        ("STM32H7_GPIO_DRIVER", "modules/ST/soc/stm32/h7/CSConfig.cs"),
        ("STM32H7_TIM", "modules/ST/soc/stm32/h7/CSConfig.cs"),
        ("STM32H7_PWM", "modules/ST/soc/stm32/h7/CSConfig.cs"),
    })
    {
        Check(discoveredPromptless.TryGetValue(sym, out string? actualSrc) &&
              string.Equals(actualSrc, expectedSource, StringComparison.Ordinal),
            $"Expected promptless bool symbol '{sym}' in '{expectedSource}', got '{actualSrc ?? "<missing>"}'");
    }
}

// 1b. Synthetic §5.7 driver tuning option visibility harness (decoupled from SoC debug symbols)
ConvertedConfig LoadSyntheticTuningVisibility(IHardwareFacts facts) => ConvertedConfig.Load(new SidecarLoadOptions
{
    EntrySource = "@test/driver_tuning_visibility",
    PrecompiledModules =
    [
        new ConfigModule("@test/driver_tuning_visibility", menu =>
        {
            var uartDrv = menu.Config<bool>("STM32H7_UART").Default(false);
            var spiDrv = menu.Config<bool>("STM32H7_SPI").Default(false);
            var sdmmcDrv = menu.Config<bool>("STM32H7_SDMMC").Default(false);
            foreach (var req in facts.Requirements.Values)
            {
                if (!req.Required)
                    continue;
                string sym = req.Symbol;
                AuthorBranches.Run(menu, () => new Symbol<bool>(sym).Value = true);
            }
            AuthorBranches.If(menu, () => uartDrv.Value, () => menu.Config("TEST_UART_TUNING", "Test UART tuning option", false));
            AuthorBranches.If(menu, () => spiDrv.Value, () => menu.Config("TEST_SPI_TUNING", "Test SPI tuning option", false));
            AuthorBranches.If(menu, () => sdmmcDrv.Value, () => menu.Config("TEST_SDMMC_TUNING", "Test SDMMC tuning option", false));
        })
    ],
    HardwareFacts = facts,
    SymbolFormat = NuttXSymbolFormat.Instance
});

// 2. Scenario A: Main board declares UART (with DMA), AlsoSupport is empty ->
//    OS_UART=y, STM32H7_UART=y, OS_DMA=y; OS_SPI=n, STM32H7_SPI=n, OS_MTD=n, W25QXX=n; all read-only with provenance!
{
    var profileA = HardwareProfile.From(new UartOnlyBoard(), mainSourceFile: "devicetree/board.cs");
    var cfgA = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", profileA, baseline: baseBaseline);

    Check(cfgA.Find("BOARD_LATE_INITIALIZE").Value == "y" && !cfgA.Find("BOARD_LATE_INITIALIZE").Editable,
        "Scenario A: BOARD_LATE_INITIALIZE must be automatically selected and locked by TYPED_DRIVER_FRAMEWORK");
    Check(cfgA.Find("OS_UART").Value == "y" && !cfgA.Find("OS_UART").Editable, "Scenario A: OS_UART=y and read-only");
    Check(cfgA.Find("STM32H7_UART").Value == "y" && !cfgA.Find("STM32H7_UART").Editable, "Scenario A: STM32H7_UART=y and read-only");
    Check(cfgA.Find("OS_DMA").Value == "y" && !cfgA.Find("OS_DMA").Editable, "Scenario A: OS_DMA=y and read-only");
    Check(cfgA.Find("OS_UART").ReadOnlyReason.Contains("uart0", StringComparison.Ordinal),
        $"Scenario A: OS_UART ReadOnlyReason must cite uart0, got '{cfgA.Find("OS_UART").ReadOnlyReason}'");
    Check(cfgA.Find("STM32H7_UART").ReadOnlyReason.Contains("uart0", StringComparison.Ordinal),
        $"Scenario A: STM32H7_UART ReadOnlyReason must cite uart0, got '{cfgA.Find("STM32H7_UART").ReadOnlyReason}'");
    Check(!cfgA.Sources.Any(s => s.Contains("DeviceTreeSymbols.cs", StringComparison.Ordinal)),
        "Macro F4: BoardProfiles must use canonical '@hardware/symbols' instead of phantom DeviceTreeSymbols.cs.");

    foreach (string disabledSym in new[] { "OS_SPI", "STM32H7_SPI", "OS_I2C", "STM32H7_I2C", "STM32H7_SDMMC", "OS_MTD", "OS_BLOCK", "OS_SDMMC", "OS_GPIO", "STM32H7_GPIO_DRIVER", "OS_PWM", "STM32H7_TIM", "STM32H7_PWM", "W25QXX" })
    {
        var node = cfgA.Find(disabledSym);
        Check(node.Value == "n" && !node.Editable &&
              cfgA.Session.Find(node.SessionKey)?.IsReadOnly == true &&
              node.ReadOnlyReason.Contains("board.cs", StringComparison.Ordinal),
            $"Scenario A: {disabledSym} must be 'n', read-only, and display board.cs provenance (got Value='{node.Value}', Editable={node.Editable}, Reason='{node.ReadOnlyReason}')");
        Reject(() => cfgA.SetValue(node, "y"));
        Reject(() => cfgA.SetValues(new Dictionary<string, string> { [disabledSym] = "y" }));
    }

    Reject(() => cfgA.SetValue(cfgA.Find("OS_UART"), "n"));
    Reject(() => cfgA.SetValues(new Dictionary<string, string> { ["OS_UART"] = "n" }));
    Reject(() => cfgA.SetValues(new Dictionary<string, string> { ["STM32H7_UART"] = "n" }));

    // Driver tuning option visibility (§5.7): TEST_UART_TUNING visible+editable, TEST_SPI_TUNING & TEST_SDMMC_TUNING hidden+inactive
    {
        var tuningA = LoadSyntheticTuningVisibility(cfgA.HardwareFacts!);
        Check(tuningA.Find("TEST_UART_TUNING").Visible && tuningA.Find("TEST_UART_TUNING").Editable,
            "Scenario A: TEST_UART_TUNING must be visible and editable when STM32H7_UART=y");
        Check(!tuningA.Find("TEST_SPI_TUNING").Visible && !tuningA.Find("TEST_SPI_TUNING").Editable,
            "Scenario A: TEST_SPI_TUNING must be hidden when STM32H7_SPI=n");
        Check(!tuningA.Find("TEST_SDMMC_TUNING").Visible && !tuningA.Find("TEST_SDMMC_TUNING").Editable,
            "Scenario A: TEST_SDMMC_TUNING must be hidden when STM32H7_SDMMC=n");
    }

    string headerA = ExportHeaderText(host, cfgA);
    Check(headerA.Contains("#define CONFIG_OS_UART 1", StringComparison.Ordinal) &&
          headerA.Contains("#define CONFIG_STM32H7_UART 1", StringComparison.Ordinal) &&
          headerA.Contains("#define CONFIG_OS_DMA 1", StringComparison.Ordinal) &&
          !headerA.Contains("CONFIG_OS_SPI", StringComparison.Ordinal) &&
          !headerA.Contains("CONFIG_STM32H7_SPI", StringComparison.Ordinal) &&
          !headerA.Contains("CONFIG_STM32H7_SDMMC", StringComparison.Ordinal) &&
          !headerA.Contains("CONFIG_OS_MTD", StringComparison.Ordinal) &&
          !headerA.Contains("CONFIG_OS_BLOCK", StringComparison.Ordinal) &&
          !headerA.Contains("CONFIG_OS_SDMMC", StringComparison.Ordinal) &&
          !headerA.Contains("CONFIG_W25QXX", StringComparison.Ordinal),
        "Scenario A: config.h must define only included UART+DMA driver symbols");
}

// 3. Scenario B: Main board declares UART (IRQ only, no DMA) + Firmware.AlsoSupport lists SPI + W25Qxx ->
//    OS_UART=y, STM32H7_UART=y, OS_SPI=y, STM32H7_SPI=y, OS_MTD=y, W25QXX=y, OS_DMA=n; menuconfig shows AlsoSupport[i] provenance!
{
    var profileB = HardwareProfile.From(new UartPlusReservedSpiW25qBoard(), mainSourceFile: "devicetree/board.cs");
    var cfgB = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", profileB, baseline: baseBaseline);

    foreach (var (sym, expectedProv) in new (string, string)[]
    {
        ("OS_UART", "uart0"),
        ("STM32H7_UART", "uart0"),
        ("OS_SPI", "Firmware.AlsoSupport[0] (STM32H7_SPI)"),
        ("STM32H7_SPI", "Firmware.AlsoSupport[0] (STM32H7_SPI)"),
        ("OS_MTD", "Firmware.AlsoSupport[1] (W25QXX)"),
        ("W25QXX", "Firmware.AlsoSupport[1] (W25QXX)"),
    })
    {
        var node = cfgB.Find(sym);
        var field = cfgB.Session.Find(node.SessionKey);
        Check(node.Value == "y" && !node.Editable && field?.IsReadOnly == true,
            $"Scenario B: {sym} must be 'y' and read-only in session");
        Check(node.ReadOnlyReason.Contains(expectedProv, StringComparison.Ordinal) &&
              field!.RequiredBy.Any(s => s.Contains(expectedProv, StringComparison.Ordinal)) &&
              cfgB.HardwareFacts!.Requirements[sym].Reason!.Contains(expectedProv, StringComparison.Ordinal),
            $"Scenario B: {sym} must expose provenance '{expectedProv}' in menuconfig ReadOnlyReason/RequiredBy/HardwareFacts (got '{node.ReadOnlyReason}')");
        Reject(() => cfgB.SetValue(node, "n"));
        Reject(() => cfgB.SetValues(new Dictionary<string, string> { [sym] = "n" }));
    }

    // No device requested DMA and AlsoSupport did not request DMA -> OS_DMA=n and read-only!
    Check(cfgB.Find("OS_DMA").Value == "n" && !cfgB.Find("OS_DMA").Editable,
        "Scenario B: OS_DMA must be 'n' and read-only when neither Devices nor AlsoSupport uses DMA");
    Reject(() => cfgB.SetValues(new Dictionary<string, string> { ["OS_DMA"] = "y" }));

    // TEST_SPI_TUNING wakes up and is editable now that STM32H7_SPI=y!
    {
        var tuningB = LoadSyntheticTuningVisibility(cfgB.HardwareFacts!);
        Check(tuningB.Find("TEST_SPI_TUNING").Visible && tuningB.Find("TEST_SPI_TUNING").Editable,
            "Scenario B: TEST_SPI_TUNING must wake up and become editable when STM32H7_SPI=y");
    }

    string headerB = ExportHeaderText(host, cfgB);
    Check(headerB.Contains("#define CONFIG_OS_UART 1", StringComparison.Ordinal) &&
          headerB.Contains("#define CONFIG_STM32H7_UART 1", StringComparison.Ordinal) &&
          headerB.Contains("#define CONFIG_OS_SPI 1", StringComparison.Ordinal) &&
          headerB.Contains("#define CONFIG_STM32H7_SPI 1", StringComparison.Ordinal) &&
          headerB.Contains("#define CONFIG_OS_MTD 1", StringComparison.Ordinal) &&
          headerB.Contains("#define CONFIG_W25QXX 1", StringComparison.Ordinal) &&
          !headerB.Contains("CONFIG_OS_DMA", StringComparison.Ordinal),
        "Scenario B: config.h must define UART + reserved SPI + W25QXX and omit OS_DMA");

    // Verify exact driver private pool sizing: real Uart emits priv pool [1u],
    // while synthetic mock DriverRefs with PrivStateType == null emit 0u/0u/0u.
    byte[] fpB = FirmwareFingerprintEmitter.ComputeBytes(profileB);
    byte[] dtbB = PlatformDtbWriter.Write(profileB.MainPlatform, fpB);
    string fwB = TypedFirmwareEmitter.Emit(profileB, (uint)dtbB.Length);
    Check(fwB.Contains("static stm32h7_uart_priv_storage g_os_drv_priv_stm32h7_uart_driver[1u];", StringComparison.Ordinal) &&
          fwB.Contains(".priv_pool = (uint8_t *)g_os_drv_priv_stm32h7_uart_driver,\n    .priv_pool_cap = 1u,\n    .priv_stride = (uint32_t)sizeof(stm32h7_uart_priv_storage)", StringComparison.Ordinal) &&
          fwB.Contains(".priv_pool = NULL,\n    .priv_pool_cap = 0u,\n    .priv_stride = 0u", StringComparison.Ordinal) &&
          !fwB.Contains("g_os_drv_priv_stm32h7_spi_driver", StringComparison.Ordinal) &&
          !fwB.Contains("g_os_drv_priv_w25qxx_driver", StringComparison.Ordinal),
        "Scenario B: typed_firmware.c must emit priv pool for real Stm32H7Uart and NULL for PrivStateType==null mocks.");
}

// 4. Scenario C: Neither Devices nor AlsoSupport has UART/SPI/W25Qxx -> all driver/family symbols are 'n' and uncompiled!
{
    var profileC = HardwareProfile.From(new EmptyPeripheralsBoard(), mainSourceFile: "devicetree/board.cs");
    var cfgC = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", profileC);

    foreach (string sym in new[] { "OS_UART", "STM32H7_UART", "OS_SPI", "STM32H7_SPI", "OS_I2C", "STM32H7_I2C", "STM32H7_SDMMC", "OS_MTD", "OS_BLOCK", "OS_SDMMC", "OS_GPIO", "STM32H7_GPIO_DRIVER", "W25QXX", "OS_DMA" })
    {
        var node = cfgC.Find(sym);
        Check(node.Value == "n" && !node.Editable,
            $"Scenario C: {sym} must be 'n' and read-only when unused (got Value='{node.Value}', Editable={node.Editable})");
        Reject(() => cfgC.SetValues(new Dictionary<string, string> { [sym] = "y" }));
    }

    string headerC = ExportHeaderText(host, cfgC);
    foreach (string macro in new[] { "CONFIG_OS_UART", "CONFIG_STM32H7_UART", "CONFIG_OS_SPI", "CONFIG_STM32H7_SPI", "CONFIG_OS_I2C", "CONFIG_STM32H7_I2C", "CONFIG_STM32H7_SDMMC", "CONFIG_OS_MTD", "CONFIG_OS_BLOCK", "CONFIG_OS_SDMMC", "CONFIG_OS_GPIO", "CONFIG_STM32H7_GPIO_DRIVER", "CONFIG_W25QXX", "CONFIG_OS_DMA" })
    {
        Check(!headerC.Contains(macro, StringComparison.Ordinal),
            $"Scenario C: unused driver symbol {macro} must not be defined in config.h");
    }
}

// 4b. Scenario D ([D-7] & [D-9]): Real Stm32H7Sdmmc in Devices & Firmware.AlsoSupport
//     derives STM32H7_SDMMC=y, OS_BLOCK=y, OS_SDMMC=y, and conditionally OS_DMA=y only when TransportMode.Dma is selected.
{
    var profileDma = HardwareProfile.From(new RealSdmmcBoard(TransportMode.Dma), mainSourceFile: "devicetree/board.cs");
    var cfgDma = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", profileDma, baseline: baseBaseline);
    foreach (string sym in new[] { "STM32H7_SDMMC", "OS_BLOCK", "OS_SDMMC", "OS_DMA" })
    {
        var node = cfgDma.Find(sym);
        Check(node.Value == "y" && !node.Editable &&
              node.ReadOnlyReason.Contains("sd0", StringComparison.Ordinal),
            $"Scenario D1 (IDMA): {sym} must be 'y', read-only, and cite sd0 (got Value='{node.Value}', Reason='{node.ReadOnlyReason}')");
        Reject(() => cfgDma.SetValue(node, "n"));
    }
    {
        var tuningDma = LoadSyntheticTuningVisibility(cfgDma.HardwareFacts!);
        Check(tuningDma.Find("TEST_SDMMC_TUNING").Visible && tuningDma.Find("TEST_SDMMC_TUNING").Editable,
            "Scenario D1 (IDMA): TEST_SDMMC_TUNING must become visible and editable when STM32H7_SDMMC=y");
    }
    string headerDma = ExportHeaderText(host, cfgDma);
    Check(headerDma.Contains("#define CONFIG_STM32H7_SDMMC 1", StringComparison.Ordinal) &&
          headerDma.Contains("#define CONFIG_OS_BLOCK 1", StringComparison.Ordinal) &&
          headerDma.Contains("#define CONFIG_OS_SDMMC 1", StringComparison.Ordinal) &&
          headerDma.Contains("#define CONFIG_OS_DMA 1", StringComparison.Ordinal),
        "Scenario D1 (IDMA): config.h must define CONFIG_STM32H7_SDMMC, CONFIG_OS_BLOCK, CONFIG_OS_SDMMC, and CONFIG_OS_DMA");

    var profilePoll = HardwareProfile.From(new RealSdmmcBoard(TransportMode.Poll), mainSourceFile: "devicetree/board.cs");
    var cfgPoll = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", profilePoll, baseline: baseBaseline);
    Check(cfgPoll.Find("STM32H7_SDMMC").Value == "y" && !cfgPoll.Find("STM32H7_SDMMC").Editable, "Scenario D2 (Poll): STM32H7_SDMMC=y");
    Check(cfgPoll.Find("OS_BLOCK").Value == "y" && !cfgPoll.Find("OS_BLOCK").Editable, "Scenario D2 (Poll): OS_BLOCK=y");
    Check(cfgPoll.Find("OS_SDMMC").Value == "y" && !cfgPoll.Find("OS_SDMMC").Editable, "Scenario D2 (Poll): OS_SDMMC=y");
    Check(cfgPoll.Find("OS_DMA").Value == "n" && !cfgPoll.Find("OS_DMA").Editable,
        "Scenario D2 (Poll): OS_DMA must remain 'n' when SDMMC uses Poll and no other device uses DMA");
    string headerPoll = ExportHeaderText(host, cfgPoll);
    Check(headerPoll.Contains("#define CONFIG_STM32H7_SDMMC 1", StringComparison.Ordinal) &&
          headerPoll.Contains("#define CONFIG_OS_BLOCK 1", StringComparison.Ordinal) &&
          headerPoll.Contains("#define CONFIG_OS_SDMMC 1", StringComparison.Ordinal) &&
          !headerPoll.Contains("CONFIG_OS_DMA", StringComparison.Ordinal),
        "Scenario D2 (Poll): config.h must omit CONFIG_OS_DMA");

    var profileAlsoDma = HardwareProfile.From(new ReservedSdmmcOnlyBoard(TransportMode.Dma), mainSourceFile: "devicetree/board.cs");
    var cfgAlsoDma = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", profileAlsoDma, baseline: baseBaseline);
    foreach (string sym in new[] { "STM32H7_SDMMC", "OS_BLOCK", "OS_SDMMC", "OS_DMA" })
    {
        var node = cfgAlsoDma.Find(sym);
        Check(node.Value == "y" && !node.Editable &&
              node.ReadOnlyReason.Contains("Firmware.AlsoSupport[0] (STM32H7_SDMMC)", StringComparison.Ordinal),
            $"Scenario D3 ([D-9] AlsoSupport Dma): {sym} must be 'y' with AlsoSupport provenance (got '{node.ReadOnlyReason}')");
    }

    var profileAlsoIrq = HardwareProfile.From(new ReservedSdmmcOnlyBoard(TransportMode.Irq), mainSourceFile: "devicetree/board.cs");
    var cfgAlsoIrq = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", profileAlsoIrq, baseline: baseBaseline);
    Check(cfgAlsoIrq.Find("STM32H7_SDMMC").Value == "y" &&
          cfgAlsoIrq.Find("OS_BLOCK").Value == "y" && cfgAlsoIrq.Find("OS_SDMMC").Value == "y" &&
          cfgAlsoIrq.Find("OS_DMA").Value == "n",
        "Scenario D4 ([D-9] AlsoSupport Irq): STM32H7_SDMMC=y, OS_BLOCK=y, OS_SDMMC=y, OS_DMA=n");

    // D6: OS_SDMMC depends on OS_BLOCK in CSConfig menu & Kconfig — OS_SDMMC without OS_BLOCK is inactive & rejected
    {
        string sdmmcKconfig = File.ReadAllText(Path.Combine(nuttxRoot, "drivers", "typed", "sdmmc", "Kconfig"));
        string sdmmcCsConfig = File.ReadAllText(Path.Combine(nuttxRoot, "drivers", "typed", "sdmmc", "CSConfig.cs"));
        Check(sdmmcKconfig.Contains("depends on OS_BLOCK", StringComparison.Ordinal),
            "D6: sdmmc/Kconfig must declare 'depends on OS_BLOCK'.");
        Check(sdmmcCsConfig.Contains("Symbols.OsBlock.Value", StringComparison.Ordinal),
            "D6: sdmmc/CSConfig.cs must gate OS_SDMMC on Symbols.OsBlock.Value.");

        var simCfg = BoardProfiles.LoadBoard(nuttxRoot, "sim:nsh");
        simCfg.SetValues(new Dictionary<string, string> { ["TYPED_DRIVER_FRAMEWORK"] = "y" });
        var sdmmcNode = simCfg.Find("OS_SDMMC");
        Check(simCfg.Find("OS_BLOCK").Value == "n" &&
              sdmmcNode.Value == "n" &&
              !sdmmcNode.Editable &&
              sdmmcNode.Reason.Contains("OsBlock", StringComparison.Ordinal),
            $"D6: OS_SDMMC must be inactive with OS_BLOCK dependency when OS_BLOCK=n (got Value='{sdmmcNode.Value}', Editable={sdmmcNode.Editable}, Reason='{sdmmcNode.Reason}')");
        Reject(() => simCfg.SetValues(new Dictionary<string, string> { ["OS_SDMMC"] = "y" }));
    }
}

// 4c. D3 & C5: Hardware requirements NEVER bypass catalog Kconfig 'depends on'
//     (OS_ETH & OS_USB_NET prerequisites) and mutual-exclusion constraints (SMP/NET_VLAN/RTC/RNG/TIMER).
{
    var ethProfile = HardwareProfile.From(new RealEthOnlyBoard(), mainSourceFile: "devicetree/board.cs");
    var usbNetProfile = HardwareProfile.From(new RealUsbNetOnlyBoard(), mainSourceFile: "devicetree/board.cs");

    string d3TmpDir = Directory.CreateTempSubdirectory("csconfig-d3-prereq-").FullName;
    try
    {
        string WriteBaseline(string name, string json)
        {
            string path = Path.Combine(d3TmpDir, name + ".csconfig");
            File.WriteAllText(path, json);
            return path;
        }

        // Positive: EthMac with NET + SCHED_HPWORK + SCHED_LPWORK succeeds
        string ethOkPath = WriteBaseline("eth-ok", """{"kind":"baseline","values":{"CONFIG_EXPERIMENTAL":true,"CONFIG_NET":true,"CONFIG_SCHED_HPWORK":true,"CONFIG_SCHED_LPWORK":true}}""");
        var ethCfg = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", ethProfile, baseline: ethOkPath);
        Check(ethCfg.Find("OS_ETH").Value == "y" && !ethCfg.Find("OS_ETH").Editable,
            "D3: OS_ETH must be 'y' and read-only when NET + SCHED_HPWORK + SCHED_LPWORK are enabled.");

        // Interactive disabling of NET or SCHED_LPWORK on an EthMac board must be rejected and rolled back
        RejectWithMessage(() => ethCfg.SetValues(new Dictionary<string, string> { ["NET"] = "n" }), "CONFIG_OS_ETH");
        RejectWithMessage(() => ethCfg.SetValues(new Dictionary<string, string> { ["SCHED_LPWORK"] = "n" }), "CONFIG_OS_ETH");
        Check(ethCfg.Find("NET").Value == "y" && ethCfg.Find("SCHED_LPWORK").Value == "y" && ethCfg.Find("OS_ETH").Value == "y",
            "D3: Rejected prerequisite disable must roll back cleanly.");

        // Negative: EthMac without NET or without SCHED_LPWORK fails fast at CSConfig load time
        string noNetPath = WriteBaseline("no-net", """{"kind":"baseline","values":{"CONFIG_EXPERIMENTAL":true,"CONFIG_SCHED_HPWORK":true,"CONFIG_SCHED_LPWORK":true}}""");
        string noLpworkPath = WriteBaseline("no-lpwork", """{"kind":"baseline","values":{"CONFIG_EXPERIMENTAL":true,"CONFIG_NET":true,"CONFIG_SCHED_HPWORK":true}}""");
        RejectWithMessage(() => BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", ethProfile, baseline: noNetPath), "CONFIG_OS_ETH");
        RejectWithMessage(() => BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", ethProfile, baseline: noLpworkPath), "CONFIG_OS_ETH");

        // Positive: UsbNet with NET + SCHED_HPWORK (and WITHOUT SCHED_LPWORK, matching H743) succeeds
        var usbNetCfg = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", usbNetProfile, baseline: noLpworkPath);
        Check(usbNetCfg.Find("OS_USB_NET").Value == "y" && !usbNetCfg.Find("OS_USB_NET").Editable &&
              usbNetCfg.Find("SCHED_LPWORK").Value == "n",
            "D3: OS_USB_NET must succeed with NET + SCHED_HPWORK even when SCHED_LPWORK=n.");

        // Interactive disabling of NET or SCHED_HPWORK on a UsbNet board must be rejected and rolled back
        RejectWithMessage(() => usbNetCfg.SetValues(new Dictionary<string, string> { ["NET"] = "n" }), "CONFIG_OS_USB_NET");
        RejectWithMessage(() => usbNetCfg.SetValues(new Dictionary<string, string> { ["SCHED_HPWORK"] = "n" }), "CONFIG_OS_USB_NET");
        Check(usbNetCfg.Find("NET").Value == "y" && usbNetCfg.Find("SCHED_HPWORK").Value == "y" && usbNetCfg.Find("OS_USB_NET").Value == "y",
            "D3: Rejected UsbNet prerequisite disable must roll back cleanly.");

        // Negative: UsbNet without NET or without SCHED_HPWORK fails fast at CSConfig load time
        string noHpworkPath = WriteBaseline("no-hpwork", """{"kind":"baseline","values":{"CONFIG_EXPERIMENTAL":true,"CONFIG_NET":true}}""");
        RejectWithMessage(() => BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", usbNetProfile, baseline: noNetPath), "CONFIG_OS_USB_NET");
        RejectWithMessage(() => BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", usbNetProfile, baseline: noHpworkPath), "CONFIG_OS_USB_NET");

        // C5: Kconfig & CSConfig.cs enablement (BUILD_FLAT required; SMP allowed) and mutual-exclusion constraints
        string typedKconfig = File.ReadAllText(Path.Combine(nuttxRoot, "drivers", "typed", "Kconfig"));
        string typedCsConfig = File.ReadAllText(Path.Combine(nuttxRoot, "drivers", "typed", "CSConfig.cs"));
        Check(typedKconfig.Contains("depends on BUILD_FLAT", StringComparison.Ordinal) &&
              !typedKconfig.Contains("!SMP", StringComparison.Ordinal) &&
              typedCsConfig.Contains("if (Symbols.BuildFlat.Value)", StringComparison.Ordinal) &&
              !typedCsConfig.Contains("!Symbols.Smp.Value", StringComparison.Ordinal),
            "C5: typed/{Kconfig,CSConfig.cs} must require BUILD_FLAT without blocking SMP.");
        Check(File.ReadAllText(Path.Combine(nuttxRoot, "drivers", "typed", "net", "Kconfig")).Contains("!NET_VLAN", StringComparison.Ordinal) &&
              File.ReadAllText(Path.Combine(nuttxRoot, "drivers", "typed", "net", "CSConfig.cs")).Contains("!Symbols.NetVlan.Value", StringComparison.Ordinal),
            "C5: typed/net/{Kconfig,CSConfig.cs} must require !NET_VLAN.");
        Check(File.ReadAllText(Path.Combine(nuttxRoot, "drivers", "typed", "usb", "Kconfig")).Contains("!NET_VLAN", StringComparison.Ordinal) &&
              File.ReadAllText(Path.Combine(nuttxRoot, "drivers", "typed", "usb", "CSConfig.cs")).Contains("!Symbols.NetVlan.Value", StringComparison.Ordinal),
            "C5: typed/usb/{Kconfig,CSConfig.cs} must require !NET_VLAN.");
        Check(File.ReadAllText(Path.Combine(nuttxRoot, "drivers", "typed", "rtc", "Kconfig")).Contains("depends on !RTC", StringComparison.Ordinal) &&
              File.ReadAllText(Path.Combine(nuttxRoot, "drivers", "typed", "rtc", "CSConfig.cs")).Contains("UpstreamRtc", StringComparison.Ordinal),
            "C5: typed/rtc/{Kconfig,CSConfig.cs} must require !RTC.");
        Check(File.ReadAllText(Path.Combine(nuttxRoot, "drivers", "typed", "rng", "Kconfig")).Contains("depends on !DEV_RANDOM && !DEV_URANDOM_ARCH", StringComparison.Ordinal) &&
              File.ReadAllText(Path.Combine(nuttxRoot, "drivers", "typed", "rng", "CSConfig.cs")).Contains("UpstreamDevRandom", StringComparison.Ordinal),
            "C5: typed/rng/{Kconfig,CSConfig.cs} must require !DEV_RANDOM && !DEV_URANDOM_ARCH.");
        Check(File.ReadAllText(Path.Combine(nuttxRoot, "drivers", "typed", "timer", "Kconfig")).Contains("depends on (!TIMER || TIMER_ARCH) && !ONESHOT && !CAPTURE && !SENSORS_QENCODER", StringComparison.Ordinal) &&
              File.ReadAllText(Path.Combine(nuttxRoot, "drivers", "typed", "timer", "CSConfig.cs")).Contains("UpstreamOneshot", StringComparison.Ordinal),
            "C5: typed/timer/{Kconfig,CSConfig.cs} must require (!TIMER || TIMER_ARCH) && !ONESHOT && !CAPTURE && !SENSORS_QENCODER.");

        // C5a: NET_VLAN=y rejects OS_ETH and OS_USB_NET (both baseline load and interactive SetValues)
        string ethVlanPath = WriteBaseline("eth-vlan", """{"kind":"baseline","values":{"CONFIG_EXPERIMENTAL":true,"CONFIG_NET":true,"CONFIG_NET_VLAN":true,"CONFIG_SCHED_HPWORK":true,"CONFIG_SCHED_LPWORK":true}}""");
        string usbNetVlanPath = WriteBaseline("usb-net-vlan", """{"kind":"baseline","values":{"CONFIG_EXPERIMENTAL":true,"CONFIG_NET":true,"CONFIG_NET_VLAN":true,"CONFIG_SCHED_HPWORK":true}}""");
        RejectWithMessage(() => BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", ethProfile, baseline: ethVlanPath), "CONFIG_OS_ETH");
        RejectWithMessage(() => BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", usbNetProfile, baseline: usbNetVlanPath), "CONFIG_OS_USB_NET");
        RejectWithMessage(() => ethCfg.SetValues(new Dictionary<string, string> { ["NET_VLAN"] = "y" }), "CONFIG_OS_ETH");
        RejectWithMessage(() => usbNetCfg.SetValues(new Dictionary<string, string> { ["NET_VLAN"] = "y" }), "CONFIG_OS_USB_NET");
        Check(ethCfg.Find("NET_VLAN").Value == "n" && usbNetCfg.Find("NET_VLAN").Value == "n",
            "C5: Rejected NET_VLAN=y must roll back cleanly.");

        // C5b & C5c: TYPED_DRIVER_FRAMEWORK + driver families load cleanly under BOTH SMP=n and SMP=y
        // (while BUILD_FLAT=n continues to reject TYPED_DRIVER_FRAMEWORK), and upstream legacy driver symbols
        // (RTC, DEV_RANDOM, DEV_URANDOM_ARCH, TIMER/!TIMER_ARCH, ONESHOT, CAPTURE, SENSORS_QENCODER)
        // reject the corresponding typed families (OS_RTC, OS_RNG, OS_TIMER) at CSConfig load time.
        var upstreamConflictModule = new ConfigModule("@test/c5_conflicts", menu =>
        {
            foreach (string sym in new[] { "RTC", "DEV_RANDOM", "DEV_URANDOM_ARCH", "TIMER", "TIMER_ARCH", "ONESHOT", "CAPTURE", "SENSORS_QENCODER" })
                menu.Config<bool>(sym).Prompt(sym).Default(false);
        });
        ConvertedConfig LoadWithConflicts(
            string requiredFamilySym,
            IReadOnlyDictionary<string, string> conflictSettings,
            IReadOnlyDictionary<string, HardwareSymbolFact>? hwSymbols = null)
        {
            var baselineVals = new Dictionary<string, string>(StringComparer.Ordinal)
            {
                ["ARCH_SIM"] = "y",
                ["BUILD_FLAT"] = "y",
                ["TYPED_DRIVER_FRAMEWORK"] = "y"
            };
            foreach (var kv in conflictSettings)
                baselineVals[kv.Key] = kv.Value;

            var syms = new Dictionary<string, HardwareSymbolFact>(StringComparer.Ordinal)
            {
                [requiredFamilySym] = new(requiredFamilySym, ConfigValueType.Bool, "y", "c5-test")
            };
            if (hwSymbols != null)
            {
                foreach (var kv in hwSymbols)
                    syms[kv.Key] = kv.Value;
            }

            var reqs = new Dictionary<string, HardwareRequirementFact>(StringComparer.Ordinal)
            {
                ["TYPED_DRIVER_FRAMEWORK"] = new("TYPED_DRIVER_FRAMEWORK", true, true, ["c5-test"]),
                [requiredFamilySym] = new(requiredFamilySym, true, true, ["c5-test"])
            };
            return ConvertedConfig.Load(new SidecarLoadOptions
            {
                EntrySource = "nuttx/CSConfig.cs",
                Roots =
                [
                    new SidecarRootSpec("nuttx", nuttxRoot),
                    new SidecarRootSpec("apps", Path.Combine(repoRoot, "apps"))
                ],
                ExternalSymbolsPath = Path.Combine(nuttxRoot, "tools", "CSConfig", "Convert", "ExternalSymbols.txt"),
                BaselineSettings = baselineVals,
                BaselineValuesAreDecoded = true,
                HardwareFacts = new TestC5HardwareFacts(reqs, syms),
                SymbolFormat = NuttXSymbolFormat.Instance,
                MountPrefixes = new Dictionary<ConfigMount, string> { [ConfigMount.Applications] = "apps/" },
                MountFallbackSources = new Dictionary<ConfigMount, string>
                {
                    [ConfigMount.ExternalKernel] = "nuttx/dummy/CSConfig.cs",
                    [ConfigMount.ExternalApplications] = "nuttx/dummy/CSConfig.cs"
                },
                AdditionalModules = [upstreamConflictModule],
                AdditionalRootSources = ["@test/c5_conflicts"]
            });
        }

        // C5b: TYPED_DRIVER_FRAMEWORK + driver families load cleanly under BOTH SMP=n and SMP=y
        // (with real nuttx/sched/CSConfig.cs SMP active), while BUILD_FLAT=n rejects TYPED_DRIVER_FRAMEWORK.
        var smpHwSyms = new Dictionary<string, HardwareSymbolFact>(StringComparer.Ordinal)
        {
            ["ARCH_HAVE_MULTICPU"] = new("ARCH_HAVE_MULTICPU", ConfigValueType.Bool, "y", "c5-test"),
            ["ARCH_HAVE_TESTSET"] = new("ARCH_HAVE_TESTSET", ConfigValueType.Bool, "y", "c5-test"),
            ["ARCH_HAVE_INTERRUPTSTACK"] = new("ARCH_HAVE_INTERRUPTSTACK", ConfigValueType.Bool, "y", "c5-test"),
            ["ARCH_INTERRUPTSTACK"] = new("ARCH_INTERRUPTSTACK", ConfigValueType.Int, "2048", "c5-test"),
            ["ARCH_HAVE_MPU"] = new("ARCH_HAVE_MPU", ConfigValueType.Bool, "y", "c5-test"),
            ["OS_DMA"] = new("OS_DMA", ConfigValueType.Bool, "y", "c5-test")
        };
        foreach (string famSym in new[] { "OS_RTC", "OS_UART", "OS_GPIO", "OS_TIMER", "OS_WDT", "OS_JPEG", "OS_USB_DEV", "OS_SPI", "OS_I2C" })
        {
            var upCfg = LoadWithConflicts(famSym, new Dictionary<string, string>(), smpHwSyms);
            Check(upCfg.Find("SMP").Value == "n" &&
                  upCfg.Find("TYPED_DRIVER_FRAMEWORK").Value == "y" &&
                  upCfg.Find(famSym).Value == "y",
                $"C5: TYPED_DRIVER_FRAMEWORK + {famSym} must load cleanly on SMP-capable arch when SMP=n.");

            var smpCfg = LoadWithConflicts(famSym, new Dictionary<string, string> { ["SMP"] = "y" }, smpHwSyms);
            Check(smpCfg.Find("SMP").Value == "y" &&
                  smpCfg.Find("TYPED_DRIVER_FRAMEWORK").Value == "y" &&
                  smpCfg.Find(famSym).Value == "y",
                $"C5: TYPED_DRIVER_FRAMEWORK + {famSym} must load cleanly on SMP-capable arch when SMP=y.");
        }

        // BUILD_FLAT=n negative check remains intact under both SMP=n and SMP=y
        RejectWithMessage(
            () => LoadWithConflicts("OS_RTC", new Dictionary<string, string>
            {
                ["ARCH_USE_MPU"] = "y",
                ["BUILD_FLAT"] = "n",
                ["BUILD_PROTECTED"] = "y"
            }, smpHwSyms),
            "CONFIG_TYPED_DRIVER_FRAMEWORK");
        RejectWithMessage(
            () => LoadWithConflicts("OS_RTC", new Dictionary<string, string>
            {
                ["ARCH_USE_MPU"] = "y",
                ["BUILD_FLAT"] = "n",
                ["BUILD_PROTECTED"] = "y",
                ["SMP"] = "y"
            }, smpHwSyms),
            "CONFIG_TYPED_DRIVER_FRAMEWORK");

        // Positive baseline (no conflicting legacy symbols enabled)
        Check(LoadWithConflicts("OS_RTC", new Dictionary<string, string>()).Find("OS_RTC").Value == "y",
            "C5: OS_RTC must load cleanly when RTC=n.");
        Check(LoadWithConflicts("OS_RNG", new Dictionary<string, string>()).Find("OS_RNG").Value == "y",
            "C5: OS_RNG must load cleanly when DEV_RANDOM=n and DEV_URANDOM_ARCH=n.");
        Check(LoadWithConflicts("OS_TIMER", new Dictionary<string, string>()).Find("OS_TIMER").Value == "y",
            "C5: OS_TIMER must load cleanly when legacy timer subsystems are disabled.");
        Check(LoadWithConflicts("OS_TIMER", new Dictionary<string, string> { ["TIMER"] = "y", ["TIMER_ARCH"] = "y" }).Find("OS_TIMER").Value == "y",
            "C5: OS_TIMER must allow TIMER=y when TIMER_ARCH=y.");

        // Negative checks: each legacy conflict rejects the typed family at CSConfig time
        RejectWithMessage(() => LoadWithConflicts("OS_RTC", new Dictionary<string, string> { ["RTC"] = "y" }), "CONFIG_OS_RTC");
        RejectWithMessage(() => LoadWithConflicts("OS_RNG", new Dictionary<string, string> { ["DEV_RANDOM"] = "y" }), "CONFIG_OS_RNG");
        RejectWithMessage(() => LoadWithConflicts("OS_RNG", new Dictionary<string, string> { ["DEV_URANDOM_ARCH"] = "y" }), "CONFIG_OS_RNG");
        RejectWithMessage(() => LoadWithConflicts("OS_TIMER", new Dictionary<string, string> { ["TIMER"] = "y" }), "CONFIG_OS_TIMER");
        RejectWithMessage(() => LoadWithConflicts("OS_TIMER", new Dictionary<string, string> { ["ONESHOT"] = "y" }), "CONFIG_OS_TIMER");
        RejectWithMessage(() => LoadWithConflicts("OS_TIMER", new Dictionary<string, string> { ["CAPTURE"] = "y" }), "CONFIG_OS_TIMER");
        RejectWithMessage(() => LoadWithConflicts("OS_TIMER", new Dictionary<string, string> { ["SENSORS_QENCODER"] = "y" }), "CONFIG_OS_TIMER");
    }
    finally
    {
        TryDeleteDirectory(d3TmpDir);
    }
}

// 5. WP8 Single Workspace Format Check: Configure produces FormatVersion 2, and FormatVersion 1 is rejected!
{
    string? prevActiveCache = CSConfigCache.ActiveWorkspaceCacheDir;
    var tempWs = Directory.CreateTempSubdirectory("csconfig-wp8-single-fmt-");
    try
    {
        string inputsPath = Path.Combine(tempWs.FullName, "csconfig-inputs.json");
        File.WriteAllText(inputsPath, BuildH723InputsJson("nsh", baseBaseline));
        _ = host.Workspace.ConfigureSelected(tempWs.FullName, inputsPath, resetOnProfileChange: true);

        string descPath = Path.Combine(tempWs.FullName, "csconfig-workspace.json");
        using var doc = JsonDocument.Parse(File.ReadAllBytes(descPath));
        Check(doc.RootElement.GetProperty("formatVersion").GetInt32() == 2 &&
              doc.RootElement.TryGetProperty("selection", out _) &&
              doc.RootElement.TryGetProperty("catalog", out _),
            "WP8: Configure must emit unified FormatVersion 2 workspace descriptor");

        var reopened = host.Workspace.Open(tempWs.FullName);
        Check(reopened.Profile == "ics-stm32h723zg:nsh" && reopened.HasHardware, "WP8: Reopen unified FormatVersion 2 workspace");

        // [D3-F3] Precompiled ConfigWorkspace.LoadModel() must preserve all grouped apps/ directory menus
        // matching the source-root BoardProfiles.LoadBoard() path (no flat collapse under Application Configuration).
        {
            var precompiledModel = reopened.LoadModel(out _, loadDefaultUserFile: false);
            var appConfigMenu = precompiledModel.Roots.Single(n => n.Kind == "menu" && n.Prompt == "Application Configuration");
            var appChildMenuPrompts = appConfigMenu.Children
                .Where(c => c.Kind == "menu")
                .Select(c => c.Prompt)
                .ToHashSet(StringComparer.Ordinal);
            foreach (string expectedCategory in new[] { "Examples", "System Libraries and NSH Add-Ons", "Testing" })
            {
                Check(appChildMenuPrompts.Contains(expectedCategory),
                    $"D3-F3: Precompiled ConfigWorkspace.LoadModel() missing grouped apps/ menu '{expectedCategory}' under Application Configuration.");
            }
            Check(appChildMenuPrompts.Count >= 10,
                $"D3-F3: Expected grouped apps/ category menus under Application Configuration, got only {appChildMenuPrompts.Count}.");
        }

        // [F5] Real CSConfig.Cli sync-build negative test:
        //      (1) Successful sync-build publishes hardware.cmake, generated/typed/, config.h, .config, stamp, and dtbOut.
        //      (2) Subsequent failed sync-build (--require-user-file without user .csconfig) MUST invalidate ALL of them!
        {
            string cliArtDir = Path.Combine(tempWs.FullName, "_f5_cli_art");
            string cliCsproj = Path.Combine(nuttxRoot, "tools", "CSConfig", "Cli", "CSConfig.Cli.csproj");
            string nuttxHostCsproj = Path.Combine(nuttxRoot, "tools", "CSConfig", "Hosts", "NuttX", "CSConfig.NuttX.csproj");

            static (int ExitCode, string Output) RunDotnet(params string[] dotnetArgs)
            {
                var psi = new ProcessStartInfo("dotnet")
                {
                    RedirectStandardOutput = true,
                    RedirectStandardError = true,
                    UseShellExecute = false
                };
                foreach (string a in dotnetArgs)
                    psi.ArgumentList.Add(a);
                using var proc = Process.Start(psi) ?? throw new InvalidOperationException("Failed to start dotnet.");
                Task<string> errTask = proc.StandardError.ReadToEndAsync();
                string stdout = proc.StandardOutput.ReadToEnd();
                string stderr = errTask.GetAwaiter().GetResult();
                proc.WaitForExit();
                return (proc.ExitCode, stdout + stderr);
            }

            var buildCli = RunDotnet("build", cliCsproj, "-c", "Release", "--artifacts-path", cliArtDir, "--disable-build-servers");
            Check(buildCli.ExitCode == 0, $"F5: Building CSConfig.Cli failed:\n{buildCli.Output}");
            var buildHost = RunDotnet("build", nuttxHostCsproj, "-c", "Release", "--artifacts-path", cliArtDir, "--disable-build-servers");
            Check(buildHost.ExitCode == 0, $"F5: Building CSConfig.NuttX failed:\n{buildHost.Output}");

            string cliDll = Path.Combine(cliArtDir, "bin", "CSConfig.Cli", "release", "CSConfig.Cli.dll");
            string nuttxHostDll = Path.Combine(cliArtDir, "bin", "CSConfig.NuttX", "release", "CSConfig.NuttX.dll");
            string stampFile = Path.Combine(tempWs.FullName, "csconfig.stamp");
            string dtbOutDir = Path.Combine(tempWs.FullName, "dtb-out");
            string hwCmake = Path.Combine(tempWs.FullName, "hardware.cmake");
            string genTypedDir = PlatformArtifacts.OutputDirectory(tempWs.FullName);

            var syncOk = RunDotnet(cliDll, "--host", nuttxHostDll, "sync-build",
                "-w", tempWs.FullName, "--stamp", stampFile, "--dtb-out", dtbOutDir);
            Check(syncOk.ExitCode == 0, $"F5: Baseline sync-build failed:\n{syncOk.Output}");
            Check(File.Exists(hwCmake) &&
                  Directory.Exists(genTypedDir) &&
                  File.Exists(reopened.HeaderFile) &&
                  reopened.ResolvedConfigFile != null && File.Exists(reopened.ResolvedConfigFile) &&
                  reopened.SnapshotFile != null && File.Exists(reopened.SnapshotFile) &&
                  File.Exists(stampFile) &&
                  Directory.Exists(dtbOutDir) && Directory.GetFiles(dtbOutDir, "*.dtb").Length > 0,
                "F5: Baseline sync-build must publish hardware.cmake, generated/typed, config.h, .config, config-snapshot.json, stamp, and dtb-out.");

            var syncFail = RunDotnet(cliDll, "--host", nuttxHostDll, "sync-build",
                "-w", tempWs.FullName, "--stamp", stampFile, "--dtb-out", dtbOutDir, "--require-user-file");
            Check(syncFail.ExitCode != 0, "F5: sync-build --require-user-file without user .csconfig must fail.");
            Check(!File.Exists(hwCmake) &&
                  !Directory.Exists(genTypedDir) &&
                  !File.Exists(reopened.HeaderFile) &&
                  !File.Exists(reopened.ResolvedConfigFile) &&
                  !File.Exists(reopened.SnapshotFile) &&
                  !File.Exists(stampFile) &&
                  !Directory.Exists(dtbOutDir),
                "F5: Failed sync-build must invalidate hardware.cmake, generated/typed, config.h, .config, config-snapshot.json, stamp, and dtb-out.");

            // [D3-P3-2 & D4] export-header --user-config on unregistered workspace MUST fail
            // inside try/catch and invalidate stale published config.h, .config, and config-snapshot.json.
            var hdrOk = RunDotnet(cliDll, "--host", nuttxHostDll, "export-header", "-w", tempWs.FullName);
            Check(hdrOk.ExitCode == 0, $"D3-P3-2: Baseline export-header failed:\n{hdrOk.Output}");
            Check(File.Exists(reopened.HeaderFile) &&
                  File.Exists(reopened.ResolvedConfigFile) &&
                  File.Exists(reopened.SnapshotFile),
                "D3-P3-2: Baseline export-header must publish config.h, .config, and config-snapshot.json.");

            string dummyUserCfg = Path.Combine(tempWs.FullName, "dummy-explicit.csconfig");
            File.WriteAllText(dummyUserCfg, "{}\n");
            var hdrFail = RunDotnet(cliDll, "--host", nuttxHostDll, "export-header",
                "-w", tempWs.FullName, "--user-config", dummyUserCfg);
            Check(hdrFail.ExitCode != 0, "D3-P3-2: export-header --user-config on unregistered workspace must fail.");
            Check(!File.Exists(reopened.HeaderFile) &&
                  !File.Exists(reopened.ResolvedConfigFile) &&
                  !File.Exists(reopened.SnapshotFile),
                "D3-P3-2: Failed export-header (RequireRegisteredProject) must invalidate stale config.h, .config, and config-snapshot.json.");

            // [D3-P2-1] product.csconfig containing a prompted hardware-locked requirement (CONFIG_TYPED_DRIVER_FRAMEWORK)
            // must emit a warning and must NOT record userValue in config-snapshot.json during export-header / sync-build.
            File.WriteAllText(reopened.UserConfigFile,
                """{"kind":"product","values":{"CONFIG_TYPED_DRIVER_FRAMEWORK":true}}""" + "\n");
            var hdrWarn = RunDotnet(cliDll, "--host", nuttxHostDll, "export-header", "-w", tempWs.FullName);
            Check(hdrWarn.ExitCode == 0 &&
                  hdrWarn.Output.Contains("CONFIG_TYPED_DRIVER_FRAMEWORK", StringComparison.Ordinal),
                $"D3-P2-1: export-header must warn on hardware-locked requirement in product.csconfig:\n{hdrWarn.Output}");
            using (var snapDoc = JsonDocument.Parse(File.ReadAllText(reopened.SnapshotFile!)))
            {
                var tdfRow = snapDoc.RootElement.GetProperty("symbols").GetProperty("CONFIG_TYPED_DRIVER_FRAMEWORK");
                Check(!tdfRow.TryGetProperty("userValue", out _),
                    "D3-P2-1: export-header must not persist userValue for rejected hardware-locked requirement.");
            }
            var syncWarn = RunDotnet(cliDll, "--host", nuttxHostDll, "sync-build",
                "-w", tempWs.FullName, "--stamp", stampFile);
            Check(syncWarn.ExitCode == 0 &&
                  syncWarn.Output.Contains("CONFIG_TYPED_DRIVER_FRAMEWORK", StringComparison.Ordinal),
                $"D3-P2-1: sync-build must warn on hardware-locked requirement in product.csconfig:\n{syncWarn.Output}");
            using (var snapDoc = JsonDocument.Parse(File.ReadAllText(reopened.SnapshotFile!)))
            {
                var tdfRow = snapDoc.RootElement.GetProperty("symbols").GetProperty("CONFIG_TYPED_DRIVER_FRAMEWORK");
                Check(!tdfRow.TryGetProperty("userValue", out _),
                    "D3-P2-1: sync-build must not persist userValue for rejected hardware-locked requirement.");
            }
            File.Delete(reopened.UserConfigFile);
        }

        // [Macro #2] Concurrent SaveUserConfig and ConfigureFromInputs (ConfigureSelected) must serialize cleanly
        // behind an active ConfigWorkspace.LockPublication holder with zero IOException sharing violations.
        {
            var saveModel = reopened.LoadModel(out _);
            using (var holder = ConfigWorkspace.LockPublication(tempWs.FullName))
            {
                var sw = Stopwatch.StartNew();
                long doneMs = -1;
                using var started = new ManualResetEventSlim(false);
                var saveTask = Task.Run(() =>
                {
                    started.Set();
                    reopened.SaveUserConfig(saveModel);
                    doneMs = sw.ElapsedMilliseconds;
                });
                Check(started.Wait(TimeSpan.FromSeconds(5)), "Macro #2: SaveUserConfig worker failed to start.");
                Thread.Sleep(120);
                Check(!saveTask.IsCompleted, "Macro #2: SaveUserConfig must wait while .csconfig-publish.lock is held.");
                holder.Dispose();
                Check(saveTask.Wait(TimeSpan.FromSeconds(30)), "Macro #2: SaveUserConfig did not complete after lock release.");
                Check(doneMs >= 80, $"Macro #2: SaveUserConfig completed unexpectedly early ({doneMs} ms).");
                Check(File.Exists(reopened.UserConfigFile) && reopened.SnapshotFile != null && File.Exists(reopened.SnapshotFile),
                    "Macro #2: Serialized SaveUserConfig must write UserConfigFile and SnapshotFile.");
            }

            using (var holder = ConfigWorkspace.LockPublication(tempWs.FullName))
            {
                var sw = Stopwatch.StartNew();
                long doneMs = -1;
                using var started = new ManualResetEventSlim(false);
                var cfgTask = Task.Run(() =>
                {
                    started.Set();
                    _ = host.Workspace.ConfigureSelected(tempWs.FullName, inputsPath, resetOnProfileChange: true);
                    doneMs = sw.ElapsedMilliseconds;
                });
                Check(started.Wait(TimeSpan.FromSeconds(5)), "Macro #2: ConfigureSelected worker failed to start.");
                Thread.Sleep(120);
                Check(!cfgTask.IsCompleted, "Macro #2: ConfigureFromInputs must wait while .csconfig-publish.lock is held.");
                holder.Dispose();
                Check(cfgTask.Wait(TimeSpan.FromSeconds(60)), "Macro #2: ConfigureFromInputs did not complete after lock release.");
                Check(doneMs >= 80, $"Macro #2: ConfigureFromInputs completed unexpectedly early ({doneMs} ms).");
            }
        }

        // [Macro F4] Stale IWorkspaceSession calling WorkspacePublication.PublishHeaderOutputs must throw
        // "reconfigured" BEFORE touching or deleting the reconfigured workspace's config.h / .config / snapshot.
        {
            var staleSession = host.Workspace.Open(tempWs.FullName);
            var staleModel = staleSession.LoadModel(out _, loadDefaultUserFile: false);

            string reconfigInputsPath = Path.Combine(tempWs.FullName, "csconfig-inputs-reconfigured.json");
            File.WriteAllText(reconfigInputsPath, BuildH723InputsJson("alt-reconfigured", baseBaseline));

            var freshSession = host.Workspace.ConfigureSelected(tempWs.FullName, reconfigInputsPath, resetOnProfileChange: true);
            var freshModel = freshSession.LoadModel(out _, loadDefaultUserFile: false);
            WorkspacePublication.PublishHeaderOutputs(host, freshSession, freshModel);
            Check(File.Exists(freshSession.HeaderFile) &&
                  freshSession.ResolvedConfigFile != null && File.Exists(freshSession.ResolvedConfigFile) &&
                  freshSession.SnapshotFile != null && File.Exists(freshSession.SnapshotFile),
                "Macro F4: Fresh workspace session must publish config.h, .config, and config-snapshot.json.");
            byte[] freshHeaderBytes = File.ReadAllBytes(freshSession.HeaderFile);
            byte[] freshResolvedBytes = File.ReadAllBytes(freshSession.ResolvedConfigFile!);
            byte[] freshSnapshotBytes = File.ReadAllBytes(freshSession.SnapshotFile!);

            bool staleThrew = false;
            try
            {
                WorkspacePublication.PublishHeaderOutputs(host, staleSession, staleModel);
            }
            catch (InvalidOperationException ex) when (ex.Message.Contains("reconfigured", StringComparison.OrdinalIgnoreCase))
            {
                staleThrew = true;
            }
            Check(staleThrew, "Macro F4: Stale IWorkspaceSession must throw InvalidOperationException ('reconfigured') in PublishHeaderOutputs.");
            Check(File.Exists(freshSession.HeaderFile) && File.ReadAllBytes(freshSession.HeaderFile).SequenceEqual(freshHeaderBytes) &&
                  File.Exists(freshSession.ResolvedConfigFile!) && File.ReadAllBytes(freshSession.ResolvedConfigFile!).SequenceEqual(freshResolvedBytes) &&
                  File.Exists(freshSession.SnapshotFile!) && File.ReadAllBytes(freshSession.SnapshotFile!).SequenceEqual(freshSnapshotBytes),
                "Macro F4: Rejected stale PublishHeaderOutputs must leave reconfigured workspace config.h, .config, and config-snapshot.json completely intact.");
        }

        // Forged legacy FormatVersion 1 descriptor must be rejected.
        var forgedV1 = new JsonObject
        {
            ["formatVersion"] = 1,
            ["sourceRoot"] = repoRoot,
            ["boardConfig"] = "ics-stm32h723zg:nsh"
        };
        File.WriteAllText(descPath, forgedV1.ToJsonString() + "\n");
        Reject(() => host.Workspace.Open(tempWs.FullName));
    }
    finally
    {
        CSConfigCache.ActiveWorkspaceCacheDir = prevActiveCache;
        TryDeleteDirectory(tempWs.FullName);
    }
}

// [D3-E P2-2] Atomic validate-before-mutate in ConfigureFromInputs:
// When reconfiguring an existing valid registered workspace W with a modified sidecar H2 that compiles cleanly
// but fails inside LoadModel, W/catalog/* and W/csconfig-workspace.json must stay completely intact on H1,
// with zero orphan catalog/<H2>.dll, and ConfigWorkspace.Open(W).LoadModel(...) must still load H1 cleanly.
{
    string? prevActiveCache = CSConfigCache.ActiveWorkspaceCacheDir;
    var atomicTemp = Directory.CreateTempSubdirectory("csconfig-d3e-atomic-");
    try
    {
        string atomicWs = Path.Combine(atomicTemp.FullName, "ws");
        string modRoot = Path.Combine(atomicTemp.FullName, "Test.atomic");
        Directory.CreateDirectory(modRoot);
        string modManifest = Path.Combine(modRoot, "module.json");
        string modSidecar = Path.Combine(modRoot, "CSConfig.cs");
        File.WriteAllText(modManifest, "{\"id\":\"Test.atomic\",\"kind\":\"driver\"}\n");
        File.WriteAllText(modSidecar, """
            using CSConfig.Runtime;

            namespace Test.Atomic.ConfigDescriptions;

            internal sealed class AtomicTestMenu : Menu
            {
                internal AtomicTestMenu()
                {
                    this.Config("TEST_ATOMIC_H1_FLAG", "Atomic H1 flag", false);
                }
            }
            """ + "\n");

        string atomicInputsPath = Path.Combine(atomicTemp.FullName, "csconfig-inputs.json");
        File.WriteAllText(
            atomicInputsPath,
            BuildH723InputsJson(
                "nsh",
                baseBaseline,
                extraModule: ("Test.atomic", "driver", modRoot, modManifest, "Test::atomic"),
                includeProject: true));

        _ = host.Workspace.ConfigureSelected(atomicWs, atomicInputsPath, resetOnProfileChange: false);

        string catalogDir = Path.Combine(atomicWs, "catalog");
        string cachedPtrPath = Path.Combine(catalogDir, "cached-sidecar-dll.txt");
        string defIdPath = Path.Combine(catalogDir, "definition-id.txt");
        string softInputsPath = Path.Combine(catalogDir, "software-inputs.txt");
        string wsDescPath = Path.Combine(atomicWs, "csconfig-workspace.json");

        Check(!File.Exists(cachedPtrPath), "U6-F3: legacy cached-sidecar-dll.txt must not be emitted.");
        string h1DefId = File.ReadAllText(defIdPath);
        string h1SoftInputs = File.ReadAllText(softInputsPath);
        string h1Desc = File.ReadAllText(wsDescPath);
        string[] h1Dlls = Directory.GetFiles(catalogDir, "*.dll").OrderBy(p => p, StringComparer.Ordinal).ToArray();
        Check(h1Dlls.Length == 1, $"D3-E P2-2: Expected exactly 1 H1 catalog DLL, got {h1Dlls.Length}.");
        using (var h1Doc = JsonDocument.Parse(h1Desc))
        {
            string? cachePath = h1Doc.RootElement.TryGetProperty("catalogCachePath", out var cp) ? cp.GetString() : null;
            string? cacheSha = h1Doc.RootElement.TryGetProperty("catalogSha256", out var cs) ? cs.GetString() : null;
            string actualSha = SidecarCompiler.ComputeFileSha256Hex(h1Dlls[0]);
            Check(!string.IsNullOrWhiteSpace(cachePath) && File.Exists(cachePath),
                "U6-F3: csconfig-workspace.json must atomically bind catalogCachePath.");
            Check(string.Equals(cacheSha, actualSha, StringComparison.Ordinal),
                $"U6-F3: csconfig-workspace.json catalogSha256 '{cacheSha}' must match catalog DLL SHA-256 '{actualSha}'.");
        }
        Check(!h1SoftInputs.Contains('\r', StringComparison.Ordinal), "D3-E P2-2: software-inputs.txt must use pure LF.");

        // Mutate sidecar to H2: compiles cleanly via SidecarCompiler (new RulesId != H1), then fails inside LoadModel.
        File.WriteAllText(modSidecar, """
            using CSConfig.Runtime;

            namespace Test.Atomic.ConfigDescriptions;

            internal sealed class AtomicTestMenu : Menu
            {
                internal AtomicTestMenu()
                {
                    this.Config("TEST_ATOMIC_H2_FLAG", "Atomic H2 flag", false);
                    this.Mount(ConfigMount.Architecture, required: true);
                }
            }
            """ + "\n");

        RejectWithMessage(
            () => host.Workspace.ConfigureSelected(atomicWs, atomicInputsPath, resetOnProfileChange: false),
            "Required C# module mount Architecture is missing");

        string[] afterDlls = Directory.GetFiles(catalogDir, "*.dll").OrderBy(p => p, StringComparer.Ordinal).ToArray();
        string[] strayTmps = Directory.GetFiles(catalogDir, "*.tmp");
        Check(!File.Exists(cachedPtrPath), "U6-F3: Failed ConfigureFromInputs must not emit legacy cached-sidecar-dll.txt.");
        Check(File.ReadAllText(defIdPath) == h1DefId, "D3-E P2-2: definition-id.txt was torn by failed ConfigureFromInputs.");
        Check(File.ReadAllText(softInputsPath) == h1SoftInputs, "D3-E P2-2: software-inputs.txt was torn by failed ConfigureFromInputs.");
        Check(File.ReadAllText(wsDescPath) == h1Desc, "D3-E P2-2: csconfig-workspace.json was torn by failed ConfigureFromInputs.");
        Check(afterDlls.SequenceEqual(h1Dlls), "D3-E P2-2: Failed ConfigureFromInputs left an orphan catalog/<H2>.dll or removed <H1>.dll.");
        Check(strayTmps.Length == 0, "D3-E P2-2: Failed ConfigureFromInputs left stray *.tmp files under catalog/.");

        var intactWs = ConfigWorkspace.Open(atomicWs);
        var intactModel = intactWs.LoadModel(out var intactWarnings);
        Check(intactWarnings.Count == 0 && intactModel.Find("TEST_ATOMIC_H1_FLAG").Value == "n",
            "D3-E P2-2: ConfigWorkspace.Open(W).LoadModel(...) must still load H1 cleanly after failed H2 reconfigure.");
        bool hasH2Symbol = false;
        try
        {
            _ = intactModel.Find("TEST_ATOMIC_H2_FLAG");
            hasH2Symbol = true;
        }
        catch (KeyNotFoundException)
        {
        }
        Check(!hasH2Symbol, "D3-E P2-2: Intact H1 workspace must not expose failed H2 sidecar symbols.");
    }
    finally
    {
        CSConfigCache.ActiveWorkspaceCacheDir = prevActiveCache;
        TryDeleteDirectory(atomicTemp.FullName);
    }
}

// [Macro F2 + D3-F4] Validate-before-mutate on --reset-on-board-change:
// Reconfiguring an existing workspace (with a user-edited product.csconfig) using resetOnProfileChange: true
// against a broken sidecar OR an invalid baseline must leave product.csconfig, csconfig-workspace.json,
// and the previous catalog 100% intact!
{
    string? prevActiveCache = CSConfigCache.ActiveWorkspaceCacheDir;
    var resetTemp = Directory.CreateTempSubdirectory("csconfig-f2-reset-atomic-");
    try
    {
        string resetWs = Path.Combine(resetTemp.FullName, "ws");
        string goodMod = Path.Combine(resetTemp.FullName, "Test.GoodMod");
        string badMod = Path.Combine(resetTemp.FullName, "Test.BadMod");
        Directory.CreateDirectory(goodMod);
        Directory.CreateDirectory(badMod);
        string goodManifest = Path.Combine(goodMod, "module.json");
        string badManifest = Path.Combine(badMod, "module.json");
        File.WriteAllText(goodManifest, "{\"id\":\"Test.GoodMod\",\"kind\":\"driver\"}\n");
        File.WriteAllText(Path.Combine(goodMod, "CSConfig.cs"), """
            using CSConfig.Runtime;
            namespace Test.F2Good.ConfigDescriptions;
            internal sealed class F2GoodMenu : Menu
            {
                internal F2GoodMenu() { this.Config("TEST_F2_GOOD_OPT", "F2 good option", false); }
            }
            """ + "\n");
        File.WriteAllText(badManifest, "{\"id\":\"Test.BadMod\",\"kind\":\"driver\"}\n");
        File.WriteAllText(Path.Combine(badMod, "CSConfig.cs"), """
            using CSConfig.Runtime;
            namespace Test.F2Bad.ConfigDescriptions;
            internal sealed class F2BadMenu : Menu
            {
                internal F2BadMenu() { this.Mount(ConfigMount.Architecture, required: true); }
            }
            """ + "\n");

        string validInputsPath = Path.Combine(resetTemp.FullName, "inputs-v1.json");
        File.WriteAllText(
            validInputsPath,
            BuildH723InputsJson(
                "nsh",
                baseBaseline,
                extraModule: ("Test.GoodMod", "driver", goodMod, goodManifest, "Test::GoodMod")));
        var wsV1 = host.Workspace.ConfigureSelected(resetWs, validInputsPath, resetOnProfileChange: false);

        string userFilePath = wsV1.UserConfigFile;
        const string userEditedJson = """{"kind":"product","values":{"CONFIG_TEST_F2_GOOD_OPT":true}}""" + "\n";
        File.WriteAllText(userFilePath, userEditedJson);

        string wsDescPath = Path.Combine(resetWs, "csconfig-workspace.json");
        string catalogDir = Path.Combine(resetWs, "catalog");
        string beforeDesc = File.ReadAllText(wsDescPath);
        string[] beforeDlls = Directory.GetFiles(catalogDir, "*.dll").OrderBy(p => p, StringComparer.Ordinal).ToArray();

        // (a) Incompatible profile ("alt") + broken sidecar -> must fail BEFORE deleting product.csconfig / workspace / catalog
        string badSidecarInputsPath = Path.Combine(resetTemp.FullName, "inputs-bad-sidecar.json");
        File.WriteAllText(
            badSidecarInputsPath,
            BuildH723InputsJson(
                "alt",
                baseBaseline,
                extraModule: ("Test.BadMod", "driver", badMod, badManifest, "Test::BadMod")));
        RejectWithMessage(
            () => host.Workspace.ConfigureSelected(resetWs, badSidecarInputsPath, resetOnProfileChange: true),
            "Required C# module mount Architecture is missing");
        Check(File.Exists(userFilePath) && File.ReadAllText(userFilePath) == userEditedJson,
            "F2: Failed resetOnBoardChange (broken sidecar) destroyed user-edited product.csconfig.");
        Check(File.Exists(wsDescPath) && File.ReadAllText(wsDescPath) == beforeDesc,
            "F2: Failed resetOnBoardChange (broken sidecar) mutated csconfig-workspace.json.");
        Check(Directory.GetFiles(catalogDir, "*.dll").OrderBy(p => p, StringComparer.Ordinal).SequenceEqual(beforeDlls),
            "F2: Failed resetOnBoardChange (broken sidecar) altered previous catalog DLL.");

        // (b) Incompatible profile ("alt2") + invalid baseline JSON -> must also leave everything 100% intact
        string invalidBaseline = Path.Combine(resetTemp.FullName, "broken.csconfig");
        File.WriteAllText(invalidBaseline, "{ not-valid-json");
        string badBaseInputsPath = Path.Combine(resetTemp.FullName, "inputs-bad-baseline.json");
        File.WriteAllText(badBaseInputsPath, BuildH723InputsJson("alt2", invalidBaseline));
        Reject(() => host.Workspace.ConfigureSelected(resetWs, badBaseInputsPath, resetOnProfileChange: true));
        Check(File.Exists(userFilePath) && File.ReadAllText(userFilePath) == userEditedJson,
            "F2: Failed resetOnBoardChange (invalid baseline) destroyed user-edited product.csconfig.");
        Check(File.Exists(wsDescPath) && File.ReadAllText(wsDescPath) == beforeDesc,
            "F2: Failed resetOnBoardChange (invalid baseline) mutated csconfig-workspace.json.");
        Check(Directory.GetFiles(catalogDir, "*.dll").OrderBy(p => p, StringComparer.Ordinal).SequenceEqual(beforeDlls),
            "F2: Failed resetOnBoardChange (invalid baseline) altered previous catalog DLL.");

        // [Macro F6 + D3-F5] Unregistered workspace LoadModel refreshes modified sidecar under re-entrant
        // LockPublication and recomputes definitionId in csconfig-workspace.json.
        {
            string defIdBeforeRefresh;
            string catDefBeforeRefresh;
            using (var dDoc = JsonDocument.Parse(File.ReadAllText(wsDescPath)))
            {
                defIdBeforeRefresh = dDoc.RootElement.GetProperty("definitionId").GetString()!;
                catDefBeforeRefresh = dDoc.RootElement.GetProperty("catalogDefinition").GetString()!;
            }
            File.WriteAllText(Path.Combine(goodMod, "CSConfig.cs"), """
                using CSConfig.Runtime;
                namespace Test.F2Good.ConfigDescriptions;
                internal sealed class F2GoodMenu : Menu
                {
                    internal F2GoodMenu()
                    {
                        this.Config("TEST_F2_GOOD_OPT", "F2 good option", false);
                        this.Config("TEST_F2_REFRESHED_OPT", "F2 refreshed option", true);
                    }
                }
                """ + "\n");
            var openUnreg = ConfigWorkspace.Open(resetWs);
            using (var outerLock = ConfigWorkspace.LockPublication(resetWs))
            {
                // Same-thread re-entry inside LoadModel -> RefreshSourceCatalogIfNeeded must NOT self-deadlock.
                var refreshedModel = openUnreg.LoadModel(out _, loadDefaultUserFile: false);
                Check(refreshedModel.Find("TEST_F2_REFRESHED_OPT").Value == "y",
                    "F6: Unregistered LoadModel did not pick up modified sidecar.");

                // Cross-thread LockPublication must still block while outerLock is held!
                var swBlock = Stopwatch.StartNew();
                long otherAcquiredMs = -1;
                using var otherStarted = new ManualResetEventSlim(false);
                var otherTask = Task.Run(() =>
                {
                    otherStarted.Set();
                    using var otherLock = ConfigWorkspace.LockPublication(resetWs);
                    otherAcquiredMs = swBlock.ElapsedMilliseconds;
                });
                Check(otherStarted.Wait(TimeSpan.FromSeconds(5)), "F6: Cross-thread lock worker failed to start.");
                Thread.Sleep(100);
                Check(!otherTask.IsCompleted, "F6: Re-entrant same-thread lock must still block other threads.");
                outerLock.Dispose();
                Check(otherTask.Wait(TimeSpan.FromSeconds(10)) && otherAcquiredMs >= 70,
                    $"F6: Cross-thread lock waiter acquired unexpectedly ({otherAcquiredMs} ms).");
            }
            using (var dDocAfter = JsonDocument.Parse(File.ReadAllText(wsDescPath)))
            {
                string defIdAfter = dDocAfter.RootElement.GetProperty("definitionId").GetString()!;
                string catDefAfter = dDocAfter.RootElement.GetProperty("catalogDefinition").GetString()!;
                Check(catDefAfter != catDefBeforeRefresh && defIdAfter != defIdBeforeRefresh,
                    "F6: RefreshSourceCatalogIfNeeded must recompute and persist definitionId matching the new catalogDefinition.");
            }
        }

        // [D3-F6 + Macro F3] SaveUserConfig AND SaveBaseline must reject a stale session when definitionId
        // OR project changes on disk even when boardConfig and catalog stay identical!
        {
            var staleWs = ConfigWorkspace.Open(resetWs);
            var staleModel = staleWs.LoadModel(out _, loadDefaultUserFile: false);
            string cleanDescText = File.ReadAllText(wsDescPath);
            string staleBaselineOut = Path.Combine(resetTemp.FullName, "stale-baseline.csconfig");

            var mutatedDefNode = JsonNode.Parse(cleanDescText)!.AsObject();
            mutatedDefNode["definitionId"] = "0000000000000000000000000000000000000000000000000000000000000000";
            File.WriteAllText(wsDescPath, mutatedDefNode.ToJsonString() + "\n");
            RejectWithMessage(() => staleWs.SaveUserConfig(staleModel), "reconfigured");
            RejectWithMessage(() => staleWs.SaveBaseline(staleModel, staleBaselineOut), "reconfigured");
            Check(!File.Exists(staleBaselineOut), "Macro F3: Rejected SaveBaseline (stale definitionId) must not write target baseline file.");

            var mutatedProjNode = JsonNode.Parse(cleanDescText)!.AsObject();
            mutatedProjNode["project"] = new JsonObject
            {
                ["kernel"] = new JsonObject { ["id"] = "nuttx", ["version"] = "2.0.0" },
                ["apps"] = new JsonObject { ["id"] = "apps", ["version"] = "2.0.0" },
                ["packages"] = new JsonObject { ["ICS"] = "2.0.0" },
                ["board"] = new JsonObject { ["id"] = "ICS.stm32h723zg", ["profile"] = "nsh" }
            };
            File.WriteAllText(wsDescPath, mutatedProjNode.ToJsonString() + "\n");
            RejectWithMessage(() => staleWs.SaveUserConfig(staleModel), "reconfigured");
            RejectWithMessage(() => staleWs.SaveBaseline(staleModel, staleBaselineOut), "reconfigured");
            Check(!File.Exists(staleBaselineOut), "Macro F3: Rejected SaveBaseline (stale project) must not write target baseline file.");

            File.WriteAllText(wsDescPath, cleanDescText);
        }

        // [Macro U6-F2] External "Save As..." via SaveUserConfig(model, externalPath) must write externalPath
        // cleanly while leaving workspace build/config-snapshot.json byte-identical.
        {
            var snapWs = ConfigWorkspace.Open(resetWs);
            var snapModel = snapWs.LoadModel(out _, loadDefaultUserFile: false);
            snapWs.SaveUserConfig(snapModel);
            Check(snapWs.SnapshotFile != null && File.Exists(snapWs.SnapshotFile),
                "U6-F2: Workspace SaveUserConfig must produce build/config-snapshot.json.");
            byte[] snapshotBefore = File.ReadAllBytes(snapWs.SnapshotFile!);

            snapModel.SetValues(new Dictionary<string, string> { ["TEST_F2_GOOD_OPT"] = "y" });
            string externalSavePath = Path.Combine(resetTemp.FullName, "external-save-as.csconfig");
            snapWs.SaveUserConfig(snapModel, externalSavePath);
            Check(File.Exists(externalSavePath), "U6-F2: External SaveUserConfig must write target file.");
            string externalText = File.ReadAllText(externalSavePath);
            Check(externalText.Contains("CONFIG_TEST_F2_GOOD_OPT", StringComparison.Ordinal) &&
                  externalText.Contains("true", StringComparison.Ordinal),
                "U6-F2: External SaveUserConfig output missing modified option.");
            byte[] snapshotAfter = File.ReadAllBytes(snapWs.SnapshotFile!);
            Check(snapshotBefore.SequenceEqual(snapshotAfter),
                "U6-F2: External SaveUserConfig corrupted workspace config-snapshot.json.");
        }

        // [D3-D #5b] RefreshSourceCatalogIfNeeded must detect and atomically repair a corrupted
        // build/catalog/<id>.dll even when rulesId/definitionId/catalogCachePath/catalogSha256 match!
        {
            var repairWs = ConfigWorkspace.Open(resetWs);
            string expectedCatRel;
            string expectedCatSha;
            using (var dDoc = JsonDocument.Parse(File.ReadAllText(wsDescPath)))
            {
                expectedCatRel = dDoc.RootElement.GetProperty("catalog").GetString()!;
                expectedCatSha = dDoc.RootElement.GetProperty("catalogSha256").GetString()!;
            }
            string catDllFull = Path.Combine(resetWs, expectedCatRel);
            File.WriteAllBytes(catDllFull, "CORRUPTED-CATALOG-BYTES"u8.ToArray());
            Check(!string.Equals(SidecarCompiler.ComputeFileSha256Hex(catDllFull), expectedCatSha, StringComparison.Ordinal),
                "D3-D #5b: Setup failed to corrupt workspace catalog DLL.");

            var repairedModel = repairWs.LoadModel(out _, loadDefaultUserFile: false);
            Check(repairedModel.Find("TEST_F2_REFRESHED_OPT").Value == "y",
                "D3-D #5b: LoadModel must still load valid modules after repairing corrupted catalog DLL.");
            Check(string.Equals(SidecarCompiler.ComputeFileSha256Hex(catDllFull), expectedCatSha, StringComparison.Ordinal),
                "D3-D #5b: RefreshSourceCatalogIfNeeded must overwrite corrupted build/catalog/<id>.dll atomically.");
        }

        // [D3-E P3 #9] Deleting csconfig-workspace.json after opening an unregistered session must cause
        // LoadModel() to throw "reconfigured" and MUST NOT resurrect csconfig-workspace.json.
        {
            var deletedDescWs = ConfigWorkspace.Open(resetWs);
            File.Delete(wsDescPath);
            RejectWithMessage(() => deletedDescWs.LoadModel(out _, loadDefaultUserFile: false), "reconfigured");
            Check(!File.Exists(wsDescPath),
                "D3-E P3 #9: RefreshSourceCatalogIfNeeded must NOT recreate a deleted csconfig-workspace.json.");
        }
    }
    finally
    {
        CSConfigCache.ActiveWorkspaceCacheDir = prevActiveCache;
        TryDeleteDirectory(resetTemp.FullName);
    }
}

// [Macro F5] Zero-regex semantic promptless driver discovery & unselected module isolation:
//   1. Config<bool>("SYM_HELP_SEMI").Help("a; b").Prompt("Has prompt") -> NOT locked to "n"
//   2. Multi-statement var x = Config<bool>("SYM_MULTI"); x.Prompt("Multi"); -> NOT locked to "n"
//   3. Commented-out // Config<bool>("SYM_COMMENTED") -> NOT injected into HardwareFacts.Symbols
//   4. Prompted config selecting/implying internal promptless bool -> NOT locked to "n" (stays selectable),
//      while unreferenced promptless driver symbol UNUSED_DRIVER IS locked to "n"
//   5. Unselected sibling modules under modules/ are NOT scanned when promptlessDrivers is omitted or scoped
{
    string? prevActiveCache = CSConfigCache.ActiveWorkspaceCacheDir;
    var f5Temp = Directory.CreateTempSubdirectory("csconfig-f5-semantic-");
    try
    {
        CSConfigCache.ActiveWorkspaceCacheDir = Path.Combine(f5Temp.FullName, ".cache");
        string f5ModDir = Path.Combine(f5Temp.FullName, "Test.F5Semantic");
        Directory.CreateDirectory(f5ModDir);
        string f5Sidecar = Path.Combine(f5ModDir, "CSConfig.cs");
        File.WriteAllText(f5Sidecar, """
            using CSConfig.Runtime;

            namespace Test.F5Semantic.ConfigDescriptions;

            internal sealed class F5SemanticMenu : Menu
            {
                public Config<bool> SymHelpSemi { get; private set; } = null!;
                public Config<bool> SymMulti { get; private set; } = null!;
                public Config<bool> UserFeature { get; private set; } = null!;
                public Config<bool> InternalHelper { get; private set; } = null!;
                public Config<bool> ImpliedHelper { get; private set; } = null!;
                public Config<bool> UnusedDriver { get; private set; } = null!;

                internal F5SemanticMenu()
                {
                    SymHelpSemi = this.Config<bool>("SYM_HELP_SEMI")
                        .Help("a; b")
                        .Prompt("Has prompt after semicolon in help")
                        .Default(false);

                    var multi = this.Config<bool>("SYM_MULTI");
                    multi.Prompt("Multi-statement prompt");
                    multi.Default(false);
                    SymMulti = multi;

                    // this.Config<bool>("SYM_COMMENTED").Default(false);
                    /* this.Config<bool>("SYM_BLOCK_COMMENTED").Default(false); */

                    UserFeature = this.Config<bool>("USER_FEATURE")
                        .Prompt("Enable user feature")
                        .Default(false);

                    InternalHelper = this.Config<bool>("INTERNAL_HELPER")
                        .Default(false);

                    ImpliedHelper = this.Config<bool>("IMPLIED_HELPER")
                        .Default(false);

                    UserFeature.Imply(ImpliedHelper);
                    if (UserFeature.Value)
                    {
                        InternalHelper.Value = true;
                    }

                    UnusedDriver = this.Config<bool>("UNUSED_DRIVER")
                        .Default(false);
                }
            }
            """ + "\n");

        var f5Discovered = BoardProfiles.DiscoverPromptlessDriverSymbols(
            repoRoot: null,
            selectedModuleRoots: [("modules/Test.F5Semantic", f5ModDir)])
            .ToDictionary(x => x.Symbol, x => x.LogicalSource, StringComparer.Ordinal);

        Check(!f5Discovered.ContainsKey("SYM_HELP_SEMI"), "F5-1: .Help(\"a; b\").Prompt(...) must NOT be treated as promptless.");
        Check(!f5Discovered.ContainsKey("SYM_MULTI"), "F5-2: Multi-statement var x = Config<bool>(...); x.Prompt(...) must NOT be treated as promptless.");
        Check(!f5Discovered.ContainsKey("SYM_COMMENTED") && !f5Discovered.ContainsKey("SYM_BLOCK_COMMENTED"),
            "F5-3: Commented-out Config<bool>(...) must NOT be discovered.");
        Check(!f5Discovered.ContainsKey("INTERNAL_HELPER") && !f5Discovered.ContainsKey("IMPLIED_HELPER"),
            "F5-4: Promptless helper selected/implied by a prompted config must NOT be locked to 'n'.");
        Check(f5Discovered.TryGetValue("UNUSED_DRIVER", out string? unusedSrc) &&
              unusedSrc == "modules/Test.F5Semantic/CSConfig.cs",
            $"F5-4: Unreferenced promptless driver UNUSED_DRIVER must be discovered (got '{unusedSrc ?? "<missing>"}').");

        var f5Profile = HardwareProfile.From(new EmptyPeripheralsBoard(), mainSourceFile: "devicetree/board.cs");
        var f5Facts = NuttXHardwareLoader.CreateFacts(
            f5Profile,
            f5Discovered.Select(kv => (kv.Key, kv.Value)).ToArray());
        Check(!f5Facts.Symbols.ContainsKey("SYM_COMMENTED") &&
              !f5Facts.Symbols.ContainsKey("SYM_HELP_SEMI") &&
              !f5Facts.Symbols.ContainsKey("SYM_MULTI") &&
              !f5Facts.Symbols.ContainsKey("INTERNAL_HELPER") &&
              !f5Facts.Symbols.ContainsKey("IMPLIED_HELPER") &&
              f5Facts.Symbols.TryGetValue("UNUSED_DRIVER", out var unusedFact) && unusedFact.Value == "n",
            "F5: HardwareFacts.Symbols must lock only UNUSED_DRIVER to 'n'.");

        var f5Compiled = SidecarCompiler.CompileOrLoad([new SidecarRootSpec("modules/Test.F5Semantic", f5ModDir)]);
        var f5Model = ConvertedConfig.Load(new SidecarLoadOptions
        {
            EntrySource = "modules/Test.F5Semantic/CSConfig.cs",
            PrecompiledModules = f5Compiled,
            HardwareFacts = f5Facts,
            SymbolFormat = NuttXSymbolFormat.Instance
        });
        Check(f5Model.Find("SYM_HELP_SEMI").Editable && f5Model.Find("SYM_MULTI").Editable,
            "F5: SYM_HELP_SEMI and SYM_MULTI must remain editable.");
        Check(f5Model.Find("INTERNAL_HELPER").Value == "n" && f5Model.Find("IMPLIED_HELPER").Value == "n",
            "F5: INTERNAL_HELPER and IMPLIED_HELPER start as 'n' before USER_FEATURE is enabled.");
        f5Model.SetValues(new Dictionary<string, string> { ["USER_FEATURE"] = "y" });
        Check(f5Model.Find("INTERNAL_HELPER").Value == "y" && f5Model.Find("IMPLIED_HELPER").Value == "y",
            "F5-4: Enabling prompted USER_FEATURE must select INTERNAL_HELPER and imply IMPLIED_HELPER (not locked to 'n').");
        Check(f5Model.Find("UNUSED_DRIVER").Value == "n" && !f5Model.Find("UNUSED_DRIVER").Editable,
            "F5-4: UNUSED_DRIVER must remain locked to 'n' and read-only.");

        // F5-5: Unselected sibling modules under repo modules/ must NOT leak into NuttXLoadedHardware
        // even when promptlessDrivers is omitted (null).
        var h723Loaded = BoardTreeLoader.Load(h723BoardManifest, h723SocManifest);
        var ctor = typeof(NuttXLoadedHardware).GetConstructor(
            BindingFlags.Instance | BindingFlags.NonPublic,
            binder: null,
            [typeof(HardwareProfile), typeof(string), typeof(IReadOnlyList<(string Symbol, string LogicalSource)>)],
            modifiers: null) ?? throw new InvalidDataException("Missing internal NuttXLoadedHardware constructor.");
        var loadedDefault = (NuttXLoadedHardware)ctor.Invoke([h723Loaded, "ics-stm32h723zg:nsh", null]);
        Check(!loadedDefault.Facts.Symbols.ContainsKey("AT24CXX") &&
              !loadedDefault.Facts.Symbols.ContainsKey("FT5446U") &&
              !loadedDefault.Facts.Symbols.ContainsKey("GOODIX_GT9XX"),
            "F5-5: NuttXLoadedHardware with promptlessDrivers=null must NOT scan unselected repo modules (AT24CXX/FT5446U/GOODIX_GT9XX).");
        Check(loadedDefault.Facts.Symbols.TryGetValue("STM32H7_QSPI_FLASH", out var qspiFact) && qspiFact.Value == "n",
            "F5-5: NuttXLoadedHardware with promptlessDrivers=null must still lock unused drivers from selected SoC module (STM32H7_QSPI_FLASH).");
    }
    finally
    {
        CSConfigCache.ActiveWorkspaceCacheDir = prevActiveCache;
        TryDeleteDirectory(f5Temp.FullName);
    }
}

// [Macro U6-F1] Zero baked CSConfig.RepoRoot metadata & non-throwing relocated project script resolution.
{
    var repoRootAttrs = typeof(ConfigWorkspace).Assembly
        .GetCustomAttributes(typeof(AssemblyMetadataAttribute), inherit: false)
        .OfType<AssemblyMetadataAttribute>()
        .Where(a => string.Equals(a.Key, "CSConfig.RepoRoot", StringComparison.Ordinal))
        .ToArray();
    Check(repoRootAttrs.Length == 0,
        $"U6-F1: CSConfig.NuttX assembly must not bake CSConfig.RepoRoot metadata (found {repoRootAttrs.Length}).");

    var resolveScriptMethod = typeof(ConfigWorkspace).GetMethod(
        "ResolveProjectInitScript",
        BindingFlags.Static | BindingFlags.NonPublic)
        ?? throw new InvalidDataException("U6-F1: Missing ConfigWorkspace.ResolveProjectInitScript method.");

    string savedCwd = Directory.GetCurrentDirectory();
    var isolatedCwd = Directory.CreateTempSubdirectory("csconfig-u6f1-cwd-");
    try
    {
        Directory.SetCurrentDirectory(isolatedCwd.FullName);
        string resolvedScript = (string)(resolveScriptMethod.Invoke(null, null)
            ?? throw new InvalidDataException("U6-F1: ResolveProjectInitScript returned null."));
        Check(File.Exists(resolvedScript) &&
              string.Equals(Path.GetFileName(resolvedScript), "project.py", StringComparison.OrdinalIgnoreCase),
            $"U6-F1: ResolveProjectInitScript from isolated temp cwd returned invalid script '{resolvedScript}'.");
    }
    finally
    {
        Directory.SetCurrentDirectory(savedCwd);
        TryDeleteDirectory(isolatedCwd.FullName);
    }
}

// [Macro U6-F3] SidecarCompiler.LoadModulesFromDllPath must verify SHA-256 of immutableCacheDllPath
// and fall back cleanly to authoritative workspaceCatalogDll on mismatch.
{
    string? prevActiveCache = CSConfigCache.ActiveWorkspaceCacheDir;
    var u6f3Temp = Directory.CreateTempSubdirectory("csconfig-u6f3-cache-sha-");
    try
    {
        CSConfigCache.ActiveWorkspaceCacheDir = Path.Combine(u6f3Temp.FullName, ".cache");
        string dirA = Path.Combine(u6f3Temp.FullName, "modA");
        string dirB = Path.Combine(u6f3Temp.FullName, "modB");
        Directory.CreateDirectory(dirA);
        Directory.CreateDirectory(dirB);
        File.WriteAllText(Path.Combine(dirA, "CSConfig.cs"), """
            using CSConfig.Runtime;
            namespace Test.U6F3Alpha.ConfigDescriptions;
            internal sealed class U6F3AlphaMenu : Menu
            {
                internal U6F3AlphaMenu() { this.Config("TEST_U6F3_ALPHA", "Alpha flag", true); }
            }
            """ + "\n");
        File.WriteAllText(Path.Combine(dirB, "CSConfig.cs"), """
            using CSConfig.Runtime;
            namespace Test.U6F3Beta.ConfigDescriptions;
            internal sealed class U6F3BetaMenu : Menu
            {
                internal U6F3BetaMenu() { this.Config("TEST_U6F3_BETA", "Beta flag", true); }
            }
            """ + "\n");

        var catA = SidecarCompiler.BuildCatalog([new SidecarRootSpec("modA", dirA)]);
        var catB = SidecarCompiler.BuildCatalog([new SidecarRootSpec("modB", dirB)]);
        string workspaceDllA = Path.Combine(u6f3Temp.FullName, "workspace-catalog.dll");
        File.Copy(catA.CachedDllPath, workspaceDllA, overwrite: true);
        string shaA = SidecarCompiler.ComputeFileSha256Hex(workspaceDllA);

        void AssertLoadedAlphaOnly(ConfigModule[] loadedMods, string label)
        {
            var loadedCfg = ConvertedConfig.Load(new SidecarLoadOptions
            {
                EntrySource = "modA/CSConfig.cs",
                PrecompiledModules = loadedMods,
                SymbolFormat = NuttXSymbolFormat.Instance
            });
            Check(loadedCfg.Find("TEST_U6F3_ALPHA").Value == "y", $"{label}: Expected TEST_U6F3_ALPHA from workspace DLL.");
            bool hasBeta = false;
            try { _ = loadedCfg.Find("TEST_U6F3_BETA"); hasBeta = true; }
            catch (KeyNotFoundException) { }
            Check(!hasBeta, $"{label}: Mismatched cache DLL leaked TEST_U6F3_BETA.");
        }

        // Mismatched cache DLL with expectedSha256 == null -> must compare against workspaceDllA and ignore catB.
        AssertLoadedAlphaOnly(
            SidecarCompiler.LoadModulesFromDllPath(workspaceDllA, catB.CachedDllPath, expectedSha256: null),
            "U6-F3 (null expectedSha)");

        // Mismatched cache DLL with explicit expectedSha256 == shaA -> must reject catB and load workspaceDllA.
        AssertLoadedAlphaOnly(
            SidecarCompiler.LoadModulesFromDllPath(workspaceDllA, catB.CachedDllPath, expectedSha256: shaA),
            "U6-F3 (explicit expectedSha)");

        // Matching cache DLL with explicit expectedSha256 == shaA -> fast immutable load succeeds cleanly.
        AssertLoadedAlphaOnly(
            SidecarCompiler.LoadModulesFromDllPath(workspaceDllA, catA.CachedDllPath, expectedSha256: shaA),
            "U6-F3 (matching expectedSha)");
    }
    finally
    {
        CSConfigCache.ActiveWorkspaceCacheDir = prevActiveCache;
        TryDeleteDirectory(u6f3Temp.FullName);
    }
}

// [D3-E-1 + Macro F5 + D3-E P2 #6] SoC fast-stat cache (SocStat.v9) must track absent convention dirs (host/) as ABSENT|,
// enforce 100% pruning parity between CollectFiles and SocStat (bin/obj/.git pruned everywhere, tools/ pruned ONLY directly
// under socHostDir, NOT under socTreeDir or socHostDir/nested/tools), prevent post-compile TOCTOU poisoning, and leave zero .tmp files.
{
    string? prevActiveCache = CSConfigCache.ActiveWorkspaceCacheDir;
    var miniTemp = Directory.CreateTempSubdirectory("csconfig-soc-faststat-");
    try
    {
        CSConfigCache.ActiveWorkspaceCacheDir = Path.Combine(miniTemp.FullName, ".cache");
        string miniRoot = miniTemp.FullName;
        string miniSocRoot = Path.Combine(miniRoot, "soc");
        string miniSocDt = Path.Combine(miniSocRoot, "devicetree");
        string miniBoardRoot = Path.Combine(miniRoot, "board");
        string miniBoardDt = Path.Combine(miniBoardRoot, "devicetree");
        Directory.CreateDirectory(miniSocDt);
        Directory.CreateDirectory(Path.Combine(miniSocDt, "tools", "sub"));
        Directory.CreateDirectory(Path.Combine(miniSocDt, "bin", "Debug"));
        Directory.CreateDirectory(Path.Combine(miniSocDt, ".git", "hooks"));
        Directory.CreateDirectory(miniBoardDt);

        // File under devicetree/bin/Debug and devicetree/.git must NEVER be compiled!
        File.WriteAllText(Path.Combine(miniSocDt, "bin", "Debug", "PrunedBin.cs"),
            "namespace Test.MiniSoc; public static class PrunedBin { }\n");
        File.WriteAllText(Path.Combine(miniSocDt, ".git", "hooks", "PrunedGit.cs"),
            "namespace Test.MiniSoc; public static class PrunedGit { }\n");

        string miniSocManifest = Path.Combine(miniSocRoot, "module.json");
        File.WriteAllText(miniSocManifest, """{"id":"Test.MiniSoc","kind":"soc"}""" + "\n");
        File.WriteAllText(Path.Combine(miniSocDt, "MiniChip.cs"), """
            using CSConfig.Hardware;

            namespace Test.MiniSoc;

            public sealed class MiniChip : IChip
            {
                public static readonly MiniChip Instance = new();
                public string Name => "MiniChip";
                public string Architecture => "arm";
                public IReadOnlyDictionary<string, string> Identity { get; } = new Dictionary<string, string>();
                public IReadOnlyList<MemoryWindow> MemoryWindows { get; } =
                [
                    new MemoryWindow("flash", 0x0800_0000, 0x0800_0000, 0x0010_0000, 1UL, MemoryAccess.ReadExecute, CachePolicy.WriteThrough, 32u)
                ];
                public IReadOnlyList<IProviderNode> Providers { get; } = [];
            }

            public sealed class MiniClockPlan : IClockPlan
            {
                public ulong SystemClockHz => 100_000_000;
                public CValue Config => new CInt(0);
                public void Validate(ValidationContext ctx, IChip chip) { }
            }
            """ + "\n");

        string miniBoardManifest = Path.Combine(miniBoardRoot, "module.json");
        File.WriteAllText(miniBoardManifest, """{"id":"Test.MiniBoard","kind":"board","depends":["Test.MiniSoc"]}""" + "\n");
        File.WriteAllText(Path.Combine(miniBoardDt, "board.cs"), """
            using CSConfig.Hardware;
            using Test.MiniSoc;

            namespace Test.MiniBoard;

            public sealed class MiniBoardDef : BoardDefinition
            {
                public override string Name => "mini-board";
                public override IChip Chip => MiniChip.Instance;
                public override IClockPlan Clock => new MiniClockPlan();
                public override IEnumerable<IDeviceNode> Devices => [];
                public override FirmwareDecl Firmware => new()
                {
                    Dtb = DtbPartition.Flash(0x080E_0000, 16 * 1024)
                };
            }
            """ + "\n");

        // Load 1: host/ does not exist yet -> populates SoC fast-stat cache with ABSENT|<socRoot>/host.
        var profile1 = BoardTreeLoader.Load(miniBoardManifest, miniSocManifest);
        var asm1 = profile1.MainBoard.Chip.GetType().Assembly;
        Check(asm1.GetType("Test.MiniSoc.ExtraHelper") == null &&
              asm1.GetType("Test.MiniSoc.PrunedBin") == null &&
              asm1.GetType("Test.MiniSoc.PrunedGit") == null,
            "D3-E-1/P2-6: Initial SoC assembly must exclude ExtraHelper, bin/, and .git/.");

        string socCacheDir = Path.Combine(CSConfigCache.Root, "soc");
        string miniSocHostDir = Path.GetFullPath(Path.Combine(miniSocRoot, "host"));
        string? matchedStatFile = Directory.GetFiles(socCacheDir, "stat-*.txt")
            .FirstOrDefault(p => File.ReadAllText(p).Contains("ABSENT|" + miniSocHostDir, StringComparison.Ordinal));
        Check(matchedStatFile != null,
            "D3-E-1: SoC fast-stat cache must explicitly record ABSENT|<socRoot>/host.");
        string statText1 = File.ReadAllText(matchedStatFile!);
        string socHash1 = statText1.Split('\n', StringSplitOptions.RemoveEmptyEntries)[0].Trim();
        string expectedSocDll1 = CSConfigCache.GetDllPath("soc", socHash1, enableReadyToRun: true);
        Check(string.Equals(Path.GetFullPath(asm1.Location), Path.GetFullPath(expectedSocDll1), StringComparison.Ordinal),
            $"Macro F2: SoC assembly must be cached via CSConfigCache.GetDllPath(enableReadyToRun: true) (got '{asm1.Location}', expected '{expectedSocDll1}').");
        Check(!statText1.Contains(Path.Combine("bin", "Debug"), StringComparison.OrdinalIgnoreCase) &&
              !statText1.Contains(Path.Combine(".git", "hooks"), StringComparison.OrdinalIgnoreCase) &&
              statText1.Contains(Path.Combine("tools", "sub"), StringComparison.OrdinalIgnoreCase),
            "D3-E P2-6: SocStat must prune bin/ and .git/ while tracking devicetree/tools/sub (matching CollectFiles).");
        Check(Directory.GetFiles(socCacheDir, "*.tmp").Length == 0,
            "Macro F5: WriteSocStat must leave zero .tmp files.");

        // Load 2 (before host/ exists): hits fast-stat cache cleanly via CSConfigCache.GetDllPath.
        var tryHitSocStat = typeof(BoardTreeLoader).GetMethod("TryHitSocStat", BindingFlags.Static | BindingFlags.NonPublic)!;
        object?[] socStatArgs = [miniSocRoot, miniSocManifest, miniSocDt, miniSocHostDir, null, null];
        Check((bool)tryHitSocStat.Invoke(null, socStatArgs)! &&
              string.Equals(Path.GetFullPath((string)socStatArgs[5]!), Path.GetFullPath(expectedSocDll1), StringComparison.Ordinal),
            "Macro F2: TryHitSocStat must hit and resolve R2R-isolated SoC DLL via CSConfigCache.GetDllPath.");
        var profile1Hit = BoardTreeLoader.Load(miniBoardManifest, miniSocManifest);
        Check(ReferenceEquals(profile1Hit.MainBoard.Chip.GetType().Assembly, asm1),
            "D3-E-1: Reloading unchanged SoC should hit fast-stat cache.");

        // Adding a file under <socTreeDir>/tools/sub/ MUST invalidate SocStat and compile TreeToolsHelper (pruning parity)!
        File.WriteAllText(Path.Combine(miniSocDt, "tools", "sub", "TreeToolsHelper.cs"), """
            namespace Test.MiniSoc;

            public static class TreeToolsHelper
            {
                public const int Value = 7;
            }
            """ + "\n");
        var profileTreeTools = BoardTreeLoader.Load(miniBoardManifest, miniSocManifest);
        var treeToolsType = profileTreeTools.MainBoard.Chip.GetType().Assembly.GetType("Test.MiniSoc.TreeToolsHelper");
        Check(treeToolsType != null && (int)treeToolsType.GetField("Value")!.GetRawConstantValue()! == 7,
            "D3-E P2-6: Adding devicetree/tools/sub/TreeToolsHelper.cs must invalidate SocStat and compile it.");

        // Create <socRoot>/host/ExtraHelper.cs plus top-level host/tools/ (pruned!) and host/nested/tools/ (included!).
        Directory.CreateDirectory(miniSocHostDir);
        Directory.CreateDirectory(Path.Combine(miniSocHostDir, "obj", "Release"));
        Directory.CreateDirectory(Path.Combine(miniSocHostDir, "tools", "sub"));
        Directory.CreateDirectory(Path.Combine(miniSocHostDir, "nested", "tools"));
        File.WriteAllText(Path.Combine(miniSocHostDir, "tools", "sub", "IgnoredHostTool.cs"),
            "namespace Test.MiniSoc; public static class IgnoredHostTool { }\n");
        File.WriteAllText(Path.Combine(miniSocHostDir, "ExtraHelper.cs"), """
            namespace Test.MiniSoc;

            public static class ExtraHelper
            {
                public const int Marker = 42;
            }
            """ + "\n");

        // Load 3: ABSENT|<socRoot>/host now exists -> fast-stat invalidates and compiles ExtraHelper.cs while pruning host/tools/!
        var profile2 = BoardTreeLoader.Load(miniBoardManifest, miniSocManifest);
        var asm2 = profile2.MainBoard.Chip.GetType().Assembly;
        var extraType = asm2.GetType("Test.MiniSoc.ExtraHelper");
        Check(extraType != null && (int)extraType.GetField("Marker")!.GetRawConstantValue()! == 42 &&
              asm2.GetType("Test.MiniSoc.IgnoredHostTool") == null,
            "D3-E-1/P2-6: Creating host/ExtraHelper.cs must compile ExtraHelper while excluding top-level host/tools/.");
        string statText2 = File.ReadAllText(matchedStatFile!);
        Check(!statText2.Contains(Path.Combine("obj", "Release"), StringComparison.OrdinalIgnoreCase) &&
              !statText2.Contains(Path.Combine("host", "tools"), StringComparison.OrdinalIgnoreCase) &&
              statText2.Contains(Path.Combine("nested", "tools"), StringComparison.OrdinalIgnoreCase) &&
              statText2.Contains("ExtraHelper.cs", StringComparison.Ordinal),
            "D3-E P2-6: Updated SocStat must include ExtraHelper.cs & host/nested/tools while pruning obj/Release & top-level host/tools.");

        // Adding a file under <socHostDir>/nested/tools/ MUST invalidate SocStat and compile NestedToolsHelper!
        File.WriteAllText(Path.Combine(miniSocHostDir, "nested", "tools", "NestedToolsHelper.cs"), """
            namespace Test.MiniSoc;

            public static class NestedToolsHelper
            {
                public const int Value = 19;
            }
            """ + "\n");
        var profileNestedTools = BoardTreeLoader.Load(miniBoardManifest, miniSocManifest);
        var nestedToolsType = profileNestedTools.MainBoard.Chip.GetType().Assembly.GetType("Test.MiniSoc.NestedToolsHelper");
        Check(nestedToolsType != null && (int)nestedToolsType.GetField("Value")!.GetRawConstantValue()! == 19,
            "D3-E P2-6: Adding host/nested/tools/NestedToolsHelper.cs must invalidate SocStat and compile it.");

        // Verify SocStat.v9 post-compile TOCTOU guard: mutating a watched file prevents WriteSocStat from publishing a poisoned stat file.
        {
            var socStatSnapType = typeof(BoardTreeLoader).GetNestedType("SocStatSnapshot", BindingFlags.NonPublic)!;
            var dirStatType = typeof(BoardTreeLoader).GetNestedType("DirStat", BindingFlags.NonPublic)!;
            var fileStatType = typeof(BoardTreeLoader).GetNestedType("FileStat", BindingFlags.NonPublic)!;
            var isCurrentMethod = typeof(BoardTreeLoader).GetMethod("IsSocStatSnapshotCurrent", BindingFlags.Static | BindingFlags.NonPublic)!;
            var writeSocStatMethod = typeof(BoardTreeLoader).GetMethod("WriteSocStat", BindingFlags.Static | BindingFlags.NonPublic)!;
            var computeSocStatPathMethod = typeof(BoardTreeLoader).GetMethod("ComputeSocStatPath", BindingFlags.Static | BindingFlags.NonPublic)!;

            string toctouRoot = Path.Combine(miniRoot, "soc-toctou");
            string toctouDt = Path.Combine(toctouRoot, "devicetree");
            string toctouHost = Path.Combine(toctouRoot, "host");
            Directory.CreateDirectory(toctouDt);
            string toctouManifest = Path.Combine(toctouRoot, "module.json");
            File.WriteAllText(toctouManifest, "{\"id\":\"Test.ToctouSoc\",\"kind\":\"soc\"}\n");
            var mfInfo = new FileInfo(toctouManifest);
            var dirArr = Array.CreateInstance(dirStatType, 1);
            dirArr.SetValue(Activator.CreateInstance(dirStatType, Path.GetFullPath(toctouDt), Directory.GetLastWriteTimeUtc(toctouDt).Ticks)!, 0);
            var fileArr = Array.CreateInstance(fileStatType, 1);
            fileArr.SetValue(Activator.CreateInstance(fileStatType, mfInfo.FullName, mfInfo.Length, mfInfo.LastWriteTimeUtc.Ticks)!, 0);
            object socSnap = Activator.CreateInstance(socStatSnapType, new[] { Path.GetFullPath(toctouHost) }, dirArr, fileArr)!;

            Check((bool)isCurrentMethod.Invoke(null, [socSnap])!,
                "D3-E P2-6: Unchanged SocStatSnapshot must validate as current.");
            string toctouStatPath = (string)computeSocStatPathMethod.Invoke(null, [toctouRoot, toctouManifest, toctouDt, toctouHost])!;
            if (File.Exists(toctouStatPath))
                File.Delete(toctouStatPath);

            File.WriteAllText(toctouManifest, "{\"id\":\"Test.ToctouSoc\",\"kind\":\"soc\",\"mutated\":true}\n");
            Check(!(bool)isCurrentMethod.Invoke(null, [socSnap])!,
                "D3-E P2-6: Mutating manifest must invalidate SocStatSnapshot.");
            writeSocStatMethod.Invoke(null, [toctouRoot, toctouManifest, toctouDt, toctouHost, socSnap, "deadbeef"]);
            Check(!File.Exists(toctouStatPath),
                "D3-E P2-6: WriteSocStat must NOT write poisoned SocStat.v9 when an input mutated post-snapshot.");
        }
    }
    finally
    {
        CSConfigCache.ActiveWorkspaceCacheDir = prevActiveCache;
        TryDeleteDirectory(miniTemp.FullName);
    }
}

Console.WriteLine("DriverInclusionChecks (§8.1 Test 6 DEC-8 & WP8 single workspace format) passed.");

string BuildH723InputsJson(
    string profile,
    string baseline,
    (string Id, string Kind, string Root, string Manifest, string CmakeTarget)? extraModule = null,
    bool includeProject = false)
{
    string w25Manifest = Path.Combine(repoRoot, "modules", "Memory", "devices", "w25qxx", "module.json");
    string ytManifest = Path.Combine(repoRoot, "modules", "Network", "devices", "yt8512h", "module.json");

    static JsonNode MakeModule(string id, string kind, string manifest, string cmakeTarget, string? root = null) =>
        new JsonObject
        {
            ["id"] = id,
            ["kind"] = kind,
            ["version"] = "1.0.0",
            ["root"] = root ?? Path.GetDirectoryName(manifest)!,
            ["manifest"] = manifest,
            ["cmakeTarget"] = cmakeTarget
        };

    var modules = new JsonArray(
        MakeModule("ST.stm32h7", "soc", h723SocManifest, "arch"),
        MakeModule("Memory.w25qxx", "driver", w25Manifest, "Memory::w25qxx"),
        MakeModule("Network.yt8512h", "driver", ytManifest, "Network::yt8512h"));
    if (extraModule is { } extra)
        modules.Add(MakeModule(extra.Id, extra.Kind, extra.Manifest, extra.CmakeTarget, extra.Root));
    modules.Add(MakeModule("ICS.stm32h723zg", "board", h723BoardManifest, "board"));

    var rootObj = new JsonObject
    {
        ["nuttxRoot"] = nuttxRoot,
        ["appsRoot"] = Path.Combine(repoRoot, "apps")
    };
    if (includeProject)
    {
        rootObj["project"] = new JsonObject
        {
            ["kernel"] = new JsonObject { ["id"] = "nuttx", ["version"] = "1.0.0" },
            ["apps"] = new JsonObject { ["id"] = "apps", ["version"] = "1.0.0" },
            ["packages"] = new JsonObject { ["ICS"] = "1.0.0" },
            ["board"] = new JsonObject { ["id"] = "ICS.stm32h723zg", ["profile"] = profile }
        };
    }
    rootObj["board"] = new JsonObject
    {
        ["id"] = "ICS.stm32h723zg",
        ["profile"] = profile,
        ["baseline"] = baseline,
        ["module"] = "ICS.stm32h723zg"
    };
    rootObj["modules"] = modules;
    return rootObj.ToJsonString() + "\n";
}

static string ExportHeaderText(IHostAdapter host, ConvertedConfig cfg)
{
    string tmp = Path.GetTempFileName();
    try
    {
        host.ConfigExporter.Export(cfg, new ConfigExportOptions(tmp));
        return File.ReadAllText(tmp);
    }
    finally
    {
        File.Delete(tmp);
    }
}

static void TryDeleteDirectory(string path)
{
    try { Directory.Delete(path, true); }
    catch (IOException) { }
    catch (UnauthorizedAccessException) { }
}

static void Check(bool ok, string msg)
{
    if (!ok)
        throw new InvalidDataException(msg);
}

static void Reject(Action action)
{
    try
    {
        action();
    }
    catch (Exception ex) when (ex is ArgumentException or InvalidOperationException or InvalidDataException)
    {
        return;
    }
    throw new InvalidDataException("Expected read-only or invalid action to be rejected.");
}

static void RejectWithMessage(Action action, string expectedFragment)
{
    try
    {
        action();
    }
    catch (Exception ex) when (ex is ArgumentException or InvalidOperationException or InvalidDataException)
    {
        if (!ex.Message.Contains(expectedFragment, StringComparison.Ordinal))
            throw new InvalidDataException($"Expected rejection message containing '{expectedFragment}', got '{ex.Message}'.");
        return;
    }
    throw new InvalidDataException($"Expected rejection containing '{expectedFragment}', but action succeeded.");
}

internal static class TestSpiAndMtdRefs
{
    public static readonly FamilyRef SpiFamilyRef = new(
        Name: "spi",
        ConfigSymbol: "OS_SPI",
        DeviceType: new CType("os_spi_dev", "<nuttx/typed/backend/spi_storage.h>"),
        FamilyConfigType: new CType("os_spi_family_config", "<nuttx/typed/backend/spi.h>"),
        PublicHeader: "<nuttx/typed/spi.h>",
        StorageHeader: "<nuttx/typed/backend/spi_storage.h>");

    public static readonly DriverRef Stm32H7SpiDriver = new(
        Symbol: "stm32h7_spi_driver",
        Compatible: "st,stm32h7-spi",
        Header: "<arch/chip/stm32h7_spi.h>",
        ConfigSymbol: "STM32H7_SPI",
        Family: SpiFamilyRef);

    public static readonly FamilyRef MtdFamilyRef = new(
        Name: "mtd",
        ConfigSymbol: "OS_MTD",
        DeviceType: new CType("os_mtd_dev", "<nuttx/typed/backend/mtd_storage.h>"),
        FamilyConfigType: new CType("os_mtd_family_config", "<nuttx/typed/backend/mtd.h>"),
        PublicHeader: "<nuttx/typed/mtd.h>",
        StorageHeader: "<nuttx/typed/backend/mtd_storage.h>");

    public static readonly DriverRef W25qxxDriver = new(
        Symbol: "w25qxx_driver",
        Compatible: "winbond,w25qxx",
        Header: "<w25qxx/w25qxx.h>",
        ConfigSymbol: "W25QXX",
        Family: MtdFamilyRef);
}

internal abstract class TestH723BoardBase : BoardDefinition
{
    protected static readonly PartSelection H723 = STM32H723ZGT6.Chip;

    protected static H723ClockPlan CreateClockPlan(
        uint pll2M = 0,
        uint pll2N = 0,
        uint pll2R = 0,
        SdmmcClockSource sdmmcSource = SdmmcClockSource.None,
        UsbClockSource usbSource = UsbClockSource.None) => new()
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4,
        Pll1N = 275,
        Pll1P = 1,
        Pll2M = pll2M,
        Pll2N = pll2N,
        Pll2R = pll2R,
        SdmmcSource = sdmmcSource,
        UsbSource = usbSource,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1,
        AhbDivider = 2,
        Apb1Divider = 2,
        Apb2Divider = 2,
        Apb3Divider = 2,
        Apb4Divider = 2
    };

    protected static readonly H723ClockPlan ClockPlan = CreateClockPlan();

    protected static readonly H723ClockPlan SdmmcClockPlan = CreateClockPlan(
        pll2M: 4,
        pll2N: 200,
        pll2R: 2,
        sdmmcSource: SdmmcClockSource.Pll2R);

    protected static DtbPartition DefaultDtb => DtbPartition.Flash(0x080E0000, 16 * 1024);

    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => H723;
    public override IClockPlan Clock => ClockPlan;
    public override FirmwareDecl Firmware => new() { Dtb = DefaultDtb };
}

internal sealed class UartOnlyBoard : TestH723BoardBase
{
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Uart("uart0", H723.USART1)
        {
            Tx = H723.PA9, Rx = H723.PA10,
            RxIo = Io.Dma(H723.DMA1.Stream0), TxIo = Io.Dma(H723.DMA1.Stream1)
        },
    ];

    public override Aliases Aliases => [Alias.Required("debug", "uart0")];
    public override Chosen Chosen => new() { Console = "uart0" };
}

internal sealed class UartPlusReservedSpiW25qBoard : TestH723BoardBase
{
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Uart("uart0", H723.USART1) { Tx = H723.PA9, Rx = H723.PA10 },
    ];

    public override Aliases Aliases => [Alias.Required("debug", "uart0")];
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DefaultDtb,
        AlsoSupport =
        [
            new DriverSupport(TestSpiAndMtdRefs.Stm32H7SpiDriver, MaxDevices: 2),
            new DriverSupport(TestSpiAndMtdRefs.W25qxxDriver, MaxDevices: 1),
        ],
        OptionalAliases = [("storage", TestSpiAndMtdRefs.MtdFamilyRef)]
    };
}

internal sealed class EmptyPeripheralsBoard : TestH723BoardBase
{
    public override IEnumerable<IDeviceNode> Devices => [];
}

internal sealed class RealSdmmcBoard(TransportMode transport) : TestH723BoardBase
{
    public override IClockPlan Clock => SdmmcClockPlan;

    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Sdmmc("sd0", H723.SDMMC2)
        {
            Ck = H723.PD6, Cmd = H723.PA0,
            Data = [H723.PB14, H723.PB15, H723.PG11, H723.PG12],
            CardDetect = H723.PD12.ActiveLow(),
            MaxHz = 50_000_000,
            Media = SdmmcMediaPolicy.SdOnly,
            Transfer = transport switch
            {
                TransportMode.Poll => Io.Poll,
                TransportMode.Irq => Io.Irq,
                _ => Io.Dma()
            },
            BounceSectors = transport == TransportMode.Dma ? 8u : 0u
        }
    ];

    public override Aliases Aliases => [Alias.Required("sdcard", "sd0")];
    public override Chosen Chosen => new() { Policies = [PosixVfs.Block("sd0")] };
}

internal sealed class ReservedSdmmcOnlyBoard(TransportMode transport) : TestH723BoardBase
{
    public override IClockPlan Clock => SdmmcClockPlan;
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DefaultDtb,
        AlsoSupport =
        [
            Sdmmc.Support(maxDevices: 1, transport: transport, bounceSectors: transport == TransportMode.Dma ? 8u : 0u)
        ],
        OptionalAliases = [("sdcard", BlockFamily.Ref)]
    };
}

internal sealed class RealEthOnlyBoard : TestH723BoardBase
{
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Eth("eth0", H723.ETH)
        {
            Mdc = H723.PC1, Mdio = H723.PA2, RefClk = H723.PA1, CrsDv = H723.PA7,
            Rxd0 = H723.PC4, Rxd1 = H723.PC5, TxEn = H723.PB11, Txd0 = H723.PG13, Txd1 = H723.PG14
        }
    ];
}

internal sealed class RealUsbNetOnlyBoard : TestH723BoardBase
{
    private static readonly H723ClockPlan UsbClockPlan = CreateClockPlan(usbSource: UsbClockSource.Hsi48);

    public override IClockPlan Clock => UsbClockPlan;

    public override IEnumerable<IDeviceNode> Devices =>
    [
        new UsbDev("usb0", H723.USB1_OTG_HS)
        {
            Phy = UsbPhy.EmbeddedFs(dm: H723.PA11, dp: H723.PA12),
            Identity = new(0x1209, 0x7230, 0x0100, "ICS", "ICS USB Net", "ICS-NET0"),
            Functions = [new UsbNet("usb_net0") { MacAddress = "02:49:43:53:72:30" }]
        }
    ];
}

internal sealed class TestC5HardwareFacts(
    IReadOnlyDictionary<string, HardwareRequirementFact> requirements,
    IReadOnlyDictionary<string, HardwareSymbolFact>? symbols = null) : IHardwareFacts
{
    public string Identity => "c5-conflict-test";
    public string Fingerprint => "c5-conflict-fp";
    public string SourceLabel => "c5-conflict-test";
    public IReadOnlyDictionary<string, HardwareSymbolFact> Symbols { get; } =
        symbols ?? new Dictionary<string, HardwareSymbolFact>(StringComparer.Ordinal);
    public IReadOnlyDictionary<string, HardwareRequirementFact> Requirements => requirements;
    public IReadOnlyList<string> SupersededChoicePrefixes { get; } = [];
    public HardwareViewSummary? ViewSummary => null;
    public bool ShouldIncludeModule(string logicalSource) => true;
    public IReadOnlyList<string> GetRequirementSources(string symbol) =>
        requirements.TryGetValue(symbol, out var req) ? req.Sources : [];
}
