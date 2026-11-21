using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig;

internal sealed class ConfigOrigins
{
    private readonly Dictionary<IConfigRecord, SourceOrigin> nodes =
        new(ReferenceEqualityComparer.Instance);
    private readonly Dictionary<IConfigRecord, Dictionary<SourceFieldKey, SourceOrigin>> fields =
        new(ReferenceEqualityComparer.Instance);

    internal void AddNode(IConfigRecord record, string file, int line,
        string fieldPath)
    {
        var origin = new SourceOrigin(file, line, 0, fieldPath, "");
        Validate(origin, fieldPath);
        if (!nodes.TryAdd(record, origin))
            throw new InvalidOperationException("OSCFG_REFERENCE: node already added");
    }

    internal void SetField(IConfigRecord record, SourceFieldKey sourceFieldKey,
        SourceOrigin origin, string fieldPath)
    {
        Validate(origin, fieldPath);
        if (!sourceFieldKey.IsValid || record is not IConfigRecordIdentity identity ||
            identity.SourceKey != sourceFieldKey.Record)
            throw new InvalidOperationException("OSCFG_SCHEMA_VERSION: invalid or foreign source field identity");
        if (!fields.TryGetValue(record, out var recordFields))
            fields.Add(record, recordFields = new());
        recordFields[sourceFieldKey] = origin;
    }

    internal SourceOrigin? ForField(IConfigRecord record, SourceFieldKey sourceFieldKey) =>
        fields.TryGetValue(record, out var recordFields) &&
        recordFields.TryGetValue(sourceFieldKey, out var origin) ? origin :
        nodes.GetValueOrDefault(record);

    private static void Validate(SourceOrigin origin, string fieldPath)
    {
        if (string.IsNullOrEmpty(origin.File) || origin.Line <= 0 ||
            origin.Column < 0 || origin.FieldPath != fieldPath)
            throw new InvalidOperationException("OSCFG_REFERENCE: invalid source origin");
    }
}
