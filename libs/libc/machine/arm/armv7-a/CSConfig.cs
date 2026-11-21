using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.Arm.Armv7A;

internal sealed class Armv7AMenu : Menu
{
    public Config<bool> Armv7aStringFunction { get; private set; } = null!;
    public Config<bool> Armv7aMemchr { get; private set; } = null!;
    public Config<bool> Armv7aMemcpy { get; private set; } = null!;
    public Config<bool> Armv7aMemmove { get; private set; } = null!;
    public Config<bool> Armv7aMemset { get; private set; } = null!;
    public Config<bool> Armv7aStrcmp { get; private set; } = null!;
    public Config<bool> Armv7aStrlen { get; private set; } = null!;

    internal Armv7AMenu()
    {
        if (Symbols.ArchToolchainGnu.Value)
        {
            Armv7aStringFunction = this.Config<bool>("ARMV7A_STRING_FUNCTION")
                .Prompt("Enable optimized ARMv7A specific string function")
                .Default(false);
            if (Symbols.Armv7aStringFunction.Value)
            {
                Symbols.Armv7aMemchr.Value = true;
                Symbols.Armv7aMemcpy.Value = true;
                Symbols.Armv7aMemmove.Value = true;
                Symbols.Armv7aMemset.Value = true;
                Symbols.Armv7aStrcmp.Value = true;
                Symbols.Armv7aStrlen.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Armv7aMemchr = this.Config<bool>("ARMV7A_MEMCHR")
                .Prompt("Enable optimized memchr() for ARMv7-A")
                .Default(false)
                .Help("Enable optimized ARMv7-A specific memchr() library function");
            if (Symbols.Armv7aMemchr.Value)
            {
                Symbols.LibcArchMemchr.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Armv7aMemcpy = this.Config<bool>("ARMV7A_MEMCPY")
                .Prompt("Enable optimized memcpy() for ARMv7-A")
                .Help("Enable optimized ARMv7-A specific memcpy() library function");
            if (Symbols.Armv7aMemcpy.Value)
            {
                Symbols.LibcArchMemcpy.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Armv7aMemmove = this.Config<bool>("ARMV7A_MEMMOVE")
                .Prompt("Enable optimized memmove() for ARMv7-A")
                .Default(false)
                .Help("Enable optimized ARMv7-A specific memmove() library function");
            if (Symbols.Armv7aMemmove.Value)
            {
                Symbols.LibcArchMemmove.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Armv7aMemset = this.Config<bool>("ARMV7A_MEMSET")
                .Prompt("Enable optimized memset() for ARMv7-A")
                .Default(false)
                .Help("Enable optimized ARMv7-A specific memset() library function");
            if (Symbols.Armv7aMemset.Value)
            {
                Symbols.LibcArchMemset.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Armv7aStrcmp = this.Config<bool>("ARMV7A_STRCMP")
                .Prompt("Enable optimized strcmp() for ARMv7-A")
                .Default(false)
                .Help("Enable optimized ARMv7-A specific strcmp() library function");
            if (Symbols.Armv7aStrcmp.Value)
            {
                Symbols.LibcArchStrcmp.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Armv7aStrlen = this.Config<bool>("ARMV7A_STRLEN")
                .Prompt("Enable optimized strlen() for ARMv7-A")
                .Default(false)
                .Help("Enable optimized ARMv7-A specific strlen() library function");
            if (Symbols.Armv7aStrlen.Value)
            {
                Symbols.LibcArchStrlen.Value = true;
            }
        }
    }
}
