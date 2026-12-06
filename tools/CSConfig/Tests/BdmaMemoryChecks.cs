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
var h723 = STM32H723ZGT6.Chip;

// 1. STM32H723 pure MemoryWindows (no DmaAllocatable, no MemoryHeaps) + PlatformDmaBudgets
{
    var windows = h723.MemoryWindows;
    Check(windows.All(w => w.Name is not ("D2_SRAM1" or "D2_SRAM2")),
        "Legacy split D2_SRAM1/D2_SRAM2 windows must be merged into contiguous 32 KB D2_SRAM.");

    var d2 = windows.Single(w => w.Name == "D2_SRAM");
    Check(d2.CpuBase == 0x3000_0000UL &&
          d2.DmaBase == 0x3000_0000UL &&
          d2.Size == 32UL * 1024UL &&
          d2.Access == MemoryAccess.ReadWrite &&
          (d2.MasterMask & (1UL << (int)PartSelection.EthDmaMasterId)) != 0UL &&
          (d2.MasterMask & (1UL << (int)PartSelection.Dma1MasterId)) != 0UL &&
          (d2.MasterMask & (1UL << (int)PartSelection.Dma2MasterId)) != 0UL &&
          (d2.MasterMask & (1UL << (int)PartSelection.MdmaMasterId)) != 0UL &&
          (d2.MasterMask & (1UL << (int)PartSelection.BdmaMasterId)) == 0UL,
        "D2_SRAM window must be 32 KB at 0x30000000 with pure MemoryAccess.ReadWrite and ETH/DMA1/DMA2/MDMA masters.");

    var d3 = windows.Single(w => w.Name == "D3_SRAM4");
    Check(d3.CpuBase == 0x3800_0000UL &&
          d3.DmaBase == 0x3800_0000UL &&
          d3.Size == 16UL * 1024UL &&
          d3.Access == MemoryAccess.ReadWrite &&
          (d3.MasterMask & (1UL << (int)PartSelection.BdmaMasterId)) != 0UL &&
          (d3.MasterMask & (1UL << (int)PartSelection.MdmaMasterId)) != 0UL,
        "D3_SRAM4 window must be 16 KB at 0x38000000 with pure MemoryAccess.ReadWrite and BDMA/MDMA masters.");

    var axi = windows.Single(w => w.Name == "AXI_SRAM");
    Check(axi.Access == MemoryAccess.ReadWrite,
        "AXI_SRAM must remain pure MemoryAccess.ReadWrite.");

    Check(h723.PlatformDmaBudgets.Count == 1 &&
          h723.PlatformDmaBudgets[0].MasterId == PartSelection.BdmaMasterId &&
          h723.PlatformDmaBudgets[0].Bytes == 2048u &&
          h723.PlatformDmaBudgets[0].AlignBytes == 32u,
        "STM32H723 PlatformDmaBudgets must reserve 2048 B (32 B aligned) in D3_SRAM4 for BDMA dynamic bounce.");
}

// 2. BDMA 8-channel model & DMAMUX2 routes (IRQs, MasterId, IsBdma, DMAMUX2 request numbers)
{
    Check(h723.BDMA.IsBdma &&
          h723.BDMA.MasterId == PartSelection.BdmaMasterId,
        "H723.BDMA must have IsBdma=true and MasterId=4.");

    ChipDmaStream[] channels =
    [
        h723.BDMA.Channel0, h723.BDMA.Channel1, h723.BDMA.Channel2, h723.BDMA.Channel3,
        h723.BDMA.Channel4, h723.BDMA.Channel5, h723.BDMA.Channel6, h723.BDMA.Channel7
    ];
    for (int i = 0; i < 8; i++)
    {
        Check(channels[i].Number == i &&
              channels[i].InterruptNumber == 129 + i &&
              channels[i].Controller.MasterId == PartSelection.BdmaMasterId &&
              channels[i].IsBdma,
            $"BDMA.Channel{i} metadata mismatch (expected IRQn={129 + i}, MasterId=4, IsBdma=true).");
    }

    Check(h723.SPI6.UsesBdma && h723.SPI6.RxDmaRequestNumber == 11 && h723.SPI6.TxDmaRequestNumber == 12 &&
          h723.SPI6.RxDmaRequestMacro == "BDMA_REQUEST_SPI6_RX" && h723.SPI6.TxDmaRequestMacro == "BDMA_REQUEST_SPI6_TX",
        "SPI6 DMAMUX2 request numbers must be RX=11, TX=12.");
    Check(h723.I2C4.UsesBdma && h723.I2C4.RxDmaRequestNumber == 13 && h723.I2C4.TxDmaRequestNumber == 14 &&
          h723.I2C4.RxDmaRequestMacro == "BDMA_REQUEST_I2C4_RX" && h723.I2C4.TxDmaRequestMacro == "BDMA_REQUEST_I2C4_TX",
        "I2C4 DMAMUX2 request numbers must be RX=13, TX=14.");
    Check(h723.ADC3.UsesBdma && h723.ADC3.DmaRequestNumber == 17 && h723.ADC3.DmaRequestMacro == "BDMA_REQUEST_ADC3",
        "ADC3 DMAMUX2 request number must be 17 (BDMA_REQUEST_ADC3).");
}

// 3. Real ICS V1.3 board: DTB & typed_firmware.c memory windows + adc3 BDMA Channel0 + derived fingerprint parity
{
    var profile = BoardTreeLoader.Load(boardManifest, socManifest);
    var temp = Directory.CreateTempSubdirectory("csconfig-bdma-v13-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string genDir = Path.Combine(temp.FullName, "generated", "typed");
        byte[] mainDtb = File.ReadAllBytes(Path.Combine(genDir, "board.dtb"));
        byte[] boardBDtb = File.ReadAllBytes(Path.Combine(genDir, "ics-stm32h723zg-b.dtb"));
        string fwC = File.ReadAllText(Path.Combine(genDir, "typed_firmware.c"));

        using var mainDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(mainDtb));
        using var boardBDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(boardBDtb));

        string mainFp = mainDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        string boardBFp = boardBDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        Check(mainFp == boardBFp, "V1.3 board.dtb and ics-stm32h723zg-b.dtb must share identical firmware-fingerprint.");

        var memNodes = mainDoc.RootElement.GetProperty("root").GetProperty("nodes")
            .GetProperty("memory-windows").GetProperty("nodes");
        var memByName = memNodes.EnumerateObject()
            .ToDictionary(
                p => p.Value.GetProperty("properties").GetProperty("name").GetProperty("value").GetString()!,
                p => p.Value.GetProperty("properties"),
                StringComparer.Ordinal);
        Check(!memByName.ContainsKey("D2_SRAM1") && !memByName.ContainsKey("D2_SRAM2"),
            "board.dtb must not contain legacy split D2_SRAM1/D2_SRAM2 windows.");

        var d2Props = memByName["D2_SRAM"];
        var d3Props = memByName["D3_SRAM4"];
        var axiProps = memByName["AXI_SRAM"];

        Check(d2Props.GetProperty("cpu-base").GetProperty("value").GetUInt64() == 0x3000_0000UL &&
              d2Props.GetProperty("size").GetProperty("value").GetUInt64() == 32UL * 1024UL &&
              d2Props.GetProperty("access").GetProperty("value").GetUInt32() == 3u,
            "board.dtb D2_SRAM must encode 32 KB @ 0x30000000 with pure access=3 (RW).");
        Check(d3Props.GetProperty("cpu-base").GetProperty("value").GetUInt64() == 0x3800_0000UL &&
              d3Props.GetProperty("size").GetProperty("value").GetUInt64() == 16UL * 1024UL &&
              d3Props.GetProperty("access").GetProperty("value").GetUInt32() == 3u,
            "board.dtb D3_SRAM4 must encode 16 KB @ 0x38000000 with pure access=3 (RW).");
        Check(axiProps.GetProperty("access").GetProperty("value").GetUInt32() == 3u,
            "board.dtb AXI_SRAM must encode access=3 (RW).");

        Check(!mainDoc.RootElement.GetProperty("root").GetProperty("nodes").TryGetProperty("memory-heaps", out _),
            "board.dtb must not emit deprecated /memory-heaps node.");

        // Verify onchip_heap_spec.json exact schema (krn_heap_range, all 6 onchip_windows, manual_heap_windows, board_budgets)
        using var heapSpecDoc = JsonDocument.Parse(File.ReadAllText(Path.Combine(genDir, "onchip_heap_spec.json")));
        var specRoot = heapSpecDoc.RootElement;
        Check(specRoot.GetProperty("version").GetUInt32() == 1u &&
              specRoot.GetProperty("krn_heap_range").GetProperty("cpu_base").GetUInt64() == 0x2400_0000UL &&
              specRoot.GetProperty("krn_heap_range").GetProperty("size").GetUInt64() == 320UL * 1024UL &&
              specRoot.GetProperty("manual_heap_windows").GetArrayLength() == 0,
            "onchip_heap_spec.json version/krn_heap_range/manual_heap_windows mismatch.");

        var specWins = specRoot.GetProperty("onchip_windows").EnumerateArray()
            .ToDictionary(w => w.GetProperty("name").GetString()!, w => w, StringComparer.Ordinal);
        Check(specWins.Count == 6 &&
              specWins.ContainsKey("FLASH") &&
              specWins.ContainsKey("ITCM") &&
              specWins.ContainsKey("DTCM") &&
              specWins.ContainsKey("AXI_SRAM") &&
              specWins["D2_SRAM"].GetProperty("cpu_base").GetUInt64() == 0x3000_0000UL &&
              specWins["D2_SRAM"].GetProperty("size").GetUInt64() == 32UL * 1024UL &&
              specWins["D2_SRAM"].GetProperty("access").GetUInt32() == 3u &&
              specWins["D2_SRAM"].GetProperty("cache_line_bytes").GetUInt32() == 32u &&
              specWins["D3_SRAM4"].GetProperty("cpu_base").GetUInt64() == 0x3800_0000UL &&
              specWins["D3_SRAM4"].GetProperty("size").GetUInt64() == 16UL * 1024UL &&
              !specWins.ContainsKey("FMC_SDRAM1") &&
              !specWins.ContainsKey("OCTOSPI1"),
            "onchip_heap_spec.json onchip_windows must list all 6 IChip.MemoryWindows and exclude external windows.");

        var specBoards = specRoot.GetProperty("board_budgets").EnumerateArray()
            .ToDictionary(b => b.GetProperty("board").GetString()!, b => b.GetProperty("budgets"), StringComparer.Ordinal);
        Check(specBoards.ContainsKey("ics-stm32h723zg") && specBoards.ContainsKey("ics-stm32h723zg-b"),
            "onchip_heap_spec.json board_budgets must include both main board and derived board.");
        var mainBudgets = specBoards["ics-stm32h723zg"].EnumerateArray().ToArray();
        Check(mainBudgets.Any(b => b.GetProperty("owner").GetString() == "eth0" &&
                                   b.GetProperty("master_id").GetUInt32() == PartSelection.EthDmaMasterId &&
                                   b.GetProperty("bytes").GetUInt32() == 18_816u &&
                                   b.GetProperty("align_bytes").GetUInt32() == 32u) &&
              mainBudgets.Any(b => b.GetProperty("owner").GetString() == h723.Name &&
                                   b.GetProperty("master_id").GetUInt32() == PartSelection.BdmaMasterId &&
                                   b.GetProperty("bytes").GetUInt32() == 2048u),
            "onchip_heap_spec.json main board budgets must include eth0 (18,816 B) and chip BDMA reserve (2,048 B).");

        Check(!fwC.Contains("OS_MEMORY_ACCESS_DMA_ALLOC", StringComparison.Ordinal) &&
              !fwC.Contains("g_os_memory_heaps", StringComparison.Ordinal) &&
              !fwC.Contains("OS_DMA_HEAP_FLAG_DEFERRED", StringComparison.Ordinal) &&
              fwC.Contains("#include <nuttx/typed/dma.h>", StringComparison.Ordinal) &&
              !fwC.Contains("#define OS_ONCHIP_HEAPS_ATTR", StringComparison.Ordinal) &&
              fwC.Contains("extern const os_generated_onchip_heap_table g_os_onchip_heaps;", StringComparison.Ordinal) &&
              fwC.Contains("typedef struct os_generated_onchip_heap_table", StringComparison.Ordinal) &&
              fwC.Contains("os_onchip_heap_table_header hdr;", StringComparison.Ordinal) &&
              fwC.Contains("os_onchip_heap_entry        entries[8u];", StringComparison.Ordinal) &&
              fwC.Contains("const os_generated_onchip_heap_table g_os_onchip_heaps OS_ONCHIP_HEAPS_ATTR", StringComparison.Ordinal) &&
              fwC.Contains(".capacity = 8u,", StringComparison.Ordinal) &&
              fwC.Contains(".onchip_heaps = &g_os_onchip_heaps.hdr,", StringComparison.Ordinal) &&
              fwC.Contains("OS_ONCHIP_HEAP_TABLE_MAGIC", StringComparison.Ordinal) &&
              fwC.Contains("BDMA_BASE", StringComparison.Ordinal) &&
              fwC.Contains("BDMA_Channel0_BASE", StringComparison.Ordinal) &&
              fwC.Contains("BDMA_Channel0_IRQn", StringComparison.Ordinal) &&
              fwC.Contains("BDMA_REQUEST_ADC3", StringComparison.Ordinal) &&
              !fwC.Contains("__attribute__((section", StringComparison.Ordinal),
            "typed_firmware.c must emit adaptive os_generated_onchip_heap_table g_os_onchip_heaps (capacity=8) + .onchip_heaps + BDMA Channel0 assertions with zero g_os_memory_heaps and zero custom linker sections.");

        var adc3Hw = mainDoc.RootElement.GetProperty("root").GetProperty("nodes")
            .GetProperty("devices").GetProperty("nodes").GetProperty("adc3")
            .GetProperty("nodes").GetProperty("hw-config");
        var adc3Res = mainDoc.RootElement.GetProperty("root").GetProperty("nodes")
            .GetProperty("devices").GetProperty("nodes").GetProperty("adc3")
            .GetProperty("nodes").GetProperty("resources").GetProperty("nodes");
        Check(adc3Hw.GetProperty("properties").GetProperty("transport_mode").GetProperty("value").GetUInt32() == 2u,
            "V1.3 adc3 must encode transport_mode=2 (DMA).");

        bool foundBdmaRoute = false;
        foreach (var r in adc3Res.EnumerateObject())
        {
            if (r.Value.GetProperty("properties").GetProperty("kind").GetProperty("value").GetUInt32() == (uint)ResourceKind.Dma)
            {
                var p = r.Value.GetProperty("nodes").GetProperty("config").GetProperty("properties");
                Check(p.GetProperty("controller_base").GetProperty("value").GetUInt64() == 0x5802_5400UL &&
                      p.GetProperty("stream_base").GetProperty("value").GetUInt64() == 0x5802_5408UL &&
                      p.GetProperty("master_id").GetProperty("value").GetUInt32() == 4u &&
                      p.GetProperty("request").GetProperty("value").GetUInt32() == 17u &&
                      p.GetProperty("irqn").GetProperty("value").GetUInt32() == 129u &&
                      p.GetProperty("is_bdma").GetProperty("value").GetUInt32() == 1u,
                    "V1.3 adc3 BDMA Channel0 DTB route encoding mismatch.");
                foundBdmaRoute = true;
            }
        }
        Check(foundBdmaRoute, "V1.3 adc3 must emit DMA resource for BDMA Channel0.");
    }
    finally
    {
        temp.Delete(recursive: true);
    }
}

// 4. Positive: ADC3 stream (BDMA dynamic os_dma_alloc ring) + I2C4 (BDMA) + SPI6 (BDMA)
{
    var clk = CreateBdmaClockPlan();
    var tim6 = Tim.Trigger("tim6", h723.TIM6, sampleHz: 10_000);
    var adc3Stream = new AdcStream("adc3_wave", h723.ADC3)
    {
        Resolution = AdcResolution.Bits12,
        Trigger = AdcTrigger.TimTrgo(tim6),
        Dma = h723.BDMA.Channel1,
        RingFrames = 128,
        Channels = [AdcChannelSpec.SingleEnded(h723.PC2_C)]
    };
    var i2c4 = new I2c("i2c4", h723.I2C4)
    {
        Scl = h723.PD12, Sda = h723.PD13,
        SpeedHz = 400_000,
        Transfer = Io.Dma(rx: h723.BDMA.Channel2, tx: h723.BDMA.Channel3)
    };
    var spi6 = new Spi("spi6", h723.SPI6)
    {
        Sck = h723.PG13, Miso = h723.PG12, Mosi = h723.PG14,
        MaxHz = 10_000_000,
        Transfer = Io.Dma(rx: h723.BDMA.Channel4, tx: h723.BDMA.Channel5)
    };

    Check(!adc3Stream.Storage.Any(), "ADC3 BDMA stream must not allocate a static AXI ring storage pool.");
    Check(adc3Stream.DmaRegionBudgets.Count == 1 &&
          adc3Stream.DmaRegionBudgets[0].MasterId == PartSelection.BdmaMasterId &&
          adc3Stream.DmaRegionBudgets[0].Bytes == 256u,
        "ADC3 BDMA stream must declare 256-byte BDMA DmaRegionBudget.");

    var profile = HardwareProfile.From(new CustomBoard("bdma-positive", clk, [tim6, adc3Stream, i2c4, spi6]));
    profile.Validate();
    var temp = Directory.CreateTempSubdirectory("csconfig-bdma-pos-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string genDir = Path.Combine(temp.FullName, "generated", "typed");
        string fwC = File.ReadAllText(Path.Combine(genDir, "typed_firmware.c"));
        byte[] dtb = File.ReadAllBytes(Path.Combine(genDir, "board.dtb"));

        Check(fwC.Contains("BDMA_REQUEST_ADC3", StringComparison.Ordinal) &&
              fwC.Contains("BDMA_REQUEST_I2C4_RX", StringComparison.Ordinal) &&
              fwC.Contains("BDMA_REQUEST_I2C4_TX", StringComparison.Ordinal) &&
              fwC.Contains("BDMA_REQUEST_SPI6_RX", StringComparison.Ordinal) &&
              fwC.Contains("BDMA_REQUEST_SPI6_TX", StringComparison.Ordinal) &&
              fwC.Contains("BDMA_Channel5_IRQn", StringComparison.Ordinal) &&
              !fwC.Contains("g_os_adc_stream_ring_pool", StringComparison.Ordinal),
            "Positive BDMA board must emit BDMA requests for ADC3/I2C4/SPI6 and omit static AXI ring pool for ADC3 stream.");

        using var doc = JsonDocument.Parse(FdtDecoder.DecodeToJson(dtb));
        var devNodes = doc.RootElement.GetProperty("root").GetProperty("nodes")
            .GetProperty("devices").GetProperty("nodes");
        var waveHw = devNodes.GetProperty("adc3_wave")
            .GetProperty("nodes").GetProperty("hw-config").GetProperty("properties");
        Check(waveHw.GetProperty("ring_buf").GetProperty("value").ValueKind == JsonValueKind.True &&
              waveHw.GetProperty("ring_bytes").GetProperty("value").GetUInt32() == 256u &&
              waveHw.GetProperty("is_adc3_v90").GetProperty("value").GetUInt32() == 1u,
            "ADC3 BDMA stream DTB must encode empty ring_buf (CNull -> runtime os_dma_alloc) and ring_bytes=256.");

        // Verify BDMA Channel4/5 exact stream_base = 0x58025400 + 0x08 + n * 0x14 & IRQn = 129 + n (from /resources DMA entries)
        var spi6Res = devNodes.GetProperty("spi6").GetProperty("nodes").GetProperty("resources").GetProperty("nodes");
        var spi6DmaConfigs = spi6Res.EnumerateObject()
            .Where(r => r.Value.GetProperty("properties").GetProperty("kind").GetProperty("value").GetUInt32() == (uint)ResourceKind.Dma)
            .Select(r => r.Value.GetProperty("nodes").GetProperty("config").GetProperty("properties"))
            .ToArray();
        Check(spi6DmaConfigs.Length == 2, $"SPI6 must emit 2 DMA resources, got {spi6DmaConfigs.Length}.");
        var spi6Rx = spi6DmaConfigs[0];
        var spi6Tx = spi6DmaConfigs[1];
        Check(spi6Rx.GetProperty("stream_base").GetProperty("value").GetUInt64() == 0x5802_5400UL + 0x08UL + 4UL * 0x14UL &&
              spi6Rx.GetProperty("irqn").GetProperty("value").GetUInt32() == 133u &&
              spi6Rx.GetProperty("is_bdma").GetProperty("value").GetUInt32() == 1u &&
              spi6Tx.GetProperty("stream_base").GetProperty("value").GetUInt64() == 0x5802_5400UL + 0x08UL + 5UL * 0x14UL &&
              spi6Tx.GetProperty("irqn").GetProperty("value").GetUInt32() == 134u &&
              spi6Tx.GetProperty("is_bdma").GetProperty("value").GetUInt32() == 1u,
            "SPI6 BDMA Channel4/Channel5 stream_base/irqn/is_bdma DTB encoding mismatch.");
    }
    finally
    {
        temp.Delete(recursive: true);
    }
}

// 5. Negative cross-domain checks -> OSCFG_DMA_DOMAIN
{
    var clk = CreateBdmaClockPlan();
    var tim6 = Tim.Trigger("tim6", h723.TIM6, sampleHz: 10_000).Bind(h723, clk);

    ExpectDeviceError(
        new Adc("adc3_bad", h723.ADC3) { Resolution = AdcResolution.Bits12, Transfer = Io.Dma(h723.DMA1.Stream0) }.Bind(h723, clk),
        "OSCFG_DMA_DOMAIN", "ADC3 + DMA1");

    ExpectDeviceError(
        new AdcStream("adc3_stream_bad", h723.ADC3)
        {
            Resolution = AdcResolution.Bits12, Trigger = AdcTrigger.TimTrgo(tim6),
            Dma = h723.DMA1.Stream0, RingFrames = 64, Channels = [AdcChannelSpec.SingleEnded(h723.PC2_C)]
        }.Bind(h723, clk),
        "OSCFG_DMA_DOMAIN", "ADC3 Stream + DMA1");

    ExpectDeviceError(
        new Adc("adc1_bad", h723.ADC1) { Resolution = AdcResolution.Bits16, Transfer = Io.Dma(h723.BDMA.Channel0) }.Bind(h723, clk),
        "OSCFG_DMA_DOMAIN", "ADC1 + BDMA");

    ExpectDeviceError(
        new AdcStream("adc1_stream_bad", h723.ADC1)
        {
            Resolution = AdcResolution.Bits16, Trigger = AdcTrigger.TimTrgo(tim6),
            Dma = h723.BDMA.Channel0, RingFrames = 64, Channels = [AdcChannelSpec.SingleEnded(h723.PA6)]
        }.Bind(h723, clk),
        "OSCFG_DMA_DOMAIN", "ADC1 Stream + BDMA");

    ExpectDeviceError(
        new I2c("i2c3_bad", h723.I2C3)
        {
            Scl = h723.PA8, Sda = h723.PC9, SpeedHz = 400_000,
            Transfer = Io.Dma(rx: h723.BDMA.Channel0, tx: h723.BDMA.Channel1)
        }.Bind(h723, clk),
        "OSCFG_DMA_DOMAIN", "I2C3 + BDMA");

    ExpectDeviceError(
        new I2c("i2c4_bad", h723.I2C4)
        {
            Scl = h723.PD12, Sda = h723.PD13, SpeedHz = 400_000,
            Transfer = Io.Dma(rx: h723.DMA1.Stream0, tx: h723.DMA1.Stream1)
        }.Bind(h723, clk),
        "OSCFG_DMA_DOMAIN", "I2C4 + DMA1");

    ExpectDeviceError(
        new Spi("spi1_bad", h723.SPI1)
        {
            Sck = h723.PA5, Miso = h723.PA6, Mosi = h723.PA7,
            Transfer = Io.Dma(rx: h723.BDMA.Channel0, tx: h723.BDMA.Channel1)
        }.Bind(h723, clk),
        "OSCFG_DMA_DOMAIN", "SPI1 + BDMA");

    ExpectDeviceError(
        new Spi("spi6_bad", h723.SPI6)
        {
            Sck = h723.PG13, Miso = h723.PG12, Mosi = h723.PG14,
            Transfer = Io.Dma(rx: h723.DMA1.Stream0, tx: h723.DMA1.Stream1)
        }.Bind(h723, clk),
        "OSCFG_DMA_DOMAIN", "SPI6 + DMA1");
}

// 6. Positive & Negative: MemoryAccess bit hygiene and Firmware.ManualHeapWindows validation
{
    var clk = CreateBdmaClockPlan();

    // 6a. Invalid unknown MemoryAccess flag (e.g. legacy bit 3 = 0x8) must be rejected
    var badAccessWin = new DummyWindowContributor("bad_win",
    [
        new MemoryWindow(
            "LEGACY_DMA_ALLOC_WIN",
            0x3002_0000UL,
            0x3002_0000UL,
            4096UL,
            1UL << (int)PartSelection.Dma1MasterId,
            (MemoryAccess)0x0B,
            CachePolicy.None,
            32)
    ]);
    ExpectProfileError("Legacy bit3 MemoryAccess flag",
        new CustomBoard("bad-legacy-access", clk, [badAccessWin]),
        "OSCFG_DMA_DOMAIN");

    // 6b. Positive: ManualHeapWindows = ["D2_SRAM"] passes, changes fingerprint, emits into onchip_heap_spec.json,
    //     and skips static budget pre-check for masters exclusively reaching D2_SRAM (ETH_DMA)
    var ethManual = new DummyDmaConsumer("eth_manual",
    [
        new DmaRegionBudget(PartSelection.EthDmaMasterId, 40 * 1024, 32, "eth_manual_pool")
    ]);
    var baselineProfile = HardwareProfile.From(new CustomBoard("manual-base", clk, []));
    baselineProfile.Validate();
    var manualProfile = HardwareProfile.From(new CustomBoard("manual-d2", clk, [ethManual], manualHeapWindows: ["D2_SRAM"]));
    manualProfile.Validate();
    Check(FirmwareFingerprintEmitter.ComputeHex(baselineProfile) != FirmwareFingerprintEmitter.ComputeHex(manualProfile),
        "Adding Firmware.ManualHeapWindows must change firmware fingerprint.");
    using (var manualSpec = JsonDocument.Parse(OnChipHeapSpecEmitter.Emit(manualProfile)))
    {
        var arr = manualSpec.RootElement.GetProperty("manual_heap_windows").EnumerateArray().Select(e => e.GetString()).ToArray();
        Check(arr.SequenceEqual(["D2_SRAM"]), "onchip_heap_spec.json must emit manual_heap_windows=['D2_SRAM'].");
    }

    // 6c. Negative: ManualHeapWindows = null -> OSCFG_DMA_DOMAIN
    ExpectProfileError("ManualHeapWindows null",
        new CustomBoard("manual-null", clk, [], manualHeapWindows: null, allowNullManualHeapWindows: true),
        "OSCFG_DMA_DOMAIN");

    // 6d. Negative: Empty / whitespace entry in ManualHeapWindows -> OSCFG_DMA_DOMAIN
    ExpectProfileError("ManualHeapWindows empty entry",
        new CustomBoard("manual-empty", clk, [], manualHeapWindows: ["  "]),
        "OSCFG_DMA_DOMAIN");

    // 6e. Negative: Duplicate entries (case-insensitive) in ManualHeapWindows -> OSCFG_DMA_DOMAIN
    ExpectProfileError("ManualHeapWindows duplicate entry",
        new CustomBoard("manual-dup", clk, [], manualHeapWindows: ["D2_SRAM", "d2_sram"]),
        "OSCFG_DMA_DOMAIN");

    // 6f. Negative: Unknown window name in ManualHeapWindows -> OSCFG_DMA_DOMAIN
    ExpectProfileError("ManualHeapWindows unknown window",
        new CustomBoard("manual-unknown", clk, [], manualHeapWindows: ["NO_SUCH_WINDOW"]),
        "OSCFG_DMA_DOMAIN");

    // 6g. Negative: Non-writable window (FLASH) in ManualHeapWindows -> OSCFG_DMA_DOMAIN
    ExpectProfileError("ManualHeapWindows read-only FLASH",
        new CustomBoard("manual-flash", clk, [], manualHeapWindows: ["FLASH"]),
        "OSCFG_DMA_DOMAIN");

    // 6h. Negative: Non-DMA-reachable window (DTCM, MasterMask == 0) in ManualHeapWindows -> OSCFG_DMA_DOMAIN
    ExpectProfileError("ManualHeapWindows CPU-only DTCM",
        new CustomBoard("manual-dtcm", clk, [], manualHeapWindows: ["DTCM"]),
        "OSCFG_DMA_DOMAIN");
}

// 7. Negative & Positive: Build-time DMA memory budget validation -> OSCFG_MEMORY_BUDGET
{
    var clk = CreateBdmaClockPlan();
    var tim6 = Tim.Trigger("tim6", h723.TIM6, sampleHz: 10_000);

    // 7a. ADC3 BDMA stream requesting > 14 KB (14336 B + 32 B + 2 KB platform reserve > 16 KB D3_SRAM4) -> OSCFG_MEMORY_BUDGET
    var hugeAdc3 = new AdcStream("adc3_huge", h723.ADC3)
    {
        Resolution = AdcResolution.Bits12,
        Trigger = AdcTrigger.TimTrgo(tim6),
        Dma = h723.BDMA.Channel0,
        RingFrames = 7168,
        Channels = [AdcChannelSpec.SingleEnded(h723.PC2_C)]
    };
    ExpectProfileError("ADC3 14 KB ring + 2 KB BDMA bounce reserve on 16 KB D3_SRAM4",
        new CustomBoard("budget-d3-overflow", clk, [tim6, hugeAdc3]),
        "OSCFG_MEMORY_BUDGET");

    // 7a-pos. ADC3 BDMA stream requesting 12 KB (12288 B + 32 B + 2080 B = 14400 B <= 16 KB D3_SRAM4) must pass
    var fitAdc3 = new AdcStream("adc3_fit", h723.ADC3)
    {
        Resolution = AdcResolution.Bits12,
        Trigger = AdcTrigger.TimTrgo(tim6),
        Dma = h723.BDMA.Channel0,
        RingFrames = 6144,
        Channels = [AdcChannelSpec.SingleEnded(h723.PC2_C)]
    };
    var okAdc3Fit = HardwareProfile.From(new CustomBoard("budget-d3-fits", clk, [tim6, fitAdc3]));
    okAdc3Fit.Validate();

    // 7b. ETH_DMA consumer exceeding 32 KB D2_SRAM (20 KB + 14 KB = 34 KB > 32 KB)
    var ethOverflow = new DummyDmaConsumer("eth_overflow",
    [
        new DmaRegionBudget(PartSelection.EthDmaMasterId, 20 * 1024, 32, "eth_rx_pool"),
        new DmaRegionBudget(PartSelection.EthDmaMasterId, 14 * 1024, 32, "eth_tx_pool")
    ]);
    ExpectProfileError("ETH_DMA 34 KB budget on 32 KB D2_SRAM",
        new CustomBoard("budget-d2-overflow", clk, [ethOverflow]),
        "OSCFG_MEMORY_BUDGET");

    // 7c. ETH_DMA consumer fitting within 32 KB D2_SRAM (24 KB) must pass
    var ethFits = new DummyDmaConsumer("eth_fits",
    [
        new DmaRegionBudget(PartSelection.EthDmaMasterId, 12 * 1024, 32, "eth_rx_pool"),
        new DmaRegionBudget(PartSelection.EthDmaMasterId, 12 * 1024, 32, "eth_tx_pool")
    ]);
    var okEth = HardwareProfile.From(new CustomBoard("budget-d2-fits", clk, [ethFits]));
    okEth.Validate();

    // 7d. Master with no reachable MemoryHeap (SDMMC1_IDMA on SDRAM-less board) must fail OSCFG_MEMORY_BUDGET
    var noHeap = new DummyDmaConsumer("sdmmc1_no_pool",
    [
        new DmaRegionBudget(PartSelection.Sdmmc1IdmaMasterId, 1024, 32, "sdmmc1_buf")
    ]);
    ExpectProfileError("SDMMC1_IDMA without any reachable MemoryHeap",
        new CustomBoard("budget-no-heap", clk, [noHeap]),
        "OSCFG_MEMORY_BUDGET");
}

// 8. Adaptive g_os_onchip_heaps capacity (20 RW DMA on-chip windows -> 40 entries) & >64 merged windows
{
    var manyWinChip = new SyntheticManyWindowChip(20);
    var bigChipBoard = new SyntheticChipBoard("many-onchip-domains", manyWinChip);
    var bigChipProfile = HardwareProfile.From(bigChipBoard);
    bigChipProfile.Validate();
    byte[] bigFp = FirmwareFingerprintEmitter.ComputeBytes(bigChipProfile);
    byte[] bigDtb = PlatformDtbWriter.Write(bigChipProfile.MainPlatform, bigFp);
    string bigFwC = TypedFirmwareEmitter.Emit(bigChipProfile, (uint)bigDtb.Length);
    Check(bigFwC.Contains("os_onchip_heap_entry        entries[40u];", StringComparison.Ordinal) &&
          bigFwC.Contains("(40u * sizeof(os_onchip_heap_entry))", StringComparison.Ordinal) &&
          bigFwC.Contains(".capacity = 40u,", StringComparison.Ordinal) &&
          bigFwC.Contains(".onchip_heaps = &g_os_onchip_heaps.hdr,", StringComparison.Ordinal),
        "20-RW-DMA-domain chip must adaptively emit entries[40u] and .capacity = 40u in typed_firmware.c.");

    // 70 total merged memory windows (6 on-chip + 64 external) must pass now that the 64-window cap is removed
    var clk = CreateBdmaClockPlan();
    var ext64 = Enumerable.Range(0, 64)
        .Select(i => new MemoryWindow(
            $"EXT_WIN_{i}",
            0x6000_0000UL + (ulong)i * 0x10000UL,
            0x6000_0000UL + (ulong)i * 0x10000UL,
            0x10000UL,
            1UL << (int)PartSelection.Dma1MasterId,
            MemoryAccess.ReadWrite,
            CachePolicy.WriteBack,
            32))
        .ToArray();
    var win70Board = new CustomBoard("seventy-windows", clk, [new DummyWindowContributor("ext64", ext64)]);
    var win70Profile = HardwareProfile.From(win70Board);
    win70Profile.Validate();
    Check(win70Profile.MainPlatform.MemoryWindows.Count == 70,
        $"Expected 70 merged memory windows, got {win70Profile.MainPlatform.MemoryWindows.Count}.");

    // >256 merged memory windows must still be rejected by sanity guard
    var ext255 = Enumerable.Range(0, 255)
        .Select(i => new MemoryWindow(
            $"EXT_BIG_{i}",
            0x6000_0000UL + (ulong)i * 0x10000UL,
            0x6000_0000UL + (ulong)i * 0x10000UL,
            0x10000UL,
            1UL << (int)PartSelection.Dma1MasterId,
            MemoryAccess.ReadWrite,
            CachePolicy.WriteBack,
            32))
        .ToArray();
    ExpectProfileError("261 merged memory windows (>256 sanity cap)",
        new CustomBoard("too-many-windows", clk, [new DummyWindowContributor("ext255", ext255)]),
        "OSCFG_DMA_DOMAIN");
}

Console.WriteLine("BdmaMemoryChecks passed.");

static H723ClockPlan CreateBdmaClockPlan() => new()
{
    HseCrystalHz = 8_000_000,
    Pll1Source = Pll1ClockSource.HseCrystal,
    Pll1M = 4, Pll1N = 275, Pll1P = 1, Pll1Q = 4,
    Pll2M = 4, Pll2N = 200, Pll2P = 8, Pll2Q = 4, Pll2R = 4,
    AdcSource = AdcClockSource.Pll2P,
    I2c1235Source = I2c1235ClockSource.Hsi,
    I2c4Source = I2c4ClockSource.Hsi,
    SystemSource = SystemClockSource.Pll1P,
    CpuDivider = 1, AhbDivider = 2,
    Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
};

static void ExpectDeviceError(IDeviceNode node, string category, string label)
{
    var ctx = new ValidationContext();
    node.Validate(ctx);
    Check(ctx.Errors.Any(e => e.Category == category),
        $"{label} must fail {category}, got: {string.Join("; ", ctx.Errors)}");
}

static void ExpectProfileError(string label, BoardDefinition board, string category)
{
    try
    {
        var profile = HardwareProfile.From(board);
        profile.Validate();
    }
    catch (InvalidDataException ex) when (ex.Message.Contains(category, StringComparison.Ordinal))
    {
        return;
    }

    throw new InvalidDataException($"{label} was expected to fail with {category}, but succeeded or failed with another error.");
}

static void Check(bool condition, string message)
{
    if (!condition)
        throw new InvalidDataException(message);
}

sealed class CustomBoard(
    string name,
    H723ClockPlan clock,
    IReadOnlyList<IDeviceNode> devices,
    IReadOnlyList<string>? manualHeapWindows = null,
    bool allowNullManualHeapWindows = false) : BoardDefinition
{
    public override string Name => name;
    public override IChip Chip => STM32H723ZGT6.Chip;
    public override IClockPlan Clock => clock;
    public override IEnumerable<IDeviceNode> Devices => devices;
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 64 * 1024),
        ManualHeapWindows = allowNullManualHeapWindows ? manualHeapWindows! : (manualHeapWindows ?? [])
    };
}

sealed class DummyDmaConsumer(string name, IReadOnlyList<DmaRegionBudget> budgets) : IDeviceNode, IDmaRegionConsumer
{
    private static readonly DriverRef DummyDriver = new(
        Symbol: "dummy_dma_driver",
        Compatible: "test,dummy-dma",
        Header: "<nuttx/typed/dma.h>",
        ConfigSymbol: "OS_DMA",
        Family: NoneFamily.Ref,
        ConfigSchema: new CStruct(new CType("uint32_t", "<stdint.h>"), []));

    public string Name => name;
    public DriverRef Driver => DummyDriver;
    public FamilyRef Family => NoneFamily.Ref;
    public InitLevel Level => InitLevel.Bus;
    public IDeviceNode? Parent => null;
    public SourceRef Source => new("BdmaMemoryChecks.cs", name);
    public IReadOnlyList<DmaRegionBudget> DmaRegionBudgets => budgets;
    public IEnumerable<ResourceUse> Resources => [];
    public IEnumerable<StorageRequest> Storage => [];
    public CValue HwConfig => new CStruct(DummyDriver.ConfigType, []);
    public CValue FamilyConfig => CNull.Value;
    public void Validate(ValidationContext ctx) { }
}

sealed class DummyWindowContributor(string name, IReadOnlyList<MemoryWindow> windows) : IDeviceNode, IMemoryWindowContributor
{
    private static readonly DriverRef DummyDriver = new(
        Symbol: "dummy_win_driver",
        Compatible: "test,dummy-win",
        Header: "<nuttx/typed/dma.h>",
        ConfigSymbol: "OS_DMA",
        Family: NoneFamily.Ref,
        ConfigSchema: new CStruct(new CType("uint32_t", "<stdint.h>"), []));

    public string Name => name;
    public DriverRef Driver => DummyDriver;
    public FamilyRef Family => NoneFamily.Ref;
    public InitLevel Level => InitLevel.Bus;
    public IDeviceNode? Parent => null;
    public SourceRef Source => new("BdmaMemoryChecks.cs", name);
    public IEnumerable<MemoryWindow> MemoryWindows => windows;
    public IEnumerable<ResourceUse> Resources => [];
    public IEnumerable<StorageRequest> Storage => [];
    public CValue HwConfig => new CStruct(DummyDriver.ConfigType, []);
    public CValue FamilyConfig => CNull.Value;
    public void Validate(ValidationContext ctx) { }
}

sealed class SyntheticManyWindowChip : IChip
{
    public SyntheticManyWindowChip(int rwDmaWindowCount)
    {
        var list = new List<MemoryWindow>(rwDmaWindowCount + 2)
        {
            new("FLASH", 0x0800_0000UL, 0x0800_0000UL, 1024UL * 1024UL, 0UL, MemoryAccess.ReadExecute, CachePolicy.WriteBack, 32),
            new("DTCM",  0x2000_0000UL, 0x2000_0000UL, 128UL * 1024UL,  0UL, MemoryAccess.ReadWrite, CachePolicy.None, 0)
        };
        for (int i = 0; i < rwDmaWindowCount; i++)
        {
            list.Add(new MemoryWindow(
                $"SRAM_DOM_{i}",
                0x2400_0000UL + (ulong)i * 0x10000UL,
                0x2400_0000UL + (ulong)i * 0x10000UL,
                0x10000UL,
                1UL << 2,
                MemoryAccess.ReadWrite,
                CachePolicy.WriteBack,
                32));
        }
        MemoryWindows = list;
    }

    public string Name => "SYNTH20";
    public string Architecture => "arm";
    public IReadOnlyDictionary<string, string> Identity { get; } = new Dictionary<string, string>(StringComparer.Ordinal)
    {
        ["arch_family"] = "arm",
        ["part"] = "SYNTH20",
        ["ram_base"] = "0x24000000",
        ["ram_bytes"] = "65536"
    };
    public IReadOnlyList<MemoryWindow> MemoryWindows { get; }
    public IReadOnlyList<IProviderNode> Providers => [];
}

sealed class SyntheticClockPlan : IClockPlan
{
    public ulong SystemClockHz => 100_000_000UL;
    public CValue Config => CNull.Value;
    public SourceRef? Source => new("BdmaMemoryChecks.cs", nameof(SyntheticClockPlan));
    public void Validate(ValidationContext ctx, IChip chip) { }
}

sealed class SyntheticChipBoard(string name, IChip chip) : BoardDefinition
{
    public override string Name => name;
    public override IChip Chip => chip;
    public override IClockPlan Clock => new SyntheticClockPlan();
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 64 * 1024)
    };
}
