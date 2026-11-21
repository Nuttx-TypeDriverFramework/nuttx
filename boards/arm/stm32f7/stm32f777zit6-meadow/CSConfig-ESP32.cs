using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f7.Stm32f777zit6Meadow;

internal sealed class Stm32f777zit6MeadowESP32Menu : Menu
{
    public Config<bool> MeadowEspcpManager { get; private set; } = null!;
    public Config<bool> MeadowEspcpUseExternalEsp32Board { get; private set; } = null!;
    public Config<bool> MeadowEspcpResetEsp32AtStartup { get; private set; } = null!;

    internal Stm32f777zit6MeadowESP32Menu()
    {
        MeadowEspcpManager = this.Config<bool>("MEADOW_ESPCP_MANAGER")
            .Prompt("Enable ESP32 Coprocessor")
            .Default(true)
            .Help("Enable or disable ESP32 coprocessor support.");

        if (MeadowEspcpManager.Value)
        {
            MeadowEspcpUseExternalEsp32Board = this.Config<bool>("MEADOW_ESPCP_USE_EXTERNAL_ESP32_BOARD")
                .Prompt("Use external ESP32 chip")
                .Default(false)
                .Help("Use an external ESP32 for debugging purposes.");

            MeadowEspcpResetEsp32AtStartup = this.Config<bool>("MEADOW_ESPCP_RESET_ESP32_AT_STARTUP")
                .Prompt("Reset the ESP32 at startup?")
                .Default(true)
                .Help("Should the ESP32 be reset as part of the startup process.  The default for production\nis \"Y\".  For development it is sometimes necessary to attach a debugger to the ESP32\nand in this case resetting the chip interferes with debugging.\n\nFor debugging set this to Y\nFor production set this to N (default).");
        }
    }
}
