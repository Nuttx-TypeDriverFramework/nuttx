using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.NucleoG431rb;

internal sealed class NucleoG431rbMenu : Menu
{
    public enum PllClockSource { Hsi, Hse }
    public Choice<PllClockSource> SelectedPllClockSource { get; private set; } = null!;
    public Config<int> NucleoG431rbQetimer { get; private set; } = null!;

    internal NucleoG431rbMenu()
    {
        if (Symbols.ArchBoardNucleoG431rb.Value)
        {
            SelectedPllClockSource = this.Choice<PllClockSource>(choice =>
            {
                choice.Prompt("PLL Clock source");
                choice.Default(PllClockSource.Hsi);

                choice.Option(PllClockSource.Hsi, "BOARD_NUCLEO_G431RB_USE_HSI", "HSI");

                choice.Option(PllClockSource.Hse, "BOARD_NUCLEO_G431RB_USE_HSE", "HSE");
            });

            if (Symbols.SensorsQencoder.Value)
            {
                NucleoG431rbQetimer = this.Config<int>("NUCLEO_G431RB_QETIMER")
                    .Prompt("Timer to use with QE encoder")
                    .Default(2);
            }
        }
    }
}
