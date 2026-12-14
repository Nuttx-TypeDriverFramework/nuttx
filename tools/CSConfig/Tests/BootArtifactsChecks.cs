#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:project ../../../../modules/ST/soc/stm32/h7/host/Stm32H7Host.csproj
using CSConfig.Codegen;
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
        throw new Exception("uart0 with TransportMode.Dma must require OS_DMA.");

    PlatformArtifacts.Write(temp.FullName, profile);
    Expect(
        "board-dtb.hex",
        "board.dtb",
        "default_dtb.c",
        "derived_constants_check.c",
        "devices.h",
        "firmware_fingerprint.h",
        "firmware_layout.ld",
        "firmware_memory.ld",
        "ics-stm32h723zg-b-dtb.hex",
        "ics-stm32h723zg-b.dtb",
        "onchip_heap_spec.json",
        "typed_firmware.c");
    var dtbBytes = File.ReadAllBytes(Path.Combine(boot, "board.dtb"));

    // Verify FdtDecoder (decode-dtb) decodes standard 0xd00dfeed board.dtb into complete structured JSON with zero clock data.
    if (System.Buffers.Binary.BinaryPrimitives.ReadUInt32BigEndian(dtbBytes.AsSpan(0, 4)) != 0xd00dfeedu)
        throw new Exception("board.dtb must begin directly with standard FDT magic 0xd00dfeed at byte 0.");
    string decodedJson = FdtDecoder.DecodeToJson(dtbBytes);
    using (var decodedDoc = System.Text.Json.JsonDocument.Parse(decodedJson))
    {
        if (decodedDoc.RootElement.TryGetProperty("earlyHeader", out _))
            throw new Exception("board.dtb decoded JSON must not contain earlyHeader.");
        var headerJson = decodedDoc.RootElement.GetProperty("header");
        if (headerJson.GetProperty("magic").GetString() != "0xd00dfeed" ||
            headerJson.GetProperty("totalSize").GetUInt32() != (uint)dtbBytes.Length ||
            headerJson.GetProperty("version").GetUInt32() != 17)
            throw new Exception("FdtDecoder did not decode expected FDT header.");
        var rootNode = decodedDoc.RootElement.GetProperty("root");
        var rootProps = rootNode.GetProperty("properties");
        string? dtbFp = rootProps.GetProperty("firmware-fingerprint").GetProperty("hex").GetString();
        string fpHeader = File.ReadAllText(Path.Combine(boot, "firmware_fingerprint.h"));
        if (rootNode.GetProperty("path").GetString() != "/" ||
            rootProps.TryGetProperty("clock-config", out _) ||
            rootProps.TryGetProperty("system-clock-hz", out _) ||
            rootProps.GetProperty("format-version").GetProperty("value").GetUInt32() != 2u ||
            rootProps.GetProperty("crc32").GetProperty("type").GetString() != "u32" ||
            string.IsNullOrEmpty(dtbFp) ||
            dtbFp.Length != 64 ||
            dtbFp == new string('0', 64) ||
            !fpHeader.Contains($"#define OS_FIRMWARE_FINGERPRINT_HEX \"{dtbFp}\"", StringComparison.Ordinal) ||
            rootProps.GetProperty("compatible").GetProperty("value").GetString() != "arm,STM32H723ZGT6" ||
            rootProps.GetProperty("board").GetProperty("value").GetString() != "ics-stm32h723zg" ||
            rootProps.GetProperty("part").GetProperty("value").GetString() != "STM32H723ZGT6")
            throw new Exception("FdtDecoder root properties disagree with pure standard FDT STM32H723ZG board identity.");
        var chosenProps = rootNode.GetProperty("nodes").GetProperty("chosen").GetProperty("properties");
        if (chosenProps.GetProperty("console").GetProperty("value").GetString() != "uart0")
            throw new Exception("FdtDecoder did not decode chosen.console.");
        var aliasProps = rootNode.GetProperty("nodes").GetProperty("aliases").GetProperty("properties");
        if (aliasProps.GetProperty("debug").GetProperty("value").GetString() != "uart0" ||
            aliasProps.GetProperty("modbus").GetProperty("value").GetString() != "uart1" ||
            aliasProps.GetProperty("sdcard").GetProperty("value").GetString() != "sd0")
            throw new Exception("FdtDecoder did not decode aliases (debug, modbus, sdcard).");
        var devicesNode = rootNode.GetProperty("nodes").GetProperty("devices");
        if (devicesNode.GetProperty("properties").GetProperty("count").GetProperty("value").GetUInt32() != 43)
            throw new Exception("FdtDecoder did not decode 43 device nodes (sdram0, ospi0, gfx0, crc0, rng0, iwdg0, wwdg0, rtc0, uart0, uart1, sd0, 4-in-1 USB, 7 GPIO lines, i2c3, tim3+pwm0/1, tim4+pwm2, adc3+3ch, tim6+adc1_wave, tim7+dac0, timer0, cap0, can0/1, eth0+phy0).");
        var sdram0 = devicesNode.GetProperty("nodes").GetProperty("sdram0");
        var sdram0HwProps = sdram0.GetProperty("nodes").GetProperty("hw-config").GetProperty("properties");
        if (sdram0.GetProperty("properties").GetProperty("compatible").GetProperty("value").GetString() != "st,stm32h7-fmc-sdram" ||
            sdram0.GetProperty("properties").GetProperty("family").GetProperty("value").GetString() != "none" ||
            sdram0.GetProperty("properties").GetProperty("init-level").GetProperty("value").GetUInt32() != (uint)InitLevel.SocCore ||
            sdram0HwProps.GetProperty("cpu_base").GetProperty("value").GetUInt32() != 0xC0000000u ||
            sdram0HwProps.GetProperty("size_bytes").GetProperty("value").GetUInt32() != 32u * 1024u * 1024u ||
            sdram0HwProps.GetProperty("refresh_count").GetProperty("value").GetUInt32() != 696u)
            throw new Exception("FdtDecoder did not decode sdram0 compatible/family/hw-config.");
        var uart0 = devicesNode.GetProperty("nodes").GetProperty("uart0");
        var uart0Dma = uart0.GetProperty("nodes").GetProperty("family-config").GetProperty("nodes").GetProperty("dma").GetProperty("properties");
        if (uart0.GetProperty("properties").GetProperty("compatible").GetProperty("value").GetString() != "st,stm32h7-uart" ||
            uart0Dma.GetProperty("rx_mode").GetProperty("value").GetUInt32() != (uint)TransportMode.Dma ||
            uart0Dma.GetProperty("tx_mode").GetProperty("value").GetUInt32() != (uint)TransportMode.Dma)
            throw new Exception("FdtDecoder did not decode uart0 compatible/family-config/dma.");
        var sd0 = devicesNode.GetProperty("nodes").GetProperty("sd0");
        var sd0FamProps = sd0.GetProperty("nodes").GetProperty("family-config").GetProperty("properties");
        if (sd0.GetProperty("properties").GetProperty("compatible").GetProperty("value").GetString() != "st,stm32h7-sdmmc" ||
            sd0.GetProperty("properties").GetProperty("family").GetProperty("value").GetString() != "block" ||
            sd0FamProps.GetProperty("vfs_path").GetProperty("value").GetString() != "/dev/sd0" ||
            sd0FamProps.GetProperty("bounce_bytes").GetProperty("value").GetUInt32() != 4096u ||
            sd0FamProps.GetProperty("max_hz").GetProperty("value").GetUInt32() != 50_000_000u)
            throw new Exception("FdtDecoder did not decode sd0 compatible/family-config.");

        var memWinsNode = rootNode.GetProperty("nodes").GetProperty("memory-windows");
        var memWinNames = memWinsNode.GetProperty("nodes").EnumerateObject()
            .Select(p => p.Value.GetProperty("properties").GetProperty("name").GetProperty("value").GetString())
            .ToHashSet(StringComparer.Ordinal);
        if (memWinsNode.GetProperty("properties").GetProperty("count").GetProperty("value").GetUInt32() != 8u ||
            !memWinNames.Contains("D2_SRAM") ||
            !memWinNames.Contains("OCTOSPI1") ||
            !memWinNames.Contains("FMC_SDRAM1") ||
            memWinNames.Contains("FMC_SDRAM2"))
            throw new Exception("FdtDecoder did not decode 8 merged /memory-windows including D2_SRAM, OCTOSPI1 and FMC_SDRAM1 (without DNP FMC_SDRAM2).");

        if (rootNode.GetProperty("nodes").TryGetProperty("memory-heaps", out _))
            throw new Exception("FdtDecoder must not contain deprecated /memory-heaps node in board.dtb.");
    }

    using (var heapSpecDoc = System.Text.Json.JsonDocument.Parse(File.ReadAllText(Path.Combine(boot, "onchip_heap_spec.json"))))
    {
        var specRoot = heapSpecDoc.RootElement;
        if (specRoot.GetProperty("version").GetUInt32() != 1u ||
            specRoot.GetProperty("krn_heap_range").GetProperty("cpu_base").GetUInt64() != 0x2400_0000UL ||
            specRoot.GetProperty("krn_heap_range").GetProperty("size").GetUInt64() != 320UL * 1024UL ||
            specRoot.GetProperty("onchip_windows").GetArrayLength() != 6 ||
            specRoot.GetProperty("manual_heap_windows").GetArrayLength() != 0 ||
            specRoot.GetProperty("board_budgets").GetArrayLength() != 2)
            throw new Exception("onchip_heap_spec.json does not match expected STM32H723ZG schema.");
    }

    string typedFwMainCheck = File.ReadAllText(Path.Combine(boot, "typed_firmware.c"));
    string derivedChecksC = File.ReadAllText(Path.Combine(boot, "derived_constants_check.c"));
    if (typedFwMainCheck.Contains("SPI4_BASE", StringComparison.Ordinal) ||
        typedFwMainCheck.Contains("RCC_PERIPHCLK_SPI4", StringComparison.Ordinal) ||
        typedFwMainCheck.Contains("DMA_REQUEST_SPI4_RX", StringComparison.Ordinal) ||
        typedFwMainCheck.Contains("SPI4_IRQn", StringComparison.Ordinal))
        throw new Exception("I39 violation: derived board SPI4 constants must not leak into typed_firmware.c.");
    if (!derivedChecksC.Contains("SPI4_BASE", StringComparison.Ordinal) ||
        !derivedChecksC.Contains("RCC_PERIPHCLK_SPI4", StringComparison.Ordinal) ||
        !derivedChecksC.Contains("DMA_REQUEST_SPI4_RX", StringComparison.Ordinal) ||
        !derivedChecksC.Contains("SPI4_IRQn", StringComparison.Ordinal))
        throw new Exception("derived_constants_check.c missing SPI4 CIdent _Static_asserts.");
    if (!typedFwMainCheck.Contains("SDMMC2_BASE", StringComparison.Ordinal) ||
        !typedFwMainCheck.Contains("SDMMC2_IRQn", StringComparison.Ordinal) ||
        !typedFwMainCheck.Contains("g_os_block_devs[1u]", StringComparison.Ordinal) ||
        !typedFwMainCheck.Contains("g_os_gpio_devs[7u]", StringComparison.Ordinal) ||
        !typedFwMainCheck.Contains("g_os_i2c_devs[1u]", StringComparison.Ordinal) ||
        !typedFwMainCheck.Contains("g_os_pwm_devs[3u]", StringComparison.Ordinal) ||
        !typedFwMainCheck.Contains("g_os_block_bounce_pool[4096u]", StringComparison.Ordinal) ||
        !typedFwMainCheck.Contains("g_os_uart_rx_pool[1024u]", StringComparison.Ordinal))
        throw new Exception("typed_firmware.c missing SDMMC2 CIdent _Static_asserts or static pools.");

    string devicesHeader = File.ReadAllText(Path.Combine(boot, "devices.h"));
    if (!devicesHeader.Contains("OS_ALIAS_DEBUG (&g_os_alias_debug)", StringComparison.Ordinal) ||
        !devicesHeader.Contains("OS_ALIAS_MODBUS (&g_os_alias_modbus)", StringComparison.Ordinal) ||
        !devicesHeader.Contains("OS_ALIAS_SDCARD (&g_os_alias_sdcard)", StringComparison.Ordinal))
        throw new Exception("devices.h did not declare expected OS_ALIAS_DEBUG/OS_ALIAS_MODBUS/OS_ALIAS_SDCARD symbols.");

    string memoryLd = File.ReadAllText(Path.Combine(boot, "firmware_memory.ld"));
    if (!memoryLd.Contains("ORIGIN = 0x08000000, LENGTH = 0x00100000", StringComparison.Ordinal) ||
        !memoryLd.Contains("ORIGIN = 0x20000000, LENGTH = 0x00020000", StringComparison.Ordinal) ||
        !memoryLd.Contains("ORIGIN = 0x24000000, LENGTH = 0x00050000", StringComparison.Ordinal))
        throw new Exception("firmware_memory.ld did not emit expected STM32H723ZG Flash/DTCM/AXI-SRAM MEMORY regions.");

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
        !typedFwC.Contains("os_generated_onchip_heap_table", StringComparison.Ordinal) ||
        !typedFwC.Contains("g_os_onchip_heaps", StringComparison.Ordinal) ||
        !typedFwC.Contains(".onchip_heaps = &g_os_onchip_heaps.hdr,", StringComparison.Ordinal) ||
        !typedFwC.Contains("OS_ONCHIP_HEAP_TABLE_MAGIC", StringComparison.Ordinal) ||
        typedFwC.Contains("g_os_memory_heaps", StringComparison.Ordinal) ||
        !typedFwC.Contains("const stm32h7_clock_config_t g_stm32h7_clock_config", StringComparison.Ordinal) ||
        !typedFwC.Contains("const stm32h7_early_uart_config_t g_stm32h7_early_uart_config", StringComparison.Ordinal) ||
        !typedFwC.Contains("_Static_assert", StringComparison.Ordinal) ||
        typedFwC.Contains("dma_nc_", StringComparison.Ordinal) ||
        typedFwC.Contains("return ", StringComparison.Ordinal))
        throw new Exception("typed_firmware.c missing expected v2 firmware tables/C clock structs, contains dma_nc_ section, or contains function body.");

    // Verify exact CSConfig driver private state pools & g_os_drivers[] bindings (Wave 2B)
    foreach (string expectedPrivDecl in new[]
    {
        "static stm32h7_uart_priv_storage g_os_drv_priv_stm32h7_uart_driver[2u];",
        "static stm32h7_spi_priv_storage g_os_drv_priv_stm32h7_spi_driver[1u];",
        "static stm32h7_i2c_priv_storage g_os_drv_priv_stm32h7_i2c_driver[1u];",
        "static stm32h7_gpio_priv_storage g_os_drv_priv_stm32h7_gpio_driver[7u];",
        "static stm32h7_tim_priv_storage g_os_drv_priv_stm32h7_tim_driver[4u];",
        "static stm32h7_pwm_priv_storage g_os_drv_priv_stm32h7_pwm_driver[3u];",
        "static stm32h7_adc_priv_storage g_os_drv_priv_stm32h7_adc_driver[1u];",
        "static stm32h7_adc_ch_priv_storage g_os_drv_priv_stm32h7_adc_ch_driver[3u];",
        "static stm32h7_adc_stream_priv_storage g_os_drv_priv_stm32h7_adc_stream_driver[1u];",
        "static stm32h7_dac_priv_storage g_os_drv_priv_stm32h7_dac_driver[1u];",
        "static stm32h7_timer_priv_storage g_os_drv_priv_stm32h7_timer_driver[2u];",
        "static stm32h7_fdcan_priv_storage g_os_drv_priv_stm32h7_fdcan_driver[2u];",
        "static stm32h7_sdmmc_priv_storage g_os_drv_priv_stm32h7_sdmmc_driver[1u];",
        "static stm32h7_eth_priv_storage g_os_drv_priv_stm32h7_eth_driver[1u];",
        "static stm32h7_ospi_flash_priv_storage g_os_drv_priv_stm32h7_ospi_flash_driver[1u];",
        "static stm32h7_crc_priv_storage g_os_drv_priv_stm32h7_crc_driver[1u];",
        "static stm32h7_rng_priv_storage g_os_drv_priv_stm32h7_rng_driver[1u];",
        "static stm32h7_iwdg_priv_storage g_os_drv_priv_stm32h7_iwdg_driver[1u];",
        "static stm32h7_wwdg_priv_storage g_os_drv_priv_stm32h7_wwdg_driver[1u];",
        "static stm32h7_rtc_priv_storage g_os_drv_priv_stm32h7_rtc_driver[1u];",
        "static stm32h7_usb_device_priv_storage g_os_drv_priv_stm32h7_usb_device_driver[1u];",
        "static w25qxx_priv_storage g_os_drv_priv_w25qxx_driver[1u];",
        "static yt8512h_priv_storage g_os_drv_priv_yt8512h_driver[1u];",
    })
    {
        if (!typedFwC.Contains(expectedPrivDecl, StringComparison.Ordinal))
            throw new Exception($"typed_firmware.c missing exact driver private state pool: {expectedPrivDecl}");
    }

    if (!typedFwC.Contains(".priv_pool = (uint8_t *)g_os_drv_priv_stm32h7_uart_driver,\n    .priv_pool_cap = 2u,\n    .priv_stride = (uint32_t)sizeof(stm32h7_uart_priv_storage)", StringComparison.Ordinal) ||
        !typedFwC.Contains(".priv_pool = (uint8_t *)g_os_drv_priv_stm32h7_gpio_driver,\n    .priv_pool_cap = 7u,\n    .priv_stride = (uint32_t)sizeof(stm32h7_gpio_priv_storage)", StringComparison.Ordinal) ||
        !typedFwC.Contains(".priv_pool = NULL,\n    .priv_pool_cap = 0u,\n    .priv_stride = 0u", StringComparison.Ordinal) ||
        typedFwC.Contains("g_os_drv_priv_stm32h7_fmc_sdram_driver", StringComparison.Ordinal))
        throw new Exception("typed_firmware.c g_os_drivers[] priv_pool/priv_pool_cap/priv_stride binding mismatch.");

    string boardHex = File.ReadAllText(Path.Combine(boot, "board-dtb.hex"));
    if (!boardHex.Contains(":02000004080E", StringComparison.Ordinal) ||
        !boardHex.EndsWith(":00000001FF\n", StringComparison.Ordinal))
        throw new Exception("board-dtb.hex missing expected Intel HEX records.");

    // Verify FdtDecoder rejects malformed standard FDTs cleanly with InvalidDataException.
    ExpectInvalidDtb(dtbBytes[..24], "truncated FDT header");
    ExpectInvalidDtb(MutateU32(dtbBytes, 0, 0xdeadbeefu), "bad FDT magic");
    ExpectInvalidDtb(MutateU32(dtbBytes, 4, (uint)dtbBytes.Length - 4u), "totalSize mismatch");
    {
        byte[] badCrc = (byte[])dtbBytes.Clone();
        badCrc[^1] ^= 0x5A;
        ExpectInvalidDtb(badCrc, "bad root CRC32");
    }

    // Verify DecodeRawFdtToJson rejects malformed raw FDTs cleanly with InvalidDataException.
    byte[] rawFdt = (byte[])dtbBytes.Clone();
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

    // Verify Uart ADR-005 validation (pass + fail).
    {
        var chip = STM32H723ZGT6.Chip;
        var clk = CreateClockPlan();
        var passNode = new Uart("uart0", chip.USART1)
        {
            Tx = chip.PA9, Rx = chip.PA10,
            RxIo = Io.Dma(chip.DMA1.Stream0), TxIo = Io.Dma(chip.DMA1.Stream1)
        }.Bind(chip, clk);
        var passCtx = new ValidationContext();
        passNode.Validate(passCtx);
        if (passCtx.HasErrors)
            throw new Exception($"Valid DMA UART node should pass validation, got: {string.Join("; ", passCtx.Errors)}");

        var failNode = new Uart("uart0", chip.USART1)
        {
            Tx = chip.PA9, Rx = chip.PA10,
            RxMode = UartRx.Delimited(0, UartRxDelimiter.Lf)
        }.Bind(chip, clk);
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

        var pollOnlyProfile = HardwareProfile.From(new PollOnlyH723Board());
        if (pollOnlyProfile.RequiresDma)
            throw new Exception("Poll-only board must not require OS_DMA.");
        string pollDir = Path.Combine(temp.FullName, "poll-only");
        PlatformArtifacts.Write(pollDir, pollOnlyProfile);
        string pollFwC = File.ReadAllText(Path.Combine(pollDir, "generated", "typed", "typed_firmware.c"));
        if (pollFwC.Contains("g_os_uart_rx_pool", StringComparison.Ordinal))
            throw new Exception("Poll-only UART board must not allocate g_os_uart_rx_pool.");
    }

    // Verify C-struct g_stm32h7_clock_config mux_flags for HSI UARTs, shared RCC mux conflicts (intra-board & MainBoard-vs-DerivedBoard), SPI clock validation, and ExternalMemoryWindows overlap rejection.
    {
        var chip = STM32H723ZGT6.Chip;
        var clk = CreateClockPlan();
        var u1Hsi = new Uart("u1", chip.USART1) { Tx = chip.PA9, Rx = chip.PA10, KernelSource = UartClockSource.Hsi }.Bind(chip, clk);
        var u2Hsi = new Uart("u2", chip.USART2) { Tx = chip.PD5, Rx = chip.PA3, KernelSource = UartClockSource.Hsi }.Bind(chip, clk);
        var clkObjBoth = clk.BuildFirmwareObject([u1Hsi, u2Hsi]);
        if (clkObjBoth is null ||
            clkObjBoth.Symbol != "g_stm32h7_clock_config" ||
            clkObjBoth.Value.Fields.FirstOrDefault(f => f.Name == "mux_flags")?.Value is not CInt { Value: 3UL })
            throw new Exception("BuildFirmwareObject did not emit mux_flags=3 for USART1(HSI)+USART2(HSI).");

        var u6Pclk = new Uart("u6", chip.USART6) { Tx = chip.PC6, Rx = chip.PC7, KernelSource = UartClockSource.Pclk2 }.Bind(chip, clk);
        bool muxConflict = false;
        try { _ = clk.BuildFirmwareObject([u1Hsi, u6Pclk]); }
        catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_CLOCK_CONFLICT", StringComparison.Ordinal)) { muxConflict = true; }
        if (!muxConflict)
            throw new Exception("Conflicting USART1(Hsi) + USART6(Pclk2) in BuildFirmwareObject must throw OSCFG_CLOCK_CONFLICT.");

        // Cross-board mux conflict: MainBoard compiles Usart16910 as Pclk2, DerivedBoard attempts USART6(Hsi) -> OSCFG_CLOCK_CONFLICT!
        bool crossBoardConflict = false;
        try
        {
            _ = HardwareProfile.From(new IrqOnlyH723Board(), [(new ConflictingHsiDerivedBoard(), "derived/conflict_hsi.cs")]);
        }
        catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_CLOCK_CONFLICT", StringComparison.Ordinal))
        {
            crossBoardConflict = true;
        }
        if (!crossBoardConflict)
            throw new Exception("DerivedBoard requesting HSI UART mux when MainBoard compiled PCLK2 must fail OSCFG_CLOCK_CONFLICT.");

        var spiTooSlow = new Spi("spi4", chip.SPI4) { Sck = chip.PE2, Miso = chip.PE5, Mosi = chip.PE6, MaxHz = 100_000 }.Bind(chip, clk);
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

        // Step 0 checks: slimmed DTB, schema-accurate config_arena & resource_pool, 16-lightweight-device board,
        // analog_switch/initial_high pin semantics, IStm32H7ClockConsumer, and Pll2P/Pll2Q.
        {
            byte[] mainDtbBytes = File.ReadAllBytes(Path.Combine(boot, "board.dtb"));
            if (mainDtbBytes.Length >= 48_000)
                throw new Exception($"Expected slimmed 30-device ics-stm32h723zg board.dtb < 48000 B, got {mainDtbBytes.Length} B.");

            static uint ExtractBracketUInt(string src, string prefix)
            {
                int i = src.IndexOf(prefix, StringComparison.Ordinal);
                if (i < 0)
                    throw new Exception($"Missing '{prefix}' in typed_firmware.c.");
                int start = i + prefix.Length;
                int end = src.IndexOf("u];", start, StringComparison.Ordinal);
                if (end <= start)
                    throw new Exception($"Malformed size for '{prefix}'.");
                return uint.Parse(src.AsSpan(start, end - start), System.Globalization.CultureInfo.InvariantCulture);
            }

            uint realResPool = ExtractBracketUInt(typedFwMainCheck, "static os_resource g_os_resource_pool[");
            uint realArena = ExtractBracketUInt(typedFwMainCheck, "static uint8_t g_os_config_arena[");
            byte[] derivedBDtbBytes = File.ReadAllBytes(Path.Combine(boot, "ics-stm32h723zg-b.dtb"));
            Console.WriteLine($"[INFO] 43-device ics-stm32h723zg: board.dtb={mainDtbBytes.Length} B, board_b.dtb={derivedBDtbBytes.Length} B, g_os_resource_pool={realResPool}, g_os_config_arena={realArena} B.");
            if (mainDtbBytes.Length != 37_196)
                throw new Exception($"Expected emitter v3 4B-aligned standard FDT board.dtb == 37196 B, got {mainDtbBytes.Length} B.");
            if (derivedBDtbBytes.Length != 8_124)
                throw new Exception($"Expected Wave C slimmed standard FDT ics-stm32h723zg-b.dtb == 8124 B, got {derivedBDtbBytes.Length} B.");
            if (realResPool > 96u)
                throw new Exception($"Expected slimmed 43-device ics-stm32h723zg g_os_resource_pool <= 96, got {realResPool}.");
            if (realArena > 13_500u)
                throw new Exception($"Expected exact-sized Wave C 43-device ics-stm32h723zg g_os_config_arena <= 13500 B, got {realArena} B.");

            // Wave B / I39: Real 33-device main board without DerivedBoards MUST emit identical fingerprint & g_os_config_arena.
            var realMainOnlyProfile = HardwareProfile.From(profile.MainBoard, mainSourceFile: "devicetree/board.cs");
            byte[] realMainOnlyFp = FirmwareFingerprintEmitter.ComputeBytes(realMainOnlyProfile);
            byte[] realWithDerivedFp = FirmwareFingerprintEmitter.ComputeBytes(profile);
            if (!realMainOnlyFp.SequenceEqual(realWithDerivedFp))
                throw new Exception("I39 violation: real ics-stm32h723zg firmware fingerprint changed when DerivedBoards were removed.");
            byte[] realMainOnlyDtb = PlatformDtbWriter.Write(realMainOnlyProfile.MainPlatform, realMainOnlyFp);
            string realMainOnlyFwC = TypedFirmwareEmitter.Emit(realMainOnlyProfile, (uint)realMainOnlyDtb.Length);
            uint realMainOnlyArena = ExtractBracketUInt(realMainOnlyFwC, "static uint8_t g_os_config_arena[");
            if (realMainOnlyArena != realArena)
                throw new Exception($"I39 violation: real ics-stm32h723zg g_os_config_arena differed without DerivedBoards ({realMainOnlyArena} vs {realArena}).");

            // Wave B / Gate 1 Host Guard: a derived board exceeding g_os_config_arena must be rejected at Host build time
            // with OSCFG_CONFIG_MISSING pointing to Firmware.Capacity (never silent runtime OOM).
            bool caughtArenaOverflow = false;
            try
            {
                _ = HardwareProfile.From(
                    new ArenaCapTestMainBoard(),
                    [(new ArenaCapTestOverflowDerivedBoard(), "devicetree/derived/arena_overflow.cs")]);
            }
            catch (InvalidDataException ex) when (
                ex.Message.Contains("OSCFG_CONFIG_MISSING", StringComparison.Ordinal) &&
                ex.Message.Contains("g_os_config_arena", StringComparison.Ordinal) &&
                ex.Message.Contains("Firmware.Capacity", StringComparison.Ordinal))
            {
                caughtArenaOverflow = true;
            }
            if (!caughtArenaOverflow)
                throw new Exception("Derived board exceeding g_os_config_arena must fail Host validation with OSCFG_CONFIG_MISSING and Firmware.Capacity guidance.");

            // 16 lightweight single-pin devices must NOT trigger 3 KB/device arena bloat (< 8 KB) or 12x resource bloat.
            var light16Profile = HardwareProfile.From(new SixteenLightweightPinBoard());
            byte[] light16Fp = FirmwareFingerprintEmitter.ComputeBytes(light16Profile);
            byte[] light16Dtb = PlatformDtbWriter.Write(light16Profile.MainPlatform, light16Fp);
            string light16FwC = TypedFirmwareEmitter.Emit(light16Profile, (uint)light16Dtb.Length);
            uint light16Res = ExtractBracketUInt(light16FwC, "static os_resource g_os_resource_pool[");
            uint light16Arena = ExtractBracketUInt(light16FwC, "static uint8_t g_os_config_arena[");
            if (light16Res > 32u)
                throw new Exception($"16 lightweight devices expected g_os_resource_pool <= 32, got {light16Res}.");
            if (light16Arena >= 8_192u)
                throw new Exception($"16 lightweight devices expected g_os_config_arena < 8192 B, got {light16Arena} B.");

            // P1-2: Swapping OS_FAMILY_NONE driver instance counts (2A+1B vs 1A+2B, same total devices/resources)
            // MUST produce distinct firmware fingerprints because priv_pool_cap differs, while staying Gate-1 invariant to DerivedBoards.
            var swapProfAB = HardwareProfile.From(new SwappedNonePrivBoard(countA: 2, countB: 1));
            var swapProfBA = HardwareProfile.From(new SwappedNonePrivBoard(countA: 1, countB: 2));
            var swapProfABWithDerived = HardwareProfile.From(
                new SwappedNonePrivBoard(countA: 2, countB: 1),
                [(new SwappedNonePrivDerivedBoard(), "devicetree/derived/swap_derived.cs")]);
            string fpSwapAB = FirmwareFingerprintEmitter.ComputeHex(swapProfAB);
            string fpSwapBA = FirmwareFingerprintEmitter.ComputeHex(swapProfBA);
            string fpSwapABDerived = FirmwareFingerprintEmitter.ComputeHex(swapProfABWithDerived);
            if (fpSwapAB == fpSwapBA)
                throw new Exception("P1-2: FirmwareFingerprintEmitter must hash effective priv_pool_cap so 2A+1B vs 1A+2B OS_FAMILY_NONE boards never collide.");
            if (fpSwapAB != fpSwapABDerived)
                throw new Exception("P1-2 / Gate 1: driver_priv_caps_v1 hash must remain invariant when DerivedBoards are added.");

            // Pin entry semantics: Analog mode keeps *_C analog_switch OPEN (false); digital closes it (true);
            // active-low SPI CS pre-latches initial_high=true, active-high pre-latches initial_high=false.
            var h7 = STM32H723ZGT6.Chip;
            var spiBus = new Spi("spi4", h7.SPI4) { Sck = h7.PE2, Miso = h7.PE5, Mosi = h7.PE6 }.Bind(h7, CreateClockPlan());
            var csActiveLowCfg = (CStruct)spiBus.BuildCsPinResource(h7.PE4, activeLow: true, new SourceRef("board.cs", "cs")).Config;
            uint csActiveLowSpec = (uint)((CInt)((CArray)csActiveLowCfg.Fields.Single(f => f.Name == "pins").Value).Items[0]).Value;
            if (!Stm32H7PinSpec.InitialHigh(csActiveLowSpec))
                throw new Exception("Active-low SPI CS must set initial_high = true.");
            var csActiveHighCfg = (CStruct)spiBus.BuildCsPinResource(h7.PE4, activeLow: false, new SourceRef("board.cs", "cs")).Config;
            uint csActiveHighSpec = (uint)((CInt)((CArray)csActiveHighCfg.Fields.Single(f => f.Name == "pins").Value).Items[0]).Value;
            if (Stm32H7PinSpec.InitialHigh(csActiveHighSpec))
                throw new Exception("Active-high SPI CS must set initial_high = false.");

            // Pll2P / Pll2Q positive cases
            var pll2PqPlan = new H723ClockPlan
            {
                HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
                Pll1M = 4, Pll1N = 275, Pll1P = 1,
                Pll2M = 4, Pll2N = 200, Pll2P = 4, Pll2Q = 5,
                SystemSource = SystemClockSource.Pll1P,
                CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
            };
            pll2PqPlan.Validate();
            if (pll2PqPlan.Pll2PHz != 100_000_000u || pll2PqPlan.Pll2QHz != 80_000_000u)
                throw new Exception($"Unexpected PLL2P/Q Hz: P={pll2PqPlan.Pll2PHz}, Q={pll2PqPlan.Pll2QHz}.");
            var pll2PqStruct = (CStruct)pll2PqPlan.BuildFirmwareObject([])!.Value;
            if (((CInt)pll2PqStruct.Fields.Single(f => f.Name == "pll2_p").Value).Value != 4UL ||
                ((CInt)pll2PqStruct.Fields.Single(f => f.Name == "pll2_q").Value).Value != 5UL)
                throw new Exception("g_stm32h7_clock_config must emit pll2_p=4 and pll2_q=5.");

            // Unspecified Pll2P/Pll2Q must stay gated off (0 Hz and pll2_p=0 / pll2_q=0) when only PLL2R is active
            var pll2RDefaultPlan = new H723ClockPlan
            {
                HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
                Pll1M = 4, Pll1N = 275, Pll1P = 1,
                Pll2M = 4, Pll2N = 200, Pll2R = 2, SdmmcSource = SdmmcClockSource.Pll2R,
                SystemSource = SystemClockSource.Pll1P,
                CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
            };
            pll2RDefaultPlan.Validate();
            if (pll2RDefaultPlan.Pll2PHz != 0u || pll2RDefaultPlan.Pll2QHz != 0u)
                throw new Exception("Unspecified Pll2P/Pll2Q must report 0 Hz to match hardware DIVP2EN/DIVQ2EN gate.");
            var pll2RDefaultStruct = (CStruct)pll2RDefaultPlan.BuildFirmwareObject([])!.Value;
            if (((CInt)pll2RDefaultStruct.Fields.Single(f => f.Name == "pll2_p").Value).Value != 0UL ||
                ((CInt)pll2RDefaultStruct.Fields.Single(f => f.Name == "pll2_q").Value).Value != 0UL)
                throw new Exception("Unspecified Pll2P/Pll2Q must emit pll2_p=0 and pll2_q=0 in g_stm32h7_clock_config.");

            // Pll2P / Pll2Q negative cases
            static void ExpectBadClock(H723ClockPlan bad, string label)
            {
                try
                {
                    bad.Validate();
                    throw new Exception($"Expected OSCFG_CLOCK_CONFLICT failure for {label}.");
                }
                catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_CLOCK_CONFLICT", StringComparison.Ordinal))
                {
                }
            }
            ExpectBadClock(new H723ClockPlan
            {
                HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
                Pll1M = 4, Pll1N = 275, Pll1P = 1, Pll2M = 4, Pll2N = 200, Pll2P = 0,
                SystemSource = SystemClockSource.Pll1P,
                CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
            }, "Pll2P=0");
            ExpectBadClock(new H723ClockPlan
            {
                HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
                Pll1M = 4, Pll1N = 275, Pll1P = 1, Pll2M = 4, Pll2N = 200, Pll2P = 129,
                SystemSource = SystemClockSource.Pll1P,
                CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
            }, "Pll2P=129");
            ExpectBadClock(new H723ClockPlan
            {
                HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
                Pll1M = 4, Pll1N = 275, Pll1P = 1, Pll2M = 4, Pll2N = 200, Pll2Q = 0,
                SystemSource = SystemClockSource.Pll1P,
                CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
            }, "Pll2Q=0");
            ExpectBadClock(new H723ClockPlan
            {
                HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
                Pll1M = 4, Pll1N = 275, Pll1P = 1, Pll2M = 0, Pll2N = 200, Pll2Q = 4,
                SystemSource = SystemClockSource.Pll1P,
                CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
            }, "Pll2Q=4 with Pll2M=0");
            ExpectBadClock(new H723ClockPlan
            {
                HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
                Pll1M = 4, Pll1N = 275, Pll1P = 1, Pll2M = 4, Pll2N = 300, Pll2P = 1,
                SystemSource = SystemClockSource.Pll1P,
                CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
            }, "Pll2P > 550 MHz ceiling (600 MHz)");
            ExpectBadClock(new H723ClockPlan
            {
                HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
                Pll1M = 4, Pll1N = 275, Pll1P = 1, Pll2M = 4, Pll2N = 300, Pll2Q = 1,
                SystemSource = SystemClockSource.Pll1P,
                CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
            }, "Pll2Q > 550 MHz ceiling (600 MHz)");

            // IStm32H7ClockConsumer direct check: SPI node detects mismatched firmware clock plan
            var altSpiClk = new H723ClockPlan
            {
                HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
                Pll1M = 4, Pll1N = 200, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
                CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
            };
            var spiMismatchCtx = new ValidationContext();
            ((IStm32H7ClockConsumer)spiBus).ValidateAgainstClockPlan(altSpiClk, spiMismatchCtx);
            if (!spiMismatchCtx.Errors.Any(e => e.Category == "OSCFG_CLOCK_CONFLICT"))
                throw new Exception("IStm32H7ClockConsumer on Spi must report OSCFG_CLOCK_CONFLICT when firmware SPI kernel clock differs.");
        }
    }

    // Emitter v3 Regression Gate: H743 + H723 formatting/column/purity/alignment/linker/fingerprint/culture checks
    {
        static void AssertGeneratedTextClean(string path)
        {
            string text = File.ReadAllText(path);
            if (text.Contains('\r'))
                throw new Exception($"CRLF detected in {path}.");
            string[] lines = text.Split('\n');
            for (int i = 0; i < lines.Length; i++)
            {
                string line = lines[i];
                if (line.Length > 120)
                    throw new Exception($"Line {i + 1} in {Path.GetFileName(path)} exceeds 120 cols ({line.Length}): {line}");
                if (line.EndsWith(' ') || line.EndsWith('\t'))
                    throw new Exception($"Line {i + 1} in {Path.GetFileName(path)} has trailing whitespace.");
            }
        }

        string h743Manifest = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h743xi", "module.json");
        var h743Profile = BoardTreeLoader.Load(h743Manifest, socManifest);
        string h743Dir = Path.Combine(temp.FullName, "h743-v3");
        string h743DtbBundleDir = Path.Combine(temp.FullName, "h743-dtb-bundle");
        var h743Bundle = PlatformArtifacts.BuildBundle(h743Profile);
        PlatformArtifacts.Write(h743Dir, h743Bundle);
        PlatformArtifacts.WriteDtbBundle(h743DtbBundleDir, h743Bundle);

        string h723DtbBundleDir = Path.Combine(temp.FullName, "h723-dtb-bundle");
        PlatformArtifacts.WriteDtbBundle(h723DtbBundleDir, profile);

        // C-Q4: Trailing directory separators ('\\' and '/') must resolve to the exact same sibling lock file
        // across WriteDtbBundle and ArtifactStaging.InvalidateDirectory (never placing a lock file inside target dir).
        foreach (string suffix in new[] { "\\", "/" })
        {
            string slashDir = Path.Combine(temp.FullName, suffix == "\\" ? "dtb-trailing-backslash" : "dtb-trailing-slash");
            string dirWithSuffix = slashDir + suffix;
            string expectedLock = ArtifactStaging.ResolveLockFilePath(slashDir);
            if (!string.Equals(ArtifactStaging.ResolveLockFilePath(dirWithSuffix), expectedLock, StringComparison.Ordinal))
                throw new Exception($"ResolveLockFilePath mismatch for trailing separator '{suffix}'.");
            if (expectedLock.StartsWith(slashDir + Path.DirectorySeparatorChar, StringComparison.OrdinalIgnoreCase))
                throw new Exception($"Lock file must be outside target directory, got '{expectedLock}'.");

            PlatformArtifacts.WriteDtbBundle(dirWithSuffix, h743Bundle);
            if (!File.Exists(Path.Combine(slashDir, "ics-stm32h743xi.dtb")))
                throw new Exception($"WriteDtbBundle with trailing '{suffix}' failed to emit DTB.");
            if (File.Exists(Path.Combine(slashDir, ".csconfig-publish.lock")))
                throw new Exception($"WriteDtbBundle with trailing '{suffix}' leaked lock file inside target directory.");

            ArtifactStaging.InvalidateDirectory(dirWithSuffix);
            if (File.Exists(Path.Combine(slashDir, "ics-stm32h743xi.dtb")))
                throw new Exception($"InvalidateDirectory with trailing '{suffix}' failed to retire DTB.");
        }

        // dtb/board.{dtb,hex} must NOT be written in DTB bundle directories
        if (File.Exists(Path.Combine(h743DtbBundleDir, "board.dtb")) ||
            File.Exists(Path.Combine(h743DtbBundleDir, "board-dtb.hex")) ||
            !File.Exists(Path.Combine(h743DtbBundleDir, "ics-stm32h743xi.dtb")) ||
            File.Exists(Path.Combine(h723DtbBundleDir, "board.dtb")) ||
            File.Exists(Path.Combine(h723DtbBundleDir, "board-dtb.hex")) ||
            !File.Exists(Path.Combine(h723DtbBundleDir, "ics-stm32h723zg.dtb")))
            throw new Exception("PlatformArtifacts.WriteDtbBundle must emit <board>.{dtb,hex} and must NOT write redundant board.{dtb,hex}.");

        // Exact 4-byte-aligned DTB sizes
        byte[] h743Dtb = File.ReadAllBytes(Path.Combine(h743Dir, "generated", "typed", "board.dtb"));
        byte[] h723Dtb = File.ReadAllBytes(Path.Combine(boot, "board.dtb"));
        byte[] h723DerivedDtb = File.ReadAllBytes(Path.Combine(boot, "ics-stm32h723zg-b.dtb"));
        if (h743Dtb.Length != 30_712 || h743Dtb.Length % 4 != 0)
            throw new Exception($"Expected H743 board.dtb == 30712 B (%4==0), got {h743Dtb.Length} B.");
        if (h723Dtb.Length != 37_196 || h723Dtb.Length % 4 != 0)
            throw new Exception($"Expected H723 board.dtb == 37196 B (%4==0), got {h723Dtb.Length} B.");
        if (h723DerivedDtb.Length != 8_124 || h723DerivedDtb.Length % 4 != 0)
            throw new Exception($"Expected H723-B DTB == 8124 B (%4==0), got {h723DerivedDtb.Length} B.");

        // H743 has 0 derived boards -> no derived_constants_check.c
        string h743Gen = Path.Combine(h743Dir, "generated", "typed");
        if (File.Exists(Path.Combine(h743Gen, "derived_constants_check.c")))
            throw new Exception("H743 (0 derived boards) must not emit derived_constants_check.c.");

        // Formatting & 120-col & zero-trailing-whitespace gate across ALL generated text files for H743 & H723
        foreach (string dir in new[] { boot, h743Gen })
        {
            foreach (string file in Directory.GetFiles(dir))
            {
                if (file.EndsWith(".dtb", StringComparison.Ordinal))
                    continue;
                AssertGeneratedTextClean(file);
            }
        }

        // Artifact purity gate for H743 & H723
        foreach (string dir in new[] { boot, h743Gen })
        {
            string fpH = File.ReadAllText(Path.Combine(dir, "firmware_fingerprint.h"));
            if (fpH.Contains("<stdint.h>", StringComparison.Ordinal) ||
                fpH.Contains("__GENERATED_TYPED_", StringComparison.Ordinal) ||
                !fpH.Contains("#ifndef GENERATED_TYPED_FIRMWARE_FINGERPRINT_H", StringComparison.Ordinal) ||
                fpH.Contains(",  \\", StringComparison.Ordinal))
                throw new Exception($"firmware_fingerprint.h failed v3 purity gate in {dir}:\n{fpH}");

            string devH = File.ReadAllText(Path.Combine(dir, "devices.h"));
            if (devH.Contains("__GENERATED_TYPED_", StringComparison.Ordinal) ||
                !devH.Contains("#ifndef GENERATED_TYPED_DEVICES_H", StringComparison.Ordinal))
                throw new Exception($"devices.h failed v3 purity gate in {dir}:\n{devH}");

            string layLd = File.ReadAllText(Path.Combine(dir, "firmware_layout.ld"));
            string[] topAssigns = layLd.Split('\n').Where(l => l.StartsWith("__os_", StringComparison.Ordinal)).ToArray();
            if (topAssigns.Length != 5 || topAssigns.Any(l => l.IndexOf('=') != 16))
                throw new Exception($"firmware_layout.ld top-level '=' must align at column 17:\n{layLd}");
            if (!layLd.Contains("DEFINED(_eronly) || DEFINED(_etext) || DEFINED(etext)", StringComparison.Ordinal))
                throw new Exception($"STM32H7 firmware_layout.ld must use Situation B multi-symbol fallback:\n{layLd}");

            string fwText = File.ReadAllText(Path.Combine(dir, "typed_firmware.c"));
            for (int sec = 1; sec <= 10; sec++)
            {
                if (!fwText.Contains($"/* === {sec}. ", StringComparison.Ordinal))
                    throw new Exception($"typed_firmware.c missing section banner {sec} in {dir}.");
            }
            if (fwText.Contains("HAL constant mismatch:", StringComparison.Ordinal) ||
                fwText.Contains("_Alignas(8)", StringComparison.Ordinal) ||
                fwText.Contains("[0u]", StringComparison.Ordinal) ||
                fwText.Contains("g_os_fields_drv_os_usb_", StringComparison.Ordinal) ||
                fwText.Contains("#define OS_ONCHIP_HEAPS_ATTR", StringComparison.Ordinal) ||
                fwText.Contains("extern const os_console_transport_ops", StringComparison.Ordinal) ||
                !fwText.Contains("[0] = { .cpu_base = 0u }", StringComparison.Ordinal) ||
                !fwText.Contains("0x00010000u", StringComparison.Ordinal))
                throw new Exception($"typed_firmware.c failed v3 purity gate in {dir}.");

            string dtbDecoded = FdtDecoder.DecodeToJson(File.ReadAllBytes(Path.Combine(dir, "board.dtb")));
            if (dtbDecoded.Contains("\"reserved\"", StringComparison.Ordinal))
                throw new Exception($"board.dtb must not contain dummy 'reserved' padding property in {dir}.");
        }

        string h743FwText = File.ReadAllText(Path.Combine(h743Gen, "typed_firmware.c"));
        if (h743FwText.Contains("I2C3_BASE", StringComparison.Ordinal) ||
            h743FwText.Contains("USB1_OTG_HS_PERIPH_BASE", StringComparison.Ordinal))
            throw new Exception("H743 typed_firmware.c must not leak bogus ConfigSchema prototype constants.");
        if (!h743FwText.Contains("SDMMC2_BASE", StringComparison.Ordinal))
            throw new Exception("H743 typed_firmware.c missing SDMMC2_BASE for onboard sdnand0.");
        foreach (string h743Expected in new[]
        {
            "static os_mtd_dev g_os_mtd_devs[3u];",
            "static os_rng_dev g_os_rng_devs[1u];",
            "static stm32h7_rng_priv_storage g_os_drv_priv_stm32h7_rng_driver[1u];",
            "static stm32h7_internal_flash_priv_storage g_os_drv_priv_stm32h7_internal_flash_driver[1u];",
            "static at24cxx_priv_storage g_os_drv_priv_at24cxx_driver[1u];",
        })
        {
            if (!h743FwText.Contains(h743Expected, StringComparison.Ordinal))
                throw new Exception($"H743 typed_firmware.c missing expected Batch 3A pool: {h743Expected}");
        }

        // !hasFlash RAM-only firmware_layout.ld test + OnChipHeapSpecEmitter '+' escaping test
        var ramOnlyProfile = HardwareProfile.From(new RamOnlyPlusWindowBoard());
        string ramLd = FirmwareLayoutEmitter.Emit(ramOnlyProfile);
        if (!ramLd.Contains("PROVIDE(__os_firmware_flash_start = 0x00000000);", StringComparison.Ordinal) ||
            ramLd.Contains("__os_flash_base", StringComparison.Ordinal) ||
            ramLd.Contains("overlaps DTB partition", StringComparison.Ordinal) ||
            ramLd.Contains("Linker script must define", StringComparison.Ordinal) ||
            !ramLd.Contains("DTB partition size must be non-zero", StringComparison.Ordinal))
            throw new Exception($"!hasFlash firmware_layout.ld mismatch:\n{ramLd}");
        string plusHeapJson = OnChipHeapSpecEmitter.Emit(ramOnlyProfile);
        if (plusHeapJson.Contains("\\u002B", StringComparison.OrdinalIgnoreCase) ||
            !plusHeapJson.Contains("SRAM+0", StringComparison.Ordinal))
            throw new Exception($"OnChipHeapSpecEmitter must not escape '+' as \\u002B:\n{plusHeapJson}");

        // Fingerprint v2: extraFirmwareSymbols order & duplicate independence (directly testing FirmwareFingerprintEmitter)
        var computeInternal = typeof(FirmwareFingerprintEmitter).GetMethod(
            "ComputeBytes",
            System.Reflection.BindingFlags.Static | System.Reflection.BindingFlags.NonPublic,
            null,
            [
                typeof(IPlatform),
                typeof(IReadOnlyDictionary<string, IReadOnlyDictionary<string, uint>>),
                typeof(IReadOnlyDictionary<string, uint>),
                typeof(bool),
                typeof(IReadOnlyList<string>)
            ],
            null) ?? throw new Exception("Missing internal FirmwareFingerprintEmitter.ComputeBytes overload.");
        byte[] fpSymA = (byte[])computeInternal.Invoke(null, [profile.MainPlatform, profile.FamilyCapacities, profile.DriverCapacities, profile.RequiresDma, (IReadOnlyList<string>)["Z_SYM", "A_SYM", "M_SYM"]])!;
        byte[] fpSymB = (byte[])computeInternal.Invoke(null, [profile.MainPlatform, profile.FamilyCapacities, profile.DriverCapacities, profile.RequiresDma, (IReadOnlyList<string>)["A_SYM", "M_SYM", "Z_SYM", "A_SYM"]])!;
        byte[] fpSymNone = (byte[])computeInternal.Invoke(null, [profile.MainPlatform, profile.FamilyCapacities, profile.DriverCapacities, profile.RequiresDma, null])!;
        if (!fpSymA.SequenceEqual(fpSymB) || fpSymA.SequenceEqual(fpSymNone))
            throw new Exception("FirmwareFingerprintEmitter extraFirmwareSymbols must be order/duplicate independent and affect hash.");

        // fr-FR culture invariance for TypedFirmwareEmitter.Emit
        var prevCulture = System.Globalization.CultureInfo.CurrentCulture;
        string fwInv, fwFr;
        try
        {
            System.Globalization.CultureInfo.CurrentCulture = System.Globalization.CultureInfo.InvariantCulture;
            fwInv = TypedFirmwareEmitter.Emit(h743Profile, (uint)h743Dtb.Length);
            System.Globalization.CultureInfo.CurrentCulture = new System.Globalization.CultureInfo("fr-FR");
            fwFr = TypedFirmwareEmitter.Emit(h743Profile, (uint)h743Dtb.Length);
        }
        finally
        {
            System.Globalization.CultureInfo.CurrentCulture = prevCulture;
        }
        if (fwInv != fwFr)
            throw new Exception("TypedFirmwareEmitter.Emit must be byte-for-byte invariant under fr-FR CurrentCulture.");
    }

    // [F5] NuttXFirmwareGenerator.Generate writes typed artifacts + DTB bundle BEFORE hardware.cmake
    // and invalidates all outputs if DTB bundle publication fails (no orphaned hardware.cmake).
    {
        var f5WsDir = Path.Combine(temp.FullName, "f5-gen-fail-ws");
        Directory.CreateDirectory(f5WsDir);
        string blockingFile = Path.Combine(temp.FullName, "f5-dtb-out-is-file");
        File.WriteAllText(blockingFile, "not-a-directory");

        // Seed stale hardware.cmake and generated/typed to verify Generate rollback wipes them.
        string f5HwCmake = Path.Combine(f5WsDir, "hardware.cmake");
        File.WriteAllText(f5HwCmake, "# stale\n");
        PlatformArtifacts.Write(f5WsDir, profile);
        if (!File.Exists(f5HwCmake) || !Directory.Exists(PlatformArtifacts.OutputDirectory(f5WsDir)))
            throw new Exception("F5 setup failed to seed stale artifacts.");

        var f5Req = new CSConfig.Hosting.FirmwareGenerationRequest(
            new FakeGenerateWorkspaceSession(f5WsDir),
            Model: null!,
            Hardware: NuttXHardwareLoader.Instance.Load(
                new CSConfig.Hosting.HardwareLoadRequest(boardManifest, socManifest, "nsh")),
            DtbOutputDirectory: blockingFile);
        bool threw = false;
        try
        {
            NuttXFirmwareGenerator.Instance.Generate(f5Req);
        }
        catch (Exception)
        {
            threw = true;
        }
        if (!threw)
            throw new Exception("F5: Expected NuttXFirmwareGenerator.Generate to fail when DtbOutputDirectory is an existing file.");
        if (File.Exists(f5HwCmake) || Directory.Exists(PlatformArtifacts.OutputDirectory(f5WsDir)))
            throw new Exception("F5: Failed NuttXFirmwareGenerator.Generate left orphaned hardware.cmake or generated/typed directory.");
    }

    // [D3] ConfigWorkspace.LockPublication uses ArtifactStaging.AcquireLock retry/backoff:
    // concurrent acquisition serializes cleanly behind an active holder instead of failing immediately,
    // while nonexistent directories still fail fast with DirectoryNotFoundException.
    {
        string lockDir = Path.Combine(temp.FullName, "concurrent-pub-lock");
        Directory.CreateDirectory(lockDir);
        using (var holder = ConfigWorkspace.LockPublication(lockDir))
        {
            // Same-thread re-entry must succeed without deadlocking, and releasing inner must keep outer held.
            using (var reentrant = ConfigWorkspace.LockPublication(lockDir))
            {
                _ = reentrant;
            }

            var sw = System.Diagnostics.Stopwatch.StartNew();
            long acquiredAfterMs = -1;
            using var waiterStarted = new ManualResetEventSlim(false);
            var waiterTask = Task.Run(() =>
            {
                waiterStarted.Set();
                using var second = ConfigWorkspace.LockPublication(lockDir);
                acquiredAfterMs = sw.ElapsedMilliseconds;
            });
            if (!waiterStarted.Wait(TimeSpan.FromSeconds(5)))
                throw new Exception("D3: Concurrent lock waiter task failed to start.");
            Thread.Sleep(120);
            if (waiterTask.IsCompleted)
                throw new Exception("D3: ConfigWorkspace.LockPublication must wait while lock is held.");
            holder.Dispose();
            if (!waiterTask.Wait(TimeSpan.FromSeconds(10)))
                throw new Exception("D3: ConfigWorkspace.LockPublication did not acquire lock after holder release.");
            if (acquiredAfterMs < 80)
                throw new Exception($"D3: ConfigWorkspace.LockPublication acquired unexpectedly early ({acquiredAfterMs} ms).");
        }

        string missingLockDir = Path.Combine(temp.FullName, "nonexistent-pub-lock-dir");
        bool gotDirNotFound = false;
        try
        {
            using var _ = ConfigWorkspace.LockPublication(missingLockDir);
        }
        catch (DirectoryNotFoundException)
        {
            gotDirNotFound = true;
        }
        if (!gotDirNotFound)
            throw new Exception("D3: ConfigWorkspace.LockPublication must fail fast with DirectoryNotFoundException on missing directory.");
    }

    // [Macro #1] WorkspacePublication.PublishHeaderOutputs writes HeaderFile + ResolvedConfigFile + SnapshotFile,
    // fails closed deleting all 3 on any write failure, and InvalidateHeaderOutputs stays resilient across per-file errors.
    {
        var miniCfg = CSConfig.Runtime.ConvertedConfig.FromModule(
            new CSConfig.Runtime.ConfigModule("macro1/CSConfig.cs", m =>
            {
                m.Menu("Macro1 Test", menu =>
                {
                    _ = menu.Config("MACRO1_TEST_FLAG", "Macro1 Test Flag", true);
                });
            }));

        string pubDir = Path.Combine(temp.FullName, "macro1-pub");
        Directory.CreateDirectory(pubDir);
        var pubSession = new FakePublishWorkspaceSession(pubDir);
        var macroHost = new NuttXHostAdapter();

        // 1) Happy path: writes all 3 outputs
        CSConfig.Hosting.WorkspacePublication.PublishHeaderOutputs(
            macroHost, pubSession, miniCfg);
        if (!File.Exists(pubSession.HeaderFile) ||
            !File.Exists(pubSession.ResolvedConfigFile!) ||
            !File.Exists(pubSession.SnapshotFile!))
        {
            throw new Exception("Macro #1: PublishHeaderOutputs must write HeaderFile, ResolvedConfigFile, and SnapshotFile.");
        }

        // 2) Fail-closed when SnapshotFile write throws (directory blocking SnapshotFile)
        File.Delete(pubSession.SnapshotFile!);
        Directory.CreateDirectory(pubSession.SnapshotFile!);
        bool snapThrew = false;
        try
        {
            CSConfig.Hosting.WorkspacePublication.PublishHeaderOutputs(
                macroHost, pubSession, miniCfg);
        }
        catch (Exception)
        {
            snapThrew = true;
        }
        if (!snapThrew)
            throw new Exception("Macro #1: PublishHeaderOutputs must throw when SnapshotFile cannot be written.");
        if (File.Exists(pubSession.HeaderFile) || File.Exists(pubSession.ResolvedConfigFile!))
            throw new Exception("Macro #1: PublishHeaderOutputs must fail closed deleting HeaderFile and ResolvedConfigFile on SnapshotFile error.");
        Directory.Delete(pubSession.SnapshotFile!);

        // 3) Fail-closed when ConfigExporter.Export throws mid-write (deletes all 3 stale outputs)
        File.WriteAllText(pubSession.HeaderFile, "stale-h");
        File.WriteAllText(pubSession.ResolvedConfigFile!, "stale-cfg");
        File.WriteAllText(pubSession.SnapshotFile!, "stale-snap");
        var throwingHost = new FailingExporterHostAdapter(macroHost);
        bool exportThrew = false;
        try
        {
            CSConfig.Hosting.WorkspacePublication.PublishHeaderOutputs(
                throwingHost, pubSession, miniCfg);
        }
        catch (IOException)
        {
            exportThrew = true;
        }
        if (!exportThrew)
            throw new Exception("Macro #1: PublishHeaderOutputs must rethrow ConfigExporter.Export failure.");
        if (File.Exists(pubSession.HeaderFile) ||
            File.Exists(pubSession.ResolvedConfigFile!) ||
            File.Exists(pubSession.SnapshotFile!))
        {
            throw new Exception("Macro #1: PublishHeaderOutputs must delete HeaderFile, ResolvedConfigFile, and SnapshotFile when Export throws.");
        }

        // 4) Resilient InvalidateHeaderOutputs: an IOException deleting one locked file must NOT skip deleting remaining outputs
        File.WriteAllText(pubSession.HeaderFile, "locked-h");
        File.WriteAllText(pubSession.ResolvedConfigFile!, "stale-cfg");
        File.WriteAllText(pubSession.SnapshotFile!, "stale-snap");
        using (var held = new FileStream(pubSession.HeaderFile, FileMode.Open, FileAccess.ReadWrite, FileShare.None))
        {
            CSConfig.Hosting.WorkspacePublication.InvalidateHeaderOutputs(pubSession);
            if (File.Exists(pubSession.ResolvedConfigFile!) || File.Exists(pubSession.SnapshotFile!))
                throw new Exception("Macro #1: InvalidateHeaderOutputs must still delete remaining outputs when HeaderFile deletion fails.");
        }
        CSConfig.Hosting.WorkspacePublication.InvalidateHeaderOutputs(pubSession);
        if (File.Exists(pubSession.HeaderFile))
            throw new Exception("Macro #1: InvalidateHeaderOutputs must delete HeaderFile once unlocked.");
    }

    // [Macro F3 + D3-F3 + D3-F7] ArtifactStaging.PublishDirectory rollback on failure must NEVER mask
    // a domain primary exception (e.g. InvalidDataException) even when a file inside published is held exclusively open.
    {
        string f3Parent = Path.Combine(temp.FullName, "f3-locked-rollback");
        string f3Published = Path.Combine(f3Parent, "published");
        Directory.CreateDirectory(f3Published);
        string lockedFile = Path.Combine(f3Published, "locked.bin");
        string staleSibling = Path.Combine(f3Published, "stale.bin");
        File.WriteAllText(lockedFile, "locked");
        File.WriteAllText(staleSibling, "stale");

        const string primaryMsg = "Primary domain validation error must remain unmasked.";
        InvalidDataException? caughtDomain = null;
        using (var held = new FileStream(lockedFile, FileMode.Open, FileAccess.ReadWrite, FileShare.None))
        {
            try
            {
                ArtifactStaging.PublishDirectory(
                    f3Published,
                    staging =>
                    {
                        File.WriteAllText(Path.Combine(staging, "partial.bin"), "partial");
                        throw new InvalidDataException(primaryMsg);
                    },
                    retireOnFailure: true);
            }
            catch (InvalidDataException ex)
            {
                caughtDomain = ex;
            }
        }
        if (caughtDomain == null || caughtDomain.Message != primaryMsg)
            throw new Exception($"F3: PublishDirectory masked primary InvalidDataException when published contained a locked file (got {caughtDomain?.Message ?? "<none>"}).");
        if (File.Exists(staleSibling))
            throw new Exception("F3: Best-effort rollback in PublishDirectory should delete unlocked stale sibling files.");
        if (Directory.GetDirectories(f3Parent, ".published-*").Length != 0)
            throw new Exception("F3: PublishDirectory left stray staging directories behind after failure.");
    }

    // [D3-E P2-1] DerivedBoard whose sanitized Name collides with MainBoard's sanitized Name must fail OSCFG_TOPOLOGY
    // instead of silently overwriting <mainStem>.dtb and <mainStem>-dtb.hex in WriteDtbBundle.
    {
        bool collided = false;
        try
        {
            _ = HardwareProfile.From(
                new MainDtbStemBoard(),
                [(new CollidingDerivedDtbStemBoard(), "derived/collide_main_stem.cs")]);
        }
        catch (InvalidDataException ex) when (
            ex.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal) &&
            ex.Message.Contains("dtb_stem_main.dtb", StringComparison.OrdinalIgnoreCase))
        {
            collided = true;
        }
        if (!collided)
            throw new Exception("D3-E P2-1: DerivedBoard whose sanitized Name collides with MainBoard must fail OSCFG_TOPOLOGY.");
    }

    // [Macro P2] When hardware.cmake is held exclusively open (locked), rollback invalidation
    // (NuttXFirmwareGenerator.Invalidate + WorkspacePublication.InvalidateHeaderOutputs + DTB dir invalidation)
    // must still delete generated/typed/*, config.h, .config, config-snapshot.json, and dtb/* without throwing or masking.
    {
        string p2Dir = Path.Combine(temp.FullName, "macro-p2-locked-hwcmake");
        string p2DtbDir = Path.Combine(temp.FullName, "macro-p2-dtb");
        Directory.CreateDirectory(p2Dir);
        var p2Session = new FakePublishWorkspaceSession(p2Dir);
        string p2HwCmake = Path.Combine(p2Dir, "hardware.cmake");
        string p2GenTyped = PlatformArtifacts.OutputDirectory(p2Dir);

        File.WriteAllText(p2HwCmake, "# locked stale hardware.cmake\n");
        PlatformArtifacts.Write(p2Dir, profile);
        PlatformArtifacts.WriteDtbBundle(p2DtbDir, profile);
        File.WriteAllText(p2Session.HeaderFile, "stale-h\n");
        File.WriteAllText(p2Session.ResolvedConfigFile!, "stale-cfg\n");
        File.WriteAllText(p2Session.SnapshotFile!, "stale-snap\n");

        using (var heldHw = new FileStream(p2HwCmake, FileMode.Open, FileAccess.ReadWrite, FileShare.None))
        {
            NuttXFirmwareGenerator.Instance.Invalidate(p2Session);
            CSConfig.Hosting.WorkspacePublication.InvalidateHeaderOutputs(p2Session);
            CSConfig.Hosting.WorkspacePublication.TryInvalidate(() => ArtifactStaging.InvalidateDirectory(p2DtbDir));

            if (Directory.Exists(p2GenTyped) ||
                File.Exists(p2Session.HeaderFile) ||
                File.Exists(p2Session.ResolvedConfigFile!) ||
                File.Exists(p2Session.SnapshotFile!) ||
                Directory.Exists(p2DtbDir))
            {
                throw new Exception("Macro P2: Locked hardware.cmake must not block deleting generated/typed, config.h, .config, config-snapshot.json, or dtb/* during rollback invalidation.");
            }

            // Also verify NuttXFirmwareGenerator.Generate rollback when hardware.cmake is exclusively locked:
            // primary IOException propagates while generated/typed and dtb output are still retired cleanly.
            var p2Req = new CSConfig.Hosting.FirmwareGenerationRequest(
                p2Session,
                Model: null!,
                Hardware: NuttXHardwareLoader.Instance.Load(
                    new CSConfig.Hosting.HardwareLoadRequest(boardManifest, socManifest, "nsh")),
                DtbOutputDirectory: p2DtbDir);
            bool genThrewIo = false;
            try
            {
                NuttXFirmwareGenerator.Instance.Generate(p2Req);
            }
            catch (IOException)
            {
                genThrewIo = true;
            }
            if (!genThrewIo)
                throw new Exception("Macro P2: Expected NuttXFirmwareGenerator.Generate to propagate IOException when hardware.cmake is locked.");
            if (Directory.Exists(p2GenTyped) || Directory.Exists(p2DtbDir))
                throw new Exception("Macro P2: Failed Generate with locked hardware.cmake must still retire generated/typed and dtb output.");
        }

        NuttXFirmwareGenerator.Instance.Invalidate(p2Session);
        if (File.Exists(p2HwCmake))
            throw new Exception("Macro P2: NuttXFirmwareGenerator.Invalidate must delete hardware.cmake once unlocked.");
    }

    // [Macro F2] When ONE file inside generated/typed/ (e.g. board.dtb) or dtbOut is held exclusively open,
    // InvalidateDirectory() must still delete ALL unlocked sibling artifacts before rethrowing the lock IOException,
    // so both direct callers and WorkspacePublication.TryInvalidate leave zero unlocked stale siblings behind.
    {
        string f2WsDir = Path.Combine(temp.FullName, "macro-f2-locked-sibling");
        string f2DtbDir = Path.Combine(temp.FullName, "macro-f2-dtb");
        Directory.CreateDirectory(f2WsDir);
        var f2Session = new FakePublishWorkspaceSession(f2WsDir);
        string f2GenTyped = PlatformArtifacts.OutputDirectory(f2WsDir);

        PlatformArtifacts.Write(f2WsDir, profile);
        PlatformArtifacts.WriteDtbBundle(f2DtbDir, profile);
        File.WriteAllText(Path.Combine(f2WsDir, "hardware.cmake"), "# stale\n");

        string lockedBoardDtb = Path.Combine(f2GenTyped, "board.dtb");
        string lockedOutDtb = Path.Combine(f2DtbDir, "ics-stm32h723zg.dtb");
        string[] expectedCleanedGenFiles =
        [
            "devices.h",
            "typed_firmware.c",
            "firmware_fingerprint.h",
            "default_dtb.c",
            "onchip_heap_spec.json",
            "firmware_layout.ld",
            "firmware_memory.ld",
            "derived_constants_check.c",
            "board-dtb.hex",
            "ics-stm32h723zg-b.dtb",
            "ics-stm32h723zg-b-dtb.hex"
        ];
        string[] expectedCleanedDtbOutFiles =
        [
            "ics-stm32h723zg-dtb.hex",
            "ics-stm32h723zg-b.dtb",
            "ics-stm32h723zg-b-dtb.hex"
        ];

        using (var heldGen = new FileStream(lockedBoardDtb, FileMode.Open, FileAccess.ReadWrite, FileShare.None))
        using (var heldDtb = new FileStream(lockedOutDtb, FileMode.Open, FileAccess.ReadWrite, FileShare.None))
        {
            // Direct ArtifactStaging.InvalidateDirectory must clean unlocked siblings AND propagate IOException for the locked file.
            bool directThrew = false;
            try
            {
                ArtifactStaging.InvalidateDirectory(f2GenTyped);
            }
            catch (IOException)
            {
                directThrew = true;
            }
            if (!directThrew)
                throw new Exception("Macro F2: Direct InvalidateDirectory must propagate IOException when board.dtb remains locked.");
            foreach (string sibling in expectedCleanedGenFiles)
            {
                if (File.Exists(Path.Combine(f2GenTyped, sibling)))
                    throw new Exception($"Macro F2: Direct InvalidateDirectory left unlocked sibling '{sibling}' behind while board.dtb was locked.");
            }

            // Re-seed unlocked siblings and verify NuttXFirmwareGenerator.Invalidate + WorkspacePublication.TryInvalidate clean all of them!
            File.WriteAllText(Path.Combine(f2GenTyped, "devices.h"), "// stale\n");
            File.WriteAllText(Path.Combine(f2GenTyped, "typed_firmware.c"), "// stale\n");
            File.WriteAllText(Path.Combine(f2GenTyped, "firmware_fingerprint.h"), "// stale\n");
            File.WriteAllText(Path.Combine(f2GenTyped, "default_dtb.c"), "// stale\n");
            File.WriteAllText(Path.Combine(f2GenTyped, "onchip_heap_spec.json"), "{}\n");
            File.WriteAllText(Path.Combine(f2GenTyped, "ics-stm32h723zg-b.dtb"), "stale");

            NuttXFirmwareGenerator.Instance.Invalidate(f2Session);
            CSConfig.Hosting.WorkspacePublication.TryInvalidate(() => ArtifactStaging.InvalidateDirectory(f2DtbDir));

            if (File.Exists(Path.Combine(f2WsDir, "hardware.cmake")))
                throw new Exception("Macro F2: NuttXFirmwareGenerator.Invalidate failed to delete hardware.cmake.");
            foreach (string sibling in expectedCleanedGenFiles)
            {
                if (File.Exists(Path.Combine(f2GenTyped, sibling)))
                    throw new Exception($"Macro F2: NuttXFirmwareGenerator.Invalidate left unlocked sibling '{sibling}' behind while board.dtb was locked.");
            }
            foreach (string sibling in expectedCleanedDtbOutFiles)
            {
                if (File.Exists(Path.Combine(f2DtbDir, sibling)))
                    throw new Exception($"Macro F2: TryInvalidate(InvalidateDirectory(dtbDir)) left unlocked sibling '{sibling}' behind while main .dtb was locked.");
            }
        }

        // Once unlocked, invalidation removes the previously locked files and directories completely.
        NuttXFirmwareGenerator.Instance.Invalidate(f2Session);
        ArtifactStaging.InvalidateDirectory(f2DtbDir);
        if (Directory.Exists(f2GenTyped) || Directory.Exists(f2DtbDir))
            throw new Exception("Macro F2: Directories must be completely removed once locked files are released.");
    }

    Console.WriteLine("In-process BootArtifactsChecks passed.");
}
finally { temp.Delete(true); }

void Expect(params string[] names)
{
    if (!Directory.GetFiles(boot).Select(Path.GetFileName).Order().SequenceEqual(names.Order()))
        throw new Exception("Published files do not match expected v2 firmware and DTB artifacts.");
}

static H723ClockPlan CreateClockPlan() => new()
{
    HseCrystalHz = 8_000_000,
    Pll1Source = Pll1ClockSource.HseCrystal,
    Pll1M = 4, Pll1N = 275, Pll1P = 1,
    SystemSource = SystemClockSource.Pll1P,
    CpuDivider = 1, AhbDivider = 2,
    Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
};

static byte[] MutateU32(byte[] source, int offset, uint value)
{
    byte[] copy = (byte[])source.Clone();
    System.Buffers.Binary.BinaryPrimitives.WriteUInt32BigEndian(copy.AsSpan(offset, 4), value);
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
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override string Name => "headless-h723-test";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

sealed class HeterogeneousH723Board : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override string Name => "heterogeneous-h723-test";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Uart("uart0", H723.USART1) { Tx = H723.PA9, Rx = H723.PA10 },
        new Uart("uart1", H723.USART2) { Tx = H723.PD5, Rx = H723.PA3, RxIo = Io.Dma(H723.DMA1.Stream0), TxIo = Io.Dma(H723.DMA1.Stream1) },
        new Uart("uart2", H723.USART3) { Tx = H723.PD8, Rx = H723.PD9, Line = UartFamily.Line(9600, UartParity.Even), RxMode = UartRx.Delimited(256, UartRxDelimiter.CrLf), RxIo = Io.Dma(H723.DMA1.Stream2), TxIo = Io.Irq },
        new Uart("uart3", H723.UART4) { Tx = H723.PD1, Rx = H723.PD0, Line = UartFamily.Line(4800), RxIo = Io.Poll, TxIo = Io.Poll },
    ];
    public override Aliases Aliases => [Alias.Required("debug", "uart0"), Alias.Required("modbus", "uart2")];
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

sealed class IrqOnlyH723Board : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override string Name => "irq-only-h723-test";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Uart("uart0", H723.USART1) { Tx = H723.PA9, Rx = H723.PA10 }
    ];
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        Capacity = [UartFamily.Max(devices: 2)]
    };
}

sealed class ConflictingHsiDerivedBoard : DerivedBoard<IrqOnlyH723Board>
{
    public override string Name => "irq-only-h723-conflict-hsi";
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var h7 = (PartSelection)Chip;
            return
            [
                Base.Device("uart0"),
                new Uart("uart6", h7.USART6) { Tx = h7.PC6, Rx = h7.PC7, KernelSource = UartClockSource.Hsi }
            ];
        }
    }
}

sealed class PollOnlyH723Board : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override string Name => "poll-only-h723-test";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Uart("uart0", H723.USART1) { Tx = H723.PA9, Rx = H723.PA10, RxIo = Io.Poll, TxIo = Io.Poll },
        new Spi("spi4", H723.SPI4) { Sck = H723.PE2, Miso = H723.PE5, Mosi = H723.PE6, MaxHz = 20_000_000, Transfer = Io.Poll }
    ];
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

sealed class OverlappingExtWindowBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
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
    public DriverRef Driver => Spi.DriverRef;
    public SourceRef Source => new("board.cs", name);
    public InitLevel Level => InitLevel.Bus;
    public IEnumerable<ResourceUse> Resources => [sharedClockGate];
    public CValue FamilyConfig => SpiFamily.Ref.ConfigSchema!;
    public CValue HwConfig => Spi.DriverRef.ConfigSchema!;
    public IEnumerable<StorageRequest> Storage => [];
    public void Validate(ValidationContext ctx) { }
}

sealed class SharedClockGateBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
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
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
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

sealed class LightweightPinNode(string name, ChipPin pin) : IDeviceNode
{
    private static readonly CStruct HwSchema = new(
        new CType("struct fake_light_pin_cfg", "<arch/chip/stm32h7_gpio.h>"),
        [
            new CField("port_index", new CInt(0, CIntKind.U8)),
            new CField("line", new CInt(0, CIntKind.U8))
        ]);

    public static readonly DriverRef DriverDef = new(
        Symbol: "fake_light_pin_driver",
        Compatible: "test,fake-light-pin",
        Header: "<arch/chip/stm32h7_gpio.h>",
        ConfigSymbol: "STM32H7_UART",
        Family: NoneFamily.Ref,
        ConfigSchema: HwSchema);

    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => NoneFamily.Ref;
    public DriverRef Driver => DriverDef;
    public SourceRef Source => new("board.cs", name);
    public InitLevel Level => InitLevel.Bus;
    public IEnumerable<ResourceUse> Resources
    {
        get
        {
            var cfg = Stm32H7Providers.BuildGpioConfig(
            [
                Stm32H7Providers.BuildPinSpec(pin, 0u, Stm32H7GpioPinMode.OutputPushPull, PinPull.None, PinSpeed.Low, initialHigh: false)
            ]);
            yield return new ResourceUse(Stm32H7Providers.Gpio, cfg, [new ResourceKey("pin", pin.GpioName)]);
        }
    }
    public CValue FamilyConfig => CNull.Value;
    public CValue HwConfig => new CStruct(
        HwSchema.Type,
        [
            new CField("port_index", new CInt(pin.PortIndex, CIntKind.U8)),
            new CField("line", new CInt(pin.Line, CIntKind.U8))
        ]);
    public IEnumerable<StorageRequest> Storage => [];
    public void Validate(ValidationContext ctx) { }
}

sealed class SixteenLightweightPinBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override string Name => "sixteen-lightweight-pins";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new LightweightPinNode("gpio0", H723.PA0),
        new LightweightPinNode("gpio1", H723.PA1),
        new LightweightPinNode("gpio2", H723.PA2),
        new LightweightPinNode("gpio3", H723.PA3),
        new LightweightPinNode("gpio4", H723.PA4),
        new LightweightPinNode("gpio5", H723.PA5),
        new LightweightPinNode("gpio6", H723.PA6),
        new LightweightPinNode("gpio7", H723.PA7),
        new LightweightPinNode("gpio8", H723.PB0),
        new LightweightPinNode("gpio9", H723.PB1),
        new LightweightPinNode("gpio10", H723.PB2),
        new LightweightPinNode("gpio11", H723.PB3),
        new LightweightPinNode("gpio12", H723.PB4),
        new LightweightPinNode("gpio13", H723.PB5),
        new LightweightPinNode("gpio14", H723.PB6),
        new LightweightPinNode("gpio15", H723.PB7)
    ];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 32 * 1024) };
}

sealed class TaggedNonePrivNode(string name, ChipPin pin, DriverRef driverRef) : IDeviceNode
{
    public static readonly CStruct HwSchema = new(
        new CType("struct fake_light_pin_cfg", "<arch/chip/stm32h7_gpio.h>"),
        [
            new CField("port_index", new CInt(0, CIntKind.U8)),
            new CField("line", new CInt(0, CIntKind.U8))
        ]);

    public static readonly DriverRef DriverA = new(
        Symbol: "fake_none_priv_a_driver",
        Compatible: "test,fake-none-priv-a",
        Header: "<arch/chip/stm32h7_gpio.h>",
        ConfigSymbol: "STM32H7_UART",
        Family: NoneFamily.Ref,
        ConfigSchema: HwSchema,
        PrivStateType: new CType("stm32h7_gpio_priv_storage", "<arch/chip/stm32h7_gpio_driver.h>"));

    public static readonly DriverRef DriverB = new(
        Symbol: "fake_none_priv_b_driver",
        Compatible: "test,fake-none-priv-b",
        Header: "<arch/chip/stm32h7_gpio.h>",
        ConfigSymbol: "STM32H7_UART",
        Family: NoneFamily.Ref,
        ConfigSchema: HwSchema,
        PrivStateType: new CType("stm32h7_gpio_priv_storage", "<arch/chip/stm32h7_gpio_driver.h>"));

    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => NoneFamily.Ref;
    public DriverRef Driver => driverRef;
    public SourceRef Source => new("board.cs", name);
    public InitLevel Level => InitLevel.Bus;
    public IEnumerable<ResourceUse> Resources
    {
        get
        {
            var cfg = Stm32H7Providers.BuildGpioConfig(
            [
                Stm32H7Providers.BuildPinSpec(pin, 0u, Stm32H7GpioPinMode.OutputPushPull, PinPull.None, PinSpeed.Low, initialHigh: false)
            ]);
            yield return new ResourceUse(Stm32H7Providers.Gpio, cfg, [new ResourceKey("pin", pin.GpioName)]);
        }
    }
    public CValue FamilyConfig => CNull.Value;
    public CValue HwConfig => new CStruct(
        HwSchema.Type,
        [
            new CField("port_index", new CInt(pin.PortIndex, CIntKind.U8)),
            new CField("line", new CInt(pin.Line, CIntKind.U8))
        ]);
    public IEnumerable<StorageRequest> Storage => [];
    public void Validate(ValidationContext ctx) { }
}

sealed class SwappedNonePrivBoard(int countA, int countB) : BoardDefinition
{
    internal static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    internal static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    private static readonly ChipPin[] Pins = [H723.PA0, H723.PA1, H723.PA2, H723.PA3];

    public override string Name => "swapped-none-priv-board";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            int pinIdx = 0;
            for (int i = 0; i < countA; i++)
                yield return new TaggedNonePrivNode($"dev_a{i}", Pins[pinIdx++], TaggedNonePrivNode.DriverA);
            for (int i = 0; i < countB; i++)
                yield return new TaggedNonePrivNode($"dev_b{i}", Pins[pinIdx++], TaggedNonePrivNode.DriverB);
        }
    }
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 32 * 1024) };
}

sealed class SwappedNonePrivDerivedBoard : BoardDefinition
{
    public override string Name => "swapped-none-priv-derived";
    public override IChip Chip => SwappedNonePrivBoard.H723;
    public override IClockPlan Clock => SwappedNonePrivBoard.Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new TaggedNonePrivNode("dev_a0", SwappedNonePrivBoard.H723.PA0, TaggedNonePrivNode.DriverA),
        new TaggedNonePrivNode("dev_b0", SwappedNonePrivBoard.H723.PA1, TaggedNonePrivNode.DriverB)
    ];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 32 * 1024) };
}

sealed class ArenaCapStringNode(string name, string payload) : IDeviceNode
{
    public static readonly CStruct HwSchema = new(
        new CType("struct fake_arena_str_cfg", "<arch/chip/stm32h7_gpio.h>"),
        [new CField("tag", new CStr("ok"))]);

    public static readonly DriverRef DriverDef = new(
        Symbol: "fake_arena_str_driver",
        Compatible: "test,fake-arena-str",
        Header: "<arch/chip/stm32h7_gpio.h>",
        ConfigSymbol: "STM32H7_UART",
        Family: NoneFamily.Ref,
        ConfigSchema: HwSchema);

    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => NoneFamily.Ref;
    public DriverRef Driver => DriverDef;
    public SourceRef Source => new("board.cs", name);
    public InitLevel Level => InitLevel.Bus;
    public IEnumerable<ResourceUse> Resources => [];
    public CValue FamilyConfig => CNull.Value;
    public CValue HwConfig => new CStruct(HwSchema.Type, [new CField("tag", new CStr(payload))]);
    public IEnumerable<StorageRequest> Storage => [];
    public void Validate(ValidationContext ctx) { }
}

sealed class ArenaCapTestMainBoard : BoardDefinition
{
    public override string Name => "arena-cap-main";
    public override IChip Chip => SwappedNonePrivBoard.H723;
    public override IClockPlan Clock => SwappedNonePrivBoard.Clk;
    public override IEnumerable<IDeviceNode> Devices => [new ArenaCapStringNode("n0", "short")];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 32 * 1024) };
}

sealed class ArenaCapTestOverflowDerivedBoard : DerivedBoard<ArenaCapTestMainBoard>
{
    public override string Name => "arena-cap-overflow-derived";
    public override IEnumerable<IDeviceNode> Devices => [new ArenaCapStringNode("n0", new string('A', 4096))];
}

sealed class MainDtbStemBoard : BoardDefinition
{
    public override string Name => "dtb_stem_main";
    public override IChip Chip => SwappedNonePrivBoard.H723;
    public override IClockPlan Clock => SwappedNonePrivBoard.Clk;
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

sealed class CollidingDerivedDtbStemBoard : DerivedBoard<MainDtbStemBoard>
{
    public override string Name => "DTB/STEM/MAIN";
    public override IEnumerable<IDeviceNode> Devices => [];
}

sealed class RamOnlyPlusWindowChip : IChip
{
    public string Name => "RAMONLY_CHIP";
    public string Family => "ramonly";
    public string Architecture => "arm";
    public string Cpu => "cortex-m7";
    public string Isa => "armv7e-m";
    public string Package => "BGA+25";
    public string CpuFlags => "-mcpu=cortex-m7 -mthumb";
    public IReadOnlyDictionary<string, string> Identity { get; } = new Dictionary<string, string>(StringComparer.Ordinal)
    {
        ["chip_id"] = "ramonly",
        ["nuttx_part"] = "RAMONLY",
        ["arch_family"] = "armv7-m",
        ["ram_base"] = "0x24000000",
        ["ram_bytes"] = "262144"
    };
    public IReadOnlyList<MemoryWindow> MemoryWindows { get; } =
    [
        new MemoryWindow("SRAM+0", 0x24000000UL, 0x24000000UL, 256UL * 1024UL, 0x03UL, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32)
    ];
    public IReadOnlyList<IProviderNode> Providers => [];
}

sealed record RamOnlyClockPlan : IClockPlan
{
    public ulong SystemClockHz => 400_000_000UL;
    public CValue Config => new CInt(SystemClockHz, CIntKind.U32);
    public void Validate(ValidationContext ctx, IChip chip) { }
}

sealed class RamOnlyPlusWindowBoard : BoardDefinition
{
    public override string Name => "ram-only-plus";
    public override IChip Chip { get; } = new RamOnlyPlusWindowChip();
    public override IClockPlan Clock { get; } = new RamOnlyClockPlan();
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware { get; } = new() { Dtb = DtbPartition.Flash(0x24030000UL, 64 * 1024) };
}

sealed class FakeGenerateWorkspaceSession(string workspaceDir) : CSConfig.Hosting.IWorkspaceSession
{
    public string WorkspaceDirectory => workspaceDir;
    public string SourceRoot => workspaceDir;
    public string Profile => "ics-stm32h723zg:nsh";
    public string UserConfigFile => Path.Combine(workspaceDir, "user.csconfig");
    public string? SnapshotFile => null;
    public string? BaselineFile => null;
    public string HeaderFile => Path.Combine(workspaceDir, "config.h");
    public string? ResolvedConfigFile => Path.Combine(workspaceDir, ".config");
    public string? HardwareMetadataFile => null;
    public string GeneratedOutputDirectory => PlatformArtifacts.OutputDirectory(workspaceDir);
    public string SourceSummary => "test";
    public bool HasHardware => true;
    public CSConfig.Runtime.ProjectIdentity? Project => null;
    public string? ResolveSource(string key) => null;
    public void RequireRegisteredProject() => throw new NotSupportedException();
    public IDisposable LockPublication() => ConfigWorkspace.LockPublication(workspaceDir);
    public CSConfig.Runtime.ConvertedConfig LoadModel(out IReadOnlyList<string> warnings, string? userFile = null, bool loadDefaultUserFile = true) =>
        throw new NotSupportedException();
    public void SaveUserConfig(CSConfig.Runtime.ConvertedConfig model, string? path = null) => throw new NotSupportedException();
    public void SaveBaseline(CSConfig.Runtime.ConvertedConfig model, string? path = null) => throw new NotSupportedException();
}

sealed class FakePublishWorkspaceSession(string workspaceDir) : CSConfig.Hosting.IWorkspaceSession
{
    public string WorkspaceDirectory => workspaceDir;
    public string SourceRoot => workspaceDir;
    public string Profile => "macro1:test";
    public string UserConfigFile => Path.Combine(workspaceDir, "product.csconfig");
    public string? SnapshotFile => Path.Combine(workspaceDir, CSConfig.Runtime.ConvertedConfig.DiagnosticSnapshotFileName);
    public string? BaselineFile => null;
    public string HeaderFile => Path.Combine(workspaceDir, "config.h");
    public string? ResolvedConfigFile => Path.Combine(workspaceDir, ".config");
    public string? HardwareMetadataFile => null;
    public string GeneratedOutputDirectory => PlatformArtifacts.OutputDirectory(workspaceDir);
    public string SourceSummary => "macro1";
    public bool HasHardware => false;
    public CSConfig.Runtime.ProjectIdentity? Project => null;
    public string? ResolveSource(string key) => null;
    public void RequireRegisteredProject() => throw new NotSupportedException();
    public IDisposable LockPublication() => ConfigWorkspace.LockPublication(workspaceDir);
    public CSConfig.Runtime.ConvertedConfig LoadModel(out IReadOnlyList<string> warnings, string? userFile = null, bool loadDefaultUserFile = true) =>
        throw new NotSupportedException();
    public void SaveUserConfig(CSConfig.Runtime.ConvertedConfig model, string? path = null) => throw new NotSupportedException();
    public void SaveBaseline(CSConfig.Runtime.ConvertedConfig model, string? path = null) => throw new NotSupportedException();
}

sealed class FailingExporterHostAdapter(CSConfig.Hosting.IHostAdapter inner) : CSConfig.Hosting.IHostAdapter
{
    public CSConfig.Hosting.HostMetadata Metadata => inner.Metadata;
    public CSConfig.Hosting.IWorkspaceService Workspace => inner.Workspace;
    public CSConfig.Hosting.IHardwareLoader Hardware => inner.Hardware;
    public CSConfig.Hosting.IConfigExporter ConfigExporter { get; } = new ThrowingExporter(inner.ConfigExporter);
    public CSConfig.Hosting.IFirmwareGenerator FirmwareGenerator => inner.FirmwareGenerator;
    public CSConfig.Hosting.ISourceOriginMapper SourceOrigins => inner.SourceOrigins;

    sealed class ThrowingExporter(CSConfig.Hosting.IConfigExporter innerExporter) : CSConfig.Hosting.IConfigExporter
    {
        public CSConfig.Config.ISymbolFormat SymbolFormat => innerExporter.SymbolFormat;
        public IReadOnlySet<string> BaselineExcludedSymbols => innerExporter.BaselineExcludedSymbols;
        public void Export(CSConfig.Runtime.ConvertedConfig model, CSConfig.Hosting.ConfigExportOptions options)
        {
            File.WriteAllText(options.HeaderPath, "partial");
            throw new IOException("Simulated header export failure.");
        }
        public CSConfig.Config.LoadedBaseline ReadBaseline(string baselinePath) => innerExporter.ReadBaseline(baselinePath);
    }
}
