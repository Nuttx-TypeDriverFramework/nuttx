using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Z80;

internal sealed class Z80Menu : Menu
{
    public enum ZiLOG8BitMcu { Z80, Z180, Ez80, Z8, Z80Custom }
    public Choice<ZiLOG8BitMcu> SelectedZiLOG8BitMcu { get; private set; } = null!;
    public Config<string> ArchChip { get; private set; } = null!;

    internal Z80Menu()
    {
        if (Symbols.ArchZ80.Value)
        {
            SelectedZiLOG8BitMcu = this.Choice<ZiLOG8BitMcu>(choice =>
            {
                choice.Prompt("ZiLOG 8-bit MCU");
                choice.Default(ZiLOG8BitMcu.Z80);

                choice.Option(ZiLOG8BitMcu.Z80, "ARCH_CHIP_Z80", "Classic z80")
                    .Help("Classic ZiLOG z80 chip");
                if (choice.Is(ZiLOG8BitMcu.Z80))
                {
                    Symbols.ArchNointc.Value = true;
                    Symbols.MmSmall.Value = true;
                }

                choice.Option(ZiLOG8BitMcu.Z180, "ARCH_CHIP_Z180", "z180 Family")
                    .Help("ZiLOG z80 architecture with MMU");
                if (choice.Is(ZiLOG8BitMcu.Z180))
                {
                    Symbols.MmSmall.Value = true;
                    Symbols.ArchNointc.Value = true;
                    Symbols.ArchHaveAddrenv.Value = true;
                    Symbols.ArchAddrenv.Value = true;
                }

                choice.Option(ZiLOG8BitMcu.Ez80, "ARCH_CHIP_EZ80", "eZ80 Family (ez80 Acclaim)")
                    .Help("ZiLOG z80 architecture with 24-bit addressability");
                if (choice.Is(ZiLOG8BitMcu.Ez80))
                {
                    if (Symbols.WindowsCygwin.Value)
                    {
                        Symbols.CygwinWintool.Value = true;
                    }
                    if (Symbols.Ez80Z80mode.Raw)
                    {
                        Symbols.MmSmall.Value = true;
                    }
                    Symbols.ArchHavePhy.Value = true;
                }

                choice.Option(ZiLOG8BitMcu.Z8, "ARCH_CHIP_Z8", "z8 Family")
                    .Help("ZiLOG z8 architecture");
                if (choice.Is(ZiLOG8BitMcu.Z8))
                {
                    if (Symbols.WindowsCygwin.Value)
                    {
                        Symbols.CygwinWintool.Value = true;
                    }
                    Symbols.MmSmall.Value = true;
                    Symbols.EndianBig.Value = true;
                }

                choice.Option(ZiLOG8BitMcu.Z80Custom, "ARCH_CHIP_Z80_CUSTOM", "Custom Z80 chip")
                    .Help("Select this option if there is no directory for the chip under arch/z80/src/.");
                if (choice.Is(ZiLOG8BitMcu.Z80Custom))
                {
                    Symbols.ArchChipCustom.Value = true;
                }
            });

            ArchChip = this.Config<string>("ARCH_CHIP")
                .Default("z80", when: () => SelectedZiLOG8BitMcu.Is(ZiLOG8BitMcu.Z80))
                .Default("z180", when: () => SelectedZiLOG8BitMcu.Is(ZiLOG8BitMcu.Z180))
                .Default("z8", when: () => SelectedZiLOG8BitMcu.Is(ZiLOG8BitMcu.Z8))
                .Default("ez80", when: () => SelectedZiLOG8BitMcu.Is(ZiLOG8BitMcu.Ez80));

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Z80.Src.Common.CommonMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Z80.Src.Z80.Z80Menu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Z80.Src.Z180.Z180Menu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Z80.Src.Z8.Z8Menu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Z80.Src.Ez80.Ez80Menu>();
        }
    }
}
