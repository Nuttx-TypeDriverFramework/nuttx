using Nuttx.PlatformConfig;
using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig.Compiler;

internal static class GrossInternalBudgetCompiler
{
    internal static ResourceBudgets Compile(AbiSchema schema,
        PlatformMemoryTopology topology,
        IReadOnlyList<LinkerMemoryWindow> linker)
    {
        var owners = schema.Headers.Where(header =>
            header.Path.Replace('\\', '/') ==
            "include/nuttx/typed/memory.h").ToArray();
        if (owners.Length != 1 ||
            !owners[0].Constants.TryGetValue("OS_MEMORY_RAM", out var ram) ||
            !owners[0].Constants.TryGetValue("OS_MEMORY_READY", out var ready) ||
            !owners[0].Constants.TryGetValue("OS_MASTER_CPU", out var cpu) ||
            !owners[0].Constants.TryGetValue("OS_MEM_READ", out var read) ||
            !owners[0].Constants.TryGetValue("OS_MEM_WRITE", out var write))
            throw Bad("selected memory identity constants are missing");
        var regions = topology.Regions.ToDictionary(region => region.Id);
        var masters = topology.Masters.ToDictionary(master => master.Id);
        var intervals = new Dictionary<uint, List<(ulong Start, ulong End)>>();
        foreach (var view in topology.Views)
        {
            if (!regions.TryGetValue(view.BackingId, out var region) ||
                !masters.TryGetValue(view.MasterId, out var master) ||
                region.Kind != ram || region.Readiness != ready ||
                master.Kind != cpu || view.Length == 0 ||
                !topology.Edges.Any(edge => edge.MasterId == view.MasterId &&
                    edge.ViewId == view.Id && edge.Known != 0 &&
                    (edge.Access & (read | write)) == (read | write)) ||
                view.AddressBase > ulong.MaxValue - view.Length ||
                view.BackingOffset > region.Length ||
                view.Length > region.Length - view.BackingOffset)
                continue;
            var viewEnd = checked(view.AddressBase + view.Length);
            foreach (var window in linker.Where(item =>
                         item.Permissions.Contains('w')))
            {
                var windowEnd = checked(window.Origin + window.Length);
                var first = Math.Max(view.AddressBase, window.Origin);
                var last = Math.Min(viewEnd, windowEnd);
                if (first >= last) continue;
                var backingFirst = checked(view.BackingOffset +
                    (first - view.AddressBase));
                var backingLast = checked(backingFirst + (last - first));
                if (!intervals.TryGetValue(view.BackingId, out var set))
                    intervals.Add(view.BackingId, set = []);
                set.Add((backingFirst, backingLast));
            }
        }
        ulong total = 0;
        foreach (var set in intervals.Values)
        {
            var sorted = set.OrderBy(item => item.Start)
                .ThenBy(item => item.End).ToArray();
            ulong first = 0, last = 0;
            var held = false;
            foreach (var interval in sorted)
            {
                if (!held)
                {
                    first = interval.Start;
                    last = interval.End;
                    held = true;
                }
                else if (interval.Start <= last)
                    last = Math.Max(last, interval.End);
                else
                {
                    total = checked(total + last - first);
                    first = interval.Start;
                    last = interval.End;
                }
            }
            if (held) total = checked(total + last - first);
        }
        if (total is 0 or > uint.MaxValue)
            throw Bad("selected BootOnly/linker intersection has no bounded IC RAM");
        return new((uint)total);
    }

    private static InvalidDataException Bad(string detail) =>
        new($"OSCFG_BUDGET: {detail}");
}
