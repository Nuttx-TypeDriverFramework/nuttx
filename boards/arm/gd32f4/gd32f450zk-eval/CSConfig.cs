using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Gd32f4.Gd32f450zkEval;

internal sealed class Gd32f450zkEvalMenu : Menu
{
    public enum SelectConsoleWiring { Board, Virtual, None }
    public enum Gd32f4McuCrystalSelected { Hxtal, Irc16 }
    public enum Gd32f4McuSystemFrequency { Value200mhz, Value168mhz, Value120mhz }
    public enum Gd25SpiFlashConfiguration { Ftl, Nxffs, Littlefs }
    public Choice<SelectConsoleWiring> SelectedSelectConsoleWiring { get; private set; } = null!;
    public Choice<Gd32f4McuCrystalSelected> SelectedGd32f4McuCrystalSelected { get; private set; } = null!;
    public Config<int> Gd32f4BoardHxtalValue { get; private set; } = null!;
    public Choice<Gd32f4McuSystemFrequency> SelectedGd32f4McuSystemFrequency { get; private set; } = null!;
    public Config<bool> Gd32f450zkEvalGd25Blockmount { get; private set; } = null!;
    public Choice<Gd25SpiFlashConfiguration> SelectedGd25SpiFlashConfiguration { get; private set; } = null!;
    public Config<bool> Gd32f450zkEvalAt24Test { get; private set; } = null!;
    public Config<int> At24xxMtdBlocksize { get; private set; } = null!;

    internal Gd32f450zkEvalMenu()
    {
        if (Symbols.ArchBoardGd32f450zkEval.Value)
        {
            SelectedSelectConsoleWiring = this.Choice<SelectConsoleWiring>(choice =>
            {
                choice.Prompt("Select Console wiring.");
                choice.Default(SelectConsoleWiring.Board);
                choice.Help("Select where you will connect the console.\n\nVirtual COM Port:\n\nAdvantage: Use the ST-Link as a console. No Extra wiring\nneeded.\n\nDisadvantage: Not the best choice for initial bring up.\n\nBOARD USART Connector:\n\nAdvantage: You have a shield so it is easy.\n\nDisadvantage: You loose the use of the\nother functions on PA9, PA10\n\n                GD32F450ZK_EVAL\n        USART0 GPIO\n        -- ----- --------- ----\n        RX    USART0_RX PA10\n        TX    USART0_TX PA9\n        -- ----- --------- ---");

                choice.Option(SelectConsoleWiring.Board, "GD32F450ZK_EVAL_CONSOLE_BOARD", "Eval Com Connector");
                if (choice.Is(SelectConsoleWiring.Board))
                {
                    Symbols.Gd32Usart0.Raw = "y";
                    Symbols.Usart0Serialdriver.Value = true;
                }

                choice.Option(SelectConsoleWiring.Virtual, "GD32F450ZK_EVAL_CONSOLE_VIRTUAL", "Virtual ComPort");
                if (choice.Is(SelectConsoleWiring.Virtual))
                {
                    Symbols.Gd32Usart3.Raw = "y";
                    Symbols.Usart3Serialdriver.Value = true;
                }

                choice.Option(SelectConsoleWiring.None, "GD32F450ZK_EVAL_CONSOLE_NONE", "No Serial Console");
            });

            SelectedGd32f4McuCrystalSelected = this.Choice<Gd32f4McuCrystalSelected>(choice =>
            {
                choice.Prompt("GD32F4 MCU Crystal Selected");
                choice.Default(Gd32f4McuCrystalSelected.Hxtal);

                choice.Option(Gd32f4McuCrystalSelected.Hxtal, "GD32F4_BOARD_USE_HXTAL", "Use Hxtal as clock source");

                choice.Option(Gd32f4McuCrystalSelected.Irc16, "GD32F4_BOARD_USE_IRC16", "Use IRC16M as clock source");
            });

            if (SelectedGd32f4McuCrystalSelected.Is(Gd32f4McuCrystalSelected.Hxtal))
            {
                Gd32f4BoardHxtalValue = this.Config<int>("GD32F4_BOARD_HXTAL_VALUE")
                    .Prompt("GD32F450Z Eval Board Hxtal Value")
                    .Default(25000000)
                    .Help("GD32F450Z Eval Board Hxtal Value, default is 25MHz.");
            }

            SelectedGd32f4McuSystemFrequency = this.Choice<Gd32f4McuSystemFrequency>(choice =>
            {
                choice.Prompt("GD32F4 MCU System Frequency");
                choice.Default(Gd32f4McuSystemFrequency.Value200mhz);

                choice.Option(Gd32f4McuSystemFrequency.Value200mhz, "GD32F4_200MHZ", "200 MHz");

                choice.Option(Gd32f4McuSystemFrequency.Value168mhz, "GD32F4_168MHZ", "168 MHz");

                choice.Option(Gd32f4McuSystemFrequency.Value120mhz, "GD32F4_120MHZ", "120 MHz");
            });

            if (Symbols.Gd32f4Spi5.Value && Symbols.MtdGd25.Value)
            {
                Gd32f450zkEvalGd25Blockmount = this.Config<bool>("GD32F450ZK_EVAL_GD25_BLOCKMOUNT")
                    .Prompt("GD25 serial FLASH auto-mount")
                    .Default(false)
                    .Help("Automatically initialize the GD25 SPI FLASH driver when NSH starts.");
            }

            if (Gd32f450zkEvalGd25Blockmount.Value)
            {
                SelectedGd25SpiFlashConfiguration = this.Choice<Gd25SpiFlashConfiguration>(choice =>
                {
                    choice.Prompt("GD25 SPI FLASH configuration");
                    choice.Default(Gd25SpiFlashConfiguration.Nxffs);

                    choice.Option(Gd25SpiFlashConfiguration.Ftl, "GD32F450ZK_EVAL_GD25_FTL", "Create GD25 SPI FLASH block driver")
                        .Help("Create the MTD driver for the GD25 and \"wrap\" the GD25 as a standard\nblock driver that could then, for example, be mounted using FAT or\nany other file system. Any file system may be used, but there will\nbe no wear-leveling.");

                    if (Symbols.FsNxffs.Value)
                    {
                        choice.Option(Gd25SpiFlashConfiguration.Nxffs, "GD32F450ZK_EVAL_GD25_NXFFS", "Create GD25 serial FLASH NXFFS file system")
                            .Help("Create the MTD driver for the GD25 and mount the GD25 device as\na wear-leveling, NuttX FLASH file system (NXFFS).  The downside of\nNXFFS is that it can be very slow.");
                    }

                    if (Symbols.FsLittlefs.Value)
                    {
                        choice.Option(Gd25SpiFlashConfiguration.Littlefs, "GD32F450ZK_EVAL_GD25_LITTLEFS", "Create GD25 serial FLASH LFS file system")
                            .Help("Create the MTD driver for the GD25 and mount the GD25 device as\na wear-leveling, LittleFS FLASH file system (LFS).");
                    }
                });
            }

            if (Symbols.BoardLateInitialize.Value && Symbols.Gd32f4I2c0.Value && Symbols.MtdAt24xx.Value)
            {
                Gd32f450zkEvalAt24Test = this.Config<bool>("GD32F450ZK_EVAL_AT24_TEST")
                    .Prompt("I2C0 EEPROM AT2402 write and read test")
                    .Default(false)
                    .Help("Automatically initialize and test the AT24 I2C EEPROM driver when\nNSH starts. After test the I2C0 will be released.");
            }

            if (Gd32f450zkEvalAt24Test.Value)
            {
                At24xxMtdBlocksize = this.Config<int>("AT24XX_MTD_BLOCKSIZE")
                    .Prompt("AT24xx MTD block size")
                    .Default(8)
                    .Help("The block size must be an even multiple of the pages.\nThe page size of AT2402 on the board is 8 Byte.");
            }
        }
    }
}
