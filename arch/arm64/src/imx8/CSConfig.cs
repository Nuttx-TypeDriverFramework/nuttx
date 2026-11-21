using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm64.Src.Imx8;

internal sealed class Imx8Menu : Menu
{
    public Imx8IMx8ChipSelectionMenu IMx8ChipSelection { get; private set; } = null!;
    public Imx8IMx8PeripheralSelectionMenu IMx8PeripheralSelection { get; private set; } = null!;

    internal Imx8Menu()
    {
        if (Symbols.ArchChipImx8.Value)
        {
            IMx8ChipSelection = this.Add(new Imx8IMx8ChipSelectionMenu());

            IMx8PeripheralSelection = this.Add(new Imx8IMx8PeripheralSelectionMenu());
        }
    }
}

internal sealed class Imx8IMx8ChipSelectionMenu : Menu
{
    public enum IMx8CoreConfiguration { Quadmax }
    public Choice<IMx8CoreConfiguration> SelectedIMx8CoreConfiguration { get; private set; } = null!;

    internal Imx8IMx8ChipSelectionMenu() : base("i.MX8 Chip Selection")
    {
        SelectedIMx8CoreConfiguration = this.Choice<IMx8CoreConfiguration>(choice =>
        {
            choice.Prompt("i.MX8 Core Configuration");
            choice.Default(IMx8CoreConfiguration.Quadmax);

            choice.Option(IMx8CoreConfiguration.Quadmax, "ARCH_CHIP_IMX8_QUADMAX", "i.MX8 QuadMax Application Processor");
            if (choice.Is(IMx8CoreConfiguration.Quadmax))
            {
                Symbols.ArchHaveMulticpu.Value = true;
                Symbols.Armv8aHaveGicv3.Raw = "y";
                Symbols.ArchCortexA53.Value = true;
            }
        });
    }
}

internal sealed class Imx8IMx8PeripheralSelectionMenu : Menu
{
    public Config<bool> Imx8Uart1 { get; private set; } = null!;

    internal Imx8IMx8PeripheralSelectionMenu() : base("i.MX8 Peripheral Selection")
    {
        Imx8Uart1 = this.Config<bool>("IMX8_UART1")
            .Prompt("UART1")
            .Default(false);
        if (Symbols.Imx8Uart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
        }
    }
}
