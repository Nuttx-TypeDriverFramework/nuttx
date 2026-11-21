using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Cxd56xx.Spresense;

internal sealed class SpresenseMenu : Menu
{
    public enum AudioI2sSettings { I2s0, I2s1 }
    public enum Txs02612Port { Port0, Port1 }
    public enum LcdSpiConnection { LteExtensionBoard, ExtensionBoard, MainBoard }
    public enum LcdILI934xRstPinSelection { Uart2Tx, Uart2Rx, Uart2Rts, Uart2Cts, I2s0Bck, I2s0Lrck, SenIrqIn, EmmcData3, EmmcData2, I2s0DataIn, I2s0DataOut, I2c0Scl, I2c0Sda }
    public enum LcdILI934xDcPinSelection { Uart2Tx, Uart2Rx, Uart2Rts, Uart2Cts, I2s0Bck, I2s0Lrck, SenIrqIn, EmmcData3, EmmcData2, I2s0DataIn, I2s0DataOut, I2c0Scl, I2c0Sda }
    public enum LcdILI934xRstPinSelection2 { I2c0SclE, I2c0SdaE, Pwm2, Spi2Miso, Spi3Cs1X, Pwm0, Pwm1, Spi2Mosi, Pwm3, HifIrqOut, Uart2TxE, Uart2RxE }
    public enum LcdILI934xDcPinSelection2 { I2c0SclE, I2c0SdaE, Pwm2, Spi2Miso, Spi3Cs1X, Pwm0, Pwm1, Spi2Mosi, Pwm3, HifIrqOut, Uart2TxE, Uart2RxE }
    public enum SpresenseWiFiAddOnBoardIS110B { Value10a, Value10b, Value10c }
    public enum LteSpiSelection { Spi4, Spi5 }
    public enum EMMCPowerPinSelection { None, I2s0Bck, Uart2Cts }
    public enum Ble1507AddOnBoardResetPinSelection { None, I2s0DataIn, EmmcData2 }
    public Config<bool> BoardCustomPinconfig { get; private set; } = null!;
    public Config<bool> BoardUsbDisableInDeepSleeping { get; private set; } = null!;
    public Config<Hex> Cxd56Spiflashsize { get; private set; } = null!;
    public Choice<AudioI2sSettings> SelectedAudioI2sSettings { get; private set; } = null!;
    public SpresenseAudioBasebandConfigSettingsMenu AudioBasebandConfigSettings { get; private set; } = null!;
    public Config<bool> Cxd56Imageproc { get; private set; } = null!;
    public Config<bool> SpresenseExtension { get; private set; } = null!;
    public Config<bool> SdcardTxs02612 { get; private set; } = null!;
    public Choice<Txs02612Port> SelectedTxs02612Port { get; private set; } = null!;
    public Choice<LcdSpiConnection> SelectedLcdSpiConnection { get; private set; } = null!;
    public Choice<LcdILI934xRstPinSelection> SelectedLcdILI934xRstPinSelection { get; private set; } = null!;
    public Choice<LcdILI934xDcPinSelection> SelectedLcdILI934xDcPinSelection { get; private set; } = null!;
    public Choice<LcdILI934xRstPinSelection2> SelectedLcdILI934xRstPinSelection2 { get; private set; } = null!;
    public Choice<LcdILI934xDcPinSelection2> SelectedLcdILI934xDcPinSelection2 { get; private set; } = null!;
    public Choice<SpresenseWiFiAddOnBoardIS110B> SelectedSpresenseWiFiAddOnBoardIS110B { get; private set; } = null!;
    public Config<bool> Cxd56Lte { get; private set; } = null!;
    public Choice<LteSpiSelection> SelectedLteSpiSelection { get; private set; } = null!;
    public Config<bool> Cxd56LteSpi4Dmac { get; private set; } = null!;
    public Config<bool> Cxd56LteSpi5Dmac { get; private set; } = null!;
    public Config<bool> Cxd56LteLateInitialize { get; private set; } = null!;
    public Config<bool> Cxd56EmmcLateInitialize { get; private set; } = null!;
    public Config<bool> Cxd56Binary { get; private set; } = null!;
    public Config<bool> Cxd56CameraLateInitialize { get; private set; } = null!;
    public Config<bool> Cxd56SdcardAutomount { get; private set; } = null!;
    public Config<string> Cxd56SdcardAutomountFstype { get; private set; } = null!;
    public Config<string> Cxd56SdcardAutomountBlkdev { get; private set; } = null!;
    public Config<string> Cxd56SdcardAutomountMountpoint { get; private set; } = null!;
    public Config<int> Cxd56SdcardAutomountDdelay { get; private set; } = null!;
    public Config<int> Cxd56SdcardAutomountUdelay { get; private set; } = null!;
    public Choice<EMMCPowerPinSelection> SelectedEMMCPowerPinSelection { get; private set; } = null!;
    public Choice<Ble1507AddOnBoardResetPinSelection> SelectedBle1507AddOnBoardResetPinSelection { get; private set; } = null!;
    public Config<bool> Cxd56GnssAddon { get; private set; } = null!;
    public Config<bool> Cxd56GnssAddonLateInitialize { get; private set; } = null!;
    public SpresenseCxd5602pwbimuAddOnBoardMenu Cxd5602pwbimuAddOnBoard { get; private set; } = null!;

    internal SpresenseMenu()
    {
        if (Symbols.ArchBoardSpresense.Value)
        {
            BoardCustomPinconfig = this.Config<bool>("BOARD_CUSTOM_PINCONFIG")
                .Default(true);

            BoardUsbDisableInDeepSleeping = this.Config<bool>("BOARD_USB_DISABLE_IN_DEEP_SLEEPING")
                .Default(true)
                .Help("Due to the system specification, it's impossible to enter the deep\nsleeping mode for the power saving as long as USB is attached. As\nthe workaround for this restriction, this configuration forces to be\ndisable the USB function in deep sleeping.");

            if (Symbols.Cxd56Sfc.Value)
            {
                Cxd56Spiflashsize = this.Config<Hex>("CXD56_SPIFLASHSIZE")
                    .Default(static () => RuleValue.From("0x400000"))
                    .Help("Specify the SPI flash total available size for the application.\nThis value is generally set half of SPI flash device capacity.");
            }

            this.Comment("Audio Options");

            if (Symbols.AudioCxd56.Value || Symbols.Cxd56Audio.Value)
            {
                SelectedAudioI2sSettings = this.Choice<AudioI2sSettings>(choice =>
                {
                    choice.Prompt("Audio I2S settings");
                    choice.Default(AudioI2sSettings.I2s0);

                    choice.Option(AudioI2sSettings.I2s0, "CXD56_I2S0", "I2S0");

                    choice.Option(AudioI2sSettings.I2s1, "CXD56_I2S1", "I2S1");
                });

                AudioBasebandConfigSettings = this.Add(new SpresenseAudioBasebandConfigSettingsMenu());
            }

            Cxd56Imageproc = this.Config<bool>("CXD56_IMAGEPROC")
                .Prompt("Spresense Image Processor")
                .Default(false)
                .Help("Enable support for accelerated format converter, rotation and so on.\nusing the CXD5602 image processing accelerator.");
            if (Symbols.Cxd56Imageproc.Value)
            {
                Symbols.Cxd56Ge2d.Value = true;
            }

            SpresenseExtension = this.Config<bool>("SPRESENSE_EXTENSION")
                .Prompt("Extension board")
                .Default(false)
                .Help("Indicates to the configuration that an SPresense extension board is\npresent.  If there is no extension board attached, the SPresense\nmay run in a low-power mode by default (as determined by the\nCONFIG_CXD56_CUSTOM_PINCONFIG option).  If an extension board is\npresent, then the SPresense will need to run at a higher power mode,\nselected by this option.");
            if (Symbols.SpresenseExtension.Value)
            {
                Symbols.Cxd56CustomPinconfig.Value = true;
            }

            if (SpresenseExtension.Value)
            {
                SdcardTxs02612 = this.Config<bool>("SDCARD_TXS02612")
                    .Prompt("SD Card TXS02612 port expander with voltage level translation")
                    .Default(true)
                    .Help("Enable TXS02612 Dual Voltage Level Translator for SD-Card interface.\nThis device is used in SPD-003C board.");

                if (SdcardTxs02612.Value)
                {
                    SelectedTxs02612Port = this.Choice<Txs02612Port>(choice =>
                    {
                        choice.Prompt("TXS02612 port");
                        choice.Default(Txs02612Port.Port0);

                        choice.Option(Txs02612Port.Port0, "SDCARD_TXS02612_PORT0", "Port 0");

                        choice.Option(Txs02612Port.Port1, "SDCARD_TXS02612_PORT1", "Port 1");
                    });
                }
            }

            if (Symbols.Lcd.Value)
            {
                SelectedLcdSpiConnection = this.Choice<LcdSpiConnection>(choice =>
                {
                    choice.Prompt("LCD SPI connection");
                    choice.Default(LcdSpiConnection.ExtensionBoard);

                    choice.Option(LcdSpiConnection.LteExtensionBoard, "LCD_ON_LTE_EXTENSION_BOARD", "LTE extension board: SPI3")
                        .Help("Display connected to LTE extension board.");
                    if (choice.Is(LcdSpiConnection.LteExtensionBoard))
                    {
                        Symbols.Cxd56Spi3.Value = true;
                    }

                    choice.Option(LcdSpiConnection.ExtensionBoard, "LCD_ON_EXTENSION_BOARD", "Extension board: SPI4")
                        .Help("Display connected to extension board.");
                    if (choice.Is(LcdSpiConnection.ExtensionBoard))
                    {
                        Symbols.Cxd56Spi4.Value = true;
                        Symbols.Cxd56DmacSpi4Tx.Value = true;
                        Symbols.Cxd56DmacSpi4Rx.Value = true;
                    }

                    choice.Option(LcdSpiConnection.MainBoard, "LCD_ON_MAIN_BOARD", "Main board: SPI5")
                        .Help("Display connected to main board.");
                    if (choice.Is(LcdSpiConnection.MainBoard))
                    {
                        Symbols.Cxd56Spi5.Value = true;
                        Symbols.Cxd56DmacSpi5Tx.Value = true;
                        Symbols.Cxd56DmacSpi5Rx.Value = true;
                    }
                });

                if (SelectedLcdSpiConnection.Is(LcdSpiConnection.MainBoard))
                {
                    SelectedLcdILI934xRstPinSelection = this.Choice<LcdILI934xRstPinSelection>(choice =>
                    {
                        choice.Prompt("LCD ILI934x RST Pin selection");
                        choice.Default(LcdILI934xRstPinSelection.I2s0Bck);

                        choice.Option(LcdILI934xRstPinSelection.Uart2Tx, "LCD_RSTPIN_UART2_TX", "UART2_TX (D01) PIN");

                        choice.Option(LcdILI934xRstPinSelection.Uart2Rx, "LCD_RSTPIN_UART2_RX", "UART2_RX (D00) PIN");

                        choice.Option(LcdILI934xRstPinSelection.Uart2Rts, "LCD_RSTPIN_UART2_RTS", "UART2_RTS (D28) PIN");

                        choice.Option(LcdILI934xRstPinSelection.Uart2Cts, "LCD_RSTPIN_UART2_CTS", "UART2_CTS (D27) PIN");

                        choice.Option(LcdILI934xRstPinSelection.I2s0Bck, "LCD_RSTPIN_I2S0_BCK", "I2S0_BCK (D26) PIN");

                        choice.Option(LcdILI934xRstPinSelection.I2s0Lrck, "LCD_RSTPIN_I2S0_LRCK", "I2S0_LRCK (D25) PIN");

                        choice.Option(LcdILI934xRstPinSelection.SenIrqIn, "LCD_RSTPIN_SEN_IRQ_IN", "SEN_IRQ_IN (D22) PIN");

                        choice.Option(LcdILI934xRstPinSelection.EmmcData3, "LCD_RSTPIN_EMMC_DATA3", "EMMC_DATA3 (D21) PIN");

                        choice.Option(LcdILI934xRstPinSelection.EmmcData2, "LCD_RSTPIN_EMMC_DATA2", "EMMC_DATA2 (D20) PIN");

                        choice.Option(LcdILI934xRstPinSelection.I2s0DataIn, "LCD_RSTPIN_I2S0_DATA_IN", "I2S0_DATA_IN (D19) PIN");

                        choice.Option(LcdILI934xRstPinSelection.I2s0DataOut, "LCD_RSTPIN_I2S0_DATA_OUT", "I2S0_DATA_OUT (D18) PIN");

                        choice.Option(LcdILI934xRstPinSelection.I2c0Scl, "LCD_RSTPIN_I2C0_SCL", "I2C0_SCL (D15) PIN");

                        choice.Option(LcdILI934xRstPinSelection.I2c0Sda, "LCD_RSTPIN_I2C0_SDA", "I2C0_SDA (D14) PIN");
                    });

                    SelectedLcdILI934xDcPinSelection = this.Choice<LcdILI934xDcPinSelection>(choice =>
                    {
                        choice.Prompt("LCD ILI934x DC Pin selection");
                        choice.Default(LcdILI934xDcPinSelection.I2s0Lrck);

                        choice.Option(LcdILI934xDcPinSelection.Uart2Tx, "LCD_DCPIN_UART2_TX", "UART2_TX (D01) PIN");

                        choice.Option(LcdILI934xDcPinSelection.Uart2Rx, "LCD_DCPIN_UART2_RX", "UART2_RX (D00) PIN");

                        choice.Option(LcdILI934xDcPinSelection.Uart2Rts, "LCD_DCPIN_UART2_RTS", "UART2_RTS (D28) PIN");

                        choice.Option(LcdILI934xDcPinSelection.Uart2Cts, "LCD_DCPIN_UART2_CTS", "UART2_CTS (D27) PIN");

                        choice.Option(LcdILI934xDcPinSelection.I2s0Bck, "LCD_DCPIN_I2S0_BCK", "I2S0_BCK (D26) PIN");

                        choice.Option(LcdILI934xDcPinSelection.I2s0Lrck, "LCD_DCPIN_I2S0_LRCK", "I2S0_LRCK (D25) PIN");

                        choice.Option(LcdILI934xDcPinSelection.SenIrqIn, "LCD_DCPIN_SEN_IRQ_IN", "SEN_IRQ_IN (D22) PIN");

                        choice.Option(LcdILI934xDcPinSelection.EmmcData3, "LCD_DCPIN_EMMC_DATA3", "EMMC_DATA3 (D21) PIN");

                        choice.Option(LcdILI934xDcPinSelection.EmmcData2, "LCD_DCPIN_EMMC_DATA2", "EMMC_DATA2 (D20) PIN");

                        choice.Option(LcdILI934xDcPinSelection.I2s0DataIn, "LCD_DCPIN_I2S0_DATA_IN", "I2S0_DATA_IN (D19) PIN");

                        choice.Option(LcdILI934xDcPinSelection.I2s0DataOut, "LCD_DCPIN_I2S0_DATA_OUT", "I2S0_DATA_OUT (D18) PIN");

                        choice.Option(LcdILI934xDcPinSelection.I2c0Scl, "LCD_DCPIN_I2C0_SCL", "I2C0_SCL (D15) PIN");

                        choice.Option(LcdILI934xDcPinSelection.I2c0Sda, "LCD_DCPIN_I2C0_SDA", "I2C0_SDA (D14) PIN");
                    });
                }

                if (SelectedLcdSpiConnection.Is(LcdSpiConnection.ExtensionBoard) || SelectedLcdSpiConnection.Is(LcdSpiConnection.LteExtensionBoard))
                {
                    SelectedLcdILI934xRstPinSelection2 = this.Choice<LcdILI934xRstPinSelection2>(choice =>
                    {
                        choice.Prompt("LCD ILI934x RST Pin selection");
                        choice.Default(LcdILI934xRstPinSelection2.Spi2Miso);

                        choice.Option(LcdILI934xRstPinSelection2.I2c0SclE, "LCD_RSTPIN_I2C0_SCL_E", "I2C0_SCL (D15) PIN");

                        choice.Option(LcdILI934xRstPinSelection2.I2c0SdaE, "LCD_RSTPIN_I2C0_SDA_E", "I2C0_SDA (D14) PIN");

                        choice.Option(LcdILI934xRstPinSelection2.Pwm2, "LCD_RSTPIN_PWM2", "PWM2 (D09) PIN");

                        choice.Option(LcdILI934xRstPinSelection2.Spi2Miso, "LCD_RSTPIN_SPI2_MISO", "SPI2_MISO (D08) PIN");

                        choice.Option(LcdILI934xRstPinSelection2.Spi3Cs1X, "LCD_RSTPIN_SPI3_CS1_X", "SPI3_CS1_X (D07) PIN");

                        choice.Option(LcdILI934xRstPinSelection2.Pwm0, "LCD_RSTPIN_PWM0", "PWM0 (D06) PIN");

                        choice.Option(LcdILI934xRstPinSelection2.Pwm1, "LCD_RSTPIN_PWM1", "PWM1 (D05) PIN");

                        choice.Option(LcdILI934xRstPinSelection2.Spi2Mosi, "LCD_RSTPIN_SPI2_MOSI", "SPI2_MOSI (D04) PIN");

                        choice.Option(LcdILI934xRstPinSelection2.Pwm3, "LCD_RSTPIN_PWM3", "PWM3 (D03) PIN");

                        choice.Option(LcdILI934xRstPinSelection2.HifIrqOut, "LCD_RSTPIN_HIF_IRQ_OUT", "HIF_IRQ_OUT (D02) PIN");

                        choice.Option(LcdILI934xRstPinSelection2.Uart2TxE, "LCD_RSTPIN_UART2_TX_E", "UART2_TX (D01) PIN");

                        choice.Option(LcdILI934xRstPinSelection2.Uart2RxE, "LCD_RSTPIN_UART2_RX_E", "UART2_RX (D00) PIN");
                    });

                    SelectedLcdILI934xDcPinSelection2 = this.Choice<LcdILI934xDcPinSelection2>(choice =>
                    {
                        choice.Prompt("LCD ILI934x DC Pin selection");
                        choice.Default(LcdILI934xDcPinSelection2.Pwm2);

                        choice.Option(LcdILI934xDcPinSelection2.I2c0SclE, "LCD_DCPIN_I2C0_SCL_E", "I2C0_SCL (D15) PIN");

                        choice.Option(LcdILI934xDcPinSelection2.I2c0SdaE, "LCD_DCPIN_I2C0_SDA_E", "I2C0_SDA (D14) PIN");

                        choice.Option(LcdILI934xDcPinSelection2.Pwm2, "LCD_DCPIN_PWM2", "PWM2 (D09) PIN");

                        choice.Option(LcdILI934xDcPinSelection2.Spi2Miso, "LCD_DCPIN_SPI2_MISO", "SPI2_MISO (D08) PIN");

                        choice.Option(LcdILI934xDcPinSelection2.Spi3Cs1X, "LCD_DCPIN_SPI3_CS1_X", "SPI3_CS1_X (D07) PIN");

                        choice.Option(LcdILI934xDcPinSelection2.Pwm0, "LCD_DCPIN_PWM0", "PWM0 (D06) PIN");

                        choice.Option(LcdILI934xDcPinSelection2.Pwm1, "LCD_DCPIN_PWM1", "PWM1 (D05) PIN");

                        choice.Option(LcdILI934xDcPinSelection2.Spi2Mosi, "LCD_DCPIN_SPI2_MOSI", "SPI2_MOSI (D04) PIN");

                        choice.Option(LcdILI934xDcPinSelection2.Pwm3, "LCD_DCPIN_PWM3", "PWM3 (D03) PIN");

                        choice.Option(LcdILI934xDcPinSelection2.HifIrqOut, "LCD_DCPIN_HIF_IRQ_OUT", "HIF_IRQ_OUT (D02) PIN");

                        choice.Option(LcdILI934xDcPinSelection2.Uart2TxE, "LCD_DCPIN_UART2_TX_E", "UART2_TX (D01) PIN");

                        choice.Option(LcdILI934xDcPinSelection2.Uart2RxE, "LCD_DCPIN_UART2_RX_E", "UART2_RX (D00) PIN");
                    });
                }
            }

            SelectedSpresenseWiFiAddOnBoardIS110B = this.Choice<SpresenseWiFiAddOnBoardIS110B>(choice =>
            {
                choice.Prompt("Spresense Wi-Fi Add-on board (iS110B)");
                choice.Default(SpresenseWiFiAddOnBoardIS110B.Value10a);
                choice.Help("Specify the hardware version of Wi-Fi Add-on board (iS110B)");

                choice.Option(SpresenseWiFiAddOnBoardIS110B.Value10a, "WIFI_BOARD_IS110B_HARDWARE_VERSION_10A", "WIFI Board iS110B v1.0A");

                choice.Option(SpresenseWiFiAddOnBoardIS110B.Value10b, "WIFI_BOARD_IS110B_HARDWARE_VERSION_10B", "WIFI Board iS110B v1.0B");

                choice.Option(SpresenseWiFiAddOnBoardIS110B.Value10c, "WIFI_BOARD_IS110B_HARDWARE_VERSION_10C", "WIFI Board iS110B v1.0C");
            });

            this.Comment("LTE Options");

            Cxd56Lte = this.Config<bool>("CXD56_LTE", isMenu: true)
                .Prompt("LTE")
                .Default(false);

            if (Cxd56Lte.Value)
            {
                SelectedLteSpiSelection = this.Choice<LteSpiSelection>(choice =>
                {
                    choice.Prompt("LTE SPI selection");
                    choice.Default(LteSpiSelection.Spi4);

                    choice.Option(LteSpiSelection.Spi4, "CXD56_LTE_SPI4", "Use SPI4");
                    if (choice.Is(LteSpiSelection.Spi4))
                    {
                        Symbols.Cxd56Spi4.Value = true;
                    }

                    choice.Option(LteSpiSelection.Spi5, "CXD56_LTE_SPI5", "Use SPI5");
                    if (choice.Is(LteSpiSelection.Spi5))
                    {
                        Symbols.Cxd56Spi5.Value = true;
                    }
                });

                if (SelectedLteSpiSelection.Is(LteSpiSelection.Spi4))
                {
                    Cxd56LteSpi4Dmac = this.Config<bool>("CXD56_LTE_SPI4_DMAC")
                        .Prompt("Use DMAC for SPI4")
                        .Default(true);
                    if (Symbols.Cxd56LteSpi4Dmac.Value)
                    {
                        Symbols.Cxd56DmacSpi4Tx.Value = true;
                        Symbols.Cxd56DmacSpi4Rx.Value = true;
                    }
                }

                if (SelectedLteSpiSelection.Is(LteSpiSelection.Spi5))
                {
                    Cxd56LteSpi5Dmac = this.Config<bool>("CXD56_LTE_SPI5_DMAC")
                        .Prompt("Use DMAC for SPI5")
                        .Default(true);
                    if (Symbols.Cxd56LteSpi5Dmac.Value)
                    {
                        Symbols.Cxd56DmacSpi5Tx.Value = true;
                        Symbols.Cxd56DmacSpi5Rx.Value = true;
                    }
                }

                Cxd56LteLateInitialize = this.Config<bool>("CXD56_LTE_LATE_INITIALIZE")
                    .Prompt("Alt1250 driver late initialize")
                    .Default(false)
                    .Help("LTE driver can be initialized on an application code after system booted up\nby enabling this configuration switch.");
            }

            if (Symbols.Cxd56Emmc.Value)
            {
                Cxd56EmmcLateInitialize = this.Config<bool>("CXD56_EMMC_LATE_INITIALIZE")
                    .Prompt("eMMC driver late initialize")
                    .Default(false)
                    .Help("eMMC driver can be initialized on an application code after system booted up\nby enabling this configuration switch.");
            }

            Cxd56Binary = this.Config<bool>("CXD56_BINARY")
                .Prompt("spk binary format")
                .Default(false)
                .Help("Create nuttx.spk binary format used on spresense board and boards\nbased on cxd56xx arch.");

            if (Symbols.Cxd56Cisif.Value)
            {
                Cxd56CameraLateInitialize = this.Config<bool>("CXD56_CAMERA_LATE_INITIALIZE")
                    .Prompt("Camera drivers late initialization")
                    .Default(false)
                    .Help("The camera drivers can be initialized on an application code after system booted up\nby enabling this configuration switch.");
            }

            if (Symbols.FsAutomounter.Value && Symbols.Cxd56Sdio.Value)
            {
                Cxd56SdcardAutomount = this.Config<bool>("CXD56_SDCARD_AUTOMOUNT")
                    .Prompt("SDCARD automounter")
                    .Default(false);
            }

            if (Cxd56SdcardAutomount.Value)
            {
                Cxd56SdcardAutomountFstype = this.Config<string>("CXD56_SDCARD_AUTOMOUNT_FSTYPE")
                    .Prompt("SDCARD file system type")
                    .Default("vfat");

                Cxd56SdcardAutomountBlkdev = this.Config<string>("CXD56_SDCARD_AUTOMOUNT_BLKDEV")
                    .Prompt("SDCARD block device")
                    .Default("/dev/mmcsd0");

                Cxd56SdcardAutomountMountpoint = this.Config<string>("CXD56_SDCARD_AUTOMOUNT_MOUNTPOINT")
                    .Prompt("SDCARD mount point")
                    .Default("/mnt/sd0");

                Cxd56SdcardAutomountDdelay = this.Config<int>("CXD56_SDCARD_AUTOMOUNT_DDELAY")
                    .Prompt("SDCARD debounce delay (milliseconds)")
                    .Default(1000);

                Cxd56SdcardAutomountUdelay = this.Config<int>("CXD56_SDCARD_AUTOMOUNT_UDELAY")
                    .Prompt("SDCARD unmount retry delay (milliseconds)")
                    .Default(2000);
            }

            SelectedEMMCPowerPinSelection = this.Choice<EMMCPowerPinSelection>(choice =>
            {
                choice.Prompt("eMMC Power Pin selection");
                choice.Default(EMMCPowerPinSelection.None);

                choice.Option(EMMCPowerPinSelection.None, "CXD56_EMMC_POWER_PIN_NONE", "None");

                choice.Option(EMMCPowerPinSelection.I2s0Bck, "CXD56_EMMC_POWER_PIN_I2S0_BCK", "Use PIN I2S0_BCK");

                choice.Option(EMMCPowerPinSelection.Uart2Cts, "CXD56_EMMC_POWER_PIN_UART2_CTS", "Use PIN UART2_CTS");
            });

            SelectedBle1507AddOnBoardResetPinSelection = this.Choice<Ble1507AddOnBoardResetPinSelection>(choice =>
            {
                choice.Prompt("BLE1507 Add-on board Reset Pin selection");
                choice.Default(Ble1507AddOnBoardResetPinSelection.None);

                choice.Option(Ble1507AddOnBoardResetPinSelection.None, "CXD56_BLE1507_RESET_PIN_NONE", "None");

                choice.Option(Ble1507AddOnBoardResetPinSelection.I2s0DataIn, "CXD56_BLE1507_RESET_PIN_I2S0_DATA_IN", "Use PIN I2S0_DATA_IN");

                choice.Option(Ble1507AddOnBoardResetPinSelection.EmmcData2, "CXD56_BLE1507_RESET_PIN_EMMC_DATA2", "Use PIN EMMC_DATA2");
            });

            if (Symbols.SensorsCxd5610Gnss.Value && Symbols.Cxd56I2c0.Value && !Symbols.Cxd56I2c0Scuseq.Value)
            {
                Cxd56GnssAddon = this.Config<bool>("CXD56_GNSS_ADDON")
                    .Prompt("CXD5610 GNSS Add-on board")
                    .Default(false)
                    .Help("The CXD5610 GNSS Add-on driver can be registered.");
            }

            if (Cxd56GnssAddon.Value)
            {
                Cxd56GnssAddonLateInitialize = this.Config<bool>("CXD56_GNSS_ADDON_LATE_INITIALIZE")
                    .Prompt("CXD5610 GNSS driver late initialization")
                    .Default(false)
                    .Help("The CXD5610 gnss driver can be initialized on an application code\nafter system booted up by enabling this configuration switch.");
            }

            if (Symbols.SensorsCxd5602pwbimu.Value)
            {
                Cxd5602pwbimuAddOnBoard = this.Add(new SpresenseCxd5602pwbimuAddOnBoardMenu());
            }
        }
    }
}

internal sealed class SpresenseAudioBasebandConfigSettingsMenu : Menu
{
    public enum AudioAnalogBlockSelection { Cxd5247, None }
    public enum OnOffOfAutomaticLevelControlSoundPressureCounterSelection { Off, Alc, Spc }
    public enum LrDataFormatDuringDmaTransfer { Lr, Rl }
    public Choice<AudioAnalogBlockSelection> SelectedAudioAnalogBlockSelection { get; private set; } = null!;
    public SpresenseCxd5247SettingsMenu Cxd5247Settings { get; private set; } = null!;
    public SpresenseI2sSettingsMenu I2sSettings { get; private set; } = null!;
    public Choice<OnOffOfAutomaticLevelControlSoundPressureCounterSelection> SelectedOnOffOfAutomaticLevelControlSoundPressureCounterSelection { get; private set; } = null!;
    public SpresenseAutomaticLevelControlSettingMenu AutomaticLevelControlSetting { get; private set; } = null!;
    public SpresenseSoundPressureCounterSettingMenu SoundPressureCounterSetting { get; private set; } = null!;
    public Choice<LrDataFormatDuringDmaTransfer> SelectedLrDataFormatDuringDmaTransfer { get; private set; } = null!;
    public Config<int> Cxd56AudioMicBootWait { get; private set; } = null!;

    internal SpresenseAudioBasebandConfigSettingsMenu() : base("Audio baseband config settings")
    {
        SelectedAudioAnalogBlockSelection = this.Choice<AudioAnalogBlockSelection>(choice =>
        {
            choice.Prompt("Audio analog block selection");
            choice.Default(AudioAnalogBlockSelection.Cxd5247);

            choice.Option(AudioAnalogBlockSelection.Cxd5247, "CXD56_AUDIO_ANALOG_CXD5247", "CXD5247");

            choice.Option(AudioAnalogBlockSelection.None, "CXD56_AUDIO_ANALOG_NONE", "System does not use audio analog block");
        });

        if (SelectedAudioAnalogBlockSelection.Is(AudioAnalogBlockSelection.Cxd5247))
        {
            Cxd5247Settings = this.Add(new SpresenseCxd5247SettingsMenu());
        }

        I2sSettings = this.Add(new SpresenseI2sSettingsMenu());

        SelectedOnOffOfAutomaticLevelControlSoundPressureCounterSelection = this.Choice<OnOffOfAutomaticLevelControlSoundPressureCounterSelection>(choice =>
        {
            choice.Prompt("ON/OFF of Automatic Level Control/Sound Pressure Counter selection");
            choice.Default(OnOffOfAutomaticLevelControlSoundPressureCounterSelection.Off);

            choice.Option(OnOffOfAutomaticLevelControlSoundPressureCounterSelection.Off, "CXD56_AUDIO_ALC_SPC_SEL_OFF", "All OFF");

            choice.Option(OnOffOfAutomaticLevelControlSoundPressureCounterSelection.Alc, "CXD56_AUDIO_ALC_SPC_SEL_ALC", "Automatic Level Control ON");

            choice.Option(OnOffOfAutomaticLevelControlSoundPressureCounterSelection.Spc, "CXD56_AUDIO_ALC_SPC_SEL_SPC", "Sound Pressure Counter ON");
        });

        if (SelectedOnOffOfAutomaticLevelControlSoundPressureCounterSelection.Is(OnOffOfAutomaticLevelControlSoundPressureCounterSelection.Alc))
        {
            AutomaticLevelControlSetting = this.Add(new SpresenseAutomaticLevelControlSettingMenu());
        }

        if (SelectedOnOffOfAutomaticLevelControlSoundPressureCounterSelection.Is(OnOffOfAutomaticLevelControlSoundPressureCounterSelection.Spc))
        {
            SoundPressureCounterSetting = this.Add(new SpresenseSoundPressureCounterSettingMenu());
        }

        SelectedLrDataFormatDuringDmaTransfer = this.Choice<LrDataFormatDuringDmaTransfer>(choice =>
        {
            choice.Prompt("LR data format during DMA transfer");
            choice.Default(LrDataFormatDuringDmaTransfer.Rl);
            choice.Help("This sets the data arrangement of left channel and right channel in\nthe data format for 16 bit DMA transfer.");

            choice.Option(LrDataFormatDuringDmaTransfer.Lr, "CXD56_AUDIO_DMA_DATA_FORMAT_LR", "allocate left channel data in most significant bit");

            choice.Option(LrDataFormatDuringDmaTransfer.Rl, "CXD56_AUDIO_DMA_DATA_FORMAT_RL", "allocate right channel data in most significant bit");
        });

        Cxd56AudioMicBootWait = this.Config<int>("CXD56_AUDIO_MIC_BOOT_WAIT")
            .Prompt("Wait time for mic booting.[msec]")
            .Default(1100)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("65535"));
    }
}

internal sealed class SpresenseCxd5602pwbimuAddOnBoardMenu : Menu
{
    public Config<bool> Cxd56Cxd5602pwbimuSpi5Dmac { get; private set; } = null!;
    public Config<bool> Cxd56Cxd5602pwbimuLateInitialize { get; private set; } = null!;

    internal SpresenseCxd5602pwbimuAddOnBoardMenu() : base("CXD5602PWBIMU Add-on board")
    {
        Cxd56Cxd5602pwbimuSpi5Dmac = this.Config<bool>("CXD56_CXD5602PWBIMU_SPI5_DMAC")
            .Prompt("Use DMAC on data transfer")
            .Default(true);
        if (Symbols.Cxd56Cxd5602pwbimuSpi5Dmac.Value)
        {
            Symbols.Cxd56Spi5.Value = true;
            Symbols.Cxd56DmacSpi5Tx.Value = true;
            Symbols.Cxd56DmacSpi5Rx.Value = true;
        }

        Cxd56Cxd5602pwbimuLateInitialize = this.Config<bool>("CXD56_CXD5602PWBIMU_LATE_INITIALIZE")
            .Prompt("CXD5602PWBIMU driver late initialization")
            .Default(false)
            .Help("The CXD5602PWBIMU driver can be initialized on an application code\nafter system booted up by enabling this configuration switch.");
    }
}

internal sealed class SpresenseCxd5247SettingsMenu : Menu
{
    public enum XTalFrequencyOfTheCxd5247 { Value24576mhz, Value49152mhz }
    public enum MicbiasVoltageOfTheCxd5247 { Value20v, Value28v }
    public enum OutputDriveStrengthOfMclkoutSelection { Weakest, Weaker, Stronger, Strongest }
    public enum OutputDriveStrengthOfClkoutDmicSelection { Weakest, Weaker, Stronger, Strongest }
    public enum OutputDriveStrengthOfDaDataSelection { Weakest, Weaker, Stronger, Strongest }
    public enum OutputDriveStrengthOfGpoASelection { Weakest, Weaker, Stronger, Strongest }
    public enum InputSourceOfCascadedIntegratorCombFilterSelection { Cxd, Dmic, None }
    public enum DriveCurrentsOfPdmSignals { Value2ma, Value4ma }
    public enum HpadcMicBiasSelection { On, Off }
    public enum VersionOfTheCxd5247 { Es2, Es3, Es4 }
    public enum SpeakerTimeSplitOnDriveSelection { Shortest, Short, Long, Longest }
    public enum SpeakerDriveModeSelection { Value4drivert, Value2drivert, Value1drivert, Lineout }
    public Choice<XTalFrequencyOfTheCxd5247> SelectedXTalFrequencyOfTheCxd5247 { get; private set; } = null!;
    public Choice<MicbiasVoltageOfTheCxd5247> SelectedMicbiasVoltageOfTheCxd5247 { get; private set; } = null!;
    public Config<Hex> Cxd56AudioMicChannelSel { get; private set; } = null!;
    public Choice<OutputDriveStrengthOfMclkoutSelection> SelectedOutputDriveStrengthOfMclkoutSelection { get; private set; } = null!;
    public Choice<OutputDriveStrengthOfClkoutDmicSelection> SelectedOutputDriveStrengthOfClkoutDmicSelection { get; private set; } = null!;
    public Choice<OutputDriveStrengthOfDaDataSelection> SelectedOutputDriveStrengthOfDaDataSelection { get; private set; } = null!;
    public Choice<OutputDriveStrengthOfGpoASelection> SelectedOutputDriveStrengthOfGpoASelection { get; private set; } = null!;
    public Choice<InputSourceOfCascadedIntegratorCombFilterSelection> SelectedInputSourceOfCascadedIntegratorCombFilterSelection { get; private set; } = null!;
    public Choice<DriveCurrentsOfPdmSignals> SelectedDriveCurrentsOfPdmSignals { get; private set; } = null!;
    public Choice<HpadcMicBiasSelection> SelectedHpadcMicBiasSelection { get; private set; } = null!;
    public Choice<VersionOfTheCxd5247> SelectedVersionOfTheCxd5247 { get; private set; } = null!;
    public Choice<SpeakerTimeSplitOnDriveSelection> SelectedSpeakerTimeSplitOnDriveSelection { get; private set; } = null!;
    public Choice<SpeakerDriveModeSelection> SelectedSpeakerDriveModeSelection { get; private set; } = null!;

    internal SpresenseCxd5247SettingsMenu() : base("CXD5247 settings")
    {
        SelectedXTalFrequencyOfTheCxd5247 = this.Choice<XTalFrequencyOfTheCxd5247>(choice =>
        {
            choice.Prompt("X'tal frequency of the CXD5247");
            choice.Default(XTalFrequencyOfTheCxd5247.Value49152mhz);

            choice.Option(XTalFrequencyOfTheCxd5247.Value24576mhz, "CXD56_AUDIO_XTAL_SEL_24_576MHZ", "24.576MHz");

            choice.Option(XTalFrequencyOfTheCxd5247.Value49152mhz, "CXD56_AUDIO_XTAL_SEL_49_152MHZ", "49.152MHz");
        });

        SelectedMicbiasVoltageOfTheCxd5247 = this.Choice<MicbiasVoltageOfTheCxd5247>(choice =>
        {
            choice.Prompt("MICBIAS voltage of the CXD5247");
            choice.Default(MicbiasVoltageOfTheCxd5247.Value20v);

            choice.Option(MicbiasVoltageOfTheCxd5247.Value20v, "CXD56_AUDIO_MICBIAS_20V", "2.0V");

            choice.Option(MicbiasVoltageOfTheCxd5247.Value28v, "CXD56_AUDIO_MICBIAS_28V", "2.8V");
        });

        Cxd56AudioMicChannelSel = this.Config<Hex>("CXD56_AUDIO_MIC_CHANNEL_SEL")
            .Prompt("MIC channel select map")
            .Default(static () => RuleValue.From("0xFFFF4321"))
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("0xFFFFFFFF"))
            .Help("This designates microphone input of the CXD5247 in matrix format.\nOne microphone can be assigned to multiple channels (CHs.)\n(Example: When DMA transfer is performed in monaural mode,\nAMIC1 is assigned to CH1 and CH2 and the same audio data is\ntransferred to the each channel)");

        SelectedOutputDriveStrengthOfMclkoutSelection = this.Choice<OutputDriveStrengthOfMclkoutSelection>(choice =>
        {
            choice.Prompt("Output drive strength of MCLKOUT selection");
            choice.Default(OutputDriveStrengthOfMclkoutSelection.Weakest);

            choice.Option(OutputDriveStrengthOfMclkoutSelection.Weakest, "CXD56_AUDIO_MCLKOUT_WEAKEST", "2mA");

            choice.Option(OutputDriveStrengthOfMclkoutSelection.Weaker, "CXD56_AUDIO_MCLKOUT_WEAKER", "4mA");

            choice.Option(OutputDriveStrengthOfMclkoutSelection.Stronger, "CXD56_AUDIO_MCLKOUT_STRONGER", "6mA");

            choice.Option(OutputDriveStrengthOfMclkoutSelection.Strongest, "CXD56_AUDIO_MCLKOUT_STRONGEST", "8mA");
        });

        SelectedOutputDriveStrengthOfClkoutDmicSelection = this.Choice<OutputDriveStrengthOfClkoutDmicSelection>(choice =>
        {
            choice.Prompt("Output drive strength of CLKOUT_DMIC selection");
            choice.Default(OutputDriveStrengthOfClkoutDmicSelection.Weakest);

            choice.Option(OutputDriveStrengthOfClkoutDmicSelection.Weakest, "CXD56_AUDIO_CLKOUT_DMIC_WEAKEST", "2mA");

            choice.Option(OutputDriveStrengthOfClkoutDmicSelection.Weaker, "CXD56_AUDIO_CLKOUT_DMIC_WEAKER", "4mA");

            choice.Option(OutputDriveStrengthOfClkoutDmicSelection.Stronger, "CXD56_AUDIO_CLKOUT_DMIC_STRONGER", "6mA");

            choice.Option(OutputDriveStrengthOfClkoutDmicSelection.Strongest, "CXD56_AUDIO_CLKOUT_DMIC_STRONGEST", "8mA");
        });

        SelectedOutputDriveStrengthOfDaDataSelection = this.Choice<OutputDriveStrengthOfDaDataSelection>(choice =>
        {
            choice.Prompt("Output drive strength of DA_DATA selection");
            choice.Default(OutputDriveStrengthOfDaDataSelection.Weakest);

            choice.Option(OutputDriveStrengthOfDaDataSelection.Weakest, "CXD56_AUDIO_DA_DATA_WEAKEST", "2mA");

            choice.Option(OutputDriveStrengthOfDaDataSelection.Weaker, "CXD56_AUDIO_DA_DATA_WEAKER", "4mA");

            choice.Option(OutputDriveStrengthOfDaDataSelection.Stronger, "CXD56_AUDIO_DA_DATA_STRONGER", "6mA");

            choice.Option(OutputDriveStrengthOfDaDataSelection.Strongest, "CXD56_AUDIO_DA_DATA_STRONGEST", "8mA");
        });

        SelectedOutputDriveStrengthOfGpoASelection = this.Choice<OutputDriveStrengthOfGpoASelection>(choice =>
        {
            choice.Prompt("Output drive strength of GPO_A selection");
            choice.Default(OutputDriveStrengthOfGpoASelection.Weakest);

            choice.Option(OutputDriveStrengthOfGpoASelection.Weakest, "CXD56_AUDIO_GPO_A_WEAKEST", "2mA");

            choice.Option(OutputDriveStrengthOfGpoASelection.Weaker, "CXD56_AUDIO_GPO_A_WEAKER", "4mA");

            choice.Option(OutputDriveStrengthOfGpoASelection.Stronger, "CXD56_AUDIO_GPO_A_STRONGER", "6mA");

            choice.Option(OutputDriveStrengthOfGpoASelection.Strongest, "CXD56_AUDIO_GPO_A_STRONGEST", "8mA");
        });

        SelectedInputSourceOfCascadedIntegratorCombFilterSelection = this.Choice<InputSourceOfCascadedIntegratorCombFilterSelection>(choice =>
        {
            choice.Prompt("Input source of Cascaded Integrator-Comb filter selection");
            choice.Default(InputSourceOfCascadedIntegratorCombFilterSelection.Cxd);

            choice.Option(InputSourceOfCascadedIntegratorCombFilterSelection.Cxd, "CXD56_AUDIO_CIC_IN_SEL_CXD", "from CXD5247");

            choice.Option(InputSourceOfCascadedIntegratorCombFilterSelection.Dmic, "CXD56_AUDIO_CIC_IN_SEL_DMIC", "from DMIC");

            choice.Option(InputSourceOfCascadedIntegratorCombFilterSelection.None, "CXD56_AUDIO_CIC_IN_SEL_NONE", "No Cascaded Integrator-Comb filter input");
        });

        SelectedDriveCurrentsOfPdmSignals = this.Choice<DriveCurrentsOfPdmSignals>(choice =>
        {
            choice.Prompt("Drive currents of PDM signals");
            choice.Default(DriveCurrentsOfPdmSignals.Value2ma);

            choice.Option(DriveCurrentsOfPdmSignals.Value2ma, "CXD56_AUDIO_PDM_LOWEMI_2MA", "2mA");

            choice.Option(DriveCurrentsOfPdmSignals.Value4ma, "CXD56_AUDIO_PDM_LOWEMI_4MA", "4mA");
        });

        SelectedHpadcMicBiasSelection = this.Choice<HpadcMicBiasSelection>(choice =>
        {
            choice.Prompt("HPADC mic bias selection");
            choice.Default(HpadcMicBiasSelection.Off);
            choice.Help("This setting depends on a circuit board configuration.\nSet \"Microphone bias is enabled\" when a microphone connected to\nHPADC should be applied with voltage from the CXD5247.\nOtherwise, set \"Microphone bias is disabled\".");

            choice.Option(HpadcMicBiasSelection.On, "CXD56_AUDIO_HPADC_MIC_BIAS_ON", "Microphone bias is enabled");

            choice.Option(HpadcMicBiasSelection.Off, "CXD56_AUDIO_HPADC_MIC_BIAS_OFF", "Microphone bias is disabled");
        });

        SelectedVersionOfTheCxd5247 = this.Choice<VersionOfTheCxd5247>(choice =>
        {
            choice.Prompt("Version of the CXD5247");
            choice.Default(VersionOfTheCxd5247.Es4);

            choice.Option(VersionOfTheCxd5247.Es2, "CXD56_CXD5247_VER_ES2", "ES Version 2.0");

            choice.Option(VersionOfTheCxd5247.Es3, "CXD56_CXD5247_VER_ES3", "ES Version 3.0");

            choice.Option(VersionOfTheCxd5247.Es4, "CXD56_CXD5247_VER_ES4", "ES Version 4.0");
        });

        if (SelectedVersionOfTheCxd5247.Is(VersionOfTheCxd5247.Es4))
        {
            SelectedSpeakerTimeSplitOnDriveSelection = this.Choice<SpeakerTimeSplitOnDriveSelection>(choice =>
            {
                choice.Prompt("Speaker time split on drive selection");
                choice.Default(SpeakerTimeSplitOnDriveSelection.Shortest);

                choice.Option(SpeakerTimeSplitOnDriveSelection.Shortest, "CXD56_AUDIO_SP_SPLIT_SHORTEST", "shortest");

                choice.Option(SpeakerTimeSplitOnDriveSelection.Short, "CXD56_AUDIO_SP_SPLIT_SHORT", "short");

                choice.Option(SpeakerTimeSplitOnDriveSelection.Long, "CXD56_AUDIO_SP_SPLIT_LONG", "long");

                choice.Option(SpeakerTimeSplitOnDriveSelection.Longest, "CXD56_AUDIO_SP_SPLIT_LONGEST", "longest");
            });

            SelectedSpeakerDriveModeSelection = this.Choice<SpeakerDriveModeSelection>(choice =>
            {
                choice.Prompt("Speaker drive mode selection");
                choice.Default(SpeakerDriveModeSelection.Lineout);

                choice.Option(SpeakerDriveModeSelection.Value4drivert, "CXD56_AUDIO_SP_DRV_4DRIVERT", "4Driver(SPK)");

                choice.Option(SpeakerDriveModeSelection.Value2drivert, "CXD56_AUDIO_SP_DRV_2DRIVERT", "2Driver");

                choice.Option(SpeakerDriveModeSelection.Value1drivert, "CXD56_AUDIO_SP_DRV_1DRIVERT", "1Driver(HP)");

                choice.Option(SpeakerDriveModeSelection.Lineout, "CXD56_AUDIO_SP_DRV_LINEOUT", "Lineout");
            });
        }
    }
}

internal sealed class SpresenseI2sSettingsMenu : Menu
{
    public enum I2s0DeviceModeSelection { Slave, Master }
    public enum I2s0FormatTypeSelection { I2s, Left }
    public enum I2s0BypassModeSelection { Enable, Disable }
    public enum I2s1DeviceModeSelection { Slave, Master }
    public enum I2s1FormatTypeSelection { I2s, Left }
    public enum I2s1BypassModeSelection { Enable, Disable }
    public enum DriveCurrentsOfI2sSignals { Value2ma, Value4ma }
    public Choice<I2s0DeviceModeSelection> SelectedI2s0DeviceModeSelection { get; private set; } = null!;
    public Choice<I2s0FormatTypeSelection> SelectedI2s0FormatTypeSelection { get; private set; } = null!;
    public Choice<I2s0BypassModeSelection> SelectedI2s0BypassModeSelection { get; private set; } = null!;
    public Config<int> Cxd56AudioI2sRate1 { get; private set; } = null!;
    public Choice<I2s1DeviceModeSelection> SelectedI2s1DeviceModeSelection { get; private set; } = null!;
    public Choice<I2s1FormatTypeSelection> SelectedI2s1FormatTypeSelection { get; private set; } = null!;
    public Choice<I2s1BypassModeSelection> SelectedI2s1BypassModeSelection { get; private set; } = null!;
    public Config<int> Cxd56AudioI2sRate2 { get; private set; } = null!;
    public Choice<DriveCurrentsOfI2sSignals> SelectedDriveCurrentsOfI2sSignals { get; private set; } = null!;

    internal SpresenseI2sSettingsMenu() : base("I2S settings")
    {
        if (Symbols.Cxd56I2s0.Value)
        {
            SelectedI2s0DeviceModeSelection = this.Choice<I2s0DeviceModeSelection>(choice =>
            {
                choice.Prompt("I2S0 device mode selection");
                choice.Default(I2s0DeviceModeSelection.Slave);
                choice.Help("This designates ports and clock modes that are connected\nas interfaces for PCM signal input and output.");

                choice.Option(I2s0DeviceModeSelection.Slave, "CXD56_AUDIO_I2S_DEVICE_1_SLAVE", "I2S0 Slave mode");

                choice.Option(I2s0DeviceModeSelection.Master, "CXD56_AUDIO_I2S_DEVICE_1_MASTER", "I2S0 Master mode");
            });

            SelectedI2s0FormatTypeSelection = this.Choice<I2s0FormatTypeSelection>(choice =>
            {
                choice.Prompt("I2S0 format type selection");
                choice.Default(I2s0FormatTypeSelection.I2s);
                choice.Help("This designates the format of PCM signals on I2S.");

                choice.Option(I2s0FormatTypeSelection.I2s, "CXD56_AUDIO_I2S_FORMAT_1_I2S", "I2S format");

                choice.Option(I2s0FormatTypeSelection.Left, "CXD56_AUDIO_I2S_FORMAT_1_LEFT", "Left Justified format");
            });

            SelectedI2s0BypassModeSelection = this.Choice<I2s0BypassModeSelection>(choice =>
            {
                choice.Prompt("I2S0 bypass mode selection");
                choice.Default(I2s0BypassModeSelection.Disable);
                choice.Help("This designates the bypass mode of the sampling rate converter.\nTo improve sound quality, set it to \"Enable\".\nThe bypass mode can be enable when audio clk_mode is Hi-Res mode,\nand I2S device mode is master mode and rate is 192kHz(192000).");

                choice.Option(I2s0BypassModeSelection.Enable, "CXD56_AUDIO_I2S_BYPASS_MODE_1_ENABLE", "Enable bypass");

                choice.Option(I2s0BypassModeSelection.Disable, "CXD56_AUDIO_I2S_BYPASS_MODE_1_DISABLE", "Disable bypass");
            });

            Cxd56AudioI2sRate1 = this.Config<int>("CXD56_AUDIO_I2S_RATE_1")
                .Prompt("I2S0 data rate")
                .Default(48000)
                .Range(static () => RuleValue.From("48000"), static () => RuleValue.From("192000"))
                .Help("This designates input and output data rate of I2S.\nThe maximum rate is 192000.");
        }

        if (Symbols.Cxd56I2s1.Value)
        {
            SelectedI2s1DeviceModeSelection = this.Choice<I2s1DeviceModeSelection>(choice =>
            {
                choice.Prompt("I2S1 device mode selection");
                choice.Default(I2s1DeviceModeSelection.Slave);
                choice.Help("This designates ports and clock modes that are connected\nas interfaces for PCM signal input and output.");

                choice.Option(I2s1DeviceModeSelection.Slave, "CXD56_AUDIO_I2S_DEVICE_2_SLAVE", "I2S1 Slave mode");

                choice.Option(I2s1DeviceModeSelection.Master, "CXD56_AUDIO_I2S_DEVICE_2_MASTER", "I2S1 Master mode");
            });

            SelectedI2s1FormatTypeSelection = this.Choice<I2s1FormatTypeSelection>(choice =>
            {
                choice.Prompt("I2S1 format type selection");
                choice.Default(I2s1FormatTypeSelection.I2s);
                choice.Help("This designates the format of PCM signals on I2S0.");

                choice.Option(I2s1FormatTypeSelection.I2s, "CXD56_AUDIO_I2S_FORMAT_2_I2S", "I2S format");

                choice.Option(I2s1FormatTypeSelection.Left, "CXD56_AUDIO_I2S_FORMAT_2_LEFT", "Left Justified format");
            });

            SelectedI2s1BypassModeSelection = this.Choice<I2s1BypassModeSelection>(choice =>
            {
                choice.Prompt("I2S1 bypass mode selection");
                choice.Default(I2s1BypassModeSelection.Disable);
                choice.Help("This designates the bypass mode of the sampling rate converter.\nTo improve sound quality, set it to \"Enable\".\nThe bypass mode can be enable when audio clk_mode is Hi-Res mode,\nand I2S device mode is master mode and rate is 192kHz(192000).");

                choice.Option(I2s1BypassModeSelection.Enable, "CXD56_AUDIO_I2S_BYPASS_MODE_2_ENABLE", "Enable bypass");

                choice.Option(I2s1BypassModeSelection.Disable, "CXD56_AUDIO_I2S_BYPASS_MODE_2_DISABLE", "Disable bypass");
            });

            Cxd56AudioI2sRate2 = this.Config<int>("CXD56_AUDIO_I2S_RATE_2")
                .Prompt("I2S1 data rate")
                .Default(48000)
                .Range(static () => RuleValue.From("48000"), static () => RuleValue.From("192000"))
                .Help("This designates input and output data rate of I2S1.\nThe maximum rate is 192000.");
        }

        SelectedDriveCurrentsOfI2sSignals = this.Choice<DriveCurrentsOfI2sSignals>(choice =>
        {
            choice.Prompt("Drive currents of I2S signals");
            choice.Default(DriveCurrentsOfI2sSignals.Value2ma);

            choice.Option(DriveCurrentsOfI2sSignals.Value2ma, "CXD56_AUDIO_I2S_LOWEMI_2MA", "2mA");

            choice.Option(DriveCurrentsOfI2sSignals.Value4ma, "CXD56_AUDIO_I2S_LOWEMI_4MA", "4mA");
        });
    }
}

internal sealed class SpresenseAutomaticLevelControlSettingMenu : Menu
{
    public Config<int> Cxd56AudioAlcKnee { get; private set; } = null!;
    public Config<int> Cxd56AudioAlcTarget { get; private set; } = null!;

    internal SpresenseAutomaticLevelControlSettingMenu() : base("Automatic Level Control setting")
    {
        Cxd56AudioAlcKnee = this.Config<int>("CXD56_AUDIO_ALC_KNEE")
            .Prompt("Knee levels of Automatic Level Control.[(1/10)dB]")
            .Default(-40)
            .Range(static () => RuleValue.From("-635"), static () => RuleValue.From("0"))
            .Help("This command sets integer values 10 times larger than knee levels of\nAutomatic Level Control. (step width: 0.5 dB) When a value within the\nrange in the table below with a number other than 0 or 5 in one's\nplace is designated, it will be regarded as a integer value round up\nto zero or five in the one's place. For example, when \"-24\" is\ndesignated, the value will be regarded as \"-20\".");

        Cxd56AudioAlcTarget = this.Config<int>("CXD56_AUDIO_ALC_TARGET")
            .Prompt("Target level of Automatic Level Control.[dB]")
            .Default(0)
            .Range(static () => RuleValue.From("-63"), static () => RuleValue.From("0"));
    }
}

internal sealed class SpresenseSoundPressureCounterSettingMenu : Menu
{
    public Config<int> Cxd56AudioSpcLimit { get; private set; } = null!;

    internal SpresenseSoundPressureCounterSettingMenu() : base("Sound Pressure Counter setting")
    {
        Cxd56AudioSpcLimit = this.Config<int>("CXD56_AUDIO_SPC_LIMIT")
            .Prompt("Limit levels of Sound Pressure Counter.[(1/10)dB]")
            .Default(0)
            .Range(static () => RuleValue.From("-250"), static () => RuleValue.From("0"))
            .Help("This command sets integer values 10 times larger than limit levels of\nSound Pressure Counter. (step width: 0.5 dB) When a value within the\nrange in the table below with a number other than 0 or 5 in one's\nplace is designated, it will be regarded as a integer value round up\nto zero or five in the one's place. For example, when \"-24\" is\ndesignated, the value will be regarded as \"-20\".");
    }
}
