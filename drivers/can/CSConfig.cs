using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Can;

internal sealed class CanMenu : Menu
{
    public Config<bool> ArchHaveCanErrors { get; private set; } = null!;
    public CanDriverSupportMenu DriverSupport { get; private set; } = null!;

    internal CanMenu()
    {
        ArchHaveCanErrors = this.Config<bool>("ARCH_HAVE_CAN_ERRORS")
            .Default(false);

        DriverSupport = this.Add(new CanDriverSupportMenu());
    }
}

internal sealed class CanDriverSupportMenu : Menu
{
    public enum TxReadyWorkQueue { Lopri, Hipri }
    public enum KvaserPciCanDeviceType { Chardev, Socket }
    public enum CtuCanFdPciCanDeviceType { Chardev, Socket }
    public Config<bool> Can { get; private set; } = null!;
    public Config<bool> CanExtid { get; private set; } = null!;
    public Config<bool> CanErrors { get; private set; } = null!;
    public Config<bool> CanTimestamp { get; private set; } = null!;
    public Config<bool> CanFd { get; private set; } = null!;
    public Config<int> CanTxfifosize { get; private set; } = null!;
    public Config<int> CanRxfifosize { get; private set; } = null!;
    public Config<int> CanNpendingrtr { get; private set; } = null!;
    public Config<bool> CanTxconfirm { get; private set; } = null!;
    public Config<bool> CanTxready { get; private set; } = null!;
    public Config<bool> CanStrictTxPriority { get; private set; } = null!;
    public Choice<TxReadyWorkQueue> SelectedTxReadyWorkQueue { get; private set; } = null!;
    public Config<bool> CanLoopback { get; private set; } = null!;
    public Config<bool> CanUseRtr { get; private set; } = null!;
    public Config<bool> CanMcp2515 { get; private set; } = null!;
    public Config<int> Mcp2515Bitrate { get; private set; } = null!;
    public Config<int> Mcp2515Propseg { get; private set; } = null!;
    public Config<int> Mcp2515Phaseseg1 { get; private set; } = null!;
    public Config<int> Mcp2515Phaseseg2 { get; private set; } = null!;
    public Config<int> Mcp2515Sjw { get; private set; } = null!;
    public Config<int> Mcp2515ClkFrequency { get; private set; } = null!;
    public Config<int> Mcp2515SpiSckFrequency { get; private set; } = null!;
    public Config<Tristate> CanSja1000 { get; private set; } = null!;
    public Config<int> CanSja1000Bitrate { get; private set; } = null!;
    public Config<int> CanSja1000Sjw { get; private set; } = null!;
    public Config<bool> CanSja1000Sam { get; private set; } = null!;
    public Config<int> CanSja1000Samplep { get; private set; } = null!;
    public Config<bool> CanbusRegdebug { get; private set; } = null!;
    public Config<bool> CanSja1000Debug { get; private set; } = null!;
    public Config<bool> CanKvaser { get; private set; } = null!;
    public Config<int> CanKvaserIrqPasses { get; private set; } = null!;
    public Choice<KvaserPciCanDeviceType> SelectedKvaserPciCanDeviceType { get; private set; } = null!;
    public Config<bool> CanCtucanfd { get; private set; } = null!;
    public Choice<CtuCanFdPciCanDeviceType> SelectedCtuCanFdPciCanDeviceType { get; private set; } = null!;

    internal CanDriverSupportMenu() : base("CAN Driver Support")
    {
        Can = this.Config<bool>("CAN")
            .Prompt("CAN Character Driver Support")
            .Default(false)
            .Help("This selection enables building of the \"upper-half\" CAN driver.\nSee include/nuttx/can/can.h for further CAN driver information.");

        if (Can.Value)
        {
            CanExtid = this.Config<bool>("CAN_EXTID")
                .Prompt("CAN extended IDs")
                .Default(false)
                .Help("Enables support for the 29-bit extended ID.  Default Standard 11-bit\nIDs.");

            if (Symbols.ArchHaveCanErrors.Value)
            {
                CanErrors = this.Config<bool>("CAN_ERRORS")
                    .Prompt("CAN error reporting")
                    .Default(false)
                    .Help("Support CAN error reporting.  If this option is selected then CAN\nerror reporting is enabled.  In the event of an error, the ch_error\nbit will be set in the CAN message and the following message payload\nwill include a more detailed description of certain errors.");
            }

            CanTimestamp = this.Config<bool>("CAN_TIMESTAMP")
                .Prompt("CAN timestamp reporting")
                .Default(false)
                .Help("Support CAN timestamp reporting. if this option is selected then\nCAN timestamp reporting is enabled. in the CAN message the ch_ts\nmember variable will record the timestamp of each frame.");

            CanFd = this.Config<bool>("CAN_FD")
                .Prompt("CAN FD")
                .Default(false)
                .Help("Enables support for the CAN_FD mode.");

            CanTxfifosize = this.Config<int>("CAN_TXFIFOSIZE")
                .Prompt("CAN driver I/O tx buffer size")
                .Default(8)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("255"))
                .Help("The size of the circular tx buffer of CAN messages. Default: 8");

            CanRxfifosize = this.Config<int>("CAN_RXFIFOSIZE")
                .Prompt("CAN driver I/O rx buffer size")
                .Default(8)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("255"))
                .Help("The size of the circular rx buffer of CAN messages. Default: 8");

            CanNpendingrtr = this.Config<int>("CAN_NPENDINGRTR")
                .Prompt("Number of pending RTRs")
                .Default(4)
                .Help("The size of the list of pending RTR requests. Default: 4");

            CanTxconfirm = this.Config<bool>("CAN_TXCONFIRM")
                .Prompt("can txconfirm ability")
                .Default(false)
                .Help("this section enables the can txconfirm ability.\n\nEnabling this feature adds support for the can txconfirm\nability, the ability is used from CAN interrupt handler\nwhen the transfer is complete, the ability will notify all\nreaders that the canid has been transferred.");

            CanTxready = this.Config<bool>("CAN_TXREADY")
                .Prompt("can_txready interface")
                .Default(false)
                .Help("This selection enables the can_txready() interface.  This interface\nis needed only for CAN hardware that supports queueing of outgoing\nmessages in a H/W FIFO.\n\nThe CAN upper half driver also supports a queue of output messages\nin a S/W FIFO.  Messages are added to that queue when when\ncan_write() is called and removed from the queue in can_txdone()\nwhen each TX message is complete.\n\nAfter each message is added to the S/W FIFO, the CAN upper half\ndriver will attempt to send the message by calling into the lower\nhalf driver.  That send will not be performed if the lower half\ndriver is busy, i.e., if dev_txready() returns false.  In that\ncase, the number of messages in the S/W FIFO can grow.  If the\nS/W FIFO becomes full, then can_write() will wait for space in\nthe S/W FIFO.\n\nIf the CAN hardware does not support a H/W FIFO then busy means\nthat the hardware is actively sending the message and is\nguaranteed to become non busy (i.e, dev_txready()) when the\nsend transfer completes and can_txdone() is called.  So the call\nto can_txdone() means that the transfer has completed and also\nthat the hardware is ready to accept another transfer.\n\nIf the CAN hardware supports a H/W FIFO, can_txdone() is not\ncalled when the transfer is complete, but rather when the\ntransfer is queued in the H/W FIFO.  When the H/W FIFO becomes\nfull, then dev_txready() will report false and the number of\nqueued messages in the S/W FIFO will grow.\n\nThere is no mechanism in this case to inform the upper half\ndriver when the hardware is again available, when there is\nagain space in the H/W FIFO.  can_txdone() will not be called\nagain.  If the S/W FIFO becomes full, then the upper half\ndriver will wait for space to become available, but there is\nno event to awaken it and the driver will hang.\n\nEnabling this feature adds support for the can_txready()\ninterface.  This function is called from the lower half\ndriver's CAN interrupt handler each time a TX transfer\ncompletes.  This is a sure indication that the H/W FIFO is\nno longer full.  can_txready() will then awaken the\ncan_write() logic and the hang condition is avoided.");

            CanStrictTxPriority = this.Config<bool>("CAN_STRICT_TX_PRIORITY")
                .Prompt("Prioritize sending based on canid")
                .Default(false)
                .Help("Enable strict transmit priority ordering based on CAN ID.\n\nWhen the hardware transmit buffers (not a hardware FIFO) are\nfull and there are frames pending in the software tx_pending list,\nthe cancel ability is taken effect. this feature may cancel\nthe msg with the largest CAN ID in the mailbox.\n\nSpecifically, the driver may cancel the transmission of the\nlowest-priority frame(the msg with the largest CAN ID) currently\nstored in a hardware transmit buffer, reinsert that frame back\ninto the software pending list, and replace it with a\nhigher-priority pending frame.\n\nThis feature requires that the CAN controller hardware supports\ncancellation (abort) of buffered transmissions.\n\nDo not enable this option if the lower-half driver uses a hardware\nFIFO to store transmit frames.");

            if (CanTxready.Value)
            {
                SelectedTxReadyWorkQueue = this.Choice<TxReadyWorkQueue>(choice =>
                {
                    choice.Prompt("TX Ready Work Queue");
                    choice.Default(TxReadyWorkQueue.Hipri);

                    choice.Option(TxReadyWorkQueue.Lopri, "CAN_TXREADY_LOPRI", "Low-priority work queue");
                    if (choice.Is(TxReadyWorkQueue.Lopri))
                    {
                        Symbols.SchedLpwork.Value = true;
                    }

                    choice.Option(TxReadyWorkQueue.Hipri, "CAN_TXREADY_HIPRI", "High-priority work queue");
                    if (choice.Is(TxReadyWorkQueue.Hipri))
                    {
                        Symbols.SchedHpwork.Value = true;
                    }
                });
            }

            CanLoopback = this.Config<bool>("CAN_LOOPBACK")
                .Prompt("CAN loopback mode")
                .Default(false)
                .Help("A CAN driver may or may not support a loopback mode for testing. If the\ndriver does support loopback mode, the setting will enable it. (If the\ndriver does not, this setting will have no effect).");

            CanUseRtr = this.Config<bool>("CAN_USE_RTR")
                .Prompt("Include RTR in CAN header")
                .Default(false)
                .Help("This selection includes RTR bitfield in the CAN header.");

            this.Comment("CAN Bus Controllers:");

            if (Symbols.Spi.Value)
            {
                CanMcp2515 = this.Config<bool>("CAN_MCP2515")
                    .Prompt("Microchip MCP2515 CAN Bus Controller over SPI")
                    .Default(false)
                    .Help("Enable driver support for Microchip MCP2515.");
                if (Symbols.CanMcp2515.Value)
                {
                    Symbols.ArchHaveCanErrors.Value = true;
                }
            }

            if (CanMcp2515.Value)
            {
                Mcp2515Bitrate = this.Config<int>("MCP2515_BITRATE")
                    .Prompt("MCP2515 bitrate")
                    .Default(500000)
                    .Help("MCP2515 bitrate in bits per second.");

                Mcp2515Propseg = this.Config<int>("MCP2515_PROPSEG")
                    .Prompt("MCP2515 Propagation Segment TQ")
                    .Default(2)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8"))
                    .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

                Mcp2515Phaseseg1 = this.Config<int>("MCP2515_PHASESEG1")
                    .Prompt("MCP2515 Phase Segment 1")
                    .Default(2)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8"))
                    .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

                Mcp2515Phaseseg2 = this.Config<int>("MCP2515_PHASESEG2")
                    .Prompt("MCP2515 Phase Segment 2")
                    .Default(3)
                    .Range(static () => RuleValue.From("2"), static () => RuleValue.From("8"))
                    .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

                Mcp2515Sjw = this.Config<int>("MCP2515_SJW")
                    .Prompt("MCP2515 Synchronization Jump Width")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                    .Help("The duration of a synchronization jump is SJW.");

                Mcp2515ClkFrequency = this.Config<int>("MCP2515_CLK_FREQUENCY")
                    .Prompt("MCP2515 on-board clock frequency")
                    .Default(8000000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("25000000"));

                Mcp2515SpiSckFrequency = this.Config<int>("MCP2515_SPI_SCK_FREQUENCY")
                    .Prompt("MCP2515 SPI SCK Frequency")
                    .Default(1000000)
                    .Range(static () => RuleValue.From("100000"), static () => RuleValue.From("10000000"));
            }

            CanSja1000 = this.Config<Tristate>("CAN_SJA1000", isMenu: true)
                .Prompt("Philips/NXP SJA1000 devices");

            if (Symbols.CanSja1000.Raw)
            {
                CanSja1000Bitrate = this.Config<int>("CAN_SJA1000_BITRATE")
                    .Prompt("SJA1000 bitrate")
                    .Default(1000000)
                    .Help("SJA1000 bit rate.");

                CanSja1000Sjw = this.Config<int>("CAN_SJA1000_SJW")
                    .Prompt("SJA1000 Synchronization Jump Width")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                    .Help("The duration of a synchronization jump is SJW.");

                CanSja1000Sam = this.Config<bool>("CAN_SJA1000_SAM")
                    .Prompt("The CAN bus is sampled 3 times")
                    .Default(static () => Symbols.False.Raw)
                    .Help("Recommended for low to medium speed buses\nto filter spikes on the bus-line.");

                CanSja1000Samplep = this.Config<int>("CAN_SJA1000_SAMPLEP")
                    .Prompt("SJA1000 CAN sample point (Percentage)")
                    .Default(87)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("100"));

                CanbusRegdebug = this.Config<bool>("CANBUS_REGDEBUG")
                    .Prompt("CAN BUS register debug enable.")
                    .Default(static () => Symbols.False.Raw);

                CanSja1000Debug = this.Config<bool>("CAN_SJA1000_DEBUG")
                    .Prompt("SJA1000 CAN BUS trace debug enable.")
                    .Default(static () => Symbols.False.Raw);
            }
        }

        if (Symbols.Pci.Value)
        {
            CanKvaser = this.Config<bool>("CAN_KVASER")
                .Prompt("Kvaser PCI CAN card")
                .Default(false)
                .Help("Enable driver support for Kvase PCI CAN card.\nNOTE: for now works only with QEMU");
        }

        if (CanKvaser.Value)
        {
            CanKvaserIrqPasses = this.Config<int>("CAN_KVASER_IRQ_PASSES")
                .Prompt("Kvaser PCI interrupt passes")
                .Default(16)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("512"))
                .Help("This option sets how many times the card status will be checked\nduring one interrupt handler. A value greater than 1 helps avoid\ndata loss when there is a lot of traffic on the CAN bus.\nThe downside is that it increases the interrupt service time.");

            SelectedKvaserPciCanDeviceType = this.Choice<KvaserPciCanDeviceType>(choice =>
            {
                choice.Prompt("Kvaser PCI CAN device type");
                choice.Default(KvaserPciCanDeviceType.Chardev, when: () => Can.Value);
                choice.Default(KvaserPciCanDeviceType.Socket, when: static () => Symbols.NetCan.Value);

                if (Can.Value)
                {
                    choice.Option(KvaserPciCanDeviceType.Chardev, "CAN_KVASER_CHARDEV", "Kvaser PCI can device as chardev");
                    if (choice.Is(KvaserPciCanDeviceType.Chardev))
                    {
                        Symbols.ArchHaveCanErrors.Value = true;
                    }
                }

                if (Symbols.NetCan.Value)
                {
                    choice.Option(KvaserPciCanDeviceType.Socket, "CAN_KVASER_SOCKET", "Kvaser PCI can device as socketCAN");
                    if (choice.Is(KvaserPciCanDeviceType.Socket))
                    {
                        Symbols.NetCanHaveErrors.Value = true;
                    }
                }
            });
        }

        if (Symbols.Pci.Value)
        {
            CanCtucanfd = this.Config<bool>("CAN_CTUCANFD")
                .Prompt("CTUCANFD PCI CAN card")
                .Default(false)
                .Help("Enable driver support for CTU CAN FD PCI card.\nNOTE: for now works only with QEMU");
        }

        if (CanCtucanfd.Value)
        {
            SelectedCtuCanFdPciCanDeviceType = this.Choice<CtuCanFdPciCanDeviceType>(choice =>
            {
                choice.Prompt("CTU CAN FD PCI CAN device type");
                choice.Default(CtuCanFdPciCanDeviceType.Chardev, when: () => Can.Value);
                choice.Default(CtuCanFdPciCanDeviceType.Socket, when: static () => Symbols.NetCan.Value);

                if (Can.Value)
                {
                    choice.Option(CtuCanFdPciCanDeviceType.Chardev, "CAN_CTUCANFD_CHARDEV", "CTU CAN FD PCI can device as chardev");
                    if (choice.Is(CtuCanFdPciCanDeviceType.Chardev))
                    {
                        Symbols.ArchHaveCanErrors.Value = true;
                    }
                }

                if (Symbols.NetCan.Value)
                {
                    choice.Option(CtuCanFdPciCanDeviceType.Socket, "CAN_CTUCANFD_SOCKET", "CTU CAN FD PCI can device as socketCAN");
                    if (choice.Is(CtuCanFdPciCanDeviceType.Socket))
                    {
                        Symbols.NetCanHaveErrors.Value = true;
                        Symbols.NetCanHaveCanfd.Value = true;
                    }
                }
            });
        }
    }
}
