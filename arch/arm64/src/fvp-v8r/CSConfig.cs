using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm64.Src.FvpV8r;

internal sealed class FvpV8rMenu : Menu
{
    public FvpV8rFvpARMv8RVirtChipSelectionMenu FvpARMv8RVirtChipSelection { get; private set; } = null!;

    internal FvpV8rMenu()
    {
        if (Symbols.ArchChipFvpArmv8r.Value)
        {
            FvpARMv8RVirtChipSelection = this.Add(new FvpV8rFvpARMv8RVirtChipSelectionMenu());
        }
    }
}

internal sealed class FvpV8rFvpARMv8RVirtChipSelectionMenu : Menu
{
    public enum FvpCoreConfiguration { R82 }
    public Choice<FvpCoreConfiguration> SelectedFvpCoreConfiguration { get; private set; } = null!;

    internal FvpV8rFvpARMv8RVirtChipSelectionMenu() : base("FVP ARMv8-R Virt Chip Selection")
    {
        SelectedFvpCoreConfiguration = this.Choice<FvpCoreConfiguration>(choice =>
        {
            choice.Prompt("FVP Core Configuration");
            choice.Default(FvpCoreConfiguration.R82);

            choice.Option(FvpCoreConfiguration.R82, "ARCH_CHIP_FVP_R82", "FVP virtual Processor (Cortex-r82)");
            if (choice.Is(FvpCoreConfiguration.R82))
            {
                Symbols.ArchHaveMulticpu.Value = true;
                Symbols.ArchSetVmpidrEl2.Value = true;
            }
        });
    }
}
