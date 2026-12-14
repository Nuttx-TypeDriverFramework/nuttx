using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Adc;

internal sealed class AdcMenu : Menu
{
    public Config<bool> OsAdc { get; private set; } = null!;
    public Config<bool> OsAdcStream { get; private set; } = null!;

    internal AdcMenu()
    {
        OsAdc = this.Config<bool>("OS_ADC")
            .Default(false);

        if (Symbols.OsDma.Value)
        {
            OsAdcStream = this.Config<bool>("OS_ADC_STREAM")
                .Default(false);
        }
    }
}
