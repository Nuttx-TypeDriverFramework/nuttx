using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Queue;

internal sealed class QueueMenu : Menu
{
    public Config<bool> LibcInlineQueue { get; private set; } = null!;

    internal QueueMenu()
    {
        LibcInlineQueue = this.Config<bool>("LIBC_INLINE_QUEUE")
            .Prompt("Inline queue list to improve the performance")
            .Default(static () => !Symbols.DefaultSmall.Value)
            .Help("Inline queue list to improve the performance");
    }
}
