using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.C906;

internal sealed class C906Menu : Menu
{
    public Config<bool> C906EnableDpfpu { get; private set; } = null!;
    public C906PeripheralSupportMenu PeripheralSupport { get; private set; } = null!;
    public C906OthersMenu Others { get; private set; } = null!;

    internal C906Menu()
    {
        this.Comment("C906 Configuration Options");

        C906EnableDpfpu = this.Config<bool>("C906_ENABLE_DPFPU")
            .Prompt("C906 DP_FPU Support")
            .Default(false)
            .Help("Enable the RISC-V Double-Precision Floating Point Unit (DP-FPU).");
        if (Symbols.C906EnableDpfpu.Value)
        {
            Symbols.ArchHaveFpu.Value = true;
            Symbols.ArchHaveDpfpu.Value = true;
        }

        PeripheralSupport = this.Add(new C906PeripheralSupportMenu());

        Others = this.Add(new C906OthersMenu());
    }
}

internal sealed class C906PeripheralSupportMenu : Menu
{
    public Config<bool> C906HaveUart0 { get; private set; } = null!;
    public Config<bool> C906Uart0 { get; private set; } = null!;

    internal C906PeripheralSupportMenu() : base("C906 Peripheral Support")
    {
        C906HaveUart0 = this.Config<bool>("C906_HAVE_UART0")
            .Default(true);
        if (Symbols.C906HaveUart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        C906Uart0 = this.Config<bool>("C906_UART0")
            .Prompt("UART0")
            .Default(true);
        if (Symbols.C906Uart0.Value)
        {
            Symbols.ArchHaveUart0.Raw = "y";
            Symbols.ArchHaveSerialTermios.Value = true;
            Symbols.C906Uart.Raw = "y";
        }
    }
}

internal sealed class C906OthersMenu : Menu
{
    public Config<bool> C906WithQemu { get; private set; } = null!;

    internal C906OthersMenu() : base("C906 Others")
    {
        C906WithQemu = this.Config<bool>("C906_WITH_QEMU")
            .Prompt("qemu support")
            .Default(false);
    }
}
