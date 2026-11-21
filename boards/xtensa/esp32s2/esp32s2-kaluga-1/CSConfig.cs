using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32s2.Esp32s2Kaluga1;

internal sealed class Esp32s2Kaluga1Menu : Menu
{
    public Config<bool> Esp32s2Touch { get; private set; } = null!;
    public Config<bool> Esp32s2TouchThresholdPosedge { get; private set; } = null!;
    public Config<bool> Esp32s2TouchFilter { get; private set; } = null!;
    public Config<bool> Esp32s2TouchDenoise { get; private set; } = null!;
    public Config<bool> Esp32s2TouchIrq { get; private set; } = null!;
    public Config<int> Esp32s2TouchIrqIntervalMs { get; private set; } = null!;

    internal Esp32s2Kaluga1Menu()
    {
        if (Symbols.ArchBoardEsp32s2Kaluga1.Value)
        {
            Esp32s2Touch = this.Config<bool>("ESP32S2_TOUCH")
                .Prompt("Touch pads")
                .Default(false)
                .Help("Enable ESP32-S2 touch pad support.");

            if (Esp32s2Touch.Value)
            {
                Esp32s2TouchThresholdPosedge = this.Config<bool>("ESP32S2_TOUCH_THRESHOLD_POSEDGE")
                    .Prompt("Touch pad inverted threshold detection")
                    .Default(true)
                    .Help("Detect positive edge of touch pad threshold rather than negative edge.");

                Esp32s2TouchFilter = this.Config<bool>("ESP32S2_TOUCH_FILTER")
                    .Prompt("Touch pad filter")
                    .Default(false)
                    .Help("Enable internal filter for the touch pads.");

                Esp32s2TouchDenoise = this.Config<bool>("ESP32S2_TOUCH_DENOISE")
                    .Prompt("Touch pad denoise")
                    .Default(false)
                    .Help("Enable internal denoise for the touch pads.");

                if (Symbols.ArchIrqbuttons.Value)
                {
                    Esp32s2TouchIrq = this.Config<bool>("ESP32S2_TOUCH_IRQ")
                        .Prompt("Enable touch pad interrupts")
                        .Default(false)
                        .Help("Enable interrupt support for the touch pads.");
                    if (Symbols.Esp32s2TouchIrq.Value)
                    {
                        Symbols.Esp32s2RtcioIrq.Value = true;
                        Symbols.Esp32s2RtTimer.Value = true;
                    }
                }

                if (Esp32s2TouchIrq.Value)
                {
                    Esp32s2TouchIrqIntervalMs = this.Config<int>("ESP32S2_TOUCH_IRQ_INTERVAL_MS")
                        .Prompt("Minimum interrupt interval (ms)")
                        .Default(100)
                        .Help("Minimum interval between touch pad interrupts (in milliseconds).\nAs the RTC interrupts are triggered by level, this interrupt\nwill be constantly set off as long as the touch pad is pressed.\nTo avoid that, we disable the interrupt when it is triggered and\nset a timer for it to be re-enabled.");
                }
            }
        }
    }
}
