using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Wireless.Lpwan.Sx127x;

internal sealed class Sx127xMenu : Menu
{
    public enum Sx127xBitrate { Value4800, Value38400, Value76800 }
    public Config<int> LpwanSx127xRffreqDefault { get; private set; } = null!;
    public Config<int> LpwanSx127xSpifreq { get; private set; } = null!;
    public Config<int> LpwanSx127xTxpowerDefault { get; private set; } = null!;
    public Config<int> LpwanSx127xPreambleDefault { get; private set; } = null!;
    public Config<int> LpwanSx127xModulationDefault { get; private set; } = null!;
    public Config<int> LpwanSx127xCrcon { get; private set; } = null!;
    public Config<bool> LpwanSx127xRxsupport { get; private set; } = null!;
    public Config<int> LpwanSx127xRxfifoLen { get; private set; } = null!;
    public Config<int> LpwanSx127xRxfifoDataLen { get; private set; } = null!;
    public Config<int> LpwanSx127xRxTimeout { get; private set; } = null!;
    public Config<bool> LpwanSx127xTxsupport { get; private set; } = null!;
    public Config<bool> LpwanSx127xLora { get; private set; } = null!;
    public Config<int> LpwanSx127xLoraImpheader { get; private set; } = null!;
    public Config<bool> LpwanSx127xFskook { get; private set; } = null!;
    public Choice<Sx127xBitrate> SelectedSx127xBitrate { get; private set; } = null!;

    internal Sx127xMenu()
    {
        if (Symbols.LpwanSx127x.Value)
        {
            LpwanSx127xRffreqDefault = this.Config<int>("LPWAN_SX127X_RFFREQ_DEFAULT")
                .Prompt("SX127X default RF frequency")
                .Default(433000000);

            LpwanSx127xSpifreq = this.Config<int>("LPWAN_SX127X_SPIFREQ")
                .Prompt("SX127X SPI frequency")
                .Default(1000000)
                .Help("SX127X SPI frequency up to 10MHz");

            LpwanSx127xTxpowerDefault = this.Config<int>("LPWAN_SX127X_TXPOWER_DEFAULT")
                .Prompt("SX127X default TX power")
                .Default(17);

            LpwanSx127xPreambleDefault = this.Config<int>("LPWAN_SX127X_PREAMBLE_DEFAULT")
                .Prompt("SX127X default preamble length")
                .Default(8);

            LpwanSx127xModulationDefault = this.Config<int>("LPWAN_SX127X_MODULATION_DEFAULT")
                .Prompt("SX127X default modulation scheme")
                .Default(3, when: static () => Symbols.LpwanSx127xLora.Value)
                .Default(1, when: static () => Symbols.LpwanSx127xFskook.Value)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("3"))
                .Help("1 - FSK, 2 - OOK, 3 - LORA");

            LpwanSx127xCrcon = this.Config<int>("LPWAN_SX127X_CRCON")
                .Prompt("SX127X CRC ON")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Default(1);

            LpwanSx127xRxsupport = this.Config<bool>("LPWAN_SX127X_RXSUPPORT")
                .Prompt("SX127X RX support")
                .Default(false);

            if (LpwanSx127xRxsupport.Value)
            {
                LpwanSx127xRxfifoLen = this.Config<int>("LPWAN_SX127X_RXFIFO_LEN")
                    .Prompt("SX127X RX FIFO length")
                    .Default(5);

                LpwanSx127xRxfifoDataLen = this.Config<int>("LPWAN_SX127X_RXFIFO_DATA_LEN")
                    .Prompt("SX127X RX FIFO data length")
                    .Default(64);

                LpwanSx127xRxTimeout = this.Config<int>("LPWAN_SX127X_RX_TIMEOUT")
                    .Prompt("SX127X RX Timeout in Milliseconds")
                    .Default(10000)
                    .Help("If device stopped receiving data for more than\nLPWAN_SX127X_RX_TIMEOUT milliseconds it means the\nfrequency drift is too high that AFC failed to fix\nthe reception frequency. So if we leave the RX mode,\nentering in standby and returning will clear the\nAFC and fix the communication again.\nIf you don't want to use RX timeout set it to -1.");
            }

            LpwanSx127xTxsupport = this.Config<bool>("LPWAN_SX127X_TXSUPPORT")
                .Prompt("SX127X TX support")
                .Default(false);

            LpwanSx127xLora = this.Config<bool>("LPWAN_SX127X_LORA")
                .Prompt("SX127X LORA support")
                .Default(true);

            if (LpwanSx127xLora.Value)
            {
                LpwanSx127xLoraImpheader = this.Config<int>("LPWAN_SX127X_LORA_IMPHEADER")
                    .Prompt("SX127X LORA implicit header ON")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Default(0);
            }

            LpwanSx127xFskook = this.Config<bool>("LPWAN_SX127X_FSKOOK")
                .Prompt("SX127X FSK/OOK support")
                .Default(false);

            if (LpwanSx127xFskook.Value)
            {
                SelectedSx127xBitrate = this.Choice<Sx127xBitrate>(choice =>
                {
                    choice.Prompt("SX127X Bitrate");
                    choice.Default(Sx127xBitrate.Value4800);

                    choice.Option(Sx127xBitrate.Value4800, "LPWAN_SX127X_FSKOOK_4800", "4800 BPS");

                    choice.Option(Sx127xBitrate.Value38400, "LPWAN_SX127X_FSKOOK_38400", "38400 BPS");

                    choice.Option(Sx127xBitrate.Value76800, "LPWAN_SX127X_FSKOOK_76800", "76800 BPS");
                });
            }
        }
    }
}
