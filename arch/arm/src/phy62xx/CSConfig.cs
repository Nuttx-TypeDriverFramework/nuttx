using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Phy62xx;

internal sealed class Phy62xxMenu : Menu
{
    public enum OnlyPhy6222ChipSelection { Phy6222 }
    public Choice<OnlyPhy6222ChipSelection> SelectedOnlyPhy6222ChipSelection { get; private set; } = null!;
    public Config<bool> Phy6222Ble { get; private set; } = null!;
    public Config<bool> PhyplusStub { get; private set; } = null!;

    internal Phy62xxMenu()
    {
        this.Comment("PHY62xx Configuration Options");

        if (Symbols.ArchChipPhy62xx.Value)
        {
            SelectedOnlyPhy6222ChipSelection = this.Choice<OnlyPhy6222ChipSelection>(choice =>
            {
                choice.Prompt("only PHY 6222 Chip Selection");
                choice.Default(OnlyPhy6222ChipSelection.Phy6222);

                choice.Option(OnlyPhy6222ChipSelection.Phy6222, "ARCH_CHIP_PHY6222", "PHY6222");
            });
        }

        Phy6222Ble = this.Config<bool>("PHY6222_BLE")
            .Prompt("Enable ble")
            .Default(false);

        PhyplusStub = this.Config<bool>("PHYPLUS_STUB")
            .Prompt("Enable phyplus stub")
            .Default(true);
    }
}
