#:project ../Hardware/CSConfig.Hardware.csproj
#:project ../Codegen/CSConfig.Codegen.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:project ../../../../modules/ST/soc/stm32/h7/host/Stm32H7Host.csproj
#:property PublishAot=false
using System.Diagnostics;
using CSConfig.Codegen;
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
var chip = STM32H723ZGT6.Chip;

TestClockPlan4SourceMatrix(chip);
TestChipMetadataPinAfAndDmaMaster9(chip);
TestStm32H7UsbDevFsNodeAndConflicts(chip);
TestStm32H7UsbDevUlpiHsNodeAndDualRcc(chip);
TestDuplicateControllerConflictKey(chip);
TestDwc2UsbFifoPlannerAndOverflowDiagnostics(chip);
TestAlsoSupportClockValidationAndGate1(chip);
TestArmCrossCompileAndSymbolGuards(repoRoot);

Console.WriteLine("All H723UsbChecks (including arm-none-eabi-gcc cross-compile & ST LL Plan A symbol verification) passed.");
return 0;

static void Assert(bool condition, string message)
{
    if (!condition)
        throw new InvalidOperationException("Assertion failed: " + message);
}

static void ExpectClockError(string label, H723ClockPlan plan, string expectedFragment)
{
    try
    {
        plan.Validate();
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

    throw new InvalidOperationException($"[{label}] Expected validation failure containing '{expectedFragment}', but succeeded.");
}

static IDeviceNode[] CollectAllProfileDevices(HardwareProfile profile) =>
    profile.MainPlatform.Devices
        .Concat(profile.DerivedBoards.SelectMany(d => d.Platform.Devices))
        .ToArray();

static void ExpectProfileError(string label, BoardDefinition main, string expectedFragment,
    IReadOnlyList<(BoardDefinition Board, string SourceFile)>? derived = null)
{
    try
    {
        var profile = HardwareProfile.From(main, derivedBoards: derived, mainSourceFile: "board.cs");
        profile.Validate();
        _ = profile.MainPlatform.Chip.BuildFirmwareObjects(
            profile.MainPlatform,
            CollectAllProfileDevices(profile));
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

    throw new InvalidOperationException($"[{label}] Expected HardwareProfile error containing '{expectedFragment}', but succeeded.");
}

static H723ClockPlan MakeBaseClock(
    UsbClockSource usbSource = UsbClockSource.None,
    uint pll1N = 275,
    uint? pll1Q = null,
    uint pll3M = 0,
    uint pll3N = 0,
    uint pll3P = 0,
    uint pll3Q = 0,
    uint pll3R = 0,
    bool hasLse = false,
    bool hostReq = false) => new()
{
    HseCrystalHz = 8_000_000,
    Pll1Source = Pll1ClockSource.HseCrystal,
    Pll1M = 4,
    Pll1N = pll1N,
    Pll1P = 1,
    Pll1Q = pll1Q,
    Pll2M = 4,
    Pll2N = 200,
    Pll2R = 2,
    SdmmcSource = SdmmcClockSource.Pll2R,
    Pll3M = pll3M,
    Pll3N = pll3N,
    Pll3P = pll3P,
    Pll3Q = pll3Q,
    Pll3R = pll3R,
    UsbSource = usbSource,
    HasLseCrystal = hasLse,
    UsbHostClockRequired = hostReq,
    SystemSource = SystemClockSource.Pll1P,
    CpuDivider = 1,
    AhbDivider = 2,
    Apb1Divider = 2,
    Apb2Divider = 2,
    Apb3Divider = 2,
    Apb4Divider = 2
};

static void TestClockPlan4SourceMatrix(PartSelection chip)
{
    // 1. HSI48 + CRS (ICS V1.3 recommended default, zero PLL3 usage)
    var hsi48 = MakeBaseClock(UsbClockSource.Hsi48);
    hsi48.Validate();
    Assert(hsi48.UsbKerHz == 48_000_000u, "HSI48 UsbKerHz must be 48 MHz.");
    Assert(hsi48.UsbCrsSync, "HSI48 must set UsbCrsSync = true.");
    Assert(hsi48.UsbKernelHz(chip.USB1_OTG_HS) == 48_000_000u, "UsbKernelHz(USB1_OTG_HS) mismatch.");
    var hsi48Struct = (CStruct)hsi48.Config;
    Assert(((CIdent)hsi48Struct.Fields.Single(f => f.Name == "usb_source").Value).Name == "STM32H7_USB_CLK_HSI48",
        "HSI48 clock struct must emit STM32H7_USB_CLK_HSI48.");
    Assert(((CBool)hsi48Struct.Fields.Single(f => f.Name == "usb_crs_sync").Value).Value,
        "HSI48 clock struct must emit usb_crs_sync = true.");

    // 2. PLL3Q = 48 MHz (8 MHz / 4 * 192 = 384 MHz VCO; / 8 = 48 MHz, PLL3P=2, PLL3R=2)
    var pll3 = MakeBaseClock(UsbClockSource.Pll3Q, pll3M: 4, pll3N: 192, pll3P: 2, pll3Q: 8, pll3R: 2);
    pll3.Validate();
    Assert(pll3.UsbKerHz == 48_000_000u, "PLL3Q UsbKerHz must be 48 MHz.");
    Assert(!pll3.UsbCrsSync, "PLL3Q must set UsbCrsSync = false.");
    var pll3Struct = (CStruct)pll3.Config;
    Assert(((CIdent)pll3Struct.Fields.Single(f => f.Name == "usb_source").Value).Name == "STM32H7_USB_CLK_PLL3Q",
        "PLL3Q clock struct must emit STM32H7_USB_CLK_PLL3Q.");

    // 3. PLL3P=0 / PLL3R=0 (unused default 2) & PLL3P=1 (RM0468 1..128) accepted
    MakeBaseClock(UsbClockSource.Pll3Q, pll3M: 4, pll3N: 192, pll3P: 0, pll3Q: 8, pll3R: 2).Validate();
    MakeBaseClock(UsbClockSource.Pll3Q, pll3M: 4, pll3N: 192, pll3P: 2, pll3Q: 8, pll3R: 0).Validate();
    MakeBaseClock(UsbClockSource.Pll3Q, pll3M: 4, pll3N: 192, pll3P: 1, pll3Q: 8, pll3R: 2).Validate();
    ExpectClockError("PLL3Q off-freq 64MHz", MakeBaseClock(UsbClockSource.Pll3Q, pll3M: 4, pll3N: 192, pll3P: 2, pll3Q: 6, pll3R: 2), "48 MHz");

    // 4. PLL1Q = 48 MHz valid (8 MHz / 4 * 240 = 480 MHz VCO; / 10 = 48 MHz)
    var pll1q = MakeBaseClock(UsbClockSource.Pll1Q, pll1N: 240, pll1Q: 10);
    pll1q.Validate();
    Assert(pll1q.UsbKerHz == 48_000_000u, "PLL1Q=48MHz UsbKerHz mismatch.");
    Assert(pll1q.EffectivePll1Q == 10u, "EffectivePll1Q mismatch.");
    var pll1qStruct = (CStruct)pll1q.Config;
    Assert(((CInt)pll1qStruct.Fields.Single(f => f.Name == "pll1_q").Value).Value == 10UL,
        "PLL1Q clock struct must emit pll1_q = 10.");
    Assert(((CIdent)pll1qStruct.Fields.Single(f => f.Name == "usb_source").Value).Name == "STM32H7_USB_CLK_PLL1Q",
        "PLL1Q clock struct must emit STM32H7_USB_CLK_PLL1Q.");

    // 5. PLL1 = 550 MHz with UsbSource = Pll1Q must be rejected (cannot divide to 48 MHz +/- 0.25%)
    ExpectClockError("PLL1 550MHz Pll1Q=11 (50MHz)", MakeBaseClock(UsbClockSource.Pll1Q, pll1N: 275, pll1Q: 11), "48 MHz");
    ExpectClockError("PLL1 550MHz Pll1Q=12 (45.83MHz)", MakeBaseClock(UsbClockSource.Pll1Q, pll1N: 275, pll1Q: 12), "48 MHz");
    ExpectClockError("PLL1 550MHz Pll1Q=auto", MakeBaseClock(UsbClockSource.Pll1Q, pll1N: 275, pll1Q: null), "48 MHz");

    // 6. Host mode clock guards (HSI48 rejected without LSE; PLL3Q with HSE accepted)
    ExpectClockError("Host HSI48 without LSE", MakeBaseClock(UsbClockSource.Hsi48, hasLse: false, hostReq: true), "LSE");
    var hostPll3 = MakeBaseClock(UsbClockSource.Pll3Q, pll3M: 4, pll3N: 192, pll3P: 2, pll3Q: 8, pll3R: 2, hostReq: true);
    hostPll3.Validate();

    // 7. UsbSource = None valid (for boards without FS USB or with external 60 MHz ULPI PHY)
    var none = MakeBaseClock(UsbClockSource.None);
    none.Validate();
    Assert(none.UsbKerHz == 0u && !none.UsbCrsSync, "UsbSource=None must report 0 Hz and UsbCrsSync=false.");
}

static void TestChipMetadataPinAfAndDmaMaster9(PartSelection chip)
{
    var usb = chip.USB1_OTG_HS;
    Assert(usb.InstanceNumber == 1u, "USB1_OTG_HS InstanceNumber must be 1.");
    Assert(usb.RegisterBase == 0x40040000u, "USB1_OTG_HS RegisterBase must be 0x40040000.");
    Assert(usb.InterruptNumber == 77, "USB1_OTG_HS IRQ must be 77.");
    Assert(usb.MaxDeviceEndpoints == 9, "USB1_OTG_HS MaxDeviceEndpoints must be 9.");
    Assert(usb.MaxHostChannels == 16, "USB1_OTG_HS MaxHostChannels must be 16.");
    Assert(usb.FifoWords == 1024, "USB1_OTG_HS FifoWords must be 1024.");
    Assert(usb.HasEmbeddedFsPhy && usb.HasUlpiPhy, "USB1_OTG_HS must support both Embedded FS and ULPI.");
    Assert(usb.SignalPrefix == "USB_OTG_HS", "USB1_OTG_HS SignalPrefix must be USB_OTG_HS.");
    Assert(usb.BusPeriphMacro == "LL_AHB1_GRP1_PERIPH_USB1OTGHS", "USB1OTGHS macro mismatch.");
    Assert(usb.UlpiBusPeriphMacro == "LL_AHB1_GRP1_PERIPH_USB1OTGHSULPI", "USB1OTGHSULPI macro mismatch.");

    // Exact AF10 checks (including PC2_C/PC3_C analog switch pads)
    Assert(chip.PA11.AlternateFunction("USB_OTG_HS_DM") == 10u, "PA11 DM AF must be 10.");
    Assert(chip.PA12.AlternateFunction("USB_OTG_HS_DP") == 10u, "PA12 DP AF must be 10.");
    Assert(chip.PA10.AlternateFunction("USB_OTG_HS_ID") == 10u, "PA10 ID AF must be 10.");
    Assert(chip.PA8.AlternateFunction("USB_OTG_HS_SOF") == 10u, "PA8 SOF AF must be 10.");
    Assert(chip.PA5.AlternateFunction("USB_OTG_HS_ULPI_CK") == 10u, "PA5 ULPI_CK AF must be 10.");
    Assert(chip.PC0.AlternateFunction("USB_OTG_HS_ULPI_STP") == 10u, "PC0 ULPI_STP AF must be 10.");
    Assert(chip.PC2_C.AlternateFunction("USB_OTG_HS_ULPI_DIR") == 10u && chip.PC2_C.IsAnalogSwitchPad, "PC2_C ULPI_DIR AF10 + analog switch.");
    Assert(chip.PC3_C.AlternateFunction("USB_OTG_HS_ULPI_NXT") == 10u && chip.PC3_C.IsAnalogSwitchPad, "PC3_C ULPI_NXT AF10 + analog switch.");
    Assert(chip.PA3.AlternateFunction("USB_OTG_HS_ULPI_D0") == 10u, "PA3 ULPI_D0 AF10.");
    Assert(chip.PB0.AlternateFunction("USB_OTG_HS_ULPI_D1") == 10u, "PB0 ULPI_D1 AF10.");
    Assert(chip.PB1.AlternateFunction("USB_OTG_HS_ULPI_D2") == 10u, "PB1 ULPI_D2 AF10.");
    Assert(chip.PB10.AlternateFunction("USB_OTG_HS_ULPI_D3") == 10u, "PB10 ULPI_D3 AF10.");
    Assert(chip.PB11.AlternateFunction("USB_OTG_HS_ULPI_D4") == 10u, "PB11 ULPI_D4 AF10.");
    Assert(chip.PB12.AlternateFunction("USB_OTG_HS_ULPI_D5") == 10u, "PB12 ULPI_D5 AF10.");
    Assert(chip.PB13.AlternateFunction("USB_OTG_HS_ULPI_D6") == 10u, "PB13 ULPI_D6 AF10.");
    Assert(chip.PB5.AlternateFunction("USB_OTG_HS_ULPI_D7") == 10u, "PB5 ULPI_D7 AF10.");

    // DMA Master 9 reachability topology
    Assert(PartSelection.UsbOtgDmaMasterId == 9u, "UsbOtgDmaMasterId must be 9.");
    ulong m9 = 1UL << 9;
    var byName = chip.MemoryWindows.ToDictionary(w => w.Name, StringComparer.Ordinal);
    Assert((byName["FLASH"].MasterMask & m9) != 0UL, "Master 9 must reach FLASH.");
    Assert((byName["AXI_SRAM"].MasterMask & m9) != 0UL, "Master 9 must reach AXI_SRAM.");
    Assert((byName["D2_SRAM"].MasterMask & m9) != 0UL, "Master 9 must reach D2_SRAM.");
    Assert(byName["D2_SRAM"].Size == 32UL * 1024UL, "D2_SRAM must be contiguous 32 KB.");
    Assert((byName["ITCM"].MasterMask & m9) == 0UL, "Master 9 must NOT reach ITCM.");
    Assert((byName["DTCM"].MasterMask & m9) == 0UL, "Master 9 must NOT reach DTCM.");
    Assert((byName["D3_SRAM4"].MasterMask & m9) == 0UL, "Master 9 must NOT reach D3_SRAM4.");

    // GPIO provider schema expanded to 64 packed pin specs
    var gpioSchema = (CStruct)Stm32H7Providers.Gpio.ConfigSchema!;
    var pinsArr = (CArray)gpioSchema.Fields.Single(f => f.Name == "pins").Value;
    Assert(pinsArr.Items.Count == Stm32H7Providers.MaxPinsPerResource,
        $"GpioSchema must support {Stm32H7Providers.MaxPinsPerResource} pin specs, got {pinsArr.Items.Count}.");
}

static void TestStm32H7UsbDevFsNodeAndConflicts(PartSelection chip)
{
    var clk = MakeBaseClock(UsbClockSource.Hsi48);
    var id = new UsbDeviceIdentity(0x1209, 0x7230, 0x0100, "ICS", "ICS H723 FS", "ICS-FS01");

    var board = new H7UsbTestBoard(chip, clk, () =>
    {
        var usb0 = new UsbDev("usb0", chip.USB1_OTG_HS)
        {
            Phy = UsbPhy.EmbeddedFs(dm: chip.PA11, dp: chip.PA12),
            Identity = id
        };
        return
        [
            new Uart("uart0", chip.USART1) { Tx = chip.PA9, Rx = chip.PA10 },
            usb0,
            new StubH7UsbBulkChild("bulk0", usb0, "ICS WinUSB Bulk", "{7B8F4C10-5E21-4A92-9D17-8B3F2201C723}")
        ];
    });

    var profile = HardwareProfile.From(board, mainSourceFile: "board_fs.cs");
    profile.Validate();

    var compiledUsb = profile.MainPlatform.Devices.OfType<UsbDev>().Single();
    Assert(compiledUsb.CompiledTopology is not null, "FS USB node must be compiled.");
    Assert(!compiledUsb.CompiledTopology!.HsCapable, "FS USB node must not be HS capable.");

    // Exactly 1 RCC resource (USB1OTGHS + RCC_PERIPHCLK_USB)
    var rccUses = compiledUsb.Resources.Where(r => ReferenceEquals(r.Provider, Stm32H7Providers.Rcc)).ToArray();
    Assert(rccUses.Length == 1, $"FS USB must emit exactly 1 RCC resource, got {rccUses.Length}.");
    var rccCfg = (CStruct)rccUses[0].Config;
    Assert(((CIdent)rccCfg.Fields.Single(f => f.Name == "ll_bus_periph").Value).Name == "LL_AHB1_GRP1_PERIPH_USB1OTGHS",
        "FS RCC must gate USB1OTGHS only.");
    Assert(((CIdent)rccCfg.Fields.Single(f => f.Name == "hal_periph_clk").Value).Name == "RCC_PERIPHCLK_USB",
        "FS RCC must reference RCC_PERIPHCLK_USB.");

    // Codegen produces valid typed_firmware.c & DTB
    byte[] fp = FirmwareFingerprintEmitter.ComputeBytes(profile);
    byte[] dtb = PlatformDtbWriter.Write(profile.MainPlatform, fp);
    string fwC = TypedFirmwareEmitter.Emit(profile, (uint)dtb.Length);
    Assert(fwC.Contains("stm32h7_usb_device_driver", StringComparison.Ordinal), "typed_firmware.c must reference stm32h7_usb_device_driver.");
    Assert(fwC.Contains("USB1_OTG_HS_PERIPH_BASE", StringComparison.Ordinal), "typed_firmware.c must check USB1_OTG_HS_PERIPH_BASE.");
    Assert(fwC.Contains("OTG_HS_IRQn", StringComparison.Ordinal), "typed_firmware.c must check OTG_HS_IRQn.");
    Assert(fwC.Contains("USB_OTG_EMBEDDED_PHY", StringComparison.Ordinal), "typed_firmware.c must check USB_OTG_EMBEDDED_PHY.");
    Assert(fwC.Contains("STM32H7_USB_CLK_HSI48", StringComparison.Ordinal), "typed_firmware.c must emit STM32H7_USB_CLK_HSI48.");

    // Negative: FS with UsbSource = None rejected
    var noUsbClk = MakeBaseClock(UsbClockSource.None);
    ExpectProfileError("FS with UsbSource=None", new H7UsbTestBoard(chip, noUsbClk, () =>
    {
        var usb0 = new UsbDev("usb0", chip.USB1_OTG_HS)
        {
            Phy = UsbPhy.EmbeddedFs(dm: chip.PA11, dp: chip.PA12),
            Identity = id
        };
        return
        [
            new Uart("uart0", chip.USART1) { Tx = chip.PA9, Rx = chip.PA10 },
            usb0,
            new StubH7UsbBulkChild("bulk0", usb0, "Bulk", null)
        ];
    }), "OSCFG_CLOCK_CONFLICT");

    // Positive: Embedded FS with TransportMode.Dma is supported on USB1_OTG_HS (internal DMA Master 9)
    {
        var fsDmaBoard = new H7UsbTestBoard(chip, clk, () =>
        {
            var usb0 = new UsbDev("usb0", chip.USB1_OTG_HS)
            {
                Phy = UsbPhy.EmbeddedFs(dm: chip.PA11, dp: chip.PA12, transfer: Io.Dma()),
                Identity = id
            };
            return
            [
                new Uart("uart0", chip.USART1) { Tx = chip.PA9, Rx = chip.PA10 },
                usb0,
                new StubH7UsbBulkChild("bulk0", usb0, "Bulk", null)
            ];
        });
        var fsDmaProfile = HardwareProfile.From(fsDmaBoard, mainSourceFile: "board_fs_dma.cs");
        fsDmaProfile.Validate();
        Assert(fsDmaProfile.RequiresDma, "FS DMA board must set HardwareProfile.RequiresDma.");

        var compiledFsDma = fsDmaProfile.MainPlatform.Devices.OfType<UsbDev>().Single();
        var hwCfg = (CStruct)compiledFsDma.HwConfig;
        Assert(((CBool)hwCfg.Fields.Single(f => f.Name == "dma_enable").Value).Value,
            "FS DMA HwConfig must emit dma_enable = true.");
        Assert(compiledFsDma.DmaCaps.TxMasterId == 9 && compiledFsDma.DmaCaps.RxMasterId == 9,
            "FS DMA DmaCaps must emit dma_master_id = 9.");

        byte[] fsDmaFp = FirmwareFingerprintEmitter.ComputeBytes(fsDmaProfile);
        byte[] fsDmaDtb = PlatformDtbWriter.Write(fsDmaProfile.MainPlatform, fsDmaFp);
        string fsDmaFwC = TypedFirmwareEmitter.Emit(fsDmaProfile, (uint)fsDmaDtb.Length);
        Assert(fsDmaFwC.Contains("stm32h7_usb_device_driver", StringComparison.Ordinal),
            "FS DMA typed_firmware.c must reference stm32h7_usb_device_driver.");
    }

    // Negative: Pin conflict between UART4 (PA11/PA12) and USB FS (PA11/PA12)
    ExpectProfileError("FS PA11/PA12 pin conflict", new H7UsbTestBoard(chip, clk, () =>
    {
        var usb0 = new UsbDev("usb0", chip.USB1_OTG_HS)
        {
            Phy = UsbPhy.EmbeddedFs(dm: chip.PA11, dp: chip.PA12),
            Identity = id
        };
        return
        [
            new Uart("uart0", chip.USART1) { Tx = chip.PA9, Rx = chip.PA10 },
            new Uart("uart4", chip.UART4) { Tx = chip.PA12, Rx = chip.PA11 },
            usb0,
            new StubH7UsbBulkChild("bulk0", usb0, "Bulk", null)
        ];
    }), "OSCFG_PIN_CONFLICT");
}

static void TestStm32H7UsbDevUlpiHsNodeAndDualRcc(PartSelection chip)
{
    // External ULPI HS works even with UsbSource = None (external 60 MHz ULPI_CK)!
    var clkNone = MakeBaseClock(UsbClockSource.None);
    var id = new UsbDeviceIdentity(0x1209, 0x7231, 0x0100, "ICS", "ICS H723 ULPI HS", "ICS-HS01");

    var board = new H7UsbTestBoard(chip, clkNone, () =>
    {
        var usb0 = new UsbDev("usb0", chip.USB1_OTG_HS)
        {
            Phy = UsbPhy.UlpiHs(
                ck: chip.PA5, stp: chip.PC0, dir: chip.PC2_C, nxt: chip.PC3_C,
                data: [chip.PA3, chip.PB0, chip.PB1, chip.PB10, chip.PB11, chip.PB12, chip.PB13, chip.PB5]),
            Identity = id
        };
        return
        [
            new Uart("uart0", chip.USART1) { Tx = chip.PA9, Rx = chip.PA10 },
            usb0,
            new StubH7UsbBulkChild("bulk0", usb0, "ICS HS WinUSB", "{7B8F4C10-5E21-4A92-9D17-8B3F2201C723}")
        ];
    });

    var profile = HardwareProfile.From(board, mainSourceFile: "board_ulpi_hs.cs");
    profile.Validate();
    Assert(profile.RequiresDma, "ULPI HS DMA board must set HardwareProfile.RequiresDma.");

    var compiledUsb = profile.MainPlatform.Devices.OfType<UsbDev>().Single();
    Assert(compiledUsb.CompiledTopology is not null && compiledUsb.CompiledTopology.HsCapable,
        "ULPI HS node must compile with HsCapable = true.");
    Assert(compiledUsb.CompiledTopology!.HsConfigDesc.Length > 0 &&
           compiledUsb.CompiledTopology.FsConfigDesc.Length > 0 &&
           compiledUsb.CompiledTopology.DeviceQualifierDesc.Length == 10,
        "ULPI HS must emit HS + FS config descriptors and 10B Device Qualifier.");
    Assert(compiledUsb.DmaCaps.TxMasterId == 9 && compiledUsb.DmaCaps.RxMasterId == 9,
        "ULPI HS DMA caps must use Master ID 9.");

    // Strictly TWO separate RCC resources (never bitwise-OR CIdent!)
    var rccUses = compiledUsb.Resources.Where(r => ReferenceEquals(r.Provider, Stm32H7Providers.Rcc)).ToArray();
    Assert(rccUses.Length == 2, $"ULPI HS must emit exactly 2 RCC resources, got {rccUses.Length}.");
    var rcc0 = (CStruct)rccUses[0].Config;
    var rcc1 = (CStruct)rccUses[1].Config;
    Assert(((CIdent)rcc0.Fields.Single(f => f.Name == "ll_bus_periph").Value).Name == "LL_AHB1_GRP1_PERIPH_USB1OTGHS",
        "ULPI RCC[0] must be LL_AHB1_GRP1_PERIPH_USB1OTGHS.");
    Assert(((CInt)rcc0.Fields.Single(f => f.Name == "hal_periph_clk").Value).Value == 0UL,
        "ULPI RCC[0] hal_periph_clk must be 0.");
    Assert(((CIdent)rcc1.Fields.Single(f => f.Name == "ll_bus_periph").Value).Name == "LL_AHB1_GRP1_PERIPH_USB1OTGHSULPI",
        "ULPI RCC[1] must be LL_AHB1_GRP1_PERIPH_USB1OTGHSULPI.");
    Assert(((CInt)rcc1.Fields.Single(f => f.Name == "hal_periph_clk").Value).Value == 0UL,
        "ULPI RCC[1] hal_periph_clk must be 0.");

    // Verify 12 GPIO pin specs with PC2_C (port 2, pin 2) and PC3_C (port 2, pin 3) analog_switch = true
    var gpioUse = compiledUsb.Resources.Single(r => ReferenceEquals(r.Provider, Stm32H7Providers.Gpio));
    var gpioCfg = (CStruct)gpioUse.Config;
    var pinSpecs = ((CArray)gpioCfg.Fields.Single(f => f.Name == "pins").Value).Items
        .Select(x => (uint)((CInt)x).Value)
        .ToArray();
    Assert(pinSpecs.Length == 12, $"ULPI GPIO must emit 12 pin specs, got {pinSpecs.Length}.");

    uint pc2Spec = pinSpecs.Single(s => Stm32H7PinSpec.PortIndex(s) == 2u && Stm32H7PinSpec.Line(s) == 2u);
    uint pc3Spec = pinSpecs.Single(s => Stm32H7PinSpec.PortIndex(s) == 2u && Stm32H7PinSpec.Line(s) == 3u);
    Assert(Stm32H7PinSpec.AnalogSwitch(pc2Spec), "ULPI PC2_C must set analog_switch = true.");
    Assert(Stm32H7PinSpec.AnalogSwitch(pc3Spec), "ULPI PC3_C must set analog_switch = true.");

    // Non-analog pins must have analog_switch = false
    uint pa5Spec = pinSpecs.Single(s => Stm32H7PinSpec.PortIndex(s) == 0u && Stm32H7PinSpec.Line(s) == 5u);
    Assert(!Stm32H7PinSpec.AnalogSwitch(pa5Spec), "ULPI PA5 must set analog_switch = false.");

    // Emit typed_firmware.c & DTB cleanly
    byte[] fp = FirmwareFingerprintEmitter.ComputeBytes(profile);
    byte[] dtb = PlatformDtbWriter.Write(profile.MainPlatform, fp);
    string fwC = TypedFirmwareEmitter.Emit(profile, (uint)dtb.Length);
    Assert(fwC.Contains("LL_AHB1_GRP1_PERIPH_USB1OTGHSULPI", StringComparison.Ordinal),
        "typed_firmware.c must check LL_AHB1_GRP1_PERIPH_USB1OTGHSULPI.");
    Assert(fwC.Contains("USB_OTG_ULPI_PHY", StringComparison.Ordinal) &&
           fwC.Contains("USBD_HS_SPEED", StringComparison.Ordinal),
        "typed_firmware.c must check USB_OTG_ULPI_PHY and USBD_HS_SPEED.");
}

static void TestDuplicateControllerConflictKey(PartSelection chip)
{
    var clk = MakeBaseClock(UsbClockSource.Hsi48);
    var id = new UsbDeviceIdentity(0x1209, 0x7230, 0x0100, "ICS", "ICS Dup", "ICS-DUP");

    // Two UsbDev instances targeting USB1_OTG_HS must collide on ResourceKey("usb-controller", "USB1_OTG_HS")
    ExpectProfileError("duplicate USB1_OTG_HS controller", new H7UsbTestBoard(chip, clk, () =>
    {
        var usb0 = new UsbDev("usb0", chip.USB1_OTG_HS)
        {
            Phy = UsbPhy.EmbeddedFs(dm: chip.PA11, dp: chip.PA12),
            Identity = id
        };
        var usb1 = new UsbDev("usb1", chip.USB1_OTG_HS)
        {
            Phy = UsbPhy.UlpiHs(
                ck: chip.PA5, stp: chip.PC0, dir: chip.PC2_C, nxt: chip.PC3_C,
                data: [chip.PA3, chip.PB0, chip.PB1, chip.PB10, chip.PB11, chip.PB12, chip.PB13, chip.PB5]),
            Identity = id
        };
        return
        [
            new Uart("uart0", chip.USART1) { Tx = chip.PA9, Rx = chip.PA10 },
            usb0,
            usb1,
            new StubH7UsbBulkChild("bulk0", usb0, "Bulk0", null),
            new StubH7UsbBulkChild("bulk1", usb1, "Bulk1", null)
        ];
    }), "usb-controller");
}

static void TestDwc2UsbFifoPlannerAndOverflowDiagnostics(PartSelection chip)
{
    var src = new SourceRef("H723UsbChecks.cs", "Dwc2Fifo");

    // 1. Real STM32H7 4-in-1 FS (IRQ) & ULPI HS (DMA) via UsbDev -> Dwc2UsbFifoPlanner
    {
        var clk = MakeBaseClock(UsbClockSource.Hsi48);
        var id = new UsbDeviceIdentity(0x1209, 0x7230, 0x0100, "ICS", "ICS Quad FS", "ICS-QFS");
        var fsBoard = new H7UsbTestBoard(chip, clk, () =>
        {
            var usb0 = new UsbDev("usb0", chip.USB1_OTG_HS)
            {
                Phy = UsbPhy.EmbeddedFs(dm: chip.PA11, dp: chip.PA12),
                Identity = id,
                Functions =
                [
                    new UsbSerial("usb_cdc0") { InterfaceName = "ICS Debug VCOM" },
                    new UsbBulk("usb_bulk0") { InterfaceName = "ICS Bulk", WinUsbInterfaceGuid = "{7B8F4C10-5E21-4A92-9D17-8B3F2201C723}" },
                    new UsbNet("usb_net0") { InterfaceName = "ICS Net", MacAddress = "02:49:43:53:72:30" },
                    new UsbMsc("usb_msc0") { InterfaceName = "ICS MSC" }
                ]
            };
            return [new Uart("uart0", chip.USART1) { Tx = chip.PA9, Rx = chip.PA10 }, usb0];
        });
        var fsProf = HardwareProfile.From(fsBoard, mainSourceFile: "board_qfs.cs");
        fsProf.Validate();
        var compiledFs = fsProf.MainPlatform.Devices.OfType<UsbDev>().Single();
        var fsPlan = compiledFs.CompiledTopology?.FifoPlan as Dwc2UsbFifoPlan;
        Assert(fsPlan is { RxFifoWords: 224, TotalAllocatedFifoWords: 768, DmaOverheadWords: 0 },
            $"STM32H7 Quad FS Dwc2UsbFifoPlan mismatch: {fsPlan}");
        var fsHwCfg = (CStruct)compiledFs.HwConfig;
        Assert(((CInt)fsHwCfg.Fields.Single(f => f.Name == "rx_fifo_words").Value).Value == 224UL &&
               ((CArray)fsHwCfg.Fields.Single(f => f.Name == "tx_fifo_words").Value).Items.Count == fsPlan!.TxFifoWords.Length,
            "STM32H7 UsbDev.HwConfig must emit rx_fifo_words and tx_fifo_words from Dwc2UsbFifoPlan.");
    }

    {
        var clkNone = MakeBaseClock(UsbClockSource.None);
        var id = new UsbDeviceIdentity(0x1209, 0x7231, 0x0100, "ICS", "ICS Quad HS", "ICS-QHS");
        var hsBoard = new H7UsbTestBoard(chip, clkNone, () =>
        {
            var usb0 = new UsbDev("usb0", chip.USB1_OTG_HS)
            {
                Phy = UsbPhy.UlpiHs(
                    ck: chip.PA5, stp: chip.PC0, dir: chip.PC2_C, nxt: chip.PC3_C,
                    data: [chip.PA3, chip.PB0, chip.PB1, chip.PB10, chip.PB11, chip.PB12, chip.PB13, chip.PB5]),
                Identity = id,
                Functions =
                [
                    new UsbSerial("usb_cdc0") { InterfaceName = "ICS Debug VCOM" },
                    new UsbBulk("usb_bulk0") { InterfaceName = "ICS Bulk", WinUsbInterfaceGuid = "{7B8F4C10-5E21-4A92-9D17-8B3F2201C723}" },
                    new UsbNet("usb_net0") { InterfaceName = "ICS Net", MacAddress = "02:49:43:53:72:30" },
                    new UsbMsc("usb_msc0") { InterfaceName = "ICS MSC" }
                ]
            };
            return [new Uart("uart0", chip.USART1) { Tx = chip.PA9, Rx = chip.PA10 }, usb0];
        });
        var hsProf = HardwareProfile.From(hsBoard, mainSourceFile: "board_qhs.cs");
        hsProf.Validate();
        var compiledHs = hsProf.MainPlatform.Devices.OfType<UsbDev>().Single();
        var hsPlan = compiledHs.CompiledTopology?.FifoPlan as Dwc2UsbFifoPlan;
        Assert(hsPlan is { RxFifoWords: 280, TotalAllocatedFifoWords: 856, DmaOverheadWords: 18 },
            $"STM32H7 Quad HS DMA Dwc2UsbFifoPlan mismatch: {hsPlan}");
    }

    // 2. Manual gap-slot 16w padding (EP1 & EP3 -> tx_fifo_count=4, TxFifoWords[2]==16)
    {
        var allocs = new Dictionary<string, CompiledUsbFunctionAllocation>(StringComparer.Ordinal)
        {
            ["b1"] = new("b1", UsbFunctionKind.VendorBulk, 0, 1, 0, 1, 1, 64, 64, 4, 0),
            ["b2"] = new("b2", UsbFunctionKind.VendorBulk, 1, 1, 0, 3, 3, 64, 64, 5, 0)
        };
        var ctx = new ValidationContext();
        var plan = new Dwc2UsbFifoPlanner(1024).Plan(
            new UsbFifoPlanInput(UsbPhyKind.EmbeddedFs, TransportMode.Irq, false, 9, allocs), ctx, src, "usb_gap") as Dwc2UsbFifoPlan;
        Assert(!ctx.HasErrors && plan is not null && plan.TxFifoWords.Length == 4 && plan.TxFifoWords[2] == 16 &&
               plan.TotalAllocatedFifoWords == plan.RxFifoWords + plan.TxFifoWords.Sum(w => (int)w),
            $"DWC2 gap slot EP2 expected 16w with count=4, got: {plan}");
    }

    // 3. HS + DMA overflow: 6 Bulk EPs on 1024w DWC2 -> OSCFG_USB_FIFO_OVERFLOW
    {
        var allocs = Enumerable.Range(1, 6).ToDictionary(
            i => $"bulk{i}",
            i => new CompiledUsbFunctionAllocation($"bulk{i}", UsbFunctionKind.VendorBulk, (byte)(i - 1), 1, 0, (byte)i, (byte)i, 64, 512, (byte)(3 + i), 0),
            StringComparer.Ordinal);
        var ctx = new ValidationContext();
        var plan = new Dwc2UsbFifoPlanner(1024).Plan(
            new UsbFifoPlanInput(UsbPhyKind.ExternalUlpiHs, TransportMode.Dma, true, 9, allocs), ctx, src, "usb_hs_ovf");
        Assert(plan is null && ctx.Errors.Any(e => e.Category == "OSCFG_USB_FIFO_OVERFLOW"),
            "DWC2 HS+DMA 6 Bulk EPs must fail OSCFG_USB_FIFO_OVERFLOW.");
    }

    // 4. DMA 18-word overhead boundary: TotalFifoWords=425 -> Irq(417<=425) passes, Dma(417+18=435>425) overflows
    {
        var allocs = new Dictionary<string, CompiledUsbFunctionAllocation>(StringComparer.Ordinal)
        {
            ["b0"] = new("b0", UsbFunctionKind.VendorBulk, 0, 1, 0, 1, 1, 64, 512, 4, 0)
        };
        var ctxIrq = new ValidationContext();
        var irqPlan = new Dwc2UsbFifoPlanner(425).Plan(
            new UsbFifoPlanInput(UsbPhyKind.ExternalUlpiHs, TransportMode.Irq, true, 9, allocs), ctxIrq, src, "usb_s");
        Assert(!ctxIrq.HasErrors && irqPlan is Dwc2UsbFifoPlan { DmaOverheadWords: 0 },
            "DWC2 HS Slave within 425w must pass.");

        var ctxDma = new ValidationContext();
        var dmaPlan = new Dwc2UsbFifoPlanner(425).Plan(
            new UsbFifoPlanInput(UsbPhyKind.ExternalUlpiHs, TransportMode.Dma, true, 9, allocs), ctxDma, src, "usb_d");
        Assert(dmaPlan is null && ctxDma.Errors.Any(e => e.Category == "OSCFG_USB_FIFO_OVERFLOW"),
            "DWC2 HS DMA exceeding 425w due to 18w overhead must report OSCFG_USB_FIFO_OVERFLOW.");
    }

    // 5. FS manual gap slots overflowing 180w & TotalFifoWords < 64 rejected
    {
        var allocs = new Dictionary<string, CompiledUsbFunctionAllocation>(StringComparer.Ordinal)
        {
            ["b8"] = new("b8", UsbFunctionKind.VendorBulk, 0, 1, 0, 8, 8, 64, 64, 4, 0)
        };
        var ctxFs = new ValidationContext();
        _ = new Dwc2UsbFifoPlanner(180).Plan(
            new UsbFifoPlanInput(UsbPhyKind.EmbeddedFs, TransportMode.Irq, false, 9, allocs), ctxFs, src, "usb_fs");
        Assert(ctxFs.Errors.Any(e => e.Category == "OSCFG_USB_FIFO_OVERFLOW"),
            "DWC2 FS manual gap slots overflowing 180w must report OSCFG_USB_FIFO_OVERFLOW.");

        var ctxSmall = new ValidationContext();
        _ = new Dwc2UsbFifoPlanner(32).Plan(
            new UsbFifoPlanInput(UsbPhyKind.EmbeddedFs, TransportMode.Irq, false, 9, allocs), ctxSmall, src, "usb_small");
        Assert(ctxSmall.Errors.Any(e => e.Category == "OSCFG_VALUE_RANGE"),
            "DWC2 TotalFifoWords < 64 must report OSCFG_VALUE_RANGE.");
    }
}

static void TestAlsoSupportClockValidationAndGate1(PartSelection chip)
{
    // 1. Open-ended AlsoSupport(UsbDev.Support()) with UsbSource = None must be rejected
    var clkNone = MakeBaseClock(UsbClockSource.None);
    ExpectProfileError("AlsoSupport FS USB with UsbSource=None", new H7UsbTestBoard(
        chip, clkNone,
        () => [new Uart("uart0", chip.USART1) { Tx = chip.PA9, Rx = chip.PA10 }],
        alsoSupport: [UsbDev.Support()],
        aliases: [Alias.Required("debug", "uart0")]),
        "OSCFG_CLOCK_CONFLICT");

    // 2. Same AlsoSupport with UsbSource = Hsi48 passes cleanly
    var clkHsi48 = MakeBaseClock(UsbClockSource.Hsi48);
    var reservedBoard = new H7UsbTestBoard(
        chip, clkHsi48,
        () => [new Uart("uart0", chip.USART1) { Tx = chip.PA9, Rx = chip.PA10 }],
        alsoSupport: [UsbDev.Support()],
        aliases: [Alias.Required("debug", "uart0")]);
    var reservedProfile = HardwareProfile.From(reservedBoard, mainSourceFile: "board_reserved.cs");
    reservedProfile.Validate();
    _ = chip.BuildFirmwareObjects(reservedProfile.MainPlatform, CollectAllProfileDevices(reservedProfile));

    // 3. Gate 1: Single firmware with FS main board + ULPI HS derived board
    var mainFs = new H7UsbGate1MainBoard();
    var derivedHs = new H7UsbGate1UlpiDerivedBoard();
    var gate1Profile = HardwareProfile.From(mainFs, [(derivedHs, "derived_ulpi.cs")], mainSourceFile: "board_main.cs");
    gate1Profile.Validate();
    byte[] fp = FirmwareFingerprintEmitter.ComputeBytes(gate1Profile);
    byte[] mainDtb = PlatformDtbWriter.Write(gate1Profile.MainPlatform, fp);
    byte[] hsDtb = PlatformDtbWriter.Write(gate1Profile.DerivedBoards[0].Platform, fp);
    string fwC = TypedFirmwareEmitter.Emit(gate1Profile, (uint)mainDtb.Length);
    Assert(hsDtb.Length > mainDtb.Length, "Gate 1 ULPI HS derived DTB must contain HS descriptors.");
    Assert(fwC.Contains("stm32h7_usb_device_driver", StringComparison.Ordinal), "Gate 1 firmware must include stm32h7_usb_device_driver.");
}

static void TestArmCrossCompileAndSymbolGuards(string repoRoot)
{
    // Source-level multi-OTG guard: outside the #ifdef-guarded usb_expected_irqn() lookup table
    // (Gate-6 instance->IRQ validation for both HS and FS instances), stm32h7_usb_device.c must
    // contain ZERO single-instance USB1_OTG_HS / USB_OTG_HS / OTG_HS_IRQn hardcoding and must
    // validate via IS_PCD_ALL_INSTANCE.
    string usbSrcPath = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "native", "chip", "typed", "stm32h7_usb_device.c");
    string usbSrc = File.ReadAllText(usbSrcPath);
    string usbSrcBody = usbSrc;
    int irqMapStart = usbSrc.IndexOf("static bool usb_expected_irqn(", StringComparison.Ordinal);
    if (irqMapStart >= 0)
    {
        int irqMapEnd = usbSrc.IndexOf("\n}\n", irqMapStart, StringComparison.Ordinal);
        Assert(irqMapEnd > irqMapStart, "Malformed usb_expected_irqn() helper in stm32h7_usb_device.c.");
        string irqMapText = usbSrc[irqMapStart..(irqMapEnd + 3)];
        Assert(irqMapText.Contains("#ifdef USB_OTG_HS", StringComparison.Ordinal) &&
               irqMapText.Contains("#ifdef USB_OTG_FS", StringComparison.Ordinal),
            "usb_expected_irqn() in stm32h7_usb_device.c must guard both USB_OTG_HS and USB_OTG_FS via #ifdef.");
        usbSrcBody = usbSrc.Remove(irqMapStart, irqMapEnd + 3 - irqMapStart);
    }
    Assert(!usbSrcBody.Contains("USB1_OTG_HS", StringComparison.Ordinal) &&
           !usbSrcBody.Contains("USB_OTG_HS", StringComparison.Ordinal) &&
           !usbSrcBody.Contains("OTG_HS_IRQn", StringComparison.Ordinal),
        "stm32h7_usb_device.c must contain zero hardcoded USB1_OTG_HS / USB_OTG_HS / OTG_HS_IRQn single-instance coupling outside usb_expected_irqn().");
    Assert(usbSrc.Contains("IS_PCD_ALL_INSTANCE", StringComparison.Ordinal),
        "stm32h7_usb_device.c must validate cfg->instance via IS_PCD_ALL_INSTANCE for multi-OTG support.");

    var mainFs = new H7UsbGate1MainBoard();
    var derivedHs = new H7UsbGate1UlpiDerivedBoard();
    var profile = HardwareProfile.From(mainFs, [(derivedHs, "derived_ulpi.cs")], mainSourceFile: "board_main.cs");
    profile.Validate();

    var ccTemp = Directory.CreateTempSubdirectory("csconfig-h723-usb-gcc-");
    try
    {
        PlatformArtifacts.Write(ccTemp.FullName, profile);
        string fwCPath = Path.Combine(ccTemp.FullName, "generated", "typed", "typed_firmware.c");
        string incStage = Path.Combine(ccTemp.FullName, "stage_inc");
        Directory.CreateDirectory(Path.Combine(incStage, "nuttx"));
        Directory.CreateDirectory(Path.Combine(incStage, "arch", "chip"));
        Directory.CreateDirectory(Path.Combine(incStage, "arch", "board"));
        CopyDirectoryRecursive(Path.Combine(repoRoot, "nuttx", "arch", "arm", "include"), Path.Combine(incStage, "arch"));
        CopyDirectoryRecursive(Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "native", "include"), Path.Combine(incStage, "arch", "chip"));
        File.Copy(Path.Combine(repoRoot, "nuttx", "include", "nuttx", "lib", "math.h"), Path.Combine(incStage, "math.h"), overwrite: true);
        File.WriteAllText(Path.Combine(incStage, "arch", "board", "board.h"), "#pragma once\n");
        File.WriteAllText(Path.Combine(incStage, "test_h7_usb.h"), """
            #pragma once
            #include <nuttx/typed/driver.h>
            struct test_h7_usb_child_hw_cfg { uint8_t reserved; };
            OS_DRIVER_DECLARE(test_h7_usb_child_drv, struct test_h7_usb_child_hw_cfg);
            """);
        File.WriteAllText(Path.Combine(incStage, "nuttx", "config.h"), """
            #pragma once
            #define CONFIG_ARCH_ARM 1
            #define CONFIG_ARCH_ARMV7M 1
            #define CONFIG_ARCH_CORTEXM7 1
            #define CONFIG_ARCH_CHIP_STM32H7 1
            #define CONFIG_ARCH_CHIP_STM32H723ZG 1
            #define CONFIG_STM32H7_EXT_IRQ_COUNT 163
            #define CONFIG_ARCH_FPU 1
            #define CONFIG_ARCH_DPFPU 1
            #define CONFIG_ARMV7M_ICACHE 1
            #define CONFIG_ARMV7M_DCACHE 1
            #define CONFIG_ARMV7M_DTCM 1
            #define CONFIG_ARMV7M_SYSTICK 1
            #define CONFIG_TIMER 1
            #define CONFIG_TIMER_ARCH 1
            #define CONFIG_LIBC_ARCH_ATOMIC 1
            #define CONFIG_IDLETHREAD_STACKSIZE 2048
            #define CONFIG_MAX_TASKS 16
            #define CONFIG_NFILE_DESCRIPTORS_PER_BLOCK 8
            #define CONFIG_LIBC_MAX_EXITFUNS 1
            #define CONFIG_LIBC_OPEN_MAX 256
            #define CONFIG_LIBC_MUTEX_BACKTRACE 0
            #define CONFIG_MM_BACKTRACE -1
            #define CONFIG_MM_HEAP_MEMPOOL_THRESHOLD 0
            #define CONFIG_MM_DEFAULT_ALIGNMENT 8
            #define CONFIG_FORTIFY_SOURCE 0
            #define CONFIG_TLS_NCLEANUP 0
            #define CONFIG_TLS_TASK_NELEM 0
            #define CONFIG_FS_LOCK_BUCKET_SIZE 0
            #define CONFIG_FS_BACKTRACE 0
            #define CONFIG_RR_INTERVAL 200
            #define CONFIG_SCHED_STACK_RECORD 0
            #define CONFIG_TASK_NAME_SIZE 31
            #define CONFIG_PTHREAD_MUTEX_ROBUST 1
            #define CONFIG_TYPED_DRIVER_FRAMEWORK 1
            #define CONFIG_OS_DMA 1
            #define CONFIG_OS_UART 1
            #define CONFIG_OS_USB_DEV 1
            #define CONFIG_STM32H7_UART 1
            #define CONFIG_STM32H7_USB_DEVICE 1
            """);

        string gccInc = RunToolCapture("arm-none-eabi-gcc", ["-print-file-name=include"]).Trim();
        string h7Root = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7");
        string halSrc = Path.Combine(h7Root, "hal", "STM32H7xx_HAL_Driver", "Src");
        string[] baseArgs =
        [
            "-c", "-mcpu=cortex-m7", "-mthumb", "-mfpu=fpv5-d16", "-mfloat-abi=hard",
            "-Og", "-std=c11", "-fno-short-enums", "--param=min-pagesize=0",
            "-ffunction-sections", "-fdata-sections",
            "-D__NuttX__", "-D__KERNEL__", "-DUSE_HAL_DRIVER", "-DSTM32H723xx",
            "-nostdinc",
            "-include", Path.Combine(h7Root, "native", "include", "stm32h7_cmsis.h"),
            "-I" + ccTemp.FullName,
            "-I" + incStage,
            "-I" + Path.Combine(repoRoot, "nuttx"),
            "-I" + Path.Combine(repoRoot, "nuttx", "include"),
            "-I" + Path.Combine(h7Root, "native", "chip"),
            "-I" + Path.Combine(h7Root, "native", "include"),
            "-I" + Path.Combine(h7Root, "hal", "STM32H7xx_HAL_Driver", "Inc"),
            "-I" + Path.Combine(h7Root, "hal", "CMSIS", "Core", "Include"),
            "-I" + Path.Combine(h7Root, "hal", "CMSIS", "Device", "ST", "STM32H7xx", "Include"),
            "-isystem", gccInc
        ];
        string[] ownFlags = [..baseArgs, "-Wundef", "-Wshadow", "-Wstrict-prototypes", "-Wall", "-Wextra", "-Werror"];
        string[] vendorFlags = [..baseArgs, "-Wall", "-Werror"];

        string usbDevObj = Path.Combine(ccTemp.FullName, "stm32h7_usb_device.o");
        string llUsbObj = Path.Combine(ccTemp.FullName, "stm32h7xx_ll_usb.o");

        RunToolCapture("arm-none-eabi-gcc", [..ownFlags, fwCPath, "-o", Path.Combine(ccTemp.FullName, "typed_firmware.o")]);
        RunToolCapture("arm-none-eabi-gcc", [..ownFlags, Path.Combine(h7Root, "native", "chip", "typed", "stm32h7_usb_device.c"), "-o", usbDevObj]);
        RunToolCapture("arm-none-eabi-gcc", [..ownFlags, Path.Combine(h7Root, "native", "chip", "stm32h723", "stm32h723_clock.c"), "-o", Path.Combine(ccTemp.FullName, "stm32h723_clock.o")]);
        RunToolCapture("arm-none-eabi-gcc", [..ownFlags, Path.Combine(h7Root, "native", "chip", "typed", "stm32h7_memory.c"), "-o", Path.Combine(ccTemp.FullName, "stm32h7_memory.o")]);
        RunToolCapture("arm-none-eabi-gcc", [..ownFlags, Path.Combine(repoRoot, "nuttx", "drivers", "typed", "usb", "usb_dev.c"), "-o", Path.Combine(ccTemp.FullName, "usb_dev.o")]);
        RunToolCapture("arm-none-eabi-gcc", [..ownFlags, Path.Combine(repoRoot, "nuttx", "drivers", "typed", "usb", "usb_dev_ep.c"), "-o", Path.Combine(ccTemp.FullName, "usb_dev_ep.o")]);
        RunToolCapture("arm-none-eabi-gcc", [..ownFlags, Path.Combine(repoRoot, "nuttx", "drivers", "typed", "usb", "usb_ep0.c"), "-o", Path.Combine(ccTemp.FullName, "usb_ep0.o")]);
        RunToolCapture("arm-none-eabi-gcc", [..vendorFlags, Path.Combine(halSrc, "stm32h7xx_ll_usb.c"), "-o", llUsbObj]);

        // Verify ST LL Plan A symbol invariants on compiled object files
        string nmOut = RunToolCapture("arm-none-eabi-nm", [usbDevObj]);
        Assert(nmOut.Contains("stm32h7_usb_device_driver", StringComparison.Ordinal),
            "stm32h7_usb_device.o must export stm32h7_usb_device_driver.");
        Assert(!nmOut.Contains("HAL_PCD_IRQHandler", StringComparison.Ordinal),
            "stm32h7_usb_device.o must NEVER reference HAL_PCD_IRQHandler.");
        Assert(!nmOut.Contains("HAL_PWREx_EnableUSBReg", StringComparison.Ordinal),
            "stm32h7_usb_device.o must NEVER call HAL_PWREx_EnableUSBReg().");
        Assert(nmOut.Contains("HAL_PWREx_EnableUSBVoltageDetector", StringComparison.Ordinal),
            "stm32h7_usb_device.o must call HAL_PWREx_EnableUSBVoltageDetector().");
        Assert(nmOut.Contains("USB_CoreInit", StringComparison.Ordinal) &&
               nmOut.Contains("USB_EPStartXfer", StringComparison.Ordinal) &&
               !nmOut.Contains("HAL_PCDEx_", StringComparison.Ordinal) &&
               !nmOut.Contains("g_usb_fifo_stub", StringComparison.Ordinal),
            "stm32h7_usb_device.o must use official ST LL USB primitives without HAL_PCDEx / 1.25 KB g_usb_fifo_stub.");

        // Partial relocatable link check: stm32h7_usb_device.o + ll_usb.o must resolve all LL symbols without hal_pcd.o / hal_pcd_ex.o
        string linkedObj = Path.Combine(ccTemp.FullName, "usb_backend_linked.o");
        RunToolCapture("arm-none-eabi-ld", ["-r", usbDevObj, llUsbObj, "-o", linkedObj]);
        string linkedUndef = RunToolCapture("arm-none-eabi-nm", ["-u", linkedObj]);
        Assert(!linkedUndef.Contains("USB_", StringComparison.Ordinal) &&
               !linkedUndef.Contains("HAL_PCD", StringComparison.Ordinal),
            $"Relocatable link left unresolved USB/PCD symbols:\n{linkedUndef}");
    }
    finally
    {
        ccTemp.Delete(recursive: true);
    }
}

static void CopyDirectoryRecursive(string srcDir, string dstDir)
{
    Directory.CreateDirectory(dstDir);
    foreach (string file in Directory.GetFiles(srcDir))
        File.Copy(file, Path.Combine(dstDir, Path.GetFileName(file)), overwrite: true);
    foreach (string dir in Directory.GetDirectories(srcDir))
        CopyDirectoryRecursive(dir, Path.Combine(dstDir, Path.GetFileName(dir)));
}

static string RunToolCapture(string exe, string[] toolArgs)
{
    var psi = new ProcessStartInfo(exe)
    {
        RedirectStandardOutput = true,
        RedirectStandardError = true,
        UseShellExecute = false
    };
    foreach (string a in toolArgs)
        psi.ArgumentList.Add(a);
    using var proc = Process.Start(psi) ?? throw new InvalidOperationException($"Failed to launch '{exe}'.");
    var stderrTask = proc.StandardError.ReadToEndAsync();
    string stdout = proc.StandardOutput.ReadToEnd();
    string stderr = stderrTask.GetAwaiter().GetResult();
    proc.WaitForExit();
    if (proc.ExitCode != 0)
        throw new InvalidOperationException($"'{exe}' exited with code {proc.ExitCode}:\n{stdout}\n{stderr}");
    return stdout;
}

sealed class StubH7UsbBulkChild(
    string name,
    IDeviceNode parent,
    string interfaceName,
    string? winUsbGuid,
    CompiledUsbFunctionAllocation? compiled = null) : IUsbBulkFunctionNode, IBindableDeviceNode
{
    private static readonly DriverRef Drv = new(
        "test_h7_usb_child_drv", "test,h7-usb-child", "<test_h7_usb.h>", "TEST_H7_USB_CHILD", UartFamily.Ref);

    private static readonly CValue CleanUartFamCfg = new CStruct(
        ((CStruct)UartFamily.Ref.ConfigSchema!).Type,
        ((CStruct)UartFamily.Ref.ConfigSchema!).Fields
            .Select(f => f.Name == "rx_ring" ? new CField(f.Name, CNull.Value) : f)
            .ToArray());

    public string Name => name;
    public IDeviceNode? Parent => parent;
    public FamilyRef Family => UartFamily.Ref;
    public DriverRef Driver => Drv;
    public SourceRef Source => new("board.cs", name);
    public InitLevel Level => InitLevel.External;
    public IEnumerable<ResourceUse> Resources => [];
    public CValue HwConfig => CNull.Value;
    public CValue FamilyConfig => CleanUartFamCfg;
    public IEnumerable<StorageRequest> Storage => [];
    public void Validate(ValidationContext ctx) { }

    public UsbFunctionKind FunctionKind => UsbFunctionKind.VendorBulk;
    public string InterfaceName => interfaceName;
    public string? WinUsbInterfaceGuid => winUsbGuid;
    public byte? ManualIntInEp => null;
    public byte? ManualBulkInEp => null;
    public byte? ManualBulkOutEp => null;
    public CompiledUsbFunctionAllocation? CompiledAllocation => compiled;

    public IUsbFunctionNode WithCompiledAllocation(IUsbDeviceNode compiledParent, CompiledUsbFunctionAllocation allocation) =>
        new StubH7UsbBulkChild(Name, compiledParent, InterfaceName, WinUsbInterfaceGuid, allocation);

    public IDeviceNode Bind(NodeBindContext ctx)
    {
        IDeviceNode? resolved = ctx.AssignedParent ?? ctx.ResolveOrNull(parent);
        return resolved is not null && !ReferenceEquals(resolved, parent)
            ? new StubH7UsbBulkChild(Name, resolved, InterfaceName, WinUsbInterfaceGuid, compiled)
            : this;
    }
}

sealed class H7UsbTestBoard(
    PartSelection chip,
    H723ClockPlan clock,
    Func<IEnumerable<IDeviceNode>> devicesFactory,
    IReadOnlyList<DriverSupport>? alsoSupport = null,
    Aliases? aliases = null) : BoardDefinition
{
    public override IChip Chip => chip;
    public override IClockPlan Clock => clock;
    public override IEnumerable<IDeviceNode> Devices => devicesFactory();
    public override Aliases Aliases => aliases ?? [Alias.Required("debug", "uart0"), Alias.Required("usb_main", "usb0")];
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080F0000, 16384),
        AlsoSupport = alsoSupport ?? []
    };
}

sealed class H7UsbGate1MainBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        UsbSource = UsbClockSource.Hsi48,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    private static readonly UsbDeviceIdentity Id = new(0x1209, 0x7230, 0x0100, "ICS", "ICS Gate1 FS", "ICS-G1-FS");

    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var usb0 = new UsbDev("usb0", H723.USB1_OTG_HS)
            {
                Phy = UsbPhy.EmbeddedFs(dm: H723.PA11, dp: H723.PA12, transfer: Io.Dma()),
                Identity = Id
            };
            return
            [
                new Uart("uart0", H723.USART1) { Tx = H723.PA9, Rx = H723.PA10 },
                usb0,
                new StubH7UsbBulkChild("bulk0", usb0, "ICS FS Bulk", "{7B8F4C10-5E21-4A92-9D17-8B3F2201C723}")
            ];
        }
    }
    public override Aliases Aliases => [Alias.Required("debug", "uart0"), Alias.Required("usb_main", "usb0")];
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080F0000, 16384)
    };
}

sealed class H7UsbGate1UlpiDerivedBoard : DerivedBoard<H7UsbGate1MainBoard>
{
    private static readonly UsbDeviceIdentity Id = new(0x1209, 0x7231, 0x0100, "ICS", "ICS Gate1 ULPI HS", "ICS-G1-HS");

    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var h723 = (PartSelection)Chip;
            var usb0 = new UsbDev("usb0", h723.USB1_OTG_HS)
            {
                Phy = UsbPhy.UlpiHs(
                    ck: h723.PA5, stp: h723.PC0, dir: h723.PC2_C, nxt: h723.PC3_C,
                    data: [h723.PA3, h723.PB0, h723.PB1, h723.PB10, h723.PB11, h723.PB12, h723.PB13, h723.PB5]),
                Identity = Id
            };
            return
            [
                Base.Device("uart0"),
                usb0,
                new StubH7UsbBulkChild("bulk0", usb0, "ICS HS Bulk", "{7B8F4C10-5E21-4A92-9D17-8B3F2201C723}")
            ];
        }
    }
    public override Aliases Aliases => [Alias.Bind("debug", "uart0"), Alias.Bind("usb_main", "usb0")];
    public override Chosen Chosen => new() { Console = "uart0" };
}
