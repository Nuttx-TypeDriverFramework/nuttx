using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.X8664;

internal sealed class X8664Menu : Menu
{
    public Config<bool> X8664Memcmp { get; private set; } = null!;
    public Config<bool> X8664Memmove { get; private set; } = null!;
    public Config<bool> X8664Memset { get; private set; } = null!;
    public Config<bool> X8664Stpcpy { get; private set; } = null!;
    public Config<bool> X8664Stpncpy { get; private set; } = null!;
    public Config<bool> X8664Strcat { get; private set; } = null!;
    public Config<bool> X8664Strcmp { get; private set; } = null!;
    public Config<bool> X8664Strncmp { get; private set; } = null!;
    public Config<bool> X8664Strcpy { get; private set; } = null!;
    public Config<bool> X8664Strlen { get; private set; } = null!;
    public Config<bool> X8664Strncpy { get; private set; } = null!;
    public Config<bool> X8664Strncmp2 { get; private set; } = null!;

    internal X8664Menu()
    {
        if (Symbols.ArchToolchainGnu.Value && Symbols.AllowBsdComponents.Value)
        {
            if (Symbols.ArchHaveSse41.Value)
            {
                X8664Memcmp = this.Config<bool>("X86_64_MEMCMP")
                    .Prompt("Enable optimized memcmp() for X86_64")
                    .Help("Enable optimized X86_64 specific memcmp() library function");
                if (Symbols.X8664Memcmp.Value)
                {
                    Symbols.LibcArchMemcmp.Value = true;
                }
            }

            X8664Memmove = this.Config<bool>("X86_64_MEMMOVE")
                .Prompt("Enable optimized memmove()/memcpy() for X86_64")
                .Default(false)
                .Help("Enable optimized X86_64 specific memmove()/memcpy() library function");
            if (Symbols.X8664Memmove.Value)
            {
                Symbols.LibcArchMemmove.Value = true;
                Symbols.LibcArchMemcpy.Value = true;
            }

            X8664Memset = this.Config<bool>("X86_64_MEMSET")
                .Prompt("Enable optimized memset() for X86_64")
                .Default(false)
                .Help("Enable optimized X86_64 specific memset() library function");
            if (Symbols.X8664Memset.Value)
            {
                Symbols.LibcArchMemset.Value = true;
            }

            X8664Stpcpy = this.Config<bool>("X86_64_STPCPY")
                .Prompt("Enable optimized stpcpy() for X86_64")
                .Default(false)
                .Help("Enable optimized X86_64 specific stpcpy() library function");
            if (Symbols.X8664Stpcpy.Value)
            {
                Symbols.LibcArchStpcpy.Value = true;
            }

            X8664Stpncpy = this.Config<bool>("X86_64_STPNCPY")
                .Prompt("Enable optimized stpncpy() for X86_64")
                .Default(false)
                .Help("Enable optimized X86_64 specific stpncpy() library function");
            if (Symbols.X8664Stpncpy.Value)
            {
                Symbols.LibcArchStpncpy.Value = true;
            }

            X8664Strcat = this.Config<bool>("X86_64_STRCAT")
                .Prompt("Enable optimized strcat() for X86_64")
                .Default(false)
                .Help("Enable optimized X86_64 specific strcat() library function");
            if (Symbols.X8664Strcat.Value)
            {
                Symbols.LibcArchStrcat.Value = true;
            }

            if (Symbols.ArchHaveSsse3.Value)
            {
                X8664Strcmp = this.Config<bool>("X86_64_STRCMP")
                    .Prompt("Enable optimized strcmp() for X86_64")
                    .Default(false)
                    .Help("Enable optimized X86_64 specific strcmp() library function");
                if (Symbols.X8664Strcmp.Value)
                {
                    Symbols.LibcArchStrcmp.Value = true;
                }
            }

            if (Symbols.ArchHaveSsse3.Value)
            {
                X8664Strncmp = this.Config<bool>("X86_64_STRNCMP")
                    .Prompt("Enable optimized strncmp() for X86_64")
                    .Default(false)
                    .Help("Enable optimized X86_64 specific strncmp() library function");
                if (Symbols.X8664Strncmp.Value)
                {
                    Symbols.LibcArchStrncmp.Value = true;
                }
            }

            X8664Strcpy = this.Config<bool>("X86_64_STRCPY")
                .Prompt("Enable optimized strcpy() for X86_64")
                .Default(false)
                .Help("Enable optimized X86_64 specific strcpy() library function");
            if (Symbols.X8664Strcpy.Value)
            {
                Symbols.LibcArchStrcpy.Value = true;
            }

            X8664Strlen = this.Config<bool>("X86_64_STRLEN")
                .Prompt("Enable optimized strlen() for X86_64")
                .Default(false)
                .Help("Enable optimized X86_64 specific strlen() library function");
            if (Symbols.X8664Strlen.Value)
            {
                Symbols.LibcArchStrlen.Value = true;
            }

            X8664Strncpy = this.Config<bool>("X86_64_STRNCPY")
                .Prompt("Enable optimized strncpy() for X86_64")
                .Default(false)
                .Help("Enable optimized X86_64 specific strncpy() library function");
            if (Symbols.X8664Strncpy.Value)
            {
                Symbols.LibcArchStrncpy.Value = true;
            }

            X8664Strncmp2 = this.Config<bool>("X86_64_STRNCMP")
                .Prompt("Enable optimized strncmp() for X86_64")
                .Default(false)
                .Help("Enable optimized X86_64 specific strncmp() library function");
            if (Symbols.X8664Strncmp.Value)
            {
                Symbols.LibcArchStrncmp.Value = true;
            }
        }
    }
}
