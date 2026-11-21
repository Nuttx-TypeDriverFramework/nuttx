using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm64.Src.Goldfish;

internal sealed class GoldfishMenu : Menu
{
    public Config<Hex> GoldfishRtcPl031Base { get; private set; } = null!;
    public Config<Hex> GoldfishRtcPl031Irq { get; private set; } = null!;

    internal GoldfishMenu()
    {
        if (Symbols.ArchChipGoldfish.Value)
        {
            if (Symbols.RtcPl031.Value)
            {
                GoldfishRtcPl031Base = this.Config<Hex>("GOLDFISH_RTC_PL031_BASE")
                    .Prompt("GOLDFISH RTC PL031 BASE")
                    .Default(static () => RuleValue.From("0x09010000"));
            }

            if (Symbols.RtcPl031.Value)
            {
                GoldfishRtcPl031Irq = this.Config<Hex>("GOLDFISH_RTC_PL031_IRQ")
                    .Prompt("GOLDFISH RTC PL031 IRQ")
                    .Default(static () => RuleValue.From("0x22"));
            }
        }
    }
}
