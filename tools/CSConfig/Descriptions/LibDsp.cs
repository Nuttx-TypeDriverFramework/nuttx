using System.Collections.Generic;

namespace Nuttx.CSConfig.Descriptions;

// Source: libs/libdsp/Kconfig, under the "Library Routines" menu.
public sealed class LibDsp : IConfigDescription
{
    public const string MenuTitle = "Digital Signal Processing Library";

    public static IReadOnlyDictionary<string, (string Title, string Help)> Labels { get; } =
        new Dictionary<string, (string, string)>
        {
            ["CONFIG_LIBDSP"] = (MenuTitle, "Enable build for various DSP functions"),
            ["CONFIG_LIBDSP_DEBUG"] = ("Libdsp debugging", """
                Enable debugging for libdsp. This option enables additional parameters
                checking. It can drastically reduce performance and be potentially
                dangerous to hardware, so it should be used carefully (probably only
                at an early stage of application development).
                """),
            ["CONFIG_LIBDSP_PRECISION"] = ("Libdsp precision [0/1/2]", """
                With this option we can select libdsp precision for
                some of calculations. There are 3 available options:
                0 - the fastest calculation but the lowest precision,
                1 - increased precision than for option 0 at the expense
                    of a longer execution time,
                2 - the most accuracte but the slowest one, use standard math functions.
                """),
            ["CONFIG_LIBDSP_FOC_VABC"] = ("Libdsp FOC includes voltage abc frame", "")
        };

    public void Define(ConfigSchema schema)
    {
        const string enabled = "CONFIG_LIBDSP";
        schema.Bool(enabled, false);
        schema.Bool("CONFIG_LIBDSP_DEBUG", false, enabled);
        schema.Int("CONFIG_LIBDSP_PRECISION", 0, enabled);
        schema.Bool("CONFIG_LIBDSP_FOC_VABC", false, enabled);
    }
}
