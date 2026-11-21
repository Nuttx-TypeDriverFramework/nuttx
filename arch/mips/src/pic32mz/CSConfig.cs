using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Mips.Src.Pic32mz;

internal sealed class Pic32mzMenu : Menu
{
    public enum Pic32mzChipSelection { Pic32mz2048ech, Pic32mz2048ecm, Pic32mz2048efg, Pic32mz2048efh, Pic32mz2048efm }
    public Choice<Pic32mzChipSelection> SelectedPic32mzChipSelection { get; private set; } = null!;
    public Config<bool> ArchChipPic32mzec { get; private set; } = null!;
    public Config<bool> ArchChipPic32mzef { get; private set; } = null!;
    public Config<bool> Pic32mzMvec { get; private set; } = null!;
    public Config<bool> Pic32mzSpi { get; private set; } = null!;
    public Config<bool> Pic32mzI2c { get; private set; } = null!;
    public Config<bool> Pic32mzTimer { get; private set; } = null!;
    public Config<bool> Pic32mzT1 { get; private set; } = null!;
    public Pic32mzPeripheralSupportMenu PeripheralSupport { get; private set; } = null!;
    public Pic32mzTimerConfigurationMenu TimerConfiguration { get; private set; } = null!;
    public Config<bool> Pic32mzGpioirq { get; private set; } = null!;
    public Config<bool> Pic32mzGpioirqPorta { get; private set; } = null!;
    public Config<bool> Pic32mzGpioirqPortb { get; private set; } = null!;
    public Config<bool> Pic32mzGpioirqPortc { get; private set; } = null!;
    public Config<bool> Pic32mzGpioirqPortd { get; private set; } = null!;
    public Config<bool> Pic32mzGpioirqPorte { get; private set; } = null!;
    public Config<bool> Pic32mzGpioirqPortf { get; private set; } = null!;
    public Config<bool> Pic32mzGpioirqPortg { get; private set; } = null!;
    public Config<bool> Pic32mzGpioirqPorth { get; private set; } = null!;
    public Config<bool> Pic32mzGpioirqPortj { get; private set; } = null!;
    public Config<bool> Pic32mzGpioirqPortk { get; private set; } = null!;
    public Pic32mzSpiDriverConfigurationMenu SpiDriverConfiguration { get; private set; } = null!;
    public Pic32mzI2cDriverConfigurationMenu I2cDriverConfiguration { get; private set; } = null!;
    public Config<bool> Pic32mzT1Sosc { get; private set; } = null!;
    public Pic32mzPhyEthernetDeviceDriverSettingsMenu PhyEthernetDeviceDriverSettings { get; private set; } = null!;
    public Pic32mzDeviceConfiguration0Devcfg0Menu DeviceConfiguration0Devcfg0 { get; private set; } = null!;
    public Pic32mzDeviceConfiguration1Devcfg1Menu DeviceConfiguration1Devcfg1 { get; private set; } = null!;
    public Pic32mzDeviceConfiguration3Devcfg3Menu DeviceConfiguration3Devcfg3 { get; private set; } = null!;

    internal Pic32mzMenu()
    {
        if (Symbols.ArchChipPic32mz.Value)
        {
            this.Comment("PIC32MZ Configuration Options");

            SelectedPic32mzChipSelection = this.Choice<Pic32mzChipSelection>(choice =>
            {
                choice.Prompt("PIC32MZ chip selection");
                choice.Default(Pic32mzChipSelection.Pic32mz2048ech);

                choice.Option(Pic32mzChipSelection.Pic32mz2048ech, "ARCH_CHIP_PIC32MZ2048ECH", "PIC32MZ2048ECH")
                    .Help("Microchip PIC32MZ2048ECH (MIPS32 microAptiv) such as the\nPIC32MZ2048ECH144-I/PH used with the PIC32MZ EC STARTER KIT\nDM320006 (no longer available)");
                if (choice.Is(Pic32mzChipSelection.Pic32mz2048ech))
                {
                    Symbols.ArchChipPic32mzec.Value = true;
                }

                choice.Option(Pic32mzChipSelection.Pic32mz2048ecm, "ARCH_CHIP_PIC32MZ2048ECM", "PIC32MZ2048ECM")
                    .Help("Microchip PIC32MZ2048ECM with Crypto Engine (MIPS32 microAptiv) such as\nthe ARCH_CHIP_PIC32MZ2048ECM144-I/PH used with the PIC32MZ EC\nSTARTER KIT DM320006-C (no longer available)");
                if (choice.Is(Pic32mzChipSelection.Pic32mz2048ecm))
                {
                    Symbols.ArchChipPic32mzec.Value = true;
                }

                choice.Option(Pic32mzChipSelection.Pic32mz2048efg, "ARCH_CHIP_PIC32MZ2048EFG", "PIC32MZ2048EFG")
                    .Help("Microchip PIC32MZ2048EFG (MIPS32 M5150) such as the\nPIC32MZ2048EFG100 used in the chipKIT Wi-FIRE.");
                if (choice.Is(Pic32mzChipSelection.Pic32mz2048efg))
                {
                    Symbols.ArchChipPic32mzef.Value = true;
                }

                choice.Option(Pic32mzChipSelection.Pic32mz2048efh, "ARCH_CHIP_PIC32MZ2048EFH", "PIC32MZ2048EFH")
                    .Help("Microchip PIC32MZ2048EFH (MIPS32 M5150) such as the\nPIC32MZ2048EFH144-I/PH used in the PIC32MZ EF STARTER KIT or as the\nPIC32MZ2048EFH100 used with the Mikroe Flip&Click for PIC32MZ.");
                if (choice.Is(Pic32mzChipSelection.Pic32mz2048efh))
                {
                    Symbols.ArchChipPic32mzef.Value = true;
                }

                choice.Option(Pic32mzChipSelection.Pic32mz2048efm, "ARCH_CHIP_PIC32MZ2048EFM", "PIC32MZ2048EFM")
                    .Help("Microchip PIC32MZ2048EFH with Crypto Engine (MIPS32 M5150) such as\nthe PIC32MZ2048EFM144-I/PH used in the PIC32MZ EF STARTER KIT");
                if (choice.Is(Pic32mzChipSelection.Pic32mz2048efm))
                {
                    Symbols.ArchChipPic32mzef.Value = true;
                }
            });

            ArchChipPic32mzec = this.Config<bool>("ARCH_CHIP_PIC32MZEC")
                .Default(false);
            if (Symbols.ArchChipPic32mzec.Value)
            {
                Symbols.ArchMipsMicroaptiv.Value = true;
                Symbols.Mips32HaveIcache.Value = true;
                Symbols.Mips32HaveDcache.Value = true;
            }

            ArchChipPic32mzef = this.Config<bool>("ARCH_CHIP_PIC32MZEF")
                .Default(false);
            if (Symbols.ArchChipPic32mzef.Value)
            {
                Symbols.ArchMipsM5150.Value = true;
                Symbols.Mips32HaveIcache.Value = true;
                Symbols.Mips32HaveDcache.Value = true;
            }

            Pic32mzMvec = this.Config<bool>("PIC32MZ_MVEC")
                .Default(false);

            Pic32mzSpi = this.Config<bool>("PIC32MZ_SPI")
                .Default(false);

            Pic32mzI2c = this.Config<bool>("PIC32MZ_I2C")
                .Default(false);

            Pic32mzTimer = this.Config<bool>("PIC32MZ_TIMER")
                .Default(false);

            Pic32mzT1 = this.Config<bool>("PIC32MZ_T1")
                .Default(true);

            PeripheralSupport = this.Add(new Pic32mzPeripheralSupportMenu());

            TimerConfiguration = this.Add(new Pic32mzTimerConfigurationMenu());

            Pic32mzGpioirq = this.Config<bool>("PIC32MZ_GPIOIRQ", isMenu: true)
                .Prompt("GPIO Interrupt Support")
                .Default(false)
                .Help("Build in support for interrupts based on GPIO inputs from IOPorts");

            if (Pic32mzGpioirq.Value)
            {
                Pic32mzGpioirqPorta = this.Config<bool>("PIC32MZ_GPIOIRQ_PORTA")
                    .Prompt("I/O PORTA Interrupt Support")
                    .Default(false);

                Pic32mzGpioirqPortb = this.Config<bool>("PIC32MZ_GPIOIRQ_PORTB")
                    .Prompt("I/O PORTB Interrupt Support")
                    .Default(false);

                Pic32mzGpioirqPortc = this.Config<bool>("PIC32MZ_GPIOIRQ_PORTC")
                    .Prompt("I/O PORTC Interrupt Support")
                    .Default(false);

                Pic32mzGpioirqPortd = this.Config<bool>("PIC32MZ_GPIOIRQ_PORTD")
                    .Prompt("I/O PORTD Interrupt Support")
                    .Default(false);

                Pic32mzGpioirqPorte = this.Config<bool>("PIC32MZ_GPIOIRQ_PORTE")
                    .Prompt("I/O PORTE Interrupt Support")
                    .Default(false);

                Pic32mzGpioirqPortf = this.Config<bool>("PIC32MZ_GPIOIRQ_PORTF")
                    .Prompt("I/O PORTF Interrupt Support")
                    .Default(false);

                Pic32mzGpioirqPortg = this.Config<bool>("PIC32MZ_GPIOIRQ_PORTG")
                    .Prompt("I/O PORTG Interrupt Support")
                    .Default(false);

                Pic32mzGpioirqPorth = this.Config<bool>("PIC32MZ_GPIOIRQ_PORTH")
                    .Prompt("I/O PORTH Interrupt Support")
                    .Default(false);

                Pic32mzGpioirqPortj = this.Config<bool>("PIC32MZ_GPIOIRQ_PORTJ")
                    .Prompt("I/O PORTJ Interrupt Support")
                    .Default(false);

                Pic32mzGpioirqPortk = this.Config<bool>("PIC32MZ_GPIOIRQ_PORTK")
                    .Prompt("I/O PORTK Interrupt Support")
                    .Default(false);
            }

            if (Pic32mzSpi.Value)
            {
                SpiDriverConfiguration = this.Add(new Pic32mzSpiDriverConfigurationMenu());
            }

            if (Pic32mzI2c.Value)
            {
                I2cDriverConfiguration = this.Add(new Pic32mzI2cDriverConfigurationMenu());
            }

            if (Pic32mzT1.Value)
            {
                Pic32mzT1Sosc = this.Config<bool>("PIC32MZ_T1_SOSC")
                    .Default(false);
            }

            if (Symbols.Pic32mzEthernet.Value)
            {
                PhyEthernetDeviceDriverSettings = this.Add(new Pic32mzPhyEthernetDeviceDriverSettingsMenu());
            }

            DeviceConfiguration0Devcfg0 = this.Add(new Pic32mzDeviceConfiguration0Devcfg0Menu());

            DeviceConfiguration1Devcfg1 = this.Add(new Pic32mzDeviceConfiguration1Devcfg1Menu());

            DeviceConfiguration3Devcfg3 = this.Add(new Pic32mzDeviceConfiguration3Devcfg3Menu());
        }
    }
}

internal sealed class Pic32mzPeripheralSupportMenu : Menu
{
    public Config<bool> Pic32mzWdt { get; private set; } = null!;
    public Config<bool> Pic32mzT2 { get; private set; } = null!;
    public Config<bool> Pic32mzT3 { get; private set; } = null!;
    public Config<bool> Pic32mzT4 { get; private set; } = null!;
    public Config<bool> Pic32mzT5 { get; private set; } = null!;
    public Config<bool> Pic32mzT6 { get; private set; } = null!;
    public Config<bool> Pic32mzT7 { get; private set; } = null!;
    public Config<bool> Pic32mzT8 { get; private set; } = null!;
    public Config<bool> Pic32mzT9 { get; private set; } = null!;
    public Config<bool> Pic32mzIc1 { get; private set; } = null!;
    public Config<bool> Pic32mzIc2 { get; private set; } = null!;
    public Config<bool> Pic32mzIc3 { get; private set; } = null!;
    public Config<bool> Pic32mzIc4 { get; private set; } = null!;
    public Config<bool> Pic32mzIc5 { get; private set; } = null!;
    public Config<bool> Pic32mzOc1 { get; private set; } = null!;
    public Config<bool> Pic32mzOc2 { get; private set; } = null!;
    public Config<bool> Pic32mzOc3 { get; private set; } = null!;
    public Config<bool> Pic32mzOc4 { get; private set; } = null!;
    public Config<bool> Pic32mzOc5 { get; private set; } = null!;
    public Config<bool> Pic32mzI2c1 { get; private set; } = null!;
    public Config<bool> Pic32mzI2c2 { get; private set; } = null!;
    public Config<bool> Pic32mzI2c3 { get; private set; } = null!;
    public Config<bool> Pic32mzI2c4 { get; private set; } = null!;
    public Config<bool> Pic32mzI2c5 { get; private set; } = null!;
    public Config<bool> Pic32mzSpi1 { get; private set; } = null!;
    public Config<bool> Pic32mzSpi2 { get; private set; } = null!;
    public Config<bool> Pic32mzSpi3 { get; private set; } = null!;
    public Config<bool> Pic32mzSpi4 { get; private set; } = null!;
    public Config<bool> Pic32mzSpi5 { get; private set; } = null!;
    public Config<bool> Pic32mzSpi6 { get; private set; } = null!;
    public Config<bool> Pic32mzUart1 { get; private set; } = null!;
    public Config<bool> Pic32mzUart2 { get; private set; } = null!;
    public Config<bool> Pic32mzUart3 { get; private set; } = null!;
    public Config<bool> Pic32mzUart4 { get; private set; } = null!;
    public Config<bool> Pic32mzUart5 { get; private set; } = null!;
    public Config<bool> Pic32mzUart6 { get; private set; } = null!;
    public Config<bool> Pic32mzUartBreaks { get; private set; } = null!;
    public Config<bool> Pic32mzSerialbrkBsdcompat { get; private set; } = null!;
    public Config<bool> Pic32mzAdc { get; private set; } = null!;
    public Config<bool> Pic32mzPmp { get; private set; } = null!;
    public Config<bool> Pic32mzCm1 { get; private set; } = null!;
    public Config<bool> Pic32mzCm2 { get; private set; } = null!;
    public Config<bool> Pic32mzCm3 { get; private set; } = null!;
    public Config<bool> Pic32mzRtcc { get; private set; } = null!;
    public Config<bool> Pic32mzDma { get; private set; } = null!;
    public Config<bool> Pic32mzFlash { get; private set; } = null!;
    public Config<bool> Pic32mzUsbdev { get; private set; } = null!;
    public Config<bool> Pic32mzUsbhost { get; private set; } = null!;
    public Config<bool> Pic32mzCan1 { get; private set; } = null!;
    public Config<bool> Pic32mzCan2 { get; private set; } = null!;
    public Config<bool> Pic32mzEthernet { get; private set; } = null!;
    public Config<bool> Pic32mzCtmu { get; private set; } = null!;

    internal Pic32mzPeripheralSupportMenu() : base("PIC32MZ Peripheral Support")
    {
        Pic32mzWdt = this.Config<bool>("PIC32MZ_WDT")
            .Prompt("Watchdog timer (WDT)")
            .Default(false);

        Pic32mzT2 = this.Config<bool>("PIC32MZ_T2")
            .Prompt("Timer 2 (T2)")
            .Default(false);
        if (Symbols.Pic32mzT2.Value)
        {
            Symbols.Pic32mzTimer.Value = true;
        }

        Pic32mzT3 = this.Config<bool>("PIC32MZ_T3")
            .Prompt("Timer 3 (T3)")
            .Default(false);
        if (Symbols.Pic32mzT3.Value)
        {
            Symbols.Pic32mzTimer.Value = true;
        }

        Pic32mzT4 = this.Config<bool>("PIC32MZ_T4")
            .Prompt("Timer 4 (T4)")
            .Default(false);
        if (Symbols.Pic32mzT4.Value)
        {
            Symbols.Pic32mzTimer.Value = true;
        }

        Pic32mzT5 = this.Config<bool>("PIC32MZ_T5")
            .Prompt("Timer 5 (T5)")
            .Default(false);
        if (Symbols.Pic32mzT5.Value)
        {
            Symbols.Pic32mzTimer.Value = true;
        }

        Pic32mzT6 = this.Config<bool>("PIC32MZ_T6")
            .Prompt("Timer 6 (T6)")
            .Default(false);
        if (Symbols.Pic32mzT6.Value)
        {
            Symbols.Pic32mzTimer.Value = true;
        }

        Pic32mzT7 = this.Config<bool>("PIC32MZ_T7")
            .Prompt("Timer 7 (T7)")
            .Default(false);
        if (Symbols.Pic32mzT7.Value)
        {
            Symbols.Pic32mzTimer.Value = true;
        }

        Pic32mzT8 = this.Config<bool>("PIC32MZ_T8")
            .Prompt("Timer 8 (T8)")
            .Default(false);
        if (Symbols.Pic32mzT8.Value)
        {
            Symbols.Pic32mzTimer.Value = true;
        }

        Pic32mzT9 = this.Config<bool>("PIC32MZ_T9")
            .Prompt("Timer 9 (T9)")
            .Default(false);
        if (Symbols.Pic32mzT9.Value)
        {
            Symbols.Pic32mzTimer.Value = true;
        }

        Pic32mzIc1 = this.Config<bool>("PIC32MZ_IC1")
            .Prompt("Input Capture 1 (IC1)")
            .Default(false);

        Pic32mzIc2 = this.Config<bool>("PIC32MZ_IC2")
            .Prompt("Input Capture 2 (IC2)")
            .Default(false);

        Pic32mzIc3 = this.Config<bool>("PIC32MZ_IC3")
            .Prompt("Input Capture 3 (IC3)")
            .Default(false);

        Pic32mzIc4 = this.Config<bool>("PIC32MZ_IC4")
            .Prompt("Input Capture 4 (IC4)")
            .Default(false);

        Pic32mzIc5 = this.Config<bool>("PIC32MZ_IC5")
            .Prompt("Input Capture 5 (IC5)")
            .Default(false);

        Pic32mzOc1 = this.Config<bool>("PIC32MZ_OC1")
            .Prompt("Output Compare 1 (OC1)")
            .Default(false);

        Pic32mzOc2 = this.Config<bool>("PIC32MZ_OC2")
            .Prompt("Output Compare 2 (OC2)")
            .Default(false);

        Pic32mzOc3 = this.Config<bool>("PIC32MZ_OC3")
            .Prompt("Output Compare 3 (OC3)")
            .Default(false);

        Pic32mzOc4 = this.Config<bool>("PIC32MZ_OC4")
            .Prompt("Output Compare 4 (OC4)")
            .Default(false);

        Pic32mzOc5 = this.Config<bool>("PIC32MZ_OC5")
            .Prompt("Output Compare 5 (OC5)")
            .Default(false);

        Pic32mzI2c1 = this.Config<bool>("PIC32MZ_I2C1")
            .Prompt("I2C1")
            .Default(false);
        if (Symbols.Pic32mzI2c1.Value)
        {
            Symbols.Pic32mzI2c.Value = true;
        }

        Pic32mzI2c2 = this.Config<bool>("PIC32MZ_I2C2")
            .Prompt("I2C2")
            .Default(false);
        if (Symbols.Pic32mzI2c2.Value)
        {
            Symbols.Pic32mzI2c.Value = true;
        }

        Pic32mzI2c3 = this.Config<bool>("PIC32MZ_I2C3")
            .Prompt("I2C3")
            .Default(false);
        if (Symbols.Pic32mzI2c3.Value)
        {
            Symbols.Pic32mzI2c.Value = true;
        }

        Pic32mzI2c4 = this.Config<bool>("PIC32MZ_I2C4")
            .Prompt("I2C4")
            .Default(false);
        if (Symbols.Pic32mzI2c4.Value)
        {
            Symbols.Pic32mzI2c.Value = true;
        }

        Pic32mzI2c5 = this.Config<bool>("PIC32MZ_I2C5")
            .Prompt("I2C5")
            .Default(false);
        if (Symbols.Pic32mzI2c5.Value)
        {
            Symbols.Pic32mzI2c.Value = true;
        }

        Pic32mzSpi1 = this.Config<bool>("PIC32MZ_SPI1")
            .Prompt("SPI1")
            .Default(false);
        if (Symbols.Pic32mzSpi1.Value)
        {
            Symbols.Pic32mzSpi.Value = true;
        }

        Pic32mzSpi2 = this.Config<bool>("PIC32MZ_SPI2")
            .Prompt("SPI2")
            .Default(false);
        if (Symbols.Pic32mzSpi2.Value)
        {
            Symbols.Pic32mzSpi.Value = true;
        }

        Pic32mzSpi3 = this.Config<bool>("PIC32MZ_SPI3")
            .Prompt("SPI3")
            .Default(false);
        if (Symbols.Pic32mzSpi3.Value)
        {
            Symbols.Pic32mzSpi.Value = true;
        }

        Pic32mzSpi4 = this.Config<bool>("PIC32MZ_SPI4")
            .Prompt("SPI4")
            .Default(false);
        if (Symbols.Pic32mzSpi4.Value)
        {
            Symbols.Pic32mzSpi.Value = true;
        }

        Pic32mzSpi5 = this.Config<bool>("PIC32MZ_SPI5")
            .Prompt("SPI5")
            .Default(false);
        if (Symbols.Pic32mzSpi5.Value)
        {
            Symbols.Pic32mzSpi.Value = true;
        }

        Pic32mzSpi6 = this.Config<bool>("PIC32MZ_SPI6")
            .Prompt("SPI6")
            .Default(false);
        if (Symbols.Pic32mzSpi6.Value)
        {
            Symbols.Pic32mzSpi.Value = true;
        }

        Pic32mzUart1 = this.Config<bool>("PIC32MZ_UART1")
            .Prompt("UART1")
            .Default(false);
        if (Symbols.Pic32mzUart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Pic32mzUart2 = this.Config<bool>("PIC32MZ_UART2")
            .Prompt("UART2")
            .Default(false);
        if (Symbols.Pic32mzUart2.Value)
        {
            Symbols.Uart2Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Pic32mzUart3 = this.Config<bool>("PIC32MZ_UART3")
            .Prompt("UART3")
            .Default(false);
        if (Symbols.Pic32mzUart3.Value)
        {
            Symbols.Uart3Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Pic32mzUart4 = this.Config<bool>("PIC32MZ_UART4")
            .Prompt("UART4")
            .Default(false);
        if (Symbols.Pic32mzUart4.Value)
        {
            Symbols.Uart4Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Pic32mzUart5 = this.Config<bool>("PIC32MZ_UART5")
            .Prompt("UART5")
            .Default(false);
        if (Symbols.Pic32mzUart5.Value)
        {
            Symbols.Uart5Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Pic32mzUart6 = this.Config<bool>("PIC32MZ_UART6")
            .Prompt("UART6")
            .Default(false);
        if (Symbols.Pic32mzUart6.Value)
        {
            Symbols.Uart6Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        if (Pic32mzUart1.Value || Pic32mzUart2.Value || Pic32mzUart3.Value || Pic32mzUart4.Value || Pic32mzUart5.Value || Pic32mzUart6.Value)
        {
            Pic32mzUartBreaks = this.Config<bool>("PIC32MZ_UART_BREAKS")
                .Prompt("Add TIOxSBRK to support sending Breaks")
                .Default(false)
                .Help("Add TIOCxBRK routines to send a line break per the PIC32MZ manual.\nThe break consists of a start bit, 12 zero bits, and a stop bit.\nThis is not a BSD compatible break.");
        }

        if (Pic32mzUartBreaks.Value)
        {
            Pic32mzSerialbrkBsdcompat = this.Config<bool>("PIC32MZ_SERIALBRK_BSDCOMPAT")
                .Prompt("Use GPIO to send Break")
                .Default(false)
                .Help("Enable using GPIO on the TX pin to send a BSD compatible break:\nTIOCSBRK will start the break and TIOCCBRK will end the break. The\ncurrent PIC32MZ UARTS have no way to leave the break on (TX=LOW)\nbecause software starts the break and then the hardware\nautomatically clears the break. This makes it difficult to send a\nlong break.");
        }

        Pic32mzAdc = this.Config<bool>("PIC32MZ_ADC")
            .Prompt("ADC1")
            .Default(false);

        Pic32mzPmp = this.Config<bool>("PIC32MZ_PMP")
            .Prompt("Parallel Master Port (PMP)")
            .Default(false);

        Pic32mzCm1 = this.Config<bool>("PIC32MZ_CM1")
            .Prompt("Comparator 1 (CM1)")
            .Default(false);

        Pic32mzCm2 = this.Config<bool>("PIC32MZ_CM2")
            .Prompt("Comparator 2 (CM2)")
            .Default(false);

        Pic32mzCm3 = this.Config<bool>("PIC32MZ_CM3")
            .Prompt("Comparator 3 (CM3)")
            .Default(false);

        Pic32mzRtcc = this.Config<bool>("PIC32MZ_RTCC")
            .Prompt("Real-Time Clock and Calendar (RTCC)")
            .Default(false);

        Pic32mzDma = this.Config<bool>("PIC32MZ_DMA")
            .Prompt("DMA")
            .Default(false);
        if (Symbols.Pic32mzDma.Value)
        {
            Symbols.ArchDma.Value = true;
        }

        Pic32mzFlash = this.Config<bool>("PIC32MZ_FLASH")
            .Prompt("FLASH")
            .Default(false);

        Pic32mzUsbdev = this.Config<bool>("PIC32MZ_USBDEV")
            .Prompt("USB device")
            .Default(false);

        Pic32mzUsbhost = this.Config<bool>("PIC32MZ_USBHOST")
            .Prompt("USB host")
            .Default(false);

        Pic32mzCan1 = this.Config<bool>("PIC32MZ_CAN1")
            .Prompt("Controller area network 1 (CAN1)")
            .Default(false);

        Pic32mzCan2 = this.Config<bool>("PIC32MZ_CAN2")
            .Prompt("Controller area network 2 (CAN2)")
            .Default(false);

        Pic32mzEthernet = this.Config<bool>("PIC32MZ_ETHERNET")
            .Prompt("Ethernet")
            .Default(false);
        if (Symbols.Pic32mzEthernet.Value)
        {
            Symbols.Netdevices.Value = true;
            Symbols.ArchHavePhy.Value = true;
            Symbols.ArchHaveNetdevStatistics.Value = true;
        }

        Pic32mzCtmu = this.Config<bool>("PIC32MZ_CTMU")
            .Prompt("Charge Time Measurement Unit (CMTU)")
            .Default(false);
    }
}

internal sealed class Pic32mzTimerConfigurationMenu : Menu
{
    public Config<bool> Pic32mzFreerun { get; private set; } = null!;
    public Config<bool> Pic32mzOneshot { get; private set; } = null!;
    public Config<int> Pic32mzOneshotMaxtimers { get; private set; } = null!;
    public Pic32mzTimer2ConfigurationMenu Timer2Configuration { get; private set; } = null!;
    public Pic32mzTimer3ConfigurationMenu Timer3Configuration { get; private set; } = null!;
    public Pic32mzTimer4ConfigurationMenu Timer4Configuration { get; private set; } = null!;
    public Pic32mzTimer5ConfigurationMenu Timer5Configuration { get; private set; } = null!;
    public Pic32mzTimer6ConfigurationMenu Timer6Configuration { get; private set; } = null!;
    public Pic32mzTimer7ConfigurationMenu Timer7Configuration { get; private set; } = null!;
    public Pic32mzTimer8ConfigurationMenu Timer8Configuration { get; private set; } = null!;
    public Pic32mzTimer9ConfigurationMenu Timer9Configuration { get; private set; } = null!;

    internal Pic32mzTimerConfigurationMenu() : base("Timer Configuration")
    {
        if (Symbols.Pic32mzTimer.Value)
        {
            Pic32mzFreerun = this.Config<bool>("PIC32MZ_FREERUN")
                .Prompt("Timer free-running wrapper")
                .Default(false)
                .Help("Enable a wrapper around the low level timer/counter functions to\nsupport a free-running timer.");

            Pic32mzOneshot = this.Config<bool>("PIC32MZ_ONESHOT")
                .Prompt("Timer one-shot wrapper")
                .Default(false)
                .Help("Enable a wrapper around the low level timer/counter functions to\nsupport one-shot timer.");

            if (Pic32mzOneshot.Value)
            {
                Pic32mzOneshotMaxtimers = this.Config<int>("PIC32MZ_ONESHOT_MAXTIMERS")
                    .Prompt("Maximum number of oneshot timers")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8"))
                    .Help("Determines the maximum number of oneshot timers that can be\nsupported.  This setting pre-allocates some minimal support for each\nof the timers and places an upper limit on the number of oneshot\ntimers that you can use.");
            }
        }

        if (Symbols.Pic32mzT2.Value)
        {
            Timer2Configuration = this.Add(new Pic32mzTimer2ConfigurationMenu());
        }

        if (Symbols.Pic32mzT3.Value)
        {
            if (!Symbols.Pic32mzT2Mode32.Value)
            {
                Timer3Configuration = this.Add(new Pic32mzTimer3ConfigurationMenu());
            }
        }

        if (Symbols.Pic32mzT4.Value)
        {
            Timer4Configuration = this.Add(new Pic32mzTimer4ConfigurationMenu());
        }

        if (Symbols.Pic32mzT5.Value)
        {
            if (!Symbols.Pic32mzT4Mode32.Value)
            {
                Timer5Configuration = this.Add(new Pic32mzTimer5ConfigurationMenu());
            }
        }

        if (Symbols.Pic32mzT6.Value)
        {
            Timer6Configuration = this.Add(new Pic32mzTimer6ConfigurationMenu());
        }

        if (Symbols.Pic32mzT7.Value)
        {
            if (!Symbols.Pic32mzT6Mode32.Value)
            {
                Timer7Configuration = this.Add(new Pic32mzTimer7ConfigurationMenu());
            }
        }

        if (Symbols.Pic32mzT8.Value)
        {
            Timer8Configuration = this.Add(new Pic32mzTimer8ConfigurationMenu());
        }

        if (Symbols.Pic32mzT9.Value)
        {
            if (!Symbols.Pic32mzT8Mode32.Value)
            {
                Timer9Configuration = this.Add(new Pic32mzTimer9ConfigurationMenu());
            }
        }
    }
}

internal sealed class Pic32mzSpiDriverConfigurationMenu : Menu
{
    public Config<bool> Pic32mzSpiInterrupts { get; private set; } = null!;
    public Config<bool> Pic32mzSpiEnhbuf { get; private set; } = null!;
    public Config<bool> Pic32mzSpiRegdebug { get; private set; } = null!;
    public Config<bool> Pic32mzSpiDma { get; private set; } = null!;
    public Config<int> Pic32mzSpiDmathreshold { get; private set; } = null!;
    public Config<int> Pic32mzSpiDmabuffsize { get; private set; } = null!;
    public Config<int> Pic32mzSpiDmaRxprio { get; private set; } = null!;
    public Config<int> Pic32mzSpiDmaTxprio { get; private set; } = null!;
    public Config<bool> Pic32mzSpiDmadebug { get; private set; } = null!;

    internal Pic32mzSpiDriverConfigurationMenu() : base("SPI Driver Configuration")
    {
        Pic32mzSpiInterrupts = this.Config<bool>("PIC32MZ_SPI_INTERRUPTS")
            .Prompt("SPI Interrupt Driven")
            .Default(false)
            .Help("SPI Transfers are done through interrupts.");

        Pic32mzSpiEnhbuf = this.Config<bool>("PIC32MZ_SPI_ENHBUF")
            .Prompt("SPI Enhanced Buffer Mode")
            .Default(false)
            .Help("Enable the enhanced buffer feature (Queue SPI)");

        if (Symbols.DebugInfo.Value)
        {
            Pic32mzSpiRegdebug = this.Config<bool>("PIC32MZ_SPI_REGDEBUG")
                .Prompt("SPI Register level debug")
                .Default(false)
                .Help("Output detailed register-level SPI device debug information.\nRequires also CONFIG_DEBUG_FEATURES.");
        }

        if (Symbols.Pic32mzDma.Value)
        {
            Pic32mzSpiDma = this.Config<bool>("PIC32MZ_SPI_DMA")
                .Prompt("SPI DMA")
                .Default(false)
                .Help("Use DMA to improve SPI transfer performance.");
        }

        if (Pic32mzSpiDma.Value)
        {
            Pic32mzSpiDmathreshold = this.Config<int>("PIC32MZ_SPI_DMATHRESHOLD")
                .Prompt("SPI DMA threshold")
                .Default(4)
                .Help("When SPI DMA is enabled, small DMA transfers will still be performed\nby polling logic.  But we need a threshold value to determine what\nis small.  That value is provided by SAMV7_SPI_DMATHRESHOLD.");
        }

        if (Pic32mzSpiDma.Value)
        {
            Pic32mzSpiDmabuffsize = this.Config<int>("PIC32MZ_SPI_DMABUFFSIZE")
                .Prompt("SPI DMA buffer size")
                .Default(256)
                .Help("This buffer is used when transmitting/receveing dummy data.\nIt should be the size of the largest transfer.");
        }

        if (Pic32mzSpiDma.Value)
        {
            Pic32mzSpiDmaRxprio = this.Config<int>("PIC32MZ_SPI_DMA_RXPRIO")
                .Prompt("SPI DMA RX priority")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("RX channel priority. From 0 to 3");
        }

        if (Pic32mzSpiDma.Value)
        {
            Pic32mzSpiDmaTxprio = this.Config<int>("PIC32MZ_SPI_DMA_TXPRIO")
                .Prompt("SPI DMA TX priority")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("RX channel priority. From 0 to 3");
        }

        if (Pic32mzSpiDma.Value && Symbols.DebugFeatures.Value && Symbols.DebugDma.Value)
        {
            Pic32mzSpiDmadebug = this.Config<bool>("PIC32MZ_SPI_DMADEBUG")
                .Prompt("SPI DMA transfer debug")
                .Default(false)
                .Help("Enable special debug instrumentation analyze SPI DMA data transfers.\nThis logic is as non-invasive as possible:  It samples DMA\nregisters at key points in the data transfer and then dumps all of\nthe registers at the end of the transfer.");
        }
    }
}

internal sealed class Pic32mzI2cDriverConfigurationMenu : Menu
{
    public Config<bool> Pic32mzI2cDyntimeo { get; private set; } = null!;
    public Config<int> Pic32mzI2cDyntimeoUsecperbyte { get; private set; } = null!;
    public Config<int> Pic32mzI2cDyntimeoStartstop { get; private set; } = null!;
    public Config<int> Pic32mzI2ctimeosec { get; private set; } = null!;
    public Config<int> Pic32mzI2ctimeoms { get; private set; } = null!;
    public Config<int> Pic32mzI2ctimeoticks { get; private set; } = null!;

    internal Pic32mzI2cDriverConfigurationMenu() : base("I2C Driver Configuration")
    {
        if (Symbols.Pic32mzI2c.Value)
        {
            Pic32mzI2cDyntimeo = this.Config<bool>("PIC32MZ_I2C_DYNTIMEO")
                .Prompt("Use dynamic timeouts")
                .Default(false);
        }

        if (Pic32mzI2cDyntimeo.Value)
        {
            Pic32mzI2cDyntimeoUsecperbyte = this.Config<int>("PIC32MZ_I2C_DYNTIMEO_USECPERBYTE")
                .Prompt("Timeout Microseconds per Byte")
                .Default(500);
        }

        if (Pic32mzI2cDyntimeo.Value)
        {
            Pic32mzI2cDyntimeoStartstop = this.Config<int>("PIC32MZ_I2C_DYNTIMEO_STARTSTOP")
                .Prompt("Timeout for Idle state (Milliseconds)")
                .Default(1000);
        }

        if (Symbols.Pic32mzI2c.Value)
        {
            Pic32mzI2ctimeosec = this.Config<int>("PIC32MZ_I2CTIMEOSEC")
                .Prompt("Timeout seconds")
                .Default(0);
        }

        if (Symbols.Pic32mzI2c.Value && !Pic32mzI2cDyntimeo.Value)
        {
            Pic32mzI2ctimeoms = this.Config<int>("PIC32MZ_I2CTIMEOMS")
                .Prompt("Timeout Milliseconds")
                .Default(500);
        }

        if (Symbols.Pic32mzI2c.Value && !Pic32mzI2cDyntimeo.Value)
        {
            Pic32mzI2ctimeoticks = this.Config<int>("PIC32MZ_I2CTIMEOTICKS")
                .Prompt("Timeout for Idle state (ticks)")
                .Default(500);
        }
    }
}

internal sealed class Pic32mzPhyEthernetDeviceDriverSettingsMenu : Menu
{
    public Config<bool> Pic32mzPhyAutoneg { get; private set; } = null!;
    public Config<bool> Pic32mzPhySpeed100 { get; private set; } = null!;
    public Config<bool> Pic32mzPhyFduplex { get; private set; } = null!;
    public Config<int> Pic32mzEthNtxdesc { get; private set; } = null!;
    public Config<int> Pic32mzEthNrxdesc { get; private set; } = null!;
    public Config<int> Pic32mzEthPriority { get; private set; } = null!;
    public Config<bool> Pic32mzMulticast { get; private set; } = null!;
    public Config<bool> NetRegdebug { get; private set; } = null!;

    internal Pic32mzPhyEthernetDeviceDriverSettingsMenu() : base("PIC32MZ PHY/Ethernet device driver settings")
    {
        if (Symbols.Pic32mzEthernet.Value)
        {
            Pic32mzPhyAutoneg = this.Config<bool>("PIC32MZ_PHY_AUTONEG")
                .Prompt("Auto-negotiation")
                .Default(true)
                .Help("Enable auto-negotiation");
        }

        if (Symbols.Pic32mzEthernet.Value && !Pic32mzPhyAutoneg.Value)
        {
            Pic32mzPhySpeed100 = this.Config<bool>("PIC32MZ_PHY_SPEED100")
                .Prompt("100Mbps speed")
                .Default(false)
                .Help("Select 100Mbit vs. 10Mbit speed.");
        }

        if (Symbols.Pic32mzEthernet.Value && !Pic32mzPhyAutoneg.Value)
        {
            Pic32mzPhyFduplex = this.Config<bool>("PIC32MZ_PHY_FDUPLEX")
                .Prompt("Full duplex")
                .Default(false)
                .Help("Select full (vs. half) duplex");
        }

        if (Symbols.Pic32mzEthernet.Value)
        {
            Pic32mzEthNtxdesc = this.Config<int>("PIC32MZ_ETH_NTXDESC")
                .Prompt("Number Tx descriptors")
                .Default(2)
                .Help("Configured number of Tx descriptors. Default: 2");
        }

        if (Symbols.Pic32mzEthernet.Value)
        {
            Pic32mzEthNrxdesc = this.Config<int>("PIC32MZ_ETH_NRXDESC")
                .Prompt("Number Rx descriptors")
                .Default(4)
                .Help("Configured number of Rx descriptors. Default: 4");
        }

        if (Symbols.Pic32mzEthernet.Value && Symbols.ArchIrqprio.Value)
        {
            Pic32mzEthPriority = this.Config<int>("PIC32MZ_ETH_PRIORITY")
                .Prompt("Interrupt priority")
                .Default(7)
                .Help("Ethernet interrupt priority.  The is default is the highest priority.");
        }

        if (Symbols.Pic32mzEthernet.Value)
        {
            Pic32mzMulticast = this.Config<bool>("PIC32MZ_MULTICAST")
                .Prompt("Multicast")
                .Default(static () => Symbols.NetMcastgroup.Value)
                .Help("Enable receipt of multicast (and unicast) frames. Automatically set if\nNET_MCASTGROUP is selected.");
        }

        if (Symbols.Pic32mzEthernet.Value && Symbols.DebugNetInfo.Value)
        {
            NetRegdebug = this.Config<bool>("NET_REGDEBUG")
                .Prompt("Register level debug")
                .Default(false)
                .Help("Enabled low level register debug.  Also needs CONFIG_DEBUG_FEATURES.");
        }
    }
}

internal sealed class Pic32mzDeviceConfiguration0Devcfg0Menu : Menu
{
    public Config<bool> Pic32mzDebuggerEnable { get; private set; } = null!;
    public Config<bool> Pic32mzJtagEnable { get; private set; } = null!;
    public Config<bool> Pic32mzIceselCh2 { get; private set; } = null!;
    public Config<bool> Pic32mzTraceEnable { get; private set; } = null!;
    public Config<int> Pic32mzEccOption { get; private set; } = null!;

    internal Pic32mzDeviceConfiguration0Devcfg0Menu() : base("Device Configuration 0 (DEVCFG0)")
    {
        Pic32mzDebuggerEnable = this.Config<bool>("PIC32MZ_DEBUGGER_ENABLE")
            .Prompt("Background debugger enable")
            .Default(static () => Symbols.DebugFeatures.Value)
            .Help("Background Debugger Enable");

        Pic32mzJtagEnable = this.Config<bool>("PIC32MZ_JTAG_ENABLE")
            .Prompt("JTAG enable")
            .Default(false)
            .Help("JTAG Enable");

        Pic32mzIceselCh2 = this.Config<bool>("PIC32MZ_ICESEL_CH2")
            .Prompt("ICE channel 2")
            .Default(false)
            .Help("In-Circuit Emulator/Debugger Communication Channel Select. Default: Channel (PG2)");

        Pic32mzTraceEnable = this.Config<bool>("PIC32MZ_TRACE_ENABLE")
            .Prompt("Trace enable")
            .Default(static () => Symbols.DebugFeatures.Value)
            .Help("Trace Enable");

        Pic32mzEccOption = this.Config<int>("PIC32MZ_ECC_OPTION")
            .Prompt("PIC32 ECC control")
            .Default(3)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
            .Help("0: Flash ECC enabled (locked)\n1: Dynamic Flash ECC enabled (locked) */\n2: ECC / dynamic ECC disabled (locked) */\n3: ECC / dynamic ECC disabled (writable) */");
    }
}

internal sealed class Pic32mzDeviceConfiguration1Devcfg1Menu : Menu
{
    public Config<int> Pic32mzOsciofnc { get; private set; } = null!;
    public Config<bool> Pic32mzWdtenable { get; private set; } = null!;

    internal Pic32mzDeviceConfiguration1Devcfg1Menu() : base("Device Configuration 1 (DEVCFG1)")
    {
        Pic32mzOsciofnc = this.Config<int>("PIC32MZ_OSCIOFNC")
            .Prompt("CLKO Enable")
            .Default(1)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
            .Help("Enable CLK0 output on power up.  Options:\n\n1: CLKO output disabled\n0: CLKO output signal active on the OSC2 pin");

        Pic32mzWdtenable = this.Config<bool>("PIC32MZ_WDTENABLE")
            .Prompt("Watchdog enable")
            .Default(static () => RuleValue.From("0"))
            .Help("Enabled watchdog on power up.\n\n1: Watchdog enabled, cannot be disabled\n0:  Watchdog disabled, can be enabled");
    }
}

internal sealed class Pic32mzDeviceConfiguration3Devcfg3Menu : Menu
{
    public Config<Hex> Pic32mzUserid { get; private set; } = null!;
    public Config<int> Pic32mzFmiien { get; private set; } = null!;
    public Config<int> Pic32mzPgl1way { get; private set; } = null!;
    public Config<int> Pic32mzPmdl1way { get; private set; } = null!;
    public Config<int> Pic32mzIol1way { get; private set; } = null!;
    public Config<int> Pic32mzFethio { get; private set; } = null!;
    public Config<int> Pic32mzFusbidio { get; private set; } = null!;

    internal Pic32mzDeviceConfiguration3Devcfg3Menu() : base("Device Configuration 3 (DEVCFG3)")
    {
        Pic32mzUserid = this.Config<Hex>("PIC32MZ_USERID")
            .Prompt("User ID")
            .Default(static () => RuleValue.From("0x584e"))
            .Help("User-provided ID visible in DEVCFG3");

        Pic32mzFmiien = this.Config<int>("PIC32MZ_FMIIEN")
            .Prompt("Ethernet MII")
            .Default(1)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
            .Help("Ethernet MII enable selection\n\n0 = RMII enabled\n1 = MII enabled");

        Pic32mzPgl1way = this.Config<int>("PIC32MZ_PGL1WAY")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"));

        Pic32mzPmdl1way = this.Config<int>("PIC32MZ_PMDL1WAY")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"));

        Pic32mzIol1way = this.Config<int>("PIC32MZ_IOL1WAY")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"));

        Pic32mzFethio = this.Config<int>("PIC32MZ_FETHIO")
            .Prompt("Ethernet I/O pins")
            .Default(1)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
            .Help("Ethernet I/O pin selection\n\n0 = Alternate Ethernet I/O pins\n1 = Default Ethernet I/O pins");

        Pic32mzFusbidio = this.Config<int>("PIC32MZ_FUSBIDIO")
            .Prompt("USB USBID selection")
            .Default(0, when: static () => !Symbols.Pic32mzEthernet.Value)
            .Default(1, when: static () => Symbols.Pic32mzEthernet.Value)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
            .Help("USB USBID selection\n\n0 = USBID pin is controlled by the port function\n1 = USBID pin is controlled by the USB module");
    }
}

internal sealed class Pic32mzTimer2ConfigurationMenu : Menu
{
    public enum Timer2InputClockPrescaleValue { Value256, Value64, Value32, Value16, Value8, Value4, Value2, Value1 }
    public Config<bool> Pic32mzT2Stopinidle { get; private set; } = null!;
    public Config<bool> Pic32mzT2Gated { get; private set; } = null!;
    public Choice<Timer2InputClockPrescaleValue> SelectedTimer2InputClockPrescaleValue { get; private set; } = null!;
    public Config<int> Pic32mzT2Prescale { get; private set; } = null!;
    public Config<bool> Pic32mzT2Mode32 { get; private set; } = null!;
    public Config<bool> Pic32mzT2Externalclock { get; private set; } = null!;

    internal Pic32mzTimer2ConfigurationMenu() : base("Timer 2 configuration")
    {
        Pic32mzT2Stopinidle = this.Config<bool>("PIC32MZ_T2_STOPINIDLE")
            .Prompt("Stop Timer 2 in idle")
            .Help("Stop Timer in idle");

        if (!Symbols.Pic32mzT2Externalclock.Value)
        {
            Pic32mzT2Gated = this.Config<bool>("PIC32MZ_T2_GATED")
                .Prompt("Enable Timer 2 Gated Time Accumulation")
                .Help("Enable Gated Time Accumulation");
        }

        SelectedTimer2InputClockPrescaleValue = this.Choice<Timer2InputClockPrescaleValue>(choice =>
        {
            choice.Prompt("Timer 2 Input clock prescale value");
            choice.Default(Timer2InputClockPrescaleValue.Value1);

            choice.Option(Timer2InputClockPrescaleValue.Value256, "PIC32MZ_T2_PRESCALE_256", "1:256 prescale");

            choice.Option(Timer2InputClockPrescaleValue.Value64, "PIC32MZ_T2_PRESCALE_64", "1:64 prescale");

            choice.Option(Timer2InputClockPrescaleValue.Value32, "PIC32MZ_T2_PRESCALE_32", "1:32 prescale");

            choice.Option(Timer2InputClockPrescaleValue.Value16, "PIC32MZ_T2_PRESCALE_16", "1:16 prescale");

            choice.Option(Timer2InputClockPrescaleValue.Value8, "PIC32MZ_T2_PRESCALE_8", "1:8 prescale");

            choice.Option(Timer2InputClockPrescaleValue.Value4, "PIC32MZ_T2_PRESCALE_4", "1:4 prescale");

            choice.Option(Timer2InputClockPrescaleValue.Value2, "PIC32MZ_T2_PRESCALE_2", "1:2 prescale");

            choice.Option(Timer2InputClockPrescaleValue.Value1, "PIC32MZ_T2_PRESCALE_1", "1:1 prescale");
        });

        Pic32mzT2Prescale = this.Config<int>("PIC32MZ_T2_PRESCALE")
            .Default(7, when: () => SelectedTimer2InputClockPrescaleValue.Is(Timer2InputClockPrescaleValue.Value256))
            .Default(6, when: () => SelectedTimer2InputClockPrescaleValue.Is(Timer2InputClockPrescaleValue.Value64))
            .Default(5, when: () => SelectedTimer2InputClockPrescaleValue.Is(Timer2InputClockPrescaleValue.Value32))
            .Default(4, when: () => SelectedTimer2InputClockPrescaleValue.Is(Timer2InputClockPrescaleValue.Value16))
            .Default(3, when: () => SelectedTimer2InputClockPrescaleValue.Is(Timer2InputClockPrescaleValue.Value8))
            .Default(2, when: () => SelectedTimer2InputClockPrescaleValue.Is(Timer2InputClockPrescaleValue.Value4))
            .Default(1, when: () => SelectedTimer2InputClockPrescaleValue.Is(Timer2InputClockPrescaleValue.Value2))
            .Default(0, when: () => SelectedTimer2InputClockPrescaleValue.Is(Timer2InputClockPrescaleValue.Value1));

        Pic32mzT2Mode32 = this.Config<bool>("PIC32MZ_T2_MODE32")
            .Prompt("Timer 2 Enable 32bits mode")
            .Help("Enable 32bits mode");
        if (Symbols.Pic32mzT2Mode32.Value)
        {
            Symbols.Pic32mzT3.Value = true;
        }

        Pic32mzT2Externalclock = this.Config<bool>("PIC32MZ_T2_EXTERNALCLOCK")
            .Prompt("Timer 2 external clock source")
            .Default(static () => RuleValue.From("0"))
            .Help("Enable Timer External clock");
    }
}

internal sealed class Pic32mzTimer3ConfigurationMenu : Menu
{
    public enum Timer3InputClockPrescaleValue { Value256, Value64, Value32, Value16, Value8, Value4, Value2, Value1 }
    public Config<bool> Pic32mzT3Stopinidle { get; private set; } = null!;
    public Config<bool> Pic32mzT3Gated { get; private set; } = null!;
    public Choice<Timer3InputClockPrescaleValue> SelectedTimer3InputClockPrescaleValue { get; private set; } = null!;
    public Config<int> Pic32mzT3Prescale { get; private set; } = null!;
    public Config<bool> Pic32mzT3Externalclock { get; private set; } = null!;

    internal Pic32mzTimer3ConfigurationMenu() : base("Timer 3 Configuration")
    {
        Pic32mzT3Stopinidle = this.Config<bool>("PIC32MZ_T3_STOPINIDLE")
            .Prompt("Stop Timer 3 in idle")
            .Help("Stop Timer in idle");

        if (!Symbols.Pic32mzT3Externalclock.Value)
        {
            Pic32mzT3Gated = this.Config<bool>("PIC32MZ_T3_GATED")
                .Prompt("Enable Timer 3 Gated Time Accumulation")
                .Help("Enable Gated Time Accumulation");
        }

        SelectedTimer3InputClockPrescaleValue = this.Choice<Timer3InputClockPrescaleValue>(choice =>
        {
            choice.Prompt("Timer 3 Input clock prescale value");
            choice.Default(Timer3InputClockPrescaleValue.Value1);

            choice.Option(Timer3InputClockPrescaleValue.Value256, "PIC32MZ_T3_PRESCALE_256", "1:256 prescale");

            choice.Option(Timer3InputClockPrescaleValue.Value64, "PIC32MZ_T3_PRESCALE_64", "1:64 prescale");

            choice.Option(Timer3InputClockPrescaleValue.Value32, "PIC32MZ_T3_PRESCALE_32", "1:32 prescale");

            choice.Option(Timer3InputClockPrescaleValue.Value16, "PIC32MZ_T3_PRESCALE_16", "1:16 prescale");

            choice.Option(Timer3InputClockPrescaleValue.Value8, "PIC32MZ_T3_PRESCALE_8", "1:8 prescale");

            choice.Option(Timer3InputClockPrescaleValue.Value4, "PIC32MZ_T3_PRESCALE_4", "1:4 prescale");

            choice.Option(Timer3InputClockPrescaleValue.Value2, "PIC32MZ_T3_PRESCALE_2", "1:2 prescale");

            choice.Option(Timer3InputClockPrescaleValue.Value1, "PIC32MZ_T3_PRESCALE_1", "1:1 prescale");
        });

        Pic32mzT3Prescale = this.Config<int>("PIC32MZ_T3_PRESCALE")
            .Default(7, when: () => SelectedTimer3InputClockPrescaleValue.Is(Timer3InputClockPrescaleValue.Value256))
            .Default(6, when: () => SelectedTimer3InputClockPrescaleValue.Is(Timer3InputClockPrescaleValue.Value64))
            .Default(5, when: () => SelectedTimer3InputClockPrescaleValue.Is(Timer3InputClockPrescaleValue.Value32))
            .Default(4, when: () => SelectedTimer3InputClockPrescaleValue.Is(Timer3InputClockPrescaleValue.Value16))
            .Default(3, when: () => SelectedTimer3InputClockPrescaleValue.Is(Timer3InputClockPrescaleValue.Value8))
            .Default(2, when: () => SelectedTimer3InputClockPrescaleValue.Is(Timer3InputClockPrescaleValue.Value4))
            .Default(1, when: () => SelectedTimer3InputClockPrescaleValue.Is(Timer3InputClockPrescaleValue.Value2))
            .Default(0, when: () => SelectedTimer3InputClockPrescaleValue.Is(Timer3InputClockPrescaleValue.Value1));

        Pic32mzT3Externalclock = this.Config<bool>("PIC32MZ_T3_EXTERNALCLOCK")
            .Prompt("Timer 3 external clock source")
            .Help("Enable Timer External clock");
    }
}

internal sealed class Pic32mzTimer4ConfigurationMenu : Menu
{
    public enum Timer4InputClockPrescaleValue { Value256, Value64, Value32, Value16, Value8, Value4, Value2, Value1 }
    public Config<bool> Pic32mzT4Stopinidle { get; private set; } = null!;
    public Config<bool> Pic32mzT4Gated { get; private set; } = null!;
    public Choice<Timer4InputClockPrescaleValue> SelectedTimer4InputClockPrescaleValue { get; private set; } = null!;
    public Config<int> Pic32mzT4Prescale { get; private set; } = null!;
    public Config<bool> Pic32mzT4Mode32 { get; private set; } = null!;
    public Config<bool> Pic32mzT4Externalclock { get; private set; } = null!;

    internal Pic32mzTimer4ConfigurationMenu() : base("Timer 4 Configuration")
    {
        Pic32mzT4Stopinidle = this.Config<bool>("PIC32MZ_T4_STOPINIDLE")
            .Prompt("Stop Timer 4 in idle")
            .Help("Stop Timer in idle");

        if (!Symbols.Pic32mzT4Externalclock.Value)
        {
            Pic32mzT4Gated = this.Config<bool>("PIC32MZ_T4_GATED")
                .Prompt("Enable Timer 4 Gated Time Accumulation")
                .Help("Enable Gated Time Accumulation");
        }

        SelectedTimer4InputClockPrescaleValue = this.Choice<Timer4InputClockPrescaleValue>(choice =>
        {
            choice.Prompt("Timer 4 Input clock prescale value");
            choice.Default(Timer4InputClockPrescaleValue.Value1);

            choice.Option(Timer4InputClockPrescaleValue.Value256, "PIC32MZ_T4_PRESCALE_256", "1:256 prescale");

            choice.Option(Timer4InputClockPrescaleValue.Value64, "PIC32MZ_T4_PRESCALE_64", "1:64 prescale");

            choice.Option(Timer4InputClockPrescaleValue.Value32, "PIC32MZ_T4_PRESCALE_32", "1:32 prescale");

            choice.Option(Timer4InputClockPrescaleValue.Value16, "PIC32MZ_T4_PRESCALE_16", "1:16 prescale");

            choice.Option(Timer4InputClockPrescaleValue.Value8, "PIC32MZ_T4_PRESCALE_8", "1:8 prescale");

            choice.Option(Timer4InputClockPrescaleValue.Value4, "PIC32MZ_T4_PRESCALE_4", "1:4 prescale");

            choice.Option(Timer4InputClockPrescaleValue.Value2, "PIC32MZ_T4_PRESCALE_2", "1:2 prescale");

            choice.Option(Timer4InputClockPrescaleValue.Value1, "PIC32MZ_T4_PRESCALE_1", "1:1 prescale");
        });

        Pic32mzT4Prescale = this.Config<int>("PIC32MZ_T4_PRESCALE")
            .Default(7, when: () => SelectedTimer4InputClockPrescaleValue.Is(Timer4InputClockPrescaleValue.Value256))
            .Default(6, when: () => SelectedTimer4InputClockPrescaleValue.Is(Timer4InputClockPrescaleValue.Value64))
            .Default(5, when: () => SelectedTimer4InputClockPrescaleValue.Is(Timer4InputClockPrescaleValue.Value32))
            .Default(4, when: () => SelectedTimer4InputClockPrescaleValue.Is(Timer4InputClockPrescaleValue.Value16))
            .Default(3, when: () => SelectedTimer4InputClockPrescaleValue.Is(Timer4InputClockPrescaleValue.Value8))
            .Default(2, when: () => SelectedTimer4InputClockPrescaleValue.Is(Timer4InputClockPrescaleValue.Value4))
            .Default(1, when: () => SelectedTimer4InputClockPrescaleValue.Is(Timer4InputClockPrescaleValue.Value2))
            .Default(0, when: () => SelectedTimer4InputClockPrescaleValue.Is(Timer4InputClockPrescaleValue.Value1));

        Pic32mzT4Mode32 = this.Config<bool>("PIC32MZ_T4_MODE32")
            .Prompt("Timer 4 Enable 32bits mode")
            .Help("Enable 32bits mode");
        if (Symbols.Pic32mzT4Mode32.Value)
        {
            Symbols.Pic32mzT5.Value = true;
        }

        Pic32mzT4Externalclock = this.Config<bool>("PIC32MZ_T4_EXTERNALCLOCK")
            .Prompt("Timer 4 external clock source")
            .Help("Enable Timer External clock");
    }
}

internal sealed class Pic32mzTimer5ConfigurationMenu : Menu
{
    public enum Timer5InputClockPrescaleValue { Value256, Value64, Value32, Value16, Value8, Value4, Value2, Value1 }
    public Config<bool> Pic32mzT5Stopinidle { get; private set; } = null!;
    public Config<bool> Pic32mzT5Gated { get; private set; } = null!;
    public Choice<Timer5InputClockPrescaleValue> SelectedTimer5InputClockPrescaleValue { get; private set; } = null!;
    public Config<int> Pic32mzT5Prescale { get; private set; } = null!;
    public Config<bool> Pic32mzT5Externalclock { get; private set; } = null!;

    internal Pic32mzTimer5ConfigurationMenu() : base("Timer 5 Configuration")
    {
        Pic32mzT5Stopinidle = this.Config<bool>("PIC32MZ_T5_STOPINIDLE")
            .Prompt("Stop Timer 5 in idle")
            .Help("Stop Timer in idle");

        if (!Symbols.Pic32mzT5Externalclock.Value)
        {
            Pic32mzT5Gated = this.Config<bool>("PIC32MZ_T5_GATED")
                .Prompt("Enable Timer 5 Gated Time Accumulation")
                .Help("Enable Gated Time Accumulation");
        }

        SelectedTimer5InputClockPrescaleValue = this.Choice<Timer5InputClockPrescaleValue>(choice =>
        {
            choice.Prompt("Timer 5 Input clock prescale value");
            choice.Default(Timer5InputClockPrescaleValue.Value1);

            choice.Option(Timer5InputClockPrescaleValue.Value256, "PIC32MZ_T5_PRESCALE_256", "1:256 prescale");

            choice.Option(Timer5InputClockPrescaleValue.Value64, "PIC32MZ_T5_PRESCALE_64", "1:64 prescale");

            choice.Option(Timer5InputClockPrescaleValue.Value32, "PIC32MZ_T5_PRESCALE_32", "1:32 prescale");

            choice.Option(Timer5InputClockPrescaleValue.Value16, "PIC32MZ_T5_PRESCALE_16", "1:16 prescale");

            choice.Option(Timer5InputClockPrescaleValue.Value8, "PIC32MZ_T5_PRESCALE_8", "1:8 prescale");

            choice.Option(Timer5InputClockPrescaleValue.Value4, "PIC32MZ_T5_PRESCALE_4", "1:4 prescale");

            choice.Option(Timer5InputClockPrescaleValue.Value2, "PIC32MZ_T5_PRESCALE_2", "1:2 prescale");

            choice.Option(Timer5InputClockPrescaleValue.Value1, "PIC32MZ_T5_PRESCALE_1", "1:1 prescale");
        });

        Pic32mzT5Prescale = this.Config<int>("PIC32MZ_T5_PRESCALE")
            .Default(7, when: () => SelectedTimer5InputClockPrescaleValue.Is(Timer5InputClockPrescaleValue.Value256))
            .Default(6, when: () => SelectedTimer5InputClockPrescaleValue.Is(Timer5InputClockPrescaleValue.Value64))
            .Default(5, when: () => SelectedTimer5InputClockPrescaleValue.Is(Timer5InputClockPrescaleValue.Value32))
            .Default(4, when: () => SelectedTimer5InputClockPrescaleValue.Is(Timer5InputClockPrescaleValue.Value16))
            .Default(3, when: () => SelectedTimer5InputClockPrescaleValue.Is(Timer5InputClockPrescaleValue.Value8))
            .Default(2, when: () => SelectedTimer5InputClockPrescaleValue.Is(Timer5InputClockPrescaleValue.Value4))
            .Default(1, when: () => SelectedTimer5InputClockPrescaleValue.Is(Timer5InputClockPrescaleValue.Value2))
            .Default(0, when: () => SelectedTimer5InputClockPrescaleValue.Is(Timer5InputClockPrescaleValue.Value1));

        Pic32mzT5Externalclock = this.Config<bool>("PIC32MZ_T5_EXTERNALCLOCK")
            .Prompt("Timer 5 external clock source")
            .Help("Enable Timer External clock");
    }
}

internal sealed class Pic32mzTimer6ConfigurationMenu : Menu
{
    public enum Timer6InputClockPrescaleValue { Value256, Value64, Value32, Value16, Value8, Value4, Value2, Value1 }
    public Config<bool> Pic32mzT6Stopinidle { get; private set; } = null!;
    public Config<bool> Pic32mzT6Gated { get; private set; } = null!;
    public Choice<Timer6InputClockPrescaleValue> SelectedTimer6InputClockPrescaleValue { get; private set; } = null!;
    public Config<int> Pic32mzT6Prescale { get; private set; } = null!;
    public Config<bool> Pic32mzT6Mode32 { get; private set; } = null!;
    public Config<bool> Pic32mzT6Externalclock { get; private set; } = null!;

    internal Pic32mzTimer6ConfigurationMenu() : base("Timer 6 Configuration")
    {
        Pic32mzT6Stopinidle = this.Config<bool>("PIC32MZ_T6_STOPINIDLE")
            .Prompt("Stop Timer 6 in idle")
            .Help("Stop Timer in idle");

        if (!Symbols.Pic32mzT6Externalclock.Value)
        {
            Pic32mzT6Gated = this.Config<bool>("PIC32MZ_T6_GATED")
                .Prompt("Enable Timer 6 Gated Time Accumulation")
                .Help("Enable Gated Time Accumulation");
        }

        SelectedTimer6InputClockPrescaleValue = this.Choice<Timer6InputClockPrescaleValue>(choice =>
        {
            choice.Prompt("Timer 6 Input clock prescale value");
            choice.Default(Timer6InputClockPrescaleValue.Value1);

            choice.Option(Timer6InputClockPrescaleValue.Value256, "PIC32MZ_T6_PRESCALE_256", "1:256 prescale");

            choice.Option(Timer6InputClockPrescaleValue.Value64, "PIC32MZ_T6_PRESCALE_64", "1:64 prescale");

            choice.Option(Timer6InputClockPrescaleValue.Value32, "PIC32MZ_T6_PRESCALE_32", "1:32 prescale");

            choice.Option(Timer6InputClockPrescaleValue.Value16, "PIC32MZ_T6_PRESCALE_16", "1:16 prescale");

            choice.Option(Timer6InputClockPrescaleValue.Value8, "PIC32MZ_T6_PRESCALE_8", "1:8 prescale");

            choice.Option(Timer6InputClockPrescaleValue.Value4, "PIC32MZ_T6_PRESCALE_4", "1:4 prescale");

            choice.Option(Timer6InputClockPrescaleValue.Value2, "PIC32MZ_T6_PRESCALE_2", "1:2 prescale");

            choice.Option(Timer6InputClockPrescaleValue.Value1, "PIC32MZ_T6_PRESCALE_1", "1:1 prescale");
        });

        Pic32mzT6Prescale = this.Config<int>("PIC32MZ_T6_PRESCALE")
            .Default(7, when: () => SelectedTimer6InputClockPrescaleValue.Is(Timer6InputClockPrescaleValue.Value256))
            .Default(6, when: () => SelectedTimer6InputClockPrescaleValue.Is(Timer6InputClockPrescaleValue.Value64))
            .Default(5, when: () => SelectedTimer6InputClockPrescaleValue.Is(Timer6InputClockPrescaleValue.Value32))
            .Default(4, when: () => SelectedTimer6InputClockPrescaleValue.Is(Timer6InputClockPrescaleValue.Value16))
            .Default(3, when: () => SelectedTimer6InputClockPrescaleValue.Is(Timer6InputClockPrescaleValue.Value8))
            .Default(2, when: () => SelectedTimer6InputClockPrescaleValue.Is(Timer6InputClockPrescaleValue.Value4))
            .Default(1, when: () => SelectedTimer6InputClockPrescaleValue.Is(Timer6InputClockPrescaleValue.Value2))
            .Default(0, when: () => SelectedTimer6InputClockPrescaleValue.Is(Timer6InputClockPrescaleValue.Value1));

        Pic32mzT6Mode32 = this.Config<bool>("PIC32MZ_T6_MODE32")
            .Prompt("Timer 6 Enable 32bits mode")
            .Help("Enable 32bits mode");
        if (Symbols.Pic32mzT6Mode32.Value)
        {
            Symbols.Pic32mzT7.Value = true;
        }

        Pic32mzT6Externalclock = this.Config<bool>("PIC32MZ_T6_EXTERNALCLOCK")
            .Prompt("Timer 6 external clock source")
            .Help("Enable Timer External clock");
    }
}

internal sealed class Pic32mzTimer7ConfigurationMenu : Menu
{
    public enum Timer7InputClockPrescaleValue { Value256, Value64, Value32, Value16, Value8, Value4, Value2, Value1 }
    public Config<bool> Pic32mzT7Stopinidle { get; private set; } = null!;
    public Config<bool> Pic32mzT7Gated { get; private set; } = null!;
    public Choice<Timer7InputClockPrescaleValue> SelectedTimer7InputClockPrescaleValue { get; private set; } = null!;
    public Config<int> Pic32mzT7Prescale { get; private set; } = null!;
    public Config<bool> Pic32mzT7Externalclock { get; private set; } = null!;

    internal Pic32mzTimer7ConfigurationMenu() : base("Timer 7 Configuration")
    {
        Pic32mzT7Stopinidle = this.Config<bool>("PIC32MZ_T7_STOPINIDLE")
            .Prompt("Stop Timer 7 in idle")
            .Help("Stop Timer in idle");

        if (!Symbols.Pic32mzT7Externalclock.Value)
        {
            Pic32mzT7Gated = this.Config<bool>("PIC32MZ_T7_GATED")
                .Prompt("Enable Timer 7 Gated Time Accumulation")
                .Help("Enable Gated Time Accumulation");
        }

        SelectedTimer7InputClockPrescaleValue = this.Choice<Timer7InputClockPrescaleValue>(choice =>
        {
            choice.Prompt("Timer 7 Input clock prescale value");
            choice.Default(Timer7InputClockPrescaleValue.Value1);

            choice.Option(Timer7InputClockPrescaleValue.Value256, "PIC32MZ_T7_PRESCALE_256", "1:256 prescale");

            choice.Option(Timer7InputClockPrescaleValue.Value64, "PIC32MZ_T7_PRESCALE_64", "1:64 prescale");

            choice.Option(Timer7InputClockPrescaleValue.Value32, "PIC32MZ_T7_PRESCALE_32", "1:32 prescale");

            choice.Option(Timer7InputClockPrescaleValue.Value16, "PIC32MZ_T7_PRESCALE_16", "1:16 prescale");

            choice.Option(Timer7InputClockPrescaleValue.Value8, "PIC32MZ_T7_PRESCALE_8", "1:8 prescale");

            choice.Option(Timer7InputClockPrescaleValue.Value4, "PIC32MZ_T7_PRESCALE_4", "1:4 prescale");

            choice.Option(Timer7InputClockPrescaleValue.Value2, "PIC32MZ_T7_PRESCALE_2", "1:2 prescale");

            choice.Option(Timer7InputClockPrescaleValue.Value1, "PIC32MZ_T7_PRESCALE_1", "1:1 prescale");
        });

        Pic32mzT7Prescale = this.Config<int>("PIC32MZ_T7_PRESCALE")
            .Default(7, when: () => SelectedTimer7InputClockPrescaleValue.Is(Timer7InputClockPrescaleValue.Value256))
            .Default(6, when: () => SelectedTimer7InputClockPrescaleValue.Is(Timer7InputClockPrescaleValue.Value64))
            .Default(5, when: () => SelectedTimer7InputClockPrescaleValue.Is(Timer7InputClockPrescaleValue.Value32))
            .Default(4, when: () => SelectedTimer7InputClockPrescaleValue.Is(Timer7InputClockPrescaleValue.Value16))
            .Default(3, when: () => SelectedTimer7InputClockPrescaleValue.Is(Timer7InputClockPrescaleValue.Value8))
            .Default(2, when: () => SelectedTimer7InputClockPrescaleValue.Is(Timer7InputClockPrescaleValue.Value4))
            .Default(1, when: () => SelectedTimer7InputClockPrescaleValue.Is(Timer7InputClockPrescaleValue.Value2))
            .Default(0, when: () => SelectedTimer7InputClockPrescaleValue.Is(Timer7InputClockPrescaleValue.Value1));

        Pic32mzT7Externalclock = this.Config<bool>("PIC32MZ_T7_EXTERNALCLOCK")
            .Prompt("Timer 7 external clock source")
            .Help("Enable Timer External clock");
    }
}

internal sealed class Pic32mzTimer8ConfigurationMenu : Menu
{
    public enum Timer8InputClockPrescaleValue { Value256, Value64, Value32, Value16, Value8, Value4, Value2, Value1 }
    public Config<bool> Pic32mzT8Stopinidle { get; private set; } = null!;
    public Config<bool> Pic32mzT8Gated { get; private set; } = null!;
    public Choice<Timer8InputClockPrescaleValue> SelectedTimer8InputClockPrescaleValue { get; private set; } = null!;
    public Config<int> Pic32mzT8Prescale { get; private set; } = null!;
    public Config<bool> Pic32mzT8Mode32 { get; private set; } = null!;
    public Config<bool> Pic32mzT8Externalclock { get; private set; } = null!;

    internal Pic32mzTimer8ConfigurationMenu() : base("Timer 8 Configuration")
    {
        Pic32mzT8Stopinidle = this.Config<bool>("PIC32MZ_T8_STOPINIDLE")
            .Prompt("Stop Timer 8 in idle")
            .Help("Stop Timer in idle");

        if (!Symbols.Pic32mzT8Externalclock.Value)
        {
            Pic32mzT8Gated = this.Config<bool>("PIC32MZ_T8_GATED")
                .Prompt("Enable Timer 8 Gated Time Accumulation")
                .Help("Enable Gated Time Accumulation");
        }

        SelectedTimer8InputClockPrescaleValue = this.Choice<Timer8InputClockPrescaleValue>(choice =>
        {
            choice.Prompt("Timer 8 Input clock prescale value");
            choice.Default(Timer8InputClockPrescaleValue.Value1);

            choice.Option(Timer8InputClockPrescaleValue.Value256, "PIC32MZ_T8_PRESCALE_256", "1:256 prescale");

            choice.Option(Timer8InputClockPrescaleValue.Value64, "PIC32MZ_T8_PRESCALE_64", "1:64 prescale");

            choice.Option(Timer8InputClockPrescaleValue.Value32, "PIC32MZ_T8_PRESCALE_32", "1:32 prescale");

            choice.Option(Timer8InputClockPrescaleValue.Value16, "PIC32MZ_T8_PRESCALE_16", "1:16 prescale");

            choice.Option(Timer8InputClockPrescaleValue.Value8, "PIC32MZ_T8_PRESCALE_8", "1:8 prescale");

            choice.Option(Timer8InputClockPrescaleValue.Value4, "PIC32MZ_T8_PRESCALE_4", "1:4 prescale");

            choice.Option(Timer8InputClockPrescaleValue.Value2, "PIC32MZ_T8_PRESCALE_2", "1:2 prescale");

            choice.Option(Timer8InputClockPrescaleValue.Value1, "PIC32MZ_T8_PRESCALE_1", "1:1 prescale");
        });

        Pic32mzT8Prescale = this.Config<int>("PIC32MZ_T8_PRESCALE")
            .Default(7, when: () => SelectedTimer8InputClockPrescaleValue.Is(Timer8InputClockPrescaleValue.Value256))
            .Default(6, when: () => SelectedTimer8InputClockPrescaleValue.Is(Timer8InputClockPrescaleValue.Value64))
            .Default(5, when: () => SelectedTimer8InputClockPrescaleValue.Is(Timer8InputClockPrescaleValue.Value32))
            .Default(4, when: () => SelectedTimer8InputClockPrescaleValue.Is(Timer8InputClockPrescaleValue.Value16))
            .Default(3, when: () => SelectedTimer8InputClockPrescaleValue.Is(Timer8InputClockPrescaleValue.Value8))
            .Default(2, when: () => SelectedTimer8InputClockPrescaleValue.Is(Timer8InputClockPrescaleValue.Value4))
            .Default(1, when: () => SelectedTimer8InputClockPrescaleValue.Is(Timer8InputClockPrescaleValue.Value2))
            .Default(0, when: () => SelectedTimer8InputClockPrescaleValue.Is(Timer8InputClockPrescaleValue.Value1));

        Pic32mzT8Mode32 = this.Config<bool>("PIC32MZ_T8_MODE32")
            .Prompt("Timer 8 Enable 32bits mode")
            .Help("Enable 32bits mode");
        if (Symbols.Pic32mzT8Mode32.Value)
        {
            Symbols.Pic32mzT9.Value = true;
        }

        Pic32mzT8Externalclock = this.Config<bool>("PIC32MZ_T8_EXTERNALCLOCK")
            .Prompt("Timer 8 external clock source")
            .Help("Enable Timer External clock");
    }
}

internal sealed class Pic32mzTimer9ConfigurationMenu : Menu
{
    public enum Timer9InputClockPrescaleValue { Value256, Value64, Value32, Value16, Value8, Value4, Value2, Value1 }
    public Config<bool> Pic32mzT9Stopinidle { get; private set; } = null!;
    public Config<bool> Pic32mzT9Gated { get; private set; } = null!;
    public Choice<Timer9InputClockPrescaleValue> SelectedTimer9InputClockPrescaleValue { get; private set; } = null!;
    public Config<int> Pic32mzT9Prescale { get; private set; } = null!;
    public Config<bool> Pic32mzT9Externalclock { get; private set; } = null!;

    internal Pic32mzTimer9ConfigurationMenu() : base("Timer 9 Configuration")
    {
        Pic32mzT9Stopinidle = this.Config<bool>("PIC32MZ_T9_STOPINIDLE")
            .Prompt("Stop Timer 9 in idle")
            .Help("Stop Timer in idle");

        if (!Symbols.Pic32mzT9Externalclock.Value)
        {
            Pic32mzT9Gated = this.Config<bool>("PIC32MZ_T9_GATED")
                .Prompt("Enable Timer 9 Gated Time Accumulation")
                .Help("Enable Gated Time Accumulation");
        }

        SelectedTimer9InputClockPrescaleValue = this.Choice<Timer9InputClockPrescaleValue>(choice =>
        {
            choice.Prompt("Timer 9 Input clock prescale value");
            choice.Default(Timer9InputClockPrescaleValue.Value1);

            choice.Option(Timer9InputClockPrescaleValue.Value256, "PIC32MZ_T9_PRESCALE_256", "1:256 prescale");

            choice.Option(Timer9InputClockPrescaleValue.Value64, "PIC32MZ_T9_PRESCALE_64", "1:64 prescale");

            choice.Option(Timer9InputClockPrescaleValue.Value32, "PIC32MZ_T9_PRESCALE_32", "1:32 prescale");

            choice.Option(Timer9InputClockPrescaleValue.Value16, "PIC32MZ_T9_PRESCALE_16", "1:16 prescale");

            choice.Option(Timer9InputClockPrescaleValue.Value8, "PIC32MZ_T9_PRESCALE_8", "1:8 prescale");

            choice.Option(Timer9InputClockPrescaleValue.Value4, "PIC32MZ_T9_PRESCALE_4", "1:4 prescale");

            choice.Option(Timer9InputClockPrescaleValue.Value2, "PIC32MZ_T9_PRESCALE_2", "1:2 prescale");

            choice.Option(Timer9InputClockPrescaleValue.Value1, "PIC32MZ_T9_PRESCALE_1", "1:1 prescale");
        });

        Pic32mzT9Prescale = this.Config<int>("PIC32MZ_T9_PRESCALE")
            .Default(7, when: () => SelectedTimer9InputClockPrescaleValue.Is(Timer9InputClockPrescaleValue.Value256))
            .Default(6, when: () => SelectedTimer9InputClockPrescaleValue.Is(Timer9InputClockPrescaleValue.Value64))
            .Default(5, when: () => SelectedTimer9InputClockPrescaleValue.Is(Timer9InputClockPrescaleValue.Value32))
            .Default(4, when: () => SelectedTimer9InputClockPrescaleValue.Is(Timer9InputClockPrescaleValue.Value16))
            .Default(3, when: () => SelectedTimer9InputClockPrescaleValue.Is(Timer9InputClockPrescaleValue.Value8))
            .Default(2, when: () => SelectedTimer9InputClockPrescaleValue.Is(Timer9InputClockPrescaleValue.Value4))
            .Default(1, when: () => SelectedTimer9InputClockPrescaleValue.Is(Timer9InputClockPrescaleValue.Value2))
            .Default(0, when: () => SelectedTimer9InputClockPrescaleValue.Is(Timer9InputClockPrescaleValue.Value1));

        Pic32mzT9Externalclock = this.Config<bool>("PIC32MZ_T9_EXTERNALCLOCK")
            .Prompt("Timer 9 external clock source")
            .Help("Enable Timer External clock");
    }
}
