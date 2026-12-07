#:project ../Config/CSConfig.Config.csproj
#:project ../Hardware/CSConfig.Hardware.csproj
#:project ../Codegen/CSConfig.Codegen.csproj
#:project ../Hosting/CSConfig.Hosting.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:property PublishAot=false
using System.Runtime.CompilerServices;
using System.Text.Json;
using CSConfig.Hardware;
using CSConfig.NuttX;
using CSConfig.NuttX.Families;

// 1. Reflection discovery, SSOT metadata, and TeardownOrder == 46 (strictly between gfx2d == 45 and input == 47)
{
    Assert(NuttXFamilyRegistry.IsSupported("jpeg") &&
           NuttXFamilyRegistry.MapCFamilyEnumMacro("jpeg") == "OS_FAMILY_JPEG" &&
           NuttXFamilyRegistry.IsSessionParked("jpeg") &&
           NuttXFamilyRegistry.MapResetFunction("jpeg") == "os_jpeg_family_reset" &&
           NuttXFamilyRegistry.TryGetPackage(JpegFamily.Ref, out var pkg) &&
           ReferenceEquals(pkg, JpegFamily.Package) &&
           pkg.TeardownOrder == 46,
        "JpegFamily must be auto-discovered with OS_FAMILY_JPEG, IsSessionParked=true, os_jpeg_family_reset, and TeardownOrder=46.");

    Assert(JpegFamily.Ref.ConfigSymbol == "OS_JPEG" &&
           JpegFamily.Ref.PublicHeader == "<nuttx/typed/jpeg.h>" &&
           JpegFamily.Ref.StorageHeader == "<nuttx/typed/backend/jpeg_storage.h>" &&
           JpegFamily.Ref.DeviceType.Name == "os_jpeg_dev" &&
           JpegFamily.Ref.FamilyConfigType.Name == "os_jpeg_family_config_t" &&
           JpegFamily.DefaultStorageBytesPerDevice == 32_768u,
        "JpegFamily.Ref metadata or constants mismatch.");

    var orderedNames = NuttXFamilyRegistry.All.Select(p => p.Family.Name).ToList();
    int idxDisplay = orderedNames.IndexOf("display");
    int idxGfx2d = orderedNames.IndexOf("gfx2d");
    int idxJpeg = orderedNames.IndexOf("jpeg");
    int idxInput = orderedNames.IndexOf("input");
    Assert(idxDisplay >= 0 && idxGfx2d > idxDisplay && idxJpeg == idxGfx2d + 1 && idxInput == idxJpeg + 1,
        $"Expected display < gfx2d (45) < jpeg (46) < input (47), got [{string.Join(", ", orderedNames)}].");

    var node = new FakeJpegNode("jpeg0");
    Assert(node.UsesDmaTransport &&
           node.Level == InitLevel.Bus &&
           JpegFamily.Package.DescribeDevice(node) == "hardware JPEG codec" &&
           JpegFamily.Package.DescribeDevice(new FakeNonJpegDisplayNode("lcd0")) is null,
        "JpegNodeBase defaults or DescribeDevice mismatch.");

    // StorageRequest.GetOrRebuild isolation across record with + reference-identity GetHashCode
    var origBufs = node.Storage.ToArray();
    var biggerNode = node with { McuBufBytes = 24_576u };
    var biggerBufs = biggerNode.Storage.ToArray();
    var renamedNode = node with { Name = "jpeg1" };
    var renamedBufs = renamedNode.Storage.ToArray();
    Assert(origBufs.Length == 4 &&
           origBufs.Sum(s => (long)s.Bytes) == 32_768L &&
           biggerBufs.Sum(s => (long)s.Bytes) == 57_344L &&
           renamedBufs[0].Name == "jpeg_jpeg1_mcu0" &&
           node.Storage.Sum(s => (long)s.Bytes) == 32_768L &&
           !ReferenceEquals(origBufs[0], biggerBufs[0]) &&
           !ReferenceEquals(origBufs[0], renamedBufs[0]),
        "JpegNodeBase subclass record with must rebuild StorageRequest without mutating original.");

    Assert(node.GetHashCode() == RuntimeHelpers.GetHashCode(node) &&
           biggerNode.GetHashCode() == RuntimeHelpers.GetHashCode(biggerNode) &&
           !node.Equals(node with { }),
        "JpegNodeBase must preserve reference-identity equality and GetHashCode.");
}

// 2. Kernel CSConfig.cs & Kconfig menu contract for OS_JPEG
{
    string repoRoot = ResolveRepoRoot();
    string jpegCsConfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "jpeg", "CSConfig.cs"));
    string jpegKconfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "jpeg", "Kconfig"));
    string typedCsConfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "CSConfig.cs"));
    string typedKconfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "Kconfig"));

    Assert(jpegCsConfig.Contains("\"OS_JPEG\"", StringComparison.Ordinal) &&
           jpegCsConfig.Contains(".Default(false)", StringComparison.Ordinal),
        "nuttx/drivers/typed/jpeg/CSConfig.cs must declare promptless OS_JPEG default false.");

    Assert(jpegKconfig.Contains("config OS_JPEG", StringComparison.Ordinal) &&
           jpegKconfig.Contains("default n", StringComparison.Ordinal),
        "nuttx/drivers/typed/jpeg/Kconfig must declare OS_JPEG default n.");

    Assert(typedCsConfig.Contains("Nuttx.Drivers.Typed.Jpeg.JpegMenu", StringComparison.Ordinal) &&
           typedKconfig.Contains("source \"drivers/typed/jpeg/Kconfig\"", StringComparison.Ordinal),
        "nuttx/drivers/typed/{CSConfig.cs,Kconfig} must include jpeg menu.");
}

// 3. Positive headless board (no display / no gfx2d!) + derived board omitting optional jpeg0 (fingerprint invariance)
{
    var mainBoard = new HeadlessJpegMainBoard();
    var derivedNoJpeg = new HeadlessJpegDerivedOmittedBoard();
    var profile = HardwareProfile.From(mainBoard, [(derivedNoJpeg, "devicetree/derived/no_jpeg.cs")]);

    var temp = Directory.CreateTempSubdirectory("csconfig-jpeg-headless-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string genDir = Path.Combine(temp.FullName, "generated", "typed");
        string fwC = File.ReadAllText(Path.Combine(genDir, "typed_firmware.c"));
        string devH = File.ReadAllText(Path.Combine(genDir, "devices.h"));
        byte[] mainDtb = File.ReadAllBytes(Path.Combine(genDir, "board.dtb"));
        byte[] derivedDtb = File.ReadAllBytes(Path.Combine(genDir, "headlessjpegderivedomittedboard.dtb"));

        Assert(fwC.Contains(".name = \"jpeg\"", StringComparison.Ordinal) &&
               fwC.Contains("OS_FAMILY_JPEG", StringComparison.Ordinal) &&
               fwC.Contains("OS_FAMILY_FLAG_SESSION_PARKED", StringComparison.Ordinal) &&
               fwC.Contains("os_jpeg_family_reset", StringComparison.Ordinal) &&
               fwC.Contains("g_os_jpeg_devs[1u]", StringComparison.Ordinal) &&
               fwC.Contains("g_os_jpeg_storage[32768u]", StringComparison.Ordinal) &&
               fwC.Contains("<nuttx/typed/backend/jpeg_storage.h>", StringComparison.Ordinal) &&
               fwC.Contains("OS_FIELD(os_jpeg_family_config_t, flags, U32)", StringComparison.Ordinal),
            "typed_firmware.c missing expected OS_FAMILY_JPEG emission or g_os_jpeg_storage pool.");

        Assert(devH.Contains("OS_ALIAS_JPEG", StringComparison.Ordinal) &&
               devH.Contains("os_jpeg_alias", StringComparison.Ordinal) &&
               devH.Contains("<nuttx/typed/jpeg.h>", StringComparison.Ordinal),
            "devices.h missing expected OS_ALIAS_JPEG declaration.");

        Assert(profile.ConfigRequirements.Any(r => r.Symbol == "OS_JPEG" && r.Required) &&
               profile.ConfigRequirements.Any(r => r.Symbol == "OS_DMA" && r.Required) &&
               !profile.ConfigRequirements.Any(r => r.Symbol == "OS_DISPLAY" && r.Required) &&
               !profile.ConfigRequirements.Any(r => r.Symbol == "OS_GFX2D" && r.Required),
            "Headless jpeg board must require OS_JPEG and OS_DMA without pulling in OS_DISPLAY or OS_GFX2D.");

        using var mainDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(mainDtb));
        using var derivedDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(derivedDtb));
        string mainFp = mainDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        string derivedFp = derivedDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        Assert(mainFp == derivedFp, "Main and derived DTBs must share exact firmware-fingerprint when jpeg0 is omitted.");

        var famProps = mainDoc.RootElement.GetProperty("root").GetProperty("nodes")
            .GetProperty("devices").GetProperty("nodes").GetProperty("jpeg0")
            .GetProperty("nodes").GetProperty("family-config").GetProperty("properties");
        Assert(famProps.GetProperty("flags").GetProperty("type").GetString() == "u32" &&
               famProps.GetProperty("flags").GetProperty("value").GetUInt32() == 0u,
            "jpeg0 DTB family-config.flags must decode to u32 0.");
    }
    finally
    {
        temp.Delete(recursive: true);
    }
}

// 4. Positive combined display (40) + gfx2d (45) + jpeg (46) + input (47) board teardown order
{
    var profile = HardwareProfile.From(new CombinedGraphicsAndJpegBoard());
    var temp = Directory.CreateTempSubdirectory("csconfig-jpeg-combo-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string fwC = File.ReadAllText(Path.Combine(temp.FullName, "generated", "typed", "typed_firmware.c"));
        int tblStart = fwC.IndexOf("g_os_families[]", StringComparison.Ordinal);
        int idxDisp = fwC.IndexOf(".name = \"display\"", tblStart, StringComparison.Ordinal);
        int idxGfx = fwC.IndexOf(".name = \"gfx2d\"", tblStart, StringComparison.Ordinal);
        int idxJpeg = fwC.IndexOf(".name = \"jpeg\"", tblStart, StringComparison.Ordinal);
        int idxInput = fwC.IndexOf(".name = \"input\"", tblStart, StringComparison.Ordinal);
        Assert(tblStart >= 0 && idxDisp > tblStart && idxGfx > idxDisp && idxJpeg > idxGfx && idxInput > idxJpeg,
            "g_os_families[] must emit display (40) < gfx2d (45) < jpeg (46) < input (47) for reverse teardown.");
    }
    finally
    {
        temp.Delete(recursive: true);
    }
}

// 5. Positive AlsoSupport pre-reservation (no jpeg0 on main board, enabled on derived board)
{
    var profile = HardwareProfile.From(
        new AlsoSupportJpegMainBoard(),
        [(new AlsoSupportJpegDerivedBoard(), "devicetree/derived/with_jpeg.cs")]);

    var temp = Directory.CreateTempSubdirectory("csconfig-jpeg-alsosupport-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string fwC = File.ReadAllText(Path.Combine(temp.FullName, "generated", "typed", "typed_firmware.c"));
        Assert(fwC.Contains("g_os_jpeg_devs[1u]", StringComparison.Ordinal) &&
               fwC.Contains("g_os_jpeg_storage[32768u]", StringComparison.Ordinal) &&
               profile.ConfigRequirements.Any(r => r.Symbol == "OS_JPEG" && r.Required) &&
               profile.ConfigRequirements.Any(r => r.Symbol == "OS_DMA" && r.Required),
            "AlsoSupport must reserve g_os_jpeg_devs[1u], g_os_jpeg_storage[32768u], OS_JPEG, and OS_DMA.");
    }
    finally
    {
        temp.Delete(recursive: true);
    }
}

// 6. Positive Firmware.Capacity auto-scaling and explicit storageBytes
{
    var autoScaledProfile = HardwareProfile.From(new CustomJpegBoard(
        [new FakeJpegNode("jpeg0")],
        capacities: [JpegFamily.Max(devices: 3u)]));
    var autoCap = autoScaledProfile.GetFamilyCapacity(JpegFamily.Ref);
    Assert(autoCap[JpegFamily.DevicesBudgetKey] == 3u &&
           autoCap[JpegFamily.StorageBytesBudgetKey] == 3u * JpegFamily.DefaultStorageBytesPerDevice,
        $"Expected auto-scaled JPEG capacity {{devices:3, storageBytes:{3u * JpegFamily.DefaultStorageBytesPerDevice}}}, got {autoCap[JpegFamily.StorageBytesBudgetKey]}.");

    var explicitProfile = HardwareProfile.From(new CustomJpegBoard(
        [new FakeJpegNode("jpeg0", mcuBufBytes: 6_144u, bsBufBytes: 2_048u)],
        capacities: [JpegFamily.Max(devices: 2u, storageBytes: 49_152u)]));
    var expCap = explicitProfile.GetFamilyCapacity(JpegFamily.Ref);
    Assert(expCap[JpegFamily.DevicesBudgetKey] == 2u &&
           expCap[JpegFamily.StorageBytesBudgetKey] == 49_152u,
        $"Expected explicit JPEG capacity {{devices:2, storageBytes:49152}}, got {expCap[JpegFamily.StorageBytesBudgetKey]}.");

    var directRgbProfile = HardwareProfile.From(new CustomJpegBoard(
        [new FakeDirectRgbJpegNode("jpeg0")],
        capacities: [JpegFamily.Max(devices: 2u, storageBytes: 0u)]));
    var directCap = directRgbProfile.GetFamilyCapacity(JpegFamily.Ref);
    Assert(directCap[JpegFamily.DevicesBudgetKey] == 2u &&
           directCap[JpegFamily.StorageBytesBudgetKey] == 0u,
        "DIRECT_RGB zero-storage JPEG capacity override must preserve storageBytes == 0.");
}

// 7. Negative gates (Support, MergeCapacity 64-bit overflow & orphan pool, CheckSubset, Validate)
{
    // 7a. JpegFamily.Support argument guards
    AssertThrows<ArgumentException>(
        () => JpegFamily.Support(FakeNonJpegDisplayNode.DisplayDriver),
        "SupportWrongFamily");
    AssertThrows<ArgumentOutOfRangeException>(
        () => JpegFamily.Support(FakeJpegNode.JpegDriver, maxDevices: 0u),
        "SupportZeroDevices");
    AssertThrows<ArgumentOutOfRangeException>(
        () => JpegFamily.Support(FakeJpegNode.JpegDriver, maxDevices: 200_000u),
        "SupportDefaultStorageBytesOverflow");

    // 7b. MergeCapacity 64-bit overflow -> structured OSCFG_* (NEVER raw OverflowException!)
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomJpegBoard(
            [],
            alsoSupport:
            [
                new DriverSupport(FakeJpegNode.JpegDriver, MaxDevices: uint.MaxValue,
                    Budgets: new Dictionary<string, uint> { ["devices"] = uint.MaxValue, ["storageBytes"] = 32_768u }),
                new DriverSupport(FakeJpegNode.JpegDriver, MaxDevices: 10u,
                    Budgets: new Dictionary<string, uint> { ["devices"] = 10u, ["storageBytes"] = 32_768u })
            ])),
        "OSCFG_CONFIG_MISSING",
        "exceeds 32-bit firmware capacity limit",
        "MergeCapacity-DevicesSumOverflow");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomJpegBoard(
            [],
            alsoSupport:
            [
                new DriverSupport(FakeJpegNode.JpegDriver, MaxDevices: 1u,
                    Budgets: new Dictionary<string, uint> { ["devices"] = 1u, ["storageBytes"] = 0xFFFF8000u }),
                new DriverSupport(FakeJpegNode.JpegDriver, MaxDevices: 1u,
                    Budgets: new Dictionary<string, uint> { ["devices"] = 1u, ["storageBytes"] = 65_536u })
            ])),
        "OSCFG_DMA_DOMAIN",
        "exceeds 32-bit firmware pool limit",
        "MergeCapacity-StorageBytesSumOverflow");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomJpegBoard(
            [],
            alsoSupport: [new DriverSupport(FakeJpegNode.JpegDriver, MaxDevices: 200_000u)])),
        "OSCFG_DMA_DOMAIN",
        "exceeds 32-bit pool limit",
        "MergeCapacity-AlsoSupportDefaultStorageOverflow");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomJpegBoard(
            [new FakeJpegNode("jpeg0")],
            capacities: [JpegFamily.Max(devices: 200_000u)])),
        "OSCFG_DMA_DOMAIN",
        "exceeds 32-bit firmware pool limit",
        "MergeCapacity-AutoScaleStorageOverflow");

    // 7c. Orphan storage pool with 0 devices + BuildStoragePools 0-device safety
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomJpegBoard(
            [],
            capacities: [JpegFamily.Max(devices: 0u, storageBytes: 32_768u)])),
        "OSCFG_CONFIG_MISSING",
        "0 JPEG devices",
        "MergeCapacity-OrphanStorageWithZeroDevices");

    Assert(
        JpegFamily.Package.BuildStoragePools(
            new Dictionary<string, uint> { ["devices"] = 0u, ["storageBytes"] = 32_768u },
            []).Count == 0,
        "BuildStoragePools must emit 0 pools when maxDevices == 0.");

    // 7d. AlsoSupport & Capacity validation negatives
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomJpegBoard(
            [],
            alsoSupport: [new DriverSupport(FakeJpegNode.JpegDriver, MaxDevices: 0u)])),
        "OSCFG_CONFIG_MISSING",
        "MaxDevices",
        "AlsoSupport-RawZeroMaxDevices");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomJpegBoard(
            [],
            alsoSupport: [new DriverSupport(FakeJpegNode.JpegDriver, MaxDevices: 1u,
                Budgets: new Dictionary<string, uint> { ["devices"] = 2u, ["storageBytes"] = 32_768u })])),
        "OSCFG_CONFIG_MISSING",
        "must match MaxDevices",
        "AlsoSupport-MismatchedDevicesBudget");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomJpegBoard(
            [],
            alsoSupport: [JpegFamily.Support(FakeJpegNode.JpegDriver, maxDevices: 1u, storageBytes: 1000u)])),
        "OSCFG_DMA_DOMAIN",
        "multiple of 32",
        "AlsoSupport-UnalignedStorageBytes");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomJpegBoard(
            [],
            alsoSupport: [new DriverSupport(FakeJpegNode.JpegDriver, MaxDevices: 1u,
                Budgets: new Dictionary<string, uint> { ["devices"] = 1u, ["storageBytes"] = 32_768u, ["bogus"] = 1u })])),
        "OSCFG_CONFIG_MISSING",
        "Unknown JPEG AlsoSupport budget key",
        "AlsoSupport-UnknownBudgetKey");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomJpegBoard(
            [new FakeJpegNode("jpeg0"), new FakeJpegNode("jpeg1", instanceId: 1u)],
            capacities: [JpegFamily.Max(devices: 1u)])),
        "OSCFG_CONFIG_MISSING",
        "cannot be less than",
        "Capacity-DevicesTooSmall");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomJpegBoard(
            [new FakeJpegNode("jpeg0")],
            capacities: [JpegFamily.Max(devices: 1u, storageBytes: 16_384u)])),
        "OSCFG_CONFIG_MISSING",
        "cannot be less than",
        "Capacity-StorageBytesTooSmall");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomJpegBoard(
            [new FakeJpegNode("jpeg0")],
            capacities: [JpegFamily.Max(devices: 1u, storageBytes: 32_770u)])),
        "OSCFG_DMA_DOMAIN",
        "multiple of 32",
        "Capacity-StorageBytesUnaligned");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomJpegBoard(
            [new FakeJpegNode("jpeg0")],
            capacities: [new FamilyCapacity(JpegFamily.Ref, new Dictionary<string, uint> { ["bogus"] = 1u })])),
        "OSCFG_CONFIG_MISSING",
        "Unknown JPEG capacity budget key",
        "Capacity-UnknownKey");

    // 7e. Derived board exceeding firmware devices or storageBytes capacity
    ExpectOscfgError(
        () => HardwareProfile.From(
            new HeadlessJpegMainBoard(),
            [(new TwoJpegDerivedBoard(), "devicetree/derived/two_jpeg.cs")]),
        "OSCFG_CONFIG_MISSING",
        "JPEG device(s)",
        "Derived-ExceedDevices");

    ExpectOscfgError(
        () => HardwareProfile.From(
            new HeadlessJpegMainBoard(),
            [(new BiggerStorageJpegDerivedBoard(), "devicetree/derived/big_jpeg.cs")]),
        "OSCFG_CONFIG_MISSING",
        "JPEG storage byte(s)",
        "Derived-ExceedStorageBytes");

    // 7f. JpegNodeBase.Validate negatives (non-zero flags, invalid name standalone + no duplicate in HardwareProfile, duplicate peripheral)
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomJpegBoard([new FakeJpegNode("jpeg0", flags: 1u)])),
        "OSCFG_VALUE_RANGE",
        "reserved flags",
        "NonZeroFlags");

    {
        var standaloneCtx = new ValidationContext();
        new FakeJpegNode("0bad-jpeg").Validate(standaloneCtx);
        Assert(standaloneCtx.Errors.Count == 1 && standaloneCtx.Errors[0].Category == "OSCFG_TOPOLOGY",
            $"Expected 1 standalone OSCFG_TOPOLOGY error for '0bad-jpeg', got {standaloneCtx.Errors.Count}.");

        bool caught = false;
        try
        {
            _ = HardwareProfile.From(new CustomJpegBoard([new FakeJpegNode("0bad-jpeg")]));
        }
        catch (InvalidDataException ex)
        {
            caught = true;
            int topoCount = ex.Message
                .Split(['\r', '\n'], StringSplitOptions.RemoveEmptyEntries)
                .Count(l => l.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal));
            Assert(topoCount == 1, $"Expected exact 1 OSCFG_TOPOLOGY error for '0bad-jpeg', got {topoCount}:\n{ex.Message}");
        }
        Assert(caught, "Expected HardwareProfile.From to reject invalid device name '0bad-jpeg'.");
    }

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomJpegBoard(
            [new FakeJpegNode("jpeg0", instanceId: 0u), new FakeJpegNode("jpeg1", instanceId: 0u)])),
        "OSCFG_",
        "JPEG_0",
        "DuplicatePeripheralResource");
}

Console.WriteLine("PASS: JpegFamilyChecks (all positive, Gate 1 fingerprint invariance, and negative gates passed)");

static void Assert(bool cond, string message)
{
    if (!cond)
        throw new InvalidOperationException("JpegFamilyChecks failed: " + message);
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

    throw new InvalidOperationException($"[{caseName}] Expected {typeof(TException).Name}, but succeeded.");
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
            $"[{caseName}] Expected substring '{expectedSubstring}', got:\n{ex.Message}");
        return;
    }

    throw new InvalidOperationException($"[{caseName}] Expected InvalidDataException ({expectedCategory}), but succeeded.");
}

static string ResolveRepoRoot()
{
    var dir = new DirectoryInfo(Directory.GetCurrentDirectory());
    while (dir is not null)
    {
        if (File.Exists(Path.Combine(dir.FullName, "nuttx", "drivers", "typed", "jpeg", "CSConfig.cs")))
            return dir.FullName;
        dir = dir.Parent;
    }

    throw new DirectoryNotFoundException("Could not locate repository root containing nuttx/drivers/typed/jpeg/CSConfig.cs.");
}

sealed class FakeJpegChip : IChip
{
    public static FakeJpegChip Instance { get; } = new();
    public string Name => "FAKE_JPEG_SOC";
    public string Architecture => "generic";
    public IReadOnlyDictionary<string, string> Identity => new Dictionary<string, string>
    {
        ["part"] = "FAKE_JPEG_SOC",
        ["nuttx_part"] = "FAKE_JPEG_SOC",
        ["package"] = "BGA100",
        ["cpu"] = "generic-cpu",
        ["arch_family"] = "generic",
        ["chip_id"] = "fake",
        ["isa"] = "generic",
        ["cpu_flags"] = "",
        ["flash_bytes"] = "1048576",
        ["ram_base"] = "0x20000000"
    };
    public IReadOnlyList<MemoryWindow> MemoryWindows { get; } =
    [
        new("MAIN_RAM", 0x20000000UL, 0x20000000UL, 512UL * 1024UL,
            (1UL << 0) | (1UL << 1) | (1UL << 5) | (1UL << 11),
            MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32u)
    ];
    public IReadOnlyList<IProviderNode> Providers => [FakeJpegProvider.Instance];
}

sealed class FakeJpegProvider : IProviderNode
{
    public static FakeJpegProvider Instance { get; } = new();
    public string Symbol => "fake_jpeg_clk";
    public string Header => "<stdint.h>";
    public ResourceKind Kind => ResourceKind.Clock;
    public CValue? ConfigSchema => new CStruct(
        new CType("fake_jpeg_clk_config_t", "<stdint.h>"),
        [new CField("id", new CInt(0UL, CIntKind.U32))]);
}

sealed class FakeJpegClockPlan : IClockPlan
{
    public ulong SystemClockHz => 240_000_000UL;
    public CValue Config => new CStruct(new CType("fake_clk_t", "<stdint.h>"),
        [new CField("sys_hz", new CInt(SystemClockHz, CIntKind.U64))]);
    public void Validate(ValidationContext ctx, IChip chip) { }
}

sealed record FakeJpegNode : JpegNodeBase
{
    public static readonly DriverRef JpegDriver = new(
        "fake_jpeg_driver",
        "test,fake-jpeg",
        "<stdint.h>",
        "FAKE_JPEG",
        JpegFamily.Ref,
        SupportsDma: true,
        ConfigSchema: new CStruct(
            new CType("fake_jpeg_driver_config_t", "<stdint.h>"),
            [
                new CField("instance_id", new CInt(0UL, CIntKind.U32)),
                new CField("mcu_buf0", new CRefStorage(new StorageRequest("proto_mcu0", 12_288u, 32u))),
                new CField("mcu_buf1", new CRefStorage(new StorageRequest("proto_mcu1", 12_288u, 32u))),
                new CField("bs_buf0", new CRefStorage(new StorageRequest("proto_bs0", 4_096u, 32u))),
                new CField("bs_buf1", new CRefStorage(new StorageRequest("proto_bs1", 4_096u, 32u)))
            ]));

    private readonly uint instanceId;
    private StorageRequest? mcu0;
    private StorageRequest? mcu1;
    private StorageRequest? bs0;
    private StorageRequest? bs1;

    public FakeJpegNode(string name, uint instanceId = 0u, uint mcuBufBytes = 12_288u, uint bsBufBytes = 4_096u, uint flags = 0u)
        : base(name)
    {
        this.instanceId = instanceId;
        McuBufBytes = mcuBufBytes;
        BsBufBytes = bsBufBytes;
        Flags = flags;
    }

    public uint McuBufBytes { get; init; }
    public uint BsBufBytes { get; init; }

    private StorageRequest Mcu0 => StorageRequest.GetOrRebuild(ref mcu0, $"jpeg_{Name}_mcu0", McuBufBytes, 32u);
    private StorageRequest Mcu1 => StorageRequest.GetOrRebuild(ref mcu1, $"jpeg_{Name}_mcu1", McuBufBytes, 32u);
    private StorageRequest Bs0 => StorageRequest.GetOrRebuild(ref bs0, $"jpeg_{Name}_bs0", BsBufBytes, 32u);
    private StorageRequest Bs1 => StorageRequest.GetOrRebuild(ref bs1, $"jpeg_{Name}_bs1", BsBufBytes, 32u);

    public override DriverRef Driver => JpegDriver;

    public override IEnumerable<StorageRequest> Storage => [Mcu0, Mcu1, Bs0, Bs1];

    public override IEnumerable<ResourceUse> Resources =>
    [
        new ResourceUse(
            FakeJpegProvider.Instance,
            new CStruct(
                new CType("fake_jpeg_clk_config_t", "<stdint.h>"),
                [new CField("id", new CInt(instanceId, CIntKind.U32))]),
            [new ResourceKey("peripheral", $"JPEG_{instanceId}")])
    ];

    public override CValue HwConfig => new CStruct(
        JpegDriver.ConfigType,
        [
            new CField("instance_id", new CInt(instanceId, CIntKind.U32)),
            new CField("mcu_buf0", new CRefStorage(Mcu0)),
            new CField("mcu_buf1", new CRefStorage(Mcu1)),
            new CField("bs_buf0", new CRefStorage(Bs0)),
            new CField("bs_buf1", new CRefStorage(Bs1))
        ]);

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed record FakeDirectRgbJpegNode : JpegNodeBase
{
    public static readonly DriverRef DirectDriver = new(
        "fake_direct_jpeg_driver",
        "test,fake-direct-jpeg",
        "<stdint.h>",
        "FAKE_DIRECT_JPEG",
        JpegFamily.Ref,
        SupportsDma: true,
        ConfigSchema: new CStruct(
            new CType("fake_direct_jpeg_driver_config_t", "<stdint.h>"),
            [new CField("instance_id", new CInt(0UL, CIntKind.U32))]));

    public FakeDirectRgbJpegNode(string name) : base(name) { }

    public override DriverRef Driver => DirectDriver;
    public override IEnumerable<StorageRequest> Storage => [];
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => new CStruct(
        DirectDriver.ConfigType,
        [new CField("instance_id", new CInt(0UL, CIntKind.U32))]);
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed record FakeNonJpegDisplayNode : DisplayNodeBase
{
    public static readonly DriverRef DisplayDriver = new(
        "fake_disp_driver",
        "test,fake-disp",
        "<stdint.h>",
        "FAKE_DISP",
        DisplayFamily.Ref,
        ConfigSchema: new CStruct(
            new CType("fake_disp_driver_config_t", "<stdint.h>"),
            [new CField("width", new CInt(128UL, CIntKind.U16))]));

    public FakeNonJpegDisplayNode(string name) : base(name)
    {
        Width = 128;
        Height = 64;
        UsesHardwareScanout = false;
    }

    public override DriverRef Driver => DisplayDriver;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => new CStruct(
        DisplayDriver.ConfigType,
        [new CField("width", new CInt(Width, CIntKind.U16))]);
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed record FakeNonJpegGfx2dNode : Gfx2dNodeBase
{
    public static readonly DriverRef GfxDriver = new(
        "fake_gfx2d_driver",
        "test,fake-gfx2d",
        "<stdint.h>",
        "FAKE_GFX2D",
        Gfx2dFamily.Ref,
        SupportsDma: true,
        ConfigSchema: new CStruct(
            new CType("fake_gfx2d_driver_config_t", "<stdint.h>"),
            [new CField("instance_id", new CInt(0UL, CIntKind.U32))]));

    public FakeNonJpegGfx2dNode(string name) : base(name) { }

    public override DriverRef Driver => GfxDriver;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => new CStruct(
        GfxDriver.ConfigType,
        [new CField("instance_id", new CInt(0UL, CIntKind.U32))]);
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed record FakeNonJpegInputNode : InputNodeBase
{
    public static readonly DriverRef InputDriver = new(
        "fake_input_driver",
        "test,fake-input",
        "<stdint.h>",
        "FAKE_INPUT",
        InputFamily.Ref,
        ConfigSchema: new CStruct(
            new CType("fake_input_driver_config_t", "<stdint.h>"),
            [new CField("instance_id", new CInt(0UL, CIntKind.U32))]));

    public FakeNonJpegInputNode(string name) : base(name) { }

    public override DriverRef Driver => InputDriver;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => new CStruct(
        InputDriver.ConfigType,
        [new CField("instance_id", new CInt(0UL, CIntKind.U32))]);
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed class HeadlessJpegMainBoard : BoardDefinition
{
    public override IChip Chip => FakeJpegChip.Instance;
    public override IClockPlan Clock => new FakeJpegClockPlan();
    public override IEnumerable<IDeviceNode> Devices => [new FakeJpegNode("jpeg0")];
    public override Aliases Aliases => [Alias.Optional("jpeg", "jpeg0")];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL)
    };
}

sealed class HeadlessJpegDerivedOmittedBoard : DerivedBoard<HeadlessJpegMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices => [];
    public override Aliases Aliases => Aliases.Empty;
}

sealed class TwoJpegDerivedBoard : DerivedBoard<HeadlessJpegMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeJpegNode("jpeg0", instanceId: 0u),
        new FakeJpegNode("jpeg1", instanceId: 1u)
    ];
}

sealed class BiggerStorageJpegDerivedBoard : DerivedBoard<HeadlessJpegMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeJpegNode("jpeg0", instanceId: 0u, mcuBufBytes: 24_576u, bsBufBytes: 4_096u)
    ];
}

sealed class CombinedGraphicsAndJpegBoard : BoardDefinition
{
    public override IChip Chip => FakeJpegChip.Instance;
    public override IClockPlan Clock => new FakeJpegClockPlan();
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeNonJpegInputNode("keys0"),
        new FakeJpegNode("jpeg0"),
        new FakeNonJpegGfx2dNode("gfx0"),
        new FakeNonJpegDisplayNode("lcd0")
    ];
    public override Aliases Aliases =>
    [
        Alias.Required("display", "lcd0"),
        Alias.Required("gfx2d", "gfx0"),
        Alias.Required("jpeg", "jpeg0"),
        Alias.Required("input", "keys0")
    ];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL)
    };
}

sealed class AlsoSupportJpegMainBoard : BoardDefinition
{
    public override IChip Chip => FakeJpegChip.Instance;
    public override IClockPlan Clock => new FakeJpegClockPlan();
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL),
        AlsoSupport = [JpegFamily.Support(FakeJpegNode.JpegDriver, maxDevices: 1)],
        OptionalAliases = [("jpeg", JpegFamily.Ref)]
    };
}

sealed class AlsoSupportJpegDerivedBoard : DerivedBoard<AlsoSupportJpegMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices => [new FakeJpegNode("jpeg0")];
    public override Aliases Aliases => [Alias.Bind("jpeg", "jpeg0")];
}

sealed class CustomJpegBoard(
    IReadOnlyList<IDeviceNode> devices,
    IReadOnlyList<DriverSupport>? alsoSupport = null,
    IReadOnlyList<FamilyCapacity>? capacities = null) : BoardDefinition
{
    public override IChip Chip => FakeJpegChip.Instance;
    public override IClockPlan Clock => new FakeJpegClockPlan();
    public override IEnumerable<IDeviceNode> Devices => devices;
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL),
        AlsoSupport = alsoSupport ?? [],
        Capacity = capacities ?? []
    };
}
