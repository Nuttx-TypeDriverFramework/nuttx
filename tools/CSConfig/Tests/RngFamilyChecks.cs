#:project ../Config/CSConfig.Config.csproj
#:project ../Hardware/CSConfig.Hardware.csproj
#:project ../Codegen/CSConfig.Codegen.csproj
#:project ../Hosting/CSConfig.Hosting.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:project ../../../../modules/ST/soc/stm32/h7/host/Stm32H7Host.csproj
#:property PublishAot=false
using System.Runtime.CompilerServices;
using System.Text.Json;
using CSConfig.Hardware;
using CSConfig.NuttX;
using CSConfig.NuttX.Families;
using ST.STM32.STM32H7;
using ST.STM32.STM32H7.Host;
using ST.STM32.STM32H7.STM32H723;
using ST.STM32.STM32H7.STM32H743;

// 1. Reflection auto-discovery, SSOT metadata, and TeardownOrder == 51 (crc=50 < rng=51 < wdt=52)
{
    Assert(NuttXFamilyRegistry.IsSupported("rng") &&
           NuttXFamilyRegistry.MapCFamilyEnumMacro("rng") == "OS_FAMILY_RNG" &&
           NuttXFamilyRegistry.IsSessionParked("rng") &&
           NuttXFamilyRegistry.MapResetFunction("rng") == "os_rng_family_reset" &&
           NuttXFamilyRegistry.TryGetPackage(RngFamily.Ref, out var pkg) &&
           ReferenceEquals(pkg, RngFamily.Package) &&
           pkg.TeardownOrder == 51,
        "RngFamily must be auto-discovered with OS_FAMILY_RNG, SessionParked=true, os_rng_family_reset, and TeardownOrder=51.");

    Assert(RngFamily.Ref.ConfigSymbol == "OS_RNG" &&
           RngFamily.Ref.PublicHeader == "<nuttx/typed/rng.h>" &&
           RngFamily.Ref.StorageHeader == "<nuttx/typed/backend/rng_storage.h>" &&
           RngFamily.Ref.DeviceType.Name == "os_rng_dev",
        "RngFamily.Ref metadata mismatch.");

    var orderedNames = NuttXFamilyRegistry.All.Select(p => p.Family.Name).ToList();
    int idxCrc = orderedNames.IndexOf("crc");
    int idxRng = orderedNames.IndexOf("rng");
    int idxWdt = orderedNames.IndexOf("wdt");
    Assert(idxCrc >= 0 && idxRng > idxCrc && idxWdt > idxRng,
        $"Expected crc (50) < rng (51) < wdt (52), got [{string.Join(", ", orderedNames)}].");

    var nodeA = new FakeRngNode("rng0");
    var nodeB = new FakeRngNode("rng0");
    Assert(nodeA.Level == InitLevel.Bus &&
           RngFamily.Package.DescribeDevice(nodeA) == "hardware TRNG" &&
           RngFamily.Package.DescribeDevice(new FakeNonRngDisplayNode("lcd0")) is null &&
           nodeA.GetHashCode() == RuntimeHelpers.GetHashCode(nodeA) &&
           nodeB.GetHashCode() == RuntimeHelpers.GetHashCode(nodeB),
        "RngNodeBase defaults, DescribeDevice, or reference-identity GetHashCode mismatch.");
}

// 2. Kernel CSConfig.cs & Kconfig menu contract for CONFIG_OS_RNG_SLICE_BYTES (default 256, range 16..4096)
{
    string repoRoot = ResolveRepoRoot();
    string rngCsConfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "rng", "CSConfig.cs"));
    string rngKconfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "rng", "Kconfig"));
    string typedCsConfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "CSConfig.cs"));
    string typedKconfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "Kconfig"));

    Assert(rngCsConfig.Contains("\"OS_RNG\"", StringComparison.Ordinal) &&
           rngCsConfig.Contains("\"OS_RNG_SLICE_BYTES\"", StringComparison.Ordinal) &&
           rngCsConfig.Contains(".Default(256)", StringComparison.Ordinal) &&
           rngCsConfig.Contains("RuleValue.From(\"16\")", StringComparison.Ordinal) &&
           rngCsConfig.Contains("RuleValue.From(\"4096\")", StringComparison.Ordinal) &&
           rngCsConfig.Contains("multiple of 4 bytes", StringComparison.OrdinalIgnoreCase),
        "nuttx/drivers/typed/rng/CSConfig.cs must declare OS_RNG and OS_RNG_SLICE_BYTES (default 256, range 16..4096, multiple of 4 bytes).");

    Assert(rngKconfig.Contains("config OS_RNG", StringComparison.Ordinal) &&
           rngKconfig.Contains("config OS_RNG_SLICE_BYTES", StringComparison.Ordinal) &&
           rngKconfig.Contains("default 256", StringComparison.Ordinal) &&
           rngKconfig.Contains("range 16 4096", StringComparison.Ordinal) &&
           rngKconfig.Contains("multiple of 4 bytes", StringComparison.OrdinalIgnoreCase),
        "nuttx/drivers/typed/rng/Kconfig must declare OS_RNG and OS_RNG_SLICE_BYTES (default 256, range 16..4096, multiple of 4 bytes).");

    Assert(typedCsConfig.Contains("Nuttx.Drivers.Typed.Rng.RngMenu", StringComparison.Ordinal) &&
           typedKconfig.Contains("source \"drivers/typed/rng/Kconfig\"", StringComparison.Ordinal),
        "nuttx/drivers/typed/{CSConfig.cs,Kconfig} must include rng menu.");
}

// 3. Generic RngFamily main board + derived board omitting optional rng0 (fingerprint invariance)
{
    var mainBoard = new FakeRngMainBoard();
    var derivedNoRng = new FakeRngDerivedOmittedBoard();
    var profile = HardwareProfile.From(mainBoard, [(derivedNoRng, "devicetree/derived/no_rng.cs")]);

    var temp = Directory.CreateTempSubdirectory("csconfig-rng-main-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string genDir = Path.Combine(temp.FullName, "generated", "typed");
        string fwC = File.ReadAllText(Path.Combine(genDir, "typed_firmware.c"));
        string devH = File.ReadAllText(Path.Combine(genDir, "devices.h"));
        byte[] mainDtb = File.ReadAllBytes(Path.Combine(genDir, "board.dtb"));
        byte[] derivedDtb = File.ReadAllBytes(Path.Combine(genDir, "fakerngderivedomittedboard.dtb"));

        Assert(fwC.Contains(".name = \"rng\"", StringComparison.Ordinal) &&
               fwC.Contains("OS_FAMILY_RNG", StringComparison.Ordinal) &&
               fwC.Contains("OS_FAMILY_FLAG_SESSION_PARKED", StringComparison.Ordinal) &&
               fwC.Contains("os_rng_family_reset", StringComparison.Ordinal) &&
               fwC.Contains("g_os_rng_devs[1u]", StringComparison.Ordinal) &&
               fwC.Contains("<nuttx/typed/backend/rng_storage.h>", StringComparison.Ordinal) &&
               fwC.Contains("OS_FIELD(os_rng_family_config_t, flags, U32)", StringComparison.Ordinal),
            "typed_firmware.c missing expected OS_FAMILY_RNG emission.");

        Assert(devH.Contains("OS_ALIAS_RNG", StringComparison.Ordinal) &&
               devH.Contains("os_rng_alias", StringComparison.Ordinal) &&
               devH.Contains("<nuttx/typed/rng.h>", StringComparison.Ordinal),
            "devices.h missing expected OS_ALIAS_RNG declaration.");

        Assert(profile.ConfigRequirements.Any(r => r.Symbol == "OS_RNG" && r.Required) &&
               !profile.ConfigRequirements.Any(r => r.Symbol == "OS_DMA" && r.Required),
            "Standalone RNG board must require OS_RNG without pulling in OS_DMA.");

        string mainFp = ReadFingerprintHex(mainDtb);
        string derivedFp = ReadFingerprintHex(derivedDtb);
        Assert(mainFp == derivedFp, "Main and derived DTBs must share exact firmware-fingerprint when rng0 is omitted.");
    }
    finally
    {
        temp.Delete(recursive: true);
    }
}

// 4. Generic RngFamily negative gates
{
    AssertThrows<ArgumentException>(
        () => RngFamily.Support(FakeNonRngDisplayNode.DisplayDriver),
        "SupportWrongFamily");

    AssertThrows<ArgumentOutOfRangeException>(
        () => RngFamily.Support(FakeRngNode.RngDriver, maxDevices: 0),
        "SupportZeroDevices");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomFakeRngBoard([new FakeRngNode("rng0", flags: 1u)])),
        "OSCFG_VALUE_RANGE",
        "reserved flags",
        "NonZeroFlags");

    {
        var ctx = new ValidationContext();
        var merged = RngFamily.Package.MergeCapacity(
            mainDevices: [new FakeRngNode("rng0")],
            alsoSupport: [RngFamily.Support(FakeRngNode.RngDriver, maxDevices: uint.MaxValue)],
            explicitCapacities: [],
            ctx: ctx);
        Assert(ctx.Errors.Any(e => e.Category == "OSCFG_VALUE_RANGE") &&
               merged[RngFamily.DevicesBudgetKey] == uint.MaxValue,
            "MergeCapacity must report OSCFG_VALUE_RANGE on uint32 overflow rather than throwing OverflowException.");
    }

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomFakeRngBoard(
            [new FakeRngNode("rng0"), new FakeRngNode("rng1", instanceId: 1u)],
            capacities: [RngFamily.Max(devices: 1)])),
        "OSCFG_CONFIG_MISSING",
        "cannot be less than",
        "CapacityTooSmall");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomFakeRngBoard(
            [new FakeRngNode("rng0")],
            capacities: [new FamilyCapacity(RngFamily.Ref, new Dictionary<string, uint> { ["bogus"] = 2u })])),
        "OSCFG_CONFIG_MISSING",
        "Unknown RNG capacity budget key",
        "UnknownBudgetKey");

    ExpectOscfgError(
        () => HardwareProfile.From(
            new FakeRngMainBoard(),
            [(new TwoFakeRngDerivedBoard(), "devicetree/derived/two_rng.cs")]),
        "OSCFG_CONFIG_MISSING",
        "exceeding firmware capacity",
        "DerivedExceedsCapacity");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomFakeRngBoard([new FakeRngNode("0bad-rng")])),
        "OSCFG_TOPOLOGY",
        "valid C identifier",
        "BadDeviceName");
}

// 5. STM32H7 clock matrix, node validation & Gate 1 AlsoSupport fingerprint identity
{
    var h723 = STM32H723ZGT6.Chip;
    var h743 = STM32H743XIH6.Chip;

    // 5a. Omitting RngSource auto-promotes to STM32H7_RNG_CLK_HSI48 without touching usb_source
    {
        var profile = HardwareProfile.From(
            new H723RngMainBoard(MakeH723Clock(rngSource: null)),
            [(new H723RngOmittedDerivedBoard(), "devicetree/derived/no_rng.cs")]);

        var temp = Directory.CreateTempSubdirectory("csconfig-h723-rng-auto-");
        try
        {
            PlatformArtifacts.Write(temp.FullName, profile);
            string genDir = Path.Combine(temp.FullName, "generated", "typed");
            string fwC = File.ReadAllText(Path.Combine(genDir, "typed_firmware.c"));
            byte[] mainDtb = File.ReadAllBytes(Path.Combine(genDir, "board.dtb"));
            byte[] derivedDtb = File.ReadAllBytes(Path.Combine(genDir, "h723rngomittedderivedboard.dtb"));

            Assert(fwC.Contains(".rng_source = STM32H7_RNG_CLK_HSI48", StringComparison.Ordinal) &&
                   fwC.Contains(".usb_source = STM32H7_USB_CLK_NONE", StringComparison.Ordinal) &&
                   fwC.Contains(".usb_crs_sync = false", StringComparison.Ordinal) &&
                   fwC.Contains("g_os_rng_devs[1u]", StringComparison.Ordinal) &&
                   fwC.Contains("g_os_drv_priv_stm32h7_rng_driver[1u]", StringComparison.Ordinal),
                "Auto-promoted H723 RNG board must emit STM32H7_RNG_CLK_HSI48, keep USB disabled, and allocate rng pools.");

            Assert(ReadFingerprintHex(mainDtb) == ReadFingerprintHex(derivedDtb),
                "Derived H723 board omitting rng0 must preserve exact firmware-fingerprint.");
        }
        finally
        {
            temp.Delete(recursive: true);
        }
    }

    // 5b. Board without Rng keeps rng_source = STM32H7_RNG_CLK_NONE
    {
        var profile = HardwareProfile.From(new H723NoRngMainBoard(MakeH723Clock(rngSource: null)));
        var temp = Directory.CreateTempSubdirectory("csconfig-h723-norng-");
        try
        {
            PlatformArtifacts.Write(temp.FullName, profile);
            string fwC = File.ReadAllText(Path.Combine(temp.FullName, "generated", "typed", "typed_firmware.c"));
            Assert(fwC.Contains(".rng_source = STM32H7_RNG_CLK_NONE", StringComparison.Ordinal),
                "Board without RNG must keep rng_source = STM32H7_RNG_CLK_NONE.");
        }
        finally
        {
            temp.Delete(recursive: true);
        }
    }

    // 5c. Gate 1 Fingerprint Identity: AlsoSupport=[Rng.Support()] + RngSource=null == explicit RngSource=Hsi48
    {
        var profileNull = HardwareProfile.From(
            new H723AlsoSupportRngMainBoard(MakeH723Clock(rngSource: null)),
            [(new H723AlsoSupportRngDerivedBoard(), "devicetree/derived/with_rng.cs")]);

        var profileExplicit = HardwareProfile.From(
            new H723AlsoSupportRngMainBoard(MakeH723Clock(rngSource: RngClockSource.Hsi48)),
            [(new H723AlsoSupportRngDerivedBoard(), "devicetree/derived/with_rng.cs")]);

        var tempNull = Directory.CreateTempSubdirectory("csconfig-h723-rng-as-null-");
        var tempExpl = Directory.CreateTempSubdirectory("csconfig-h723-rng-as-expl-");
        try
        {
            PlatformArtifacts.Write(tempNull.FullName, profileNull);
            PlatformArtifacts.Write(tempExpl.FullName, profileExplicit);

            string fwNull = File.ReadAllText(Path.Combine(tempNull.FullName, "generated", "typed", "typed_firmware.c"));
            string fwExpl = File.ReadAllText(Path.Combine(tempExpl.FullName, "generated", "typed", "typed_firmware.c"));
            Assert(fwNull.Contains(".rng_source = STM32H7_RNG_CLK_HSI48", StringComparison.Ordinal) &&
                   fwExpl.Contains(".rng_source = STM32H7_RNG_CLK_HSI48", StringComparison.Ordinal),
                "AlsoSupport=[Rng.Support()] with RngSource=null must emit STM32H7_RNG_CLK_HSI48.");

            string fpNullMain = ReadFingerprintHex(File.ReadAllBytes(Path.Combine(tempNull.FullName, "generated", "typed", "board.dtb")));
            string fpNullDerived = ReadFingerprintHex(File.ReadAllBytes(Path.Combine(tempNull.FullName, "generated", "typed", "h723alsosupportrngderivedboard.dtb")));
            string fpExplMain = ReadFingerprintHex(File.ReadAllBytes(Path.Combine(tempExpl.FullName, "generated", "typed", "board.dtb")));

            Assert(fpNullMain == fpExplMain && fpNullMain == fpNullDerived,
                $"AlsoSupport+null fingerprint ({fpNullMain}) must be bit-identical to explicit Hsi48 ({fpExplMain}) and derived board ({fpNullDerived}).");
        }
        finally
        {
            tempNull.Delete(recursive: true);
            tempExpl.Delete(recursive: true);
        }
    }

    // 5d. Derived board adding Rng when mainboard has no Rng/AlsoSupport/RngSource rejected by Rng.ValidateFirmwareClock()
    {
        var clkPlan = MakeH723Clock(rngSource: null);
        var derivedRng = (Rng)new Rng("rng0", h723.RNG).Bind(new NodeBindContext(
            h723,
            clkPlan,
            assignedParent: null,
            new Dictionary<IDeviceNode, IDeviceNode>(ReferenceEqualityComparer.Instance),
            new ValidationContext()));
        var fwClock = new Stm32H7FirmwareClockContext(
            clkPlan,
            hasZeroDivider: false,
            UartClockSource.Pclk2,
            UartClockSource.Pclk1,
            UartClockSource.Pclk1,
            allFirmwareDevices: [],
            effectiveRngSource: RngClockSource.None);
        var ctx = new ValidationContext();
        derivedRng.ValidateFirmwareClock(fwClock, ctx);
        Assert(ctx.Errors.Any(e => e.Category == "OSCFG_CLOCK_CONFLICT"),
            "Rng.ValidateFirmwareClock must report OSCFG_CLOCK_CONFLICT when mainboard resolves rng_source=None.");
    }

    // 5e. Valid Pll1Q = 48 MHz passes (HSE 8 MHz, M=4, N=240 -> VCO=480 MHz, Q=10 -> 48 MHz, HCLK=240 MHz)
    {
        var pll1qOk = MakeH723Clock(pll1N: 240, pll1Q: 10, rngSource: RngClockSource.Pll1Q);
        pll1qOk.Validate();
        Assert(pll1qOk.RngKernelHz(h723.RNG) == 48_000_000u,
            "Valid PLL1Q=48 MHz must report RngKernelHz == 48 MHz.");
    }

    // 5f. Clock negative matrix (invalid enum, explicit None, Hsi48 HCLK<3MHz, Pll1Q fractional >48MHz, Pll1Q=100MHz, Pll1Q=4MHz CED)
    ExpectOscfgError(
        () => MakeH723Clock(rngSource: (RngClockSource)99).Validate(),
        "OSCFG_CLOCK_CONFLICT",
        "clock source enum",
        "InvalidRngEnum");

    ExpectOscfgError(
        () => HardwareProfile.From(new H723RngMainBoard(MakeH723Clock(rngSource: RngClockSource.None))),
        "OSCFG_CLOCK_CONFLICT",
        "None",
        "ExplicitNoneWithRng");

    ExpectOscfgError(
        () => new H723ClockPlan
        {
            HseCrystalHz = 8_000_000,
            Pll1Source = Pll1ClockSource.Hsi,
            Pll1M = 4,
            Pll1N = 20,
            Pll1P = 2,
            SystemSource = SystemClockSource.Hsi,
            CpuDivider = 16,
            AhbDivider = 2, // HCLK = 2 MHz -> 16 * 2 MHz = 32 MHz < 48 MHz
            Apb1Divider = 1,
            Apb2Divider = 1,
            Apb3Divider = 1,
            Apb4Divider = 1,
            RngSource = RngClockSource.Hsi48
        }.Validate(),
        "OSCFG_CLOCK_CONFLICT",
        "16 * HclkHz",
        "Hsi48LowHclk");

    // Fractional ceiling overflow: Hse=15_529_412, M=4 -> refIn=3_882_353 Hz, N=136 -> VCO=528_000_008 Hz;
    // P=2 -> SYSCLK=264_000_004, HCLK=132_000_002, PCLK=66_000_001; Q=11 -> floor=48_000_000, rem=8 -> ceil=48_000_001 > 48 MHz!
    ExpectOscfgError(
        () => new H723ClockPlan
        {
            HseCrystalHz = 15_529_412,
            Pll1Source = Pll1ClockSource.HseCrystal,
            Pll1M = 4,
            Pll1N = 136,
            Pll1P = 2,
            Pll1Q = 11,
            SystemSource = SystemClockSource.Pll1P,
            CpuDivider = 1,
            AhbDivider = 2,
            Apb1Divider = 2,
            Apb2Divider = 2,
            Apb3Divider = 2,
            Apb4Divider = 2,
            RngSource = RngClockSource.Pll1Q
        }.Validate(),
        "OSCFG_CLOCK_CONFLICT",
        "ceiling",
        "Pll1QFractionalCeilingOver48MHz");

    // Pll1Q = 100 MHz (HSE 8 MHz, M=4, N=250 -> VCO=500 MHz, Q=5 -> 100 MHz > 48 MHz)
    ExpectOscfgError(
        () => MakeH723Clock(pll1N: 250, pll1Q: 5, rngSource: RngClockSource.Pll1Q).Validate(),
        "OSCFG_CLOCK_CONFLICT",
        "48 MHz",
        "Pll1Q100MHz");

    // Pll1Q = 4 MHz vs HCLK = 240 MHz -> violates CED ratio 32 * 4 MHz = 128 MHz <= 240 MHz
    ExpectOscfgError(
        () => MakeH723Clock(pll1N: 240, pll1Q: 120, rngSource: RngClockSource.Pll1Q).Validate(),
        "OSCFG_CLOCK_CONFLICT",
        "CED ratio",
        "Pll1Q4MHzCedViolation");

    // 5g. Duplicate RNG instance on H723 -> OSCFG_RESOURCE_CONFLICT
    ExpectOscfgError(
        () => HardwareProfile.From(new H723CustomRngBoard(
            [new Rng("rng0", h723.RNG), new Rng("rng1", h723.RNG)],
            MakeH723Clock(rngSource: null))),
        "OSCFG_RESOURCE_CONFLICT",
        "RNG",
        "DuplicateStm32H7Rng");

    // 5h. Cross-part mismatch (H743.RNG on H723 board) -> OSCFG_TOPOLOGY
    ExpectOscfgError(
        () => HardwareProfile.From(new H723CustomRngBoard(
            [new Rng("rng0", h743.RNG)],
            MakeH723Clock(rngSource: null))),
        "OSCFG_TOPOLOGY",
        "STM32H743",
        "CrossPartRngMismatch");
}

Console.WriteLine("PASS: RngFamilyChecks (all positive, clock & Gate 1 fingerprint checks passed)");

static void Assert(bool cond, string message)
{
    if (!cond)
        throw new InvalidOperationException("RngFamilyChecks failed: " + message);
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

static string ReadFingerprintHex(byte[] dtb)
{
    using var doc = JsonDocument.Parse(FdtDecoder.DecodeToJson(dtb));
    return doc.RootElement.GetProperty("root").GetProperty("properties")
        .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
}

static string ResolveRepoRoot()
{
    var dir = new DirectoryInfo(Directory.GetCurrentDirectory());
    while (dir is not null)
    {
        if (File.Exists(Path.Combine(dir.FullName, "nuttx", "drivers", "typed", "rng", "CSConfig.cs")))
            return dir.FullName;
        dir = dir.Parent;
    }

    throw new DirectoryNotFoundException("Could not locate repository root containing nuttx/drivers/typed/rng/CSConfig.cs.");
}

static H723ClockPlan MakeH723Clock(
    uint pll1N = 275,
    uint? pll1Q = null,
    RngClockSource? rngSource = null) => new()
{
    HseCrystalHz = 8_000_000,
    Pll1Source = Pll1ClockSource.HseCrystal,
    Pll1M = 4,
    Pll1N = pll1N,
    Pll1P = 1,
    Pll1Q = pll1Q,
    SystemSource = SystemClockSource.Pll1P,
    CpuDivider = 1,
    AhbDivider = 2,
    Apb1Divider = 2,
    Apb2Divider = 2,
    Apb3Divider = 2,
    Apb4Divider = 2,
    RngSource = rngSource
};

sealed class FakeRngChip : IChip
{
    public static FakeRngChip Instance { get; } = new();
    public string Name => "FAKE_RNG_SOC";
    public string Architecture => "generic";
    public IReadOnlyDictionary<string, string> Identity => new Dictionary<string, string>
    {
        ["part"] = "FAKE_RNG_SOC",
        ["nuttx_part"] = "FAKE_RNG_SOC",
        ["package"] = "BGA100",
        ["cpu"] = "generic-cpu",
        ["arch_family"] = "generic",
        ["chip_id"] = "fake",
        ["isa"] = "generic",
        ["cpu_flags"] = "",
        ["flash_bytes"] = "1048576"
    };
    public IReadOnlyList<MemoryWindow> MemoryWindows { get; } =
    [
        new("MAIN_RAM", 0x20000000UL, 0x20000000UL, 512UL * 1024UL,
            (1UL << 0) | (1UL << 1),
            MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32u)
    ];
    public IReadOnlyList<IProviderNode> Providers => [FakeRngNode.ClockProvider];
}

sealed class FakeRngClockProvider : IProviderNode
{
    public string Symbol => "fake_rng_clk";
    public string Header => "<stdint.h>";
    public ResourceKind Kind => ResourceKind.Clock;
    public CValue? ConfigSchema => new CStruct(
        new CType("fake_rng_clk_config_t", "<stdint.h>"),
        [new CField("id", new CInt(0UL, CIntKind.U32))]);
}

sealed class FakeRngClockPlan : IClockPlan
{
    public ulong SystemClockHz => 200_000_000UL;
    public CValue Config => new CStruct(new CType("fake_clk_t", "<stdint.h>"),
        [new CField("sys_hz", new CInt(SystemClockHz, CIntKind.U64))]);
    public void Validate(ValidationContext ctx, IChip chip) { }
}

sealed record FakeRngNode : RngNodeBase
{
    public static readonly IProviderNode ClockProvider = new FakeRngClockProvider();

    public static readonly DriverRef RngDriver = new(
        "fake_rng_driver",
        "test,fake-rng",
        "<stdint.h>",
        "FAKE_RNG",
        RngFamily.Ref,
        SupportsPoll: true,
        SupportsIrq: false,
        SupportsDma: false,
        ConfigSchema: new CStruct(
            new CType("fake_rng_driver_config_t", "<stdint.h>"),
            [new CField("instance_id", new CInt(0UL, CIntKind.U32))]));

    private readonly uint instanceId;

    public FakeRngNode(string name, uint instanceId = 0u, uint flags = 0u) : base(name)
    {
        this.instanceId = instanceId;
        Flags = flags;
    }

    public override DriverRef Driver => RngDriver;

    public override IEnumerable<ResourceUse> Resources =>
    [
        new ResourceUse(
            ClockProvider,
            new CStruct(
                new CType("fake_rng_clk_config_t", "<stdint.h>"),
                [new CField("id", new CInt(instanceId, CIntKind.U32))]),
            [new ResourceKey("peripheral", $"RNG_{instanceId}")])
    ];

    public override CValue HwConfig => new CStruct(
        RngDriver.ConfigType,
        [new CField("instance_id", new CInt(instanceId, CIntKind.U32))]);

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed record FakeNonRngDisplayNode : DisplayNodeBase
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

    public FakeNonRngDisplayNode(string name) : base(name)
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

sealed class FakeRngMainBoard : BoardDefinition
{
    public override IChip Chip => FakeRngChip.Instance;
    public override IClockPlan Clock => new FakeRngClockPlan();
    public override IEnumerable<IDeviceNode> Devices => [new FakeRngNode("rng0")];
    public override Aliases Aliases => [Alias.Optional("rng", "rng0")];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL)
    };
}

sealed class FakeRngDerivedOmittedBoard : DerivedBoard<FakeRngMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices => [];
    public override Aliases Aliases => Aliases.Empty;
}

sealed class TwoFakeRngDerivedBoard : DerivedBoard<FakeRngMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeRngNode("rng0", instanceId: 0u),
        new FakeRngNode("rng1", instanceId: 1u)
    ];
}

sealed class CustomFakeRngBoard(
    IReadOnlyList<IDeviceNode> devices,
    IReadOnlyList<FamilyCapacity>? capacities = null) : BoardDefinition
{
    public override IChip Chip => FakeRngChip.Instance;
    public override IClockPlan Clock => new FakeRngClockPlan();
    public override IEnumerable<IDeviceNode> Devices => devices;
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL),
        Capacity = capacities ?? []
    };
}

sealed class H723RngMainBoard(H723ClockPlan clock) : BoardDefinition
{
    public H723RngMainBoard() : this(DefaultClock()) { }

    internal static H723ClockPlan DefaultClock() => new()
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2,
        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };

    public override IChip Chip => STM32H723ZGT6.Chip;
    public override IClockPlan Clock => clock;
    public override IEnumerable<IDeviceNode> Devices => [new Rng("rng0", STM32H723ZGT6.Chip.RNG)];
    public override Aliases Aliases => [Alias.Optional("rng", "rng0")];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL)
    };
}

sealed class H723RngOmittedDerivedBoard : DerivedBoard<H723RngMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices => [];
    public override Aliases Aliases => Aliases.Empty;
}

sealed class H723NoRngMainBoard(H723ClockPlan clock) : BoardDefinition
{
    public override IChip Chip => STM32H723ZGT6.Chip;
    public override IClockPlan Clock => clock;
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL)
    };
}

sealed class H723AlsoSupportRngMainBoard(H723ClockPlan clock) : BoardDefinition
{
    public H723AlsoSupportRngMainBoard() : this(H723RngMainBoard.DefaultClock()) { }

    public override IChip Chip => STM32H723ZGT6.Chip;
    public override IClockPlan Clock => clock;
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL),
        AlsoSupport = [Rng.Support()],
        OptionalAliases = [("rng", RngFamily.Ref)]
    };
}

sealed class H723AlsoSupportRngDerivedBoard : DerivedBoard<H723AlsoSupportRngMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices => [new Rng("rng0", STM32H723ZGT6.Chip.RNG)];
    public override Aliases Aliases => [Alias.Bind("rng", "rng0")];
}

sealed class H723CustomRngBoard(IReadOnlyList<IDeviceNode> devices, H723ClockPlan clock) : BoardDefinition
{
    public override IChip Chip => STM32H723ZGT6.Chip;
    public override IClockPlan Clock => clock;
    public override IEnumerable<IDeviceNode> Devices => devices;
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL)
    };
}
