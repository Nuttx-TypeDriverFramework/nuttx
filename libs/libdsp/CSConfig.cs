using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libdsp;

internal sealed class LibdspMenu : Menu
{
    public Config<bool> Libdsp { get; private set; } = null!;
    public Config<bool> LibdspDebug { get; private set; } = null!;
    public Config<int> LibdspPrecision { get; private set; } = null!;
    public Config<bool> LibdspFocVabc { get; private set; } = null!;

    internal LibdspMenu()
    {
        Libdsp = this.Config<bool>("LIBDSP", isMenu: true)
            .Prompt("Digital Signal Processing Library")
            .Default(false)
            .Help("Enable build for various DSP functions");

        if (Libdsp.Value)
        {
            LibdspDebug = this.Config<bool>("LIBDSP_DEBUG")
                .Prompt("Libdsp debugging")
                .Default(false)
                .Help("Enable debugging for libdsp. This option enables additional parameters\nchecking. It can drastically reduce performance and be potentially\ndangerous to hardware, so it should be used carefully (probably only\nat an early stage of application development).");

            LibdspPrecision = this.Config<int>("LIBDSP_PRECISION")
                .Prompt("Libdsp precision [0/1/2]")
                .Default(0)
                .Help("With this option we can select libdsp precision for\nsome of calculations. There are 3 available options:\n0 - the fastest calculation but the lowest precision,\n1 - increased precision than for option 0 at the expense\n    of a longer execution time,\n2 - the most accuracte but the slowest one, use standard math functions.");

            LibdspFocVabc = this.Config<bool>("LIBDSP_FOC_VABC")
                .Prompt("Libdsp FOC includes voltage abc frame");
        }
    }
}
