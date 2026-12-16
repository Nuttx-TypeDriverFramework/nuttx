using CSConfig.Hardware;

namespace CSConfig.NuttX;

internal sealed record FieldSchemaEntry(
    string Name,
    FieldSchemaKind Kind,
    CIntKind IntKind,
    StructSchema? NestedStruct,
    string? ElementCType,
    StructSchema? ArrayElementStruct,
    uint MaxCount,
    bool ArrayElementIsBool = false,
    string? CountField = null);

internal enum FieldSchemaKind
{
    Int,
    Bool,
    Str,
    Bytes,
    Struct,
    Array,
    RefNode,
    RefProvider,
    RefStorage,
    PtrOrNull
}

internal sealed class StructSchema
{
    public required string CTypeName { get; init; }
    public List<FieldSchemaEntry> Fields { get; } = [];
}

internal static class SchemaExtractor
{
    public static Dictionary<DriverRef, StructSchema?> BuildFirmwareDriverSchemas(IPlatform mainPlatform)
    {
        ArgumentNullException.ThrowIfNull(mainPlatform);
        var map = new Dictionary<DriverRef, StructSchema?>();
        foreach (var drv in mainPlatform.IncludedDrivers)
        {
            var values = mainPlatform.Devices.Where(d => d.Driver == drv).Select(d => d.HwConfig);
            map[drv] = MergeSchemas(values, drv.ConfigType.Name, schemaPrototype: drv.ConfigSchema);
        }
        return map;
    }

    public static Dictionary<FamilyRef, StructSchema?> BuildFirmwareFamilySchemas(IPlatform mainPlatform)
    {
        ArgumentNullException.ThrowIfNull(mainPlatform);
        var map = new Dictionary<FamilyRef, StructSchema?>();
        foreach (var fam in mainPlatform.IncludedFamilies)
        {
            var values = mainPlatform.Devices.Where(d => d.Family == fam).Select(d => d.FamilyConfig);
            map[fam] = MergeSchemas(values, fam.FamilyConfigType.Name, schemaPrototype: fam.ConfigSchema);
        }
        return map;
    }

    public static Dictionary<string, StructSchema?> BuildFirmwareProviderSchemas(IPlatform mainPlatform)
    {
        ArgumentNullException.ThrowIfNull(mainPlatform);
        var map = new Dictionary<string, StructSchema?>(StringComparer.Ordinal);
        foreach (var prov in mainPlatform.Providers)
        {
            var values = mainPlatform.Devices
                .SelectMany(d => d.Resources ?? [])
                .Where(r => r?.Provider is not null && string.Equals(r.Provider.Symbol, prov.Symbol, StringComparison.Ordinal))
                .Select(r => r.Config);
            map[prov.Symbol] = MergeSchemas(values, prov.ConfigType.Name, schemaPrototype: prov.ConfigSchema);
        }
        return map;
    }

    public static void ValidateDerivedConfigAgainstSchema(
        StructSchema? firmwareSchema,
        CValue? derivedValue,
        string expectedTypeName,
        SourceRef source,
        string subjectLabel,
        ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(source);
        ArgumentNullException.ThrowIfNull(ctx);

        if (derivedValue is null)
        {
            ctx.Error(source, "OSCFG_CONFIG_MISSING", $"{subjectLabel} must not be null.");
            return;
        }

        if (derivedValue is CNull)
        {
            if (firmwareSchema is not null)
            {
                ctx.Error(source, "OSCFG_CONFIG_MISSING",
                    $"{subjectLabel} is CNull, but firmware schema expects CStruct '{firmwareSchema.CTypeName}'.");
            }
            return;
        }

        if (derivedValue is not CStruct st)
        {
            ctx.Error(source, "OSCFG_CONFIG_MISSING",
                $"{subjectLabel} must be CStruct '{expectedTypeName}', got '{derivedValue.GetType().Name}'.");
            return;
        }

        if (firmwareSchema is null)
        {
            ctx.Error(source, "OSCFG_CONFIG_MISSING",
                $"{subjectLabel} provides CStruct '{st.Type?.Name ?? "<null>"}', but firmware has no decode schema for '{expectedTypeName}'.");
            return;
        }

        ValidateStructAgainstSchema(firmwareSchema, st, source, subjectLabel, ctx, checkTypeName: false);
    }

    public static StructSchema? MergeSchemas(
        IEnumerable<CValue> values,
        string? expectedTypeName = null,
        CValue? schemaPrototype = null)
    {
        StructSchema? merged = null;
        if (schemaPrototype is not null && schemaPrototype is not CNull)
        {
            if (schemaPrototype is not CStruct protoStruct)
                throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Expected CStruct or CNull for config schema prototype, got '{schemaPrototype.GetType().Name}'.");
            if (!CValueValidation.IsValidStructType(protoStruct.Type))
                throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Config schema prototype CStruct has invalid type name '{protoStruct.Type?.Name ?? "<null>"}'.");
            merged = BuildStructSchema(protoStruct, expectedTypeName ?? protoStruct.Type.Name, isPrototype: true);
        }
        return MergeSchemaValues(merged, values, expectedTypeName, isPrototype: false);
    }

    private static StructSchema? MergeSchemaValues(
        StructSchema? merged,
        IEnumerable<CValue> values,
        string? expectedTypeName,
        bool isPrototype)
    {
        foreach (var val in values)
        {
            if (val is null)
                throw new InvalidDataException("OSCFG_CONFIG_MISSING: Expected CStruct or CNull for config schema, got '<null>'.");
            if (val is CNull)
                continue;
            if (val is not CStruct st)
                throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Expected CStruct or CNull for config schema, got '{val.GetType().Name}'.");
            if (!CValueValidation.IsValidStructType(st.Type))
                throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Config schema CStruct has invalid type name '{st.Type?.Name ?? "<null>"}'.");

            string typeName = expectedTypeName ?? st.Type.Name;
            if (merged is null)
                merged = BuildStructSchema(st, typeName, isPrototype);
            else
                MergeIntoStructSchema(merged, st, isPrototype);
        }
        return merged;
    }

    private static bool IsUnsignedCountKind(CIntKind kind) =>
        kind is CIntKind.U8 or CIntKind.U16 or CIntKind.U32 or CIntKind.U64 or CIntKind.Size;

    private static bool TryGetUnsignedCountValue(CValue? value, out ulong count)
    {
        if (value is CInt ci)
        {
            count = ci.Value;
            return true;
        }
        if (value is CIdent cid && cid.NumericValue.HasValue)
        {
            count = cid.NumericValue.Value;
            return true;
        }
        count = 0UL;
        return false;
    }

    private static void ValidateStructCountFields(
        StructSchema schema,
        CStruct st,
        bool isPrototype,
        Action<string, string> reportError)
    {
        for (int i = 0; i < schema.Fields.Count; i++)
        {
            var field = schema.Fields[i];
            if (field.Kind != FieldSchemaKind.Array || field.CountField is null)
                continue;

            int countIdx = string.IsNullOrEmpty(field.CountField)
                ? -1
                : schema.Fields.FindIndex(f => string.Equals(f.Name, field.CountField, StringComparison.Ordinal));
            if (countIdx < 0 || countIdx >= ushort.MaxValue || countIdx == i)
            {
                reportError("OSCFG_CONFIG_MISSING",
                    $"Array field '{schema.CTypeName}.{field.Name}' declares invalid CountField '{field.CountField}'.");
                continue;
            }

            var countField = schema.Fields[countIdx];
            if (countField.Kind != FieldSchemaKind.Int || !IsUnsignedCountKind(countField.IntKind))
            {
                reportError("OSCFG_CONFIG_MISSING",
                    $"Array field '{schema.CTypeName}.{field.Name}' CountField '{field.CountField}' must be an unsigned integer scalar (got {countField.Kind}/{countField.IntKind}).");
                continue;
            }

            if (!isPrototype &&
                st.Fields is not null &&
                i < st.Fields.Count &&
                countIdx < st.Fields.Count &&
                st.Fields[i] is { Value: CArray { Items: not null } arr } &&
                st.Fields[countIdx] is { } countEntry)
            {
                if (!TryGetUnsignedCountValue(countEntry.Value, out ulong declared) ||
                    declared != (ulong)arr.Items.Count)
                {
                    reportError("OSCFG_VALUE_RANGE",
                        $"Array field '{schema.CTypeName}.{field.Name}' has {arr.Items.Count} item(s), but CountField '{field.CountField}' is '{countEntry.Value?.ToString() ?? "<null>"}'.");
                }
            }
        }
    }

    private static void ThrowSchemaError(string code, string message) =>
        throw new InvalidDataException($"{code}: {message}");

    private static void ValidateStructAgainstSchema(
        StructSchema expectedSchema,
        CStruct actualStruct,
        SourceRef source,
        string subjectLabel,
        ValidationContext ctx,
        bool checkTypeName = true)
    {
        if (checkTypeName &&
            (actualStruct.Type is null || !string.Equals(expectedSchema.CTypeName, actualStruct.Type.Name, StringComparison.Ordinal)))
        {
            ctx.Error(source, "OSCFG_CONFIG_MISSING",
                $"{subjectLabel} struct type mismatch: expected '{expectedSchema.CTypeName}', got '{actualStruct.Type?.Name ?? "<null>"}'.");
            return;
        }

        if (actualStruct.Fields is null)
        {
            ctx.Error(source, "OSCFG_CONFIG_MISSING",
                $"{subjectLabel} struct '{expectedSchema.CTypeName}' Fields must not be null.");
            return;
        }

        if (expectedSchema.Fields.Count != actualStruct.Fields.Count)
        {
            ctx.Error(source, "OSCFG_CONFIG_MISSING",
                $"{subjectLabel} struct '{expectedSchema.CTypeName}' field count mismatch: expected {expectedSchema.Fields.Count}, got {actualStruct.Fields.Count}.");
            return;
        }

        for (int i = 0; i < actualStruct.Fields.Count; i++)
        {
            var expected = expectedSchema.Fields[i];
            var actual = actualStruct.Fields[i];
            if (actual is null)
            {
                ctx.Error(source, "OSCFG_CONFIG_MISSING",
                    $"{subjectLabel} struct '{expectedSchema.CTypeName}' field[{i}] must not be null.");
                continue;
            }
            if (!string.Equals(expected.Name, actual.Name, StringComparison.Ordinal))
            {
                ctx.Error(source, "OSCFG_CONFIG_MISSING",
                    $"{subjectLabel} struct '{expectedSchema.CTypeName}' field[{i}] mismatch: expected '{expected.Name}', got '{actual.Name ?? "<null>"}'.");
                continue;
            }

            ValidateFieldAgainstSchema(expected, actual.Value, expectedSchema.CTypeName, source, subjectLabel, ctx);
        }

        ValidateStructCountFields(
            expectedSchema,
            actualStruct,
            isPrototype: false,
            (cat, msg) => ctx.Error(source, cat, $"{subjectLabel}: {msg}"));
    }

    private static void ValidateFieldAgainstSchema(
        FieldSchemaEntry expected,
        CValue? actualValue,
        string parentStructName,
        SourceRef source,
        string subjectLabel,
        ValidationContext ctx)
    {
        if (actualValue is null)
        {
            ctx.Error(source, "OSCFG_CONFIG_MISSING",
                $"{subjectLabel} field '{parentStructName}.{expected.Name}' must not be null.");
            return;
        }
        if (expected.Kind == FieldSchemaKind.PtrOrNull)
        {
            if (actualValue is not CNull)
            {
                ctx.Error(source, "OSCFG_CONFIG_MISSING",
                    $"{subjectLabel} field '{parentStructName}.{expected.Name}' cannot provide '{actualValue.GetType().Name}' where firmware schema only permits CNull.");
            }
            return;
        }

        if (actualValue is CNull)
        {
            if (expected.Kind is not (FieldSchemaKind.Struct or FieldSchemaKind.RefStorage or FieldSchemaKind.RefNode))
            {
                ctx.Error(source, "OSCFG_CONFIG_MISSING",
                    $"{subjectLabel} field '{parentStructName}.{expected.Name}' ({expected.Kind}) cannot be CNull.");
            }
            return;
        }

        FieldSchemaEntry actual;
        try
        {
            actual = BuildFieldSchema(expected.Name, actualValue, isPrototype: false);
        }
        catch (InvalidDataException ex)
        {
            string cat = ex.Message.Contains("OSCFG_VALUE_RANGE", StringComparison.Ordinal)
                ? "OSCFG_VALUE_RANGE"
                : "OSCFG_CONFIG_MISSING";
            ctx.Error(source, cat, $"{subjectLabel}: {HardwareDiagnostics.StripOscfgPrefix(ex.Message)}");
            return;
        }

        if (expected.Kind != actual.Kind)
        {
            ctx.Error(source, "OSCFG_CONFIG_MISSING",
                $"{subjectLabel} field '{parentStructName}.{expected.Name}' kind mismatch: expected {expected.Kind}, got {actual.Kind}.");
            return;
        }

        if (expected.Kind == FieldSchemaKind.Bytes && actualValue is CBytes bytesActual)
        {
            if ((uint)bytesActual.Data.Length > expected.MaxCount)
            {
                ctx.Error(source, "OSCFG_VALUE_RANGE",
                    $"{subjectLabel} bytes field '{parentStructName}.{expected.Name}' has {bytesActual.Data.Length} byte(s), exceeding firmware max_count ({expected.MaxCount}).");
            }
            return;
        }

        if (expected.Kind == FieldSchemaKind.Int && expected.IntKind != actual.IntKind)
        {
            ctx.Error(source, "OSCFG_CONFIG_MISSING",
                $"{subjectLabel} field '{parentStructName}.{expected.Name}' integer kind mismatch: expected {expected.IntKind}, got {actual.IntKind}.");
            return;
        }

        if (expected.Kind == FieldSchemaKind.Struct && expected.NestedStruct != null && actualValue is CStruct stNested)
        {
            ValidateStructAgainstSchema(expected.NestedStruct, stNested, source, subjectLabel, ctx);
            return;
        }

        if (expected.Kind == FieldSchemaKind.Array && actualValue is CArray arrActual)
        {
            if (!CValueValidation.IsValidArrayElementType(arrActual.Element))
            {
                ctx.Error(source, "OSCFG_CONFIG_MISSING",
                    $"{subjectLabel} array field '{parentStructName}.{expected.Name}' has null or unnamed element type.");
                return;
            }

            if (arrActual.Items is null)
            {
                ctx.Error(source, "OSCFG_CONFIG_MISSING",
                    $"{subjectLabel} array field '{parentStructName}.{expected.Name}' Items must not be null.");
                return;
            }

            if (!string.Equals(expected.ElementCType, arrActual.Element.Name, StringComparison.Ordinal))
            {
                ctx.Error(source, "OSCFG_CONFIG_MISSING",
                    $"{subjectLabel} array field '{parentStructName}.{expected.Name}' element type mismatch: expected '{expected.ElementCType}', got '{arrActual.Element.Name}'.");
            }

            if (!string.Equals(expected.CountField, arrActual.CountField, StringComparison.Ordinal))
            {
                ctx.Error(source, "OSCFG_CONFIG_MISSING",
                    $"{subjectLabel} array field '{parentStructName}.{expected.Name}' CountField mismatch: expected '{expected.CountField}', got '{arrActual.CountField}'.");
            }

            if ((uint)arrActual.Items.Count > expected.MaxCount)
            {
                ctx.Error(source, "OSCFG_CONFIG_MISSING",
                    $"{subjectLabel} array field '{parentStructName}.{expected.Name}' has {arrActual.Items.Count} item(s), exceeding firmware max_count ({expected.MaxCount}).");
            }

            if (expected.ArrayElementStruct != null)
            {
                foreach (var item in arrActual.Items)
                {
                    if (item is CStruct stItem)
                        ValidateStructAgainstSchema(expected.ArrayElementStruct, stItem, source, subjectLabel, ctx);
                    else
                        ctx.Error(source, "OSCFG_CONFIG_MISSING",
                            $"{subjectLabel} array field '{parentStructName}.{expected.Name}' element must be CStruct '{expected.ArrayElementStruct.CTypeName}', got '{item?.GetType().Name ?? "<null>"}'.");
                }
            }
            else if (actual.ArrayElementStruct != null)
            {
                ctx.Error(source, "OSCFG_CONFIG_MISSING",
                    $"{subjectLabel} array field '{parentStructName}.{expected.Name}' contains CStruct elements, but firmware schema expects scalar elements '{expected.ElementCType}'.");
            }
            else if (expected.ArrayElementIsBool != actual.ArrayElementIsBool ||
                     (!expected.ArrayElementIsBool && expected.IntKind != actual.IntKind))
            {
                ctx.Error(source, "OSCFG_CONFIG_MISSING",
                    $"{subjectLabel} array field '{parentStructName}.{expected.Name}' scalar element kind mismatch: expected {(expected.ArrayElementIsBool ? "Bool" : expected.IntKind.ToString())}, got {(actual.ArrayElementIsBool ? "Bool" : actual.IntKind.ToString())}.");
            }
        }
    }

    private static StructSchema BuildStructSchema(CStruct st, string typeName, bool isPrototype)
    {
        if (!CValueValidation.IsValidStructType(st.Type))
            throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Invalid C struct type name '{st.Type?.Name ?? "<null>"}'.");
        if (st.Fields is null)
            throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Struct '{st.Type.Name}' Fields must not be null.");

        var schema = new StructSchema { CTypeName = typeName };
        var seen = new HashSet<string>(StringComparer.Ordinal);
        for (int i = 0; i < st.Fields.Count; i++)
        {
            var field = st.Fields[i];
            if (field is null)
                throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Struct '{st.Type.Name}' field[{i}] must not be null.");
            if (!CValueValidation.IsValidIdentifier(field.Name))
                throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Invalid C field identifier '{field.Name ?? "<null>"}' in struct '{st.Type.Name}'.");
            if (!seen.Add(field.Name))
                throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Duplicate field '{field.Name}' in struct '{st.Type.Name}'.");

            schema.Fields.Add(BuildFieldSchema(field.Name, field.Value, isPrototype));
        }
        ValidateStructCountFields(schema, st, isPrototype, ThrowSchemaError);
        return schema;
    }

    private static void MergeIntoStructSchema(StructSchema target, CStruct st, bool isPrototype)
    {
        if (st.Fields is null)
            throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Struct '{target.CTypeName}' Fields must not be null.");

        if (target.Fields.Count != st.Fields.Count)
        {
            throw new InvalidDataException(
                $"OSCFG_CONFIG_MISSING: Struct '{target.CTypeName}' field count mismatch ({target.Fields.Count} vs {st.Fields.Count}).");
        }

        for (int i = 0; i < st.Fields.Count; i++)
        {
            var incoming = st.Fields[i];
            if (incoming is null)
                throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Struct '{target.CTypeName}' field[{i}] must not be null.");
            var existing = target.Fields[i];
            if (!string.Equals(existing.Name, incoming.Name, StringComparison.Ordinal))
            {
                throw new InvalidDataException(
                    $"OSCFG_CONFIG_MISSING: Struct '{target.CTypeName}' field[{i}] mismatch ('{existing.Name}' vs '{incoming.Name ?? "<null>"}').");
            }

            target.Fields[i] = MergeFieldSchema(existing, incoming.Value, target.CTypeName, isPrototype);
        }
        ValidateStructCountFields(target, st, isPrototype, ThrowSchemaError);
    }

    private static FieldSchemaEntry BuildFieldSchema(string name, CValue? value, bool isPrototype)
    {
        if (value is null)
            throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Field '{name}' must not be null.");

        switch (value)
        {
            case CInt i:
                return new FieldSchemaEntry(name, FieldSchemaKind.Int, CValueValidation.NormalizeIntKind(i.Kind), null, null, null, 0u);
            case CBool:
                return new FieldSchemaEntry(name, FieldSchemaKind.Bool, CIntKind.U8, null, null, null, 0u);
            case CStr:
                return new FieldSchemaEntry(name, FieldSchemaKind.Str, CIntKind.U32, null, null, null, 0u);
            case CBytes bytes:
                bytes.ValidateBounds($"field '{name}'");
                return new FieldSchemaEntry(name, FieldSchemaKind.Bytes, CIntKind.U8, null, null, null, bytes.ResolvedMaxBytes);
            case CIdent id:
                return id.NumericValue.HasValue
                    ? new FieldSchemaEntry(name, FieldSchemaKind.Int, CValueValidation.NormalizeIntKind(id.NumericKind), null, null, null, 0u)
                    : new FieldSchemaEntry(name, FieldSchemaKind.Str, CIntKind.U32, null, null, null, 0u);
            case CNull:
                return new FieldSchemaEntry(name, FieldSchemaKind.PtrOrNull, CIntKind.U32, null, null, null, 0u);
            case CRefNode:
                return new FieldSchemaEntry(name, FieldSchemaKind.RefNode, CIntKind.U32, null, null, null, 0u);
            case CRefProvider:
                return new FieldSchemaEntry(name, FieldSchemaKind.RefProvider, CIntKind.U32, null, null, null, 0u);
            case CRefStorage:
                return new FieldSchemaEntry(name, FieldSchemaKind.RefStorage, CIntKind.U32, null, null, null, 0u);
            case CStruct st:
                if (!CValueValidation.IsValidStructType(st.Type))
                    throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Field '{name}' has invalid C struct type name '{st.Type?.Name ?? "<null>"}'.");
                return new FieldSchemaEntry(name, FieldSchemaKind.Struct, CIntKind.U32, BuildStructSchema(st, st.Type.Name, isPrototype), null, null, 0u);
            case CArray arr:
                return BuildArrayFieldSchema(name, arr, isPrototype);
            default:
                throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Unsupported CValue subtype '{value.GetType().Name}'.");
        }
    }

    private static FieldSchemaEntry BuildArrayFieldSchema(string name, CArray arr, bool isPrototype)
    {
        if (!CValueValidation.IsValidArrayElementType(arr.Element))
            throw new InvalidDataException($"OSCFG_CONFIG_MISSING: CArray field '{name}' has null or unnamed element type.");
        if (arr.Items is null)
            throw new InvalidDataException($"OSCFG_CONFIG_MISSING: CArray field '{name}' Items must not be null.");

        if (arr.Items.Count == 0)
        {
            if (CValueValidation.TryInferScalarArrayElement(arr.Element.Name, out var inferredKind, out var inferredBool))
                return new FieldSchemaEntry(name, FieldSchemaKind.Array, inferredKind, null, arr.Element.Name, null, 0u, inferredBool, arr.CountField);
            throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Empty CArray for field '{name}' is forbidden.");
        }

        if (arr.Items.All(it => it is CStruct))
        {
            StructSchema? elemSchema = MergeSchemaValues(null, arr.Items, arr.Element.Name, isPrototype);
            return new FieldSchemaEntry(name, FieldSchemaKind.Array, CIntKind.U32, null, arr.Element.Name, elemSchema, checked((uint)arr.Items.Count), CountField: arr.CountField);
        }

        if (arr.Items.All(it => it is CBool))
            return new FieldSchemaEntry(name, FieldSchemaKind.Array, CIntKind.U8, null, arr.Element.Name, null, checked((uint)arr.Items.Count), ArrayElementIsBool: true, CountField: arr.CountField);

        CIntKind? scalarKind = null;
        foreach (var it in arr.Items)
        {
            CIntKind itemKind;
            if (it is CInt ci)
                itemKind = CValueValidation.NormalizeIntKind(ci.Kind);
            else if (it is CIdent cid && cid.NumericValue.HasValue)
                itemKind = CValueValidation.NormalizeIntKind(cid.NumericKind);
            else
                throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Unsupported or mixed element '{it?.GetType().Name ?? "<null>"}' in CArray field '{name}'.");

            if (scalarKind is null)
                scalarKind = itemKind;
            else if (scalarKind.Value != itemKind)
                throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Mixed scalar integer kinds ({scalarKind.Value} vs {itemKind}) in CArray field '{name}'.");
        }

        return new FieldSchemaEntry(name, FieldSchemaKind.Array, scalarKind!.Value, null, arr.Element.Name, null, checked((uint)arr.Items.Count), ArrayElementIsBool: false, CountField: arr.CountField);
    }

    private static FieldSchemaEntry MergeFieldSchema(FieldSchemaEntry existing, CValue? incoming, string parentStructName, bool isPrototype)
    {
        if (incoming is null)
            throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Field '{parentStructName}.{existing.Name}' must not be null.");

        if (existing.Kind == FieldSchemaKind.PtrOrNull)
        {
            if (incoming is CNull)
                return existing;
            if (incoming is CStruct or CRefStorage or CRefNode)
                return BuildFieldSchema(existing.Name, incoming, isPrototype);
            throw new InvalidDataException(
                $"OSCFG_CONFIG_MISSING: Field '{parentStructName}.{existing.Name}' cannot merge CNull with '{incoming.GetType().Name}'.");
        }

        if (incoming is CNull)
        {
            if (existing.Kind is FieldSchemaKind.Struct or FieldSchemaKind.RefStorage or FieldSchemaKind.RefNode)
                return existing;
            throw new InvalidDataException(
                $"OSCFG_CONFIG_MISSING: Field '{parentStructName}.{existing.Name}' ({existing.Kind}) cannot merge with CNull.");
        }

        var next = BuildFieldSchema(existing.Name, incoming, isPrototype);
        if (existing.Kind != next.Kind)
            throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Field '{parentStructName}.{existing.Name}' kind mismatch ({existing.Kind} vs {next.Kind}).");

        if (existing.Kind == FieldSchemaKind.Int && existing.IntKind != next.IntKind)
            throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Field '{parentStructName}.{existing.Name}' integer kind mismatch ({existing.IntKind} vs {next.IntKind}).");

        if (existing.Kind == FieldSchemaKind.Struct && existing.NestedStruct != null && incoming is CStruct stIncoming)
        {
            if (!string.Equals(existing.NestedStruct.CTypeName, stIncoming.Type?.Name, StringComparison.Ordinal))
            {
                throw new InvalidDataException(
                    $"OSCFG_CONFIG_MISSING: Field '{parentStructName}.{existing.Name}' struct type mismatch ('{existing.NestedStruct.CTypeName}' vs '{stIncoming.Type?.Name ?? "<null>"}').");
            }
            MergeIntoStructSchema(existing.NestedStruct, stIncoming, isPrototype);
            return existing;
        }

        if (existing.Kind == FieldSchemaKind.Bytes && incoming is CBytes bytesIncoming)
        {
            bytesIncoming.ValidateBounds($"field '{parentStructName}.{existing.Name}'");
            return existing with { MaxCount = Math.Max(existing.MaxCount, bytesIncoming.ResolvedMaxBytes) };
        }

        if (existing.Kind == FieldSchemaKind.Array && incoming is CArray arrIncoming)
        {
            if (!string.Equals(existing.ElementCType, arrIncoming.Element.Name, StringComparison.Ordinal))
            {
                throw new InvalidDataException(
                    $"OSCFG_CONFIG_MISSING: Field '{parentStructName}.{existing.Name}' array element type mismatch ('{existing.ElementCType}' vs '{arrIncoming.Element.Name}').");
            }

            if (!string.Equals(existing.CountField, arrIncoming.CountField, StringComparison.Ordinal))
            {
                throw new InvalidDataException(
                    $"OSCFG_CONFIG_MISSING: Field '{parentStructName}.{existing.Name}' array CountField mismatch ('{existing.CountField}' vs '{arrIncoming.CountField}').");
            }

            if (existing.ArrayElementStruct != null)
            {
                foreach (var item in arrIncoming.Items)
                {
                    if (item is not CStruct stItem)
                        throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Array '{parentStructName}.{existing.Name}' element mismatch.");
                    MergeIntoStructSchema(existing.ArrayElementStruct, stItem, isPrototype);
                }
            }
            else if (next.ArrayElementStruct != null)
            {
                throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Array '{parentStructName}.{existing.Name}' cannot merge scalar and struct elements.");
            }
            else if (existing.ArrayElementIsBool != next.ArrayElementIsBool ||
                     (!existing.ArrayElementIsBool && existing.IntKind != next.IntKind))
            {
                throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Array '{parentStructName}.{existing.Name}' scalar element kind mismatch.");
            }

            return existing with { MaxCount = Math.Max(existing.MaxCount, checked((uint)arrIncoming.Items.Count)) };
        }

        return existing;
    }
}
