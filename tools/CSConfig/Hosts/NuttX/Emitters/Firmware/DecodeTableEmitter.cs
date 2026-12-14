using System.Globalization;
using System.Text;
using CSConfig.Codegen;
using CSConfig.Hardware;

namespace CSConfig.NuttX;

internal sealed record DecodeTableRefs(
    IReadOnlyDictionary<DriverRef, (string Symbol, string CountExpr)> DriverTableRefs,
    IReadOnlyDictionary<FamilyRef, (string Symbol, string CountExpr)> FamilyTableRefs,
    IReadOnlyDictionary<string, (string Symbol, string CountExpr)> ProviderTableRefs);

internal static class DecodeTableEmitter
{
    public static DecodeTableRefs Emit(CSourceWriter w, FirmwareEmitContext ctx)
    {
        w.Line("/* File-local array length helper (#undef'd at EOF after Section 10). */");
        w.Line("#define OS_ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))");
        w.Line();
        w.SectionBanner(3, "DTB Decode Tables");
        EmitMacros(w);

        var emittedTables = new Dictionary<string, string>(StringComparer.Ordinal);
        var usedTableSymbols = new HashSet<string>(StringComparer.Ordinal);

        string EmitSchemaTable(StructSchema schema, string preferredSymbol)
        {
            if (schema.Fields.Count == 0)
                return "NULL";

            string key = BuildSchemaKey(schema);
            if (emittedTables.TryGetValue(key, out string? existingSym))
                return existingSym;

            var childTableByField = new Dictionary<string, string>(StringComparer.Ordinal);
            foreach (var field in schema.Fields)
            {
                if (field.Kind == FieldSchemaKind.Struct && field.NestedStruct is { Fields.Count: > 0 } nested)
                {
                    string nestedSym = $"g_os_fields_type_{AliasCollector.SanitizeSymbolFragment(nested.CTypeName)}";
                    childTableByField[field.Name] = EmitSchemaTable(nested, nestedSym);
                }
                else if (field.Kind == FieldSchemaKind.Array && field.ArrayElementStruct is { Fields.Count: > 0 } elemNested)
                {
                    string elemSym = $"g_os_fields_type_{AliasCollector.SanitizeSymbolFragment(elemNested.CTypeName)}";
                    childTableByField[field.Name] = EmitSchemaTable(elemNested, elemSym);
                }
            }

            string tableSym = AllocateUniqueSymbol(preferredSymbol, usedTableSymbols);
            emittedTables[key] = tableSym;

            var indexByName = new Dictionary<string, int>(schema.Fields.Count, StringComparer.Ordinal);
            for (int i = 0; i < schema.Fields.Count; i++)
                indexByName[schema.Fields[i].Name] = i;

            w.Line($"static const os_dtb_field_desc {tableSym}[] =");
            w.Line("{");
            w.PushIndent();
            for (int i = 0; i < schema.Fields.Count; i++)
            {
                string suffix = i + 1 < schema.Fields.Count ? "," : string.Empty;
                EmitFieldEntry(w, schema.CTypeName, schema.Fields[i], childTableByField, indexByName, suffix);
            }
            w.PopIndent();
            w.Line("};");
            w.Line();
            return tableSym;
        }

        var driverTableRefs = new Dictionary<DriverRef, (string Symbol, string CountExpr)>();
        foreach (var drv in ctx.SortedDrivers)
        {
            if (ctx.DriverSchemas.TryGetValue(drv, out var schema) && schema is { Fields.Count: > 0 })
            {
                string sym = EmitSchemaTable(schema, $"g_os_fields_drv_{AliasCollector.SanitizeSymbolFragment(drv.Symbol)}");
                driverTableRefs[drv] = (sym, $"(uint16_t)OS_ARRAY_LEN({sym})");
            }
            else
            {
                driverTableRefs[drv] = ("NULL", "0u");
            }
        }

        var familyTableRefs = new Dictionary<FamilyRef, (string Symbol, string CountExpr)>();
        foreach (var fam in ctx.OrderedFamilies)
        {
            if (ctx.FamilySchemas.TryGetValue(fam, out var schema) && schema is { Fields.Count: > 0 })
            {
                string sym = EmitSchemaTable(schema, $"g_os_fields_fam_{AliasCollector.SanitizeSymbolFragment(fam.Name)}");
                familyTableRefs[fam] = (sym, $"(uint16_t)OS_ARRAY_LEN({sym})");
            }
            else
            {
                familyTableRefs[fam] = ("NULL", "0u");
            }
        }

        var providerTableRefs = new Dictionary<string, (string Symbol, string CountExpr)>(StringComparer.Ordinal);
        foreach (var prov in ctx.SortedProviders)
        {
            if (ctx.ProviderSchemas.TryGetValue(prov.Symbol, out var schema) && schema is { Fields.Count: > 0 })
            {
                string sym = EmitSchemaTable(schema, $"g_os_fields_prov_{AliasCollector.SanitizeSymbolFragment(prov.Symbol)}");
                providerTableRefs[prov.Symbol] = (sym, $"(uint16_t)OS_ARRAY_LEN({sym})");
            }
            else
            {
                providerTableRefs[prov.Symbol] = ("NULL", "0u");
            }
        }

        EmitUndefs(w);
        return new DecodeTableRefs(driverTableRefs, familyTableRefs, providerTableRefs);
    }

    private static void EmitFieldEntry(
        CSourceWriter w,
        string parentType,
        FieldSchemaEntry field,
        Dictionary<string, string> childTableByField,
        Dictionary<string, int> indexByName,
        string suffix)
    {
        string fieldName = field.Name;
        switch (field.Kind)
        {
            case FieldSchemaKind.Int:
                w.WriteMacroCallWrapped("OS_FIELD", [parentType, fieldName, MapIntKindTag(field.IntKind)], suffix);
                return;

            case FieldSchemaKind.Bool:
                w.WriteMacroCallWrapped("OS_FIELD", [parentType, fieldName, "BOOL"], suffix);
                return;

            case FieldSchemaKind.Str:
                w.WriteMacroCallWrapped("OS_FIELD", [parentType, fieldName, "STR"], suffix);
                return;

            case FieldSchemaKind.RefNode:
                w.WriteMacroCallWrapped("OS_FIELD", [parentType, fieldName, "REF_NODE"], suffix);
                return;

            case FieldSchemaKind.RefProvider:
                w.WriteMacroCallWrapped("OS_FIELD", [parentType, fieldName, "REF_PROVIDER"], suffix);
                return;

            case FieldSchemaKind.RefStorage:
                w.WriteMacroCallWrapped("OS_FIELD", [parentType, fieldName, "REF_STORAGE"], suffix);
                return;

            case FieldSchemaKind.PtrOrNull:
                w.WriteMacroCallWrapped("OS_FIELD", [parentType, fieldName, "PTR_OR_NULL"], suffix);
                return;

            case FieldSchemaKind.Bytes:
                w.WriteMacroCallWrapped(
                    "OS_FIELD_BYTES",
                    [parentType, fieldName, string.Create(CultureInfo.InvariantCulture, $"{field.MaxCount}u")],
                    suffix);
                return;

            case FieldSchemaKind.Struct:
            {
                string nestedType = field.NestedStruct!.CTypeName;
                if (childTableByField.TryGetValue(fieldName, out string? subSym))
                {
                    w.WriteMacroCallWrapped("OS_FIELD_STRUCT", [parentType, fieldName, nestedType, subSym], suffix);
                }
                else
                {
                    w.Line($"OS_FIELD_RAW({parentType}, {fieldName},");
                    w.Line($"             _Generic(((({parentType} *)0)->{fieldName}),");
                    w.Line($"                      {nestedType}: OS_DTB_FIELD_STRUCT,");
                    w.Line($"                      const {nestedType} *: OS_DTB_FIELD_PTR_OR_NULL,");
                    w.Line($"                      {nestedType} *: OS_DTB_FIELD_PTR_OR_NULL),");
                    w.Line($"             NULL, 0u, (uint16_t)sizeof({nestedType}), 0u, 0u){suffix}");
                }
                return;
            }

            case FieldSchemaKind.Array:
            {
                string maxCountExpr = string.Create(CultureInfo.InvariantCulture, $"{field.MaxCount}u");
                uint countIdxPlus1 = 0u;
                if (field.CountField is not null)
                {
                    if (!indexByName.TryGetValue(field.CountField, out int countIdx) || countIdx < 0 || countIdx >= ushort.MaxValue)
                        throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Array field '{parentType}.{fieldName}' references invalid CountField '{field.CountField}'.");
                    countIdxPlus1 = checked((uint)(countIdx + 1));
                }
                string countIdxExpr = string.Create(CultureInfo.InvariantCulture, $"{countIdxPlus1}u");
                if (field.ArrayElementStruct is not null)
                {
                    string elemType = field.ElementCType ?? field.ArrayElementStruct.CTypeName;
                    if (childTableByField.TryGetValue(fieldName, out string? arrSym))
                    {
                        w.WriteMacroCallWrapped("OS_FIELD_ARRAY", [parentType, fieldName, elemType, arrSym, maxCountExpr, countIdxExpr], suffix);
                    }
                    else
                    {
                        w.Line($"OS_FIELD_RAW({parentType}, {fieldName},");
                        w.Line($"             _Generic(((({parentType} *)0)->{fieldName}),");
                        w.Line($"                      const {elemType} *: OS_DTB_FIELD_ARRAY,");
                        w.Line($"                      {elemType} *: OS_DTB_FIELD_ARRAY),");
                        w.Line($"             NULL, 0u, (uint16_t)sizeof({elemType}), {maxCountExpr}, {countIdxExpr}){suffix}");
                    }
                }
                else
                {
                    (string cElemType, string tag) = MapScalarArrayElement(field.IntKind, field.ArrayElementIsBool);
                    w.WriteMacroCallWrapped("OS_FIELD_SARRAY", [parentType, fieldName, cElemType, tag, maxCountExpr, countIdxExpr], suffix);
                }
                return;
            }

            default:
                throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Unsupported FieldSchemaKind '{field.Kind}'.");
        }
    }

    private static void EmitMacros(CSourceWriter w)
    {
        w.Line("#define OS_FCHK(cond)         (0u * (unsigned)sizeof(char[(cond) ? 1 : -1]))");
        w.Line("#define OS_NOT_FP_OR_BOOL(x)  _Generic((x), float: 0, double: 0, long double: 0, bool: 0, default: 1)");
        w.Line();
        w.Line("#define OS_FK_U8(x)           _Generic((x), uint8_t: OS_DTB_FIELD_U8)");
        w.Line("#define OS_FK_I8(x)           _Generic((x), int8_t: OS_DTB_FIELD_I8)");
        w.Line("#define OS_FK_U16(x)          _Generic((x), uint16_t: OS_DTB_FIELD_U16)");
        w.Line("#define OS_FK_I16(x)          _Generic((x), int16_t: OS_DTB_FIELD_I16)");
        w.Line("#define OS_FK_U32(x)          ((os_dtb_field_kind)(OS_DTB_FIELD_U32 + OS_FCHK( \\");
        w.Line("  _Generic((x), bool: 0, default: 1) && sizeof((x) ^ (x)) > 0u && \\");
        w.Line("  (sizeof(x) == 1u || sizeof(x) == 2u || sizeof(x) == 4u))))");
        w.Line("#define OS_FK_I32(x)          ((os_dtb_field_kind)(OS_DTB_FIELD_I32 + OS_FCHK( \\");
        w.Line("  _Generic((x), bool: 0, default: 1) && sizeof((x) ^ (x)) > 0u && \\");
        w.Line("  (sizeof(x) == 1u || sizeof(x) == 2u || sizeof(x) == 4u))))");
        w.Line("#define OS_FK_U64(x)          _Generic((x), uint64_t: OS_DTB_FIELD_U64)");
        w.Line("#define OS_FK_I64(x)          _Generic((x), int64_t: OS_DTB_FIELD_I64)");
        w.Line("#define OS_FK_BOOL(x)         _Generic((x), bool: OS_DTB_FIELD_BOOL)");
        w.Line("#define OS_FK_SIZE(x)         _Generic((x), size_t: OS_DTB_FIELD_SIZE)");
        w.Line("#define OS_FK_UINTPTR(x)      ((os_dtb_field_kind)(OS_DTB_FIELD_UINTPTR + OS_FCHK( \\");
        w.Line("  OS_NOT_FP_OR_BOOL(x) && sizeof(!(x)) > 0u && sizeof(x) == sizeof(uintptr_t))))");
        w.Line("#define OS_FK_STR(x)          _Generic((x), const char *: OS_DTB_FIELD_STR, \\");
        w.Line("  char *: OS_DTB_FIELD_STR)");
        w.Line("#define OS_FK_REF_NODE(x)     _Generic((x), const os_device_desc *: OS_DTB_FIELD_REF_NODE, \\");
        w.Line("  os_device_desc *: OS_DTB_FIELD_REF_NODE)");
        w.Line("#define OS_FK_REF_PROVIDER(x) _Generic((x), const os_provider *: OS_DTB_FIELD_REF_PROVIDER, \\");
        w.Line("  os_provider *: OS_DTB_FIELD_REF_PROVIDER)");
        w.Line("#define OS_FK_REF_STORAGE(x)  ((os_dtb_field_kind)(OS_DTB_FIELD_REF_STORAGE + OS_FCHK( \\");
        w.Line("  OS_NOT_FP_OR_BOOL(x) && sizeof(*(x)) > 0u && sizeof(x) == sizeof(const uint8_t *))))");
        w.Line("#define OS_FK_PTR_OR_NULL(x)  ((os_dtb_field_kind)(OS_DTB_FIELD_PTR_OR_NULL + OS_FCHK( \\");
        w.Line("  OS_NOT_FP_OR_BOOL(x) && sizeof(&*(x)) == sizeof(const uint8_t *) && \\");
        w.Line("  sizeof(x) == sizeof(const uint8_t *))))");
        w.Line();
        w.Line("#define OS_FIELD_RAW(T, f, k, sub, subc, esz, maxc, cidx1) \\");
        w.Line("  { \\");
        w.Line("    .name = #f, .kind = (k), \\");
        w.Line("    .offset = (uint16_t)(offsetof(T, f) + OS_FCHK(offsetof(T, f) <= UINT16_MAX)), \\");
        w.Line("    .size = (uint16_t)(sizeof(((T *)0)->f) + OS_FCHK(sizeof(((T *)0)->f) <= UINT16_MAX)), \\");
        w.Line("    .subfields = (sub), .subfield_count = (subc), \\");
        w.Line("    .elem_size = (esz), .max_count = (maxc), \\");
        w.Line("    .count_field_idx_plus1 = (uint16_t)(cidx1) \\");
        w.Line("  }");
        w.Line("#define OS_FIELD(T, f, K) \\");
        w.Line("  OS_FIELD_RAW(T, f, OS_FK_##K(((T *)0)->f), NULL, 0u, 0u, 0u, 0u)");
        w.Line("#define OS_FIELD_BYTES(T, f, maxc) \\");
        w.Line("  OS_FIELD_RAW(T, f, _Generic((((T *)0)->f), os_dtb_bytes: OS_DTB_FIELD_BYTES), \\");
        w.Line("               NULL, 0u, 0u, (maxc), 0u)");
        w.Line("#define OS_FIELD_STRUCT(T, f, st, tbl) \\");
        w.Line("  OS_FIELD_RAW(T, f, _Generic((((T *)0)->f), \\");
        w.Line("    st: OS_DTB_FIELD_STRUCT, \\");
        w.Line("    const st *: OS_DTB_FIELD_PTR_OR_NULL, \\");
        w.Line("    st *: OS_DTB_FIELD_PTR_OR_NULL), \\");
        w.Line("    (tbl), (uint16_t)OS_ARRAY_LEN(tbl), (uint16_t)sizeof(st), 0u, 0u)");
        w.Line("#define OS_FIELD_ARRAY(T, f, et, tbl, maxc, cidx1) \\");
        w.Line("  OS_FIELD_RAW(T, f, _Generic((((T *)0)->f), \\");
        w.Line("    const et *: OS_DTB_FIELD_ARRAY, \\");
        w.Line("    et *: OS_DTB_FIELD_ARRAY), \\");
        w.Line("    (tbl), (uint16_t)OS_ARRAY_LEN(tbl), (uint16_t)sizeof(et), (maxc), (cidx1))");
        w.Line("#define OS_FIELD_SARRAY(T, f, ct, K, maxc, cidx1) \\");
        w.Line("  OS_FIELD_RAW(T, f, _Generic((((T *)0)->f), \\");
        w.Line("    const ct *: OS_DTB_FIELD_ARRAY_##K, \\");
        w.Line("    ct *: OS_DTB_FIELD_ARRAY_##K), \\");
        w.Line("    NULL, 0u, (uint16_t)sizeof(ct), (maxc), (cidx1))");
        w.Line();
    }

    private static void EmitUndefs(CSourceWriter w)
    {
        w.Line("#undef OS_FIELD_SARRAY");
        w.Line("#undef OS_FIELD_ARRAY");
        w.Line("#undef OS_FIELD_STRUCT");
        w.Line("#undef OS_FIELD_BYTES");
        w.Line("#undef OS_FIELD");
        w.Line("#undef OS_FIELD_RAW");
        w.Line("#undef OS_FK_PTR_OR_NULL");
        w.Line("#undef OS_FK_REF_STORAGE");
        w.Line("#undef OS_FK_REF_PROVIDER");
        w.Line("#undef OS_FK_REF_NODE");
        w.Line("#undef OS_FK_STR");
        w.Line("#undef OS_FK_UINTPTR");
        w.Line("#undef OS_FK_SIZE");
        w.Line("#undef OS_FK_BOOL");
        w.Line("#undef OS_FK_I64");
        w.Line("#undef OS_FK_U64");
        w.Line("#undef OS_FK_I32");
        w.Line("#undef OS_FK_U32");
        w.Line("#undef OS_FK_I16");
        w.Line("#undef OS_FK_U16");
        w.Line("#undef OS_FK_I8");
        w.Line("#undef OS_FK_U8");
        w.Line("#undef OS_NOT_FP_OR_BOOL");
        w.Line("#undef OS_FCHK");
        w.Line();
    }

    private static string BuildSchemaKey(StructSchema schema)
    {
        var sb = new StringBuilder();
        sb.Append(schema.CTypeName);
        sb.Append('{');
        foreach (var f in schema.Fields)
        {
            sb.Append(f.Name);
            sb.Append(':');
            sb.Append((int)f.Kind);
            sb.Append(':');
            sb.Append((int)f.IntKind);
            sb.Append(':');
            sb.Append(f.ArrayElementIsBool ? 'B' : 'I');
            sb.Append(':');
            sb.Append(f.ElementCType ?? string.Empty);
            sb.Append(':');
            sb.Append(f.MaxCount);
            sb.Append(':');
            sb.Append(f.CountField ?? string.Empty);
            if (f.NestedStruct is not null)
            {
                sb.Append('[');
                sb.Append(BuildSchemaKey(f.NestedStruct));
                sb.Append(']');
            }
            if (f.ArrayElementStruct is not null)
            {
                sb.Append('<');
                sb.Append(BuildSchemaKey(f.ArrayElementStruct));
                sb.Append('>');
            }
            sb.Append(';');
        }
        sb.Append('}');
        return sb.ToString();
    }

    private static string AllocateUniqueSymbol(string baseName, HashSet<string> used)
    {
        if (used.Add(baseName))
            return baseName;
        for (uint n = 2; ; n++)
        {
            string candidate = string.Create(CultureInfo.InvariantCulture, $"{baseName}_{n}");
            if (used.Add(candidate))
                return candidate;
        }
    }

    private static string MapIntKindTag(CIntKind kind) => kind switch
    {
        CIntKind.U8 => "U8",
        CIntKind.I8 => "I8",
        CIntKind.U16 => "U16",
        CIntKind.I16 => "I16",
        CIntKind.U32 or CIntKind.Hex32 => "U32",
        CIntKind.I32 => "I32",
        CIntKind.U64 or CIntKind.Hex64 => "U64",
        CIntKind.I64 => "I64",
        CIntKind.Size => "SIZE",
        CIntKind.UIntPtr => "UINTPTR",
        _ => throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Unsupported CIntKind '{kind}'.")
    };

    private static (string CElemType, string Tag) MapScalarArrayElement(CIntKind kind, bool isBool) =>
        isBool
            ? ("bool", "BOOL")
            : kind switch
            {
                CIntKind.U8 => ("uint8_t", "U8"),
                CIntKind.I8 => ("int8_t", "I8"),
                CIntKind.U16 => ("uint16_t", "U16"),
                CIntKind.I16 => ("int16_t", "I16"),
                CIntKind.U32 or CIntKind.Hex32 => ("uint32_t", "U32"),
                CIntKind.I32 => ("int32_t", "I32"),
                CIntKind.U64 or CIntKind.Hex64 => ("uint64_t", "U64"),
                CIntKind.I64 => ("int64_t", "I64"),
                CIntKind.Size => ("size_t", "SIZE"),
                CIntKind.UIntPtr => ("uintptr_t", "UINTPTR"),
                _ => throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Unsupported scalar array CIntKind '{kind}'.")
            };
}
