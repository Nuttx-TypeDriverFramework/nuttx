using System.Text;
using System.Text.Json;

namespace Nuttx.PlatformConfig.Schema;

public static class ProfileCapacityGenerator
{
    public static string GenerateInputSchema(AbiSchema schema)
    {
        var variants = new List<Dictionary<string, object>>();
        foreach (var record in schema.ProfileCapacityCatalog.Where(item =>
            item.Key.RecordId is >= 2100 and <= 2117))
        {
            var valueFields = record.Fields.Skip(1)
                .Where(field => field.ZeroRule != "derived_alias")
                .ToArray();
            var variantProperties = new Dictionary<string, object>(StringComparer.Ordinal);
            foreach (var field in valueFields)
            {
                var name = field.ProfilePath!.Split('.').Last();
                variantProperties.Add(name, new Dictionary<string, object>
                {
                    ["type"] = "integer", ["minimum"] = 0
                });
            }
            variants.Add(new Dictionary<string, object>
            {
                ["type"] = "object",
                ["additionalProperties"] = false,
                ["required"] = new[] { "StableName", "SelectorBindingId",
                    record.ProfileVariant! },
                ["properties"] = new Dictionary<string, object>
                {
                    ["StableName"] = new Dictionary<string, object>
                    {
                        ["type"] = "string", ["minLength"] = 1
                    },
                    ["SelectorBindingId"] = new Dictionary<string, object>
                    {
                        ["const"] = record.SelectorBindingId!.Value
                    },
                    [record.ProfileVariant!] = new Dictionary<string, object>
                    {
                        ["type"] = "object",
                        ["additionalProperties"] = false,
                        ["required"] = variantProperties.Keys.ToArray(),
                        ["properties"] = variantProperties
                    }
                }
            });
        }
        var document = new Dictionary<string, object>
        {
            ["type"] = "array", ["items"] = new Dictionary<string, object>
            {
                ["oneOf"] = variants
            }
        };
        return JsonSerializer.Serialize(document,
            new JsonSerializerOptions { WriteIndented = true }) + "\n";
    }

    public static string GenerateHost(AbiSchema schema)
    {
        var c = new StringBuilder();
        c.AppendLine("// Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit.")
            .AppendLine("#nullable enable")
            .AppendLine("using System;")
            .AppendLine("using System.Collections.Generic;")
            .AppendLine("using System.Collections.ObjectModel;")
            .AppendLine("using System.Linq;")
            .AppendLine("using Nuttx.PlatformConfig.Schema;")
            .AppendLine("namespace Nuttx.PlatformConfig;")
            .AppendLine();
        foreach (var record in schema.ProfileCapacityCatalog.Where(item => !item.IsPlatformMetadata))
        {
            var fields = record.Fields.Skip(1).ToArray();
            c.Append("public sealed record ").Append(record.ProfileVariant)
                .Append("Capacity(")
                .Append(string.Join(", ", fields.Select(field =>
                    $"{field.HostType} {HostName(field.CName)}")))
                .AppendLine(");");
        }
        c.AppendLine()
            .AppendLine("internal sealed record ProfileCapacityFieldProjection(")
            .AppendLine("    SourceFieldKey Key, string CName, string? CType, string HostType,")
            .AppendLine("    string Unit, string? ProfilePath, string ZeroRule,")
            .AppendLine("    IReadOnlyList<string> PoolIds, string? EmissionConstant,")
            .AppendLine("    string ValueKind, SourceKey? ElementRecordRef);")
            .AppendLine("internal sealed record ProfileCapacityRecordProjection(")
            .AppendLine("    SourceKey Key, string CType, uint? FamilyId,")
            .AppendLine("    uint? SelectorBindingId, uint? SelectorWireRole,")
            .AppendLine("    string? HostConnectionRole, string? ProfileVariant,")
            .AppendLine("    IReadOnlyList<ProfileCapacityFieldProjection> Fields)")
            .AppendLine("{")
            .AppendLine("    internal bool IsPlatformMetadata => Key.NamespaceBindingId == 0 && Key.RecordId is 2118 or 2119;")
            .AppendLine("}")
            .AppendLine("internal static class GeneratedProfileCapacityCatalog")
            .AppendLine("{")
            .AppendLine("    internal static IReadOnlyList<ProfileCapacityRecordProjection> Records { get; } =")
            .AppendLine("        Array.AsReadOnly(new ProfileCapacityRecordProjection[]");
        c.AppendLine("        {");
        foreach (var record in schema.ProfileCapacityCatalog.OrderBy(item => item.Key.RecordId))
        {
            c.Append("            new(new SourceKey(").Append(record.Key.NamespaceBindingId)
                .Append("u, ").Append(record.Key.RecordId).Append("u), \"")
                .Append(record.CType).Append("\", ").Append(UIntLiteral(record.FamilyId))
                .Append(", ").Append(UIntLiteral(record.SelectorBindingId))
                .Append(", ").Append(UIntLiteral(record.SelectorWireRole))
                .Append(", ").Append(JsonSerializer.Serialize(record.HostConnectionRole))
                .Append(", ").Append(JsonSerializer.Serialize(record.ProfileVariant))
                .AppendLine(",")
                .AppendLine("                Array.AsReadOnly(new ProfileCapacityFieldProjection[]")
                .AppendLine("                {");
            foreach (var field in record.Fields)
            {
                c.Append("                    new(new SourceFieldKey(new SourceKey(")
                    .Append(record.Key.NamespaceBindingId).Append("u, ")
                    .Append(record.Key.RecordId).Append("u), ")
                    .Append(field.Key.FieldId).Append("u), \"")
                    .Append(field.CName).Append("\", ")
                    .Append(JsonSerializer.Serialize(field.CType)).Append(", \"")
                    .Append(field.HostType).Append("\", \"")
                    .Append(field.Unit).Append("\", ")
                    .Append(field.ProfilePath is null ? "null" :
                        $"\"{field.ProfilePath}\"")
                    .Append(", \"").Append(field.ZeroRule)
                    .Append("\", Array.AsReadOnly(new string[] { ")
                    .Append(string.Join(", ", field.PoolIds.Select(pool =>
                        $"\"{pool}\"")))
                    .Append(" }), ")
                    .Append(field.EmissionConstant is null ? "null" :
                        $"\"{field.EmissionConstant}\"")
                    .Append(", \"").Append(field.ValueKind).Append("\", ")
                    .Append(field.ElementRecordRef is SourceKey child ?
                        $"new SourceKey({child.NamespaceBindingId}u, {child.RecordId}u)" : "null")
                    .AppendLine("),");
            }
            c.AppendLine("                })),");
        }
        c.AppendLine("        });")
            .AppendLine("    internal static ProfileCapacityRecordProjection Resolve(")
            .AppendLine("        uint familyId, uint selectorBindingId, uint selectorWireRole,")
            .AppendLine("        string hostConnectionRole, string profileVariant) =>")
            .AppendLine("        Records.Single(record => !record.IsPlatformMetadata && record.FamilyId == familyId &&")
            .AppendLine("            record.SelectorBindingId == selectorBindingId &&")
            .AppendLine("            record.SelectorWireRole == selectorWireRole &&")
            .AppendLine("            record.HostConnectionRole == hostConnectionRole &&")
            .AppendLine("            record.ProfileVariant == profileVariant);")
            .AppendLine("}");
        return c.ToString().Replace("\r\n", "\n", StringComparison.Ordinal);
    }

    public static string GeneratePrivateHeader(AbiSchema schema)
    {
        var c = new StringBuilder();
        c.AppendLine("/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */")
            .AppendLine("#ifndef __GENERATED_TYPED_PROFILE_CAPACITY_H")
            .AppendLine("#define __GENERATED_TYPED_PROFILE_CAPACITY_H")
            .AppendLine("#include <stddef.h>")
            .AppendLine("#include <stdint.h>")
            .AppendLine("#include <nuttx/typed/types.h>")
            .AppendLine();
        foreach (var record in schema.ProfileCapacityCatalog.Where(item => !item.IsPlatformMetadata)
            .OrderBy(item => item.Key.RecordId))
        {
            c.Append("typedef struct ").Append(record.CType).AppendLine(" {");
            foreach (var field in record.Fields)
                c.Append("  ").Append(field.CType).Append(' ')
                    .Append(field.CName).AppendLine(";");
            c.Append("} ").Append(record.CType).AppendLine(";");
            if (record.Key.RecordId is >= 2100 and <= 2103)
            {
                c.Append("_Static_assert(sizeof(").Append(record.CType)
                    .AppendLine(") == 16u, \"capacity size\");");
                foreach (var field in record.Fields.Skip(1))
                    c.Append("_Static_assert(offsetof(").Append(record.CType)
                        .Append(", ").Append(field.CName).Append(") == ")
                        .Append(field.Key.FieldId == 2 ? "8u" : "12u")
                        .AppendLine(", \"capacity field offset\");");
            }
            c.AppendLine();
        }
        c.AppendLine("#endif");
        return c.ToString().Replace("\r\n", "\n", StringComparison.Ordinal);
    }

    private static string HostName(string cName) =>
        string.Concat(cName.Split('_').Select(part =>
            char.ToUpperInvariant(part[0]) + part[1..]));

    private static string UIntLiteral(uint? value) => value is uint number ?
        number.ToString(System.Globalization.CultureInfo.InvariantCulture) + "u" : "null";
}
