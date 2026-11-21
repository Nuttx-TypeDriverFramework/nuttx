using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Misoc.Src.Lm32;

internal sealed class Lm32Menu : Menu
{
    public enum ToolchainSelection { Buildroot, Gnu }
    public Choice<ToolchainSelection> SelectedToolchainSelection { get; private set; } = null!;

    internal Lm32Menu()
    {
        if (Symbols.ArchChipLm32.Value)
        {
            SelectedToolchainSelection = this.Choice<ToolchainSelection>(choice =>
            {
                choice.Prompt("Toolchain Selection");
                choice.Default(ToolchainSelection.Gnu);

                if (!Symbols.WindowsNative.Value)
                {
                    choice.Option(ToolchainSelection.Buildroot, "LM32_TOOLCHAIN_BUILDROOT", "Buildroot (Cygwin or Linux)");
                    if (choice.Is(ToolchainSelection.Buildroot))
                    {
                        Symbols.ArchToolchainGnu.Value = true;
                    }
                }

                choice.Option(ToolchainSelection.Gnu, "LM32_TOOLCHAIN_GNU", "Generic GNU toolchain")
                    .Help("This option should work for any modern GNU toolchain (GCC 4.5 or newer)\nconfigured for lm32-elf-.");
                if (choice.Is(ToolchainSelection.Gnu))
                {
                    Symbols.ArchToolchainGnu.Value = true;
                }
            });
        }
    }
}
