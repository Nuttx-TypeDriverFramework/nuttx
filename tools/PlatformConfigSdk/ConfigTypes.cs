using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig;

public interface IConfigRecord { }
internal interface IConfigRecordChildren
{
    void VisitChildren(Action<IConfigRecord> visit);
}
internal interface IConfigRecordIdentity
{
    SourceKey SourceKey { get; }
}
internal interface IConfigRecordValues
{
    void VisitValues(Action<uint, object?> visit);
}
public interface IBindingOptions : IConfigRecord
{
    uint BindingId { get; }
    ContractVersion Schema { get; }
}
public interface IBindingOptions<TRole> : IBindingOptions where TRole : IDeviceRole { }
public interface ISelectedPackageOptionValues : IBindingOptions
{
    SourceKey Root { get; }
    void VisitWritableValues(Action<SourceFieldKey, uint> emit);
}

public sealed record GeneratedPackageBinding(string ModuleTarget,
    string ModuleVersion, uint BindingId, uint FamilyId, uint BindingRole,
    SourceKey InputRoot, Type ChildRoleType, Type ParentRoleType);

public sealed record GeneratedSpiChipSelectMember(string ModuleTarget,
    string ModuleVersion, string StableName, string ControllerStableName);

public readonly record struct ResourceId(uint Value);
public readonly record struct ResourceKey(uint Kind, ResourceId Id);
public readonly record struct BackingId(uint Value);
public readonly record struct ClockOutputId(uint Value);
public sealed class ConfigDefaultRef
{
    internal ConfigDefaultRef(PlatformDefault entry, object authority)
    {
        Entry = entry;
        Authority = authority;
    }

    internal PlatformDefault Entry { get; }
    internal object Authority { get; }
}
public readonly record struct Hertz(ulong Value);
public readonly record struct Nanoseconds(ulong Value);
public readonly record struct Bytes(ulong Value);
public readonly record struct ContractVersion(ushort Major, ushort Minor);

public interface IDeviceRole { }
public interface PlatformProvider : IDeviceRole { }
public interface SpiController : IDeviceRole { }
public interface SpiTarget : IDeviceRole { }
public interface QspiController : IDeviceRole { }
public interface MtdDevice : IDeviceRole { }
public interface BlockDevice : IDeviceRole { }
public interface MemoryController : IDeviceRole { }
public interface FmcController : MemoryController { }
public interface FmcTarget : IDeviceRole { }
public interface TriggerSource : IDeviceRole { }

public interface IDeviceRef<out TRole> where TRole : IDeviceRole
{
    string StableName { get; }
}

internal interface IControlledDeviceRef
{
    object Authority { get; }
}

public sealed class DeviceRef<TRole> : IDeviceRef<TRole>, IControlledDeviceRef
    where TRole : IDeviceRole
{
    internal DeviceRef(string stableName, object authority)
    {
        StableName = stableName;
        Authority = authority;
    }

    public string StableName { get; }
    internal object Authority { get; }
    object IControlledDeviceRef.Authority => Authority;
}

public sealed class SpiChipSelectRef
{
    internal SpiChipSelectRef(string stableName, object authority)
    {
        StableName = stableName;
        Authority = authority;
    }

    public string StableName { get; }
    internal object Authority { get; }
}

public sealed class ConfigMember<TRecord, TValue> where TRecord : IConfigRecord
{
    private readonly Action<TRecord, TValue> setter;

    internal ConfigMember(SourceKey sourceKey, uint sourceFieldId,
        Action<TRecord, TValue> setter)
    {
        SourceKey = sourceKey;
        SourceFieldId = sourceFieldId;
        this.setter = setter;
    }

    public SourceKey SourceKey { get; }
    public uint SourceFieldId { get; }
    public SourceFieldKey Key => new(SourceKey, SourceFieldId);
    internal void Set(TRecord record, TValue value) => setter(record, value);
}

public readonly record struct FrequencyGoal(RateGoalKind Kind, Hertz Value)
{
    public static FrequencyGoal ExactHz(ulong value) => new(RateGoalKind.Exact, new(value));
    public static FrequencyGoal CeilingHz(ulong value) => new(RateGoalKind.Ceiling, new(value));
}

public sealed record SpiTargetOptions(SpiMode Mode, uint WordBits,
    SpiBitOrder BitOrder, FrequencyGoal Frequency, Nanoseconds Setup,
    Nanoseconds Hold, Nanoseconds Inactive);
public sealed record TransportPolicy(uint OperationClass, TransportDirection Direction,
    TransportMode Mode, uint PathId, bool AllowBounce);
public sealed record TargetIdentity(string Soc, string SiliconProfile, string Board, string BoardRevision);
public sealed record SourceOrigin(string File, int Line, int Column, string FieldPath, string Expression);
public enum DiagnosticSeverity { Info, Warning, Error }
public sealed record ConfigDiagnostic(string Code, string Message, SourceOrigin Origin,
    string Requested, string Supported, DiagnosticSeverity Severity);
public sealed record CapabilityProvenance(string BindingSetVersion, string FactsRevision,
    string BoardConstraintsRevision);
public sealed record ResourceBudgets(uint InternalCriticalBytes);
