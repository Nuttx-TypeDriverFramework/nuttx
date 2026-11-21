using System.Text.Json;
using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig.Compiler;

internal sealed record SelectedPackageField(SourceFieldKey Key, string SourceName,
    uint Offset, uint Width, string ValueKind, string DtbMode,
    string DtbProperty, bool HostWritable, bool Required, bool MustZero,
    SourceKey? ElementRecordRef, IReadOnlySet<uint> AllowedValues,
    uint? GeneratedDefault);

internal sealed record SelectedPackageImport(SourceKey SourceKey,
    SourceKey LocalKey);

internal sealed class SelectedPackageHost(
    BindingIdentity binding, RoleDescriptor role,
    ProductInterfaceTemplate interfaceTemplate, SourceKey root,
    CanonicalRecordProjection projection,
    IReadOnlyList<SelectedPackageField> fields,
    IReadOnlyList<SelectedPackageImport> imports,
    string schemaHeader, uint sliceRecordFirst, uint sliceRecordCount,
    uint sliceFieldFirst, uint sliceFieldCount)
{
    internal BindingIdentity Binding { get; } = binding;
    internal RoleDescriptor Role { get; } = role;
    internal ProductInterfaceTemplate InterfaceTemplate { get; } = interfaceTemplate;
    internal SourceKey Root { get; } = root;
    internal CanonicalRecordProjection Projection { get; } = projection;
    internal IReadOnlyList<SelectedPackageField> Fields { get; } = fields;
    internal IReadOnlyList<SelectedPackageImport> Imports { get; } = imports;
    internal string SchemaHeader { get; } = schemaHeader;
    internal uint SliceRecordFirst { get; } = sliceRecordFirst;
    internal uint SliceRecordCount { get; } = sliceRecordCount;
    internal uint SliceFieldFirst { get; } = sliceFieldFirst;
    internal uint SliceFieldCount { get; } = sliceFieldCount;

    internal IReadOnlyList<SliceSourceRecord> SourceSliceRecords(AbiSchema schema)
    {
        var records = SourceSliceBuilder.CoreRecords(schema).ToList();
        records.Add(new SliceSourceRecord(Root, Root,
            Binding.SchemaMajor, Binding.SchemaMinor,
            Fields.Select(item => new SliceSourceField(
                item.Key.FieldId, item.ElementRecordRef)).ToArray()));
        foreach (var import in Imports)
        {
            var fixedRecord = schema.Records.Single(item =>
                item.Key == import.SourceKey);
            records.Add(new SliceSourceRecord(import.LocalKey,
                import.LocalKey, Binding.SchemaMajor, Binding.SchemaMinor,
                fixedRecord.Fields.Select(item => new SliceSourceField(
                    item.Id, item.ElementRecordRef)).ToArray()));
        }
        return records;
    }

    internal SelectedPackageOptionRecord CreateRecord(
        ISelectedPackageOptionValues options)
    {
        if (options.BindingId != Binding.BindingId || options.Root != Root ||
            options.Schema.Major != Binding.SchemaMajor ||
            options.Schema.Minor != Binding.SchemaMinor)
            throw Bad("package option identity/version differs from selected projection");
        var writable = Fields.Where(item => item.HostWritable)
            .ToDictionary(item => item.Key);
        var values = new Dictionary<uint, object?>();
        options.VisitWritableValues((key, value) =>
        {
            if (!writable.TryGetValue(key, out var field) ||
                !field.AllowedValues.Contains(value) ||
                field.Width is not (1 or 2 or 4) ||
                field.Width == 1 && value > byte.MaxValue ||
                field.Width == 2 && value > ushort.MaxValue ||
                !values.TryAdd(key.FieldId, value))
                throw Bad($"invalid selected package option field {key}");
        });
        if (values.Count != writable.Count)
            throw Bad("selected package option writable field set is incomplete");
        foreach (var field in Fields.Where(item => !item.HostWritable &&
                     item.GeneratedDefault.HasValue))
            values.Add(field.Key.FieldId, field.GeneratedDefault!.Value);
        return new SelectedPackageOptionRecord(Root, values);
    }

    private static InvalidDataException Bad(string detail) =>
        new($"OSCFG_BINDING_VERSION: {detail}");
}

internal sealed class SelectedPackageOptionRecord(SourceKey root,
    IReadOnlyDictionary<uint, object?> values) : IConfigRecord,
    IConfigRecordIdentity, IConfigRecordValues, IConfigRecordChildren
{
    SourceKey IConfigRecordIdentity.SourceKey => root;
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        foreach (var (field, value) in values.OrderBy(item => item.Key))
            visit(field, value);
    }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit) { }
}

internal static class SelectedPackageHostReader
{
    internal static SelectedPackageHost? Read(AbiSchema schema,
        ResolvedModuleSet modules, IReadOnlyList<BindingIdentity> bindings,
        IReadOnlyDictionary<(uint FamilyId, uint BindingId, uint Role),
            ProductInterfaceTemplate> templates,
        string interfaceManifestPath,
        IReadOnlyList<GeneratedPackageBinding> descriptors)
    {
        var drivers = modules.Modules.Where(item =>
            item.Definition.Kind == "DRIVER").ToArray();
        var path = Path.Combine(Path.GetDirectoryName(interfaceManifestPath)!,
            "product_host_projection.json");
        if (drivers.Length == 0 && !File.Exists(path))
        {
            if (descriptors.Count != 0) throw Bad("unselected package descriptor");
            return null;
        }
        if (drivers.Length > 1 || descriptors.Count != drivers.Length ||
            !File.Exists(path))
            throw Bad("selected package Host projection/descriptor is missing");
        using var document = JsonDocument.Parse(File.ReadAllBytes(path));
        var root = document.RootElement;
        var packages = root.GetProperty("packages").EnumerateArray().ToArray();
        if (root.GetProperty("formatVersion").GetUInt32() != 1 ||
            root.GetProperty("selectedPackageCount").GetUInt32() != drivers.Length ||
            packages.Length != drivers.Length)
            throw Bad("selected package Host projection count differs");
        if (drivers.Length == 0) return null;
        var driver = drivers[0];
        var descriptor = descriptors[0];
        if (descriptor is null)
            throw Bad("selected package descriptor is null");
        var module = driver.Definition;
        var entry = packages[0];
        if (entry.GetProperty("moduleTarget").GetString() != module.Target ||
            entry.GetProperty("moduleVersion").GetString() != module.Version ||
            !Path.GetFullPath(entry.GetProperty("moduleMetadataPath").GetString() ?? "")
                .Equals(driver.MetadataPath, StringComparison.OrdinalIgnoreCase) ||
            entry.GetProperty("hostProject").GetString() != module.HostProject ||
            module.HostProject is null || driver.SelectedBindings.Count != 1)
            throw Bad("selected package Host projection owner differs");
        var selected = driver.SelectedBindings[0];
        var compiled = bindings.SingleOrDefault(item =>
            item.BindingId == selected.BindingId);
        var binding = entry.GetProperty("binding");
        var forwardedFlag = schema.Headers.Single(header =>
            header.Path == "include/nuttx/typed/platform.h")
            .Constants["OS_PLATFORM_BINDING_FLAG_FORWARDED"];
        var inputRoot = Key(binding.GetProperty("inputRoot"));
        var connection = Key(binding.GetProperty("connectionRecord"));
        if (compiled is null || compiled.ModuleTarget != module.Target ||
            compiled.ModuleVersion != module.Version ||
            descriptor.ModuleTarget != module.Target ||
            descriptor.ModuleVersion != module.Version ||
            descriptor.BindingId != selected.BindingId ||
            descriptor.FamilyId != selected.FamilyId ||
            descriptor.BindingRole != selected.BindingRole ||
            descriptor.InputRoot != selected.InputRoot ||
            inputRoot != selected.InputRoot ||
            connection != selected.ConnectionRecord ||
            Number(binding, "bindingId") != selected.BindingId ||
            Number(binding, "familyId") != selected.FamilyId ||
            Number(binding, "bindingRole") != selected.BindingRole ||
            Number(binding, "optionKind") != selected.OptionKind ||
            Number(binding, "schemaMajor") != selected.SchemaMajor ||
            Number(binding, "schemaMinor") != selected.SchemaMinor ||
            Number(binding, "parentFamilyId") != selected.ParentFamilyId ||
            Number(binding, "parentBindingRole") != selected.ParentBindingRole ||
            binding.GetProperty("parentConnectionRole").GetString() !=
                selected.ParentConnectionRole ||
            binding.GetProperty("adapterHeader").GetString() != selected.AdapterHeader ||
            binding.GetProperty("adapterSymbol").GetString() != selected.AdapterSymbol ||
            binding.GetProperty("adapterSignature").GetString() != selected.AdapterSignature ||
            binding.GetProperty("executionRoute").GetString() != selected.ExecutionRoute ||
            Number(binding, "bindingFlags") != forwardedFlag ||
            selected.ExecutionRoute != "FORWARDED" ||
            selected.AdapterSignature != "EXTERNAL_PARENT_OPTIONS_V1")
            throw Bad("selected package binding differs from pin/projection");
        var deferred = GeneratedRoleCatalog.Deferred.SingleOrDefault(item =>
            item.RoleType == descriptor.ChildRoleType &&
            item.FamilyId == selected.FamilyId &&
            item.BindingRole == selected.BindingRole);
        var parentDeclaration = schema.HostRoles.SingleOrDefault(item =>
            item.RoleType == selected.ParentConnectionRole);
        var parent = GeneratedRoleCatalog.Concrete.SingleOrDefault(item =>
            item.RoleType == descriptor.ParentRoleType &&
            item.FamilyId == selected.ParentFamilyId &&
            item.BindingRole == selected.ParentBindingRole &&
            item.StableRoleKey == parentDeclaration?.StableRoleKey);
        if (deferred is null || parent is null || parentDeclaration is null ||
            connection.RecordId == 0 ||
            Number(binding, "parentBindingId") != parent.PrimaryBindingId)
            throw Bad("selected package parent/role differs");
        var role = new RoleDescriptor(deferred.RoleType,
            deferred.StableRoleKey, deferred.FamilyId, deferred.BindingRole,
            selected.BindingId, null, connection, parent.RoleType,
            new HostConnectionRole(selected.BindingId, connection,
                parent.PrimaryBindingId));
        var templateKey = entry.GetProperty("interfaceTemplateKey");
        if (!templates.TryGetValue((selected.FamilyId, selected.BindingId,
                selected.BindingRole), out var template) ||
            template.ModuleId != Number(templateKey, "moduleId") ||
            template.PrimaryBindingId != Number(templateKey, "primaryBindingId") ||
            template.PrimaryFamilyId != Number(templateKey, "primaryFamilyId") ||
            template.PrimaryRole != Number(templateKey, "primaryRole") ||
            template.Entries.Count == 0)
            throw Bad("selected package interface template differs");

        var projection = entry.GetProperty("root");
        var key = Key(projection.GetProperty("sourceKey"));
        var size = Number(projection, "canonicalSize");
        var alignment = Number(projection, "canonicalAlignment");
        var cType = projection.GetProperty("cType").GetString() ?? "";
        var validator = projection.GetProperty("validatorSymbol").GetString() ?? "";
        var header = projection.GetProperty("schemaHeader").GetString() ?? "";
        var headerSha256 = projection.GetProperty("schemaHeaderSha256").GetString();
        var moduleRoot = Path.GetDirectoryName(driver.MetadataPath)!;
        var headerPath = Path.GetFullPath(Path.Combine(moduleRoot, header));
        if (key != selected.InputRoot || Number(projection, "schemaMajor") !=
                selected.SchemaMajor || Number(projection, "schemaMinor") !=
                selected.SchemaMinor || size == 0 || alignment is not (1 or 2 or 4 or 8) ||
            size % alignment != 0 ||
            !projection.GetProperty("fixedSizeOnly").GetBoolean() ||
            !projection.GetProperty("pointerFree").GetBoolean() ||
            !headerPath.StartsWith(moduleRoot + Path.DirectorySeparatorChar,
                StringComparison.OrdinalIgnoreCase) ||
            !File.Exists(headerPath) || cType.Length == 0 || validator.Length == 0 ||
            !TargetAbiCatalogReader.FileSha256Equals(headerSha256, headerPath) ||
            template.Entries.Any(item => item.ProfileRoot != key ||
                item.ProfileValidatorSymbol != validator ||
                item.BindingFlags != Number(binding, "bindingFlags") ||
                item.AdapterBindingId != selected.BindingId))
            throw Bad("selected package root/layout/validator differs");
        var fields = projection.GetProperty("fields").EnumerateArray()
            .Select(item => Field(key, item)).ToArray();
        var abiDefault = projection.GetProperty("fields").EnumerateArray()
            .Single(item => item.GetProperty("dtbMode").GetString() == "ABI")
            .GetProperty("generatedDefault");
        if (fields.Length == 0 || fields.Select(item => item.Key)
                .Distinct().Count() != fields.Length ||
            fields.Select(item => item.SourceName).Distinct(StringComparer.Ordinal)
                .Count() != fields.Length ||
            fields.Any(item => (ulong)item.Offset + item.Width > size) ||
            fields.OrderBy(item => item.Offset).Zip(fields.OrderBy(item => item.Offset).Skip(1))
                .Any(pair => pair.First.Offset + pair.First.Width > pair.Second.Offset) ||
            fields.Count(item => item.DtbMode == "ABI") != 1 ||
            Number(abiDefault, "abiSize") != size ||
            Number(abiDefault, "abiMajor") != selected.SchemaMajor ||
            Number(abiDefault, "abiMinor") != selected.SchemaMinor ||
            fields.Where(item => item.HostWritable).Any(item =>
                item.AllowedValues.Count == 0 || item.GeneratedDefault.HasValue) ||
            fields.Where(item => !item.HostWritable && item.DtbMode != "ABI")
                .Any(item => !item.GeneratedDefault.HasValue))
            throw Bad("selected package field set/layout differs");
        var imports = entry.GetProperty("imports").EnumerateArray().Select(item =>
            new SelectedPackageImport(Key(item.GetProperty("sourceKey")),
                Key(item.GetProperty("localKey")))).ToArray();
        var coreAbi = schema.Records.Single(item =>
            item.Name == "os_abi_header");
        var abiField = fields.Single(item => item.DtbMode == "ABI");
        if (imports.Length != 1 ||
            imports[0].SourceKey != coreAbi.Key ||
            imports[0].LocalKey.NamespaceBindingId != selected.BindingId ||
            imports[0].LocalKey.RecordId !=
                (0x80000000u | coreAbi.Key.RecordId) ||
            abiField.ElementRecordRef != imports[0].LocalKey ||
            abiField.Offset != 0 || abiField.Width != coreAbi.Size)
            throw Bad("selected package imported ABI differs");
        var slice = entry.GetProperty("projectionSlice");
        if (Number(slice, "recordFirst") != 0 ||
            Number(slice, "recordCount") != checked((uint)(1 + imports.Length)) ||
            Number(slice, "fieldFirst") != 0 ||
            Number(slice, "fieldCount") != checked((uint)(fields.Length +
                coreAbi.Fields.Count)))
            throw Bad("selected package C projection slice differs");
        var canonical = new CanonicalRecordProjection(key, cType, key,
            cType, size, alignment, fields.Select(item => new CanonicalFieldProjection(
                item.Key, item.SourceName, key, item.SourceName, item.Offset,
                item.Width, null, item.ValueKind, item.MustZero, item.Required,
                item.SourceName, "none", item.DtbMode, item.DtbProperty,
                "none", 0, item.ElementRecordRef, 0, 0, "none", "",
                "none", 0, selected.SchemaMajor, selected.SchemaMinor,
                0, 0, "none", "RECORD")).ToArray());
        return new(compiled, role, template, key, canonical, fields, imports,
            headerPath, Number(slice, "recordFirst"), Number(slice, "recordCount"),
            Number(slice, "fieldFirst"), Number(slice, "fieldCount"));
    }

    private static SelectedPackageField Field(SourceKey root, JsonElement row)
    {
        var id = Number(row, "fieldId");
        var kind = row.GetProperty("valueKind").GetString() ?? "";
        var mode = row.GetProperty("dtbMode").GetString() ?? "";
        var writable = row.GetProperty("hostWritable").GetBoolean();
        var required = row.GetProperty("required").GetBoolean();
        var mustZero = row.GetProperty("mustZero").GetBoolean();
        var allowed = row.GetProperty("allowedValues").EnumerateArray()
            .Select(item => Number(item, "value")).ToHashSet();
        var generated = row.GetProperty("generatedDefault");
        uint? defaultValue = generated.ValueKind == JsonValueKind.Object &&
            generated.GetProperty("kind").GetString() == "u32" ?
            Number(generated, "value") : null;
        var element = row.GetProperty("elementRecordRef");
        var property = row.GetProperty("dtbProperty");
        var sourceName = row.GetProperty("sourceName").GetString() ?? "";
        if (id == 0 || sourceName.Length == 0 ||
            row.GetProperty("canonicalField").GetString() != sourceName ||
            kind is not ("RECORD" or "ENUM" or "UNSIGNED" or "RUNTIME_ONLY") ||
            mode is not ("ABI" or "PROPERTY" or "DERIVED") ||
            writable && mode != "PROPERTY" ||
            mustZero && defaultValue != 0 ||
            mode == "ABI" && (kind != "RECORD" || writable ||
                generated.ValueKind != JsonValueKind.Object ||
                generated.GetProperty("kind").GetString() != "abiHeader") ||
            mode == "PROPERTY" && property.ValueKind != JsonValueKind.String)
            throw Bad("invalid selected package field");
        return new(new SourceFieldKey(root, id), sourceName,
            Number(row, "canonicalOffset"), Number(row, "canonicalWidth"),
            kind, mode, property.ValueKind == JsonValueKind.String ?
                property.GetString() ?? "" : "", writable, required, mustZero,
            element.ValueKind == JsonValueKind.Object ? Key(element) : null,
            allowed, defaultValue);
    }

    private static SourceKey Key(JsonElement value) => new(
        Number(value, "namespaceBindingId"), Number(value, "recordId"));
    private static uint Number(JsonElement value, string name) =>
        value.GetProperty(name).GetUInt32();
    private static InvalidDataException Bad(string detail) =>
        new($"OSCFG_BINDING_VERSION: {detail}");
}
