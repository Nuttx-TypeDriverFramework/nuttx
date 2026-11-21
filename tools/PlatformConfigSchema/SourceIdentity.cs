namespace Nuttx.PlatformConfig.Schema;

public readonly record struct SourceKey(uint NamespaceBindingId, uint RecordId)
{
    public bool IsValid => RecordId is > 0 and <= 0x7fffffff;
}

public readonly record struct SourceFieldKey(SourceKey Record, uint FieldId)
{
    public bool IsValid => Record.IsValid && FieldId != 0;
}
