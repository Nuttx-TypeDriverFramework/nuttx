using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Audio.Libsrc;

internal sealed class LibsrcMenu : Menu
{
    public Config<bool> AudioSrc { get; private set; } = null!;
    public Config<bool> SincFastConverter { get; private set; } = null!;
    public Config<bool> SincMediumConverter { get; private set; } = null!;
    public Config<bool> SincBestConverter { get; private set; } = null!;

    internal LibsrcMenu()
    {
        AudioSrc = this.Config<bool>("AUDIO_SRC")
            .Prompt("Audio Samplerate Converter Library")
            .Default(false)
            .Help("Enable build for various SRC functions");

        if (AudioSrc.Value)
        {
            SincFastConverter = this.Config<bool>("SINC_FAST_CONVERTER")
                .Prompt("Fastest conversion with lowest quality")
                .Help("Fastest conversion with lowest quality.\nSuitable for most boards due to resource constrains.");

            SincMediumConverter = this.Config<bool>("SINC_MEDIUM_CONVERTER")
                .Prompt("Medium conversion speed with medium qulity")
                .Help("Medium conversion speed with medium qulity.\nNot suitable for most boards due to resource constrains.");

            SincBestConverter = this.Config<bool>("SINC_BEST_CONVERTER")
                .Prompt("Slowest conversion speed with best quality")
                .Help("Slowest conversion speed with best quality.\nNot suitable for most boards due to resource constrains.");
        }
    }
}
