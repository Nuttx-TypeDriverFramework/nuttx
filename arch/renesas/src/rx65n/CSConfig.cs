using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Renesas.Src.Rx65n;

internal sealed class Rx65nMenu : Menu
{
    public Rx65nPeripheralSelectionsMenu PeripheralSelections { get; private set; } = null!;
    public Rx65nPeripheralSelectionsMenu2 PeripheralSelections2 { get; private set; } = null!;
    public Rx65nPeripheralSelectionsMenu3 PeripheralSelections3 { get; private set; } = null!;
    public Rx65nPeripheralSelectionsMenu4 PeripheralSelections4 { get; private set; } = null!;
    public Rx65nEmacDeviceDriverOptionsMenu EmacDeviceDriverOptions { get; private set; } = null!;

    internal Rx65nMenu()
    {
        if (Symbols.ArchRx65n.Value)
        {
            this.Comment("RX65N Configuration Options");

            PeripheralSelections = this.Add(new Rx65nPeripheralSelectionsMenu());
        }

        if (Symbols.ArchRx65nRsk1mb.Value)
        {
            this.Comment("RX65N on RSKRX65N-1MB Configuration Options");

            PeripheralSelections2 = this.Add(new Rx65nPeripheralSelectionsMenu2());
        }

        if (Symbols.ArchRx65nRsk2mb.Value)
        {
            this.Comment("RX65N on RSKRX65N-2MB Configuration Options");

            PeripheralSelections3 = this.Add(new Rx65nPeripheralSelectionsMenu3());
        }

        if (Symbols.ArchRx65nGrrose.Value)
        {
            this.Comment("RX65N on GR-ROSE Configuration Options");

            PeripheralSelections4 = this.Add(new Rx65nPeripheralSelectionsMenu4());
        }

        if (Symbols.Rx65nEmac0.Value)
        {
            EmacDeviceDriverOptions = this.Add(new Rx65nEmacDeviceDriverOptionsMenu());
        }
    }
}

internal sealed class Rx65nPeripheralSelectionsMenu : Menu
{
    public Config<bool> Rx65nSci2 { get; private set; } = null!;
    public Config<bool> Rx65nIcu { get; private set; } = null!;
    public Config<bool> Rx65nCmt0 { get; private set; } = null!;
    public Config<bool> Rx65nCmtw0 { get; private set; } = null!;
    public Config<bool> Rx65nCmtw1 { get; private set; } = null!;
    public Config<bool> Rx65nCmt2 { get; private set; } = null!;
    public Config<bool> Rx65nCmt3 { get; private set; } = null!;
    public Config<bool> Rx65nPerib { get; private set; } = null!;
    public Config<bool> Rx65nIrqGroup { get; private set; } = null!;

    internal Rx65nPeripheralSelectionsMenu() : base("RX65N Peripheral Selections")
    {
        Rx65nSci2 = this.Config<bool>("RX65N_SCI2")
            .Prompt("SCI2")
            .Default(false);
        if (Symbols.Rx65nSci2.Value)
        {
            Symbols.Sci2Serialdriver.Value = true;
        }

        Rx65nIcu = this.Config<bool>("RX65N_ICU")
            .Prompt("ICU")
            .Default(true);

        Rx65nCmt0 = this.Config<bool>("RX65N_CMT0")
            .Prompt("CMT0")
            .Default(true);

        Rx65nCmtw0 = this.Config<bool>("RX65N_CMTW0")
            .Prompt("CMTW0")
            .Default(true);

        Rx65nCmtw1 = this.Config<bool>("RX65N_CMTW1")
            .Prompt("CMTW1")
            .Default(true);

        Rx65nCmt2 = this.Config<bool>("RX65N_CMT2")
            .Prompt("CMT2")
            .Default(true);

        Rx65nCmt3 = this.Config<bool>("RX65N_CMT3")
            .Prompt("CMT3")
            .Default(true);

        Rx65nPerib = this.Config<bool>("RX65N_PERIB")
            .Prompt("PERIB")
            .Default(true);

        Rx65nIrqGroup = this.Config<bool>("RX65N_IRQ_GROUP")
            .Prompt("IRQ_GROUP")
            .Default(true);
    }
}

internal sealed class Rx65nPeripheralSelectionsMenu2 : Menu
{
    public Config<bool> Rx65nSci2 { get; private set; } = null!;
    public Config<bool> Rx65nIcu { get; private set; } = null!;
    public Config<bool> Rx65nCmt0 { get; private set; } = null!;
    public Config<bool> Rx65nCmt2 { get; private set; } = null!;
    public Config<bool> Rx65nCmt3 { get; private set; } = null!;
    public Config<bool> Rx65nPerib { get; private set; } = null!;
    public Config<bool> Rx65nIrqGroup { get; private set; } = null!;
    public Config<bool> Rx65nEmac { get; private set; } = null!;
    public Config<bool> Rx65nEmac0 { get; private set; } = null!;

    internal Rx65nPeripheralSelectionsMenu2() : base("RX65N Peripheral Selections")
    {
        Rx65nSci2 = this.Config<bool>("RX65N_SCI2")
            .Prompt("SCI2")
            .Default(false);
        if (Symbols.Rx65nSci2.Value)
        {
            Symbols.Sci2Serialdriver.Value = true;
        }

        Rx65nIcu = this.Config<bool>("RX65N_ICU")
            .Prompt("ICU")
            .Default(true);

        Rx65nCmt0 = this.Config<bool>("RX65N_CMT0")
            .Prompt("CMT0")
            .Default(true);

        Rx65nCmt2 = this.Config<bool>("RX65N_CMT2")
            .Prompt("CMT2")
            .Default(true);

        Rx65nCmt3 = this.Config<bool>("RX65N_CMT3")
            .Prompt("CMT3")
            .Default(true);

        Rx65nPerib = this.Config<bool>("RX65N_PERIB")
            .Prompt("PERIB")
            .Default(true);

        Rx65nIrqGroup = this.Config<bool>("RX65N_IRQ_GROUP")
            .Prompt("IRQ_GROUP")
            .Default(true);

        Rx65nEmac = this.Config<bool>("RX65N_EMAC")
            .Default(false)
            .Help("NOTE that write-through caching is automatically selected.  This is\nto work around issues with the RX and TX descriptors with are 8-bytes\nin size.  But the D-Cache cache line size is 32-bytes.  That means\nthat you cannot reload, clean or invalidate a descriptor without also\neffecting three neighboring descriptors.  Setting write through mode\neliminates the need for cleaning.  If only reloading and invalidating\nare done, then there is no problem.");
        if (Symbols.Rx65nEmac.Value)
        {
            Symbols.ArchHaveNetdevStatistics.Value = true;
        }

        Rx65nEmac0 = this.Config<bool>("RX65N_EMAC0")
            .Prompt("Ethernet MAC (GMAC)")
            .Default(false);
        if (Symbols.Rx65nEmac0.Value)
        {
            Symbols.Rx65nEmac.Value = true;
            Symbols.Netdevices.Value = true;
            Symbols.ArchHavePhy.Value = true;
        }
    }
}

internal sealed class Rx65nPeripheralSelectionsMenu3 : Menu
{
    public Config<bool> Rx65nSci2 { get; private set; } = null!;
    public Config<bool> Rx65nSci8 { get; private set; } = null!;
    public Config<bool> Rx65nSci9 { get; private set; } = null!;
    public Config<bool> Rx65nSci10 { get; private set; } = null!;
    public Config<bool> Rx65nSci11 { get; private set; } = null!;
    public Config<bool> Rx65nSci12 { get; private set; } = null!;
    public Config<bool> Rx65nIcu { get; private set; } = null!;
    public Config<bool> Rx65nCmt0 { get; private set; } = null!;
    public Config<bool> Rx65nCmt1 { get; private set; } = null!;
    public Config<bool> Rx65nCmt2 { get; private set; } = null!;
    public Config<bool> Rx65nCmt3 { get; private set; } = null!;
    public Config<bool> Rx65nPerib { get; private set; } = null!;
    public Config<bool> Rx65nIrqGroup { get; private set; } = null!;
    public Config<bool> Rx65nSbram { get; private set; } = null!;
    public Config<bool> Rx65nSaveCrashdump { get; private set; } = null!;
    public Config<bool> Rx65nEmac { get; private set; } = null!;
    public Config<bool> Rx65nEmac0 { get; private set; } = null!;
    public Config<bool> Rx65nRtc { get; private set; } = null!;
    public Config<bool> Rx65nCarry { get; private set; } = null!;
    public Config<bool> Rx65nRspi { get; private set; } = null!;
    public Config<bool> Rx65nDataTransferMode { get; private set; } = null!;
    public Config<bool> Rx65nRspiSwDtMode { get; private set; } = null!;
    public Config<bool> Rx65nRspiDtcDtMode { get; private set; } = null!;
    public Config<bool> Rx65nRspiHighspeed { get; private set; } = null!;
    public Config<bool> Rx65nRspiBitorder { get; private set; } = null!;
    public Config<int> Rx65nRspiBufSize { get; private set; } = null!;
    public Config<int> Rx65nRspiSpckdDelay { get; private set; } = null!;
    public Config<int> Rx65nRspiSslndDelay { get; private set; } = null!;
    public Config<int> Rx65nRspiSpndDelay { get; private set; } = null!;
    public Config<bool> Rx65nRspi0 { get; private set; } = null!;
    public Config<bool> Rx65nRspi1 { get; private set; } = null!;
    public Config<bool> Rx65nRspi2 { get; private set; } = null!;
    public Config<bool> Rx65nRiic0 { get; private set; } = null!;
    public Config<int> Rx65nRiic0Bitrate { get; private set; } = null!;
    public Config<bool> Rx65nRiic0Nf { get; private set; } = null!;
    public Config<int> Rx65nRiic0NfStage { get; private set; } = null!;
    public Config<bool> Rx65nRiic0SdaDelay { get; private set; } = null!;
    public Config<int> Rx65nRiic0DelayCnt { get; private set; } = null!;
    public Config<bool> Rx65nRiic0RcvContinuous { get; private set; } = null!;
    public Config<bool> Rx65nRiic0RcvInByteUnits { get; private set; } = null!;
    public Config<bool> Rx65nRiic1 { get; private set; } = null!;
    public Config<int> Rx65nRiic1Bitrate { get; private set; } = null!;
    public Config<bool> Rx65nRiic1Nf { get; private set; } = null!;
    public Config<int> Rx65nRiic1NfStage { get; private set; } = null!;
    public Config<bool> Rx65nRiic1SdaDelay { get; private set; } = null!;
    public Config<int> Rx65nRiic1DelayCnt { get; private set; } = null!;
    public Config<bool> Rx65nRiic1RcvContinuous { get; private set; } = null!;
    public Config<bool> Rx65nRiic1RcvInByteUnits { get; private set; } = null!;
    public Config<bool> Rx65nRiic2 { get; private set; } = null!;
    public Config<int> Rx65nRiic2Bitrate { get; private set; } = null!;
    public Config<bool> Rx65nRiic2Nf { get; private set; } = null!;
    public Config<int> Rx65nRiic2NfStage { get; private set; } = null!;
    public Config<bool> Rx65nRiic2SdaDelay { get; private set; } = null!;
    public Config<int> Rx65nRiic2DelayCnt { get; private set; } = null!;
    public Config<bool> Rx65nRiic2RcvContinuous { get; private set; } = null!;
    public Config<bool> Rx65nRiic2RcvInByteUnits { get; private set; } = null!;
    public Config<bool> Rx65nUsbdev { get; private set; } = null!;
    public Config<bool> Rx65nTestIntep { get; private set; } = null!;
    public Config<bool> Rx65nUsbhost { get; private set; } = null!;
    public Config<bool> Rx65nDtc { get; private set; } = null!;
    public Config<bool> Rx65nDtcSequenceTransferMode { get; private set; } = null!;
    public Config<int> Rx65nDtcDisplacement { get; private set; } = null!;
    public Config<bool> Rx65nDtcShortAddressMode { get; private set; } = null!;
    public Config<bool> Rx65nDtcTransferDataReadSkip { get; private set; } = null!;

    internal Rx65nPeripheralSelectionsMenu3() : base("RX65N Peripheral Selections")
    {
        Rx65nSci2 = this.Config<bool>("RX65N_SCI2")
            .Prompt("SCI2");
        if (Symbols.Rx65nSci2.Value)
        {
            Symbols.Sci2Serialdriver.Value = true;
        }

        Rx65nSci8 = this.Config<bool>("RX65N_SCI8")
            .Prompt("SCI8");
        if (Symbols.Rx65nSci8.Value)
        {
            Symbols.Sci8Serialdriver.Value = true;
        }

        Rx65nSci9 = this.Config<bool>("RX65N_SCI9")
            .Prompt("SCI9")
            .Default(false);
        if (Symbols.Rx65nSci9.Value)
        {
            Symbols.Sci9Serialdriver.Value = true;
        }

        Rx65nSci10 = this.Config<bool>("RX65N_SCI10")
            .Prompt("SCI10")
            .Default(false);
        if (Symbols.Rx65nSci10.Value)
        {
            Symbols.Sci10Serialdriver.Value = true;
        }

        Rx65nSci11 = this.Config<bool>("RX65N_SCI11")
            .Prompt("SCI11")
            .Default(false);
        if (Symbols.Rx65nSci11.Value)
        {
            Symbols.Sci11Serialdriver.Value = true;
        }

        Rx65nSci12 = this.Config<bool>("RX65N_SCI12")
            .Prompt("SCI12")
            .Default(false);
        if (Symbols.Rx65nSci12.Value)
        {
            Symbols.Sci12Serialdriver.Value = true;
        }

        Rx65nIcu = this.Config<bool>("RX65N_ICU")
            .Prompt("ICU")
            .Default(true);

        Rx65nCmt0 = this.Config<bool>("RX65N_CMT0")
            .Prompt("CMT0")
            .Default(true);

        if (Symbols.BoardCrashdumpCustom.Value && Symbols.Rx65nSbram.Value && Symbols.Rx65nSaveCrashdump.Value)
        {
            Rx65nCmt1 = this.Config<bool>("RX65N_CMT1")
                .Prompt("CMT1")
                .Default(false);
        }

        Rx65nCmt2 = this.Config<bool>("RX65N_CMT2")
            .Prompt("CMT2")
            .Default(true);

        Rx65nCmt3 = this.Config<bool>("RX65N_CMT3")
            .Prompt("CMT3")
            .Default(true);

        Rx65nPerib = this.Config<bool>("RX65N_PERIB")
            .Prompt("PERIB")
            .Default(true);

        Rx65nIrqGroup = this.Config<bool>("RX65N_IRQ_GROUP")
            .Prompt("IRQ_GROUP")
            .Default(true);

        if (Symbols.BoardCrashdumpCustom.Value)
        {
            Rx65nSbram = this.Config<bool>("RX65N_SBRAM")
                .Prompt("SBRAM")
                .Default(false);
        }

        if (Symbols.Rx65nSbram.Value)
        {
            Rx65nSaveCrashdump = this.Config<bool>("RX65N_SAVE_CRASHDUMP")
                .Prompt("SBRAM Save Crashdump");
        }

        Rx65nEmac = this.Config<bool>("RX65N_EMAC")
            .Default(false)
            .Help("NOTE that write-through caching is automatically selected.  This is\nto work around issues with the RX and TX descriptors with are 8-bytes\nin size.  But the D-Cache cache line size is 32-bytes.  That means\nthat you cannot reload, clean or invalidate a descriptor without also\neffecting three neighboring descriptors.  Setting write through mode\neliminates the need for cleaning.  If only reloading and invalidating\nare done, then there is no problem.");
        if (Symbols.Rx65nEmac.Value)
        {
            Symbols.ArchHaveNetdevStatistics.Value = true;
        }

        Rx65nEmac0 = this.Config<bool>("RX65N_EMAC0")
            .Prompt("Ethernet MAC (GMAC)")
            .Default(false);
        if (Symbols.Rx65nEmac0.Value)
        {
            Symbols.Rx65nEmac.Value = true;
            Symbols.Netdevices.Value = true;
            Symbols.ArchHavePhy.Value = true;
        }

        Rx65nRtc = this.Config<bool>("RX65N_RTC")
            .Prompt("RTC")
            .Default(true);

        Rx65nCarry = this.Config<bool>("RX65N_CARRY")
            .Prompt("RTC")
            .Default(true);

        Rx65nRspi = this.Config<bool>("RX65N_RSPI")
            .Prompt("RSPI")
            .Default(false);
        if (Symbols.Rx65nRspi.Value)
        {
            Symbols.Spi.Value = true;
            Symbols.SpiDriver.Value = true;
        }

        if (Symbols.Rx65nRspi.Value)
        {
            Rx65nDataTransferMode = this.Config<bool>("RX65N_DATA_TRANSFER_MODE")
                .Prompt("Data transfer mode")
                .Default(true);

            if (Symbols.Rx65nDataTransferMode.Value)
            {
                Rx65nRspiSwDtMode = this.Config<bool>("RX65N_RSPI_SW_DT_MODE")
                    .Prompt("Software DT mode")
                    .Default(false);

                if (!Symbols.Rx65nRspiSwDtMode.Value)
                {
                    Rx65nRspiDtcDtMode = this.Config<bool>("RX65N_RSPI_DTC_DT_MODE")
                        .Prompt("DTC DT mode")
                        .Default(true);
                    if (Symbols.Rx65nRspiDtcDtMode.Value)
                    {
                        Symbols.Rx65nDtc.Value = true;
                    }
                }
            }

            Rx65nRspiHighspeed = this.Config<bool>("RX65N_RSPI_HIGHSPEED")
                .Prompt("Speed: 0:Normal,1:High")
                .Default(true);

            Rx65nRspiBitorder = this.Config<bool>("RX65N_RSPI_BITORDER")
                .Prompt("Bit order: 0:MSBF,1:LSBF")
                .Default(true);

            Rx65nRspiBufSize = this.Config<int>("RX65N_RSPI_BUF_SIZE")
                .Prompt("RSPI buffer size(1-4)")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"));

            Rx65nRspiSpckdDelay = this.Config<int>("RX65N_RSPI_SPCKD_DELAY")
                .Prompt("RSPI clock delay")
                .Default(2)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"));

            Rx65nRspiSslndDelay = this.Config<int>("RX65N_RSPI_SSLND_DELAY")
                .Prompt("RSPI SSL negation delay")
                .Default(2)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"));

            Rx65nRspiSpndDelay = this.Config<int>("RX65N_RSPI_SPND_DELAY")
                .Prompt("RSPI next access delay")
                .Default(2)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"));

            Rx65nRspi0 = this.Config<bool>("RX65N_RSPI0")
                .Prompt("RSPI0")
                .Default(true);

            Rx65nRspi1 = this.Config<bool>("RX65N_RSPI1")
                .Prompt("RSPI1")
                .Default(false);

            Rx65nRspi2 = this.Config<bool>("RX65N_RSPI2")
                .Prompt("RSPI2")
                .Default(false);
        }

        if (Symbols.I2c.Value && Symbols.I2cDriver.Value)
        {
            Rx65nRiic0 = this.Config<bool>("RX65N_RIIC0")
                .Prompt("RIIC0")
                .Default(false);
        }

        if (Symbols.Rx65nRiic0.Value)
        {
            Rx65nRiic0Bitrate = this.Config<int>("RX65N_RIIC0_BITRATE")
                .Prompt("RIIC0 Bus Bit Rate")
                .Default(400000);

            Rx65nRiic0Nf = this.Config<bool>("RX65N_RIIC0_NF")
                .Prompt("Enable Noise Filter for RIIC0")
                .Default(true);

            if (Symbols.Rx65nRiic0Nf.Value)
            {
                Rx65nRiic0NfStage = this.Config<int>("RX65N_RIIC0_NF_STAGE")
                    .Prompt("RIIC0 Noise Filter Stages")
                    .Default(2);
            }

            Rx65nRiic0SdaDelay = this.Config<bool>("RX65N_RIIC0_SDA_DELAY")
                .Prompt("Enable SDA Output Delay")
                .Default(false);

            if (Symbols.Rx65nRiic0SdaDelay.Value)
            {
                Rx65nRiic0DelayCnt = this.Config<int>("RX65N_RIIC0_DELAY_CNT")
                    .Prompt("Number of Cycles Delay")
                    .Default(1);
            }

            Rx65nRiic0RcvContinuous = this.Config<bool>("RX65N_RIIC0_RCV_CONTINUOUS")
                .Prompt("RIIC0 receive continuously")
                .Default(false);

            if (!Symbols.Rx65nRiic0RcvContinuous.Value)
            {
                Rx65nRiic0RcvInByteUnits = this.Config<bool>("RX65N_RIIC0_RCV_IN_BYTE_UNITS")
                    .Prompt("RIIC0 receive in byte units")
                    .Default(true);
            }
        }

        if (Symbols.I2c.Value && Symbols.I2cDriver.Value)
        {
            Rx65nRiic1 = this.Config<bool>("RX65N_RIIC1")
                .Prompt("RIIC1")
                .Default(false);
        }

        if (Symbols.Rx65nRiic1.Value)
        {
            Rx65nRiic1Bitrate = this.Config<int>("RX65N_RIIC1_BITRATE")
                .Prompt("RIIC1 Bus Bit Rate")
                .Default(400000);

            Rx65nRiic1Nf = this.Config<bool>("RX65N_RIIC1_NF")
                .Prompt("Enable Noise Filter")
                .Default(true);

            if (Symbols.Rx65nRiic1Nf.Value)
            {
                Rx65nRiic1NfStage = this.Config<int>("RX65N_RIIC1_NF_STAGE")
                    .Prompt("RIIC1 Noise Filter Stages")
                    .Default(2);
            }

            Rx65nRiic1SdaDelay = this.Config<bool>("RX65N_RIIC1_SDA_DELAY")
                .Prompt("Enable SDA Output Delay")
                .Default(false);

            if (Symbols.Rx65nRiic1SdaDelay.Value)
            {
                Rx65nRiic1DelayCnt = this.Config<int>("RX65N_RIIC1_DELAY_CNT")
                    .Prompt("Number of Cycles Delay")
                    .Default(1);
            }

            Rx65nRiic1RcvContinuous = this.Config<bool>("RX65N_RIIC1_RCV_CONTINUOUS")
                .Prompt("RIIC1 receive continuously")
                .Default(false);

            if (!Symbols.Rx65nRiic1RcvContinuous.Value)
            {
                Rx65nRiic1RcvInByteUnits = this.Config<bool>("RX65N_RIIC1_RCV_IN_BYTE_UNITS")
                    .Prompt("RIIC1 receive in byte units")
                    .Default(true);
            }
        }

        if (Symbols.I2c.Value && Symbols.I2cDriver.Value)
        {
            Rx65nRiic2 = this.Config<bool>("RX65N_RIIC2")
                .Prompt("RIIC2")
                .Default(false);
        }

        if (Symbols.Rx65nRiic2.Value)
        {
            Rx65nRiic2Bitrate = this.Config<int>("RX65N_RIIC2_BITRATE")
                .Prompt("RIIC2 Bus Bit Rate")
                .Default(400000);

            Rx65nRiic2Nf = this.Config<bool>("RX65N_RIIC2_NF")
                .Prompt("Enable Noise Filter")
                .Default(true);

            if (Symbols.Rx65nRiic2Nf.Value)
            {
                Rx65nRiic2NfStage = this.Config<int>("RX65N_RIIC2_NF_STAGE")
                    .Prompt("RIIC2 Noise Filter Stages")
                    .Default(2);
            }

            Rx65nRiic2SdaDelay = this.Config<bool>("RX65N_RIIC2_SDA_DELAY")
                .Prompt("Enable SDA Output Delay for RIIC2")
                .Default(false);

            if (Symbols.Rx65nRiic2SdaDelay.Value)
            {
                Rx65nRiic2DelayCnt = this.Config<int>("RX65N_RIIC2_DELAY_CNT")
                    .Prompt("Number of Cycles Delay")
                    .Default(1);
            }

            Rx65nRiic2RcvContinuous = this.Config<bool>("RX65N_RIIC2_RCV_CONTINUOUS")
                .Prompt("RIIC2 receive continuously")
                .Default(false);

            if (!Symbols.Rx65nRiic2RcvContinuous.Value)
            {
                Rx65nRiic2RcvInByteUnits = this.Config<bool>("RX65N_RIIC2_RCV_IN_BYTE_UNITS")
                    .Prompt("RIIC2 receive in byte units")
                    .Default(true);
            }
        }

        if (Symbols.Usbdev.Value)
        {
            Rx65nUsbdev = this.Config<bool>("RX65N_USBDEV")
                .Prompt("USB0 Device")
                .Default(false);
        }

        if (Symbols.Rx65nUsbdev.Value)
        {
            if (Symbols.SerialIflowcontrol.Value && Symbols.CdcacmIflowcontrol.Value)
            {
                Rx65nTestIntep = this.Config<bool>("RX65N_TEST_INTEP")
                    .Prompt("Testing RX65N Interrupt endpoint")
                    .Default(false);
            }
        }

        Rx65nUsbhost = this.Config<bool>("RX65N_USBHOST")
            .Prompt("USB host");
        if (Symbols.Rx65nUsbhost.Value)
        {
            Symbols.Usbhost.Value = true;
            Symbols.UsbhostHaveAsynch.Value = true;
        }

        Rx65nDtc = this.Config<bool>("RX65N_DTC")
            .Prompt("DTC")
            .Default(false);

        if (Symbols.Rx65nDtc.Value)
        {
            if (!Symbols.Rx65nDtcShortAddressMode.Value)
            {
                Rx65nDtcSequenceTransferMode = this.Config<bool>("RX65N_DTC_SEQUENCE_TRANSFER_MODE")
                    .Prompt("Sequence transfer mode")
                    .Default(false);
            }

            if (!Symbols.Rx65nDtcShortAddressMode.Value)
            {
                Rx65nDtcDisplacement = this.Config<int>("RX65N_DTC_DISPLACEMENT")
                    .Prompt("Displacement value")
                    .Default(0);
            }

            Rx65nDtcShortAddressMode = this.Config<bool>("RX65N_DTC_SHORT_ADDRESS_MODE")
                .Prompt("Short address mode")
                .Default(false);

            Rx65nDtcTransferDataReadSkip = this.Config<bool>("RX65N_DTC_TRANSFER_DATA_READ_SKIP")
                .Prompt("Transfer data read skip")
                .Default(true);
        }
    }
}

internal sealed class Rx65nPeripheralSelectionsMenu4 : Menu
{
    public Config<bool> Rx65nSci0 { get; private set; } = null!;
    public Config<bool> Rx65nSci1 { get; private set; } = null!;
    public Config<bool> Rx65nSci2 { get; private set; } = null!;
    public Config<bool> Rx65nSci3 { get; private set; } = null!;
    public Config<bool> Rx65nSci4 { get; private set; } = null!;
    public Config<bool> Rx65nSci5 { get; private set; } = null!;
    public Config<bool> Rx65nSci6 { get; private set; } = null!;
    public Config<bool> Rx65nSci7 { get; private set; } = null!;
    public Config<bool> Rx65nSci8 { get; private set; } = null!;
    public Config<bool> Rx65nSci9 { get; private set; } = null!;
    public Config<bool> Rx65nSci10 { get; private set; } = null!;
    public Config<bool> Rx65nSci11 { get; private set; } = null!;
    public Config<bool> Rx65nSci12 { get; private set; } = null!;
    public Config<bool> Rx65nIcu { get; private set; } = null!;
    public Config<bool> Rx65nCmt0 { get; private set; } = null!;
    public Config<bool> Rx65nCmt1 { get; private set; } = null!;
    public Config<bool> Rx65nCmt2 { get; private set; } = null!;
    public Config<bool> Rx65nCmt3 { get; private set; } = null!;
    public Config<bool> Rx65nPerib { get; private set; } = null!;
    public Config<bool> Rx65nIrqGroup { get; private set; } = null!;
    public Config<bool> Rx65nSbram { get; private set; } = null!;
    public Config<bool> Rx65nSaveCrashdump { get; private set; } = null!;
    public Config<bool> Rx65nEmac { get; private set; } = null!;
    public Config<bool> Rx65nEmac0 { get; private set; } = null!;
    public Config<bool> Rx65nRspi { get; private set; } = null!;
    public Config<bool> Rx65nDataTransferMode { get; private set; } = null!;
    public Config<bool> Rx65nRspiSwDtMode { get; private set; } = null!;
    public Config<bool> Rx65nRspiDtcDtMode { get; private set; } = null!;
    public Config<bool> Rx65nRspiHighspeed { get; private set; } = null!;
    public Config<bool> Rx65nRspiBitorder { get; private set; } = null!;
    public Config<int> Rx65nRspiBufSize { get; private set; } = null!;
    public Config<int> Rx65nRspiSpckdDelay { get; private set; } = null!;
    public Config<int> Rx65nRspiSslndDelay { get; private set; } = null!;
    public Config<int> Rx65nRspiSpndDelay { get; private set; } = null!;
    public Config<bool> Rx65nRspi0 { get; private set; } = null!;
    public Config<bool> Rx65nRspi1 { get; private set; } = null!;
    public Config<bool> Rx65nRspi2 { get; private set; } = null!;
    public Config<bool> Rx65nRiic0 { get; private set; } = null!;
    public Config<int> Rx65nRiic0Bitrate { get; private set; } = null!;
    public Config<bool> Rx65nRiic0Nf { get; private set; } = null!;
    public Config<int> Rx65nRiic0NfStage { get; private set; } = null!;
    public Config<bool> Rx65nRiic0SdaDelay { get; private set; } = null!;
    public Config<int> Rx65nRiic0DelayCnt { get; private set; } = null!;
    public Config<bool> Rx65nRiic0RcvContinuous { get; private set; } = null!;
    public Config<bool> Rx65nRiic0RcvInByteUnits { get; private set; } = null!;
    public Config<bool> Rx65nRiic1 { get; private set; } = null!;
    public Config<int> Rx65nRiic1Bitrate { get; private set; } = null!;
    public Config<bool> Rx65nRiic1Nf { get; private set; } = null!;
    public Config<int> Rx65nRiic1NfStage { get; private set; } = null!;
    public Config<bool> Rx65nRiic1SdaDelay { get; private set; } = null!;
    public Config<int> Rx65nRiic1DelayCnt { get; private set; } = null!;
    public Config<bool> Rx65nRiic1RcvContinuous { get; private set; } = null!;
    public Config<bool> Rx65nRiic1RcvInByteUnits { get; private set; } = null!;
    public Config<bool> Rx65nRiic2 { get; private set; } = null!;
    public Config<int> Rx65nRiic2Bitrate { get; private set; } = null!;
    public Config<bool> Rx65nRiic2Nf { get; private set; } = null!;
    public Config<int> Rx65nRiic2NfStage { get; private set; } = null!;
    public Config<bool> Rx65nRiic2SdaDelay { get; private set; } = null!;
    public Config<int> Rx65nRiic2DelayCnt { get; private set; } = null!;
    public Config<bool> Rx65nRiic2RcvContinuous { get; private set; } = null!;
    public Config<bool> Rx65nRiic2RcvInByteUnits { get; private set; } = null!;
    public Config<bool> Rx65nUsbdev { get; private set; } = null!;
    public Config<bool> Rx65nTestIntep { get; private set; } = null!;
    public Config<bool> Rx65nUsbhost { get; private set; } = null!;
    public Config<bool> Rx65nDtc { get; private set; } = null!;
    public Config<bool> Rx65nDtcSequenceTransferMode { get; private set; } = null!;
    public Config<int> Rx65nDtcDisplacement { get; private set; } = null!;
    public Config<bool> Rx65nDtcShortAddressMode { get; private set; } = null!;
    public Config<bool> Rx65nDtcTransferDataReadSkip { get; private set; } = null!;

    internal Rx65nPeripheralSelectionsMenu4() : base("RX65N Peripheral Selections")
    {
        Rx65nSci0 = this.Config<bool>("RX65N_SCI0")
            .Prompt("SCI0")
            .Default(false);
        if (Symbols.Rx65nSci0.Value)
        {
            Symbols.Sci0Serialdriver.Value = true;
        }

        Rx65nSci1 = this.Config<bool>("RX65N_SCI1")
            .Prompt("SCI1")
            .Default(true);
        if (Symbols.Rx65nSci1.Value)
        {
            Symbols.Sci1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Rx65nSci2 = this.Config<bool>("RX65N_SCI2")
            .Prompt("SCI2")
            .Default(true);
        if (Symbols.Rx65nSci2.Value)
        {
            Symbols.Sci2Serialdriver.Value = true;
        }

        Rx65nSci3 = this.Config<bool>("RX65N_SCI3")
            .Prompt("SCI3")
            .Default(false);
        if (Symbols.Rx65nSci3.Value)
        {
            Symbols.Sci3Serialdriver.Value = true;
        }

        Rx65nSci4 = this.Config<bool>("RX65N_SCI4")
            .Prompt("SCI4")
            .Default(false);
        if (Symbols.Rx65nSci4.Value)
        {
            Symbols.Sci4Serialdriver.Value = true;
        }

        Rx65nSci5 = this.Config<bool>("RX65N_SCI5")
            .Prompt("SCI5")
            .Default(true);
        if (Symbols.Rx65nSci5.Value)
        {
            Symbols.Sci5Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Rx65nSci6 = this.Config<bool>("RX65N_SCI6")
            .Prompt("SCI6")
            .Default(true);
        if (Symbols.Rx65nSci6.Value)
        {
            Symbols.Sci6Serialdriver.Value = true;
        }

        Rx65nSci7 = this.Config<bool>("RX65N_SCI7")
            .Prompt("SCI7")
            .Default(false);
        if (Symbols.Rx65nSci7.Value)
        {
            Symbols.Sci7Serialdriver.Value = true;
        }

        Rx65nSci8 = this.Config<bool>("RX65N_SCI8")
            .Prompt("SCI8")
            .Default(true);
        if (Symbols.Rx65nSci8.Value)
        {
            Symbols.Sci8Serialdriver.Value = true;
        }

        Rx65nSci9 = this.Config<bool>("RX65N_SCI9")
            .Prompt("SCI9")
            .Default(false);
        if (Symbols.Rx65nSci9.Value)
        {
            Symbols.Sci9Serialdriver.Value = true;
        }

        Rx65nSci10 = this.Config<bool>("RX65N_SCI10")
            .Prompt("SCI10")
            .Default(false);
        if (Symbols.Rx65nSci10.Value)
        {
            Symbols.Sci10Serialdriver.Value = true;
        }

        Rx65nSci11 = this.Config<bool>("RX65N_SCI11")
            .Prompt("SCI11")
            .Default(false);
        if (Symbols.Rx65nSci11.Value)
        {
            Symbols.Sci11Serialdriver.Value = true;
        }

        Rx65nSci12 = this.Config<bool>("RX65N_SCI12")
            .Prompt("SCI12")
            .Default(false);
        if (Symbols.Rx65nSci12.Value)
        {
            Symbols.Sci12Serialdriver.Value = true;
        }

        Rx65nIcu = this.Config<bool>("RX65N_ICU")
            .Prompt("ICU")
            .Default(true);

        Rx65nCmt0 = this.Config<bool>("RX65N_CMT0")
            .Prompt("CMT0")
            .Default(true);

        if (Symbols.BoardCrashdumpCustom.Value && Symbols.Rx65nSbram.Value && Symbols.Rx65nSaveCrashdump.Value)
        {
            Rx65nCmt1 = this.Config<bool>("RX65N_CMT1")
                .Prompt("CMT1")
                .Default(false);
        }

        Rx65nCmt2 = this.Config<bool>("RX65N_CMT2")
            .Prompt("CMT2")
            .Default(true);

        Rx65nCmt3 = this.Config<bool>("RX65N_CMT3")
            .Prompt("CMT3")
            .Default(true);

        Rx65nPerib = this.Config<bool>("RX65N_PERIB")
            .Prompt("PERIB")
            .Default(true);

        Rx65nIrqGroup = this.Config<bool>("RX65N_IRQ_GROUP")
            .Prompt("IRQ_GROUP")
            .Default(true);

        if (Symbols.BoardCrashdumpCustom.Value)
        {
            Rx65nSbram = this.Config<bool>("RX65N_SBRAM")
                .Prompt("SBRAM")
                .Default(false);
        }

        if (Symbols.Rx65nSbram.Value)
        {
            Rx65nSaveCrashdump = this.Config<bool>("RX65N_SAVE_CRASHDUMP")
                .Prompt("SBRAM Save Crashdump");
        }

        Rx65nEmac = this.Config<bool>("RX65N_EMAC")
            .Default(false)
            .Help("NOTE that write-through caching is automatically selected.  This is\nto work around issues with the RX and TX descriptors with are 8-bytes\nin size.  But the D-Cache cache line size is 32-bytes.  That means\nthat you cannot reload, clean or invalidate a descriptor without also\neffecting three neighboring descriptors.  Setting write through mode\neliminates the need for cleaning.  If only reloading and invalidating\nare done, then there is no problem.");
        if (Symbols.Rx65nEmac.Value)
        {
            Symbols.ArchHaveNetdevStatistics.Value = true;
        }

        Rx65nEmac0 = this.Config<bool>("RX65N_EMAC0")
            .Prompt("Ethernet MAC (GMAC)")
            .Default(false);
        if (Symbols.Rx65nEmac0.Value)
        {
            Symbols.Rx65nEmac.Value = true;
            Symbols.Netdevices.Value = true;
            Symbols.ArchHavePhy.Value = true;
        }

        Rx65nRspi = this.Config<bool>("RX65N_RSPI")
            .Prompt("RSPI")
            .Default(false);
        if (Symbols.Rx65nRspi.Value)
        {
            Symbols.Spi.Value = true;
            Symbols.SpiDriver.Value = true;
        }

        if (Symbols.Rx65nRspi.Value)
        {
            Rx65nDataTransferMode = this.Config<bool>("RX65N_DATA_TRANSFER_MODE")
                .Prompt("Data transfer mode")
                .Default(true);

            if (Symbols.Rx65nDataTransferMode.Value)
            {
                Rx65nRspiSwDtMode = this.Config<bool>("RX65N_RSPI_SW_DT_MODE")
                    .Prompt("Software DT mode")
                    .Default(false);

                if (!Symbols.Rx65nRspiSwDtMode.Value)
                {
                    Rx65nRspiDtcDtMode = this.Config<bool>("RX65N_RSPI_DTC_DT_MODE")
                        .Prompt("DTC DT mode")
                        .Default(true);
                    if (Symbols.Rx65nRspiDtcDtMode.Value)
                    {
                        Symbols.Rx65nDtc.Value = true;
                    }
                }
            }

            Rx65nRspiHighspeed = this.Config<bool>("RX65N_RSPI_HIGHSPEED")
                .Prompt("Speed: 0:Normal,1:High")
                .Default(true);

            Rx65nRspiBitorder = this.Config<bool>("RX65N_RSPI_BITORDER")
                .Prompt("Bit order: 0:MSBF,1:LSBF")
                .Default(true);

            Rx65nRspiBufSize = this.Config<int>("RX65N_RSPI_BUF_SIZE")
                .Prompt("RSPI buffer size(1-4)")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"));

            Rx65nRspiSpckdDelay = this.Config<int>("RX65N_RSPI_SPCKD_DELAY")
                .Prompt("RSPI clock delay")
                .Default(2)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"));

            Rx65nRspiSslndDelay = this.Config<int>("RX65N_RSPI_SSLND_DELAY")
                .Prompt("RSPI SSL negation delay")
                .Default(2)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"));

            Rx65nRspiSpndDelay = this.Config<int>("RX65N_RSPI_SPND_DELAY")
                .Prompt("RSPI next access delay")
                .Default(2)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"));

            Rx65nRspi0 = this.Config<bool>("RX65N_RSPI0")
                .Prompt("RSPI0")
                .Default(true);

            Rx65nRspi1 = this.Config<bool>("RX65N_RSPI1")
                .Prompt("RSPI1")
                .Default(false);

            Rx65nRspi2 = this.Config<bool>("RX65N_RSPI2")
                .Prompt("RSPI2")
                .Default(false);
        }

        if (Symbols.I2c.Value && Symbols.I2cDriver.Value)
        {
            Rx65nRiic0 = this.Config<bool>("RX65N_RIIC0")
                .Prompt("RIIC0")
                .Default(false);
        }

        if (Symbols.Rx65nRiic0.Value)
        {
            Rx65nRiic0Bitrate = this.Config<int>("RX65N_RIIC0_BITRATE")
                .Prompt("RIIC0 Bus Bit Rate")
                .Default(400000);

            Rx65nRiic0Nf = this.Config<bool>("RX65N_RIIC0_NF")
                .Prompt("Enable Noise Filter for RIIC0")
                .Default(true);

            if (Symbols.Rx65nRiic0Nf.Value)
            {
                Rx65nRiic0NfStage = this.Config<int>("RX65N_RIIC0_NF_STAGE")
                    .Prompt("RIIC0 Noise Filter Stages")
                    .Default(2);
            }

            Rx65nRiic0SdaDelay = this.Config<bool>("RX65N_RIIC0_SDA_DELAY")
                .Prompt("Enable SDA Output Delay")
                .Default(false);

            if (Symbols.Rx65nRiic0SdaDelay.Value)
            {
                Rx65nRiic0DelayCnt = this.Config<int>("RX65N_RIIC0_DELAY_CNT")
                    .Prompt("Number of Cycles Delay")
                    .Default(1);
            }

            Rx65nRiic0RcvContinuous = this.Config<bool>("RX65N_RIIC0_RCV_CONTINUOUS")
                .Prompt("RIIC0 receive continuously")
                .Default(false);

            if (!Symbols.Rx65nRiic0RcvContinuous.Value)
            {
                Rx65nRiic0RcvInByteUnits = this.Config<bool>("RX65N_RIIC0_RCV_IN_BYTE_UNITS")
                    .Prompt("RIIC0 receive in byte units")
                    .Default(true);
            }
        }

        if (Symbols.I2c.Value && Symbols.I2cDriver.Value)
        {
            Rx65nRiic1 = this.Config<bool>("RX65N_RIIC1")
                .Prompt("RIIC1")
                .Default(false);
        }

        if (Symbols.Rx65nRiic1.Value)
        {
            Rx65nRiic1Bitrate = this.Config<int>("RX65N_RIIC1_BITRATE")
                .Prompt("RIIC1 Bus Bit Rate")
                .Default(400000);

            Rx65nRiic1Nf = this.Config<bool>("RX65N_RIIC1_NF")
                .Prompt("Enable Noise Filter for RIIC1")
                .Default(true);

            if (Symbols.Rx65nRiic1Nf.Value)
            {
                Rx65nRiic1NfStage = this.Config<int>("RX65N_RIIC1_NF_STAGE")
                    .Prompt("RIIC1 Noise Filter Stages")
                    .Default(2);
            }

            Rx65nRiic1SdaDelay = this.Config<bool>("RX65N_RIIC1_SDA_DELAY")
                .Prompt("Enable SDA Output Delay")
                .Default(false);

            if (Symbols.Rx65nRiic1SdaDelay.Value)
            {
                Rx65nRiic1DelayCnt = this.Config<int>("RX65N_RIIC1_DELAY_CNT")
                    .Prompt("Number of Cycles Delay")
                    .Default(1);
            }

            Rx65nRiic1RcvContinuous = this.Config<bool>("RX65N_RIIC1_RCV_CONTINUOUS")
                .Prompt("RIIC1 receive continuously")
                .Default(false);

            if (!Symbols.Rx65nRiic1RcvContinuous.Value)
            {
                Rx65nRiic1RcvInByteUnits = this.Config<bool>("RX65N_RIIC1_RCV_IN_BYTE_UNITS")
                    .Prompt("RIIC1 receive in byte units")
                    .Default(true);
            }
        }

        if (Symbols.I2c.Value && Symbols.I2cDriver.Value)
        {
            Rx65nRiic2 = this.Config<bool>("RX65N_RIIC2")
                .Prompt("RIIC2")
                .Default(false);
        }

        if (Symbols.Rx65nRiic2.Value)
        {
            Rx65nRiic2Bitrate = this.Config<int>("RX65N_RIIC2_BITRATE")
                .Prompt("RIIC2 Bus Bit Rate")
                .Default(400000);

            Rx65nRiic2Nf = this.Config<bool>("RX65N_RIIC2_NF")
                .Prompt("Enable Noise Filter for RIIC2")
                .Default(true);

            if (Symbols.Rx65nRiic2Nf.Value)
            {
                Rx65nRiic2NfStage = this.Config<int>("RX65N_RIIC2_NF_STAGE")
                    .Prompt("RIIC2 Noise Filter Stages")
                    .Default(2);
            }

            Rx65nRiic2SdaDelay = this.Config<bool>("RX65N_RIIC2_SDA_DELAY")
                .Prompt("Enable SDA Output Delay")
                .Default(false);

            if (Symbols.Rx65nRiic2SdaDelay.Value)
            {
                Rx65nRiic2DelayCnt = this.Config<int>("RX65N_RIIC2_DELAY_CNT")
                    .Prompt("Number of Cycles Delay")
                    .Default(1);
            }

            Rx65nRiic2RcvContinuous = this.Config<bool>("RX65N_RIIC2_RCV_CONTINUOUS")
                .Prompt("RIIC2 receive continuously")
                .Default(false);

            if (!Symbols.Rx65nRiic2RcvContinuous.Value)
            {
                Rx65nRiic2RcvInByteUnits = this.Config<bool>("RX65N_RIIC2_RCV_IN_BYTE_UNITS")
                    .Prompt("RIIC2 receive in byte units")
                    .Default(true);
            }
        }

        if (Symbols.Usbdev.Value)
        {
            Rx65nUsbdev = this.Config<bool>("RX65N_USBDEV")
                .Prompt("USB0 Device")
                .Default(false);
        }

        if (Symbols.Rx65nUsbdev.Value)
        {
            if (Symbols.SerialIflowcontrol.Value && Symbols.CdcacmIflowcontrol.Value)
            {
                Rx65nTestIntep = this.Config<bool>("RX65N_TEST_INTEP")
                    .Prompt("Testing RX65N Interrupt endpoint")
                    .Default(false);
            }
        }

        Rx65nUsbhost = this.Config<bool>("RX65N_USBHOST")
            .Prompt("USB host");
        if (Symbols.Rx65nUsbhost.Value)
        {
            Symbols.Usbhost.Value = true;
            Symbols.UsbhostHaveAsynch.Value = true;
        }

        Rx65nDtc = this.Config<bool>("RX65N_DTC")
            .Prompt("DTC")
            .Default(false);

        if (Symbols.Rx65nDtc.Value)
        {
            if (!Symbols.Rx65nDtcShortAddressMode.Value)
            {
                Rx65nDtcSequenceTransferMode = this.Config<bool>("RX65N_DTC_SEQUENCE_TRANSFER_MODE")
                    .Prompt("Sequence transfer mode")
                    .Default(false);
            }

            if (!Symbols.Rx65nDtcShortAddressMode.Value)
            {
                Rx65nDtcDisplacement = this.Config<int>("RX65N_DTC_DISPLACEMENT")
                    .Prompt("Displacement value")
                    .Default(0);
            }

            Rx65nDtcShortAddressMode = this.Config<bool>("RX65N_DTC_SHORT_ADDRESS_MODE")
                .Prompt("Short address mode")
                .Default(false);

            Rx65nDtcTransferDataReadSkip = this.Config<bool>("RX65N_DTC_TRANSFER_DATA_READ_SKIP")
                .Prompt("Transfer data read skip")
                .Default(true);
        }
    }
}

internal sealed class Rx65nEmacDeviceDriverOptionsMenu : Menu
{
    public enum PhyInterface { Mii, Rmii }
    public Config<int> Rx65nEmac0Nrxbuffers { get; private set; } = null!;
    public Config<int> Rx65nEmac0Ntxbuffers { get; private set; } = null!;
    public Config<int> Rx65nEmac0Phyaddr { get; private set; } = null!;
    public Config<bool> Rx65nEmac0Phyinit { get; private set; } = null!;
    public Choice<PhyInterface> SelectedPhyInterface { get; private set; } = null!;
    public Config<bool> Rx65nEmac0Clause45 { get; private set; } = null!;
    public Config<bool> Rx65nEmac0Autoneg { get; private set; } = null!;
    public Config<bool> Rx65nEmac0Ethfd { get; private set; } = null!;
    public Config<bool> Rx65nEmac0Eth100mbps { get; private set; } = null!;
    public Config<int> Rx65nEmac0Physr { get; private set; } = null!;
    public Config<bool> Rx65nEmac0PhysrAltconfig { get; private set; } = null!;
    public Config<Hex> Rx65nEmac0PhysrAltmode { get; private set; } = null!;
    public Config<Hex> Rx65nEmac0Physr10hd { get; private set; } = null!;
    public Config<Hex> Rx65nEmac0Physr100hd { get; private set; } = null!;
    public Config<Hex> Rx65nEmac0Physr10fd { get; private set; } = null!;
    public Config<Hex> Rx65nEmac0Physr100fd { get; private set; } = null!;
    public Config<Hex> Rx65nEmac0PhysrSpeed { get; private set; } = null!;
    public Config<Hex> Rx65nEmac0Physr100mbps { get; private set; } = null!;
    public Config<Hex> Rx65nEmac0PhysrMode { get; private set; } = null!;
    public Config<Hex> Rx65nEmac0PhysrFullduplex { get; private set; } = null!;
    public Config<bool> Rx65nEmac0Iseth0 { get; private set; } = null!;
    public Config<bool> Rx65nEmacPreallocate { get; private set; } = null!;
    public Config<bool> Rx65nEmacNbc { get; private set; } = null!;
    public Config<bool> Rx65nEmacDebug { get; private set; } = null!;
    public Config<bool> Rx65nEmacRegdebug { get; private set; } = null!;
    public Config<bool> Rx65nRtc { get; private set; } = null!;
    public Config<bool> Rx65nCarry { get; private set; } = null!;

    internal Rx65nEmacDeviceDriverOptionsMenu() : base("EMAC device driver options")
    {
        Rx65nEmac0Nrxbuffers = this.Config<int>("RX65N_EMAC0_NRXBUFFERS")
            .Prompt("Number of RX buffers")
            .Default(16)
            .Help("EMAC buffer memory is segmented into 128 byte units (not\nconfigurable).  This setting provides the number of such 128 byte\nunits used for reception.  This is also equal to the number of RX\ndescriptors that will be allocated  The selected value must be an\neven power of 2.\n\nNOTE that the default of 16 correspond to a total of only 2Kb of\nRX buffering.  That can easily exceeded on a busy network or with\nlarge packet MTUs.  You will know if this happens because you will\nsee the \"Buffer Not Available (BNA)\" receive error.");

        Rx65nEmac0Ntxbuffers = this.Config<int>("RX65N_EMAC0_NTXBUFFERS")
            .Prompt("Number of TX buffers")
            .Default(8)
            .Help("EMAC buffer memory is segmented into full Ethernet packets (size\nCONFIG_NET_BUFSIZE bytes).  This setting provides the number of such\npackets that can be in flight.  This is also equal to the number of TX\ndescriptors that will be allocated.");

        Rx65nEmac0Phyaddr = this.Config<int>("RX65N_EMAC0_PHYADDR")
            .Prompt("PHY address")
            .Default(1)
            .Help("The 5-bit address of the PHY on the board.  Default: 1");

        Rx65nEmac0Phyinit = this.Config<bool>("RX65N_EMAC0_PHYINIT")
            .Prompt("Board-specific PHY Initialization")
            .Default(false)
            .Help("Some boards require specialized initialization of the PHY before it can be used.\nThis may include such things as configuring GPIOs, resetting the PHY, etc.  If\nRX65N_EMAC0_PHYINIT is defined in the configuration then the board specific logic must\nprovide sam_phyinitialize();  The RX65N EMAC driver will call this function\none time before it first uses the PHY.");

        SelectedPhyInterface = this.Choice<PhyInterface>(choice =>
        {
            choice.Prompt("PHY interface");
            choice.Default(PhyInterface.Mii);

            choice.Option(PhyInterface.Mii, "RX65N_EMAC0_MII", "MII")
                .Help("Support Ethernet MII interface (vs RMII).");

            if (!Symbols.ArchChipSam4e.Value)
            {
                choice.Option(PhyInterface.Rmii, "RX65N_EMAC0_RMII", "RMII")
                    .Help("Support Ethernet RMII interface (vs MII).");
            }
        });

        if (SelectedPhyInterface.Is(PhyInterface.Mii))
        {
            Rx65nEmac0Clause45 = this.Config<bool>("RX65N_EMAC0_CLAUSE45")
                .Prompt("Clause 45 MII")
                .Help("MDIO was originally defined in Clause 22 of IEEE RFC802.3. In the\noriginal specification, a single MDIO interface is able to access up\nto 32 registers in 32 different PHY devices.  To meet the needs the\nexpanding needs of 10-Gigabit Ethernet devices, Clause 45 of the\n802.3ae specification provided the following additions to MDIO:\n\n- Ability to access 65,536 registers in 32 different devices on\n  32 different ports\n- Additional OP-code and ST-code for Indirect Address register\n  access for 10 Gigabit Ethernet\n- End-to-end fault signaling\n- Multiple loopback points\n- Low voltage electrical specification\n\nBy default, Clause 22 PHYs will be supported unless this option is\nselected.");
        }

        Rx65nEmac0Autoneg = this.Config<bool>("RX65N_EMAC0_AUTONEG")
            .Prompt("Use autonegotiation")
            .Default(true)
            .Help("Use PHY autonegotiation to determine speed and mode");

        if (!Rx65nEmac0Autoneg.Value)
        {
            Rx65nEmac0Ethfd = this.Config<bool>("RX65N_EMAC0_ETHFD")
                .Prompt("Full duplex")
                .Default(false)
                .Help("If RX65N_EMAC0_AUTONEG is not defined, then this may be defined to select full duplex\nmode. Default: half-duplex");
        }

        if (!Rx65nEmac0Autoneg.Value)
        {
            Rx65nEmac0Eth100mbps = this.Config<bool>("RX65N_EMAC0_ETH100MBPS")
                .Prompt("100 Mbps")
                .Default(false)
                .Help("If RX65N_EMAC0_AUTONEG is not defined, then this may be defined to select 100 MBps\nspeed.  Default: 10 Mbps");
        }

        if (Rx65nEmac0Autoneg.Value)
        {
            Rx65nEmac0Physr = this.Config<int>("RX65N_EMAC0_PHYSR")
                .Prompt("PHY Status Register Address (decimal)")
                .Help("This must be provided if RX65N_EMAC0_AUTONEG is defined.  The PHY status register\naddress may diff from PHY to PHY.  This configuration sets the address of\nthe PHY status register.");
        }

        if (Rx65nEmac0Autoneg.Value)
        {
            Rx65nEmac0PhysrAltconfig = this.Config<bool>("RX65N_EMAC0_PHYSR_ALTCONFIG")
                .Prompt("PHY Status Alternate Bit Layout")
                .Default(false)
                .Help("Different PHYs present speed and mode information in different ways.  Some\nwill present separate information for speed and mode (this is the default).\nThose PHYs, for example, may provide a 10/100 Mbps indication and a separate\nfull/half duplex indication. This options selects an alternative representation\nwhere speed and mode information are combined.  This might mean, for example,\nseparate bits for 10HD, 100HD, 10FD and 100FD.");
        }

        if (Rx65nEmac0Autoneg.Value)
        {
            if (Rx65nEmac0PhysrAltconfig.Value)
            {
                Rx65nEmac0PhysrAltmode = this.Config<Hex>("RX65N_EMAC0_PHYSR_ALTMODE")
                    .Prompt("PHY Mode Mask")
                    .Help("This must be provided if RX65N_EMAC0_AUTONEG is defined.  This provide bit mask\nfor isolating the speed and full/half duplex mode bits.");

                Rx65nEmac0Physr10hd = this.Config<Hex>("RX65N_EMAC0_PHYSR_10HD")
                    .Prompt("10MBase-T Half Duplex Value")
                    .Help("This must be provided if RX65N_EMAC0_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 10Mbps, half duplex setting.");

                Rx65nEmac0Physr100hd = this.Config<Hex>("RX65N_EMAC0_PHYSR_100HD")
                    .Prompt("100Base-T Half Duplex Value")
                    .Help("This must be provided if RX65N_EMAC0_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 100Mbps, half duplex setting.");

                Rx65nEmac0Physr10fd = this.Config<Hex>("RX65N_EMAC0_PHYSR_10FD")
                    .Prompt("10Base-T Full Duplex Value")
                    .Help("This must be provided if RX65N_EMAC0_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 10Mbps, full duplex setting.");

                Rx65nEmac0Physr100fd = this.Config<Hex>("RX65N_EMAC0_PHYSR_100FD")
                    .Prompt("100Base-T Full Duplex Value")
                    .Help("This must be provided if RX65N_EMAC0_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 100Mbps, full duplex setting.");
            }

            if (!Rx65nEmac0PhysrAltconfig.Value)
            {
                Rx65nEmac0PhysrSpeed = this.Config<Hex>("RX65N_EMAC0_PHYSR_SPEED")
                    .Prompt("PHY Speed Mask")
                    .Help("This must be provided if RX65N_EMAC0_AUTONEG is defined.  This provides bit mask\nfor isolating the 10 or 100MBps speed indication.");

                Rx65nEmac0Physr100mbps = this.Config<Hex>("RX65N_EMAC0_PHYSR_100MBPS")
                    .Prompt("PHY 100Mbps Speed Value")
                    .Help("This must be provided if RX65N_EMAC0_AUTONEG is defined.  This provides the value\nof the speed bit(s) indicating 100MBps speed.");

                Rx65nEmac0PhysrMode = this.Config<Hex>("RX65N_EMAC0_PHYSR_MODE")
                    .Prompt("PHY Mode Mask")
                    .Help("This must be provided if RX65N_EMAC0_AUTONEG is defined.  This provides the\nbit mask for isolating the full or half duplex mode bits.");

                Rx65nEmac0PhysrFullduplex = this.Config<Hex>("RX65N_EMAC0_PHYSR_FULLDUPLEX")
                    .Prompt("PHY Full Duplex Mode Value")
                    .Help("This must be provided if RX65N_EMAC0_AUTONEG is defined.  This provides the\nvalue of the mode bits indicating full duplex mode.");
            }
        }

        Rx65nEmac0Iseth0 = this.Config<bool>("RX65N_EMAC0_ISETH0")
            .Default(true);

        Rx65nEmacPreallocate = this.Config<bool>("RX65N_EMAC_PREALLOCATE")
            .Prompt("Preallocate buffers")
            .Default(false)
            .Help("Buffer an descriptor many may either be allocated from the memory\npool or pre-allocated to lie in .bss.  This options selected pre-\nallocated buffer memory.");

        Rx65nEmacNbc = this.Config<bool>("RX65N_EMAC_NBC")
            .Prompt("Disable Broadcast")
            .Default(false)
            .Help("Select to disable receipt of broadcast packets.");

        if (Symbols.DebugFeatures.Value && !Symbols.DebugNet.Value)
        {
            Rx65nEmacDebug = this.Config<bool>("RX65N_EMAC_DEBUG")
                .Prompt("Force EMAC0/1 DEBUG")
                .Default(false)
                .Help("This option will force debug output from EMAC driver even without\nnetwork debug output enabled.  This is not normally something\nthat would want to do but is convenient if you are debugging the\ndriver and do not want to get overloaded with other\nnetwork-related debug output.");
        }

        if (Symbols.DebugNet.Value)
        {
            Rx65nEmacRegdebug = this.Config<bool>("RX65N_EMAC_REGDEBUG")
                .Prompt("Register-Level Debug")
                .Default(true)
                .Help("Enable very low-level register access debug.  Depends on CONFIG_DEBUG_NET.");
        }

        Rx65nRtc = this.Config<bool>("RX65N_RTC")
            .Prompt("RTC")
            .Default(true);

        Rx65nCarry = this.Config<bool>("RX65N_CARRY")
            .Prompt("RTC")
            .Default(true);
    }
}
