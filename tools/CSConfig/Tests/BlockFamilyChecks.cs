#:project ../Config/CSConfig.Config.csproj
#:project ../Hardware/CSConfig.Hardware.csproj
#:project ../Codegen/CSConfig.Codegen.csproj
#:project ../Hosting/CSConfig.Hosting.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:property PublishAot=false
using System.Diagnostics;
using System.Runtime.CompilerServices;
using System.Text;
using System.Text.Json;
using CSConfig.Hardware;
using CSConfig.NuttX;
using CSConfig.NuttX.Families;

string repoRoot = ResolveRepoRoot(args);
string nuttxRoot = Path.Combine(repoRoot, "nuttx");
string? cliDllOverride = ReadArgOption(args, "--cli-dll");
string? roundtripExeOverride = ReadArgOption(args, "--roundtrip-exe");

static void Assert(bool cond, string msg)
{
    if (!cond)
        throw new InvalidOperationException("BlockFamilyChecks failed: " + msg);
}

static void AssertThrows<TException>(Action action, string caseName) where TException : Exception
{
    try
    {
        action();
    }
    catch (TException)
    {
        return;
    }

    throw new InvalidOperationException($"[{caseName}] Expected {typeof(TException).Name}, but call succeeded.");
}

static void ExpectOscfgError(Action action, string expectedCategory, string expectedSubstring, string caseName)
{
    try
    {
        action();
    }
    catch (InvalidDataException ex)
    {
        Assert(ex.Message.Contains(expectedCategory, StringComparison.Ordinal),
            $"[{caseName}] Expected category '{expectedCategory}', got:\n{ex.Message}");
        Assert(ex.Message.Contains(expectedSubstring, StringComparison.OrdinalIgnoreCase),
            $"[{caseName}] Expected message containing '{expectedSubstring}', got:\n{ex.Message}");
        return;
    }

    throw new InvalidOperationException($"[{caseName}] Expected InvalidDataException ({expectedCategory}), but validation succeeded.");
}

// ============================================================================
// 1. Single-Source Family Registry (SSOT) & [ARCH-B2-3] Contract Parity
// ============================================================================
{
    string[] expectedPackages =
    [
        "gpio", "pwm",
        "uart", "spi", "i2c", "can", "adc", "adc_stream", "eth", "rtc",
        "mtd", "block", "usb_dev",
        "display", "usb_serial", "usb_bulk", "usb_msc", "usb_net", "gfx2d", "jpeg", "input",
        "dac", "timer", "crc", "rng", "wdt"
    ];
    Assert(NuttXFamilyRegistry.All.Select(p => p.Family.Name).SequenceEqual(expectedPackages, StringComparer.Ordinal),
        "NuttXFamilyRegistry.All must contain exact teardown-ordered packages [gpio, pwm, uart, spi, i2c, can, adc, adc_stream, eth, rtc, mtd, block, usb_dev, display, usb_serial, usb_bulk, usb_msc, usb_net, gfx2d, jpeg, input, dac, timer, crc, rng, wdt].");

    foreach (var (key, macro) in new (string, string)[]
    {
        ("none", "OS_FAMILY_NONE"),
        ("uart", "OS_FAMILY_UART"),
        ("spi", "OS_FAMILY_SPI"),
        ("i2c", "OS_FAMILY_I2C"),
        ("mtd", "OS_FAMILY_MTD"),
        ("block", "OS_FAMILY_BLOCK"),
        ("usb_dev", "OS_FAMILY_USB_DEV"),
        ("usb_serial", "OS_FAMILY_USB_SERIAL"),
        ("usb_bulk", "OS_FAMILY_USB_BULK"),
        ("usb_msc", "OS_FAMILY_USB_MSC"),
        ("usb_net", "OS_FAMILY_USB_NET"),
        ("gpio", "OS_FAMILY_GPIO"),
        ("pwm", "OS_FAMILY_PWM"),
        ("adc", "OS_FAMILY_ADC"),
        ("adc_stream", "OS_FAMILY_ADC_STREAM"),
        ("can", "OS_FAMILY_CAN"),
        ("eth", "OS_FAMILY_ETH"),
        ("rtc", "OS_FAMILY_RTC"),
        ("display", "OS_FAMILY_DISPLAY"),
        ("gfx2d", "OS_FAMILY_GFX2D"),
        ("jpeg", "OS_FAMILY_JPEG"),
        ("input", "OS_FAMILY_INPUT"),
        ("dac", "OS_FAMILY_DAC"),
        ("timer", "OS_FAMILY_TIMER"),
        ("crc", "OS_FAMILY_CRC"),
        ("rng", "OS_FAMILY_RNG"),
        ("wdt", "OS_FAMILY_WDT"),
    })
    {
        Assert(NuttXFamilyRegistry.IsSupported(key) &&
               NuttXFamilyRegistry.MapCFamilyEnumMacro(key) == macro,
            $"Registry mapping mismatch for '{key}': expected '{macro}'.");
    }
    Assert(!NuttXFamilyRegistry.IsSupported("unknown_family"), "Unknown family must not be reported supported.");
    Assert(NuttXFamilyRegistry.TryGetPackage(BlockFamily.Ref, out var blkPkg) && ReferenceEquals(blkPkg, BlockFamily.Package),
        "TryGetPackage(BlockFamily.Ref) must return BlockFamily.Package.");

    // [ARCH-B2-3]: 25-bit DLEN 512B-aligned max step = 0x01FFFE00u = 65535u * 512u
    Assert(FakeSdmmcSlotNode.Max25BitSectorAlignedBytes == 0x01FFFE00u &&
           FakeSdmmcSlotNode.Max25BitSectorAlignedBytes == 65535u * 512u &&
           (FakeSdmmcSlotNode.Max25BitSectorAlignedBytes % BlockFamily.SectorBytes) == 0u,
        "[ARCH-B2-3] Max25BitSectorAlignedBytes must equal 0x01FFFE00u (65535u * 512u).");

    // IExtraConfigNode & inherited IDmaTransportNode on SdmmcSlotNodeBase ([D-9] / [ARCH-B3-2] / [ARCH-B3-3])
    var dmaSlot = new FakeSdmmcSlotNode("sd_dma", FakeBlockChip.Instance, transport: TransportMode.Dma);
    var irqSlot = new FakeSdmmcSlotNode("sd_irq", FakeBlockChip.Instance, transport: TransportMode.Irq);
    Assert(((IExtraConfigNode)dmaSlot).ExtraConfigSymbols.SequenceEqual(["OS_SDMMC", "OS_DMA"], StringComparer.Ordinal) &&
           ((IDmaTransportNode)dmaSlot).UsesDmaTransport,
        "FakeSdmmcSlotNode(Dma) must expose [OS_SDMMC, OS_DMA] and UsesDmaTransport=true.");
    Assert(((IExtraConfigNode)irqSlot).ExtraConfigSymbols.SequenceEqual(["OS_SDMMC"], StringComparer.Ordinal) &&
           !((IDmaTransportNode)irqSlot).UsesDmaTransport,
        "FakeSdmmcSlotNode(Irq) must expose [OS_SDMMC] and UsesDmaTransport=false.");
    // D7 & D8: 128-byte D-cache-line BlockFamily bounce pool alignment & DeviceCount/StoragePool base consistency
    {
        var chip128 = Fake128BCacheBlockChip.Instance;
        var sd128 = new FakeSdmmcSlotNode("sd128", chip128, transport: TransportMode.Dma, bounceSectors: 8u);
        Assert(sd128.EffectiveCacheLineBytes == 128u &&
               sd128.Storage.Single().Align == 128u,
            $"128B D-cache BlockNodeBase must resolve EffectiveCacheLineBytes=128 and Storage.Align=128 (got {sd128.EffectiveCacheLineBytes}, {sd128.Storage.Single().Align}).");

        var cap128 = new Dictionary<string, uint> { [BlockFamily.DevicesBudgetKey] = 1u, [BlockFamily.BounceBytesBudgetKey] = 4096u };
        var pools128 = BlockFamily.Package.BuildStoragePools(cap128, [sd128], cacheLineBytes: 128u);
        Assert(pools128.Count == 2 &&
               pools128[1].Symbol == "g_os_block_bounce_pool" &&
               pools128[1].Align == 128u,
            $"128B D-cache BlockFamily.BuildStoragePools must emit Align==128u (got {pools128[1].Align}).");

        var profile128 = HardwareProfile.From(new SingleDeviceTestBoard(chip128, sd128));
        string fw128 = TypedFirmwareEmitter.Emit(profile128, 1024u);
        Assert(fw128.Contains("_Alignas(128u) static uint8_t g_os_block_bounce_pool[4096u];", StringComparison.Ordinal),
            $"128B D-cache firmware must emit _Alignas(128u) g_os_block_bounce_pool[4096u]:\n{fw128}");

        // D8: Verify every package in NuttXFamilyRegistry.All derives cleanly from the two shared bases
        int deviceOnlyCount = 0;
        int storagePoolCount = 0;
        foreach (var pkg in NuttXFamilyRegistry.All)
        {
            Assert(pkg is DeviceCountFamilyPackageBase,
                $"Package '{pkg.Family.Name}' must derive from DeviceCountFamilyPackageBase.");
            if (pkg is StoragePoolFamilyPackageBase)
                storagePoolCount++;
            else
                deviceOnlyCount++;

            Assert(pkg.BuildStoragePools(new Dictionary<string, uint> { ["devices"] = 0u }, []).Count == 0,
                $"Package '{pkg.Family.Name}' must emit 0 pools when devices == 0.");
            var oneDevPools = pkg.BuildStoragePools(new Dictionary<string, uint> { ["devices"] = 1u }, []);
            Assert(oneDevPools.Count == 1 &&
                   oneDevPools[0].IsDevicePool &&
                   oneDevPools[0].Symbol == $"g_os_{pkg.Family.Name}_devs" &&
                   oneDevPools[0].FamilyName == pkg.Family.Name &&
                   oneDevPools[0].CFamilyEnumMacro == pkg.CFamilyEnumMacro,
                $"Package '{pkg.Family.Name}' device pool metadata mismatch.");
        }
        Assert(deviceOnlyCount == 15 && storagePoolCount == 11,
            $"Expected 15 device-only and 11 storage-pool family packages, got {deviceOnlyCount} and {storagePoolCount}.");
    }
}

// ============================================================================
// 2. Exhaustive Negative Gate Tests & Boundary Red Probes ([B3-1]..[B3-3])
// ============================================================================
{
    var chip = FakeBlockChip.Instance;

    // 2.1 Invalid C device identifier name (validated by NuttXPlatform)
    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode("0bad-sd", chip))),
        "OSCFG_TOPOLOGY",
        "valid C identifier",
        "BadDeviceName");

    // 2.2 MaxHz == 0
    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode("sd0", chip, maxHz: 0u))),
        "OSCFG_CLOCK_CONFLICT",
        "MaxHz must be greater than 0",
        "MaxHz==0");

    // 2.3 BounceSectors == 1, 129, and huge 10_000_000 in DMA mode (must be 0 or 2..128, zero OverflowException)
    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode("sd0", chip, transport: TransportMode.Dma, bounceSectors: 1u))),
        "OSCFG_DMA_DOMAIN",
        "BounceSectors (1)",
        "BounceSectors==1");

    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode("sd0", chip, transport: TransportMode.Dma, bounceSectors: 129u))),
        "OSCFG_DMA_DOMAIN",
        "BounceSectors (129)",
        "BounceSectors>128");

    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode("sd0", chip, transport: TransportMode.Dma, bounceSectors: 10_000_000u))),
        "OSCFG_DMA_DOMAIN",
        "BounceSectors (10000000)",
        "BounceSectors-Huge10M");

    // 2.4 Non-zero BounceSectors in Poll & Irq modes
    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode("sd0", chip, transport: TransportMode.Poll, bounceSectors: 8u))),
        "OSCFG_DMA_DOMAIN",
        "BounceSectors=0",
        "Poll-NonZero-BounceSectors");

    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode("sd0", chip, transport: TransportMode.Irq, bounceSectors: 4u))),
        "OSCFG_DMA_DOMAIN",
        "BounceSectors=0",
        "Irq-NonZero-BounceSectors");

    // 2.5 VfsPath (via Chosen.Policies = [PosixVfs.Block(...)]) aligned with block.c:is_valid_vfs_path + NuttX per-inode segment ceiling ([ARCH-B3-4] & [B3-2].1):
    //     - Positive: "/dev/sd0", "/dev/storage/sd0", sibling "/dev/storage/sd0" + "/dev/storage/sd1", and 31-char segment
    {
        var nestedSiblingsOk = HardwareProfile.From(new MultiDeviceTestBoard(chip,
        [
            new FakeSdmmcSlotNode("sd0", chip, instanceId: 1u),
            new FakeSdmmcSlotNode("sd1", chip, instanceId: 2u)
        ],
        chosen: new() { Policies = [PosixVfs.Block("sd0", "/dev/storage/sd0"), PosixVfs.Block("sd1", "/dev/storage/sd1")] }));
        nestedSiblingsOk.Validate();

        string seg31 = new string('a', 31);
        var seg31Ok = HardwareProfile.From(new SingleDeviceTestBoard(
            chip,
            new FakeSdmmcSlotNode("sd0", chip),
            chosen: new() { Policies = [PosixVfs.Block("sd0", $"/dev/storage/{seg31}")] }));
        seg31Ok.Validate();
    }

    // 2.6 VfsPath format & reserved namespace rejections
    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode("sd0", chip), chosen: new() { Policies = [PosixVfs.Block("sd0", "sd0")] })),
        "OSCFG_TOPOLOGY",
        "must start with '/dev/'",
        "VfsPath-NoDevPrefix");

    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode("sd0", chip), chosen: new() { Policies = [PosixVfs.Block("sd0", "/dev/")] })),
        "OSCFG_TOPOLOGY",
        "non-empty path",
        "VfsPath-EmptySuffix");

    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode("sd0", chip), chosen: new() { Policies = [PosixVfs.Block("sd0", "/dev/typed")] })),
        "OSCFG_TOPOLOGY",
        "/dev/typed",
        "VfsPath-ReservedTypedRoot");
    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode("sd0", chip), chosen: new() { Policies = [PosixVfs.Block("sd0", "/dev/typed/sd0")] })),
        "OSCFG_TOPOLOGY",
        "/dev/typed",
        "VfsPath-ReservedTypedSubpath");

    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode("sd0", chip), chosen: new() { Policies = [PosixVfs.Block("sd0", "/dev/a//b")] })),
        "OSCFG_TOPOLOGY",
        "empty '//'",
        "VfsPath-DoubleSlash");
    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode("sd0", chip), chosen: new() { Policies = [PosixVfs.Block("sd0", "/dev//sd0")] })),
        "OSCFG_TOPOLOGY",
        "empty '//'",
        "VfsPath-LeadingDoubleSlash");
    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode("sd0", chip), chosen: new() { Policies = [PosixVfs.Block("sd0", "/dev/sd0/")] })),
        "OSCFG_TOPOLOGY",
        "end with '/'",
        "VfsPath-TrailingSlash");

    foreach (string badTraversal in new[] { "/dev/.", "/dev/..", "/dev/a/..", "/dev/./sd0" })
    {
        ExpectOscfgError(
            () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode("sd0", chip), chosen: new() { Policies = [PosixVfs.Block("sd0", badTraversal)] })),
            "OSCFG_TOPOLOGY",
            "'.' or '..'",
            $"VfsPath-Traversal({badTraversal})");
    }

    {
        string seg32 = new string('a', 32);
        ExpectOscfgError(
            () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode("sd0", chip), chosen: new() { Policies = [PosixVfs.Block("sd0", "/dev/" + seg32)] })),
            "OSCFG_TOPOLOGY",
            "component limit",
            "VfsPath-SegmentLength32");
        ExpectOscfgError(
            () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode("sd0", chip), chosen: new() { Policies = [PosixVfs.Block("sd0", "/dev/storage/" + seg32)] })),
            "OSCFG_TOPOLOGY",
            "component limit",
            "VfsPath-NestedSegmentLength32");
    }

    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode("sd0", chip), chosen: new() { Policies = [PosixVfs.Block("sd0", "/dev/sd$0")] })),
        "OSCFG_TOPOLOGY",
        "invalid character",
        "VfsPath-InvalidChars");
    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode("sd0", chip), chosen: new() { Policies = [PosixVfs.Block("sd0", "/dev/sd\x01")] })),
        "OSCFG_TOPOLOGY",
        "invalid character",
        "VfsPath-ControlChar");

    // 2.7 Exact duplicate VfsPath AND [B3-2].1 parent-child directory/block prefix collisions (both orders!)
    ExpectOscfgError(
        () => HardwareProfile.From(new MultiDeviceTestBoard(chip,
        [
            new FakeSdmmcSlotNode("sd0", chip, instanceId: 1u),
            new FakeSdmmcSlotNode("sd1", chip, instanceId: 2u)
        ],
        chosen: new() { Policies = [PosixVfs.Block("sd0", "/dev/sd0"), PosixVfs.Block("sd1", "/dev/sd0")] })),
        "OSCFG_TOPOLOGY",
        "/dev/sd0",
        "VfsPath-DuplicateAcrossDevices");

    ExpectOscfgError(
        () => HardwareProfile.From(new MultiDeviceTestBoard(chip,
        [
            new FakeSdmmcSlotNode("sd0", chip, instanceId: 1u),
            new FakeSdmmcSlotNode("sd1", chip, instanceId: 2u)
        ],
        chosen: new() { Policies = [PosixVfs.Block("sd0", "/dev/sd0"), PosixVfs.Block("sd1", "/dev/sd0/part0")] })),
        "OSCFG_TOPOLOGY",
        "vfs-inode-kind",
        "VfsPath-PrefixCollision-ParentBeforeChild");

    ExpectOscfgError(
        () => HardwareProfile.From(new MultiDeviceTestBoard(chip,
        [
            new FakeSdmmcSlotNode("sd0", chip, instanceId: 1u),
            new FakeSdmmcSlotNode("sd1", chip, instanceId: 2u)
        ],
        chosen: new() { Policies = [PosixVfs.Block("sd0", "/dev/sd0/part0"), PosixVfs.Block("sd1", "/dev/sd0")] })),
        "OSCFG_TOPOLOGY",
        "vfs-inode-kind",
        "VfsPath-PrefixCollision-ChildBeforeParent");

    // 2.8 Enum casts, Driver transport caps, SdOnly+8Bit, and 3.3V frequency ceilings (SdOnly, EmmcOnly, Auto)
    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode("sd0", chip, busWidth: (SdmmcBusWidth)2))),
        "OSCFG_CONFIG_MISSING",
        "SdmmcBusWidth",
        "InvalidEnum-BusWidth");

    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode("sd0", chip, media: (SdmmcMediaPolicy)99))),
        "OSCFG_CONFIG_MISSING",
        "SdmmcMediaPolicy",
        "InvalidEnum-MediaPolicy");

    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode("sd0", chip, transport: (TransportMode)99))),
        "OSCFG_CONFIG_MISSING",
        "TransportMode",
        "InvalidEnum-TransportMode");

    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new NoDmaCapBlockNode("sd0", chip, TransportMode.Dma))),
        "OSCFG_CONFIG_MISSING",
        "SupportsDma=false",
        "DriverUnsupportedTransportDma");

    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode(
            "sd0", chip, busWidth: SdmmcBusWidth.Width8Bit, media: SdmmcMediaPolicy.SdOnly))),
        "OSCFG_TOPOLOGY",
        "SdOnly with 8-bit bus width",
        "SdOnly-Width8Bit");

    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode(
            "sd0", chip, maxHz: 50_000_001u, media: SdmmcMediaPolicy.SdOnly, supports1v8Signaling: false))),
        "OSCFG_CLOCK_CONFLICT",
        "50000000",
        "Sd3v3-Over50MHz");

    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode(
            "emmc0", chip, maxHz: 52_000_001u, busWidth: SdmmcBusWidth.Width8Bit, media: SdmmcMediaPolicy.EmmcOnly, supports1v8Signaling: false))),
        "OSCFG_CLOCK_CONFLICT",
        "52000000",
        "Emmc3v3-Over52MHz");

    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode(
            "auto0", chip, maxHz: 52_000_001u, busWidth: SdmmcBusWidth.Width4Bit, media: SdmmcMediaPolicy.Auto, supports1v8Signaling: false))),
        "OSCFG_CLOCK_CONFLICT",
        "52000000",
        "Auto3v3-Over52MHz");

    {
        var auto52Ok = HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode(
            "auto0", chip, maxHz: 52_000_000u, busWidth: SdmmcBusWidth.Width4Bit, media: SdmmcMediaPolicy.Auto, supports1v8Signaling: false)));
        auto52Ok.Validate();

        var uhs1v8Ok = HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode(
            "sd_uhs", chip, maxHz: 100_000_000u, media: SdmmcMediaPolicy.SdOnly, supports1v8Signaling: true)));
        uhs1v8Ok.Validate();
    }

    // 2.9 DMA master ID, alignment, < 512B MaxStepBytes ([B3-2].3), & non-DMA master binding checks
    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new CustomDmaParamsBlockNode("blk0", chip, TransportMode.Dma, txMaster: null, rxMaster: 7u))),
        "OSCFG_DMA_DOMAIN",
        "requires both TX and RX DMA master IDs",
        "Dma-MissingMasterId");

    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new CustomDmaParamsBlockNode("blk0", chip, TransportMode.Dma, txMaster: 64u, rxMaster: 64u))),
        "OSCFG_DMA_DOMAIN",
        "range 0..63",
        "Dma-MasterId64");

    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new CustomDmaParamsBlockNode("blk0", chip, TransportMode.Dma, txMaster: 3u, rxMaster: 3u))),
        "OSCFG_DMA_DOMAIN",
        "SupportedMasterMask",
        "Dma-UnsupportedMasterMask");

    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new CustomDmaParamsBlockNode("blk0", chip, TransportMode.Dma, txMaster: 7u, rxMaster: 7u, txAlign: 3))),
        "OSCFG_DMA_DOMAIN",
        "power of two",
        "Dma-BadAlignBytes");

    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new CustomDmaParamsBlockNode("blk0", chip, TransportMode.Dma, txMaster: 7u, rxMaster: 7u, txMaxStep: 256u))),
        "OSCFG_DMA_DOMAIN",
        "TX DMA MaxStepBytes (256)",
        "Dma-TxMaxStepUnder512");

    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new CustomDmaParamsBlockNode("blk0", chip, TransportMode.Dma, txMaster: 7u, rxMaster: 7u, rxMaxStep: 511u))),
        "OSCFG_DMA_DOMAIN",
        "RX DMA MaxStepBytes (511)",
        "Dma-RxMaxStepUnder512");

    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new CustomDmaParamsBlockNode("blk0", chip, TransportMode.Irq, txMaster: 7u, rxMaster: null, bounceSectors: 0u))),
        "OSCFG_CONFIG_MISSING",
        "must not bind DMA master IDs",
        "NonDma-BoundMasterId");

    // 2.10 [B3-1].2 Reachability & default .bss ram_base window consistency checks
    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode(
            "sd_bad_dma", chip, idmaMasterId: 15u, transport: TransportMode.Dma))),
        "OSCFG_DMA_DOMAIN",
        "master ID 15",
        "Idma-UnreachableWindow");

    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode(
            "sd_missing_dom", chip, idmaMasterId: 7u, transport: TransportMode.Dma, bounceSectors: 8u, bounceMemoryDomain: "NO_SUCH_RAM"))),
        "OSCFG_DMA_DOMAIN",
        "was not found",
        "Idma-MissingBounceDomain");

    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode(
            "sd_dtcm_bounce", chip, idmaMasterId: 7u, transport: TransportMode.Dma, bounceSectors: 8u, bounceMemoryDomain: "DTCM"))),
        "OSCFG_DMA_DOMAIN",
        "DTCM",
        "Idma-UnreachableBounceDomain");

    // Reachable RW window "SRAM2", but differs from chip's default .bss ram_base ("AXI_SRAM")!
    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(chip, new FakeSdmmcSlotNode(
            "sd_sram2_mismatch", chip, idmaMasterId: 7u, transport: TransportMode.Dma, bounceSectors: 8u, bounceMemoryDomain: "SRAM2"))),
        "OSCFG_DMA_DOMAIN",
        "default .bss RAM window 'AXI_SRAM'",
        "Idma-BounceDomainMismatchesDefaultBss");

    // Unpinned bounce pool on a chip whose ram_base points to a read-only window!
    ExpectOscfgError(
        () => HardwareProfile.From(new SingleDeviceTestBoard(ReadOnlyDefaultRamChip.Instance, new FakeSdmmcSlotNode(
            "sd_ro_ram", ReadOnlyDefaultRamChip.Instance, idmaMasterId: 7u, transport: TransportMode.Dma, bounceSectors: 8u))),
        "OSCFG_DMA_DOMAIN",
        "is not read-write",
        "Idma-DefaultRamNotReadWrite");

    // 2.11 [B3-2].2 & [B3-3].2: Support / Max / MergeCapacity all branches & 64-bit overflow protection
    AssertThrows<ArgumentException>(
        () => BlockFamily.Support(new DriverRef("u_drv", "test,u", "<u.h>", "OS_UART", UartFamily.Ref)),
        "BlockSupport-WrongFamily");
    AssertThrows<ArgumentOutOfRangeException>(
        () => SdmmcSlotNodeBase.Support(FakeSdmmcSlotNode.DriverDef, maxDevices: 0u),
        "SdmmcSupport-ZeroMaxDevices");
    AssertThrows<ArgumentOutOfRangeException>(
        () => SdmmcSlotNodeBase.Support(FakeSdmmcSlotNode.DriverDef, maxDevices: 1u, bounceSectors: 10_000_000u),
        "SdmmcSupport-OverflowBounceSectors");
    AssertThrows<ArgumentOutOfRangeException>(
        () => BlockFamily.Max(bounceSectors: 10_000_000u),
        "BlockMax-OverflowBounceSectors");
    AssertThrows<ArgumentException>(
        () => BlockFamily.Max(bounceBytes: 4096u, bounceSectors: 4u),
        "BlockMax-ConflictingBytesAndSectors");

    // Huge maxDevices: 100_000u via Support must NOT throw System.OverflowException in MergeCapacity!
    {
        var largeSupProfile = HardwareProfile.From(new CustomFirmwareBoard(new FirmwareDecl
        {
            Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
            AlsoSupport = [SdmmcSlotNodeBase.Support(FakeSdmmcSlotNode.DriverDef, maxDevices: 100_000u, transport: TransportMode.Dma)]
        }));
        var largeSupCap = largeSupProfile.GetFamilyCapacity(BlockFamily.Ref);
        Assert(largeSupCap[BlockFamily.DevicesBudgetKey] == 100_000u &&
               largeSupCap[BlockFamily.BounceBytesBudgetKey] == 100_000u * 4096u,
            "maxDevices=100_000u Support must validate without OverflowException.");
    }

    // Huge bounceSectors inside BoardDefinition.Firmware produces structured OSCFG_DMA_DOMAIN (never OverflowException)
    ExpectOscfgError(
        () => HardwareProfile.From(new LazyFirmwareBoard(() => new FirmwareDecl
        {
            Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
            AlsoSupport = [SdmmcSlotNodeBase.Support(FakeSdmmcSlotNode.DriverDef, maxDevices: 1u, bounceSectors: 10_000_000u)]
        })),
        "OSCFG_DMA_DOMAIN",
        "exceeds 32-bit pool limit",
        "Firmware-SupportOverflowStructuredDiag");

    // Raw DriverSupport with MaxDevices=0, mismatched devices budget, non-DMA bounceBytes>0, <1024, unaligned, >128 sectors/dev, unknown key, and 64-bit sum overflow
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomFirmwareBoard(new FirmwareDecl
        {
            Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
            AlsoSupport = [new DriverSupport(FakeSdmmcSlotNode.DriverDef, MaxDevices: 0u, ExtraConfigSymbols: ["OS_SDMMC"], RequestedTransports: [TransportMode.Irq])]
        })),
        "OSCFG_CONFIG_MISSING",
        "MaxDevices",
        "AlsoSupport-RawZeroMaxDevices");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomFirmwareBoard(new FirmwareDecl
        {
            Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
            AlsoSupport = [new DriverSupport(FakeSdmmcSlotNode.DriverDef, MaxDevices: 1u,
                Budgets: new Dictionary<string, uint> { ["devices"] = 2u, ["bounceBytes"] = 4096u },
                ExtraConfigSymbols: ["OS_SDMMC", "OS_DMA"], RequestedTransports: [TransportMode.Dma])]
        })),
        "OSCFG_CONFIG_MISSING",
        "must match MaxDevices",
        "AlsoSupport-MismatchedDevicesBudget");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomFirmwareBoard(new FirmwareDecl
        {
            Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
            AlsoSupport = [SdmmcSlotNodeBase.Support(FakeSdmmcSlotNode.DriverDef, maxDevices: 1u, transport: TransportMode.Poll, bounceSectors: 8u)]
        })),
        "OSCFG_DMA_DOMAIN",
        "must be 0 when DMA transport is not requested",
        "AlsoSupport-PollNonZeroBounce");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomFirmwareBoard(new FirmwareDecl
        {
            Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
            AlsoSupport = [SdmmcSlotNodeBase.Support(FakeSdmmcSlotNode.DriverDef, maxDevices: 1u, transport: TransportMode.Dma, bounceSectors: 1u)]
        })),
        "OSCFG_DMA_DOMAIN",
        ">= 1024 bytes",
        "AlsoSupport-BounceUnder1024");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomFirmwareBoard(new FirmwareDecl
        {
            Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
            AlsoSupport = [new DriverSupport(FakeSdmmcSlotNode.DriverDef, MaxDevices: 1u,
                Budgets: new Dictionary<string, uint> { ["devices"] = 1u, ["bounceBytes"] = 1500u },
                ExtraConfigSymbols: ["OS_SDMMC", "OS_DMA"], RequestedTransports: [TransportMode.Dma])]
        })),
        "OSCFG_DMA_DOMAIN",
        "integer multiple of 512",
        "AlsoSupport-BounceUnaligned");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomFirmwareBoard(new FirmwareDecl
        {
            Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
            AlsoSupport = [SdmmcSlotNodeBase.Support(FakeSdmmcSlotNode.DriverDef, maxDevices: 1u, transport: TransportMode.Dma, bounceSectors: 129u)]
        })),
        "OSCFG_DMA_DOMAIN",
        "exceeds 128 sectors",
        "AlsoSupport-BounceOver128SectorsPerDev");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomFirmwareBoard(new FirmwareDecl
        {
            Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
            AlsoSupport = [new DriverSupport(FakeSdmmcSlotNode.DriverDef, MaxDevices: 1u,
                Budgets: new Dictionary<string, uint> { ["devices"] = 1u, ["bounceBytes"] = 4096u, ["bogus"] = 1u },
                ExtraConfigSymbols: ["OS_SDMMC", "OS_DMA"], RequestedTransports: [TransportMode.Dma])]
        })),
        "OSCFG_CONFIG_MISSING",
        "Unknown Block AlsoSupport budget key 'bogus'",
        "AlsoSupport-UnknownBudgetKey");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomFirmwareBoard(new FirmwareDecl
        {
            Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
            AlsoSupport = [new DriverSupport(FakeSdmmcSlotNode.DriverDef, MaxDevices: 2_000_000u,
                ExtraConfigSymbols: ["OS_SDMMC", "OS_DMA"], RequestedTransports: [TransportMode.Dma])]
        })),
        "OSCFG_DMA_DOMAIN",
        "exceeds 32-bit",
        "AlsoSupport-DefaultBounce64BitOverflow");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomFirmwareBoard(new FirmwareDecl
        {
            Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
            AlsoSupport =
            [
                new DriverSupport(FakeSdmmcSlotNode.DriverDef, MaxDevices: uint.MaxValue, ExtraConfigSymbols: ["OS_SDMMC"], RequestedTransports: [TransportMode.Poll]),
                new DriverSupport(FakeSdmmcSlotNode.DriverDef, MaxDevices: 10u, ExtraConfigSymbols: ["OS_SDMMC"], RequestedTransports: [TransportMode.Poll])
            ]
        })),
        "OSCFG_CONFIG_MISSING",
        "exceeds 32-bit firmware capacity limit",
        "AlsoSupport-DevicesSum64BitOverflow");

    // Firmware.Capacity negative branches (devices < minDevices, bounceBytes < 1024, unaligned, < minBounceBytes, unknown key)
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomFirmwareBoard(
            new FirmwareDecl
            {
                Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
                Capacity = [BlockFamily.Max(devices: 0u)]
            },
            devices: [new FakeSdmmcSlotNode("sd0", chip)])),
        "OSCFG_CONFIG_MISSING",
        "cannot be less than main board",
        "Capacity-DevicesBelowMin");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomFirmwareBoard(new FirmwareDecl
        {
            Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
            Capacity = [BlockFamily.Max(devices: 1u, bounceBytes: 512u)]
        })),
        "OSCFG_DMA_DOMAIN",
        ">= 1024 bytes",
        "Capacity-BounceUnder1024");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomFirmwareBoard(new FirmwareDecl
        {
            Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
            Capacity = [BlockFamily.Max(devices: 1u, bounceBytes: 1537u)]
        })),
        "OSCFG_DMA_DOMAIN",
        "integer multiple of 512",
        "Capacity-BounceUnaligned");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomFirmwareBoard(
            new FirmwareDecl
            {
                Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
                Capacity = [BlockFamily.Max(devices: 1u, bounceBytes: 2048u)]
            },
            devices: [new FakeSdmmcSlotNode("sd0", chip, bounceSectors: 8u)])),
        "OSCFG_CONFIG_MISSING",
        "cannot be less than main board",
        "Capacity-BounceBelowMin");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomFirmwareBoard(new FirmwareDecl
        {
            Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
            Capacity = [new FamilyCapacity(BlockFamily.Ref, new Dictionary<string, uint> { ["badKey"] = 1u })]
        })),
        "OSCFG_CONFIG_MISSING",
        "Unknown Block capacity budget key 'badKey'",
        "Capacity-UnknownKey");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomFirmwareBoard(new FirmwareDecl
        {
            Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
            Capacity = [BlockFamily.Max(devices: 0u, bounceSectors: 8u)]
        })),
        "OSCFG_CONFIG_MISSING",
        "0 block devices",
        "Capacity-OrphanBouncePoolWithZeroDevices");

    Assert(
        BlockFamily.Package.BuildStoragePools(
            new Dictionary<string, uint> { ["devices"] = 0u, ["bounceBytes"] = 4096u },
            []).Count == 0,
        "BuildStoragePools must emit 0 pools when maxDevices == 0.");

    // 2.12 Derived board negative gates (including [B3-1].1 named MemoryDomain storage-slice simulation!)
    ExpectOscfgError(
        () => HardwareProfile.From(
            new EmptyMainBoardForDerived(),
            [(new UnreservedSdmmcDerivedBoard(), "devicetree/derived/unreserved.cs")]),
        "OSCFG_CONFIG_MISSING",
        "Firmware.AlsoSupport",
        "Derived-UnreservedDriver");

    ExpectOscfgError(
        () => HardwareProfile.From(
            new IrqReservedSdmmcMainBoard(),
            [(new DmaDerivedOnIrqMainBoard(), "devicetree/derived/dma_on_irq.cs")]),
        "OSCFG_CONFIG_MISSING",
        "OS_DMA",
        "Derived-MissingOsDma");

    ExpectOscfgError(
        () => HardwareProfile.From(
            new ForgedRawSupportWithoutOsSdmmcMainBoard(),
            [(new DmaDerivedOnForgedRawSupportBoard(), "devicetree/derived/missing_os_sdmmc.cs")]),
        "OSCFG_CONFIG_MISSING",
        "OS_SDMMC",
        "Derived-MissingOsSdmmc");

    ExpectOscfgError(
        () => HardwareProfile.From(
            new SmallBounceReservedSdmmcMainBoard(),
            [(new ExcessBounceDerivedBoard(), "devicetree/derived/excess_bounce.cs")]),
        "OSCFG_CONFIG_MISSING",
        "block bounce byte(s)",
        "Derived-ExceedBounceBytes");

    ExpectOscfgError(
        () => HardwareProfile.From(
            new SmallBounceReservedSdmmcMainBoard(),
            [(new ExcessDevicesDerivedBoard(), "devicetree/derived/excess_devices.cs")]),
        "OSCFG_CONFIG_MISSING",
        "block device(s)",
        "Derived-ExceedDevices");

    // [B3-1].1a: Main board only has unpinned bounce pool, derived board requests BounceMemoryDomain="AXI_SRAM" -> OSCFG_CONFIG_MISSING!
    ExpectOscfgError(
        () => HardwareProfile.From(
            new SmallBounceReservedSdmmcMainBoard(),
            [(new NamedDomainDerivedOnUnpinnedMainBoard(), "devicetree/derived/named_on_unpinned.cs")]),
        "OSCFG_CONFIG_MISSING",
        "memory domain 'AXI_SRAM'",
        "Derived-NamedDomainMissingInMainPools");

    // [B3-1].1b: Main board has 2048B pinned "AXI_SRAM" pool, derived board requests 4096B pinned "AXI_SRAM" -> OSCFG_CONFIG_MISSING!
    ExpectOscfgError(
        () => HardwareProfile.From(
            new SmallPinnedDomainMainBoard(),
            [(new OversizedNamedDomainDerivedBoard(), "devicetree/derived/oversized_named_domain.cs")]),
        "OSCFG_CONFIG_MISSING",
        "memory domain 'AXI_SRAM'",
        "Derived-NamedDomainExceedsMainPinnedPool");

    // [B3-R1c]: align > poolAlign non-zero offset worst-case pad red probe:
    // poolAlign = 32 (FakeBlockChip 32B D-cache), u0 consumes 192B (r = 192 % 32 == 0), u1 requests (bytes = 256, align = 256).
    // Worst-case pad = 256 - 32 = 224B -> total needed = 192 + 224 + 256 = 672B.
    // Pool capacity = 448B (192 + 256) or 640B passes AggregateUsage/CheckSubset, MUST be rejected by ValidateStorageSliceAllocation!
    ExpectOscfgError(
        () => HardwareProfile.From(new HighAlignWorstPadMainBoard(explicitRxCapBytes: null)),
        "OSCFG_CONFIG_MISSING",
        "align=256",
        "MainBoard-HighAlignWorstPad448");

    ExpectOscfgError(
        () => HardwareProfile.From(new HighAlignWorstPadMainBoard(explicitRxCapBytes: 640u)),
        "OSCFG_CONFIG_MISSING",
        "align=256",
        "MainBoard-HighAlignWorstPad640");

    ExpectOscfgError(
        () => HardwareProfile.From(
            new NormalAlign448MainBoard(),
            [(new HighAlignWorstPadDerivedBoard(), "devicetree/derived/high_align_pad.cs")]),
        "OSCFG_CONFIG_MISSING",
        "align=256",
        "DerivedBoard-HighAlignWorstPad448");

    // Tightness proof: 672B (192 + 224 + 256) is exact worst-case bound and succeeds!
    _ = HardwareProfile.From(new HighAlignWorstPadMainBoard(explicitRxCapBytes: 672u));

    // 2.13 [EXP-06], [EXP-07], [EXP-08], [EXP-18] Round-1 Expert Audit Regressions
    {
        // [EXP-18]: Standalone Validate() on UartNodeBase, SpiBusNodeBase, and BlockNodeBase
        // each catches invalid identifier "0bad" with 1 OSCFG_TOPOLOGY error, while
        // HardwareProfile.From / NuttXPlatform.Validate emits ZERO duplicate OSCFG_TOPOLOGY errors!
        var standaloneUartCtx = new ValidationContext();
        new FakeUartDeviceNode("0bad", FakeBlockChip.Instance, instanceId: 1u, rxBytes: 256u).Validate(standaloneUartCtx);
        Assert(standaloneUartCtx.Errors.Count == 1 && standaloneUartCtx.Errors[0].Category == "OSCFG_TOPOLOGY",
            $"Expected 1 standalone OSCFG_TOPOLOGY error on UartNodeBase('0bad'), got {standaloneUartCtx.Errors.Count}.");

        var standaloneSpiCtx = new ValidationContext();
        new FakeSpiBusDeviceNode("0bad", FakeBlockChip.Instance).Validate(standaloneSpiCtx);
        Assert(standaloneSpiCtx.Errors.Count == 1 && standaloneSpiCtx.Errors[0].Category == "OSCFG_TOPOLOGY",
            $"Expected 1 standalone OSCFG_TOPOLOGY error on SpiBusNodeBase('0bad'), got {standaloneSpiCtx.Errors.Count}.");

        var standaloneBlkCtx = new ValidationContext();
        new FakeSdmmcSlotNode("0bad", FakeBlockChip.Instance).Validate(standaloneBlkCtx);
        Assert(standaloneBlkCtx.Errors.Count == 1 && standaloneBlkCtx.Errors[0].Category == "OSCFG_TOPOLOGY",
            $"Expected 1 standalone OSCFG_TOPOLOGY error on BlockNodeBase('0bad'), got {standaloneBlkCtx.Errors.Count}.");

        foreach (IDeviceNode badDev in new IDeviceNode[]
        {
            new FakeUartDeviceNode("0bad", FakeBlockChip.Instance, instanceId: 1u, rxBytes: 256u),
            new FakeSpiBusDeviceNode("0bad", FakeBlockChip.Instance),
            new FakeSdmmcSlotNode("0bad", FakeBlockChip.Instance)
        })
        {
            bool caught = false;
            try
            {
                _ = HardwareProfile.From(new SingleDeviceTestBoard(FakeBlockChip.Instance, badDev));
            }
            catch (InvalidDataException ex)
            {
                caught = true;
                string[] lines = ex.Message.Split(['\r', '\n'], StringSplitOptions.RemoveEmptyEntries);
                int topoCount = lines.Count(l => l.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal));
                Assert(topoCount == 1,
                    $"[EXP-18] Expected exactly 1 OSCFG_TOPOLOGY diagnostic for '{badDev.GetType().Name}', got {topoCount}:\n{ex.Message}");
            }
            Assert(caught, $"Expected HardwareProfile.From to reject invalid device name '0bad' for {badDev.GetType().Name}.");
        }

        // [EXP-08]: BlockFamily.Max(devices: 3) without explicit bounceBytes/bounceSectors:
        //   - Scales bounceBytes by DefaultBounceSectors*512 per extra slot when DMA is used;
        //   - Keeps bounceBytes == 0 when firmware is Poll/Irq-only!
        var dmaScaledProfile = HardwareProfile.From(new CustomFirmwareBoard(
            new FirmwareDecl
            {
                Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
                Capacity = [BlockFamily.Max(devices: 3u)]
            },
            devices: [new FakeSdmmcSlotNode("sd0", FakeBlockChip.Instance, transport: TransportMode.Dma, bounceSectors: 8u)]));
        var dmaScaledCap = dmaScaledProfile.GetFamilyCapacity(BlockFamily.Ref);
        Assert(dmaScaledCap[BlockFamily.DevicesBudgetKey] == 3u &&
               dmaScaledCap[BlockFamily.BounceBytesBudgetKey] == 12_288u,
            $"[EXP-08] Expected DMA-scaled BlockCapacity {{devices:3, bounceBytes:12288}}, got {dmaScaledCap[BlockFamily.BounceBytesBudgetKey]}.");

        var pollUnscaledProfile = HardwareProfile.From(new CustomFirmwareBoard(
            new FirmwareDecl
            {
                Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
                Capacity = [BlockFamily.Max(devices: 3u)]
            },
            devices: [new FakeSdmmcSlotNode("sd0", FakeBlockChip.Instance, transport: TransportMode.Poll)]));
        var pollUnscaledCap = pollUnscaledProfile.GetFamilyCapacity(BlockFamily.Ref);
        Assert(pollUnscaledCap[BlockFamily.DevicesBudgetKey] == 3u &&
               pollUnscaledCap[BlockFamily.BounceBytesBudgetKey] == 0u &&
               !pollUnscaledProfile.RequiresDma,
            $"[EXP-08] Expected Poll-only BlockCapacity {{devices:3, bounceBytes:0}}, got {pollUnscaledCap[BlockFamily.BounceBytesBudgetKey]}.");

        // [EXP-06]:
        //   1) ExternalMemoryWindows on MainBoard enables Tier-2B DMA master 15 validation AND alters fingerprint;
        //   2) DerivedBoard with ExternalMemoryWindows leaves MainBoard fingerprint & typed_firmware.c 100% invariant (I39);
        //   3) Changing MainBoard named-domain pool size (g_os_block_storage 2048B vs 4096B) alters fingerprint!
        var baseNoExtProfile = HardwareProfile.From(new ExtWindowMainTestBoard(includeExtWindow: false, useMaster15: false));
        var mainWithExtProfile = HardwareProfile.From(new ExtWindowMainTestBoard(includeExtWindow: true, useMaster15: true));
        var mainPlusExtDerivedProfile = HardwareProfile.From(
            new ExtWindowMainTestBoard(includeExtWindow: false, useMaster15: false),
            [(new ExtWindowDerivedTestBoard(), "devicetree/derived/ext_win_derived.cs")]);
        Assert(FirmwareFingerprintEmitter.ComputeHex(baseNoExtProfile) != FirmwareFingerprintEmitter.ComputeHex(mainWithExtProfile),
            "[EXP-06] MainBoard.ExternalMemoryWindows change must alter firmware fingerprint.");
        Assert(FirmwareFingerprintEmitter.ComputeHex(baseNoExtProfile) == FirmwareFingerprintEmitter.ComputeHex(mainPlusExtDerivedProfile),
            "[EXP-06 / I39] DerivedBoard ExternalMemoryWindows must NEVER alter MainBoard firmware fingerprint.");
        byte[] baseFpBytes = FirmwareFingerprintEmitter.ComputeBytes(baseNoExtProfile);
        byte[] derivedFpBytes = FirmwareFingerprintEmitter.ComputeBytes(mainPlusExtDerivedProfile);
        byte[] baseMainDtb = NuttXDtbEmitter.EmitDtb(baseNoExtProfile.MainPlatform, baseFpBytes);
        byte[] derivedMainDtb = NuttXDtbEmitter.EmitDtb(mainPlusExtDerivedProfile.MainPlatform, derivedFpBytes);
        Assert(TypedFirmwareEmitter.Emit(baseNoExtProfile, (uint)baseMainDtb.Length) ==
               TypedFirmwareEmitter.Emit(mainPlusExtDerivedProfile, (uint)derivedMainDtb.Length),
            "[EXP-06 / I39] DerivedBoard ExternalMemoryWindows must NEVER alter MainBoard typed_firmware.c.");

        var named2kProfile = HardwareProfile.From(
            new SingleDeviceTestBoard(FakeBlockChip.Instance,
                new FakeSdmmcSlotNode("sd0", FakeBlockChip.Instance, bounceSectors: 4u, bounceMemoryDomain: "AXI_SRAM")));
        var named4kProfile = HardwareProfile.From(
            new SingleDeviceTestBoard(FakeBlockChip.Instance,
                new FakeSdmmcSlotNode("sd0", FakeBlockChip.Instance, bounceSectors: 8u, bounceMemoryDomain: "AXI_SRAM")));
        Assert(FirmwareFingerprintEmitter.ComputeHex(named2kProfile) != FirmwareFingerprintEmitter.ComputeHex(named4kProfile),
            "[EXP-06] Changing MainBoard named-domain storage pool (g_os_block_storage 2048B vs 4096B) must alter firmware fingerprint.");

        // [EXP-07]: ValidatePlatformFitsFirmwarePools rejects DerivedBoard exceeding g_os_resource_pool or g_os_config_arena
        ExpectOscfgError(
            () => HardwareProfile.From(
                new ResourceBudgetMainBoard(),
                [(new ExcessResourcesDerivedBoard(), "devicetree/derived/excess_res.cs")]),
            "OSCFG_CONFIG_MISSING",
            "g_os_resource_pool capacity",
            "EXP07-DerivedExceedsResourcePool");

        ExpectOscfgError(
            () => HardwareProfile.From(
                new ResourceBudgetMainBoard(),
                [(new ExcessArenaDerivedBoard(), "devicetree/derived/excess_arena.cs")]),
            "OSCFG_CONFIG_MISSING",
            "g_os_config_arena",
            "EXP07-DerivedExceedsConfigArena");

        // [EXP-06 Round-2]: Non-DMA UartNodeBase (Irq) & custom IDeviceNode CRefStorage domain checks
        ExpectOscfgError(
            () => HardwareProfile.From(
                new SingleDeviceTestBoard(FakeBlockChip.Instance,
                    new FakeUartDomainNode("u_irq_missing", FakeBlockChip.Instance, rxDomain: "NO_SUCH_RAM"))),
            "OSCFG_DMA_DOMAIN",
            "was not found",
            "EXP06-IrqUartMissingDomain");
        ExpectOscfgError(
            () => HardwareProfile.From(
                new SingleDeviceTestBoard(FakeBlockChip.Instance,
                    new FakeUartDomainNode("u_irq_ro", FakeBlockChip.Instance, rxDomain: "FLASH"))),
            "OSCFG_DMA_DOMAIN",
            "is not read-write",
            "EXP06-IrqUartReadOnlyDomain");
        ExpectOscfgError(
            () => HardwareProfile.From(
                new SingleDeviceTestBoard(FakeBlockChip.Instance,
                    new FakeUartDomainNode("u_irq_sram2", FakeBlockChip.Instance, rxDomain: "SRAM2"))),
            "OSCFG_DMA_DOMAIN",
            "default .bss RAM window 'AXI_SRAM'",
            "EXP06-IrqUartNonBssDomain");

        ExpectOscfgError(
            () => HardwareProfile.From(
                new SingleDeviceTestBoard(FakeBlockChip.Instance,
                    new CustomAlignedUartStorageNode("u_cust_ro", FakeBlockChip.Instance, bytes: 256u, align: 64u, memoryDomain: "FLASH"))),
            "OSCFG_DMA_DOMAIN",
            "is not read-write",
            "EXP06-CustomStorageReadOnlyDomain");
        ExpectOscfgError(
            () => HardwareProfile.From(
                new SingleDeviceTestBoard(FakeBlockChip.Instance,
                    new CustomAlignedUartStorageNode("u_cust_sram2", FakeBlockChip.Instance, bytes: 256u, align: 64u, memoryDomain: "SRAM2"))),
            "OSCFG_DMA_DOMAIN",
            "default .bss RAM window 'AXI_SRAM'",
            "EXP06-CustomStorageNonBssDomain");

        // [EXP-06 Round-2]: Single-device storage > MemoryWindow.Size AND combined null + "AXI_SRAM" default .bss overflow
        ExpectOscfgError(
            () => HardwareProfile.From(
                new SingleDeviceTestBoard(TinyRamChip.Instance,
                    new FakeSdmmcSlotNode("sd_over_win", TinyRamChip.Instance, bounceSectors: 16u))),
            "OSCFG_DMA_DOMAIN",
            "exceeds window size",
            "EXP06-SingleDeviceExceedsWindowSize");
        ExpectOscfgError(
            () => HardwareProfile.From(
                new MultiDeviceTestBoard(
                    TinyRamChip.Instance,
                    [
                        new FakeSdmmcSlotNode("sd_def", TinyRamChip.Instance, instanceId: 1u, bounceSectors: 6u),
                        new FakeSdmmcSlotNode("sd_exp", TinyRamChip.Instance, instanceId: 2u, bounceSectors: 6u, bounceMemoryDomain: "AXI_SRAM")
                    ],
                    chosen: new() { Policies = [PosixVfs.Block("sd_def", "/dev/sd0"), PosixVfs.Block("sd_exp", "/dev/sd1")] })),
            "OSCFG_DMA_DOMAIN",
            "exceeds window size",
            "EXP06-CombinedUnpinnedAndExplicitDefaultRamOverflow");

        // [EXP-07 Round-2]: EstimatePlatformConfigArenaBytes counts non-numeric CIdent (OS_DTB_FIELD_STR)
        ExpectOscfgError(
            () => HardwareProfile.From(
                new NonNumericIdentArenaMainBoard(),
                [(new NonNumericIdentArenaDerivedBoard(), "devicetree/derived/ident_arena.cs")]),
            "OSCFG_CONFIG_MISSING",
            "g_os_config_arena",
            "EXP07-NonNumericCIdentArenaOverflow");

        // [R2-04]:
        //   1) node.Chip == null falls back to board Chip via PlatformValidationScope (catches non-.bss SRAM2 even when SRAM2 is first window);
        //   2) SpiBusNodeBase CRefStorage is NOT skipped by validatedByBase AND never skips !allocated pool check;
        //   3) BlockNodeBase secondary HwConfig CRefStorage is NOT skipped by validatedByBase!
        {
            bool caughtNullChip = false;
            try
            {
                _ = HardwareProfile.From(new SingleDeviceTestBoard(
                    SecondWindowBssChip.Instance,
                    new NullChipBlockNode("sd_null_chip", bounceMemoryDomain: "SRAM2")));
            }
            catch (InvalidDataException ex)
            {
                caughtNullChip = true;
                string[] lines = ex.Message.Split(['\r', '\n'], StringSplitOptions.RemoveEmptyEntries);
                int dmaDomCount = lines.Count(l => l.Contains("OSCFG_DMA_DOMAIN", StringComparison.Ordinal));
                Assert(dmaDomCount == 1 && ex.Message.Contains("default .bss RAM window 'AXI_SRAM'", StringComparison.Ordinal),
                    $"[R2-04] Expected 1 OSCFG_DMA_DOMAIN for NullChipBlockNode('SRAM2'), got {dmaDomCount}:\n{ex.Message}");
            }
            Assert(caughtNullChip, "[R2-04] Expected NullChipBlockNode('SRAM2') to fail with OSCFG_DMA_DOMAIN.");

            bool caughtSpiMissingDom = false;
            try
            {
                _ = HardwareProfile.From(new SingleDeviceTestBoard(
                    FakeBlockChip.Instance,
                    new SpiWithCustomStorageNode("spi_bad_dom", FakeBlockChip.Instance, memoryDomain: "NO_SUCH_RAM")));
            }
            catch (InvalidDataException ex)
            {
                caughtSpiMissingDom = true;
                Assert(ex.Message.Contains("OSCFG_DMA_DOMAIN", StringComparison.Ordinal) &&
                       ex.Message.Contains("was not found", StringComparison.OrdinalIgnoreCase) &&
                       ex.Message.Contains("OSCFG_CONFIG_MISSING", StringComparison.Ordinal) &&
                       ex.Message.Contains("spi_scratch", StringComparison.Ordinal),
                    $"[R2-04] Expected both OSCFG_DMA_DOMAIN and OSCFG_CONFIG_MISSING for SpiWithCustomStorageNode('NO_SUCH_RAM'), got:\n{ex.Message}");
            }
            Assert(caughtSpiMissingDom, "[R2-04] Expected SpiWithCustomStorageNode('NO_SUCH_RAM') to fail.");

            ExpectOscfgError(
                () => HardwareProfile.From(new SingleDeviceTestBoard(
                    FakeBlockChip.Instance,
                    new SpiWithCustomStorageNode("spi_sram2", FakeBlockChip.Instance, memoryDomain: "SRAM2"))),
                "OSCFG_DMA_DOMAIN",
                "default .bss RAM window 'AXI_SRAM'",
                "R204-SpiCustomStorageNonBssDomain");

            ExpectOscfgError(
                () => HardwareProfile.From(new SingleDeviceTestBoard(
                    FakeBlockChip.Instance,
                    new BlockWithExtraHwStorageNode("sd_extra_ro", FakeBlockChip.Instance, extraDomain: "FLASH"))),
                "OSCFG_DMA_DOMAIN",
                "is not read-write",
                "R204-BlockSecondaryStorageReadOnly");

            ExpectOscfgError(
                () => HardwareProfile.From(new SingleDeviceTestBoard(
                    FakeBlockChip.Instance,
                    new BlockWithExtraHwStorageNode("sd_extra_sram2", FakeBlockChip.Instance, extraDomain: "SRAM2"))),
                "OSCFG_DMA_DOMAIN",
                "default .bss RAM window 'AXI_SRAM'",
                "R204-BlockSecondaryStorageNonBss");

            ExpectOscfgError(
                () => HardwareProfile.From(new SingleDeviceTestBoard(
                    FakeBlockChip.Instance,
                    new BlockWithExtraHwStorageNode("sd_extra_unalloc", FakeBlockChip.Instance, extraDomain: null))),
                "OSCFG_CONFIG_MISSING",
                "extra_meta",
                "R204-BlockSecondaryStorageUnallocated");

            ExpectOscfgError(
                () => HardwareProfile.From(new SingleDeviceTestBoard(
                    FakeBlockChip.Instance,
                    new OverridesValidateWithoutBaseBlockNode("sd_no_base_val", FakeBlockChip.Instance, bounceMemoryDomain: "FLASH"))),
                "OSCFG_DMA_DOMAIN",
                "is not read-write",
                "R204-OverriddenValidateWithoutBaseStillChecked");
        }
    }

    // 2.14 DSL v3 USER-1: PosixVfs.Block & IChosenPolicy matrix
    {
        // Default path "/dev/" + dev.Name
        var defProfile = HardwareProfile.From(new SingleDeviceTestBoard(
            chip,
            new FakeSdmmcSlotNode("sd0", chip),
            chosen: new() { Policies = [PosixVfs.Block("sd0")] }));
        Assert(defProfile.MainPlatform.Devices.OfType<BlockNodeBase>().Single().EffectiveVfsPath == "/dev/sd0",
            "PosixVfs.Block('sd0') must default to '/dev/sd0'.");

        // Custom path
        var customProfile = HardwareProfile.From(new SingleDeviceTestBoard(
            chip,
            new FakeSdmmcSlotNode("sd0", chip),
            chosen: new() { Policies = [PosixVfs.Block("sd0", "/dev/storage/card0")] }));
        Assert(customProfile.MainPlatform.Devices.OfType<BlockNodeBase>().Single().EffectiveVfsPath == "/dev/storage/card0",
            "PosixVfs.Block('sd0', '/dev/storage/card0') must set custom path.");

        // Alias target (default path uses resolved device name "/dev/" + dev.Name, AND custom path works)
        var aliasDefaultProfile = HardwareProfile.From(new SingleDeviceTestBoard(
            chip,
            new FakeSdmmcSlotNode("sd0", chip),
            aliases: [Alias.Required("sdcard", "sd0")],
            chosen: new() { Policies = [PosixVfs.Block("sdcard")] }));
        Assert(aliasDefaultProfile.MainPlatform.Devices.OfType<BlockNodeBase>().Single().EffectiveVfsPath == "/dev/sd0",
            "PosixVfs.Block('sdcard') via alias must default to '/dev/' + dev.Name ('/dev/sd0').");

        var aliasCustomProfile = HardwareProfile.From(new SingleDeviceTestBoard(
            chip,
            new FakeSdmmcSlotNode("sd0", chip),
            aliases: [Alias.Required("sdcard", "sd0")],
            chosen: new() { Policies = [PosixVfs.Block("sdcard", "/dev/mmc0")] }));
        Assert(aliasCustomProfile.MainPlatform.Devices.OfType<BlockNodeBase>().Single().EffectiveVfsPath == "/dev/mmc0",
            "PosixVfs.Block('sdcard', '/dev/mmc0') via alias must apply custom path.");

        // Raw-only unbridged SDMMC (empty Policies -> vfs_path == "")
        var rawOnlyProfile = HardwareProfile.From(new SingleDeviceTestBoard(
            chip,
            new FakeSdmmcSlotNode("sd0", chip)));
        Assert(rawOnlyProfile.MainPlatform.Devices.OfType<BlockNodeBase>().Single().EffectiveVfsPath == "",
            "Unbridged block device must have empty EffectiveVfsPath.");

        // Explicit empty path rejected
        ExpectOscfgError(
            () => HardwareProfile.From(new SingleDeviceTestBoard(
                chip,
                new FakeSdmmcSlotNode("sd0", chip),
                chosen: new() { Policies = [PosixVfs.Block("sd0", "")] })),
            "OSCFG_TOPOLOGY",
            "must not be empty",
            "PosixVfs-ExplicitEmptyPath");

        // Duplicate target via device name + alias rejected
        ExpectOscfgError(
            () => HardwareProfile.From(new SingleDeviceTestBoard(
                chip,
                new FakeSdmmcSlotNode("sd0", chip),
                aliases: [Alias.Required("sdcard", "sd0")],
                chosen: new() { Policies = [PosixVfs.Block("sd0"), PosixVfs.Block("sdcard", "/dev/sd1")] })),
            "OSCFG_TOPOLOGY",
            "more than once",
            "PosixVfs-DuplicateTargetViaNameAndAlias");

        // Non-block target rejected
        ExpectOscfgError(
            () => HardwareProfile.From(new SingleDeviceTestBoard(
                chip,
                new FakeUartDeviceNode("uart0", chip, instanceId: 1u, rxBytes: 256u),
                chosen: new() { Policies = [PosixVfs.Block("uart0")] })),
            "OSCFG_TOPOLOGY",
            "not a block device",
            "PosixVfs-NonBlockTarget");

        // Missing target rejected
        ExpectOscfgError(
            () => HardwareProfile.From(new SingleDeviceTestBoard(
                chip,
                new FakeSdmmcSlotNode("sd0", chip),
                chosen: new() { Policies = [PosixVfs.Block("no_such_sd")] })),
            "OSCFG_TOPOLOGY",
            "no_such_sd",
            "PosixVfs-MissingTarget");

        // Ambiguous target: duplicate device name
        ExpectOscfgError(
            () => HardwareProfile.From(new MultiDeviceTestBoard(
                chip,
                [
                    new FakeSdmmcSlotNode("sd0", chip, instanceId: 1u),
                    new FakeSdmmcSlotNode("sd0", chip, instanceId: 2u)
                ],
                chosen: new() { Policies = [PosixVfs.Block("sd0")] })),
            "OSCFG_TOPOLOGY",
            "ambiguous",
            "PosixVfs-AmbiguousDuplicateDeviceName");

        // Ambiguous target: duplicate alias
        ExpectOscfgError(
            () => HardwareProfile.From(new MultiDeviceTestBoard(
                chip,
                [
                    new FakeSdmmcSlotNode("sd0", chip, instanceId: 1u),
                    new FakeSdmmcSlotNode("sd1", chip, instanceId: 2u)
                ],
                aliases: [Alias.Required("dup", "sd0"), Alias.Required("dup", "sd1")],
                chosen: new() { Policies = [PosixVfs.Block("dup")] })),
            "OSCFG_TOPOLOGY",
            "ambiguous",
            "PosixVfs-AmbiguousDuplicateAlias");

        // Ambiguous target: name matches device AND alias pointing to a DIFFERENT device
        ExpectOscfgError(
            () => HardwareProfile.From(new MultiDeviceTestBoard(
                chip,
                [
                    new FakeSdmmcSlotNode("sd0", chip, instanceId: 1u),
                    new FakeSdmmcSlotNode("sd1", chip, instanceId: 2u)
                ],
                aliases: [Alias.Required("sd0", "sd1")],
                chosen: new() { Policies = [PosixVfs.Block("sd0")] })),
            "OSCFG_TOPOLOGY",
            "ambiguous",
            "PosixVfs-AmbiguousNameVsAlias");

        // R3-P3-1: Alias.Bind("sd", null!) + PosixVfs.Block("sd") must NOT crash with NRE/ANE
        ExpectOscfgError(
            () => HardwareProfile.From(new SingleDeviceTestBoard(
                chip,
                new FakeSdmmcSlotNode("sd0", chip),
                aliases: [Alias.Bind("sd", null!)],
                chosen: new() { Policies = [PosixVfs.Block("sd")] })),
            "OSCFG_TOPOLOGY",
            "sd",
            "PosixVfs-NullAliasTargetNonCrash");

        // Unhandled custom IChosenPolicy rejected with OSCFG_TOPOLOGY
        ExpectOscfgError(
            () => HardwareProfile.From(new SingleDeviceTestBoard(
                chip,
                new FakeSdmmcSlotNode("sd0", chip),
                chosen: new() { Policies = [new UnhandledTestChosenPolicy()] })),
            "OSCFG_TOPOLOGY",
            "UnhandledTestChosenPolicy",
            "ChosenPolicy-UnhandledRejected");

        // Unhandled custom IChosenPolicy NOT spuriously emitted when an earlier phase had a fatal error (Devices => null!)
        {
            bool caught = false;
            try
            {
                _ = HardwareProfile.From(new FatalDevicesWithUnhandledPolicyBoard());
            }
            catch (InvalidDataException ex)
            {
                caught = true;
                Assert(ex.Message.Contains("BoardDefinition.Devices must not be null", StringComparison.Ordinal) &&
                       !ex.Message.Contains("UnhandledTestChosenPolicy", StringComparison.Ordinal),
                    $"Unhandled IChosenPolicy must NOT be spuriously emitted after fatal Devices error:\n{ex.Message}");
            }
            Assert(caught, "FatalDevicesWithUnhandledPolicyBoard must fail.");
        }

        // Derived board inheriting Base.Chosen with "/dev/sd0" succeeds with zero cross-board ValidationContext collision!
        {
            var mainWithVfs = new InheritedChosenVfsMainBoard();
            var derivedInherit = new InheritedChosenVfsDerivedBoard();
            var inhProfile = HardwareProfile.From(
                mainWithVfs,
                [(derivedInherit, "devicetree/derived/inh_vfs.cs")],
                mainSourceFile: "devicetree/board.cs");
            inhProfile.Validate();
            Assert(inhProfile.MainPlatform.Devices.OfType<BlockNodeBase>().Single().EffectiveVfsPath == "/dev/sd0" &&
                   inhProfile.DerivedBoards[0].Platform.Devices.OfType<BlockNodeBase>().Single().EffectiveVfsPath == "/dev/sd0",
                "Main and derived boards inheriting Base.Chosen with '/dev/sd0' must both resolve '/dev/sd0' with zero cross-board collision.");
        }
    }
}

// ============================================================================
// 3. Positive End-to-End Verification:
//    - Built-in IDMA & Poll/Irq symbol derivation + HardwareViewSummary
//    - [B3-3].1: vfsPath: null end-to-end (Summary without trailing ", ", ARM GCC, decode-dtb, C vfs_path[0]=='\0')
//    - AlsoSupport ([D-9]) via real SdmmcSlotNodeBase.Support(...)
//    - BlockCapacity (exact keys: devices, bounceBytes)
//    - [ARCH-B3-3]: Main-board IExtraConfigNode ("OS_SDMMC") alters firmware fingerprint when AlsoSupport is empty
//    - PlatformArtifacts.Write -> arm-none-eabi-gcc -Wall -Wextra -Werror
//    - CSConfig.Cli decode-dtb + C typed_dtb_roundtrip + Host C os_platform_boot()
// ============================================================================
var work = Directory.CreateTempSubdirectory("csconfig-block-family-");
try
{
    string armGcc = RequireTool("arm-none-eabi-gcc");
    string cliDll = cliDllOverride ?? BuildCliDll(repoRoot, work.FullName);
    string roundtripExe = roundtripExeOverride ?? BuildRoundtripExe(repoRoot, work.FullName);

    var mainBoard = new PositiveMainSdmmcBoard();
    var derivedBoard = new PositiveDerivedDualSdmmcBoard();
    var mainOnlyProfile = HardwareProfile.From(mainBoard, mainSourceFile: "devicetree/board.cs");
    var fullProfile = HardwareProfile.From(
        mainBoard,
        [(derivedBoard, "devicetree/derived/dual_emmc.cs")],
        mainSourceFile: "devicetree/board.cs");

    var fullBlockCap = fullProfile.GetFamilyCapacity(BlockFamily.Ref);
    Assert(fullBlockCap.Count == 2 &&
           fullBlockCap[BlockFamily.DevicesBudgetKey] == 2u &&
           fullBlockCap[BlockFamily.BounceBytesBudgetKey] == 12_288u,
        $"Expected BlockCapacity == {{devices:2, bounceBytes:12288}}, got [{string.Join(", ", fullBlockCap.Select(kv => $"{kv.Key}:{kv.Value}"))}].");
    Assert(fullProfile.RequiresDma, "PositiveMainSdmmcBoard must require OS_DMA via built-in IDMA.");

    var reqSyms = fullProfile.ConfigRequirements.Where(r => r.Required).Select(r => r.Symbol).ToHashSet(StringComparer.Ordinal);
    Assert(reqSyms.Contains("OS_BLOCK") && reqSyms.Contains("OS_SDMMC") && reqSyms.Contains("OS_DMA"),
        $"Expected OS_BLOCK, OS_SDMMC, OS_DMA in ConfigRequirements, got [{string.Join(", ", reqSyms)}].");

    var cfg = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", fullProfile);
    Assert(cfg.Find("OS_BLOCK").Value == "y" && !cfg.Find("OS_BLOCK").Editable &&
           cfg.Find("OS_SDMMC").Value == "y" && !cfg.Find("OS_SDMMC").Editable &&
           cfg.Find("OS_DMA").Value == "y" && !cfg.Find("OS_DMA").Editable,
        "Loaded ConvertedConfig must lock OS_BLOCK=y, OS_SDMMC=y, OS_DMA=y.");
    var sd0Summary = cfg.HardwareFacts!.ViewSummary!.Devices.Single(d => d.Name == "sd0");
    Assert(sd0Summary.Family == "block" &&
           sd0Summary.Summary == "50 MHz, 4-bit SD, Dma, /dev/sd0",
        $"Unexpected HardwareViewSummary for sd0: '{sd0Summary.Summary}'.");

    Assert(FirmwareFingerprintEmitter.ComputeHex(mainOnlyProfile) == FirmwareFingerprintEmitter.ComputeHex(fullProfile),
        "Firmware fingerprint must be invariant when DerivedBoards are added (I39).");
    var biggerCapProfile = HardwareProfile.From(new PositiveMainSdmmcBiggerBounceBoard(), mainSourceFile: "devicetree/board.cs");
    Assert(FirmwareFingerprintEmitter.ComputeHex(fullProfile) != FirmwareFingerprintEmitter.ComputeHex(biggerCapProfile),
        "Firmware fingerprint must change when BlockCapacity bounceBytes changes.");

    {
        var withOsSdmmcProfile = HardwareProfile.From(
            new SingleDeviceTestBoard(FakeBlockChip.Instance, new FakeSdmmcSlotNode("sd0", FakeBlockChip.Instance)),
            mainSourceFile: "devicetree/board.cs");
        var withoutOsSdmmcProfile = HardwareProfile.From(
            new SingleDeviceTestBoard(FakeBlockChip.Instance, new PlainBlockNodeWithoutExtraSym("sd0", FakeBlockChip.Instance)),
            mainSourceFile: "devicetree/board.cs");
        Assert(FirmwareFingerprintEmitter.ComputeHex(withOsSdmmcProfile) != FirmwareFingerprintEmitter.ComputeHex(withoutOsSdmmcProfile),
            "[ARCH-B3-3] Firmware fingerprint must change when MainBoard.Devices adds/removes IExtraConfigNode symbol OS_SDMMC with empty AlsoSupport.");
    }

    // Stage real nuttx/typed headers + stub fake_sdmmc.h
    string stubInc = Path.Combine(work.FullName, "stub-include");
    Directory.CreateDirectory(stubInc);
    CopyDirectory(
        Path.Combine(nuttxRoot, "include", "nuttx", "typed"),
        Path.Combine(stubInc, "nuttx", "typed"));
    File.WriteAllText(Path.Combine(stubInc, "fake_sdmmc.h"), """
        #ifndef __TEST_FAKE_SDMMC_H
        #define __TEST_FAKE_SDMMC_H
        #include <nuttx/typed/driver.h>
        #include <nuttx/typed/provider.h>
        #include <stdbool.h>
        #include <stdint.h>

        struct fake_sdmmc_hw_config
        {
          uint32_t instance_id;
          uint8_t bus_width;
          uint8_t media_policy;
          bool removable;
        };

        struct fake_clk_cfg { uint32_t clk_id; };
        struct fake_pin_cfg { uint32_t pin_id; };
        struct fake_irq_cfg { uint32_t irqn; };
        struct fake_dma_cfg { uint32_t ch; };

        OS_DRIVER_DECLARE(fake_sdmmc_driver, struct fake_sdmmc_hw_config);
        OS_CLOCK_PROVIDER_DECLARE(fake_clk_prov, struct fake_clk_cfg);
        OS_PIN_PROVIDER_DECLARE(fake_pin_prov, struct fake_pin_cfg);
        OS_IRQ_PROVIDER_DECLARE(fake_irq_prov, struct fake_irq_cfg);
        OS_DMA_PROVIDER_DECLARE(fake_dma_prov, struct fake_dma_cfg);
        #endif
        """, new UTF8Encoding(false));
    File.WriteAllText(Path.Combine(stubInc, "fake_uart.h"), """
        #ifndef __TEST_FAKE_UART_H
        #define __TEST_FAKE_UART_H
        #include <nuttx/typed/driver.h>
        #include <stdint.h>

        struct fake_uart_hw_config
        {
          uint32_t instance_id;
        };

        OS_DRIVER_DECLARE(fake_uart_driver, struct fake_uart_hw_config);
        #endif
        """, new UTF8Encoding(false));

    // Emit & verify full positive multi-board profile
    string outDir = Path.Combine(work.FullName, "out-full");
    PlatformArtifacts.Write(outDir, fullProfile);
    string genDir = Path.Combine(outDir, "generated", "typed");

    string devicesH = File.ReadAllText(Path.Combine(genDir, "devices.h"));
    Assert(devicesH.Contains("#include <nuttx/typed/block.h>", StringComparison.Ordinal) &&
           devicesH.Contains("extern const os_block_alias g_os_alias_sdcard;", StringComparison.Ordinal) &&
           devicesH.Contains("#define OS_ALIAS_SDCARD (&g_os_alias_sdcard)", StringComparison.Ordinal) &&
           devicesH.Contains("extern const os_block_alias g_os_alias_emmc_boot;", StringComparison.Ordinal),
        $"devices.h missing typed block aliases:\n{devicesH}");

    string fwC = File.ReadAllText(Path.Combine(genDir, "typed_firmware.c"));
    string derivedChecksC = File.ReadAllText(Path.Combine(genDir, "derived_constants_check.c"));
    Assert(fwC.Contains("#include <nuttx/typed/backend/block_storage.h>", StringComparison.Ordinal) &&
           fwC.Contains("#include <nuttx/typed/backend/sdmmc.h>", StringComparison.Ordinal) &&
           fwC.Contains("static os_block_dev g_os_block_devs[2u];", StringComparison.Ordinal) &&
           fwC.Contains("_Alignas(32u) static uint8_t g_os_block_bounce_pool[12288u];", StringComparison.Ordinal) &&
           fwC.Contains(".family = OS_FAMILY_BLOCK,", StringComparison.Ordinal) &&
           fwC.Contains("g_os_fields_fam_block", StringComparison.Ordinal) &&
           fwC.Contains("Constant mismatch: OS_SDMMC_BUS_WIDTH_4B", StringComparison.Ordinal) &&
           fwC.Contains("Constant mismatch: OS_SDMMC_MEDIA_SD_ONLY", StringComparison.Ordinal) &&
           !fwC.Contains("OS_SDMMC_BUS_WIDTH_8B", StringComparison.Ordinal) &&
           !fwC.Contains("OS_SDMMC_MEDIA_EMMC_ONLY", StringComparison.Ordinal) &&
           derivedChecksC.Contains("Constant mismatch: OS_SDMMC_BUS_WIDTH_8B", StringComparison.Ordinal) &&
           derivedChecksC.Contains("Constant mismatch: OS_SDMMC_MEDIA_EMMC_ONLY", StringComparison.Ordinal),
        $"typed_firmware.c / derived_constants_check.c missing expected BlockFamily / SDMMC declarations:\n{fwC}\n---\n{derivedChecksC}");

    CompileGeneratedFirmwareArmGcc(armGcc, stubInc, outDir, Path.Combine(work.FullName, "typed_firmware_full.o"));

    string mainDtbPath = Path.Combine(genDir, "board.dtb");
    string derivedDtbPath = Path.Combine(genDir, "derived-dual-emmc.dtb");
    VerifyDtbParity(mainDtbPath, cliDll, roundtripExe, expectedSdcardTarget: "sd0", expectedSd0VfsPath: "/dev/sd0", expectedSd0BounceBytes: 4096u);
    VerifyDtbParity(derivedDtbPath, cliDll, roundtripExe, expectedSdcardTarget: "sd0", expectedSd0VfsPath: "/dev/sd0", expectedSd0BounceBytes: 4096u, expectEmmc0: true);
    VerifyRuntimeCDecode(nuttxRoot, stubInc, outDir, mainDtbPath, derivedDtbPath, work.FullName, roundtripExe);

    // [B3-3].1: End-to-end verification of vfsPath: null (raw-only block device without VFS inode)
    {
        var nullVfsProfile = HardwareProfile.From(new NullVfsPathBlockBoard(), mainSourceFile: "devicetree/board.cs");
        var nullVfsCfg = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", nullVfsProfile);
        var rawSummary = nullVfsCfg.HardwareFacts!.ViewSummary!.Devices.Single(d => d.Name == "sd0");
        Assert(rawSummary.Summary == "50 MHz, 4-bit SD, Dma" &&
               !rawSummary.Summary.EndsWith(", ", StringComparison.Ordinal),
            $"vfsPath:null summary must have no trailing ', ', got '{rawSummary.Summary}'.");

        string outNullVfs = Path.Combine(work.FullName, "out-null-vfs");
        PlatformArtifacts.Write(outNullVfs, nullVfsProfile);
        CompileGeneratedFirmwareArmGcc(armGcc, stubInc, outNullVfs, Path.Combine(work.FullName, "typed_firmware_null_vfs.o"));

        string nullVfsDtb = Path.Combine(outNullVfs, "generated", "typed", "board.dtb");
        VerifyDtbParity(nullVfsDtb, cliDll, roundtripExe, expectedSdcardTarget: "sd0", expectedSd0VfsPath: "", expectedSd0BounceBytes: 4096u);
        VerifyNullVfsRuntimeCDecode(nuttxRoot, stubInc, outNullVfs, work.FullName, roundtripExe);
    }

    // Also test Tier-2B / Poll mode (zero bounceSectors): zero g_os_block_bounce_pool emitted, compiles cleanly
    var pollZeroBounceProfile = HardwareProfile.From(new PollZeroBounceBlockBoard(), mainSourceFile: "devicetree/board.cs");
    var pollZeroBounceCap = pollZeroBounceProfile.GetFamilyCapacity(BlockFamily.Ref);
    Assert(!pollZeroBounceProfile.RequiresDma &&
           pollZeroBounceCap[BlockFamily.DevicesBudgetKey] == 1u &&
           pollZeroBounceCap[BlockFamily.BounceBytesBudgetKey] == 0u,
        "PollZeroBounceBlockBoard must have 0 bounceBytes and RequiresDma==false.");
    string outPollDir = Path.Combine(work.FullName, "out-poll");
    PlatformArtifacts.Write(outPollDir, pollZeroBounceProfile);
    string pollFwC = File.ReadAllText(Path.Combine(outPollDir, "generated", "typed", "typed_firmware.c"));
    Assert(!pollFwC.Contains("g_os_block_bounce_pool", StringComparison.Ordinal) &&
           pollFwC.Contains("static os_block_dev g_os_block_devs[1u];", StringComparison.Ordinal),
        "PollZeroBounceBlockBoard must not allocate g_os_block_bounce_pool.");
    CompileGeneratedFirmwareArmGcc(armGcc, stubInc, outPollDir, Path.Combine(work.FullName, "typed_firmware_poll.o"));

    // [B3-R1a] Probe #1: Cross-family ('s' < 'u') sd0(2048B) + uart0(1024B) + uart1(3072B) real boot verification
    {
        var crossProfile = HardwareProfile.From(
            new CrossFamilyUartAndBlockMainBoard(),
            [(new CrossFamilyUartAndBlockDerivedBoard(), "devicetree/derived/cross_uart_block.cs")],
            mainSourceFile: "devicetree/board.cs");
        string outCross = Path.Combine(work.FullName, "out-cross-fam");
        PlatformArtifacts.Write(outCross, crossProfile);

        string crossFwC = File.ReadAllText(Path.Combine(outCross, "generated", "typed", "typed_firmware.c"));
        Assert(crossFwC.Contains(".name = \"g_os_uart_rx_pool\"", StringComparison.Ordinal) &&
               crossFwC.Contains(".family = OS_FAMILY_UART", StringComparison.Ordinal) &&
               crossFwC.Contains(".name = \"g_os_block_bounce_pool\"", StringComparison.Ordinal) &&
               crossFwC.Contains(".family = OS_FAMILY_BLOCK", StringComparison.Ordinal),
            $"Cross-family typed_firmware.c must tag g_os_storage_pools entries with OS_FAMILY_UART and OS_FAMILY_BLOCK:\n{crossFwC}");

        CompileGeneratedFirmwareArmGcc(armGcc, stubInc, outCross, Path.Combine(work.FullName, "typed_firmware_cross.o"));
        string crossDerivedDtb = Path.Combine(outCross, "generated", "typed", "derived-cross-uart-block.dtb");
        VerifyCrossFamilyRuntimeCDecode(nuttxRoot, stubInc, outCross, crossDerivedDtb, work.FullName, roundtripExe);
    }

    // [B3-R1b] Probe #2: Reverse-lexicographic [sd_z(4096B, "AXI_SRAM"), sd_a(2048B, "AXI_SRAM")] merged pool + real boot
    {
        var revLexProfile = HardwareProfile.From(
            new ReverseLexNamedDomainMainBoard(),
            [(new ReverseLexNamedDomainDerivedBoard(), "devicetree/derived/rev_lex_named.cs")],
            mainSourceFile: "devicetree/board.cs");
        string outRevLex = Path.Combine(work.FullName, "out-rev-lex");
        PlatformArtifacts.Write(outRevLex, revLexProfile);

        string revLexFwC = File.ReadAllText(Path.Combine(outRevLex, "generated", "typed", "typed_firmware.c"));
        Assert(revLexFwC.Contains("_Alignas(32u) static uint8_t g_os_block_storage[6144u];", StringComparison.Ordinal) &&
               !revLexFwC.Contains("g_os_block_storage_2", StringComparison.Ordinal) &&
               revLexFwC.Contains(".memory_domain = \"AXI_SRAM\"", StringComparison.Ordinal) &&
               revLexFwC.Contains(".family = OS_FAMILY_BLOCK", StringComparison.Ordinal),
            $"Reverse-lexicographic named-domain devices must merge into a single 6144B 'AXI_SRAM' pool:\n{revLexFwC}");

        CompileGeneratedFirmwareArmGcc(armGcc, stubInc, outRevLex, Path.Combine(work.FullName, "typed_firmware_revlex.o"));
        string revLexDerivedDtb = Path.Combine(outRevLex, "generated", "typed", "derived-rev-lex.dtb");
        VerifyReverseLexNamedDomainRuntimeCDecode(nuttxRoot, stubInc, outRevLex, revLexDerivedDtb, work.FullName, roundtripExe);
    }

    // End-to-end C# -> C os_platform_boot() parity across ALL 4 provider kinds (Clock/Pin/Irq/Dma)
    {
        var allProvProfile = HardwareProfile.From(
            new AllFourProvidersMainBoard(),
            mainSourceFile: "devicetree/board.cs");
        string outAllProv = Path.Combine(work.FullName, "out-all-providers");
        PlatformArtifacts.Write(outAllProv, allProvProfile);

        string allProvFwC = File.ReadAllText(Path.Combine(outAllProv, "generated", "typed", "typed_firmware.c"));
        Assert(allProvFwC.Contains("OS_RESOURCE_CLOCK == 0u", StringComparison.Ordinal) &&
               allProvFwC.Contains("OS_RESOURCE_PIN == 1u", StringComparison.Ordinal) &&
               allProvFwC.Contains("OS_RESOURCE_IRQ == 2u", StringComparison.Ordinal) &&
               allProvFwC.Contains("OS_RESOURCE_DMA == 3u", StringComparison.Ordinal),
            "typed_firmware.c must emit compile-time _Static_assert parity checks for all 4 os_resource_kind values.");

        CompileGeneratedFirmwareArmGcc(armGcc, stubInc, outAllProv, Path.Combine(work.FullName, "typed_firmware_all_prov.o"));
        VerifyAllFourProvidersRuntimeCBoot(nuttxRoot, stubInc, outAllProv, work.FullName, roundtripExe);
    }

    Console.WriteLine("All BlockFamilyChecks ([ARCH-B3-1..4] + [B3-1..3] + [B3-R1a..c], SSOT registry, 55+ negative gates, 4-provider & cross-family C boot) passed.");
}
finally
{
    work.Delete(recursive: true);
}

static void CompileGeneratedFirmwareArmGcc(string armGcc, string stubInc, string outDir, string objPath)
{
    string fwCPath = Path.Combine(outDir, "generated", "typed", "typed_firmware.c");
    var (rc, stdout, stderr) = RunProcess(armGcc,
    [
        "-c",
        "-mcpu=cortex-m7",
        "-mthumb",
        "-std=c11",
        "-fno-short-enums",
        "-Wall",
        "-Wextra",
        "-Werror",
        "-I", outDir,
        "-I", stubInc,
        fwCPath,
        "-o", objPath
    ]);
    Assert(rc == 0, $"arm-none-eabi-gcc failed on {fwCPath}:\n{stdout}\n{stderr}");
}

static void VerifyDtbParity(
    string dtbPath,
    string cliDll,
    string roundtripExe,
    string expectedSdcardTarget,
    string expectedSd0VfsPath,
    uint expectedSd0BounceBytes,
    bool expectEmmc0 = false)
{
    var (cliRc, cliOut, cliErr) = RunProcess("dotnet", [cliDll, "decode-dtb", dtbPath]);
    Assert(cliRc == 0, $"CSConfig.Cli decode-dtb failed on {dtbPath}:\n{cliOut}\n{cliErr}");

    var (cRc, cOut, cErr) = RunProcess(roundtripExe, [dtbPath]);
    Assert(cRc == 0, $"typed_dtb_roundtrip failed on {dtbPath}:\n{cOut}\n{cErr}");

    using var csDoc = JsonDocument.Parse(cliOut);
    using var cDoc = JsonDocument.Parse(cOut);

    var csRoot = csDoc.RootElement.GetProperty("root");
    var cRoot = cDoc.RootElement.GetProperty("root");
    Assert(csRoot.GetProperty("properties").GetProperty("crc32").GetProperty("value").GetUInt32() ==
           cRoot.GetProperty("properties").GetProperty("crc32").GetProperty("u32").GetUInt32(),
        "root.crc32 parity failed.");
    AssertNodeTreeParity(csRoot, cRoot);

    var aliasesProps = csRoot.GetProperty("nodes").GetProperty("aliases").GetProperty("properties");
    Assert(aliasesProps.GetProperty("sdcard").GetProperty("value").GetString() == expectedSdcardTarget,
        "DTB /aliases/sdcard mismatch.");

    var sd0Node = csRoot.GetProperty("nodes").GetProperty("devices").GetProperty("nodes").GetProperty("sd0");
    Assert(sd0Node.GetProperty("properties").GetProperty("family").GetProperty("value").GetString() == "block",
        "DTB /devices/sd0 family must be 'block'.");
    var sd0FamCfg = sd0Node.GetProperty("nodes").GetProperty("family-config").GetProperty("properties");
    var vfsProp = sd0FamCfg.GetProperty("vfs_path");
    if (expectedSd0VfsPath.Length == 0)
    {
        Assert(vfsProp.GetProperty("type").GetString() == "bytes" &&
               vfsProp.GetProperty("hex").GetString() == "00" &&
               vfsProp.GetProperty("length").GetUInt32() == 1u,
            "DTB /devices/sd0/family-config/vfs_path empty string must encode as 1-byte NUL ('00').");
    }
    else
    {
        Assert(vfsProp.GetProperty("type").GetString() == "string" &&
               vfsProp.GetProperty("value").GetString() == expectedSd0VfsPath,
            "DTB /devices/sd0/family-config/vfs_path mismatch.");
    }
    Assert(sd0FamCfg.GetProperty("bounce_bytes").GetProperty("value").GetUInt32() == expectedSd0BounceBytes,
        "DTB /devices/sd0/family-config/bounce_bytes mismatch.");
    Assert(sd0FamCfg.GetProperty("max_hz").GetProperty("value").GetUInt32() == 50_000_000u,
        "DTB /devices/sd0/family-config/max_hz mismatch.");

    var sd0DmaProps = sd0Node.GetProperty("nodes").GetProperty("family-config").GetProperty("nodes").GetProperty("dma").GetProperty("properties");
    Assert(sd0DmaProps.GetProperty("tx_master_id").GetProperty("value").GetUInt32() == 7u &&
           sd0DmaProps.GetProperty("rx_master_id").GetProperty("value").GetUInt32() == 7u &&
           sd0DmaProps.GetProperty("tx_align_bytes").GetProperty("value").GetUInt32() == 4u &&
           sd0DmaProps.GetProperty("tx_max_step_bytes").GetProperty("value").GetUInt32() == 0x01FFFE00u,
        "DTB /devices/sd0/family-config/dma properties mismatch.");

    if (expectEmmc0)
    {
        var emmc0Node = csRoot.GetProperty("nodes").GetProperty("devices").GetProperty("nodes").GetProperty("emmc0");
        var emmcFamCfg = emmc0Node.GetProperty("nodes").GetProperty("family-config").GetProperty("properties");
        Assert(emmcFamCfg.GetProperty("vfs_path").GetProperty("value").GetString() == "/dev/storage/mmc0" &&
               emmcFamCfg.GetProperty("bounce_bytes").GetProperty("value").GetUInt32() == 8192u,
            "DTB /devices/emmc0/family-config mismatch.");
    }
}

static void VerifyRuntimeCDecode(
    string nuttxRoot,
    string stubInc,
    string outDir,
    string mainDtbPath,
    string derivedDtbPath,
    string workDir,
    string roundtripExe)
{
    string clang = RequireTool("clang");
    string harnessC = Path.Combine(workDir, "verify_block_dtb_decode.c");
    string harnessExe = Path.Combine(workDir, OperatingSystem.IsWindows() ? "verify_block_dtb_decode.exe" : "verify_block_dtb_decode");

    File.WriteAllText(harnessC, """
        #define OS_TYPED_ALLOW_STORAGE_HEADERS 1
        #include <fake_sdmmc.h>
        #include <generated/typed/devices.h>
        #include <nuttx/typed/backend/block.h>
        #include <nuttx/typed/backend/block_storage.h>
        #include <nuttx/typed/platform.h>
        #include <stdio.h>
        #include <stdlib.h>
        #include <string.h>

        _Static_assert(OS_FAMILY_BLOCK == 5u, "OS_FAMILY_BLOCK must equal 5u");

        static os_result fake_sdmmc_probe(const os_device_desc *dev,
                                          const struct fake_sdmmc_hw_config *cfg)
        {
          if (dev == NULL || cfg == NULL)
            {
              os_result bad = { .code = OS_INVALID_ARGUMENT, .domain = OS_DOMAIN_PLATFORM };
              return bad;
            }
          return OS_RESULT_OK;
        }

        OS_DRIVER(fake_sdmmc_driver, struct fake_sdmmc_hw_config, fake_sdmmc_probe);

        extern const os_platform_boot_desc g_os_platform_boot_desc;

        static uint8_t *read_blob(const char *path, size_t *out_len)
        {
          FILE *fp = fopen(path, "rb");
          long sz;
          uint8_t *buf;
          if (fp == NULL) return NULL;
          if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return NULL; }
          sz = ftell(fp);
          if (sz <= 0 || fseek(fp, 0, SEEK_SET) != 0) { fclose(fp); return NULL; }
          buf = (uint8_t *)malloc((size_t)sz);
          if (buf == NULL) { fclose(fp); return NULL; }
          if (fread(buf, 1u, (size_t)sz, fp) != (size_t)sz) { free(buf); fclose(fp); return NULL; }
          fclose(fp);
          *out_len = (size_t)sz;
          return buf;
        }

        int main(int argc, char **argv)
        {
          size_t d_len = 0u;
          uint8_t *d_blob;
          os_result res;
          const os_device_desc *resolved = NULL;
          const os_block_family_config_t *sd0_cfg;
          const os_block_family_config_t *emmc0_cfg;

          if (argc < 3) return 2;

          res = os_platform_boot(g_os_platform_boot_desc.default_dtb,
                                 g_os_platform_boot_desc.default_dtb_size,
                                 &g_os_platform_boot_desc);
          if (res.code != OS_OK || os_platform_device_count() != 1u)
            {
              fprintf(stderr, "default_dtb boot failed: code=%u count=%u err=%s\n",
                      res.code, os_platform_device_count(), os_platform_last_boot_error());
              return 10;
            }

          res = os_platform_resolve_alias(OS_ALIAS_SDCARD->name,
                                          OS_ALIAS_SDCARD->optional,
                                          OS_FAMILY_BLOCK,
                                          &resolved);
          if (res.code != OS_OK || resolved != &g_os_platform_boot_desc.devices[0])
            {
              fprintf(stderr, "alias sdcard resolve failed: code=%u\n", res.code);
              return 15;
            }

          sd0_cfg = (const os_block_family_config_t *)(uintptr_t)resolved->family_config;
          if (resolved->family != OS_FAMILY_BLOCK ||
              sd0_cfg == NULL ||
              strcmp(sd0_cfg->vfs_path, "/dev/sd0") != 0 ||
              sd0_cfg->bounce_buf == NULL ||
              ((uintptr_t)sd0_cfg->bounce_buf % 32u) != 0u ||
              sd0_cfg->bounce_bytes != 4096u ||
              sd0_cfg->max_hz != 50000000u ||
              sd0_cfg->dma.tx_master_id != 7u ||
              sd0_cfg->dma.tx_max_step_bytes != 0x01FFFE00u)
            {
              fprintf(stderr, "sd0 family_config mismatch\n");
              return 11;
            }

          d_blob = read_blob(argv[2], &d_len);
          if (d_blob == NULL) return 12;
          res = os_platform_boot(d_blob, (uint32_t)d_len, &g_os_platform_boot_desc);
          free(d_blob);
          if (res.code != OS_OK || os_platform_device_count() != 2u)
            {
              fprintf(stderr, "derived dtb boot failed: code=%u count=%u err=%s\n",
                      res.code, os_platform_device_count(), os_platform_last_boot_error());
              return 13;
            }

          res = os_platform_resolve_alias(OS_ALIAS_EMMC_BOOT->name,
                                          OS_ALIAS_EMMC_BOOT->optional,
                                          OS_FAMILY_BLOCK,
                                          &resolved);
          if (res.code != OS_OK || resolved == NULL || strcmp(resolved->name, "emmc0") != 0)
            {
              fprintf(stderr, "optional alias emmc_boot resolve failed: code=%u\n", res.code);
              return 16;
            }

          emmc0_cfg = (const os_block_family_config_t *)(uintptr_t)os_platform_find_by_name("emmc0")->family_config;
          sd0_cfg = (const os_block_family_config_t *)(uintptr_t)os_platform_find_by_name("sd0")->family_config;
          if (strcmp(emmc0_cfg->vfs_path, "/dev/storage/mmc0") != 0 ||
              emmc0_cfg->bounce_bytes != 8192u ||
              ((uintptr_t)emmc0_cfg->bounce_buf % 32u) != 0u ||
              strcmp(sd0_cfg->vfs_path, "/dev/sd0") != 0 ||
              sd0_cfg->bounce_bytes != 4096u ||
              ((uintptr_t)sd0_cfg->bounce_buf % 32u) != 0u ||
              emmc0_cfg->bounce_buf == sd0_cfg->bounce_buf)
            {
              fprintf(stderr, "derived dual slot bounce_buf slice mismatch\n");
              return 14;
            }

          return 0;
        }
        """, new UTF8Encoding(false));

    CompileAndRunHostHarness(clang, nuttxRoot, stubInc, outDir, harnessC, harnessExe, [mainDtbPath, derivedDtbPath], workDir, roundtripExe);
}

static void VerifyNullVfsRuntimeCDecode(
    string nuttxRoot,
    string stubInc,
    string outNullVfsDir,
    string workDir,
    string roundtripExe)
{
    string clang = RequireTool("clang");
    string harnessC = Path.Combine(workDir, "verify_null_vfs_decode.c");
    string harnessExe = Path.Combine(workDir, OperatingSystem.IsWindows() ? "verify_null_vfs_decode.exe" : "verify_null_vfs_decode");

    File.WriteAllText(harnessC, """
        #define OS_TYPED_ALLOW_STORAGE_HEADERS 1
        #include <fake_sdmmc.h>
        #include <generated/typed/devices.h>
        #include <nuttx/typed/backend/block.h>
        #include <nuttx/typed/platform.h>
        #include <stdio.h>

        static os_result fake_sdmmc_probe(const os_device_desc *dev,
                                          const struct fake_sdmmc_hw_config *cfg)
        {
          if (dev == NULL || cfg == NULL)
            {
              os_result bad = { .code = OS_INVALID_ARGUMENT, .domain = OS_DOMAIN_PLATFORM };
              return bad;
            }
          return OS_RESULT_OK;
        }

        OS_DRIVER(fake_sdmmc_driver, struct fake_sdmmc_hw_config, fake_sdmmc_probe);

        extern const os_platform_boot_desc g_os_platform_boot_desc;

        int main(void)
        {
          os_result res = os_platform_boot(g_os_platform_boot_desc.default_dtb,
                                           g_os_platform_boot_desc.default_dtb_size,
                                           &g_os_platform_boot_desc);
          const os_block_family_config_t *fcfg;

          if (res.code != OS_OK || os_platform_device_count() != 1u)
            {
              fprintf(stderr, "null-vfs boot failed: code=%u\n", res.code);
              return 20;
            }

          fcfg = (const os_block_family_config_t *)(uintptr_t)g_os_platform_boot_desc.devices[0].family_config;
          if (fcfg == NULL || fcfg->vfs_path == NULL || fcfg->vfs_path[0] != '\0')
            {
              fprintf(stderr, "expected empty vfs_path string for vfsPath:null\n");
              return 21;
            }

          return 0;
        }
        """, new UTF8Encoding(false));

    CompileAndRunHostHarness(clang, nuttxRoot, stubInc, outNullVfsDir, harnessC, harnessExe, [], workDir, roundtripExe);
}

static void VerifyCrossFamilyRuntimeCDecode(
    string nuttxRoot,
    string stubInc,
    string outCrossDir,
    string derivedDtbPath,
    string workDir,
    string roundtripExe)
{
    string clang = RequireTool("clang");
    string harnessC = Path.Combine(workDir, "verify_cross_fam_decode.c");
    string harnessExe = Path.Combine(workDir, OperatingSystem.IsWindows() ? "verify_cross_fam_decode.exe" : "verify_cross_fam_decode");

    File.WriteAllText(harnessC, """
        #define OS_TYPED_ALLOW_STORAGE_HEADERS 1
        #include <fake_sdmmc.h>
        #include <fake_uart.h>
        #include <generated/typed/devices.h>
        #include <nuttx/typed/backend/block.h>
        #include <nuttx/typed/backend/uart.h>
        #include <nuttx/typed/platform.h>
        #include <stdbool.h>
        #include <stdio.h>
        #include <stdlib.h>
        #include <string.h>

        static os_result fake_sdmmc_probe(const os_device_desc *dev, const struct fake_sdmmc_hw_config *cfg)
        {
          (void)dev;
          (void)cfg;
          return OS_RESULT_OK;
        }
        OS_DRIVER(fake_sdmmc_driver, struct fake_sdmmc_hw_config, fake_sdmmc_probe);

        static os_result fake_uart_probe(const os_device_desc *dev, const struct fake_uart_hw_config *cfg)
        {
          (void)dev;
          (void)cfg;
          return OS_RESULT_OK;
        }
        OS_DRIVER(fake_uart_driver, struct fake_uart_hw_config, fake_uart_probe);

        extern const os_platform_boot_desc g_os_platform_boot_desc;

        static bool ranges_overlap(const void *a, size_t a_len, const void *b, size_t b_len)
        {
          uintptr_t a0 = (uintptr_t)a;
          uintptr_t a1 = a0 + a_len;
          uintptr_t b0 = (uintptr_t)b;
          uintptr_t b1 = b0 + b_len;
          return a0 < b1 && b0 < a1;
        }

        static uint8_t *read_blob(const char *path, size_t *out_len)
        {
          FILE *fp = fopen(path, "rb");
          long sz;
          uint8_t *buf;
          if (fp == NULL) return NULL;
          if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return NULL; }
          sz = ftell(fp);
          if (sz <= 0 || fseek(fp, 0, SEEK_SET) != 0) { fclose(fp); return NULL; }
          buf = (uint8_t *)malloc((size_t)sz);
          if (buf == NULL) { fclose(fp); return NULL; }
          if (fread(buf, 1u, (size_t)sz, fp) != (size_t)sz) { free(buf); fclose(fp); return NULL; }
          fclose(fp);
          *out_len = (size_t)sz;
          return buf;
        }

        static int verify_slices(uint32_t exp_u0, uint32_t exp_u1)
        {
          const os_device_desc *sd0 = os_platform_find_by_name("sd0");
          const os_device_desc *u0 = os_platform_find_by_name("uart0");
          const os_device_desc *u1 = os_platform_find_by_name("uart1");
          const os_block_family_config_t *sd_cfg;
          const os_uart_family_config_t *u0_cfg;
          const os_uart_family_config_t *u1_cfg;

          if (sd0 == NULL || u0 == NULL || u1 == NULL) return 31;
          /* Verify 's' < 'u' lexicographic ordering in DTB! */
          if (strcmp(g_os_platform_boot_desc.devices[0].name, "sd0") != 0) return 32;

          sd_cfg = (const os_block_family_config_t *)(uintptr_t)sd0->family_config;
          u0_cfg = (const os_uart_family_config_t *)(uintptr_t)u0->family_config;
          u1_cfg = (const os_uart_family_config_t *)(uintptr_t)u1->family_config;
          if (sd_cfg == NULL || u0_cfg == NULL || u1_cfg == NULL) return 33;
          if (sd_cfg->bounce_buf == NULL || sd_cfg->bounce_bytes != 2048u) return 34;
          if (u0_cfg->rx_ring == NULL || u0_cfg->rx_ring_bytes != exp_u0) return 35;
          if (u1_cfg->rx_ring == NULL || u1_cfg->rx_ring_bytes != exp_u1) return 36;

          if (ranges_overlap(sd_cfg->bounce_buf, 2048u, u0_cfg->rx_ring, exp_u0) ||
              ranges_overlap(sd_cfg->bounce_buf, 2048u, u1_cfg->rx_ring, exp_u1) ||
              ranges_overlap(u0_cfg->rx_ring, exp_u0, u1_cfg->rx_ring, exp_u1))
            {
              return 37;
            }
          return 0;
        }

        int main(int argc, char **argv)
        {
          os_result res;
          size_t d_len = 0u;
          uint8_t *d_blob;
          int rc;

          if (argc < 2) return 2;

          res = os_platform_boot(g_os_platform_boot_desc.default_dtb,
                                 g_os_platform_boot_desc.default_dtb_size,
                                 &g_os_platform_boot_desc);
          if (res.code != OS_OK || os_platform_device_count() != 3u)
            {
              fprintf(stderr, "cross main boot failed: code=%u err=%s\n", res.code, os_platform_last_boot_error());
              return 30;
            }
          rc = verify_slices(1024u, 3072u);
          if (rc != 0) return rc;

          d_blob = read_blob(argv[1], &d_len);
          if (d_blob == NULL) return 38;
          res = os_platform_boot(d_blob, (uint32_t)d_len, &g_os_platform_boot_desc);
          free(d_blob);
          if (res.code != OS_OK || os_platform_device_count() != 3u)
            {
              fprintf(stderr, "cross derived boot failed: code=%u err=%s\n", res.code, os_platform_last_boot_error());
              return 39;
            }
          return verify_slices(3072u, 1024u);
        }
        """, new UTF8Encoding(false));

    CompileAndRunHostHarness(clang, nuttxRoot, stubInc, outCrossDir, harnessC, harnessExe, [derivedDtbPath], workDir, roundtripExe);
}

static void VerifyReverseLexNamedDomainRuntimeCDecode(
    string nuttxRoot,
    string stubInc,
    string outRevLexDir,
    string derivedDtbPath,
    string workDir,
    string roundtripExe)
{
    string clang = RequireTool("clang");
    string harnessC = Path.Combine(workDir, "verify_rev_lex_decode.c");
    string harnessExe = Path.Combine(workDir, OperatingSystem.IsWindows() ? "verify_rev_lex_decode.exe" : "verify_rev_lex_decode");

    File.WriteAllText(harnessC, """
        #define OS_TYPED_ALLOW_STORAGE_HEADERS 1
        #include <fake_sdmmc.h>
        #include <generated/typed/devices.h>
        #include <nuttx/typed/backend/block.h>
        #include <nuttx/typed/platform.h>
        #include <stdbool.h>
        #include <stdio.h>
        #include <stdlib.h>

        static os_result fake_sdmmc_probe(const os_device_desc *dev, const struct fake_sdmmc_hw_config *cfg)
        {
          (void)dev;
          (void)cfg;
          return OS_RESULT_OK;
        }
        OS_DRIVER(fake_sdmmc_driver, struct fake_sdmmc_hw_config, fake_sdmmc_probe);

        extern const os_platform_boot_desc g_os_platform_boot_desc;

        static bool ranges_overlap(const void *a, size_t a_len, const void *b, size_t b_len)
        {
          uintptr_t a0 = (uintptr_t)a;
          uintptr_t a1 = a0 + a_len;
          uintptr_t b0 = (uintptr_t)b;
          uintptr_t b1 = b0 + b_len;
          return a0 < b1 && b0 < a1;
        }

        static uint8_t *read_blob(const char *path, size_t *out_len)
        {
          FILE *fp = fopen(path, "rb");
          long sz;
          uint8_t *buf;
          if (fp == NULL) return NULL;
          if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return NULL; }
          sz = ftell(fp);
          if (sz <= 0 || fseek(fp, 0, SEEK_SET) != 0) { fclose(fp); return NULL; }
          buf = (uint8_t *)malloc((size_t)sz);
          if (buf == NULL) { fclose(fp); return NULL; }
          if (fread(buf, 1u, (size_t)sz, fp) != (size_t)sz) { free(buf); fclose(fp); return NULL; }
          fclose(fp);
          *out_len = (size_t)sz;
          return buf;
        }

        static int check_pair(uint32_t exp_a, uint32_t exp_z)
        {
          const os_device_desc *sda = os_platform_find_by_name("sd_a");
          const os_device_desc *sdz = os_platform_find_by_name("sd_z");
          const os_block_family_config_t *ca;
          const os_block_family_config_t *cz;

          if (sda == NULL || sdz == NULL) return 41;
          ca = (const os_block_family_config_t *)(uintptr_t)sda->family_config;
          cz = (const os_block_family_config_t *)(uintptr_t)sdz->family_config;
          if (ca == NULL || cz == NULL || ca->bounce_buf == NULL || cz->bounce_buf == NULL) return 42;
          if (ca->bounce_bytes != exp_a || cz->bounce_bytes != exp_z) return 43;
          if (ranges_overlap(ca->bounce_buf, exp_a, cz->bounce_buf, exp_z)) return 44;
          return 0;
        }

        int main(int argc, char **argv)
        {
          os_result res;
          size_t d_len = 0u;
          uint8_t *d_blob;
          int rc;

          if (argc < 2) return 2;

          res = os_platform_boot(g_os_platform_boot_desc.default_dtb,
                                 g_os_platform_boot_desc.default_dtb_size,
                                 &g_os_platform_boot_desc);
          if (res.code != OS_OK || os_platform_device_count() != 2u)
            {
              fprintf(stderr, "rev-lex main boot failed: code=%u err=%s\n", res.code, os_platform_last_boot_error());
              return 40;
            }
          rc = check_pair(2048u, 4096u);
          if (rc != 0) return rc;

          d_blob = read_blob(argv[1], &d_len);
          if (d_blob == NULL) return 45;
          res = os_platform_boot(d_blob, (uint32_t)d_len, &g_os_platform_boot_desc);
          free(d_blob);
          if (res.code != OS_OK || os_platform_device_count() != 2u)
            {
              fprintf(stderr, "rev-lex derived boot failed: code=%u err=%s\n", res.code, os_platform_last_boot_error());
              return 46;
            }
          return check_pair(4096u, 2048u);
        }
        """, new UTF8Encoding(false));

    CompileAndRunHostHarness(clang, nuttxRoot, stubInc, outRevLexDir, harnessC, harnessExe, [derivedDtbPath], workDir, roundtripExe);
}

static void VerifyAllFourProvidersRuntimeCBoot(
    string nuttxRoot,
    string stubInc,
    string outAllProvDir,
    string workDir,
    string roundtripExe)
{
    string clang = RequireTool("clang");
    string harnessC = Path.Combine(workDir, "verify_all_four_providers_boot.c");
    string harnessExe = Path.Combine(workDir, OperatingSystem.IsWindows() ? "verify_all_four_providers_boot.exe" : "verify_all_four_providers_boot");

    File.WriteAllText(harnessC, """
        #define OS_TYPED_ALLOW_STORAGE_HEADERS 1
        #include <fake_sdmmc.h>
        #include <generated/typed/devices.h>
        #include <nuttx/typed/backend/block.h>
        #include <nuttx/typed/platform.h>
        #include <nuttx/typed/provider.h>
        #include <stdio.h>
        #include <stdint.h>

        static uint32_t g_clk_seen = 0u;
        static uint32_t g_pin_seen = 0u;
        static uint32_t g_irq_seen = 0u;
        static uint32_t g_dma_seen = 0u;

        static os_result fake_clk_en(const struct fake_clk_cfg *c) { g_clk_seen = c->clk_id; return OS_RESULT_OK; }
        static os_result fake_clk_dis(const struct fake_clk_cfg *c) { (void)c; return OS_RESULT_OK; }
        static os_result fake_clk_rate(const struct fake_clk_cfg *c, uint64_t *hz) { (void)c; *hz = 100000000ULL; return OS_RESULT_OK; }
        OS_CLOCK_PROVIDER(fake_clk_prov, struct fake_clk_cfg, fake_clk_en, fake_clk_dis, fake_clk_rate);

        static os_result fake_pin_apply(const struct fake_pin_cfg *c) { g_pin_seen = c->pin_id; return OS_RESULT_OK; }
        static os_result fake_pin_rel(const struct fake_pin_cfg *c) { (void)c; return OS_RESULT_OK; }
        OS_PIN_PROVIDER(fake_pin_prov, struct fake_pin_cfg, fake_pin_apply, fake_pin_rel);

        static os_result fake_irq_en(const struct fake_irq_cfg *c) { g_irq_seen = c->irqn; return OS_RESULT_OK; }
        static os_result fake_irq_dis(const struct fake_irq_cfg *c) { (void)c; return OS_RESULT_OK; }
        static os_result fake_irq_att(const struct fake_irq_cfg *c, os_irq_listener *l) { (void)c; (void)l; return OS_RESULT_OK; }
        OS_IRQ_PROVIDER(fake_irq_prov, struct fake_irq_cfg, fake_irq_en, fake_irq_dis, fake_irq_att);

        static os_result fake_dma_res(const struct fake_dma_cfg *c, os_dma_token *tok)
        {
          g_dma_seen = c->ch;
          tok->slot = c->ch;
          return OS_RESULT_OK;
        }
        static os_result fake_dma_rel(const os_dma_token *tok) { (void)tok; return OS_RESULT_OK; }
        OS_DMA_PROVIDER(fake_dma_prov, struct fake_dma_cfg, fake_dma_res, fake_dma_rel);

        static os_result fake_sdmmc_probe(const os_device_desc *dev, const struct fake_sdmmc_hw_config *cfg)
        {
          os_result r;
          (void)cfg;
          if (dev->resource_count != 4u) return (os_result){ OS_CONFIG_CONFLICT, OS_DOMAIN_PLATFORM, 0u, 1u };
          r = os_device_irq_enable(dev);
          if (r.code != OS_OK) return r;
          r = os_device_dma_reserve(dev);
          if (r.code != OS_OK) return r;
          os_device_dma_release(dev);
          return OS_RESULT_OK;
        }
        OS_DRIVER_NO_MMIO_EX(fake_sdmmc_driver, struct fake_sdmmc_hw_config, fake_sdmmc_probe, 0u, 1u);

        extern const os_platform_boot_desc g_os_platform_boot_desc;

        int main(void)
        {
          os_result res = os_platform_boot(g_os_platform_boot_desc.default_dtb,
                                           g_os_platform_boot_desc.default_dtb_size,
                                           &g_os_platform_boot_desc);
          if (res.code != OS_OK)
            {
              fprintf(stderr, "4-provider boot failed: code=%u domain=%u err=%s\n",
                      res.code, res.domain, os_platform_last_boot_error());
              return 50;
            }
          if (g_clk_seen != 101u || g_pin_seen != 202u ||
              g_irq_seen != 303u || g_dma_seen != 404u)
            {
              fprintf(stderr, "4-provider decoded config mismatch: clk=%u pin=%u irq=%u dma=%u\n",
                      g_clk_seen, g_pin_seen, g_irq_seen, g_dma_seen);
              return 51;
            }
          return 0;
        }
        """, new UTF8Encoding(false));

    CompileAndRunHostHarness(clang, nuttxRoot, stubInc, outAllProvDir, harnessC, harnessExe, [], workDir, roundtripExe);
}

static void CompileAndRunHostHarness(
    string clang,
    string nuttxRoot,
    string stubInc,
    string outDir,
    string harnessC,
    string harnessExe,
    IReadOnlyList<string> runArgs,
    string workDir,
    string roundtripExe)
{
    string fwCPath = Path.Combine(outDir, "generated", "typed", "typed_firmware.c");
    string defaultDtbCPath = Path.Combine(outDir, "generated", "typed", "default_dtb.c");
    string hostInclude = Path.Combine(nuttxRoot, "drivers", "typed", "tests", "host_include");
    string libExt = OperatingSystem.IsWindows() ? ".lib" : ".a";
    string libPrefix = OperatingSystem.IsWindows() ? "" : "lib";
    string cBuildDir = Path.Combine(workDir, "c-build");
    if (!Directory.Exists(cBuildDir))
    {
        string? fallbackDir = Path.GetDirectoryName(Path.GetFullPath(roundtripExe));
        if (!string.IsNullOrEmpty(fallbackDir) &&
            File.Exists(Path.Combine(fallbackDir, $"{libPrefix}typed_firmware_core{libExt}")) &&
            File.Exists(Path.Combine(fallbackDir, $"{libPrefix}typed_host_time_stub{libExt}")) &&
            File.Exists(Path.Combine(fallbackDir, $"{libPrefix}typed_host_runtime{libExt}")))
        {
            cBuildDir = fallbackDir;
        }
        else
        {
            _ = BuildRoundtripExe(Path.GetFullPath(Path.Combine(nuttxRoot, "..")), workDir);
        }
    }

    var ccArgs = new List<string>
    {
        "-std=c11",
        "-O1",
        "-D_CRT_SECURE_NO_WARNINGS",
        "-Wall",
        "-Wextra",
        "-Werror"
    };

    if (OperatingSystem.IsWindows())
    {
        string ninjaPath = Path.Combine(cBuildDir, "build.ninja");
        if (File.Exists(ninjaPath))
        {
            string ninjaText = File.ReadAllText(ninjaPath);
            if (ninjaText.Contains("--dependent-lib=msvcrtd", StringComparison.Ordinal))
                ccArgs.AddRange(["-D_DEBUG", "-D_DLL", "-D_MT", "-Xclang", "--dependent-lib=msvcrtd"]);
            else if (ninjaText.Contains("--dependent-lib=libcmtd", StringComparison.Ordinal))
                ccArgs.AddRange(["-D_DEBUG", "-D_MT", "-Xclang", "--dependent-lib=libcmtd"]);
            else if (ninjaText.Contains("--dependent-lib=libcmt", StringComparison.Ordinal))
                ccArgs.AddRange(["-D_MT", "-Xclang", "--dependent-lib=libcmt"]);
            else if (ninjaText.Contains("--dependent-lib=msvcrt", StringComparison.Ordinal))
                ccArgs.AddRange(["-D_DLL", "-D_MT", "-Xclang", "--dependent-lib=msvcrt"]);
        }
    }

    string cmakeCachePath = Path.Combine(cBuildDir, "CMakeCache.txt");
    if (File.Exists(cmakeCachePath))
    {
        string cacheText = File.ReadAllText(cmakeCachePath);
        if (cacheText.Contains("TYPED_HOST_ENABLE_ASAN:BOOL=ON", StringComparison.Ordinal) ||
            cacheText.Contains("TYPED_HOST_ENABLE_FUZZER:BOOL=ON", StringComparison.Ordinal))
        {
            ccArgs.Add("-fsanitize=address");
            if (OperatingSystem.IsWindows())
            {
                string asanDllDst = Path.Combine(Path.GetDirectoryName(harnessExe)!, "clang_rt.asan_dynamic-x86_64.dll");
                if (!File.Exists(asanDllDst))
                {
                    string asanDllSrc = Path.Combine(cBuildDir, "clang_rt.asan_dynamic-x86_64.dll");
                    if (!File.Exists(asanDllSrc))
                    {
                        var (rtRc, rtOut, _) = RunProcess(clang, ["-print-runtime-dir"]);
                        if (rtRc == 0)
                        {
                            string rtDir = rtOut.Trim();
                            foreach (string candDir in new[] { rtDir, Path.Combine(rtDir, "..", "windows") })
                            {
                                string candDll = Path.Combine(candDir, "clang_rt.asan_dynamic-x86_64.dll");
                                if (File.Exists(candDll))
                                {
                                    asanDllSrc = candDll;
                                    break;
                                }
                            }
                        }
                    }

                    if (File.Exists(asanDllSrc))
                    {
                        File.Copy(asanDllSrc, asanDllDst);
                    }
                }
            }
        }
    }

    ccArgs.AddRange([
        "-I", outDir,
        "-I", stubInc,
        "-I", hostInclude,
        "-I", nuttxRoot,
        harnessC,
        fwCPath,
        defaultDtbCPath,
        Path.Combine(cBuildDir, $"{libPrefix}typed_firmware_core{libExt}"),
        Path.Combine(cBuildDir, $"{libPrefix}typed_host_time_stub{libExt}"),
        Path.Combine(cBuildDir, $"{libPrefix}typed_host_runtime{libExt}"),
        "-o", harnessExe
    ]);

    var (ccRc, ccOut, ccErr) = RunProcess(clang, ccArgs);
    Assert(ccRc == 0, $"Host clang compile of {harnessC} failed:\n{ccOut}\n{ccErr}");

    var (runRc, runOut, runErr) = RunProcess(harnessExe, runArgs);
    Assert(runRc == 0, $"Host C verification {harnessExe} failed (rc={runRc}):\n{runOut}\n{runErr}");
}

static void CopyDirectory(string source, string dest)
{
    Directory.CreateDirectory(dest);
    foreach (string dir in Directory.GetDirectories(source, "*", SearchOption.AllDirectories))
        Directory.CreateDirectory(Path.Combine(dest, Path.GetRelativePath(source, dir)));
    foreach (string file in Directory.GetFiles(source, "*", SearchOption.AllDirectories))
        File.Copy(file, Path.Combine(dest, Path.GetRelativePath(source, file)), overwrite: true);
}

static void AssertNodeTreeParity(JsonElement csNode, JsonElement cNode)
{
    Assert(csNode.GetProperty("name").GetString() == cNode.GetProperty("name").GetString(), "Node name parity failed.");
    Assert(csNode.GetProperty("path").GetString() == cNode.GetProperty("path").GetString(), "Node path parity failed.");

    var csProps = csNode.GetProperty("properties").EnumerateObject().ToDictionary(p => p.Name, p => p.Value, StringComparer.Ordinal);
    var cProps = cNode.GetProperty("properties").EnumerateObject().ToDictionary(p => p.Name, p => p.Value, StringComparer.Ordinal);
    Assert(csProps.Keys.OrderBy(k => k, StringComparer.Ordinal).SequenceEqual(cProps.Keys.OrderBy(k => k, StringComparer.Ordinal)),
        $"Property keys mismatch at '{csNode.GetProperty("path").GetString()}'.");

    foreach (var (name, csProp) in csProps)
    {
        var cProp = cProps[name];
        Assert(csProp.GetProperty("length").GetUInt32() == cProp.GetProperty("length").GetUInt32(),
            $"Property '{name}' length mismatch.");
        string csType = csProp.GetProperty("type").GetString()!;
        switch (csType)
        {
            case "string":
                Assert(csProp.GetProperty("value").GetString() == cProp.GetProperty("string").GetString(), $"String '{name}' mismatch.");
                break;
            case "u32":
                Assert(csProp.GetProperty("value").GetUInt32() == cProp.GetProperty("u32").GetUInt32(), $"u32 '{name}' mismatch.");
                break;
            case "u64":
                Assert(csProp.GetProperty("value").GetUInt64() == cProp.GetProperty("u64").GetUInt64(), $"u64 '{name}' mismatch.");
                break;
            case "empty":
                Assert(cProp.GetProperty("length").GetUInt32() == 0u, $"empty '{name}' mismatch.");
                break;
            case "cells":
            case "bytes":
                Assert(csProp.GetProperty("hex").GetString() == cProp.GetProperty("hex").GetString(), $"bytes '{name}' mismatch.");
                break;
        }
    }

    var csChildren = csNode.GetProperty("nodes").EnumerateObject().ToArray();
    var cChildren = cNode.GetProperty("nodes").EnumerateObject().ToArray();
    Assert(csChildren.Select(x => x.Name).SequenceEqual(cChildren.Select(x => x.Name)),
        $"Child node order mismatch at '{csNode.GetProperty("path").GetString()}'.");
    for (int i = 0; i < csChildren.Length; i++)
        AssertNodeTreeParity(csChildren[i].Value, cChildren[i].Value);
}

static string ResolveRepoRoot(string[] argv)
{
    for (int i = 0; i < argv.Length; i++)
    {
        if (!argv[i].StartsWith("--", StringComparison.Ordinal) &&
            Directory.Exists(Path.Combine(argv[i], "modules")) &&
            Directory.Exists(Path.Combine(argv[i], "nuttx")))
        {
            return Path.GetFullPath(argv[i]);
        }
    }

    string cur = Directory.GetCurrentDirectory();
    if (Directory.Exists(Path.Combine(cur, "modules")) && Directory.Exists(Path.Combine(cur, "nuttx")))
        return Path.GetFullPath(cur);

    string candidate = Path.GetFullPath(Path.Combine(AppContext.BaseDirectory, "..", "..", "..", "..", ".."));
    if (Directory.Exists(Path.Combine(candidate, "modules")) && Directory.Exists(Path.Combine(candidate, "nuttx")))
        return candidate;

    throw new DirectoryNotFoundException("Could not locate repository root containing 'nuttx' and 'modules'.");
}

static string? ReadArgOption(string[] argv, string name)
{
    for (int i = 0; i + 1 < argv.Length; i++)
    {
        if (string.Equals(argv[i], name, StringComparison.Ordinal))
            return Path.GetFullPath(argv[i + 1]);
    }
    return null;
}

static string RequireTool(string toolName)
{
    var psi = new ProcessStartInfo(toolName, "--version")
    {
        RedirectStandardOutput = true,
        RedirectStandardError = true,
        UseShellExecute = false
    };
    using var proc = Process.Start(psi) ?? throw new InvalidOperationException($"Required tool '{toolName}' not found on PATH.");
    proc.WaitForExit();
    if (proc.ExitCode != 0)
        throw new InvalidOperationException($"Required tool '{toolName}' failed --version check.");
    return toolName;
}

static string BuildCliDll(string repoRoot, string workDir)
{
    string artDir = Path.Combine(workDir, "cli-art");
    string cliCsproj = Path.Combine(repoRoot, "nuttx", "tools", "CSConfig", "Cli", "CSConfig.Cli.csproj");
    var (rc, stdout, stderr) = RunProcess("dotnet", ["build", cliCsproj, "-c", "Release", "--artifacts-path", artDir, "--disable-build-servers"]);
    Assert(rc == 0, $"Building CSConfig.Cli failed:\n{stdout}\n{stderr}");
    return Path.Combine(artDir, "bin", "CSConfig.Cli", "release", "CSConfig.Cli.dll");
}

static string BuildRoundtripExe(string repoRoot, string workDir)
{
    string testsDir = Path.Combine(repoRoot, "nuttx", "drivers", "typed", "tests");
    string cBuildDir = Path.Combine(workDir, "c-build");
    var (cfgRc, cfgOut, cfgErr) = RunProcess("cmake", ["-S", testsDir, "-B", cBuildDir, "-G", "Ninja", "-DCMAKE_C_COMPILER=clang"]);
    Assert(cfgRc == 0, $"CMake configure failed:\n{cfgOut}\n{cfgErr}");
    var (bldRc, bldOut, bldErr) = RunProcess("cmake", ["--build", cBuildDir, "--target", "typed_dtb_roundtrip", "typed_firmware_core", "typed_host_time_stub", "typed_host_runtime"]);
    Assert(bldRc == 0, $"CMake build failed:\n{bldOut}\n{bldErr}");
    string exeName = OperatingSystem.IsWindows() ? "typed_dtb_roundtrip.exe" : "typed_dtb_roundtrip";
    return Path.Combine(cBuildDir, exeName);
}

static (int ExitCode, string Stdout, string Stderr) RunProcess(string fileName, IReadOnlyList<string> arguments)
{
    var psi = new ProcessStartInfo(fileName)
    {
        RedirectStandardOutput = true,
        RedirectStandardError = true,
        UseShellExecute = false
    };
    foreach (string arg in arguments)
        psi.ArgumentList.Add(arg);

    using var proc = Process.Start(psi) ?? throw new InvalidOperationException($"Failed to start '{fileName}'.");
    var outTask = proc.StandardOutput.ReadToEndAsync();
    var errTask = proc.StandardError.ReadToEndAsync();
    proc.WaitForExit();
    Task.WaitAll(outTask, errTask);
    return (proc.ExitCode, outTask.Result, errTask.Result);
}

// ============================================================================
// Test Stubs & Board Fixtures
// ============================================================================
internal sealed class FakeBlockChip : IChip
{
    public static readonly FakeBlockChip Instance = new();

    private static readonly IReadOnlyDictionary<string, string> IdentityMap = new Dictionary<string, string>(StringComparer.Ordinal)
    {
        ["arch_family"] = "stm32h7",
        ["chip_id"] = "stm32h7",
        ["part"] = "STM32H723ZGT6",
        ["nuttx_part"] = "STM32H723ZG",
        ["package"] = "LQFP144",
        ["core"] = "cortex-m7",
        ["isa"] = "thumb",
        ["cpu_flags"] = "-mcpu=cortex-m7 -mthumb",
        ["flash_base"] = "0x08000000",
        ["flash_bytes"] = "1048576",
        ["ram_base"] = "0x24000000",
        ["ram_bytes"] = "327680"
    };

    private static readonly IReadOnlyList<MemoryWindow> Windows =
    [
        // DTCM: unreachable by Master 6 & 7
        new MemoryWindow("DTCM", 0x20000000UL, 0x20000000UL, 128 * 1024UL, MasterMask: 0x01UL, MemoryAccess.ReadWrite, CachePolicy.None, 0u),
        // AXI_SRAM: default .bss RAM window (ram_base = 0x24000000), reachable by Master 6 & 7
        new MemoryWindow("AXI_SRAM", 0x24000000UL, 0x24000000UL, 320 * 1024UL, MasterMask: (1UL << 6) | (1UL << 7), MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32u),
        // SRAM2: reachable by Master 6 & 7, but NOT the default .bss ram_base window!
        new MemoryWindow("SRAM2", 0x30000000UL, 0x30000000UL, 32 * 1024UL, MasterMask: (1UL << 6) | (1UL << 7), MemoryAccess.ReadWrite, CachePolicy.None, 0u),
        new MemoryWindow("FLASH", 0x08000000UL, 0x08000000UL, 1024 * 1024UL, MasterMask: (1UL << 6) | (1UL << 7), MemoryAccess.ReadExecute, CachePolicy.WriteThrough, 32u)
    ];

    public string Name => "STM32H723ZGT6";
    public string Architecture => "arm";
    public IReadOnlyDictionary<string, string> Identity => IdentityMap;
    public IReadOnlyList<MemoryWindow> MemoryWindows => Windows;
    public IReadOnlyList<IProviderNode> Providers => [];
}

internal sealed class ReadOnlyDefaultRamChip : IChip
{
    public static readonly ReadOnlyDefaultRamChip Instance = new();

    private static readonly IReadOnlyDictionary<string, string> IdentityMap = new Dictionary<string, string>(StringComparer.Ordinal)
    {
        ["arch_family"] = "stm32h7",
        ["chip_id"] = "stm32h7",
        ["part"] = "STM32H723ZGT6",
        ["nuttx_part"] = "STM32H723ZG",
        ["core"] = "cortex-m7",
        ["isa"] = "thumb",
        ["cpu_flags"] = "-mcpu=cortex-m7 -mthumb",
        ["flash_base"] = "0x08000000",
        ["flash_bytes"] = "1048576",
        ["ram_base"] = "0x24000000",
        ["ram_bytes"] = "327680"
    };

    private static readonly IReadOnlyList<MemoryWindow> Windows =
    [
        // Default ram_base (0x24000000) is erroneously ReadExecute only, while SRAM2 is ReadWrite
        new MemoryWindow("RO_RAM", 0x24000000UL, 0x24000000UL, 320 * 1024UL, MasterMask: 1UL << 7, MemoryAccess.ReadExecute, CachePolicy.None, 0u),
        new MemoryWindow("SRAM2", 0x30000000UL, 0x30000000UL, 32 * 1024UL, MasterMask: 1UL << 7, MemoryAccess.ReadWrite, CachePolicy.None, 0u)
    ];

    public string Name => "STM32H723ZGT6";
    public string Architecture => "arm";
    public IReadOnlyDictionary<string, string> Identity => IdentityMap;
    public IReadOnlyList<MemoryWindow> MemoryWindows => Windows;
    public IReadOnlyList<IProviderNode> Providers => [];
}

internal sealed class FakeClockPlan : IClockPlan
{
    public static readonly FakeClockPlan Instance = new();
    public ulong SystemClockHz => 550_000_000UL;
    public CValue Config => CNull.Value;
    public SourceRef? Source => new("devicetree/board.cs", "Clock");
    public void Validate(ValidationContext ctx, IChip chip) { }
}

internal sealed record FakeSdmmcSlotNode : SdmmcSlotNodeBase
{
    public const uint Max25BitSectorAlignedBytes = 0x01FFFE00u; // 65535u * 512u
    public static readonly CType ConfigStructType = new("fake_sdmmc_driver_config_t", "<fake_sdmmc.h>");

    public static readonly CValue ConfigPrototype = new CStruct(
        ConfigStructType,
        [
            new CField("instance_id", new CInt(1u, CIntKind.U32)),
            new CField("bus_width", MapBusWidth(SdmmcBusWidth.Width4Bit)),
            new CField("media_policy", MapMediaPolicy(SdmmcMediaPolicy.SdOnly)),
            new CField("removable", new CBool(true))
        ]);

    public static readonly DriverRef DriverDef = new(
        Symbol: "fake_sdmmc_driver",
        Compatible: "test,fake-sdmmc",
        Header: "<fake_sdmmc.h>",
        ConfigSymbol: "STM32H7_UART",
        Family: BlockFamily.Ref,
        ConfigSchema: ConfigPrototype,
        SupportedMasterMask: (1UL << 6) | (1UL << 7) | (1UL << 15),
        SupportsPoll: true,
        SupportsIrq: true,
        SupportsDma: true);

    private readonly IChip chip;
    private readonly uint instanceId;
    private readonly uint idmaMaster;
    private readonly SdmmcBusWidth busWidth;
    private readonly TransportMode transport;
    private readonly string? bounceDomain;

    public FakeSdmmcSlotNode(
        string name,
        IChip chip,
        uint instanceId = 2u,
        uint idmaMasterId = 7u,
        uint maxHz = 50_000_000u,
        SdmmcBusWidth busWidth = SdmmcBusWidth.Width4Bit,
        SdmmcMediaPolicy media = SdmmcMediaPolicy.SdOnly,
        bool removable = true,
        bool supports1v8Signaling = false,
        TransportMode transport = TransportMode.Dma,
        uint? bounceSectors = null,
        string? bounceMemoryDomain = null)
        : base(name)
    {
        this.chip = chip;
        this.instanceId = instanceId;
        this.idmaMaster = idmaMasterId;
        this.busWidth = busWidth;
        this.transport = transport;
        this.bounceDomain = bounceMemoryDomain;
        MaxHz = maxHz;
        Media = media;
        Removable = removable;
        Supports1v8Signaling = supports1v8Signaling;
        BounceSectors = bounceSectors;
    }

    public override DriverRef Driver => DriverDef;
    public override TransportMode Transport => transport;
    public override SdmmcBusWidth BusWidth => busWidth;
    protected override IChip? Chip => chip;
    public override string? BounceMemoryDomain => bounceDomain;
    protected override uint? TxDmaMasterId => Transport == TransportMode.Dma ? idmaMaster : null;
    protected override uint? RxDmaMasterId => Transport == TransportMode.Dma ? idmaMaster : null;
    protected override ushort TxDmaAlignBytes => 4;
    protected override ushort RxDmaAlignBytes => 4;
    protected override uint TxDmaMaxStepBytes => Max25BitSectorAlignedBytes;
    protected override uint RxDmaMaxStepBytes => Max25BitSectorAlignedBytes;
    public override IEnumerable<ResourceUse> Resources => [];

    public override CValue HwConfig => new CStruct(
        ConfigStructType,
        [
            new CField("instance_id", new CInt(instanceId, CIntKind.U32)),
            new CField("bus_width", MapBusWidth(BusWidth)),
            new CField("media_policy", MapMediaPolicy(Media)),
            new CField("removable", new CBool(Removable))
        ]);

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

internal sealed record NoDmaCapBlockNode : BlockNodeBase
{
    private static readonly DriverRef CpuOnlyDriver = new(
        Symbol: "cpu_only_blk_driver",
        Compatible: "test,cpu-only-blk",
        Header: "<fake_sdmmc.h>",
        ConfigSymbol: "STM32H7_UART",
        Family: BlockFamily.Ref,
        SupportsPoll: true,
        SupportsIrq: true,
        SupportsDma: false);

    private readonly IChip chip;
    private readonly TransportMode transport;

    public NoDmaCapBlockNode(string name, IChip chip, TransportMode transport)
        : base(name)
    {
        this.chip = chip;
        this.transport = transport;
        MaxHz = 25_000_000u;
        BounceSectors = 0u;
    }

    public override DriverRef Driver => CpuOnlyDriver;
    public override TransportMode Transport => transport;
    protected override IChip? Chip => chip;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => CNull.Value;
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

internal sealed record CustomDmaParamsBlockNode : BlockNodeBase
{
    private readonly IChip chip;
    private readonly TransportMode transport;
    private readonly uint? txMaster;
    private readonly uint? rxMaster;
    private readonly ushort txAlign;
    private readonly ushort rxAlign;
    private readonly uint txMaxStep;
    private readonly uint rxMaxStep;

    public CustomDmaParamsBlockNode(
        string name,
        IChip chip,
        TransportMode transport,
        uint? txMaster,
        uint? rxMaster,
        ushort txAlign = 4,
        ushort rxAlign = 4,
        uint txMaxStep = 0x01FFFE00u,
        uint rxMaxStep = 0x01FFFE00u,
        uint bounceSectors = 8u)
        : base(name)
    {
        this.chip = chip;
        this.transport = transport;
        this.txMaster = txMaster;
        this.rxMaster = rxMaster;
        this.txAlign = txAlign;
        this.rxAlign = rxAlign;
        this.txMaxStep = txMaxStep;
        this.rxMaxStep = rxMaxStep;
        MaxHz = 25_000_000u;
        BounceSectors = bounceSectors;
    }

    public override DriverRef Driver => FakeSdmmcSlotNode.DriverDef;
    public override TransportMode Transport => transport;
    protected override IChip? Chip => chip;
    protected override uint? TxDmaMasterId => txMaster;
    protected override uint? RxDmaMasterId => rxMaster;
    protected override ushort TxDmaAlignBytes => txAlign;
    protected override ushort RxDmaAlignBytes => rxAlign;
    protected override uint TxDmaMaxStepBytes => txMaxStep;
    protected override uint RxDmaMaxStepBytes => rxMaxStep;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => FakeSdmmcSlotNode.ConfigPrototype;
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

internal sealed record PlainBlockNodeWithoutExtraSym : BlockNodeBase
{
    private readonly IChip chip;

    public PlainBlockNodeWithoutExtraSym(string name, IChip chip)
        : base(name)
    {
        this.chip = chip;
        MaxHz = 50_000_000u;
        BounceSectors = 8u;
    }

    public override DriverRef Driver => FakeSdmmcSlotNode.DriverDef;
    public override TransportMode Transport => TransportMode.Dma;
    protected override IChip? Chip => chip;
    protected override uint? TxDmaMasterId => 7u;
    protected override uint? RxDmaMasterId => 7u;
    protected override uint TxDmaMaxStepBytes => FakeSdmmcSlotNode.Max25BitSectorAlignedBytes;
    protected override uint RxDmaMaxStepBytes => FakeSdmmcSlotNode.Max25BitSectorAlignedBytes;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => new CStruct(
        FakeSdmmcSlotNode.ConfigStructType,
        [
            new CField("instance_id", new CInt(2u, CIntKind.U32)),
            new CField("bus_width", SdmmcSlotNodeBase.MapBusWidth(SdmmcBusWidth.Width4Bit)),
            new CField("media_policy", SdmmcSlotNodeBase.MapMediaPolicy(SdmmcMediaPolicy.SdOnly)),
            new CField("removable", new CBool(true))
        ]);
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

internal sealed class SingleDeviceTestBoard(
    IChip chip,
    IDeviceNode device,
    Aliases? aliases = null,
    Chosen? chosen = null) : BoardDefinition
{
    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => chip;
    public override IClockPlan Clock => FakeClockPlan.Instance;
    public override IEnumerable<IDeviceNode> Devices => [device];
    public override Aliases Aliases => aliases ?? Aliases.Empty;
    public override Chosen Chosen => chosen ?? new();
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

internal sealed class MultiDeviceTestBoard(
    IChip chip,
    IReadOnlyList<IDeviceNode> devices,
    Aliases? aliases = null,
    Chosen? chosen = null) : BoardDefinition
{
    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => chip;
    public override IClockPlan Clock => FakeClockPlan.Instance;
    public override IEnumerable<IDeviceNode> Devices => devices;
    public override Aliases Aliases => aliases ?? Aliases.Empty;
    public override Chosen Chosen => chosen ?? new();
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

internal sealed record UnhandledTestChosenPolicy(SourceRef? Source = null) : IChosenPolicy;

internal sealed class FatalDevicesWithUnhandledPolicyBoard : BoardDefinition
{
    public override string Name => "fatal-devices-unhandled-policy";
    public override IChip Chip => FakeBlockChip.Instance;
    public override IClockPlan Clock => FakeClockPlan.Instance;
    public override IEnumerable<IDeviceNode> Devices => null!;
    public override Chosen Chosen => new() { Policies = [new UnhandledTestChosenPolicy()] };
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

internal class InheritedChosenVfsMainBoard : BoardDefinition
{
    public override string Name => "inh-vfs-main";
    public override IChip Chip => FakeBlockChip.Instance;
    public override IClockPlan Clock => FakeClockPlan.Instance;
    public override IEnumerable<IDeviceNode> Devices =>
        [new FakeSdmmcSlotNode("sd0", FakeBlockChip.Instance, transport: TransportMode.Dma, bounceSectors: 8u)];
    public override Aliases Aliases => [Alias.Required("sdcard", "sd0")];
    public override Chosen Chosen => new() { Policies = [PosixVfs.Block("sd0")] };
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

internal sealed class InheritedChosenVfsDerivedBoard : DerivedBoard<InheritedChosenVfsMainBoard>
{
    public override string Name => "inh-vfs-derived";
    public override IEnumerable<IDeviceNode> Devices => [Base.Device("sd0")];
}

internal sealed class CustomFirmwareBoard(FirmwareDecl firmware, IReadOnlyList<IDeviceNode>? devices = null) : BoardDefinition
{
    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => FakeBlockChip.Instance;
    public override IClockPlan Clock => FakeClockPlan.Instance;
    public override IEnumerable<IDeviceNode> Devices => devices ?? [];
    public override FirmwareDecl Firmware => firmware;
}

internal sealed class LazyFirmwareBoard(Func<FirmwareDecl> factory) : BoardDefinition
{
    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => FakeBlockChip.Instance;
    public override IClockPlan Clock => FakeClockPlan.Instance;
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => factory();
}

internal class EmptyMainBoardForDerived : BoardDefinition
{
    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => FakeBlockChip.Instance;
    public override IClockPlan Clock => FakeClockPlan.Instance;
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

internal sealed class UnreservedSdmmcDerivedBoard : DerivedBoard<EmptyMainBoardForDerived>
{
    public override string Name => "unreserved-sdmmc";
    public override IEnumerable<IDeviceNode> Devices =>
        [new FakeSdmmcSlotNode("sd0", FakeBlockChip.Instance)];
}

internal class IrqReservedSdmmcMainBoard : BoardDefinition
{
    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => FakeBlockChip.Instance;
    public override IClockPlan Clock => FakeClockPlan.Instance;
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        AlsoSupport = [SdmmcSlotNodeBase.Support(FakeSdmmcSlotNode.DriverDef, maxDevices: 1, transport: TransportMode.Irq)]
    };
}

internal sealed class DmaDerivedOnIrqMainBoard : DerivedBoard<IrqReservedSdmmcMainBoard>
{
    public override string Name => "dma-on-irq";
    public override IEnumerable<IDeviceNode> Devices =>
        [new FakeSdmmcSlotNode("sd0", FakeBlockChip.Instance, transport: TransportMode.Dma, bounceSectors: 0)];
}

internal class ForgedRawSupportWithoutOsSdmmcMainBoard : BoardDefinition
{
    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => FakeBlockChip.Instance;
    public override IClockPlan Clock => FakeClockPlan.Instance;
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        AlsoSupport =
        [
            new DriverSupport(
                FakeSdmmcSlotNode.DriverDef,
                MaxDevices: 1,
                Budgets: new Dictionary<string, uint> { ["devices"] = 1u, ["bounceBytes"] = 4096u },
                ExtraConfigSymbols: ["OS_DMA"],
                RequestedTransports: [TransportMode.Dma])
        ]
    };
}

internal sealed class DmaDerivedOnForgedRawSupportBoard : DerivedBoard<ForgedRawSupportWithoutOsSdmmcMainBoard>
{
    public override string Name => "missing-os-sdmmc";
    public override IEnumerable<IDeviceNode> Devices =>
        [new FakeSdmmcSlotNode("sd0", FakeBlockChip.Instance, transport: TransportMode.Dma, bounceSectors: 8)];
}

internal class SmallBounceReservedSdmmcMainBoard : BoardDefinition
{
    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => FakeBlockChip.Instance;
    public override IClockPlan Clock => FakeClockPlan.Instance;
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        AlsoSupport = [SdmmcSlotNodeBase.Support(FakeSdmmcSlotNode.DriverDef, maxDevices: 1, transport: TransportMode.Dma, bounceSectors: 4)]
    };
}

internal sealed class ExcessBounceDerivedBoard : DerivedBoard<SmallBounceReservedSdmmcMainBoard>
{
    public override string Name => "excess-bounce";
    public override IEnumerable<IDeviceNode> Devices =>
        [new FakeSdmmcSlotNode("sd0", FakeBlockChip.Instance, transport: TransportMode.Dma, bounceSectors: 8)];
}

internal sealed class ExcessDevicesDerivedBoard : DerivedBoard<SmallBounceReservedSdmmcMainBoard>
{
    public override string Name => "excess-devices";
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeSdmmcSlotNode("sd0", FakeBlockChip.Instance, instanceId: 1u, transport: TransportMode.Dma, bounceSectors: 2),
        new FakeSdmmcSlotNode("sd1", FakeBlockChip.Instance, instanceId: 2u, transport: TransportMode.Dma, bounceSectors: 2)
    ];
    public override Chosen Chosen => new() { Policies = [PosixVfs.Block("sd0"), PosixVfs.Block("sd1")] };
}

internal sealed class NamedDomainDerivedOnUnpinnedMainBoard : DerivedBoard<SmallBounceReservedSdmmcMainBoard>
{
    public override string Name => "named-on-unpinned";
    public override IEnumerable<IDeviceNode> Devices =>
        [new FakeSdmmcSlotNode("sd0", FakeBlockChip.Instance, transport: TransportMode.Dma, bounceSectors: 2, bounceMemoryDomain: "AXI_SRAM")];
}

internal class SmallPinnedDomainMainBoard : BoardDefinition
{
    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => FakeBlockChip.Instance;
    public override IClockPlan Clock => FakeClockPlan.Instance;
    public override IEnumerable<IDeviceNode> Devices =>
        [new FakeSdmmcSlotNode("sd0", FakeBlockChip.Instance, transport: TransportMode.Dma, bounceSectors: 4, bounceMemoryDomain: "AXI_SRAM")];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        Capacity = [BlockFamily.Max(devices: 1, bounceSectors: 16)]
    };
}

internal sealed class OversizedNamedDomainDerivedBoard : DerivedBoard<SmallPinnedDomainMainBoard>
{
    public override string Name => "oversized-named-domain";
    public override IEnumerable<IDeviceNode> Devices =>
        [new FakeSdmmcSlotNode("sd0", FakeBlockChip.Instance, transport: TransportMode.Dma, bounceSectors: 8, bounceMemoryDomain: "AXI_SRAM")];
}

internal class PositiveMainSdmmcBoard : BoardDefinition
{
    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => FakeBlockChip.Instance;
    public override IClockPlan Clock => FakeClockPlan.Instance;

    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeSdmmcSlotNode(
            "sd0",
            FakeBlockChip.Instance,
            instanceId: 2u,
            idmaMasterId: 7u,
            maxHz: 50_000_000u,
            busWidth: SdmmcBusWidth.Width4Bit,
            media: SdmmcMediaPolicy.SdOnly,
            removable: true,
            transport: TransportMode.Dma,
            bounceSectors: 8u)
    ];

    public override Aliases Aliases =>
    [
        Alias.Required("sdcard", "sd0")
    ];

    public override Chosen Chosen => new()
    {
        Policies = [PosixVfs.Block("sd0")]
    };

    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        AlsoSupport =
        [
            SdmmcSlotNodeBase.Support(FakeSdmmcSlotNode.DriverDef, maxDevices: 1, transport: TransportMode.Dma, bounceSectors: 16)
        ],
        OptionalAliases =
        [
            ("emmc_boot", BlockFamily.Ref)
        ]
    };
}

internal sealed class PositiveMainSdmmcBiggerBounceBoard : PositiveMainSdmmcBoard
{
    public override FirmwareDecl Firmware => base.Firmware with
    {
        Capacity = [BlockFamily.Max(devices: 2, bounceSectors: 32)]
    };
}

internal sealed class PositiveDerivedDualSdmmcBoard : DerivedBoard<PositiveMainSdmmcBoard>
{
    public override string Name => "derived-dual-emmc";

    public override IEnumerable<IDeviceNode> Devices =>
    [
        ..Base.Devices,
        new FakeSdmmcSlotNode(
            "emmc0",
            FakeBlockChip.Instance,
            instanceId: 1u,
            idmaMasterId: 6u,
            maxHz: 52_000_000u,
            busWidth: SdmmcBusWidth.Width8Bit,
            media: SdmmcMediaPolicy.EmmcOnly,
            removable: false,
            transport: TransportMode.Dma,
            bounceSectors: 16u)
    ];

    public override Aliases Aliases =>
    [
        ..Base.Aliases.ToBindings(),
        Alias.Bind("emmc_boot", "emmc0")
    ];

    public override Chosen Chosen => new()
    {
        Policies = [..Base.Chosen.Policies, PosixVfs.Block("emmc0", "/dev/storage/mmc0")]
    };
}

internal sealed class NullVfsPathBlockBoard : BoardDefinition
{
    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => FakeBlockChip.Instance;
    public override IClockPlan Clock => FakeClockPlan.Instance;

    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeSdmmcSlotNode(
            "sd0",
            FakeBlockChip.Instance,
            transport: TransportMode.Dma,
            bounceSectors: 8u)
    ];

    public override Aliases Aliases => [Alias.Required("sdcard", "sd0")];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

internal sealed record FakeSpiBusDeviceNode : SpiBusNodeBase
{
    private static readonly DriverRef SpiDriverDef = new(
        Symbol: "fake_spi_driver",
        Compatible: "test,fake-spi",
        Header: "<fake_spi.h>",
        ConfigSymbol: "STM32H7_UART",
        Family: SpiFamily.Ref,
        SupportsPoll: true,
        SupportsIrq: true,
        SupportsDma: true);

    private readonly IChip chip;

    public FakeSpiBusDeviceNode(string name, IChip chip)
        : base(name)
    {
        this.chip = chip;
        MaxHz = 20_000_000u;
        MaxSessions = 4u;
    }

    public override DriverRef Driver => SpiDriverDef;
    public override TransportMode Transport => TransportMode.Irq;
    protected override IChip? Chip => chip;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => CNull.Value;
    public override ResourceUse BuildCsPinResource(IPin csPin, bool activeLow, SourceRef ownerSource) =>
        throw new NotSupportedException();
    public override uint GetCsPinHandle(IPin csPin, bool activeLow, SourceRef ownerSource) => 0u;
    public override void ValidateCsPin(IPin csPin, SourceRef ownerSource, ValidationContext ctx) { }
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

internal class ExtWindowMainTestBoard(bool includeExtWindow, bool useMaster15) : BoardDefinition
{
    public ExtWindowMainTestBoard() : this(includeExtWindow: false, useMaster15: false) { }

    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => FakeBlockChip.Instance;
    public override IClockPlan Clock => FakeClockPlan.Instance;
    public override IReadOnlyList<MemoryWindow> ExternalMemoryWindows => includeExtWindow
        ? [new MemoryWindow("EXT_SDRAM", 0xC0000000UL, 0xC0000000UL, 8 * 1024 * 1024UL,
               MasterMask: 1UL << 15, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32u)]
        : [];
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeSdmmcSlotNode(
            "sd0",
            FakeBlockChip.Instance,
            idmaMasterId: useMaster15 ? 15u : 7u,
            transport: TransportMode.Dma,
            bounceSectors: 0u /* Tier-2B */)
    ];
    public override Chosen Chosen => new() { Policies = [PosixVfs.Block("sd0")] };
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

internal sealed class ExtWindowDerivedTestBoard : DerivedBoard<ExtWindowMainTestBoard>
{
    public override string Name => "ext-win-derived";
    public override IReadOnlyList<MemoryWindow> ExternalMemoryWindows =>
    [
        new MemoryWindow("EXT_SDRAM", 0xC0000000UL, 0xC0000000UL, 8 * 1024 * 1024UL,
            MasterMask: 1UL << 15, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32u)
    ];
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeSdmmcSlotNode(
            "sd0",
            FakeBlockChip.Instance,
            idmaMasterId: 15u,
            transport: TransportMode.Dma,
            bounceSectors: 0u)
    ];
}

internal sealed class FakeMockProviderNode : IProviderNode
{
    public static readonly FakeMockProviderNode Instance = new();
    public static readonly CType CfgType = new("struct fake_prov_cfg", "<fake_sdmmc.h>");
    public string Symbol => "fake_prov";
    public string Header => "<fake_sdmmc.h>";
    public ResourceKind Kind => ResourceKind.Clock;
    public CType ConfigType => CfgType;
    public CValue ConfigSchema => new CStruct(CfgType, [new CField("id", new CInt(0u, CIntKind.U32))]);
    public void Validate(ValidationContext ctx) { }
}

internal sealed class FakeChipWithProvider : IChip
{
    public static readonly FakeChipWithProvider Instance = new();
    public string Name => FakeBlockChip.Instance.Name;
    public string Architecture => FakeBlockChip.Instance.Architecture;
    public IReadOnlyDictionary<string, string> Identity => FakeBlockChip.Instance.Identity;
    public IReadOnlyList<MemoryWindow> MemoryWindows => FakeBlockChip.Instance.MemoryWindows;
    public IReadOnlyList<IProviderNode> Providers => [FakeMockProviderNode.Instance];
}

internal sealed record ConfigurableBlockBudgetNode : BlockNodeBase
{
    public static readonly CType PayloadStructType = new("struct fake_budget_cfg", "<fake_sdmmc.h>");
    private readonly IChip chip;
    private readonly int resourceCount;
    private readonly ResourceUse[] resources;

    public ConfigurableBlockBudgetNode(string name, IChip chip, int resourceCount)
        : base(name)
    {
        this.chip = chip;
        this.resourceCount = resourceCount;
        MaxHz = 25_000_000u;
        BounceSectors = 0u;
        resources = Enumerable.Range(0, resourceCount)
            .Select(i => new ResourceUse(
                FakeMockProviderNode.Instance,
                new CStruct(FakeMockProviderNode.CfgType, [new CField("id", new CInt((ulong)i, CIntKind.U32))]),
                []))
            .ToArray();
    }

    public override DriverRef Driver => BudgetDriverDef;
    public override TransportMode Transport => TransportMode.Poll;
    protected override IChip? Chip => chip;
    public override IEnumerable<ResourceUse> Resources => resources;
    public override CValue HwConfig => new CStruct(PayloadStructType,
    [
        new CField("label", new CStr(resourceCount == 0 ? new string('x', 10000) : "ok"))
    ]);
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public static readonly DriverRef BudgetDriverDef = new(
        Symbol: "fake_budget_blk_driver",
        Compatible: "test,fake-budget-blk",
        Header: "<fake_sdmmc.h>",
        ConfigSymbol: "STM32H7_UART",
        Family: BlockFamily.Ref,
        ConfigSchema: new CStruct(PayloadStructType, [new CField("label", new CStr("proto"))]),
        SupportsPoll: true,
        SupportsIrq: true,
        SupportsDma: false);
}

internal class ResourceBudgetMainBoard : BoardDefinition
{
    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => FakeChipWithProvider.Instance;
    public override IClockPlan Clock => FakeClockPlan.Instance;
    public override IEnumerable<IDeviceNode> Devices =>
        [new ConfigurableBlockBudgetNode("sd0", FakeChipWithProvider.Instance, resourceCount: 1)];
    public override Chosen Chosen => new() { Policies = [PosixVfs.Block("sd0")] };
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 32 * 1024) };
}

internal sealed class ExcessResourcesDerivedBoard : DerivedBoard<ResourceBudgetMainBoard>
{
    public override string Name => "excess-res-derived";
    public override IEnumerable<IDeviceNode> Devices =>
        // fwDeviceCapacity == 1 -> fwResourceCapacity == 12; 13 resources must fail OSCFG_CONFIG_MISSING!
        [new ConfigurableBlockBudgetNode("sd0", FakeChipWithProvider.Instance, resourceCount: 13)];
}

internal sealed class ExcessArenaDerivedBoard : DerivedBoard<ResourceBudgetMainBoard>
{
    public override string Name => "excess-arena-derived";
    public override IEnumerable<IDeviceNode> Devices =>
        // 3000-byte CStr in HwConfig exceeds 1-device config_arena_bytes (~2752B) while staying < 32KB DTB!
        [new ConfigurableBlockBudgetNode("sd0", FakeChipWithProvider.Instance, resourceCount: 0)];
}

internal sealed record FakeUartDeviceNode : UartNodeBase
{
    public static readonly CType ConfigStructType = new("struct fake_uart_hw_config", "<fake_uart.h>");
    public static readonly CValue ConfigPrototype = new CStruct(
        ConfigStructType,
        [new CField("instance_id", new CInt(1u, CIntKind.U32))]);

    public static readonly DriverRef DriverDef = new(
        Symbol: "fake_uart_driver",
        Compatible: "test,fake-uart",
        Header: "<fake_uart.h>",
        ConfigSymbol: "STM32H7_UART",
        Family: UartFamily.Ref,
        ConfigSchema: ConfigPrototype,
        SupportsPoll: true,
        SupportsIrq: true,
        SupportsDma: true);

    private readonly IChip chip;
    private readonly uint instanceId;

    public FakeUartDeviceNode(string name, IChip chip, uint instanceId, uint rxBytes)
        : base(name)
    {
        this.chip = chip;
        this.instanceId = instanceId;
        Line = UartFamily.Line(115200);
        RxMode = UartRx.Raw(ringBytes: rxBytes);
    }

    public override DriverRef Driver => DriverDef;
    public override TransportMode TxTransport => TransportMode.Irq;
    public override TransportMode RxTransport => TransportMode.Irq;
    protected override IChip? Chip => chip;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => new CStruct(
        ConfigStructType,
        [new CField("instance_id", new CInt(instanceId, CIntKind.U32))]);
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

internal sealed class CustomAlignedUartStorageNode(
    string name,
    IChip chip,
    uint bytes,
    uint align,
    string? memoryDomain = null) : IDeviceNode
{
    private static readonly CType LineStructType = new("os_uart_line", "<nuttx/typed/uart.h>");
    private readonly StorageRequest req = new($"{name}_rx_ring", bytes, align, memoryDomain);

    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => UartFamily.Ref;
    public DriverRef Driver => FakeUartDeviceNode.DriverDef;
    public SourceRef Source { get; } = new("devicetree/board.cs", name);
    public InitLevel Level => InitLevel.Bus;
    public IEnumerable<ResourceUse> Resources => [];
    public IEnumerable<StorageRequest> Storage => [req];
    public CValue HwConfig => FakeUartDeviceNode.ConfigPrototype;
    public CValue FamilyConfig => new CStruct(
        UartFamily.Ref.FamilyConfigType,
        [
            new CField("initial_line", new CStruct(LineStructType,
            [
                new CField("baudrate", new CInt(115200u, CIntKind.U32)),
                new CField("data_bits", new CInt(8u, CIntKind.U8)),
                new CField("parity", new CIdent("OS_UART_PARITY_NONE", "<nuttx/typed/uart.h>", 0UL, CIntKind.U32)),
                new CField("stop_half_bits", new CInt(2u, CIntKind.U8))
            ])),
            new CField("rx_ring", new CRefStorage(req)),
            new CField("rx_ring_bytes", new CInt(bytes, CIntKind.U32)),
            new CField("rx_mode", new CIdent("OS_UART_RX_RAW", "<nuttx/typed/backend/uart.h>", 0UL, CIntKind.U32)),
            new CField("delimiter", new CIdent("OS_UART_DELIM_NONE", "<nuttx/typed/backend/uart.h>", 0UL, CIntKind.U32)),
            new CField("max_packet_bytes", new CInt(0u, CIntKind.U32)),
            new CField("dma", new FamilyDmaCaps(TxMode: TransportMode.Poll, RxMode: TransportMode.Poll).ToCStruct())
        ]);

    public void Validate(ValidationContext ctx)
    {
        _ = chip;
    }
}

internal sealed class HighAlignWorstPadMainBoard(uint? explicitRxCapBytes) : BoardDefinition
{
    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => FakeBlockChip.Instance;
    public override IClockPlan Clock => FakeClockPlan.Instance;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new CustomAlignedUartStorageNode("u0", FakeBlockChip.Instance, bytes: 192u, align: 64u),
        new CustomAlignedUartStorageNode("u1", FakeBlockChip.Instance, bytes: 256u, align: 256u)
    ];
    public override FirmwareDecl Firmware => explicitRxCapBytes is uint cap
        ? new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024), Capacity = [UartFamily.Max(devices: 2u, rxBytes: cap)] }
        : new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

internal class NormalAlign448MainBoard : BoardDefinition
{
    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => FakeBlockChip.Instance;
    public override IClockPlan Clock => FakeClockPlan.Instance;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new CustomAlignedUartStorageNode("u0", FakeBlockChip.Instance, bytes: 192u, align: 64u),
        new CustomAlignedUartStorageNode("u1", FakeBlockChip.Instance, bytes: 256u, align: 64u)
    ];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

internal sealed class HighAlignWorstPadDerivedBoard : DerivedBoard<NormalAlign448MainBoard>
{
    public override string Name => "high-align-pad";
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new CustomAlignedUartStorageNode("u0", FakeBlockChip.Instance, bytes: 192u, align: 64u),
        new CustomAlignedUartStorageNode("u1", FakeBlockChip.Instance, bytes: 256u, align: 256u)
    ];
}

internal class CrossFamilyUartAndBlockMainBoard : BoardDefinition
{
    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => FakeBlockChip.Instance;
    public override IClockPlan Clock => FakeClockPlan.Instance;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeUartDeviceNode("uart0", FakeBlockChip.Instance, instanceId: 1u, rxBytes: 1024u),
        new FakeUartDeviceNode("uart1", FakeBlockChip.Instance, instanceId: 2u, rxBytes: 3072u),
        new FakeSdmmcSlotNode("sd0", FakeBlockChip.Instance, bounceSectors: 4u)
    ];
    public override Chosen Chosen => new() { Policies = [PosixVfs.Block("sd0")] };
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

internal sealed class CrossFamilyUartAndBlockDerivedBoard : DerivedBoard<CrossFamilyUartAndBlockMainBoard>
{
    public override string Name => "derived-cross-uart-block";
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeUartDeviceNode("uart0", FakeBlockChip.Instance, instanceId: 1u, rxBytes: 3072u),
        new FakeUartDeviceNode("uart1", FakeBlockChip.Instance, instanceId: 2u, rxBytes: 1024u),
        new FakeSdmmcSlotNode("sd0", FakeBlockChip.Instance, bounceSectors: 4u)
    ];
    public override Chosen Chosen => new() { Policies = [PosixVfs.Block("sd0", "/dev/sd1")] };
}

internal class ReverseLexNamedDomainMainBoard : BoardDefinition
{
    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => FakeBlockChip.Instance;
    public override IClockPlan Clock => FakeClockPlan.Instance;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeSdmmcSlotNode("sd_z", FakeBlockChip.Instance, instanceId: 2u, bounceSectors: 8u, bounceMemoryDomain: "AXI_SRAM"),
        new FakeSdmmcSlotNode("sd_a", FakeBlockChip.Instance, instanceId: 1u, bounceSectors: 4u, bounceMemoryDomain: "AXI_SRAM")
    ];
    public override Chosen Chosen => new() { Policies = [PosixVfs.Block("sd_z", "/dev/sdz"), PosixVfs.Block("sd_a", "/dev/sda")] };
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

internal sealed class ReverseLexNamedDomainDerivedBoard : DerivedBoard<ReverseLexNamedDomainMainBoard>
{
    public override string Name => "derived-rev-lex";
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeSdmmcSlotNode("sd_z", FakeBlockChip.Instance, instanceId: 2u, bounceSectors: 4u, bounceMemoryDomain: "AXI_SRAM"),
        new FakeSdmmcSlotNode("sd_a", FakeBlockChip.Instance, instanceId: 1u, bounceSectors: 8u, bounceMemoryDomain: "AXI_SRAM")
    ];
}

internal sealed class PollZeroBounceBlockBoard : BoardDefinition
{
    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => FakeBlockChip.Instance;
    public override IClockPlan Clock => FakeClockPlan.Instance;

    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeSdmmcSlotNode(
            "sd0",
            FakeBlockChip.Instance,
            transport: TransportMode.Poll)
    ];

    public override Aliases Aliases => [Alias.Required("sdcard", "sd0")];
    public override Chosen Chosen => new() { Policies = [PosixVfs.Block("sd0")] };
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

internal sealed record FakeUartDomainNode : UartNodeBase
{
    private readonly IChip chip;
    private readonly string? rxDomain;

    public FakeUartDomainNode(string name, IChip chip, string? rxDomain)
        : base(name)
    {
        this.chip = chip;
        this.rxDomain = rxDomain;
        Line = UartFamily.Line(115200);
        RxMode = UartRx.Raw(ringBytes: 512u);
    }

    public override DriverRef Driver => FakeUartDeviceNode.DriverDef;
    public override TransportMode TxTransport => TransportMode.Irq;
    public override TransportMode RxTransport => TransportMode.Irq;
    protected override IChip? Chip => chip;
    protected override string? RxRingMemoryDomain => rxDomain;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => FakeUartDeviceNode.ConfigPrototype;
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

internal sealed class TinyRamChip : IChip
{
    public static readonly TinyRamChip Instance = new();

    private static readonly IReadOnlyDictionary<string, string> IdentityMap = new Dictionary<string, string>(StringComparer.Ordinal)
    {
        ["arch_family"] = "stm32h7",
        ["chip_id"] = "stm32h7",
        ["part"] = "STM32H723ZGT6",
        ["nuttx_part"] = "STM32H723ZG",
        ["core"] = "cortex-m7",
        ["isa"] = "thumb",
        ["cpu_flags"] = "-mcpu=cortex-m7 -mthumb",
        ["flash_base"] = "0x08000000",
        ["flash_bytes"] = "1048576",
        ["ram_base"] = "0x24000000",
        ["ram_bytes"] = "4096"
    };

    private static readonly IReadOnlyList<MemoryWindow> Windows =
    [
        new MemoryWindow("AXI_SRAM", 0x24000000UL, 0x24000000UL, 4096UL, MasterMask: 1UL << 7, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32u)
    ];

    public string Name => "STM32H723ZGT6";
    public string Architecture => "arm";
    public IReadOnlyDictionary<string, string> Identity => IdentityMap;
    public IReadOnlyList<MemoryWindow> MemoryWindows => Windows;
    public IReadOnlyList<IProviderNode> Providers => [];
}

internal sealed record NonNumericIdentArenaNode : BlockNodeBase
{
    public static readonly CType PayloadStructType = new("struct fake_ident_arena_cfg", "<fake_sdmmc.h>");
    public static readonly DriverRef IdentDriverDef = new(
        Symbol: "fake_ident_blk_driver",
        Compatible: "test,fake-ident-blk",
        Header: "<fake_sdmmc.h>",
        ConfigSymbol: "STM32H7_UART",
        Family: BlockFamily.Ref,
        ConfigSchema: new CStruct(PayloadStructType, [new CField("sym", new CIdent("PROTO_IDENT", "<fake_sdmmc.h>"))]),
        SupportsPoll: true,
        SupportsIrq: true,
        SupportsDma: false);

    private readonly IChip chip;
    private readonly string symIdent;

    public NonNumericIdentArenaNode(string name, IChip chip, string symIdent)
        : base(name)
    {
        this.chip = chip;
        this.symIdent = symIdent;
        MaxHz = 25_000_000u;
        BounceSectors = 0u;
    }

    public override DriverRef Driver => IdentDriverDef;
    public override TransportMode Transport => TransportMode.Poll;
    protected override IChip? Chip => chip;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => new CStruct(PayloadStructType,
    [
        new CField("sym", new CIdent(symIdent, "<fake_sdmmc.h>"))
    ]);
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

internal class NonNumericIdentArenaMainBoard : BoardDefinition
{
    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => FakeBlockChip.Instance;
    public override IClockPlan Clock => FakeClockPlan.Instance;
    public override IEnumerable<IDeviceNode> Devices =>
        [new NonNumericIdentArenaNode("sd0", FakeBlockChip.Instance, "SHORT_IDENT")];
    public override Chosen Chosen => new() { Policies = [PosixVfs.Block("sd0")] };
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 32 * 1024) };
}

internal sealed class NonNumericIdentArenaDerivedBoard : DerivedBoard<NonNumericIdentArenaMainBoard>
{
    public override string Name => "ident-arena-derived";
    public override IEnumerable<IDeviceNode> Devices =>
        [new NonNumericIdentArenaNode("sd0", FakeBlockChip.Instance, new string('A', 9000))];
}

internal sealed class SecondWindowBssChip : IChip
{
    public static readonly SecondWindowBssChip Instance = new();

    private static readonly IReadOnlyDictionary<string, string> IdentityMap = new Dictionary<string, string>(StringComparer.Ordinal)
    {
        ["vendor"] = "st",
        ["arch_family"] = "armv7-m",
        ["chip_id"] = "stm32h7",
        ["part"] = "STM32H723ZGT6",
        ["nuttx_part"] = "STM32H723ZG",
        ["package"] = "LQFP144",
        ["core"] = "cortex-m7",
        ["isa"] = "thumb2",
        ["fpu"] = "fpv5-d16",
        ["mpu"] = "true",
        ["dcache"] = "true",
        ["icache"] = "true",
        ["flash_base"] = "0x08000000",
        ["flash_size"] = "0x00100000",
        ["ram_base"] = "0x24000000",
        ["ram_size"] = "0x00020000"
    };

    private static readonly IReadOnlyList<MemoryWindow> Windows =
    [
        // Deliberately place SRAM2 FIRST so ResolveDefaultRamWindow(null, Windows) would pick SRAM2 instead of AXI_SRAM!
        new MemoryWindow("SRAM2",    0x30000000UL, 0x30000000UL, 0x00008000UL, MasterMask: 1UL << 7, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32u),
        new MemoryWindow("AXI_SRAM", 0x24000000UL, 0x24000000UL, 0x00020000UL, MasterMask: 1UL << 7, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32u)
    ];

    public string Name => "STM32H723ZGT6";
    public string Architecture => "arm";
    public IReadOnlyDictionary<string, string> Identity => IdentityMap;
    public IReadOnlyList<MemoryWindow> MemoryWindows => Windows;
    public IReadOnlyList<IProviderNode> Providers => [];
}

internal sealed record NullChipBlockNode : BlockNodeBase
{
    private readonly string? bounceMemoryDomain;

    public NullChipBlockNode(string name, string? bounceMemoryDomain)
        : base(name)
    {
        this.bounceMemoryDomain = bounceMemoryDomain;
        MaxHz = 25_000_000u;
        BounceSectors = 8u;
    }

    public override DriverRef Driver => FakeSdmmcSlotNode.DriverDef;
    public override TransportMode Transport => TransportMode.Dma;
    protected override IChip? Chip => null;
    public override string? BounceMemoryDomain => bounceMemoryDomain;
    protected override uint? TxDmaMasterId => 7u;
    protected override uint? RxDmaMasterId => 7u;
    protected override uint TxDmaMaxStepBytes => FakeSdmmcSlotNode.Max25BitSectorAlignedBytes;
    protected override uint RxDmaMaxStepBytes => FakeSdmmcSlotNode.Max25BitSectorAlignedBytes;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => FakeSdmmcSlotNode.ConfigPrototype;
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

internal sealed record SpiWithCustomStorageNode : SpiBusNodeBase
{
    private static readonly CType ScratchCfgType = new("struct fake_spi_scratch_cfg", "<fake_spi.h>");
    private static readonly DriverRef SpiScratchDriverDef = new(
        Symbol: "fake_spi_scratch_driver",
        Compatible: "test,fake-spi-scratch",
        Header: "<fake_spi.h>",
        ConfigSymbol: "STM32H7_UART",
        Family: SpiFamily.Ref,
        ConfigSchema: new CStruct(ScratchCfgType,
            [new CField("scratch", new CRefStorage(new StorageRequest("proto_spi_scratch", 256u, 32u)))]),
        SupportsPoll: true,
        SupportsIrq: true,
        SupportsDma: true);

    private readonly IChip chip;
    private readonly StorageRequest req;

    public SpiWithCustomStorageNode(string name, IChip chip, string? memoryDomain)
        : base(name)
    {
        this.chip = chip;
        req = new StorageRequest("spi_scratch", 256u, 32u, memoryDomain);
        MaxHz = 20_000_000u;
        MaxSessions = 4u;
    }

    public override DriverRef Driver => SpiScratchDriverDef;
    public override TransportMode Transport => TransportMode.Irq;
    protected override IChip? Chip => chip;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => new CStruct(ScratchCfgType, [new CField("scratch", new CRefStorage(req))]);
    public override ResourceUse BuildCsPinResource(IPin csPin, bool activeLow, SourceRef ownerSource) =>
        throw new NotSupportedException();
    public override uint GetCsPinHandle(IPin csPin, bool activeLow, SourceRef ownerSource) => 0u;
    public override void ValidateCsPin(IPin csPin, SourceRef ownerSource, ValidationContext ctx) { }
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

internal sealed record BlockWithExtraHwStorageNode : BlockNodeBase
{
    private static readonly CType ExtraCfgType = new("struct fake_blk_extra_cfg", "<fake_sdmmc.h>");
    private static readonly DriverRef ExtraDriverDef = new(
        Symbol: "fake_blk_extra_driver",
        Compatible: "test,fake-blk-extra",
        Header: "<fake_sdmmc.h>",
        ConfigSymbol: "STM32H7_UART",
        Family: BlockFamily.Ref,
        ConfigSchema: new CStruct(ExtraCfgType,
            [new CField("extra", new CRefStorage(new StorageRequest("proto_extra", 512u, 64u)))]),
        SupportsPoll: true,
        SupportsIrq: true,
        SupportsDma: true);

    private readonly IChip chip;
    private readonly StorageRequest extraReq;

    public BlockWithExtraHwStorageNode(string name, IChip chip, string? extraDomain)
        : base(name)
    {
        this.chip = chip;
        extraReq = new StorageRequest("extra_meta", 512u, 64u, extraDomain);
        MaxHz = 50_000_000u;
        BounceSectors = 8u;
    }

    public override DriverRef Driver => ExtraDriverDef;
    public override TransportMode Transport => TransportMode.Dma;
    protected override IChip? Chip => chip;
    protected override uint? TxDmaMasterId => 7u;
    protected override uint? RxDmaMasterId => 7u;
    protected override uint TxDmaMaxStepBytes => FakeSdmmcSlotNode.Max25BitSectorAlignedBytes;
    protected override uint RxDmaMaxStepBytes => FakeSdmmcSlotNode.Max25BitSectorAlignedBytes;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => new CStruct(ExtraCfgType, [new CField("extra", new CRefStorage(extraReq))]);
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

internal sealed record OverridesValidateWithoutBaseBlockNode : BlockNodeBase
{
    private readonly IChip chip;
    private readonly string? bounceMemoryDomain;

    public OverridesValidateWithoutBaseBlockNode(string name, IChip chip, string? bounceMemoryDomain)
        : base(name)
    {
        this.chip = chip;
        this.bounceMemoryDomain = bounceMemoryDomain;
        MaxHz = 25_000_000u;
        BounceSectors = 8u;
    }

    public override DriverRef Driver => FakeSdmmcSlotNode.DriverDef;
    public override TransportMode Transport => TransportMode.Dma;
    protected override IChip? Chip => chip;
    public override string? BounceMemoryDomain => bounceMemoryDomain;
    protected override uint? TxDmaMasterId => 7u;
    protected override uint? RxDmaMasterId => 7u;
    protected override uint TxDmaMaxStepBytes => FakeSdmmcSlotNode.Max25BitSectorAlignedBytes;
    protected override uint RxDmaMaxStepBytes => FakeSdmmcSlotNode.Max25BitSectorAlignedBytes;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => FakeSdmmcSlotNode.ConfigPrototype;
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public override void Validate(ValidationContext ctx)
    {
        // Intentionally omits base.Validate(ctx): ValidateStorageSliceAllocation must still catch invalid BounceMemoryDomain!
    }
}

internal sealed class FakeFourKindProviderNode(string symbol, ResourceKind kind, string structType, string fieldName) : IProviderNode
{
    public CType CfgType { get; } = new(structType, "<fake_sdmmc.h>");
    public string Symbol => symbol;
    public string Header => "<fake_sdmmc.h>";
    public ResourceKind Kind => kind;
    public CType ConfigType => CfgType;
    public CValue ConfigSchema => new CStruct(CfgType, [new CField(fieldName, new CInt(0u, CIntKind.U32))]);
    public void Validate(ValidationContext ctx) { }
}

internal sealed class FakeChipWithAllFourProviders : IChip
{
    public static readonly FakeFourKindProviderNode Clk = new("fake_clk_prov", ResourceKind.Clock, "struct fake_clk_cfg", "clk_id");
    public static readonly FakeFourKindProviderNode Pin = new("fake_pin_prov", ResourceKind.Pin, "struct fake_pin_cfg", "pin_id");
    public static readonly FakeFourKindProviderNode Irq = new("fake_irq_prov", ResourceKind.Irq, "struct fake_irq_cfg", "irqn");
    public static readonly FakeFourKindProviderNode Dma = new("fake_dma_prov", ResourceKind.Dma, "struct fake_dma_cfg", "ch");
    public static readonly FakeChipWithAllFourProviders Instance = new();

    public string Name => FakeBlockChip.Instance.Name;
    public string Architecture => FakeBlockChip.Instance.Architecture;
    public IReadOnlyDictionary<string, string> Identity => FakeBlockChip.Instance.Identity;
    public IReadOnlyList<MemoryWindow> MemoryWindows => FakeBlockChip.Instance.MemoryWindows;
    public IReadOnlyList<IProviderNode> Providers => [Clk, Pin, Irq, Dma];
}

internal sealed record AllFourProvidersBlockNode : BlockNodeBase
{
    public AllFourProvidersBlockNode()
        : base("sd0")
    {
        MaxHz = 25_000_000u;
        BounceSectors = 8u;
    }

    public override DriverRef Driver => FakeSdmmcSlotNode.DriverDef;
    public override TransportMode Transport => TransportMode.Dma;
    protected override IChip? Chip => FakeChipWithAllFourProviders.Instance;
    protected override uint? TxDmaMasterId => 7u;
    protected override uint? RxDmaMasterId => 7u;
    protected override uint TxDmaMaxStepBytes => FakeSdmmcSlotNode.Max25BitSectorAlignedBytes;
    protected override uint RxDmaMaxStepBytes => FakeSdmmcSlotNode.Max25BitSectorAlignedBytes;
    public override IEnumerable<ResourceUse> Resources =>
    [
        new ResourceUse(FakeChipWithAllFourProviders.Clk, new CStruct(FakeChipWithAllFourProviders.Clk.CfgType, [new CField("clk_id", new CInt(101u, CIntKind.U32))]), []),
        new ResourceUse(FakeChipWithAllFourProviders.Pin, new CStruct(FakeChipWithAllFourProviders.Pin.CfgType, [new CField("pin_id", new CInt(202u, CIntKind.U32))]), []),
        new ResourceUse(FakeChipWithAllFourProviders.Irq, new CStruct(FakeChipWithAllFourProviders.Irq.CfgType, [new CField("irqn", new CInt(303u, CIntKind.U32))]), []),
        new ResourceUse(FakeChipWithAllFourProviders.Dma, new CStruct(FakeChipWithAllFourProviders.Dma.CfgType, [new CField("ch", new CInt(404u, CIntKind.U32))]), []),
    ];
    public override CValue HwConfig => FakeSdmmcSlotNode.ConfigPrototype;
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

internal sealed class AllFourProvidersMainBoard : BoardDefinition
{
    public override string Name => "ics-stm32h723zg";
    public override IChip Chip => FakeChipWithAllFourProviders.Instance;
    public override IClockPlan Clock => FakeClockPlan.Instance;
    public override IEnumerable<IDeviceNode> Devices => [new AllFourProvidersBlockNode()];
    public override Chosen Chosen => new() { Policies = [PosixVfs.Block("sd0")] };
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 32 * 1024) };
}

internal sealed class Fake128BCacheBlockChip : IChip
{
    public static readonly Fake128BCacheBlockChip Instance = new();

    private static readonly IReadOnlyList<MemoryWindow> Windows =
    [
        new MemoryWindow("AXI_SRAM", 0x24000000UL, 0x24000000UL, 320 * 1024UL, MasterMask: (1UL << 6) | (1UL << 7), MemoryAccess.ReadWrite, CachePolicy.WriteBack, 128u),
        new MemoryWindow("FLASH", 0x08000000UL, 0x08000000UL, 1024 * 1024UL, MasterMask: (1UL << 6) | (1UL << 7), MemoryAccess.ReadExecute, CachePolicy.WriteThrough, 128u)
    ];

    public string Name => "Fake128BCacheSoC";
    public string Architecture => "arm";
    public IReadOnlyDictionary<string, string> Identity => FakeBlockChip.Instance.Identity;
    public IReadOnlyList<MemoryWindow> MemoryWindows => Windows;
    public IReadOnlyList<IProviderNode> Providers => [];
}
