#:project ../Hardware/CSConfig.Hardware.csproj
#:project ../Codegen/CSConfig.Codegen.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:property PublishAot=false
using System.Buffers.Binary;
using System.Runtime.CompilerServices;
using System.Text;
using System.Text.Json;
using CSConfig.Codegen;
using CSConfig.Hardware;
using CSConfig.NuttX;
using CSConfig.NuttX.Families;
using CSConfig.NuttX.Families.Usb;

TestCBytesBoundsAndRoundTrip();
TestCBytesSchemaMergeValidationAndFingerprint();
TestCBytesSchemaMergeRegressions();
TestImmutableBaseDeviceAcrossDerivedBoards();
TestManualAndAutoEndpoints();
TestManualEndpointConflictsAndOutOfRange();
TestDuplicateControllerInstanceRejected();
TestEmptyUsbFunctionsRejected();
TestDualSpeedFsHsDescriptorsAndWinUsbMsOs20();
TestSingleInterfaceNonCompositeWinUsbMsOs20();
TestSingleFunctionNonCompositeCdcNcmMsOs20();
TestControllerNeutralFifoPlannerSeam();
TestUsbDevFamilyRegistrationAndCodegen();
TestUsbSerialAndBulkFamiliesEndToEnd();
TestUsbMscFamilyEndToEnd();
TestUsbNetAndFourInOneCompositeEndToEnd();
TestSynthetic64ByteAndUncachedChipCacheLinePortability();
TestTransportAgnosticConsoleAndExternalDeviceAliases();
TestUser2NeutralUsbDefaults();
TestCommonV3UsbInvariants();

Console.WriteLine("All UsbCompilerChecks (Batch 1 + Batch 2A + Batch 3 + Batch 4 + Batch 5 4-in-1 UsbNet + 64B CacheLine + Console/ExternalAliases + CommonV3) passed.");
return 0;

static void TestCommonV3UsbInvariants([CallerFilePath] string thisFile = "")
{
    string repoRoot = Path.GetFullPath(Path.Combine(Path.GetDirectoryName(thisFile)!, "..", "..", "..", ".."));

    // 1. UsbDevFamily emits allow_bounce = false for DMA controller configurations.
    var dmaProfile = HardwareProfile.From(
        new UsbConsoleAndExternalAliasBoard(),
        mainSourceFile: "board_usb_v3_bounce.cs");
    dmaProfile.Validate();
    string usbDevFamilyCs = File.ReadAllText(Path.Combine(
        repoRoot, "nuttx", "tools", "CSConfig", "Hosts", "NuttX", "Families", "Usb", "UsbDevFamily.cs"));
    Assert(usbDevFamilyCs.Contains("AllowBounce: false", StringComparison.Ordinal),
        "UsbDevFamily.cs must pin AllowBounce: false for zero-bounce USB DMA.");

    // 2. USB Kconfig and CSConfig.cs mirror the 7 MSC tuning knobs and align OS_USB_NET to SCHED_HPWORK.
    string usbKconfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "usb", "Kconfig"));
    string usbCsConfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "usb", "CSConfig.cs"));
    string[] mscKconfigKnobs =
    [
        "config OS_USB_MSC_DEFAULT_SVC_PRIO",
        "config OS_USB_MSC_DEFAULT_SVC_STACK",
        "config OS_USB_MSC_IO_TIMEOUT_MS",
        "config OS_USB_MSC_OPEN_HANDOFF_TIMEOUT_MS",
        "config OS_USB_MSC_SVC_IDLE_WAIT_MS",
        "config OS_USB_MSC_MEDIA_CLOSE_TIMEOUT_MS",
        "config OS_USB_MSC_WRITE_TAIL_GRACE_MS"
    ];
    foreach (string knob in mscKconfigKnobs)
    {
        Assert(usbKconfig.Contains(knob, StringComparison.Ordinal),
            $"nuttx/drivers/typed/usb/Kconfig missing '{knob}'.");
        string sym = knob["config ".Length..];
        Assert(usbCsConfig.Contains($"\"{sym}\"", StringComparison.Ordinal),
            $"nuttx/drivers/typed/usb/CSConfig.cs missing symbol \"{sym}\".");
    }

    Assert(!usbKconfig.Contains("SCHED_LPWORK", StringComparison.Ordinal) &&
           usbKconfig.Contains("depends on NET && NET_ETHERNET && !NET_VLAN && MM_IOB && SCHED_HPWORK", StringComparison.Ordinal),
        "OS_USB_NET in usb/Kconfig must depend on !NET_VLAN and SCHED_HPWORK (not SCHED_LPWORK).");
    Assert(!usbCsConfig.Contains("SchedLpwork", StringComparison.Ordinal) &&
           usbCsConfig.Contains("Symbols.SchedHpwork.Value", StringComparison.Ordinal),
        "OS_USB_NET in usb/CSConfig.cs must gate on Symbols.SchedHpwork.Value (not SchedLpwork).");

    // 3. [GB1 #13] Ep0BufBytes must be a multiple of max(64, cacheLine): 96B on 32B cache line rejected.
    {
        var chip32 = new StubChip();
        var id = new UsbDeviceIdentity(0x1209, 0x72E0, 0x0100, "ICS", "EP0 Align", "ICS-EP0");
        var badEp0Usb = new TestRealUsbDevNode("usb_ep0_96", chip32, UsbPhyKind.EmbeddedFs, TransportMode.Dma, id)
        {
            Ep0BufBytes = 96u
        };
        var ctx = new ValidationContext();
        badEp0Usb.Validate(ctx);
        Assert(ctx.Errors.Any(e => e.Category == "OSCFG_VALUE_RANGE" &&
                                   e.Description.Contains("multiple of 64", StringComparison.Ordinal)),
            $"Ep0BufBytes=96 on 32B cache line must fail OSCFG_VALUE_RANGE (multiple of 64), got: {FormatErrors(ctx)}");
    }

    // 4. [GB1 #19a] TransportMode.Irq rejects non-null TxDmaMasterId / RxDmaMasterId.
    {
        var chip32 = new StubChip();
        var id = new UsbDeviceIdentity(0x1209, 0x72E1, 0x0100, "ICS", "IRQ DMA Master", "ICS-IRQDMA");
        var badIrqUsb = new TestRealUsbDevNode(
            "usb_irq_dma_master", chip32, UsbPhyKind.EmbeddedFs, TransportMode.Irq, id,
            txMasterOverride: 3u, rxMasterOverride: 3u);
        var ctx = new ValidationContext();
        badIrqUsb.Validate(ctx);
        Assert(ctx.Errors.Any(e => e.Category == "OSCFG_CONFIG_MISSING" &&
                                   e.Description.Contains("TransportMode.Irq", StringComparison.Ordinal)),
            $"IRQ-mode USB node declaring DMA master IDs must fail OSCFG_CONFIG_MISSING, got: {FormatErrors(ctx)}");
    }

    // 5. [GB1 #19b] Invalid BufferMemoryDomain on multi-slice UsbDevNodeBase (Setup + EP0)
    //    produces a single OSCFG_DMA_DOMAIN error without duplicate storage diagnostics.
    {
        var badDomBoard = new BadUsbDmaDomainBoard();
        string? errMsg = null;
        try
        {
            _ = HardwareProfile.From(badDomBoard, mainSourceFile: "board_bad_usb_dom.cs");
        }
        catch (InvalidDataException ex)
        {
            errMsg = ex.Message;
        }
        Assert(errMsg is not null, "BadUsbDmaDomainBoard must fail validation.");
        int domainErrs = errMsg!.Split("OSCFG_DMA_DOMAIN", StringSplitOptions.None).Length - 1;
        Assert(domainErrs == 1,
            $"BoardPlatform must deduplicate Setup/EP0 storage diagnostics to 1 OSCFG_DMA_DOMAIN error, got {domainErrs}:\n{errMsg}");
    }
}

static void TestTransportAgnosticConsoleAndExternalDeviceAliases()
{
    Assert(UartFamily.Package.SupportsConsole &&
           UartFamily.Package.ConsoleOpsSymbol == "g_os_uart_console_ops",
        "UartFamily must declare SupportsConsole=true and g_os_uart_console_ops.");
    Assert(UsbSerialFamily.Package.SupportsConsole &&
           UsbSerialFamily.Package.ConsoleOpsSymbol == "g_os_usb_serial_console_ops",
        "UsbSerialFamily must declare SupportsConsole=true and g_os_usb_serial_console_ops.");
    Assert(!((IFamilyPackage)UsbBulkFamily.Package).SupportsConsole &&
           ((IFamilyPackage)UsbBulkFamily.Package).ConsoleOpsSymbol is null,
        "UsbBulkFamily must not advertise console capability.");

    var main = new UsbConsoleAndExternalAliasBoard();
    var derivedNoOptTouch = new UsbConsoleNoOptTouchDerivedBoard();
    var profile = HardwareProfile.From(
        main,
        derivedBoards: [(derivedNoOptTouch, "derived_no_opt_touch.cs")],
        mainSourceFile: "board_usb_console.cs");
    profile.Validate();

    Assert(profile.MainPlatform.Chosen.Console == "usb_cdc0",
        $"Expected Chosen.Console='usb_cdc0', got '{profile.MainPlatform.Chosen.Console}'.");
    Assert(!profile.ConfigRequirements.Any(r => r.Symbol == "OS_UART"),
        "USB-CDC console board must not require OS_UART.");
    Assert(profile.ConfigRequirements.Any(r => r.Symbol == "OS_USB_SERIAL" && r.Required),
        "USB-CDC console board must derive OS_USB_SERIAL requirement.");

    byte[] fp = FirmwareFingerprintEmitter.ComputeBytes(profile);
    byte[] dtb = PlatformDtbWriter.Write(profile.MainPlatform, fp);
    string devH = DevicesHeaderEmitter.Emit(profile);
    string fwC = TypedFirmwareEmitter.Emit(profile, (uint)dtb.Length);

    Assert(devH.Contains("#include <nuttx/typed/platform.h>", StringComparison.Ordinal) &&
           devH.Contains("extern const os_device_alias g_os_alias_touch0;", StringComparison.Ordinal) &&
           devH.Contains("#define OS_ALIAS_TOUCH0 (&g_os_alias_touch0)", StringComparison.Ordinal) &&
           devH.Contains("extern const os_device_alias g_os_alias_touch_opt;", StringComparison.Ordinal) &&
           devH.Contains("#define OS_ALIAS_TOUCH_OPT (&g_os_alias_touch_opt)", StringComparison.Ordinal),
        $"devices.h must emit typed os_device_alias declarations for external OS_FAMILY_NONE SupportsAlias=true devices:\n{devH}");

    Assert(fwC.Contains("#include <nuttx/typed/backend/console_transport.h>", StringComparison.Ordinal) &&
           fwC.Contains("#include <nuttx/typed/backend/usb_serial_storage.h>", StringComparison.Ordinal) &&
           !fwC.Contains("extern const os_console_transport_ops g_os_usb_serial_console_ops;", StringComparison.Ordinal) &&
           fwC.Contains("OS_FAMILY_FLAG_CONSOLE_CAPABLE", StringComparison.Ordinal) &&
           fwC.Contains(".console_ops = &g_os_usb_serial_console_ops", StringComparison.Ordinal) &&
           !fwC.Contains("g_os_uart_console_ops", StringComparison.Ordinal) &&
           fwC.Contains("const os_device_alias g_os_alias_touch0 = { .name = \"touch0\", .compatible = \"focaltech,ft5446u\", .optional = false };", StringComparison.Ordinal) &&
           fwC.Contains("const os_device_alias g_os_alias_touch_opt =\n  { .name = \"touch_opt\", .compatible = \"focaltech,ft5446u\", .optional = true };", StringComparison.Ordinal),
        $"typed_firmware.c must wire g_os_usb_serial_console_ops (via backend header, no mid-file extern) and os_device_alias definitions without UART:\n{fwC}");

    // Derived board omitting optional external alias must serialize cleanly with the same fingerprint.
    byte[] derivedDtb = PlatformDtbWriter.Write(profile.DerivedBoards[0].Platform, fp);
    Assert(derivedDtb.Length > 0, "Derived board omitting optional OS_FAMILY_NONE alias must emit valid DTB.");

    // Negative 1: Derived board binding external OS_FAMILY_NONE alias to mismatched compatible must fail OSCFG_ALIAS.
    bool compatMismatchRejected = false;
    try
    {
        _ = HardwareProfile.From(
            main,
            derivedBoards: [(new UsbConsoleWrongCompatTouchDerivedBoard(), "derived_bad_compat.cs")],
            mainSourceFile: "board_usb_console.cs");
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_ALIAS", StringComparison.Ordinal))
    {
        compatMismatchRejected = true;
    }
    Assert(compatMismatchRejected, "Derived board binding OS_FAMILY_NONE alias to a different compatible must be rejected with OSCFG_ALIAS.");

    // Negative 2: OS_FAMILY_NONE node with default SupportsAlias == false must be rejected with OSCFG_ALIAS.
    bool internalSubRejected = false;
    try
    {
        _ = HardwareProfile.From(new BadInternalSubAliasBoard(), mainSourceFile: "board_bad_sub_alias.cs");
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_ALIAS", StringComparison.Ordinal) &&
                                          ex.Message.Contains("OS_FAMILY_NONE", StringComparison.Ordinal))
    {
        internalSubRejected = true;
    }
    Assert(internalSubRejected, "Binding Aliases to an internal OS_FAMILY_NONE node (SupportsAlias=false) must fail with OSCFG_ALIAS.");

    // Negative 3: OptionalAliases targeting NoneFamily.Ref without a SupportsAlias=true main target must fail OSCFG_ALIAS.
    bool orphanNoneOptRejected = false;
    try
    {
        _ = HardwareProfile.From(new BadOrphanNoneOptionalAliasBoard(), mainSourceFile: "board_bad_none_opt.cs");
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_ALIAS", StringComparison.Ordinal) &&
                                          ex.Message.Contains("OS_FAMILY_NONE", StringComparison.Ordinal))
    {
        orphanNoneOptRejected = true;
    }
    Assert(orphanNoneOptRejected, "Orphan OptionalAliases[NoneFamily.Ref] must be rejected with OSCFG_ALIAS.");

    // Negative 4: Chosen.Console targeting a non-console-capable family (UsbBulk) must fail OSCFG_TOPOLOGY.
    bool bulkConsoleRejected = false;
    try
    {
        _ = HardwareProfile.From(new BadBulkConsoleBoard(), mainSourceFile: "board_bad_bulk_console.cs");
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal))
    {
        bulkConsoleRejected = true;
    }
    Assert(bulkConsoleRejected, "Chosen.Console targeting non-console-capable usb_bulk must fail with OSCFG_TOPOLOGY.");
}

static void TestSynthetic64ByteAndUncachedChipCacheLinePortability()
{
    // 1. Synthetic 64-byte D-Cache chip (e.g. Cortex-A / RISC-V) -> zero 32u leak across USB, AdcStream, ConfigSymbols & typed_firmware.c!
    var chip64 = new SyntheticCacheLineChip("SYNTH_A55_64B", 64u);
    var board64 = new Synthetic64BPortabilityBoard(chip64, adcRingFrames: 128u);
    var profile64 = HardwareProfile.From(board64, mainSourceFile: "board_64b.cs");
    profile64.Validate();

    Assert(profile64.ConfigSymbols.TryGetValue("OS_DCACHE_LINE_BYTES", out var dcacheSym64) &&
           dcacheSym64.Value == "64",
        $"64B chip must derive OS_DCACHE_LINE_BYTES=64, got '{dcacheSym64?.Value ?? "<missing>"}'.");

    var usbDev64 = profile64.MainPlatform.Devices.OfType<TestRealUsbDevNode>().Single();
    var usbBulk64 = profile64.MainPlatform.Devices.OfType<UsbBulk>().Single();
    var usbMsc64 = profile64.MainPlatform.Devices.OfType<UsbMsc>().Single();
    var usbNet64 = profile64.MainPlatform.Devices.OfType<UsbNet>().Single();
    var usbSer64 = profile64.MainPlatform.Devices.OfType<UsbSerial>().Single();
    var adcStream64 = profile64.MainPlatform.Devices.OfType<SyntheticAdcStreamNode>().Single();

    Assert(usbDev64.CacheLineBytes == 64u && usbDev64.EffectiveSetupDmaBufBytes == 64u,
        $"64B USB dev must resolve CacheLineBytes=64 & SetupDmaBufBytes=64, got {usbDev64.CacheLineBytes}/{usbDev64.EffectiveSetupDmaBufBytes}.");
    Assert(usbDev64.Storage.All(s => s.Align == 64u), "64B USB dev storage requests must align to 64u.");
    Assert(usbBulk64.Storage.All(s => s.Align == 64u), "64B USB bulk storage requests must align to 64u.");
    Assert(usbMsc64.Storage.All(s => s.Align == 64u), "64B USB MSC storage requests must align to 64u.");
    Assert(usbNet64.NotifyBufBytes == 64u && usbNet64.Storage.All(s => s.Align == 64u),
        $"64B USB NET must resolve NotifyBufBytes=64 and 64u align, got {usbNet64.NotifyBufBytes}.");
    Assert(usbSer64.Storage.All(s => s.Align == 64u), "64B USB serial storage requests must align to 64u.");
    Assert(adcStream64.EffectiveCacheLineBytes == 64u && adcStream64.Storage.Single().Align == 64u,
        "64B AdcStream must align ring storage to 64u.");

    byte[] fp64 = FirmwareFingerprintEmitter.ComputeBytes(profile64);
    byte[] dtb64 = PlatformDtbWriter.Write(profile64.MainPlatform, fp64);
    string fw64 = TypedFirmwareEmitter.Emit(profile64, (uint)dtb64.Length);

    Assert(!fw64.Contains("g_os_usb_dev_storage_pool", StringComparison.Ordinal) &&
           !fw64.Contains("g_os_usb_bulk_storage_pool", StringComparison.Ordinal) &&
           !fw64.Contains("g_os_usb_msc_storage_pool", StringComparison.Ordinal) &&
           !fw64.Contains("g_os_usb_net_storage_pool", StringComparison.Ordinal) &&
           !fw64.Contains("g_os_usb_serial_storage_pool", StringComparison.Ordinal) &&
           !fw64.Contains("g_os_adc_stream_ring_pool", StringComparison.Ordinal) &&
           !fw64.Contains("_Alignas(32u)", StringComparison.Ordinal),
        "64B chip typed_firmware.c must omit static USB & AdcStream storage pools and have zero _Alignas(32u) leak.");

    string spec64 = OnChipHeapSpecEmitter.Emit(profile64);
    Assert(spec64.Contains("\"align_bytes\": 64", StringComparison.Ordinal) &&
           !spec64.Contains("\"align_bytes\": 32", StringComparison.Ordinal),
        "64B chip onchip_heap_spec.json must emit align_bytes=64 for all USB & AdcStream slices without 32B leak.");

    // Negative on 64B chip: AdcStream half-ring = 96 B (48 frames * 1 ch * 2 B = 96 B: multiple of 32, NOT 64!) must fail OSCFG_DMA_DOMAIN
    bool badHalfRingRejected = false;
    try
    {
        _ = HardwareProfile.From(new Synthetic64BPortabilityBoard(chip64, adcRingFrames: 96u), mainSourceFile: "board_64b_bad.cs");
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_DMA_DOMAIN", StringComparison.Ordinal) &&
                                          ex.Message.Contains("64-byte cache line", StringComparison.Ordinal))
    {
        badHalfRingRejected = true;
    }
    Assert(badHalfRingRejected, "64B chip must reject 96B AdcStream half-ring (not a multiple of 64B).");

    // 2. Synthetic uncached chip (CacheLineBytes == 0 -> floor to 4u)
    var chip4 = new SyntheticCacheLineChip("SYNTH_M4_UNCACHED", 0u);
    var board4 = new Synthetic64BPortabilityBoard(chip4, adcRingFrames: 96u); // 96B half-ring is valid on 4B uncached chip!
    var profile4 = HardwareProfile.From(board4, mainSourceFile: "board_4b.cs");
    profile4.Validate();
    Assert(profile4.ConfigSymbols.TryGetValue("OS_DCACHE_LINE_BYTES", out var dcacheSym4) &&
           dcacheSym4.Value == "4",
        $"Uncached chip must derive OS_DCACHE_LINE_BYTES=4, got '{dcacheSym4?.Value ?? "<missing>"}'.");
    byte[] fp4 = FirmwareFingerprintEmitter.ComputeBytes(profile4);
    byte[] dtb4 = PlatformDtbWriter.Write(profile4.MainPlatform, fp4);
    string fw4 = TypedFirmwareEmitter.Emit(profile4, (uint)dtb4.Length);
    Assert(!fw4.Contains("g_os_usb_dev_storage_pool", StringComparison.Ordinal) &&
           !fw4.Contains("g_os_adc_stream_ring_pool", StringComparison.Ordinal) &&
           !fw4.Contains("_Alignas(32u)", StringComparison.Ordinal),
        "Uncached chip typed_firmware.c must omit static pools with zero _Alignas(32u) leak.");
    string spec4 = OnChipHeapSpecEmitter.Emit(profile4);
    Assert(spec4.Contains("\"align_bytes\": 4", StringComparison.Ordinal) &&
           !spec4.Contains("\"align_bytes\": 32", StringComparison.Ordinal),
        "Uncached chip onchip_heap_spec.json must emit align_bytes=4 without 32B leak.");
}

static void TestUsbNetAndFourInOneCompositeEndToEnd()
{
    Assert(NuttXFamilyRegistry.IsSupported("usb_net") &&
           NuttXFamilyRegistry.MapCFamilyEnumMacro("usb_net") == "OS_FAMILY_USB_NET",
        "usb_net must be registered in NuttXFamilyRegistry.");
    Assert(NuttXFamilyRegistry.TryGetPackage(UsbNetFamily.Ref, out var netPkg) &&
           ReferenceEquals(netPkg, UsbNetFamily.Package),
        "TryGetPackage(UsbNetFamily.Ref) failed.");

    // Real 4-in-1 composite (UsbSerial + UsbBulk + UsbNet + UsbMsc)
    // FS main board + HS derived board + no-USB derived board sharing ONE firmware (Gate 1)!
    var main = new FourInOneFsMainBoard();
    var derivedHs = new FourInOneHsDerivedBoard();
    var derivedNoUsb = new FourInOneNoUsbDerivedBoard();
    var profile = HardwareProfile.From(
        main,
        derivedBoards: [(derivedHs, "derived_4in1_hs.cs"), (derivedNoUsb, "derived_4in1_nousb.cs")],
        mainSourceFile: "board_4in1_fs.cs");

    var mainDev = profile.MainPlatform.Devices.OfType<IUsbDeviceNode>().Single();
    var mainBulk = profile.MainPlatform.Devices.OfType<UsbBulk>().Single();
    var mainSer = profile.MainPlatform.Devices.OfType<UsbSerial>().Single();
    var mainMsc = profile.MainPlatform.Devices.OfType<UsbMsc>().Single();
    var mainNet = profile.MainPlatform.Devices.OfType<UsbNet>().Single();

    Assert(mainDev.CompiledTopology is { FifoPlan: null } &&
           mainDev.CompiledTopology.MsOs20Desc.Length > 0 &&
           mainDev.CompiledTopology.BosDesc.Length == 40,
        "4-in-1 FS composite on generic non-DWC2 controller must compile BOS + MS OS 2.0 with null FifoPlan.");
    // Sorted order: usb_bulk0 (IF 0), usb_cdc0 (IF 1..2), usb_msc0 (IF 3), usb_net0 (IF 4..5) -> 6 interfaces!
    Assert(mainBulk.CompiledAllocation is { FirstInterface: 0, InterfaceCount: 1 },
        $"Unexpected 4-in-1 bulk IF: {mainBulk.CompiledAllocation}");
    Assert(mainSer.CompiledAllocation is { FirstInterface: 1, InterfaceCount: 2 },
        $"Unexpected 4-in-1 serial IF: {mainSer.CompiledAllocation}");
    Assert(mainMsc.CompiledAllocation is { FirstInterface: 3, InterfaceCount: 1 },
        $"Unexpected 4-in-1 msc IF: {mainMsc.CompiledAllocation}");
    Assert(mainNet.CompiledAllocation is { FirstInterface: 4, InterfaceCount: 2, MacBytes: [0x02, 0x49, 0x43, 0x53, 0x72, 0x30] },
        $"Unexpected 4-in-1 net allocation/MAC: {mainNet.CompiledAllocation}");
    Assert(mainNet.NtbRxBytes == 2048u && mainNet.NtbTxBytes == 2048u && mainNet.NotifyBufBytes == 32u,
        $"Unexpected 4-in-1 net buffer sizes: rx={mainNet.NtbRxBytes} tx={mainNet.NtbTxBytes} notify={mainNet.NotifyBufBytes}");
    VerifyBosAndMsOs20(
        mainDev.CompiledTopology!,
        expectedBulkIf: mainBulk.CompiledAllocation!.FirstInterface,
        expectedGuid: "{7B8F4C10-5E21-4A92-9D17-8B3F2201C723}",
        expectedNcmIf: mainNet.CompiledAllocation!.FirstInterface);

    var hsDev = profile.DerivedBoards[0].Platform.Devices.OfType<IUsbDeviceNode>().Single();
    var hsBulk = profile.DerivedBoards[0].Platform.Devices.OfType<UsbBulk>().Single();
    var hsNet = profile.DerivedBoards[0].Platform.Devices.OfType<UsbNet>().Single();
    Assert(hsDev.CompiledTopology is { HsCapable: true, FifoPlan: null } &&
           hsDev.CompiledTopology.HsConfigDesc.Length > 0 &&
           hsDev.CompiledTopology.DeviceQualifierDesc.Length == 10,
        "4-in-1 HS derived board on generic non-DWC2 controller must compile dual-speed descriptors with null FifoPlan.");
    Assert(hsNet.CompiledAllocation is { FsMps: 64, HsMps: 512, MacBytes: [0x02, 0x49, 0x43, 0x53, 0x72, 0x31] },
        "4-in-1 HS derived UsbNet must have HsMps=512 and single-source compiled MAC bytes.");
    VerifyBosAndMsOs20(
        hsDev.CompiledTopology!,
        expectedBulkIf: hsBulk.CompiledAllocation!.FirstInterface,
        expectedGuid: "{7B8F4C10-5E21-4A92-9D17-8B3F2201C723}",
        expectedNcmIf: hsNet.CompiledAllocation!.FirstInterface);

    byte[] fp = FirmwareFingerprintEmitter.ComputeBytes(profile);
    byte[] mainDtb = PlatformDtbWriter.Write(profile.MainPlatform, fp);
    byte[] hsDtb = PlatformDtbWriter.Write(profile.DerivedBoards[0].Platform, fp);
    byte[] noUsbDtb = PlatformDtbWriter.Write(profile.DerivedBoards[1].Platform, fp);
    string fwC = TypedFirmwareEmitter.Emit(profile, (uint)mainDtb.Length);
    string devH = DevicesHeaderEmitter.Emit(profile);

    Assert(hsDtb.Length > mainDtb.Length && noUsbDtb.Length < mainDtb.Length,
        "Expected HS DTB > FS DTB > no-USB DTB.");
    Assert(!fwC.Contains("g_os_usb_net_devs", StringComparison.Ordinal) &&
           !fwC.Contains("g_os_usb_net_storage_pool", StringComparison.Ordinal) &&
           fwC.Contains(".dev_stride = (uint32_t)sizeof(os_usb_net_instance)", StringComparison.Ordinal) &&
           fwC.Contains("OS_FAMILY_USB_NET", StringComparison.Ordinal) &&
           fwC.Contains("os_usb_net_driver", StringComparison.Ordinal) &&
           fwC.Contains("os_usb_net_family_config_t", StringComparison.Ordinal) &&
           fwC.Contains("OS_FIELD_BYTES(os_usb_net_family_config_t, mac, 6u)", StringComparison.Ordinal),
        "typed_firmware.c must emit usb_net family metadata, driver, family_config schema, and 6-byte MAC CBytes limit without static pools.");
    Assert(devH.Contains("os_usb_net_alias g_os_alias_usb_net0", StringComparison.Ordinal) &&
           devH.Contains("#define OS_ALIAS_USB_NET0", StringComparison.Ordinal),
        "devices.h must emit typed os_usb_net_alias and OS_ALIAS_USB_NET0.");

    // Negative checks: bad netifPrefix (with '%', empty, >10 chars) and bad NTB size (<2048) rejected
    foreach (string badPrefix in new[] { "", "usb%d", "usb0", "abcdefghijk" })
    {
        bool rejected = false;
        try
        {
            _ = HardwareProfile.From(new BadUsbNetConfigBoard(netifPrefix: badPrefix), mainSourceFile: "bad_net.cs");
        }
        catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_VALUE_RANGE", StringComparison.Ordinal))
        {
            rejected = true;
        }
        Assert(rejected, $"UsbNet with invalid netifPrefix '{badPrefix}' must be rejected.");
    }

    bool badNtbRejected = false;
    try
    {
        _ = HardwareProfile.From(new BadUsbNetConfigBoard(ntbInMaxBytes: 1024u), mainSourceFile: "bad_ntb.cs");
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_VALUE_RANGE", StringComparison.Ordinal))
    {
        badNtbRejected = true;
    }
    Assert(badNtbRejected, "UsbNet with ntbInMaxBytes < 2048 must be rejected.");
}

static void TestUsbMscFamilyEndToEnd()
{
    Assert(NuttXFamilyRegistry.IsSupported("usb_msc") &&
           NuttXFamilyRegistry.MapCFamilyEnumMacro("usb_msc") == "OS_FAMILY_USB_MSC",
        "usb_msc must be registered in NuttXFamilyRegistry.");
    Assert(NuttXFamilyRegistry.TryGetPackage(UsbMscFamily.Ref, out var mscPkg) &&
           ReferenceEquals(mscPkg, UsbMscFamily.Package),
        "TryGetPackage(UsbMscFamily.Ref) failed.");

    // Gate 1: FS main board (auto EP) + HS derived board (manual EP 5) sharing single firmware!
    var main = new UsbMscFsMainBoard();
    var derived = new UsbMscHsDerivedBoard();
    var profile = HardwareProfile.From(main, derivedBoards: [(derived, "derived_msc_hs.cs")], mainSourceFile: "board_msc_fs.cs");

    var mainMsc = profile.MainPlatform.Devices.OfType<UsbMsc>().Single();
    Assert(mainMsc.CompiledAllocation is { FirstInterface: 0, InterfaceCount: 1, EpBulkIn: 1, EpBulkOut: 1, FsMps: 64, HsMps: 64 },
        $"Unexpected FS UsbMsc auto EP allocation: {mainMsc.CompiledAllocation}");
    Assert(mainMsc.IoBufBytes == 4096u && mainMsc.CbwCswBytes == 64u,
        $"FS UsbMsc expected IoBufBytes=4096 & CbwCswBytes=64, got IO={mainMsc.IoBufBytes} CBW={mainMsc.CbwCswBytes}.");
    Assert(((IExtraConfigNode)mainMsc).ExtraConfigSymbols.Contains("OS_BLOCK", StringComparer.Ordinal),
        "UsbMsc must declare OS_BLOCK in ExtraConfigSymbols.");

    var hsMsc = profile.DerivedBoards[0].Platform.Devices.OfType<UsbMsc>().Single();
    Assert(hsMsc.CompiledAllocation is { FirstInterface: 0, InterfaceCount: 1, EpBulkIn: 5, EpBulkOut: 5, FsMps: 64, HsMps: 512 },
        $"Unexpected HS UsbMsc manual EP allocation: {hsMsc.CompiledAllocation}");
    Assert(hsMsc.CbwCswBytes == 512u,
        $"HS UsbMsc MUST allocate 512B CbwCswBytes (got {hsMsc.CbwCswBytes}).");

    byte[] fp = FirmwareFingerprintEmitter.ComputeBytes(profile);
    byte[] mainDtb = PlatformDtbWriter.Write(profile.MainPlatform, fp);
    byte[] hsDtb = PlatformDtbWriter.Write(profile.DerivedBoards[0].Platform, fp);
    string fwC = TypedFirmwareEmitter.Emit(profile, (uint)mainDtb.Length);
    string devH = DevicesHeaderEmitter.Emit(profile);

    Assert(hsDtb.Length > mainDtb.Length, "HS derived MSC DTB must be larger than FS DTB.");
    Assert(!fwC.Contains("g_os_usb_msc_devs", StringComparison.Ordinal) &&
           !fwC.Contains("g_os_usb_msc_storage_pool", StringComparison.Ordinal) &&
           fwC.Contains(".dev_stride = (uint32_t)sizeof(os_usb_msc_instance)", StringComparison.Ordinal) &&
           fwC.Contains("OS_FAMILY_USB_MSC", StringComparison.Ordinal) &&
           fwC.Contains("os_usb_msc_driver", StringComparison.Ordinal) &&
           fwC.Contains("os_usb_msc_family_config_t", StringComparison.Ordinal),
        "typed_firmware.c must emit usb_msc family metadata, driver, and family_config schema without static pools.");
    Assert(devH.Contains("os_usb_msc_alias g_os_alias_usb_reader", StringComparison.Ordinal) &&
           devH.Contains("#define OS_ALIAS_USB_READER", StringComparison.Ordinal),
        "devices.h must emit typed os_usb_msc_alias and OS_ALIAS_USB_READER.");

    // Negative check: Inquiry string length overflow (>8B vendor) rejected
    bool badVendorRejected = false;
    try
    {
        _ = HardwareProfile.From(new BadMscInquiryBoard(), mainSourceFile: "bad_msc.cs");
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_VALUE_RANGE", StringComparison.Ordinal))
    {
        badVendorRejected = true;
    }
    Assert(badVendorRejected, "UsbMsc with >8B vendorStr must be rejected.");
}

static void TestUsbSerialAndBulkFamiliesEndToEnd()
{
    Assert(NuttXFamilyRegistry.IsSupported("usb_serial") &&
           NuttXFamilyRegistry.MapCFamilyEnumMacro("usb_serial") == "OS_FAMILY_USB_SERIAL",
        "usb_serial must be registered in NuttXFamilyRegistry.");
    Assert(NuttXFamilyRegistry.IsSupported("usb_bulk") &&
           NuttXFamilyRegistry.MapCFamilyEnumMacro("usb_bulk") == "OS_FAMILY_USB_BULK",
        "usb_bulk must be registered in NuttXFamilyRegistry.");
    Assert(NuttXFamilyRegistry.TryGetPackage(UsbSerialFamily.Ref, out var serPkg) &&
           ReferenceEquals(serPkg, UsbSerialFamily.Package),
        "TryGetPackage(UsbSerialFamily.Ref) failed.");
    Assert(NuttXFamilyRegistry.TryGetPackage(UsbBulkFamily.Ref, out var bulkPkg) &&
           ReferenceEquals(bulkPkg, UsbBulkFamily.Package),
        "TryGetPackage(UsbBulkFamily.Ref) failed.");

    // Gate 1: FS main board with real UsbSerial (auto EP) + UsbBulk (manual EP 4)
    // plus HS derived board sharing the same firmware!
    var main = new UsbSerialBulkFsMainBoard();
    var derived = new UsbSerialBulkHsDerivedBoard();
    var profile = HardwareProfile.From(main, derivedBoards: [(derived, "derived_sb_hs.cs")], mainSourceFile: "board_sb_fs.cs");

    var mainSer = profile.MainPlatform.Devices.OfType<UsbSerial>().Single();
    var mainBulk = profile.MainPlatform.Devices.OfType<UsbBulk>().Single();
    // Deterministic Name lexicographical order: "usb_bulk0" (IF 0, manual EP4) then "usb_cdc0" (IF 1..2, auto EP1/2)
    Assert(mainBulk.CompiledAllocation is { FirstInterface: 0, InterfaceCount: 1, EpBulkIn: 4, EpBulkOut: 4, FsMps: 64, HsMps: 64 },
        $"Unexpected FS UsbBulk manual EP allocation: {mainBulk.CompiledAllocation}");
    Assert(mainSer.CompiledAllocation is { FirstInterface: 1, InterfaceCount: 2, EpIntIn: 1, EpBulkIn: 2, EpBulkOut: 2, FsMps: 64, HsMps: 64 },
        $"Unexpected FS UsbSerial allocation: {mainSer.CompiledAllocation}");
    Assert(mainSer.RxPktBytes == 64u, $"FS UsbSerial RxPktBytes expected 64, got {mainSer.RxPktBytes}.");

    var hsSer = profile.DerivedBoards[0].Platform.Devices.OfType<UsbSerial>().Single();
    var hsBulk = profile.DerivedBoards[0].Platform.Devices.OfType<UsbBulk>().Single();
    Assert(hsSer.CompiledAllocation is { FsMps: 64, HsMps: 512 } && hsSer.RxPktBytes == 512u,
        $"HS UsbSerial must use 512B RxPktBytes and HsMps=512 (got RxPktBytes={hsSer.RxPktBytes}).");
    Assert(hsBulk.CompiledAllocation is { FsMps: 64, HsMps: 512, EpBulkIn: 4, EpBulkOut: 4 },
        "HS UsbBulk must preserve manual EP 4 and HsMps=512.");

    byte[] fp = FirmwareFingerprintEmitter.ComputeBytes(profile);
    byte[] mainDtb = PlatformDtbWriter.Write(profile.MainPlatform, fp);
    byte[] hsDtb = PlatformDtbWriter.Write(profile.DerivedBoards[0].Platform, fp);
    string fwC = TypedFirmwareEmitter.Emit(profile, (uint)mainDtb.Length);
    string devH = DevicesHeaderEmitter.Emit(profile);

    Assert(hsDtb.Length > mainDtb.Length, "HS derived DTB must be larger than FS DTB.");
    Assert(!fwC.Contains("g_os_usb_serial_devs", StringComparison.Ordinal) &&
           !fwC.Contains("g_os_usb_serial_storage_pool", StringComparison.Ordinal) &&
           fwC.Contains(".dev_stride = (uint32_t)sizeof(os_usb_serial_instance)", StringComparison.Ordinal) &&
           fwC.Contains("OS_FAMILY_USB_SERIAL", StringComparison.Ordinal) &&
           fwC.Contains("os_usb_serial_driver", StringComparison.Ordinal) &&
           fwC.Contains("os_usb_serial_family_config_t", StringComparison.Ordinal),
        "typed_firmware.c must emit usb_serial family metadata, driver, and family_config schema without static pools.");
    Assert(!fwC.Contains("g_os_usb_bulk_devs", StringComparison.Ordinal) &&
           !fwC.Contains("g_os_usb_bulk_storage_pool", StringComparison.Ordinal) &&
           fwC.Contains(".dev_stride = (uint32_t)sizeof(os_usb_bulk_instance)", StringComparison.Ordinal) &&
           fwC.Contains("OS_FAMILY_USB_BULK", StringComparison.Ordinal) &&
           fwC.Contains("os_usb_bulk_driver", StringComparison.Ordinal) &&
           fwC.Contains("os_usb_bulk_family_config_t", StringComparison.Ordinal),
        "typed_firmware.c must emit usb_bulk family metadata, driver, and family_config schema without static pools.");
    Assert(devH.Contains("os_usb_serial_alias g_os_alias_usb_vcom", StringComparison.Ordinal) &&
           devH.Contains("#define OS_ALIAS_USB_VCOM", StringComparison.Ordinal) &&
           devH.Contains("os_usb_bulk_alias g_os_alias_usb_pipe", StringComparison.Ordinal) &&
           devH.Contains("#define OS_ALIAS_USB_PIPE", StringComparison.Ordinal),
        "devices.h must emit typed os_usb_serial_alias and os_usb_bulk_alias.");

    // Negative check: HS UsbBulk with RxBufBytes not a multiple of 512 must fail validation
    bool badRxRejected = false;
    try
    {
        _ = HardwareProfile.From(new BadHsBulkRxAlignBoard(), mainSourceFile: "bad_bulk_hs.cs");
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_VALUE_RANGE", StringComparison.Ordinal))
    {
        badRxRejected = true;
    }
    Assert(badRxRejected, "HS UsbBulk with non-512-multiple RxBufBytes must be rejected.");
}

static void TestUsbDevFamilyRegistrationAndCodegen()
{
    Assert(NuttXFamilyRegistry.IsSupported("usb_dev"), "usb_dev must be registered in NuttXFamilyRegistry.");
    Assert(NuttXFamilyRegistry.MapCFamilyEnumMacro("usb_dev") == "OS_FAMILY_USB_DEV",
        "usb_dev enum macro mismatch.");
    Assert(NuttXFamilyRegistry.TryGetPackage(UsbDevFamily.Ref, out var pkg) && ReferenceEquals(pkg, UsbDevFamily.Package),
        "TryGetPackage(UsbDevFamily.Ref) failed.");

    // Gate 1: FS IRQ main board + ULPI HS IRQ derived board sharing single firmware!
    var main = new UsbDevFsMainBoard();
    var derived = new UsbDevHsDerivedBoard();
    var profile = HardwareProfile.From(main, derivedBoards: [(derived, "derived_hs.cs")], mainSourceFile: "board_fs.cs");

    // Also verify HS DMA derived board is rejected when main firmware omits OS_DMA,
    // proving IDmaTransportNode integration on UsbDevNodeBase!
    bool dmaGateRejected = false;
    try
    {
        _ = HardwareProfile.From(main, derivedBoards: [(new UsbDevHsDmaDerivedBoard(), "derived_hs_dma.cs")], mainSourceFile: "board_fs.cs");
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("OS_DMA", StringComparison.Ordinal))
    {
        dmaGateRejected = true;
    }
    Assert(dmaGateRejected, "HS DMA derived board must require OS_DMA in main firmware.");

    // And an HS DMA main board compiles cleanly and pulls in OS_DMA!
    var dmaProfile = HardwareProfile.From(new UsbDevHsDmaMainBoard(), mainSourceFile: "board_hs_dma.cs");
    Assert(dmaProfile.RequiresDma, "HS DMA USB main board must set HardwareProfile.RequiresDma.");

    byte[] fp = FirmwareFingerprintEmitter.ComputeBytes(profile);
    byte[] mainDtb = PlatformDtbWriter.Write(profile.MainPlatform, fp);
    byte[] hsDtb = PlatformDtbWriter.Write(profile.DerivedBoards[0].Platform, fp);
    string fwC = TypedFirmwareEmitter.Emit(profile, (uint)mainDtb.Length);
    string devH = DevicesHeaderEmitter.Emit(profile);

    Assert(hsDtb.Length > mainDtb.Length, "HS derived DTB must include hs_config_desc & device_qualifier_desc.");
    Assert(!fwC.Contains("g_os_usb_dev_devs", StringComparison.Ordinal) &&
           !fwC.Contains("g_os_usb_dev_storage_pool", StringComparison.Ordinal) &&
           fwC.Contains(".dev_stride = (uint32_t)sizeof(os_usb_dev_instance)", StringComparison.Ordinal) &&
           fwC.Contains("OS_FAMILY_USB_DEV", StringComparison.Ordinal),
        "typed_firmware.c must register usb_dev family dynamically without static pools.");
    Assert(fwC.Contains("OS_FIELD_BYTES(os_usb_dev_family_config_t, fs_config_desc, 1024u)", StringComparison.Ordinal) &&
           fwC.Contains("OS_FIELD_BYTES(os_usb_dev_family_config_t, string_table, 512u)", StringComparison.Ordinal) &&
           fwC.Contains("OS_FIELD_BYTES(os_usb_dev_family_config_t, bos_desc, 256u)", StringComparison.Ordinal) &&
           fwC.Contains("OS_FIELD_BYTES(os_usb_dev_family_config_t, device_desc, 18u)", StringComparison.Ordinal) &&
           fwC.Contains("OS_FIELD_BYTES(os_usb_dev_family_config_t, device_qualifier_desc, 10u)", StringComparison.Ordinal),
        "typed_firmware.c must emit all fixed CBytes MaxBytes limits for Gate 1 FS->HS upgrade.");
    Assert(devH.Contains("os_usb_dev_alias g_os_alias_usb_main", StringComparison.Ordinal) &&
           devH.Contains("#define OS_ALIAS_USB_MAIN", StringComparison.Ordinal),
        "devices.h must emit typed os_usb_dev_alias and OS_ALIAS_USB_MAIN.");
}

static void TestUser2NeutralUsbDefaults()
{
    var defaultMsc = new UsbMsc("usb_msc_default");
    Assert(defaultMsc.VendorStr == "NuttX   " && defaultMsc.VendorStr.Length == 8,
        $"USER-2: UsbMsc default VendorStr must be 8-byte 'NuttX   ', got '{defaultMsc.VendorStr}' (len={defaultMsc.VendorStr.Length}).");
    Assert(defaultMsc.ProductStr == "Mass Storage    " && defaultMsc.ProductStr.Length == 16,
        $"USER-2: UsbMsc default ProductStr must be 16-byte 'Mass Storage    ', got '{defaultMsc.ProductStr}' (len={defaultMsc.ProductStr.Length}).");
    Assert(defaultMsc.RevisionStr == "1.00" && defaultMsc.RevisionStr.Length == 4,
        $"USER-2: UsbMsc default RevisionStr must be '1.00', got '{defaultMsc.RevisionStr}'.");

    var defaultNet = new UsbNet("usb_net_default");
    Assert(defaultNet.MacAddress == "02:00:00:00:00:01",
        $"USER-2: UsbNet default MacAddress must be '02:00:00:00:00:01', got '{defaultNet.MacAddress}'.");
    Assert(defaultNet.NetifPrefix == "usb",
        $"USER-2: UsbNet default NetifPrefix must be 'usb', got '{defaultNet.NetifPrefix}'.");
}

static void Assert(bool condition, string message)
{
    if (!condition)
        throw new InvalidOperationException("Assertion failed: " + message);
}

static void AssertThrows<TException>(Action action, string message) where TException : Exception
{
    try
    {
        action();
    }
    catch (TException)
    {
        return;
    }
    throw new InvalidOperationException("Expected exception not thrown: " + message);
}

static void TestCBytesBoundsAndRoundTrip()
{
    AssertThrows<ArgumentNullException>(() => _ = new CBytes(null!), "CBytes(null) must throw.");

    var emptyDefault = new CBytes([]);
    Assert(emptyDefault.ResolvedMaxBytes == 1u, "Empty CBytes default ResolvedMaxBytes must be 1.");

    var emptyBounded = new CBytes([], 1024u);
    Assert(emptyBounded.ResolvedMaxBytes == 1024u, "Empty CBytes explicit MaxBytes must resolve to 1024.");

    var a = new CBytes([0x12, 0x01, 0x01, 0x02], 18u);
    var b = new CBytes([0x12, 0x01, 0x01, 0x02], 18u);
    var c = new CBytes([0x12, 0x01, 0x00, 0x02], 18u);
    Assert(a.Equals(b) && a.GetHashCode() == b.GetHashCode(), "CBytes value equality/hash failed.");
    Assert(!a.Equals(c), "CBytes inequality failed.");

    var exactMax = new CBytes(new byte[CBytes.HardMaxBytes], CBytes.HardMaxBytes);
    Assert(exactMax.TryValidateBounds(out string? okErr) && okErr is null, "Exact max CBytes must pass TryValidateBounds.");
    exactMax.ValidateBounds("exact");

    Assert(!new CBytes(new byte[19], 18u).TryValidateBounds(out string? lenErr) && lenErr is not null,
        "TryValidateBounds must reject Data.Length > MaxBytes.");
    Assert(!new CBytes(new byte[1], CBytes.HardMaxBytes + 1u).TryValidateBounds(out string? maxErr) && maxErr is not null,
        "TryValidateBounds must reject MaxBytes > 16384.");
    AssertThrows<InvalidDataException>(() => new CBytes(new byte[19], 18u).ValidateBounds("len>max"),
        "Data.Length > MaxBytes must fail.");
    AssertThrows<InvalidDataException>(() => new CBytes(new byte[1], CBytes.HardMaxBytes + 1u).ValidateBounds("max>hard"),
        "MaxBytes > 16384 must fail.");
    AssertThrows<InvalidDataException>(() => new CBytes(new byte[CBytes.HardMaxBytes + 1]).ValidateBounds("auto>hard"),
        "Auto ResolvedMaxBytes > 16384 must fail.");

    // PlatformDtbWriter + FdtDecoder round-trip for non-empty & empty CBytes
    var prov = new StubProv();
    var blobDev = new StubBytesDevice("blob0", prov, [0x12, 0x01, 0x01, 0x02, 0xEF, 0x02], []);
    byte[] fp = Enumerable.Repeat((byte)0x33, PlatformDtbWriter.FingerprintSize).ToArray();
    var plat = new SimplePlatform("bytes-board", [blobDev], [prov]);
    byte[] dtb = PlatformDtbWriter.Write(plat, fp);

    string json = FdtDecoder.DecodeToJson(dtb);
    using var doc = JsonDocument.Parse(json);
    var hwProps = doc.RootElement
        .GetProperty("root").GetProperty("nodes")
        .GetProperty("devices").GetProperty("nodes")
        .GetProperty("blob0").GetProperty("nodes")
        .GetProperty("hw-config").GetProperty("properties");

    Assert(hwProps.GetProperty("payload").GetProperty("type").GetString() == "bytes", "6-byte CBytes should decode as bytes.");
    Assert(hwProps.GetProperty("payload").GetProperty("length").GetUInt32() == 6u, "payload length mismatch.");
    Assert(hwProps.GetProperty("payload").GetProperty("hex").GetString() == "12010102ef02", "payload hex mismatch.");
    Assert(hwProps.GetProperty("opt_payload").GetProperty("type").GetString() == "empty", "Empty CBytes should decode as empty.");
    Assert(hwProps.GetProperty("opt_payload").GetProperty("length").GetUInt32() == 0u, "opt_payload length mismatch.");

    // PlatformDtbWriter rejects out-of-range CBytes
    var badDev = new StubBytesDevice("bad0", prov, new byte[20], [], maxPayload: 18u);
    var badPlat = new SimplePlatform("bad-bytes-board", [badDev], [prov]);
    AssertThrows<InvalidDataException>(() => PlatformDtbWriter.Write(badPlat, fp),
        "PlatformDtbWriter must reject CBytes exceeding MaxBytes.");
}

static void TestCBytesSchemaMergeValidationAndFingerprint()
{
    var mainBoard = new BytesMainBoard(maxPayload: 64u, maxOpt: 128u);
    var goodDerived = new BytesGoodDerivedBoard();

    var profile = HardwareProfile.From(
        mainBoard,
        derivedBoards: [(goodDerived, "derived_good.cs")],
        mainSourceFile: "board.cs");

    byte[] fp = FirmwareFingerprintEmitter.ComputeBytes(profile);
    byte[] mainDtb = PlatformDtbWriter.Write(profile.MainPlatform, fp);
    string fwC = TypedFirmwareEmitter.Emit(profile, (uint)mainDtb.Length);

    // Verify TypedFirmwareEmitter emits _Generic(..., os_dtb_bytes: OS_DTB_FIELD_BYTES) and exact max_count!
    Assert(fwC.Contains("os_dtb_bytes: OS_DTB_FIELD_BYTES", StringComparison.Ordinal),
        "TypedFirmwareEmitter must emit _Generic type-checked OS_DTB_FIELD_BYTES.");
    Assert(fwC.Contains("OS_FIELD_BYTES(", StringComparison.Ordinal) &&
           fwC.Contains(", payload, 64u)", StringComparison.Ordinal) &&
           fwC.Contains(", opt_payload, 128u)", StringComparison.Ordinal),
        "TypedFirmwareEmitter must emit merged CBytes max_count values (64u and 128u).");

    // Derived board exceeding firmware CBytes max_count must fail with OSCFG_VALUE_RANGE
    var badDerived = new BytesOverflowDerivedBoard();
    bool threwRange = false;
    try
    {
        _ = HardwareProfile.From(
            mainBoard,
            derivedBoards: [(badDerived, "derived_bad.cs")],
            mainSourceFile: "board.cs");
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("OSCFG_VALUE_RANGE", StringComparison.Ordinal))
    {
        threwRange = true;
    }
    Assert(threwRange, "Derived board with CBytes exceeding firmware max_count must throw OSCFG_VALUE_RANGE.");

    // Gate 1: larger empty CBytes MaxBytes must change fingerprint and emit 8192u decode limit without static config_arena
    var bigMainBoard = new BytesMainBoard(maxPayload: 8192u, maxOpt: 8192u, emptyPayload: true);
    var bigProfile = HardwareProfile.From(bigMainBoard, mainSourceFile: "board_big.cs");
    byte[] fpBig = FirmwareFingerprintEmitter.ComputeBytes(bigProfile);
    Assert(!fp.SequenceEqual(fpBig), "Firmware fingerprint must change when CBytes MaxBytes changes.");

    byte[] bigDtb = PlatformDtbWriter.Write(bigProfile.MainPlatform, fpBig);
    string bigFwC = TypedFirmwareEmitter.Emit(bigProfile, (uint)bigDtb.Length);
    Assert(!bigFwC.Contains("g_os_config_arena", StringComparison.Ordinal) &&
           bigFwC.Contains(", payload, 8192u)", StringComparison.Ordinal) &&
           bigFwC.Contains(", opt_payload, 8192u)", StringComparison.Ordinal),
        "Empty CBytes with MaxBytes=8192 must emit 8192u schema limits dynamically without static config_arena.");
}

static void TestCBytesSchemaMergeRegressions()
{
    // [A1-1](a): Node emits CBytes([], 0) while DriverRef.ConfigSchema declares MaxBytes=8192u;
    // merged schema must emit 8192u and accept derived board with 8192 B payload.
    {
        var main = new SchemaProtoMainBoard();
        var derived = new SchemaProtoDerivedFullBoard();
        var profile = HardwareProfile.From(main, derivedBoards: [(derived, "derived_proto.cs")], mainSourceFile: "main_proto.cs");
        byte[] fp = FirmwareFingerprintEmitter.ComputeBytes(profile);
        byte[] dtb = PlatformDtbWriter.Write(profile.MainPlatform, fp);
        string fwC = TypedFirmwareEmitter.Emit(profile, (uint)dtb.Length);
        Assert(!fwC.Contains("g_os_config_arena", StringComparison.Ordinal) &&
               fwC.Contains(", blob, 8192u)", StringComparison.Ordinal),
            "[A1-1](a) Schema-only CBytes MaxBytes=8192 must emit 8192u decode limit.");
    }

    // [A1-1](b): Main board has b0(16) + b1(8192); derived board populates BOTH b0 and b1 with 8192 B.
    {
        var main = new AsymmetricDualMainBoard();
        var derived = new DualFullDerivedBoard();
        var profile = HardwareProfile.From(main, derivedBoards: [(derived, "derived_dual.cs")], mainSourceFile: "main_dual.cs");
        byte[] fp = FirmwareFingerprintEmitter.ComputeBytes(profile);
        byte[] dtb = PlatformDtbWriter.Write(profile.MainPlatform, fp);
        string fwC = TypedFirmwareEmitter.Emit(profile, (uint)dtb.Length);
        Assert(!fwC.Contains("g_os_config_arena", StringComparison.Ordinal) &&
               fwC.Contains(", payload, 8192u)", StringComparison.Ordinal),
            "[A1-1](b) Merged dual-device 8192B schema must emit 8192u decode limit.");
    }

    // [A1-1](c): Main board has NO large-CBytes device, only AlsoSupport reserving it; derived board instantiates it with 8192 B!
    {
        var main = new AlsoSupportMainBoard();
        var derived = new AlsoSupportDerivedBoard();
        var profile = HardwareProfile.From(main, derivedBoards: [(derived, "derived_also.cs")], mainSourceFile: "main_also.cs");
        byte[] fp = FirmwareFingerprintEmitter.ComputeBytes(profile);
        byte[] dtb = PlatformDtbWriter.Write(profile.MainPlatform, fp);
        string fwC = TypedFirmwareEmitter.Emit(profile, (uint)dtb.Length);
        Assert(!fwC.Contains("g_os_config_arena", StringComparison.Ordinal) &&
               fwC.Contains(", blob, 8192u)", StringComparison.Ordinal),
            "[A1-1](c) AlsoSupport CBytes driver must emit 8192u decode limit.");
    }
}

static void TestDuplicateControllerInstanceRejected()
{
    var usb0 = new MockUsbDevNode("usb0", UsbPhyKind.EmbeddedFs, TransportMode.Irq);
    var fn = new MockUsbBulkNode("b0", usb0, "Bulk 0", null);
    var ctx = new ValidationContext();
    _ = UsbCompositeCompiler.CompilePlatform([usb0, usb0, fn], ctx);
    Assert(ctx.Errors.Any(e => e.Category == "OSCFG_TOPOLOGY" &&
                               e.Description.Contains("Duplicate USB controller instance", StringComparison.Ordinal)),
        $"Duplicate controller instance must report OSCFG_TOPOLOGY, got: {FormatErrors(ctx)}");
}

static void TestSingleInterfaceNonCompositeWinUsbMsOs20()
{
    const string winUsbGuid = "{7B8F4C10-5E21-4A92-9D17-8B3F2201C723}";
    var usb0 = new MockUsbDevNode("usb0", UsbPhyKind.EmbeddedFs, TransportMode.Irq);
    var bulkOnly = new MockUsbBulkNode("usb_bulk0", usb0, "Single Bulk", winUsbGuid);

    var ctx = new ValidationContext();
    var compiled = UsbCompositeCompiler.CompilePlatform([usb0, bulkOnly], ctx);
    Assert(!ctx.HasErrors, $"Single-interface Bulk compile failed: {FormatErrors(ctx)}");

    var topo = compiled.OfType<MockUsbDevNode>().Single().CompiledTopology!;
    Assert(topo.DeviceDesc[4] == 0x00 && topo.DeviceDesc[5] == 0x00 && topo.DeviceDesc[6] == 0x00,
        "Single-interface Vendor Bulk must set Device Class/SubClass/Protocol = 0x00/0x00/0x00.");
    Assert(BinaryPrimitives.ReadUInt16LittleEndian(topo.DeviceDesc.AsSpan(2, 2)) == 0x0201,
        "Single-interface WinUSB device must still set bcdUSB=0x0201.");

    byte[] ms = topo.MsOs20Desc;
    // Set Header (10B) + Compatible ID (20B) + RegProperty (10 + 42 + 80 = 132B) = 162B
    Assert(ms.Length == 162, $"Non-composite MS OS 2.0 length expected 162, got {ms.Length}.");
    Assert(BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(0, 2)) == 10 &&
           BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(2, 2)) == 0x0000 &&
           BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(8, 2)) == 162,
        "Non-composite MS OS 2.0 Set Header mismatch.");

    // Offset 10 MUST be Compatible ID (0x0003) directly (NO 0x0001 Config Subset or 0x0002 Function Subset!)
    Assert(BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(10, 2)) == 20 &&
           BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(12, 2)) == 0x0003,
        $"Non-composite MS OS 2.0 must emit Compatible ID (0x0003) directly at offset 10, got type 0x{BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(12, 2)):X4}.");
    Assert(Encoding.ASCII.GetString(ms, 14, 6) == "WINUSB" && ms[20] == 0 && ms[21] == 0,
        "Non-composite CompatibleID must be WINUSB\\0\\0.");

    // Offset 30 MUST be Registry Property (0x0004, REG_MULTI_SZ=7)
    int regOff = 30;
    Assert(BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(regOff + 2, 2)) == 0x0004 &&
           BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(regOff + 4, 2)) == 0x0007,
        "Non-composite RegProperty header mismatch.");
    byte[] expectedName = Encoding.Unicode.GetBytes("DeviceInterfaceGUIDs\0");
    ushort nameLen = BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(regOff + 6, 2));
    Assert(nameLen == expectedName.Length && ms.AsSpan(regOff + 8, nameLen).SequenceEqual(expectedName),
        "Non-composite DeviceInterfaceGUIDs name mismatch.");
    int dataLenOff = regOff + 8 + nameLen;
    ushort dataLen = BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(dataLenOff, 2));
    byte[] expectedData = Encoding.Unicode.GetBytes(winUsbGuid.ToUpperInvariant() + "\0\0");
    Assert(dataLen == expectedData.Length && ms.AsSpan(dataLenOff + 2, dataLen).SequenceEqual(expectedData),
        "Non-composite DeviceInterfaceGUIDs data mismatch.");

    // Verify BOS total length reference matches 162
    Assert(topo.BosDesc.Length == 40 &&
           BinaryPrimitives.ReadUInt16LittleEndian(topo.BosDesc.AsSpan(36, 2)) == 162,
        "BOS wMSOSDescriptorSetTotalLength must match 162.");
}

static void TestSingleFunctionNonCompositeCdcNcmMsOs20()
{
    // Pure single-function CDC-NCM: slots.Count == 1, totalInterfaces == 2 (Comm IF 0 + Data IF 1 under 1 IAD).
    // Windows usbhub3.sys treats single-function devices as NON-composite and requires WINNCM Compatible ID
    // directly under Set Header (0x0000), WITHOUT Configuration Subset (0x0001) or Function Subset (0x0002).
    var usb0 = new MockUsbDevNode("usb0", UsbPhyKind.EmbeddedFs, TransportMode.Irq);
    var ncmOnly = new MockUsbNetNode("usb_net0", usb0, "Single NCM", "02:49:43:53:72:30");

    var ctx = new ValidationContext();
    var compiled = UsbCompositeCompiler.CompilePlatform([usb0, ncmOnly], ctx);
    Assert(!ctx.HasErrors, $"Single-function CDC-NCM compile failed: {FormatErrors(ctx)}");

    var topo = compiled.OfType<MockUsbDevNode>().Single().CompiledTopology!;
    var netAlloc = topo.Allocations["usb_net0"];
    Assert(netAlloc is { FirstInterface: 0, InterfaceCount: 2 },
        $"Single-function CDC-NCM expected FirstInterface=0, InterfaceCount=2, got {netAlloc}.");
    Assert(topo.FsConfigDesc[4] == 2,
        $"Single-function CDC-NCM config descriptor must declare 2 interfaces, got {topo.FsConfigDesc[4]}.");
    Assert(BinaryPrimitives.ReadUInt16LittleEndian(topo.DeviceDesc.AsSpan(2, 2)) == 0x0201,
        "Single-function CDC-NCM with MS OS 2.0 must set bcdUSB=0x0201.");

    byte[] ms = topo.MsOs20Desc;
    // Set Header (10B) + Compatible ID (20B) = 30B (no 0x0001 Config Subset, no 0x0002 Function Subset, no 0x0004 RegProperty)
    Assert(ms.Length == 30, $"Non-composite CDC-NCM MS OS 2.0 length expected 30, got {ms.Length}.");
    Assert(BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(0, 2)) == 10 &&
           BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(2, 2)) == 0x0000 &&
           BinaryPrimitives.ReadUInt32LittleEndian(ms.AsSpan(4, 4)) == 0x06030000u &&
           BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(8, 2)) == 30,
        "Non-composite CDC-NCM MS OS 2.0 Set Header mismatch.");

    // Offset 10 MUST be Compatible ID (0x0003) directly (NO 0x0001 Config Subset or 0x0002 Function Subset!)
    ushort firstChildType = BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(12, 2));
    Assert(firstChildType != 0x0001 && firstChildType != 0x0002,
        $"Single-function CDC-NCM must NOT emit Config/Function Subset header, got 0x{firstChildType:X4}.");
    Assert(BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(10, 2)) == 20 &&
           firstChildType == 0x0003,
        $"Non-composite CDC-NCM MS OS 2.0 must emit Compatible ID (0x0003) directly at offset 10, got 0x{firstChildType:X4}.");
    Assert(Encoding.ASCII.GetString(ms, 14, 6) == "WINNCM" && ms[20] == 0 && ms[21] == 0,
        "Non-composite CDC-NCM CompatibleID must be WINNCM\\0\\0.");
    Assert(ms.AsSpan(22, 8).SequenceEqual(stackalloc byte[8]),
        "Non-composite CDC-NCM SubCompatibleID must be 8 zero bytes.");

    // Verify BOS total length reference matches 30
    Assert(topo.BosDesc.Length == 40 &&
           BinaryPrimitives.ReadUInt16LittleEndian(topo.BosDesc.AsSpan(36, 2)) == 30,
        "BOS wMSOSDescriptorSetTotalLength must match 30.");
}

static void TestImmutableBaseDeviceAcrossDerivedBoards()
{
    var sharedUsb0 = new MockUsbDevNode("usb0", UsbPhyKind.EmbeddedFs, TransportMode.Irq);
    var mainCdc = new MockUsbSerialNode("usb_cdc0", sharedUsb0, "Main VCOM");
    var mainMsc = new MockUsbMscNode("usb_msc0", sharedUsb0, "Main MSC");

    var ctxMain = new ValidationContext();
    var compiledMain = UsbCompositeCompiler.CompilePlatform([sharedUsb0, mainCdc, mainMsc], ctxMain);
    Assert(!ctxMain.HasErrors, $"Main compile failed: {FormatErrors(ctxMain)}");

    // Original shared Base.Device("usb0") MUST remain untouched (null CompiledTopology)
    Assert(sharedUsb0.CompiledTopology is null, "Shared Base.Device('usb0') must NOT be mutated in place!");
    Assert(mainCdc.CompiledAllocation is null, "Original function node must NOT be mutated in place!");

    var mainUsbCompiled = compiledMain.OfType<MockUsbDevNode>().Single();
    Assert(!ReferenceEquals(mainUsbCompiled, sharedUsb0), "Compiled controller must be a new immutable clone.");
    Assert(mainUsbCompiled.CompiledTopology is not null, "Compiled controller must carry CompiledTopology.");
    Assert(mainUsbCompiled.CompiledTopology!.Allocations.Count == 2, "Main board must have 2 USB functions.");

    // Derived board reuses exact same sharedUsb0 instance with a DIFFERENT function subset (only Bulk)
    var derivedBulk = new MockUsbBulkNode("usb_bulk0", sharedUsb0, "Derived Bulk", "{7B8F4C10-5E21-4A92-9D17-8B3F2201C723}");
    var ctxDerived = new ValidationContext();
    var compiledDerived = UsbCompositeCompiler.CompilePlatform([sharedUsb0, derivedBulk], ctxDerived);
    Assert(!ctxDerived.HasErrors, $"Derived compile failed: {FormatErrors(ctxDerived)}");

    Assert(sharedUsb0.CompiledTopology is null, "Shared Base.Device('usb0') must STILL remain untouched after derived compile!");
    var derivedUsbCompiled = compiledDerived.OfType<MockUsbDevNode>().Single();
    var derivedBulkCompiled = compiledDerived.OfType<MockUsbBulkNode>().Single();
    Assert(ReferenceEquals(derivedBulkCompiled.Parent, derivedUsbCompiled),
        "Compiled function Parent must point to the compiled controller clone.");
    Assert(derivedUsbCompiled.CompiledTopology!.Allocations.Count == 1 &&
           derivedUsbCompiled.CompiledTopology.BosDesc.Length == 40,
        "Derived board must independently compile its 1 WinUSB Bulk function.");
    Assert(mainUsbCompiled.CompiledTopology.Allocations.Count == 2 &&
           mainUsbCompiled.CompiledTopology.BosDesc.Length == 0,
        "Main board compiled topology must remain completely unaffected by derived board compilation.");
}

static void TestManualAndAutoEndpoints()
{
    // Mix manual EPs with gap (EP1 unused, EP2 manual Bulk, EP5 manual Bulk -> gap at EP4)
    // plus an auto-allocated CDC function that fills lowest free endpoints (Int EP1, Bulk EP3).
    var usb0 = new MockUsbDevNode("usb0", UsbPhyKind.EmbeddedFs, TransportMode.Irq);
    var bulkManual = new MockUsbBulkNode("z_bulk", usb0, "Manual Bulk", null, manualBulkInEp: 5, manualBulkOutEp: 5);
    var mscManualGap = new MockUsbMscNode("a_msc", usb0, "Gap MSC", manualBulkInEp: 2, manualBulkOutEp: 2);
    var cdcAuto = new MockUsbSerialNode("m_cdc", usb0, "Auto CDC"); // Auto Int IN -> EP1, Auto Bulk IN -> EP3, Auto Bulk OUT -> EP3

    var ctx = new ValidationContext();
    var compiled = UsbCompositeCompiler.CompilePlatform([usb0, bulkManual, mscManualGap, cdcAuto], ctx);
    Assert(!ctx.HasErrors, $"Mixed manual+auto compile failed: {FormatErrors(ctx)}");

    var topo = compiled.OfType<MockUsbDevNode>().Single().CompiledTopology!;
    Assert(topo.FifoPlan is null, "Generic non-DWC2 USB controller without FifoPlanner must leave FifoPlan == null.");
    // Deterministic lexicographic interface order: a_msc (IF 0), m_cdc (IF 1..2), z_bulk (IF 3)
    var aMsc = topo.Allocations["a_msc"];
    var mCdc = topo.Allocations["m_cdc"];
    var zBulk = topo.Allocations["z_bulk"];
    Assert(aMsc.FirstInterface == 0 && aMsc.EpBulkIn == 2 && aMsc.EpBulkOut == 2, "a_msc manual allocation mismatch.");
    Assert(mCdc.FirstInterface == 1 && mCdc.InterfaceCount == 2 &&
           mCdc.EpIntIn == 1 && mCdc.EpBulkIn == 3 && mCdc.EpBulkOut == 3,
        $"m_cdc auto allocation expected Int=1,BulkIn=3,BulkOut=3; got Int={mCdc.EpIntIn},In={mCdc.EpBulkIn},Out={mCdc.EpBulkOut}.");
    Assert(zBulk.FirstInterface == 3 && zBulk.EpBulkIn == 5 && zBulk.EpBulkOut == 5, "z_bulk manual allocation mismatch.");
}

static void TestManualEndpointConflictsAndOutOfRange()
{
    // 1. Manual IN collision -> OSCFG_RESOURCE_CONFLICT
    {
        var usb0 = new MockUsbDevNode("usb0", UsbPhyKind.EmbeddedFs, TransportMode.Irq);
        var f1 = new MockUsbBulkNode("b1", usb0, "B1", null, manualBulkInEp: 3, manualBulkOutEp: 3);
        var f2 = new MockUsbMscNode("m1", usb0, "M1", manualBulkInEp: 3, manualBulkOutEp: 4);
        var ctx = new ValidationContext();
        _ = UsbCompositeCompiler.CompilePlatform([usb0, f1, f2], ctx);
        Assert(ctx.Errors.Any(e => e.Category == "OSCFG_RESOURCE_CONFLICT"),
            $"Manual IN collision must report OSCFG_RESOURCE_CONFLICT, got: {FormatErrors(ctx)}");
    }

    // 2. Manual OUT collision -> OSCFG_RESOURCE_CONFLICT
    {
        var usb0 = new MockUsbDevNode("usb0", UsbPhyKind.EmbeddedFs, TransportMode.Irq);
        var f1 = new MockUsbBulkNode("b1", usb0, "B1", null, manualBulkInEp: 2, manualBulkOutEp: 4);
        var f2 = new MockUsbMscNode("m1", usb0, "M1", manualBulkInEp: 3, manualBulkOutEp: 4);
        var ctx = new ValidationContext();
        _ = UsbCompositeCompiler.CompilePlatform([usb0, f1, f2], ctx);
        Assert(ctx.Errors.Any(e => e.Category == "OSCFG_RESOURCE_CONFLICT"),
            $"Manual OUT collision must report OSCFG_RESOURCE_CONFLICT, got: {FormatErrors(ctx)}");
    }

    // 3. Manual EP0 forbidden -> OSCFG_VALUE_RANGE
    {
        var usb0 = new MockUsbDevNode("usb0", UsbPhyKind.EmbeddedFs, TransportMode.Irq);
        var f1 = new MockUsbBulkNode("b1", usb0, "B1", null, manualBulkInEp: 0, manualBulkOutEp: 1);
        var ctx = new ValidationContext();
        _ = UsbCompositeCompiler.CompilePlatform([usb0, f1], ctx);
        Assert(ctx.Errors.Any(e => e.Category == "OSCFG_VALUE_RANGE"),
            $"Manual EP0 must report OSCFG_VALUE_RANGE, got: {FormatErrors(ctx)}");
    }

    // 4. Manual EP9 out of range (H723 MaxDeviceEndpoints=9 => max valid is 8) -> OSCFG_VALUE_RANGE
    {
        var usb0 = new MockUsbDevNode("usb0", UsbPhyKind.EmbeddedFs, TransportMode.Irq, maxEps: 9);
        var f1 = new MockUsbBulkNode("b1", usb0, "B1", null, manualBulkInEp: 1, manualBulkOutEp: 9);
        var ctx = new ValidationContext();
        _ = UsbCompositeCompiler.CompilePlatform([usb0, f1], ctx);
        Assert(ctx.Errors.Any(e => e.Category == "OSCFG_VALUE_RANGE"),
            $"Manual EP9 must report OSCFG_VALUE_RANGE, got: {FormatErrors(ctx)}");
    }
}

static void TestEmptyUsbFunctionsRejected()
{
    var usb0 = new MockUsbDevNode("usb0", UsbPhyKind.EmbeddedFs, TransportMode.Irq);
    var ctx = new ValidationContext();
    _ = UsbCompositeCompiler.CompilePlatform([usb0], ctx);
    Assert(ctx.Errors.Any(e => e.Category == "OSCFG_USB_EMPTY_CONFIG"),
        $"USB controller with 0 functions must report OSCFG_USB_EMPTY_CONFIG, got: {FormatErrors(ctx)}");
}

static void TestDualSpeedFsHsDescriptorsAndWinUsbMsOs20()
{
    const string winUsbGuid = "{7B8F4C10-5E21-4A92-9D17-8B3F2201C723}";

    // 1. Quad-function FS (EmbeddedFs, Slave/IRQ)
    {
        var usbFs = new MockUsbDevNode("usb0", UsbPhyKind.EmbeddedFs, TransportMode.Irq);
        var fns = BuildQuadFunctions(usbFs, winUsbGuid);
        var ctx = new ValidationContext();
        var compiled = UsbCompositeCompiler.CompilePlatform([usbFs, .. fns], ctx);
        Assert(!ctx.HasErrors, $"Quad FS compile failed: {FormatErrors(ctx)}");

        var topo = compiled.OfType<MockUsbDevNode>().Single().CompiledTopology!;
        Assert(!topo.HsCapable, "EmbeddedFs must set HsCapable=false.");
        Assert(topo.DeviceDesc.Length == 18, "DeviceDesc must be 18 B.");
        Assert(BinaryPrimitives.ReadUInt16LittleEndian(topo.DeviceDesc.AsSpan(2, 2)) == 0x0201,
            "WinUSB enabled DeviceDesc must set bcdUSB=0x0201.");
        Assert(topo.DeviceDesc[4] == 0xEF && topo.DeviceDesc[5] == 0x02 && topo.DeviceDesc[6] == 0x01,
            "IAD composite DeviceDesc must set Class/SubClass/Protocol = 0xEF/0x02/0x01.");
        Assert(topo.DeviceDesc[16] == 3, "iSerialNumber must be 3.");

        // EmbeddedFs MUST emit empty hs_config_desc and empty device_qualifier_desc
        Assert(topo.HsConfigDesc.Length == 0, "EmbeddedFs hs_config_desc must be empty.");
        Assert(topo.DeviceQualifierDesc.Length == 0, "EmbeddedFs device_qualifier_desc must be empty.");
        Assert(topo.FsConfigDesc.Length > 9 && topo.FsConfigDesc[4] == 6,
            $"Quad FS config expected 6 interfaces, got {topo.FsConfigDesc[4]}.");

        Assert(topo.FifoPlan is null, "Generic FS USB controller without FifoPlanner must emit FifoPlan == null.");

        // Verify BOS (40B, 2 caps, MS OS 2.0 UUID) and MS OS 2.0 (bConfigurationValue==0, WINUSB + WINNCM Function Subsets)
        VerifyBosAndMsOs20(
            topo,
            expectedBulkIf: topo.Allocations["usb_bulk0"].FirstInterface,
            expectedGuid: winUsbGuid,
            expectedNcmIf: topo.Allocations["usb_net0"].FirstInterface);
        VerifyStringTable(topo.StringTable, expectedMacHex: "024943537230");

        // [A1-3] Verify CDC-NCM single-source MacBytes exposed on CompiledUsbFunctionAllocation
        byte[]? netMac = topo.Allocations["usb_net0"].MacBytes;
        Assert(netMac is not null && netMac.SequenceEqual(new byte[] { 0x02, 0x49, 0x43, 0x53, 0x72, 0x30 }),
            "CDC-NCM CompiledUsbFunctionAllocation.MacBytes must expose parsed 6-byte MAC.");
        Assert(topo.Allocations["usb_cdc0"].MacBytes is null &&
               topo.Allocations["usb_bulk0"].MacBytes is null &&
               topo.Allocations["usb_msc0"].MacBytes is null,
            "Non-NCM functions must have MacBytes == null.");
    }

    // 2. Quad-function HS (ExternalUlpiHs, DMA)
    {
        var usbHs = new MockUsbDevNode("usb0", UsbPhyKind.ExternalUlpiHs, TransportMode.Dma);
        var fns = BuildQuadFunctions(usbHs, winUsbGuid);
        var ctx = new ValidationContext();
        var compiled = UsbCompositeCompiler.CompilePlatform([usbHs, .. fns], ctx);
        Assert(!ctx.HasErrors, $"Quad HS compile failed: {FormatErrors(ctx)}");

        var topo = compiled.OfType<MockUsbDevNode>().Single().CompiledTopology!;
        Assert(topo.HsCapable, "ExternalUlpiHs must set HsCapable=true.");
        Assert(topo.DeviceQualifierDesc.Length == 10 && topo.DeviceQualifierDesc[1] == 0x06,
            "ULPI HS must emit 10-byte DEVICE_QUALIFIER descriptor.");
        Assert(topo.HsConfigDesc.Length == topo.FsConfigDesc.Length && topo.HsConfigDesc.Length > 9,
            "ULPI HS must emit both hs_config_desc and fs_config_desc.");

        // Check Bulk MPS in FS (64) vs HS (512) and Interrupt bInterval (16 vs 8)
        var fsEps = ParseEndpointDescriptors(topo.FsConfigDesc);
        var hsEps = ParseEndpointDescriptors(topo.HsConfigDesc);
        Assert(fsEps.Count == 10 && hsEps.Count == 10, $"Expected 10 endpoint descriptors, got FS={fsEps.Count}, HS={hsEps.Count}.");
        Assert(fsEps.Where(e => e.Attr == 0x02).All(e => e.Mps == 64), "All FS Bulk EPs must have MPS=64.");
        Assert(hsEps.Where(e => e.Attr == 0x02).All(e => e.Mps == 512), "All HS Bulk EPs must have MPS=512.");
        Assert(fsEps.Where(e => e.Attr == 0x03).All(e => e.Interval == 16), "All FS Int EPs must have bInterval=16.");
        Assert(hsEps.Where(e => e.Attr == 0x03).All(e => e.Interval == 8), "All HS Int EPs must have bInterval=8.");

        Assert(topo.FifoPlan is null, "Generic HS USB controller without FifoPlanner must emit FifoPlan == null.");

        VerifyBosAndMsOs20(
            topo,
            expectedBulkIf: topo.Allocations["usb_bulk0"].FirstInterface,
            expectedGuid: winUsbGuid,
            expectedNcmIf: topo.Allocations["usb_net0"].FirstInterface);
    }
}

static void TestControllerNeutralFifoPlannerSeam()
{
    // 1. Generic non-DWC2 controller (FifoPlanner == null): 6 HS Bulk endpoints compile cleanly with ZERO DWC2 FIFO limits!
    {
        var usbHs = new MockUsbDevNode("usb_generic_hs", UsbPhyKind.ExternalUlpiHs, TransportMode.Dma, maxEps: 9);
        var fns = Enumerable.Range(0, 6)
            .Select(i => (IDeviceNode)new MockUsbBulkNode($"bulk{i}", usbHs, $"Bulk {i}", null))
            .ToArray();
        var ctx = new ValidationContext();
        var compiled = UsbCompositeCompiler.CompilePlatform([usbHs, .. fns], ctx);
        Assert(!ctx.HasErrors, $"Non-DWC2 HS controller with 6 Bulk EPs must pass pure USB-2.0 compilation, got: {FormatErrors(ctx)}");
        var topo = compiled.OfType<MockUsbDevNode>().Single().CompiledTopology!;
        Assert(topo.FifoPlan is null && topo.Allocations.Count == 6 && topo.HsCapable,
            "Non-DWC2 HS controller must produce FifoPlan == null and 6 compiled bulk allocations.");
    }

    // 2. Optional IUsbFifoPlanner seam: receives exact UsbFifoPlanInput and attaches opaque IUsbFifoPlan to CompiledUsbTopology
    {
        var planner = new SyntheticTestFifoPlanner(maxFunctions: 4);
        var usb = new MockUsbDevNode("usb_custom_fifo", UsbPhyKind.ExternalUlpiHs, TransportMode.Dma, maxEps: 9, fifoPlanner: planner);
        var fns = BuildQuadFunctions(usb, "{7B8F4C10-5E21-4A92-9D17-8B3F2201C723}");
        var ctx = new ValidationContext();
        var compiled = UsbCompositeCompiler.CompilePlatform([usb, .. fns], ctx);
        Assert(!ctx.HasErrors, $"Custom IUsbFifoPlanner valid topology failed: {FormatErrors(ctx)}");
        var topo = compiled.OfType<MockUsbDevNode>().Single().CompiledTopology!;
        Assert(topo.FifoPlan is SyntheticTestFifoPlan { DeviceName: "usb_custom_fifo", FunctionCount: 4, HsCapable: true },
            $"Expected SyntheticTestFifoPlan attached to CompiledUsbTopology.FifoPlan, got: {topo.FifoPlan}");
    }

    // 3. Optional IUsbFifoPlanner emitting error aborts topology compilation cleanly
    {
        var planner = new SyntheticTestFifoPlanner(maxFunctions: 2);
        var usb = new MockUsbDevNode("usb_custom_overflow", UsbPhyKind.EmbeddedFs, TransportMode.Irq, maxEps: 9, fifoPlanner: planner);
        var fns = Enumerable.Range(0, 3)
            .Select(i => (IDeviceNode)new MockUsbBulkNode($"b{i}", usb, $"B{i}", null))
            .ToArray();
        var ctx = new ValidationContext();
        var compiled = UsbCompositeCompiler.CompilePlatform([usb, .. fns], ctx);
        Assert(ctx.Errors.Any(e => e.Category == "OSCFG_USB_FIFO_OVERFLOW"),
            $"Custom IUsbFifoPlanner error must propagate OSCFG_USB_FIFO_OVERFLOW, got: {FormatErrors(ctx)}");
        Assert(compiled.OfType<MockUsbDevNode>().Single().CompiledTopology is null,
            "Failed IUsbFifoPlanner must abort CompiledTopology attachment.");
    }
}

static IDeviceNode[] BuildQuadFunctions(MockUsbDevNode parent, string winUsbGuid) =>
[
    new MockUsbSerialNode("usb_cdc0", parent, "ICS Debug VCOM"),
    new MockUsbBulkNode("usb_bulk0", parent, "ICS HighSpeed Bulk", winUsbGuid),
    new MockUsbNetNode("usb_net0", parent, "ICS USB Ethernet (NCM)", "02:49:43:53:72:30"),
    new MockUsbMscNode("usb_msc0", parent, "ICS Card Reader")
];

static void VerifyBosAndMsOs20(
    CompiledUsbTopology topo,
    byte expectedBulkIf,
    string expectedGuid,
    byte? expectedNcmIf = null)
{
    byte[] bos = topo.BosDesc;
    byte[] ms = topo.MsOs20Desc;
    Assert(bos.Length == 40 && bos[0] == 5 && bos[1] == 0x0F && bos[4] == 2, "BOS header mismatch.");
    Assert(bos[5] == 7 && bos[6] == 0x10 && bos[7] == 0x02 &&
           BinaryPrimitives.ReadUInt32LittleEndian(bos.AsSpan(8, 4)) == 0x00000002u,
        "BOS USB 2.0 Extension capability mismatch.");
    Assert(bos[12] == 28 && bos[13] == 0x10 && bos[14] == 0x05, "BOS MS OS 2.0 Platform cap header mismatch.");
    byte[] expectedUuid = new Guid("D8DD60DF-4589-4CC7-9CD2-659D9E648A9F").ToByteArray();
    Assert(bos.AsSpan(16, 16).SequenceEqual(expectedUuid), "BOS MS OS 2.0 UUID mismatch.");
    Assert(BinaryPrimitives.ReadUInt16LittleEndian(bos.AsSpan(36, 2)) == ms.Length,
        "BOS wMSOSDescriptorSetTotalLength must match msos20_desc length.");
    Assert(bos[38] == topo.MsOs20VendorCode, "BOS bMS_VendorCode mismatch.");

    // MS OS 2.0 Set Header (10B)
    Assert(BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(0, 2)) == 10, "MSOS20 Set header length mismatch.");
    Assert(BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(2, 2)) == 0x0000, "MSOS20 Set header type mismatch.");
    Assert(BinaryPrimitives.ReadUInt32LittleEndian(ms.AsSpan(4, 4)) == 0x06030000u, "MSOS20 dwWindowsVersion mismatch.");
    Assert(BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(8, 2)) == ms.Length, "MSOS20 wTotalLength mismatch.");

    // Configuration Subset Header (8B at offset 10): CRITICAL Windows quirk bConfigurationValue == 0!
    Assert(BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(10, 2)) == 8, "MSOS20 CfgSubset header length mismatch.");
    Assert(BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(12, 2)) == 0x0001, "MSOS20 CfgSubset type mismatch.");
    Assert(ms[14] == 0, $"MSOS20 Configuration Subset bConfigurationValue MUST be 0 (Windows quirk), got {ms[14]}.");
    ushort cfgTotalLen = BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(16, 2));
    Assert(cfgTotalLen == ms.Length - 10,
        $"MSOS20 CfgSubset wTotalLength expected {ms.Length - 10}, got {cfgTotalLen}.");

    // Function Subset Header #1 (8B at offset 18): bFirstInterface == expectedBulkIf (WINUSB)
    Assert(BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(18, 2)) == 8, "MSOS20 FnSubset header length mismatch.");
    Assert(BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(20, 2)) == 0x0002, "MSOS20 FnSubset type mismatch.");
    Assert(ms[22] == expectedBulkIf, $"MSOS20 bFirstInterface expected {expectedBulkIf}, got {ms[22]}.");
    ushort bulkSubsetLen = BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(24, 2));

    // Compatible ID Descriptor (20B at offset 26): "WINUSB\0\0"
    Assert(BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(26, 2)) == 20 &&
           BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(28, 2)) == 0x0003,
        "MSOS20 Compatible ID header mismatch.");
    Assert(Encoding.ASCII.GetString(ms, 30, 6) == "WINUSB" && ms[36] == 0 && ms[37] == 0,
        "MSOS20 CompatibleID must be WINUSB\\0\\0.");

    // Registry Property Descriptor (at offset 46): DeviceInterfaceGUIDs (REG_MULTI_SZ = 7) with double-NUL UTF-16LE
    int regOff = 46;
    ushort regLen = BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(regOff, 2));
    ushort regType = BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(regOff + 2, 2));
    ushort dataType = BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(regOff + 4, 2));
    ushort nameLen = BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(regOff + 6, 2));
    Assert(regType == 0x0004 && dataType == 0x0007, "MSOS20 RegProperty type/REG_MULTI_SZ mismatch.");

    byte[] expectedName = Encoding.Unicode.GetBytes("DeviceInterfaceGUIDs\0");
    Assert(nameLen == expectedName.Length && ms.AsSpan(regOff + 8, nameLen).SequenceEqual(expectedName),
        "MSOS20 DeviceInterfaceGUIDs UTF-16LE name mismatch.");

    int dataLenOff = regOff + 8 + nameLen;
    ushort dataLen = BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(dataLenOff, 2));
    byte[] expectedData = Encoding.Unicode.GetBytes(expectedGuid.ToUpperInvariant() + "\0\0");
    Assert(dataLen == expectedData.Length && ms.AsSpan(dataLenOff + 2, dataLen).SequenceEqual(expectedData),
        "MSOS20 DeviceInterfaceGUIDs double-NUL UTF-16LE data mismatch.");

    int bulkSubsetEnd = dataLenOff + 2 + dataLen;
    Assert(regLen == bulkSubsetEnd - regOff && bulkSubsetLen == bulkSubsetEnd - 18,
        $"MSOS20 WINUSB Function Subset length mismatch (wSubsetLength={bulkSubsetLen}, actual={bulkSubsetEnd - 18}).");

    if (expectedNcmIf is byte ncmIf)
    {
        // Function Subset Header #2 (8B) + Compatible ID Descriptor (20B) = 28B; MUST NOT emit DeviceInterfaceGUIDs!
        int ncmOff = bulkSubsetEnd;
        Assert(ncmOff + 28 == ms.Length,
            $"MSOS20 WINNCM Function Subset must be exactly 28B (no DeviceInterfaceGUIDs); expected total={ncmOff + 28}, got {ms.Length}.");
        Assert(BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(ncmOff, 2)) == 8 &&
               BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(ncmOff + 2, 2)) == 0x0002,
            "MSOS20 WINNCM Function Subset header mismatch.");
        Assert(ms[ncmOff + 4] == ncmIf && ms[ncmOff + 5] == 0,
            $"MSOS20 WINNCM bFirstInterface expected {ncmIf}, got {ms[ncmOff + 4]}.");
        Assert(BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(ncmOff + 6, 2)) == 28,
            $"MSOS20 WINNCM wSubsetLength must be 28 (Compatible ID only, no RegProperty), got {BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(ncmOff + 6, 2))}.");

        int ncmCompatOff = ncmOff + 8;
        Assert(BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(ncmCompatOff, 2)) == 20 &&
               BinaryPrimitives.ReadUInt16LittleEndian(ms.AsSpan(ncmCompatOff + 2, 2)) == 0x0003,
            "MSOS20 WINNCM Compatible ID header mismatch.");
        Assert(Encoding.ASCII.GetString(ms, ncmCompatOff + 4, 6) == "WINNCM" &&
               ms[ncmCompatOff + 10] == 0 && ms[ncmCompatOff + 11] == 0,
            "MSOS20 WINNCM CompatibleID must be WINNCM\\0\\0.");
        Assert(ms.AsSpan(ncmCompatOff + 12, 8).SequenceEqual(stackalloc byte[8]),
            "MSOS20 WINNCM SubCompatibleID must be 8 zero bytes.");
    }
    else
    {
        Assert(bulkSubsetEnd == ms.Length,
            $"MSOS20 unexpected trailing bytes after WINUSB Function Subset: actual={ms.Length}, expected={bulkSubsetEnd}.");
    }
}

static void VerifyStringTable(byte[] table, string expectedMacHex)
{
    int pos = 0;
    var decoded = new List<string>();
    while (pos < table.Length)
    {
        byte bLen = table[pos];
        byte bType = table[pos + 1];
        Assert(bLen >= 2 && (bLen & 1) == 0 && bType == 0x03 && pos + bLen <= table.Length,
            $"Malformed string frame at offset {pos}.");
        if (decoded.Count == 0)
        {
            Assert(bLen == 4 && table[pos + 2] == 0x09 && table[pos + 3] == 0x04, "Index 0 must be LangID 0x0409.");
            decoded.Add("LANGID:0409");
        }
        else
        {
            decoded.Add(Encoding.Unicode.GetString(table, pos + 2, bLen - 2));
        }
        pos += bLen;
    }

    Assert(decoded.Contains(expectedMacHex), $"String table must contain uppercase 12-hex MAC '{expectedMacHex}'.");
}

static List<(byte Addr, byte Attr, ushort Mps, byte Interval)> ParseEndpointDescriptors(byte[] cfg)
{
    var list = new List<(byte, byte, ushort, byte)>();
    int pos = 0;
    while (pos < cfg.Length)
    {
        byte len = cfg[pos];
        byte type = cfg[pos + 1];
        Assert(len >= 2 && pos + len <= cfg.Length, $"Invalid descriptor frame at offset {pos}.");
        if (type == 0x05)
        {
            Assert(len == 7, "Endpoint descriptor must be 7 bytes.");
            list.Add((cfg[pos + 2], cfg[pos + 3], BinaryPrimitives.ReadUInt16LittleEndian(cfg.AsSpan(pos + 4, 2)), cfg[pos + 6]));
        }
        pos += len;
    }
    return list;
}

static string FormatErrors(ValidationContext ctx) =>
    string.Join("; ", ctx.Errors.Select(e => e.Format()));

// ===== Minimal strongly-typed test stubs (no Batch 2~5 family registry coupling) =====

sealed class StubProv : IProviderNode
{
    public string Symbol => "stub_clk";
    public string Header => "<stub_clk.h>";
    public ResourceKind Kind => ResourceKind.Clock;
}

sealed class StubChip : IChip
{
    public string Name => "TEST_CHIP";
    public string Architecture => "arm";
    public IReadOnlyDictionary<string, string> Identity { get; } = new Dictionary<string, string>
    {
        ["flash_base"] = "0x08000000",
        ["flash_bytes"] = "1048576"
    };
    public IReadOnlyList<MemoryWindow> MemoryWindows { get; } =
    [
        new MemoryWindow("AXI_SRAM", 0x24000000, 0x24000000, 327680, 0xFF, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32)
    ];
    public IReadOnlyList<IProviderNode> Providers { get; } = [new StubProv()];
}

sealed class StubClock : IClockPlan
{
    public ulong SystemClockHz => 550_000_000;
    public CValue Config => new CInt(SystemClockHz, CIntKind.U64);
    public void Validate(ValidationContext ctx, IChip chip) { }
}

sealed class SimplePlatform(string boardName, IReadOnlyList<IDeviceNode> devices, IReadOnlyList<IProviderNode> providers) : IPlatform
{
    public string BoardName => boardName;
    public bool IsDerived => false;
    public IChip Chip { get; } = new StubChip();
    public IClockPlan Clock { get; } = new StubClock();
    public FirmwareDecl Firmware { get; } = new() { Dtb = DtbPartition.Flash(0x080E0000, 16384) };
    public IReadOnlyList<IDeviceNode> Devices => devices;
    public IReadOnlyList<IProviderNode> Providers => providers;
    public IReadOnlyList<MemoryWindow> MemoryWindows => Chip.MemoryWindows;
    public Aliases Aliases { get; } = Aliases.Empty;
    public Chosen Chosen { get; } = new();
    public IReadOnlyList<DriverRef> IncludedDrivers => devices.Select(d => d.Driver).Distinct().ToArray();
    public IReadOnlyList<FamilyRef> IncludedFamilies => devices.Select(d => d.Family).Distinct().ToArray();
    public void Validate(ValidationContext ctx) { }
}

sealed class StubBytesDevice(
    string name,
    IProviderNode prov,
    byte[] payload,
    byte[] optPayload,
    uint maxPayload = 64u,
    uint maxOpt = 64u) : IDeviceNode
{
    public static readonly DriverRef SharedDriver = new(
        "stub_bytes_drv", "test,bytes", "<stub.h>", "STUB_BYTES", UartFamily.Ref);

    private static readonly CValue CleanUartFamilyConfig = BuildCleanUartFamilyConfig();

    private static CValue BuildCleanUartFamilyConfig()
    {
        var proto = (CStruct)UartFamily.Ref.ConfigSchema!;
        var fields = proto.Fields
            .Select(f => f.Name == "rx_ring" ? new CField(f.Name, CNull.Value) : f)
            .ToArray();
        return new CStruct(proto.Type, fields);
    }

    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => UartFamily.Ref;
    public DriverRef Driver => SharedDriver;
    public SourceRef Source => new("test.cs", name);
    public InitLevel Level => InitLevel.Bus;
    public IEnumerable<ResourceUse> Resources => [new ResourceUse(prov, CNull.Value, [])];
    public CValue HwConfig => new CStruct(SharedDriver.ConfigType,
    [
        new CField("payload", new CBytes(payload, maxPayload)),
        new CField("opt_payload", new CBytes(optPayload, maxOpt))
    ]);
    public CValue FamilyConfig => CleanUartFamilyConfig;
    public IEnumerable<StorageRequest> Storage => [];
    public void Validate(ValidationContext ctx) { }
}

sealed class BytesMainBoard : BoardDefinition
{
    private static readonly StubChip SharedChip = new();
    private static readonly StubClock SharedClock = new();
    private static readonly FirmwareDecl SharedFw = new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16384)
    };

    private readonly IDeviceNode[] devices;

    public BytesMainBoard() : this(64u, 128u, false) { }

    public BytesMainBoard(uint maxPayload, uint maxOpt, bool emptyPayload = false)
    {
        var prov = SharedChip.Providers[0];
        byte[] p0 = emptyPayload ? [] : [1, 2, 3];
        byte[] p1 = emptyPayload ? [] : [4, 5, 6, 7];
        devices =
        [
            new StubBytesDevice("b0", prov, p0, [], maxPayload: Math.Min(16u, maxPayload), maxOpt: Math.Min(32u, maxOpt)),
            new StubBytesDevice("b1", prov, p1, emptyPayload ? [] : [9], maxPayload: maxPayload, maxOpt: maxOpt)
        ];
    }

    public override IChip Chip => SharedChip;
    public override IClockPlan Clock => SharedClock;
    public override IEnumerable<IDeviceNode> Devices => devices;
    public override Aliases Aliases => [Alias.Required("main_blob", "b0")];
    public override FirmwareDecl Firmware => SharedFw;
}

sealed class BytesGoodDerivedBoard : DerivedBoard<BytesMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new StubBytesDevice("b0", Chip.Providers[0], new byte[64], new byte[128], maxPayload: 64u, maxOpt: 128u)
    ];
    public override Aliases Aliases => [Alias.Bind("main_blob", "b0")];
}

sealed class BytesOverflowDerivedBoard : DerivedBoard<BytesMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new StubBytesDevice("b0", Chip.Providers[0], new byte[65], [], maxPayload: 65u, maxOpt: 128u)
    ];
    public override Aliases Aliases => [Alias.Bind("main_blob", "b0")];
}

sealed class SchemaProtoBytesDevice(string name, IProviderNode prov, byte[] blob, uint maxBytes = 0u) : IDeviceNode
{
    public static readonly DriverRef ProtoDriver = new(
        "proto_bytes_drv", "test,proto-bytes", "<stub.h>", "PROTO_BYTES", UartFamily.Ref,
        ConfigSchema: new CStruct(
            new CType("proto_bytes_drv_config_t", "<stub.h>"),
            [new CField("blob", new CBytes([], 8192u))]));

    private static readonly CValue CleanFamCfg = new CStruct(
        ((CStruct)UartFamily.Ref.ConfigSchema!).Type,
        ((CStruct)UartFamily.Ref.ConfigSchema!).Fields
            .Select(f => f.Name == "rx_ring" ? new CField(f.Name, CNull.Value) : f)
            .ToArray());

    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => UartFamily.Ref;
    public DriverRef Driver => ProtoDriver;
    public SourceRef Source => new("proto.cs", name);
    public InitLevel Level => InitLevel.Bus;
    public IEnumerable<ResourceUse> Resources => [new ResourceUse(prov, CNull.Value, [])];
    public CValue HwConfig => new CStruct(ProtoDriver.ConfigType, [new CField("blob", new CBytes(blob, maxBytes))]);
    public CValue FamilyConfig => CleanFamCfg;
    public IEnumerable<StorageRequest> Storage => [];
    public void Validate(ValidationContext ctx) { }
}

sealed class PlainUartStubDevice(string name, IProviderNode prov) : IDeviceNode
{
    public static readonly DriverRef PlainDriver = new(
        "plain_uart_drv", "test,plain-uart", "<stub.h>", "PLAIN_UART", UartFamily.Ref,
        ConfigSchema: new CStruct(new CType("plain_uart_drv_config_t", "<stub.h>"), [new CField("reg", new CInt(0, CIntKind.U32))]));

    private static readonly CValue CleanFamCfg = new CStruct(
        ((CStruct)UartFamily.Ref.ConfigSchema!).Type,
        ((CStruct)UartFamily.Ref.ConfigSchema!).Fields
            .Select(f => f.Name == "rx_ring" ? new CField(f.Name, CNull.Value) : f)
            .ToArray());

    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => UartFamily.Ref;
    public DriverRef Driver => PlainDriver;
    public SourceRef Source => new("plain.cs", name);
    public InitLevel Level => InitLevel.Bus;
    public IEnumerable<ResourceUse> Resources => [new ResourceUse(prov, CNull.Value, [])];
    public CValue HwConfig => new CStruct(PlainDriver.ConfigType, [new CField("reg", new CInt(1, CIntKind.U32))]);
    public CValue FamilyConfig => CleanFamCfg;
    public IEnumerable<StorageRequest> Storage => [];
    public void Validate(ValidationContext ctx) { }
}

sealed class SchemaProtoMainBoard : BoardDefinition
{
    private static readonly StubChip SharedChip = new();
    private static readonly StubClock SharedClock = new();
    private static readonly FirmwareDecl SharedFw = new() { Dtb = DtbPartition.Flash(0x080E0000, 32768) };
    // Node passes CBytes([], 0) — budget MUST come from DriverRef.ConfigSchema (MaxBytes=8192u)
    private readonly IDeviceNode[] devices = [new SchemaProtoBytesDevice("p0", SharedChip.Providers[0], [], 0u)];
    public override IChip Chip => SharedChip;
    public override IClockPlan Clock => SharedClock;
    public override IEnumerable<IDeviceNode> Devices => devices;
    public override Aliases Aliases => [Alias.Required("proto_alias", "p0")];
    public override FirmwareDecl Firmware => SharedFw;
}

sealed class SchemaProtoDerivedFullBoard : DerivedBoard<SchemaProtoMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices =>
        [new SchemaProtoBytesDevice("p0", Chip.Providers[0], new byte[8192], 8192u)];
    public override Aliases Aliases => [Alias.Bind("proto_alias", "p0")];
}

sealed class AsymmetricDualMainBoard : BoardDefinition
{
    private static readonly StubChip SharedChip = new();
    private static readonly StubClock SharedClock = new();
    private static readonly FirmwareDecl SharedFw = new() { Dtb = DtbPartition.Flash(0x080E0000, 32768) };
    private readonly IDeviceNode[] devices =
    [
        new StubBytesDevice("b0", SharedChip.Providers[0], new byte[16], [], maxPayload: 16u, maxOpt: 1u),
        new StubBytesDevice("b1", SharedChip.Providers[0], new byte[8192], [], maxPayload: 8192u, maxOpt: 1u)
    ];
    public override IChip Chip => SharedChip;
    public override IClockPlan Clock => SharedClock;
    public override IEnumerable<IDeviceNode> Devices => devices;
    public override Aliases Aliases => [Alias.Required("dual_a", "b0")];
    public override FirmwareDecl Firmware => SharedFw;
}

sealed class DualFullDerivedBoard : DerivedBoard<AsymmetricDualMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new StubBytesDevice("b0", Chip.Providers[0], new byte[8192], [], maxPayload: 8192u, maxOpt: 1u),
        new StubBytesDevice("b1", Chip.Providers[0], new byte[8192], [], maxPayload: 8192u, maxOpt: 1u)
    ];
    public override Aliases Aliases => [Alias.Bind("dual_a", "b0")];
}

sealed class AlsoSupportMainBoard : BoardDefinition
{
    private static readonly StubChip SharedChip = new();
    private static readonly StubClock SharedClock = new();
    private static readonly FirmwareDecl SharedFw = new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 32768),
        AlsoSupport = [UartFamily.Support(SchemaProtoBytesDevice.ProtoDriver)]
    };
    private readonly IDeviceNode[] devices = [new PlainUartStubDevice("u0", SharedChip.Providers[0])];
    public override IChip Chip => SharedChip;
    public override IClockPlan Clock => SharedClock;
    public override IEnumerable<IDeviceNode> Devices => devices;
    public override Aliases Aliases => [Alias.Required("dbg", "u0")];
    public override FirmwareDecl Firmware => SharedFw;
}

sealed class AlsoSupportDerivedBoard : DerivedBoard<AlsoSupportMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new PlainUartStubDevice("u0", Chip.Providers[0]),
        new SchemaProtoBytesDevice("p0", Chip.Providers[0], new byte[8192], 8192u)
    ];
    public override Aliases Aliases => [Alias.Bind("dbg", "u0")];
}

sealed class MockUsbDevNode : IUsbDeviceNode
{
    private static readonly FamilyRef Fam = new(
        "usb_dev", "OS_USB_DEV",
        new CType("mock_usb_dev", "<mock_usb.h>"),
        new CType("mock_usb_fam_cfg", "<mock_usb.h>"),
        "<mock_usb.h>", "<mock_usb_s.h>");

    private static readonly DriverRef Drv = new(
        "mock_usb_drv", "test,usb-dev", "<mock_usb.h>", "MOCK_USB", Fam);

    public MockUsbDevNode(
        string name,
        UsbPhyKind phy,
        TransportMode transport,
        byte maxEps = 9,
        IUsbFifoPlanner? fifoPlanner = null,
        CompiledUsbTopology? compiled = null)
    {
        Name = name;
        Phy = phy;
        Transport = transport;
        MaxDeviceEndpoints = maxEps;
        FifoPlanner = fifoPlanner;
        CompiledTopology = compiled;
    }

    public string Name { get; }
    public IDeviceNode? Parent => null;
    public FamilyRef Family => Fam;
    public DriverRef Driver => Drv;
    public SourceRef Source => new("board.cs", Name);
    public InitLevel Level => InitLevel.Bus;
    public IEnumerable<ResourceUse> Resources => [];
    public CValue HwConfig => CNull.Value;
    public CValue FamilyConfig => CNull.Value;
    public IEnumerable<StorageRequest> Storage => [];
    public void Validate(ValidationContext ctx) { }

    public UsbPhyKind Phy { get; }
    public TransportMode Transport { get; }
    public byte MaxDeviceEndpoints { get; }
    public IUsbFifoPlanner? FifoPlanner { get; }
    public UsbDeviceIdentity Identity { get; } = new(
        VendorId: 0x1209,
        ProductId: 0x7230,
        BcdDevice: 0x0100,
        Manufacturer: "ICS Industrial",
        Product: "ICS H723 Composite Device",
        DefaultSerial: "ICS-H723-000000",
        MaxPowerMa: 250,
        SelfPowered: true);
    public CompiledUsbTopology? CompiledTopology { get; }

    public IUsbDeviceNode WithCompiledTopology(CompiledUsbTopology topology) =>
        new MockUsbDevNode(Name, Phy, Transport, MaxDeviceEndpoints, FifoPlanner, topology);
}

sealed record SyntheticTestFifoPlan(string DeviceName, int FunctionCount, bool HsCapable) : IUsbFifoPlan;

sealed class SyntheticTestFifoPlanner(int maxFunctions) : IUsbFifoPlanner
{
    public IUsbFifoPlan? Plan(UsbFifoPlanInput input, ValidationContext ctx, SourceRef source, string deviceName)
    {
        if (input.Allocations.Count > maxFunctions)
        {
            ctx.Error(source, "OSCFG_USB_FIFO_OVERFLOW",
                $"Synthetic planner: '{deviceName}' function count {input.Allocations.Count} exceeds {maxFunctions}.");
            return null;
        }
        return new SyntheticTestFifoPlan(deviceName, input.Allocations.Count, input.HsCapable);
    }
}

abstract class MockUsbFuncNodeBase(
    string name,
    IDeviceNode parent,
    UsbFunctionKind kind,
    string interfaceName,
    byte? manualIntIn,
    byte? manualBulkIn,
    byte? manualBulkOut,
    CompiledUsbFunctionAllocation? compiled) : IUsbFunctionNode
{
    private static readonly FamilyRef Fam = new(
        "usb_fn", "OS_USB_FN",
        new CType("mock_usb_fn", "<mock_usb.h>"),
        new CType("mock_usb_fn_cfg", "<mock_usb.h>"),
        "<mock_usb.h>", "<mock_usb_s.h>");

    private static readonly DriverRef Drv = new(
        "mock_usb_fn_drv", "test,usb-fn", "<mock_usb.h>", "MOCK_USB_FN", Fam);

    public string Name => name;
    public IDeviceNode? Parent => parent;
    public FamilyRef Family => Fam;
    public DriverRef Driver => Drv;
    public SourceRef Source => new("board.cs", name);
    public InitLevel Level => InitLevel.External;
    public IEnumerable<ResourceUse> Resources => [];
    public CValue HwConfig => CNull.Value;
    public CValue FamilyConfig => CNull.Value;
    public IEnumerable<StorageRequest> Storage => [];
    public void Validate(ValidationContext ctx) { }

    public UsbFunctionKind FunctionKind => kind;
    public string InterfaceName => interfaceName;
    public byte? ManualIntInEp => manualIntIn;
    public byte? ManualBulkInEp => manualBulkIn;
    public byte? ManualBulkOutEp => manualBulkOut;
    public CompiledUsbFunctionAllocation? CompiledAllocation => compiled;

    public abstract IUsbFunctionNode WithCompiledAllocation(IUsbDeviceNode compiledParent, CompiledUsbFunctionAllocation allocation);
}

sealed class MockUsbSerialNode(
    string name,
    IDeviceNode parent,
    string interfaceName,
    byte? manualIntInEp = null,
    byte? manualBulkInEp = null,
    byte? manualBulkOutEp = null,
    CompiledUsbFunctionAllocation? compiled = null)
    : MockUsbFuncNodeBase(name, parent, UsbFunctionKind.CdcAcm, interfaceName, manualIntInEp, manualBulkInEp, manualBulkOutEp, compiled)
{
    public override IUsbFunctionNode WithCompiledAllocation(IUsbDeviceNode compiledParent, CompiledUsbFunctionAllocation allocation) =>
        new MockUsbSerialNode(Name, compiledParent, InterfaceName, ManualIntInEp, ManualBulkInEp, ManualBulkOutEp, allocation);
}

sealed class MockUsbBulkNode(
    string name,
    IDeviceNode parent,
    string interfaceName,
    string? winUsbGuid,
    byte? manualBulkInEp = null,
    byte? manualBulkOutEp = null,
    CompiledUsbFunctionAllocation? compiled = null)
    : MockUsbFuncNodeBase(name, parent, UsbFunctionKind.VendorBulk, interfaceName, null, manualBulkInEp, manualBulkOutEp, compiled),
      IUsbBulkFunctionNode
{
    public string? WinUsbInterfaceGuid => winUsbGuid;

    public override IUsbFunctionNode WithCompiledAllocation(IUsbDeviceNode compiledParent, CompiledUsbFunctionAllocation allocation) =>
        new MockUsbBulkNode(Name, compiledParent, InterfaceName, WinUsbInterfaceGuid, ManualBulkInEp, ManualBulkOutEp, allocation);
}

sealed class MockUsbNetNode(
    string name,
    IDeviceNode parent,
    string interfaceName,
    string macAddress,
    byte? manualIntInEp = null,
    byte? manualBulkInEp = null,
    byte? manualBulkOutEp = null,
    CompiledUsbFunctionAllocation? compiled = null)
    : MockUsbFuncNodeBase(name, parent, UsbFunctionKind.CdcNcm, interfaceName, manualIntInEp, manualBulkInEp, manualBulkOutEp, compiled),
      IUsbNetFunctionNode
{
    public string MacAddress => macAddress;
    public ushort MaxSegmentSize => 1514;

    public override IUsbFunctionNode WithCompiledAllocation(IUsbDeviceNode compiledParent, CompiledUsbFunctionAllocation allocation) =>
        new MockUsbNetNode(Name, compiledParent, InterfaceName, MacAddress, ManualIntInEp, ManualBulkInEp, ManualBulkOutEp, allocation);
}

sealed class MockUsbMscNode(
    string name,
    IDeviceNode parent,
    string interfaceName,
    byte? manualBulkInEp = null,
    byte? manualBulkOutEp = null,
    CompiledUsbFunctionAllocation? compiled = null)
    : MockUsbFuncNodeBase(name, parent, UsbFunctionKind.MscBot, interfaceName, null, manualBulkInEp, manualBulkOutEp, compiled)
{
    public override IUsbFunctionNode WithCompiledAllocation(IUsbDeviceNode compiledParent, CompiledUsbFunctionAllocation allocation) =>
        new MockUsbMscNode(Name, compiledParent, InterfaceName, ManualBulkInEp, ManualBulkOutEp, allocation);
}

sealed record TestRealUsbDevNode : UsbDevNodeBase
{
    public static readonly DriverRef TestUsbDrv = new(
        "test_usb_dev_driver", "test,usb-dev", "<test_usb_dev.h>", "TEST_USB_DEV", UsbDevFamily.Ref,
        ConfigSchema: new CStruct(new CType("test_usb_dev_driver_config_t", "<test_usb_dev.h>"),
        [
            new CField("instance_base", new CInt(0x40040000u, CIntKind.UIntPtr))
        ]),
        SupportsPoll: false,
        SupportsIrq: true,
        SupportsDma: true,
        SupportedMasterMask: 1UL << 3);

    private readonly IChip chip;
    private readonly UsbPhyKind phyKind;
    private readonly TransportMode transport;
    private readonly uint? txMasterOverride;
    private readonly uint? rxMasterOverride;

    [System.Diagnostics.CodeAnalysis.SetsRequiredMembers]
    public TestRealUsbDevNode(
        string name,
        IChip chip,
        UsbPhyKind phy,
        TransportMode transport,
        UsbDeviceIdentity identity,
        CompiledUsbTopology? compiled = null,
        uint? txMasterOverride = null,
        uint? rxMasterOverride = null)
        : base(name)
    {
        this.chip = chip;
        this.phyKind = phy;
        this.transport = transport;
        this.txMasterOverride = txMasterOverride;
        this.rxMasterOverride = rxMasterOverride;
        Identity = identity;
        CompiledTopology = compiled;
    }

    public override DriverRef Driver => TestUsbDrv;
    public override UsbPhyKind PhyKind => phyKind;
    public override TransportMode Transport => transport;
    public override byte MaxDeviceEndpoints => 9;
    protected override IChip? Chip => chip;
    protected override uint? TxDmaMasterId => txMasterOverride ?? (Transport == TransportMode.Dma ? 3u : null);
    protected override uint? RxDmaMasterId => rxMasterOverride ?? (Transport == TransportMode.Dma ? 3u : null);
    public override IEnumerable<ResourceUse> Resources => [new ResourceUse(chip.Providers[0], CNull.Value, [])];
    public override CValue HwConfig => new CStruct(TestUsbDrv.ConfigType,
    [
        new CField("instance_base", new CInt(0x40040000u, CIntKind.UIntPtr))
    ]);

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed class TestNoneFamilyUsbBulkChild(
    string name,
    IDeviceNode parent,
    string interfaceName,
    string? winUsbGuid,
    CompiledUsbFunctionAllocation? compiled = null) : IUsbBulkFunctionNode, IBindableDeviceNode
{
    private static readonly DriverRef Drv = new(
        "test_usb_child_drv", "test,usb-child", "<test_usb_dev.h>", "TEST_USB_CHILD", UartFamily.Ref);

    private static readonly CValue CleanUartFamCfg = new CStruct(
        ((CStruct)UartFamily.Ref.ConfigSchema!).Type,
        ((CStruct)UartFamily.Ref.ConfigSchema!).Fields
            .Select(f => f.Name == "rx_ring" ? new CField(f.Name, CNull.Value) : f)
            .ToArray());

    public string Name => name;
    public IDeviceNode? Parent => parent;
    public FamilyRef Family => UartFamily.Ref;
    public DriverRef Driver => Drv;
    public SourceRef Source => new("board_fs.cs", name);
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
        new TestNoneFamilyUsbBulkChild(Name, compiledParent, InterfaceName, WinUsbInterfaceGuid, allocation);

    public IDeviceNode Bind(NodeBindContext ctx)
    {
        IDeviceNode? resolved = ctx.AssignedParent ?? ctx.ResolveOrNull(parent);
        return resolved is not null && !ReferenceEquals(resolved, parent)
            ? new TestNoneFamilyUsbBulkChild(Name, resolved, InterfaceName, WinUsbInterfaceGuid, compiled)
            : this;
    }
}

sealed class UsbDevFsMainBoard : BoardDefinition
{
    private static readonly StubChip UsbChip = new();
    private static readonly StubClock UsbClock = new();
    private static readonly UsbDeviceIdentity Id = new(0x1209, 0x7230, 0x0100, "ICS", "ICS USB", "ICS-0001");

    public override IChip Chip => UsbChip;
    public override IClockPlan Clock => UsbClock;
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var usb0 = new TestRealUsbDevNode("usb0", UsbChip, UsbPhyKind.EmbeddedFs, TransportMode.Irq, Id);
            return
            [
                usb0,
                new TestNoneFamilyUsbBulkChild("bulk0", usb0, "WinUSB Bulk", "{7B8F4C10-5E21-4A92-9D17-8B3F2201C723}")
            ];
        }
    }
    public override Aliases Aliases => [Alias.Required("usb_main", "usb0")];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080F0000, 16384)
    };
}


sealed class UsbDevHsDerivedBoard : DerivedBoard<UsbDevFsMainBoard>
{
    private static readonly UsbDeviceIdentity Id = new(0x1209, 0x7231, 0x0100, "ICS", "ICS USB HS", "ICS-HS01");

    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var usb0 = new TestRealUsbDevNode("usb0", Chip, UsbPhyKind.ExternalUlpiHs, TransportMode.Irq, Id);
            return
            [
                usb0,
                new TestNoneFamilyUsbBulkChild("bulk0", usb0, "WinUSB Bulk HS", "{7B8F4C10-5E21-4A92-9D17-8B3F2201C723}")
            ];
        }
    }
    public override Aliases Aliases => [Alias.Bind("usb_main", "usb0")];
}

sealed class UsbDevHsDmaDerivedBoard : DerivedBoard<UsbDevFsMainBoard>
{
    private static readonly UsbDeviceIdentity Id = new(0x1209, 0x7232, 0x0100, "ICS", "ICS USB HS DMA", "ICS-HSDMA");

    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var usb0 = new TestRealUsbDevNode("usb0", Chip, UsbPhyKind.ExternalUlpiHs, TransportMode.Dma, Id);
            return
            [
                usb0,
                new TestNoneFamilyUsbBulkChild("bulk0", usb0, "WinUSB Bulk HS DMA", "{7B8F4C10-5E21-4A92-9D17-8B3F2201C723}")
            ];
        }
    }
    public override Aliases Aliases => [Alias.Bind("usb_main", "usb0")];
}

sealed class UsbDevHsDmaMainBoard : BoardDefinition
{
    private static readonly StubChip UsbChip = new();
    private static readonly StubClock UsbClock = new();
    private static readonly UsbDeviceIdentity Id = new(0x1209, 0x7233, 0x0100, "ICS", "ICS USB HS DMA", "ICS-DMA01");

    public override IChip Chip => UsbChip;
    public override IClockPlan Clock => UsbClock;
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var usb0 = new TestRealUsbDevNode("usb0", UsbChip, UsbPhyKind.ExternalUlpiHs, TransportMode.Dma, Id);
            return
            [
                usb0,
                new TestNoneFamilyUsbBulkChild("bulk0", usb0, "WinUSB Bulk DMA", "{7B8F4C10-5E21-4A92-9D17-8B3F2201C723}")
            ];
        }
    }
    public override Aliases Aliases => [Alias.Required("usb_main", "usb0")];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080F0000, 16384)
    };
}


sealed class UsbSerialBulkFsMainBoard : BoardDefinition
{
    private static readonly StubChip UsbChip = new();
    private static readonly StubClock UsbClock = new();
    private static readonly UsbDeviceIdentity Id = new(0x1209, 0x7234, 0x0100, "ICS", "ICS Composite", "ICS-SB01");

    public override IChip Chip => UsbChip;
    public override IClockPlan Clock => UsbClock;
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var usb0 = new TestRealUsbDevNode("usb0", UsbChip, UsbPhyKind.EmbeddedFs, TransportMode.Irq, Id);
            return
            [
                usb0,
                new UsbSerial("usb_cdc0")
                {
                    Parent = usb0,
                    InterfaceName = "ICS Debug VCOM",
                    RxRingBytes = 2048,
                    TxBufBytes = 512,
                    RequireDtr = false
                },
                new UsbBulk("usb_bulk0")
                {
                    Parent = usb0,
                    InterfaceName = "ICS WinUSB Bulk",
                    WinUsbInterfaceGuid = "{7B8F4C10-5E21-4A92-9D17-8B3F2201C723}",
                    RxBufBytes = 2048,
                    TxBufBytes = 2048,
                    ManualBulkInEp = 4,
                    ManualBulkOutEp = 4
                }
            ];
        }
    }
    public override Aliases Aliases =>
    [
        Alias.Required("usb_main", "usb0"),
        Alias.Required("usb_vcom", "usb_cdc0"),
        Alias.Required("usb_pipe", "usb_bulk0")
    ];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080F0000, 16384)
    };
}

sealed class UsbSerialBulkHsDerivedBoard : DerivedBoard<UsbSerialBulkFsMainBoard>
{
    private static readonly UsbDeviceIdentity Id = new(0x1209, 0x7235, 0x0100, "ICS", "ICS Composite HS", "ICS-SBHS");

    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var usb0 = new TestRealUsbDevNode("usb0", Chip, UsbPhyKind.ExternalUlpiHs, TransportMode.Irq, Id);
            return
            [
                usb0,
                new UsbSerial("usb_cdc0")
                {
                    Parent = usb0,
                    InterfaceName = "ICS Debug VCOM HS",
                    RxRingBytes = 2048,
                    TxBufBytes = 512,
                    RequireDtr = true
                },
                new UsbBulk("usb_bulk0")
                {
                    Parent = usb0,
                    InterfaceName = "ICS WinUSB Bulk HS",
                    WinUsbInterfaceGuid = "{7B8F4C10-5E21-4A92-9D17-8B3F2201C723}",
                    RxBufBytes = 2048,
                    TxBufBytes = 2048,
                    ManualBulkInEp = 4,
                    ManualBulkOutEp = 4
                }
            ];
        }
    }
    public override Aliases Aliases =>
    [
        Alias.Bind("usb_main", "usb0"),
        Alias.Bind("usb_vcom", "usb_cdc0"),
        Alias.Bind("usb_pipe", "usb_bulk0")
    ];
}

sealed class BadHsBulkRxAlignBoard : BoardDefinition
{
    private static readonly StubChip UsbChip = new();
    private static readonly StubClock UsbClock = new();
    private static readonly UsbDeviceIdentity Id = new(0x1209, 0x7236, 0x0100, "ICS", "Bad Bulk HS", "ICS-BAD");

    public override IChip Chip => UsbChip;
    public override IClockPlan Clock => UsbClock;
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var usb0 = new TestRealUsbDevNode("usb0", UsbChip, UsbPhyKind.ExternalUlpiHs, TransportMode.Irq, Id);
            return
            [
                usb0,
                new UsbBulk("usb_bulk0")
                {
                    Parent = usb0,
                    InterfaceName = "Bad Align",
                    RxBufBytes = 576,
                    TxBufBytes = 1024
                }
            ];
        }
    }
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080F0000, 16384)
    };
}


sealed class UsbMscFsMainBoard : BoardDefinition
{
    private static readonly StubChip UsbChip = new();
    private static readonly StubClock UsbClock = new();
    private static readonly UsbDeviceIdentity Id = new(0x1209, 0x7237, 0x0100, "ICS", "ICS MSC FS", "ICS-MSC01");

    public override IChip Chip => UsbChip;
    public override IClockPlan Clock => UsbClock;
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var usb0 = new TestRealUsbDevNode("usb0", UsbChip, UsbPhyKind.EmbeddedFs, TransportMode.Irq, Id);
            return
            [
                usb0,
                new UsbMsc("usb_msc0")
                {
                    Parent = usb0,
                    InterfaceName = "ICS Card Reader",
                    VendorStr = "ICS     ",
                    ProductStr = "SD Card Reader  ",
                    RevisionStr = "1.00",
                    IoBufSectors = 8
                }
            ];
        }
    }
    public override Aliases Aliases =>
    [
        Alias.Required("usb_main", "usb0"),
        Alias.Required("usb_reader", "usb_msc0")
    ];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080F0000, 16384)
    };
}

sealed class UsbMscHsDerivedBoard : DerivedBoard<UsbMscFsMainBoard>
{
    private static readonly UsbDeviceIdentity Id = new(0x1209, 0x7238, 0x0100, "ICS", "ICS MSC HS", "ICS-MSCHS");

    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var usb0 = new TestRealUsbDevNode("usb0", Chip, UsbPhyKind.ExternalUlpiHs, TransportMode.Irq, Id);
            return
            [
                usb0,
                new UsbMsc("usb_msc0")
                {
                    Parent = usb0,
                    InterfaceName = "ICS Card Reader HS",
                    VendorStr = "ICS     ",
                    ProductStr = "SD Card Reader  ",
                    RevisionStr = "1.00",
                    IoBufSectors = 8,
                    ManualBulkInEp = 5,
                    ManualBulkOutEp = 5
                }
            ];
        }
    }
    public override Aliases Aliases =>
    [
        Alias.Bind("usb_main", "usb0"),
        Alias.Bind("usb_reader", "usb_msc0")
    ];
}

sealed class BadMscInquiryBoard : BoardDefinition
{
    private static readonly StubChip UsbChip = new();
    private static readonly StubClock UsbClock = new();
    private static readonly UsbDeviceIdentity Id = new(0x1209, 0x7239, 0x0100, "ICS", "Bad MSC", "ICS-BADM");

    public override IChip Chip => UsbChip;
    public override IClockPlan Clock => UsbClock;
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var usb0 = new TestRealUsbDevNode("usb0", UsbChip, UsbPhyKind.EmbeddedFs, TransportMode.Irq, Id);
            return
            [
                usb0,
                new UsbMsc("usb_msc0")
                {
                    Parent = usb0,
                    VendorStr = "TOO_LONG_VENDOR_NAME"
                }
            ];
        }
    }
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080F0000, 16384)
    };
}


sealed class FourInOneFsMainBoard : BoardDefinition
{
    private static readonly StubChip UsbChip = new();
    private static readonly StubClock UsbClock = new();
    private static readonly UsbDeviceIdentity Id = new(0x1209, 0x7230, 0x0100, "ICS Industrial", "ICS H723 Composite Device", "ICS-H723-000000");

    public override IChip Chip => UsbChip;
    public override IClockPlan Clock => UsbClock;
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var usb0 = new TestRealUsbDevNode("usb0", UsbChip, UsbPhyKind.EmbeddedFs, TransportMode.Irq, Id);
            return
            [
                usb0,
                new UsbSerial("usb_cdc0") { Parent = usb0, InterfaceName = "ICS Debug VCOM", RxRingBytes = 2048, TxBufBytes = 512 },
                new UsbBulk("usb_bulk0")
                {
                    Parent = usb0,
                    InterfaceName = "ICS HighSpeed Bulk",
                    WinUsbInterfaceGuid = "{7B8F4C10-5E21-4A92-9D17-8B3F2201C723}",
                    RxBufBytes = 2048,
                    TxBufBytes = 2048
                },
                new UsbNet("usb_net0")
                {
                    Parent = usb0,
                    InterfaceName = "ICS USB Ethernet (NCM)",
                    MacAddress = "02:49:43:53:72:30",
                    NtbInMaxBytes = 2048,
                    NtbOutMaxBytes = 2048,
                    NetifPrefix = "usb"
                },
                new UsbMsc("usb_msc0")
                {
                    Parent = usb0,
                    InterfaceName = "ICS Card Reader",
                    VendorStr = "ICS     ",
                    ProductStr = "SD Card Reader  ",
                    RevisionStr = "1.00",
                    IoBufSectors = 8
                }
            ];
        }
    }
    public override Aliases Aliases =>
    [
        ..Alias.OptionalSelf("usb0", "usb_cdc0", "usb_bulk0", "usb_net0", "usb_msc0")
    ];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080F0000, 16384)
    };
}

sealed class FourInOneHsDerivedBoard : DerivedBoard<FourInOneFsMainBoard>
{
    private static readonly UsbDeviceIdentity Id = new(0x1209, 0x7231, 0x0100, "ICS Industrial", "ICS H723 Composite HS", "ICS-H723-HS0001");

    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var usb0 = new TestRealUsbDevNode("usb0", Chip, UsbPhyKind.ExternalUlpiHs, TransportMode.Irq, Id);
            return
            [
                usb0,
                new UsbSerial("usb_cdc0") { Parent = usb0, InterfaceName = "ICS Debug VCOM HS", RxRingBytes = 2048, TxBufBytes = 512 },
                new UsbBulk("usb_bulk0")
                {
                    Parent = usb0,
                    InterfaceName = "ICS HighSpeed Bulk HS",
                    WinUsbInterfaceGuid = "{7B8F4C10-5E21-4A92-9D17-8B3F2201C723}",
                    RxBufBytes = 2048,
                    TxBufBytes = 2048
                },
                new UsbNet("usb_net0")
                {
                    Parent = usb0,
                    InterfaceName = "ICS USB Ethernet HS",
                    MacAddress = "02:49:43:53:72:31",
                    NtbInMaxBytes = 2048,
                    NtbOutMaxBytes = 2048,
                    NetifPrefix = "usb"
                },
                new UsbMsc("usb_msc0")
                {
                    Parent = usb0,
                    InterfaceName = "ICS Card Reader HS",
                    VendorStr = "ICS     ",
                    ProductStr = "SD Card Reader  ",
                    RevisionStr = "1.00",
                    IoBufSectors = 8
                }
            ];
        }
    }
    public override Aliases Aliases =>
    [
        ..Alias.BindSelf("usb0", "usb_cdc0", "usb_bulk0", "usb_net0", "usb_msc0")
    ];
}

sealed class FourInOneNoUsbDerivedBoard : DerivedBoard<FourInOneFsMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices => [];
    public override Aliases Aliases => Aliases.Empty;
}

sealed class BadUsbNetConfigBoard : BoardDefinition
{
    private static readonly StubChip UsbChip = new();
    private static readonly StubClock UsbClock = new();
    private static readonly UsbDeviceIdentity Id = new(0x1209, 0x723A, 0x0100, "ICS", "Bad Net", "ICS-BADN");
    private readonly string netifPrefix;
    private readonly uint ntbInMaxBytes;

    public BadUsbNetConfigBoard(string netifPrefix = "usb", uint ntbInMaxBytes = 2048u)
    {
        this.netifPrefix = netifPrefix;
        this.ntbInMaxBytes = ntbInMaxBytes;
    }

    public override IChip Chip => UsbChip;
    public override IClockPlan Clock => UsbClock;
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var usb0 = new TestRealUsbDevNode("usb0", UsbChip, UsbPhyKind.EmbeddedFs, TransportMode.Irq, Id);
            return
            [
                usb0,
                new UsbNet("usb_net0")
                {
                    Parent = usb0,
                    MacAddress = "02:49:43:53:72:30",
                    NtbInMaxBytes = ntbInMaxBytes,
                    NtbOutMaxBytes = 2048u,
                    NetifPrefix = netifPrefix
                }
            ];
        }
    }
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080F0000, 16384)
    };
}


sealed class SyntheticCacheLineChip(string name, uint cacheLineBytes) : IChip
{
    public string Name => name;
    public string Architecture => "arm";
    public IReadOnlyDictionary<string, string> Identity { get; } = new Dictionary<string, string>
    {
        ["flash_base"] = "0x08000000",
        ["flash_bytes"] = "1048576",
        ["ram_base"] = "0x24000000",
        ["ram_bytes"] = "327680"
    };
    public IReadOnlyList<MemoryWindow> MemoryWindows { get; } =
    [
        new MemoryWindow(
            "MAIN_RAM", 0x24000000UL, 0x24000000UL, 327680UL, 0xFFUL,
            MemoryAccess.ReadWrite,
            cacheLineBytes > 0u ? CachePolicy.WriteBack : CachePolicy.None,
            cacheLineBytes)
    ];
    public IReadOnlyList<IProviderNode> Providers { get; } = [new StubProv()];
}

sealed record SyntheticAdcStreamNode : AdcStreamNodeBase
{
    private static readonly DriverRef SynthAdcStreamDrv = new(
        "synth_adc_stream_driver", "synth,adc-stream", "<synth_adc_stream.h>", "SYNTH_ADC_STREAM",
        AdcStreamFamily.Ref,
        ConfigSchema: new CStruct(new CType("synth_adc_stream_driver_config_t", "<synth_adc_stream.h>"),
        [
            new CField("ring_buf", new CRefStorage(new StorageRequest("proto_ring", 1024u, ChipCacheGeometry.MinDmaAlignBytes))),
            new CField("ring_bytes", new CInt(1024u, CIntKind.U32))
        ]),
        SupportsPoll: false, SupportsIrq: false, SupportsDma: true);

    private readonly IChip chip;

    [System.Diagnostics.CodeAnalysis.SetsRequiredMembers]
    public SyntheticAdcStreamNode(string name, IChip chip, uint ringFrames)
        : base(name, new SourceRef("board_64b.cs", name))
    {
        this.chip = chip;
        RingFrames = ringFrames;
    }

    public override DriverRef Driver => SynthAdcStreamDrv;
    public override byte DmaMasterId => 1;
    public override byte ResolutionBits => 16;
    public override byte ChannelCount => 1;
    public override AdcInputMode InputMode => AdcInputMode.SingleEnded;
    public override uint FullScaleCode => 65535u;
    public override uint VrefUv => 3_300_000u;
    public override uint ActualSampleHz => 20_000u;
    protected override IChip Chip => chip;
    public override IEnumerable<ResourceUse> Resources => [new ResourceUse(chip.Providers[0], CNull.Value, [])];
    public override CValue HwConfig => new CStruct(SynthAdcStreamDrv.ConfigType,
    [
        new CField("ring_buf", new CRefStorage(RingStorage!)),
        new CField("ring_bytes", new CInt(EffectiveRingBytes, CIntKind.U32))
    ]);

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed class Synthetic64BPortabilityBoard(IChip chip, uint adcRingFrames) : BoardDefinition
{
    private static readonly StubClock Clk = new();
    private static readonly UsbDeviceIdentity Id = new(0x1209, 0x7264, 0x0100, "ICS", "64B Test", "ICS-64B");

    public override string Name => "synth-" + chip.Name.ToLowerInvariant();
    public override IChip Chip => chip;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var usb0 = new TestRealUsbDevNode("usb0", chip, UsbPhyKind.EmbeddedFs, TransportMode.Dma, Id);
            return
            [
                usb0,
                new UsbSerial("usb_cdc0") { Parent = usb0 },
                new UsbBulk("usb_bulk0") { Parent = usb0 },
                new UsbNet("usb_net0") { Parent = usb0 },
                new UsbMsc("usb_msc0") { Parent = usb0 },
                new SyntheticAdcStreamNode("adc_s0", chip, adcRingFrames)
            ];
        }
    }
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080F0000, 16384)
    };
}

sealed class SyntheticExternalTouchNode(string name, string compatible = "focaltech,ft5446u") : IDeviceNode
{
    public string Name => name;
    public DriverRef Driver { get; } = new(
        "ft5446u_driver", compatible, "<ft5446u.h>", "EXT_FT5446U",
        NoneFamily.Ref,
        ConfigSchema: new CStruct(new CType("ft5446u_cfg_t", "<ft5446u.h>"), []),
        SupportsPoll: true, SupportsIrq: true, SupportsDma: false);
    public FamilyRef Family => NoneFamily.Ref;
    public bool SupportsAlias => true;
    public InitLevel Level => InitLevel.External;
    public IDeviceNode? Parent => null;
    public IEnumerable<ResourceUse> Resources => [];
    public IEnumerable<StorageRequest> Storage => [];
    public CValue HwConfig => new CStruct(Driver.ConfigType, []);
    public CValue FamilyConfig => CNull.Value;
    public SourceRef Source => new("board_usb_console.cs", name);
    public void Validate(ValidationContext ctx) { }
}

sealed class SyntheticInternalSubNode(string name) : IDeviceNode
{
    public string Name => name;
    public DriverRef Driver { get; } = new(
        "internal_phy_driver", "vendor,internal-phy", "<internal_phy.h>", "INT_PHY",
        NoneFamily.Ref,
        ConfigSchema: new CStruct(new CType("internal_phy_cfg_t", "<internal_phy.h>"), []),
        SupportsPoll: true, SupportsIrq: false, SupportsDma: false);
    public FamilyRef Family => NoneFamily.Ref;
    public InitLevel Level => InitLevel.SocInfra;
    public IDeviceNode? Parent => null;
    public IEnumerable<ResourceUse> Resources => [];
    public IEnumerable<StorageRequest> Storage => [];
    public CValue HwConfig => new CStruct(Driver.ConfigType, []);
    public CValue FamilyConfig => CNull.Value;
    public SourceRef Source => new("board_bad_sub_alias.cs", name);
    public void Validate(ValidationContext ctx) { }
}

class UsbConsoleAndExternalAliasBoard : BoardDefinition
{
    private static readonly StubChip UsbChip = new();
    private static readonly StubClock UsbClock = new();
    private static readonly UsbDeviceIdentity Id = new(0x1209, 0x72C0, 0x0100, "ICS", "USB Console", "ICS-CON0");

    public override string Name => "synth-usb-console";
    public override IChip Chip => UsbChip;
    public override IClockPlan Clock => UsbClock;
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var usb0 = new TestRealUsbDevNode("usb0", UsbChip, UsbPhyKind.EmbeddedFs, TransportMode.Irq, Id);
            return
            [
                usb0,
                new UsbSerial("usb_cdc0") { Parent = usb0 },
                new SyntheticExternalTouchNode("ft5446u0"),
                new SyntheticExternalTouchNode("ft5446u1"),
                new SyntheticInternalSubNode("internal_sub0")
            ];
        }
    }
    public override Chosen Chosen => new() { Console = "usb_cdc0" };
    public override Aliases Aliases =>
    [
        Alias.Required("touch0", "ft5446u0"),
        Alias.Optional("touch_opt", "ft5446u1")
    ];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080F0000, 16384)
    };
}

sealed class UsbConsoleNoOptTouchDerivedBoard : DerivedBoard<UsbConsoleAndExternalAliasBoard>
{
    private static readonly UsbDeviceIdentity Id = new(0x1209, 0x72C0, 0x0100, "ICS", "USB Console B", "ICS-CONB");

    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var usb0 = new TestRealUsbDevNode("usb0", Chip, UsbPhyKind.EmbeddedFs, TransportMode.Irq, Id);
            return
            [
                usb0,
                new UsbSerial("usb_cdc0") { Parent = usb0 },
                new SyntheticExternalTouchNode("ft5446u0")
            ];
        }
    }
    public override Chosen Chosen => new() { Console = "usb_cdc0" };
    public override Aliases Aliases =>
    [
        Alias.Bind("touch0", "ft5446u0")
    ];
}

sealed class UsbConsoleWrongCompatTouchDerivedBoard : DerivedBoard<UsbConsoleAndExternalAliasBoard>
{
    private static readonly UsbDeviceIdentity Id = new(0x1209, 0x72C0, 0x0100, "ICS", "USB Console Bad", "ICS-CONX");

    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var usb0 = new TestRealUsbDevNode("usb0", Chip, UsbPhyKind.EmbeddedFs, TransportMode.Irq, Id);
            return
            [
                usb0,
                new UsbSerial("usb_cdc0") { Parent = usb0 },
                new SyntheticExternalTouchNode("gt911_0", compatible: "goodix,gt911")
            ];
        }
    }
    public override Chosen Chosen => new() { Console = "usb_cdc0" };
    public override Aliases Aliases =>
    [
        Alias.Bind("touch0", "gt911_0")
    ];
}

sealed class BadInternalSubAliasBoard : BoardDefinition
{
    private static readonly StubChip UsbChip = new();
    private static readonly StubClock UsbClock = new();

    public override IChip Chip => UsbChip;
    public override IClockPlan Clock => UsbClock;
    public override IEnumerable<IDeviceNode> Devices => [new SyntheticInternalSubNode("internal_sub0")];
    public override Aliases Aliases => [Alias.Required("bad_sub", "internal_sub0")];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080F0000, 16384) };
}

sealed class BadOrphanNoneOptionalAliasBoard : BoardDefinition
{
    private static readonly StubChip UsbChip = new();
    private static readonly StubClock UsbClock = new();

    public override IChip Chip => UsbChip;
    public override IClockPlan Clock => UsbClock;
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080F0000, 16384),
        OptionalAliases = [("bad_opt", NoneFamily.Ref)]
    };
}

sealed class BadBulkConsoleBoard : BoardDefinition
{
    private static readonly StubChip UsbChip = new();
    private static readonly StubClock UsbClock = new();
    private static readonly UsbDeviceIdentity Id = new(0x1209, 0x72C1, 0x0100, "ICS", "Bad Console", "ICS-BCON");

    public override IChip Chip => UsbChip;
    public override IClockPlan Clock => UsbClock;
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var usb0 = new TestRealUsbDevNode("usb0", UsbChip, UsbPhyKind.EmbeddedFs, TransportMode.Irq, Id);
            return
            [
                usb0,
                new UsbBulk("usb_bulk0") { Parent = usb0 }
            ];
        }
    }
    public override Chosen Chosen => new() { Console = "usb_bulk0" };
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080F0000, 16384) };
}

sealed class BadUsbDmaDomainBoard : BoardDefinition
{
    private static readonly StubChip UsbChip = new();
    private static readonly StubClock UsbClock = new();
    private static readonly UsbDeviceIdentity Id = new(0x1209, 0x72E2, 0x0100, "ICS", "Bad USB Domain", "ICS-BDOM");

    public override IChip Chip => UsbChip;
    public override IClockPlan Clock => UsbClock;
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var usb0 = new TestRealUsbDevNode("usb0", UsbChip, UsbPhyKind.EmbeddedFs, TransportMode.Dma, Id)
            {
                BufferMemoryDomain = "NO_SUCH_SRAM"
            };
            return
            [
                usb0,
                new UsbSerial("usb_cdc0") { Parent = usb0 }
            ];
        }
    }
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080F0000, 16384) };
}
