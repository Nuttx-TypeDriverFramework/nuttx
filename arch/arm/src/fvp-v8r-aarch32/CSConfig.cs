using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.FvpV8rAarch32;

internal sealed class FvpV8rAarch32Menu : Menu
{
    public FvpV8rAarch32FvpARMv8RVirtChipSelectionMenu FvpARMv8RVirtChipSelection { get; private set; } = null!;

    internal FvpV8rAarch32Menu()
    {
        if (Symbols.ArchChipFvpArmv8rAarch32.Value)
        {
            FvpARMv8RVirtChipSelection = this.Add(new FvpV8rAarch32FvpARMv8RVirtChipSelectionMenu());
        }
    }
}

internal sealed class FvpV8rAarch32FvpARMv8RVirtChipSelectionMenu : Menu
{
    public enum FvpCoreConfiguration { R52 }
    public Choice<FvpCoreConfiguration> SelectedFvpCoreConfiguration { get; private set; } = null!;

    internal FvpV8rAarch32FvpARMv8RVirtChipSelectionMenu() : base("FVP ARMv8-R Virt Chip Selection")
    {
        SelectedFvpCoreConfiguration = this.Choice<FvpCoreConfiguration>(choice =>
        {
            choice.Prompt("FVP Core Configuration");
            choice.Default(FvpCoreConfiguration.R52);

            choice.Option(FvpCoreConfiguration.R52, "ARCH_CHIP_FVP_R52", "FVP virtual Processor (Cortex-r52)");
            if (choice.Is(FvpCoreConfiguration.R52))
            {
                Symbols.Armv8rHaveGicv3.Value = true;
            }
        });
    }
}
