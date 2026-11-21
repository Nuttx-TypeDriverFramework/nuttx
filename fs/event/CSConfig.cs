using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Fs.Event;

internal sealed class EventMenu : Menu
{
    public Config<bool> FsNamedEvents { get; private set; } = null!;
    public Config<string> FsNamedEventsVfsPath { get; private set; } = null!;

    internal EventMenu()
    {
        if (Symbols.SchedEvents.Value)
        {
            FsNamedEvents = this.Config<bool>("FS_NAMED_EVENTS")
                .Prompt("Named event group support")
                .Default(false)
                .Help("Include support for named event group.");
        }

        if (FsNamedEvents.Value)
        {
            FsNamedEventsVfsPath = this.Config<string>("FS_NAMED_EVENTS_VFS_PATH")
                .Prompt("Path to event group storage")
                .Default("/var/event")
                .Help("The path to where named event group will exist in the VFS namespace.");
        }
    }
}
