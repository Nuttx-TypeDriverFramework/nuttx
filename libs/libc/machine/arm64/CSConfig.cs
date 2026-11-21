using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.Arm64;

internal sealed class Arm64Menu : Menu
{
    public Config<bool> Arm64StringFunction { get; private set; } = null!;
    public Config<bool> Arm64Memchr { get; private set; } = null!;
    public Config<bool> Arm64Memcmp { get; private set; } = null!;
    public Config<bool> Arm64Memcpy { get; private set; } = null!;
    public Config<bool> Arm64Memset { get; private set; } = null!;
    public Config<bool> Arm64Memmove { get; private set; } = null!;
    public Config<bool> Arm64Strchr { get; private set; } = null!;
    public Config<bool> Arm64Strchrnul { get; private set; } = null!;
    public Config<bool> Arm64Strcmp { get; private set; } = null!;
    public Config<bool> Arm64Strcpy { get; private set; } = null!;
    public Config<bool> Arm64Strlen { get; private set; } = null!;
    public Config<bool> Arm64Strncmp { get; private set; } = null!;
    public Config<bool> Arm64Strnlen { get; private set; } = null!;
    public Config<bool> Arm64Strrchr { get; private set; } = null!;

    internal Arm64Menu()
    {
        if (Symbols.ArchToolchainGnu.Value)
        {
            Arm64StringFunction = this.Config<bool>("ARM64_STRING_FUNCTION")
                .Prompt("Enable optimized ARM64 specific string function")
                .Default(false);
            if (Symbols.Arm64StringFunction.Value)
            {
                Symbols.Arm64Memchr.Value = true;
                Symbols.Arm64Memcmp.Value = true;
                Symbols.Arm64Memcpy.Value = true;
                Symbols.Arm64Memset.Value = true;
                Symbols.Arm64Memmove.Value = true;
                Symbols.Arm64Strchr.Value = true;
                Symbols.Arm64Strchrnul.Value = true;
                Symbols.Arm64Strcmp.Value = true;
                Symbols.Arm64Strcpy.Value = true;
                Symbols.Arm64Strlen.Value = true;
                Symbols.Arm64Strncmp.Value = true;
                Symbols.Arm64Strnlen.Value = true;
                Symbols.Arm64Strrchr.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Arm64Memchr = this.Config<bool>("ARM64_MEMCHR")
                .Prompt("Enable optimized memchr() for ARM64")
                .Default(false)
                .Help("Enable optimized ARM64 specific memchr() library function");
            if (Symbols.Arm64Memchr.Value)
            {
                Symbols.LibcArchMemchr.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Arm64Memcmp = this.Config<bool>("ARM64_MEMCMP")
                .Prompt("Enable optimized memcmp() for ARM64")
                .Help("Enable optimized ARM64 specific memcmp() library function");
            if (Symbols.Arm64Memcmp.Value)
            {
                Symbols.LibcArchMemcmp.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Arm64Memcpy = this.Config<bool>("ARM64_MEMCPY")
                .Prompt("Enable optimized memcpy() for ARM64")
                .Help("Enable optimized ARM64 specific memcpy() library function");
            if (Symbols.Arm64Memcpy.Value)
            {
                Symbols.LibcArchMemcpy.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Arm64Memset = this.Config<bool>("ARM64_MEMSET")
                .Prompt("Enable optimized memset() for ARM64")
                .Default(false)
                .Help("Enable optimized ARM64 specific memset() library function");
            if (Symbols.Arm64Memset.Value)
            {
                Symbols.LibcArchMemset.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Arm64Memmove = this.Config<bool>("ARM64_MEMMOVE")
                .Prompt("Enable optimized memmove() for ARM64")
                .Default(false)
                .Help("Enable optimized ARM64 specific memmove() library function");
            if (Symbols.Arm64Memmove.Value)
            {
                Symbols.LibcArchMemmove.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Arm64Strchr = this.Config<bool>("ARM64_STRCHR")
                .Prompt("Enable optimized strchr() for ARM64")
                .Default(false)
                .Help("Enable optimized ARM64 specific strchr() library function");
            if (Symbols.Arm64Strchr.Value)
            {
                Symbols.LibcArchStrchr.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Arm64Strchrnul = this.Config<bool>("ARM64_STRCHRNUL")
                .Prompt("Enable optimized strchrnul() for ARM64")
                .Default(false)
                .Help("Enable optimized ARM64 specific strchrnul() library function");
            if (Symbols.Arm64Strchrnul.Value)
            {
                Symbols.LibcArchStrchrnul.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Arm64Strcmp = this.Config<bool>("ARM64_STRCMP")
                .Prompt("Enable optimized strcmp() for ARM64")
                .Default(false)
                .Help("Enable optimized ARM64 specific strcmp() library function");
            if (Symbols.Arm64Strcmp.Value)
            {
                Symbols.LibcArchStrcmp.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Arm64Strcpy = this.Config<bool>("ARM64_STRCPY")
                .Prompt("Enable optimized strcpy() for ARM64")
                .Default(false)
                .Help("Enable optimized ARM64 specific strcpy() library function");
            if (Symbols.Arm64Strcpy.Value)
            {
                Symbols.LibcArchStrcpy.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Arm64Strlen = this.Config<bool>("ARM64_STRLEN")
                .Prompt("Enable optimized strlen() for ARM64")
                .Default(false)
                .Help("Enable optimized ARM64 specific strlen() library function");
            if (Symbols.Arm64Strlen.Value)
            {
                Symbols.LibcArchStrlen.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Arm64Strncmp = this.Config<bool>("ARM64_STRNCMP")
                .Prompt("Enable optimized strncmp() for ARM64")
                .Default(false)
                .Help("Enable optimized ARM64 specific strncmp() library function");
            if (Symbols.Arm64Strncmp.Value)
            {
                Symbols.LibcArchStrncmp.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Arm64Strnlen = this.Config<bool>("ARM64_STRNLEN")
                .Prompt("Enable optimized strnlen() for ARM64")
                .Default(false)
                .Help("Enable optimized ARM64 specific strnlen() library function");
            if (Symbols.Arm64Strnlen.Value)
            {
                Symbols.LibcArchStrnlen.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            Arm64Strrchr = this.Config<bool>("ARM64_STRRCHR")
                .Prompt("Enable optimized strrchr() for ARM64")
                .Default(false)
                .Help("Enable optimized ARM64 specific strrchr() library function");
            if (Symbols.Arm64Strrchr.Value)
            {
                Symbols.LibcArchStrrchr.Value = true;
            }
        }
    }
}
