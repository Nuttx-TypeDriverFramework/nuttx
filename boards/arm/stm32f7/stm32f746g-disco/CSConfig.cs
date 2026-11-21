using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f7.Stm32f746gDisco;

internal sealed class Stm32f746gDiscoMenu : Menu
{
    public Config<bool> Stm32f746gdiscoFlash { get; private set; } = null!;
    public Config<bool> Stm32f746gdiscoTouchscreenSwapxy { get; private set; } = null!;

    internal Stm32f746gDiscoMenu()
    {
        if (Symbols.ArchBoardStm32f746gDisco.Value)
        {
            Stm32f746gdiscoFlash = this.Config<bool>("STM32F746GDISCO_FLASH")
                .Prompt("MTD driver for external 16Mbyte N25Q128A FLASH on QSPI port")
                .Default(false)
                .Help("Configures an MTD device for use with the onboard flash");
            if (Symbols.Stm32f746gdiscoFlash.Value)
            {
                Symbols.Mtd.Value = true;
                Symbols.MtdN25qxxx.Value = true;
                Symbols.MtdSmart.Value = true;
                Symbols.FsSmartfs.Value = true;
                Symbols.Stm32Qspi.Value = true;
                Symbols.MtdByteWrite.Value = true;
            }

            if (Symbols.InputTouchscreen.Value)
            {
                Stm32f746gdiscoTouchscreenSwapxy = this.Config<bool>("STM32F746GDISCO_TOUCHSCREEN_SWAPXY")
                    .Prompt("STM32F746G DISCO Touchscreen sway X/Y");
            }
        }
    }
}
