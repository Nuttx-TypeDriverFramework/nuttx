#:property PublishAot=false
#:project ../Config/CSConfig.Config.csproj
#:project ../Hardware/CSConfig.Hardware.csproj
#:project ../Hosting/CSConfig.Hosting.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:project ../../../../modules/ST/soc/stm32/h7/host/Stm32H7Host.csproj
using System.Reflection;
using System.Text.Json;
using CSConfig.Hardware;
using CSConfig.Hosting;
using CSConfig.NuttX;
using CSConfig.NuttX.Families;
using ST.STM32.STM32H7;
using ST.STM32.STM32H7.Host;
using ST.STM32.STM32H7.STM32H723;
using ST.STM32.STM32H7.STM32H743;

string nuttxRoot = args.Length > 0
    ? Path.GetFullPath(args[0])
    : Path.GetFullPath(Path.Combine(Directory.GetCurrentDirectory(), "nuttx"));
string repoRoot = Path.GetFullPath(Path.Combine(nuttxRoot, ".."));
var h743 = STM32H743XIH6.Chip;
var h723 = STM32H723ZGT6.Chip;

// 0. DSL v3, Emitter v3, Stm32H7LineProfile ctor validation, uncompiled safety & Bind(IsRemapOnly)
{
    // DSL v3 T2: GetHashCode() must be explicitly overridden on InternalFlash
    var getHash = typeof(InternalFlash).GetMethod(
        nameof(object.GetHashCode),
        BindingFlags.Public | BindingFlags.Instance | BindingFlags.DeclaredOnly);
    Check(getHash is not null, "InternalFlash must override GetHashCode() per DSL v3 T2.");

    // InternalFlash must NOT implement IMemoryWindowContributor (FLASH window comes from PartSelection)
    Check(!typeof(IMemoryWindowContributor).IsAssignableFrom(typeof(InternalFlash)),
        "InternalFlash must not implement IMemoryWindowContributor (avoids duplicate /memory-windows/FLASH).");

    // Emitter v3: ConfigSchema must have zero fake peripheral CIdents
    var schema = (CStruct)InternalFlash.DriverRef.ConfigSchema!;
    foreach (string fieldName in new[] { "reg_base", "region_base", "region_size", "sector_size", "flash_word_bytes" })
    {
        var field = schema.Fields.Single(f => f.Name == fieldName);
        Check(field.Value is CInt && field.Value is not CIdent,
            $"InternalFlash ConfigSchema field '{fieldName}' must use CInt (no fake peripheral CIdent).");
    }

    // Sub-series Flash bank geometry metadata
    Check(h743.LineProfile.FlashBankCount == 2 &&
          h743.LineProfile.FlashSectorSizeBytes == 128u * 1024u &&
          h743.LineProfile.FlashWordBytes == 32u,
        "H743 LineProfile must report FlashBankCount=2, Sector=128KB, Word=32B.");
    Check(h723.LineProfile.FlashBankCount == 1 &&
          h723.LineProfile.FlashSectorSizeBytes == 128u * 1024u &&
          h723.LineProfile.FlashWordBytes == 32u,
        "H723 LineProfile must report FlashBankCount=1, Sector=128KB, Word=32B.");

    // Stm32H7LineProfile constructor invariant checks
    var dummyAdc3 = new Adc3InternalChannels(16, 17, 18);
    var dummyTrgo = new Dictionary<string, AdcTimTrgoExtsel>(StringComparer.Ordinal);
    ExpectThrows<ArgumentOutOfRangeException>("LineProfile-Bank0",
        () => new Stm32H7LineProfile("BAD", dummyAdc3, dummyTrgo, 100u, 100u, 100u, 100UL, flashBankCount: 0));
    ExpectThrows<ArgumentOutOfRangeException>("LineProfile-Bank3",
        () => new Stm32H7LineProfile("BAD", dummyAdc3, dummyTrgo, 100u, 100u, 100u, 100UL, flashBankCount: 3));
    ExpectThrows<ArgumentOutOfRangeException>("LineProfile-SectorZero",
        () => new Stm32H7LineProfile("BAD", dummyAdc3, dummyTrgo, 100u, 100u, 100u, 100UL, flashSectorBytes: 0u));
    ExpectThrows<ArgumentOutOfRangeException>("LineProfile-SectorNotPow2",
        () => new Stm32H7LineProfile("BAD", dummyAdc3, dummyTrgo, 100u, 100u, 100u, 100UL, flashSectorBytes: 96u * 1024u));
    ExpectThrows<ArgumentOutOfRangeException>("LineProfile-WordZero",
        () => new Stm32H7LineProfile("BAD", dummyAdc3, dummyTrgo, 100u, 100u, 100u, 100UL, flashWordBytes: 0u));
    ExpectThrows<ArgumentOutOfRangeException>("LineProfile-WordNotPow2",
        () => new Stm32H7LineProfile("BAD", dummyAdc3, dummyTrgo, 100u, 100u, 100u, 100UL, flashWordBytes: 24u));
    ExpectThrows<ArgumentOutOfRangeException>("LineProfile-WordGtSector",
        () => new Stm32H7LineProfile("BAD", dummyAdc3, dummyTrgo, 100u, 100u, 100u, 100UL, flashSectorBytes: 32u, flashWordBytes: 64u));

    // Uncompiled DtbPartition node safely returns 0u without throwing
    var uncompiled = InternalFlash.ForDtbPartition("dtb_flash", h743.FLASH);
    Check(uncompiled.EffectiveRegionBase == 0u && uncompiled.EffectiveRegionSize == 0u,
        "Uncompiled DtbPartition node must return EffectiveRegionBase=0u and EffectiveRegionSize=0u.");
    // Standalone Validate() on uncompiled DtbPartition must NOT emit spurious errors
    var standaloneCtx = new ValidationContext();
    uncompiled.Validate(standaloneCtx);
    Check(!standaloneCtx.HasErrors,
        $"Standalone Validate() on uncompiled DtbPartition must have 0 errors, got: {string.Join("; ", standaloneCtx.Errors)}");

    // Unrouted synthetic FLASHPeripheral must NOT emit empty CIdent("") in HwConfig
    var flashCtor = typeof(FLASHPeripheral).GetConstructor(
        BindingFlags.Instance | BindingFlags.NonPublic | BindingFlags.Public,
        binder: null,
        types: [typeof(PartSelection), typeof(string), typeof(string), typeof(string), typeof(uint), typeof(string)],
        modifiers: null);
    Check(flashCtor is not null, "FLASHPeripheral internal constructor (with registerBase/registerBaseMacro) must exist.");
    var unroutedFlash = (FLASHPeripheral)flashCtor!.Invoke([h743, "FLASH", "FLASH", "synthetic", 0u, ""]);
    var unroutedNode = new InternalFlash("bad_flash", unroutedFlash)
    {
        Region = FlashRegion.Range(0x081E0000u, 128u * 1024u)
    };
    var unroutedRegField = ((CStruct)unroutedNode.HwConfig).Fields.Single(f => f.Name == "reg_base");
    Check(unroutedRegField.Value is CInt && unroutedRegField.Value is not CIdent,
        "Unrouted FLASHPeripheral HwConfig.reg_base must fall back to CInt (never empty CIdent(\"\")).");
    var unroutedCtx = new ValidationContext();
    unroutedNode.Validate(unroutedCtx);
    Check(unroutedCtx.Errors.Any(e => e.Category == "OSCFG_TOPOLOGY"),
        "Unrouted FLASHPeripheral must report OSCFG_TOPOLOGY in Validate().");
}

// 1. Positive: H743 dtb_flash + qspi0 coexistence, DTB + typed_firmware.c + Bind(IsRemapOnly)
{
    var board = new H743InternalFlashAndQspiMainBoard();
    var profile = HardwareProfile.From(board, mainSourceFile: "board.cs");
    var valCtx = new ValidationContext();
    profile.MainPlatform.Validate(valCtx);
    Check(!valCtx.HasErrors, $"H743 dtb_flash+qspi0 validation failed: {string.Join("; ", valCtx.Errors)}");
    Check(!valCtx.Warnings.Any(w => w.Category == "OSCFG_FLASH_SAME_BANK"),
        "Bank 2 dtb_flash on Dual-Bank H743 must NOT emit OSCFG_FLASH_SAME_BANK warning.");

    var dtbNode = profile.MainPlatform.Devices.OfType<InternalFlash>().Single();
    Check(dtbNode.EffectiveRegionBase == 0x081E0000u && dtbNode.EffectiveRegionSize == 128u * 1024u,
        $"Expected 0x081E0000 / 128KB, got 0x{dtbNode.EffectiveRegionBase:X8} / {dtbNode.EffectiveRegionSize}.");

    // Verify Bind(IsRemapOnly: true) returns identical reference & preserves compiledPartition
    var remapCtx = new NodeBindContext(
        h743,
        board.Clock,
        assignedParent: null,
        new Dictionary<IDeviceNode, IDeviceNode>(ReferenceEqualityComparer.Instance),
        new ValidationContext(),
        isRemapOnly: true);
    var remapped = dtbNode.Bind(remapCtx);
    Check(ReferenceEquals(remapped, dtbNode) &&
          dtbNode.EffectiveRegionBase == 0x081E0000u &&
          dtbNode.EffectiveRegionSize == 128u * 1024u,
        "Bind(IsRemapOnly) must return same instance and preserve compiledPartition.");

    // Verify only a single /memory-windows FLASH entry exists (no duplication)
    Check(profile.MainPlatform.MemoryWindows.Count(w => w.Name == "FLASH") == 1,
        "InternalFlash must not duplicate the chip's FLASH memory window.");

    var temp = Directory.CreateTempSubdirectory("csconfig-iflash-h743-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string genDir = Path.Combine(temp.FullName, "generated", "typed");
        byte[] mainDtb = File.ReadAllBytes(Path.Combine(genDir, "board.dtb"));
        string fwC = File.ReadAllText(Path.Combine(genDir, "typed_firmware.c"));

        using var doc = JsonDocument.Parse(FdtDecoder.DecodeToJson(mainDtb));
        var node = doc.RootElement.GetProperty("root").GetProperty("nodes")
            .GetProperty("devices").GetProperty("nodes").GetProperty("dtb_flash");
        var props = node.GetProperty("properties");
        var hw = node.GetProperty("nodes").GetProperty("hw-config").GetProperty("properties");

        Check(props.GetProperty("compatible").GetProperty("value").GetString() == "st,stm32h7-internal-flash" &&
              props.GetProperty("family").GetProperty("value").GetString() == "mtd" &&
              props.GetProperty("init-level").GetProperty("value").GetUInt32() == (uint)InitLevel.Bus,
            "dtb_flash must emit st,stm32h7-internal-flash / mtd / InitLevel.Bus.");

        Check(hw.GetProperty("reg_base").GetProperty("value").GetUInt64() == 0x52002000UL &&
              hw.GetProperty("region_base").GetProperty("value").GetUInt64() == 0x081E0000UL &&
              hw.GetProperty("region_size").GetProperty("value").GetUInt32() == 131072u &&
              hw.GetProperty("sector_size").GetProperty("value").GetUInt32() == 131072u &&
              hw.GetProperty("flash_word_bytes").GetProperty("value").GetUInt32() == 32u &&
              hw.GetProperty("allow_xip_execute").GetProperty("value").GetUInt32() == 0u,
            "dtb_flash hw-config values mismatch.");

        Check(fwC.Contains("static os_mtd_dev g_os_mtd_devs[2u];", StringComparison.Ordinal) &&
              fwC.Contains("static stm32h7_internal_flash_priv_storage g_os_drv_priv_stm32h7_internal_flash_driver[1u];", StringComparison.Ordinal) &&
              fwC.Contains("&stm32h7_internal_flash_driver", StringComparison.Ordinal) &&
              fwC.Contains("FLASH_R_BASE", StringComparison.Ordinal),
            "typed_firmware.c must emit g_os_mtd_devs[2u], priv pool [1u], driver entry, and FLASH_R_BASE.");
    }
    finally
    {
        if (temp.Exists) temp.Delete(recursive: true);
    }
}

// 2. Positive: H743 multi-partition (dtb_flash @ 0x081E0000 + nv_part @ 0x081C0000)
{
    var board = new H743MultiPartitionBoard();
    var profile = HardwareProfile.From(board, mainSourceFile: "multi.cs");
    profile.Validate();

    var temp = Directory.CreateTempSubdirectory("csconfig-iflash-multi-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string fwC = File.ReadAllText(Path.Combine(temp.FullName, "generated", "typed", "typed_firmware.c"));
        Check(fwC.Contains("static stm32h7_internal_flash_priv_storage g_os_drv_priv_stm32h7_internal_flash_driver[2u];", StringComparison.Ordinal) &&
              fwC.Contains("static os_mtd_dev g_os_mtd_devs[2u];", StringComparison.Ordinal),
            "Multi-partition H743 must size priv pool to [2u] and g_os_mtd_devs to [2u].");
    }
    finally
    {
        if (temp.Exists) temp.Delete(recursive: true);
    }
}

// 3. Positive: H723 Single-Bank (Dtb = 0x080E0000, 128 KB) — 0 errors & 0 SAME_BANK warnings
{
    var board = new H723SingleBankTestBoard(
        dtb: DtbPartition.Flash(0x080E0000, 128 * 1024),
        devicesFactory: () =>
        [
            InternalFlash.ForDtbPartition("dtb_flash", h723.FLASH),
            MakeConsoleUart(h723)
        ]);
    var profile = HardwareProfile.From(board, mainSourceFile: "h723_iflash.cs");
    var ctx = new ValidationContext();
    profile.MainPlatform.Validate(ctx);
    Check(!ctx.HasErrors, $"H723 Single-Bank positive failed: {string.Join("; ", ctx.Errors)}");
    Check(!ctx.Warnings.Any(w => w.Category == "OSCFG_FLASH_SAME_BANK"),
        "Single-Bank H723 must NOT emit Dual-Bank OSCFG_FLASH_SAME_BANK warning.");

    var node = profile.MainPlatform.Devices.OfType<InternalFlash>().Single();
    Check(node.EffectiveRegionBase == 0x080E0000u && node.EffectiveRegionSize == 128u * 1024u,
        "H723 dtb_flash must resolve to 0x080E0000 / 128 KB.");
}

// 4. Negative matrix & Dual-Bank Bank 1 warning & AlsoSupport/DerivedBoard I39
{
    var h743Clk = MakeH743ClockPlan();

    // 4a. Sector 0 banned -> OSCFG_VALUE_RANGE
    ExpectError("Sector0-Banned", new H743IfTestBoard(h743Clk, DtbPartition.Flash(0x081E0000, 128 * 1024), () =>
    [
        new InternalFlash("bad_sec0", h743.FLASH) { Region = FlashRegion.Range(0x08000000u, 128u * 1024u) },
        MakeConsoleUart(h743)
    ]), "OSCFG_VALUE_RANGE");

    // 4b. Unaligned base address -> OSCFG_VALUE_RANGE
    ExpectError("Unaligned-Base", new H743IfTestBoard(h743Clk, DtbPartition.Flash(0x081E0000, 128 * 1024), () =>
    [
        new InternalFlash("bad_align", h743.FLASH) { Region = FlashRegion.Range(0x081C1000u, 128u * 1024u) },
        MakeConsoleUart(h743)
    ]), "OSCFG_VALUE_RANGE");

    // 4c. Non-128 KB multiple size (64 KB) -> OSCFG_VALUE_RANGE
    ExpectError("Unaligned-Size64K", new H743IfTestBoard(h743Clk, DtbPartition.Flash(0x081E0000, 128 * 1024), () =>
    [
        new InternalFlash("bad_size", h743.FLASH) { Region = FlashRegion.Range(0x081C0000u, 64u * 1024u) },
        MakeConsoleUart(h743)
    ]), "OSCFG_VALUE_RANGE");

    // 4d. H723 64 KB DtbPartition bound via FlashRegion.DtbPartition -> OSCFG_VALUE_RANGE (no silent expansion!)
    ExpectError("H723-Dtb64K-NoSilentExpand", new H723SingleBankTestBoard(
        dtb: DtbPartition.Flash(0x080E0000, 64 * 1024),
        devicesFactory: () =>
        [
            InternalFlash.ForDtbPartition("dtb_flash", h723.FLASH),
            MakeConsoleUart(h723)
        ]), "OSCFG_VALUE_RANGE");

    // 4e. Out of chip Flash upper bound (H723 0x08100000 and H743 0x081E0000 + 256 KB)
    ExpectError("H723-OutOfFlash", new H723SingleBankTestBoard(
        dtb: DtbPartition.Flash(0x080E0000, 128 * 1024),
        devicesFactory: () =>
        [
            new InternalFlash("oob", h723.FLASH) { Region = FlashRegion.Range(0x08100000u, 128u * 1024u) },
            MakeConsoleUart(h723)
        ]), "OSCFG_VALUE_RANGE");

    ExpectError("H743-OutOfFlash", new H743IfTestBoard(h743Clk, DtbPartition.Flash(0x081E0000, 128 * 1024), () =>
    [
        new InternalFlash("oob", h743.FLASH) { Region = FlashRegion.Range(0x081E0000u, 256u * 1024u) },
        MakeConsoleUart(h743)
    ]), "OSCFG_VALUE_RANGE");

    // 4f. ExplicitRangeRegion overlapping Firmware.Dtb sector coverage -> OSCFG_RESOURCE_CONFLICT
    ExpectError("H743-RangeOverlapsDtb", new H743IfTestBoard(h743Clk, DtbPartition.Flash(0x081E0000, 128 * 1024), () =>
    [
        new InternalFlash("clobber_dtb", h743.FLASH) { Region = FlashRegion.Range(0x081E0000u, 128u * 1024u) },
        MakeConsoleUart(h743)
    ]), "OSCFG_RESOURCE_CONFLICT");

    // Also on H723 where Firmware.Dtb is 64 KB inside Sector 7 (0x080E0000..0x08100000)
    ExpectError("H723-RangeOverlaps64KDtbSector", new H723SingleBankTestBoard(
        dtb: DtbPartition.Flash(0x080E0000, 64 * 1024),
        devicesFactory: () =>
        [
            new InternalFlash("clobber_dtb64", h723.FLASH) { Region = FlashRegion.Range(0x080E0000u, 128u * 1024u) },
            MakeConsoleUart(h723)
        ]), "OSCFG_RESOURCE_CONFLICT");

    // 4g. Dual overlapping partitions (two Ranges on same sector & two DtbPartitions) -> OSCFG_RESOURCE_CONFLICT
    ExpectError("Overlap-TwoRanges", new H743IfTestBoard(h743Clk, DtbPartition.Flash(0x081E0000, 128 * 1024), () =>
    [
        new InternalFlash("p1", h743.FLASH) { Region = FlashRegion.Range(0x081A0000u, 256u * 1024u) },
        new InternalFlash("p2", h743.FLASH) { Region = FlashRegion.Range(0x081C0000u, 128u * 1024u) },
        MakeConsoleUart(h743)
    ]), "OSCFG_RESOURCE_CONFLICT");

    ExpectError("Overlap-TwoDtbPartitions", new H743IfTestBoard(h743Clk, DtbPartition.Flash(0x081E0000, 128 * 1024), () =>
    [
        InternalFlash.ForDtbPartition("dtb1", h743.FLASH),
        InternalFlash.ForDtbPartition("dtb2", h743.FLASH),
        MakeConsoleUart(h743)
    ]), "OSCFG_RESOURCE_CONFLICT");

    // 4h. Region = null! -> OSCFG_CONFIG_MISSING (zero NRE)
    ExpectError("Null-Region", new H743IfTestBoard(h743Clk, DtbPartition.Flash(0x081E0000, 128 * 1024), () =>
    [
        new InternalFlash("null_reg", h743.FLASH) { Region = null! },
        MakeConsoleUart(h743)
    ]), "OSCFG_CONFIG_MISSING");

    // 4i. H743 Bank 1 partition (0x080E0000) -> 0 errors + OSCFG_FLASH_SAME_BANK warning
    var bank1Board = new H743IfTestBoard(h743Clk, DtbPartition.Flash(0x081E0000, 128 * 1024), () =>
    [
        new InternalFlash("bank1_nv", h743.FLASH) { Region = FlashRegion.Range(0x080E0000u, 128u * 1024u) },
        MakeConsoleUart(h743)
    ]);
    var bank1Profile = HardwareProfile.From(bank1Board, mainSourceFile: "bank1_warn.cs");
    var bank1Ctx = new ValidationContext();
    bank1Profile.MainPlatform.Validate(bank1Ctx);
    Check(!bank1Ctx.HasErrors, $"H743 Bank 1 partition should succeed with warning, got errors: {string.Join("; ", bank1Ctx.Errors)}");
    Check(bank1Ctx.Warnings.Any(w => w.Category == "OSCFG_FLASH_SAME_BANK"),
        "H743 Bank 1 partition must emit OSCFG_FLASH_SAME_BANK warning.");

    // 4j. AlsoSupport([InternalFlash.Support()]) + DerivedBoard cross-board firmware-fingerprint (I39)
    var alsoMain = new H743AlsoSupportInternalFlashMainBoard();
    var alsoDerived = new H743DerivedWithInternalFlashBoard();
    var alsoProfile = HardwareProfile.From(
        alsoMain,
        derivedBoards: [(alsoDerived, "derived_iflash.cs")],
        mainSourceFile: "main_also_iflash.cs");
    alsoProfile.Validate();

    var temp = Directory.CreateTempSubdirectory("csconfig-iflash-i39-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, alsoProfile);
        string genDir = Path.Combine(temp.FullName, "generated", "typed");
        byte[] mainDtb = File.ReadAllBytes(Path.Combine(genDir, "board.dtb"));
        byte[] derivedDtb = File.ReadAllBytes(Path.Combine(genDir, "h743-derived-with-iflash.dtb"));

        using var mainDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(mainDtb));
        using var derivedDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(derivedDtb));
        string mainFp = mainDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        string derivedFp = derivedDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        Check(mainFp == derivedFp, "Main (AlsoSupport) and derived (InternalFlash) DTBs must share exact firmware-fingerprint (I39).");
    }
    finally
    {
        if (temp.Exists) temp.Delete(recursive: true);
    }
}

// 5. Optional live real-board check once Wave 2 wires dtb_flash into ics-stm32h743xi/devicetree/board.cs
{
    string h743Manifest = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h743xi", "module.json");
    string socManifest = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "module.json");
    string h743Baseline = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h743xi", "configs", "nsh.csconfig");
    var realProfile = BoardTreeLoader.Load(h743Manifest, socManifest);
    realProfile.Validate();

    var maybeDtbFlash = realProfile.MainPlatform.Devices.FirstOrDefault(d => d.Name == "dtb_flash");
    if (maybeDtbFlash is not null)
    {
        dynamic dtbFlashNode = maybeDtbFlash;
        Check((uint)dtbFlashNode.EffectiveRegionBase == 0x081E0000u &&
              (uint)dtbFlashNode.EffectiveRegionSize == 128u * 1024u,
            "Real ics-stm32h743xi dtb_flash must resolve to 0x081E0000 / 128 KB.");

        var cfg = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h743xi:nsh", realProfile, baseline: h743Baseline);
        Check(cfg.Find("OS_MTD").Value == "y" && !cfg.Find("OS_MTD").Editable,
            "Real ics-stm32h743xi must derive OS_MTD='y' (read-only).");
        Check(cfg.Find("STM32H7_INTERNAL_FLASH").Value == "y" && !cfg.Find("STM32H7_INTERNAL_FLASH").Editable,
            "Real ics-stm32h743xi must derive STM32H7_INTERNAL_FLASH='y' (read-only).");
    }
}

Console.WriteLine("InternalFlashChecks passed.");
return 0;

static void Check(bool condition, string message)
{
    if (!condition)
        throw new InvalidOperationException("InternalFlashChecks FAILED: " + message);
}

static void ExpectThrows<TException>(string label, Action action) where TException : Exception
{
    try
    {
        action();
    }
    catch (TException)
    {
        return;
    }

    throw new InvalidOperationException($"[{label}] expected {typeof(TException).Name}, but succeeded.");
}

static void ExpectError(string label, BoardDefinition board, string expectedTag)
{
    try
    {
        var profile = HardwareProfile.From(board, mainSourceFile: "board.cs");
        profile.Validate();
    }
    catch (InvalidDataException ex) when (ex.Message.Contains(expectedTag, StringComparison.Ordinal))
    {
        return;
    }
    catch (InvalidDataException ex)
    {
        throw new InvalidOperationException(
            $"[{label}] expected error containing '{expectedTag}', got: {ex.Message}");
    }

    throw new InvalidOperationException($"[{label}] expected validation error '{expectedTag}', but succeeded.");
}

static H743ClockPlan MakeH743ClockPlan() => new()
{
    HseCrystalHz = 25_000_000,
    SupplyMode = H743SupplyMode.LdoOnly,
    Pll1Source = Pll1ClockSource.HseCrystal,
    Pll1M = 5, Pll1N = 192, Pll1P = 2, Pll1Q = 4,
    Pll2M = 5, Pll2N = 80, Pll2R = 2,
    QspiSource = QspiClockSource.Pll2R,
    SystemSource = SystemClockSource.Pll1P,
    CpuDivider = 1, AhbDivider = 2,
    Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
};

static Uart MakeConsoleUart(PartSelection chip) =>
    new("uart0", chip.USART1) { Tx = chip.PA9, Rx = chip.PA10 };

sealed class H743IfTestBoard(
    H743ClockPlan clk,
    DtbPartition dtb,
    Func<IEnumerable<IDeviceNode>> devicesFactory) : BoardDefinition
{
    public override string Name => "h743-iflash-test";
    public override IChip Chip => STM32H743XIH6.Chip;
    public override IClockPlan Clock => clk;
    public override IEnumerable<IDeviceNode> Devices => devicesFactory();
    public override Aliases Aliases => [Alias.Required("debug", "uart0")];
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new() { Dtb = dtb };
}

sealed class H723SingleBankTestBoard(
    DtbPartition dtb,
    Func<IEnumerable<IDeviceNode>> devicesFactory) : BoardDefinition
{
    public override string Name => "h723-iflash-test";
    public override IChip Chip => STM32H723ZGT6.Chip;
    public override IClockPlan Clock => new H723ClockPlan
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override IEnumerable<IDeviceNode> Devices => devicesFactory();
    public override Aliases Aliases => [Alias.Required("debug", "uart0")];
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new() { Dtb = dtb };
}

sealed class H743InternalFlashAndQspiMainBoard : BoardDefinition
{
    private static readonly PartSelection H743 = STM32H743XIH6.Chip;
    private static readonly QuadNorSpec TestNor32Mb = new(
        Name: "TestNor32Mb",
        ExpectedJedecId: 0x00EF4019u,
        TotalBytes: 32u * 1024u * 1024u,
        EraseSize: 4096u,
        BlockEraseSize: 65536u,
        PageSize: 256u,
        QuadReadCmd: 0x6C,
        QuadReadDummy: 8,
        QuadProgCmd: 0x34,
        SectorEraseCmd: 0x21,
        BlockEraseCmd: 0xDC,
        VolatileQeWrite: true,
        MaxHz: 104_000_000u);

    public override string Name => "h743-iflash-qspi-main";
    public override IChip Chip => H743;
    public override IClockPlan Clock => new H743ClockPlan
    {
        HseCrystalHz = 25_000_000,
        SupplyMode = H743SupplyMode.LdoOnly,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 5, Pll1N = 192, Pll1P = 2, Pll1Q = 4,
        Pll2M = 5, Pll2N = 80, Pll2R = 2,
        QspiSource = QspiClockSource.Pll2R,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new QspiFlash("qspi0", H743.QUADSPI)
        {
            Ncs = H743.PG6,
            Clk = H743.PF10,
            Wiring = QspiFlashWiring.DualFlash(
                bank1: [H743.PF8, H743.PF9, H743.PF7, H743.PF6],
                bank2: [H743.PH2, H743.PH3, H743.PG9, H743.PG14]),
            Profile = TestNor32Mb
        },
        InternalFlash.ForDtbPartition("dtb_flash", H743.FLASH),
        new Uart("uart0", H743.USART1) { Tx = H743.PA9, Rx = H743.PA10 }
    ];
    public override Aliases Aliases =>
    [
        Alias.Required("debug", "uart0"),
        Alias.Optional("storage", "qspi0"),
        Alias.Optional("dtb", "dtb_flash")
    ];
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x081E0000, 128 * 1024)
    };
}

sealed class H743MultiPartitionBoard : BoardDefinition
{
    private static readonly PartSelection H743 = STM32H743XIH6.Chip;

    public override string Name => "h743-iflash-multi";
    public override IChip Chip => H743;
    public override IClockPlan Clock => new H743ClockPlan
    {
        HseCrystalHz = 25_000_000,
        SupplyMode = H743SupplyMode.LdoOnly,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 5, Pll1N = 192, Pll1P = 2, Pll1Q = 4,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override IEnumerable<IDeviceNode> Devices =>
    [
        InternalFlash.ForDtbPartition("dtb_flash", H743.FLASH),
        new InternalFlash("nv_part", H743.FLASH) { Region = FlashRegion.Range(0x081C0000u, 128u * 1024u) },
        new Uart("uart0", H743.USART1) { Tx = H743.PA9, Rx = H743.PA10 }
    ];
    public override Aliases Aliases =>
    [
        Alias.Required("debug", "uart0"),
        Alias.Optional("dtb", "dtb_flash"),
        Alias.Optional("nv", "nv_part")
    ];
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x081E0000, 128 * 1024)
    };
}

sealed class H743AlsoSupportInternalFlashMainBoard : BoardDefinition
{
    private static readonly PartSelection H743 = STM32H743XIH6.Chip;

    public override string Name => "h743-also-iflash-main";
    public override IChip Chip => H743;
    public override IClockPlan Clock => new H743ClockPlan
    {
        HseCrystalHz = 25_000_000,
        SupplyMode = H743SupplyMode.LdoOnly,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 5, Pll1N = 192, Pll1P = 2, Pll1Q = 4,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Uart("uart0", H743.USART1) { Tx = H743.PA9, Rx = H743.PA10 }
    ];
    public override Aliases Aliases => [Alias.Required("debug", "uart0")];
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x081E0000, 128 * 1024),
        AlsoSupport = [InternalFlash.Support()],
        OptionalAliases = [("dtb", MtdFamily.Ref)]
    };
}

sealed class H743DerivedWithInternalFlashBoard : DerivedBoard<H743AlsoSupportInternalFlashMainBoard>
{
    private static readonly PartSelection H743 = STM32H743XIH6.Chip;

    public override string Name => "h743-derived-with-iflash";
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Base.Device("uart0"),
        InternalFlash.ForDtbPartition("dtb_flash", H743.FLASH)
    ];
    public override Aliases Aliases =>
    [
        Alias.Bind("debug", "uart0"),
        Alias.Bind("dtb", "dtb_flash")
    ];
    public override Chosen Chosen => new() { Console = "uart0" };
}
