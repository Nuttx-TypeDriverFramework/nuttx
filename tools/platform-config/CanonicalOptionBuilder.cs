using System.Buffers.Binary;
using System.Text;
using Nuttx.PlatformConfig;
using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig.Compiler;

// Builds one pointer-free option block. All offsets are relative to this
// block, matching the generated target C materializer's ROOT extent checks.
internal sealed class CanonicalOptionBuilder(AbiSchema schema,
    CanonicalProjector projector,
    Func<IDeviceRef<IDeviceRole>, ulong> deviceId,
    Func<ConfigDefaultRef, uint> defaultIndex,
    Func<SpiChipSelectRef, uint> chipSelectId,
    bool littleEndian)
{
    private static readonly UTF8Encoding Utf8 = new(false, true);
    private readonly List<byte> bytes = [];

    internal byte[] Build(IConfigRecord root, ContractVersion version)
    {
        bytes.Clear();
        var projected = projector.Project(root);
        var first = Reserve(projected.Projection.Size,
            projected.Projection.Alignment);
        if (first != 0) throw Bad("option ROOT does not begin at zero");
        Fill(projected, first, version);
        return bytes.ToArray();
    }

    private void Fill(ProjectedRecord record, int at, ContractVersion version)
    {
        var scalar = CanonicalScalarEncoder.Encode(schema, record, littleEndian,
            deviceId, defaultIndex, chipSelectId);
        Patch(at, scalar);
        foreach (var field in record.Projection.Fields)
        {
            record.Values.TryGetValue(field.SourceFieldKey.FieldId, out var value);
            if (field.DtbMode == "ABI")
            {
                var offset = checked(at + (int)field.TargetOffset);
                if (field.TargetWidth != 8 ||
                    (ulong)field.TargetOffset + 8 > record.Projection.Size)
                    throw Bad($"invalid ABI field {field.SourceFieldKey}");
                Write32(offset, record.Projection.Size);
                Write16(offset + 4, version.Major);
                Write16(offset + 6, version.Minor);
                continue;
            }
            if (value is null) continue;
            switch (field.ValueKind)
            {
                case "UTF8":
                    if (value is not string text || text.Contains('\0'))
                        throw Bad($"invalid UTF8 {field.SourceFieldKey}");
                    var utf8 = Utf8.GetBytes(text);
                    if (utf8.Length == 0 && !field.Required) break;
                    if (utf8.Length == 0) throw Bad($"empty required UTF8 {field.SourceFieldKey}");
                    var textAt = Reserve(checked((uint)utf8.Length + 1), 1);
                    Patch(textAt, utf8);
                    WriteSpan(at, field, checked((uint)textAt),
                        checked((uint)utf8.Length));
                    break;
                case "LIST":
                    WriteList(at, field, value, version);
                    break;
                case "RECORD":
                    if (value is not IConfigRecord child)
                        throw Bad($"invalid nested record {field.SourceFieldKey}");
                    var nested = Child(field, child);
                    if (nested.Projection.Size != field.TargetWidth)
                        throw Bad($"nested record width differs {field.SourceFieldKey}");
                    Fill(nested, checked(at + (int)field.TargetOffset), version);
                    break;
                case "UNSIGNED": case "SIGNED": case "ENUM": case "BOOL":
                case "COUNT_ALIAS": case "RUNTIME_ONLY":
                    break;
                default:
                    throw Bad($"canonical option kind unsupported {field.SourceFieldKey}");
            }
        }
    }

    private void WriteList(int ownerAt, CanonicalFieldProjection field,
        object value, ContractVersion version)
    {
        if (value is not IEnumerable<IConfigRecord> children)
        {
            WritePrimitiveList(ownerAt, field, value);
            return;
        }
        var list = children.ToArray();
        if (field.MaximumCountValue != 0 && list.Length > field.MaximumCountValue)
            throw Bad($"list exceeds source maximum {field.SourceFieldKey}");
        if (list.Length == 0)
        {
            WriteSpan(ownerAt, field, 0, 0);
            return;
        }
        var records = list.Select(child => Child(field, child)).ToArray();
        var element = records[0].Projection;
        if (records.Any(record => record.Projection.SourceKey != element.SourceKey ||
            record.Projection.Size != element.Size))
            throw Bad($"list element identity differs {field.SourceFieldKey}");
        var total = checked((ulong)records.Length * element.Size);
        if (total > int.MaxValue) throw Bad("option list exceeds host extent");
        var listAt = Reserve((uint)total, element.Alignment);
        WriteSpan(ownerAt, field, checked((uint)listAt),
            checked((uint)records.Length));
        for (var i = 0; i < records.Length; i++)
            Fill(records[i], checked(listAt + i * (int)element.Size), version);
    }

    private void WritePrimitiveList(int ownerAt,
        CanonicalFieldProjection field, object value)
    {
        IEnumerable<ulong> values = value switch
        {
            IEnumerable<byte> list => list.Select(item => (ulong)item),
            IEnumerable<ushort> list => list.Select(item => (ulong)item),
            IEnumerable<uint> list => list.Select(item => (ulong)item),
            IEnumerable<ulong> list => list,
            _ => throw Bad($"unsupported primitive list {field.SourceFieldKey}")
        };
        if (field.ElementValueKind != "UNSIGNED" ||
            field.ElementSize is not (1 or 2 or 4 or 8) ||
            field.ElementAlignment == 0)
            throw Bad($"primitive list lacks source element layout {field.SourceFieldKey}");
        var items = values.ToArray();
        if (field.MaximumCountValue != 0 && items.Length > field.MaximumCountValue)
            throw Bad($"list exceeds source maximum {field.SourceFieldKey}");
        if (items.Length == 0)
        {
            WriteSpan(ownerAt, field, 0, 0);
            return;
        }
        var total = checked((ulong)items.Length * field.ElementSize);
        if (total > int.MaxValue) throw Bad("primitive list exceeds host extent");
        var start = Reserve((uint)total, field.ElementAlignment);
        Span<byte> encoded = stackalloc byte[8];
        for (var i = 0; i < items.Length; i++)
        {
            var at = checked(start + i * (int)field.ElementSize);
            switch (field.ElementSize)
            {
                case 1 when items[i] <= byte.MaxValue:
                    bytes[at] = (byte)items[i];
                    break;
                case 2 when items[i] <= ushort.MaxValue:
                    Write16(at, (ushort)items[i]);
                    break;
                case 4 when items[i] <= uint.MaxValue:
                    Write32(at, (uint)items[i]);
                    break;
                case 8:
                    if (littleEndian)
                        BinaryPrimitives.WriteUInt64LittleEndian(encoded, items[i]);
                    else
                        BinaryPrimitives.WriteUInt64BigEndian(encoded, items[i]);
                    Patch(at, encoded);
                    break;
                default:
                    throw Bad($"primitive list value exceeds width {field.SourceFieldKey}");
            }
        }
        WriteSpan(ownerAt, field, checked((uint)start),
            checked((uint)items.Length));
    }

    private ProjectedRecord Child(CanonicalFieldProjection field,
        IConfigRecord value)
    {
        var projected = projector.Project(value);
        if (field.ElementRecordRef != projected.Projection.SourceKey)
            throw Bad($"child SourceKey differs {field.SourceFieldKey}");
        return projected;
    }

    private void WriteSpan(int ownerAt, CanonicalFieldProjection field,
        uint offset, uint count)
    {
        if (field.CountOffset is not uint countOffset || ownerAt < 0 ||
            (ulong)field.TargetOffset + 4 > (ulong)(bytes.Count - ownerAt) ||
            (ulong)countOffset + 4 > (ulong)(bytes.Count - ownerAt))
            throw Bad($"unpaired span {field.SourceFieldKey}");
        Write32(checked(ownerAt + (int)field.TargetOffset), offset);
        Write32(checked(ownerAt + (int)countOffset), count);
    }

    private int Reserve(uint size, uint alignment)
    {
        if (alignment == 0 || (alignment & (alignment - 1)) != 0)
            throw Bad("invalid canonical record alignment");
        var aligned = checked(((ulong)bytes.Count + alignment - 1) &
            ~(ulong)(alignment - 1));
        var end = checked(aligned + size);
        if (end > int.MaxValue) throw Bad("option block exceeds host extent");
        while (bytes.Count < (int)end) bytes.Add(0);
        return (int)aligned;
    }

    private void Patch(int at, ReadOnlySpan<byte> source)
    {
        if (at < 0 || source.Length > bytes.Count - at)
            throw Bad("canonical patch escapes option block");
        for (var i = 0; i < source.Length; i++) bytes[at + i] = source[i];
    }

    private void Write16(int at, ushort value)
    {
        Span<byte> encoded = stackalloc byte[2];
        if (littleEndian) BinaryPrimitives.WriteUInt16LittleEndian(encoded, value);
        else BinaryPrimitives.WriteUInt16BigEndian(encoded, value);
        Patch(at, encoded);
    }

    private void Write32(int at, uint value)
    {
        Span<byte> encoded = stackalloc byte[4];
        if (littleEndian) BinaryPrimitives.WriteUInt32LittleEndian(encoded, value);
        else BinaryPrimitives.WriteUInt32BigEndian(encoded, value);
        Patch(at, encoded);
    }

    private static InvalidDataException Bad(string detail) =>
        new($"OSCFG_SCHEMA_VERSION: {detail}");
}
