using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Imxrt.Imxrt1020Evk;

internal sealed class Imxrt1020EvkMenu : Menu
{
    public enum BootFlash { HyperFlash, QspiFlash }
    public Choice<BootFlash> SelectedBootFlash { get; private set; } = null!;
    public Config<bool> Imxrt1020EvkSdram { get; private set; } = null!;
    public Config<bool> HaveLeds { get; private set; } = null!;

    internal Imxrt1020EvkMenu()
    {
        if (Symbols.ArchBoardImxrt1020Evk.Value)
        {
            SelectedBootFlash = this.Choice<BootFlash>(choice =>
            {
                choice.Prompt("Boot Flash");
                choice.Default(BootFlash.HyperFlash);

                choice.Option(BootFlash.HyperFlash, "IMXRT1020_EVK_HYPER_FLASH", "HYPER Flash");

                choice.Option(BootFlash.QspiFlash, "IMXRT1020_EVK_QSPI_FLASH", "QSPI Flash");
            });

            Imxrt1020EvkSdram = this.Config<bool>("IMXRT1020_EVK_SDRAM")
                .Prompt("Enable SDRAM")
                .Default(false)
                .Help("Activate DCD configuration of SDRAM");
            if (Symbols.Imxrt1020EvkSdram.Value)
            {
                Symbols.ImxrtSemcInitDone.Value = true;
            }

            HaveLeds = this.Config<bool>("HAVE_LEDS")
                .Prompt("Have user leds")
                .Default(true);
            if (Symbols.HaveLeds.Value)
            {
                Symbols.ArchHaveLeds.Value = true;
            }
        }
    }
}
