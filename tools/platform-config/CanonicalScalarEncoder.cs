using System.Buffers.Binary;
using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig.Compiler;

internal static class CanonicalScalarEncoder
{
    internal static byte[] Encode(AbiSchema schema, ProjectedRecord record,
        bool littleEndian,
        Func<IDeviceRef<IDeviceRole>, ulong> deviceId,
        Func<ConfigDefaultRef, uint> defaultIndex,
        Func<SpiChipSelectRef, uint> chipSelectId)
    {
        var data = new byte[checked((int)record.Projection.Size)];
        foreach (var field in record.Projection.Fields)
        {
            if (field.ValueKind is "LIST" or "RECORD" or "UTF8" or
                "COUNT_ALIAS" or "RUNTIME_ONLY")
                continue;
            if (!record.Values.TryGetValue(field.SourceFieldKey.FieldId, out var value) || value is null)
            {
                if (field.Required)
                    throw new InvalidDataException($"OSCFG_REFERENCE: missing {field.SourceFieldKey}");
                continue;
            }
            if (value is ResourceKey resourceKey)
            {
                WriteResourceKey(schema, data, field, resourceKey,
                    littleEndian);
                continue;
            }
            var signed = field.ValueKind == "SIGNED";
            var signedValue = signed ? Signed(value) : 0;
            ulong scalar = field.ValueKind switch
            {
                "BOOL" when value is bool flag => flag ? 1UL : 0UL,
                "ENUM" when value.GetType().IsEnum => Convert.ToUInt64(value),
                "ENUM" when value is uint selected => selected,
                "UNSIGNED" => Unsigned(value, deviceId, defaultIndex,
                    chipSelectId),
                "SIGNED" => unchecked((ulong)signedValue),
                _ => throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: unsupported scalar kind {field.ValueKind}")
            };
            if ((ulong)field.TargetOffset + field.TargetWidth > (ulong)data.Length)
                throw new InvalidDataException("OSCFG_SCHEMA_VERSION: field offset outside record");
            var target = data.AsSpan(checked((int)field.TargetOffset), checked((int)field.TargetWidth));
            switch (field.TargetWidth)
            {
                case 1 when signed ? signedValue is >= sbyte.MinValue and <= sbyte.MaxValue : scalar <= byte.MaxValue:
                    target[0] = (byte)scalar;
                    break;
                case 2 when signed ? signedValue is >= short.MinValue and <= short.MaxValue : scalar <= ushort.MaxValue:
                    if (littleEndian) BinaryPrimitives.WriteUInt16LittleEndian(target, (ushort)scalar);
                    else BinaryPrimitives.WriteUInt16BigEndian(target, (ushort)scalar);
                    break;
                case 4 when signed ? signedValue is >= int.MinValue and <= int.MaxValue : scalar <= uint.MaxValue:
                    if (littleEndian) BinaryPrimitives.WriteUInt32LittleEndian(target, (uint)scalar);
                    else BinaryPrimitives.WriteUInt32BigEndian(target, (uint)scalar);
                    break;
                case 8:
                    if (littleEndian) BinaryPrimitives.WriteUInt64LittleEndian(target, scalar);
                    else BinaryPrimitives.WriteUInt64BigEndian(target, scalar);
                    break;
                default:
                    throw new InvalidDataException($"OSCFG_BUDGET: scalar width overflow {field.SourceFieldKey}");
            }
        }
        return data;
    }

    private static void WriteResourceKey(AbiSchema schema, byte[] data,
        CanonicalFieldProjection outer, ResourceKey key,
        bool littleEndian)
    {
        var record = schema.Records.Single(item =>
            item.Name == "os_resource_key");
        if (outer.ValueKind != "UNSIGNED" ||
            outer.TargetWidth != record.Size || record.Size != 8 ||
            (ulong)outer.TargetOffset + record.Size > (ulong)data.Length)
            throw new InvalidDataException(
                $"OSCFG_SCHEMA_VERSION: resource key layout differs {outer.SourceFieldKey}");
        foreach (var (name, value) in new[] {
                     ("kind", key.Kind), ("id", key.Id.Value) })
        {
            var field = record.Fields.Single(item => item.Name == name);
            if (field.Width != 4 || field.Offset > record.Size - 4)
                throw new InvalidDataException(
                    "OSCFG_SCHEMA_VERSION: resource key field layout differs");
            var target = data.AsSpan(checked((int)(outer.TargetOffset +
                field.Offset)), 4);
            if (littleEndian)
                BinaryPrimitives.WriteUInt32LittleEndian(target, value);
            else
                BinaryPrimitives.WriteUInt32BigEndian(target, value);
        }
    }

    private static ulong Unsigned(object value,
        Func<IDeviceRef<IDeviceRole>, ulong> deviceId,
        Func<ConfigDefaultRef, uint> defaultIndex,
        Func<SpiChipSelectRef, uint> chipSelectId) => value switch
    {
        byte number => number,
        ushort number => number,
        uint number => number,
        ulong number => number,
        Hertz unit => unit.Value,
        Nanoseconds unit => unit.Value,
        Bytes unit => unit.Value,
        ResourceId reference => reference.Value,
        BackingId reference => reference.Value,
        ClockOutputId reference => reference.Value,
        ConfigDefaultRef reference => defaultIndex(reference),
        SpiChipSelectRef reference => chipSelectId(reference),
        IDeviceRef<IDeviceRole> reference => deviceId(reference),
        _ => throw new InvalidDataException("OSCFG_SCHEMA_VERSION: unsupported unsigned Host field type")
    };

    private static long Signed(object value) => value switch
    {
        sbyte number => number,
        short number => number,
        int number => number,
        long number => number,
        _ => throw new InvalidDataException("OSCFG_SCHEMA_VERSION: unsupported signed Host field type")
    };
}
