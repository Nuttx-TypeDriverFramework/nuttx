using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Samv7.Same70Xplained;

internal sealed class Same70XplainedMenu : Menu
{
    public enum MikroBUS1Click { None, Bee, Xbee }
    public enum MikroBUS2Click { None, Bee, Xbee }
    public Config<bool> Same70xplainedClickshield { get; private set; } = null!;
    public Config<bool> Same70xplainedMb1Spi { get; private set; } = null!;
    public Config<bool> Same70xplainedMb2Spi { get; private set; } = null!;
    public Choice<MikroBUS1Click> SelectedMikroBUS1Click { get; private set; } = null!;
    public Choice<MikroBUS2Click> SelectedMikroBUS2Click { get; private set; } = null!;

    internal Same70XplainedMenu()
    {
        if (Symbols.ArchBoardSame70Xplained.Value)
        {
            Same70xplainedClickshield = this.Config<bool>("SAME70XPLAINED_CLICKSHIELD")
                .Prompt("Mikroe Click Shield")
                .Default(false)
                .Help("In the mrf24j40-starhub configuration, a click shield from\nMikroElectronika was used along with a Click \"Bee\" module.  The\nclick shield supports two click shields.");

            Same70xplainedMb1Spi = this.Config<bool>("SAME70XPLAINED_MB1_SPI")
                .Default(false);

            Same70xplainedMb2Spi = this.Config<bool>("SAME70XPLAINED_MB2_SPI")
                .Default(false);

            if (Same70xplainedClickshield.Value)
            {
                SelectedMikroBUS1Click = this.Choice<MikroBUS1Click>(choice =>
                {
                    choice.Prompt("mikroBUS1 Click");
                    choice.Default(MikroBUS1Click.None);

                    choice.Option(MikroBUS1Click.None, "SAME70XPLAINED_MB1_NONE", "None");

                    if (Symbols.Ieee802154Mrf24j40.Value)
                    {
                        choice.Option(MikroBUS1Click.Bee, "SAME70XPLAINED_MB1_BEE", "MRF24J40 Bee in mikroBUS1");
                        if (choice.Is(MikroBUS1Click.Bee))
                        {
                            Symbols.Same70xplainedMb1Spi.Value = true;
                        }
                    }

                    if (Symbols.Ieee802154Xbee.Value)
                    {
                        choice.Option(MikroBUS1Click.Xbee, "SAME70XPLAINED_MB1_XBEE", "XBee in mikroBUS1");
                        if (choice.Is(MikroBUS1Click.Xbee))
                        {
                            Symbols.Same70xplainedMb1Spi.Value = true;
                        }
                    }
                });
            }

            if (Same70xplainedClickshield.Value)
            {
                SelectedMikroBUS2Click = this.Choice<MikroBUS2Click>(choice =>
                {
                    choice.Prompt("mikroBUS2 Click");
                    choice.Default(MikroBUS2Click.None);

                    choice.Option(MikroBUS2Click.None, "SAME70XPLAINED_MB2_NONE", "None");

                    if (Symbols.Ieee802154Mrf24j40.Value)
                    {
                        choice.Option(MikroBUS2Click.Bee, "SAME70XPLAINED_MB2_BEE", "MRF24J40 Bee in mikroBUS2");
                        if (choice.Is(MikroBUS2Click.Bee))
                        {
                            Symbols.Same70xplainedMb2Spi.Value = true;
                        }
                    }

                    if (Symbols.Ieee802154Xbee.Value)
                    {
                        choice.Option(MikroBUS2Click.Xbee, "SAME70XPLAINED_MB2_XBEE", "XBee in mikroBUS2");
                        if (choice.Is(MikroBUS2Click.Xbee))
                        {
                            Symbols.Same70xplainedMb2Spi.Value = true;
                        }
                    }
                });
            }
        }
    }
}
