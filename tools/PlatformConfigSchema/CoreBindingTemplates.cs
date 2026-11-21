namespace Nuttx.PlatformConfig.Schema;

public sealed record CoreBindingTemplate(
    string Name, uint BindingId, uint OptionKind,
    ushort SchemaMajor, ushort SchemaMinor,
    SourceKey Root, CanonicalRecordProjection RootLayout,
    IReadOnlyList<CanonicalRecordProjection> ProjectionRecords,
    CompiledProjectionSlice Slice);

public static class CoreBindingTemplates
{
    public static IReadOnlyList<CoreBindingTemplate> FromSchema(AbiSchema schema)
    {
        var sources = HostProjection.InputRoots(schema);
        var layouts = CanonicalProjection.FromInputDefaults(schema)
            .ToDictionary(record => record.SourceKey);
        var coreRecords = SourceSliceBuilder.CoreRecords(schema);
        var templates = new List<CoreBindingTemplate>();
        foreach (var binding in schema.BindingCatalog.Core.OrderBy(item => item.Id))
        {
            var root = sources.Single(record =>
                record.SourceCType == binding.OptionsType &&
                record.RootInput?.BindingSelectorKind == "fixed" &&
                record.RootInput.BindingId == binding.Id &&
                record.RootInput.OptionKind == binding.OptionKind);
            var layout = layouts[root.Key];
            var slice = SourceSliceBuilder.Build(schema, binding.Id,
                schema.Major, schema.Minor, [root.Key], coreRecords);
            var projections = slice.Records
                .Where(record => layouts.ContainsKey(record.Key))
                .Select(record => layouts[record.Key]).ToArray();
            templates.Add(new(binding.Name, binding.Id, binding.OptionKind,
                schema.Major, schema.Minor, root.Key, layout,
                projections, slice));
        }
        if (templates.Count != schema.BindingCatalog.Core.Count ||
            templates.Select(item => item.BindingId).Distinct().Count() != templates.Count)
            throw new InvalidDataException("OSCFG_SCHEMA_VERSION: incomplete core binding templates");
        return templates;
    }
}
