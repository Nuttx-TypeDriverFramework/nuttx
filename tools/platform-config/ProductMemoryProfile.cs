using System.Text.Json;

namespace Nuttx.PlatformConfig.Compiler;

internal sealed record ProductMemoryProfile(ulong PoolBytes, uint MaxMappings,
    IReadOnlyList<PoolClassInput> Classes)
{
    internal static ProductMemoryProfile? Read(JsonElement profile,
        bool memoryCompiled, bool hasSelectedDmaRoute)
    {
        if (!profile.TryGetProperty("Pools", out var pools) ||
            pools.ValueKind != JsonValueKind.Array || pools.GetArrayLength() > 1 ||
            (memoryCompiled && pools.GetArrayLength() != 1) ||
            (!memoryCompiled && pools.GetArrayLength() != 0))
            throw Bad("Pools[] must match selected platform memory service");
        if (!memoryCompiled) return null;
        var root = pools[0];
        Exact(root, "Pools[0]", "PoolBytes", "MaxMappings", "PoolClasses");
        var bytes = root.TryGetProperty("PoolBytes", out var rawBytes) &&
            rawBytes.ValueKind == JsonValueKind.Number && rawBytes.TryGetUInt64(out var number)
                ? number : throw Bad("invalid Pools[0].PoolBytes");
        var mappings = PositiveOrZero(root, "MaxMappings");
        if (!root.TryGetProperty("PoolClasses", out var array) ||
            array.ValueKind != JsonValueKind.Array)
            throw Bad("Pools[0].PoolClasses must be an array");
        if (array.GetArrayLength() > 32 || mappings > 1024)
            throw Bad("Pools[0] exceeds 32 classes or 1024 mappings");
        var classes = new List<PoolClassInput>();
        foreach (var item in array.EnumerateArray())
        {
            var sourceIndex = classes.Count;
            var sourcePath = $"Pools[0].PoolClasses[{sourceIndex}]";
            Exact(item, sourcePath, "BlockBytes", "BlockCount", "PlacementBackingId",
                "PermittedPathIds");
            if (!item.TryGetProperty("PermittedPathIds", out var paths) ||
                paths.ValueKind != JsonValueKind.Array ||
                paths.GetArrayLength() == 0)
                throw Bad($"{sourcePath} needs permitted paths");
            var ids = paths.EnumerateArray().Select((value, index) =>
                value.ValueKind == JsonValueKind.Number &&
                value.TryGetUInt32(out var id) && id != 0 ? (Id: id, SourceIndex: index) :
                throw Bad($"invalid {sourcePath}.PermittedPathIds[{index}]")).OrderBy(value => value.Id).ToArray();
            if (ids.Select(value => value.Id).Distinct().Count() != ids.Length)
                throw Bad($"duplicate {sourcePath}.PermittedPathIds");
            classes.Add(new(Positive(item, "BlockBytes", sourcePath),
                Positive(item, "BlockCount", sourcePath),
                Positive(item, "PlacementBackingId", sourcePath),
                ids.Select(value => value.Id).ToArray(), sourceIndex,
                ids.Select(value => value.SourceIndex).ToArray()));
        }
        classes = classes.OrderBy(item => item.BackingId)
            .ThenBy(item => item.BlockBytes)
            .ThenBy(item => string.Join(",", item.PermittedPathIds
                .Select(id => id.ToString("D10")))).ToList();
        for (var i = 1; i < classes.Count; i++)
            if (classes[i].BackingId == classes[i - 1].BackingId &&
                classes[i].BlockBytes == classes[i - 1].BlockBytes &&
                classes[i].PermittedPathIds.SequenceEqual(
                    classes[i - 1].PermittedPathIds))
                throw Bad($"duplicate Pools[0].PoolClasses[{classes[i].SourceIndex}] tuple");
        if (hasSelectedDmaRoute ? classes.Count == 0 || bytes == 0 ||
            mappings == 0 : classes.Count != 0 || bytes != 0 || mappings != 0)
            throw Bad("DMA pool and selected route disagree");
        return new(bytes, mappings, classes);
    }

    private static uint Positive(JsonElement item, string name, string path)
    {
        if (!item.TryGetProperty(name, out var raw) || raw.ValueKind != JsonValueKind.Number ||
            !raw.TryGetUInt32(out var value) || value == 0)
            throw Bad($"{path}.{name} must be a positive u32");
        return value;
    }

    private static uint PositiveOrZero(JsonElement item, string name) =>
        item.TryGetProperty(name, out var value) &&
        value.ValueKind == JsonValueKind.Number && value.TryGetUInt32(out var number)
            ? number : throw Bad($"invalid {name}");

    private static void Exact(JsonElement item, string path, params string[] names)
    {
        if (item.ValueKind != JsonValueKind.Object ||
            item.EnumerateObject().Select(property => property.Name)
                .Order(StringComparer.Ordinal)
                .SequenceEqual(names.Order(StringComparer.Ordinal)) == false)
            throw Bad($"{path}: unknown or missing memory profile field");
    }

    private static InvalidDataException Bad(string detail) =>
        new($"OSCFG_BUDGET: {detail}");
}
