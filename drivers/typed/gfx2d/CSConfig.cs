using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Gfx2d;

internal sealed class Gfx2dMenu : Menu
{
    public Config<bool> OsGfx2d { get; private set; } = null!;
    public Config<int> OsGfx2dBatchChunk { get; private set; } = null!;

    internal Gfx2dMenu()
    {
        if (Symbols.OsDma.Value)
        {
            OsGfx2d = this.Config<bool>("OS_GFX2D")
                .Default(false);

            if (OsGfx2d.Value)
            {
                OsGfx2dBatchChunk = this.Config<int>("OS_GFX2D_BATCH_CHUNK")
                    .Prompt("Gfx2d ISR-chained batch chunk size")
                    .Default(16)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("64"))
                    .Help("Pre-resolved hardware ops chained per thread wakeup in os_gfx2d_submit_batch().");
            }
        }
    }
}
