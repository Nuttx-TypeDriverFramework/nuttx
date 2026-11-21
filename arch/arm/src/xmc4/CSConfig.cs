using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Xmc4;

internal sealed class Xmc4Menu : Menu
{
    public enum XMC4xxxChipSelection { Xmc4500, Xmc4700, Xmc4800 }
    public Choice<XMC4xxxChipSelection> SelectedXMC4xxxChipSelection { get; private set; } = null!;
    public Config<bool> Xmc4Usic { get; private set; } = null!;
    public Config<bool> Xmc4UsciUart { get; private set; } = null!;
    public Config<bool> Xmc4UsciLin { get; private set; } = null!;
    public Config<bool> Xmc4Lin0 { get; private set; } = null!;
    public Config<bool> Xmc4Lin1 { get; private set; } = null!;
    public Config<bool> Xmc4Lin2 { get; private set; } = null!;
    public Config<bool> Xmc4Lin3 { get; private set; } = null!;
    public Config<bool> Xmc4Lin4 { get; private set; } = null!;
    public Config<bool> Xmc4Lin5 { get; private set; } = null!;
    public Config<bool> Xmc4UsciSpi { get; private set; } = null!;
    public Config<bool> Xmc4Spi0 { get; private set; } = null!;
    public Config<bool> Xmc4Spi1 { get; private set; } = null!;
    public Config<bool> Xmc4Spi2 { get; private set; } = null!;
    public Config<bool> Xmc4Spi3 { get; private set; } = null!;
    public Config<bool> Xmc4Spi4 { get; private set; } = null!;
    public Config<bool> Xmc4Spi5 { get; private set; } = null!;
    public Config<bool> Xmc4UsciI2c { get; private set; } = null!;
    public Config<bool> Xmc4I2c0 { get; private set; } = null!;
    public Config<bool> Xmc4I2c1 { get; private set; } = null!;
    public Config<bool> Xmc4I2c2 { get; private set; } = null!;
    public Config<bool> Xmc4I2c3 { get; private set; } = null!;
    public Config<bool> Xmc4I2c4 { get; private set; } = null!;
    public Config<bool> Xmc4I2c5 { get; private set; } = null!;
    public Config<bool> Xmc4UsciI2s { get; private set; } = null!;
    public Config<bool> Xmc4I2s0 { get; private set; } = null!;
    public Config<bool> Xmc4I2s1 { get; private set; } = null!;
    public Config<bool> Xmc4I2s2 { get; private set; } = null!;
    public Config<bool> Xmc4I2s3 { get; private set; } = null!;
    public Config<bool> Xmc4I2s4 { get; private set; } = null!;
    public Config<bool> Xmc4I2s5 { get; private set; } = null!;
    public Xmc4XMC4xxxPeripheralSupportMenu XMC4xxxPeripheralSupport { get; private set; } = null!;
    public Xmc4XMC4xxxUsicConfigurationMenu XMC4xxxUsicConfiguration { get; private set; } = null!;
    public Xmc4XMC4xxxPwmConfigurationMenu XMC4xxxPwmConfiguration { get; private set; } = null!;

    internal Xmc4Menu()
    {
        this.Comment("XMC4xxx Configuration Options");

        if (Symbols.ArchChipXmc4.Value)
        {
            SelectedXMC4xxxChipSelection = this.Choice<XMC4xxxChipSelection>(choice =>
            {
                choice.Prompt("XMC4xxx Chip Selection");
                choice.Default(XMC4xxxChipSelection.Xmc4500);

                choice.Option(XMC4xxxChipSelection.Xmc4500, "ARCH_CHIP_XMC4500", "XMC4500");
                if (choice.Is(XMC4xxxChipSelection.Xmc4500))
                {
                    Symbols.ArchHaveFpu.Value = true;
                }

                choice.Option(XMC4xxxChipSelection.Xmc4700, "ARCH_CHIP_XMC4700", "XMC4700");
                if (choice.Is(XMC4xxxChipSelection.Xmc4700))
                {
                    Symbols.ArchHaveFpu.Value = true;
                }

                choice.Option(XMC4xxxChipSelection.Xmc4800, "ARCH_CHIP_XMC4800", "XMC4800");
                if (choice.Is(XMC4xxxChipSelection.Xmc4800))
                {
                    Symbols.ArchHaveFpu.Value = true;
                }
            });
        }

        Xmc4Usic = this.Config<bool>("XMC4_USIC")
            .Default(false);

        Xmc4UsciUart = this.Config<bool>("XMC4_USCI_UART")
            .Default(false);
        if (Symbols.Xmc4UsciUart.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Xmc4UsciLin = this.Config<bool>("XMC4_USCI_LIN")
            .Default(false);

        Xmc4Lin0 = this.Config<bool>("XMC4_LIN0")
            .Default(false);

        Xmc4Lin1 = this.Config<bool>("XMC4_LIN1")
            .Default(false);

        Xmc4Lin2 = this.Config<bool>("XMC4_LIN2")
            .Default(false);

        Xmc4Lin3 = this.Config<bool>("XMC4_LIN3")
            .Default(false);

        Xmc4Lin4 = this.Config<bool>("XMC4_LIN4")
            .Default(false);

        Xmc4Lin5 = this.Config<bool>("XMC4_LIN5")
            .Default(false);

        Xmc4UsciSpi = this.Config<bool>("XMC4_USCI_SPI")
            .Default(false);

        Xmc4Spi0 = this.Config<bool>("XMC4_SPI0")
            .Default(false);

        Xmc4Spi1 = this.Config<bool>("XMC4_SPI1")
            .Default(false);

        Xmc4Spi2 = this.Config<bool>("XMC4_SPI2")
            .Default(false);

        Xmc4Spi3 = this.Config<bool>("XMC4_SPI3")
            .Default(false);

        Xmc4Spi4 = this.Config<bool>("XMC4_SPI4")
            .Default(false);

        Xmc4Spi5 = this.Config<bool>("XMC4_SPI5")
            .Default(false);

        Xmc4UsciI2c = this.Config<bool>("XMC4_USCI_I2C")
            .Default(false);

        Xmc4I2c0 = this.Config<bool>("XMC4_I2C0")
            .Default(false);

        Xmc4I2c1 = this.Config<bool>("XMC4_I2C1")
            .Default(false);

        Xmc4I2c2 = this.Config<bool>("XMC4_I2C2")
            .Default(false);

        Xmc4I2c3 = this.Config<bool>("XMC4_I2C3")
            .Default(false);

        Xmc4I2c4 = this.Config<bool>("XMC4_I2C4")
            .Default(false);

        Xmc4I2c5 = this.Config<bool>("XMC4_I2C5")
            .Default(false);

        Xmc4UsciI2s = this.Config<bool>("XMC4_USCI_I2S")
            .Default(false);

        Xmc4I2s0 = this.Config<bool>("XMC4_I2S0")
            .Default(false);

        Xmc4I2s1 = this.Config<bool>("XMC4_I2S1")
            .Default(false);

        Xmc4I2s2 = this.Config<bool>("XMC4_I2S2")
            .Default(false);

        Xmc4I2s3 = this.Config<bool>("XMC4_I2S3")
            .Default(false);

        Xmc4I2s4 = this.Config<bool>("XMC4_I2S4")
            .Default(false);

        Xmc4I2s5 = this.Config<bool>("XMC4_I2S5")
            .Default(false);

        XMC4xxxPeripheralSupport = this.Add(new Xmc4XMC4xxxPeripheralSupportMenu());

        if (Xmc4Usic.Value)
        {
            XMC4xxxUsicConfiguration = this.Add(new Xmc4XMC4xxxUsicConfigurationMenu());
        }

        if (Symbols.Xmc4Pwm.Value)
        {
            XMC4xxxPwmConfiguration = this.Add(new Xmc4XMC4xxxPwmConfigurationMenu());
        }
    }
}

internal sealed class Xmc4XMC4xxxPeripheralSupportMenu : Menu
{
    public Config<bool> Xmc4Usic0 { get; private set; } = null!;
    public Config<bool> Xmc4Usic1 { get; private set; } = null!;
    public Config<bool> Xmc4Usic2 { get; private set; } = null!;
    public Config<bool> Xmc4Ecat { get; private set; } = null!;
    public Config<bool> Xmc4EcatP0 { get; private set; } = null!;
    public Config<bool> Xmc4EcatP1 { get; private set; } = null!;
    public Config<bool> Xmc4Pwm { get; private set; } = null!;

    internal Xmc4XMC4xxxPeripheralSupportMenu() : base("XMC4xxx Peripheral Support")
    {
        Xmc4Usic0 = this.Config<bool>("XMC4_USIC0")
            .Prompt("USIC0")
            .Default(false)
            .Help("Support USIC0");
        if (Symbols.Xmc4Usic0.Value)
        {
            Symbols.Xmc4Usic.Value = true;
        }

        Xmc4Usic1 = this.Config<bool>("XMC4_USIC1")
            .Prompt("USIC1")
            .Default(false)
            .Help("Support USIC1");
        if (Symbols.Xmc4Usic1.Value)
        {
            Symbols.Xmc4Usic.Value = true;
        }

        Xmc4Usic2 = this.Config<bool>("XMC4_USIC2")
            .Prompt("USIC2")
            .Default(false)
            .Help("Support USIC2");
        if (Symbols.Xmc4Usic2.Value)
        {
            Symbols.Xmc4Usic.Value = true;
        }

        if (Symbols.ArchChipXmc4800.Value)
        {
            Xmc4Ecat = this.Config<bool>("XMC4_ECAT")
                .Prompt("Enable EtherCAT interface")
                .Default(true)
                .Help("Enable start up of the EtherCAT interface and configure ports.");
        }

        if (Xmc4Ecat.Value)
        {
            Xmc4EcatP0 = this.Config<bool>("XMC4_ECAT_P0")
                .Prompt("Enable EtherCAT port 0")
                .Default(true);
        }

        if (Xmc4Ecat.Value)
        {
            Xmc4EcatP1 = this.Config<bool>("XMC4_ECAT_P1")
                .Prompt("Enable EtherCAT port 1")
                .Default(false);
        }

        Xmc4Pwm = this.Config<bool>("XMC4_PWM")
            .Prompt("Enable Capture Compare Units 4 (CCU4x) for PWM")
            .Default(false)
            .Help("Support CCU4x");
    }
}

internal sealed class Xmc4XMC4xxxUsicConfigurationMenu : Menu
{
    public Xmc4Usic0Channel0ConfigurationMenu Usic0Channel0Configuration { get; private set; } = null!;
    public Xmc4Usic0Channel1ConfigurationMenu Usic0Channel1Configuration { get; private set; } = null!;
    public Xmc4Usic1Channel0ConfigurationMenu Usic1Channel0Configuration { get; private set; } = null!;
    public Xmc4Usic1Channel1ConfigurationMenu Usic1Channel1Configuration { get; private set; } = null!;
    public Xmc4Usic2Channel0ConfigurationMenu Usic2Channel0Configuration { get; private set; } = null!;
    public Xmc4Usic2Channel1ConfigurationMenu Usic2Channel1Configuration { get; private set; } = null!;

    internal Xmc4XMC4xxxUsicConfigurationMenu() : base("XMC4xxx USIC Configuration")
    {
        if (Symbols.Xmc4Usic.Value)
        {
            if (Symbols.Xmc4Usic0.Value)
            {
                Usic0Channel0Configuration = this.Add(new Xmc4Usic0Channel0ConfigurationMenu());
            }
        }

        if (Symbols.Xmc4Usic.Value)
        {
            if (Symbols.Xmc4Usic0.Value)
            {
                Usic0Channel1Configuration = this.Add(new Xmc4Usic0Channel1ConfigurationMenu());
            }
        }

        if (Symbols.Xmc4Usic.Value)
        {
            if (Symbols.Xmc4Usic1.Value)
            {
                Usic1Channel0Configuration = this.Add(new Xmc4Usic1Channel0ConfigurationMenu());
            }
        }

        if (Symbols.Xmc4Usic.Value)
        {
            if (Symbols.Xmc4Usic1.Value)
            {
                Usic1Channel1Configuration = this.Add(new Xmc4Usic1Channel1ConfigurationMenu());
            }
        }

        if (Symbols.Xmc4Usic.Value)
        {
            if (Symbols.Xmc4Usic2.Value)
            {
                Usic2Channel0Configuration = this.Add(new Xmc4Usic2Channel0ConfigurationMenu());
            }
        }

        if (Symbols.Xmc4Usic.Value)
        {
            if (Symbols.Xmc4Usic2.Value)
            {
                Usic2Channel1Configuration = this.Add(new Xmc4Usic2Channel1ConfigurationMenu());
            }
        }
    }
}

internal sealed class Xmc4XMC4xxxPwmConfigurationMenu : Menu
{
    public Config<bool> Xmc4Ccu40 { get; private set; } = null!;
    public Config<bool> Xmc4Ccu40Cc40 { get; private set; } = null!;
    public Config<bool> Xmc4Ccu40Cc41 { get; private set; } = null!;
    public Config<bool> Xmc4Ccu40Cc42 { get; private set; } = null!;
    public Config<bool> Xmc4Ccu40Cc43 { get; private set; } = null!;
    public Config<bool> Xmc4Ccu41 { get; private set; } = null!;
    public Config<bool> Xmc4Ccu41Cc40 { get; private set; } = null!;
    public Config<bool> Xmc4Ccu41Cc41 { get; private set; } = null!;
    public Config<bool> Xmc4Ccu41Cc42 { get; private set; } = null!;
    public Config<bool> Xmc4Ccu41Cc43 { get; private set; } = null!;
    public Config<bool> Xmc4Ccu42 { get; private set; } = null!;
    public Config<bool> Xmc4Ccu42Cc40 { get; private set; } = null!;
    public Config<bool> Xmc4Ccu42Cc41 { get; private set; } = null!;
    public Config<bool> Xmc4Ccu42Cc42 { get; private set; } = null!;
    public Config<bool> Xmc4Ccu42Cc43 { get; private set; } = null!;
    public Config<bool> Xmc4Ccu43 { get; private set; } = null!;
    public Config<bool> Xmc4Ccu43Cc40 { get; private set; } = null!;
    public Config<bool> Xmc4Ccu43Cc41 { get; private set; } = null!;
    public Config<bool> Xmc4Ccu43Cc42 { get; private set; } = null!;
    public Config<bool> Xmc4Ccu43Cc43 { get; private set; } = null!;

    internal Xmc4XMC4xxxPwmConfigurationMenu() : base("XMC4xxx PWM Configuration")
    {
        Xmc4Ccu40 = this.Config<bool>("XMC4_CCU40")
            .Prompt("Enable CCU40")
            .Default(false)
            .Help("Support CCU40");

        if ((RuleValue)(Xmc4Ccu40.Value) & !Symbols.ConfigSchedTickless.Raw)
        {
            Xmc4Ccu40Cc40 = this.Config<bool>("XMC4_CCU40_CC40")
                .Prompt("Enable CCU40 Slice 0 (not compatible with tickless)")
                .Default(false)
                .Help("Support CCU40 CC40, cannot be activated when tickless OS is enabled");
        }

        if (Xmc4Ccu40.Value)
        {
            Xmc4Ccu40Cc41 = this.Config<bool>("XMC4_CCU40_CC41")
                .Prompt("Enable CCU40 Slice 1")
                .Default(false)
                .Help("Support CCU40 CC41");
        }

        if (Xmc4Ccu40.Value)
        {
            Xmc4Ccu40Cc42 = this.Config<bool>("XMC4_CCU40_CC42")
                .Prompt("Enable CCU40 Slice 2")
                .Default(false)
                .Help("Support CCU40 CC42");
        }

        if (Xmc4Ccu40.Value)
        {
            Xmc4Ccu40Cc43 = this.Config<bool>("XMC4_CCU40_CC43")
                .Prompt("Enable CCU40 Slice 3")
                .Default(false)
                .Help("Support CCU40 CC43");
        }

        Xmc4Ccu41 = this.Config<bool>("XMC4_CCU41")
            .Prompt("Enable CCU41")
            .Default(false)
            .Help("Support CCU41");

        if ((RuleValue)(Xmc4Ccu41.Value) & !Symbols.ConfigSchedTickless.Raw)
        {
            Xmc4Ccu41Cc40 = this.Config<bool>("XMC4_CCU41_CC40")
                .Prompt("Enable CCU41 Slice 0 (not compatible with tickless)")
                .Default(false)
                .Help("Support CCU41 CC40, cannot be activated when tickless OS is enabled");
        }

        if (Xmc4Ccu41.Value)
        {
            Xmc4Ccu41Cc41 = this.Config<bool>("XMC4_CCU41_CC41")
                .Prompt("Enable CCU41 Slice 1")
                .Default(false)
                .Help("Support CCU41 CC41");
        }

        if (Xmc4Ccu41.Value)
        {
            Xmc4Ccu41Cc42 = this.Config<bool>("XMC4_CCU41_CC42")
                .Prompt("Enable CCU41 Slice 2")
                .Default(false)
                .Help("Support CCU41 CC42");
        }

        if (Xmc4Ccu41.Value)
        {
            Xmc4Ccu41Cc43 = this.Config<bool>("XMC4_CCU41_CC43")
                .Prompt("Enable CCU41 Slice 3")
                .Default(false)
                .Help("Support CCU41 CC43");
        }

        Xmc4Ccu42 = this.Config<bool>("XMC4_CCU42")
            .Prompt("Enable CCU42")
            .Default(false)
            .Help("Support CCU42");

        if (Xmc4Ccu42.Value)
        {
            Xmc4Ccu42Cc40 = this.Config<bool>("XMC4_CCU42_CC40")
                .Prompt("Enable CCU42 Slice 0")
                .Default(false)
                .Help("Support CCU42 CC40");
        }

        if (Xmc4Ccu42.Value)
        {
            Xmc4Ccu42Cc41 = this.Config<bool>("XMC4_CCU42_CC41")
                .Prompt("Enable CCU42 Slice 1")
                .Default(false)
                .Help("Support CCU42 CC41");
        }

        if (Xmc4Ccu42.Value)
        {
            Xmc4Ccu42Cc42 = this.Config<bool>("XMC4_CCU42_CC42")
                .Prompt("Enable CCU42 Slice 2")
                .Default(false)
                .Help("Support CCU42 CC42");
        }

        if (Xmc4Ccu42.Value)
        {
            Xmc4Ccu42Cc43 = this.Config<bool>("XMC4_CCU42_CC43")
                .Prompt("Enable CCU42 Slice 3")
                .Default(false)
                .Help("Support CCU42 CC43");
        }

        Xmc4Ccu43 = this.Config<bool>("XMC4_CCU43")
            .Prompt("Enable CCU43")
            .Default(false)
            .Help("Support CCU43");

        if (Xmc4Ccu43.Value)
        {
            Xmc4Ccu43Cc40 = this.Config<bool>("XMC4_CCU43_CC40")
                .Prompt("Enable CCU43 Slice 0")
                .Default(false)
                .Help("Support CCU43 CC40");
        }

        if (Xmc4Ccu43.Value)
        {
            Xmc4Ccu43Cc41 = this.Config<bool>("XMC4_CCU43_CC41")
                .Prompt("Enable CCU43 Slice 1")
                .Default(false)
                .Help("Support CCU43 CC41");
        }

        if (Xmc4Ccu43.Value)
        {
            Xmc4Ccu43Cc42 = this.Config<bool>("XMC4_CCU43_CC42")
                .Prompt("Enable CCU43 Slice 2")
                .Default(false)
                .Help("Support CCU43 CC42");
        }

        if (Xmc4Ccu43.Value)
        {
            Xmc4Ccu43Cc43 = this.Config<bool>("XMC4_CCU43_CC43")
                .Prompt("Enable CCU43 Slice 3")
                .Default(false)
                .Help("Support CCU43 CC43");
        }
    }
}

internal sealed class Xmc4Usic0Channel0ConfigurationMenu : Menu
{
    public enum Protocol { None, Isuart, Islin, Isspi, Isi2c, Isi2s }
    public Choice<Protocol> SelectedProtocol { get; private set; } = null!;
    public Config<int> Xmc4Usic0Chan0TxBufferSize { get; private set; } = null!;
    public Config<int> Xmc4Usic0Chan0RxBufferSize { get; private set; } = null!;

    internal Xmc4Usic0Channel0ConfigurationMenu() : base("USIC0 Channel 0 Configuration")
    {
        SelectedProtocol = this.Choice<Protocol>(choice =>
        {
            choice.Prompt("Protocol");
            choice.Default(Protocol.Isuart);

            choice.Option(Protocol.None, "XMC4_USIC0_CHAN0_NONE", "Not used")
                .Help("USIC0 Channel 0 will not be enabled");

            choice.Option(Protocol.Isuart, "XMC4_USIC0_CHAN0_ISUART", "UART0")
                .Help("Configure USIC0 Channel 0 as a UART");
            if (choice.Is(Protocol.Isuart))
            {
                Symbols.Uart0Serialdriver.Value = true;
                Symbols.Xmc4UsciUart.Value = true;
            }

            choice.Option(Protocol.Islin, "XMC4_USIC0_CHAN0_ISLIN", "LIN0")
                .Help("Configure USIC0 Channel 0 as a LIN UART");
            if (choice.Is(Protocol.Islin))
            {
                Symbols.Xmc4Lin0.Value = true;
                Symbols.Xmc4UsciLin.Value = true;
            }

            choice.Option(Protocol.Isspi, "XMC4_USIC0_CHAN0_ISSPI", "SPI0")
                .Help("Configure USIC0 Channel 0 for SPI communications");
            if (choice.Is(Protocol.Isspi))
            {
                Symbols.Xmc4Spi0.Value = true;
                Symbols.Xmc4UsciSpi.Value = true;
            }

            choice.Option(Protocol.Isi2c, "XMC4_USIC0_CHAN0_ISI2C", "I2C0")
                .Help("Configure USIC0 Channel 0 for I2C communications");
            if (choice.Is(Protocol.Isi2c))
            {
                Symbols.Xmc4I2c0.Value = true;
                Symbols.Xmc4UsciI2c.Value = true;
            }

            choice.Option(Protocol.Isi2s, "XMC4_USIC0_CHAN0_ISI2S", "I2S0")
                .Help("Configure USIC0 Channel 0 for I2S audio");
            if (choice.Is(Protocol.Isi2s))
            {
                Symbols.Xmc4I2s0.Value = true;
                Symbols.Xmc4UsciI2s.Value = true;
            }
        });

        if (SelectedProtocol.Is(Protocol.Isuart))
        {
            Xmc4Usic0Chan0TxBufferSize = this.Config<int>("XMC4_USIC0_CHAN0_TX_BUFFER_SIZE")
                .Prompt("Tx Fifo Buffer Size")
                .Default(16)
                .Help("Should be a power of 2 between 2 and 64\nThe sum of Rx and Tx buffers sizes of both\nchannels should be inferior to 64");
        }

        if (SelectedProtocol.Is(Protocol.Isuart))
        {
            Xmc4Usic0Chan0RxBufferSize = this.Config<int>("XMC4_USIC0_CHAN0_RX_BUFFER_SIZE")
                .Prompt("Rx Fifo Buffer Size")
                .Default(16)
                .Help("Should be a power of 2 between 2 and 64\nThe sum of Rx and Tx buffers sizes of both\nchannels should be inferior to 64");
        }
    }
}

internal sealed class Xmc4Usic0Channel1ConfigurationMenu : Menu
{
    public enum Protocol { None, Isuart, Islin, Isspi, Isi2c, Isi2s }
    public Choice<Protocol> SelectedProtocol { get; private set; } = null!;
    public Config<int> Xmc4Usic0Chan0TxBufferSize { get; private set; } = null!;
    public Config<int> Xmc4Usic0Chan0RxBufferSize { get; private set; } = null!;
    public Config<int> Xmc4Usic0Chan1TxBufferSize { get; private set; } = null!;
    public Config<int> Xmc4Usic0Chan1RxBufferSize { get; private set; } = null!;

    internal Xmc4Usic0Channel1ConfigurationMenu() : base("USIC0 Channel 1 Configuration")
    {
        SelectedProtocol = this.Choice<Protocol>(choice =>
        {
            choice.Prompt("Protocol");
            choice.Default(Protocol.Isuart);

            choice.Option(Protocol.None, "XMC4_USIC0_CHAN1_NONE", "Not used")
                .Help("USIC0 Channel 1 will not be enabled");

            choice.Option(Protocol.Isuart, "XMC4_USIC0_CHAN1_ISUART", "UART1")
                .Help("Configure USIC0 Channel 1 as a UART");
            if (choice.Is(Protocol.Isuart))
            {
                Symbols.Uart1Serialdriver.Value = true;
                Symbols.Xmc4UsciUart.Value = true;
            }

            choice.Option(Protocol.Islin, "XMC4_USIC0_CHAN1_ISLIN", "LIN1")
                .Help("Configure USIC0 Channel 1 as a LIN UART");
            if (choice.Is(Protocol.Islin))
            {
                Symbols.Xmc4Lin1.Value = true;
                Symbols.Xmc4UsciLin.Value = true;
            }

            choice.Option(Protocol.Isspi, "XMC4_USIC0_CHAN1_ISSPI", "SPI1")
                .Help("Configure USIC0 Channel 1 for SPI communications");
            if (choice.Is(Protocol.Isspi))
            {
                Symbols.Xmc4Spi1.Value = true;
                Symbols.Xmc4UsciSpi.Value = true;
            }

            choice.Option(Protocol.Isi2c, "XMC4_USIC0_CHAN1_ISI2C", "I2C1")
                .Help("Configure USIC0 Channel 1 for I2C communications");
            if (choice.Is(Protocol.Isi2c))
            {
                Symbols.Xmc4I2c1.Value = true;
                Symbols.Xmc4UsciI2c.Value = true;
            }

            choice.Option(Protocol.Isi2s, "XMC4_USIC0_CHAN1_ISI2S", "I2S1")
                .Help("Configure USIC0 Channel 1 for I2S audio");
            if (choice.Is(Protocol.Isi2s))
            {
                Symbols.Xmc4I2s1.Value = true;
                Symbols.Xmc4UsciI2s.Value = true;
            }
        });

        if (!Symbols.Xmc4Usic0Chan0Isuart.Value)
        {
            Xmc4Usic0Chan0TxBufferSize = this.Config<int>("XMC4_USIC0_CHAN0_TX_BUFFER_SIZE")
                .Prompt("Channel 0 Tx FIFO Buffer Size (non-UART)")
                .Default(16)
                .Help("USIC0_CHAN0 is not an UART but user can still set the desired offsets\nfor CHAN1 TX in USIC0 FIFO buffer. The buffer is mapped as follow :\nCHAN0_TX[CHAN0_TX_BUFFER_SIZE] - CHAN0_RX[CHAN10_RX_BUFFER_SIZE] - CHAN1_TX[CHAN2_TX_BUFFER_SIZE] - CHAN1_RX[CHAN2_RX_BUFFER_SIZE]\n\nShould be a power of 2 between 2 and 64\nThe sum of Rx and Tx buffers sizes of both\nchannels should be inferior to 64");
        }

        if (!Symbols.Xmc4Usic0Chan0Isuart.Value)
        {
            Xmc4Usic0Chan0RxBufferSize = this.Config<int>("XMC4_USIC0_CHAN0_RX_BUFFER_SIZE")
                .Prompt("Channel 0 Rx FIFO Buffer Size (non-UART)")
                .Default(16)
                .Help("USIC0_CHAN0 is not an UART but user can still set the desired offsets\nfor CHAN1 RX in USIC0 FIFO buffer. The buffer is mapped as follow :\nCHAN0_TX[CHAN0_TX_BUFFER_SIZE] - CHAN0_RX[CHAN10_RX_BUFFER_SIZE] - CHAN1_TX[CHAN2_TX_BUFFER_SIZE] - CHAN1_RX[CHAN2_RX_BUFFER_SIZE]\n\nShould be a power of 2 between 2 and 64\nThe sum of Rx and Tx buffers sizes of both\nchannels should be inferior to 64");
        }

        if (SelectedProtocol.Is(Protocol.Isuart))
        {
            Xmc4Usic0Chan1TxBufferSize = this.Config<int>("XMC4_USIC0_CHAN1_TX_BUFFER_SIZE")
                .Prompt("Tx Fifo Buffer Size")
                .Default(16)
                .Help("Should be a power of 2 between 2 and 64\nThe sum of Rx and Tx buffers sizes of both\nchannels should be inferior to 64");
        }

        if (SelectedProtocol.Is(Protocol.Isuart))
        {
            Xmc4Usic0Chan1RxBufferSize = this.Config<int>("XMC4_USIC0_CHAN1_RX_BUFFER_SIZE")
                .Prompt("Rx Fifo Buffer Size")
                .Default(16)
                .Help("Should be a power of 2 between 2 and 64\nThe sum of Rx and Tx buffers sizes of both\nchannels should be inferior to 64");
        }
    }
}

internal sealed class Xmc4Usic1Channel0ConfigurationMenu : Menu
{
    public enum Protocol { None, Isuart, Islin, Isspi, Isi2c, Isi2s }
    public Choice<Protocol> SelectedProtocol { get; private set; } = null!;
    public Config<int> Xmc4Usic1Chan0TxBufferSize { get; private set; } = null!;
    public Config<int> Xmc4Usic1Chan0RxBufferSize { get; private set; } = null!;

    internal Xmc4Usic1Channel0ConfigurationMenu() : base("USIC1 Channel 0 Configuration")
    {
        SelectedProtocol = this.Choice<Protocol>(choice =>
        {
            choice.Prompt("Protocol");
            choice.Default(Protocol.Isuart);

            choice.Option(Protocol.None, "XMC4_USIC1_CHAN0_NONE", "Not used")
                .Help("USIC0 Channel 0 will not be enabled");

            choice.Option(Protocol.Isuart, "XMC4_USIC1_CHAN0_ISUART", "UART2")
                .Help("Configure USIC1 Channel 0 as a UART");
            if (choice.Is(Protocol.Isuart))
            {
                Symbols.Uart2Serialdriver.Value = true;
                Symbols.Xmc4UsciUart.Value = true;
            }

            choice.Option(Protocol.Islin, "XMC4_USIC1_CHAN0_ISLIN", "LIN2")
                .Help("Configure USIC1 Channel 0 as a LIN UART");
            if (choice.Is(Protocol.Islin))
            {
                Symbols.Xmc4Lin2.Value = true;
                Symbols.Xmc4UsciLin.Value = true;
            }

            choice.Option(Protocol.Isspi, "XMC4_USIC1_CHAN0_ISSPI", "SPI2")
                .Help("Configure USIC1 Channel 0 for SPI communications");
            if (choice.Is(Protocol.Isspi))
            {
                Symbols.Xmc4Spi2.Value = true;
                Symbols.Xmc4UsciSpi.Value = true;
            }

            choice.Option(Protocol.Isi2c, "XMC4_USIC1_CHAN0_ISI2C", "I2C2")
                .Help("Configure USIC1 Channel 0 for I2C communications");
            if (choice.Is(Protocol.Isi2c))
            {
                Symbols.Xmc4I2c2.Value = true;
                Symbols.Xmc4UsciI2c.Value = true;
            }

            choice.Option(Protocol.Isi2s, "XMC4_USIC1_CHAN0_ISI2S", "I2S2")
                .Help("Configure USIC1 Channel 0 for I2S audio");
            if (choice.Is(Protocol.Isi2s))
            {
                Symbols.Xmc4I2s2.Value = true;
                Symbols.Xmc4UsciI2s.Value = true;
            }
        });

        if (SelectedProtocol.Is(Protocol.Isuart))
        {
            Xmc4Usic1Chan0TxBufferSize = this.Config<int>("XMC4_USIC1_CHAN0_TX_BUFFER_SIZE")
                .Prompt("Tx Fifo Buffer Size")
                .Default(16)
                .Help("Should be a power of 2 between 2 and 64\nThe sum of Rx and Tx buffers sizes of both\nchannels should be inferior to 64");
        }

        if (SelectedProtocol.Is(Protocol.Isuart))
        {
            Xmc4Usic1Chan0RxBufferSize = this.Config<int>("XMC4_USIC1_CHAN0_RX_BUFFER_SIZE")
                .Prompt("Rx Fifo Buffer Size")
                .Default(16)
                .Help("Should be a power of 2 between 2 and 64\nThe sum of Rx and Tx buffers sizes of both\nchannels should be inferior to 64");
        }
    }
}

internal sealed class Xmc4Usic1Channel1ConfigurationMenu : Menu
{
    public enum Protocol { None, Isuart, Islin, Isspi, Isi2c, Isi2s }
    public Choice<Protocol> SelectedProtocol { get; private set; } = null!;
    public Config<int> Xmc4Usic1Chan0TxBufferSize { get; private set; } = null!;
    public Config<int> Xmc4Usic1Chan0RxBufferSize { get; private set; } = null!;
    public Config<int> Xmc4Usic1Chan1TxBufferSize { get; private set; } = null!;
    public Config<int> Xmc4Usic1Chan1RxBufferSize { get; private set; } = null!;

    internal Xmc4Usic1Channel1ConfigurationMenu() : base("USIC1 Channel 1 Configuration")
    {
        SelectedProtocol = this.Choice<Protocol>(choice =>
        {
            choice.Prompt("Protocol");
            choice.Default(Protocol.Isuart);

            choice.Option(Protocol.None, "XMC4_USIC1_CHAN1_NONE", "Not used")
                .Help("USIC0 Channel 1 will not be enabled");

            choice.Option(Protocol.Isuart, "XMC4_USIC1_CHAN1_ISUART", "UART3")
                .Help("Configure USIC1 Channel 1 as a UART");
            if (choice.Is(Protocol.Isuart))
            {
                Symbols.Uart3Serialdriver.Value = true;
                Symbols.Xmc4UsciUart.Value = true;
            }

            choice.Option(Protocol.Islin, "XMC4_USIC1_CHAN1_ISLIN", "LIN3")
                .Help("Configure USIC1 Channel 1 as a LIN UART");
            if (choice.Is(Protocol.Islin))
            {
                Symbols.Xmc4Lin3.Value = true;
                Symbols.Xmc4UsciLin.Value = true;
            }

            choice.Option(Protocol.Isspi, "XMC4_USIC1_CHAN1_ISSPI", "SPI3")
                .Help("Configure USIC1 Channel 1 for SPI communications");
            if (choice.Is(Protocol.Isspi))
            {
                Symbols.Xmc4Spi3.Value = true;
                Symbols.Xmc4UsciSpi.Value = true;
            }

            choice.Option(Protocol.Isi2c, "XMC4_USIC1_CHAN1_ISI2C", "I2C3")
                .Help("Configure USIC1 Channel 1 for I2C communications");
            if (choice.Is(Protocol.Isi2c))
            {
                Symbols.Xmc4I2c3.Value = true;
                Symbols.Xmc4UsciI2c.Value = true;
            }

            choice.Option(Protocol.Isi2s, "XMC4_USIC1_CHAN1_ISI2S", "I2S3")
                .Help("Configure USIC1 Channel 1 for I2S audio");
            if (choice.Is(Protocol.Isi2s))
            {
                Symbols.Xmc4I2s3.Value = true;
                Symbols.Xmc4UsciI2s.Value = true;
            }
        });

        if (!Symbols.Xmc4Usic1Chan0Isuart.Value)
        {
            Xmc4Usic1Chan0TxBufferSize = this.Config<int>("XMC4_USIC1_CHAN0_TX_BUFFER_SIZE")
                .Prompt("Channel 0 Tx FIFO Buffer Size (non-UART)")
                .Default(16)
                .Help("USIC1_CHAN0 is not an UART but user can still set the desired offsets\nfor CHAN1 TX in USIC1 FIFO buffer. The buffer is mapped as follow :\nCHAN0_TX[CHAN0_TX_BUFFER_SIZE] - CHAN0_RX[CHAN10_RX_BUFFER_SIZE] - CHAN1_TX[CHAN2_TX_BUFFER_SIZE] - CHAN1_RX[CHAN2_RX_BUFFER_SIZE]\n\nShould be a power of 2 between 2 and 64\nThe sum of Rx and Tx buffers sizes of both\nchannels should be inferior to 64");
        }

        if (!Symbols.Xmc4Usic1Chan0Isuart.Value)
        {
            Xmc4Usic1Chan0RxBufferSize = this.Config<int>("XMC4_USIC1_CHAN0_RX_BUFFER_SIZE")
                .Prompt("Channel 0 Rx FIFO Buffer Size (non-UART)")
                .Default(16)
                .Help("USIC1_CHAN0 is not an UART but user can still set the desired offsets\nfor CHAN1 RX in USIC1 FIFO buffer. The buffer is mapped as follow :\nCHAN0_TX[CHAN0_TX_BUFFER_SIZE] - CHAN0_RX[CHAN10_RX_BUFFER_SIZE] - CHAN1_TX[CHAN2_TX_BUFFER_SIZE] - CHAN1_RX[CHAN2_RX_BUFFER_SIZE]\n\nShould be a power of 2 between 2 and 64\nThe sum of Rx and Tx buffers sizes of both\nchannels should be inferior to 64");
        }

        if (SelectedProtocol.Is(Protocol.Isuart))
        {
            Xmc4Usic1Chan1TxBufferSize = this.Config<int>("XMC4_USIC1_CHAN1_TX_BUFFER_SIZE")
                .Prompt("Tx Fifo Buffer Size")
                .Default(16)
                .Help("Should be a power of 2 between 2 and 64\nThe sum of Rx and Tx buffers sizes of both\nchannels should be inferior to 64");
        }

        if (SelectedProtocol.Is(Protocol.Isuart))
        {
            Xmc4Usic1Chan1RxBufferSize = this.Config<int>("XMC4_USIC1_CHAN1_RX_BUFFER_SIZE")
                .Prompt("Rx Fifo Buffer Size")
                .Default(16)
                .Help("Should be a power of 2 between 2 and 64\nThe sum of Rx and Tx buffers sizes of both\nchannels should be inferior to 64");
        }
    }
}

internal sealed class Xmc4Usic2Channel0ConfigurationMenu : Menu
{
    public enum Protocol { None, Isuart, Islin, Isspi, Isi2c, Isi2s }
    public Choice<Protocol> SelectedProtocol { get; private set; } = null!;
    public Config<int> Xmc4Usic2Chan0TxBufferSize { get; private set; } = null!;
    public Config<int> Xmc4Usic2Chan0RxBufferSize { get; private set; } = null!;

    internal Xmc4Usic2Channel0ConfigurationMenu() : base("USIC2 Channel 0 Configuration")
    {
        SelectedProtocol = this.Choice<Protocol>(choice =>
        {
            choice.Prompt("Protocol");
            choice.Default(Protocol.Isuart);

            choice.Option(Protocol.None, "XMC4_USIC2_CHAN0_NONE", "Not used")
                .Help("USIC0 Channel 0 will not be enabled");

            choice.Option(Protocol.Isuart, "XMC4_USIC2_CHAN0_ISUART", "UART4")
                .Help("Configure USIC2 Channel 0 as a UART");
            if (choice.Is(Protocol.Isuart))
            {
                Symbols.Uart4Serialdriver.Value = true;
                Symbols.Xmc4UsciUart.Value = true;
            }

            choice.Option(Protocol.Islin, "XMC4_USIC2_CHAN0_ISLIN", "LIN4")
                .Help("Configure USIC2 Channel 0 as a LIN UART");
            if (choice.Is(Protocol.Islin))
            {
                Symbols.Xmc4Lin4.Value = true;
                Symbols.Xmc4UsciLin.Value = true;
            }

            choice.Option(Protocol.Isspi, "XMC4_USIC2_CHAN0_ISSPI", "SPI4")
                .Help("Configure USIC2 Channel 0 for SPI communications");
            if (choice.Is(Protocol.Isspi))
            {
                Symbols.Xmc4Spi4.Value = true;
                Symbols.Xmc4UsciSpi.Value = true;
            }

            choice.Option(Protocol.Isi2c, "XMC4_USIC2_CHAN0_ISI2C", "I2C4")
                .Help("Configure USIC2 Channel 0 for I2C communications");
            if (choice.Is(Protocol.Isi2c))
            {
                Symbols.Xmc4I2c4.Value = true;
                Symbols.Xmc4UsciI2c.Value = true;
            }

            choice.Option(Protocol.Isi2s, "XMC4_USIC2_CHAN0_ISI2S", "I2S4")
                .Help("Configure USIC2 Channel 0 for I2S audio");
            if (choice.Is(Protocol.Isi2s))
            {
                Symbols.Xmc4I2s4.Value = true;
                Symbols.Xmc4UsciI2s.Value = true;
            }
        });

        if (SelectedProtocol.Is(Protocol.Isuart))
        {
            Xmc4Usic2Chan0TxBufferSize = this.Config<int>("XMC4_USIC2_CHAN0_TX_BUFFER_SIZE")
                .Prompt("Tx Fifo Buffer Size")
                .Default(16)
                .Help("Should be a power of 2 between 2 and 64\nThe sum of Rx and Tx buffers sizes of both\nchannels should be inferior to 64");
        }

        if (SelectedProtocol.Is(Protocol.Isuart))
        {
            Xmc4Usic2Chan0RxBufferSize = this.Config<int>("XMC4_USIC2_CHAN0_RX_BUFFER_SIZE")
                .Prompt("Rx Fifo Buffer Size")
                .Default(16)
                .Help("Should be a power of 2 between 2 and 64\nThe sum of Rx and Tx buffers sizes of both\nchannels should be inferior to 64");
        }
    }
}

internal sealed class Xmc4Usic2Channel1ConfigurationMenu : Menu
{
    public enum Protocol { None, Isuart, Islin, Isspi, Isi2c, Isi2s }
    public Choice<Protocol> SelectedProtocol { get; private set; } = null!;
    public Config<int> Xmc4Usic2Chan0TxBufferSize { get; private set; } = null!;
    public Config<int> Xmc4Usic2Chan0RxBufferSize { get; private set; } = null!;
    public Config<int> Xmc4Usic2Chan1TxBufferSize { get; private set; } = null!;
    public Config<int> Xmc4Usic2Chan1RxBufferSize { get; private set; } = null!;

    internal Xmc4Usic2Channel1ConfigurationMenu() : base("USIC2 Channel 1 Configuration")
    {
        SelectedProtocol = this.Choice<Protocol>(choice =>
        {
            choice.Prompt("Protocol");
            choice.Default(Protocol.Isuart);

            choice.Option(Protocol.None, "XMC4_USIC2_CHAN1_NONE", "Not used")
                .Help("USIC0 Channel 1 will not be enabled");

            choice.Option(Protocol.Isuart, "XMC4_USIC2_CHAN1_ISUART", "UART5")
                .Help("Configure USIC2 Channel 1 as a UART");
            if (choice.Is(Protocol.Isuart))
            {
                Symbols.Uart5Serialdriver.Value = true;
                Symbols.Xmc4UsciUart.Value = true;
            }

            choice.Option(Protocol.Islin, "XMC4_USIC2_CHAN1_ISLIN", "LIN5")
                .Help("Configure USIC2 Channel 1 as a LIN UART");
            if (choice.Is(Protocol.Islin))
            {
                Symbols.Xmc4Lin5.Value = true;
                Symbols.Xmc4UsciLin.Value = true;
            }

            choice.Option(Protocol.Isspi, "XMC4_USIC2_CHAN1_ISSPI", "SPI5")
                .Help("Configure USIC2 Channel 1 for SPI communications");
            if (choice.Is(Protocol.Isspi))
            {
                Symbols.Xmc4Spi5.Value = true;
                Symbols.Xmc4UsciSpi.Value = true;
            }

            choice.Option(Protocol.Isi2c, "XMC4_USIC2_CHAN1_ISI2C", "I2C5")
                .Help("Configure USIC2 Channel 1 for I2C communications");
            if (choice.Is(Protocol.Isi2c))
            {
                Symbols.Xmc4I2c5.Value = true;
                Symbols.Xmc4UsciI2c.Value = true;
            }

            choice.Option(Protocol.Isi2s, "XMC4_USIC2_CHAN1_ISI2S", "I2S5")
                .Help("Configure USIC2 Channel 1 for I2S audio");
            if (choice.Is(Protocol.Isi2s))
            {
                Symbols.Xmc4I2s5.Value = true;
                Symbols.Xmc4UsciI2s.Value = true;
            }
        });

        if (!Symbols.Xmc4Usic2Chan0Isuart.Value)
        {
            Xmc4Usic2Chan0TxBufferSize = this.Config<int>("XMC4_USIC2_CHAN0_TX_BUFFER_SIZE")
                .Prompt("Channel 0 Tx FIFO Buffer Size (non-UART)")
                .Default(16)
                .Help("USIC2_CHAN0 is not an UART but user can still set the desired offsets\nfor CHAN1 TX in USIC2 FIFO buffer. The buffer is mapped as follow :\nCHAN0_TX[CHAN0_TX_BUFFER_SIZE] - CHAN0_RX[CHAN10_RX_BUFFER_SIZE] - CHAN1_TX[CHAN2_TX_BUFFER_SIZE] - CHAN1_RX[CHAN2_RX_BUFFER_SIZE]\n\nShould be a power of 2 between 2 and 64\nThe sum of Rx and Tx buffers sizes of both\nchannels should be inferior to 64");
        }

        if (!Symbols.Xmc4Usic2Chan0Isuart.Value)
        {
            Xmc4Usic2Chan0RxBufferSize = this.Config<int>("XMC4_USIC2_CHAN0_RX_BUFFER_SIZE")
                .Prompt("Channel 0 Rx FIFO Buffer Size (non-UART)")
                .Default(16)
                .Help("USIC2_CHAN0 is not an UART but user can still set the desired offsets\nfor CHAN1 RX in USIC2 FIFO buffer. The buffer is mapped as follow :\nCHAN0_TX[CHAN0_TX_BUFFER_SIZE] - CHAN0_RX[CHAN10_RX_BUFFER_SIZE] - CHAN1_TX[CHAN2_TX_BUFFER_SIZE] - CHAN1_RX[CHAN2_RX_BUFFER_SIZE]\n\nShould be a power of 2 between 2 and 64\nThe sum of Rx and Tx buffers sizes of both\nchannels should be inferior to 64");
        }

        if (SelectedProtocol.Is(Protocol.Isuart))
        {
            Xmc4Usic2Chan1TxBufferSize = this.Config<int>("XMC4_USIC2_CHAN1_TX_BUFFER_SIZE")
                .Prompt("Tx Fifo Buffer Size")
                .Default(16)
                .Help("Should be a power of 2 between 2 and 64\nThe sum of Rx and Tx buffers sizes of both\nchannels should be inferior to 64");
        }

        if (SelectedProtocol.Is(Protocol.Isuart))
        {
            Xmc4Usic2Chan1RxBufferSize = this.Config<int>("XMC4_USIC2_CHAN1_RX_BUFFER_SIZE")
                .Prompt("Rx Fifo Buffer Size")
                .Default(16)
                .Help("Should be a power of 2 between 2 and 64\nThe sum of Rx and Tx buffers sizes of both\nchannels should be inferior to 64");
        }
    }
}
