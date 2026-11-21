using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Avr.Src.Avr32;

internal sealed class Avr32Menu : Menu
{
    public enum Toolchain { Avrtoolsw, Avrtoolsl }
    public Choice<Toolchain> SelectedToolchain { get; private set; } = null!;

    internal Avr32Menu()
    {
        if (Symbols.ArchFamilyAvr32.Value)
        {
            this.Comment("AVR32 Configuration Options");

            SelectedToolchain = this.Choice<Toolchain>(choice =>
            {
                choice.Prompt("Toolchain");
                choice.Default(Toolchain.Avrtoolsw, when: static () => Symbols.ToolchainWindows.Value);
                choice.Default(Toolchain.Avrtoolsl, when: static () => Symbols.HostLinux.Value);

                if (Symbols.ToolchainWindows.Value)
                {
                    choice.Option(Toolchain.Avrtoolsw, "AVR32_AVRTOOLSW", "AVR tools for Windows");
                    if (choice.Is(Toolchain.Avrtoolsw))
                    {
                        if (Symbols.WindowsCygwin.Value)
                        {
                            Symbols.CygwinWintool.Value = true;
                        }
                    }
                }

                if (Symbols.HostLinux.Value)
                {
                    choice.Option(Toolchain.Avrtoolsl, "AVR32_AVRTOOLSL", "AVR tools for Linux");
                }
            });
        }
    }
}
