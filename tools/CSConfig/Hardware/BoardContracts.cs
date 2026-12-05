using System.Reflection;
using System.Runtime.CompilerServices;

namespace CSConfig.Hardware;

public sealed record DtbPartition(ulong Address, ulong Size, SourceRef? Source = null)
{
    public static DtbPartition Flash(
        ulong address,
        ulong size,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "") =>
        new(address, size, new SourceRef(file, member));
}

public sealed record DriverSupport(
    DriverRef Driver,
    uint MaxDevices = 1,
    IReadOnlyDictionary<string, uint>? Budgets = null,
    IReadOnlyList<string>? ExtraConfigSymbols = null,
    SourceRef? Source = null,
    IReadOnlyList<TransportMode>? RequestedTransports = null);

public sealed record FamilyCapacity(
    FamilyRef Family,
    IReadOnlyDictionary<string, uint>? Limits = null,
    SourceRef? Source = null);

public sealed record DriverCapacity(
    DriverRef Driver,
    int MaxDevices,
    SourceRef? Source = null);

public sealed record FirmwareDecl
{
    public required DtbPartition Dtb { get; init; }
    public IReadOnlyList<DriverSupport> AlsoSupport { get; init; } = [];
    public IReadOnlyList<(string Alias, FamilyRef Family)> OptionalAliases { get; init; } = [];
    public IReadOnlyList<FamilyCapacity> Capacity { get; init; } = [];
    public IReadOnlyList<DriverCapacity> DriverCapacity { get; init; } = [];
    public IReadOnlyList<string> ManualHeapWindows { get; init; } = [];
    public string? Baseline { get; init; }
}

public sealed class Aliases : Dictionary<string, string>
{
    public Aliases() : base(StringComparer.Ordinal) { }
    public Aliases(IDictionary<string, string> dictionary) : base(dictionary, StringComparer.Ordinal) { }
}

public sealed record Chosen
{
    public string? Console { get; init; }
    public SourceRef? Source { get; init; }
}

public abstract class BoardDefinition
{
    public virtual string Name => GetType().Name;
    public abstract IChip Chip { get; }
    public abstract IClockPlan Clock { get; }
    public abstract IEnumerable<IDeviceNode> Devices { get; }
    public virtual Aliases Aliases => new();
    public virtual Chosen Chosen => new();
    public virtual IReadOnlyList<MemoryWindow> ExternalMemoryWindows => [];
    public abstract FirmwareDecl Firmware { get; }

    public IDeviceNode Device(
        string name,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        string srcFile = string.IsNullOrWhiteSpace(file) ? GetType().Name : file;
        string srcMember = string.IsNullOrWhiteSpace(member) ? nameof(Devices) : member;

        if (string.IsNullOrWhiteSpace(name))
            throw new InvalidDataException($"{srcFile}:{srcMember} OSCFG_TOPOLOGY: Device name must not be empty.");

        var match = Devices.FirstOrDefault(d => string.Equals(d.Name, name, StringComparison.Ordinal));
        if (match is not null)
            return match;

        throw new InvalidDataException($"{srcFile}:{srcMember} OSCFG_TOPOLOGY: Device '{name}' was not found on board '{Name}'.");
    }

    public static bool HasShadowedFirmware(Type boardType) =>
        HasShadowedMember(boardType, nameof(Firmware));

    public static bool HasShadowedClock(Type boardType) =>
        HasShadowedMember(boardType, nameof(Clock));

    private static bool IsDerivedBoardSubtype(Type boardType)
    {
        for (Type? cur = boardType.BaseType; cur != null && cur != typeof(object); cur = cur.BaseType)
        {
            if (cur.IsGenericType && cur.GetGenericTypeDefinition() == typeof(DerivedBoard<>))
                return true;
        }
        return false;
    }

    private static bool HasShadowedMember(Type boardType, string memberName)
    {
        ArgumentNullException.ThrowIfNull(boardType);
        bool isDerived = IsDerivedBoardSubtype(boardType);
        const BindingFlags flags = BindingFlags.Instance | BindingFlags.Static | BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.DeclaredOnly;

        for (Type? current = boardType;
             current != null && current != typeof(BoardDefinition) && current != typeof(object);
             current = current.BaseType)
        {
            if (current.IsGenericType && current.GetGenericTypeDefinition() == typeof(DerivedBoard<>))
                break;

            var prop = current.GetProperty(memberName, flags);
            if (prop != null)
            {
                var getter = prop.GetMethod;
                if (getter == null || getter.IsStatic || getter.GetBaseDefinition().DeclaringType != typeof(BoardDefinition))
                    return true;
            }

            if (isDerived && current.GetField(memberName, flags) != null)
                return true;
        }
        return false;
    }

    public static void ValidateDerivedContract(Type boardType, ValidationContext? ctx = null, SourceRef? source = null)
    {
        ArgumentNullException.ThrowIfNull(boardType);
        const string category = "OSCFG_TOPOLOGY";
        string baseFile = source?.File is { Length: > 0 } sf ? sf : boardType.Name;
        var errors = new List<string>();

        if (HasShadowedFirmware(boardType))
        {
            var fwSource = new SourceRef(baseFile, nameof(Firmware));
            string description = $"Derived board '{boardType.Name}' must not shadow or redefine {nameof(Firmware)}.";
            if (ctx != null)
                ctx.Error(fwSource, category, description);
            else
                errors.Add($"{fwSource.File}:{fwSource.Member} {category}: {description}");
        }

        if (HasShadowedClock(boardType))
        {
            var clkSource = new SourceRef(baseFile, nameof(Clock));
            string description = $"Derived board '{boardType.Name}' must not shadow or redefine {nameof(Clock)}.";
            if (ctx != null)
                ctx.Error(clkSource, category, description);
            else
                errors.Add($"{clkSource.File}:{clkSource.Member} {category}: {description}");
        }

        if (errors.Count > 0)
            throw new InvalidDataException(string.Join(Environment.NewLine, errors));
    }
}

public abstract class DerivedBoard<TBase> : BoardDefinition where TBase : BoardDefinition, new()
{
    private readonly Lazy<TBase> baseBoard = new(() => new TBase());

    protected DerivedBoard()
    {
        ValidateDerivedContract(GetType());
    }

    protected TBase Base => baseBoard.Value;

    public override IChip Chip => Base.Chip;
    public sealed override IClockPlan Clock => Base.Clock;
    public override IEnumerable<IDeviceNode> Devices => Base.Devices;
    public override Aliases Aliases => Base.Aliases;
    public override Chosen Chosen => Base.Chosen;
    public override IReadOnlyList<MemoryWindow> ExternalMemoryWindows => Base.ExternalMemoryWindows;
    public sealed override FirmwareDecl Firmware => Base.Firmware;
}
