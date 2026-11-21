using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.NucleoF302r8;

internal sealed class NucleoF302r8Menu : Menu
{
    public Config<bool> Nucleof302r8Highpri { get; private set; } = null!;
    public Config<bool> Nucleof302r8Rs485Waveshare { get; private set; } = null!;
    public Config<int> NucleoF302r8Qetimer { get; private set; } = null!;

    internal NucleoF302r8Menu()
    {
        if (Symbols.ArchBoardNucleoF302r8.Value)
        {
            Nucleof302r8Highpri = this.Config<bool>("NUCLEOF302R8_HIGHPRI")
                .Prompt("High priority interrupt test")
                .Default(false);

            Nucleof302r8Rs485Waveshare = this.Config<bool>("NUCLEOF302R8_RS485_WAVESHARE")
                .Prompt("Map USART1 pins to match RS485 CAN Waveshare shield")
                .Default(false);

            if (Symbols.SensorsQencoder.Value)
            {
                NucleoF302r8Qetimer = this.Config<int>("NUCLEO_F302R8_QETIMER")
                    .Prompt("Timer to use with QE encoder")
                    .Default(2);
            }
        }
    }
}
