using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Sam34.ArduinoDue;

internal sealed class ArduinoDueMenu : Menu
{
    public Config<bool> AdruinoDueRev3 { get; private set; } = null!;
    public Config<bool> ArduinoItheadTft { get; private set; } = null!;

    internal ArduinoDueMenu()
    {
        if (Symbols.ArchBoardArduinoDue.Value)
        {
            AdruinoDueRev3 = this.Config<bool>("ADRUINO_DUE_REV3")
                .Prompt("Rev 3")
                .Default(false)
                .Help("This port was performed on the Aduino Due Rev 2 board.  Differences\nwith the Arduino Due Rev 3 board have been reported.  This selection\nwill enable work arounds specifically for the Rev 3 board.");

            ArduinoItheadTft = this.Config<bool>("ARDUINO_ITHEAD_TFT")
                .Prompt("ITEAD 2.4 inch TFT w/Touch")
                .Default(false)
                .Help("Select this option if you have the ITEAD 2.4\" TFT module installed.\nThis will enable support for the peripherals on that module\nincluding the SD card, TFT LCD, and touchscreen controller.");
        }
    }
}
