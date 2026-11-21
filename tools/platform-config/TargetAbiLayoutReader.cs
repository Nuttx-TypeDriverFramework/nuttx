using System.Buffers.Binary;

namespace Nuttx.PlatformConfig.Compiler;

internal sealed record TargetAbiExpectedRow(uint Id, ushort Kind, uint ParentId);
internal sealed record TargetAbiRow(ushort Kind, uint Id, uint ParentId,
    uint Size, uint Alignment, uint Offset);
internal sealed record TargetAbiLayout(uint PointerBits, uint U64Alignment,
    bool LittleEndian, IReadOnlyDictionary<uint, TargetAbiRow> Rows)
{
    internal uint Constant(uint id) => Rows.TryGetValue(id, out var row) &&
        row.Kind == 4 ? row.Size :
        throw new InvalidDataException($"OSCFG_BUDGET: TargetAbi constant {id} is missing");
}

// Decodes the target compiler's section; expected IDs and meanings come from
// the pinned SDK registry plus selected owner inventories, never this file.
internal static class TargetAbiLayoutReader
{
    private const uint Magic = 0x594c544e;
    private const uint Sentinel = 0x01020304;
    private const int HeaderBytes = 32;
    private const int RowBytes = 24;

    internal static TargetAbiLayout Read(ReadOnlySpan<byte> data,
        IReadOnlyDictionary<uint, TargetAbiExpectedRow> expected)
    {
        if (data.Length < HeaderBytes) throw Bad("truncated section header");
        var little = BinaryPrimitives.ReadUInt32LittleEndian(data[..4]) == Magic;
        if (!little && BinaryPrimitives.ReadUInt32BigEndian(data[..4]) != Magic)
            throw Bad("wrong section magic");
        if (Word(data, 4, little) != 1 || Word(data, 8, little) != HeaderBytes ||
            Word(data, 12, little) != RowBytes ||
            Word(data, 20, little) != Sentinel)
            throw Bad("unsupported section framing or byte order");
        var count = Word(data, 16, little);
        var pointerBits = Word(data, 24, little);
        var u64Align = Word(data, 28, little);
        if (pointerBits is not (32 or 64) || !PowerOfTwo(u64Align) ||
            (ulong)HeaderBytes + (ulong)count * RowBytes != (ulong)data.Length)
            throw Bad("section extent or target ABI is invalid");
        var rows = new Dictionary<uint, TargetAbiRow>();
        for (var i = 0U; i < count; i++)
        {
            var at = checked(HeaderBytes + (int)i * RowBytes);
            var kind = Half(data, at, little);
            var flags = Half(data, at + 2, little);
            var id = Word(data, at + 4, little);
            var parentId = Word(data, at + 8, little);
            var size = Word(data, at + 12, little);
            var alignment = Word(data, at + 16, little);
            var offset = Word(data, at + 20, little);
            if (flags != 0 || id == 0 || kind is < 1 or > 4 ||
                !expected.TryGetValue(id, out var declared) ||
                declared.Id != id || declared.Kind != kind ||
                declared.ParentId != parentId ||
                !rows.TryAdd(id, new(kind, id, parentId, size, alignment,
                    offset)))
                throw Bad($"unknown, duplicate or mismatched row {id}");
        }
        if (rows.Count != expected.Count)
            throw Bad("selected owner inventory has missing rows");
        foreach (var row in rows.Values)
        {
            switch (row.Kind)
            {
                case 1: // TYPE
                    if (row.ParentId != 0 || row.Size == 0 ||
                        !PowerOfTwo(row.Alignment) || row.Offset != 0)
                        throw Bad($"invalid TYPE row {row.Id}");
                    break;
                case 2: // FIELD
                    if (!rows.TryGetValue(row.ParentId, out var type) ||
                        type.Kind != 1 || row.Size == 0 ||
                        !PowerOfTwo(row.Alignment) ||
                        row.Offset > type.Size || row.Size > type.Size - row.Offset)
                        throw Bad($"invalid FIELD row {row.Id}");
                    break;
                case 3: // POOL
                    if (row.Offset is < 1 or > 4 || row.Size == 0 ||
                        !PowerOfTwo(row.Alignment) ||
                        (row.ParentId == 0 ? row.Size != 1 || row.Alignment != 1 :
                         !rows.TryGetValue(row.ParentId, out var poolType) ||
                         poolType.Kind != 1 || row.Size < poolType.Size ||
                         row.Alignment != poolType.Alignment ||
                         row.Size % row.Alignment != 0))
                        throw Bad($"invalid POOL row {row.Id}");
                    break;
                case 4: // CONSTANT
                    if (row.ParentId != 0 || row.Alignment != 0 ||
                        row.Offset != 0)
                        throw Bad($"invalid CONSTANT row {row.Id}");
                    break;
            }
        }
        if (!rows.TryGetValue(1, out var pointerRow) ||
            !rows.TryGetValue(2, out var alignRow) ||
            pointerRow.Kind != 4 || alignRow.Kind != 4 ||
            pointerRow.Size != pointerBits || alignRow.Size != u64Align)
            throw Bad("target ABI header disagrees with constants");
        return new(pointerBits, u64Align, little, rows);
    }

    private static bool PowerOfTwo(uint value) =>
        value != 0 && (value & (value - 1)) == 0;

    private static uint Word(ReadOnlySpan<byte> data, int at, bool little) =>
        little ? BinaryPrimitives.ReadUInt32LittleEndian(data.Slice(at, 4)) :
            BinaryPrimitives.ReadUInt32BigEndian(data.Slice(at, 4));

    private static ushort Half(ReadOnlySpan<byte> data, int at, bool little) =>
        little ? BinaryPrimitives.ReadUInt16LittleEndian(data.Slice(at, 2)) :
            BinaryPrimitives.ReadUInt16BigEndian(data.Slice(at, 2));

    private static InvalidDataException Bad(string detail) =>
        new($"OSCFG_BUDGET: TargetAbi {detail}");
}
