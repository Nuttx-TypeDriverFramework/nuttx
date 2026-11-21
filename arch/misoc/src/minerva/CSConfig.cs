using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Misoc.Src.Minerva;

internal sealed class MinervaMenu : Menu
{
    public enum ToolchainSelection { Buildroot, Gnu }
    public Choice<ToolchainSelection> SelectedToolchainSelection { get; private set; } = null!;

    internal MinervaMenu()
    {
        if (Symbols.ArchChipMinerva.Value)
        {
            SelectedToolchainSelection = this.Choice<ToolchainSelection>(choice =>
            {
                choice.Prompt("Toolchain Selection");
                choice.Default(ToolchainSelection.Gnu);

                if (!Symbols.WindowsNative.Value)
                {
                    choice.Option(ToolchainSelection.Buildroot, "MINERVA_TOOLCHAIN_BUILDROOT", "Buildroot (Cygwin or Linux)");
                    if (choice.Is(ToolchainSelection.Buildroot))
                    {
                        Symbols.ArchToolchainGnu.Value = true;
                    }
                }

                choice.Option(ToolchainSelection.Gnu, "MINERVA_TOOLCHAIN_GNU", "Generic GNU toolchain")
                    .Help("This option should work for any modern GNU toolchain (GCC 4.5 or newer)\nconfigured for risc64-elf-.");
                if (choice.Is(ToolchainSelection.Gnu))
                {
                    Symbols.ArchToolchainGnu.Value = true;
                }
            });
        }
    }
}
