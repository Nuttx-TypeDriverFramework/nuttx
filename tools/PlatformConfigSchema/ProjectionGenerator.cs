using System.Text;

namespace Nuttx.PlatformConfig.Schema;

public static class ProjectionGenerator
{
    private const string Provenance = "/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */";

    public static string GenerateTypes(AbiSchema schema)
    {
        var c = new StringBuilder();
        c.AppendLine(Provenance)
         .AppendLine("#ifndef __INCLUDE_NUTTX_TYPED_TYPES_H")
         .AppendLine("#define __INCLUDE_NUTTX_TYPED_TYPES_H")
         .AppendLine()
         .AppendLine("#include <stdint.h>")
         .AppendLine("#include <stddef.h>")
         .AppendLine()
         .AppendLine("#ifdef __cplusplus")
         .AppendLine("extern \"C\" {")
         .AppendLine("#define OS_TYPED_ALIGNAS(n) alignas(n)")
         .AppendLine("#define OS_TYPED_STATIC_ASSERT(e, m) static_assert(e, m)")
         .AppendLine("#define OS_TYPED_ALIGNOF(t) alignof(t)")
         .AppendLine("#else")
         .AppendLine("#define OS_TYPED_ALIGNAS(n) _Alignas(n)")
         .AppendLine("#define OS_TYPED_STATIC_ASSERT(e, m) _Static_assert(e, m)")
         .AppendLine("#define OS_TYPED_ALIGNOF(t) _Alignof(t)")
         .AppendLine("#endif")
         .AppendLine();
        foreach (var alias in schema.Aliases)
            c.Append("typedef ").Append(CType(alias.Value)).Append(' ').Append(alias.Key).AppendLine(";");
        c.AppendLine();
        foreach (var constant in schema.Constants)
            c.Append("#define ").Append(constant.Key).Append(' ').Append(constant.Value).AppendLine("u");
        c.AppendLine();
        foreach (var record in schema.Records)
        {
            c.AppendLine("typedef struct").AppendLine("{");
            foreach (var field in record.Fields)
            {
                c.Append("  ");
                if (field.ExplicitAlignment)
                    c.Append("OS_TYPED_ALIGNAS(").Append(field.Alignment).Append(") ");
                var bracket = field.CType.IndexOf('[');
                if (bracket >= 0)
                    c.Append(CType(field.CType[..bracket])).Append(' ').Append(field.Name)
                     .Append(field.CType[bracket..]).AppendLine(";");
                else
                    c.Append(CType(field.CType)).Append(' ').Append(field.Name).AppendLine(";");
            }
            c.Append("} ").Append(record.Name).AppendLine(";");
            Assert(c, $"sizeof({record.Name})", record.Size, $"{record.Name} size");
            Assert(c, $"OS_TYPED_ALIGNOF({record.Name})", record.Alignment, $"{record.Name} align");
            foreach (var field in record.Fields)
                Assert(c, $"offsetof({record.Name}, {field.Name})", field.Offset,
                    $"{record.Name}.{field.Name} offset");
            c.AppendLine();
        }
        foreach (var name in schema.OpaqueTypes)
            c.Append("typedef struct ").Append(name).Append(' ').Append(name).AppendLine(";");
        c.AppendLine();
        foreach (var identity in schema.Interfaces)
        {
            c.Append("static const os_interface_id OS_INTERFACE_").Append(identity.Name).Append(" = { { ");
            c.Append(string.Join(", ", identity.Bytes.Select(b => $"0x{b:x2}")));
            c.AppendLine(" } };");
        }
        c.AppendLine().AppendLine("#ifdef __cplusplus").AppendLine("}").AppendLine("#endif")
         .AppendLine("#undef OS_TYPED_ALIGNAS").AppendLine("#undef OS_TYPED_STATIC_ASSERT")
         .AppendLine("#undef OS_TYPED_ALIGNOF").AppendLine().AppendLine("#endif");
        return c.ToString().Replace("\r\n", "\n", StringComparison.Ordinal);
    }

    public static string GenerateRequest(AbiSchema schema)
    {
        var c = new StringBuilder();
        c.AppendLine(Provenance)
         .AppendLine("#ifndef __INCLUDE_NUTTX_TYPED_REQUEST_H")
         .AppendLine("#define __INCLUDE_NUTTX_TYPED_REQUEST_H")
         .AppendLine().AppendLine("#include <nuttx/typed/types.h>")
         .AppendLine().AppendLine("#ifdef __cplusplus").AppendLine("extern \"C\" {")
         .AppendLine("#endif").AppendLine();
        foreach (var function in schema.Functions)
            c.Append(function.ReturnType).Append(' ').Append(function.Name).Append('(')
             .Append(string.Join(", ", function.Parameters.Select(p =>
                p.Type.EndsWith('*') ? p.Type + p.Name : p.Type + " " + p.Name)))
             .AppendLine(");");
        c.AppendLine().AppendLine("#ifdef __cplusplus").AppendLine("}").AppendLine("#endif")
         .AppendLine().AppendLine("#endif");
        return c.ToString().Replace("\r\n", "\n", StringComparison.Ordinal);
    }

    public static string GenerateHeader(AbiSchema schema, HeaderDefinition header)
    {
        var all = schema.Headers.SelectMany(h => h.Declarations.Select(d => (h.Path, Declaration: d)))
            .ToDictionary(item => item.Declaration.Symbol, item => item.Path, StringComparer.Ordinal);
        var aggregates = schema.Headers.SelectMany(h => h.Declarations)
            .Where(CDeclarationSyntax.IsAggregate).Select(d => d.Symbol)
            .ToHashSet(StringComparer.Ordinal);
        var referenced = header.Declarations.SelectMany(CDeclarationSyntax.References)
            .Distinct(StringComparer.Ordinal).ToArray();
        var valueReferences = header.Declarations.SelectMany(CDeclarationSyntax.ValueReferences)
            .ToHashSet(StringComparer.Ordinal);
        var includePaths = schema.Headers.ToDictionary(h => h.Path, h =>
            h.Declarations.SelectMany(CDeclarationSyntax.References)
                .Where(all.ContainsKey).Select(name => all[name])
                .Where(path => path != h.Path).Distinct(StringComparer.Ordinal).ToArray(),
            StringComparer.Ordinal);
        bool ReachesHere(string path, HashSet<string> visited) =>
            path == header.Path || visited.Add(path) &&
            includePaths[path].Any(next => ReachesHere(next, visited));
        var includes = referenced.Where(name =>
            all.TryGetValue(name, out var path) &&
            (!aggregates.Contains(name) || valueReferences.Contains(name) ||
             !ReachesHere(path, new HashSet<string>(StringComparer.Ordinal))))
            .Select(name => all[name])
            .Where(path => path != header.Path).Append("include/nuttx/typed/types.h")
            .Distinct(StringComparer.Ordinal).OrderBy(path => path, StringComparer.Ordinal);
        var forwards = referenced.Concat(header.Declarations.Select(d => d.Symbol))
            .Where(aggregates.Contains).Distinct(StringComparer.Ordinal)
            .OrderBy(name => name, StringComparer.Ordinal);
        var guard = "__" + header.Path.ToUpperInvariant()
            .Replace('/', '_').Replace('-', '_').Replace('.', '_');
        var c = new StringBuilder();
        c.AppendLine(Provenance).Append("#ifndef ").AppendLine(guard)
            .Append("#define ").AppendLine(guard).AppendLine();
        if (header.Declarations.Any(declaration =>
            declaration.C.Contains("bool ", StringComparison.Ordinal)))
            c.AppendLine("#include <stdbool.h>");
        foreach (var symbol in forwards)
            c.Append("typedef struct ").Append(symbol).Append(' ').Append(symbol).AppendLine(";");
        c.AppendLine();
        foreach (var include in includes)
            c.Append("#include <").Append(include.AsSpan("include/".Length)).AppendLine(">");
        c.AppendLine();
        foreach (var constant in header.Constants.OrderBy(item => item.Key, StringComparer.Ordinal))
            c.Append("#define ").Append(constant.Key).Append(' ').Append(constant.Value).AppendLine("u");
        if (header.Path == "include/nuttx/typed/platform.h")
        {
            foreach (var kind in schema.OptionKinds.OrderBy(item => item.Value))
                c.Append("#define OS_OPTION_KIND_").Append(kind.Key).Append(' ')
                    .Append(kind.Value).AppendLine("u");
            foreach (var binding in schema.BindingCatalog.Core)
                c.Append("#define OS_BINDING_").Append(binding.Name).Append(' ')
                    .Append(binding.Id).AppendLine("u");
            foreach (var binding in schema.BindingCatalog.Specialized)
                c.Append("#define OS_BINDING_").Append(binding.Name).Append(' ')
                    .Append(binding.BindingId).AppendLine("u");
            c.Append("#define OS_BINDING_FAMILY_BASE ")
                .Append(schema.BindingCatalog.FamilyBase).AppendLine("u");
            c.Append("#define OS_BINDING_SUBBINDING_BASE ")
                .Append(schema.BindingCatalog.SubbindingBase).AppendLine("u");
            c.Append("#define OS_BINDING_FAMILY_STRIDE ")
                .Append(schema.BindingCatalog.FamilyStride).AppendLine("u");
            c.Append("#define OS_BINDING_TRANSPORT_POLICY_LOCAL_ID ")
                .Append(schema.BindingCatalog.TransportPolicyLocalId).AppendLine("u");
        }
        c.AppendLine("#ifdef __cplusplus").AppendLine("extern \"C\" {")
            .AppendLine("#define OS_TYPED_HEADER_ASSERT(e, m) static_assert(e, m)")
            .AppendLine("#define OS_TYPED_HEADER_ALIGNOF(t) alignof(t)")
            .AppendLine("#define OS_TYPED_HEADER_ALIGNAS(n) alignas(n)")
            .AppendLine("#else")
            .AppendLine("#define OS_TYPED_HEADER_ASSERT(e, m) _Static_assert(e, m)")
            .AppendLine("#define OS_TYPED_HEADER_ALIGNOF(t) _Alignof(t)")
            .AppendLine("#define OS_TYPED_HEADER_ALIGNAS(n) _Alignas(n)")
            .AppendLine("#endif").AppendLine();
        var localTypes = header.Declarations.Where(CDeclarationSyntax.IsType)
            .ToDictionary(d => d.Symbol, StringComparer.Ordinal);
        var emitted = new HashSet<string>(StringComparer.Ordinal);
        void EmitType(string symbol, HashSet<string> active)
        {
            if (emitted.Contains(symbol)) return;
            if (!active.Add(symbol))
                throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: cyclic value type in {header.Path}: {symbol}");
            var declaration = localTypes[symbol];
            foreach (var dependency in CDeclarationSyntax.ValueReferences(declaration)
                .Distinct(StringComparer.Ordinal).OrderBy(name => name, StringComparer.Ordinal))
                if (localTypes.ContainsKey(dependency)) EmitType(dependency, active);
            active.Remove(symbol);
            c.AppendLine(CDeclarationSyntax.TaggedAggregate(declaration));
            if (declaration.DeclaredSize != 0)
            {
                c.Append("OS_TYPED_HEADER_ASSERT(sizeof(").Append(symbol).Append(") == ")
                    .Append(declaration.DeclaredSize).Append(", \"").Append(symbol)
                    .AppendLine(" size\");");
                if (declaration.Alignment != 0)
                    c.Append("OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(")
                        .Append(symbol).Append(") == ").Append(declaration.Alignment)
                        .Append(", \"").Append(symbol).AppendLine(" alignment\");");
                foreach (var field in declaration.SourceFields)
                    c.Append("OS_TYPED_HEADER_ASSERT(offsetof(").Append(symbol).Append(", ")
                        .Append(field.Name).Append(") == ").Append(field.DeclaredOffset!.Value)
                        .Append(", \"").Append(symbol).Append('.').Append(field.Name)
                        .AppendLine(" offset\");");
            }
            emitted.Add(symbol);
        }
        foreach (var symbol in localTypes.Keys.OrderBy(name => name, StringComparer.Ordinal))
            EmitType(symbol, new HashSet<string>(StringComparer.Ordinal));
        c.AppendLine();
        foreach (var declaration in header.Declarations.Where(d => !CDeclarationSyntax.IsType(d)))
            c.AppendLine(CDeclarationSyntax.StripComments(declaration.C).Trim());
        c.AppendLine().AppendLine("#ifdef __cplusplus").AppendLine("}")
            .AppendLine("#endif").AppendLine("#undef OS_TYPED_HEADER_ASSERT")
            .AppendLine("#undef OS_TYPED_HEADER_ALIGNOF")
            .AppendLine("#undef OS_TYPED_HEADER_ALIGNAS")
            .AppendLine().AppendLine("#endif");
        return c.ToString().Replace("\r\n", "\n", StringComparison.Ordinal);
    }

    public static string GenerateHostRecords(AbiSchema schema)
    {
        var c = new StringBuilder();
        c.AppendLine("// Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit.")
            .AppendLine("#nullable enable")
            .AppendLine("using System;")
            .AppendLine("using System.Collections.Generic;")
            .AppendLine("using System.IO;")
            .AppendLine("using System.Linq;")
            .AppendLine("using Nuttx.PlatformConfig.Schema;")
            .AppendLine("namespace Nuttx.PlatformConfig;")
            .AppendLine();
        foreach (var item in schema.HostEnums)
        {
            if (item.Flags) c.AppendLine("[Flags]");
            c.Append("public enum ").Append(item.Name).AppendLine(" : uint")
                .AppendLine("{");
            foreach (var value in item.Values)
                c.Append("    ").Append(value.Name).Append(" = ").Append(value.Value).AppendLine("u,");
            c.AppendLine("}").AppendLine();
        }
        foreach (var record in HostProjection.FromInputDefaults(schema)
            .OrderBy(item => item.Key.NamespaceBindingId).ThenBy(item => item.Key.RecordId))
        {
            var binding = record.Binding;
            c.Append("public sealed class ").Append(record.HostName)
                .Append(" : ").Append(binding is null ? "IConfigRecord" :
                    $"IBindingOptions<{binding.Role}>")
                .AppendLine(", IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues")
                .AppendLine("{")
                .Append("    SourceKey IConfigRecordIdentity.SourceKey => new(")
                .Append(record.Key.NamespaceBindingId).Append("u, ")
                .Append(record.Key.RecordId).AppendLine("u);");
            if (binding is not null)
                c.Append("    public uint BindingId => ").Append(binding.BindingId).AppendLine("u;")
                    .Append("    public ContractVersion Schema => new(")
                    .Append(binding.Major).Append(", ").Append(binding.Minor).AppendLine(");");
            foreach (var field in record.Fields.Where(item => item.HostWritable || item.HostInternalSet))
            {
                c.Append("    private ").Append(field.HostType).Append(" _").Append(field.HostName);
                if (field.HostType.StartsWith("IReadOnlyList<", StringComparison.Ordinal))
                    c.Append(" = Array.Empty<").Append(field.HostType.AsSpan("IReadOnlyList<".Length,
                        field.HostType.Length - "IReadOnlyList<".Length - 1)).Append(">();");
                else if (field.HostType.StartsWith("IDeviceRef<", StringComparison.Ordinal) ||
                         field.HostChildRecord.Length != 0 ||
                         field.HostType is "SpiChipSelectRef" or "ConfigDefaultRef" or "string")
                    c.Append(" = default!;");
                else c.Append(';');
                c.AppendLine();
                c.Append("    public ").Append(field.HostType).Append(' ').Append(field.HostName)
                    .Append(" { get => _").Append(field.HostName)
                    .Append(field.HostInternalSet ? "; internal set" : "; set")
                    .Append(" { ConfigRecordGuard.ThrowIfFrozen(this); _")
                    .Append(field.HostName).Append(" = ");
                if (field.HostType.StartsWith("IReadOnlyList<", StringComparison.Ordinal))
                    c.AppendLine("value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }");
                else if (field.PresenceFieldId != 0)
                {
                    var controlling = record.Fields.Single(item =>
                        item.Key.FieldId == field.PresenceFieldId);
                    c.Append("value; _").Append(controlling.HostName)
                        .AppendLine(" = value is not null; } }");
                }
                else
                    c.AppendLine("value; } }");
            }
            c.AppendLine("    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)")
                .AppendLine("    {");
            foreach (var field in record.Fields.Where(item => item.HostChildRecord.Length != 0 &&
                item.HostChildOwner && (item.HostWritable || item.HostInternalSet)))
            {
                if (field.HostType.StartsWith("IReadOnlyList<", StringComparison.Ordinal))
                    c.Append("        foreach (var child in ").Append(field.HostName)
                        .Append(") visit(child ?? throw new InvalidOperationException(\"OSCFG_REFERENCE: null ")
                        .Append(record.HostName).Append('.').Append(field.HostName)
                        .AppendLine(" child\"));");
                else
                    c.Append("        if (").Append(field.HostName)
                        .Append(" is not null) visit(").Append(field.HostName).AppendLine(");");
            }
            c.AppendLine("    }");
            c.AppendLine("    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)")
                .AppendLine("    {");
            foreach (var field in record.Fields.Where(item => item.HostWritable || item.HostInternalSet))
                c.Append("        visit(").Append(field.Key.FieldId).Append("u, ")
                    .Append(field.HostName).AppendLine(");");
            c.AppendLine("    }");
            c.AppendLine("    public static class Fields")
                .AppendLine("    {");
            foreach (var field in record.Fields.Where(item => item.HostWritable))
                c.Append("        public static ConfigMember<").Append(record.HostName).Append(", ")
                    .Append(field.HostType).Append("> ").Append(field.HostName)
                    .Append(" { get; } = new(new SourceKey(")
                    .Append(record.Key.NamespaceBindingId).Append("u, ")
                    .Append(record.Key.RecordId).Append("u), ")
                    .Append(field.Key.FieldId).Append("u, static (record, value) => record.")
                    .Append(field.HostName).AppendLine(" = value);");
            c.AppendLine("    }").AppendLine("}").AppendLine();
        }
        c.AppendLine("internal static class GeneratedRecordCatalog")
            .AppendLine("{")
            .AppendLine("    private static readonly IReadOnlyDictionary<Type, SourceKey> Records = new Dictionary<Type, SourceKey>")
            .AppendLine("    {");
        foreach (var record in HostProjection.FromInputDefaults(schema)
            .OrderBy(item => item.Key.NamespaceBindingId).ThenBy(item => item.Key.RecordId))
            c.Append("        [typeof(").Append(record.HostName).Append(")] = ")
                .Append("new(").Append(record.Key.NamespaceBindingId).Append("u, ")
                .Append(record.Key.RecordId).AppendLine("u),");
        c.AppendLine("    };")
            .AppendLine("    internal static bool TryGet(Type type, out SourceKey sourceKey) =>")
            .AppendLine("        Records.TryGetValue(type, out sourceKey);")
            .AppendLine("    internal static IConfigRecord CreateRoot(SourceKey key) => key switch")
            .AppendLine("    {");
        foreach (var record in HostProjection.InputRoots(schema))
            c.Append("        { NamespaceBindingId: ").Append(record.Key.NamespaceBindingId)
                .Append("u, RecordId: ").Append(record.Key.RecordId)
                .Append("u } => new ").Append(record.HostName).AppendLine("(),");
        c.AppendLine("        _ => throw new InvalidDataException(\"OSCFG_SCHEMA_VERSION: unregistered default root\")")
            .AppendLine("    };")
            .AppendLine("    internal static IConfigRecord CreateRecord(SourceKey key) => key switch")
            .AppendLine("    {");
        foreach (var record in HostProjection.FromInputDefaults(schema))
            c.Append("        { NamespaceBindingId: ").Append(record.Key.NamespaceBindingId)
                .Append("u, RecordId: ").Append(record.Key.RecordId)
                .Append("u } => new ").Append(record.HostName).AppendLine("(),");
        c.AppendLine("        _ => throw new InvalidDataException(\"OSCFG_SCHEMA_VERSION: unregistered input record\")")
            .AppendLine("    };")
            .AppendLine("    internal static void SetScalar(IConfigRecord record, uint fieldId, ulong value)")
            .AppendLine("    {")
            .AppendLine("        switch (record)")
            .AppendLine("        {");
        foreach (var record in HostProjection.FromInputDefaults(schema))
        {
            var scalars = record.Fields.Where(field => field.HostWritable || field.HostInternalSet)
                .Where(field => ScalarValue(field) is not null).ToArray();
            if (scalars.Length == 0) continue;
            c.Append("            case ").Append(record.HostName).AppendLine(" typed:")
                .AppendLine("                switch (fieldId)")
                .AppendLine("                {");
            foreach (var field in scalars)
                c.Append("                    case ").Append(field.Key.FieldId)
                    .Append("u: typed.").Append(field.HostName).Append(" = ")
                    .Append(ScalarValue(field)).AppendLine("; return;");
            c.AppendLine("                }")
                .AppendLine("                break;");
        }
        c.AppendLine("        }")
            .AppendLine("        throw new InvalidDataException(\"OSCFG_SCHEMA_VERSION: unregistered scalar input field\");")
            .AppendLine("    }")
            .AppendLine("    internal static void SetChild(IConfigRecord record, uint fieldId, IConfigRecord? child)")
            .AppendLine("    {")
            .AppendLine("        switch (record)")
            .AppendLine("        {");
        foreach (var record in HostProjection.FromInputDefaults(schema))
        {
            var children = record.Fields.Where(field =>
                field.HostChildRecord.Length != 0 &&
                !field.HostType.StartsWith("IReadOnlyList<", StringComparison.Ordinal) &&
                (field.HostWritable || field.HostInternalSet)).ToArray();
            if (children.Length == 0) continue;
            c.Append("            case ").Append(record.HostName).AppendLine(" typed:")
                .AppendLine("                switch (fieldId)")
                .AppendLine("                {");
            foreach (var field in children)
                c.Append("                    case ").Append(field.Key.FieldId)
                    .Append("u: typed.").Append(field.HostName).Append(" = (")
                    .Append(field.HostType).AppendLine(")child!; return;");
            c.AppendLine("                }")
                .AppendLine("                break;");
        }
        c.AppendLine("        }")
            .AppendLine("        throw new InvalidDataException(\"OSCFG_SCHEMA_VERSION: unregistered nested input field\");")
            .AppendLine("    }")
            .AppendLine("    internal static void SetChildren(IConfigRecord record, uint fieldId,")
            .AppendLine("        IReadOnlyList<IConfigRecord> children)")
            .AppendLine("    {")
            .AppendLine("        switch (record)")
            .AppendLine("        {");
        foreach (var record in HostProjection.FromInputDefaults(schema))
        {
            var lists = record.Fields.Where(field => field.HostChildRecord.Length != 0 &&
                field.HostType.StartsWith("IReadOnlyList<", StringComparison.Ordinal) &&
                (field.HostWritable || field.HostInternalSet)).ToArray();
            if (lists.Length == 0) continue;
            c.Append("            case ").Append(record.HostName).AppendLine(" typed:")
                .AppendLine("                switch (fieldId)")
                .AppendLine("                {");
            foreach (var field in lists)
                c.Append("                    case ").Append(field.Key.FieldId)
                    .Append("u: typed.").Append(field.HostName).Append(" = children.Cast<")
                    .Append(field.HostChildRecord).AppendLine(">().ToArray(); return;");
            c.AppendLine("                }")
                .AppendLine("                break;");
        }
        c.AppendLine("        }")
            .AppendLine("        throw new InvalidDataException(\"OSCFG_SCHEMA_VERSION: unregistered child list field\");")
            .AppendLine("    }")
            .AppendLine("    internal static IConfigRecord CloneTree(IConfigRecord source)")
            .AppendLine("    {")
            .AppendLine("        ArgumentNullException.ThrowIfNull(source);")
            .AppendLine("        return CloneTree(source, new HashSet<IConfigRecord>(ReferenceEqualityComparer.Instance));")
            .AppendLine("    }")
            .AppendLine("    private static IConfigRecord CloneTree(IConfigRecord source, HashSet<IConfigRecord> active)")
            .AppendLine("    {")
            .AppendLine("        if (!active.Add(source)) throw new InvalidDataException(\"OSCFG_REFERENCE: cyclic target template\");")
            .AppendLine("        try")
            .AppendLine("        {")
            .AppendLine("            switch (source)")
            .AppendLine("            {");
        foreach (var record in HostProjection.FromInputDefaults(schema)
            .OrderBy(item => item.Key.NamespaceBindingId).ThenBy(item => item.Key.RecordId))
        {
            c.Append("                case ").Append(record.HostName).AppendLine(" typed:")
                .AppendLine("                {")
                .Append("                    var clone = new ").Append(record.HostName).AppendLine("();");
            foreach (var field in record.Fields.Where(item => item.HostWritable || item.HostInternalSet))
            {
                string value;
                if (field.HostChildRecord.Length != 0 &&
                    field.HostType.StartsWith("IReadOnlyList<", StringComparison.Ordinal))
                    value = $"typed.{field.HostName}.Select(child => ({field.HostChildRecord})CloneTree(child, active)).ToArray()";
                else if (field.HostChildRecord.Length != 0)
                    value = $"typed.{field.HostName} is null ? default! : ({field.HostType})CloneTree(typed.{field.HostName}, active)";
                else if (field.HostType.StartsWith("IReadOnlyList<", StringComparison.Ordinal))
                    value = $"typed.{field.HostName}.ToArray()";
                else value = $"typed.{field.HostName}";
                c.Append("                    clone.").Append(field.HostName)
                    .Append(" = ").Append(value).AppendLine(";");
            }
            c.AppendLine("                    return clone;")
                .AppendLine("                }");
        }
        c.AppendLine("                default: throw new InvalidDataException(\"OSCFG_SCHEMA_VERSION: unregistered target template\");")
            .AppendLine("            }")
            .AppendLine("        }")
            .AppendLine("        finally { active.Remove(source); }")
            .AppendLine("    }")
            .AppendLine("}");
        return c.ToString().Replace("\r\n", "\n", StringComparison.Ordinal);
    }

    private static void Assert(StringBuilder c, string expression, uint expected, string name) =>
        c.Append("OS_TYPED_STATIC_ASSERT(").Append(expression).Append(" == ").Append(expected)
         .Append(", \"").Append(name).AppendLine("\");");

    private static string? ScalarValue(SourceFieldProjection field)
    {
        if (field.ValueKind == "BOOL" && field.HostType == "bool")
            return "value != 0";
        if (field.ValueKind == "ENUM")
            return $"({field.HostType})checked((uint)value)";
        if (field.ValueKind is not ("UNSIGNED" or "SIGNED")) return null;
        return field.HostType switch
        {
            "byte" or "ushort" or "uint" or "int" =>
                $"checked(({field.HostType})value)",
            "ulong" => "value",
            "ResourceId" or "BackingId" or "ClockOutputId" =>
                "new(checked((uint)value))",
            "Bytes" or "Hertz" or "Nanoseconds" => "new(value)",
            _ => null
        };
    }

    private static string CType(string type) => type switch
    {
        "u8" => "uint8_t", "u16" => "uint16_t", "u32" => "uint32_t", "u64" => "uint64_t",
        _ => type
    };
}
