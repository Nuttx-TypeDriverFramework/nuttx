using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.Arm.Armv7M;

internal sealed class Armv7MMenu : Menu
{
    public Config<bool> Armv7mStringFunction { get; private set; } = null!;
    public Config<bool> Armv7mMemchr { get; private set; } = null!;
    public Config<bool> Armv7mMemcpy { get; private set; } = null!;
    public Config<bool> Armv7mMemset { get; private set; } = null!;
    public Config<bool> Armv7mMemmove { get; private set; } = null!;
    public Config<bool> Armv7mStrcmp { get; private set; } = null!;
    public Config<bool> Armv7mStrcpy { get; private set; } = null!;
    public Config<bool> Armv7mStrlen { get; private set; } = null!;

    internal Armv7MMenu()
    {
        if (Symbols.ArchArmv7m.Value)
        {
            if (Symbols.ArchToolchainGnu.Value)
            {
                Armv7mStringFunction = this.Config<bool>("ARMV7M_STRING_FUNCTION")
                    .Prompt("Enable optimized ARMv7M specific string function")
                    .Default(false);
                if (Symbols.Armv7mStringFunction.Value)
                {
                    Symbols.Armv7mMemchr.Value = true;
                    Symbols.Armv7mMemcpy.Value = true;
                    Symbols.Armv7mMemset.Value = true;
                    Symbols.Armv7mMemmove.Value = true;
                    Symbols.Armv7mStrcmp.Value = true;
                    Symbols.Armv7mStrcpy.Value = true;
                    Symbols.Armv7mStrlen.Value = true;
                }
            }

            if (Symbols.ArchToolchainGnu.Value)
            {
                Armv7mMemchr = this.Config<bool>("ARMV7M_MEMCHR")
                    .Prompt("Enable optimized memchr() for ARMv7-M")
                    .Default(false)
                    .Help("Enable optimized ARMv7-M specific memchr() library function");
                if (Symbols.Armv7mMemchr.Value)
                {
                    Symbols.LibcArchMemchr.Value = true;
                }
            }

            if (Symbols.ArchToolchainGnu.Value)
            {
                Armv7mMemcpy = this.Config<bool>("ARMV7M_MEMCPY")
                    .Prompt("Enable optimized memcpy() for ARMv7-M")
                    .Default(false)
                    .Help("Enable optimized ARMv7-M specific memcpy() library function");
                if (Symbols.Armv7mMemcpy.Value)
                {
                    Symbols.LibcArchMemcpy.Value = true;
                }
            }

            if (Symbols.ArchToolchainGnu.Value)
            {
                Armv7mMemset = this.Config<bool>("ARMV7M_MEMSET")
                    .Prompt("Enable optimized memset() for ARMv7-M")
                    .Default(false)
                    .Help("Enable optimized ARMv7-M specific memset() library function");
                if (Symbols.Armv7mMemset.Value)
                {
                    Symbols.LibcArchMemset.Value = true;
                }
            }

            if (Symbols.ArchToolchainGnu.Value)
            {
                Armv7mMemmove = this.Config<bool>("ARMV7M_MEMMOVE")
                    .Prompt("Enable optimized memmove() for ARMv7-M")
                    .Default(false)
                    .Help("Enable optimized ARMv7-M specific memmove() library function");
                if (Symbols.Armv7mMemmove.Value)
                {
                    Symbols.LibcArchMemmove.Value = true;
                }
            }

            if (Symbols.ArchToolchainGnu.Value)
            {
                Armv7mStrcmp = this.Config<bool>("ARMV7M_STRCMP")
                    .Prompt("Enable optimized strcmp() for ARMv7-M")
                    .Default(false)
                    .Help("Enable optimized ARMv7-M specific strcmp() library function");
                if (Symbols.Armv7mStrcmp.Value)
                {
                    Symbols.LibcArchStrcmp.Value = true;
                }
            }

            if (Symbols.ArchToolchainGnu.Value)
            {
                Armv7mStrcpy = this.Config<bool>("ARMV7M_STRCPY")
                    .Prompt("Enable optimized strcpy() for ARMv7-M")
                    .Default(false)
                    .Help("Enable optimized ARMv7-M specific strcpy() library function");
                if (Symbols.Armv7mStrcpy.Value)
                {
                    Symbols.LibcArchStrcpy.Value = true;
                }
            }

            if (Symbols.ArchToolchainGnu.Value)
            {
                Armv7mStrlen = this.Config<bool>("ARMV7M_STRLEN")
                    .Prompt("Enable optimized strlen() for ARMv7-M")
                    .Default(false)
                    .Help("Enable optimized ARMv7-M specific strlen() library function");
                if (Symbols.Armv7mStrlen.Value)
                {
                    Symbols.LibcArchStrlen.Value = true;
                }
            }
        }
    }
}
