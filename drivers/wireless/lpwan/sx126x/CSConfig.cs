using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Wireless.Lpwan.Sx126x;

internal sealed class Sx126xMenu : Menu
{
    public Config<int> LpwanSx126xRffreqDefault { get; private set; } = null!;
    public Config<int> LpwanSx126xSfDefault { get; private set; } = null!;
    public Config<int> LpwanSx126xBwDefault { get; private set; } = null!;
    public Config<int> LpwanSx126xCrDefault { get; private set; } = null!;
    public Config<int> LpwanSx126xMaxDevices { get; private set; } = null!;

    internal Sx126xMenu()
    {
        if (Symbols.LpwanSx126x.Value)
        {
            LpwanSx126xRffreqDefault = this.Config<int>("LPWAN_SX126X_RFFREQ_DEFAULT")
                .Prompt("SX126X default RF frequency Hz")
                .Default(869252000);

            LpwanSx126xSfDefault = this.Config<int>("LPWAN_SX126X_SF_DEFAULT")
                .Prompt("SX126X default spreading factor")
                .Default(10);

            LpwanSx126xBwDefault = this.Config<int>("LPWAN_SX126X_BW_DEFAULT")
                .Prompt("SX126X default bandwidth kHz")
                .Default(125);

            LpwanSx126xCrDefault = this.Config<int>("LPWAN_SX126X_CR_DEFAULT")
                .Prompt("SX126X default coding rate")
                .Default(8);

            LpwanSx126xMaxDevices = this.Config<int>("LPWAN_SX126X_MAX_DEVICES")
                .Prompt("SX126X maximum devices")
                .Default(1);
        }
    }
}
