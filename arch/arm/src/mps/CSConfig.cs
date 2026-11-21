using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Mps;

internal sealed class MpsMenu : Menu
{
    public MpsChipSelectionMenu ChipSelection { get; private set; } = null!;

    internal MpsMenu()
    {
        if (Symbols.ArchChipMps.Value)
        {
            ChipSelection = this.Add(new MpsChipSelectionMenu());
        }
    }
}

internal sealed class MpsChipSelectionMenu : Menu
{
    public enum ArmMpsConfiguration { Mps2An386, Mps2An500, Mps2An521, Mps3An524, Mps3An547 }
    public Choice<ArmMpsConfiguration> SelectedArmMpsConfiguration { get; private set; } = null!;

    internal MpsChipSelectionMenu() : base("MPS Chip Selection")
    {
        SelectedArmMpsConfiguration = this.Choice<ArmMpsConfiguration>(choice =>
        {
            choice.Prompt("ARM MPS Configuration");
            choice.Default(ArmMpsConfiguration.Mps3An547);

            choice.Option(ArmMpsConfiguration.Mps2An386, "ARCH_CHIP_MPS2_AN386", "MPS2 AN386 Processor Cortexm4");
            if (choice.Is(ArmMpsConfiguration.Mps2An386))
            {
                Symbols.ArchCortexm4.Value = true;
                Symbols.ArchHaveMpu.Value = true;
                Symbols.ArmHaveMpuUnified.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.Armv7mHaveStackcheck.Value = true;
            }

            choice.Option(ArmMpsConfiguration.Mps2An500, "ARCH_CHIP_MPS2_AN500", "MPS2 AN500 Processor Cortexm7");
            if (choice.Is(ArmMpsConfiguration.Mps2An500))
            {
                Symbols.ArchCortexm7.Value = true;
                Symbols.ArchHaveMpu.Value = true;
                Symbols.ArmHaveMpuUnified.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.Armv7mHaveStackcheck.Value = true;
            }

            choice.Option(ArmMpsConfiguration.Mps2An521, "ARCH_CHIP_MPS2_AN521", "MPS2 AN521 Processor Cortexm33");
            if (choice.Is(ArmMpsConfiguration.Mps2An521))
            {
                Symbols.ArchCortexm33.Value = true;
                Symbols.ArchHaveMpu.Value = true;
                Symbols.ArmHaveMpuUnified.Value = true;
            }

            choice.Option(ArmMpsConfiguration.Mps3An524, "ARCH_CHIP_MPS3_AN524", "MPS3 AN524 Processor Cortexm33");
            if (choice.Is(ArmMpsConfiguration.Mps3An524))
            {
                Symbols.ArchCortexm33.Value = true;
            }

            choice.Option(ArmMpsConfiguration.Mps3An547, "ARCH_CHIP_MPS3_AN547", "MPS3 AN547 Processor Cortexm55");
            if (choice.Is(ArmMpsConfiguration.Mps3An547))
            {
                Symbols.ArchCortexm55.Value = true;
                Symbols.ArchHaveMpu.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArmHaveMve.Value = true;
                Symbols.ArchHaveTextHeap.Value = true;
                Symbols.ArchHaveDataHeap.Value = true;
            }
        });
    }
}
