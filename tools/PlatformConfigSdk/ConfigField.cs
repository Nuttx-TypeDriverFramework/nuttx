using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig;

public sealed class ConfigField<T>
{
    private readonly Action<T> setter;

    internal ConfigField(PlatformDescription owner, IConfigRecord record,
        SourceFieldKey sourceFieldKey, string fieldPath,
        ContractVersion schema, Action<T> setter)
    {
        Owner = owner;
        Record = record;
        SourceFieldKey = sourceFieldKey;
        FieldPath = fieldPath;
        Schema = schema;
        this.setter = setter;
    }

    public PlatformDescription Owner { get; }
    public string FieldPath { get; }
    public ContractVersion Schema { get; }
    internal IConfigRecord Record { get; }
    internal SourceFieldKey SourceFieldKey { get; }
    internal void Set(T value) => setter(value);
}
