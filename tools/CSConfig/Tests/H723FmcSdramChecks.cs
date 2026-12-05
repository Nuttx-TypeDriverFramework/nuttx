#:project ../Config/CSConfig.Config.csproj
#:project ../Hardware/CSConfig.Hardware.csproj
#:project ../Codegen/CSConfig.Codegen.csproj
#:project ../Hosting/CSConfig.Hosting.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:project ../../../../modules/ST/soc/stm32/h7/host/Stm32H7Host.csproj
#:property PublishAot=false
using System.Text.Json;
using CSConfig.Hardware;
using CSConfig.NuttX;
using CSConfig.NuttX.Families;
using CSConfig.NuttX.Families.Usb;
using ST.STM32.STM32H7;
using ST.STM32.STM32H7.Host;
using ST.STM32.STM32H7.STM32H723;

string repoRoot = args.Length >= 1 && Directory.Exists(Path.Combine(args[0], "modules"))
    ? Path.GetFullPath(args[0])
    : Directory.GetCurrentDirectory();
string nuttxRoot = Path.Combine(repoRoot, "nuttx");
var chip = STM32H723ZGT6.Chip;

TestFmcClockSourcesAndPll2Relaxation(chip);
TestValid16BitBank1AndCodegen(chip, nuttxRoot);
TestRealIcsBoardAndDerivedBoardB(repoRoot, nuttxRoot);
TestPureHardwareWindowPermissionsAndZeroHeapPolicy(chip);
TestDualBankParentTopologyAndConsistency(chip);
TestHeavyMainBoardAlsoSupportWithSdramDerivedBoard(chip);
TestStandaloneNoneFamilyOnlyBoard(chip);
TestDriverCapacityForNoneFamily(chip);
TestNegativeValidationGates(chip);

Console.WriteLine("All H723FmcSdramChecks passed.");
return 0;

static void Assert(bool condition, string message)
{
    if (!condition)
        throw new InvalidOperationException("Assertion failed: " + message);
}

static void ExpectProfileError(string label, BoardDefinition main, string expectedFragment,
    IReadOnlyList<(BoardDefinition Board, string SourceFile)>? derived = null)
{
    try
    {
        var profile = HardwareProfile.From(main, derivedBoards: derived, mainSourceFile: "board.cs");
        profile.Validate();
        var allDevs = profile.MainPlatform.Devices
            .Concat(profile.DerivedBoards.SelectMany(d => d.Platform.Devices))
            .ToArray();
        _ = profile.MainPlatform.Chip.BuildFirmwareObjects(profile.MainPlatform, allDevs);
    }
    catch (InvalidDataException ex) when (ex.Message.Contains(expectedFragment, StringComparison.Ordinal))
    {
        return;
    }
    catch (InvalidDataException ex)
    {
        throw new InvalidOperationException(
            $"[{label}] Wrong error message: expected '{expectedFragment}', got '{ex.Message}'.");
    }

    throw new InvalidOperationException($"[{label}] Expected failure containing '{expectedFragment}', but succeeded.");
}

static H723ClockPlan MakeClockPlan(
    FmcClockSource fmcSource = FmcClockSource.Pll2R,
    SdmmcClockSource sdmmcSource = SdmmcClockSource.Pll2R,
    UsbClockSource usbSource = UsbClockSource.None,
    uint pll2M = 4,
    uint pll2N = 200,
    uint pll2R = 2,
    uint? pll1Q = null,
    SystemClockSource sysSource = SystemClockSource.Pll1P) => new()
{
    HseCrystalHz = 8_000_000,
    Pll1Source = Pll1ClockSource.HseCrystal,
    Pll1M = 4,
    Pll1N = 275,
    Pll1P = 1,
    Pll1Q = pll1Q,
    Pll2M = pll2M,
    Pll2N = pll2N,
    Pll2R = pll2R,
    SdmmcSource = sdmmcSource,
    UsbSource = usbSource,
    FmcSource = fmcSource,
    SystemSource = sysSource,
    CpuDivider = 1,
    AhbDivider = 2,
    Apb1Divider = 2,
    Apb2Divider = 2,
    Apb3Divider = 2,
    Apb4Divider = 2
};

static Stm32H7FmcSdramNode CreateIcsV13Sdram(
    PartSelection chip,
    Stm32H7ClockPlanAdapter clk,
    string name = "sdram0",
    FmcSdramBank bank = FmcSdramBank.Bank1,
    ChipPin? d8Override = null,
    ChipPin? sdneOverride = null,
    ChipPin? sdckeOverride = null,
    FmcSdramTiming? timingOverride = null,
    byte rowBits = 13,
    byte internalBanks = 4,
    byte sdClockDivider = 2,
    byte readPipeDelay = 1,
    uint refreshPeriodMs = 64,
    ushort? refreshCount = null,
    bool writeProtection = false,
    bool allowExecute = false)
{
    ChipPin[] fullAddr =
    [
        chip.PF0,  chip.PF1,  chip.PF2,  chip.PF3,  chip.PF4,  chip.PF5,
        chip.PF12, chip.PF13, chip.PF14, chip.PF15, chip.PG0,  chip.PG1,
        chip.PG2
    ];
    ChipPin[] fullBa = [chip.PG4, chip.PG5];

    return Stm32H7FmcSdram.Create16Bit(
        name, chip, clk, chip.FMC,
        bank: bank,
        address: fullAddr[..rowBits],
        bankAddress: internalBanks == 2 ? fullBa[..1] : fullBa,
        data:
        [
            chip.PD14, chip.PD15, chip.PD0,  chip.PD1,
            chip.PE7,  chip.PE8,  chip.PE9,  chip.PE10,
            d8Override ?? chip.PA4, chip.PA5, chip.PE13, chip.PE14,
            chip.PE15, chip.PD8,  chip.PD9,  chip.PD10
        ],
        byteMasks: [chip.PE0, chip.PE1],
        sdclk: chip.PG8,
        sdcke: sdckeOverride ?? chip.PC3_C,
        sdne: sdneOverride ?? chip.PC2_C,
        sdnras: chip.PF11,
        sdncas: chip.PG15,
        sdnwe: chip.PC0,
        columnBits: 9,
        rowBits: rowBits,
        internalBanks: internalBanks,
        timing: timingOverride ?? new FmcSdramTiming(
            LoadToActive: 2, ExitSelfRefresh: 8, SelfRefresh: 5,
            RowCycle: 7, WriteRecovery: 3, RpDelay: 2, RcdDelay: 2),
        sdClockDivider: sdClockDivider,
        casLatency: 2,
        readBurst: true,
        readPipeDelay: readPipeDelay,
        refreshPeriodMs: refreshPeriodMs,
        refreshCount: refreshCount,
        autoRefreshNum: 8,
        cachePolicy: CachePolicy.WriteBack,
        writeProtection: writeProtection,
        allowExecute: allowExecute);
}

static void TestFmcClockSourcesAndPll2Relaxation(PartSelection chip)
{
    // 1. Default D1Hclk (275 MHz) -> valid, emits STM32H7_FMC_CLK_D1HCLK
    var d1Plan = MakeClockPlan(FmcClockSource.D1Hclk, SdmmcClockSource.None, pll2M: 0, pll2N: 0, pll2R: 0);
    d1Plan.Validate();
    Assert(d1Plan.FmcKerHz == 275_000_000u, $"D1Hclk FmcKerHz expected 275 MHz, got {d1Plan.FmcKerHz}.");
    Assert(d1Plan.FmcKernelHz(chip.FMC) == 275_000_000u, "FmcKernelHz(FMC) mismatch for D1Hclk.");
    var d1Struct = (CStruct)Stm32H7Clock.From(d1Plan).Config;
    Assert(((CIdent)d1Struct.Fields.Single(f => f.Name == "fmc_source").Value).Name == "STM32H7_FMC_CLK_D1HCLK",
        "D1Hclk must emit STM32H7_FMC_CLK_D1HCLK.");
    int usbIdx = d1Struct.Fields.ToList().FindIndex(f => f.Name == "usb_source");
    int fmcIdx = d1Struct.Fields.ToList().FindIndex(f => f.Name == "fmc_source");
    Assert(usbIdx >= 0 && fmcIdx == usbIdx + 1, "fmc_source must immediately follow usb_source in g_stm32h7_clock_config.");

    // 2. Pll2R WITHOUT SdmmcSource = Pll2R (relaxed PLL2 gating!)
    var pll2OnlyPlan = MakeClockPlan(FmcClockSource.Pll2R, SdmmcClockSource.None, pll2M: 4, pll2N: 200, pll2R: 2);
    pll2OnlyPlan.Validate();
    Assert(pll2OnlyPlan.FmcKerHz == 200_000_000u, $"PLL2R FmcKerHz expected 200 MHz, got {pll2OnlyPlan.FmcKerHz}.");
    var pll2Struct = (CStruct)Stm32H7Clock.From(pll2OnlyPlan).Config;
    Assert(((CIdent)pll2Struct.Fields.Single(f => f.Name == "fmc_source").Value).Name == "STM32H7_FMC_CLK_PLL2R",
        "Pll2R must emit STM32H7_FMC_CLK_PLL2R.");

    // 3. Pll1Q source (550 MHz VCO / 4 = 137.5 MHz)
    var pll1qPlan = MakeClockPlan(FmcClockSource.Pll1Q, SdmmcClockSource.None, pll2M: 0, pll2N: 0, pll2R: 0, pll1Q: 4);
    pll1qPlan.Validate();
    Assert(pll1qPlan.FmcKerHz == 137_500_000u, $"PLL1Q FmcKerHz expected 137.5 MHz, got {pll1qPlan.FmcKerHz}.");
    var pll1qStruct = (CStruct)Stm32H7Clock.From(pll1qPlan).Config;
    Assert(((CIdent)pll1qStruct.Fields.Single(f => f.Name == "fmc_source").Value).Name == "STM32H7_FMC_CLK_PLL1Q",
        "Pll1Q must emit STM32H7_FMC_CLK_PLL1Q.");

    // 4. Clkp source (64 MHz HSI default)
    var clkpPlan = MakeClockPlan(FmcClockSource.Clkp, SdmmcClockSource.None, pll2M: 0, pll2N: 0, pll2R: 0);
    clkpPlan.Validate();
    Assert(clkpPlan.FmcKerHz == 64_000_000u, $"Clkp FmcKerHz expected 64 MHz, got {clkpPlan.FmcKerHz}.");
    var clkpStruct = (CStruct)Stm32H7Clock.From(clkpPlan).Config;
    Assert(((CIdent)clkpStruct.Fields.Single(f => f.Name == "fmc_source").Value).Name == "STM32H7_FMC_CLK_CLKP",
        "Clkp must emit STM32H7_FMC_CLK_CLKP.");

    // 5. Pll2R with unconfigured PLL2 (0 dividers) must fail
    bool badPll2 = false;
    try { MakeClockPlan(FmcClockSource.Pll2R, SdmmcClockSource.None, pll2M: 0, pll2N: 0, pll2R: 0).Validate(); }
    catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_CLOCK", StringComparison.Ordinal)) { badPll2 = true; }
    Assert(badPll2, "FmcSource=Pll2R with zero PLL2 dividers must fail OSCFG_CLOCK.");

    // 6. Pll1Q with SystemSource=Hsi must fail
    bool badPll1q = false;
    try { MakeClockPlan(FmcClockSource.Pll1Q, SdmmcClockSource.None, pll2M: 0, pll2N: 0, pll2R: 0, sysSource: SystemClockSource.Hsi).Validate(); }
    catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_CLOCK", StringComparison.Ordinal)) { badPll1q = true; }
    Assert(badPll1q, "FmcSource=Pll1Q with SystemSource=Hsi must fail OSCFG_CLOCK.");
}

static void TestValid16BitBank1AndCodegen(PartSelection chip, string nuttxRoot)
{
    var clk = Stm32H7Clock.From(MakeClockPlan(FmcClockSource.Pll2R, SdmmcClockSource.Pll2R));
    var board = new FmcTestBoard(chip, clk, () =>
    [
        CreateIcsV13Sdram(chip, clk),
        Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())
    ]);

    var profile = HardwareProfile.From(board, mainSourceFile: "board.cs");
    profile.Validate();

    var sdram = profile.MainPlatform.Devices.OfType<Stm32H7FmcSdramNode>().Single();
    Assert(sdram.Family == NoneFamily.Ref, "sdram0 Family must be NoneFamily.Ref.");
    Assert(sdram.Level == InitLevel.SocCore, "sdram0 InitLevel must be SocCore (10).");
    Assert(sdram.Driver.Compatible == "st,stm32h7-fmc-sdram", "sdram0 compatible mismatch.");
    Assert(sdram.Driver.Symbol == "stm32h7_fmc_sdram_driver", "sdram0 driver symbol mismatch.");
    Assert(sdram.Driver.ConfigSymbol == "STM32H7_FMC_SDRAM", "sdram0 config symbol mismatch.");
    Assert(sdram.SdclkHz == 100_000_000u, $"sdram0 SdclkHz expected 100 MHz, got {sdram.SdclkHz}.");
    Assert(sdram.SizeBytes == 32UL * 1024UL * 1024UL, $"sdram0 SizeBytes expected 32 MB, got {sdram.SizeBytes}.");
    Assert(sdram.EffectiveRefreshCount == 761, $"sdram0 refresh_count expected 761, got {sdram.EffectiveRefreshCount}.");

    // Verify HwConfig 23 pure-hardware fields (zero heap policy fields!)
    var hwCfg = (CStruct)sdram.HwConfig;
    Assert(hwCfg.Fields.Count == 23, $"stm32h7_fmc_sdram_hw_config expected 23 pure-hardware fields, got {hwCfg.Fields.Count}.");
    Assert(((CInt)hwCfg.Fields.Single(f => f.Name == "cpu_base").Value).Value == 0xC0000000UL, "cpu_base mismatch.");
    Assert(((CInt)hwCfg.Fields.Single(f => f.Name == "size_bytes").Value).Value == 32UL * 1024UL * 1024UL, "size_bytes mismatch.");
    Assert(((CInt)hwCfg.Fields.Single(f => f.Name == "refresh_count").Value).Value == 761UL, "refresh_count mismatch.");
    Assert(((CInt)hwCfg.Fields.Single(f => f.Name == "read_pipe_delay").Value).Value == 1UL, "read_pipe_delay mismatch.");
    Assert(((CIdent)hwCfg.Fields.Single(f => f.Name == "cache_policy").Value).Name == "OS_CACHE_POLICY_WRITE_BACK", "cache_policy mismatch.");
    Assert(((CBool)hwCfg.Fields.Single(f => f.Name == "read_burst").Value).Value, "read_burst mismatch.");
    Assert(!((CBool)hwCfg.Fields.Single(f => f.Name == "write_protection").Value).Value, "write_protection mismatch.");
    Assert(!((CBool)hwCfg.Fields.Single(f => f.Name == "allow_execute").Value).Value, "allow_execute mismatch.");
    Assert(!hwCfg.Fields.Any(f => f.Name.StartsWith("heap_", StringComparison.Ordinal)),
        "Pure-hardware sdram0 HwConfig must contain zero heap_* policy fields.");

    // Verify resources: 1 RCC + 1 unified GPIO resource (39 packed pin specs in one standard FDT cell array)
    var resources = sdram.Resources.ToArray();
    var rccUses = resources.Where(r => ReferenceEquals(r.Provider, Stm32H7Providers.Rcc)).ToArray();
    var gpioUses = resources.Where(r => ReferenceEquals(r.Provider, Stm32H7Providers.Gpio)).ToArray();
    Assert(rccUses.Length == 1, $"Expected 1 RCC resource, got {rccUses.Length}.");
    Assert(gpioUses.Length == 1, $"Expected 1 unified GPIO resource (<=64 pins), got {gpioUses.Length}.");

    var gCfg = (CStruct)gpioUses[0].Config;
    var allPinSpecs = ((CArray)gCfg.Fields.Single(f => f.Name == "pins").Value).Items
        .Select(x => (uint)((CInt)x).Value)
        .ToList();
    Assert(allPinSpecs.Count == 39, $"Expected 39 total 16-bit SDRAM pins, got {allPinSpecs.Count}.");
    Assert(((CInt)gCfg.Fields.Single(f => f.Name == "pin_count").Value).Value == 39UL,
        "SDRAM GPIO resource pin_count must be 39.");

    // Verify PA4/PA5 (AF12, analog_switch=false) and PC2_C/PC3_C (AF12, analog_switch=true)
    static uint FindPin(List<uint> specs, uint portIndex, uint line) =>
        specs.Single(s => Stm32H7PinSpec.PortIndex(s) == portIndex && Stm32H7PinSpec.Line(s) == line);

    uint pa4 = FindPin(allPinSpecs, 0, 4);
    uint pa5 = FindPin(allPinSpecs, 0, 5);
    uint pc2c = FindPin(allPinSpecs, 2, 2);
    uint pc3c = FindPin(allPinSpecs, 2, 3);
    Assert(Stm32H7PinSpec.Alternate(pa4) == 12u && !Stm32H7PinSpec.AnalogSwitch(pa4),
        "PA4 (FMC_D8) must be AF12 with analog_switch=false.");
    Assert(Stm32H7PinSpec.Alternate(pa5) == 12u && !Stm32H7PinSpec.AnalogSwitch(pa5),
        "PA5 (FMC_D9) must be AF12 with analog_switch=false.");
    Assert(Stm32H7PinSpec.Alternate(pc2c) == 12u && Stm32H7PinSpec.AnalogSwitch(pc2c),
        "PC2_C (FMC_SDNE0) must be AF12 with analog_switch=true.");
    Assert(Stm32H7PinSpec.Alternate(pc3c) == 12u && Stm32H7PinSpec.AnalogSwitch(pc3c),
        "PC3_C (FMC_SDCKE0) must be AF12 with analog_switch=true.");

    // Verify automatically contributed FMC_SDRAM1 memory window & master mask
    var sdramWin = profile.MainPlatform.MemoryWindows.Single(w => w.Name == "FMC_SDRAM1");
    Assert(sdramWin.CpuBase == 0xC0000000UL && sdramWin.DmaBase == 0xC0000000UL &&
           sdramWin.Size == 32UL * 1024UL * 1024UL &&
           sdramWin.MasterMask == PartSelection.FmcMastersMask &&
           (sdramWin.MasterMask & (1UL << (int)PartSelection.BdmaMasterId)) == 0UL &&
           (sdramWin.MasterMask & (1UL << (int)PartSelection.Dma1MasterId)) != 0UL &&
           (sdramWin.MasterMask & (1UL << (int)PartSelection.MdmaMasterId)) != 0UL &&
           (sdramWin.MasterMask & (1UL << (int)PartSelection.Sdmmc2IdmaMasterId)) != 0UL &&
           (sdramWin.MasterMask & (1UL << (int)PartSelection.Usb1OtgHsDmaMasterId)) != 0UL &&
           sdramWin.Access == MemoryAccess.ReadWrite &&
           sdramWin.CachePolicy == CachePolicy.WriteBack &&
           sdramWin.CacheLineBytes == 32u,
        "Contributed FMC_SDRAM1 memory window geometry/masters/cache mismatch.");

    // Verify typed_firmware.c skips OS_FAMILY_NONE in g_os_families (no sizeof(void)) and emits driver + _Static_asserts
    byte[] fp = FirmwareFingerprintEmitter.ComputeBytes(profile);
    byte[] dtb = PlatformDtbWriter.Write(profile.MainPlatform, fp);
    using (var dtbDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(dtb)))
    {
        Assert(!dtbDoc.RootElement.GetProperty("root").GetProperty("nodes").TryGetProperty("memory-heaps", out _),
            "Pure-hardware SDRAM DTB must contain zero /memory-heaps nodes.");
    }
    string fwC = TypedFirmwareEmitter.Emit(profile, dtb, fp);
    Assert(!fwC.Contains("sizeof(void)", StringComparison.Ordinal) &&
           !fwC.Contains("_Alignof(void)", StringComparison.Ordinal) &&
           !fwC.Contains(".family = OS_FAMILY_NONE", StringComparison.Ordinal),
        "typed_firmware.c must skip OS_FAMILY_NONE in g_os_families[] and never emit sizeof(void).");
    Assert(fwC.Contains("stm32h7_fmc_sdram_driver", StringComparison.Ordinal) &&
           fwC.Contains("st,stm32h7-fmc-sdram", StringComparison.Ordinal) &&
           fwC.Contains("STM32H7_FMC_CLK_PLL2R", StringComparison.Ordinal) &&
           fwC.Contains("LL_AHB3_GRP1_PERIPH_FMC", StringComparison.Ordinal) &&
           fwC.Contains("RCC_PERIPHCLK_FMC", StringComparison.Ordinal) &&
           fwC.Contains("OS_CACHE_POLICY_WRITE_BACK", StringComparison.Ordinal) &&
           fwC.Contains("g_os_onchip_heaps", StringComparison.Ordinal) &&
           !fwC.Contains("STM32H7_SDRAM_HEAP_", StringComparison.Ordinal) &&
           !fwC.Contains("g_os_memory_heaps", StringComparison.Ordinal),
        "typed_firmware.c missing FMC SDRAM driver / g_os_onchip_heaps or contains deprecated heap symbols.");

    // Verify CSConfig promptless symbol STM32H7_FMC_SDRAM=y (read-only) when present
    var cfg = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", profile);
    var sym = cfg.Find("STM32H7_FMC_SDRAM");
    Assert(sym.Value == "y" && !sym.Editable, "STM32H7_FMC_SDRAM must be 'y' and read-only when sdram0 is declared.");

    // And 'n' (read-only) when absent
    var noSdramBoard = new FmcTestBoard(chip, clk, () =>
        [Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())]);
    var noSdramProfile = HardwareProfile.From(noSdramBoard, mainSourceFile: "board.cs");
    var noSdramCfg = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", noSdramProfile);
    var symOff = noSdramCfg.Find("STM32H7_FMC_SDRAM");
    Assert(symOff.Value == "n" && !symOff.Editable, "STM32H7_FMC_SDRAM must be 'n' and read-only when unused.");
}

static void TestRealIcsBoardAndDerivedBoardB(string repoRoot, string nuttxRoot)
{
    string boardManifest = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "module.json");
    string socManifest = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "module.json");
    var profile = BoardTreeLoader.Load(boardManifest, socManifest);
    profile.Validate();

    var sdram0 = profile.MainPlatform.Devices.OfType<Stm32H7FmcSdramNode>().Single(d => d.Name == "sdram0");
    Assert(sdram0.ReadPipeDelay == 1, $"ics-stm32h723zg sdram0 ReadPipeDelay must be 1 for 100 MHz margin, got {sdram0.ReadPipeDelay}.");
    Assert(sdram0.AllowExecute, "ics-stm32h723zg sdram0 must enable allowExecute=true for Path B NativeAOT.");
    var sdram0Win = profile.MainPlatform.MemoryWindows.Single(w => w.Name == "FMC_SDRAM1");
    Assert(sdram0Win.Access == MemoryAccess.ReadWriteExecute && sdram0Win.Size == 32UL * 1024UL * 1024UL,
        "ics-stm32h723zg main board FMC_SDRAM1 must be 32 MB ReadWriteExecute.");
    Assert(!profile.MainPlatform.MemoryWindows.Any(w => w.Name == "FMC_SDRAM2"),
        "ics-stm32h723zg main board must not include DNP FMC_SDRAM2 memory window.");

    var boardB = profile.DerivedBoards.Single(d => d.Platform.BoardName == "ics-stm32h723zg-b");
    Assert(!boardB.Platform.Devices.Any(d => d is Stm32H7FmcSdramNode),
        "derived board_b must not declare sdram0.");
    Assert(!boardB.Platform.MemoryWindows.Any(w => w.Name == "FMC_SDRAM1" || w.Name == "FMC_SDRAM2"),
        "derived board_b must not contain FMC_SDRAM1 or FMC_SDRAM2 in its MemoryWindows.");
    Assert(!boardB.Platform.MemoryWindows.Any(w => w.Name == "OCTOSPI1"),
        "derived board_b must not contain OCTOSPI1 (contributed strictly by ospi0 via IMemoryWindowContributor).");

    byte[] fp = FirmwareFingerprintEmitter.ComputeBytes(profile);
    byte[] boardBDtb = PlatformDtbWriter.Write(boardB.Platform, fp);
    using var bDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(boardBDtb));
    var bWins = bDoc.RootElement.GetProperty("root").GetProperty("nodes").GetProperty("memory-windows")
        .GetProperty("nodes").EnumerateObject()
        .Select(p => p.Value.GetProperty("properties").GetProperty("name").GetProperty("value").GetString())
        .ToHashSet(StringComparer.Ordinal);
    Assert(!bWins.Contains("FMC_SDRAM1") && !bWins.Contains("OCTOSPI1"),
        "board_b.dtb /memory-windows must exclude both FMC_SDRAM1 and OCTOSPI1.");

    string baseDefconfig = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "configs", "nsh", "defconfig");
    var cfg = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", profile, defconfig: baseDefconfig);
    Assert(cfg.Find("STM32H7_FMC_SDRAM").Value == "y", "ics-stm32h723zg:nsh must derive STM32H7_FMC_SDRAM=y.");
}

static void TestPureHardwareWindowPermissionsAndZeroHeapPolicy(PartSelection chip)
{
    var clk = Stm32H7Clock.From(MakeClockPlan(FmcClockSource.Pll2R, SdmmcClockSource.None));

    // 1. Positive: WriteProtection=true + AllowExecute=false -> MemoryAccess.Read (no Write bit!)
    var roBoard = new FmcTestBoard(chip, clk, () =>
    [
        CreateIcsV13Sdram(chip, clk, writeProtection: true, allowExecute: false),
        Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())
    ]);
    var roProfile = HardwareProfile.From(roBoard, mainSourceFile: "board.cs");
    roProfile.Validate();
    var roWin = roProfile.MainPlatform.MemoryWindows.Single(w => w.Name == "FMC_SDRAM1");
    Assert(roWin.Access == MemoryAccess.Read && (roWin.Access & MemoryAccess.Write) == 0,
        $"Write-protected non-exec SDRAM window must be MemoryAccess.Read, got {roWin.Access}.");

    // 2. Positive: WriteProtection=true + AllowExecute=true -> MemoryAccess.ReadExecute (no Write bit!)
    var rxBoard = new FmcTestBoard(chip, clk, () =>
    [
        CreateIcsV13Sdram(chip, clk, writeProtection: true, allowExecute: true),
        Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())
    ]);
    var rxProfile = HardwareProfile.From(rxBoard, mainSourceFile: "board.cs");
    rxProfile.Validate();
    var rxWin = rxProfile.MainPlatform.MemoryWindows.Single(w => w.Name == "FMC_SDRAM1");
    Assert(rxWin.Access == MemoryAccess.ReadExecute && (rxWin.Access & MemoryAccess.Write) == 0,
        $"Write-protected exec SDRAM window must be MemoryAccess.ReadExecute, got {rxWin.Access}.");

    // 3. Positive: WriteProtection=false + AllowExecute=true -> full 32 MB ReadWriteExecute, DTB has zero /memory-heaps & zero heap_* hw-config fields
    var rwxBoard = new FmcTestBoard(chip, clk, () =>
    [
        CreateIcsV13Sdram(chip, clk, writeProtection: false, allowExecute: true),
        Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())
    ]);
    var rwxProfile = HardwareProfile.From(rwxBoard, mainSourceFile: "board.cs");
    rwxProfile.Validate();
    var rwxWin = rwxProfile.MainPlatform.MemoryWindows.Single(w => w.Name == "FMC_SDRAM1");
    Assert(rwxWin.CpuBase == 0xC000_0000UL &&
           rwxWin.Size == 32UL * 1024UL * 1024UL &&
           rwxWin.Access == MemoryAccess.ReadWriteExecute,
        "Executable RW SDRAM window FMC_SDRAM1 must be full 32 MB ReadWriteExecute.");

    byte[] fp = FirmwareFingerprintEmitter.ComputeBytes(rwxProfile);
    byte[] dtb = PlatformDtbWriter.Write(rwxProfile.MainPlatform, fp);
    using var doc = JsonDocument.Parse(FdtDecoder.DecodeToJson(dtb));
    var rootNodes = doc.RootElement.GetProperty("root").GetProperty("nodes");
    Assert(!rootNodes.TryGetProperty("memory-heaps", out _),
        "DTB must never emit /memory-heaps.");
    var hwProps = rootNodes.GetProperty("devices").GetProperty("nodes").GetProperty("sdram0")
        .GetProperty("nodes").GetProperty("hw-config").GetProperty("properties");
    Assert(hwProps.GetProperty("allow_execute").GetProperty("value").GetUInt32() == 1u &&
           !hwProps.TryGetProperty("heap_mode", out _) &&
           !hwProps.TryGetProperty("heap_name", out _) &&
           !hwProps.TryGetProperty("heap_offset_bytes", out _) &&
           !hwProps.TryGetProperty("heap_size_bytes", out _),
        "DTB sdram0 hw-config must be 100% pure hardware with zero heap_* fields.");
}

static void TestDualBankParentTopologyAndConsistency(PartSelection chip)
{
    var clk = Stm32H7Clock.From(MakeClockPlan(FmcClockSource.Pll2R, SdmmcClockSource.None));
    var sharedTiming = new FmcSdramTiming(2, 8, 5, 7, 3, 2, 2);

    // Positive: Bank 1 + secondary Bank 2 bound via Parent; even if declared out-of-order (sdram1 before sdram0),
    // framework topological sort MUST place primary bank (sdram0) strictly before secondary bank (sdram1)!
    var dualOk = new FmcTestBoard(chip, clk, () =>
    {
        var sdram0 = CreateIcsV13Sdram(chip, clk, name: "sdram0", bank: FmcSdramBank.Bank1, timingOverride: sharedTiming, readPipeDelay: 1);
        var sdram1 = Stm32H7FmcSdram.CreateSecondaryBank(
            "sdram1", primaryBank: sdram0,
            bank: FmcSdramBank.Bank2, busWidth: 16,
            sdcke: chip.PB5, sdne: chip.PB6,
            columnBits: 9, rowBits: 13, internalBanks: 4,
            timing: sharedTiming, sdClockDivider: 2, casLatency: 2, readBurst: true, readPipeDelay: 1);
        return
        [
            sdram1,
            sdram0,
            Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())
        ];
    });
    var dualProfile = HardwareProfile.From(dualOk, mainSourceFile: "board.cs");
    dualProfile.Validate();

    var ordered = dualProfile.MainPlatform.Devices.ToList();
    int idx0 = ordered.FindIndex(d => d.Name == "sdram0");
    int idx1 = ordered.FindIndex(d => d.Name == "sdram1");
    Assert(idx0 >= 0 && idx1 > idx0, $"Primary bank sdram0 (idx={idx0}) must precede secondary bank sdram1 (idx={idx1}).");
    Assert(ReferenceEquals(ordered[idx1].Parent, ordered[idx0]), "sdram1.Parent must reference primaryBank sdram0.");
    Assert(dualProfile.MainPlatform.MemoryWindows.Any(w => w.Name == "FMC_SDRAM1" && w.CpuBase == 0xC0000000UL) &&
           dualProfile.MainPlatform.MemoryWindows.Any(w => w.Name == "FMC_SDRAM2" && w.CpuBase == 0xD0000000UL),
        "Dual-bank SDRAM must contribute both FMC_SDRAM1 and FMC_SDRAM2 windows.");

    // Negative: Orphan secondary bank (primaryBank not included in board.Devices) -> OSCFG_TOPOLOGY
    ExpectProfileError("orphan secondary bank without primary", new FmcTestBoard(chip, clk, () =>
    {
        var missingPrimary = CreateIcsV13Sdram(chip, clk, name: "sdram0", bank: FmcSdramBank.Bank1, timingOverride: sharedTiming, readPipeDelay: 1);
        var orphanSecondary = Stm32H7FmcSdram.CreateSecondaryBank(
            "sdram1", primaryBank: missingPrimary,
            bank: FmcSdramBank.Bank2, busWidth: 16,
            sdcke: chip.PB5, sdne: chip.PB6,
            columnBits: 9, rowBits: 13, internalBanks: 4,
            timing: sharedTiming, sdClockDivider: 2, casLatency: 2, readBurst: true, readPipeDelay: 1);
        return
        [
            orphanSecondary,
            Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())
        ];
    }), "OSCFG_TOPOLOGY");

    // Negative: Secondary bank targeting same bank (Bank1) as primary -> OSCFG_RESOURCE_CONFLICT
    ExpectProfileError("secondary bank same as primary Bank1", new FmcTestBoard(chip, clk, () =>
    {
        var sdram0 = CreateIcsV13Sdram(chip, clk, name: "sdram0", bank: FmcSdramBank.Bank1, timingOverride: sharedTiming, readPipeDelay: 1);
        var dupBank = Stm32H7FmcSdram.CreateSecondaryBank(
            "sdram_dup", primaryBank: sdram0,
            bank: FmcSdramBank.Bank1, busWidth: 16,
            sdcke: chip.PC5, sdne: chip.PC4,
            columnBits: 9, rowBits: 13, internalBanks: 4,
            timing: sharedTiming, sdClockDivider: 2, casLatency: 2, readBurst: true, readPipeDelay: 1);
        return
        [
            sdram0,
            dupBank,
            Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())
        ];
    }), "OSCFG_RESOURCE_CONFLICT");

    // Negative: Secondary bank BusWidth (32) exceeds primary bank BusWidth (16) -> OSCFG_VALUE_RANGE
    ExpectProfileError("secondary busWidth > primary busWidth", new FmcTestBoard(chip, clk, () =>
    {
        var sdram0 = CreateIcsV13Sdram(chip, clk, name: "sdram0", bank: FmcSdramBank.Bank1, timingOverride: sharedTiming, readPipeDelay: 1);
        var wider = Stm32H7FmcSdram.CreateSecondaryBank(
            "sdram1", primaryBank: sdram0,
            bank: FmcSdramBank.Bank2, busWidth: 32,
            sdcke: chip.PB5, sdne: chip.PB6,
            columnBits: 9, rowBits: 13, internalBanks: 4,
            timing: sharedTiming, sdClockDivider: 2, casLatency: 2, readBurst: true, readPipeDelay: 1);
        return
        [
            sdram0,
            wider,
            Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())
        ];
    }), "OSCFG_VALUE_RANGE");

    // Negative: Secondary bank RowBits (13) exceeds primary bank RowBits (12) -> OSCFG_VALUE_RANGE
    ExpectProfileError("secondary rowBits > primary rowBits", new FmcTestBoard(chip, clk, () =>
    {
        var sdram0 = CreateIcsV13Sdram(chip, clk, name: "sdram0", bank: FmcSdramBank.Bank1, rowBits: 12, timingOverride: sharedTiming, readPipeDelay: 1);
        var taller = Stm32H7FmcSdram.CreateSecondaryBank(
            "sdram1", primaryBank: sdram0,
            bank: FmcSdramBank.Bank2, busWidth: 16,
            sdcke: chip.PB5, sdne: chip.PB6,
            columnBits: 9, rowBits: 13, internalBanks: 4,
            timing: sharedTiming, sdClockDivider: 2, casLatency: 2, readBurst: true, readPipeDelay: 1,
            refreshCount: sdram0.EffectiveRefreshCount);
        return
        [
            sdram0,
            taller,
            Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())
        ];
    }), "OSCFG_VALUE_RANGE");

    // Negative: Secondary bank InternalBanks (4) exceeds primary bank InternalBanks (2) -> OSCFG_VALUE_RANGE
    ExpectProfileError("secondary internalBanks > primary internalBanks", new FmcTestBoard(chip, clk, () =>
    {
        var sdram0 = CreateIcsV13Sdram(chip, clk, name: "sdram0", bank: FmcSdramBank.Bank1, internalBanks: 2, timingOverride: sharedTiming, readPipeDelay: 1);
        var moreBanks = Stm32H7FmcSdram.CreateSecondaryBank(
            "sdram1", primaryBank: sdram0,
            bank: FmcSdramBank.Bank2, busWidth: 16,
            sdcke: chip.PB5, sdne: chip.PB6,
            columnBits: 9, rowBits: 13, internalBanks: 4,
            timing: sharedTiming, sdClockDivider: 2, casLatency: 2, readBurst: true, readPipeDelay: 1);
        return
        [
            sdram0,
            moreBanks,
            Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())
        ];
    }), "OSCFG_VALUE_RANGE");

    // Negative: Mismatched shared SDTR tRC between Bank 1 and Bank 2 -> OSCFG_RESOURCE_CONFLICT
    var mismatchedTiming = new FmcSdramTiming(2, 8, 5, 8, 3, 2, 2);
    ExpectProfileError("dual-bank mismatched tRC", new FmcTestBoard(chip, clk, () =>
    {
        var sdram0 = CreateIcsV13Sdram(chip, clk, name: "sdram0", bank: FmcSdramBank.Bank1, timingOverride: sharedTiming, readPipeDelay: 1);
        var sdram1 = Stm32H7FmcSdram.CreateSecondaryBank(
            "sdram1", primaryBank: sdram0,
            bank: FmcSdramBank.Bank2, busWidth: 16,
            sdcke: chip.PB5, sdne: chip.PB6,
            columnBits: 9, rowBits: 13, internalBanks: 4,
            timing: mismatchedTiming, sdClockDivider: 2, casLatency: 2, readBurst: true, readPipeDelay: 1);
        return
        [
            sdram0,
            sdram1,
            Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())
        ];
    }), "OSCFG_RESOURCE_CONFLICT");

    // Negative: Mismatched FMC_SDRTR refresh_count between Bank 1 and Bank 2 -> OSCFG_RESOURCE_CONFLICT
    ExpectProfileError("dual-bank mismatched refresh_count", new FmcTestBoard(chip, clk, () =>
    {
        var sdram0 = CreateIcsV13Sdram(chip, clk, name: "sdram0", bank: FmcSdramBank.Bank1, timingOverride: sharedTiming, readPipeDelay: 1);
        var sdram1 = Stm32H7FmcSdram.CreateSecondaryBank(
            "sdram1", primaryBank: sdram0,
            bank: FmcSdramBank.Bank2, busWidth: 16,
            sdcke: chip.PB5, sdne: chip.PB6,
            columnBits: 9, rowBits: 13, internalBanks: 4,
            timing: sharedTiming, sdClockDivider: 2, casLatency: 2, readBurst: true, readPipeDelay: 1,
            refreshCount: 700);
        return
        [
            sdram0,
            sdram1,
            Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())
        ];
    }), "OSCFG_RESOURCE_CONFLICT");
}

static void TestHeavyMainBoardAlsoSupportWithSdramDerivedBoard(PartSelection chip)
{
    // End-to-end Gate 1 + [ARCH-P1-3] config_arena headroom check:
    // Heavy main board (2 DMA UARTs + SDMMC + 4-in-1 USB = 8 devices, NO SDRAM) reserves
    // STM32H7_FMC_SDRAM via AlsoSupport; derived board keeps all 8 heavy devices AND mounts 39-pin sdram0.
    var mainBoard = new HeavyMainBoardReservingSdram();
    var derivedBoard = new HeavyDerivedBoardWithSdram();
    var profile = HardwareProfile.From(mainBoard, [(derivedBoard, "derived_with_sdram.cs")], mainSourceFile: "board_heavy.cs");
    profile.Validate();

    Assert(!profile.MainPlatform.MemoryWindows.Any(w => w.Name == "FMC_SDRAM1"),
        "Heavy main board without SDRAM must not include FMC_SDRAM1 window.");
    Assert(profile.DerivedBoards[0].Platform.MemoryWindows.Any(w => w.Name == "FMC_SDRAM1" && w.Size == 32UL * 1024UL * 1024UL),
        "Derived board with 39-pin SDRAM must include 32 MB FMC_SDRAM1 window.");

    byte[] fp = FirmwareFingerprintEmitter.ComputeBytes(profile);
    byte[] mainDtb = PlatformDtbWriter.Write(profile.MainPlatform, fp);
    byte[] derivedDtb = PlatformDtbWriter.Write(profile.DerivedBoards[0].Platform, fp);
    string fwC = TypedFirmwareEmitter.Emit(profile, mainDtb, fp);
    Assert(derivedDtb.Length > mainDtb.Length &&
           fwC.Contains("stm32h7_fmc_sdram_driver", StringComparison.Ordinal) &&
           fwC.Contains("g_os_config_arena[", StringComparison.Ordinal),
        "Heavy AlsoSupport firmware must emit stm32h7_fmc_sdram_driver and fit derived 39-pin SDRAM in config_arena.");

    // [ARCH-P2-3] Negative: AlsoSupport STM32H7_FMC_SDRAM with 0 Hz FMC kernel clock must fail OSCFG_CLOCK_CONFLICT
    var zeroFmcClk = Stm32H7Clock.From(new SyntheticHighFmcClockPlan(fmcKerHz: 0u));
    ExpectProfileError("AlsoSupport STM32H7_FMC_SDRAM with 0 Hz FmcKerHz", new FmcTestBoard(
        chip, zeroFmcClk,
        () => [Stm32H7Uart.Create("uart0", chip, zeroFmcClk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())],
        alsoSupport: [Stm32H7FmcSdram.Support(maxDevices: 1)]),
        "OSCFG_CLOCK_CONFLICT");
}

static void TestStandaloneNoneFamilyOnlyBoard(PartSelection chip)
{
    var clk = Stm32H7Clock.From(MakeClockPlan(FmcClockSource.Pll2R, SdmmcClockSource.None));
    var noneOnly = new FmcTestBoard(
        chip, clk,
        () => [CreateIcsV13Sdram(chip, clk)],
        aliases: new(),
        console: null);
    var profile = HardwareProfile.From(noneOnly, mainSourceFile: "board.cs");
    profile.Validate();
    byte[] fp = FirmwareFingerprintEmitter.ComputeBytes(profile);
    byte[] dtb = PlatformDtbWriter.Write(profile.MainPlatform, fp);
    string fwC = TypedFirmwareEmitter.Emit(profile, dtb, fp);
    Assert(!fwC.Contains("g_os_families", StringComparison.Ordinal) &&
           fwC.Contains(".families = NULL,\n  .family_count = 0u,", StringComparison.Ordinal),
        "Board with only OS_FAMILY_NONE devices must emit .families = NULL and omit g_os_families[].");
}

static void TestNegativeValidationGates(PartSelection chip)
{
    var clk = Stm32H7Clock.From(MakeClockPlan(FmcClockSource.Pll2R, SdmmcClockSource.Pll2R));

    // 1. tWR < tRAS - tRCD (2 < 5 - 2 = 3)
    ExpectProfileError("tWR < tRAS - tRCD", new FmcTestBoard(chip, clk, () =>
    [
        CreateIcsV13Sdram(chip, clk, timingOverride: new FmcSdramTiming(
            LoadToActive: 2, ExitSelfRefresh: 8, SelfRefresh: 5,
            RowCycle: 6, WriteRecovery: 2, RpDelay: 2, RcdDelay: 2)),
        Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())
    ]), "tWR >= tRAS - tRCD");

    // 2. tWR < tRC - tRCD - tRP (2 < 7 - 2 - 2 = 3)
    ExpectProfileError("tWR < tRC - tRCD - tRP", new FmcTestBoard(chip, clk, () =>
    [
        CreateIcsV13Sdram(chip, clk, timingOverride: new FmcSdramTiming(
            LoadToActive: 2, ExitSelfRefresh: 8, SelfRefresh: 4,
            RowCycle: 7, WriteRecovery: 2, RpDelay: 2, RcdDelay: 2)),
        Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())
    ]), "tWR >= tRC - tRCD - tRP");

    // 3. Invalid pin alternate function (PA9 does not carry FMC_D8)
    ExpectProfileError("invalid AF pin PA9 for FMC_D8", new FmcTestBoard(chip, clk, () =>
    [
        CreateIcsV13Sdram(chip, clk, d8Override: chip.PA9),
        Stm32H7Uart.Create("uart0", chip, clk, chip.USART2, chip.PD5, chip.PA3, UartFamily.Line(115200), UartRx.Raw())
    ]), "OSCFG_PIN_CONFLICT");

    // 4. Wrong bank control signal (PB6 = FMC_SDNE1 used on Bank1 which requires FMC_SDNE0)
    ExpectProfileError("Bank1 with PB6 FMC_SDNE1", new FmcTestBoard(chip, clk, () =>
    [
        CreateIcsV13Sdram(chip, clk, sdneOverride: chip.PB6),
        Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())
    ]), "OSCFG_PIN_CONFLICT");

    // 5. Binding alias in Board.Aliases to "none" family device must fail
    ExpectProfileError("alias bound to none-family sdram0", new FmcTestBoard(
        chip, clk,
        () =>
        [
            CreateIcsV13Sdram(chip, clk),
            Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())
        ],
        aliases: new() { ["debug"] = "uart0", ["ram"] = "sdram0" }),
        "OS_FAMILY_NONE");

    // 6. OptionalAliases using NoneFamily.Ref must fail
    ExpectProfileError("OptionalAliases with NoneFamily.Ref", new FmcTestBoard(
        chip, clk,
        () =>
        [
            CreateIcsV13Sdram(chip, clk),
            Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())
        ],
        optionalAliases: [("ram", NoneFamily.Ref)]),
        "OS_FAMILY_NONE");

    // 7. Exceeding 137.5 MHz SDCLK (300 MHz FMC kernel / 2 = 150 MHz > 137.5 MHz)
    var fastClk = Stm32H7Clock.From(new SyntheticHighFmcClockPlan(fmcKerHz: 300_000_000u));
    ExpectProfileError("SDCLK > 137.5 MHz", new FmcTestBoard(chip, fastClk, () =>
    [
        CreateIcsV13Sdram(chip, fastClk, sdClockDivider: 2)
    ], aliases: new(), console: null), "137500000");

    // 8. Pin conflict with UART (USART3 PD8/PD9 collides with FMC_D13/FMC_D14)
    ExpectProfileError("pin conflict with USART3 PD8/PD9", new FmcTestBoard(chip, clk, () =>
    [
        CreateIcsV13Sdram(chip, clk),
        Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw()),
        Stm32H7Uart.Create("uart3", chip, clk, chip.USART3, chip.PD8, chip.PD9, UartFamily.Line(115200), UartRx.Raw())
    ]), "OSCFG_PIN_CONFLICT");

    // 9. Pin conflict with SDMMC (SDMMC2 using PB14/PB15 while FMC uses PB14/PB15)
    ExpectProfileError("pin conflict with SDMMC2 PB14/PB15", new FmcTestBoard(chip, clk, () =>
    [
        Stm32H7FmcSdram.Create16Bit(
            "sdram0", chip, clk, chip.FMC,
            bank: FmcSdramBank.Bank1,
            address:
            [
                chip.PF0,  chip.PF1,  chip.PF2,  chip.PF3,  chip.PF4,  chip.PF5,
                chip.PF12, chip.PF13, chip.PF14, chip.PF15, chip.PG0,  chip.PG1,
                chip.PG2
            ],
            bankAddress: [chip.PG4, chip.PG5],
            data:
            [
                chip.PD14, chip.PD15, chip.PD0,  chip.PD1,
                chip.PE7,  chip.PE8,  chip.PE9,  chip.PE10,
                chip.PA4,  chip.PA5,  chip.PB14, chip.PB15,
                chip.PE15, chip.PD8,  chip.PD9,  chip.PD10
            ],
            byteMasks: [chip.PE0, chip.PE1],
            sdclk: chip.PG8, sdcke: chip.PC3_C, sdne: chip.PC2_C,
            sdnras: chip.PF11, sdncas: chip.PG15, sdnwe: chip.PC0,
            columnBits: 9, rowBits: 13, internalBanks: 4,
            timing: new FmcSdramTiming(2, 8, 5, 7, 3, 2, 2)),
        Stm32H7Sdmmc.Create4Bit(
            "sd0", chip, clk, chip.SDMMC2,
            ck: chip.PD6, cmd: chip.PA0,
            d0: chip.PB14, d1: chip.PB15, d2: chip.PG11, d3: chip.PG12),
        Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())
    ]), "OSCFG_PIN_CONFLICT");

    // 10. Duplicate/overlapping manual FMC_SDRAM1 in ExternalMemoryWindows
    ExpectProfileError("manual duplicate FMC_SDRAM1 window", new FmcTestBoard(
        chip, clk,
        () =>
        [
            CreateIcsV13Sdram(chip, clk),
            Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())
        ],
        extWindows:
        [
            new("FMC_SDRAM1", 0xC0000000UL, 0xC0000000UL, 32UL * 1024UL * 1024UL,
                PartSelection.FmcMastersMask, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32u)
        ]), "OSCFG_DMA_DOMAIN");

    // 11. Manual refresh_count out of bounds [41, 8191]
    ExpectProfileError("refresh_count < 41", new FmcTestBoard(chip, clk, () =>
    [
        CreateIcsV13Sdram(chip, clk, refreshCount: 40),
        Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())
    ]), "OSCFG_VALUE_RANGE");
}

static void TestDriverCapacityForNoneFamily(PartSelection chip)
{
    // Positive: Main board has 1 SDRAM Bank 1 + DriverCapacity(Stm32H7FmcSdram.Max(2)) -> Derived board with 2 banks passes!
    var mainWithCap2 = new SingleSdramMainBoardWithDriverCap2();
    var derivedDualBank = new DualSdramDerivedBoardWithCap();
    var profileCap2 = HardwareProfile.From(
        mainWithCap2,
        derivedBoards: [(derivedDualBank, "devicetree/derived/dual_sdram.cs")]);
    Assert(profileCap2.DriverCapacities.TryGetValue("stm32h7_fmc_sdram_driver", out uint sdramCap) && sdramCap == 2u,
        "DriverCapacities must expose effective limit 2 for stm32h7_fmc_sdram_driver.");

    // Fingerprint changes when DriverCapacity changes
    var mainNoCap = new SingleSdramMainBoardNoDriverCap();
    var profileNoCap = HardwareProfile.From(mainNoCap);
    Assert(FirmwareFingerprintEmitter.ComputeHex(profileCap2) != FirmwareFingerprintEmitter.ComputeHex(profileNoCap),
        "Adding Firmware.DriverCapacity must change firmware fingerprint.");

    // Negative 1: Main board has 1 SDRAM Bank 1 WITHOUT DriverCapacity -> Derived board with 2 banks MUST fail OSCFG_CONFIG_MISSING!
    var derivedExceeding = new DualSdramDerivedBoardNoCap();
    ExpectProfileError(
        "OS_FAMILY_NONE derived exceeds default main count without DriverCapacity",
        mainNoCap,
        "exceeding firmware capacity (1)",
        [(derivedExceeding, "devicetree/derived/dual_sdram_exceed.cs")]);

    // Negative 2: DriverCapacity references driver not included in firmware -> OSCFG_CONFIG_MISSING
    var clk = SingleSdramMainBoardBase.Clk;
    ExpectProfileError(
        "DriverCapacity driver not included",
        new FmcTestBoard(
            chip, clk,
            () => [Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())],
            driverCapacity: [Stm32H7FmcSdram.Max(2)]),
        "is not included in main board");

    // Negative 3: DriverCapacity MaxDevices < main board instance count -> OSCFG_CONFIG_MISSING
    ExpectProfileError(
        "DriverCapacity < main board count",
        new FmcTestBoard(
            chip, clk,
            () =>
            {
                var bank1 = SingleSdramMainBoardBase.CreateBank1();
                var bank2 = Stm32H7FmcSdram.CreateSecondaryBank(
                    "sdram1", bank1, FmcSdramBank.Bank2, 16,
                    sdcke: chip.PB5, sdne: chip.PB6,
                    columnBits: 9, rowBits: 13, internalBanks: 4,
                    timing: new FmcSdramTiming(2, 8, 5, 7, 3, 2, 2),
                    sdClockDivider: 2, casLatency: 2, readBurst: true, readPipeDelay: 1);
                return
                [
                    bank1, bank2,
                    Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())
                ];
            },
            driverCapacity: [Stm32H7FmcSdram.Max(1)]),
        "cannot be less than main board instance count (2)");

    // Negative 4: DriverCapacity MaxDevices <= 0 -> OSCFG_CONFIG_MISSING
    ExpectProfileError(
        "DriverCapacity MaxDevices == 0",
        new FmcTestBoard(
            chip, clk,
            () =>
            [
                SingleSdramMainBoardBase.CreateBank1(),
                Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())
            ],
            driverCapacity: [Stm32H7FmcSdram.Max(0)]),
        "must be greater than 0");

    // Negative 5 [P2-3]: DriverCapacity targeting a packaged family (UART) -> OSCFG_TOPOLOGY directing to Firmware.Capacity
    ExpectProfileError(
        "DriverCapacity rejects packaged family driver",
        new FmcTestBoard(
            chip, clk,
            () =>
            [
                SingleSdramMainBoardBase.CreateBank1(),
                Stm32H7Uart.Create("uart0", chip, clk, chip.USART1, chip.PA9, chip.PA10, UartFamily.Line(115200), UartRx.Raw())
            ],
            driverCapacity: [new DriverCapacity(Stm32H7UartNode.DriverRef, 2)]),
        "use Firmware.Capacity instead");
}

sealed class SyntheticHighFmcClockPlan(uint fmcKerHz) : Stm32H7ClockPlan
{
    public override uint HseCrystalHz { get; init; } = 8_000_000;
    public override uint CpuHz => 550_000_000u;
    public override uint HclkHz => 275_000_000u;
    public override uint Apb1Divider { get; init; } = 2;
    public override uint Apb2Divider { get; init; } = 2;
    public override uint Apb3Divider { get; init; } = 2;
    public override uint Apb4Divider { get; init; } = 2;
    public override uint FmcKerHz => fmcKerHz;
    public override void Validate() { }
    public override uint UartKernelHz(UartPeripheral instance, UartClockSource source) => 64_000_000u;
    public override uint FmcKernelHz(FMCPeripheral instance) => fmcKerHz;
    public override IReadOnlyDictionary<string, string> HalFields(
        IEnumerable<(UartPeripheral Instance, UartClockSource Source)> selection) =>
        new Dictionary<string, string>(StringComparer.Ordinal);
}

sealed class FmcTestBoard(
    PartSelection chip,
    Stm32H7ClockPlanAdapter clock,
    Func<IEnumerable<IDeviceNode>> devicesFactory,
    Aliases? aliases = null,
    string? console = "uart0",
    IReadOnlyList<(string Alias, FamilyRef Family)>? optionalAliases = null,
    IReadOnlyList<MemoryWindow>? extWindows = null,
    IReadOnlyList<DriverSupport>? alsoSupport = null,
    IReadOnlyList<DriverCapacity>? driverCapacity = null) : BoardDefinition
{
    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => chip;
    public override IClockPlan Clock => clock;
    public override IReadOnlyList<MemoryWindow> ExternalMemoryWindows => extWindows ?? [];
    public override IEnumerable<IDeviceNode> Devices => devicesFactory();
    public override Aliases Aliases => aliases ?? new() { ["debug"] = "uart0" };
    public override Chosen Chosen => new() { Console = console };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 32 * 1024),
        AlsoSupport = alsoSupport ?? [],
        OptionalAliases = optionalAliases ?? [],
        DriverCapacity = driverCapacity ?? []
    };
}

sealed class HeavyMainBoardReservingSdram : BoardDefinition
{
    internal static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    internal static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        Pll2M = 4, Pll2N = 200, Pll2R = 2,
        SdmmcSource = SdmmcClockSource.Pll2R,
        UsbSource = UsbClockSource.Hsi48,
        FmcSource = FmcClockSource.Pll2R,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });

    public override string Name => "ics-heavy-main";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var usb0 = Stm32H7UsbDev.CreateFs(
                "usb0", H723, Clk, H723.USB1_OTG_HS,
                dm: H723.PA11, dp: H723.PA12,
                vbusSensing: false,
                transport: TransportMode.Dma,
                identity: new UsbDeviceIdentity(0x1209, 0x7230, 0x0101, "ICS", "ICS Heavy", "ICS-HEAVY"));
            return
            [
                Stm32H7Uart.Create("uart0", H723, Clk, H723.USART1, H723.PA9, H723.PA10,
                    UartFamily.Line(115200), UartRx.Raw(),
                    txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma,
                    rxDma: H723.DMA1.Stream0, txDma: H723.DMA1.Stream1),
                Stm32H7Uart.Create("uart1", H723, Clk, H723.USART2, H723.PD5, H723.PA3,
                    UartFamily.Line(115200), UartRx.Raw(),
                    txTransport: TransportMode.Dma, rxTransport: TransportMode.Dma,
                    rxDma: H723.DMA1.Stream2, txDma: H723.DMA1.Stream3),
                Stm32H7Sdmmc.Create4Bit("sd0", H723, Clk, H723.SDMMC2,
                    ck: H723.PD6, cmd: H723.PA0,
                    d0: H723.PB14, d1: H723.PB15, d2: H723.PG11, d3: H723.PG12,
                    cd: H723.PD12, cdActiveLow: true, maxHz: 50_000_000u,
                    media: SdmmcMediaPolicy.SdOnly, transport: TransportMode.Dma,
                    bounceSectors: 8u, vfsPath: "/dev/sd0"),
                usb0,
                UsbSerialFunction.Create("usb_cdc0", parent: usb0, interfaceName: "VCOM", rxRingBytes: 2048, txBufBytes: 512),
                UsbBulkFunction.Create("usb_bulk0", parent: usb0, interfaceName: "Bulk", winUsbInterfaceGuid: "{7B8F4C10-5E21-4A92-9D17-8B3F2201C723}", rxBufBytes: 2048, txBufBytes: 2048),
                UsbNetFunction.CreateNcm("usb_net0", parent: usb0, interfaceName: "NCM", macAddress: "02:49:43:53:72:30", ntbInMaxBytes: 2048, ntbOutMaxBytes: 2048, netifPrefix: "usb"),
                UsbMscFunction.Create("usb_msc0", parent: usb0, interfaceName: "MSC", vendorStr: "ICS     ", productStr: "SD Card Reader  ", revisionStr: "1.00", ioBufSectors: 64)
            ];
        }
    }
    public override Aliases Aliases => new()
    {
        ["debug"] = "uart0",
        ["modbus"] = "uart1",
        ["sdcard"] = "sd0",
        ["usb0"] = "usb0",
        ["usb_cdc0"] = "usb_cdc0",
        ["usb_bulk0"] = "usb_bulk0",
        ["usb_net0"] = "usb_net0",
        ["usb_msc0"] = "usb_msc0"
    };
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 32 * 1024),
        AlsoSupport = [Stm32H7FmcSdram.Support(maxDevices: 1)]
    };
}

sealed class HeavyDerivedBoardWithSdram : DerivedBoard<HeavyMainBoardReservingSdram>
{
    public override string Name => "ics-heavy-derived-sdram";
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var h723 = HeavyMainBoardReservingSdram.H723;
            var clk = HeavyMainBoardReservingSdram.Clk;
            var sdram0 = Stm32H7FmcSdram.Create16Bit(
                "sdram0", h723, clk, h723.FMC,
                bank: FmcSdramBank.Bank1,
                address:
                [
                    h723.PF0,  h723.PF1,  h723.PF2,  h723.PF3,  h723.PF4,  h723.PF5,
                    h723.PF12, h723.PF13, h723.PF14, h723.PF15, h723.PG0,  h723.PG1,
                    h723.PG2
                ],
                bankAddress: [h723.PG4, h723.PG5],
                data:
                [
                    h723.PD14, h723.PD15, h723.PD0,  h723.PD1,
                    h723.PE7,  h723.PE8,  h723.PE9,  h723.PE10,
                    h723.PA4,  h723.PA5,  h723.PE13, h723.PE14,
                    h723.PE15, h723.PD8,  h723.PD9,  h723.PD10
                ],
                byteMasks: [h723.PE0, h723.PE1],
                sdclk: h723.PG8, sdcke: h723.PC3_C, sdne: h723.PC2_C,
                sdnras: h723.PF11, sdncas: h723.PG15, sdnwe: h723.PC0,
                columnBits: 9, rowBits: 13, internalBanks: 4,
                timing: new FmcSdramTiming(2, 8, 5, 7, 3, 2, 2),
                sdClockDivider: 2, casLatency: 2, readBurst: true, readPipeDelay: 1);

            return [sdram0, ..Base.Devices];
        }
    }
}

class SingleSdramMainBoardBase : BoardDefinition
{
    internal static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    internal static readonly Stm32H7ClockPlanAdapter Clk = Stm32H7Clock.From(new H723ClockPlan
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        Pll2M = 4, Pll2N = 200, Pll2R = 2,
        FmcSource = FmcClockSource.Pll2R,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    });

    internal static Stm32H7FmcSdramNode CreateBank1() => Stm32H7FmcSdram.Create16Bit(
        "sdram0", H723, Clk, H723.FMC,
        bank: FmcSdramBank.Bank1,
        address:
        [
            H723.PF0,  H723.PF1,  H723.PF2,  H723.PF3,  H723.PF4,  H723.PF5,
            H723.PF12, H723.PF13, H723.PF14, H723.PF15, H723.PG0,  H723.PG1,
            H723.PG2
        ],
        bankAddress: [H723.PG4, H723.PG5],
        data:
        [
            H723.PD14, H723.PD15, H723.PD0,  H723.PD1,
            H723.PE7,  H723.PE8,  H723.PE9,  H723.PE10,
            H723.PA4,  H723.PA5,  H723.PE13, H723.PE14,
            H723.PE15, H723.PD8,  H723.PD9,  H723.PD10
        ],
        byteMasks: [H723.PE0, H723.PE1],
        sdclk: H723.PG8, sdcke: H723.PC3_C, sdne: H723.PC2_C,
        sdnras: H723.PF11, sdncas: H723.PG15, sdnwe: H723.PC0,
        columnBits: 9, rowBits: 13, internalBanks: 4,
        timing: new FmcSdramTiming(2, 8, 5, 7, 3, 2, 2),
        sdClockDivider: 2, casLatency: 2, readBurst: true, readPipeDelay: 1);

    public override string Name => "sdram-main-single";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        CreateBank1(),
        Stm32H7Uart.Create("uart0", H723, Clk, H723.USART1, H723.PA9, H723.PA10, UartFamily.Line(115200), UartRx.Raw())
    ];
    public override Aliases Aliases => new() { ["debug"] = "uart0" };
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 32 * 1024) };
}

sealed class SingleSdramMainBoardNoDriverCap : SingleSdramMainBoardBase
{
}

sealed class SingleSdramMainBoardWithDriverCap2 : SingleSdramMainBoardBase
{
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 32 * 1024),
        DriverCapacity = [Stm32H7FmcSdram.Max(2)]
    };
}

sealed class DualSdramDerivedBoardWithCap : DerivedBoard<SingleSdramMainBoardWithDriverCap2>
{
    public override string Name => "sdram-derived-dual-ok";
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var bank1 = SingleSdramMainBoardBase.CreateBank1();
            var bank2 = Stm32H7FmcSdram.CreateSecondaryBank(
                "sdram1", bank1, FmcSdramBank.Bank2, 16,
                sdcke: SingleSdramMainBoardBase.H723.PB5, sdne: SingleSdramMainBoardBase.H723.PB6,
                columnBits: 9, rowBits: 13, internalBanks: 4,
                timing: new FmcSdramTiming(2, 8, 5, 7, 3, 2, 2),
                sdClockDivider: 2, casLatency: 2, readBurst: true, readPipeDelay: 1);
            return [bank1, bank2, Base.Device("uart0")];
        }
    }
}

sealed class DualSdramDerivedBoardNoCap : DerivedBoard<SingleSdramMainBoardNoDriverCap>
{
    public override string Name => "sdram-derived-dual-exceed";
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var bank1 = SingleSdramMainBoardBase.CreateBank1();
            var bank2 = Stm32H7FmcSdram.CreateSecondaryBank(
                "sdram1", bank1, FmcSdramBank.Bank2, 16,
                sdcke: SingleSdramMainBoardBase.H723.PB5, sdne: SingleSdramMainBoardBase.H723.PB6,
                columnBits: 9, rowBits: 13, internalBanks: 4,
                timing: new FmcSdramTiming(2, 8, 5, 7, 3, 2, 2),
                sdClockDivider: 2, casLatency: 2, readBurst: true, readPipeDelay: 1);
            return [bank1, bank2, Base.Device("uart0")];
        }
    }
}
