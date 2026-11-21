using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32.Esp32Lyrat;

internal sealed class Esp32LyratMenu : Menu
{
    public Config<bool> Esp32Touch { get; private set; } = null!;
    public Config<bool> Esp32TouchFilter { get; private set; } = null!;
    public Config<bool> Esp32TouchIrq { get; private set; } = null!;
    public Config<int> Esp32TouchIrqIntervalMs { get; private set; } = null!;

    internal Esp32LyratMenu()
    {
        if (Symbols.ArchBoardEsp32Lyrat.Value)
        {
            Esp32Touch = this.Config<bool>("ESP32_TOUCH")
                .Prompt("Touch pad support")
                .Default(false)
                .Help("Enable ESP32 touch pad support.");

            if (Esp32Touch.Value)
            {
                Esp32TouchFilter = this.Config<bool>("ESP32_TOUCH_FILTER")
                    .Prompt("Enable touch pad IIR filter")
                    .Default(false)
                    .Help("Enable infinite impulse response filter for the touch pads.");
                if (Symbols.Esp32TouchFilter.Value)
                {
                    Symbols.Esp32RtTimer.Value = true;
                }

                if (Symbols.ArchIrqbuttons.Value)
                {
                    Esp32TouchIrq = this.Config<bool>("ESP32_TOUCH_IRQ")
                        .Prompt("Enable touch pad interrupts")
                        .Default(false)
                        .Help("Enable interrupt support for the touch pads.");
                    if (Symbols.Esp32TouchIrq.Value)
                    {
                        Symbols.Esp32RtcioIrq.Value = true;
                        Symbols.Esp32RtTimer.Value = true;
                    }
                }

                if (Esp32TouchIrq.Value)
                {
                    Esp32TouchIrqIntervalMs = this.Config<int>("ESP32_TOUCH_IRQ_INTERVAL_MS")
                        .Prompt("Minimum interrupt interval (ms)")
                        .Default(100)
                        .Help("Minimum interval between touch pad interrupts (in milliseconds).\nAs the RTC interrupts are triggered by level, this interrupt\nwill be constantly set off as long as the touch pad is pressed.\nTo avoid that, we disable the interrupt when it is triggered and\nset a timer for it to be re-enabled.");
                }
            }
        }
    }
}
