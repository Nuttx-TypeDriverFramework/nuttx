using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Avr.Src.Avr;

internal sealed class AvrMenu : Menu
{
    public enum Toolchain { WinavrToolchain, AtmelAvrToolchain, LinuxgccToolchain, CrosspackToolchain, BuildrootToolchain }
    public enum ConstVariablePlacement { ConstToRam, HasMemxPtr, ConstToFlmap }
    public Choice<Toolchain> SelectedToolchain { get; private set; } = null!;
    public Choice<ConstVariablePlacement> SelectedConstVariablePlacement { get; private set; } = null!;
    public Config<int> AvrFlmapRodataSize { get; private set; } = null!;
    public Config<int> AvrFlmapRodataOffset { get; private set; } = null!;
    public Config<bool> AvrHasRampz { get; private set; } = null!;
    public Config<bool> AvrHaveBoardFlmap { get; private set; } = null!;
    public Config<bool> AvrHaveFlmap { get; private set; } = null!;

    internal AvrMenu()
    {
        if (Symbols.ArchFamilyAvr.Value)
        {
            this.Comment("AVR Configuration Options");

            SelectedToolchain = this.Choice<Toolchain>(choice =>
            {
                choice.Prompt("Toolchain");
                choice.Default(Toolchain.WinavrToolchain, when: static () => Symbols.ToolchainWindows.Value);
                choice.Default(Toolchain.BuildrootToolchain, when: static () => Symbols.HostLinux.Value);
                choice.Default(Toolchain.CrosspackToolchain, when: static () => Symbols.HostMacos.Value);

                if (Symbols.ToolchainWindows.Value)
                {
                    choice.Option(Toolchain.WinavrToolchain, "AVR_WINAVR_TOOLCHAIN", "WinAVR")
                        .Help("For Cygwin development environment on Windows machines, you\ncan use WinAVR: http://sourceforge.net/projects/winavr/files/\n\nWARNING: There is an incompatible version of cygwin.dll in\nthe WinAVR/bin directory! Make sure that the path to the\ncorrect cygwin.dll file precedes the path to the WinAVR\nbinaries!");
                    if (choice.Is(Toolchain.WinavrToolchain))
                    {
                        if (Symbols.WindowsCygwin.Value)
                        {
                            Symbols.CygwinWintool.Value = true;
                        }
                    }
                }

                if (Symbols.ToolchainWindows.Value)
                {
                    choice.Option(Toolchain.AtmelAvrToolchain, "AVR_ATMEL_AVR_TOOLCHAIN", "Atmel AVR Toolchain")
                        .Help("Atmel provides GNU Toolchain for AVR development. It can\nbe obtained by installing Atmel Studio 6 and later or\nas standalone package from Atmel.");
                    if (choice.Is(Toolchain.AtmelAvrToolchain))
                    {
                        if (Symbols.WindowsCygwin.Value)
                        {
                            Symbols.CygwinWintool.Value = true;
                        }
                    }
                }

                if (Symbols.HostLinux.Value)
                {
                    choice.Option(Toolchain.LinuxgccToolchain, "AVR_LINUXGCC_TOOLCHAIN", "Linux GCC")
                        .Help("For Linux, there are widely available avr-gcc packages. On\nUbuntu, use: sudo apt-get install gcc-avr gdb-avr avr-libc\n\nNote that unlike other toolchains, this one is marked\nwith ARCH_TOOLCHAIN_GCC which in turn enables other GCC-\nand GNU-specific optimizations. One of them is removal\nof unused code sections by the linker.\n\nLinker script for the board must take this into account\nand flag unreferenced sections that need to be present\nin the compiled binary with a KEEP statement. Most notably,\nthis applies to .vectors section.");
                    if (choice.Is(Toolchain.LinuxgccToolchain))
                    {
                        Symbols.ArchToolchainGcc.Value = true;
                    }
                }

                if (Symbols.HostMacos.Value)
                {
                    choice.Option(Toolchain.CrosspackToolchain, "AVR_CROSSPACK_TOOLCHAIN", "CrossPack-AVR")
                        .Help("For macOS, the AVR CrossPack toolchain is supported:\nhttp://www.obdev.at/products/crosspack/index.html");
                }

                choice.Option(Toolchain.BuildrootToolchain, "AVR_BUILDROOT_TOOLCHAIN", "Buildroot")
                    .Help("There is a DIY buildroot version for the AVR boards here:\nhttp://sourceforge.net/projects/nuttx/files/buildroot/. See\nthe following section for details on building this toolchain.");
            });

            SelectedConstVariablePlacement = this.Choice<ConstVariablePlacement>(choice =>
            {
                choice.Prompt("Const variable placement");
                choice.Default(ConstVariablePlacement.ConstToFlmap, when: static () => Symbols.AvrHaveBoardFlmap.Value && Symbols.AvrHaveFlmap.Value);
                choice.Default(ConstVariablePlacement.HasMemxPtr, when: static () => Symbols.ArchDebugH.Value);
                choice.Default(ConstVariablePlacement.ConstToRam);

                choice.Option(ConstVariablePlacement.ConstToRam, "AVR_CONST_TO_RAM", "No special handling, copy to RAM")
                    .Help("Initialization code will copy const variables into RAM.\nThis is a standard option available for all compilers and it is\nfully supported in the kernel (because there are no special\nrequirements for such support.)\n\nMain disadvantage of this option is that it may severely reduce\nRAM available for the application and it may even be impossible\nto fit all data into the RAM.");

                if (SelectedToolchain.Is(Toolchain.AtmelAvrToolchain) || SelectedToolchain.Is(Toolchain.LinuxgccToolchain))
                {
                    choice.Option(ConstVariablePlacement.HasMemxPtr, "AVR_HAS_MEMX_PTR", "Mark const variables with __memx")
                        .Help("Enabling this option activates IOBJ and IPTR qualifiers\nfor pointers in the source code. Compiler will then be allowed\nto place constants into program memory without copying them to RAM,\nreducing amount of RAM needed to hold static data.\n\nThe compiler then extends pointers with these qualifiers enabled\nto 24bit length with highest bit set for data that reside in RAM.\nBased on this bit, it will then read the data using instructions\nappropriate for the underlying storage. As such, there is\na potentially significant performance tradeoff.\n\nAdditionally, if this is enabled, all constant strings used\nfor debugging and assertion are placed into program memory,\ncorresponding routines are then able to get them directly\nfrom there.\n\nNote that this doesn't allow the application to use program memory\npointers in arbitrary interaction with the kernel. Not all API\nfunctions have these qualifiers added to their parameters.");
                }

                if (Symbols.AvrHaveBoardFlmap.Value && Symbols.AvrHaveFlmap.Value)
                {
                    choice.Option(ConstVariablePlacement.ConstToFlmap, "AVR_CONST_TO_FLMAP", "Use memory-mapped access to flash")
                        .Help("Newer AVR chips - namely tinyAVR and AVR families - have (part of)\ntheir program memory (flash) mapped into data memory address space.\nThe mapping is limited to 32kB window.\n\nWith this option enabled, const variables are kept in the program\nmemory and no copy to RAM is done. Yet it is still possible to use\nsuch variables in any interaction with the kernel as they are\nvisible in data memory address space.\n\nNote that this option only triggers some basic configuration\nin the init function. It is the linker script of the board that needs\nto ensure variables are placed correctly.\n\nBeware that FLMAP bits in NVMCTRL.CTRLB I/O register which select\nthe segment of program memory to be mapped may not be changed freely\nby the application. If the application needs to change the mapping,\nit may only do so while observing these rules:\n\n1. No kernel function must be called until the original value\nis restored.\n\n2. Interrupts must be disabled for as long as the value is changed.");
                }
            });

            if (SelectedConstVariablePlacement.Is(ConstVariablePlacement.ConstToFlmap))
            {
                AvrFlmapRodataSize = this.Config<int>("AVR_FLMAP_RODATA_SIZE")
                    .Prompt("Size of .rodata FLMAP section")
                    .Default(4096)
                    .Help("Specify size of .rodata memory section, ie. the section that stores\nconst variables. This will be passed as a parameter to the linker\nto be used by the board's linker script.\n\nValue must be divisible by 512 and no more than 32 kilobytes\nis possible.");
            }

            if (SelectedConstVariablePlacement.Is(ConstVariablePlacement.ConstToFlmap))
            {
                AvrFlmapRodataOffset = this.Config<int>("AVR_FLMAP_RODATA_OFFSET")
                    .Prompt("Offset of .rodata FLMAP section")
                    .Default(0)
                    .Help("Specify size of memory block between end of the .rodata section\n(counting its full size as defined in AVR_FLMAP_RODATA_SIZE)\nand the end of flash.\n\nThis value is intended to leave the end of the flash unused,\npresumably for the purpose of placing APPDATA section in there\n(see the chip documentation for details about subdividing\nthe program flash to BOOT, APPCODE and APPDATA sections.)\n\nNote that this value is only passed to the linker to be used\nby the linker script - the script then needs to place\nthe .rodata section accordingly.\n\nValue must be divisible by 512 and no more than 31 kilobytes\nis possible. Sum of this value and AVR_FLMAP_RODATA_SIZE must\nalso not exceed 32kB.");
            }

            AvrHasRampz = this.Config<bool>("AVR_HAS_RAMPZ");

            AvrHaveBoardFlmap = this.Config<bool>("AVR_HAVE_BOARD_FLMAP")
                .Help("This configuration option is supposed to be selected by board's\nconfiguration if the board's linker script responds to __RODATA_SIZE__\nand __RODATA_OFFSET__ passed by the linker and if it configures\n.rodata section's size and position accordingly. Configuration\noptions that allow the user to configure values in these symbols\nare unlocked if this is set and if the chip has support\nfor memory-mapped flash");

            AvrHaveFlmap = this.Config<bool>("AVR_HAVE_FLMAP")
                .Help("This configuration option is set by chips that have (at least\nsome part of their) flash mapped into data memory address space.");
        }
    }
}
