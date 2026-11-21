using System.Security.Cryptography;
using System.Text.Json;
using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig.Compiler;

internal static class ManifestWriter
{
    internal static byte[] Emit(ConfigPreflightResult inputs,
        SelectedTargetFacts selected, NormalizedGraph graph,
        IdentityHistory identity, CanonicalImage image,
        ProductProfileCompiler.Compiled profile,
        string configuration)
    {
        using var output = new MemoryStream();
        using (var writer = new Utf8JsonWriter(output))
        {
            writer.WriteStartObject();
            writer.WriteNumber("formatVersion", 1);
            IdentityAllocator.WriteFields(writer, identity);
            writer.WritePropertyName("schema");
            writer.WriteStartObject();
            writer.WriteNumber("major", inputs.Schema.Major);
            writer.WriteNumber("minor", inputs.Schema.Minor);
            writer.WriteEndObject();
            writer.WritePropertyName("provenance");
            WriteProvenance(writer, selected.Target.Provenance);
            writer.WriteString("boardRevisionEvidence", "unobserved");
            writer.WriteNull("boardRevisionConstraint");
            writer.WriteNumber("siliconPlatformId",
                selected.Target.SiliconPlatformId);
            writer.WriteString("configuration", configuration);
            writer.WriteString("targetAbiLayoutId",
                Convert.ToHexStringLower(SHA256.HashData(
                    File.ReadAllBytes(inputs.TargetAbi.LayoutFilePath))));
            writer.WritePropertyName("packages");
            writer.WriteStartArray();
            foreach (var module in inputs.Modules.Modules.OrderBy(item =>
                         item.Definition.Target, StringComparer.Ordinal))
            {
                writer.WriteStartObject();
                writer.WriteString("target", module.Definition.Target);
                writer.WriteString("version", module.Definition.Version);
                writer.WriteString("metadata", module.MetadataPath);
                writer.WriteEndObject();
            }
            writer.WriteEndArray();
            writer.WritePropertyName("compiledBindings");
            writer.WriteStartArray();
            var coreTemplates = CoreBindingTemplates.FromSchema(inputs.Schema)
                .ToDictionary(item => item.BindingId);
            var sourceRecords = selected.SelectedPackageHost is { } package ?
                package.SourceSliceRecords(inputs.Schema) :
                SourceSliceBuilder.CoreRecords(inputs.Schema);
            foreach (var binding in selected.Target.CompiledBindings.OrderBy(
                         item => item.BindingId))
            {
                var slice = coreTemplates.TryGetValue(binding.BindingId,
                    out var core) ? core.Slice : SourceSliceBuilder.Build(
                    inputs.Schema, binding.BindingId, binding.SchemaMajor,
                    binding.SchemaMinor, binding.InputRoots, sourceRecords);
                writer.WriteStartObject();
                writer.WriteNumber("bindingId", binding.BindingId);
                writer.WriteNumber("schemaMajor", binding.SchemaMajor);
                writer.WriteNumber("schemaMinor", binding.SchemaMinor);
                writer.WriteNumber("familyId", binding.FamilyId);
                writer.WriteNumber("bindingRole", binding.BindingRole);
                writer.WriteNumber("optionKind", binding.OptionKind);
                writer.WriteString("moduleTarget", binding.ModuleTarget);
                writer.WriteString("moduleVersion", binding.ModuleVersion);
                writer.WriteString("nativeTarget", binding.NativeTarget);
                writer.WritePropertyName("inputRoots");
                writer.WriteStartArray();
                foreach (var key in binding.InputRoots.OrderBy(item =>
                             item.NamespaceBindingId).ThenBy(item =>
                             item.RecordId))
                {
                    writer.WriteStartObject();
                    writer.WriteNumber("namespaceBindingId",
                        key.NamespaceBindingId);
                    writer.WriteNumber("recordId", key.RecordId);
                    writer.WriteEndObject();
                }
                writer.WriteEndArray();
                writer.WritePropertyName("sourceSliceRecords");
                writer.WriteStartArray();
                foreach (var record in slice.Records.OrderBy(item =>
                             item.SliceRecordId))
                {
                    writer.WriteStartObject();
                    writer.WriteNumber("sliceRecordId",
                        record.SliceRecordId);
                    writer.WriteNumber("namespaceBindingId",
                        record.Key.NamespaceBindingId);
                    writer.WriteNumber("sourceRecordId",
                        record.Key.RecordId);
                    writer.WriteEndObject();
                }
                writer.WriteEndArray();
                writer.WriteEndObject();
            }
            writer.WriteEndArray();
            writer.WritePropertyName("capacity");
            writer.WriteStartObject();
            writer.WriteNumber("internalCriticalBudgetBytes",
                selected.Target.Budgets.InternalCriticalBytes);
            writer.WriteNumber("knownInternalBytes",
                profile.PeakInternalBytes);
            writer.WriteBoolean("unresolvedFinalGate",
                profile.HasUnresolvedFinalGate);
            writer.WriteNumber("canonicalBytes", image.Bytes.Length);
            WritePoolFieldMap(writer, inputs, selected, profile);
            writer.WritePropertyName("poolLedger");
            writer.WriteStartArray();
            foreach (var pool in profile.Pools)
            {
                writer.WriteStartObject();
                writer.WriteString("id", pool.Id);
                if (pool.Count is ulong count)
                    writer.WriteString("count", count.ToString());
                else writer.WriteNull("count");
                writer.WriteString("stride", pool.Stride.ToString());
                writer.WriteString("alignment", pool.Alignment.ToString());
                writer.WriteString("placement", pool.Placement);
                if (pool.PhysicalBytes is ulong physical)
                    writer.WriteString("physicalBytes", physical.ToString());
                else writer.WriteNull("physicalBytes");
                if (pool.ChargedBytes is ulong charged)
                    writer.WriteString("chargedBytes", charged.ToString());
                else writer.WriteNull("chargedBytes");
                writer.WriteString("chargeMode", pool.ChargeMode);
                writer.WriteString("budgetGroupId", pool.BudgetGroupId);
                writer.WriteBoolean("unresolvedFinalGate",
                    pool.UnresolvedFinalGate);
                writer.WriteEndObject();
            }
            writer.WriteEndArray();
            writer.WriteEndObject();
            writer.WriteEndObject();
        }
        return output.ToArray();
    }

    internal static void WriteProvenance(Utf8JsonWriter writer,
        CapabilityProvenance value)
    {
        writer.WriteStartObject();
        writer.WriteString("bindingSetVersion", value.BindingSetVersion);
        writer.WriteString("factsRevision", value.FactsRevision);
        writer.WriteString("boardConstraintsRevision",
            value.BoardConstraintsRevision);
        writer.WriteEndObject();
    }

    private static void WritePoolFieldMap(Utf8JsonWriter writer,
        ConfigPreflightResult inputs, SelectedTargetFacts selected,
        ProductProfileCompiler.Compiled profile)
    {
        writer.WritePropertyName("fieldMap");
        writer.WriteStartArray();
        var pool = ProductMemoryProfile.Read(inputs.Profile, selected.Memory.Compiled,
            selected.Memory.HasSelectedDmaRoute);
        if (pool is not null)
        {
            var catalog = inputs.Schema.ProfileCapacityCatalog
                .Where(record => record.IsPlatformMetadata).ToArray();
            if (catalog.Length != 2)
                throw new InvalidDataException("OSCFG_SCHEMA_VERSION: missing platform capacity metadata");
            foreach (var record in catalog)
            foreach (var field in record.Fields.Where(field => field.ProfilePath is not null))
            {
                var path = field.ProfilePath!;
                if (!path.Contains("[j]", StringComparison.Ordinal))
                    Write(field, path, null, null, null, null);
                else
                {
                    for (var runtimeIndex = 0; runtimeIndex < pool.Classes.Count; runtimeIndex++)
                    {
                        var item = pool.Classes[runtimeIndex];
                        var sourcePath = path.Replace("[j]", $"[{item.SourceIndex}]", StringComparison.Ordinal);
                        Write(field, sourcePath, item.SourceIndex, runtimeIndex, null, null);
                        if (field.ValueKind == "LIST")
                            for (var runtimePathIndex = 0; runtimePathIndex < item.PermittedPathIds.Count; runtimePathIndex++)
                                Write(field, sourcePath + $"[{item.PathSourceIndices[runtimePathIndex]}]",
                                    item.SourceIndex, runtimeIndex,
                                    item.PathSourceIndices[runtimePathIndex], runtimePathIndex);
                    }
                }
            }
        }
        var catalogPools = inputs.TargetAbi.Definitions.Values.Where(row =>
            row.Kind == 3 && row.ProfileFieldPath == "Catalog.CompiledModules")
            .ToArray();
        if (catalogPools.Length != 1 ||
            catalogPools[0].CountFormula != "OS_CFG_COMPILED_MODULES" ||
            profile.Pools.Count(row => row.Id == catalogPools[0].Name &&
                row.Count == profile.CompiledModules) != 1)
            throw new InvalidDataException(
                "OSCFG_SCHEMA_VERSION: Catalog.CompiledModules pool mapping differs");
        writer.WriteStartObject();
        writer.WriteString("profilePath", catalogPools[0].ProfileFieldPath);
        writer.WriteNull("sourceFieldKey");
        writer.WriteString("valueKind", "U32");
        writer.WriteString("emissionConstant", catalogPools[0].CountFormula);
        writer.WritePropertyName("owningPoolIds");
        writer.WriteStartArray();
        writer.WriteStringValue(catalogPools[0].Name);
        writer.WriteEndArray();
        writer.WriteEndObject();
        writer.WriteEndArray();

        void Write(ProfileCapacityFieldDefinition field, string path,
            int? sourceIndex, int? runtimeClassIndex, int? sourceElementIndex, int? runtimeElementIndex)
        {
            writer.WriteStartObject();
            writer.WriteString("profilePath", path);
            writer.WritePropertyName("sourceFieldKey");
            writer.WriteStartObject();
            writer.WritePropertyName("sourceKey");
            Key(field.Key.Record);
            writer.WriteNumber("fieldId", field.Key.FieldId);
            writer.WriteEndObject();
            writer.WriteString("valueKind", field.ValueKind);
            if (field.ElementRecordRef is SourceKey element)
            {
                writer.WritePropertyName("elementSourceKey");
                Key(element);
            }
            writer.WriteString("emissionConstant", field.EmissionConstant);
            writer.WritePropertyName("owningPoolIds");
            writer.WriteStartArray();
            foreach (var id in field.PoolIds) writer.WriteStringValue(id);
            writer.WriteEndArray();
            if (sourceIndex is int original) writer.WriteNumber("sourceIndex", original);
            if (runtimeClassIndex is int runtime) writer.WriteNumber("runtimeClassIndex", runtime);
            if (sourceElementIndex is int sourceElement) writer.WriteNumber("sourceElementIndex", sourceElement);
            if (runtimeElementIndex is int runtimeElement) writer.WriteNumber("runtimeElementIndex", runtimeElement);
            writer.WriteEndObject();
        }

        void Key(SourceKey key)
        {
            writer.WriteStartObject();
            writer.WriteNumber("namespaceBindingId", key.NamespaceBindingId);
            writer.WriteNumber("recordId", key.RecordId);
            writer.WriteEndObject();
        }
    }
}

internal static class CapabilityReferenceWriter
{
    internal static byte[] Emit(ConfigPreflightResult inputs,
        SelectedTargetFacts selected, ConfigContext context,
        NormalizedGraph graph)
    {
        using var output = new MemoryStream();
        using (var writer = new Utf8JsonWriter(output))
        {
            writer.WriteStartObject();
            writer.WriteNumber("formatVersion", 1);
            writer.WritePropertyName("target");
            writer.WriteStartObject();
            writer.WriteString("soc", selected.Target.Target.Soc);
            writer.WriteString("siliconProfile",
                selected.Target.Target.SiliconProfile);
            writer.WriteString("board", selected.Target.Target.Board);
            writer.WriteString("boardRevision",
                selected.Target.Target.BoardRevision);
            writer.WriteEndObject();
            writer.WritePropertyName("provenance");
            ManifestWriter.WriteProvenance(writer,
                selected.Target.Provenance);
            writer.WriteNumber("siliconPlatformId",
                selected.Target.SiliconPlatformId);
            writer.WriteString("boardRevisionEvidence", "unobserved");
            writer.WriteNull("boardRevisionConstraint");
            writer.WriteNumber("internalCriticalBytes",
                selected.Target.Budgets.InternalCriticalBytes);
            writer.WriteString("linkerScript",
                inputs.TargetAbi.LinkerScriptPath);
            writer.WritePropertyName("internalWindows");
            writer.WriteStartArray();
            foreach (var window in inputs.LinkerMemory.Where(item =>
                         item.Permissions.Contains('w')))
            {
                writer.WriteStartObject();
                writer.WriteString("name", window.Name);
                writer.WriteString("origin", window.Origin.ToString());
                writer.WriteString("length", window.Length.ToString());
                writer.WriteEndObject();
            }
            writer.WriteEndArray();
            writer.WritePropertyName("selectedDevices");
            writer.WriteStartArray();
            foreach (var device in graph.Root.Devices)
            {
                var facts = context.EffectiveDevices.Values.Single(item =>
                    item.Identity.StableName ==
                    graph.DeviceIds[device].StableName);
                writer.WriteStartObject();
                writer.WriteString("stableName",
                    facts.Identity.StableName);
                writer.WriteString("deviceId",
                    graph.DeviceIds[device].DeviceId.ToString());
                writer.WriteNumber("bindingId",
                    facts.Identity.BindingId);
                writer.WriteEndObject();
            }
            writer.WriteEndArray();
            writer.WritePropertyName("selectedSpiChipSelects");
            writer.WriteStartArray();
            foreach (var chipSelect in context.Target.SpiChipSelects.Values
                         .OrderBy(item => item.StableName, StringComparer.Ordinal))
            {
                writer.WriteStartObject();
                writer.WriteString("stableName", chipSelect.StableName);
                writer.WriteString("controllerStableName",
                    chipSelect.ControllerStableName);
                writer.WriteString("moduleTarget", chipSelect.ModuleTarget);
                writer.WriteString("moduleVersion", chipSelect.ModuleVersion);
                writer.WriteNumber("selector", chipSelect.Selector);
                writer.WriteNumber("kind", chipSelect.Kind);
                writer.WriteNumber("pinProviderResourceId",
                    chipSelect.PinProviderResourceId);
                writer.WriteNumber("pinId", chipSelect.PinId);
                writer.WriteNumber("activeLevel", chipSelect.ActiveLevel);
                writer.WriteNumber("modeMask", chipSelect.ModeMask);
                writer.WriteNumber("wordBits", chipSelect.WordBits);
                writer.WriteNumber("executionMask", chipSelect.ExecutionMask);
                writer.WriteNumber("maxRateHz", chipSelect.MaxRateHz);
                writer.WriteEndObject();
            }
            writer.WriteEndArray();
            writer.WriteEndObject();
        }
        return output.ToArray();
    }
}
