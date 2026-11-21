using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Nrf52.ArduinoNano33bleRev2;

internal sealed class ArduinoNano33bleRev2Menu : Menu
{
    public Config<bool> Arduinonano33blerev2ArduinoBootloader { get; private set; } = null!;

    internal ArduinoNano33bleRev2Menu()
    {
        if (Symbols.ArchBoardArduinoNano33BleRev2.Value)
        {
            Arduinonano33blerev2ArduinoBootloader = this.Config<bool>("ARDUINONANO33BLEREV2_ARDUINO_BOOTLOADER")
                .Prompt("Use Arduino bootloader")
                .Default(true)
                .Help("Use the Arduino bootloader to load the NuttX binary.");
        }
    }
}
