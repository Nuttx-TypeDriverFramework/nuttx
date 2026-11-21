using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Imxrt.Imxrt1064Evk;

internal sealed class Imxrt1064EvkMenu : Menu
{
    public enum BootFlash { HyperFlash, QspiFlash }
    public Choice<BootFlash> SelectedBootFlash { get; private set; } = null!;
    public Config<bool> Imxrt1064EvkSdram { get; private set; } = null!;
    public Config<bool> Imxrt1064EvkTouchscreenSwapxy { get; private set; } = null!;

    internal Imxrt1064EvkMenu()
    {
        if (Symbols.ArchBoardImxrt1064Evk.Value)
        {
            SelectedBootFlash = this.Choice<BootFlash>(choice =>
            {
                choice.Prompt("Boot Flash");
                choice.Default(BootFlash.QspiFlash);

                choice.Option(BootFlash.HyperFlash, "IMXRT1064_EVK_HYPER_FLASH", "HYPER Flash");

                choice.Option(BootFlash.QspiFlash, "IMXRT1064_EVK_QSPI_FLASH", "QSPI Flash");
            });

            Imxrt1064EvkSdram = this.Config<bool>("IMXRT1064_EVK_SDRAM")
                .Prompt("Enable SDRAM")
                .Default(false)
                .Help("Activate DCD configuration of SDRAM");
            if (Symbols.Imxrt1064EvkSdram.Value)
            {
                Symbols.ImxrtSemcInitDone.Value = true;
            }

            if (Symbols.InputTouchscreen.Value)
            {
                Imxrt1064EvkTouchscreenSwapxy = this.Config<bool>("IMXRT1064_EVK_TOUCHSCREEN_SWAPXY")
                    .Prompt("IMXRT1064 EVK Touchscreen sway X/Y");
            }
        }
    }
}
