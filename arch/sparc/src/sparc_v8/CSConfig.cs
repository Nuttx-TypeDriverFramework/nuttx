using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Sparc.Src.SparcV8;

internal sealed class SparcV8Menu : Menu
{
    public enum Toolchain { Buildroot, Coderedw }
    public Choice<Toolchain> SelectedToolchain { get; private set; } = null!;

    internal SparcV8Menu()
    {
        if (Symbols.ArchSparcV8.Value)
        {
            this.Comment("SPARC Configuration Options");

            SelectedToolchain = this.Choice<Toolchain>(choice =>
            {
                choice.Prompt("Toolchain");
                choice.Default(Toolchain.Coderedw, when: static () => Symbols.ToolchainWindows.Value);
                choice.Default(Toolchain.Buildroot, when: static () => !Symbols.ToolchainWindows.Value);

                if (!Symbols.WindowsNative.Value)
                {
                    choice.Option(Toolchain.Buildroot, "SPARC_TOOLCHAIN_BUILDROOT", "Buildroot (Cygwin or Linux)")
                        .Help("There is a buildroot version for the SPARC boards here:\nhttps://www.gaisler.com/anonftp/bcc/bin/linux/. See\nthe following section for details on building this toolchain.");
                    if (choice.Is(Toolchain.Buildroot))
                    {
                        Symbols.ArchToolchainGnu.Value = true;
                    }
                }

                if (Symbols.ToolchainWindows.Value)
                {
                    choice.Option(Toolchain.Coderedw, "SPARC_TOOLCHAIN_CODEREDW", "CodeRed for Windows")
                        .Help("none.");
                    if (choice.Is(Toolchain.Coderedw))
                    {
                        Symbols.ArchToolchainGnu.Value = true;
                    }
                }
            });
        }
    }
}
