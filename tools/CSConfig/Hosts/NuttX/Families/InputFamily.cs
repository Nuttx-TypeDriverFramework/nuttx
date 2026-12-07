using System.Globalization;
using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

[Flags]
public enum InputTransform : byte
{
    None      = 0,
    SwapXY    = 1 << 0,
    InvertX   = 1 << 1,
    InvertY   = 1 << 2,
    Rotate90  = SwapXY | InvertX,
    Rotate180 = InvertX | InvertY,
    Rotate270 = SwapXY | InvertY
}

public interface IInputNode : IDeviceNode
{
    ushort Width { get; }
    ushort Height { get; }
    byte MaxContacts { get; }
    uint EventQueueDepth { get; }
    InputTransform Transform { get; }
}

public sealed class InputFamily : IFamilyPackage
{
    public const string FamilyKind = "input";
    public const string DevicesBudgetKey = "devices";
    public const string EventBytesBudgetKey = "eventBytes";

    public const uint EventSizeBytes = 24u;
    public const uint EventAlignBytes = 8u;
    public const uint DefaultEventQueueDepth = 64u;
    public const uint DefaultEventBytes = DefaultEventQueueDepth * EventSizeBytes;
    public const uint MinEventQueueDepth = 16u;
    public const uint MaxEventQueueDepth = 1024u;
    public const byte MaxTouchContacts = 10;
    public const ushort MaxRawExtent = 32768;
    public const byte TransformFlagsMask =
        (byte)(InputTransform.SwapXY | InputTransform.InvertX | InputTransform.InvertY);

    private const string InputPublicHeader = "<nuttx/typed/input.h>";
    private const string InputBackendHeader = "<nuttx/typed/backend/input.h>";
    private const string InputStorageHeader = "<nuttx/typed/backend/input_storage.h>";

    private static readonly CType U8Type = new("uint8_t", "<stdint.h>");
    private static readonly CType FamilyConfigStructType =
        new("os_input_family_config_t", InputBackendHeader);

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField(
                "event_ring",
                new CRefStorage(new StorageRequest("proto_input_event_ring", DefaultEventBytes, EventAlignBytes))),
            new CField("event_ring_bytes", new CInt(DefaultEventBytes, CIntKind.U32)),
            new CField("raw_width", new CInt(0UL, CIntKind.U16)),
            new CField("raw_height", new CInt(0UL, CIntKind.U16)),
            new CField("max_contacts", new CInt(0UL, CIntKind.U8)),
            new CField("transform_flags", new CInt(0UL, CIntKind.U8))
        ]);

    public static FamilyRef Ref { get; } = new(
        Name: FamilyKind,
        ConfigSymbol: "OS_INPUT",
        DeviceType: new CType("os_input_dev", InputStorageHeader),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: InputPublicHeader,
        StorageHeader: InputStorageHeader,
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static InputFamily Package { get; } = new();

    private InputFamily() { }

    public FamilyRef Family => Ref;

    public string CFamilyEnumMacro => "OS_FAMILY_INPUT";

    public bool IsSessionParked => true;

    public string? ResetFunction => "os_input_family_reset";

    public int TeardownOrder => 47;

    public string? DescribeDevice(IDeviceNode node)
    {
        if (node is not IInputNode input)
            return null;

        if (input.MaxContacts > 0)
        {
            string xform = input.Transform != InputTransform.None
                ? $", {input.Transform}"
                : string.Empty;
            return string.Create(
                CultureInfo.InvariantCulture,
                $"{input.Width}x{input.Height} touch, {input.MaxContacts} pt, q={input.EventQueueDepth}{xform}");
        }

        return string.Create(
            CultureInfo.InvariantCulture,
            $"input, q={input.EventQueueDepth}");
    }

    public static DriverSupport Support(
        DriverRef driver,
        uint maxDevices = 1,
        uint? eventBytes = null,
        IReadOnlyList<string>? extraConfigSymbols = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        ArgumentNullException.ThrowIfNull(driver);
        if (!IsInputFamily(driver.Family))
        {
            throw new ArgumentException(
                $"Driver '{driver.Symbol}' belongs to family '{driver.Family.Name}', expected '{Ref.Name}'.",
                nameof(driver));
        }

        if (maxDevices == 0u)
        {
            throw new ArgumentOutOfRangeException(
                nameof(maxDevices),
                maxDevices,
                "OSCFG_CONFIG_MISSING: Input DriverSupport maxDevices must be greater than 0.");
        }

        ulong effectiveEventBytes64 = eventBytes is uint eb
            ? eb
            : (ulong)maxDevices * DefaultEventBytes;
        if (effectiveEventBytes64 > uint.MaxValue)
        {
            throw new ArgumentOutOfRangeException(
                eventBytes.HasValue ? nameof(eventBytes) : nameof(maxDevices),
                $"OSCFG_CONFIG_MISSING: Computed input event ring size ({effectiveEventBytes64} bytes) exceeds 32-bit pool limit ({uint.MaxValue} bytes).");
        }

        var budgets = new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = maxDevices,
            [EventBytesBudgetKey] = (uint)effectiveEventBytes64
        };

        return new DriverSupport(
            driver,
            maxDevices,
            budgets,
            extraConfigSymbols,
            new SourceRef(file, member));
    }

    public static FamilyCapacity Max(
        uint? devices = null,
        uint? eventBytes = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        var limits = new Dictionary<string, uint>(StringComparer.Ordinal);
        if (devices is uint d)
            limits[DevicesBudgetKey] = d;
        if (eventBytes is uint eb)
            limits[EventBytesBudgetKey] = eb;
        return new FamilyCapacity(Ref, limits, new SourceRef(file, member));
    }

    public IReadOnlyDictionary<string, uint> AggregateUsage(IEnumerable<IDeviceNode> devices)
    {
        ArgumentNullException.ThrowIfNull(devices);
        var (count64, eventBytes64) = AggregateUsage64(devices);

        return new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = (uint)Math.Min(count64, uint.MaxValue),
            [EventBytesBudgetKey] = (uint)Math.Min(eventBytes64, uint.MaxValue)
        };
    }

    private static (ulong Devices, ulong EventBytes) AggregateUsage64(IEnumerable<IDeviceNode> devices)
    {
        ulong count = 0UL;
        ulong eventBytes = 0UL;

        foreach (var device in devices)
        {
            if (!IsInputFamily(device.Family))
                continue;

            count = SaturatingAdd(count, 1UL);
            foreach (var st in device.Storage)
            {
                if (st is not null && string.IsNullOrWhiteSpace(st.MemoryDomain))
                    eventBytes = SaturatingAdd(eventBytes, st.Bytes);
            }
        }

        return (count, eventBytes);
    }

    public IReadOnlyDictionary<string, uint> MergeCapacity(
        IEnumerable<IDeviceNode> mainDevices,
        IEnumerable<DriverSupport> alsoSupport,
        IEnumerable<FamilyCapacity> explicitCapacities,
        ValidationContext ctx,
        SourceRef? defaultCapacitySource = null)
    {
        ArgumentNullException.ThrowIfNull(mainDevices);
        ArgumentNullException.ThrowIfNull(alsoSupport);
        ArgumentNullException.ThrowIfNull(explicitCapacities);
        ArgumentNullException.ThrowIfNull(ctx);

        var defaultSrc = defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
        var (minDevices64, minEventBytes64) = AggregateUsage64(mainDevices);

        foreach (var sup in alsoSupport)
        {
            if (!IsInputFamily(sup.Driver.Family))
                continue;

            var supSrc = sup.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.AlsoSupport");
            if (sup.MaxDevices == 0u)
            {
                ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                    $"Input Firmware.AlsoSupport MaxDevices for driver '{sup.Driver.Symbol}' must be greater than 0.");
            }

            ulong supDevices64 = sup.MaxDevices;
            if (sup.Budgets is not null && sup.Budgets.TryGetValue(DevicesBudgetKey, out uint explicitSupDevs))
            {
                if (explicitSupDevs != sup.MaxDevices)
                {
                    ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                        $"Input Firmware.AlsoSupport devices budget ({explicitSupDevs}) must match MaxDevices ({sup.MaxDevices}).");
                }
                supDevices64 = Math.Max(supDevices64, explicitSupDevs);
            }
            minDevices64 = SaturatingAdd(minDevices64, supDevices64);

            ulong supEventBytes64 = sup.Budgets is not null && sup.Budgets.TryGetValue(EventBytesBudgetKey, out uint b)
                ? b
                : supDevices64 * DefaultEventBytes;

            if (supEventBytes64 > uint.MaxValue)
            {
                ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                    $"Input Firmware.AlsoSupport eventBytes ({supEventBytes64}) exceeds 32-bit firmware pool limit ({uint.MaxValue} bytes).");
            }
            else if ((supEventBytes64 % EventSizeBytes) != 0UL)
            {
                ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                    $"Input Firmware.AlsoSupport eventBytes ({supEventBytes64}) must be an integer multiple of {EventSizeBytes} bytes (sizeof(os_input_event)).");
            }
            else if (supDevices64 > 0UL && supEventBytes64 < (ulong)MinEventQueueDepth * EventSizeBytes)
            {
                ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                    $"Input Firmware.AlsoSupport eventBytes ({supEventBytes64}) must be at least {MinEventQueueDepth * EventSizeBytes} bytes ({MinEventQueueDepth} events).");
            }

            minEventBytes64 = SaturatingAdd(minEventBytes64, supEventBytes64);

            if (sup.Budgets is not null)
            {
                foreach (var key in sup.Budgets.Keys)
                {
                    if (key is not (DevicesBudgetKey or EventBytesBudgetKey))
                    {
                        ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                            $"Unknown Input AlsoSupport budget key '{key}'. Expected '{DevicesBudgetKey}' or '{EventBytesBudgetKey}'.");
                    }
                }
            }
        }

        if (minDevices64 > uint.MaxValue)
        {
            ctx.Error(defaultSrc, "OSCFG_CONFIG_MISSING",
                $"Total Input devices requirement ({minDevices64}) exceeds 32-bit firmware capacity limit ({uint.MaxValue}).");
            minDevices64 = uint.MaxValue;
        }

        if (minEventBytes64 > uint.MaxValue)
        {
            ctx.Error(defaultSrc, "OSCFG_CONFIG_MISSING",
                $"Total Input eventBytes requirement ({minEventBytes64}) exceeds 32-bit firmware pool limit ({uint.MaxValue} bytes).");
            minEventBytes64 = uint.MaxValue;
        }

        uint minDevices = (uint)minDevices64;
        uint minEventBytes = (uint)minEventBytes64;
        uint finalDevices = minDevices;
        uint finalEventBytes = minEventBytes;
        bool hasExplicitEventBytes = false;

        foreach (var cap in explicitCapacities)
        {
            if (!IsInputFamily(cap.Family) || cap.Limits is null)
                continue;

            var src = cap.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
            foreach (var (key, value) in cap.Limits)
            {
                if (key == DevicesBudgetKey)
                {
                    if (value < minDevices)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"Input Firmware.Capacity devices ({value}) cannot be less than main board + AlsoSupport requirement ({minDevices}).");
                    }
                    else
                    {
                        finalDevices = Math.Max(finalDevices, value);
                    }
                }
                else if (key == EventBytesBudgetKey)
                {
                    hasExplicitEventBytes = true;
                    if ((value % EventSizeBytes) != 0u)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"Input Firmware.Capacity eventBytes ({value}) must be an integer multiple of {EventSizeBytes} bytes (sizeof(os_input_event)).");
                    }
                    else if (value < minEventBytes)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"Input Firmware.Capacity eventBytes ({value}) cannot be less than main board + AlsoSupport requirement ({minEventBytes}).");
                    }
                    else
                    {
                        finalEventBytes = Math.Max(finalEventBytes, value);
                    }
                }
                else
                {
                    ctx.Error(src, "OSCFG_CONFIG_MISSING",
                        $"Unknown Input capacity budget key '{key}'. Expected '{DevicesBudgetKey}' or '{EventBytesBudgetKey}'.");
                }
            }
        }

        if (!hasExplicitEventBytes && finalDevices > minDevices)
        {
            ulong scaledEventBytes64 = (ulong)finalEventBytes +
                (ulong)(finalDevices - minDevices) * DefaultEventBytes;
            if (scaledEventBytes64 > uint.MaxValue)
            {
                ctx.Error(defaultSrc, "OSCFG_CONFIG_MISSING",
                    $"Total Input eventBytes requirement ({scaledEventBytes64}) exceeds 32-bit firmware pool limit ({uint.MaxValue} bytes).");
                finalEventBytes = uint.MaxValue;
            }
            else
            {
                finalEventBytes = (uint)scaledEventBytes64;
            }
        }

        if (finalDevices == 0u && finalEventBytes > 0u)
        {
            ctx.Error(defaultSrc, "OSCFG_CONFIG_MISSING",
                $"Input Firmware.Capacity allocates eventBytes ({finalEventBytes}) with 0 input devices.");
        }

        return new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = finalDevices,
            [EventBytesBudgetKey] = finalEventBytes
        };
    }

    public bool CheckSubset(
        IEnumerable<IDeviceNode> boardDevices,
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        ValidationContext ctx,
        SourceRef boardSource)
    {
        ArgumentNullException.ThrowIfNull(boardDevices);
        ArgumentNullException.ThrowIfNull(firmwareCapacity);
        ArgumentNullException.ThrowIfNull(ctx);
        ArgumentNullException.ThrowIfNull(boardSource);

        var (usedDevices64, usedEventBytes64) = AggregateUsage64(boardDevices);
        uint maxDevices = firmwareCapacity.GetValueOrDefault(DevicesBudgetKey, 0u);
        uint maxEventBytes = firmwareCapacity.GetValueOrDefault(EventBytesBudgetKey, 0u);
        bool ok = true;

        if (usedDevices64 > maxDevices)
        {
            ctx.Error(boardSource, "OSCFG_CONFIG_MISSING",
                $"Board uses {usedDevices64} Input device(s), exceeding firmware capacity ({maxDevices}).");
            ok = false;
        }

        if (usedEventBytes64 > maxEventBytes)
        {
            ctx.Error(boardSource, "OSCFG_CONFIG_MISSING",
                $"Board uses {usedEventBytes64} Input event ring byte(s), exceeding firmware capacity ({maxEventBytes}).");
            ok = false;
        }

        return ok;
    }

    public IReadOnlyList<FamilyStoragePool> BuildStoragePools(
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        IEnumerable<IDeviceNode> devices)
    {
        ArgumentNullException.ThrowIfNull(firmwareCapacity);
        ArgumentNullException.ThrowIfNull(devices);

        var pools = new List<FamilyStoragePool>();
        uint maxDevices = firmwareCapacity.GetValueOrDefault(DevicesBudgetKey, 0u);
        if (maxDevices == 0u)
            return pools;

        var devType = devices.FirstOrDefault(d => IsInputFamily(d.Family))?.Family.DeviceType ?? Ref.DeviceType;
        pools.Add(new FamilyStoragePool(
            Symbol: "g_os_input_devs",
            ElementType: devType,
            Count: maxDevices,
            IsDevicePool: true,
            FamilyName: Ref.Name,
            CFamilyEnumMacro: CFamilyEnumMacro));

        uint maxEventBytes = firmwareCapacity.GetValueOrDefault(EventBytesBudgetKey, 0u);
        if (maxEventBytes > 0u)
        {
            pools.Add(new FamilyStoragePool(
                Symbol: "g_os_input_event_pool",
                ElementType: U8Type,
                Count: maxEventBytes,
                Align: EventAlignBytes,
                MemoryDomain: null,
                IsDevicePool: false,
                FamilyName: Ref.Name,
                CFamilyEnumMacro: CFamilyEnumMacro));
        }

        StorageLayoutBuilder.AppendMergedNamedDomainPools(
            pools,
            devices,
            IsInputFamily,
            baseSymbol: "g_os_input_storage",
            elementType: U8Type,
            minPoolAlign: EventAlignBytes,
            familyName: Ref.Name,
            cFamilyEnumMacro: CFamilyEnumMacro);

        return pools;
    }

    public static bool IsInputFamily(FamilyRef? f) =>
        f is not null && string.Equals(f.Name, FamilyKind, StringComparison.OrdinalIgnoreCase);

    private static ulong SaturatingAdd(ulong a, ulong b) =>
        a <= ulong.MaxValue - b ? a + b : ulong.MaxValue;
}

public abstract record InputNodeBase : DeviceNode, IInputNode, IBindableDeviceNode
{
    private StorageRequest? eventRingStorage;

    protected InputNodeBase(
        string name,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, callerFile, callerMember, source)
    {
    }

    public override FamilyRef Family => InputFamily.Ref;

    protected virtual ushort RawWidth => 0;
    protected virtual ushort RawHeight => 0;
    protected virtual byte RawMaxContacts => 0;

    ushort IInputNode.Width => RawWidth;
    ushort IInputNode.Height => RawHeight;
    byte IInputNode.MaxContacts => RawMaxContacts;

    public uint EventQueueDepth { get; init; } = InputFamily.DefaultEventQueueDepth;
    public InputTransform Transform { get; init; } = InputTransform.None;

    public uint EffectiveEventRingBytes =>
        EventQueueDepth is >= InputFamily.MinEventQueueDepth and <= InputFamily.MaxEventQueueDepth
            ? EventQueueDepth * InputFamily.EventSizeBytes
            : 0u;

    private StorageRequest? EventRingStorage
    {
        get
        {
            uint bytes = EffectiveEventRingBytes;
            if (bytes == 0u)
                return null;
            return StorageRequest.GetOrRebuild(
                ref eventRingStorage,
                $"input_{Name}_ring",
                bytes,
                InputFamily.EventAlignBytes,
                memoryDomain: null);
        }
    }

    public override IEnumerable<StorageRequest> Storage =>
        EventRingStorage is { } s ? [s] : [];

    public virtual IDeviceNode Bind(NodeBindContext ctx) => this with { };

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public override CValue FamilyConfig => new CStruct(
        InputFamily.Ref.FamilyConfigType,
        [
            new CField("event_ring", EventRingStorage is { } s ? new CRefStorage(s) : CNull.Value),
            new CField("event_ring_bytes", new CInt(EffectiveEventRingBytes, CIntKind.U32)),
            new CField("raw_width", new CInt(RawWidth, CIntKind.U16)),
            new CField("raw_height", new CInt(RawHeight, CIntKind.U16)),
            new CField("max_contacts", new CInt(RawMaxContacts, CIntKind.U8)),
            new CField("transform_flags", new CInt((byte)Transform, CIntKind.U8))
        ]);

    public override void Validate(ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(ctx);

        FamilyDmaValidation.ValidateStandaloneDeviceName(ctx, Source, Name);

        if (RawMaxContacts > InputFamily.MaxTouchContacts)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"Input '{Name}' MaxContacts ({RawMaxContacts}) exceeds maximum supported ({InputFamily.MaxTouchContacts}).");
        }

        uint minDepth = Math.Max(InputFamily.MinEventQueueDepth, (uint)Math.Min(RawMaxContacts, InputFamily.MaxTouchContacts) * 2u);
        if (EventQueueDepth < minDepth || EventQueueDepth > InputFamily.MaxEventQueueDepth)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"Input '{Name}' EventQueueDepth ({EventQueueDepth}) must be within [{minDepth}..{InputFamily.MaxEventQueueDepth}].");
        }

        if (RawMaxContacts > 0)
        {
            if (RawWidth == 0 || RawHeight == 0)
            {
                ctx.Error(Source, "OSCFG_VALUE_RANGE",
                    $"Input '{Name}' touch dimensions ({RawWidth}x{RawHeight}) must both be >= 1.");
            }
            else if (RawWidth > InputFamily.MaxRawExtent || RawHeight > InputFamily.MaxRawExtent)
            {
                ctx.Error(Source, "OSCFG_VALUE_RANGE",
                    $"Input '{Name}' touch dimensions ({RawWidth}x{RawHeight}) must not exceed {InputFamily.MaxRawExtent}.");
            }
        }

        if (((byte)Transform & ~InputFamily.TransformFlagsMask) != 0)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"Input '{Name}' Transform (0x{(byte)Transform:X2}) contains unsupported flag bits outside 0x{InputFamily.TransformFlagsMask:X2}.");
        }
    }
}
