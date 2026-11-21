using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.X8664;

internal sealed class X8664Menu : Menu
{
    public enum X8664ChipSelection { Intel64Qemu, Intel64, X8664Custom }
    public enum ChooseX8664Unwinder { Pointer }
    public Config<bool> ArchIntel64 { get; private set; } = null!;
    public Choice<X8664ChipSelection> SelectedX8664ChipSelection { get; private set; } = null!;
    public Config<string> ArchChip { get; private set; } = null!;
    public Choice<ChooseX8664Unwinder> SelectedChooseX8664Unwinder { get; private set; } = null!;
    public Config<bool> ArchHaveMmx { get; private set; } = null!;
    public Config<bool> ArchHaveSse { get; private set; } = null!;
    public Config<bool> ArchHaveSse2 { get; private set; } = null!;
    public Config<bool> ArchHaveSse3 { get; private set; } = null!;
    public Config<bool> ArchHaveSsse3 { get; private set; } = null!;
    public Config<bool> ArchHaveSse41 { get; private set; } = null!;
    public Config<bool> ArchHaveSse42 { get; private set; } = null!;
    public Config<bool> ArchHaveSse4a { get; private set; } = null!;
    public Config<bool> ArchHaveFma { get; private set; } = null!;
    public Config<bool> ArchHaveAvx { get; private set; } = null!;
    public Config<bool> ArchHaveAvx512 { get; private set; } = null!;
    public Config<bool> ArchMultiboot1 { get; private set; } = null!;
    public Config<bool> ArchMultiboot2 { get; private set; } = null!;
    public Config<bool> Multboot2FbTerm { get; private set; } = null!;
    public Config<bool> Multboot2Fb { get; private set; } = null!;
    public Config<int> Multboot2FbWidth { get; private set; } = null!;
    public Config<int> Multboot2FbHeight { get; private set; } = null!;
    public Config<int> Multboot2FbDeepth { get; private set; } = null!;
    public Config<bool> ArchPvhboot { get; private set; } = null!;

    internal X8664Menu()
    {
        if (Symbols.ArchX8664.Value)
        {
            this.Comment("x86_64 Configuration Options");

            ArchIntel64 = this.Config<bool>("ARCH_INTEL64")
                .Prompt("Intel x86_64")
                .Help("Intel x86_64 architecture");
            if (Symbols.ArchIntel64.Value)
            {
                Symbols.ArchHaveMmu.Value = true;
                Symbols.ArchUseMmu.Value = true;
                Symbols.ArchHaveAddrenv.Value = true;
                Symbols.ArchNeedAddrenvMapping.Value = true;
                Symbols.ArchHaveElfExecutable.Value = true;
                Symbols.ArchHaveTickless.Value = true;
                Symbols.ArchHaveStackcheck.Value = true;
                Symbols.ArchHaveRng.Value = true;
                Symbols.ArchHaveReset.Value = true;
                Symbols.ArchHaveMmx.Value = true;
                Symbols.ArchHaveSse.Value = true;
                Symbols.ArchHaveSse2.Value = true;
                Symbols.ArchHaveSse3.Value = true;
                Symbols.ArchHaveSsse3.Value = true;
                Symbols.ArchHaveSse41.Value = true;
                Symbols.ArchHaveSse42.Value = true;
                Symbols.ArchHaveSse4a.Value = true;
                if (Symbols.ArchX8664HaveXsave.Value)
                {
                    Symbols.ArchHaveFma.Value = true;
                }
                if (Symbols.ArchX8664HaveXsave.Value)
                {
                    Symbols.ArchHaveAvx.Value = true;
                }
                if (Symbols.ArchX8664HaveXsave.Value)
                {
                    Symbols.ArchHaveAvx512.Value = true;
                }
                Symbols.ArchIcache.Value = true;
                Symbols.ArchDcache.Value = true;
                Symbols.ArchHaveIrqtrigger.Value = true;
                Symbols.ArchHaveDebug.Value = true;
            }

            SelectedX8664ChipSelection = this.Choice<X8664ChipSelection>(choice =>
            {
                choice.Prompt("x86_64 chip selection");
                choice.Default(X8664ChipSelection.Intel64Qemu);

                choice.Option(X8664ChipSelection.Intel64Qemu, "ARCH_CHIP_INTEL64_QEMU", "QEMU x86_64 chip")
                    .Help("Select this option when building NuttX to run on QEMU x86_64\nvirtual machine emulator. This configuration is primarily used\nfor development, testing, and debugging purposes. Choose this\nif you plan to use 'qemu-system-x86_64' to run the NuttX image.");
                if (choice.Is(X8664ChipSelection.Intel64Qemu))
                {
                    Symbols.ArchIntel64.Value = true;
                }

                choice.Option(X8664ChipSelection.Intel64, "ARCH_CHIP_INTEL64", "Intel64 x86_64 chip")
                    .Help("Select this option when building NuttX to run on real Intel64\nx86_64 hardware platforms. This includes modern Intel processors\nwith 64-bit architecture support. Choose this for physical Intel\nservers, workstations, or embedded x86_64 systems.");
                if (choice.Is(X8664ChipSelection.Intel64))
                {
                    Symbols.ArchIntel64.Value = true;
                }

                choice.Option(X8664ChipSelection.X8664Custom, "ARCH_CHIP_X86_64_CUSTOM", "Custom x86_64 chip")
                    .Help("Select this option if there is no directory for the chip under arch/x86_64/src/.");
            });

            ArchChip = this.Config<string>("ARCH_CHIP")
                .Default("qemu", when: () => SelectedX8664ChipSelection.Is(X8664ChipSelection.Intel64Qemu))
                .Default("intel64", when: () => SelectedX8664ChipSelection.Is(X8664ChipSelection.Intel64));

            if (Symbols.SchedBacktrace.Value)
            {
                SelectedChooseX8664Unwinder = this.Choice<ChooseX8664Unwinder>(choice =>
                {
                    choice.Prompt("Choose x86_64 unwinder");
                    choice.Default(ChooseX8664Unwinder.Pointer);
                    choice.Help("This determines which method will be used for unwinding nuttx stack\ntraces for debug.");

                    choice.Option(ChooseX8664Unwinder.Pointer, "X86_64_UNWINDER_FRAME_POINTER", "Frame pointer unwinder")
                        .Help("This option enables the frame pointer unwinder for unwinding\nnuttx stack traces.");
                    if (choice.Is(ChooseX8664Unwinder.Pointer))
                    {
                        Symbols.FramePointer.Value = true;
                    }
                });
            }

            ArchHaveMmx = this.Config<bool>("ARCH_HAVE_MMX")
                .Default(false);

            ArchHaveSse = this.Config<bool>("ARCH_HAVE_SSE")
                .Default(true);

            ArchHaveSse2 = this.Config<bool>("ARCH_HAVE_SSE2")
                .Default(true);

            ArchHaveSse3 = this.Config<bool>("ARCH_HAVE_SSE3")
                .Default(false);

            ArchHaveSsse3 = this.Config<bool>("ARCH_HAVE_SSSE3")
                .Default(false);

            ArchHaveSse41 = this.Config<bool>("ARCH_HAVE_SSE41")
                .Default(false);

            ArchHaveSse42 = this.Config<bool>("ARCH_HAVE_SSE42")
                .Default(false);

            ArchHaveSse4a = this.Config<bool>("ARCH_HAVE_SSE4A")
                .Default(false);

            ArchHaveFma = this.Config<bool>("ARCH_HAVE_FMA")
                .Default(false);

            ArchHaveAvx = this.Config<bool>("ARCH_HAVE_AVX")
                .Default(false);

            ArchHaveAvx512 = this.Config<bool>("ARCH_HAVE_AVX512")
                .Default(false);

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.X8664.Src.Common.CommonMenu>();

            if (ArchIntel64.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.X8664.Src.Intel64.Intel64Menu>();
            }

            if (SelectedX8664ChipSelection.Is(X8664ChipSelection.Intel64Qemu))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.X8664.Src.Qemu.QemuMenu>();
            }

            ArchMultiboot1 = this.Config<bool>("ARCH_MULTIBOOT1")
                .Prompt("Enable ELF32/Multiboot1")
                .Default(false)
                .Help("This enables generating `nuttx32` and allows x86 QEMU\n`-kernel` boot in multiboot1 protocol.");

            ArchMultiboot2 = this.Config<bool>("ARCH_MULTIBOOT2")
                .Prompt("Append multiboot2 header")
                .Default(true)
                .Help("Include a multiboot2 header.  This also provides information to the\nsystem to enable certain features like the low level framebuffer.");

            if (ArchMultiboot2.Value)
            {
                if (Symbols.Nxfonts.Value && Symbols.Multboot2Fb.Value)
                {
                    Multboot2FbTerm = this.Config<bool>("MULTBOOT2_FB_TERM")
                        .Prompt("Multiboot2 framebuffer terminal")
                        .Default(false)
                        .Help("Enable a framebuffer terminal for early debug printing");
                }

                Multboot2Fb = this.Config<bool>("MULTBOOT2_FB")
                    .Prompt("Multiboot2 framebuffer")
                    .Default(false)
                    .Help("Enable a framebuffer support");

                if (Multboot2Fb.Value)
                {
                    Multboot2FbWidth = this.Config<int>("MULTBOOT2_FB_WIDTH")
                        .Prompt("Multiboot2 framebuffer width")
                        .Default(1024)
                        .Help("Requested framebuffer width");

                    Multboot2FbHeight = this.Config<int>("MULTBOOT2_FB_HEIGHT")
                        .Prompt("Multiboot2 framebuffer height")
                        .Default(768)
                        .Help("Requested framebuffer height");

                    Multboot2FbDeepth = this.Config<int>("MULTBOOT2_FB_DEEPTH")
                        .Prompt("Multiboot2 framebuffer deepth")
                        .Default(32)
                        .Help("Requested framebuffer deepth");
                }
            }

            ArchPvhboot = this.Config<bool>("ARCH_PVHBOOT")
                .Prompt("Append Xen PVH ELF Note")
                .Default(true)
                .Help("This allows x86 QEMU `-kernel` boot in PVH protocol.");
        }
    }
}
