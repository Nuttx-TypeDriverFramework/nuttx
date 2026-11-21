using System.Globalization;
using System.Text.Json;

namespace Nuttx.PlatformConfig.Compiler;

internal sealed record IdentityNode(string StableName, uint FamilyId, uint BindingRole, string HostRole);
internal sealed record IdentityEntry(string StableName, uint FamilyId, uint BindingRole, string HostRole,
    ulong DeviceId, uint DescriptorId, bool Retired);
internal sealed record IdentityTarget(string Soc, string SiliconProfile, string Board, string BoardRevision);
internal sealed record IdentityHistory(ulong ProductId, ulong Revision, IdentityTarget Target, ulong DeviceHighWater,
    uint DescriptorHighWater, IReadOnlyList<IdentityEntry> IdentityMap);

internal static class IdentityAllocator
{
    private const ulong MaxStaticDeviceId = 0x7fff_ffff_ffff_ffffUL;
    private const uint MaxStaticDescriptorId = 0x7fff_ffffU;
    internal static IdentityHistory Assign(ulong productId, ulong revision, IdentityTarget target,
        IReadOnlyList<IdentityNode> nodes, IdentityHistory? baseline)
    {
        if (productId == 0 || revision == 0) throw Error("product and revision must be nonzero");
        if (baseline is not null && (baseline.ProductId != productId ||
            baseline.Target.Soc != target.Soc ||
            baseline.Target.SiliconProfile != target.SiliconProfile ||
            baseline.Target.Board != target.Board)) throw Error("product/target lineage mismatch");
        var current = new Dictionary<string, IdentityNode>(StringComparer.Ordinal);
        foreach (var node in nodes)
        {
            if (string.IsNullOrWhiteSpace(node.StableName) || node.StableName.Contains('\0') ||
                node.HostRole.Length == 0 || !current.TryAdd(node.StableName, node))
                throw Error("duplicate or invalid StableName");
        }
        var history = baseline?.IdentityMap.ToDictionary(e => e.StableName, StringComparer.Ordinal)
            ?? new Dictionary<string, IdentityEntry>(StringComparer.Ordinal);
        var nextDevice = baseline?.DeviceHighWater ?? 0;
        var nextDescriptor = baseline?.DescriptorHighWater ?? 0;
        foreach (var node in nodes.OrderBy(n => System.Text.Encoding.UTF8.GetBytes(n.StableName), ByteArrayComparer.Instance))
        {
            if (history.TryGetValue(node.StableName, out var old))
            {
                if (old.FamilyId != node.FamilyId || old.BindingRole != node.BindingRole || old.HostRole != node.HostRole)
                    throw Error($"role changed for {node.StableName}");
                history[node.StableName] = old with { Retired = false };
            }
            else
            {
                if (nextDevice >= MaxStaticDeviceId || nextDescriptor >= MaxStaticDescriptorId)
                    throw Error("static ID space exhausted");
                history.Add(node.StableName, new(node.StableName, node.FamilyId, node.BindingRole,
                    node.HostRole, ++nextDevice, ++nextDescriptor, false));
            }
        }
        foreach (var old in history.Values.ToArray())
            if (!current.ContainsKey(old.StableName)) history[old.StableName] = old with { Retired = true };
        var map = history.Values.OrderBy(e => System.Text.Encoding.UTF8.GetBytes(e.StableName), ByteArrayComparer.Instance).ToArray();
        Validate(new(productId, revision, target, nextDevice, nextDescriptor, map));
        return new(productId, revision, target, nextDevice, nextDescriptor, map);
    }

    internal static IdentityHistory Read(string path)
    {
        try
        {
            using var doc = JsonDocument.Parse(File.ReadAllText(path));
            var root = doc.RootElement;
            var map = root.GetProperty("identityMap").EnumerateArray().Select(e => new IdentityEntry(
                e.GetProperty("stableName").GetString()!, e.GetProperty("familyId").GetUInt32(),
                e.GetProperty("bindingRole").GetUInt32(), e.GetProperty("hostRole").GetString()!,
                Decimal(e.GetProperty("deviceId")), e.GetProperty("descriptorId").GetUInt32(),
                e.GetProperty("retired").GetBoolean())).ToArray();
            var target = root.GetProperty("target");
            var result = new IdentityHistory(Decimal(root.GetProperty("productId")), Decimal(root.GetProperty("revision")),
                new(target.GetProperty("soc").GetString()!, target.GetProperty("siliconProfile").GetString()!,
                    target.GetProperty("board").GetString()!, target.GetProperty("boardRevision").GetString()!),
                Decimal(root.GetProperty("deviceHighWater")), root.GetProperty("descriptorHighWater").GetUInt32(), map);
            Validate(result);
            return result;
        }
        catch (Exception error) when (error is JsonException or KeyNotFoundException or
            InvalidOperationException or FormatException or OverflowException)
        {
            throw Error($"invalid baseline: {error.Message}");
        }
    }

    internal static void WriteFields(Utf8JsonWriter writer, IdentityHistory history)
    {
        Validate(history);
        writer.WriteString("productId", history.ProductId.ToString(CultureInfo.InvariantCulture));
        writer.WriteString("revision", history.Revision.ToString(CultureInfo.InvariantCulture));
        writer.WritePropertyName("target");
        writer.WriteStartObject();
        writer.WriteString("soc", history.Target.Soc);
        writer.WriteString("siliconProfile", history.Target.SiliconProfile);
        writer.WriteString("board", history.Target.Board);
        writer.WriteString("boardRevision", history.Target.BoardRevision);
        writer.WriteEndObject();
        writer.WriteString("deviceHighWater", history.DeviceHighWater.ToString(CultureInfo.InvariantCulture));
        writer.WriteNumber("descriptorHighWater", history.DescriptorHighWater);
        writer.WritePropertyName("identityMap");
        writer.WriteStartArray();
        foreach (var entry in history.IdentityMap)
        {
            writer.WriteStartObject();
            writer.WriteString("stableName", entry.StableName);
            writer.WriteNumber("familyId", entry.FamilyId);
            writer.WriteNumber("bindingRole", entry.BindingRole);
            writer.WriteString("hostRole", entry.HostRole);
            writer.WriteString("deviceId", entry.DeviceId.ToString(CultureInfo.InvariantCulture));
            writer.WriteNumber("descriptorId", entry.DescriptorId);
            writer.WriteBoolean("retired", entry.Retired);
            writer.WriteEndObject();
        }
        writer.WriteEndArray();
    }

    internal static void ValidateSwitchSet(IEnumerable<IdentityHistory> histories)
    {
        var nameToIds = new Dictionary<string, (ulong Device, uint Descriptor, uint Family, uint Role, string HostRole)>(StringComparer.Ordinal);
        var idToName = new Dictionary<ulong, string>();
        var descriptorToName = new Dictionary<uint, string>();
        ulong? product = null;
        IdentityTarget? target = null;
        foreach (var history in histories)
        {
            Validate(history);
            if (product is not null && product != history.ProductId) throw Error("switch set product mismatch");
            if (target is not null && (target.Soc != history.Target.Soc ||
                target.SiliconProfile != history.Target.SiliconProfile ||
                target.Board != history.Target.Board)) throw Error("switch set target lineage mismatch");
            product = history.ProductId;
            target = history.Target;
            foreach (var e in history.IdentityMap)
            {
                var identity = (e.DeviceId, e.DescriptorId, e.FamilyId, e.BindingRole, e.HostRole);
                if (nameToIds.TryGetValue(e.StableName, out var previous) && previous != identity)
                    throw Error($"independent history for {e.StableName}");
                if (idToName.TryGetValue(e.DeviceId, out var deviceName) && deviceName != e.StableName ||
                    descriptorToName.TryGetValue(e.DescriptorId, out var descriptorName) && descriptorName != e.StableName)
                    throw Error($"cross-branch ID collision for {e.StableName}");
                nameToIds[e.StableName] = identity;
                idToName[e.DeviceId] = e.StableName;
                descriptorToName[e.DescriptorId] = e.StableName;
            }
        }
    }

    private static void Validate(IdentityHistory history)
    {
        if (history.ProductId == 0 || history.Revision == 0 ||
            string.IsNullOrEmpty(history.Target.Soc) || string.IsNullOrEmpty(history.Target.Board) ||
            string.IsNullOrEmpty(history.Target.SiliconProfile) ||
            history.DeviceHighWater > MaxStaticDeviceId ||
            history.DescriptorHighWater > MaxStaticDescriptorId)
            throw Error("zero product/revision/target or static range overflow");
        var names = new HashSet<string>(StringComparer.Ordinal);
        var devices = new HashSet<ulong>();
        var descriptors = new HashSet<uint>();
        foreach (var e in history.IdentityMap)
        {
            if (string.IsNullOrWhiteSpace(e.StableName) || e.HostRole.Length == 0 ||
                !names.Add(e.StableName) || e.DeviceId == 0 || e.DescriptorId == 0 ||
                !devices.Add(e.DeviceId) || !descriptors.Add(e.DescriptorId) ||
                e.DeviceId > history.DeviceHighWater || e.DescriptorId > history.DescriptorHighWater)
                throw Error("invalid bidirectional map or high water");
        }
    }

    private static ulong Decimal(JsonElement value) =>
        ulong.TryParse(value.GetString(), NumberStyles.None, CultureInfo.InvariantCulture, out var number)
            ? number : throw Error("invalid decimal identity");

    private static InvalidDataException Error(string detail) => new($"OSCFG_IDENTITY_CONFLICT: {detail}");

    private sealed class ByteArrayComparer : IComparer<byte[]>
    {
        internal static readonly ByteArrayComparer Instance = new();
        public int Compare(byte[]? x, byte[]? y) => (x ?? []).AsSpan().SequenceCompareTo(y ?? []);
    }
}
