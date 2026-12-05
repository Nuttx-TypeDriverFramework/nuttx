#:project ../Config/CSConfig.Config.csproj
#:project ../Hardware/CSConfig.Hardware.csproj
#:project ../Hosting/CSConfig.Hosting.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:project ../../../../modules/ST/soc/stm32/h7/host/Stm32H7Host.csproj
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
string baseDefconfig = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "configs", "nsh", "defconfig");
var h723 = STM32H723ZGT6.Chip;

// 1. Positive: Real ICS V1.3 board (ADC3 internal channels + TIM6_TRGO 20 kHz ADC1 stream) & derived board_b fingerprint
{
    var profile = BoardTreeLoader.Load(boardManifest, socManifest);
    var temp = Directory.CreateTempSubdirectory("csconfig-adc-v13-");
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

        Check(fwC.Contains(".pll2_p = 8u", StringComparison.Ordinal) &&
              fwC.Contains(".adc_source = STM32H7_ADC_CLK_PLL2P", StringComparison.Ordinal),
            "V1.3 g_stm32h7_clock_config must emit pll2_p=8u (50 MHz kernel -> 25 MHz f_ADC) and adc_source=STM32H7_ADC_CLK_PLL2P.");

        var devicesNode = mainDoc.RootElement.GetProperty("root").GetProperty("nodes").GetProperty("devices");
        Check(devicesNode.GetProperty("properties").GetProperty("count").GetProperty("value").GetUInt32() == 33u,
            "V1.3 board must decode 33 devices (incl. ADC/ADC_STREAM, dual FDCAN, eth0/phy0, ospi0).");

        var nodes = devicesNode.GetProperty("nodes");

        // Verify adc3 controller
        var adc3 = nodes.GetProperty("adc3");
        var adc3Props = adc3.GetProperty("properties");
        var adc3Hw = adc3.GetProperty("nodes").GetProperty("hw-config").GetProperty("properties");
        uint adc3Phandle = adc3Props.GetProperty("phandle").GetProperty("value").GetUInt32();
        Check(adc3Props.GetProperty("compatible").GetProperty("value").GetString() == "st,stm32h7-adc" &&
              adc3Props.GetProperty("family").GetProperty("value").GetString() == "none" &&
              adc3Props.GetProperty("init-level").GetProperty("value").GetUInt32() == (uint)InitLevel.Bus &&
              adc3Hw.GetProperty("instance_number").GetProperty("value").GetUInt32() == 3u &&
              adc3Hw.GetProperty("vref_uv").GetProperty("value").GetUInt32() == 3_300_000u &&
              adc3Hw.GetProperty("resolution_bits").GetProperty("value").GetUInt32() == 12u &&
              adc3Hw.GetProperty("transport_mode").GetProperty("value").GetUInt32() == 2u &&
              adc3Hw.GetProperty("is_adc3_v90").GetProperty("value").GetUInt32() == 1u,
            "V1.3 adc3 controller DTB encoding mismatch.");

        // Verify 3 internal channels on adc3
        foreach (var (chName, intKind, chNum, smpIdx) in new (string, uint, uint, uint)[]
        {
            ("ain_vrefint", 1u, 18u, 6u),
            ("ain_chip_temp", 2u, 17u, 7u),
            ("ain_vbat_div4", 3u, 16u, 7u)
        })
        {
            var c = nodes.GetProperty(chName);
            var cProps = c.GetProperty("properties");
            var cFam = c.GetProperty("nodes").GetProperty("family-config").GetProperty("properties");
            var cHw = c.GetProperty("nodes").GetProperty("hw-config");
            var cHwProps = cHw.GetProperty("properties");
            var cElem0 = cHw.GetProperty("nodes").GetProperty("channels").GetProperty("nodes")
                .GetProperty("item-0").GetProperty("properties");
            Check(cProps.GetProperty("compatible").GetProperty("value").GetString() == "st,stm32h7-adc-ch" &&
                  cProps.GetProperty("family").GetProperty("value").GetString() == "adc" &&
                  cProps.GetProperty("init-level").GetProperty("value").GetUInt32() == (uint)InitLevel.External &&
                  cProps.GetProperty("parent").GetProperty("value").GetUInt32() == adc3Phandle &&
                  cFam.GetProperty("resolution_bits").GetProperty("value").GetUInt32() == 12u &&
                  cFam.GetProperty("group_channel_count").GetProperty("value").GetUInt32() == 1u &&
                  cFam.GetProperty("input_mode").GetProperty("value").GetUInt32() == 0u &&
                  cFam.GetProperty("internal_kind").GetProperty("value").GetUInt32() == intKind &&
                  cFam.GetProperty("full_scale_code").GetProperty("value").GetUInt32() == 4095u &&
                  cFam.GetProperty("vref_uv").GetProperty("value").GetUInt32() == 3_300_000u &&
                  cHwProps.GetProperty("parent_adc").GetProperty("value").GetUInt32() == adc3Phandle &&
                  cHwProps.GetProperty("channel_count").GetProperty("value").GetUInt32() == 1u &&
                  cElem0.GetProperty("channel_number").GetProperty("value").GetUInt32() == chNum &&
                  cElem0.GetProperty("sample_time_idx").GetProperty("value").GetUInt32() == smpIdx &&
                  cElem0.GetProperty("internal_kind").GetProperty("value").GetUInt32() == intKind &&
                  cElem0.GetProperty("differential").GetProperty("value").GetUInt32() == 0u,
                $"V1.3 ADC internal channel '{chName}' DTB encoding mismatch.");
        }

        // Verify tim6 trigger timer (20 kHz @ 275 MHz -> PSC=0, ARR=13749)
        var tim6 = nodes.GetProperty("tim6");
        uint tim6Phandle = tim6.GetProperty("properties").GetProperty("phandle").GetProperty("value").GetUInt32();
        var tim6Hw = tim6.GetProperty("nodes").GetProperty("hw-config").GetProperty("properties");
        Check(tim6Hw.GetProperty("instance_number").GetProperty("value").GetUInt32() == 6u &&
              tim6Hw.GetProperty("initial_psc").GetProperty("value").GetUInt32() == 0u &&
              tim6Hw.GetProperty("initial_arr").GetProperty("value").GetUInt32() == 13_749u &&
              tim6Hw.GetProperty("trgo_update").GetProperty("value").GetUInt32() == 1u,
            "V1.3 tim6 TRGO trigger DTB encoding mismatch.");

        // Verify adc1_wave stream
        var wave = nodes.GetProperty("adc1_wave");
        var waveProps = wave.GetProperty("properties");
        var waveFam = wave.GetProperty("nodes").GetProperty("family-config").GetProperty("properties");
        var waveHw = wave.GetProperty("nodes").GetProperty("hw-config");
        var waveHwProps = waveHw.GetProperty("properties");
        var waveChs = waveHw.GetProperty("nodes").GetProperty("channels").GetProperty("nodes");
        Check(waveProps.GetProperty("compatible").GetProperty("value").GetString() == "st,stm32h7-adc-stream" &&
              waveProps.GetProperty("family").GetProperty("value").GetString() == "adc_stream" &&
              waveProps.GetProperty("init-level").GetProperty("value").GetUInt32() == (uint)InitLevel.Bus &&
              waveFam.GetProperty("resolution_bits").GetProperty("value").GetUInt32() == 16u &&
              waveFam.GetProperty("channel_count").GetProperty("value").GetUInt32() == 2u &&
              waveFam.GetProperty("input_mode").GetProperty("value").GetUInt32() == 0u &&
              waveFam.GetProperty("full_scale_code").GetProperty("value").GetUInt32() == 65535u &&
              waveFam.GetProperty("vref_uv").GetProperty("value").GetUInt32() == 3_300_000u &&
              waveFam.GetProperty("actual_sample_hz").GetProperty("value").GetUInt32() == 20_000u &&
              waveFam.GetProperty("ring_frames").GetProperty("value").GetUInt32() == 256u &&
              waveHwProps.GetProperty("instance_number").GetProperty("value").GetUInt32() == 1u &&
              waveHwProps.GetProperty("trigger_tim").GetProperty("value").GetUInt32() == tim6Phandle &&
              waveHwProps.GetProperty("extsel").GetProperty("value").GetUInt32() == 0x000005A0u &&
              waveHwProps.GetProperty("ring_bytes").GetProperty("value").GetUInt32() == 1024u &&
              waveHwProps.GetProperty("channel_count").GetProperty("value").GetUInt32() == 2u &&
              waveHwProps.GetProperty("resolution_bits").GetProperty("value").GetUInt32() == 16u &&
              waveHwProps.GetProperty("is_adc3_v90").GetProperty("value").GetUInt32() == 0u &&
              waveChs.GetProperty("item-0").GetProperty("properties").GetProperty("channel_number").GetProperty("value").GetUInt32() == 3u &&
              waveChs.GetProperty("item-0").GetProperty("properties").GetProperty("sample_time_idx").GetProperty("value").GetUInt32() == 2u &&
              waveChs.GetProperty("item-1").GetProperty("properties").GetProperty("channel_number").GetProperty("value").GetUInt32() == 5u &&
              waveChs.GetProperty("item-1").GetProperty("properties").GetProperty("sample_time_idx").GetProperty("value").GetUInt32() == 2u,
            "V1.3 adc1_wave stream DTB encoding mismatch.");

        // Verify typed_firmware.c storage pools & descriptors
        Check(fwC.Contains("g_os_adc_devs[3u]", StringComparison.Ordinal) &&
              fwC.Contains("g_os_adc_stream_devs[1u]", StringComparison.Ordinal) &&
              fwC.Contains("g_os_adc_stream_ring_pool[1024u]", StringComparison.Ordinal) &&
              fwC.Contains("OS_FAMILY_ADC", StringComparison.Ordinal) &&
              fwC.Contains("OS_FAMILY_ADC_STREAM", StringComparison.Ordinal) &&
              fwC.Contains("stm32h7_adc_driver", StringComparison.Ordinal) &&
              fwC.Contains("stm32h7_adc_ch_driver", StringComparison.Ordinal) &&
              fwC.Contains("stm32h7_adc_stream_driver", StringComparison.Ordinal) &&
              fwC.Contains("ADC3_BASE", StringComparison.Ordinal) &&
              fwC.Contains("ADC1_BASE", StringComparison.Ordinal) &&
              fwC.Contains("ADC_EXTERNALTRIG_T6_TRGO", StringComparison.Ordinal),
            "typed_firmware.c missing ADC / ADC_STREAM pools or symbols.");

        foreach (string macro in new[] { "OS_ALIAS_VREFINT", "OS_ALIAS_CHIP_TEMP", "OS_ALIAS_VBAT_DIV4", "OS_ALIAS_WAVE_IN" })
            Check(devH.Contains(macro, StringComparison.Ordinal), $"devices.h missing {macro}.");

        var cfg = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", profile, defconfig: baseDefconfig);
        Check(cfg.Find("OS_ADC").Value == "y" && !cfg.Find("OS_ADC").Editable &&
              cfg.Find("OS_ADC_STREAM").Value == "y" && !cfg.Find("OS_ADC_STREAM").Editable &&
              cfg.Find("STM32H7_ADC").Value == "y" && !cfg.Find("STM32H7_ADC").Editable &&
              cfg.Find("STM32H7_ADC_CH").Value == "y" && !cfg.Find("STM32H7_ADC_CH").Editable &&
              cfg.Find("STM32H7_ADC_STREAM").Value == "y" && !cfg.Find("STM32H7_ADC_STREAM").Editable &&
              cfg.Find("TESTING_TYPED_ADC_TEST").Value == "y",
            "V1.3 CSConfig must derive read-only OS_ADC/OS_ADC_STREAM/STM32H7_ADC* and TESTING_TYPED_ADC_TEST=y.");

        Console.WriteLine($"[INFO] V1.3 28-device board.dtb = {mainDtb.Length} B, board_b.dtb = {boardBDtb.Length} B.");
    }
    finally
    {
        temp.Delete(true);
    }
}

// 2. Positive: Differential channel (PB1/PB0 -> ADC1_INP5/INN5) + PC2_C analog switch OPEN + Group scan
{
    var clk = CreateH723AdcClockPlan();
    var adc1 = Stm32H7Adc.Create("adc1", h723, clk, h723.ADC1, AdcResolution.Bits16, AdcVref.External(3300), TransportMode.Irq);
    var adc3 = Stm32H7Adc.Create("adc3", h723, clk, h723.ADC3, AdcResolution.Bits12, AdcVref.External(3300), TransportMode.Poll);
    var diffCh = Stm32H7AdcChannel.Differential("ain_diff", adc1, posPin: h723.PB1, negPin: h723.PB0, minSampleNs: 300);
    var swCh = Stm32H7AdcChannel.SingleEnded("ain_pc2c", adc3, pin: h723.PC2_C, minSampleNs: 500);
    var grpCh = Stm32H7AdcChannel.Group("ain_grp", adc1,
    [
        AdcChannelSpec.SingleEnded(h723.PA6, minSampleNs: 300),
        AdcChannelSpec.SingleEnded(h723.PC4, minSampleNs: 300)
    ]);

    var profile = HardwareProfile.From(new CustomAdcBoard(clk, [adc1, adc3, diffCh, swCh, grpCh]));
    profile.Validate();

    var fp = FirmwareFingerprintEmitter.ComputeBytes(profile);
    var dtb = PlatformDtbWriter.Write(profile.MainPlatform, fp);
    using var doc = JsonDocument.Parse(FdtDecoder.DecodeToJson(dtb));
    var nodes = doc.RootElement.GetProperty("root").GetProperty("nodes").GetProperty("devices").GetProperty("nodes");

    var diffFam = nodes.GetProperty("ain_diff").GetProperty("nodes").GetProperty("family-config").GetProperty("properties");
    var diffCh0 = nodes.GetProperty("ain_diff").GetProperty("nodes").GetProperty("hw-config")
        .GetProperty("nodes").GetProperty("channels").GetProperty("nodes").GetProperty("item-0").GetProperty("properties");
    Check(diffFam.GetProperty("input_mode").GetProperty("value").GetUInt32() == 1u &&
          diffCh0.GetProperty("channel_number").GetProperty("value").GetUInt32() == 5u &&
          diffCh0.GetProperty("differential").GetProperty("value").GetUInt32() == 1u,
        "Differential PB1/PB0 must encode input_mode=1, channel_number=5, differential=1.");

    // Verify PC2_C analog pin spec enforces Stm32H7GpioPinMode.Analog and analog_switch=0 (OPEN!)
    var swRes = nodes.GetProperty("ain_pc2c").GetProperty("nodes").GetProperty("resources").GetProperty("nodes");
    uint pinSpec0 = swRes.GetProperty("item-0").GetProperty("nodes").GetProperty("config")
        .GetProperty("properties").GetProperty("pins").GetProperty("value").GetUInt32();
    Check(Stm32H7PinSpec.Mode(pinSpec0) == Stm32H7GpioPinMode.Analog &&
          !Stm32H7PinSpec.AnalogSwitch(pinSpec0),
        "PC2_C ADC analog input must enforce Stm32H7GpioPinMode.Analog and analog_switch=0 (OPEN).");
}

// 3. Negative: ADC3 16-bit resolution rejected -> OSCFG_VALUE_RANGE
{
    var clk = CreateH723AdcClockPlan();
    ExpectProfileError("ADC3 16-bit resolution", new CustomAdcBoard(clk,
    [
        Stm32H7Adc.Create("bad_adc3_16b", h723, clk, h723.ADC3, resolution: AdcResolution.Bits16)
    ]), "OSCFG_VALUE_RANGE");
}

// 4. Negative: ADC1 internal channel rejected -> OSCFG_TOPOLOGY
{
    var clk = CreateH723AdcClockPlan();
    var adc1 = Stm32H7Adc.Create("adc1", h723, clk, h723.ADC1, resolution: AdcResolution.Bits16);
    ExpectProfileError("ADC1 VrefInt internal channel", new CustomAdcBoard(clk,
    [
        adc1,
        Stm32H7AdcChannel.Internal("bad_vref", adc1, AdcInternalInput.VrefInt, minSampleNs: 5_000)
    ]), "OSCFG_TOPOLOGY");
}

// 5. Negative & Positive: ADC3 + DMA1 rejected with OSCFG_DMA_DOMAIN; ADC3 + BDMA.Channel0 passes
{
    var clk = CreateH723AdcClockPlan();
    ExpectProfileError("ADC3 on-demand with wrong DMA1 stream", new CustomAdcBoard(clk,
    [
        Stm32H7Adc.Create("bad_adc3_dma", h723, clk, h723.ADC3,
            resolution: AdcResolution.Bits12, transport: TransportMode.Dma, dma: h723.DMA1.Stream6)
    ]), "OSCFG_DMA_DOMAIN");

    var tim6 = Stm32H7Tim.CreateTrigger("tim6", h723, clk, h723.TIM6, sampleHz: 10_000);
    ExpectProfileError("ADC3 stream with wrong DMA1 stream", new CustomAdcBoard(clk,
    [
        tim6,
        Stm32H7AdcStream.Create("bad_adc3_stream", h723, clk, h723.ADC3,
            AdcResolution.Bits12, AdcVref.External(3300), AdcTrigger.TimTrgo(tim6),
            h723.DMA1.Stream6, ringFrames: 256, [AdcStreamChannel.SingleEnded(h723.PC2_C)])
    ]), "OSCFG_DMA_DOMAIN");

    var okAdc3Bdma = HardwareProfile.From(new CustomAdcBoard(clk,
    [
        Stm32H7Adc.Create("adc3_bdma", h723, clk, h723.ADC3,
            resolution: AdcResolution.Bits12, transport: TransportMode.Dma, dma: h723.BDMA.Channel0)
    ]));
    okAdc3Bdma.Validate();
}

// 6. Negative: Stm32H7Adc vs Stm32H7AdcStream on same ADC1 rejected -> OSCFG_RESOURCE_CONFLICT
{
    var clk = CreateH723AdcClockPlan();
    var tim6 = Stm32H7Tim.CreateTrigger("tim6", h723, clk, h723.TIM6, sampleHz: 20_000);
    ExpectProfileError("ADC1 on-demand + stream conflict", new CustomAdcBoard(clk,
    [
        tim6,
        Stm32H7Adc.Create("adc1_host", h723, clk, h723.ADC1, AdcResolution.Bits16),
        Stm32H7AdcStream.Create("adc1_stream", h723, clk, h723.ADC1,
            AdcResolution.Bits16, AdcVref.External(3300), AdcTrigger.TimTrgo(tim6),
            h723.DMA1.Stream6, ringFrames: 256, [AdcStreamChannel.SingleEnded(h723.PA6)])
    ]), "OSCFG_RESOURCE_CONFLICT");
}

// 7. Negative: Internal channel minSampleNs below datasheet minimum -> OSCFG_VALUE_RANGE
{
    var clk = CreateH723AdcClockPlan();
    var adc3 = Stm32H7Adc.Create("adc3", h723, clk, h723.ADC3, AdcResolution.Bits12);
    ExpectProfileError("VrefInt minSampleNs < 4300", new CustomAdcBoard(clk,
    [
        adc3,
        Stm32H7AdcChannel.Internal("short_vref", adc3, AdcInternalInput.VrefInt, minSampleNs: 2_000)
    ]), "OSCFG_VALUE_RANGE");

    ExpectProfileError("TempSensor minSampleNs < 9000", new CustomAdcBoard(clk,
    [
        adc3,
        Stm32H7AdcChannel.Internal("short_temp", adc3, AdcInternalInput.TempSensor, minSampleNs: 5_000)
    ]), "OSCFG_VALUE_RANGE");

    ExpectProfileError("VbatDiv4 minSampleNs < 9000", new CustomAdcBoard(clk,
    [
        adc3,
        Stm32H7AdcChannel.Internal("short_vbat", adc3, AdcInternalInput.VbatDiv4, minSampleNs: 8_000)
    ]), "OSCFG_VALUE_RANGE");
}

// 8. Negative: Non-32B half-ring aligned ringFrames & odd ringFrames rejected
{
    var clk = CreateH723AdcClockPlan();
    var tim6 = Stm32H7Tim.CreateTrigger("tim6", h723, clk, h723.TIM6, sampleHz: 20_000);
    // 10 frames * 1 ch * 2B = 20B -> half-ring = 10B (not 32B aligned!) -> OSCFG_DMA_DOMAIN
    ExpectProfileError("Unaligned half-ring 10 frames x 1ch", new CustomAdcBoard(clk,
    [
        tim6,
        Stm32H7AdcStream.Create("unaligned_ring", h723, clk, h723.ADC1,
            AdcResolution.Bits16, AdcVref.External(3300), AdcTrigger.TimTrgo(tim6),
            h723.DMA1.Stream6, ringFrames: 10, [AdcStreamChannel.SingleEnded(h723.PA6)])
    ]), "OSCFG_DMA_DOMAIN");

    // Odd ringFrames = 33 -> OSCFG_VALUE_RANGE
    ExpectProfileError("Odd ringFrames 33", new CustomAdcBoard(clk,
    [
        tim6,
        Stm32H7AdcStream.Create("odd_ring", h723, clk, h723.ADC1,
            AdcResolution.Bits16, AdcVref.External(3300), AdcTrigger.TimTrgo(tim6),
            h723.DMA1.Stream6, ringFrames: 33, [AdcStreamChannel.SingleEnded(h723.PA6)])
    ]), "OSCFG_VALUE_RANGE");
}

// 9. Negative: Sample rate exceeding f_ADC throughput budget -> OSCFG_VALUE_RANGE
{
    var clk = CreateH723AdcClockPlan(); // f_ADC = 25 MHz
    // 2 channels @ 16-bit (8.5 conv + 8.5 smp = 17 cyc/ch -> 34 cyc/frame)
    // At 1,000,000 Hz -> 34 Mcycles/s > 25 MHz f_ADC!
    var tim6Fast = Stm32H7Tim.CreateTrigger("tim6_fast", h723, clk, h723.TIM6, sampleHz: 1_000_000);
    ExpectProfileError("Stream throughput exceeds f_ADC", new CustomAdcBoard(clk,
    [
        tim6Fast,
        Stm32H7AdcStream.Create("overclocked_stream", h723, clk, h723.ADC1,
            AdcResolution.Bits16, AdcVref.External(3300), AdcTrigger.TimTrgo(tim6Fast),
            h723.DMA1.Stream6, ringFrames: 256,
            [
                AdcStreamChannel.SingleEnded(h723.PA6, minSampleNs: 300),
                AdcStreamChannel.SingleEnded(h723.PB1, minSampleNs: 300)
            ])
    ]), "OSCFG_VALUE_RANGE");
}

// 10. Negative: Illegal TIM trigger source (TIM7 lacks EXTSEL; TIM3 PWM host is not CreateTrigger) -> OSCFG_TOPOLOGY
{
    var clk = CreateH723AdcClockPlan();
    var tim7 = Stm32H7Tim.CreateTrigger("tim7", h723, clk, h723.TIM7, sampleHz: 20_000);
    ExpectProfileError("TIM7 has no ADC EXTSEL route", new CustomAdcBoard(clk,
    [
        tim7,
        Stm32H7AdcStream.Create("bad_tim7_stream", h723, clk, h723.ADC1,
            AdcResolution.Bits16, AdcVref.External(3300), AdcTrigger.TimTrgo(tim7),
            h723.DMA1.Stream6, ringFrames: 256, [AdcStreamChannel.SingleEnded(h723.PA6)])
    ]), "OSCFG_TOPOLOGY");

    var tim3Pwm = Stm32H7Tim.Create("tim3_pwm", h723, clk, h723.TIM3, PwmFamily.FreqHz(20_000));
    ExpectProfileError("Non-TRGO TIM3 PWM host used as ADC trigger", new CustomAdcBoard(clk,
    [
        tim3Pwm,
        Stm32H7AdcStream.Create("bad_tim3_stream", h723, clk, h723.ADC1,
            AdcResolution.Bits16, AdcVref.External(3300), AdcTrigger.TimTrgo(tim3Pwm),
            h723.DMA1.Stream6, ringFrames: 256, [AdcStreamChannel.SingleEnded(h723.PA6)])
    ]), "OSCFG_TOPOLOGY");
}

// 11. Negative: ADC clock plan errors (AdcSource=None or kernel > 100 MHz) -> OSCFG_CLOCK_CONFLICT
{
    var noAdcClk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });
    ExpectProfileError("ADC node with AdcSource=None", new CustomAdcBoard(noAdcClk,
    [
        Stm32H7Adc.Create("adc3_noclk", h723, noAdcClk, h723.ADC3, AdcResolution.Bits12)
    ]), "OSCFG_CLOCK_CONFLICT");

    var tooFastAdcClk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        Pll2M = 4, Pll2N = 200, Pll2P = 2, // 200 MHz > 100 MHz max ADC kernel!
        AdcSource = AdcClockSource.Pll2P,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });
    ExpectProfileError("ADC kernel clock 200 MHz > 100 MHz", new CustomAdcBoard(tooFastAdcClk,
    [
        Stm32H7Adc.Create("adc3_fastclk", h723, tooFastAdcClk, h723.ADC3, AdcResolution.Bits12)
    ]), "OSCFG_CLOCK_CONFLICT");
}

// 12. Positive: Firmware.AlsoSupport(Stm32H7Adc + Stm32H7AdcChannel + Stm32H7AdcStream) CSConfig derivation
{
    var mainReserved = new ReservedAdcMainBoard();
    var derivedAdc = new DerivedReservedAdcBoard();
    var prof = HardwareProfile.From(mainReserved, [(derivedAdc, "derived/adc_reserved.cs")], mainSourceFile: "devicetree/board.cs");
    prof.Validate();

    var cfg = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", prof, defconfig: baseDefconfig);
    Check(cfg.Find("STM32H7_ADC").Value == "y" &&
          cfg.Find("OS_ADC").Value == "y" &&
          cfg.Find("STM32H7_ADC_CH").Value == "y" &&
          cfg.Find("OS_ADC_STREAM").Value == "y" &&
          cfg.Find("STM32H7_ADC_STREAM").Value == "y" &&
          cfg.Find("OS_DMA").Value == "y",
        "Reserved ADC + ADC_STREAM via AlsoSupport must derive OS_ADC, OS_ADC_STREAM, STM32H7_ADC*, and OS_DMA=y.");
}

Console.WriteLine("AdcFamilyChecks passed.");

static Stm32H7ClockPlanAdapter CreateH723AdcClockPlan() => Stm32H7Clock.From(new H723ClockPlan
{
    HseCrystalHz = 8_000_000,
    Pll1Source = Pll1ClockSource.HseCrystal,
    Pll1M = 4, Pll1N = 275, Pll1P = 1,
    Pll2M = 4, Pll2N = 200, Pll2P = 8, // 50 MHz kernel -> 25 MHz f_ADC
    AdcSource = AdcClockSource.Pll2P,
    SystemSource = SystemClockSource.Pll1P,
    CpuDivider = 1, AhbDivider = 2,
    Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
});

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

sealed class CustomAdcBoard(Stm32H7ClockPlanAdapter clock, IReadOnlyList<IDeviceNode> devices) : BoardDefinition
{
    public override string Name => "adc-test-board";
    public override IChip Chip => STM32H723ZGT6.Chip;
    public override IClockPlan Clock => clock;
    public override IEnumerable<IDeviceNode> Devices => devices;
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 32 * 1024) };
}

sealed class ReservedAdcMainBoard : BoardDefinition
{
    internal static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    internal static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        Pll2M = 4, Pll2N = 200, Pll2P = 8,
        AdcSource = AdcClockSource.Pll2P,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });

    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Stm32H7Uart.Create("uart0", H723, Clk, H723.USART1, H723.PA9, H723.PA10, UartFamily.Line(115200), UartRx.Raw())
    ];
    public override Aliases Aliases => new() { ["debug"] = "uart0" };
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 32 * 1024),
        AlsoSupport =
        [
            Stm32H7Tim.Support(1),
            Stm32H7Adc.Support(1),
            Stm32H7AdcChannel.Support(2),
            Stm32H7AdcStream.Support(1, ringBytes: 1024)
        ],
        OptionalAliases =
        [
            ("vrefint", AdcFamily.Ref),
            ("wave_in", AdcStreamFamily.Ref)
        ]
    };
}

sealed class DerivedReservedAdcBoard : DerivedBoard<ReservedAdcMainBoard>
{
    public override string Name => "adc-derived-reserved";
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var h7 = ReservedAdcMainBoard.H723;
            var clk = ReservedAdcMainBoard.Clk;
            var adc3 = Stm32H7Adc.Create("adc3", h7, clk, h7.ADC3, AdcResolution.Bits12);
            var tim6 = Stm32H7Tim.CreateTrigger("tim6", h7, clk, h7.TIM6, sampleHz: 20_000);
            return
            [
                Base.Device("uart0"),
                adc3,
                Stm32H7AdcChannel.Internal("ain_vrefint", adc3, AdcInternalInput.VrefInt, minSampleNs: 5_000),
                tim6,
                Stm32H7AdcStream.Create("adc1_wave", h7, clk, h7.ADC1,
                    AdcResolution.Bits16, AdcVref.External(3300), AdcTrigger.TimTrgo(tim6),
                    h7.DMA1.Stream6, ringFrames: 256,
                    [
                        AdcStreamChannel.SingleEnded(h7.PA6, minSampleNs: 300),
                        AdcStreamChannel.SingleEnded(h7.PB1, minSampleNs: 300)
                    ])
            ];
        }
    }

    public override Aliases Aliases => new()
    {
        ["debug"] = "uart0",
        ["vrefint"] = "ain_vrefint",
        ["wave_in"] = "adc1_wave"
    };
}
