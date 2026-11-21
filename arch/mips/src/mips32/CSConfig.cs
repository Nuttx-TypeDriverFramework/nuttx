using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Mips.Src.Mips32;

internal sealed class Mips32Menu : Menu
{
    public enum ToolchainSelection { GnuElf, MicrochiplXc32, Microchipl, MicrochiplLite, MicrochipwXc32, Microchipw, MicrochipwLite, Microchipopenl, Pinguinow, Pinguinol, SourceryCodebenchLite }
    public Choice<ToolchainSelection> SelectedToolchainSelection { get; private set; } = null!;
    public Config<bool> Mips32ToolchainMicrochipXc32Licensed { get; private set; } = null!;
    public Config<bool> Mips32Framepointer { get; private set; } = null!;
    public Config<bool> Mips32HaveIcache { get; private set; } = null!;
    public Config<bool> Mips32HaveDcache { get; private set; } = null!;
    public Config<bool> Mips32Icache { get; private set; } = null!;
    public Config<int> Mips32IcacheSize { get; private set; } = null!;
    public Config<int> Mips32IlineSize { get; private set; } = null!;
    public Config<Hex> Mips32Kseg0Ibase { get; private set; } = null!;
    public Config<bool> Mips32Dcache { get; private set; } = null!;
    public Config<int> Mips32DcacheSize { get; private set; } = null!;
    public Config<int> Mips32DlineSize { get; private set; } = null!;
    public Config<Hex> Mips32Kseg0Dbase { get; private set; } = null!;
    public Config<bool> Mips32CacheAutoinfo { get; private set; } = null!;

    internal Mips32Menu()
    {
        if (Symbols.ArchMips32.Value)
        {
            this.Comment("MIPS32 Configuration Options");

            SelectedToolchainSelection = this.Choice<ToolchainSelection>(choice =>
            {
                choice.Prompt("Toolchain Selection");
                choice.Default(ToolchainSelection.MicrochipwLite, when: static () => Symbols.ToolchainWindows.Value);
                choice.Default(ToolchainSelection.GnuElf, when: static () => !Symbols.ToolchainWindows.Value);

                choice.Option(ToolchainSelection.GnuElf, "MIPS32_TOOLCHAIN_GNU_ELF", "Generic GNU ELF toolchain")
                    .Help("This option should work for any modern GNU toolchain (GCC 4.5 or newer)\nconfigured for mips32-elf.");
                if (choice.Is(ToolchainSelection.GnuElf))
                {
                    Symbols.ArchToolchainGnu.Value = true;
                }

                if (Symbols.HostLinux.Value)
                {
                    choice.Option(ToolchainSelection.MicrochiplXc32, "MIPS32_TOOLCHAIN_MICROCHIPL_XC32", "Microchip XC32 toolchain under Linux");
                    if (choice.Is(ToolchainSelection.MicrochiplXc32))
                    {
                        Symbols.ArchToolchainGnu.Value = true;
                    }
                }

                if (Symbols.HostLinux.Value)
                {
                    choice.Option(ToolchainSelection.Microchipl, "MIPS32_TOOLCHAIN_MICROCHIPL", "Microchip C32 toolchain under Linux");
                    if (choice.Is(ToolchainSelection.Microchipl))
                    {
                        Symbols.ArchToolchainGnu.Value = true;
                    }
                }

                if (Symbols.HostLinux.Value)
                {
                    choice.Option(ToolchainSelection.MicrochiplLite, "MIPS32_TOOLCHAIN_MICROCHIPL_LITE", "Microchip C32 toolchain under Linux (Lite edition)");
                    if (choice.Is(ToolchainSelection.MicrochiplLite))
                    {
                        Symbols.ArchToolchainGnu.Value = true;
                    }
                }

                if (Symbols.ToolchainWindows.Value)
                {
                    choice.Option(ToolchainSelection.MicrochipwXc32, "MIPS32_TOOLCHAIN_MICROCHIPW_XC32", "Microchip XC32 toolchain under Windows");
                    if (choice.Is(ToolchainSelection.MicrochipwXc32))
                    {
                        if (Symbols.WindowsCygwin.Value)
                        {
                            Symbols.CygwinWintool.Value = true;
                        }
                        Symbols.ArchToolchainGnu.Value = true;
                    }
                }

                if (Symbols.ToolchainWindows.Value)
                {
                    choice.Option(ToolchainSelection.Microchipw, "MIPS32_TOOLCHAIN_MICROCHIPW", "Microchip C32 toolchain under Windows");
                    if (choice.Is(ToolchainSelection.Microchipw))
                    {
                        if (Symbols.WindowsCygwin.Value)
                        {
                            Symbols.CygwinWintool.Value = true;
                        }
                        Symbols.ArchToolchainGnu.Value = true;
                    }
                }

                if (Symbols.ToolchainWindows.Value)
                {
                    choice.Option(ToolchainSelection.MicrochipwLite, "MIPS32_TOOLCHAIN_MICROCHIPW_LITE", "Microchip C32 toolchain under Windows (Lite edition)");
                    if (choice.Is(ToolchainSelection.MicrochipwLite))
                    {
                        if (Symbols.WindowsCygwin.Value)
                        {
                            Symbols.CygwinWintool.Value = true;
                        }
                        Symbols.ArchToolchainGnu.Value = true;
                    }
                }

                if (Symbols.HostLinux.Value)
                {
                    choice.Option(ToolchainSelection.Microchipopenl, "MIPS32_TOOLCHAIN_MICROCHIPOPENL", "microchipOpen toolchain under Linux");
                    if (choice.Is(ToolchainSelection.Microchipopenl))
                    {
                        Symbols.ArchToolchainGnu.Value = true;
                    }
                }

                if (Symbols.ToolchainWindows.Value)
                {
                    choice.Option(ToolchainSelection.Pinguinow, "MIPS32_TOOLCHAIN_PINGUINOW", "Pinguino mips-elf toolchain under Windows");
                    if (choice.Is(ToolchainSelection.Pinguinow))
                    {
                        if (Symbols.WindowsCygwin.Value)
                        {
                            Symbols.CygwinWintool.Value = true;
                        }
                        Symbols.ArchToolchainGnu.Value = true;
                    }
                }

                if (Symbols.HostLinux.Value || Symbols.HostMacos.Value)
                {
                    choice.Option(ToolchainSelection.Pinguinol, "MIPS32_TOOLCHAIN_PINGUINOL", "Pinguino mips-elf toolchain under macOS or Linux");
                    if (choice.Is(ToolchainSelection.Pinguinol))
                    {
                        Symbols.ArchToolchainGnu.Value = true;
                    }
                }

                if (Symbols.HostLinux.Value)
                {
                    choice.Option(ToolchainSelection.SourceryCodebenchLite, "MIPS32_TOOLCHAIN_SOURCERY_CODEBENCH_LITE", "Sourcery CodeBench Lite for MIPS ELF toolchain under Linux");
                    if (choice.Is(ToolchainSelection.SourceryCodebenchLite))
                    {
                        Symbols.ArchToolchainGnu.Value = true;
                    }
                }
            });

            if (SelectedToolchainSelection.Is(ToolchainSelection.MicrochiplXc32) || SelectedToolchainSelection.Is(ToolchainSelection.MicrochipwXc32))
            {
                Mips32ToolchainMicrochipXc32Licensed = this.Config<bool>("MIPS32_TOOLCHAIN_MICROCHIP_XC32_LICENSED")
                    .Prompt("Licensed Microchip XC32 toolchain")
                    .Default(false)
                    .Help("The free, unlicensed XC32 compiler will not support either\noptimization or the microMIPs ISA.  If you are using a licensed,\nXC32 compiler then select this option so that the build system will\nsupport higher levels of optimization.");
            }

            if (Symbols.ArchHaveFork.Value)
            {
                Mips32Framepointer = this.Config<bool>("MIPS32_FRAMEPOINTER")
                    .Prompt("ABI Uses Frame Pointer")
                    .Default(false)
                    .Help("Register r30 may be a frame pointer in some ABIs.  Or may just be\nsaved register s8.  It makes a difference for fork handling.");
            }

            Mips32HaveIcache = this.Config<bool>("MIPS32_HAVE_ICACHE")
                .Default(false);

            Mips32HaveDcache = this.Config<bool>("MIPS32_HAVE_DCACHE")
                .Default(false);

            if (Mips32HaveIcache.Value)
            {
                Mips32Icache = this.Config<bool>("MIPS32_ICACHE")
                    .Prompt("Use I-Cache")
                    .Default(false)
                    .Help("Enable K0 I-Cache");
                if (Symbols.Mips32Icache.Value)
                {
                    Symbols.ArchIcache.Value = true;
                }
            }

            if (Mips32Icache.Value && !Symbols.Mips32CacheAutoinfo.Value)
            {
                Mips32IcacheSize = this.Config<int>("MIPS32_ICACHE_SIZE")
                    .Prompt("I-Cache Size")
                    .Default(16384)
                    .Help("Instruction cache size in bytes.");
            }

            if (Mips32Icache.Value && !Symbols.Mips32CacheAutoinfo.Value)
            {
                Mips32IlineSize = this.Config<int>("MIPS32_ILINE_SIZE")
                    .Prompt("I-Cache Line Size")
                    .Default(16)
                    .Help("Instruction cache line size.");
            }

            if (Mips32Icache.Value)
            {
                Mips32Kseg0Ibase = this.Config<Hex>("MIPS32_KSEG0_IBASE")
                    .Prompt("Instruction base address")
                    .Default(static () => RuleValue.From("0x9d000000"))
                    .Help("Instruction base address in KSEG0");
            }

            if (Mips32HaveDcache.Value)
            {
                Mips32Dcache = this.Config<bool>("MIPS32_DCACHE")
                    .Prompt("Use D-Cache")
                    .Default(false)
                    .Help("Enable K0 D-Cache");
                if (Symbols.Mips32Dcache.Value)
                {
                    Symbols.ArchDcache.Value = true;
                }
            }

            if (Mips32Dcache.Value && !Symbols.Mips32CacheAutoinfo.Value)
            {
                Mips32DcacheSize = this.Config<int>("MIPS32_DCACHE_SIZE")
                    .Prompt("D-Cache Size")
                    .Default(4096)
                    .Help("Data cache size in bytes.");
            }

            if (Mips32Dcache.Value && !Symbols.Mips32CacheAutoinfo.Value)
            {
                Mips32DlineSize = this.Config<int>("MIPS32_DLINE_SIZE")
                    .Prompt("D-Cache Line Size")
                    .Default(16)
                    .Help("Data cache line size.");
            }

            if (Mips32Dcache.Value)
            {
                Mips32Kseg0Dbase = this.Config<Hex>("MIPS32_KSEG0_DBASE")
                    .Prompt("Data base address")
                    .Default(static () => RuleValue.From("0x80000000"))
                    .Help("Data base address in KSEG0");
            }

            if (Mips32Icache.Value || Mips32Dcache.Value)
            {
                Mips32CacheAutoinfo = this.Config<bool>("MIPS32_CACHE_AUTOINFO")
                    .Prompt("Auto detect cache size")
                    .Default(false);
            }
        }
    }
}
