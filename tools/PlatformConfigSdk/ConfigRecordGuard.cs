using System.Runtime.CompilerServices;

namespace Nuttx.PlatformConfig;

internal static class ConfigRecordGuard
{
    private sealed class State { internal bool Frozen; }
    private static readonly ConditionalWeakTable<IConfigRecord, State> States = new();

    internal static void ThrowIfFrozen(IConfigRecord record)
    {
        if (States.TryGetValue(record, out var state) && state.Frozen)
            throw new InvalidOperationException("OSCFG_REFERENCE: configuration record is frozen");
    }

    internal static void Freeze(IConfigRecord record) => States.GetOrCreateValue(record).Frozen = true;
}
