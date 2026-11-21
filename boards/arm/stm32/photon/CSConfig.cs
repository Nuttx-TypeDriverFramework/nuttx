using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Photon;

internal sealed class PhotonMenu : Menu
{
    public Config<bool> PhotonDfuBootloader { get; private set; } = null!;
    public Config<bool> PhotonWdg { get; private set; } = null!;
    public Config<bool> PhotonIwdg { get; private set; } = null!;
    public Config<int> PhotonIwdgTimeout { get; private set; } = null!;
    public Config<bool> PhotonWdgThread { get; private set; } = null!;
    public Config<string> PhotonWdgThreadName { get; private set; } = null!;
    public Config<int> PhotonWdgThreadInterval { get; private set; } = null!;
    public Config<int> PhotonWdgThreadPriority { get; private set; } = null!;
    public Config<int> PhotonWdgThreadStacksize { get; private set; } = null!;
    public Config<bool> PhotonWlan { get; private set; } = null!;

    internal PhotonMenu()
    {
        if (Symbols.ArchBoardPhoton.Value)
        {
            PhotonDfuBootloader = this.Config<bool>("PHOTON_DFU_BOOTLOADER")
                .Prompt("Stock photon bootloader support")
                .Help("Build image that can be uploaded using stock DFU bootloader.");
            if (Symbols.PhotonDfuBootloader.Value)
            {
                Symbols.Stm32Dfu.Value = true;
            }

            PhotonWdg = this.Config<bool>("PHOTON_WDG");

            if (Symbols.Stm32Iwdg.Value)
            {
                if (Symbols.Watchdog.Value)
                {
                    PhotonIwdg = this.Config<bool>("PHOTON_IWDG")
                        .Prompt("Photon iwdg kicker support");
                    if (Symbols.PhotonIwdg.Value)
                    {
                        Symbols.PhotonWdg.Value = true;
                    }
                }
            }

            if (PhotonIwdg.Value)
            {
                PhotonIwdgTimeout = this.Config<int>("PHOTON_IWDG_TIMEOUT")
                    .Prompt("Photon iwdg Timeout (ms)")
                    .Default(32000)
                    .Help("Watchdog timeout value in milliseconds.");
            }

            if (PhotonWdg.Value)
            {
                PhotonWdgThread = this.Config<bool>("PHOTON_WDG_THREAD")
                    .Prompt("Watchdog Daemon Thread");

                if (PhotonWdgThread.Value)
                {
                    PhotonWdgThreadName = this.Config<string>("PHOTON_WDG_THREAD_NAME")
                        .Prompt("Watchdog Thread Name")
                        .Default("wdog");

                    PhotonWdgThreadInterval = this.Config<int>("PHOTON_WDG_THREAD_INTERVAL")
                        .Prompt("Watchdog Thread Interval (ms)")
                        .Default(2500);

                    PhotonWdgThreadPriority = this.Config<int>("PHOTON_WDG_THREAD_PRIORITY")
                        .Prompt("Watchdog Thread Priority")
                        .Default(200);

                    PhotonWdgThreadStacksize = this.Config<int>("PHOTON_WDG_THREAD_STACKSIZE")
                        .Prompt("Watchdog Thread Stacksize")
                        .Default(1024);
                }
            }

            if (Symbols.Ieee80211BroadcomFullmacSdio.Value)
            {
                PhotonWlan = this.Config<bool>("PHOTON_WLAN")
                    .Prompt("Enable WLAN chip support");
            }
        }
    }
}
