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

public sealed class InputFamily : FamilyPackageBase
{
    public const string FamilyKind = "input";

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

    public override FamilyRef Family => Ref;

    public override string CFamilyEnumMacro => "OS_FAMILY_INPUT";

    public override bool IsSessionParked => true;

    public override string? ResetFunction => "os_input_family_reset";

    public override int TeardownOrder => 47;

    public override string? DescribeDevice(IDeviceNode node)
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

        return new DriverSupport(
            driver,
            extraConfigSymbols,
            new SourceRef(file, member));
    }

    public static bool IsInputFamily(FamilyRef? f) =>
        IsFamilyName(f, FamilyKind);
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
