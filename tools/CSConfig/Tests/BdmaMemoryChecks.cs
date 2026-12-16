#:project ../Config/CSConfig.Config.csproj
#:project ../Hardware/CSConfig.Hardware.csproj
#:project ../Hosting/CSConfig.Hosting.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:project ../../../../modules/ST/soc/stm32/h7/host/Stm32H7Host.csproj
#:property PublishAot=false
using System.Diagnostics;
using System.Reflection;
using System.Text.Json;
using CSConfig.Hardware;
using CSConfig.Hosting;
using CSConfig.NuttX;
using CSConfig.NuttX.Families;
using CSConfig.NuttX.Families.Usb;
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
        int lastStorageIdx = -1;
        int firstMasterIdx = int.MaxValue;
        for (int i = 0; i < mainBudgets.Length; i++)
        {
            bool hasWin = mainBudgets[i].TryGetProperty("window", out _);
            bool hasTier = mainBudgets[i].TryGetProperty("tier", out _);
            bool hasMaster = mainBudgets[i].TryGetProperty("master_id", out _);
            int keyCount = (hasWin ? 1 : 0) + (hasTier ? 1 : 0) + (hasMaster ? 1 : 0);
            Check(keyCount == 1, $"onchip_heap_spec.json budget[{i}] must specify exactly one of 'window', 'tier', or 'master_id'.");
            if (hasWin || hasTier) lastStorageIdx = i;
            if (hasMaster && firstMasterIdx == int.MaxValue) firstMasterIdx = i;
        }
        Check(lastStorageIdx >= 0 && lastStorageIdx < firstMasterIdx,
            "onchip_heap_spec.json must emit all CRefStorage ('window'/'tier') budgets BEFORE 'master_id' budgets.");
        Check(mainBudgets.Any(b => b.GetProperty("owner").GetString() == "uart0" &&
                                   b.TryGetProperty("tier", out var t) && t.GetString() == "onchip_fast" &&
                                   b.GetProperty("bytes").GetUInt32() == 512u &&
                                   b.GetProperty("align_bytes").GetUInt32() == 32u),
            "onchip_heap_spec.json must emit omitted-domain uart0 CRefStorage with tier='onchip_fast'.");
        Check(mainBudgets.Any(b => b.GetProperty("owner").GetString() == "eth0" &&
                                   b.TryGetProperty("master_id", out var m) && m.GetUInt32() == PartSelection.EthDmaMasterId &&
                                   b.GetProperty("bytes").GetUInt32() == 18_816u &&
                                   b.GetProperty("align_bytes").GetUInt32() == 32u) &&
              mainBudgets.Any(b => b.GetProperty("owner").GetString() == h723.Name &&
                                   b.TryGetProperty("master_id", out var pm) && pm.GetUInt32() == PartSelection.BdmaMasterId &&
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

        // End-to-end integration: feed freshly emitted onchip_heap_spec.json from real ICS H723 main + derived profile into patch_onchip_heaps.py!
        {
            string specPath = Path.Combine(genDir, "onchip_heap_spec.json");
            string pyTestsDir = Path.Combine(nuttxRoot, "tools", "CSConfig", "Tests");
            string pyScript = """
                import json, sys, tempfile
                from pathlib import Path
                sys.path.insert(0, sys.argv[1])
                import test_patch_onchip_heaps as t
                import patch_onchip_heaps as p
                spec_path = Path(sys.argv[2])
                spec = json.loads(spec_path.read_text(encoding="utf-8"))
                # Pass case: realistic .text/.data/.bss sections
                elf_ok, tbl_off = t.build_synthetic_elf(
                    p.ELFCLASS32,
                    extra_sections=[
                        (".text", t.SHT_PROGBITS, t.SHF_ALLOC | t.SHF_EXECINSTR, 0x08000000, 0x30000),
                        (".data", t.SHT_PROGBITS, t.SHF_ALLOC | t.SHF_WRITE, 0x24000000, 0x2000),
                        (".bss", t.SHT_NOBITS, t.SHF_ALLOC | t.SHF_WRITE, 0x24002000, 0x10000),
                    ],
                )
                derived, crc32, _ = p.patch_elf_bytes(elf_ok, spec)
                assert [h.name for h in derived] == ["D2_SRAM", "D3_SRAM4"], f"Unexpected derived: {derived}"
                tbl = t.unpack_table(elf_ok, tbl_off)
                assert tbl["count"] == 2 and tbl["crc32"] == crc32 == tbl["calc_crc"]
                # Fail case: occupy 16 KB of 32 KB D2_SRAM -> eth0 budget (18816 B) must fail OSCFG_MEMORY_BUDGET
                elf_fail, _ = t.build_synthetic_elf(
                    p.ELFCLASS32,
                    extra_sections=[
                        (".d2_static", t.SHT_NOBITS, t.SHF_ALLOC | t.SHF_WRITE, 0x30000000, 16384),
                    ],
                )
                try:
                    p.patch_elf_bytes(elf_fail, spec)
                except p.PatchError as exc:
                    assert "OSCFG_MEMORY_BUDGET" in str(exc), str(exc)
                else:
                    raise AssertionError("Expected OSCFG_MEMORY_BUDGET when D2_SRAM is half occupied")
                print("E2E_PATCH_OK")
                """;
            var psi = new ProcessStartInfo("python")
            {
                RedirectStandardOutput = true,
                RedirectStandardError = true,
                UseShellExecute = false
            };
            psi.ArgumentList.Add("-B");
            psi.ArgumentList.Add("-c");
            psi.ArgumentList.Add(pyScript);
            psi.ArgumentList.Add(pyTestsDir);
            psi.ArgumentList.Add(specPath);
            using var proc = Process.Start(psi) ?? throw new InvalidOperationException("Failed to start python for E2E patch_onchip_heaps.py integration check.");
            string pyOut = proc.StandardOutput.ReadToEnd();
            string pyErr = proc.StandardError.ReadToEnd();
            proc.WaitForExit();
            Check(proc.ExitCode == 0 && pyOut.Contains("E2E_PATCH_OK", StringComparison.Ordinal),
                $"Real ICS H723 onchip_heap_spec.json -> patch_onchip_heaps.py E2E failed (rc={proc.ExitCode}):\nSTDOUT:\n{pyOut}\nSTDERR:\n{pyErr}");
        }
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

    // 6b-case. Positive: Case-insensitive ManualHeapWindows ("d2_sram" vs "D2_SRAM") produces identical 32-byte FirmwareFingerprint
    //          and canonical "D2_SRAM" in onchip_heap_spec.json.
    {
        var lowerManualProfile = HardwareProfile.From(new CustomBoard("manual-d2-lower", clk, [ethManual], manualHeapWindows: [" d2_sram "]));
        lowerManualProfile.Validate();
        byte[] upperFp = FirmwareFingerprintEmitter.ComputeBytes(manualProfile);
        byte[] lowerFp = FirmwareFingerprintEmitter.ComputeBytes(lowerManualProfile);
        Check(upperFp.Length == 32 && upperFp.SequenceEqual(lowerFp),
            "Case-insensitive ManualHeapWindows (' d2_sram ' vs 'D2_SRAM') must produce identical 32-byte FirmwareFingerprint.");
        using var lowerSpec = JsonDocument.Parse(OnChipHeapSpecEmitter.Emit(lowerManualProfile));
        var lowerArr = lowerSpec.RootElement.GetProperty("manual_heap_windows").EnumerateArray().Select(e => e.GetString()).ToArray();
        Check(lowerArr.SequenceEqual(["D2_SRAM"]),
            $"onchip_heap_spec.json must emit canonical ['D2_SRAM'] for ' d2_sram ', got: [{string.Join(", ", lowerArr)}].");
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

    // 6i. Negative: Default kernel RAM window (AXI_SRAM) in ManualHeapWindows -> OSCFG_DMA_DOMAIN
    ExpectProfileError("ManualHeapWindows default kernel RAM AXI_SRAM",
        new CustomBoard("manual-axi", clk, [], manualHeapWindows: ["AXI_SRAM"]),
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

// 9. Unified Dynamic DTB Storage: LPUART1 RX-BDMA window-pinned budgets, combined pre-link D3_SRAM4 budget,
//    and single-diagnostic base/derived CRefStorage.MemoryDomain heap-backing enforcement
{
    var clk = CreateBdmaClockPlan();

    // 9a. Positive: LPUART1 RX-BDMA (4 KB in D3_SRAM4) + ADC3 BDMA stream (4 KB) + 2 KB reserve <= 16 KB D3_SRAM4
    {
        var tim6 = Tim.Trigger("tim6", h723.TIM6, sampleHz: 10_000);
        var lpuartOk = new Uart("lpuart0", h723.LPUART1)
        {
            Tx = h723.PA9, Rx = h723.PA10,
            TxIo = Io.Dma(h723.BDMA.Channel0),
            RxIo = Io.Dma(h723.BDMA.Channel1),
            Line = UartFamily.Line(115200),
            RxMode = UartRx.Raw(ringBytes: 4096)
        };
        var adc3Ok = new AdcStream("adc3_wave", h723.ADC3)
        {
            Resolution = AdcResolution.Bits12,
            Trigger = AdcTrigger.TimTrgo(tim6),
            Dma = h723.BDMA.Channel2,
            RingFrames = 2048, // 4096 B
            Channels = [AdcChannelSpec.SingleEnded(h723.PC2_C)]
        };
        var lpProfile = HardwareProfile.From(new CustomBoard("lpuart-bdma-ok", clk, [tim6, lpuartOk, adc3Ok]));
        string specJson = OnChipHeapSpecEmitter.Emit(lpProfile);
        using var doc = JsonDocument.Parse(specJson);
        var budgets = doc.RootElement.GetProperty("board_budgets")[0].GetProperty("budgets").EnumerateArray().ToArray();
        int lpIdx = Array.FindIndex(budgets, b =>
            b.GetProperty("owner").GetString() == "lpuart0" &&
            b.TryGetProperty("window", out var w) && w.GetString() == "D3_SRAM4" &&
            b.GetProperty("bytes").GetUInt32() == 4096u);
        int adcIdx = Array.FindIndex(budgets, b =>
            b.GetProperty("owner").GetString() == "adc3_wave" &&
            b.TryGetProperty("master_id", out var m) && m.GetUInt32() == PartSelection.BdmaMasterId &&
            b.GetProperty("bytes").GetUInt32() == 4096u);
        Check(lpIdx >= 0 && adcIdx > lpIdx,
            "OnChipHeapSpecEmitter must emit lpuart0 D3_SRAM4 'window' budget BEFORE adc3_wave 'master_id' budget.");
    }

    // 9b. Negative: combined LPUART1 RX-BDMA (10 KB) + 2 KB reserve + ADC3 BDMA stream (4 KB) > 16 KB D3_SRAM4 -> OSCFG_MEMORY_BUDGET pre-link!
    {
        var tim6 = Tim.Trigger("tim6", h723.TIM6, sampleHz: 10_000);
        var lpuartBig = new Uart("lpuart0", h723.LPUART1)
        {
            Tx = h723.PA9, Rx = h723.PA10,
            TxIo = Io.Dma(h723.BDMA.Channel0),
            RxIo = Io.Dma(h723.BDMA.Channel1),
            Line = UartFamily.Line(115200),
            RxMode = UartRx.Raw(ringBytes: 10_240)
        };
        var adc3Big = new AdcStream("adc3_wave", h723.ADC3)
        {
            Resolution = AdcResolution.Bits12,
            Trigger = AdcTrigger.TimTrgo(tim6),
            Dma = h723.BDMA.Channel2,
            RingFrames = 2048, // 4096 B
            Channels = [AdcChannelSpec.SingleEnded(h723.PC2_C)]
        };
        ExpectProfileError("Combined LPUART1 D3_SRAM4 CRefStorage + ADC3 BDMA budget > 16 KB",
            new CustomBoard("lpuart-bdma-over", clk, [tim6, lpuartBig, adc3Big]),
            "OSCFG_MEMORY_BUDGET");
    }

    // 9c. Base/derived CRefStorage.MemoryDomain single-diagnostic enforcement (zero duplicate OSCFG_DMA_DOMAIN!)
    static void ExpectSingleDmaDomainError(string label, BoardDefinition board)
    {
        try
        {
            _ = HardwareProfile.From(board);
        }
        catch (InvalidDataException ex)
        {
            int count = ex.Message.Split("OSCFG_DMA_DOMAIN", StringSplitOptions.None).Length - 1;
            Check(count == 1, $"{label}: expected exactly 1 OSCFG_DMA_DOMAIN diagnostic, got {count}:\n{ex.Message}");
            return;
        }
        throw new InvalidDataException($"{label}: expected OSCFG_DMA_DOMAIN failure, but succeeded.");
    }

    var extWin = new MemoryWindow("EXT_SDRAM", 0xC000_0000UL, 0xC000_0000UL, 32UL * 1024UL * 1024UL,
        PartSelection.FmcMastersMask, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32);
    var dmaEnabler = new DummyDmaConsumer("dma_en", [new DmaRegionBudget(PartSelection.Dma1MasterId, 64u, 32u, "enable dma")])
    {
        RequireDmaSymbol = true
    };

    // External window via IMemoryWindowContributor rejected on base board (1 diagnostic)
    ExpectSingleDmaDomainError("Base CRefStorage -> IMemoryWindowContributor external window",
        new CustomBoard("base-ext-contrib", clk,
            [dmaEnabler, new DummyWindowContributor("sdram_c", [extWin]), new DummyStorageNode("st0", "EXT_SDRAM", 512u)]));

    // External window via BoardDefinition.ExternalMemoryWindows rejected on base board (1 diagnostic)
    ExpectSingleDmaDomainError("Base CRefStorage -> BoardDefinition.ExternalMemoryWindows",
        new CustomBoard("base-ext-board", clk,
            [dmaEnabler, new DummyStorageNode("st0", "EXT_SDRAM", 512u)],
            externalWindows: [extWin]));

    // CPU-only DTCM / ITCM (MasterMask == 0) rejected on base board (1 diagnostic)
    ExpectSingleDmaDomainError("Base CRefStorage -> DTCM (MasterMask=0)",
        new CustomBoard("base-dtcm", clk, [dmaEnabler, new DummyStorageNode("st0", "DTCM", 512u)]));
    ExpectSingleDmaDomainError("Base CRefStorage -> ITCM (MasterMask=0)",
        new CustomBoard("base-itcm", clk, [dmaEnabler, new DummyStorageNode("st0", "ITCM", 512u)]));

    // Base ManualHeapWindows rejected for base CRefStorage (1 diagnostic)
    ExpectSingleDmaDomainError("Base CRefStorage -> ManualHeapWindows D3_SRAM4",
        new CustomBoard("base-manual-d3", clk, [dmaEnabler, new DummyStorageNode("st0", "D3_SRAM4", 512u)],
            manualHeapWindows: ["D3_SRAM4"]));

    // Non-default on-chip domain rejected when !RequiresDma (1 diagnostic)
    ExpectSingleDmaDomainError("Base CRefStorage -> D2_SRAM when !RequiresDma",
        new CustomBoard("base-nodma-d2", clk, [new DummyStorageNode("st0", "D2_SRAM", 512u)]));

    // Positive: explicit default RAM AXI_SRAM succeeds even when !RequiresDma
    {
        var axiNoDma = HardwareProfile.From(new CustomBoard("base-nodma-axi", clk, [new DummyStorageNode("st0", "AXI_SRAM", 512u)]));
        Check(!axiNoDma.RequiresDma, "Explicit AXI_SRAM without DMA devices must not force OS_DMA.");
    }

    // 9d. Single-diagnostic ownership: multi-slice overflow (10 KB + 10 KB in 16 KB D3_SRAM4) emits ONLY OSCFG_MEMORY_BUDGET and ZERO duplicate OSCFG_DMA_DOMAIN.
    {
        InvalidDataException? multiEx = null;
        try
        {
            _ = HardwareProfile.From(new CustomBoard("multi-slice-d3-over", clk,
            [
                dmaEnabler,
                new DummyStorageNode("st_a", "D3_SRAM4", 10u * 1024u),
                new DummyStorageNode("st_b", "D3_SRAM4", 10u * 1024u)
            ]));
        }
        catch (InvalidDataException ex)
        {
            multiEx = ex;
        }
        Check(multiEx is not null, "Multi-slice overflow (10 KB + 10 KB in 16 KB D3_SRAM4) must fail closed.");
        Check(multiEx!.Message.Contains("OSCFG_MEMORY_BUDGET", StringComparison.Ordinal),
            $"Multi-slice D3_SRAM4 overflow must report OSCFG_MEMORY_BUDGET, got:\n{multiEx.Message}");
        Check(!multiEx.Message.Contains("OSCFG_DMA_DOMAIN", StringComparison.Ordinal),
            $"Multi-slice D3_SRAM4 overflow must NOT emit duplicate OSCFG_DMA_DOMAIN, got:\n{multiEx.Message}");
    }

    // 9e. ManualHeapWindows raw-before-trim C0 control char guard (\v / \f must fail closed).
    ExpectSingleDmaDomainError("ManualHeapWindows with C0 \\v/\\f rejected raw-before-trim",
        new CustomBoard("manual-c0-ctrl", clk, [dmaEnabler], manualHeapWindows: ["\vD2_SRAM\f"]));
    ExpectSingleDmaDomainError("ManualHeapWindows with bare \\v rejected raw-before-trim",
        new CustomBoard("manual-c0-bare", clk, [dmaEnabler], manualHeapWindows: ["\v"]));

    // 9f. Multi-window krn_heap_range parity across ValidateMainBoardFirmwareDecl & ValidateStorageDomainHeapBacking:
    //     ram_bytes = 128 KB covers BOTH SRAM_DOM_0 (64 KB) and SRAM_DOM_1 (64 KB).
    {
        var dualKrnChip = new SyntheticManyWindowChip(rwDmaWindowCount: 3, ramBytes: 128 * 1024);
        ExpectSingleDmaDomainError("Multi-window krn_heap_range rejects ManualHeapWindows on SRAM_DOM_1",
            new SyntheticChipBoard("dual-krn-manual-b", dualKrnChip, manualHeapWindows: ["SRAM_DOM_1"]));

        var dualKrnNoDma = HardwareProfile.From(
            new SyntheticChipBoard("dual-krn-nodma-b", dualKrnChip,
                devices: [new DummyStorageNode("st_b", "SRAM_DOM_1", 512u)]));
        Check(!dualKrnNoDma.RequiresDma,
            "Explicit CRefStorage on second kernel-RAM-backed window SRAM_DOM_1 must succeed without OS_DMA.");
    }

    // 9g. [D2/T2] Malformed C0 ManualHeapWindows must NOT cascade spurious ManualHeapWindows / OSCFG_MEMORY_BUDGET errors
    //     on devices targeting that window, and direct ClassifyOnChipDmaWindows must NOT classify C0 entry as manual!
    {
        InvalidDataException? cascadeEx = null;
        try
        {
            _ = HardwareProfile.From(new CustomBoard(
                "manual-c0-no-cascade",
                clk,
                [dmaEnabler, new DummyStorageNode("st_d2", "D2_SRAM", 512u)],
                manualHeapWindows: ["\vD2_SRAM\f"]));
        }
        catch (InvalidDataException ex)
        {
            cascadeEx = ex;
        }
        Check(cascadeEx is not null, "ManualHeapWindows=['\\vD2_SRAM\\f'] with D2_SRAM device must fail closed.");
        int dmaDomainCount = cascadeEx!.Message.Split("OSCFG_DMA_DOMAIN", StringSplitOptions.None).Length - 1;
        Check(dmaDomainCount == 1 &&
              !cascadeEx.Message.Contains("listed in Firmware.ManualHeapWindows", StringComparison.Ordinal) &&
              !cascadeEx.Message.Contains("OSCFG_MEMORY_BUDGET", StringComparison.Ordinal),
            $"ManualHeapWindows=['\\vD2_SRAM\\f'] must emit ONLY 1 OSCFG_DMA_DOMAIN error without cascading ManualHeapWindows/OSCFG_MEMORY_BUDGET errors, got (count={dmaDomainCount}):\n{cascadeEx.Message}");

        Type nuttxPlatType = typeof(HardwareProfile).Assembly.GetType("CSConfig.NuttX.NuttXPlatform")
            ?? throw new InvalidOperationException("Missing internal CSConfig.NuttX.NuttXPlatform type.");
        MethodInfo classifyMethod = nuttxPlatType.GetMethod(
            "ClassifyOnChipDmaWindows",
            BindingFlags.Static | BindingFlags.NonPublic)
            ?? throw new InvalidOperationException("Missing NuttXPlatform.ClassifyOnChipDmaWindows.");
        var resultTuple = classifyMethod.Invoke(null, [h723, new[] { "\vD3_SRAM4" }])!;
        var autoIndexByName = (Dictionary<string, int>)resultTuple.GetType().GetField("Item2")!.GetValue(resultTuple)!;
        var manualWindows = (List<MemoryWindow>)resultTuple.GetType().GetField("Item3")!.GetValue(resultTuple)!;
        Check(autoIndexByName.ContainsKey("D3_SRAM4") && manualWindows.Count == 0,
            $"Direct ClassifyOnChipDmaWindows(h723, ['\\vD3_SRAM4']) must keep D3_SRAM4 auto-managed and classify 0 manual windows (manual={manualWindows.Count}).");
    }

    // 9h. [D3/T2] Standalone node.Validate(ctx) catches C0 control chars ("\vD2_SRAM\f" & "\v") across Uart, Can, and UsbDev
    //     without falling through to defaultRamWin, and BDMA device with MemoryDomain="\v" inside platform validation emits zero spurious default-RAM errors!
    {
        foreach (string badDom in new[] { "\vD2_SRAM\f", "\v" })
        {
            var uartIrqBad = new TestUartDomainNode("u_irq_bad", h723, TransportMode.Irq, null, badDom);
            ExpectDeviceError(uartIrqBad, "OSCFG_CONFIG_MISSING", $"Standalone UartNodeBase IRQ MemoryDomain={badDom}");

            var uartDmaBad = new TestUartDomainNode("u_dma_bad", h723, TransportMode.Dma, PartSelection.BdmaMasterId, badDom);
            var dmaCtx = new ValidationContext();
            uartDmaBad.Validate(dmaCtx);
            Check(dmaCtx.Errors.Any(e => e.Category == "OSCFG_CONFIG_MISSING") &&
                  !dmaCtx.Errors.Any(e => e.Description.Contains("default RAM window", StringComparison.Ordinal)),
                $"Standalone BDMA UartNodeBase MemoryDomain={badDom} must emit OSCFG_CONFIG_MISSING without falling through to default RAM window: {string.Join("; ", dmaCtx.Errors)}");

            var canBad = new TestCanDomainNode("can_bad", h723, badDom);
            ExpectDeviceError(canBad, "OSCFG_CONFIG_MISSING", $"Standalone CanBusNodeBase MemoryDomain={badDom}");

            var usbId = new UsbDeviceIdentity(0x1234, 0x5678, 0x0100, "Test", "Usb", "0001");
            var usbIrqBad = new TestUsbDevDomainNode("usb_irq_bad", h723, TransportMode.Irq, null, badDom) { Identity = usbId };
            ExpectDeviceError(usbIrqBad, "OSCFG_CONFIG_MISSING", $"Standalone UsbDevNodeBase IRQ MemoryDomain={badDom}");

            var usbDmaBad = new TestUsbDevDomainNode("usb_dma_bad", h723, TransportMode.Dma, PartSelection.Dma1MasterId, badDom) { Identity = usbId };
            ExpectDeviceError(usbDmaBad, "OSCFG_CONFIG_MISSING", $"Standalone UsbDevNodeBase DMA MemoryDomain={badDom}");
        }

        // BDMA device with MemoryDomain="\v" inside full platform validation: must emit OSCFG_CONFIG_MISSING
        // and ZERO spurious "cannot reach default RAM window 'AXI_SRAM'" (OSCFG_DMA_DOMAIN) errors!
        InvalidDataException? bdmaCtrlEx = null;
        try
        {
            _ = HardwareProfile.From(new CustomBoard(
                "bdma-vtab-no-default-fallthrough",
                clk,
                [new TestUartDomainNode("u_bdma_vtab", h723, TransportMode.Dma, PartSelection.BdmaMasterId, "\v")]));
        }
        catch (InvalidDataException ex)
        {
            bdmaCtrlEx = ex;
        }
        Check(bdmaCtrlEx is not null &&
              bdmaCtrlEx.Message.Contains("OSCFG_CONFIG_MISSING", StringComparison.Ordinal) &&
              !bdmaCtrlEx.Message.Contains("cannot reach default RAM window", StringComparison.Ordinal) &&
              !bdmaCtrlEx.Message.Contains("OSCFG_DMA_DOMAIN", StringComparison.Ordinal),
            $"BDMA device with MemoryDomain='\\v' inside platform validation must emit OSCFG_CONFIG_MISSING without default-RAM fallthrough, got:\n{bdmaCtrlEx?.Message ?? "<none>"}");
    }

    // 9i. [D4/T2] Direct OnChipHeapSpecEmitter.Emit fails closed (InvalidDataException) on C0 MemoryDomain or Storage.Name!
    {
        var mutDomNode = new MutableStorageNode("mut_dom", "mut_ring", "D3_SRAM4", 512u);
        var mutDomProfile = HardwareProfile.From(new CustomBoard("mut-dom-board", clk, [dmaEnabler, mutDomNode]));
        mutDomNode.CurrentMemoryDomain = "\vD3_SRAM4";
        InvalidDataException? emitDomEx = null;
        try
        {
            _ = OnChipHeapSpecEmitter.Emit(mutDomProfile);
        }
        catch (InvalidDataException ex)
        {
            emitDomEx = ex;
        }
        Check(emitDomEx is not null && emitDomEx.Message.Contains("OSCFG_CONFIG_MISSING", StringComparison.Ordinal),
            $"Direct OnChipHeapSpecEmitter.Emit with C0 MemoryDomain='\\vD3_SRAM4' must fail closed with OSCFG_CONFIG_MISSING, got: {emitDomEx?.Message ?? "<none>"}");

        var mutNameNode = new MutableStorageNode("mut_name", "ok_ring", "D3_SRAM4", 512u);
        var mutNameProfile = HardwareProfile.From(new CustomBoard("mut-name-board", clk, [dmaEnabler, mutNameNode]));
        mutNameNode.CurrentStorageName = "\vbad_ring";
        InvalidDataException? emitNameEx = null;
        try
        {
            _ = OnChipHeapSpecEmitter.Emit(mutNameProfile);
        }
        catch (InvalidDataException ex)
        {
            emitNameEx = ex;
        }
        Check(emitNameEx is not null && emitNameEx.Message.Contains("OSCFG_CONFIG_MISSING", StringComparison.Ordinal),
            $"Direct OnChipHeapSpecEmitter.Emit with C0 Storage.Name='\\vbad_ring' must fail closed with OSCFG_CONFIG_MISSING, got: {emitNameEx?.Message ?? "<none>"}");
    }

    // 9j. [D5/T2] E2E OnChipHeapSpecEmitter.Emit -> patch_onchip_heaps.py for omitted MemoryDomain (null -> "tier": "onchip_fast"):
    //     both false-green prevention (16 KB free krn_heap_range + 128 KB derived tail rejects 64 KB)
    //     and false-red prevention (100 KB free krn_heap_range + 4 KB derived tail accepts 32 KB).
    {
        string pyTestsDir = Path.Combine(nuttxRoot, "tools", "CSConfig", "Tests");
        var tempTier = Directory.CreateTempSubdirectory("csconfig-tier-e2e-");
        try
        {
            // False-green scenario: 256 KB MIXED_SRAM, krn_heap_range = 128 KB -> 128 KB derived tail;
            // .bss consumes 112 KB of krn_heap_range -> only 16 KB free in krn_heap_range -> 64 KB omitted-domain slice MUST FAIL!
            var fgChip = new MixedKrnTailChip(totalWinBytes: 256 * 1024, krnBytes: 128 * 1024);
            var fgProfile = HardwareProfile.From(new SyntheticChipBoard(
                "tier-false-green", fgChip, devices: [new DummyStorageNode("omitted_64k", null, 64u * 1024u)]));
            string fgSpecJson = OnChipHeapSpecEmitter.Emit(fgProfile);
            using (var fgDoc = JsonDocument.Parse(fgSpecJson))
            {
                var entry = fgDoc.RootElement.GetProperty("board_budgets")[0].GetProperty("budgets")[0];
                Check(entry.TryGetProperty("tier", out var tierProp) && tierProp.GetString() == "onchip_fast" &&
                      !entry.TryGetProperty("window", out _),
                    $"Omitted-domain CRefStorage must emit 'tier':'onchip_fast' without 'window':\n{fgSpecJson}");
            }
            string fgSpecPath = Path.Combine(tempTier.FullName, "fg_spec.json");
            File.WriteAllText(fgSpecPath, fgSpecJson);

            // False-red scenario: 132 KB MIXED_SRAM, krn_heap_range = 128 KB -> only 4 KB derived tail;
            // .bss consumes 28 KB of krn_heap_range -> 100 KB free in krn_heap_range -> 32 KB omitted-domain slice MUST PASS!
            var frChip = new MixedKrnTailChip(totalWinBytes: 132 * 1024, krnBytes: 128 * 1024);
            var frProfile = HardwareProfile.From(new SyntheticChipBoard(
                "tier-false-red", frChip, devices: [new DummyStorageNode("omitted_32k", null, 32u * 1024u)]));
            string frSpecJson = OnChipHeapSpecEmitter.Emit(frProfile);
            string frSpecPath = Path.Combine(tempTier.FullName, "fr_spec.json");
            File.WriteAllText(frSpecPath, frSpecJson);

            string pyTierScript = """
                import json, sys
                from pathlib import Path
                sys.path.insert(0, sys.argv[1])
                import test_patch_onchip_heaps as t
                import patch_onchip_heaps as p

                # 1. False-green prevention: 16 KB free krn_heap_range + 128 KB derived tail MUST REJECT 64 KB tier='onchip_fast'
                fg_spec = json.loads(Path(sys.argv[2]).read_text(encoding="utf-8"))
                elf_fg, _ = t.build_synthetic_elf(
                    p.ELFCLASS32,
                    extra_sections=[(".bss", t.SHT_NOBITS, t.SHF_ALLOC | t.SHF_WRITE, 0x24000000, 112 * 1024)],
                )
                try:
                    p.patch_elf_bytes(elf_fg, fg_spec)
                except p.PatchError as exc:
                    assert "OSCFG_MEMORY_BUDGET" in str(exc) and "onchip_fast" in str(exc), str(exc)
                else:
                    raise AssertionError("Expected OSCFG_MEMORY_BUDGET: 64 KB omitted-domain must NOT spill into 128 KB derived tail")

                # 2. False-red prevention: 100 KB free krn_heap_range + 4 KB derived tail MUST ACCEPT 32 KB tier='onchip_fast'
                fr_spec = json.loads(Path(sys.argv[3]).read_text(encoding="utf-8"))
                elf_fr, tbl_off = t.build_synthetic_elf(
                    p.ELFCLASS32,
                    extra_sections=[(".bss", t.SHT_NOBITS, t.SHF_ALLOC | t.SHF_WRITE, 0x24000000, 28 * 1024)],
                )
                derived, crc32, _ = p.patch_elf_bytes(elf_fr, fr_spec)
                assert len(derived) == 1 and derived[0].size == 4 * 1024, f"Unexpected derived: {derived}"
                tbl = t.unpack_table(elf_fr, tbl_off)
                assert tbl["crc32"] == crc32 == tbl["calc_crc"]
                print("TIER_E2E_OK")
                """;

            var psi = new ProcessStartInfo("python")
            {
                RedirectStandardOutput = true,
                RedirectStandardError = true,
                UseShellExecute = false
            };
            psi.ArgumentList.Add("-B");
            psi.ArgumentList.Add("-c");
            psi.ArgumentList.Add(pyTierScript);
            psi.ArgumentList.Add(pyTestsDir);
            psi.ArgumentList.Add(fgSpecPath);
            psi.ArgumentList.Add(frSpecPath);
            using var proc = Process.Start(psi) ?? throw new InvalidOperationException("Failed to start python for tier E2E test.");
            string pyOut = proc.StandardOutput.ReadToEnd();
            string pyErr = proc.StandardError.ReadToEnd();
            proc.WaitForExit();
            Check(proc.ExitCode == 0 && pyOut.Contains("TIER_E2E_OK", StringComparison.Ordinal),
                $"Omitted-domain tier='onchip_fast' E2E failed (rc={proc.ExitCode}):\nSTDOUT:\n{pyOut}\nSTDERR:\n{pyErr}");
        }
        finally
        {
            tempTier.Delete(recursive: true);
        }
    }

    // 9k. Uniform single-line strict-UTF-8 (\t/\n/\r/\x7F) on ManualHeapWindows, DmaRegionBudget.Purpose
    //     (in BOTH HardwareProfile.From AND direct OnChipHeapSpecEmitter.Emit), and StorageRequest.Name (incl. whitespace-only).
    {
        foreach (string badManual in new[] { "\tD2_SRAM", "D2\nSRAM", "D2\rSRAM", "D2_SRAM\u007F" })
        {
            ExpectSingleDmaDomainError($"ManualHeapWindows rejects single-line control char ({badManual})",
                new CustomBoard("manual-ctrl-sl", clk, [dmaEnabler], manualHeapWindows: [badManual]));
        }

        foreach (string badPurpose in new[] { "ETH\tring", "ETH\nring", "ETH\rring", "ETH\u007Fring", "ETH\u0001ring", "\uD800" })
        {
            ExpectProfileError($"DmaRegionBudget.Purpose rejects control/surrogate in HardwareProfile.From ({badPurpose})",
                new CustomBoard("bad-purpose-board", clk,
                    [new DummyDmaConsumer("eth_bad_p", [new DmaRegionBudget(PartSelection.EthDmaMasterId, 512u, 32u, badPurpose)])]),
                "OSCFG_CONFIG_MISSING");

            var mutDma = new MutableDmaConsumer("eth_mut_p", PartSelection.EthDmaMasterId, 512u, 32u, "ok_purpose");
            var mutDmaProfile = HardwareProfile.From(new CustomBoard("mut-purpose-board", clk, [mutDma]));
            mutDma.CurrentPurpose = badPurpose;
            InvalidDataException? emitPurposeEx = null;
            try
            {
                _ = OnChipHeapSpecEmitter.Emit(mutDmaProfile);
            }
            catch (InvalidDataException ex)
            {
                emitPurposeEx = ex;
            }
            Check(emitPurposeEx is not null && emitPurposeEx.Message.Contains("OSCFG_CONFIG_MISSING", StringComparison.Ordinal),
                $"Direct OnChipHeapSpecEmitter.Emit must reject invalid DmaRegionBudget.Purpose with OSCFG_CONFIG_MISSING, got: {emitPurposeEx?.Message ?? "<none>"}");
        }

        foreach (string badStorageName in new[] { "rx\tring", "rx\nring", "rx\rring", "rx\u007Fring", "   " })
        {
            ExpectProfileError($"StorageRequest.Name rejects single-line control/whitespace ({badStorageName})",
                new CustomBoard("bad-st-name", clk, [new MutableStorageNode("bad_st", badStorageName, "AXI_SRAM", 512u)]),
                "OSCFG_CONFIG_MISSING");
        }
    }

    // 9l. Multi-window krn_heap_range (SRAM_DOM_0 64 KB + SRAM_DOM_1 64 KB, ram_bytes = 128 KB) omitted-domain capacity
    //     and FamilyDmaValidation omitted-domain reachability across all overlapping RW windows.
    {
        var dualKrnChip = new SyntheticManyWindowChip(rwDmaWindowCount: 3, ramBytes: 128 * 1024);

        // 48 KB + 48 KB = 96 KB <= 128 KB krn_heap_range -> PASS (must not false-red against 64 KB SRAM_DOM_0)
        var dualFit = HardwareProfile.From(new SyntheticChipBoard(
            "dual-krn-omitted-fit",
            dualKrnChip,
            devices:
            [
                new DummyStorageNode("st_a", null, 48u * 1024u),
                new DummyStorageNode("st_b", null, 48u * 1024u)
            ]));
        dualFit.Validate();

        // 80 KB + 80 KB = 160 KB > 128 KB krn_heap_range -> FAIL with OSCFG_DMA_DOMAIN
        ExpectSingleDmaDomainError("Multi-window krn_heap_range omitted 80 KB + 80 KB > 128 KB",
            new SyntheticChipBoard(
                "dual-krn-omitted-over",
                dualKrnChip,
                devices:
                [
                    new DummyStorageNode("st_a", null, 80u * 1024u),
                    new DummyStorageNode("st_b", null, 80u * 1024u)
                ]));

        // Combined omitted (48 KB) + explicit wholly-krn SRAM_DOM_0 (48 KB) + SRAM_DOM_1 (48 KB) = 144 KB > 128 KB -> 1 OSCFG_DMA_DOMAIN
        ExpectSingleDmaDomainError("Multi-window krn_heap_range combined omitted + explicit > 128 KB",
            new SyntheticChipBoard(
                "dual-krn-combined-over",
                dualKrnChip,
                devices:
                [
                    new DummyStorageNode("st_om", null, 48u * 1024u),
                    new DummyStorageNode("st_0", "SRAM_DOM_0", 48u * 1024u),
                    new DummyStorageNode("st_1", "SRAM_DOM_1", 48u * 1024u)
                ]));

        // Multi-window krn_heap_range reachability: SRAM_DOM_0 reachable by master 2, SRAM_DOM_1 NOT reachable by master 2!
        var splitReachChip = new SplitReachDualKrnChip();
        ExpectProfileError("Multi-window krn_heap_range omitted-domain unreachable on SRAM_DOM_1",
            new SyntheticChipBoard(
                "dual-krn-split-reach",
                splitReachChip,
                devices: [new TestUartDomainNode("u_split", splitReachChip, TransportMode.Dma, rxDmaMasterId: 2u, rxMemoryDomain: null)]),
            "OSCFG_DMA_DOMAIN");
    }

    // 9m. Partial krn_heap_range (MIXED_SRAM 256 KB, ram_bytes = 128 KB) omitted-domain capacity:
    //     48 KB + 48 KB = 96 KB PASSES; 80 KB + 80 KB = 160 KB FAILS with OSCFG_DMA_DOMAIN (no false-green against 256 KB window).
    {
        var partialChip = new MixedKrnTailChip(totalWinBytes: 256 * 1024, krnBytes: 128 * 1024);
        var partialFit = HardwareProfile.From(new SyntheticChipBoard(
            "partial-krn-omitted-fit",
            partialChip,
            devices:
            [
                new DummyStorageNode("st_a", null, 48u * 1024u),
                new DummyStorageNode("st_b", null, 48u * 1024u)
            ]));
        partialFit.Validate();

        ExpectSingleDmaDomainError("Partial krn_heap_range omitted 80 KB + 80 KB > 128 KB (no false-green)",
            new SyntheticChipBoard(
                "partial-krn-omitted-over",
                partialChip,
                devices:
                [
                    new DummyStorageNode("st_a", null, 80u * 1024u),
                    new DummyStorageNode("st_b", null, 80u * 1024u)
                ]));
    }

    // 9n. Defect 5: Multi-slice overflow on unbacked base DTCM (96 KB + 96 KB > 128 KB) and base ManualHeapWindows
    //     emits ONLY the unbacked-domain diagnostics and ZERO cascading "Combined storage ... exceeds window size" error!
    {
        InvalidDataException? dtcmEx = null;
        try
        {
            _ = HardwareProfile.From(new CustomBoard("base-dtcm-multi-over", clk,
            [
                dmaEnabler,
                new DummyStorageNode("st_a", "DTCM", 96u * 1024u),
                new DummyStorageNode("st_b", "DTCM", 96u * 1024u)
            ]));
        }
        catch (InvalidDataException ex)
        {
            dtcmEx = ex;
        }
        Check(dtcmEx is not null &&
              dtcmEx.Message.Contains("CPU-only (MasterMask=0x0)", StringComparison.Ordinal) &&
              !dtcmEx.Message.Contains("Combined storage", StringComparison.Ordinal),
            $"Multi-slice overflow on unbacked base DTCM must NOT emit cascading Combined storage overflow, got:\n{dtcmEx?.Message ?? "<none>"}");

        InvalidDataException? baseManualEx = null;
        try
        {
            _ = HardwareProfile.From(new CustomBoard("base-manual-multi-over", clk,
            [
                dmaEnabler,
                new DummyStorageNode("st_a", "D3_SRAM4", 10u * 1024u),
                new DummyStorageNode("st_b", "D3_SRAM4", 10u * 1024u)
            ], manualHeapWindows: ["D3_SRAM4"]));
        }
        catch (InvalidDataException ex)
        {
            baseManualEx = ex;
        }
        Check(baseManualEx is not null &&
              baseManualEx.Message.Contains("listed in Firmware.ManualHeapWindows", StringComparison.Ordinal) &&
              !baseManualEx.Message.Contains("Combined storage", StringComparison.Ordinal),
            $"Multi-slice overflow on base ManualHeapWindows must NOT emit cascading Combined storage overflow, got:\n{baseManualEx?.Message ?? "<none>"}");
    }

    // 9o. Defect 3: Direct OnChipHeapSpecEmitter.Emit fail-closed on malformed ram_bytes, empty ManualHeapWindows,
    //     zero-byte CRefStorage, null CRefStorage(null!), and whitespace-only StorageRequest.Name.
    {
        // Malformed ram_bytes = "bad"
        var mutChip = new MutableIdentityChip();
        var mutChipProf = HardwareProfile.From(new SyntheticChipBoard("mut-id-board", mutChip));
        mutChip.MutableIdentity["ram_bytes"] = "bad";
        InvalidDataException? badRamEx = null;
        try { _ = OnChipHeapSpecEmitter.Emit(mutChipProf); }
        catch (InvalidDataException ex) { badRamEx = ex; }
        Check(badRamEx is not null && badRamEx.Message.Contains("OSCFG_CONFIG_MISSING", StringComparison.Ordinal),
            $"Direct OnChipHeapSpecEmitter.Emit with malformed ram_bytes='bad' must fail closed with OSCFG_CONFIG_MISSING, got: {badRamEx?.Message ?? "<none>"}");

        // Empty ManualHeapWindows = [""]
        var mutManualList = new List<string> { "D2_SRAM" };
        var mutManualProf = HardwareProfile.From(new CustomBoard("mut-manual-empty", clk, [dmaEnabler], manualHeapWindows: mutManualList));
        mutManualList.Clear();
        mutManualList.Add("");
        InvalidDataException? emptyManualEx = null;
        try { _ = OnChipHeapSpecEmitter.Emit(mutManualProf); }
        catch (InvalidDataException ex) { emptyManualEx = ex; }
        Check(emptyManualEx is not null && emptyManualEx.Message.Contains("OSCFG_DMA_DOMAIN", StringComparison.Ordinal),
            $"Direct OnChipHeapSpecEmitter.Emit with empty ManualHeapWindows=[''] must fail closed with OSCFG_DMA_DOMAIN, got: {emptyManualEx?.Message ?? "<none>"}");

        // Zero-byte CRefStorage
        var mutZeroNode = new MutableStorageNode("mut_zero", "ok_ring", "D3_SRAM4", 512u);
        var mutZeroProf = HardwareProfile.From(new CustomBoard("mut-zero-board", clk, [dmaEnabler, mutZeroNode]));
        mutZeroNode.CurrentBytes = 0u;
        InvalidDataException? zeroBytesEx = null;
        try { _ = OnChipHeapSpecEmitter.Emit(mutZeroProf); }
        catch (InvalidDataException ex) { zeroBytesEx = ex; }
        Check(zeroBytesEx is not null && zeroBytesEx.Message.Contains("OSCFG_CONFIG_MISSING", StringComparison.Ordinal),
            $"Direct OnChipHeapSpecEmitter.Emit with zero-byte CRefStorage must fail closed with OSCFG_CONFIG_MISSING, got: {zeroBytesEx?.Message ?? "<none>"}");

        // Null CRefStorage(null!)
        var mutNullNode = new MutableStorageNode("mut_null", "ok_ring", "D3_SRAM4", 512u);
        var mutNullProf = HardwareProfile.From(new CustomBoard("mut-null-board", clk, [dmaEnabler, mutNullNode]));
        mutNullNode.EmitNullStorageRef = true;
        InvalidDataException? nullStEx = null;
        try { _ = OnChipHeapSpecEmitter.Emit(mutNullProf); }
        catch (InvalidDataException ex) { nullStEx = ex; }
        Check(nullStEx is not null && nullStEx.Message.Contains("OSCFG_CONFIG_MISSING", StringComparison.Ordinal),
            $"Direct OnChipHeapSpecEmitter.Emit with CRefStorage(null!) must fail closed with OSCFG_CONFIG_MISSING, got: {nullStEx?.Message ?? "<none>"}");

        // Whitespace-only StorageRequest.Name = "   "
        var mutWsNode = new MutableStorageNode("mut_ws", "ok_ring", "D3_SRAM4", 512u);
        var mutWsProf = HardwareProfile.From(new CustomBoard("mut-ws-board", clk, [dmaEnabler, mutWsNode]));
        mutWsNode.CurrentStorageName = "   ";
        InvalidDataException? wsNameEx = null;
        try { _ = OnChipHeapSpecEmitter.Emit(mutWsProf); }
        catch (InvalidDataException ex) { wsNameEx = ex; }
        Check(wsNameEx is not null && wsNameEx.Message.Contains("OSCFG_CONFIG_MISSING", StringComparison.Ordinal),
            $"Direct OnChipHeapSpecEmitter.Emit with whitespace-only StorageRequest.Name='   ' must fail closed with OSCFG_CONFIG_MISSING, got: {wsNameEx?.Message ?? "<none>"}");
    }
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
    bool allowNullManualHeapWindows = false,
    IReadOnlyList<MemoryWindow>? externalWindows = null) : BoardDefinition
{
    public override string Name => name;
    public override IChip Chip => STM32H723ZGT6.Chip;
    public override IClockPlan Clock => clock;
    public override IEnumerable<IDeviceNode> Devices => devices;
    public override IReadOnlyList<MemoryWindow> ExternalMemoryWindows => externalWindows ?? [];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 64 * 1024),
        ManualHeapWindows = allowNullManualHeapWindows ? manualHeapWindows! : (manualHeapWindows ?? [])
    };
}

sealed class DummyDmaConsumer(string name, IReadOnlyList<DmaRegionBudget> budgets) : IDeviceNode, IDmaRegionConsumer, IExtraConfigNode
{
    private static readonly DriverRef DummyDriver = new(
        Symbol: "dummy_dma_driver",
        Compatible: "test,dummy-dma",
        Header: "<nuttx/typed/dma.h>",
        ConfigSymbol: "OS_DMA",
        Family: NoneFamily.Ref,
        ConfigSchema: new CStruct(new CType("uint32_t", "<stdint.h>"), []));

    public bool RequireDmaSymbol { get; init; }
    public IReadOnlyList<string> ExtraConfigSymbols => RequireDmaSymbol ? ["OS_DMA"] : [];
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

sealed class DummyStorageNode : IDeviceNode
{
    private static readonly CStruct Schema = new(
        new CType("dummy_storage_cfg_t", "<stdint.h>"),
        [new CField("buf", new CRefStorage(new StorageRequest("proto_buf", 64u, 32u)))]);

    private static readonly DriverRef DummyDriver = new(
        Symbol: "dummy_storage_driver",
        Compatible: "test,dummy-storage",
        Header: "<stdint.h>",
        ConfigSymbol: "TYPED_DRIVER_FRAMEWORK",
        Family: NoneFamily.Ref,
        ConfigSchema: Schema);

    private readonly StorageRequest req;

    public DummyStorageNode(string name, string? memoryDomain, uint bytes)
    {
        Name = name;
        req = new StorageRequest($"{name}_buf", bytes, 32u, memoryDomain);
    }

    public string Name { get; }
    public DriverRef Driver => DummyDriver;
    public FamilyRef Family => NoneFamily.Ref;
    public InitLevel Level => InitLevel.Bus;
    public IDeviceNode? Parent => null;
    public SourceRef Source => new("BdmaMemoryChecks.cs", Name);
    public IEnumerable<ResourceUse> Resources => [];
    public IEnumerable<StorageRequest> Storage => [req];
    public CValue HwConfig => new CStruct(Schema.Type, [new CField("buf", new CRefStorage(req))]);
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
    public SyntheticManyWindowChip(int rwDmaWindowCount, int ramBytes = 65536)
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
        Identity = new Dictionary<string, string>(StringComparer.Ordinal)
        {
            ["arch_family"] = "arm",
            ["part"] = "SYNTH20",
            ["ram_base"] = "0x24000000",
            ["ram_bytes"] = ramBytes.ToString()
        };
    }

    public string Name => "SYNTH20";
    public string Architecture => "arm";
    public IReadOnlyDictionary<string, string> Identity { get; }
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

sealed class SyntheticChipBoard(
    string name,
    IChip chip,
    IReadOnlyList<IDeviceNode>? devices = null,
    IReadOnlyList<string>? manualHeapWindows = null) : BoardDefinition
{
    public override string Name => name;
    public override IChip Chip => chip;
    public override IClockPlan Clock => new SyntheticClockPlan();
    public override IEnumerable<IDeviceNode> Devices => devices ?? [];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 64 * 1024),
        ManualHeapWindows = manualHeapWindows ?? []
    };
}

sealed class MixedKrnTailChip : IChip
{
    public MixedKrnTailChip(int totalWinBytes, int krnBytes)
    {
        MemoryWindows =
        [
            new("FLASH", 0x0800_0000UL, 0x0800_0000UL, 1024UL * 1024UL, 0UL, MemoryAccess.ReadExecute, CachePolicy.WriteBack, 32),
            new("MIXED_SRAM", 0x2400_0000UL, 0x2400_0000UL, (ulong)totalWinBytes, 1UL << 2, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32)
        ];
        Identity = new Dictionary<string, string>(StringComparer.Ordinal)
        {
            ["arch_family"] = "arm",
            ["part"] = "SYNTH_MIXED",
            ["ram_base"] = "0x24000000",
            ["ram_bytes"] = krnBytes.ToString()
        };
    }

    public string Name => "SYNTH_MIXED";
    public string Architecture => "arm";
    public IReadOnlyDictionary<string, string> Identity { get; }
    public IReadOnlyList<MemoryWindow> MemoryWindows { get; }
    public IReadOnlyList<IProviderNode> Providers => [];
}

sealed class MutableStorageNode : IDeviceNode
{
    private static readonly CStruct Schema = new(
        new CType("mut_storage_cfg_t", "<stdint.h>"),
        [new CField("buf", new CRefStorage(new StorageRequest("proto_mut", 64u, 32u)))]);

    private static readonly DriverRef DummyDriver = new(
        Symbol: "mut_storage_driver",
        Compatible: "test,mut-storage",
        Header: "<stdint.h>",
        ConfigSymbol: "TYPED_DRIVER_FRAMEWORK",
        Family: NoneFamily.Ref,
        ConfigSchema: Schema);

    private StorageRequest? cachedReq;

    public MutableStorageNode(string name, string storageName, string? memoryDomain, uint bytes)
    {
        Name = name;
        CurrentStorageName = storageName;
        CurrentMemoryDomain = memoryDomain;
        CurrentBytes = bytes;
    }

    public string Name { get; }
    public string CurrentStorageName { get; set; }
    public string? CurrentMemoryDomain { get; set; }
    public uint CurrentBytes { get; set; }
    public bool EmitNullStorageRef { get; set; }
    private StorageRequest Req => StorageRequest.GetOrRebuild(ref cachedReq, CurrentStorageName, CurrentBytes, 32u, CurrentMemoryDomain);
    public DriverRef Driver => DummyDriver;
    public FamilyRef Family => NoneFamily.Ref;
    public InitLevel Level => InitLevel.Bus;
    public IDeviceNode? Parent => null;
    public SourceRef Source => new("BdmaMemoryChecks.cs", Name);
    public IEnumerable<ResourceUse> Resources => [];
    public IEnumerable<StorageRequest> Storage => [Req];
    public CValue HwConfig => new CStruct(Schema.Type, [new CField("buf", new CRefStorage(EmitNullStorageRef ? null! : Req))]);
    public CValue FamilyConfig => CNull.Value;
    public void Validate(ValidationContext ctx) { }
}

sealed class MutableDmaConsumer(string name, uint masterId, uint bytes, uint alignBytes, string purpose) : IDeviceNode, IDmaRegionConsumer, IExtraConfigNode
{
    private static readonly DriverRef DummyDriver = new(
        Symbol: "mut_dma_driver",
        Compatible: "test,mut-dma",
        Header: "<nuttx/typed/dma.h>",
        ConfigSymbol: "OS_DMA",
        Family: NoneFamily.Ref,
        ConfigSchema: new CStruct(new CType("uint32_t", "<stdint.h>"), []));

    public string CurrentPurpose { get; set; } = purpose;
    public IReadOnlyList<string> ExtraConfigSymbols => ["OS_DMA"];
    public string Name => name;
    public DriverRef Driver => DummyDriver;
    public FamilyRef Family => NoneFamily.Ref;
    public InitLevel Level => InitLevel.Bus;
    public IDeviceNode? Parent => null;
    public SourceRef Source => new("BdmaMemoryChecks.cs", name);
    public IReadOnlyList<DmaRegionBudget> DmaRegionBudgets => [new DmaRegionBudget(masterId, bytes, alignBytes, CurrentPurpose)];
    public IEnumerable<ResourceUse> Resources => [];
    public IEnumerable<StorageRequest> Storage => [];
    public CValue HwConfig => new CStruct(DummyDriver.ConfigType, []);
    public CValue FamilyConfig => CNull.Value;
    public void Validate(ValidationContext ctx) { }
}

sealed class MutableIdentityChip : IChip
{
    public Dictionary<string, string> MutableIdentity { get; } = new(StringComparer.Ordinal)
    {
        ["arch_family"] = "arm",
        ["part"] = "SYNTH_MUT",
        ["ram_base"] = "0x24000000",
        ["ram_bytes"] = "65536"
    };

    public string Name => "SYNTH_MUT";
    public string Architecture => "arm";
    public IReadOnlyDictionary<string, string> Identity => MutableIdentity;
    public IReadOnlyList<MemoryWindow> MemoryWindows { get; } =
    [
        new("FLASH", 0x0800_0000UL, 0x0800_0000UL, 1024UL * 1024UL, 0UL, MemoryAccess.ReadExecute, CachePolicy.WriteBack, 32),
        new("SRAM0", 0x2400_0000UL, 0x2400_0000UL, 65536UL, 1UL << 2, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32)
    ];
    public IReadOnlyList<IProviderNode> Providers => [];
}

sealed class SplitReachDualKrnChip : IChip
{
    public string Name => "SYNTH_SPLIT_KRN";
    public string Architecture => "arm";
    public IReadOnlyDictionary<string, string> Identity { get; } = new Dictionary<string, string>(StringComparer.Ordinal)
    {
        ["arch_family"] = "arm",
        ["part"] = "SYNTH_SPLIT_KRN",
        ["ram_base"] = "0x24000000",
        ["ram_bytes"] = "131072"
    };
    public IReadOnlyList<MemoryWindow> MemoryWindows { get; } =
    [
        new("FLASH", 0x0800_0000UL, 0x0800_0000UL, 1024UL * 1024UL, 0UL, MemoryAccess.ReadExecute, CachePolicy.WriteBack, 32),
        new("SRAM_DOM_0", 0x2400_0000UL, 0x2400_0000UL, 65536UL, 1UL << 2, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32),
        new("SRAM_DOM_1", 0x2401_0000UL, 0x2401_0000UL, 65536UL, 1UL << 1, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32)
    ];
    public IReadOnlyList<IProviderNode> Providers => [];
}

sealed record TestUartDomainNode : UartNodeBase
{
    private static readonly DriverRef TestDriver = new(
        Symbol: "test_uart_dom_drv",
        Compatible: "test,uart-dom",
        Header: "<stdint.h>",
        ConfigSymbol: "OS_UART",
        Family: UartFamily.Ref,
        ConfigSchema: new CStruct(new CType("test_uart_dom_cfg_t", "<stdint.h>"), []),
        SupportsPoll: true,
        SupportsIrq: true,
        SupportsDma: true);

    private readonly IChip testChip;
    private readonly TransportMode rxMode;
    private readonly uint? rxMid;
    private readonly string? rxDomain;

    public TestUartDomainNode(string name, IChip chip, TransportMode rxTransport, uint? rxDmaMasterId, string? rxMemoryDomain)
        : base(name, new SourceRef("BdmaMemoryChecks.cs", name))
    {
        testChip = chip;
        rxMode = rxTransport;
        rxMid = rxDmaMasterId;
        rxDomain = rxMemoryDomain;
        RxMode = UartRx.Raw(ringBytes: 512u);
    }

    protected override IChip? Chip => testChip;
    public override DriverRef Driver => TestDriver;
    public override TransportMode TxTransport => TransportMode.Poll;
    public override TransportMode RxTransport => rxMode;
    protected override uint? RxDmaMasterId => rxMid;
    protected override string? RxRingMemoryDomain => rxDomain;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => new CStruct(TestDriver.ConfigType, []);
}

sealed record TestCanDomainNode : CanBusNodeBase
{
    private static readonly DriverRef TestDriver = new(
        Symbol: "test_can_dom_drv",
        Compatible: "test,can-dom",
        Header: "<stdint.h>",
        ConfigSymbol: "OS_CAN",
        Family: CanFamily.Ref,
        ConfigSchema: new CStruct(new CType("test_can_dom_cfg_t", "<stdint.h>"), []),
        SupportsPoll: false,
        SupportsIrq: true,
        SupportsDma: false);

    private readonly IChip testChip;
    private readonly string? rxDomain;

    public TestCanDomainNode(string name, IChip chip, string? rxMemoryDomain)
        : base(name, new SourceRef("BdmaMemoryChecks.cs", name))
    {
        testChip = chip;
        rxDomain = rxMemoryDomain;
    }

    protected override IChip? Chip => testChip;
    public override DriverRef Driver => TestDriver;
    public override uint NominalBps => 500_000u;
    public override uint DataBps => 500_000u;
    public override byte MaxPayloadBytes => 8;
    public override bool FdEnabled => false;
    public override bool BrsEnabled => false;
    public override TransportMode Transport => TransportMode.Irq;
    protected override string? RxRingMemoryDomain => rxDomain;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => new CStruct(TestDriver.ConfigType, []);
}

sealed record TestUsbDevDomainNode : UsbDevNodeBase
{
    private static readonly DriverRef TestDriver = new(
        Symbol: "test_usb_dom_drv",
        Compatible: "test,usb-dom",
        Header: "<stdint.h>",
        ConfigSymbol: "OS_USB_DEV",
        Family: UsbDevFamily.Ref,
        ConfigSchema: new CStruct(new CType("test_usb_dom_cfg_t", "<stdint.h>"), []),
        SupportsPoll: false,
        SupportsIrq: true,
        SupportsDma: true);

    private readonly IChip testChip;
    private readonly TransportMode transport;
    private readonly uint? dmaMid;

    public TestUsbDevDomainNode(string name, IChip chip, TransportMode transport, uint? dmaMasterId, string? bufferMemoryDomain)
        : base(name, new SourceRef("BdmaMemoryChecks.cs", name))
    {
        testChip = chip;
        this.transport = transport;
        dmaMid = dmaMasterId;
        BufferMemoryDomain = bufferMemoryDomain;
    }

    protected override IChip? Chip => testChip;
    public override DriverRef Driver => TestDriver;
    public override UsbPhyKind PhyKind => UsbPhyKind.EmbeddedFs;
    public override TransportMode Transport => transport;
    public override byte MaxDeviceEndpoints => 4;
    protected override uint? TxDmaMasterId => dmaMid;
    protected override uint? RxDmaMasterId => dmaMid;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => new CStruct(TestDriver.ConfigType, []);
}
