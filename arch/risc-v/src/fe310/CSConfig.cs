using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Fe310;

internal sealed class Fe310Menu : Menu
{
    public enum Fe310ChipSelection { G002, Qemu }
    public Choice<Fe310ChipSelection> SelectedFe310ChipSelection { get; private set; } = null!;
    public Fe310PeripheralSupportMenu PeripheralSupport { get; private set; } = null!;

    internal Fe310Menu()
    {
        this.Comment("FE310 Configuration Options");

        if (Symbols.ArchChipFe310.Value)
        {
            SelectedFe310ChipSelection = this.Choice<Fe310ChipSelection>(choice =>
            {
                choice.Prompt("FE310 Chip Selection");
                choice.Default(Fe310ChipSelection.G002);

                choice.Option(Fe310ChipSelection.G002, "ARCH_CHIP_FE310_G002", "FE310_G002")
                    .Help("FE310, RV32IMAC 16KB SRAM");
                if (choice.Is(Fe310ChipSelection.G002))
                {
                    Symbols.Fe310HaveUart0.Value = true;
                    Symbols.Fe310HaveGpio.Raw = "y";
                }

                choice.Option(Fe310ChipSelection.Qemu, "ARCH_CHIP_FE310_QEMU", "FE310_QEMU")
                    .Help("FE310, RV32IMAC 16KB SRAM");
                if (choice.Is(Fe310ChipSelection.Qemu))
                {
                    Symbols.Fe310HaveUart0.Value = true;
                    Symbols.Fe310HaveGpio.Raw = "y";
                }
            });
        }

        PeripheralSupport = this.Add(new Fe310PeripheralSupportMenu());
    }
}

internal sealed class Fe310PeripheralSupportMenu : Menu
{
    public Config<bool> Fe310HaveUart0 { get; private set; } = null!;
    public Config<bool> Fe310Uart0 { get; private set; } = null!;

    internal Fe310PeripheralSupportMenu() : base("FE310 Peripheral Support")
    {
        Fe310HaveUart0 = this.Config<bool>("FE310_HAVE_UART0")
            .Default(true);
        if (Symbols.Fe310HaveUart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Fe310Uart0 = this.Config<bool>("FE310_UART0")
            .Prompt("UART0")
            .Default(true);
        if (Symbols.Fe310Uart0.Value)
        {
            Symbols.ArchHaveUart0.Raw = "y";
            Symbols.ArchHaveSerialTermios.Value = true;
            Symbols.Fe310Uart.Raw = "y";
        }
    }
}
