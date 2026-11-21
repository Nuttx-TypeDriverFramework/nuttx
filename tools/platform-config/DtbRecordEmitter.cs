using System.Buffers.Binary;
using System.Text;
using Nuttx.PlatformConfig;
using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig.Compiler;

// Emits fields from the same SourceFieldKey projection as the canonical C
// image. The caller owns the surrounding DT node and table order.
internal sealed class DtbRecordEmitter(AbiSchema schema,
    Func<IConfigRecord, ProjectedRecord> project,
    Func<IDeviceRef<IDeviceRole>, ulong> deviceId,
    Func<ConfigDefaultRef, uint> defaultIndex,
    Func<SpiChipSelectRef, uint> chipSelectId,
    Func<PlatformDefault, IConfigRecord> defaultRoot,
    Func<ResourceDescription, IConfigRecord?> resourceRoot,
    Func<ResourceDescription, ContractVersion> resourceVersion)
{
    private static readonly UTF8Encoding Utf8 = new(false, true);

    internal void WriteFields(DtbWriter writer, IConfigRecord record,
        ContractVersion version)
    {
        var projected = project(record);
        var scalars = CanonicalScalarEncoder.Encode(schema, projected, false,
            deviceId, defaultIndex, chipSelectId);
        foreach (var field in projected.Projection.Fields)
        {
            projected.Values.TryGetValue(field.SourceFieldKey.FieldId, out var value);
            switch (field.DtbMode)
            {
                case "DERIVED":
                    break;
                case "ABI":
                    writer.Property("schema-major", Cell(version.Major));
                    writer.Property("schema-minor", Cell(version.Minor));
                    break;
                case "PROPERTY":
                    WriteProperty(writer, field, value, scalars);
                    break;
                case "NODE":
                    WriteNode(writer, field, value, version);
                    break;
                default:
                    throw Bad($"unknown DTB mode {field.SourceFieldKey}");
            }
        }
        if (record is PlatformDefault entry)
        {
            var option = defaultRoot(entry);
            if (option is not IConfigRecordIdentity identity ||
                identity.SourceKey.RecordId == 0)
                throw Bad("default option ROOT is absent");
            writer.BeginNode("options");
            WriteFields(writer, option,
                new ContractVersion(entry.OptionMajor, entry.OptionMinor));
            writer.EndNode();
        }
        if (record is ResourceDescription resource &&
            resourceRoot(resource) is IConfigRecord resourceOption)
        {
            writer.BeginNode("options");
            WriteFields(writer, resourceOption, resourceVersion(resource));
            writer.EndNode();
        }
    }

    private static void WriteProperty(DtbWriter writer,
        CanonicalFieldProjection field, object? value, byte[] scalars)
    {
        if (value is null)
        {
            if (field.Required) throw Bad($"missing {field.SourceFieldKey}");
            return;
        }
        if (field.DtbProperty.Length == 0)
            throw Bad($"property name missing {field.SourceFieldKey}");
        if (field.ValueKind == "UTF8")
        {
            if (value is not string text || text.Contains('\0'))
                throw Bad($"invalid UTF8 {field.SourceFieldKey}");
            if (text.Length == 0)
            {
                if (field.Required) throw Bad($"empty required UTF8 {field.SourceFieldKey}");
                return;
            }
            var encoded = Utf8.GetBytes(text);
            var terminated = new byte[checked(encoded.Length + 1)];
            encoded.CopyTo(terminated, 0);
            writer.Property(field.DtbProperty, terminated);
            return;
        }
        if (field.ValueKind == "RUNTIME_ONLY")
        {
            var number = Convert.ToUInt64(value);
            if (field.TargetWidth <= 4)
                writer.Property(field.DtbProperty, Cell(checked((uint)number)));
            else if (field.TargetWidth == 8)
            {
                Span<byte> word = stackalloc byte[8];
                BinaryPrimitives.WriteUInt64BigEndian(word, number);
                writer.Property(field.DtbProperty, word);
            }
            else throw Bad($"derived DTB width differs {field.SourceFieldKey}");
            return;
        }
        if (field.ValueKind is not ("UNSIGNED" or "SIGNED" or "BOOL" or "ENUM"))
            throw Bad($"DTB scalar codec missing {field.SourceFieldKey}");
        var offset = checked((int)field.TargetOffset);
        var width = checked((int)field.TargetWidth);
        if (offset > scalars.Length || width > scalars.Length - offset)
            throw Bad($"canonical field outside record {field.SourceFieldKey}");
        var bytes = scalars.AsSpan(offset, width);
        switch (width)
        {
            case 1:
                writer.Property(field.DtbProperty, Cell(field.ValueKind == "SIGNED" ?
                    unchecked((uint)(sbyte)bytes[0]) : bytes[0]));
                break;
            case 2:
                var narrow = BinaryPrimitives.ReadUInt16BigEndian(bytes);
                writer.Property(field.DtbProperty, Cell(field.ValueKind == "SIGNED" ?
                    unchecked((uint)(short)narrow) : narrow));
                break;
            case 4:
            case 8:
                writer.Property(field.DtbProperty, bytes);
                break;
            default:
                throw Bad($"invalid DTB scalar width {field.SourceFieldKey}");
        }
    }

    private void WriteNode(DtbWriter writer, CanonicalFieldProjection field,
        object? value, ContractVersion version)
    {
        if (value is null)
        {
            if (field.Required) throw Bad($"missing {field.SourceFieldKey}");
            return;
        }
        if (field.DtbProperty.Length == 0)
            throw Bad($"node name missing {field.SourceFieldKey}");
        if (field.ValueKind == "RECORD" && value is IConfigRecord child)
        {
            CheckChild(field, child);
            writer.BeginNode(field.DtbProperty);
            WriteFields(writer, child, version);
            writer.EndNode();
            return;
        }
        if (field.ValueKind == "LIST" && value is IEnumerable<IConfigRecord> children)
        {
            var list = children.ToArray();
            if (field.MaximumCountValue != 0 && list.Length > field.MaximumCountValue)
                throw Bad($"DTB list exceeds schema maximum {field.SourceFieldKey}");
            if (list.Length == 0)
            {
                return;
            }
            writer.BeginNode(field.DtbProperty);
            for (var i = 0; i < list.Length; i++)
            {
                CheckChild(field, list[i]);
                writer.BeginNode($"entry-{i}");
                WriteFields(writer, list[i], version);
                writer.EndNode();
            }
            writer.EndNode();
            return;
        }
        if (field.ValueKind == "LIST")
        {
            IEnumerable<ulong> primitive = value switch
            {
                IEnumerable<byte> list => list.Select(item => (ulong)item),
                IEnumerable<ushort> list => list.Select(item => (ulong)item),
                IEnumerable<uint> list => list.Select(item => (ulong)item),
                IEnumerable<ulong> list => list,
                _ => throw Bad($"primitive DTB list missing {field.SourceFieldKey}")
            };
            if (field.ElementValueKind != "UNSIGNED" ||
                field.ElementDtbProperty.Length == 0 ||
                field.ElementSize is not (1 or 2 or 4 or 8))
                throw Bad($"primitive DTB element metadata missing {field.SourceFieldKey}");
            var items = primitive.ToArray();
            if (field.MaximumCountValue != 0 &&
                items.Length > field.MaximumCountValue)
                throw Bad($"DTB list exceeds schema maximum {field.SourceFieldKey}");
            if (items.Length == 0) return;
            writer.BeginNode(field.DtbProperty);
            Span<byte> encoded = stackalloc byte[8];
            for (var i = 0; i < items.Length; i++)
            {
                writer.BeginNode($"entry-{i}");
                if (field.ElementSize <= 4)
                {
                    var maximum = field.ElementSize == 4 ? uint.MaxValue :
                        (1UL << checked((int)field.ElementSize * 8)) - 1;
                    if (items[i] > maximum)
                        throw Bad($"DTB primitive element width overflow {field.SourceFieldKey}");
                    writer.Property(field.ElementDtbProperty,
                        Cell(checked((uint)items[i])));
                }
                else
                {
                    BinaryPrimitives.WriteUInt64BigEndian(encoded, items[i]);
                    writer.Property(field.ElementDtbProperty, encoded);
                }
                writer.EndNode();
            }
            writer.EndNode();
            return;
        }
        throw Bad($"DTB child codec missing {field.SourceFieldKey}");
    }

    private void CheckChild(CanonicalFieldProjection field, IConfigRecord child)
    {
        var projection = project(child).Projection;
        if (field.ElementRecordRef != projection.SourceKey)
            throw Bad($"DTB child record mismatch {field.SourceFieldKey}");
    }

    private static byte[] Cell(uint value)
    {
        var bytes = new byte[4];
        BinaryPrimitives.WriteUInt32BigEndian(bytes, value);
        return bytes;
    }

    private static InvalidDataException Bad(string detail) =>
        new($"OSCFG_SCHEMA_VERSION: {detail}");
}
