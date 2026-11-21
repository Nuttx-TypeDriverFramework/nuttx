using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Or1k.Src.Mor1kx;

internal sealed class Mor1kxMenu : Menu
{
    public enum ToolchainSelection { Elf }
    public Choice<ToolchainSelection> SelectedToolchainSelection { get; private set; } = null!;
    public Mor1kxOpenRISCOptionsMenu OpenRISCOptions { get; private set; } = null!;

    internal Mor1kxMenu()
    {
        this.Comment("OpenRISC Configuration Options");

        SelectedToolchainSelection = this.Choice<ToolchainSelection>(choice =>
        {
            choice.Prompt("Toolchain Selection");
            choice.Default(ToolchainSelection.Elf);

            choice.Option(ToolchainSelection.Elf, "OR1K_TOOLCHAIN_GNU_ELF", "OpenRISC GNU ELF toolchain under Linux (or other POSIX environment)")
                .Help("OpenRISC GNU toolchain.");
        });

        OpenRISCOptions = this.Add(new Mor1kxOpenRISCOptionsMenu());
    }
}

internal sealed class Mor1kxOpenRISCOptionsMenu : Menu
{
    public Config<int> Or1kCpuFrequency { get; private set; } = null!;
    public Config<bool> Or1kIcache { get; private set; } = null!;
    public Config<bool> Or1kDcache { get; private set; } = null!;
    public Config<bool> Or1kMmu { get; private set; } = null!;

    internal Mor1kxOpenRISCOptionsMenu() : base("OpenRISC Options")
    {
        Or1kCpuFrequency = this.Config<int>("OR1K_CPU_FREQUENCY")
            .Prompt("CPU Clock Frequency")
            .Default(50000000);

        Or1kIcache = this.Config<bool>("OR1K_ICACHE")
            .Prompt("Enable Instruction Cache")
            .Default(false);
        if (Symbols.Or1kIcache.Value)
        {
            Symbols.ArchIcache.Value = true;
        }

        Or1kDcache = this.Config<bool>("OR1K_DCACHE")
            .Prompt("Enable Data Cache")
            .Default(false);
        if (Symbols.Or1kDcache.Value)
        {
            Symbols.ArchDcache.Value = true;
        }

        Or1kMmu = this.Config<bool>("OR1K_MMU")
            .Prompt("Enable MMU")
            .Default(false);
    }
}
