using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Mips.Pic32mz.FlipnclickPic32mz;

internal sealed class FlipnclickPic32mzMenu : Menu
{
    public enum Ssd1306MikroBUS { Mba, Mbb, Mbc, Mbd }
    public Config<bool> FlipnclickPic32mzSsd1306 { get; private set; } = null!;
    public Choice<Ssd1306MikroBUS> SelectedSsd1306MikroBUS { get; private set; } = null!;

    internal FlipnclickPic32mzMenu()
    {
        if (Symbols.ArchBoardFlipnclickPic32mz.Value)
        {
            if (Symbols.LcdSsd1306.Value)
            {
                FlipnclickPic32mzSsd1306 = this.Config<bool>("FLIPNCLICK_PIC32MZ_SSD1306")
                    .Prompt("SSD1306 Click Present")
                    .Default(false);
                if (Symbols.FlipnclickPic32mzSsd1306.Value)
                {
                    if (Symbols.Nx.Value)
                    {
                        Symbols.NxstartExterninit.Value = true;
                    }
                }
            }

            if (FlipnclickPic32mzSsd1306.Value)
            {
                SelectedSsd1306MikroBUS = this.Choice<Ssd1306MikroBUS>(choice =>
                {
                    choice.Prompt("SSD1306 mikroBUS");
                    choice.Default(Ssd1306MikroBUS.Mba);

                    choice.Option(Ssd1306MikroBUS.Mba, "FLIPNCLICK_PIC32MZ_SSD1306_MBA", "mikroBUS A");

                    choice.Option(Ssd1306MikroBUS.Mbb, "FLIPNCLICK_PIC32MZ_SSD1306_MBB", "mikroBUS B");

                    choice.Option(Ssd1306MikroBUS.Mbc, "FLIPNCLICK_PIC32MZ_SSD1306_MBC", "mikroBUS C");

                    choice.Option(Ssd1306MikroBUS.Mbd, "FLIPNCLICK_PIC32MZ_SSD1306_MBD", "mikroBUS D");
                });
            }
        }
    }
}
