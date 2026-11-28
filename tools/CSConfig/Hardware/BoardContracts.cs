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
    SourceRef? Source = null);

public sealed record FamilyCapacity(
    FamilyRef Family,
    IReadOnlyDictionary<string, uint>? Limits = null,
    SourceRef? Source = null);

public sealed record FirmwareDecl
{
    public required DtbPartition Dtb { get; init; }
    public IReadOnlyList<DriverSupport> AlsoSupport { get; init; } = [];
    public IReadOnlyList<(string Alias, FamilyRef Family)> OptionalAliases { get; init; } = [];
    public IReadOnlyList<FamilyCapacity> Capacity { get; init; } = [];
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

    public static bool HasShadowedFirmware(Type boardType)
    {
        ArgumentNullException.ThrowIfNull(boardType);
        for (Type? current = boardType;
             current != null && current != typeof(BoardDefinition) && current != typeof(object);
             current = current.BaseType)
        {
            if (current.IsGenericType && current.GetGenericTypeDefinition() == typeof(DerivedBoard<>))
                break;

            var prop = current.GetProperty(
                nameof(Firmware),
                BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.DeclaredOnly);
            if (prop != null)
            {
                var getter = prop.GetMethod;
                if (getter == null || getter.GetBaseDefinition().DeclaringType != typeof(BoardDefinition))
                    return true;
            }
        }
        return false;
    }

    public static void ValidateDerivedContract(Type boardType, ValidationContext? ctx = null, SourceRef? source = null)
    {
        ArgumentNullException.ThrowIfNull(boardType);
        if (!HasShadowedFirmware(boardType))
            return;

        var effectiveSource = source ?? new SourceRef(boardType.Name, nameof(Firmware));
        const string category = "OSCFG_TOPOLOGY";
        string description = $"Derived board '{boardType.Name}' must not shadow or redefine {nameof(Firmware)}.";
        if (ctx != null)
        {
            ctx.Error(effectiveSource, category, description);
            return;
        }
        throw new InvalidDataException($"{effectiveSource.File}:{effectiveSource.Member} {category}: {description}");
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
    public override IClockPlan Clock => Base.Clock;
    public override IEnumerable<IDeviceNode> Devices => Base.Devices;
    public override Aliases Aliases => Base.Aliases;
    public override Chosen Chosen => Base.Chosen;
    public override IReadOnlyList<MemoryWindow> ExternalMemoryWindows => Base.ExternalMemoryWindows;
    public sealed override FirmwareDecl Firmware => Base.Firmware;
}
