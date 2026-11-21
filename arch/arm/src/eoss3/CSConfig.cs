using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Eoss3;

internal sealed class Eoss3Menu : Menu
{
    public Eoss3EosS3PeripheralSupportMenu EosS3PeripheralSupport { get; private set; } = null!;

    internal Eoss3Menu()
    {
        this.Comment("EOS S3 Configuration Options");

        EosS3PeripheralSupport = this.Add(new Eoss3EosS3PeripheralSupportMenu());
    }
}

internal sealed class Eoss3EosS3PeripheralSupportMenu : Menu
{
    public Config<bool> Eoss3Uart { get; private set; } = null!;

    internal Eoss3EosS3PeripheralSupportMenu() : base("EOS S3 Peripheral Support")
    {
        Eoss3Uart = this.Config<bool>("EOSS3_UART")
            .Prompt("UART")
            .Default(false);
        if (Symbols.Eoss3Uart.Value)
        {
            Symbols.UartSerialdriver.Value = true;
            Symbols.SchedHpwork.Value = true;
        }
    }
}
