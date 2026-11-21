using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Z80.Src.Ez80;

internal sealed class Ez80Menu : Menu
{
    public enum EZ80ChipSelection { Ez80f91, Ez80f92, Ez80f93 }
    public enum ToolchainSelection { Zdsii, Clang }
    public enum ZdsIiToolchainVersion { V511, V521, V530, V533 }
    public enum UartRxFifoDepth { Value1, Value4, Value8, Value14 }
    public Config<bool> ArchEz80HavePll { get; private set; } = null!;
    public Config<bool> ArchEz80HaveEthernet { get; private set; } = null!;
    public Config<bool> ArchEz80HaveUart2 { get; private set; } = null!;
    public Config<bool> ArchEz80HaveTimerIntregs { get; private set; } = null!;
    public Choice<EZ80ChipSelection> SelectedEZ80ChipSelection { get; private set; } = null!;
    public Choice<ToolchainSelection> SelectedToolchainSelection { get; private set; } = null!;
    public Choice<ZdsIiToolchainVersion> SelectedZdsIiToolchainVersion { get; private set; } = null!;
    public Config<bool> Ez80Bootloader { get; private set; } = null!;
    public Config<bool> Ez80Program { get; private set; } = null!;
    public Config<bool> Ez80Uart { get; private set; } = null!;
    public Ez80PeripheralSupportMenu PeripheralSupport { get; private set; } = null!;
    public Choice<UartRxFifoDepth> SelectedUartRxFifoDepth { get; private set; } = null!;
    public Config<bool> Ez80Rtc32khz { get; private set; } = null!;
    public Config<bool> Ez80RtcLinefreq50 { get; private set; } = null!;
    public Config<Hex> Ez80Fiad { get; private set; } = null!;
    public Config<int> Ez80Phyconfig { get; private set; } = null!;
    public Config<int> Ez80Pktbufsize { get; private set; } = null!;
    public Config<int> Ez80Ntxpktbufs { get; private set; } = null!;
    public Config<int> Ez80Nrxpktbufs { get; private set; } = null!;
    public Config<int> Ez80Mdcdiv { get; private set; } = null!;
    public Config<int> Ez80Txpolltimerms { get; private set; } = null!;
    public Config<bool> ArchMcfilter { get; private set; } = null!;
    public Config<bool> ArchTimerhook { get; private set; } = null!;

    internal Ez80Menu()
    {
        if (Symbols.ArchChipEz80.Value)
        {
            ArchEz80HavePll = this.Config<bool>("ARCH_EZ80_HAVE_PLL")
                .Default(false);

            ArchEz80HaveEthernet = this.Config<bool>("ARCH_EZ80_HAVE_ETHERNET")
                .Default(false);

            ArchEz80HaveUart2 = this.Config<bool>("ARCH_EZ80_HAVE_UART2")
                .Default(false);

            ArchEz80HaveTimerIntregs = this.Config<bool>("ARCH_EZ80_HAVE_TIMER_INTREGS")
                .Default(false);

            SelectedEZ80ChipSelection = this.Choice<EZ80ChipSelection>(choice =>
            {
                choice.Prompt("eZ80 Chip Selection");
                choice.Default(EZ80ChipSelection.Ez80f91);

                choice.Option(EZ80ChipSelection.Ez80f91, "ARCH_CHIP_EZ80F91", "EZ80F91")
                    .Help("ZiLOG EZ80F91 (ez80 Acclaim)");
                if (choice.Is(EZ80ChipSelection.Ez80f91))
                {
                    Symbols.ArchEz80HavePll.Value = true;
                    Symbols.ArchEz80HaveEthernet.Value = true;
                    Symbols.ArchEz80HaveUart2.Value = true;
                    Symbols.ArchEz80HaveTimerIntregs.Value = true;
                }

                choice.Option(EZ80ChipSelection.Ez80f92, "ARCH_CHIP_EZ80F92", "EZ80F92")
                    .Help("ZiLOG EZ80F92 (ez80 Acclaim)");

                choice.Option(EZ80ChipSelection.Ez80f93, "ARCH_CHIP_EZ80F93", "EZ80F93")
                    .Help("ZiLOG EZ80F93 (ez80 Acclaim)");
            });

            SelectedToolchainSelection = this.Choice<ToolchainSelection>(choice =>
            {
                choice.Prompt("Toolchain Selection");
                choice.Default(ToolchainSelection.Zdsii);

                if (Symbols.ToolchainWindows.Value)
                {
                    choice.Option(ToolchainSelection.Zdsii, "EZ80_TOOLCHAIN_ZDSII", "ZDS-II for Windows");
                }

                if (Symbols.Experimental.Value)
                {
                    choice.Option(ToolchainSelection.Clang, "EZ80_TOOLCHAIN_CLANG", "Clang for Linux, macOS, or Cygwin");
                }
            });

            if (SelectedToolchainSelection.Is(ToolchainSelection.Zdsii))
            {
                SelectedZdsIiToolchainVersion = this.Choice<ZdsIiToolchainVersion>(choice =>
                {
                    choice.Prompt("ZDS-II Toolchain version");
                    choice.Default(ZdsIiToolchainVersion.V533);

                    choice.Option(ZdsIiToolchainVersion.V511, "EZ80_ZDSII_V511", "ZDS-II 5.1.1");

                    choice.Option(ZdsIiToolchainVersion.V521, "EZ80_ZDSII_V521", "ZDS-II 5.2.1");

                    choice.Option(ZdsIiToolchainVersion.V530, "EZ80_ZDSII_V530", "ZDS-II 5.3.0");

                    choice.Option(ZdsIiToolchainVersion.V533, "EZ80_ZDSII_V533", "ZDS-II 5.3.3");
                });
            }

            if (Symbols.BootRunfromflash.Value)
            {
                Ez80Bootloader = this.Config<bool>("EZ80_BOOTLOADER")
                    .Default(false)
                    .Help("Binary image is a bootloader that may require special properties\nsuch as re-direction of interrupts (eZ80F92)");
            }

            if (Symbols.BootRunfromextsram.Value)
            {
                Ez80Program = this.Config<bool>("EZ80_PROGRAM")
                    .Default(false)
                    .Help("Binary image is a RAM-resident program loaded by a bootloader and\nmay require special properties such as re-direction of interrupts\n(eZ80F92)");
            }

            Ez80Uart = this.Config<bool>("EZ80_UART")
                .Default(false);

            PeripheralSupport = this.Add(new Ez80PeripheralSupportMenu());

            if (Ez80Uart.Value)
            {
                SelectedUartRxFifoDepth = this.Choice<UartRxFifoDepth>(choice =>
                {
                    choice.Prompt("UART Rx FIFO depth");
                    choice.Default(UartRxFifoDepth.Value1, when: () => SelectedEZ80ChipSelection.Is(EZ80ChipSelection.Ez80f92) || SelectedEZ80ChipSelection.Is(EZ80ChipSelection.Ez80f93));
                    choice.Default(UartRxFifoDepth.Value4, when: () => SelectedEZ80ChipSelection.Is(EZ80ChipSelection.Ez80f91));

                    choice.Option(UartRxFifoDepth.Value1, "EZ80_UART_RXFIFO_1", "1");

                    choice.Option(UartRxFifoDepth.Value4, "EZ80_UART_RXFIFO_4", "4");

                    choice.Option(UartRxFifoDepth.Value8, "EZ80_UART_RXFIFO_8", "8");

                    choice.Option(UartRxFifoDepth.Value14, "EZ80_UART_RXFIFO_14", "14");
                });
            }

            if (Symbols.Ez80Rtc.Value)
            {
                Ez80Rtc32khz = this.Config<bool>("EZ80_RTC_32KHZ")
                    .Prompt("32KHz crystal present")
                    .Default(true)
                    .Help("If there is no 32Hz crystal, the RTC will fall back to use the line\nfrequency.");
            }

            if (Symbols.Ez80Rtc.Value && !Ez80Rtc32khz.Value)
            {
                Ez80RtcLinefreq50 = this.Config<bool>("EZ80_RTC_LINEFREQ50")
                    .Prompt("50Hz line frequency")
                    .Default(false)
                    .Help("If there is no 32Hz crystal, the RTC will fall back to use the line\nfrequency, either 50 or 60Hz.");
            }

            if (Symbols.Ez80Emac.Value)
            {
                Ez80Fiad = this.Config<Hex>("EZ80_FIAD")
                    .Prompt("PHY Address")
                    .Range(static () => RuleValue.From("0x00"), static () => RuleValue.From("0x1f"))
                    .Default(static () => RuleValue.From("0x1f"))
                    .Help("Provides the MII address of the PHY device");

                Ez80Phyconfig = this.Config<int>("EZ80_PHYCONFIG")
                    .Prompt("PHY Configuration")
                    .Default(0)
                    .Help("0:Autonegotiate, 1:100FD, 2:100HD, 3:10FD, 4:10HD");

                Ez80Pktbufsize = this.Config<int>("EZ80_PKTBUFSIZE")
                    .Prompt("Packet Buffer Size")
                    .Default(64)
                    .Help("The size of one packet buffer. EZ80_PKTBUFSIZE + (EZ80_NTXPKTBUFS+EZ80_NRXPKTBUFS)\nmust add up to exactly 8192 bytes.");

                Ez80Ntxpktbufs = this.Config<int>("EZ80_NTXPKTBUFS")
                    .Prompt("Number of Tx Packets")
                    .Default(64)
                    .Help("The number of Tx packets. EZ80_PKTBUFSIZE + (EZ80_NTXPKTBUFS+EZ80_NRXPKTBUFS)\nmust add up to exactly 8192 bytes.");

                Ez80Nrxpktbufs = this.Config<int>("EZ80_NRXPKTBUFS")
                    .Prompt("Number of Rx Packets")
                    .Default(64)
                    .Help("The number of Rx packets. EZ80_PKTBUFSIZE + (EZ80_NTXPKTBUFS+EZ80_NRXPKTBUFS)\nmust add up to exactly 8192 bytes.");

                Ez80Mdcdiv = this.Config<int>("EZ80_MDCDIV")
                    .Prompt("SCLK Divider")
                    .Default(0)
                    .Help("The value to use for the divider to derive the MII MDC clock from SCLK.  Options\nare 1->4; 2->6; 3->8; 4->10; 5->14; 6->20; and 7->28");

                Ez80Txpolltimerms = this.Config<int>("EZ80_TXPOLLTIMERMS")
                    .Prompt("Tx Poll Milliseconds")
                    .Default(10)
                    .Help("Specifies how often the EMAC controller should poll for a Tx packet (milliseconds)");

                ArchMcfilter = this.Config<bool>("ARCH_MCFILTER")
                    .Prompt("Multicast Filtering")
                    .Default(false)
                    .Help("Enables multicast MAC address filtering (not fully implemented)");
            }

            ArchTimerhook = this.Config<bool>("ARCH_TIMERHOOK")
                .Prompt("Timer Hook")
                .Default(false)
                .Help("Select this option to enabled a direct call-out from the ez80 timer interrupt\nhandler.  If this is enabled, the ez80 timer interrupt interrupt will call a\nuser provided function called up_timerhook().  At present, this timer hook is\nonly used for driving the segment LED on board certain ez80 boards.");
        }
    }
}

internal sealed class Ez80PeripheralSupportMenu : Menu
{
    public Config<bool> Ez80Uart0 { get; private set; } = null!;
    public Config<bool> Ez80Uart1 { get; private set; } = null!;
    public Config<bool> Ez80Uart2 { get; private set; } = null!;
    public Config<bool> Ez80I2c { get; private set; } = null!;
    public Config<bool> Ez80Spi { get; private set; } = null!;
    public Config<bool> Ez80Rtc { get; private set; } = null!;
    public Config<bool> Ez80Emac { get; private set; } = null!;

    internal Ez80PeripheralSupportMenu() : base("ez80 Peripheral Support")
    {
        Ez80Uart0 = this.Config<bool>("EZ80_UART0")
            .Prompt("UART0")
            .Default(false);
        if (Symbols.Ez80Uart0.Value)
        {
            Symbols.Ez80Uart.Value = true;
            Symbols.Uart0Serialdriver.Value = true;
        }

        Ez80Uart1 = this.Config<bool>("EZ80_UART1")
            .Prompt("UART1")
            .Default(false);
        if (Symbols.Ez80Uart1.Value)
        {
            Symbols.Ez80Uart.Value = true;
            Symbols.Uart1Serialdriver.Value = true;
        }

        if (Symbols.ArchEz80HaveUart2.Value)
        {
            Ez80Uart2 = this.Config<bool>("EZ80_UART2")
                .Prompt("UART2")
                .Default(false);
            if (Symbols.Ez80Uart2.Value)
            {
                Symbols.Ez80Uart.Value = true;
                Symbols.Uart2Serialdriver.Value = true;
            }
        }

        Ez80I2c = this.Config<bool>("EZ80_I2C")
            .Prompt("I2C")
            .Default(false);

        Ez80Spi = this.Config<bool>("EZ80_SPI")
            .Prompt("SPI")
            .Default(false);

        Ez80Rtc = this.Config<bool>("EZ80_RTC")
            .Prompt("RTC")
            .Default(false);
        if (Symbols.Ez80Rtc.Value)
        {
            Symbols.Rtc.Value = true;
            Symbols.RtcDatetime.Value = true;
        }

        if (Symbols.ArchEz80HaveEthernet.Value)
        {
            Ez80Emac = this.Config<bool>("EZ80_EMAC")
                .Prompt("Ethernet MAC")
                .Default(false)
                .Help("Enables support for ez80 EMAC driver.");
            if (Symbols.Ez80Emac.Value)
            {
                Symbols.ArchHavePhy.Value = true;
                Symbols.ArchHaveNetdevStatistics.Value = true;
            }
        }
    }
}
