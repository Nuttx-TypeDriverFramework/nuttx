using System.Runtime.CompilerServices;

namespace Nuttx.PlatformConfig;

internal sealed class ConfigRecordGraph
{
    private sealed class State(PlatformDescription owner)
    {
        internal PlatformDescription Owner { get; } = owner;
        internal bool Attached;
    }

    private readonly ConditionalWeakTable<IConfigRecord, State> states = new();
    private readonly List<IConfigRecord> attachedRoots = [];

    internal void Register(PlatformDescription owner, IConfigRecord record)
    {
        if (states.TryGetValue(record, out var state))
        {
            if (!ReferenceEquals(state.Owner, owner))
                throw new InvalidOperationException("OSCFG_REFERENCE: record belongs to another platform");
            return;
        }
        states.Add(record, new(owner));
    }

    internal bool IsRegistered(PlatformDescription owner, IConfigRecord record) =>
        states.TryGetValue(record, out var state) && ReferenceEquals(state.Owner, owner);

    internal void BindRoot(PlatformDescription owner)
    {
        Register(owner, owner);
        states.GetValue(owner, _ => new State(owner)).Attached = true;
        attachedRoots.Add(owner);
    }

    internal void AttachTree(PlatformDescription owner, IConfigRecord root)
    {
        var records = Walk(root);
        foreach (var record in records)
        {
            if (states.TryGetValue(record, out var state) &&
                (!ReferenceEquals(state.Owner, owner) || state.Attached))
                throw new InvalidOperationException("OSCFG_REFERENCE: foreign or shared mutable record");
        }
        foreach (var record in records)
        {
            var state = states.GetValue(record, _ => new State(owner));
            state.Attached = true;
        }
        attachedRoots.Add(root);
    }

    internal void FreezeAll(PlatformDescription owner)
    {
        if (!attachedRoots.Any(root => ReferenceEquals(root, owner)))
            throw new InvalidOperationException("OSCFG_REFERENCE: platform root is not bound");
        var seen = new HashSet<IConfigRecord>(ReferenceEqualityComparer.Instance);
        foreach (var root in attachedRoots)
        {
            foreach (var record in Walk(root))
            {
                if (!states.TryGetValue(record, out var state) ||
                    !ReferenceEquals(state.Owner, owner) || !state.Attached)
                    throw new InvalidOperationException("OSCFG_REFERENCE: unregistered record in final graph");
                seen.Add(record);
            }
        }
        foreach (var record in seen) ConfigRecordGuard.Freeze(record);
    }

    private static IReadOnlyList<IConfigRecord> Walk(IConfigRecord root)
    {
        var visited = new HashSet<IConfigRecord>(ReferenceEqualityComparer.Instance);
        var active = new HashSet<IConfigRecord>(ReferenceEqualityComparer.Instance);
        var order = new List<IConfigRecord>();
        void Visit(IConfigRecord record)
        {
            if (!active.Add(record))
                throw new InvalidOperationException("OSCFG_REFERENCE: configuration record cycle");
            if (!visited.Add(record))
                throw new InvalidOperationException("OSCFG_REFERENCE: shared mutable child record");
            order.Add(record);
            if (record is IConfigRecordChildren children)
                children.VisitChildren(Visit);
            active.Remove(record);
        }
        Visit(root);
        return order;
    }
}
