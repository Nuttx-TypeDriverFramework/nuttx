using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Emw3162;

internal sealed class Emw3162Menu : Menu
{
    public Config<bool> Emw3162Wlan { get; private set; } = null!;

    internal Emw3162Menu()
    {
        if (Symbols.ArchBoardEmw3162.Value)
        {
            if (Symbols.Ieee80211BroadcomFullmacSdio.Value)
            {
                Emw3162Wlan = this.Config<bool>("EMW3162_WLAN")
                    .Prompt("Enable WLAN chip support");
            }
        }
    }
}
