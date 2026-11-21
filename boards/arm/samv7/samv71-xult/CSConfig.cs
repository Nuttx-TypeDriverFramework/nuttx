using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Samv7.Samv71Xult;

internal sealed class Samv71XultMenu : Menu
{
    public enum BeeMikroBUS { Mb1Bee, Mb2Bee }
    public enum MaXTouchXplainedConnection { Ext1, Ext2, Lcd }
    public enum Wm8904MclkSource { Srcmain, Srcsck }
    public Config<bool> Samv71xultMxtxplnd { get; private set; } = null!;
    public Config<bool> Samv71xultClickshield { get; private set; } = null!;
    public Config<bool> Samv71xultMb1Spi { get; private set; } = null!;
    public Config<bool> Samv71xultMb2Spi { get; private set; } = null!;
    public Choice<BeeMikroBUS> SelectedBeeMikroBUS { get; private set; } = null!;
    public Choice<MaXTouchXplainedConnection> SelectedMaXTouchXplainedConnection { get; private set; } = null!;
    public Config<bool> Samv71xultMxtSwapxy { get; private set; } = null!;
    public Config<int> Samv71xultMxtI2cfrequency { get; private set; } = null!;
    public Config<int> Samv71xultMxtDevminor { get; private set; } = null!;
    public Config<Hex> Samv71xultLcdBgcolor { get; private set; } = null!;
    public Config<int> Samv71xultWm8904I2cfrequency { get; private set; } = null!;
    public Choice<Wm8904MclkSource> SelectedWm8904MclkSource { get; private set; } = null!;

    internal Samv71XultMenu()
    {
        if (Symbols.ArchBoardSamv71Xult.Value)
        {
            Samv71xultMxtxplnd = this.Config<bool>("SAMV71XULT_MXTXPLND")
                .Prompt("MaXTouch Xplained connected")
                .Default(false);

            Samv71xultClickshield = this.Config<bool>("SAMV71XULT_CLICKSHIELD")
                .Prompt("Mikroe Click Shield")
                .Default(false)
                .Help("In the mrf24j40-starhub configuration, a click shield from\nMikroElectronika was used along with a Click \"Bee\" module.  The\nclick shield supports two click shields.");

            Samv71xultMb1Spi = this.Config<bool>("SAMV71XULT_MB1_SPI")
                .Default(false);

            Samv71xultMb2Spi = this.Config<bool>("SAMV71XULT_MB2_SPI")
                .Default(false);

            if (Samv71xultClickshield.Value && Symbols.Ieee802154Mrf24j40.Value)
            {
                SelectedBeeMikroBUS = this.Choice<BeeMikroBUS>(choice =>
                {
                    choice.Prompt("Bee mikroBUS");
                    choice.Default(BeeMikroBUS.Mb1Bee);

                    choice.Option(BeeMikroBUS.Mb1Bee, "SAMV71XULT_MB1_BEE", "MRF24J40 Bee in mikroBUS1");
                    if (choice.Is(BeeMikroBUS.Mb1Bee))
                    {
                        Symbols.Samv71xultMb1Spi.Value = true;
                    }

                    choice.Option(BeeMikroBUS.Mb2Bee, "SAMV71XULT_MB2_BEE", "MRF24J40 Bee in mikroBUS2");
                    if (choice.Is(BeeMikroBUS.Mb2Bee))
                    {
                        Symbols.Samv71xultMb2Spi.Value = true;
                    }
                });
            }

            if (Samv71xultMxtxplnd.Value)
            {
                SelectedMaXTouchXplainedConnection = this.Choice<MaXTouchXplainedConnection>(choice =>
                {
                    choice.Prompt("MaXTouch Xplained connection");
                    choice.Default(MaXTouchXplainedConnection.Ext1);

                    if (Symbols.Experimental.Value)
                    {
                        choice.Option(MaXTouchXplainedConnection.Ext1, "SAMV71XULT_MXTXPLND_EXT1", "Connected on EXT1 (2x10 pin)");
                    }

                    if (Symbols.Experimental.Value)
                    {
                        choice.Option(MaXTouchXplainedConnection.Ext2, "SAMV71XULT_MXTXPLND_EXT2", "Connected on EXT2 (2x10 pin)");
                    }

                    choice.Option(MaXTouchXplainedConnection.Lcd, "SAMV71XULT_MXTXPLND_LCD", "Connected on LCD (50-pin)");
                });

                if (Symbols.InputMxt.Value)
                {
                    Samv71xultMxtSwapxy = this.Config<bool>("SAMV71XULT_MXT_SWAPXY")
                        .Prompt("Swap X/Y coordinates")
                        .Default(false)
                        .Help("If you are working in a landscape orientation, it should be\nnecessary to swap X/Y coordinates.  But you will probably want\nto do this in any portrait orientation.");

                    Samv71xultMxtI2cfrequency = this.Config<int>("SAMV71XULT_MXT_I2CFREQUENCY")
                        .Prompt("maXTouch I2C frequency")
                        .Default(400000);

                    Samv71xultMxtDevminor = this.Config<int>("SAMV71XULT_MXT_DEVMINOR")
                        .Prompt("/dev/input minor number")
                        .Default(0);
                }

                if (Symbols.Lcd.Value)
                {
                    Samv71xultLcdBgcolor = this.Config<Hex>("SAMV71XULT_LCD_BGCOLOR")
                        .Prompt("Initial background color")
                        .Default(static () => RuleValue.From("0x00"));
                }
            }

            if (Symbols.AudioWm8904.Value)
            {
                Samv71xultWm8904I2cfrequency = this.Config<int>("SAMV71XULT_WM8904_I2CFREQUENCY")
                    .Prompt("WM8904 I2C Frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"))
                    .Help("This option selects the I2C frequency to use when communicating with\nthe WM8904 device.  The default, 400KHz, is the maximum supported by\nthe WM8904.  If you have problems communicating with the WM8904,\nthen you might want to try lowering this rate.");

                SelectedWm8904MclkSource = this.Choice<Wm8904MclkSource>(choice =>
                {
                    choice.Prompt("WM8904 MCLK source");
                    choice.Default(Wm8904MclkSource.Srcmain);

                    choice.Option(Wm8904MclkSource.Srcmain, "SAMV71XULT_WM8904_SRCMAIN", "Main Clock (12MHz)");

                    choice.Option(Wm8904MclkSource.Srcsck, "SAMV71XULT_WM8904_SRCSCK", "Slow XTAL (32.768KHz)");
                    if (choice.Is(Wm8904MclkSource.Srcsck))
                    {
                        Symbols.Samv71xultSlowclock.Raw = "y";
                    }
                });
            }
        }
    }
}
