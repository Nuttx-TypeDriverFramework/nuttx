using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Imxrt.Imxrt1050Evk;

internal sealed class Imxrt1050EvkMenu : Menu
{
    public enum BootFlash { HyperFlash, QspiFlash }
    public Choice<BootFlash> SelectedBootFlash { get; private set; } = null!;
    public Config<bool> Imxrt1050EvkSdram { get; private set; } = null!;

    internal Imxrt1050EvkMenu()
    {
        if (Symbols.ArchBoardImxrt1050Evk.Value)
        {
            SelectedBootFlash = this.Choice<BootFlash>(choice =>
            {
                choice.Prompt("Boot Flash");
                choice.Default(BootFlash.HyperFlash);

                choice.Option(BootFlash.HyperFlash, "IMXRT1050_EVK_HYPER_FLASH", "HYPER Flash");

                choice.Option(BootFlash.QspiFlash, "IMXRT1050_EVK_QSPI_FLASH", "QSPI Flash");
            });

            Imxrt1050EvkSdram = this.Config<bool>("IMXRT1050_EVK_SDRAM")
                .Prompt("Enable SDRAM")
                .Default(false)
                .Help("Activate DCD configuration of SDRAM");
            if (Symbols.Imxrt1050EvkSdram.Value)
            {
                Symbols.ImxrtSemcInitDone.Value = true;
            }
        }
    }
}
