using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.Arm.Armv7R;

internal sealed class Armv7RMenu : Menu
{
    public Config<bool> Armv7rStringFunction { get; private set; } = null!;
    public Config<bool> Armv7rMemchr { get; private set; } = null!;
    public Config<bool> Armv7rMemcpy { get; private set; } = null!;
    public Config<bool> Armv7rMemmove { get; private set; } = null!;
    public Config<bool> Armv7rMemset { get; private set; } = null!;
    public Config<bool> Armv7rStrcmp { get; private set; } = null!;
    public Config<bool> Armv7rStrlen { get; private set; } = null!;

    internal Armv7RMenu()
    {
        if (Symbols.ArchToolchainGnu.Value)
        {
            Armv7rStringFunction = this.Config<bool>("ARMV7R_STRING_FUNCTION")
                .Prompt("Enable optimized ARMv7R specific string function")
                .Default(false);
            if (Symbols.Armv7rStringFunction.Value)
            {
                Symbols.Armv7rMemchr.Value = true;
                Symbols.Armv7rMemcpy.Value = true;
                Symbols.Armv7rMemmove.Value = true;
                Symbols.Armv7rMemset.Value = true;
                Symbols.Armv7rStrcmp.Value = true;
                Symbols.Armv7rStrlen.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Armv7rMemchr = this.Config<bool>("ARMV7R_MEMCHR")
                .Prompt("Enable optimized memchr() for ARMv7-R")
                .Default(false)
                .Help("Enable optimized ARMv7-R specific memchr() library function");
            if (Symbols.Armv7rMemchr.Value)
            {
                Symbols.LibcArchMemchr.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Armv7rMemcpy = this.Config<bool>("ARMV7R_MEMCPY")
                .Prompt("Enable optimized memcpy() for ARMv7-R")
                .Help("Enable optimized ARMv7-R specific memcpy() library function");
            if (Symbols.Armv7rMemcpy.Value)
            {
                Symbols.LibcArchMemcpy.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Armv7rMemmove = this.Config<bool>("ARMV7R_MEMMOVE")
                .Prompt("Enable optimized memmove() for ARMv7-R")
                .Default(false)
                .Help("Enable optimized ARMv7-R specific memmove() library function");
            if (Symbols.Armv7rMemmove.Value)
            {
                Symbols.LibcArchMemmove.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Armv7rMemset = this.Config<bool>("ARMV7R_MEMSET")
                .Prompt("Enable optimized memset() for ARMv7-R")
                .Default(false)
                .Help("Enable optimized ARMv7-R specific memset() library function");
            if (Symbols.Armv7rMemset.Value)
            {
                Symbols.LibcArchMemset.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Armv7rStrcmp = this.Config<bool>("ARMV7R_STRCMP")
                .Prompt("Enable optimized strcmp() for ARMv7-R")
                .Default(false)
                .Help("Enable optimized ARMv7-R specific strcmp() library function");
            if (Symbols.Armv7rStrcmp.Value)
            {
                Symbols.LibcArchStrcmp.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Armv7rStrlen = this.Config<bool>("ARMV7R_STRLEN")
                .Prompt("Enable optimized strlen() for ARMv7-R")
                .Default(false)
                .Help("Enable optimized ARMv7-R specific strlen() library function");
            if (Symbols.Armv7rStrlen.Value)
            {
                Symbols.LibcArchStrlen.Value = true;
            }
        }
    }
}
