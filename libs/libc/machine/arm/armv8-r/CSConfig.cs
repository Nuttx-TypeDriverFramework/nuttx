using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.Arm.Armv8R;

internal sealed class Armv8RMenu : Menu
{
    public Config<bool> Armv8rStringFunction { get; private set; } = null!;
    public Config<bool> Armv8rMemchr { get; private set; } = null!;
    public Config<bool> Armv8rMemcpy { get; private set; } = null!;
    public Config<bool> Armv8rMemmove { get; private set; } = null!;
    public Config<bool> Armv8rMemset { get; private set; } = null!;
    public Config<bool> Armv8rStrcmp { get; private set; } = null!;
    public Config<bool> Armv8rStrlen { get; private set; } = null!;

    internal Armv8RMenu()
    {
        if (Symbols.ArchToolchainGnu.Value)
        {
            Armv8rStringFunction = this.Config<bool>("ARMV8R_STRING_FUNCTION")
                .Prompt("Enable optimized ARMV8R specific string function")
                .Default(false);
            if (Symbols.Armv8rStringFunction.Value)
            {
                Symbols.Armv8rMemchr.Value = true;
                if (Symbols.ArmNeon.Value)
                {
                    Symbols.Armv8rMemcpy.Value = true;
                }
                Symbols.Armv8rMemmove.Value = true;
                if (Symbols.ArmNeon.Value)
                {
                    Symbols.Armv8rMemset.Value = true;
                }
                Symbols.Armv8rStrcmp.Value = true;
                Symbols.Armv8rStrlen.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            if (Symbols.ArmNeon.Value)
            {
                Armv8rMemchr = this.Config<bool>("ARMV8R_MEMCHR")
                    .Prompt("Enable optimized memchr() for ARMv8-R")
                    .Default(false)
                    .Help("Enable optimized ARMv8-R specific memchr() library function");
                if (Symbols.Armv8rMemchr.Value)
                {
                    Symbols.LibcArchMemchr.Value = true;
                }
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Armv8rMemcpy = this.Config<bool>("ARMV8R_MEMCPY")
                .Prompt("Enable optimized memcpy() for ARMv8-R")
                .Help("Enable optimized ARMv8-R specific memcpy() library function");
            if (Symbols.Armv8rMemcpy.Value)
            {
                Symbols.LibcArchMemcpy.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Armv8rMemmove = this.Config<bool>("ARMV8R_MEMMOVE")
                .Prompt("Enable optimized memmove() for ARMv8-R")
                .Default(false)
                .Help("Enable optimized ARMv8-R specific memmove() library function");
            if (Symbols.Armv8rMemmove.Value)
            {
                Symbols.LibcArchMemmove.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            if (Symbols.ArmNeon.Value)
            {
                Armv8rMemset = this.Config<bool>("ARMV8R_MEMSET")
                    .Prompt("Enable optimized memset() for ARMv8-R")
                    .Default(false)
                    .Help("Enable optimized ARMv8-R specific memset() library function");
                if (Symbols.Armv8rMemset.Value)
                {
                    Symbols.LibcArchMemset.Value = true;
                }
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Armv8rStrcmp = this.Config<bool>("ARMV8R_STRCMP")
                .Prompt("Enable optimized strcmp() for ARMv8-R")
                .Default(false)
                .Help("Enable optimized ARMv8-R specific strcmp() library function");
            if (Symbols.Armv8rStrcmp.Value)
            {
                Symbols.LibcArchStrcmp.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Armv8rStrlen = this.Config<bool>("ARMV8R_STRLEN")
                .Prompt("Enable optimized strlen() for ARMv8-R")
                .Default(false)
                .Help("Enable optimized ARMv8-R specific strlen() library function");
            if (Symbols.Armv8rStrlen.Value)
            {
                Symbols.LibcArchStrlen.Value = true;
            }
        }
    }
}
