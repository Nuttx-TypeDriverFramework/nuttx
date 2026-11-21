using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Nrf52.ArduinoNano33ble;

internal sealed class ArduinoNano33bleMenu : Menu
{
    public Config<bool> Arduinonano33bleArduinoBootloader { get; private set; } = null!;

    internal ArduinoNano33bleMenu()
    {
        if (Symbols.ArchBoardArduinoNano33Ble.Value)
        {
            Arduinonano33bleArduinoBootloader = this.Config<bool>("ARDUINONANO33BLE_ARDUINO_BOOTLOADER")
                .Prompt("Use Arduino bootloader")
                .Default(true)
                .Help("Use the Arduino bootloader to load the NuttX binary.");
        }
    }
}
