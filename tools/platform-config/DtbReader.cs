using System.Buffers.Binary;
using System.Text;

namespace Nuttx.PlatformConfig.Compiler;

internal sealed record DtbNode(string Name, IReadOnlyDictionary<string, byte[]> Properties,
    IReadOnlyList<DtbNode> Children);

internal static class DtbReader
{
    private sealed class Builder(string name)
    {
        internal string Name { get; } = name;
        internal Dictionary<string, byte[]> Properties { get; } = new(StringComparer.Ordinal);
        internal List<Builder> Children { get; } = [];
        internal HashSet<string> ChildNames { get; } = new(StringComparer.Ordinal);
    }

    internal static DtbNode Read(ReadOnlySpan<byte> data, uint maxNodes,
        uint maxDepth, uint maxProperties)
    {
        if (data.Length < 56) throw Bad("truncated FDT header/reservation map");
        if (Header(data, 0) != 0xd00dfeed || Header(data, 20) != 17 ||
            Header(data, 24) != 16 || Header(data, 16) != 40 ||
            data.Slice(40, 16).IndexOfAnyExcept((byte)0) >= 0)
            throw Bad("invalid FDT v17 header/reservation map");
        var total = Header(data, 4);
        var structOffset = Header(data, 8);
        var stringsOffset = Header(data, 12);
        var stringsSize = Header(data, 32);
        var structSize = Header(data, 36);
        if (total > data.Length || structOffset < 56 || structOffset > total ||
            stringsOffset > total || (structOffset & 3) != 0 ||
            stringsOffset < structOffset || structSize > total - structOffset ||
            stringsOffset < structOffset + structSize ||
            stringsSize > total - stringsOffset || stringsOffset + stringsSize != total)
            throw Bad("invalid FDT block extent");
        var structure = data.Slice(checked((int)structOffset), checked((int)structSize));
        var strings = data.Slice(checked((int)stringsOffset), checked((int)stringsSize));
        var position = 0;
        var nodeCount = 0U;
        var propertyCount = 0U;
        var stack = new Stack<Builder>();
        Builder? root = null;
        bool ended = false;
        while (position <= structure.Length - 4)
        {
            var token = ReadWord(structure, ref position);
            if (token == 1)
            {
                var name = ReadString(structure, ref position);
                if (name.Contains('/') || name.Contains('\0'))
                    throw Bad("invalid FDT node name");
                if (++nodeCount > maxNodes || (uint)stack.Count + 1 > maxDepth)
                    throw Bad("FDT node/depth budget exceeded");
                var node = new Builder(name);
                if (stack.Count == 0)
                {
                    if (root is not null || name.Length != 0) throw Bad("invalid FDT root");
                    root = node;
                }
                else
                {
                    var parent = stack.Peek();
                    if (name.Length == 0 || !parent.ChildNames.Add(name))
                        throw Bad("invalid or duplicate child node");
                    parent.Children.Add(node);
                }
                stack.Push(node);
            }
            else if (token == 2)
            {
                if (stack.Count == 0) throw Bad("unmatched FDT end node");
                stack.Pop();
            }
            else if (token == 3)
            {
                if (stack.Count == 0 || position > structure.Length - 8)
                    throw Bad("property outside FDT node");
                var length = ReadWord(structure, ref position);
                var nameOffset = ReadWord(structure, ref position);
                if (nameOffset >= strings.Length ||
                    (nameOffset != 0 && strings[checked((int)nameOffset) - 1] != 0) ||
                    length > structure.Length - position)
                    throw Bad("FDT property extent invalid");
                var namePosition = checked((int)nameOffset);
                var name = ReadString(strings, ref namePosition, pad: false);
                if (name.Length == 0 || name.Any(character => character is < '!' or > '~'))
                    throw Bad("invalid FDT property name");
                if (++propertyCount > maxProperties ||
                    !stack.Peek().Properties.TryAdd(name,
                        structure.Slice(position, checked((int)length)).ToArray()))
                    throw Bad("FDT property budget/duplicate exceeded");
                position = checked(position + (int)length);
                position = Align4(position, structure.Length);
            }
            else if (token == 4)
            {
                continue;
            }
            else if (token == 9)
            {
                if (stack.Count != 0 || root is null || position != structure.Length)
                    throw Bad("invalid FDT end token");
                ended = true;
                break;
            }
            else throw Bad("unknown FDT token");
        }
        if (!ended || root is null) throw Bad("missing FDT end token");
        return Freeze(root);
    }

    private static DtbNode Freeze(Builder source) => new(source.Name,
        source.Properties, source.Children.Select(Freeze).ToArray());

    private static uint Header(ReadOnlySpan<byte> data, int offset) =>
        BinaryPrimitives.ReadUInt32BigEndian(data.Slice(offset, 4));

    private static uint ReadWord(ReadOnlySpan<byte> block, ref int position)
    {
        if (position > block.Length - 4) throw Bad("truncated FDT word");
        var value = BinaryPrimitives.ReadUInt32BigEndian(block.Slice(position, 4));
        position += 4;
        return value;
    }

    private static string ReadString(ReadOnlySpan<byte> block, ref int position,
        bool pad = true)
    {
        var start = position;
        while (position < block.Length && block[position] != 0) position++;
        if (position == block.Length) throw Bad("unterminated FDT string");
        var raw = block.Slice(start, position - start);
        position++;
        if (pad) position = Align4(position, block.Length);
        try { return new UTF8Encoding(false, true).GetString(raw); }
        catch (DecoderFallbackException) { throw Bad("invalid FDT UTF-8 string"); }
    }

    private static int Align4(int value, int limit)
    {
        var aligned = checked((value + 3) & ~3);
        if (aligned > limit) throw Bad("FDT alignment exceeds block");
        return aligned;
    }

    private static InvalidDataException Bad(string detail) =>
        new($"OSCFG_SCHEMA_VERSION: {detail}");
}
