namespace Nuttx.PlatformConfig.Schema;

public sealed record HostFieldProjection(
    SourceFieldKey Key, string SourceName, string HostName, string CType,
    uint Offset, uint Width, string Direction, string PointerClass, string Unit);

public sealed record HostRecordProjection(
    SourceKey Key, string SourceCType, string HostName,
    uint Size, uint Alignment, IReadOnlyList<HostFieldProjection> Fields);

public sealed record SourceFieldProjection(
    SourceFieldKey Key, string SourceName,
    string HostName, string CType, string Width, ushort IntroducedMajor,
    ushort IntroducedMinor, string PointerClass, string Classification, string Span,
    string HostType, bool HostWritable, bool HostInternalSet,
    string Unit, string ReferenceRole, string HostChildRecord, bool HostChildOwner,
    string CatalogHostType,
    string DtbMode, string DtbProperty,
    string ListStorage,
    string ValueKind, bool MustZero, bool Required, string CanonicalField,
    uint PairedCountFieldId, SourceKey? ElementRecordRef,
    string MaximumCountSource,
    uint MaximumCountValue,
    uint ArrayLength, uint FieldAlignment, uint? DeclaredOffset,
    IReadOnlyList<UnionMemberDefinition> UnionMembers,
    uint PresenceFieldId, uint PresentValue, string AbsentEncoding,
    string SpanBase);

public sealed record SourceRecordProjection(
    SourceKey Key, string SourceCType, string HostName,
    string RecordClass, SourceKey TargetKey, string CanonicalCType,
    SourceBindingDefinition? Binding,
    string CatalogClass,
    string InputKind, RootInputDefinition? RootInput,
    IReadOnlyList<SourceKey> ParentRoots, string WireTable,
    IReadOnlyList<SourceFieldProjection> Fields);

public static class HostProjection
{
    public static IReadOnlyList<ProfileCapacityDefinition> ProfileCapacities(AbiSchema schema) =>
        schema.ProfileCapacityCatalog;

    public static IReadOnlyList<ProductProfileCoreFieldDefinition> CoreProfileFields(AbiSchema schema) =>
        schema.ProductProfileCoreFields;

    public static IReadOnlyList<HostRecordProjection> From(AbiSchema schema) =>
        schema.Records.Select(record => new HostRecordProjection(
            record.Key, record.Name, record.HostName, record.Size, record.Alignment,
            record.Fields.Select(field => new HostFieldProjection(
                new(record.Key, field.Id), field.Name, field.HostName, field.CType,
                field.Offset, field.Width, field.Direction,
                field.PointerClass, field.Unit)).ToArray())).ToArray();

    public static IReadOnlyList<SourceRecordProjection> FromSourceRecords(AbiSchema schema) =>
        schema.Headers.SelectMany(header => header.Declarations)
            .Where(declaration => declaration.RecordId.HasValue)
            .Select(declaration => new SourceRecordProjection(
                declaration.Key!.Value, declaration.Symbol,
                declaration.HostName.Length == 0 ? HostName(declaration.Symbol) : declaration.HostName,
                declaration.RecordClass,
                declaration.TargetRecordRef ?? declaration.Key!.Value,
                declaration.CanonicalType.Length == 0 ? declaration.Symbol : declaration.CanonicalType,
                declaration.Binding,
                declaration.CatalogClass,
                declaration.InputKind, declaration.RootInput,
                declaration.ParentRoots, declaration.WireTable,
                declaration.SourceFields.Select(field => new SourceFieldProjection(
                    new(declaration.Key!.Value, field.Id), field.Name,
                    field.HostName.Length == 0 ? HostName(field.Name) : field.HostName,
                    field.CType, field.Width, field.IntroducedMajor,
                    field.IntroducedMinor, field.PointerClass,
                    field.Classification, field.Span, field.HostType,
                    field.HostWritable, field.HostInternalSet,
                    field.Unit, field.ReferenceRole, field.HostChildRecord,
                    field.HostChildOwner, field.CatalogHostType,
                    field.DtbMode, field.DtbProperty,
                    field.ListStorage,
                    field.ValueKind, field.MustZero, field.Required,
                    field.CanonicalField, field.PairedCountFieldId,
                    field.ElementRecordRef, field.MaximumCountSource,
                    field.MaximumCountValue,
                    field.ArrayLength, field.FieldAlignment, field.DeclaredOffset,
                    field.UnionMembers, field.PresenceFieldId, field.PresentValue,
                    field.AbsentEncoding, field.SpanBase)).ToArray())).ToArray();

    public static IReadOnlyList<SourceRecordProjection> FromInputDefaults(AbiSchema schema) =>
        FromSourceRecords(schema).Where(record => record.RecordClass == "input_default").ToArray();

    public static IReadOnlyList<SourceRecordProjection> InputRoots(AbiSchema schema) =>
        FromInputDefaults(schema).Where(record => record.InputKind == "ROOT")
            .OrderBy(record => record.Key.NamespaceBindingId)
            .ThenBy(record => record.Key.RecordId).ToArray();

    public static IReadOnlyList<SourceRecordProjection> CapabilityRecords(AbiSchema schema) =>
        FromSourceRecords(schema).Where(record => record.CatalogClass == "CAPABILITY")
            .OrderBy(record => record.Key.NamespaceBindingId)
            .ThenBy(record => record.Key.RecordId).ToArray();

    public static IReadOnlyList<SourceRecordProjection> TargetMirrorRecords(AbiSchema schema) =>
        FromSourceRecords(schema).Where(record => record.CatalogClass is
            "RESOURCE" or "DEVICE" or "BINDING" or "MEMORY_REGION" or
            "MEMORY_MASTER" or "MEMORY_VIEW" or "MEMORY_EDGE" or
            "MEMORY_RESERVATION" or "MEMORY_TRANSPORT_PATH").ToArray();

    private static string HostName(string cName) => cName switch
    {
        "os_platform_description" => "PlatformDescription",
        "os_platform_device" => "DeviceDescription",
        "os_platform_resource" => "ResourceDescription",
        _ => string.Concat((cName.StartsWith("os_", StringComparison.Ordinal) ? cName[3..] : cName)
            .Split('_', StringSplitOptions.RemoveEmptyEntries)
            .Select(part => char.ToUpperInvariant(part[0]) + part[1..]))
    };
}
