using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Z80.Src.Z80;

internal sealed class Z80Menu : Menu
{
    public enum ToolchainSelection { Sdcc }
    public Choice<ToolchainSelection> SelectedToolchainSelection { get; private set; } = null!;
    public Config<Hex> LinkerHomeArea { get; private set; } = null!;
    public Config<Hex> LinkerCodeArea { get; private set; } = null!;
    public Config<Hex> LinkerDataArea { get; private set; } = null!;
    public Config<bool> LinkerRomAt0000 { get; private set; } = null!;
    public Config<bool> ArchHavehead { get; private set; } = null!;

    internal Z80Menu()
    {
        if (Symbols.ArchChipZ80.Value)
        {
            SelectedToolchainSelection = this.Choice<ToolchainSelection>(choice =>
            {
                choice.Prompt("Toolchain Selection");
                choice.Default(ToolchainSelection.Sdcc);

                choice.Option(ToolchainSelection.Sdcc, "Z80_TOOLCHAIN_SDCC", "Win32, SDCC for Linux, macOS, or Cygwin");
            });

            LinkerHomeArea = this.Config<Hex>("LINKER_HOME_AREA")
                .Prompt("Start of _HOME area")
                .Default(static () => RuleValue.From("0x0000"))
                .Help("Start of the linker HOME area.  Default: 0x0000");

            LinkerCodeArea = this.Config<Hex>("LINKER_CODE_AREA")
                .Prompt("Start of _CODE area")
                .Default(static () => RuleValue.From("0x0200"))
                .Help("Start of the linker _CODE area.  Default: 0x0200");

            LinkerDataArea = this.Config<Hex>("LINKER_DATA_AREA")
                .Prompt("Start of _DATA area")
                .Default(static () => RuleValue.From("0x8000"))
                .Help("Start of the linker _DATA area.  Default: 0x8000");

            LinkerRomAt0000 = this.Config<bool>("LINKER_ROM_AT_0000")
                .Prompt("ROM at 0x0000")
                .Default(false)
                .Help("Some architectures may have ROM located at address zero.  In this\ncase, a special version of the \"head\" file must be used.");

            ArchHavehead = this.Config<bool>("ARCH_HAVEHEAD")
                .Prompt("Board-specific Head File")
                .Default(false)
                .Help("Use a board-specific version of the \"head\" file in the\nboards/z80/z80/<board-name>/src directory");
        }
    }
}
