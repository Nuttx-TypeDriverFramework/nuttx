#:project ../Config/CSConfig.Config.csproj
#:project ../Hardware/CSConfig.Hardware.csproj
#:project ../Hosting/CSConfig.Hosting.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:project ../../../../modules/ST/soc/stm32/h7/host/Stm32H7Host.csproj
using System.Text.Json;
using CSConfig.Config;
using CSConfig.Hardware;
using CSConfig.Hosting;
using CSConfig.NuttX;
using CSConfig.NuttX.Families;
using CSConfig.Runtime;
using ST.STM32.STM32H7;
using ST.STM32.STM32H7.Host;
using ST.STM32.STM32H7.STM32H723;

string nuttxRoot = args.Length > 0
    ? Path.GetFullPath(args[0])
    : Path.GetFullPath(Path.Combine(Directory.GetCurrentDirectory(), "nuttx"));
string repoRoot = Path.GetFullPath(Path.Combine(nuttxRoot, ".."));
string baseBaseline = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "configs", "nsh.csconfig");
var host = new NuttXHostAdapter();

// 1. Promptless driver & family symbol placement check (§5.7)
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

    foreach (string disabledSym in new[] { "OS_SPI", "STM32H7_SPI", "OS_I2C", "STM32H7_I2C", "STM32H7_SDMMC", "OS_MTD", "OS_BLOCK", "OS_SDMMC", "OS_GPIO", "STM32H7_GPIO_DRIVER", "OS_PWM", "STM32H7_TIM", "STM32H7_PWM" })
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

    // Driver tuning option visibility (§5.7): STM32H7_UART_DEBUG visible+editable, STM32H7_SPI_DEBUG & STM32H7_SDMMC_DEBUG hidden+inactive
    Check(cfgA.Find("STM32H7_UART_DEBUG").Visible && cfgA.Find("STM32H7_UART_DEBUG").Editable,
        "Scenario A: STM32H7_UART_DEBUG must be visible and editable when STM32H7_UART=y");
    Check(!cfgA.Find("STM32H7_SPI_DEBUG").Visible && !cfgA.Find("STM32H7_SPI_DEBUG").Editable,
        "Scenario A: STM32H7_SPI_DEBUG must be hidden when STM32H7_SPI=n");
    Check(!cfgA.Find("STM32H7_SDMMC_DEBUG").Visible && !cfgA.Find("STM32H7_SDMMC_DEBUG").Editable,
        "Scenario A: STM32H7_SDMMC_DEBUG must be hidden when STM32H7_SDMMC=n");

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

    // STM32H7_SPI_DEBUG wakes up and is editable now that STM32H7_SPI=y!
    Check(cfgB.Find("STM32H7_SPI_DEBUG").Visible && cfgB.Find("STM32H7_SPI_DEBUG").Editable,
        "Scenario B: STM32H7_SPI_DEBUG must wake up and become editable when STM32H7_SPI=y");

    string headerB = ExportHeaderText(host, cfgB);
    Check(headerB.Contains("#define CONFIG_OS_UART 1", StringComparison.Ordinal) &&
          headerB.Contains("#define CONFIG_STM32H7_UART 1", StringComparison.Ordinal) &&
          headerB.Contains("#define CONFIG_OS_SPI 1", StringComparison.Ordinal) &&
          headerB.Contains("#define CONFIG_STM32H7_SPI 1", StringComparison.Ordinal) &&
          headerB.Contains("#define CONFIG_OS_MTD 1", StringComparison.Ordinal) &&
          headerB.Contains("#define CONFIG_W25QXX 1", StringComparison.Ordinal) &&
          !headerB.Contains("CONFIG_OS_DMA", StringComparison.Ordinal),
        "Scenario B: config.h must define UART + reserved SPI + W25QXX and omit OS_DMA");

    // Verify exact driver private pool sizing: real Stm32H7UartNode emits priv pool [1u],
    // while synthetic mock DriverRefs with PrivStateType == null emit 0u/0u/0u.
    byte[] fpB = FirmwareFingerprintEmitter.ComputeBytes(profileB);
    byte[] dtbB = PlatformDtbWriter.Write(profileB.MainPlatform, fpB);
    string fwB = TypedFirmwareEmitter.Emit(profileB, dtbB, fpB);
    Check(fwB.Contains("static stm32h7_uart_priv_storage g_os_drv_priv_stm32h7_uart_driver[1u];", StringComparison.Ordinal) &&
          fwB.Contains(".priv_pool = (uintptr_t)g_os_drv_priv_stm32h7_uart_driver,\n    .priv_pool_cap = 1u,\n    .priv_stride = (uint32_t)sizeof(stm32h7_uart_priv_storage)", StringComparison.Ordinal) &&
          fwB.Contains(".priv_pool = 0u,\n    .priv_pool_cap = 0u,\n    .priv_stride = 0u", StringComparison.Ordinal) &&
          !fwB.Contains("g_os_drv_priv_stm32h7_spi_driver", StringComparison.Ordinal) &&
          !fwB.Contains("g_os_drv_priv_w25qxx_driver", StringComparison.Ordinal),
        "Scenario B: typed_firmware.c must emit priv pool for real Stm32H7Uart and 0u for PrivStateType==null mocks.");
}

// 4. Scenario C: Neither Devices nor AlsoSupport has UART/SPI/W25Qxx -> all driver/family symbols are 'n' and uncompiled!
{
    var profileC = HardwareProfile.From(new EmptyPeripheralsBoard(), mainSourceFile: "devicetree/board.cs");
    var cfgC = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", profileC);

    foreach (string sym in new[] { "OS_UART", "STM32H7_UART", "OS_SPI", "STM32H7_SPI", "OS_I2C", "STM32H7_I2C", "STM32H7_SDMMC", "OS_MTD", "OS_BLOCK", "OS_SDMMC", "OS_GPIO", "STM32H7_GPIO_DRIVER", "OS_DMA" })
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
    Check(cfgDma.Find("STM32H7_SDMMC_DEBUG").Visible && cfgDma.Find("STM32H7_SDMMC_DEBUG").Editable,
        "Scenario D1 (IDMA): STM32H7_SDMMC_DEBUG must become visible and editable when STM32H7_SDMMC=y");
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
}

// 5. WP8 Single Workspace Format Check: Configure produces FormatVersion 2, and FormatVersion 1 is rejected!
{
    var tempWs = Directory.CreateTempSubdirectory("csconfig-wp8-single-fmt-");
    try
    {
        string boardManifest = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "module.json");
        string socManifest = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "module.json");
        string w25Manifest = Path.Combine(repoRoot, "modules", "Winbond", "devices", "w25qxx", "module.json");
        string ytManifest = Path.Combine(repoRoot, "modules", "Motorcomm", "devices", "yt8512h", "module.json");
        string inputsPath = Path.Combine(tempWs.FullName, "csconfig-inputs.json");
        var inputsObj = new System.Text.Json.Nodes.JsonObject
        {
            ["nuttxRoot"] = nuttxRoot,
            ["appsRoot"] = Path.Combine(repoRoot, "apps"),
            ["board"] = new System.Text.Json.Nodes.JsonObject
            {
                ["id"] = "ICS.stm32h723zg",
                ["profile"] = "nsh",
                ["baseline"] = baseBaseline,
                ["module"] = "ICS.stm32h723zg"
            },
            ["modules"] = new System.Text.Json.Nodes.JsonArray(
                new System.Text.Json.Nodes.JsonObject { ["id"] = "ST.stm32h7", ["kind"] = "soc", ["version"] = "1.0.0", ["root"] = Path.GetDirectoryName(socManifest)!, ["manifest"] = socManifest, ["cmakeTarget"] = "arch" },
                new System.Text.Json.Nodes.JsonObject { ["id"] = "Winbond.w25qxx", ["kind"] = "driver", ["version"] = "1.0.0", ["root"] = Path.GetDirectoryName(w25Manifest)!, ["manifest"] = w25Manifest, ["cmakeTarget"] = "Winbond::w25qxx" },
                new System.Text.Json.Nodes.JsonObject { ["id"] = "Motorcomm.yt8512h", ["kind"] = "driver", ["version"] = "1.0.0", ["root"] = Path.GetDirectoryName(ytManifest)!, ["manifest"] = ytManifest, ["cmakeTarget"] = "Motorcomm::yt8512h" },
                new System.Text.Json.Nodes.JsonObject { ["id"] = "ICS.stm32h723zg", ["kind"] = "board", ["version"] = "1.0.0", ["root"] = Path.GetDirectoryName(boardManifest)!, ["manifest"] = boardManifest, ["cmakeTarget"] = "board" })
        };
        File.WriteAllText(inputsPath, inputsObj.ToJsonString());
        var session = host.Workspace.ConfigureSelected(tempWs.FullName, inputsPath, resetOnProfileChange: true);

        string descPath = Path.Combine(tempWs.FullName, "csconfig-workspace.json");
        using var doc = JsonDocument.Parse(File.ReadAllBytes(descPath));
        Check(doc.RootElement.GetProperty("formatVersion").GetInt32() == 2 &&
              doc.RootElement.TryGetProperty("selection", out _) &&
              doc.RootElement.TryGetProperty("catalog", out _),
            "WP8: Configure must emit unified FormatVersion 2 workspace descriptor");

        var reopened = host.Workspace.Open(tempWs.FullName);
        Check(reopened.Profile == "ics-stm32h723zg:nsh" && reopened.HasHardware, "WP8: Reopen unified FormatVersion 2 workspace");

        // Forged legacy FormatVersion 1 descriptor must be rejected.
        string escapedRepoRoot = repoRoot.Replace("\\", "\\\\");
        File.WriteAllText(
            descPath,
            $"{{\"formatVersion\":1,\"sourceRoot\":\"{escapedRepoRoot}\",\"boardConfig\":\"ics-stm32h723zg:nsh\"}}\n");
        Reject(() => host.Workspace.Open(tempWs.FullName));
    }
    finally
    {
        try { tempWs.Delete(true); }
        catch (IOException) { }
        catch (UnauthorizedAccessException) { }
    }
}

Console.WriteLine("DriverInclusionChecks (§8.1 Test 6 DEC-8 & WP8 single workspace format) passed.");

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
    protected static readonly Stm32H7ClockPlanAdapter ClockPlan = Stm32H7Clock.From(new H723ClockPlan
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

    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => H723;
    public override IClockPlan Clock => ClockPlan;
}

internal sealed class UartOnlyBoard : TestH723BoardBase
{
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Stm32H7Uart.Create(
            "uart0", H723, ClockPlan, H723.USART1, tx: H723.PA9, rx: H723.PA10,
            line: UartFamily.Line(115200), rxMode: UartRx.Raw(),
            txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma,
            rxDma: H723.DMA1.Stream0, txDma: H723.DMA1.Stream1),
    ];

    public override Aliases Aliases => new() { ["debug"] = "uart0" };
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024)
    };
}

internal sealed class UartPlusReservedSpiW25qBoard : TestH723BoardBase
{
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Stm32H7Uart.Create(
            "uart0", H723, ClockPlan, H723.USART1, tx: H723.PA9, rx: H723.PA10,
            line: UartFamily.Line(115200), rxMode: UartRx.Raw(),
            txTransport: TransportMode.Irq, rxTransport: TransportMode.Irq),
    ];

    public override Aliases Aliases => new() { ["debug"] = "uart0" };
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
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
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024)
    };
}

internal sealed class RealSdmmcBoard(TransportMode transport) : TestH723BoardBase
{
    private static readonly Stm32H7ClockPlanAdapter SdmmcClockPlan = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4,
        Pll1N = 275,
        Pll1P = 1,
        Pll2M = 4,
        Pll2N = 200,
        Pll2R = 2,
        SdmmcSource = SdmmcClockSource.Pll2R,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1,
        AhbDivider = 2,
        Apb1Divider = 2,
        Apb2Divider = 2,
        Apb3Divider = 2,
        Apb4Divider = 2
    });

    public override IClockPlan Clock => SdmmcClockPlan;

    public override IEnumerable<IDeviceNode> Devices =>
    [
        Stm32H7Sdmmc.Create4Bit(
            "sd0", H723, SdmmcClockPlan, H723.SDMMC2,
            ck: H723.PD6, cmd: H723.PA0,
            d0: H723.PB14, d1: H723.PB15, d2: H723.PG11, d3: H723.PG12,
            cd: H723.PD12, cdActiveLow: true,
            maxHz: 50_000_000,
            media: SdmmcMediaPolicy.SdOnly,
            transport: transport,
            bounceSectors: transport == TransportMode.Dma ? 8u : 0u,
            vfsPath: "/dev/sd0")
    ];

    public override Aliases Aliases => new() { ["sdcard"] = "sd0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024)
    };
}

internal sealed class ReservedSdmmcOnlyBoard(TransportMode transport) : TestH723BoardBase
{
    private static readonly Stm32H7ClockPlanAdapter SdmmcClockPlan = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4,
        Pll1N = 275,
        Pll1P = 1,
        Pll2M = 4,
        Pll2N = 200,
        Pll2R = 2,
        SdmmcSource = SdmmcClockSource.Pll2R,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1,
        AhbDivider = 2,
        Apb1Divider = 2,
        Apb2Divider = 2,
        Apb3Divider = 2,
        Apb4Divider = 2
    });

    public override IClockPlan Clock => SdmmcClockPlan;
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        AlsoSupport =
        [
            Stm32H7Sdmmc.Support(maxDevices: 1, transport: transport, bounceSectors: transport == TransportMode.Dma ? 8u : 0u)
        ],
        OptionalAliases = [("sdcard", BlockFamily.Ref)]
    };
}
