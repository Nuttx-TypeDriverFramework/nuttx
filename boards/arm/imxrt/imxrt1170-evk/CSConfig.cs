using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Imxrt.Imxrt1170Evk;

internal sealed class Imxrt1170EvkMenu : Menu
{
    public enum BootFlash { HyperFlash, QspiFlash }
    public Choice<BootFlash> SelectedBootFlash { get; private set; } = null!;
    public Config<bool> Imxrt1170EvkSdram { get; private set; } = null!;
    public Config<bool> Imxrt1170FlexspiNor { get; private set; } = null!;
    public Config<bool> Imxrt1170FlexspiFram { get; private set; } = null!;

    internal Imxrt1170EvkMenu()
    {
        if (Symbols.ArchBoardImxrt1170Evk.Value)
        {
            SelectedBootFlash = this.Choice<BootFlash>(choice =>
            {
                choice.Prompt("Boot Flash");
                choice.Default(BootFlash.QspiFlash);

                choice.Option(BootFlash.HyperFlash, "IMXRT1170_EVK_HYPER_FLASH", "HYPER Flash");

                choice.Option(BootFlash.QspiFlash, "IMXRT1170_EVK_QSPI_FLASH", "QSPI Flash");
            });

            Imxrt1170EvkSdram = this.Config<bool>("IMXRT1170_EVK_SDRAM")
                .Prompt("Enable SDRAM")
                .Default(false)
                .Help("Activate DCD configuration of SDRAM");
            if (Symbols.Imxrt1170EvkSdram.Value)
            {
                Symbols.ImxrtSemcInitDone.Value = true;
            }

            if (Symbols.ImxrtFlexspi.Value)
            {
                Imxrt1170FlexspiNor = this.Config<bool>("IMXRT1170_FLEXSPI_NOR")
                    .Prompt("Enable FlexSPI NOR Storage")
                    .Default(false);
            }

            if (Symbols.ImxrtFlexspi.Value)
            {
                Imxrt1170FlexspiFram = this.Config<bool>("IMXRT1170_FLEXSPI_FRAM")
                    .Prompt("Enable FlexSPI FRAM Storage")
                    .Default(false);
                if (Symbols.Imxrt1170FlexspiFram.Value)
                {
                    Symbols.Mtd.Value = true;
                }
            }
        }
    }
}
