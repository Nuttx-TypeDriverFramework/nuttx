using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Fdt;

internal sealed class FdtMenu : Menu
{
    public Config<bool> LibcFdt { get; private set; } = null!;
    public Config<string> LibcFdtDtcVersion { get; private set; } = null!;

    internal FdtMenu()
    {
        LibcFdt = this.Config<bool>("LIBC_FDT")
            .Prompt("Flattened Device Tree Library")
            .Default(false)
            .Help("Enable or disable Flattened Device Tree Library features.");

        if (LibcFdt.Value)
        {
            LibcFdtDtcVersion = this.Config<string>("LIBC_FDT_DTC_VERSION")
                .Prompt("LIBC FDT DTC Version")
                .Default("1.7.0")
                .Help("Version of DTC source code to download from github.");
        }
    }
}
