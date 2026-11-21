using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig;

public sealed class SourceCatalog
{
    private readonly IReadOnlyDictionary<SourceKey, SourceRecordProjection> records;
    private readonly IReadOnlyDictionary<SourceFieldKey, SourceFieldProjection> fields;

    internal SourceCatalog(AbiSchema schema,
        Compiler.SelectedPackageHost? selectedPackage = null)
    {
        Schema = schema;
        var source = HostProjection.FromSourceRecords(schema);
        if (source.Any(record => !record.Key.IsValid ||
            record.Fields.Any(field => !field.Key.IsValid || field.Key.Record != record.Key)))
            throw new InvalidDataException("OSCFG_SCHEMA_VERSION: invalid source record identity");
        records = source.ToDictionary(record => record.Key);
        fields = source.SelectMany(record => record.Fields)
            .ToDictionary(field => field.Key);
        SelectedPackage = selectedPackage;
    }

    internal AbiSchema Schema { get; }
    internal Compiler.SelectedPackageHost? SelectedPackage { get; }
    internal IReadOnlyList<CanonicalRecordProjection> CanonicalDefaults =>
        CanonicalProjection.FromInputDefaults(Schema)
            .Concat(SelectedPackage is null ?
                Enumerable.Empty<CanonicalRecordProjection>() :
                new[] { SelectedPackage.Projection }).ToArray();

    public static SourceCatalog Read(string schemaPath) => new(SchemaReader.Read(schemaPath));

    public SourceRecordProjection Record(SourceKey key) =>
        records.TryGetValue(key, out var record) ? record :
        throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: unknown source record {key}");

    public SourceFieldProjection Field(SourceFieldKey key) =>
        fields.TryGetValue(key, out var field) ? field :
        throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: unknown source field {key}");

    public IReadOnlyList<SourceRecordProjection> InputDefaults =>
        records.Values.Where(record => record.RecordClass == "input_default")
            .OrderBy(record => record.Key.NamespaceBindingId)
            .ThenBy(record => record.Key.RecordId).ToArray();
}
