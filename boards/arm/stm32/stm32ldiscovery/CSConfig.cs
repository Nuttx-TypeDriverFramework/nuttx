using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm32ldiscovery;

internal sealed class Stm32ldiscoveryMenu : Menu
{
    public Config<int> Stm32ldiscoQetimer { get; private set; } = null!;

    internal Stm32ldiscoveryMenu()
    {
        if (Symbols.ArchBoardStm32lDiscovery.Value)
        {
            if (Symbols.SensorsQencoder.Value)
            {
                Stm32ldiscoQetimer = this.Config<int>("STM32LDISCO_QETIMER")
                    .Prompt("Timer to use with QE encoder")
                    .Default(3);
            }
        }
    }
}
