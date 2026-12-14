using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Display;

internal sealed class DisplayMenu : Menu
{
    public Config<bool> OsDisplay { get; private set; } = null!;
    public Config<int> OsDisplayMaxDirtyRects { get; private set; } = null!;

    internal DisplayMenu()
    {
        if (Symbols.OsDma.Value)
        {
            OsDisplay = this.Config<bool>("OS_DISPLAY")
                .Default(false);

            if (OsDisplay.Value)
            {
                OsDisplayMaxDirtyRects = this.Config<int>("OS_DISPLAY_MAX_DIRTY_RECTS")
                    .Prompt("Display dirty-rect full-frame coalescing threshold")
                    .Default(16)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("64"))
                    .Help("Dirty rectangle count above which OS_FAMILY_DISPLAY automatically coalesces cache maintenance into a single full-frame clean.");
            }
        }
    }
}
