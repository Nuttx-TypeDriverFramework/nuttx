using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Tlsr82.Tlsr8278adk80d;

internal sealed class Tlsr8278adk80dMenu : Menu
{
    public Tlsr8278adk80dTelinkTlsr8278adk80dBoardMenu TelinkTlsr8278adk80dBoard { get; private set; } = null!;

    internal Tlsr8278adk80dMenu()
    {
        if (Symbols.ArchBoardTlsr8278adk80d.Value)
        {
            TelinkTlsr8278adk80dBoard = this.Add(new Tlsr8278adk80dTelinkTlsr8278adk80dBoardMenu());
        }
    }
}

internal sealed class Tlsr8278adk80dTelinkTlsr8278adk80dBoardMenu : Menu
{
    public enum DefaultPinInterruptType { Rising, Falling, High, Low }
    public Choice<DefaultPinInterruptType> SelectedDefaultPinInterruptType { get; private set; } = null!;

    internal Tlsr8278adk80dTelinkTlsr8278adk80dBoardMenu() : base("Telink TLSR8278ADK80D board")
    {
        if (Symbols.DevGpio.Value)
        {
            SelectedDefaultPinInterruptType = this.Choice<DefaultPinInterruptType>(choice =>
            {
                choice.Prompt("Default pin interrupt type");
                choice.Default(DefaultPinInterruptType.Rising);

                choice.Option(DefaultPinInterruptType.Rising, "PIN_INTERRUPT_DEFAULT_RISING", "Rising");

                choice.Option(DefaultPinInterruptType.Falling, "PIN_INTERRUPT_DEFAULT_FALLING", "Falling");

                choice.Option(DefaultPinInterruptType.High, "PIN_INTERRUPT_DEFAULT_HIGH", "High level");

                choice.Option(DefaultPinInterruptType.Low, "PIN_INTERRUPT_DEFAULT_LOW", "Low level");
            });
        }
    }
}
