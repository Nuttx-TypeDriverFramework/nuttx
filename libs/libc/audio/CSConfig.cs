using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Audio;

internal sealed class AudioMenu : Menu
{

    internal AudioMenu()
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Audio.Libsrc.LibsrcMenu>();
    }
}
