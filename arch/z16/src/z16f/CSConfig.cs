using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Z16.Src.Z16f;

internal sealed class Z16fMenu : Menu
{
    public enum ZdsIiToolchainVersion { V501, V521, V522 }
    public Z16fPeripheralSelectionMenu PeripheralSelection { get; private set; } = null!;
    public Z16fEspiConfigurationMenu EspiConfiguration { get; private set; } = null!;
    public Choice<ZdsIiToolchainVersion> SelectedZdsIiToolchainVersion { get; private set; } = null!;

    internal Z16fMenu()
    {
        if (Symbols.ArchChipZ16f.Value)
        {
            this.Comment("Z16F Configuration Options");

            PeripheralSelection = this.Add(new Z16fPeripheralSelectionMenu());

            if (Symbols.Z16fEspi.Value)
            {
                EspiConfiguration = this.Add(new Z16fEspiConfigurationMenu());
            }

            SelectedZdsIiToolchainVersion = this.Choice<ZdsIiToolchainVersion>(choice =>
            {
                choice.Prompt("ZDS-II Toolchain version");
                choice.Default(ZdsIiToolchainVersion.V522);

                choice.Option(ZdsIiToolchainVersion.V501, "Z16F_ZDSII_V501", "ZDS-II 5.0.1");

                choice.Option(ZdsIiToolchainVersion.V521, "Z16F_ZDSII_V521", "ZDS-II 5.2.1");

                choice.Option(ZdsIiToolchainVersion.V522, "Z16F_ZDSII_V522", "ZDS-II 5.2.2");
            });
        }
    }
}

internal sealed class Z16fPeripheralSelectionMenu : Menu
{
    public Config<bool> Z16fEspi { get; private set; } = null!;
    public Config<bool> Z16fUart0 { get; private set; } = null!;
    public Config<bool> Z16fUart1 { get; private set; } = null!;

    internal Z16fPeripheralSelectionMenu() : base("Z16F Peripheral Selection")
    {
        Z16fEspi = this.Config<bool>("Z16F_ESPI")
            .Prompt("ESPI")
            .Default(false);
        if (Symbols.Z16fEspi.Value)
        {
            Symbols.Spi.Value = true;
        }

        Z16fUart0 = this.Config<bool>("Z16F_UART0")
            .Prompt("UART0")
            .Default(true);
        if (Symbols.Z16fUart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
        }

        Z16fUart1 = this.Config<bool>("Z16F_UART1")
            .Prompt("UART1")
            .Default(true);
        if (Symbols.Z16fUart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
        }
    }
}

internal sealed class Z16fEspiConfigurationMenu : Menu
{
    public Config<bool> Z16fEspiRegdebug { get; private set; } = null!;

    internal Z16fEspiConfigurationMenu() : base("Z16F ESPI Configuration")
    {
        if (Symbols.DebugFeatures.Value)
        {
            Z16fEspiRegdebug = this.Config<bool>("Z16F_ESPI_REGDEBUG")
                .Prompt("ESPI register-level debug")
                .Default(false);
        }
    }
}
