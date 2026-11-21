using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.Arm.Armv8M;

internal sealed class Armv8MMenu : Menu
{
    public Config<bool> Armv8mStringFunction { get; private set; } = null!;
    public Config<bool> Armv8mMemchr { get; private set; } = null!;
    public Config<bool> Armv8mMemcpy { get; private set; } = null!;
    public Config<bool> Armv8mMemset { get; private set; } = null!;
    public Config<bool> Armv8mMemmove { get; private set; } = null!;
    public Config<bool> Armv8mStrcmp { get; private set; } = null!;
    public Config<bool> Armv8mStrcpy { get; private set; } = null!;
    public Config<bool> Armv8mStrlen { get; private set; } = null!;

    internal Armv8MMenu()
    {
        if (Symbols.ArchArmv8m.Value)
        {
            if (Symbols.ArchToolchainGnu.Value)
            {
                Armv8mStringFunction = this.Config<bool>("ARMV8M_STRING_FUNCTION")
                    .Prompt("Enable optimized ARMv8M specific string function")
                    .Default(false);
                if (Symbols.Armv8mStringFunction.Value)
                {
                    Symbols.Armv8mMemchr.Value = true;
                    Symbols.Armv8mMemcpy.Value = true;
                    Symbols.Armv8mMemset.Value = true;
                    Symbols.Armv8mMemmove.Value = true;
                    Symbols.Armv8mStrcmp.Value = true;
                    Symbols.Armv8mStrcpy.Value = true;
                    Symbols.Armv8mStrlen.Value = true;
                }
            }

            if (Symbols.ArchToolchainGnu.Value)
            {
                Armv8mMemchr = this.Config<bool>("ARMV8M_MEMCHR")
                    .Prompt("Enable optimized memchr() for ARMv8-M")
                    .Default(false)
                    .Help("Enable optimized ARMv8-M specific memchr() library function");
                if (Symbols.Armv8mMemchr.Value)
                {
                    Symbols.LibcArchMemchr.Value = true;
                }
            }

            if (Symbols.ArchToolchainGnu.Value)
            {
                Armv8mMemcpy = this.Config<bool>("ARMV8M_MEMCPY")
                    .Prompt("Enable optimized memcpy() for ARMv8-M")
                    .Default(false)
                    .Help("Enable optimized ARMv8-M specific memcpy() library function");
                if (Symbols.Armv8mMemcpy.Value)
                {
                    Symbols.LibcArchMemcpy.Value = true;
                }
            }

            if (Symbols.ArchToolchainGnu.Value)
            {
                Armv8mMemset = this.Config<bool>("ARMV8M_MEMSET")
                    .Prompt("Enable optimized memset() for ARMv8-M")
                    .Default(false)
                    .Help("Enable optimized ARMv8-M specific memset() library function");
                if (Symbols.Armv8mMemset.Value)
                {
                    Symbols.LibcArchMemset.Value = true;
                }
            }

            if (Symbols.ArchToolchainGnu.Value)
            {
                Armv8mMemmove = this.Config<bool>("ARMV8M_MEMMOVE")
                    .Prompt("Enable optimized memmove() for ARMv8-M")
                    .Default(false)
                    .Help("Enable optimized ARMv8-M specific memmove() library function");
                if (Symbols.Armv8mMemmove.Value)
                {
                    Symbols.LibcArchMemmove.Value = true;
                }
            }

            if (Symbols.ArchToolchainGnu.Value)
            {
                Armv8mStrcmp = this.Config<bool>("ARMV8M_STRCMP")
                    .Prompt("Enable optimized strcmp() for ARMv8-M")
                    .Default(false)
                    .Help("Enable optimized ARMv8-M specific strcmp() library function");
                if (Symbols.Armv8mStrcmp.Value)
                {
                    Symbols.LibcArchStrcmp.Value = true;
                }
            }

            if (Symbols.ArchToolchainGnu.Value)
            {
                Armv8mStrcpy = this.Config<bool>("ARMV8M_STRCPY")
                    .Prompt("Enable optimized strcpy() for ARMv8-M")
                    .Default(false)
                    .Help("Enable optimized ARMv8-M specific strcpy() library function");
                if (Symbols.Armv8mStrcpy.Value)
                {
                    Symbols.LibcArchStrcpy.Value = true;
                }
            }

            if (Symbols.ArchToolchainGnu.Value)
            {
                Armv8mStrlen = this.Config<bool>("ARMV8M_STRLEN")
                    .Prompt("Enable optimized strlen() for ARMv8-M")
                    .Default(false)
                    .Help("Enable optimized ARMv8-M specific strlen() library function");
                if (Symbols.Armv8mStrlen.Value)
                {
                    Symbols.LibcArchStrlen.Value = true;
                }
            }
        }
    }
}
