using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Rng;

internal sealed class RngMenu : Menu
{
    private static readonly Symbol<bool> UpstreamDevRandom = new("DEV_RANDOM");
    private static readonly Symbol<bool> UpstreamDevUrandomArch = new("DEV_URANDOM_ARCH");

    public Config<bool> OsRng { get; private set; } = null!;
    public Config<int> OsRngSliceBytes { get; private set; } = null!;

    internal RngMenu()
    {
        if (!UpstreamDevRandom.Value && !UpstreamDevUrandomArch.Value)
        {
            OsRng = this.Config<bool>("OS_RNG")
                .Default(false);
        }

        if (OsRng.Value)
        {
            OsRngSliceBytes = this.Config<int>("OS_RNG_SLICE_BYTES")
                .Prompt("RNG hardware preemption slice size (bytes)")
                .Default(256)
                .Range(static () => RuleValue.From("16"), static () => RuleValue.From("4096"))
                .Help("Maximum random bytes extracted per preemption slice in os_rng_fill(). Must be a multiple of 4 bytes.");
        }
    }
}
