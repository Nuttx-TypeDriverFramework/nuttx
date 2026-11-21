using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Hex2bin;

internal sealed class Hex2binMenu : Menu
{
    public Config<bool> LibcHex2bin { get; private set; } = null!;

    internal Hex2binMenu()
    {
        LibcHex2bin = this.Config<bool>("LIBC_HEX2BIN")
            .Prompt("Intel HEX to binary conversion library")
            .Default(false)
            .Help("Build in support for conversions from Intel Hex format to binary.\nThis selection enables the interfaces of include/hex2bin.h.");
    }
}
