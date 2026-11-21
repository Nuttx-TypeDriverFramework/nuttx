using System.Buffers.Binary;
using System.Text;
using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig.Compiler;

internal static class ReadableCEmitter
{
    internal static string Emit(AbiSchema schema, CanonicalImage image)
    {
        var layouts = CanonicalLayout.FromInputDefaults(schema)
            .ToDictionary(item => item.SourceKey);
        var sources = HostProjection.FromSourceRecords(schema)
            .ToDictionary(item => item.Key);
        var root = layouts.Values.Single(item =>
            item.TargetCType == "os_platform_description");
        var members = new List<(string Name, string Declaration, uint Offset,
            CanonicalTable? Table, uint Length)>();
        if (image.StringLength != 0)
            members.Add(("strings", $"char strings[{image.StringLength}]",
                image.StringOffset, null, image.StringLength));
        foreach (var table in image.Tables.Where(item =>
                     item.Records.Count != 0))
        {
            var element = layouts[table.Field.ElementRecordRef!.Value];
            members.Add((table.Name,
                $"{element.TargetCType} {table.Name}[{table.Records.Count}]",
                table.Offset, table, 0));
        }
        if (image.OptionLength != 0)
            members.Add(("option_bytes",
                $"_Alignas(8) uint8_t option_bytes[{image.OptionLength}]",
                image.OptionOffset, null, image.OptionLength));
        members.Sort((a, b) => a.Offset.CompareTo(b.Offset));
        var c = new StringBuilder();
        c.Append("/* One readable, contiguous canonical platform aggregate. */\n")
            .Append("#include <nuttx/typed/platform.h>\n")
            .Append("#include <stdint.h>\n#include <stddef.h>\n")
            .Append("struct os_generated_platform_image {\n")
            .Append("  os_platform_description description;\n");
        foreach (var member in members)
            c.Append("  ").Append(member.Declaration).Append(";\n");
        c.Append("};\n");
        foreach (var member in members)
            c.Append("_Static_assert(offsetof(struct os_generated_platform_image, ")
                .Append(member.Name).Append(") == ").Append(member.Offset)
                .Append("u, \"canonical ").Append(member.Name)
                .Append(" offset\");\n");
        c.Append("_Static_assert(sizeof(struct os_generated_platform_image) == ")
            .Append(image.Bytes.Length).Append("u, \"canonical image size\");\n")
            .Append("const struct os_generated_platform_image os_generated_platform_image = {\n")
            .Append("  .description = ")
            .Append(Initializer(schema, root, sources[root.SourceKey],
                image.Bytes, 0, image.LittleEndian)).Append(",\n");
        foreach (var member in members)
        {
            c.Append("  .").Append(member.Name).Append(" = ");
            if (member.Table is CanonicalTable table)
            {
                var layout = layouts[table.Field.ElementRecordRef!.Value];
                var source = sources[layout.SourceKey];
                c.Append("{\n");
                for (var i = 0; i < table.Records.Count; i++)
                {
                    var at = checked((int)(table.Offset +
                        (uint)i * table.Field.ElementSize));
                    c.Append("    ").Append(Initializer(schema, layout, source,
                        image.Bytes, at, image.LittleEndian))
                        .Append(",\n");
                }
                c.Append("  }");
            }
            else
            {
                c.Append("{\n");
                for (var i = 0U; i < member.Length; i++)
                {
                    if (i % 16 == 0) c.Append("    ");
                    c.Append("0x").Append(image.Bytes[checked((int)(member.Offset + i))]
                        .ToString("X2")).Append(", ");
                    if (i % 16 == 15 || i + 1 == member.Length) c.Append('\n');
                }
                c.Append("  }");
            }
            c.Append(",\n");
        }
        c.Append("};\nconst os_platform_description *const ")
            .Append("os_generated_platform_description = ")
            .Append("&os_generated_platform_image.description;\n");
        return c.ToString();
    }

    private static string Initializer(AbiSchema schema,
        CanonicalRecordLayout layout, SourceRecordProjection source,
        byte[] bytes, int at, bool littleEndian)
    {
        var c = new StringBuilder("{ ");
        foreach (var field in layout.Fields.OrderBy(item => item.Offset))
        {
            var metadata = source.Fields.FirstOrDefault(item =>
                item.CanonicalField == field.Name);
            if (metadata is null)
                throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: C field source missing {layout.TargetCType}.{field.Name}");
            c.Append('.').Append(field.Name).Append(" = ");
            var nested = schema.Records.SingleOrDefault(item =>
                item.Name == metadata.CType);
            if (nested is not null)
            {
                c.Append("{ ");
                foreach (var child in nested.Fields.OrderBy(item =>
                             item.Offset))
                    c.Append('.').Append(child.Name).Append(" = ")
                        .Append(Number(bytes, checked(at + (int)field.Offset +
                            (int)child.Offset), child.Width, littleEndian))
                        .Append(", ");
                c.Append("}");
            }
            else
                c.Append(Number(bytes, checked(at + (int)field.Offset),
                    field.Width, littleEndian));
            c.Append(", ");
        }
        return c.Append('}').ToString();
    }

    private static string Number(byte[] bytes, int at, uint width,
        bool littleEndian)
    {
        var span = bytes.AsSpan(at, checked((int)width));
        return width switch
        {
            1 => $"{span[0]}u",
            2 => $"{(littleEndian ?
                BinaryPrimitives.ReadUInt16LittleEndian(span) :
                BinaryPrimitives.ReadUInt16BigEndian(span))}u",
            4 => $"{(littleEndian ?
                BinaryPrimitives.ReadUInt32LittleEndian(span) :
                BinaryPrimitives.ReadUInt32BigEndian(span))}u",
            8 => $"UINT64_C({(littleEndian ?
                BinaryPrimitives.ReadUInt64LittleEndian(span) :
                BinaryPrimitives.ReadUInt64BigEndian(span))})",
            _ => throw new InvalidDataException(
                "OSCFG_SCHEMA_VERSION: unsupported C scalar width")
        };
    }
}
