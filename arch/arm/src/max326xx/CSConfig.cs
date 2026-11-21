using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Max326xx;

internal sealed class Max326xxMenu : Menu
{
    public enum MAX326xxChipSelection { Max32620, Max32621, Max32630, Max32632, Max32660 }
    public Choice<MAX326xxChipSelection> SelectedMAX326xxChipSelection { get; private set; } = null!;
    public Config<bool> ArchFamilyMax32620 { get; private set; } = null!;
    public Config<bool> ArchFamilyMax32630 { get; private set; } = null!;
    public Config<bool> ArchFamilyMax32660 { get; private set; } = null!;
    public Config<bool> Max326xxHaveAes { get; private set; } = null!;
    public Config<bool> Max326xxHaveWdog { get; private set; } = null!;
    public Config<bool> Max326xxHaveWwdog { get; private set; } = null!;
    public Config<bool> Max326xxHaveLlwdog { get; private set; } = null!;
    public Config<bool> Max326xxHaveWakeup { get; private set; } = null!;
    public Config<bool> Max326xxHaveCrc { get; private set; } = null!;
    public Config<bool> Max326xxHaveDma { get; private set; } = null!;
    public Config<bool> Max326xxHaveUsb20 { get; private set; } = null!;
    public Config<bool> Max326xxHaveTmr322 { get; private set; } = null!;
    public Config<bool> Max326xxHaveTmr323 { get; private set; } = null!;
    public Config<bool> Max326xxHaveTmr324 { get; private set; } = null!;
    public Config<bool> Max326xxHaveTmr325 { get; private set; } = null!;
    public Config<bool> Max326xxHaveTmr8 { get; private set; } = null!;
    public Config<bool> Max326xxHaveSpim2 { get; private set; } = null!;
    public Config<bool> Max326xxHaveSpis1 { get; private set; } = null!;
    public Config<bool> Max326xxHaveSpixip { get; private set; } = null!;
    public Config<bool> Max326xxHaveI2ss { get; private set; } = null!;
    public Config<bool> Max326xxHaveI2cm2 { get; private set; } = null!;
    public Config<bool> Max326xxHaveI2cs1 { get; private set; } = null!;
    public Config<bool> Max326xxHaveUart2 { get; private set; } = null!;
    public Config<bool> Max326xxHaveUart3 { get; private set; } = null!;
    public Config<bool> Max326xxHave1wirem { get; private set; } = null!;
    public Config<bool> Max326xxHaveAdc10 { get; private set; } = null!;
    public Config<bool> Max326xxHaveI2cm { get; private set; } = null!;
    public Config<bool> Max326xxHaveSpim { get; private set; } = null!;
    public Config<bool> Max326xxHaveUart { get; private set; } = null!;
    public Max326xxMAX32xxPeripheralSelectionMenu MAX32xxPeripheralSelection { get; private set; } = null!;
    public Config<bool> Max326xxIcc { get; private set; } = null!;
    public Config<bool> Max326xxDma { get; private set; } = null!;
    public Config<bool> Max326xxGpioirq { get; private set; } = null!;
    public Max326xxSpiMasterConfigurationMenu SpiMasterConfiguration { get; private set; } = null!;

    internal Max326xxMenu()
    {
        this.Comment("Maxim Integrate MAX326xx Configuration Options");

        if (Symbols.ArchChipMax326xx.Value)
        {
            SelectedMAX326xxChipSelection = this.Choice<MAX326xxChipSelection>(choice =>
            {
                choice.Prompt("MAX326xx Chip Selection");
                choice.Default(MAX326xxChipSelection.Max32630);

                if (Symbols.Experimental.Value)
                {
                    choice.Option(MAX326xxChipSelection.Max32620, "ARCH_CHIP_MAX32620", "MAX32620");
                    if (choice.Is(MAX326xxChipSelection.Max32620))
                    {
                        Symbols.ArchFamilyMax32620.Value = true;
                    }
                }

                if (Symbols.Experimental.Value)
                {
                    choice.Option(MAX326xxChipSelection.Max32621, "ARCH_CHIP_MAX32621", "MAX32621");
                    if (choice.Is(MAX326xxChipSelection.Max32621))
                    {
                        Symbols.ArchFamilyMax32620.Value = true;
                    }
                }

                if (Symbols.Experimental.Value)
                {
                    choice.Option(MAX326xxChipSelection.Max32630, "ARCH_CHIP_MAX32630", "MAX32630");
                    if (choice.Is(MAX326xxChipSelection.Max32630))
                    {
                        Symbols.ArchFamilyMax32630.Value = true;
                    }
                }

                if (Symbols.Experimental.Value)
                {
                    choice.Option(MAX326xxChipSelection.Max32632, "ARCH_CHIP_MAX32632", "MAX32632");
                    if (choice.Is(MAX326xxChipSelection.Max32632))
                    {
                        Symbols.ArchFamilyMax32630.Value = true;
                    }
                }

                choice.Option(MAX326xxChipSelection.Max32660, "ARCH_CHIP_MAX32660", "MAX32660");
                if (choice.Is(MAX326xxChipSelection.Max32660))
                {
                    Symbols.ArchFamilyMax32660.Value = true;
                }
            });
        }

        ArchFamilyMax32620 = this.Config<bool>("ARCH_FAMILY_MAX32620")
            .Default(false);
        if (Symbols.ArchFamilyMax32620.Value)
        {
            Symbols.ArchCortexm4.Value = true;
            Symbols.Max326xxHaveWwdog.Value = true;
            Symbols.Max326xxHaveLlwdog.Value = true;
            Symbols.Max326xxHaveWakeup.Value = true;
            Symbols.Max326xxHaveCrc.Value = true;
            Symbols.Max326xxHaveAes.Value = true;
            Symbols.Max326xxHaveUsb20.Value = true;
            Symbols.Max326xxHaveTmr322.Value = true;
            Symbols.Max326xxHaveTmr323.Value = true;
            Symbols.Max326xxHaveTmr324.Value = true;
            Symbols.Max326xxHaveTmr325.Value = true;
            Symbols.Max326xxHavePtengine.Raw = "y";
            Symbols.Max326xxHaveSpim2.Value = true;
            Symbols.Max326xxHaveSpis1.Value = true;
            Symbols.Max326xxHaveSpixip.Value = true;
            Symbols.Max326xxHaveI2ss.Value = true;
            Symbols.Max326xxHaveI2cm2.Value = true;
            Symbols.Max326xxHaveI2cs1.Value = true;
            Symbols.Max326xxHaveUart2.Value = true;
            Symbols.Max326xxHaveUart3.Value = true;
            Symbols.Max326xxHave1Wirem.Value = true;
            Symbols.Max326xxHaveAdc10.Value = true;
        }

        ArchFamilyMax32630 = this.Config<bool>("ARCH_FAMILY_MAX32630")
            .Default(false);
        if (Symbols.ArchFamilyMax32630.Value)
        {
            Symbols.ArchCortexm4.Value = true;
            Symbols.Max326xxHaveWwdog.Value = true;
            Symbols.Max326xxHaveLlwdog.Value = true;
            Symbols.Max326xxHaveWakeup.Value = true;
            Symbols.Max326xxHaveCrc.Value = true;
            Symbols.Max326xxHaveAes.Value = true;
            Symbols.Max326xxHaveUsb20.Value = true;
            Symbols.Max326xxHaveTmr322.Value = true;
            Symbols.Max326xxHaveTmr323.Value = true;
            Symbols.Max326xxHaveTmr324.Value = true;
            Symbols.Max326xxHaveTmr325.Value = true;
            Symbols.Max326xxHavePtengine.Raw = "y";
            Symbols.Max326xxHaveSpim2.Value = true;
            Symbols.Max326xxHaveSpixip.Value = true;
            Symbols.Max326xxHaveI2cm2.Value = true;
            Symbols.Max326xxHaveUart2.Value = true;
            Symbols.Max326xxHaveUart3.Value = true;
            Symbols.Max326xxHave1Wirem.Value = true;
            Symbols.Max326xxHaveAdc10.Value = true;
        }

        ArchFamilyMax32660 = this.Config<bool>("ARCH_FAMILY_MAX32660")
            .Default(false);
        if (Symbols.ArchFamilyMax32660.Value)
        {
            Symbols.ArchCortexm4.Value = true;
            Symbols.Max326xxHaveDma.Value = true;
            Symbols.Max326xxHaveI2cs1.Value = true;
            Symbols.Max326xxHaveSpis1.Value = true;
            Symbols.Max326xxHaveWdog.Value = true;
            Symbols.Max326xxHaveTmr8.Value = true;
        }

        Max326xxHaveAes = this.Config<bool>("MAX326XX_HAVE_AES")
            .Default(false);

        Max326xxHaveWdog = this.Config<bool>("MAX326XX_HAVE_WDOG")
            .Default(false);

        Max326xxHaveWwdog = this.Config<bool>("MAX326XX_HAVE_WWDOG")
            .Default(false);

        Max326xxHaveLlwdog = this.Config<bool>("MAX326XX_HAVE_LLWDOG")
            .Default(false);

        Max326xxHaveWakeup = this.Config<bool>("MAX326XX_HAVE_WAKEUP")
            .Default(false);

        Max326xxHaveCrc = this.Config<bool>("MAX326XX_HAVE_CRC")
            .Default(false);

        Max326xxHaveDma = this.Config<bool>("MAX326XX_HAVE_DMA")
            .Default(false);

        Max326xxHaveUsb20 = this.Config<bool>("MAX326XX_HAVE_USB20")
            .Default(false);

        Max326xxHaveTmr322 = this.Config<bool>("MAX326XX_HAVE_TMR32_2")
            .Default(false);

        Max326xxHaveTmr323 = this.Config<bool>("MAX326XX_HAVE_TMR32_3")
            .Default(false);

        Max326xxHaveTmr324 = this.Config<bool>("MAX326XX_HAVE_TMR32_4")
            .Default(false);

        Max326xxHaveTmr325 = this.Config<bool>("MAX326XX_HAVE_TMR32_5")
            .Default(false);

        Max326xxHaveTmr8 = this.Config<bool>("MAX326XX_HAVE_TMR8")
            .Default(false);

        Max326xxHaveSpim2 = this.Config<bool>("MAX326XX_HAVE_SPIM2")
            .Default(false);

        Max326xxHaveSpis1 = this.Config<bool>("MAX326XX_HAVE_SPIS1")
            .Default(false);

        Max326xxHaveSpixip = this.Config<bool>("MAX326XX_HAVE_SPIXIP")
            .Default(false);

        Max326xxHaveI2ss = this.Config<bool>("MAX326XX_HAVE_I2SS")
            .Default(false);

        Max326xxHaveI2cm2 = this.Config<bool>("MAX326XX_HAVE_I2CM2")
            .Default(false);

        Max326xxHaveI2cs1 = this.Config<bool>("MAX326XX_HAVE_I2CS1")
            .Default(false);

        Max326xxHaveUart2 = this.Config<bool>("MAX326XX_HAVE_UART2")
            .Default(false);

        Max326xxHaveUart3 = this.Config<bool>("MAX326XX_HAVE_UART3")
            .Default(false);

        Max326xxHave1wirem = this.Config<bool>("MAX326XX_HAVE_1WIREM")
            .Default(false);

        Max326xxHaveAdc10 = this.Config<bool>("MAX326XX_HAVE_ADC10")
            .Default(false);

        Max326xxHaveI2cm = this.Config<bool>("MAX326XX_HAVE_I2CM")
            .Default(false);

        Max326xxHaveSpim = this.Config<bool>("MAX326XX_HAVE_SPIM")
            .Default(false);

        Max326xxHaveUart = this.Config<bool>("MAX326XX_HAVE_UART")
            .Default(false);

        MAX32xxPeripheralSelection = this.Add(new Max326xxMAX32xxPeripheralSelectionMenu());

        Max326xxIcc = this.Config<bool>("MAX326XX_ICC")
            .Prompt("Instruction Cache Controller (ICC)")
            .Default(true);
        if (Symbols.Max326xxIcc.Value)
        {
            Symbols.Armv7mHaveIcache.Value = true;
        }

        if (Max326xxHaveDma.Value)
        {
            Max326xxDma = this.Config<bool>("MAX326XX_DMA")
                .Prompt("Standard DMA")
                .Default(false);
        }

        Max326xxGpioirq = this.Config<bool>("MAX326XX_GPIOIRQ")
            .Prompt("GPIO Interrupt Support")
            .Default(false);

        if (Max326xxHaveSpim.Value)
        {
            SpiMasterConfiguration = this.Add(new Max326xxSpiMasterConfigurationMenu());
        }
    }
}

internal sealed class Max326xxMAX32xxPeripheralSelectionMenu : Menu
{
    public Config<bool> Max326xxWdog { get; private set; } = null!;
    public Config<bool> Max326xxWwdog0 { get; private set; } = null!;
    public Config<bool> Max326xxWwdog1 { get; private set; } = null!;
    public Config<bool> Max326xxRwdog { get; private set; } = null!;
    public Config<bool> Max326xxWakeup { get; private set; } = null!;
    public Config<bool> Max326xxRtc { get; private set; } = null!;
    public Config<bool> Max326xxCrc { get; private set; } = null!;
    public Config<bool> Max326xxAes { get; private set; } = null!;
    public Config<bool> Max326xxUsb20 { get; private set; } = null!;
    public Config<bool> Max326xxTmr320 { get; private set; } = null!;
    public Config<bool> Max326xxTmr321 { get; private set; } = null!;
    public Config<bool> Max326xxTmr322 { get; private set; } = null!;
    public Config<bool> Max326xxTmr323 { get; private set; } = null!;
    public Config<bool> Max326xxTmr324 { get; private set; } = null!;
    public Config<bool> Max326xxTmr325 { get; private set; } = null!;
    public Config<bool> Max326xxTmr8 { get; private set; } = null!;
    public Config<bool> Max326xxPtengine { get; private set; } = null!;
    public Config<bool> Max326xxSpim0 { get; private set; } = null!;
    public Config<bool> Max326xxSpim1 { get; private set; } = null!;
    public Config<bool> Max326xxSpim2 { get; private set; } = null!;
    public Config<bool> Max326xxSpis0 { get; private set; } = null!;
    public Config<bool> Max326xxSpis1 { get; private set; } = null!;
    public Config<bool> Max326xxSpixip { get; private set; } = null!;
    public Config<bool> Max326xxI2ss { get; private set; } = null!;
    public Config<bool> Max326xxI2cm0 { get; private set; } = null!;
    public Config<bool> Max326xxI2cm1 { get; private set; } = null!;
    public Config<bool> Max326xxI2cm2 { get; private set; } = null!;
    public Config<bool> Max326xxI2cs0 { get; private set; } = null!;
    public Config<bool> Max326xxI2cs1 { get; private set; } = null!;
    public Config<bool> Max326xxUart0 { get; private set; } = null!;
    public Config<bool> Max326xxUart1 { get; private set; } = null!;
    public Config<bool> Max326xxUart2 { get; private set; } = null!;
    public Config<bool> Max326xxUart3 { get; private set; } = null!;
    public Config<bool> Max326xx1wirem { get; private set; } = null!;
    public Config<bool> Max326xxAdc10 { get; private set; } = null!;

    internal Max326xxMAX32xxPeripheralSelectionMenu() : base("MAX32xx Peripheral Selection")
    {
        if (Symbols.Max326xxHaveWdog.Value)
        {
            Max326xxWdog = this.Config<bool>("MAX326XX_WDOG")
                .Prompt("Watchdog Timer")
                .Default(false);
        }

        if (Symbols.Max326xxHaveWwdog.Value)
        {
            Max326xxWwdog0 = this.Config<bool>("MAX326XX_WWDOG0")
                .Prompt("Windowed Watchdog Timer (WDT0)")
                .Default(false);
        }

        if (Symbols.Max326xxHaveWwdog.Value)
        {
            Max326xxWwdog1 = this.Config<bool>("MAX326XX_WWDOG1")
                .Prompt("Low-Level Watchdog Timer (WDT1)")
                .Default(false);
        }

        if (Symbols.Max326xxHaveLlwdog.Value)
        {
            Max326xxRwdog = this.Config<bool>("MAX326XX_RWDOG")
                .Prompt("Recovery Watchdog")
                .Default(false);
        }

        if (Symbols.Max326xxHaveWakeup.Value)
        {
            Max326xxWakeup = this.Config<bool>("MAX326XX_WAKEUP")
                .Prompt("Wakeup Timer")
                .Default(false);
        }

        Max326xxRtc = this.Config<bool>("MAX326XX_RTC")
            .Prompt("RTC")
            .Default(false);

        if (Symbols.Max326xxHaveCrc.Value)
        {
            Max326xxCrc = this.Config<bool>("MAX326XX_CRC")
                .Prompt("CRC 16/32")
                .Default(false);
        }

        if (Symbols.Max326xxHaveAes.Value)
        {
            Max326xxAes = this.Config<bool>("MAX326XX_AES")
                .Prompt("AES 128, 192, 256")
                .Default(false);
        }

        if (Symbols.Max326xxHaveUsb20.Value)
        {
            Max326xxUsb20 = this.Config<bool>("MAX326XX_USB20")
                .Prompt("USB 2.0 Device")
                .Default(false);
        }

        Max326xxTmr320 = this.Config<bool>("MAX326XX_TMR32_0")
            .Prompt("32-Bit Timer 0")
            .Default(false);

        Max326xxTmr321 = this.Config<bool>("MAX326XX_TMR32_1")
            .Prompt("32-Bit Timer 1")
            .Default(false);

        if (Symbols.Max326xxHaveTmr322.Value)
        {
            Max326xxTmr322 = this.Config<bool>("MAX326XX_TMR32_2")
                .Prompt("32-Bit Timer 2")
                .Default(false);
        }

        if (Symbols.Max326xxHaveTmr323.Value)
        {
            Max326xxTmr323 = this.Config<bool>("MAX326XX_TMR32_3")
                .Prompt("32-Bit Timer 3")
                .Default(false);
        }

        if (Symbols.Max326xxHaveTmr324.Value)
        {
            Max326xxTmr324 = this.Config<bool>("MAX326XX_TMR32_4")
                .Prompt("32-Bit Timer 4")
                .Default(false);
        }

        if (Symbols.Max326xxHaveTmr325.Value)
        {
            Max326xxTmr325 = this.Config<bool>("MAX326XX_TMR32_5")
                .Prompt("32-Bit Timer 5")
                .Default(false);
        }

        if (Symbols.Max326xxHaveTmr8.Value)
        {
            Max326xxTmr8 = this.Config<bool>("MAX326XX_TMR8")
                .Prompt("8-Bit Timer")
                .Default(false);
        }

        if (Symbols.Max326xxHavePtengine.Raw)
        {
            Max326xxPtengine = this.Config<bool>("MAX326XX_PTENGINE")
                .Prompt("Pulse Train Engine")
                .Default(false);
        }

        Max326xxSpim0 = this.Config<bool>("MAX326XX_SPIM0")
            .Prompt("SPI Master 0")
            .Default(false);
        if (Symbols.Max326xxSpim0.Value)
        {
            Symbols.Max326xxHaveSpim.Value = true;
        }

        Max326xxSpim1 = this.Config<bool>("MAX326XX_SPIM1")
            .Prompt("SPI Master 1")
            .Default(false);
        if (Symbols.Max326xxSpim1.Value)
        {
            Symbols.Max326xxHaveSpim.Value = true;
        }

        if (Symbols.Max326xxHaveSpim2.Value)
        {
            Max326xxSpim2 = this.Config<bool>("MAX326XX_SPIM2")
                .Prompt("SPI Master 2")
                .Default(false);
            if (Symbols.Max326xxSpim2.Value)
            {
                Symbols.Max326xxHaveSpim.Value = true;
            }
        }

        if (!Max326xxSpim0.Value || !Symbols.ArchFamilyMax32660.Value)
        {
            Max326xxSpis0 = this.Config<bool>("MAX326XX_SPIS0")
                .Prompt("SPI Slave 0")
                .Default(false);
        }

        if (Symbols.Max326xxHaveSpis1.Value)
        {
            if (!Max326xxSpim1.Value || !Symbols.ArchFamilyMax32660.Value)
            {
                Max326xxSpis1 = this.Config<bool>("MAX326XX_SPIS1")
                    .Prompt("SPI Slave 1")
                    .Default(false);
            }
        }

        if (Symbols.Max326xxHaveSpixip.Value)
        {
            Max326xxSpixip = this.Config<bool>("MAX326XX_SPIXIP")
                .Prompt("SPI XIP")
                .Default(false);
        }

        if (Symbols.Max326xxHaveI2ss.Value)
        {
            Max326xxI2ss = this.Config<bool>("MAX326XX_I2SS")
                .Prompt("I2S Slave")
                .Default(false);
        }

        Max326xxI2cm0 = this.Config<bool>("MAX326XX_I2CM0")
            .Prompt("I2C Master 0")
            .Default(false);
        if (Symbols.Max326xxI2cm0.Value)
        {
            Symbols.Max326xxHaveI2cm.Value = true;
        }

        Max326xxI2cm1 = this.Config<bool>("MAX326XX_I2CM1")
            .Prompt("I2C Master 1")
            .Default(false);
        if (Symbols.Max326xxI2cm1.Value)
        {
            Symbols.Max326xxHaveI2cm.Value = true;
        }

        if (Symbols.Max326xxHaveI2cm2.Value)
        {
            Max326xxI2cm2 = this.Config<bool>("MAX326XX_I2CM2")
                .Prompt("I2C Master 2")
                .Default(false);
            if (Symbols.Max326xxI2cm2.Value)
            {
                Symbols.Max326xxHaveI2cm.Value = true;
            }
        }

        if (!Max326xxI2cm0.Value || !Symbols.ArchFamilyMax32660.Value)
        {
            Max326xxI2cs0 = this.Config<bool>("MAX326XX_I2CS0")
                .Prompt("I2C Slave 0")
                .Default(false);
        }

        if (Symbols.Max326xxHaveI2cs1.Value)
        {
            if (!Max326xxI2cm1.Value || !Symbols.ArchFamilyMax32660.Value)
            {
                Max326xxI2cs1 = this.Config<bool>("MAX326XX_I2CS1")
                    .Prompt("I2C Slave 1")
                    .Default(false);
            }
        }

        Max326xxUart0 = this.Config<bool>("MAX326XX_UART0")
            .Prompt("UART 0")
            .Default(false);
        if (Symbols.Max326xxUart0.Value)
        {
            Symbols.Max326xxHaveUart.Value = true;
            Symbols.Uart0Serialdriver.Value = true;
        }

        Max326xxUart1 = this.Config<bool>("MAX326XX_UART1")
            .Prompt("UART 1")
            .Default(false);
        if (Symbols.Max326xxUart1.Value)
        {
            Symbols.Max326xxHaveUart.Value = true;
            Symbols.Uart1Serialdriver.Value = true;
        }

        if (Symbols.Max326xxHaveUart2.Value)
        {
            Max326xxUart2 = this.Config<bool>("MAX326XX_UART2")
                .Prompt("UART 2")
                .Default(false);
            if (Symbols.Max326xxUart2.Value)
            {
                Symbols.Max326xxHaveUart.Value = true;
                Symbols.Uart2Serialdriver.Value = true;
            }
        }

        if (Symbols.Max326xxHaveUart3.Value)
        {
            Max326xxUart3 = this.Config<bool>("MAX326XX_UART3")
                .Prompt("UART 3")
                .Default(false);
            if (Symbols.Max326xxUart3.Value)
            {
                Symbols.Uart3Serialdriver.Value = true;
            }
        }

        if (Symbols.Max326xxHave1Wirem.Value)
        {
            Max326xx1wirem = this.Config<bool>("MAX326XX_1WIREM")
                .Prompt("1-Wire Master")
                .Default(false);
        }

        if (Symbols.Max326xxHaveAdc10.Value)
        {
            Max326xxAdc10 = this.Config<bool>("MAX326XX_ADC10")
                .Prompt("10-Bit ADC")
                .Default(false);
        }
    }
}

internal sealed class Max326xxSpiMasterConfigurationMenu : Menu
{
    public Config<bool> Max326xx3wire { get; private set; } = null!;
    public Config<bool> Max326SpiRegdebug { get; private set; } = null!;

    internal Max326xxSpiMasterConfigurationMenu() : base("SPI Master Configuration")
    {
        if (Symbols.Max326xxSpim0.Value)
        {
            Max326xx3wire = this.Config<bool>("MAX326XX_3WIRE")
                .Prompt("SP0 3-pin mode")
                .Default(false)
                .Help("By default, 4-pin mode is supported(MISO, MOSI, SCK, SS).  Selecting\nthis option enables 3-pin mode (SOSI, SCK, SS).  The SISO pin is bi-\ndirectional, half duplex in the 3-pin mode.\n\nREVISIT:  Perhaps this should be an on-the-fly configuration as an\nSPI \"Hardware Feature\" so that we can support 3-wire and 4-wire\ndevices on the same SPI bus?");
        }

        if (Symbols.DebugMemcardInfo.Value)
        {
            Max326SpiRegdebug = this.Config<bool>("MAX326_SPI_REGDEBUG")
                .Prompt("SPI Register level debug")
                .Default(false)
                .Help("Output detailed register-level SPI device debug information.\nVery invasive! Requires also DEBUG_MEMCARD_INFO.");
        }
    }
}
