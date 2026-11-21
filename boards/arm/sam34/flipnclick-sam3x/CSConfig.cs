using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Sam34.FlipnclickSam3x;

internal sealed class FlipnclickSam3xMenu : Menu
{
    public enum Ssd1306MikroBUS { Mba, Mbb, Mbc, Mbd }
    public Config<bool> FlipnclickSam3xSsd1306 { get; private set; } = null!;
    public Choice<Ssd1306MikroBUS> SelectedSsd1306MikroBUS { get; private set; } = null!;

    internal FlipnclickSam3xMenu()
    {
        if (Symbols.ArchBoardFlipnclickSam3x.Value)
        {
            if (Symbols.LcdSsd1306.Value)
            {
                FlipnclickSam3xSsd1306 = this.Config<bool>("FLIPNCLICK_SAM3X_SSD1306")
                    .Prompt("SSD1306 Click Present")
                    .Default(false);
                if (Symbols.FlipnclickSam3xSsd1306.Value)
                {
                    if (Symbols.Nx.Value)
                    {
                        Symbols.NxstartExterninit.Value = true;
                    }
                }
            }

            if (FlipnclickSam3xSsd1306.Value)
            {
                SelectedSsd1306MikroBUS = this.Choice<Ssd1306MikroBUS>(choice =>
                {
                    choice.Prompt("SSD1306 mikroBUS");
                    choice.Default(Ssd1306MikroBUS.Mba);

                    choice.Option(Ssd1306MikroBUS.Mba, "FLIPNCLICK_SAM3X_SSD1306_MBA", "mikroBUS A");

                    choice.Option(Ssd1306MikroBUS.Mbb, "FLIPNCLICK_SAM3X_SSD1306_MBB", "mikroBUS B");

                    choice.Option(Ssd1306MikroBUS.Mbc, "FLIPNCLICK_SAM3X_SSD1306_MBC", "mikroBUS C");

                    choice.Option(Ssd1306MikroBUS.Mbd, "FLIPNCLICK_SAM3X_SSD1306_MBD", "mikroBUS D");
                });
            }
        }
    }
}
