using System.Buffers.Binary;
using System.Text;
using Nuttx.PlatformConfig;
using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig.Compiler;

internal sealed record CanonicalTable(string Name,
    CanonicalFieldProjection Field, IReadOnlyList<IConfigRecord> Records,
    uint Offset);
internal sealed record CanonicalImage(byte[] Bytes,
    IReadOnlyList<CanonicalTable> Tables, uint StringOffset,
    uint StringLength, uint OptionOffset, uint OptionLength,
    bool LittleEndian,
    Func<IDeviceRef<IDeviceRole>, ulong> DeviceId,
    Func<ConfigDefaultRef, uint> DefaultIndex,
    Func<SpiChipSelectRef, uint> ChipSelectId);

internal static class CanonicalImageWriter
{
    private static readonly UTF8Encoding Utf8 = new(false, true);

    internal static CanonicalImage Write(AbiSchema schema,
        ConfigContext context, NormalizedGraph graph,
        CanonicalProjector projector, bool littleEndian)
    {
        var ids = graph.DeviceIds.Values.ToDictionary(item =>
            item.StableName, item => item.DeviceId, StringComparer.Ordinal);
        ulong DeviceId(IDeviceRef<IDeviceRole> reference)
        {
            if (reference is not IControlledDeviceRef controlled ||
                !ReferenceEquals(controlled.Authority, context) ||
                !ids.TryGetValue(reference.StableName, out var id))
                throw Bad("foreign or missing typed DeviceRef");
            return id;
        }
        uint DefaultIndex(ConfigDefaultRef reference)
        {
            if (reference is null ||
                !ReferenceEquals(reference.Authority, context) ||
                !graph.DefaultIndices.TryGetValue(reference.Entry,
                    out var index))
                throw Bad("foreign or missing typed default ref");
            return index;
        }
        uint ChipSelectId(SpiChipSelectRef selected) =>
            context.ResolveSpiChipSelect(selected);

        var options = new List<(IConfigRecord Owner, uint RelativeOffset,
            byte[] Bytes)>();
        var optionPool = new List<byte>();
        var optionBuilder = new CanonicalOptionBuilder(schema, projector,
            DeviceId, DefaultIndex, ChipSelectId, littleEndian);
        void AppendOption(IConfigRecord owner, IConfigRecord root,
            ContractVersion version)
        {
            var bytes = optionBuilder.Build(root, version);
            while ((optionPool.Count & 7) != 0) optionPool.Add(0);
            var start = checked((uint)optionPool.Count);
            optionPool.AddRange(bytes);
            options.Add((owner, start, bytes));
        }
        foreach (var entry in graph.Root.Defaults)
        {
            if (!context.DefaultRoots.TryGetValue(entry, out var root))
                throw Bad("canonical default has no typed option ROOT");
            AppendOption(entry, root,
                new ContractVersion(entry.OptionMajor, entry.OptionMinor));
        }
        foreach (var resource in graph.Root.Resources)
        {
            if (resource.Kind == (uint)PlatformResourceKind.Clock) continue;
            if (!context.ResourceRoots.TryGetValue(resource, out var root))
                throw Bad("canonical resource has no typed option ROOT");
            var binding = context.ResourceFacts[resource].OptionBinding;
            if (binding is null)
                throw Bad("canonical resource option binding is absent");
            AppendOption(resource, root, new ContractVersion(
                binding.SchemaMajor, binding.SchemaMinor));
        }

        var rootProjection = graph.Values.Project(graph.Root);
        var tableFields = rootProjection.Projection.Fields.Where(field =>
            field.ValueKind == "LIST" &&
            field.ElementRecordRef is not null).OrderBy(field =>
                field.TargetOffset).ToArray();
        var rows = new Dictionary<string, IConfigRecord[]>(
            StringComparer.Ordinal);
        foreach (var field in tableFields)
        {
            if (!rootProjection.Values.TryGetValue(
                    field.SourceFieldKey.FieldId, out var value) ||
                value is not IEnumerable<IConfigRecord> children)
                throw Bad($"root table missing {field.SourceFieldKey}");
            rows.Add(field.SourceName, children.ToArray());
        }

        var stringValues = new HashSet<string>(StringComparer.Ordinal);
        foreach (var record in rows.Values.SelectMany(item => item))
        {
            var projected = graph.Values.Project(record);
            foreach (var field in projected.Projection.Fields.Where(item =>
                         item.ValueKind == "UTF8"))
            {
                if (projected.Values.TryGetValue(field.SourceFieldKey.FieldId,
                        out var value) && value is string text &&
                    text.Length != 0)
                {
                    if (text.Contains('\0')) throw Bad("embedded NUL string");
                    stringValues.Add(text);
                }
            }
        }
        var orderedStrings = stringValues.OrderBy(item => Utf8.GetBytes(item),
            Comparer<byte[]>.Create((left, right) =>
                left.AsSpan().SequenceCompareTo(right))).ToArray();
        var strings = new List<byte>();
        var stringPositions = new Dictionary<string, uint>(StringComparer.Ordinal);
        foreach (var value in orderedStrings)
        {
            stringPositions.Add(value, checked((uint)strings.Count));
            strings.AddRange(Utf8.GetBytes(value));
            strings.Add(0);
        }

        ulong cursor = rootProjection.Projection.Size;
        uint stringsOffset = 0, optionsOffset = 0;
        var tables = new List<CanonicalTable>();
        foreach (var field in rootProjection.Projection.Fields.OrderBy(item =>
                     item.TargetOffset))
        {
            if (field.SourceName == "strings")
            {
                if (strings.Count != 0)
                {
                    stringsOffset = checked((uint)cursor);
                    cursor = checked(cursor + (ulong)strings.Count);
                }
            }
            else if (field.SourceName == "option_bytes")
            {
                if (optionPool.Count != 0)
                {
                    cursor = Align(cursor, 8);
                    optionsOffset = checked((uint)cursor);
                    cursor = checked(cursor + (ulong)optionPool.Count);
                }
            }
            else if (rows.TryGetValue(field.SourceName, out var records))
            {
                if (records.Length == 0)
                {
                    tables.Add(new(field.SourceName, field, records, 0));
                    continue;
                }
                if (field.ElementSize == 0 || field.ElementAlignment == 0)
                    throw Bad($"root table has no canonical stride {field.SourceFieldKey}");
                cursor = Align(cursor, field.ElementAlignment);
                var at = checked((uint)cursor);
                cursor = checked(cursor + checked((ulong)records.Length *
                    field.ElementSize));
                tables.Add(new(field.SourceName, field, records, at));
            }
        }
        cursor = Align(cursor, 8);
        if (cursor > uint.MaxValue || cursor > int.MaxValue)
            throw Bad("canonical platform extent exceeds u32/host array");
        var image = new byte[(int)cursor];
        if (strings.Count != 0)
            strings.CopyTo(image, checked((int)stringsOffset));
        if (optionPool.Count != 0)
            optionPool.CopyTo(image, checked((int)optionsOffset));
        foreach (var (owner, relative, bytes) in options)
        {
            graph.Values.Set(owner, "option_offset",
                checked(optionsOffset + relative));
            graph.Values.Set(owner, "option_size", checked((uint)bytes.Length));
        }
        graph.Values.Set(graph.Root, "schema_id", PlatformSchemaId(schema));
        graph.Values.Set(graph.Root, "total_size", checked((uint)image.Length));
        WriteRecord(image, 0, graph.Values.Project(graph.Root), schema,
            stringsOffset, checked((uint)strings.Count),
            optionsOffset, checked((uint)optionPool.Count),
            stringPositions, tables,
            littleEndian, DeviceId, DefaultIndex, ChipSelectId);
        foreach (var table in tables)
            for (var i = 0; i < table.Records.Count; i++)
                WriteRecord(image, checked((int)(table.Offset +
                    (uint)i * table.Field.ElementSize)),
                    graph.Values.Project(table.Records[i]), schema,
                    stringsOffset, checked((uint)strings.Count),
                    optionsOffset, checked((uint)optionPool.Count),
                    stringPositions, tables, littleEndian,
                    DeviceId, DefaultIndex, ChipSelectId);
        return new(image, tables, stringsOffset,
            checked((uint)strings.Count), optionsOffset,
            checked((uint)optionPool.Count), littleEndian,
            DeviceId, DefaultIndex, ChipSelectId);
    }

    private static void WriteRecord(byte[] image, int at,
        ProjectedRecord projected, AbiSchema schema,
        uint stringsOffset, uint stringsLength,
        uint optionsOffset, uint optionsLength,
        IReadOnlyDictionary<string, uint> stringPositions,
        IReadOnlyList<CanonicalTable> tables, bool littleEndian,
        Func<IDeviceRef<IDeviceRole>, ulong> deviceId,
        Func<ConfigDefaultRef, uint> defaultIndex,
        Func<SpiChipSelectRef, uint> chipSelectId)
    {
        var scalars = CanonicalScalarEncoder.Encode(schema, projected,
            littleEndian, deviceId, defaultIndex, chipSelectId);
        scalars.CopyTo(image, at);
        foreach (var field in projected.Projection.Fields)
        {
            projected.Values.TryGetValue(field.SourceFieldKey.FieldId,
                out var value);
            var target = checked(at + (int)field.TargetOffset);
            if (field.DtbMode == "ABI")
            {
                Write32(image, target, projected.Projection.Size, littleEndian);
                Write16(image, target + 4, schema.Major, littleEndian);
                Write16(image, target + 6, schema.Minor, littleEndian);
            }
            else if (field.ValueKind == "RUNTIME_ONLY" &&
                     value is not null &&
                     field.SourceName is not ("strings" or "option_bytes"))
                WriteNumber(image, target, field.TargetWidth,
                    Convert.ToUInt64(value), littleEndian);
            else if (field.ValueKind == "UTF8" && value is string text &&
                     text.Length != 0)
            {
                var bytes = Utf8.GetBytes(text);
                Write32(image, target, checked(stringsOffset +
                    stringPositions[text]), littleEndian);
                Write32(image, checked(at + (int)field.CountOffset!.Value),
                    checked((uint)bytes.Length), littleEndian);
            }
            else if (field.ValueKind == "LIST")
            {
                if (field.ListStorage == "snapshot_table")
                {
                    if (value is not uint first ||
                        !projected.Values.TryGetValue(
                            field.PairedCountFieldId, out var rawCount) ||
                        rawCount is not uint count)
                        throw Bad($"snapshot table slice missing {field.SourceFieldKey}");
                    Write32(image, target, first, littleEndian);
                    Write32(image, checked(at + (int)field.CountOffset!.Value),
                        count, littleEndian);
                }
                else
                {
                    var table = tables.Single(item =>
                        item.Name == field.SourceName);
                    Write32(image, target, table.Offset, littleEndian);
                    Write32(image, checked(at + (int)field.CountOffset!.Value),
                        checked((uint)table.Records.Count), littleEndian);
                }
            }
            else if (field.SourceName == "strings")
            {
                Write32(image, target, stringsOffset, littleEndian);
                Write32(image, target + 4, stringsLength, littleEndian);
            }
            else if (field.SourceName == "option_bytes")
            {
                Write32(image, target, optionsOffset, littleEndian);
                Write32(image, target + 4, optionsLength, littleEndian);
            }
        }
    }

    private static uint PlatformSchemaId(AbiSchema schema)
    {
        var owner = schema.Headers.Single(header =>
            header.Path.Replace('\\', '/') ==
            "include/nuttx/typed/platform.h");
        return owner.Constants["OS_PLATFORM_SCHEMA_V1"];
    }

    private static ulong Align(ulong value, uint alignment) =>
        checked((value + alignment - 1) & ~((ulong)alignment - 1));

    private static void WriteNumber(byte[] bytes, int at, uint width,
        ulong value, bool littleEndian)
    {
        switch (width)
        {
            case 1 when value <= byte.MaxValue: bytes[at] = (byte)value; break;
            case 2 when value <= ushort.MaxValue:
                Write16(bytes, at, (ushort)value, littleEndian); break;
            case 4 when value <= uint.MaxValue:
                Write32(bytes, at, (uint)value, littleEndian); break;
            case 8:
                if (littleEndian)
                    BinaryPrimitives.WriteUInt64LittleEndian(bytes.AsSpan(at, 8),
                        value);
                else
                    BinaryPrimitives.WriteUInt64BigEndian(bytes.AsSpan(at, 8),
                        value);
                break;
            default: throw Bad("derived scalar overflows canonical width");
        }
    }

    private static void Write16(byte[] bytes, int at, ushort value,
        bool littleEndian)
    {
        if (littleEndian)
            BinaryPrimitives.WriteUInt16LittleEndian(bytes.AsSpan(at, 2), value);
        else
            BinaryPrimitives.WriteUInt16BigEndian(bytes.AsSpan(at, 2), value);
    }

    private static void Write32(byte[] bytes, int at, uint value,
        bool littleEndian)
    {
        if (littleEndian)
            BinaryPrimitives.WriteUInt32LittleEndian(bytes.AsSpan(at, 4), value);
        else
            BinaryPrimitives.WriteUInt32BigEndian(bytes.AsSpan(at, 4), value);
    }

    private static InvalidDataException Bad(string detail) =>
        new($"OSCFG_SCHEMA_VERSION: {detail}");
}
