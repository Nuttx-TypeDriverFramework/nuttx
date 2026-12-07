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

// 1. Reflection discovery, SSOT metadata, and TeardownOrder == 47 (after gfx2d == 45, usb_net == 44, display == 40, i2c == 22, gpio == 10)
{
    Assert(NuttXFamilyRegistry.IsSupported("input") &&
           NuttXFamilyRegistry.MapCFamilyEnumMacro("input") == "OS_FAMILY_INPUT" &&
           NuttXFamilyRegistry.IsSessionParked("input") &&
           NuttXFamilyRegistry.MapResetFunction("input") == "os_input_family_reset" &&
           NuttXFamilyRegistry.TryGetPackage(InputFamily.Ref, out var pkg) &&
           ReferenceEquals(pkg, InputFamily.Package) &&
           pkg.TeardownOrder == 47,
        "InputFamily must be auto-discovered with OS_FAMILY_INPUT, IsSessionParked=true, os_input_family_reset, and TeardownOrder=47.");

    Assert(InputFamily.Ref.ConfigSymbol == "OS_INPUT" &&
           InputFamily.Ref.PublicHeader == "<nuttx/typed/input.h>" &&
           InputFamily.Ref.StorageHeader == "<nuttx/typed/backend/input_storage.h>" &&
           InputFamily.Ref.DeviceType.Name == "os_input_dev" &&
           InputFamily.Ref.FamilyConfigType.Name == "os_input_family_config_t" &&
           InputFamily.EventSizeBytes == 24u &&
           InputFamily.EventAlignBytes == 8u &&
           InputFamily.DefaultEventQueueDepth == 64u &&
           InputFamily.DefaultEventBytes == 1536u,
        "InputFamily.Ref metadata or constants mismatch.");

    var orderedNames = NuttXFamilyRegistry.All.Select(p => p.Family.Name).ToList();
    int idxGpio = orderedNames.IndexOf("gpio");
    int idxI2c = orderedNames.IndexOf("i2c");
    int idxDisplay = orderedNames.IndexOf("display");
    int idxGfx2d = orderedNames.IndexOf("gfx2d");
    int idxInput = orderedNames.IndexOf("input");
    Assert(idxGpio >= 0 && idxI2c > idxGpio && idxDisplay > idxI2c && idxGfx2d > idxDisplay && idxInput > idxGfx2d,
        $"Expected gpio < i2c < display < gfx2d < input, got [{string.Join(", ", orderedNames)}].");

    var touchNode = new FakeTouchNode("touch0") { Width = 1024, Height = 600, MaxContacts = 5 };
    var rotTouchNode = touchNode with { Transform = InputTransform.Rotate90 };
    var keypadNode = new FakeKeypadNode("keys0") { EventQueueDepth = 32 };
    Assert(((IInputNode)touchNode).Width == 1024 &&
           ((IInputNode)touchNode).Height == 600 &&
           ((IInputNode)touchNode).MaxContacts == 5 &&
           InputFamily.Package.DescribeDevice(touchNode) == "1024x600 touch, 5 pt, q=64" &&
           InputFamily.Package.DescribeDevice(rotTouchNode) == "1024x600 touch, 5 pt, q=64, Rotate90" &&
           InputFamily.Package.DescribeDevice(keypadNode) == "input, q=32" &&
           InputFamily.Package.DescribeDevice(new FakeGpioPinNode("tp_int", GpioDirection.Input, enableIrq: true)) is null,
        "InputNodeBase IInputNode forwarding or DescribeDevice mismatch.");

    // record with storage cache isolation + reference-identity GetHashCode (T2/T3)
    var origStorage = touchNode.Storage.Single();
    var deeperNode = touchNode with { EventQueueDepth = 128 };
    var deeperStorage = deeperNode.Storage.Single();
    var renamedNode = touchNode with { Name = "touch1" };
    var renamedStorage = renamedNode.Storage.Single();
    Assert(origStorage.Name == "input_touch0_ring" && origStorage.Bytes == 64u * 24u && origStorage.Align == 8u &&
           deeperStorage.Bytes == 128u * 24u &&
           renamedStorage.Name == "input_touch1_ring" &&
           touchNode.Storage.Single().Bytes == 64u * 24u &&
           !ReferenceEquals(origStorage, deeperStorage) &&
           !ReferenceEquals(origStorage, renamedStorage),
        "InputNodeBase record with must rebuild StorageRequest without mutating original.");

    Assert(touchNode.GetHashCode() == RuntimeHelpers.GetHashCode(touchNode) &&
           deeperNode.GetHashCode() == RuntimeHelpers.GetHashCode(deeperNode) &&
           !touchNode.Equals(touchNode with { }),
        "InputNodeBase must preserve reference-identity equality and GetHashCode.");
}

// 2. Kernel CSConfig.cs & Kconfig menu contract for OS_INPUT
{
    string repoRoot = ResolveRepoRoot();
    string inputCsConfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "input", "CSConfig.cs"));
    string inputKconfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "input", "Kconfig"));
    string typedCsConfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "CSConfig.cs"));
    string typedKconfig = File.ReadAllText(Path.Combine(repoRoot, "nuttx", "drivers", "typed", "Kconfig"));

    Assert(inputCsConfig.Contains("\"OS_INPUT\"", StringComparison.Ordinal) &&
           inputCsConfig.Contains(".Default(false)", StringComparison.Ordinal),
        "nuttx/drivers/typed/input/CSConfig.cs must declare promptless OS_INPUT default false.");

    Assert(inputKconfig.Contains("config OS_INPUT", StringComparison.Ordinal) &&
           inputKconfig.Contains("default n", StringComparison.Ordinal),
        "nuttx/drivers/typed/input/Kconfig must declare OS_INPUT default n.");

    Assert(typedCsConfig.Contains("Nuttx.Drivers.Typed.Input.InputMenu", StringComparison.Ordinal) &&
           typedKconfig.Contains("source \"drivers/typed/input/Kconfig\"", StringComparison.Ordinal),
        "nuttx/drivers/typed/{CSConfig.cs,Kconfig} must include input menu.");
}

// 3. Positive Main Board (IRQ + ResetPin) + Gate 1 Derived Board (Pure-Poll IntPin=null, ResetPin=null)
//    + Gate 1 Derived Board (touch omitted) -> proves SchemaExtractor.cs:217 RefNode CNull fix & fingerprint invariance!
{
    var mainBoard = new TouchIrqMainBoard();
    var derivedPurePoll = new TouchPurePollDerivedBoard();
    var derivedNoTouch = new TouchOmittedDerivedBoard();

    var profile = HardwareProfile.From(
        mainBoard,
        [
            (derivedPurePoll, "devicetree/derived/pure_poll.cs"),
            (derivedNoTouch, "devicetree/derived/no_touch.cs")
        ]);

    var temp = Directory.CreateTempSubdirectory("csconfig-input-gate1-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string genDir = Path.Combine(temp.FullName, "generated", "typed");
        string fwC = File.ReadAllText(Path.Combine(genDir, "typed_firmware.c"));
        string devH = File.ReadAllText(Path.Combine(genDir, "devices.h"));
        byte[] mainDtb = File.ReadAllBytes(Path.Combine(genDir, "board.dtb"));
        byte[] pollDtb = File.ReadAllBytes(Path.Combine(genDir, "touchpurepollderivedboard.dtb"));
        byte[] noTouchDtb = File.ReadAllBytes(Path.Combine(genDir, "touchomittedderivedboard.dtb"));

        Assert(fwC.Contains(".name = \"input\"", StringComparison.Ordinal) &&
               fwC.Contains("OS_FAMILY_INPUT", StringComparison.Ordinal) &&
               fwC.Contains("OS_FAMILY_FLAG_SESSION_PARKED", StringComparison.Ordinal) &&
               fwC.Contains("os_input_family_reset", StringComparison.Ordinal) &&
               fwC.Contains("g_os_input_devs[1u]", StringComparison.Ordinal) &&
               fwC.Contains("g_os_input_event_pool[1536u]", StringComparison.Ordinal) &&
               fwC.Contains("<nuttx/typed/backend/input_storage.h>", StringComparison.Ordinal) &&
               fwC.Contains("OS_FIELD(os_input_family_config_t, event_ring, REF_STORAGE)", StringComparison.Ordinal) &&
               fwC.Contains("OS_FIELD(os_input_family_config_t, event_ring_bytes, U32)", StringComparison.Ordinal) &&
               fwC.Contains("OS_FIELD(os_input_family_config_t, raw_width, U16)", StringComparison.Ordinal) &&
               fwC.Contains("OS_FIELD(os_input_family_config_t, raw_height, U16)", StringComparison.Ordinal) &&
               fwC.Contains("OS_FIELD(os_input_family_config_t, max_contacts, U8)", StringComparison.Ordinal) &&
               fwC.Contains("OS_FIELD(os_input_family_config_t, transform_flags, U8)", StringComparison.Ordinal) &&
               !fwC.Contains("OS_FIELD(os_input_family_config_t, reserved", StringComparison.Ordinal),
            "typed_firmware.c missing expected OS_FAMILY_INPUT emission or family-config decode fields (or leaked reserved padding).");

        int tblStart = fwC.IndexOf("g_os_families[]", StringComparison.Ordinal);
        int idxGpio = fwC.IndexOf(".name = \"gpio\"", tblStart, StringComparison.Ordinal);
        int idxI2c = fwC.IndexOf(".name = \"i2c\"", tblStart, StringComparison.Ordinal);
        int idxInput = fwC.IndexOf(".name = \"input\"", tblStart, StringComparison.Ordinal);
        Assert(tblStart >= 0 && idxGpio > tblStart && idxI2c > idxGpio && idxInput > idxI2c,
            "g_os_families[] must emit gpio (10) < i2c (22) < input (47) so reverse teardown stops input first.");

        Assert(devH.Contains("OS_ALIAS_TOUCH", StringComparison.Ordinal) &&
               devH.Contains("os_input_alias", StringComparison.Ordinal) &&
               devH.Contains("<nuttx/typed/input.h>", StringComparison.Ordinal),
            "devices.h missing expected OS_ALIAS_TOUCH declaration.");

        Assert(profile.ConfigRequirements.Any(r => r.Symbol == "OS_INPUT" && r.Required) &&
               profile.ConfigRequirements.Any(r => r.Symbol == "OS_I2C" && r.Required) &&
               profile.ConfigRequirements.Any(r => r.Symbol == "OS_GPIO" && r.Required),
            "TouchIrqMainBoard must require OS_INPUT, OS_I2C, and OS_GPIO.");

        using var mainDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(mainDtb));
        using var pollDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(pollDtb));
        using var noTouchDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(noTouchDtb));

        string mainFp = mainDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        string pollFp = pollDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        string noTouchFp = noTouchDoc.RootElement.GetProperty("root").GetProperty("properties")
            .GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!;
        Assert(mainFp == pollFp && mainFp == noTouchFp,
            "Main IRQ board, derived pure-poll (IntPin=null) board, and derived touch-omitted board must share identical firmware-fingerprint.");

        var mainTouchNode = mainDoc.RootElement.GetProperty("root").GetProperty("nodes")
            .GetProperty("devices").GetProperty("nodes").GetProperty("touch0").GetProperty("nodes");
        var mainFamProps = mainTouchNode.GetProperty("family-config").GetProperty("properties");
        Assert(mainFamProps.GetProperty("event_ring_bytes").GetProperty("value").GetUInt32() == 1536u &&
               mainFamProps.GetProperty("raw_width").GetProperty("value").GetUInt32() == 1024u &&
               mainFamProps.GetProperty("raw_height").GetProperty("value").GetUInt32() == 600u &&
               mainFamProps.GetProperty("max_contacts").GetProperty("value").GetUInt32() == 5u &&
               mainFamProps.GetProperty("transform_flags").GetProperty("value").GetUInt32() == (uint)InputTransform.Rotate90 &&
               !mainFamProps.TryGetProperty("reserved", out _),
            "Main touch0 DTB family-config fields mismatch (or leaked reserved property).");

        var mainHwProps = mainTouchNode.GetProperty("hw-config").GetProperty("properties");
        Assert(mainHwProps.GetProperty("int_gpio_dev").GetProperty("type").GetString() == "u32" &&
               mainHwProps.GetProperty("int_gpio_dev").GetProperty("value").GetUInt32() > 0u &&
               mainHwProps.GetProperty("reset_gpio_dev").GetProperty("type").GetString() == "u32" &&
               mainHwProps.GetProperty("reset_gpio_dev").GetProperty("value").GetUInt32() > 0u,
            "Main touch0 hw-config must encode non-zero phandles for int_gpio_dev and reset_gpio_dev.");

        var pollTouchNode = pollDoc.RootElement.GetProperty("root").GetProperty("nodes")
            .GetProperty("devices").GetProperty("nodes").GetProperty("touch0").GetProperty("nodes");
        var pollFamProps = pollTouchNode.GetProperty("family-config").GetProperty("properties");
        Assert(pollFamProps.GetProperty("transform_flags").GetProperty("value").GetUInt32() == (uint)InputTransform.Rotate270 &&
               !pollFamProps.TryGetProperty("reserved", out _),
            "Derived pure-poll touch0 DTB transform_flags must equal Rotate270 with no reserved property.");

        var pollHwProps = pollTouchNode.GetProperty("hw-config").GetProperty("properties");
        Assert(pollHwProps.GetProperty("int_gpio_dev").GetProperty("type").GetString() == "empty" &&
               pollHwProps.GetProperty("reset_gpio_dev").GetProperty("type").GetString() == "empty",
            "Derived pure-poll touch0 hw-config must encode CNull RefNode as empty FDT property.");
    }
    finally
    {
        temp.Delete(recursive: true);
    }
}

// 4. Positive AlsoSupport pre-reservation (no input device on main board, enabled on derived board)
{
    var profile = HardwareProfile.From(
        new AlsoSupportInputMainBoard(),
        [(new AlsoSupportInputDerivedBoard(), "devicetree/derived/with_touch.cs")]);

    var temp = Directory.CreateTempSubdirectory("csconfig-input-alsosupport-");
    try
    {
        PlatformArtifacts.Write(temp.FullName, profile);
        string fwC = File.ReadAllText(Path.Combine(temp.FullName, "generated", "typed", "typed_firmware.c"));
        Assert(fwC.Contains("g_os_input_devs[1u]", StringComparison.Ordinal) &&
               fwC.Contains("g_os_input_event_pool[1536u]", StringComparison.Ordinal) &&
               profile.ConfigRequirements.Any(r => r.Symbol == "OS_INPUT" && r.Required) &&
               profile.ConfigRequirements.Any(r => r.Symbol == "OS_I2C" && r.Required),
            "AlsoSupport must reserve g_os_input_devs[1u], g_os_input_event_pool[1536u], OS_INPUT, and OS_I2C.");
    }
    finally
    {
        temp.Delete(recursive: true);
    }
}

// 5. Positive Firmware.Capacity auto-scaling, explicit eventBytes, and non-touch keypad node
{
    var autoScaledProfile = HardwareProfile.From(new CustomInputBoard(
        [new FakeKeypadNode("keys0") { EventQueueDepth = 64 }],
        capacities: [InputFamily.Max(devices: 3u)]));
    var autoCap = autoScaledProfile.GetFamilyCapacity(InputFamily.Ref);
    Assert(autoCap[InputFamily.DevicesBudgetKey] == 3u &&
           autoCap[InputFamily.EventBytesBudgetKey] == 3u * InputFamily.DefaultEventBytes,
        $"Expected auto-scaled Input capacity {{devices:3, eventBytes:{3u * InputFamily.DefaultEventBytes}}}, got {autoCap[InputFamily.EventBytesBudgetKey]}.");

    var explicitProfile = HardwareProfile.From(new CustomInputBoard(
        [new FakeKeypadNode("keys0") { EventQueueDepth = 16 }],
        capacities: [InputFamily.Max(devices: 3u, eventBytes: 2400u)]));
    var expCap = explicitProfile.GetFamilyCapacity(InputFamily.Ref);
    Assert(expCap[InputFamily.DevicesBudgetKey] == 3u &&
           expCap[InputFamily.EventBytesBudgetKey] == 2400u,
        $"Expected explicit Input capacity {{devices:3, eventBytes:2400}}, got {expCap[InputFamily.EventBytesBudgetKey]}.");
}

// 6. Negative Gates (Support, MergeCapacity Gate A P3-1 overflow & orphan pool, CheckSubset, Validate)
{
    // 6a. InputFamily.Support argument guards
    AssertThrows<ArgumentException>(
        () => InputFamily.Support(FakeGpioPinNode.GpioDriver),
        "SupportWrongFamily");
    AssertThrows<ArgumentOutOfRangeException>(
        () => InputFamily.Support(FakeTouchNode.TouchDriver, maxDevices: 0u),
        "SupportZeroDevices");
    AssertThrows<ArgumentOutOfRangeException>(
        () => InputFamily.Support(FakeTouchNode.TouchDriver, maxDevices: 3_000_000u),
        "SupportDefaultEventBytesOverflow");

    // 6b. Gate A P3-1: MergeCapacity 64-bit overflow -> structured OSCFG_CONFIG_MISSING (NEVER raw OverflowException!)
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomInputBoard(
            [],
            alsoSupport:
            [
                new DriverSupport(FakeTouchNode.TouchDriver, MaxDevices: uint.MaxValue,
                    Budgets: new Dictionary<string, uint> { ["devices"] = uint.MaxValue, ["eventBytes"] = 1536u }),
                new DriverSupport(FakeTouchNode.TouchDriver, MaxDevices: 10u,
                    Budgets: new Dictionary<string, uint> { ["devices"] = 10u, ["eventBytes"] = 1536u })
            ])),
        "OSCFG_CONFIG_MISSING",
        "exceeds 32-bit firmware capacity limit",
        "MergeCapacity-DevicesSumOverflow");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomInputBoard(
            [],
            alsoSupport:
            [
                new DriverSupport(FakeTouchNode.TouchDriver, MaxDevices: 1u,
                    Budgets: new Dictionary<string, uint> { ["devices"] = 1u, ["eventBytes"] = 0xFFFFFFE8u }),
                new DriverSupport(FakeTouchNode.TouchDriver, MaxDevices: 1u,
                    Budgets: new Dictionary<string, uint> { ["devices"] = 1u, ["eventBytes"] = 1536u })
            ])),
        "OSCFG_CONFIG_MISSING",
        "exceeds 32-bit firmware pool limit",
        "MergeCapacity-EventBytesSumOverflow");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomInputBoard(
            [],
            alsoSupport: [new DriverSupport(FakeTouchNode.TouchDriver, MaxDevices: 3_000_000u)])),
        "OSCFG_CONFIG_MISSING",
        "exceeds 32-bit firmware pool limit",
        "MergeCapacity-AlsoSupportDefaultEventBytesOverflow");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomInputBoard(
            [new FakeKeypadNode("keys0")],
            capacities: [InputFamily.Max(devices: 3_000_000u)])),
        "OSCFG_CONFIG_MISSING",
        "exceeds 32-bit firmware pool limit",
        "MergeCapacity-AutoScaleEventBytesOverflow");

    // 6c. Gate A P3-1: explicit rejection of devices == 0u && eventBytes > 0u + BuildStoragePools 0-device safety
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomInputBoard(
            [],
            capacities: [InputFamily.Max(devices: 0u, eventBytes: 1536u)])),
        "OSCFG_CONFIG_MISSING",
        "0 input devices",
        "MergeCapacity-OrphanEventPoolWithZeroDevices");

    Assert(
        InputFamily.Package.BuildStoragePools(
            new Dictionary<string, uint> { ["devices"] = 0u, ["eventBytes"] = 1536u },
            []).Count == 0,
        "BuildStoragePools must emit 0 pools when maxDevices == 0.");

    // 6d. MergeCapacity AlsoSupport & Capacity validation negatives
    ExpectOscfgError(
        () => HardwareProfile.From(new CustomInputBoard(
            [],
            alsoSupport: [new DriverSupport(FakeTouchNode.TouchDriver, MaxDevices: 0u)])),
        "OSCFG_CONFIG_MISSING",
        "MaxDevices",
        "AlsoSupport-RawZeroMaxDevices");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomInputBoard(
            [],
            alsoSupport: [new DriverSupport(FakeTouchNode.TouchDriver, MaxDevices: 1u,
                Budgets: new Dictionary<string, uint> { ["devices"] = 2u, ["eventBytes"] = 1536u })])),
        "OSCFG_CONFIG_MISSING",
        "must match MaxDevices",
        "AlsoSupport-MismatchedDevicesBudget");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomInputBoard(
            [],
            alsoSupport: [InputFamily.Support(FakeTouchNode.TouchDriver, maxDevices: 1u, eventBytes: 1000u)])),
        "OSCFG_CONFIG_MISSING",
        "multiple of 24",
        "AlsoSupport-UnalignedEventBytes");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomInputBoard(
            [],
            alsoSupport: [InputFamily.Support(FakeTouchNode.TouchDriver, maxDevices: 1u, eventBytes: 24u)])),
        "OSCFG_CONFIG_MISSING",
        "at least 384 bytes",
        "AlsoSupport-EventBytesTooSmall");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomInputBoard(
            [],
            alsoSupport: [new DriverSupport(FakeTouchNode.TouchDriver, MaxDevices: 1u,
                Budgets: new Dictionary<string, uint> { ["devices"] = 1u, ["eventBytes"] = 1536u, ["bogus"] = 1u })])),
        "OSCFG_CONFIG_MISSING",
        "Unknown Input AlsoSupport budget key",
        "AlsoSupport-UnknownBudgetKey");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomInputBoard(
            [new FakeKeypadNode("keys0"), new FakeKeypadNode("keys1", instanceId: 1u)],
            capacities: [InputFamily.Max(devices: 1u)])),
        "OSCFG_CONFIG_MISSING",
        "cannot be less than",
        "Capacity-DevicesTooSmall");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomInputBoard(
            [new FakeKeypadNode("keys0") { EventQueueDepth = 64 }],
            capacities: [InputFamily.Max(devices: 1u, eventBytes: 384u)])),
        "OSCFG_CONFIG_MISSING",
        "cannot be less than",
        "Capacity-EventBytesTooSmall");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomInputBoard(
            [new FakeKeypadNode("keys0")],
            capacities: [InputFamily.Max(devices: 1u, eventBytes: 1550u)])),
        "OSCFG_CONFIG_MISSING",
        "multiple of 24",
        "Capacity-EventBytesUnaligned");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomInputBoard(
            [new FakeKeypadNode("keys0")],
            capacities: [new FamilyCapacity(InputFamily.Ref, new Dictionary<string, uint> { ["bogus"] = 1u })])),
        "OSCFG_CONFIG_MISSING",
        "Unknown Input capacity budget key",
        "Capacity-UnknownKey");

    // 6e. Derived board exceeding firmware devices or eventBytes capacity
    ExpectOscfgError(
        () => HardwareProfile.From(
            new TouchIrqMainBoard(),
            [(new TwoTouchDerivedBoard(), "devicetree/derived/two_touch.cs")]),
        "OSCFG_CONFIG_MISSING",
        "Input device(s)",
        "Derived-ExceedDevices");

    ExpectOscfgError(
        () => HardwareProfile.From(
            new TouchIrqMainBoard(),
            [(new DeeperQueueDerivedBoard(), "devicetree/derived/deeper_queue.cs")]),
        "OSCFG_CONFIG_MISSING",
        "Input event ring byte(s)",
        "Derived-ExceedEventBytes");

    // 6f. InputNodeBase.Validate negatives (name, depth, huge depth no overflow, contacts, dimensions, transform)
    {
        var standaloneCtx = new ValidationContext();
        new FakeKeypadNode("0bad-input").Validate(standaloneCtx);
        Assert(standaloneCtx.Errors.Count == 1 && standaloneCtx.Errors[0].Category == "OSCFG_TOPOLOGY",
            $"Expected 1 standalone OSCFG_TOPOLOGY error for '0bad-input', got {standaloneCtx.Errors.Count}.");

        bool caught = false;
        try
        {
            _ = HardwareProfile.From(new CustomInputBoard([new FakeKeypadNode("0bad-input")]));
        }
        catch (InvalidDataException ex)
        {
            caught = true;
            int topoCount = ex.Message
                .Split(['\r', '\n'], StringSplitOptions.RemoveEmptyEntries)
                .Count(l => l.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal));
            Assert(topoCount == 1, $"Expected exact 1 OSCFG_TOPOLOGY error for '0bad-input', got {topoCount}:\n{ex.Message}");
        }
        Assert(caught, "Expected HardwareProfile.From to reject invalid device name '0bad-input'.");
    }

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomInputBoard([new FakeKeypadNode("keys0") { EventQueueDepth = 15u }])),
        "OSCFG_VALUE_RANGE",
        "EventQueueDepth",
        "QueueDepthBelow16");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomInputBoard([new FakeTouchNode("touch0") { Width = 800, Height = 480, MaxContacts = 10, EventQueueDepth = 18u }])),
        "OSCFG_VALUE_RANGE",
        "[20..1024]",
        "QueueDepthBelow2xContacts");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomInputBoard([new FakeKeypadNode("keys0") { EventQueueDepth = 1025u }])),
        "OSCFG_VALUE_RANGE",
        "EventQueueDepth",
        "QueueDepthAbove1024");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomInputBoard([new FakeKeypadNode("keys0") { EventQueueDepth = 1_000_000_000u }])),
        "OSCFG_VALUE_RANGE",
        "EventQueueDepth",
        "QueueDepthHugeNoOverflow");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomInputBoard([new FakeTouchNode("touch0") { Width = 800, Height = 480, MaxContacts = 11 }])),
        "OSCFG_VALUE_RANGE",
        "MaxContacts",
        "MaxContactsOver10");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomInputBoard([new FakeTouchNode("touch0") { Width = 0, Height = 480, MaxContacts = 5 }])),
        "OSCFG_VALUE_RANGE",
        "touch dimensions",
        "ZeroWidth");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomInputBoard([new FakeTouchNode("touch0") { Width = 800, Height = 0, MaxContacts = 5 }])),
        "OSCFG_VALUE_RANGE",
        "touch dimensions",
        "ZeroHeight");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomInputBoard([new FakeTouchNode("touch0") { Width = 32769, Height = 480, MaxContacts = 5 }])),
        "OSCFG_VALUE_RANGE",
        "32768",
        "WidthAbove32768");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomInputBoard([new FakeTouchNode("touch0") { Width = 800, Height = 32769, MaxContacts = 5 }])),
        "OSCFG_VALUE_RANGE",
        "32768",
        "HeightAbove32768");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomInputBoard([new FakeKeypadNode("keys0") { Transform = (InputTransform)0x08 }])),
        "OSCFG_VALUE_RANGE",
        "Transform",
        "InvalidTransformBit3");

    ExpectOscfgError(
        () => HardwareProfile.From(new CustomInputBoard([new FakeKeypadNode("keys0") { Transform = (InputTransform)0xFF }])),
        "OSCFG_VALUE_RANGE",
        "Transform",
        "InvalidTransform0xFF");
}

Console.WriteLine("PASS: InputFamilyChecks (all positive, Gate 1 RefNode-null, and negative gates passed)");

static void Assert(bool cond, string message)
{
    if (!cond)
        throw new InvalidOperationException("InputFamilyChecks failed: " + message);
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
        if (File.Exists(Path.Combine(dir.FullName, "nuttx", "drivers", "typed", "input", "CSConfig.cs")))
            return dir.FullName;
        dir = dir.Parent;
    }

    throw new DirectoryNotFoundException("Could not locate repository root containing nuttx/drivers/typed/input/CSConfig.cs.");
}

sealed class FakeInputChip : IChip
{
    public static FakeInputChip Instance { get; } = new();
    public string Name => "FAKE_INPUT_SOC";
    public string Architecture => "generic";
    public IReadOnlyDictionary<string, string> Identity => new Dictionary<string, string>
    {
        ["part"] = "FAKE_INPUT_SOC",
        ["nuttx_part"] = "FAKE_INPUT_SOC",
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
            (1UL << 0) | (1UL << 1),
            MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32u)
    ];
    public IReadOnlyList<IProviderNode> Providers => [FakePeripheralProvider.Instance];
}

sealed class FakePeripheralProvider : IProviderNode
{
    public static FakePeripheralProvider Instance { get; } = new();
    public string Symbol => "fake_input_clk";
    public string Header => "<stdint.h>";
    public ResourceKind Kind => ResourceKind.Clock;
    public CValue? ConfigSchema => new CStruct(
        new CType("fake_input_clk_config_t", "<stdint.h>"),
        [new CField("id", new CInt(0UL, CIntKind.U32))]);
}

sealed class FakeInputClockPlan : IClockPlan
{
    public ulong SystemClockHz => 200_000_000UL;
    public CValue Config => new CStruct(new CType("fake_clk_t", "<stdint.h>"),
        [new CField("sys_hz", new CInt(SystemClockHz, CIntKind.U64))]);
    public void Validate(ValidationContext ctx, IChip chip) { }
}

sealed record FakeGpioPinNode : GpioNodeBase
{
    public static readonly DriverRef GpioDriver = new(
        "fake_gpio_driver",
        "test,fake-gpio",
        "<stdint.h>",
        "FAKE_GPIO",
        GpioFamily.Ref,
        ConfigSchema: new CStruct(
            new CType("fake_gpio_driver_config_t", "<stdint.h>"),
            [new CField("pin_id", new CInt(0UL, CIntKind.U32))]));

    private readonly uint pinId;
    private readonly GpioDirection direction;
    private readonly bool enableIrq;

    public FakeGpioPinNode(string name, GpioDirection direction, bool enableIrq = false, uint pinId = 0u) : base(name)
    {
        this.direction = direction;
        this.enableIrq = enableIrq;
        this.pinId = pinId;
    }

    public override DriverRef Driver => GpioDriver;
    public override GpioDirection Direction => direction;
    public override GpioDrive Drive => GpioDrive.PushPull;
    public override GpioPull Pull => direction == GpioDirection.Input ? GpioPull.Up : GpioPull.None;
    public override GpioLevel InitialLevel => GpioLevel.Inactive;
    public override bool ActiveLow => true;
    public override bool EnableIrq => enableIrq;
    public override uint DebounceMs => 0u;

    public override IEnumerable<ResourceUse> Resources =>
    [
        new ResourceUse(
            FakePeripheralProvider.Instance,
            new CStruct(new CType("fake_input_clk_config_t", "<stdint.h>"), [new CField("id", new CInt(100u + pinId, CIntKind.U32))]),
            [new ResourceKey("pin", $"PIN_{pinId}")])
    ];

    public override CValue HwConfig => new CStruct(
        GpioDriver.ConfigType,
        [new CField("pin_id", new CInt(pinId, CIntKind.U32))]);

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed record FakeI2cBusNode : I2cBusNodeBase, IHasChildDevices
{
    public static readonly DriverRef I2cDriver = new(
        "fake_i2c_driver",
        "test,fake-i2c",
        "<stdint.h>",
        "FAKE_I2C",
        I2cFamily.Ref,
        SupportsDma: false,
        ConfigSchema: new CStruct(
            new CType("fake_i2c_driver_config_t", "<stdint.h>"),
            [new CField("bus_id", new CInt(0UL, CIntKind.U32))]));

    private readonly uint busId;

    public FakeI2cBusNode(string name, uint busId = 2u) : base(name)
    {
        this.busId = busId;
        SpeedHz = 400_000u;
    }

    public IReadOnlyList<II2cDeviceNode> Devices { get; init; } = [];
    public IEnumerable<IDeviceNode> ChildDevices => Devices;

    public override DriverRef Driver => I2cDriver;
    public override TransportMode Transport => TransportMode.Irq;

    public override IEnumerable<ResourceUse> Resources =>
    [
        new ResourceUse(
            FakePeripheralProvider.Instance,
            new CStruct(new CType("fake_input_clk_config_t", "<stdint.h>"), [new CField("id", new CInt(200u + busId, CIntKind.U32))]),
            [new ResourceKey("peripheral", $"I2C_{busId}")])
    ];

    public override CValue HwConfig => new CStruct(
        I2cDriver.ConfigType,
        [new CField("bus_id", new CInt(busId, CIntKind.U32))]);

    public override IDeviceNode Bind(NodeBindContext ctx) =>
        ctx.IsRemapOnly ? this with { } : this with { Devices = [] };

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed record FakeTouchNode : InputNodeBase, II2cDeviceNode, IBindableDeviceNode, IExtraConfigNode
{
    public static readonly DriverRef TouchDriver = new(
        "fake_touch_driver",
        "test,fake-touch",
        "<stdint.h>",
        "FAKE_TOUCH",
        InputFamily.Ref,
        ConfigSchema: new CStruct(
            new CType("fake_touch_driver_config_t", "<stdint.h>"),
            [
                new CField("int_gpio_dev", new CRefNode(null!)),
                new CField("reset_gpio_dev", new CRefNode(null!)),
                new CField("i2c_addr", new CInt(0x38UL, CIntKind.U16))
            ]));

    public FakeTouchNode(string name) : base(name) { }

    public required ushort Width { get; init; }
    public required ushort Height { get; init; }
    public byte MaxContacts { get; init; } = 5;
    public ushort Address { get; init; } = 0x38;
    public IGpioNode? IntPin { get; init; }
    public IGpioNode? ResetPin { get; init; }
    public II2cBus? Parent { get; init; }

    protected override ushort RawWidth => Width;
    protected override ushort RawHeight => Height;
    protected override byte RawMaxContacts => MaxContacts;
    protected override IDeviceNode? ParentNode => Parent;

    public override DriverRef Driver => TouchDriver;
    public override InitLevel Level => InitLevel.External;
    public override IEnumerable<ResourceUse> Resources => [];

    IEnumerable<IDeviceNode> IBindableDeviceNode.DeclaredReferences => BuildDeclaredReferences();

    public IReadOnlyList<string> ExtraConfigSymbols =>
        (IntPin is not null || ResetPin is not null) ? ["OS_I2C", "OS_GPIO"] : ["OS_I2C"];

    public override CValue HwConfig => new CStruct(
        TouchDriver.ConfigType,
        [
            new CField("int_gpio_dev", IntPin is not null ? new CRefNode(IntPin) : CNull.Value),
            new CField("reset_gpio_dev", ResetPin is not null ? new CRefNode(ResetPin) : CNull.Value),
            new CField("i2c_addr", new CInt(Address, CIntKind.U16))
        ]);

    public override IDeviceNode Bind(NodeBindContext ctx) => this with
    {
        Parent = ctx.AssignedParent as II2cBus ?? ctx.ResolveOrNull(Parent),
        IntPin = ctx.ResolveOrNull(IntPin),
        ResetPin = ctx.ResolveOrNull(ResetPin)
    };

    public override void Validate(ValidationContext ctx)
    {
        base.Validate(ctx);
        Parent?.ValidateSlave(Address, 400_000u, Source, ctx);
    }

    private IEnumerable<IDeviceNode> BuildDeclaredReferences()
    {
        if (IntPin is not null)
            yield return IntPin;
        if (ResetPin is not null)
            yield return ResetPin;
    }

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed record FakeKeypadNode : InputNodeBase
{
    public static readonly DriverRef KeypadDriver = new(
        "fake_keypad_driver",
        "test,fake-keypad",
        "<stdint.h>",
        "FAKE_KEYPAD",
        InputFamily.Ref,
        ConfigSchema: new CStruct(
            new CType("fake_keypad_driver_config_t", "<stdint.h>"),
            [new CField("instance_id", new CInt(0UL, CIntKind.U32))]));

    private readonly uint instanceId;

    public FakeKeypadNode(string name, uint instanceId = 0u) : base(name)
    {
        this.instanceId = instanceId;
    }

    public override DriverRef Driver => KeypadDriver;

    public override IEnumerable<ResourceUse> Resources =>
    [
        new ResourceUse(
            FakePeripheralProvider.Instance,
            new CStruct(new CType("fake_input_clk_config_t", "<stdint.h>"), [new CField("id", new CInt(300u + instanceId, CIntKind.U32))]),
            [new ResourceKey("peripheral", $"KEYPAD_{instanceId}")])
    ];

    public override CValue HwConfig => new CStruct(
        KeypadDriver.ConfigType,
        [new CField("instance_id", new CInt(instanceId, CIntKind.U32))]);

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed class TouchIrqMainBoard : BoardDefinition
{
    public override IChip Chip => FakeInputChip.Instance;
    public override IClockPlan Clock => new FakeInputClockPlan();

    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var tpInt = new FakeGpioPinNode("tp_int", GpioDirection.Input, enableIrq: true, pinId: 5u);
            var tpRst = new FakeGpioPinNode("tp_rst", GpioDirection.Output, enableIrq: false, pinId: 12u);
            return
            [
                tpInt,
                tpRst,
                new FakeI2cBusNode("i2c2")
                {
                    Devices =
                    [
                        new FakeTouchNode("touch0")
                        {
                            Width = 1024,
                            Height = 600,
                            MaxContacts = 5,
                            Transform = InputTransform.Rotate90,
                            IntPin = tpInt,
                            ResetPin = tpRst
                        }
                    ]
                }
            ];
        }
    }

    public override Aliases Aliases => [Alias.Optional("touch", "touch0")];

    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL)
    };
}

sealed class TouchPurePollDerivedBoard : DerivedBoard<TouchIrqMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeI2cBusNode("i2c2")
        {
            Devices =
            [
                new FakeTouchNode("touch0")
                {
                    Width = 1024,
                    Height = 600,
                    MaxContacts = 5,
                    Transform = InputTransform.Rotate270,
                    IntPin = null,
                    ResetPin = null
                }
            ]
        }
    ];

    public override Aliases Aliases => [Alias.Bind("touch", "touch0")];
}

sealed class TouchOmittedDerivedBoard : DerivedBoard<TouchIrqMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices => [];
    public override Aliases Aliases => Aliases.Empty;
}

sealed class TwoTouchDerivedBoard : DerivedBoard<TouchIrqMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeI2cBusNode("i2c2")
        {
            Devices =
            [
                new FakeTouchNode("touch0") { Width = 1024, Height = 600, Address = 0x38, EventQueueDepth = 32 },
                new FakeTouchNode("touch1") { Width = 1024, Height = 600, Address = 0x39, EventQueueDepth = 32 }
            ]
        }
    ];
}

sealed class DeeperQueueDerivedBoard : DerivedBoard<TouchIrqMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeI2cBusNode("i2c2")
        {
            Devices =
            [
                new FakeTouchNode("touch0") { Width = 1024, Height = 600, EventQueueDepth = 128 }
            ]
        }
    ];
}

sealed class AlsoSupportInputMainBoard : BoardDefinition
{
    public override IChip Chip => FakeInputChip.Instance;
    public override IClockPlan Clock => new FakeInputClockPlan();
    public override IEnumerable<IDeviceNode> Devices => [new FakeI2cBusNode("i2c2")];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL),
        AlsoSupport = [InputFamily.Support(FakeTouchNode.TouchDriver, maxDevices: 1u, extraConfigSymbols: ["OS_I2C"])],
        OptionalAliases = [("touch", InputFamily.Ref)]
    };
}

sealed class AlsoSupportInputDerivedBoard : DerivedBoard<AlsoSupportInputMainBoard>
{
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new FakeI2cBusNode("i2c2")
        {
            Devices =
            [
                new FakeTouchNode("touch0") { Width = 1024, Height = 600, IntPin = null, ResetPin = null }
            ]
        }
    ];

    public override Aliases Aliases => [Alias.Bind("touch", "touch0")];
}

sealed class CustomInputBoard(
    IReadOnlyList<IDeviceNode> devices,
    IReadOnlyList<DriverSupport>? alsoSupport = null,
    IReadOnlyList<FamilyCapacity>? capacities = null) : BoardDefinition
{
    public override IChip Chip => FakeInputChip.Instance;
    public override IClockPlan Clock => new FakeInputClockPlan();
    public override IEnumerable<IDeviceNode> Devices => devices;
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000UL, 0x20000UL),
        AlsoSupport = alsoSupport ?? [],
        Capacity = capacities ?? []
    };
}
