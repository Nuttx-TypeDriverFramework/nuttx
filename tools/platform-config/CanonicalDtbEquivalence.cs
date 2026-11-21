using System.Buffers.Binary;
using System.Text;
using Nuttx.PlatformConfig;
using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig.Compiler;

// P7 reads both emitted representations. The graph supplies record identity
// and child order, but scalar, span, string and option values are decoded from
// the canonical byte image and the FDT independently.
internal static class CanonicalDtbEquivalence
{
    internal static void Verify(AbiSchema schema, ConfigContext context,
        NormalizedGraph graph, CanonicalImage image, ReadOnlySpan<byte> dtb)
    {
        var bound = checked((uint)Math.Max(1, image.Bytes.Length));
        var root = DtbReader.Read(dtb, bound, 32, bound);
        if (!root.Properties.TryGetValue("compatible", out var compatible) ||
            !compatible.AsSpan().SequenceEqual("nuttx,typed-platform-v1\0"u8) ||
            !root.Properties.TryGetValue("schema-id", out var schemaId) ||
            schemaId.Length != 4)
            throw Bad("DTB platform identity differs from canonical C");
        var schemaHeader = schema.Headers.Single(item =>
            item.Path.Replace('\\', '/') == "include/nuttx/typed/platform.h");
        if (BinaryPrimitives.ReadUInt32BigEndian(schemaId) !=
            schemaHeader.Constants["OS_PLATFORM_SCHEMA_V1"])
            throw Bad("DTB schema ID differs from canonical C");
        var reader = new Reader(context, graph, image);
        reader.Record(graph.Root, root, 0, 0, "/",
            new ContractVersion(schema.Major, schema.Minor),
            ["compatible", "schema-id"]);
    }

    private sealed class Reader(ConfigContext context,
        NormalizedGraph graph, CanonicalImage image)
    {
        private readonly byte[] bytes = image.Bytes;
        private readonly bool little = image.LittleEndian;
        private static readonly UTF8Encoding Utf8 = new(false, true);

        internal void Record(IConfigRecord record, DtbNode node, int at,
            int blockBase, string path, ContractVersion version,
            IReadOnlyCollection<string>? preused = null)
        {
            var projected = graph.Values.Project(record);
            Extent(at, projected.Projection.Size);
            var properties = preused is null ? new HashSet<string>(StringComparer.Ordinal) :
                new HashSet<string>(preused, StringComparer.Ordinal);
            var children = new HashSet<string>(StringComparer.Ordinal);
            foreach (var field in projected.Projection.Fields)
            {
                projected.Values.TryGetValue(field.SourceFieldKey.FieldId,
                    out var value);
                var location = path + field.SourceName.Replace('_', '-');
                switch (field.DtbMode)
                {
                    case "DERIVED":
                        break;
                    case "ABI":
                        Abi(node, at, field, projected.Projection.Size, version,
                            properties, location);
                        break;
                    case "PROPERTY":
                        Property(node, at, blockBase, field, value,
                            properties, location);
                        break;
                    case "NODE":
                        Child(node, at, blockBase, field, value,
                            children, location, version);
                        break;
                    default:
                        throw Bad($"unknown DTB projection {field.SourceFieldKey}");
                }
            }
            if (record is PlatformDefault entry)
            {
                var option = context.DefaultRoots[entry];
                Option(node, at, projected, option, children,
                    path + "options/");
            }
            else if (record is ResourceDescription resource &&
                     context.ResourceRoots.TryGetValue(resource, out var option))
                Option(node, at, projected, option, children,
                    path + "options/");
            if (node.Properties.Keys.Any(name => !properties.Contains(name)) ||
                node.Children.Any(child => !children.Contains(child.Name)))
                throw Bad($"DTB has a field absent from canonical C at {path}");
        }

        private void Abi(DtbNode node, int at, CanonicalFieldProjection field,
            uint size, ContractVersion version,
            HashSet<string> used, string path)
        {
            var offset = checked(at + (int)field.TargetOffset);
            if (field.TargetWidth != 8 || Number(offset, 4) != size ||
                Number(offset + 4, 2) != version.Major ||
                Number(offset + 6, 2) != version.Minor ||
                !node.Properties.TryGetValue("schema-major", out var major) ||
                !node.Properties.TryGetValue("schema-minor", out var minor) ||
                major.Length != 4 || minor.Length != 4 ||
                BinaryPrimitives.ReadUInt32BigEndian(major) != version.Major ||
                BinaryPrimitives.ReadUInt32BigEndian(minor) != version.Minor)
                throw Bad($"ABI differs at {path}");
            used.Add("schema-major");
            used.Add("schema-minor");
        }

        private void Property(DtbNode node, int at, int blockBase,
            CanonicalFieldProjection field, object? value,
            HashSet<string> used, string path)
        {
            if (field.DtbProperty.Length == 0)
                throw Bad($"property name missing at {path}");
            if (field.ValueKind == "UTF8")
            {
                var (offset, count) = Span(at, field);
                if (count == 0)
                {
                    if (node.Properties.ContainsKey(field.DtbProperty))
                        throw Bad($"unexpected empty string at {path}");
                    return;
                }
                var start = checked(blockBase + (int)offset);
                Extent(start, checked(count + 1));
                if (bytes[start + (int)count] != 0 ||
                    !node.Properties.TryGetValue(field.DtbProperty,
                        out var text) || text.Length != count + 1 ||
                    !text.AsSpan().SequenceEqual(bytes.AsSpan(start,
                        checked((int)count + 1))))
                    throw Bad($"UTF8 differs at {path}");
                _ = Utf8.GetString(bytes, start, checked((int)count));
                used.Add(field.DtbProperty);
                return;
            }
            if (value is null)
            {
                if (field.Required || node.Properties.ContainsKey(field.DtbProperty))
                    throw Bad($"missing or unexpected scalar at {path}");
                return;
            }
            if (field.ValueKind is not ("UNSIGNED" or "SIGNED" or "BOOL" or
                "ENUM" or "RUNTIME_ONLY") ||
                !node.Properties.TryGetValue(field.DtbProperty, out var encoded))
                throw Bad($"scalar is absent at {path}");
            var fieldAt = checked(at + (int)field.TargetOffset);
            var width = checked((int)field.TargetWidth);
            if (value is ResourceKey)
            {
                if (width != 8 || encoded.Length != 8 ||
                    BinaryPrimitives.ReadUInt32BigEndian(encoded.AsSpan(0, 4)) !=
                        Number(fieldAt, 4) ||
                    BinaryPrimitives.ReadUInt32BigEndian(encoded.AsSpan(4, 4)) !=
                        Number(fieldAt + 4, 4))
                    throw Bad($"resource key differs at {path}");
            }
            else
            {
                var expected = Number(fieldAt, width);
                if (width <= 4)
                {
                    if (encoded.Length != 4)
                        throw Bad($"scalar width differs at {path}");
                    if (field.ValueKind == "SIGNED" && width < 4)
                    {
                        var sign = 1UL << (width * 8 - 1);
                        if ((expected & sign) != 0)
                            expected |= ulong.MaxValue << (width * 8);
                    }
                    if (BinaryPrimitives.ReadUInt32BigEndian(encoded) !=
                        unchecked((uint)expected))
                        throw Bad($"scalar differs at {path}");
                }
                else if (width != 8 || encoded.Length != 8 ||
                         BinaryPrimitives.ReadUInt64BigEndian(encoded) != expected)
                    throw Bad($"scalar differs at {path}");
            }
            used.Add(field.DtbProperty);
        }

        private void Child(DtbNode node, int at, int blockBase,
            CanonicalFieldProjection field, object? value,
            HashSet<string> used, string path, ContractVersion version)
        {
            var child = node.Children.SingleOrDefault(item =>
                item.Name == field.DtbProperty);
            if (field.ValueKind == "RECORD")
            {
                var nestedAt = checked(at + (int)field.TargetOffset);
                if (value is not IConfigRecord nested)
                {
                    Extent(nestedAt, field.TargetWidth);
                    if (child is not null || bytes.AsSpan(nestedAt,
                            checked((int)field.TargetWidth)).IndexOfAnyExcept((byte)0) >= 0)
                        throw Bad($"absent nested record is not zero at {path}");
                    return;
                }
                if (child is null) throw Bad($"nested record missing at {path}");
                used.Add(field.DtbProperty);
                Record(nested, child, nestedAt, blockBase, path + "/",
                    version);
                return;
            }
            if (field.ValueKind != "LIST")
                throw Bad($"unknown child projection at {path}");
            var (offset, count) = Span(at, field);
            if (count == 0)
            {
                if (child is not null) throw Bad($"empty list has DTB node at {path}");
                return;
            }
            if (child is null || child.Children.Count != count ||
                child.Properties.Count != 0)
                throw Bad($"list count differs at {path}");
            used.Add(field.DtbProperty);
            var start = field.ListStorage == "snapshot_table" ?
                SnapshotTableStart(field, offset, count) :
                checked(blockBase + (int)offset);
            if (at == 0 && blockBase == 0 && image.Tables.Any(item =>
                    item.Name == field.SourceName))
            {
                var table = image.Tables.Single(item =>
                    item.Name == field.SourceName);
                if (offset != table.Offset || count != table.Records.Count)
                    throw Bad($"root table span differs at {path}");
                start = checked((int)table.Offset);
            }
            IConfigRecord[]? records = null;
            if (field.ElementRecordRef is not null)
            {
                if (value is not IEnumerable<IConfigRecord> source)
                    throw Bad($"record list source missing at {path}");
                records = source.ToArray();
                if (records.Length != count)
                    throw Bad($"record list source count differs at {path}");
            }
            for (uint i = 0; i < count; i++)
            {
                var item = child.Children[checked((int)i)];
                if (item.Name != $"entry-{i}")
                    throw Bad($"list order differs at {path}");
                var itemAt = checked(start + (int)checked(i * field.ElementSize));
                if (records is not null)
                {
                    Record(records[checked((int)i)], item, itemAt,
                        blockBase, path + "/" + i + "/", version);
                }
                else
                {
                    if (item.Properties.Count != 1 || item.Children.Count != 0 ||
                        !item.Properties.TryGetValue(field.ElementDtbProperty,
                            out var primitive))
                        throw Bad($"primitive list shape differs at {path}");
                    var width = checked((int)field.ElementSize);
                    var expected = Number(itemAt, width);
                    if (width <= 4 ? primitive.Length != 4 ||
                            BinaryPrimitives.ReadUInt32BigEndian(primitive) != expected :
                        width != 8 || primitive.Length != 8 ||
                            BinaryPrimitives.ReadUInt64BigEndian(primitive) != expected)
                        throw Bad($"primitive list value differs at {path}");
                }
            }
        }

        private int SnapshotTableStart(CanonicalFieldProjection field,
            uint first, uint count)
        {
            var table = image.Tables.Single(item =>
                item.Field.ElementRecordRef == field.ElementRecordRef);
            if (first > table.Records.Count ||
                count > checked((uint)table.Records.Count) - first)
                throw Bad($"snapshot table slice differs {field.SourceFieldKey}");
            return checked((int)(table.Offset + first * field.ElementSize));
        }

        private void Option(DtbNode node, int rowAt,
            ProjectedRecord row, IConfigRecord option,
            HashSet<string> used, string path)
        {
            var optionNode = node.Children.SingleOrDefault(item =>
                item.Name == "options") ?? throw Bad($"options node missing at {path}");
            var offsetField = row.Projection.Fields.Single(item =>
                item.SourceName == "option_offset");
            var sizeField = row.Projection.Fields.Single(item =>
                item.SourceName == "option_size");
            var offset = Number(checked(rowAt + (int)offsetField.TargetOffset), 4);
            var size = Number(checked(rowAt + (int)sizeField.TargetOffset), 4);
            if (offset == 0 || size == 0 || offset > int.MaxValue)
                throw Bad($"option extent missing at {path}");
            Extent((int)offset, checked((uint)size));
            used.Add("options");
            var majorField = row.Projection.Fields.Single(item =>
                item.SourceName == "option_major");
            var minorField = row.Projection.Fields.Single(item =>
                item.SourceName == "option_minor");
            Record(option, optionNode, checked((int)offset),
                checked((int)offset), path, new ContractVersion(
                    checked((ushort)Number(checked(rowAt +
                        (int)majorField.TargetOffset), 2)),
                    checked((ushort)Number(checked(rowAt +
                        (int)minorField.TargetOffset), 2))));
        }

        private (uint Offset, uint Count) Span(int at,
            CanonicalFieldProjection field)
        {
            if (field.CountOffset is not uint countOffset)
                throw Bad($"unpaired span {field.SourceFieldKey}");
            return (checked((uint)Number(checked(at + (int)field.TargetOffset), 4)),
                checked((uint)Number(checked(at + (int)countOffset), 4)));
        }

        private ulong Number(int at, int width)
        {
            Extent(at, checked((uint)width));
            var value = bytes.AsSpan(at, width);
            return width switch
            {
                1 => value[0],
                2 => little ? BinaryPrimitives.ReadUInt16LittleEndian(value) :
                    BinaryPrimitives.ReadUInt16BigEndian(value),
                4 => little ? BinaryPrimitives.ReadUInt32LittleEndian(value) :
                    BinaryPrimitives.ReadUInt32BigEndian(value),
                8 => little ? BinaryPrimitives.ReadUInt64LittleEndian(value) :
                    BinaryPrimitives.ReadUInt64BigEndian(value),
                _ => throw Bad("canonical scalar width is unsupported")
            };
        }

        private void Extent(int at, uint length)
        {
            if (at < 0 || (ulong)at + length > (ulong)bytes.Length)
                throw Bad("canonical C extent is outside the image");
        }
    }

    private static InvalidDataException Bad(string detail) =>
        new($"OSCFG_SCHEMA_VERSION: C/DTB semantic mismatch: {detail}");
}
