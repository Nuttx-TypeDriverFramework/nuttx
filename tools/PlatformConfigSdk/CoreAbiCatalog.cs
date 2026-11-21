using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig;

// Host-only description of the native public ABI; no MCU runtime wrapper.
public sealed class CoreAbiCatalog
{
    public AbiSchema Schema { get; }
    public IReadOnlyList<HostRecordProjection> Projections { get; }

    private CoreAbiCatalog(AbiSchema schema)
    {
        Schema = schema;
        Projections = HostProjection.From(schema);
    }

    public static CoreAbiCatalog Read(string schemaPath) =>
        new(SchemaReader.Read(schemaPath));

    public RecordDefinition Record(string cType) =>
        Schema.Records.Single(record => record.Name == cType);

    public FieldDefinition Field(string cType, uint stableFieldId) =>
        Record(cType).Fields.Single(field => field.Id == stableFieldId);
}
