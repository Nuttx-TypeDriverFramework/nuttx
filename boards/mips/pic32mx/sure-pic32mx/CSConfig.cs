using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Mips.Pic32mx.SurePic32mx;

internal sealed class SurePic32mxMenu : Menu
{
    public enum SelectSurePic32mxBoard { Dbdp11215, Dbdp11212 }
    public Choice<SelectSurePic32mxBoard> SelectedSelectSurePic32mxBoard { get; private set; } = null!;

    internal SurePic32mxMenu()
    {
        if (Symbols.ArchBoardSurepic32mx.Value)
        {
            SelectedSelectSurePic32mxBoard = this.Choice<SelectSurePic32mxBoard>(choice =>
            {
                choice.Prompt("Select Sure PIC32MX Board");
                choice.Default(SelectSurePic32mxBoard.Dbdp11215);

                choice.Option(SelectSurePic32mxBoard.Dbdp11215, "ARCH_DBDP11215", "DB_DP11215 PIC32 Storage Demo Board")
                    .Help("DB_DP11215 PIC32 Storage Demo Board\n\n- PIC32MX44F512H\n- SD card slot\n- RS-2323 Interface\n- USB (MINI-B)\n- 2x16 LCD display\n- Three tactile switches\n- Four user LEDs");
                if (choice.Is(SelectSurePic32mxBoard.Dbdp11215))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }

                choice.Option(SelectSurePic32mxBoard.Dbdp11212, "ARCH_DBDP11212", "DB-DP11212 PIC32 General Purpose Demo Board")
                    .Help("DB-DP11212 PIC32 General Purpose Demo Board\n\n- PIC32MX44F512H\n- LM75A temperature sensor and temperature resistor (NTC-SMD thermistor)\n- SPI FLASH: AT25DF041A\n- USB (MINI-B)\n- 2x16 LCD display\n- 4 digit, 8 segment LED display\n- Three tactile switches");
            });
        }
    }
}
