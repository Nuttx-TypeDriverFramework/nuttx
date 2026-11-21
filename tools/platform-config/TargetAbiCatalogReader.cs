using System.Security.Cryptography;
using System.Buffers.Binary;
using System.Collections.ObjectModel;
using System.Text.Json;
using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig.Compiler;

internal sealed record TargetAbiDefinition(uint Id, ushort Kind, uint ParentId,
    string Name, string? Placement, string? CountFormula,
    string? ProfileFieldPath, string? ChargeMode, string? BudgetGroupId,
    string DetailIds, TargetAbiScalarSpec? Scalar);
internal sealed record TargetAbiScalarSpec(string ModuleTarget,
    string StableName, uint? BindingId, SourceFieldKey Field,
    string Header, string Macro, string CType, string WordPart);
internal sealed record TargetAbiScalarFact(TargetAbiScalarSpec Source,
    uint Value);
internal sealed record TargetAbiRecordArrayField(uint FieldId, string Name, string CType);
internal sealed record TargetAbiRecordArraySpec(uint ArrayId, string ModuleTarget,
    string Name, uint BindingId, string StableName, SourceFieldKey ListField,
    SourceKey Element, string CType, string Header, string InitializerMacro,
    string CountMacro, IReadOnlyList<TargetAbiRecordArrayField> Fields);
internal sealed record TargetAbiRecordArrayFact(TargetAbiRecordArraySpec Source,
    IReadOnlyList<IReadOnlyDictionary<uint, uint>> Rows, uint Count, uint Stride,
    bool LittleEndian, string SectionFilePath);
internal sealed record TargetAbiCatalog(TargetAbiLayout Layout,
    IReadOnlyDictionary<uint, TargetAbiDefinition> Definitions,
    IReadOnlyList<TargetAbiScalarFact> NativeScalars,
    IReadOnlyList<TargetAbiRecordArrayFact> RecordArrays,
    string LinkerScriptPath, string LayoutFilePath);

// P0 verifies the producer's section against today's pinned registry, selected
// owner inventories, config and compiler inputs. The sidecar is evidence, not
// an independent source of expected row identities.
internal static class TargetAbiCatalogReader
{
    internal static TargetAbiCatalog Read(string registryPath,
        IReadOnlyList<ResolvedModule> modules, string expectedPath,
        string provenancePath, string layoutPath, string resolvedConfigPath,
        string selectedManifestPath, string profilePath,
        string compilerPath, string objcopyPath, JsonElement profile,
        AbiSchema schema, string schemaPath)
    {
        using var registry = ReadJson(registryPath);
        using var expected = ReadJson(expectedPath);
        using var provenance = ReadJson(provenancePath);
        var side = provenance.RootElement;
        var enabled = File.ReadLines(resolvedConfigPath)
            .Where(line => line.StartsWith("CONFIG_", StringComparison.Ordinal) &&
                line.EndsWith("=y", StringComparison.Ordinal))
            .Select(line => line[..^2]).ToHashSet(StringComparer.Ordinal);
        var definitions = new Dictionary<uint, TargetAbiDefinition>();
        AddRows(registry.RootElement.GetProperty("rows"), enabled, profile,
            definitions, "NuttxSDK::CoreSource",
            Path.GetDirectoryName(registryPath)!);
        foreach (var module in modules)
        {
            var path = Path.Combine(Path.GetDirectoryName(module.MetadataPath)!,
                module.Definition.SchemaDir, "target-abi-inventory.json");
            using var inventory = ReadJson(path);
            var root = inventory.RootElement;
            if (!root.GetProperty("complete").GetBoolean() ||
                root.GetProperty("moduleTarget").GetString() !=
                    module.Definition.Target ||
                root.GetProperty("moduleVersion").GetString() !=
                    module.Definition.Version)
                throw Bad($"incomplete selected inventory {module.Definition.Target}");
            AddRows(root.GetProperty("rows"), enabled, profile, definitions,
                module.Definition.Target,
                Path.GetDirectoryName(module.MetadataPath)!);
        }
        var expectedRows = expected.RootElement.GetProperty("rows");
        CheckRows(expectedRows, definitions, "expected");
        CheckRows(side.GetProperty("rows"), definitions, "provenance");
        CheckIdentity(side, "layoutId", layoutPath);
        CheckFile(side.GetProperty("registry"), registryPath);
        CheckFile(side.GetProperty("config"), resolvedConfigPath);
        CheckFile(side.GetProperty("selectedManifest"), selectedManifestPath);
        CheckFile(side.GetProperty("selectedProfile"), profilePath);
        CheckFile(side.GetProperty("sourceSchema"), schemaPath);
        CheckPath(side.GetProperty("layoutFile").GetString(), layoutPath);
        CheckPath(side.GetProperty("compiler").GetProperty("path").GetString(),
            ResolveTool(compilerPath));
        CheckPath(side.GetProperty("objcopy").GetProperty("path").GetString(),
            ResolveTool(objcopyPath));
        var configHeader = side.GetProperty("config");
        CheckIdentity(configHeader, "headerIdentity",
            configHeader.GetProperty("headerPath").GetString()!);
        var moduleRows = side.GetProperty("modules").EnumerateArray().ToArray();
        var inventoryRows = side.GetProperty("inventories").EnumerateArray().ToArray();
        var targetInstances = side.GetProperty("targetInstances")
            .EnumerateArray().ToArray();
        var selectedPins = SelectedManifestReader.Read(selectedManifestPath);
        var boardModules = modules.Where(item =>
            item.Definition.Kind == "BOARD").ToArray();
        if (boardModules.Length != 1)
            throw Bad("selected Board linker owner is not unique");
        var boardIndex = selectedPins.MetadataPaths.ToList().FindIndex(path =>
            Path.GetFullPath(path).Equals(boardModules[0].MetadataPath,
                StringComparison.OrdinalIgnoreCase));
        var boardDeclaration = boardModules[0].Definition.Board;
        if (boardIndex < 0 || !selectedPins.Pins.TryGetValue(
                $"NUTTX_SELECTED_{boardIndex}_LINKER_SCRIPT",
                out var linkerScript) ||
            !Path.IsPathFullyQualified(linkerScript) ||
            boardDeclaration is null ||
            !Path.GetFullPath(Path.Combine(
                Path.GetDirectoryName(boardModules[0].MetadataPath)!,
                boardDeclaration.LinkerScript)).Equals(
                    Path.GetFullPath(linkerScript),
                    StringComparison.OrdinalIgnoreCase))
            throw Bad("selected Board linker script is not pinned");
        CheckFile(side.GetProperty("linkerScript"), linkerScript);
        if (moduleRows.Length != modules.Count ||
            inventoryRows.Length != modules.Count ||
            targetInstances.Length != modules.Count)
            throw Bad("selected module inventory count differs");
        for (var i = 0; i < modules.Count; i++)
        {
            var module = modules[i];
            var row = moduleRows[i];
            if (row.GetProperty("target").GetString() != module.Definition.Target ||
                row.GetProperty("version").GetString() != module.Definition.Version)
                throw Bad("selected module identity differs");
            CheckPath(row.GetProperty("metadata").GetString(), module.MetadataPath);
            CheckIdentity(row, "metadataIdentity", module.MetadataPath);
            var inventoryPath = Path.Combine(
                Path.GetDirectoryName(module.MetadataPath)!,
                module.Definition.SchemaDir, "target-abi-inventory.json");
            if (inventoryRows[i].GetProperty("moduleTarget").GetString() !=
                module.Definition.Target)
                throw Bad("selected inventory owner differs");
            CheckFile(inventoryRows[i], inventoryPath);
            var factsPath = Path.Combine(
                Path.GetDirectoryName(module.MetadataPath)!,
                module.Definition.SchemaDir, "target-instances.json");
            if (targetInstances[i].GetProperty("moduleTarget").GetString() !=
                module.Definition.Target)
                throw Bad("selected target facts owner differs");
            CheckFile(targetInstances[i], factsPath);
        }
        foreach (var header in side.GetProperty("depfile")
                     .GetProperty("headers").EnumerateArray())
            CheckFile(header, header.GetProperty("path").GetString()!);
        if (side.GetProperty("formatVersion").GetInt32() != 1 ||
            side.GetProperty("sdkAbi").GetUInt32() != 1 ||
            side.GetProperty("schemaAbi").GetUInt32() != 1)
            throw Bad("unsupported TargetAbi provenance version");
        var expectedIds = definitions.ToDictionary(row => row.Key,
            row => new TargetAbiExpectedRow(row.Key, row.Value.Kind,
                row.Value.ParentId));
        var layout = TargetAbiLayoutReader.Read(File.ReadAllBytes(layoutPath),
            expectedIds);
        if (side.GetProperty("byteOrder").GetString() !=
            (layout.LittleEndian ? "little" : "big"))
            throw Bad("section byte order differs from producer");
        foreach (var row in side.GetProperty("rows").EnumerateArray())
        {
            var id = row.GetProperty("id").GetUInt32();
            var observed = row.GetProperty("observed");
            var actual = layout.Rows[id];
            if (observed.GetProperty("kind").GetUInt16() != actual.Kind ||
                observed.GetProperty("parentId").GetUInt32() != actual.ParentId ||
                observed.GetProperty("size").GetUInt32() != actual.Size ||
                observed.GetProperty("align").GetUInt32() != actual.Alignment ||
                observed.GetProperty("offset").GetUInt32() != actual.Offset)
                throw Bad($"observed layout row differs at {id}");
        }
        var scalars = definitions.Values.Where(item => item.Scalar is not null)
            .OrderBy(item => item.Id)
            .Select(item => new TargetAbiScalarFact(item.Scalar!,
                layout.Rows[item.Id].Size)).ToArray();
        var recordArrays = ReadRecordArrays(modules, schema,
            expected.RootElement, side, layoutPath, layout.LittleEndian);
        return new(layout, definitions, scalars, recordArrays,
            Path.GetFullPath(linkerScript), Path.GetFullPath(layoutPath));
    }

    private static IReadOnlyList<TargetAbiRecordArrayFact> ReadRecordArrays(
        IReadOnlyList<ResolvedModule> modules, AbiSchema schema,
        JsonElement expected, JsonElement side, string layoutPath, bool little)
    {
        var selected = new List<TargetAbiRecordArraySpec>();
        foreach (var module in modules)
        {
            var root = Path.GetDirectoryName(module.MetadataPath)!;
            using var inventory = ReadJson(Path.Combine(root,
                module.Definition.SchemaDir, "target-abi-inventory.json"));
            if (!inventory.RootElement.TryGetProperty("recordArrays", out var arrays))
                continue;
            foreach (var array in arrays.EnumerateArray())
            {
                var item = ArraySpec(array, module.Definition.Target, root, schema);
                var ownerRelative = Path.GetRelativePath(root, item.Header);
                if (module.Definition.Kind != "BOARD" || item.ArrayId == 0 ||
                    item.BindingId == 0 || string.IsNullOrEmpty(item.Name) ||
                    string.IsNullOrEmpty(item.StableName) ||
                    item.ListField != new SourceFieldKey(new SourceKey(0, 1235), 5) ||
                    item.Element != new SourceKey(0, 1233) || item.CType != "os_pin_setting" ||
                    Path.IsPathRooted(ownerRelative) || ownerRelative == ".." ||
                    ownerRelative.StartsWith(".." + Path.DirectorySeparatorChar, StringComparison.Ordinal))
                    throw Bad("unsupported selected native record array identity");
                selected.Add(item);
            }
        }
        if (selected.Count > 1)
            throw Bad("duplicate selected native record array identity");
        var uses = new Dictionary<uint, int>();
        foreach (var module in modules)
        {
            using var facts = ReadJson(Path.Combine(Path.GetDirectoryName(module.MetadataPath)!,
                module.Definition.SchemaDir, "target-instances.json"));
            var total = 0;
            void CountReferences(JsonElement value)
            {
                if (value.ValueKind == JsonValueKind.Object)
                {
                    if (value.TryGetProperty("kind", out var kind) &&
                        kind.GetString() == "nativeRecordArrayRef") total++;
                    foreach (var property in value.EnumerateObject()) CountReferences(property.Value);
                }
                else if (value.ValueKind == JsonValueKind.Array)
                    foreach (var child in value.EnumerateArray()) CountReferences(child);
            }
            CountReferences(facts.RootElement);
            var matched = 0;
            void Visit(JsonElement node, string stableName, uint binding)
            {
                if (node.TryGetProperty("stableName", out var ownName))
                    stableName = ownName.GetString()!;
                foreach (var entry in node.GetProperty("fields").EnumerateArray())
                {
                    var value = entry.GetProperty("value");
                    if (value.ValueKind == JsonValueKind.Object &&
                        value.TryGetProperty("kind", out var kind) &&
                        kind.GetString() == "nativeRecordArrayRef")
                    {
                        var id = value.GetProperty("arrayId").GetUInt32();
                        var key = entry.GetProperty("sourceFieldKey");
                        var record = key.GetProperty("sourceKey");
                        var field = new SourceFieldKey(new SourceKey(
                            record.GetProperty("namespaceBindingId").GetUInt32(),
                            record.GetProperty("recordId").GetUInt32()),
                            key.GetProperty("fieldId").GetUInt32());
                        if (!selected.Any(spec => spec.ArrayId == id &&
                                spec.ModuleTarget == module.Definition.Target &&
                                spec.BindingId == binding && spec.StableName == stableName &&
                                spec.ListField == field))
                            throw Bad("native record array selected consumer differs");
                        uses[id] = uses.GetValueOrDefault(id) + 1;
                        matched++;
                    }
                    else if (value.ValueKind == JsonValueKind.Object && value.TryGetProperty("fields", out _))
                        Visit(value, stableName, binding);
                    else if (value.ValueKind == JsonValueKind.Array)
                        foreach (var child in value.EnumerateArray())
                            if (child.ValueKind == JsonValueKind.Object && child.TryGetProperty("fields", out _))
                                Visit(child, stableName, binding);
                }
            }
            IEnumerable<JsonElement> resourceRows = facts.RootElement.TryGetProperty("resources", out var resources) ?
                resources.EnumerateArray() : Enumerable.Empty<JsonElement>();
            foreach (var resource in resourceRows)
            {
                if (!resource.TryGetProperty("optionTemplate", out var template)) continue;
                var resourceConstant = resource.GetProperty("resourceConstant").GetString();
                var binding = schema.ResourceKindBindings.Single(item =>
                    item.ResourceConstant == resourceConstant).BindingId;
                if (binding is uint id) Visit(template, resource.GetProperty("stableName").GetString()!, id);
            }
            if (total != matched)
                throw Bad("native record array reference is outside a selected resource option");
        }
        if (selected.Any(spec => uses.GetValueOrDefault(spec.ArrayId) != 1))
            throw Bad("native record array does not have one selected consumer");
        var expectedArrays = expected.GetProperty("recordArrays").EnumerateArray().ToArray();
        var observedArrays = side.GetProperty("recordArrays").EnumerateArray().ToArray();
        if (expectedArrays.Length != selected.Count || observedArrays.Length != selected.Count)
            throw Bad("native record array inventory count differs");
        var result = new List<TargetAbiRecordArrayFact>();
        for (var i = 0; i < selected.Count; i++)
        {
            var spec = selected[i];
            CheckArraySpec(expectedArrays[i], spec, schema);
            CheckArraySpec(observedArrays[i], spec, schema);
            var observed = observedArrays[i].GetProperty("observed");
            var path = Path.Combine(Path.GetDirectoryName(layoutPath)!, "target-abi.record-array");
            CheckFile(observed, path);
            var extract = observedArrays[i].GetProperty("objcopyArgv")
                .EnumerateArray().Select(value => value.GetString()).ToArray();
            var layoutExtract = side.GetProperty("objcopy").GetProperty("argv")
                .EnumerateArray().Select(value => value.GetString()).ToArray();
            if (extract.Length != 4 || layoutExtract.Length != 4 ||
                extract[0] != layoutExtract[0] || extract[1] != "--dump-section" ||
                extract[2] != ".nuttx_record_array=" + path ||
                extract[3] != layoutExtract[3])
                throw Bad("native record array is not from the same probe object");
            var data = File.ReadAllBytes(path);
            if (data.Length < 148) throw Bad("truncated native record array");
            uint Word(int at) => little ?
                BinaryPrimitives.ReadUInt32LittleEndian(data.AsSpan(at, 4)) :
                BinaryPrimitives.ReadUInt32BigEndian(data.AsSpan(at, 4));
            var count = Word(36);
            uint[] header = [0x5252414e, 1, 148, spec.ArrayId,
                spec.ListField.Record.NamespaceBindingId, spec.ListField.Record.RecordId,
                spec.ListField.FieldId, spec.Element.NamespaceBindingId,
                spec.Element.RecordId, count, 32, 0x01020304, 8];
            if (header.Where((value, index) => Word(index * 4) != value).Any() ||
                count == 0 || data.LongLength != 148L + count * 32L ||
                observed.GetProperty("count").GetUInt32() != count ||
                observed.GetProperty("stride").GetUInt32() != 32 ||
                observed.GetProperty("byteOrder").GetString() != (little ? "little" : "big"))
                throw Bad("native record array framing/count/stride/order differs");
            var observedFields = observed.GetProperty("fields").EnumerateArray().ToArray();
            if (observedFields.Length != 8) throw Bad("native record array fields missing");
            for (var field = 0; field < 8; field++)
            {
                var id = spec.Fields[field].FieldId;
                if (Word(52 + field * 12) != id ||
                    Word(56 + field * 12) != (uint)field * 4 ||
                    Word(60 + field * 12) != 4 ||
                    observedFields[field].GetProperty("fieldId").GetUInt32() != id ||
                    observedFields[field].GetProperty("offset").GetUInt32() != (uint)field * 4 ||
                    observedFields[field].GetProperty("size").GetUInt32() != 4)
                    throw Bad("native record array field layout differs");
            }
            var rows = new List<IReadOnlyDictionary<uint, uint>>();
            var pins = new HashSet<uint>();
            for (var row = 0; row < count; row++)
            {
                var values = spec.Fields.Select((field, index) =>
                    (field.FieldId, Value: Word(148 + row * 32 + index * 4)))
                    .ToDictionary(field => field.FieldId, field => field.Value);
                if (values[1] == 0 || !pins.Add(values[1]) || values[8] != 0)
                    throw Bad("native record array has zero/duplicate pin or nonzero reserved");
                rows.Add(new ReadOnlyDictionary<uint, uint>(values));
            }
            var headers = side.GetProperty("depfile").GetProperty("headers")
                .EnumerateArray().Select(value => Path.GetFullPath(
                    value.GetProperty("path").GetString()!)).ToHashSet(StringComparer.OrdinalIgnoreCase);
            var soc = modules.Single(item => item.Definition.Kind == "SOC");
            using var metadata = JsonDocument.Parse(File.ReadAllBytes(soc.MetadataPath));
            var socRoot = Path.GetDirectoryName(soc.MetadataPath)!;
            var chipRoot = Path.GetFullPath(Path.Combine(socRoot,
                metadata.RootElement.GetProperty("socSourceRoot").GetString()!));
            var socIncludeRoot = Path.GetFullPath(Path.Combine(socRoot,
                metadata.RootElement.GetProperty("socIncludeRoot").GetString()!));
            var compiler = side.GetProperty("compiler");
            var rsp = compiler.GetProperty("responseFile").GetString()!;
            var response = File.ReadAllText(rsp);
            string Quote(string value) => "\"" + value.Replace("\\", "\\\\")
                .Replace("\"", "\\\"") + "\"";
            var includeLines = response.Split('\n', StringSplitOptions.RemoveEmptyEntries)
                .Where(value => value.StartsWith("\"-I", StringComparison.Ordinal)).ToArray();
            var argv = compiler.GetProperty("argv").EnumerateArray()
                .Select(value => value.GetString()).ToArray();
            if (response != compiler.GetProperty("responseUtf8").GetString() ||
                argv.Length != 2 || argv[0] != compiler.GetProperty("path").GetString() ||
                argv[1] != "@" + rsp ||
                !response.EndsWith(Quote("-o") + "\n" + Quote(extract[3]!) + "\n", StringComparison.Ordinal) ||
                !chipRoot.Equals(Path.GetFullPath(Path.Combine(socRoot,
                    soc.Definition.SourceDir)), StringComparison.OrdinalIgnoreCase) ||
                !Directory.Exists(socIncludeRoot) || includeLines.Length != 4 ||
                includeLines[1] != Quote("-I" + chipRoot.Replace('\\', '/')) ||
                includeLines[2] != Quote("-I" + socIncludeRoot.Replace('\\', '/')))
                throw Bad("native record array compiler/response/private include provenance differs");
            if (!headers.Contains(spec.Header) ||
                headers.Any(value => value.Replace('\\', '/').EndsWith(
                    "/generated/typed/product_profile.h", StringComparison.OrdinalIgnoreCase)))
                throw Bad("native record array selected header closure differs");
            result.Add(new(spec, rows.AsReadOnly(), count, 32, little, path));
        }
        return result.AsReadOnly();
    }

    private static TargetAbiRecordArraySpec ArraySpec(JsonElement item,
        string? moduleTarget, string? root, AbiSchema schema)
    {
        SourceKey Key(JsonElement key) => new(
            key.GetProperty("namespaceBindingId").GetUInt32(),
            key.GetProperty("recordId").GetUInt32());
        var list = item.GetProperty("listSourceFieldKey");
        var listKey = new SourceFieldKey(Key(list.GetProperty("sourceKey")),
            list.GetProperty("fieldId").GetUInt32());
        var elementKey = Key(item.GetProperty("elementSourceKey"));
        var declarations = schema.Headers.SelectMany(header => header.Declarations).ToArray();
        var element = declarations.Single(record => record.Key == elementKey);
        var field = declarations.Single(record => record.Key == listKey.Record)
            .SourceFields.Single(field => field.Id == listKey.FieldId);
        if (field.ValueKind != "LIST" || field.ElementRecordRef != elementKey ||
            element.Symbol != item.GetProperty("cType").GetString() ||
            element.SourceFields.Count != 8 || element.SourceFields.Where((value, index) =>
                value.Id != (uint)index + 1 || value.CType != "uint32_t").Any())
            throw Bad("native record array differs from selected schema");
        var fields = element.SourceFields.Select(value => new TargetAbiRecordArrayField(
            value.Id, value.Name, value.CType)).ToArray();
        var header = item.GetProperty("header").GetString()!;
        return new(item.GetProperty("arrayId").GetUInt32(),
            moduleTarget ?? item.GetProperty("moduleTarget").GetString()!,
            item.GetProperty("name").GetString()!, item.GetProperty("bindingId").GetUInt32(),
            item.GetProperty("stableName").GetString()!, listKey, elementKey,
            element.Symbol, root is null ? Path.GetFullPath(header) :
                Path.GetFullPath(Path.Combine(root, header)),
            item.GetProperty("initializerMacro").GetString()!,
            item.GetProperty("countMacro").GetString()!, Array.AsReadOnly(fields));
    }

    private static void CheckArraySpec(JsonElement item, TargetAbiRecordArraySpec expected,
        AbiSchema schema)
    {
        var actual = ArraySpec(item, null, null, schema);
        if ((actual with { Fields = expected.Fields }) != expected ||
            !item.GetProperty("fields").EnumerateArray().Select(field =>
                new TargetAbiRecordArrayField(field.GetProperty("fieldId").GetUInt32(),
                    field.GetProperty("name").GetString()!, field.GetProperty("cType").GetString()!))
                .SequenceEqual(expected.Fields))
            throw Bad("native record array descriptor differs from selected inventory/schema");
    }

    private static void AddRows(JsonElement array, IReadOnlySet<string> enabled,
        JsonElement profile, IDictionary<uint, TargetAbiDefinition> result,
        string moduleTarget, string sourceRoot)
    {
        foreach (var row in array.EnumerateArray())
        {
            if (!Selected(row, enabled, profile)) continue;
            var id = row.GetProperty("id").GetUInt32();
            var definition = Definition(row, moduleTarget, sourceRoot);
            if (!result.TryAdd(id, definition))
                throw Bad($"duplicate selected TargetAbi ID {id}");
        }
    }

    private static bool Selected(JsonElement row, IReadOnlySet<string> enabled,
        JsonElement profile)
    {
        if (row.TryGetProperty("enabledIfProfileArray", out var arrayName))
        {
            if (!profile.TryGetProperty(arrayName.GetString()!, out var array) ||
                array.ValueKind != JsonValueKind.Array)
                throw Bad("TargetAbi selected profile array is missing");
            if (array.GetArrayLength() == 0) return false;
        }
        if (row.TryGetProperty("enabledIfProfilePositive", out var positivePath))
        {
            if (ProfileNumber(profile, positivePath.GetString()!) == 0)
                return false;
        }
        if (row.TryGetProperty("enabledIfProfileAnyPositive", out var anyPaths) &&
            !anyPaths.EnumerateArray().Any(path =>
                ProfileNumber(profile, path.GetString()!) > 0))
            return false;
        if (row.TryGetProperty("enabledIf", out var required) &&
            required.EnumerateArray().Any(value =>
                !enabled.Contains(value.GetString()!))) return false;
        if (row.TryGetProperty("disabledIf", out var forbidden) &&
            forbidden.EnumerateArray().Any(value =>
                enabled.Contains(value.GetString()!))) return false;
        return true;
    }

    private static ulong ProfileNumber(JsonElement profile, string path)
    {
        var current = profile;
        foreach (var part in path.Split('.'))
        {
            if (current.ValueKind != JsonValueKind.Object ||
                !current.TryGetProperty(part, out var child))
                throw Bad("TargetAbi positive profile path is missing");
            current = child;
        }
        if (current.ValueKind != JsonValueKind.Number ||
            !current.TryGetUInt64(out var value))
            throw Bad("TargetAbi positive profile path is not u64");
        return value;
    }

    private static TargetAbiDefinition Definition(JsonElement row,
        string? fallbackModuleTarget = null, string? sourceRoot = null)
    {
        var kind = row.GetProperty("kind").GetString() switch
        {
            "TYPE" => (ushort)1, "FIELD" => (ushort)2,
            "POOL" => (ushort)3, "CONSTANT" => (ushort)4,
            _ => throw Bad("unknown TargetAbi row kind")
        };
        string? Optional(string name) => row.TryGetProperty(name, out var value) &&
            value.ValueKind == JsonValueKind.String ? value.GetString() : null;
        TargetAbiScalarSpec? scalar = null;
        if (row.TryGetProperty("nativeScalarRef", out var native))
        {
            if (kind != 4 || !row.TryGetProperty("sourceFieldKey", out var field))
                throw Bad("native scalar must be a typed CONSTANT row");
            var sourceKey = field.GetProperty("sourceKey");
            scalar = new(row.TryGetProperty("moduleTarget", out var module) ?
                    module.GetString()! : fallbackModuleTarget ??
                    throw Bad("native scalar owner missing"),
                row.GetProperty("stableName").GetString()!,
                row.TryGetProperty("bindingId", out var binding) &&
                    binding.ValueKind == JsonValueKind.Number ?
                    binding.GetUInt32() : null,
                new SourceFieldKey(new SourceKey(
                    sourceKey.GetProperty("namespaceBindingId").GetUInt32(),
                    sourceKey.GetProperty("recordId").GetUInt32()),
                    field.GetProperty("fieldId").GetUInt32()),
                sourceRoot is null ? native.GetProperty("header").GetString()! :
                    Path.GetFullPath(Path.Combine(sourceRoot,
                        native.GetProperty("header").GetString()!)),
                native.GetProperty("macro").GetString()!,
                native.GetProperty("cType").GetString()!,
                native.GetProperty("wordPart").GetString()!);
        }
        return new(row.GetProperty("id").GetUInt32(), kind,
            row.GetProperty("parentId").GetUInt32(),
            row.GetProperty("name").GetString()!, Optional("placement"),
            Optional("countFormula"), Optional("profileFieldPath"),
            Optional("chargeMode"), Optional("budgetGroupId"),
            row.TryGetProperty("detailIds", out var details) ?
                string.Join(",", details.EnumerateArray().Select(item =>
                    item.GetUInt32()).Order()) : "", scalar);
    }

    private static void CheckRows(JsonElement rows,
        IReadOnlyDictionary<uint, TargetAbiDefinition> definitions,
        string label)
    {
        var items = rows.EnumerateArray().Select(row => Definition(row)).ToArray();
        if (items.Length != definitions.Count ||
            items.GroupBy(item => item.Id).Any(group => group.Count() != 1) ||
            items.Any(item => !definitions.TryGetValue(item.Id,
                out var expected) || expected != item))
            throw Bad($"{label} rows differ from selected registry/inventories");
    }

    private static JsonDocument ReadJson(string path)
    {
        var doc = JsonDocument.Parse(File.ReadAllBytes(path));
        if (doc.RootElement.ValueKind != JsonValueKind.Object ||
            doc.RootElement.GetProperty("formatVersion").GetInt32() != 1)
        {
            doc.Dispose();
            throw Bad($"invalid selected TargetAbi JSON {path}");
        }
        return doc;
    }

    private static void CheckFile(JsonElement entry, string path)
    {
        CheckPath(entry.GetProperty("path").GetString(), path);
        CheckIdentity(entry, "identity", path);
    }

    private static void CheckIdentity(JsonElement entry, string property,
        string path)
    {
        var expected = entry.GetProperty(property).GetString();
        if (!FileSha256Equals(expected, path))
            throw Bad($"selected input changed after target probe: {path}");
    }

    internal static bool FileSha256Equals(string? expected, string path) =>
        string.Equals(expected,
            Convert.ToHexStringLower(SHA256.HashData(File.ReadAllBytes(path))),
            StringComparison.Ordinal);

    private static void CheckPath(string? observed, string expected)
    {
        if (observed is null || !Path.GetFullPath(observed).Equals(
            Path.GetFullPath(expected), StringComparison.OrdinalIgnoreCase))
            throw Bad($"target probe path differs: {expected}");
    }

    private static string ResolveTool(string value)
    {
        if (Path.IsPathRooted(value) && File.Exists(value))
            return Path.GetFullPath(value);
        foreach (var directory in (Environment.GetEnvironmentVariable("PATH") ?? "")
                     .Split(Path.PathSeparator, StringSplitOptions.RemoveEmptyEntries))
        {
            var candidate = Path.Combine(directory, value);
            if (File.Exists(candidate)) return Path.GetFullPath(candidate);
            if (OperatingSystem.IsWindows() && Path.GetExtension(candidate).Length == 0 &&
                File.Exists(candidate + ".exe"))
                return Path.GetFullPath(candidate + ".exe");
        }
        throw Bad($"selected target tool is missing: {value}");
    }

    private static InvalidDataException Bad(string detail) =>
        new($"OSCFG_BUDGET: TargetAbi {detail}");
}
