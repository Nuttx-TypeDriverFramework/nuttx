using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Imxrt.Imxrt1060Evk;

internal sealed class Imxrt1060EvkMenu : Menu
{
    public enum BootFlash { HyperFlash, QspiFlash }
    public Choice<BootFlash> SelectedBootFlash { get; private set; } = null!;
    public Config<bool> Imxrt1060EvkTouchscreenSwapxy { get; private set; } = null!;

    internal Imxrt1060EvkMenu()
    {
        if (Symbols.ArchBoardImxrt1060Evk.Value)
        {
            SelectedBootFlash = this.Choice<BootFlash>(choice =>
            {
                choice.Prompt("Boot Flash");
                choice.Default(BootFlash.QspiFlash);

                choice.Option(BootFlash.HyperFlash, "IMXRT1060_EVK_HYPER_FLASH", "HYPER Flash");

                choice.Option(BootFlash.QspiFlash, "IMXRT1060_EVK_QSPI_FLASH", "QSPI Flash");
            });

            if (Symbols.InputTouchscreen.Value)
            {
                Imxrt1060EvkTouchscreenSwapxy = this.Config<bool>("IMXRT1060_EVK_TOUCHSCREEN_SWAPXY")
                    .Prompt("IMXRT1060 EVK Touchscreen sway X/Y");
            }
        }
    }
}
