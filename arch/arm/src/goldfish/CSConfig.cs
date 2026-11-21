using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Goldfish;

internal sealed class GoldfishMenu : Menu
{
    public GoldfishVirtChipSelectionMenu VirtChipSelection { get; private set; } = null!;
    public Config<bool> ArchChipGoldfishTrustzone { get; private set; } = null!;

    internal GoldfishMenu()
    {
        if (Symbols.ArchChipGoldfishArm.Value)
        {
            VirtChipSelection = this.Add(new GoldfishVirtChipSelectionMenu());

            ArchChipGoldfishTrustzone = this.Config<bool>("ARCH_CHIP_GOLDFISH_TRUSTZONE")
                .Prompt("Enable Arm Security Extensions (TrustZone)")
                .Default(false)
                .Help("Doc: https://qemu-project.gitlab.io/qemu/system/arm/virt.html\nshows that set secure=on/of can emulating a guest CPU which\nimplements the Arm Security Extensions (TrustZone).\nThe default is off. And this config can enable/disable\nTrustZone in qemu chip.");
            if (Symbols.ArchChipGoldfishTrustzone.Value)
            {
                Symbols.ArchHaveTrustzone.Value = true;
            }
        }
    }
}

internal sealed class GoldfishVirtChipSelectionMenu : Menu
{
    public enum GoldfishCoreConfiguration { Cortexa7 }
    public Choice<GoldfishCoreConfiguration> SelectedGoldfishCoreConfiguration { get; private set; } = null!;

    internal GoldfishVirtChipSelectionMenu() : base("Goldfish Virt Chip Selection")
    {
        SelectedGoldfishCoreConfiguration = this.Choice<GoldfishCoreConfiguration>(choice =>
        {
            choice.Prompt("Goldfish Core Configuration");
            choice.Default(GoldfishCoreConfiguration.Cortexa7);

            choice.Option(GoldfishCoreConfiguration.Cortexa7, "ARCH_CHIP_GOLDFISH_CORTEXA7", "Goldfish virtual Processor (cortex-a7)");
            if (choice.Is(GoldfishCoreConfiguration.Cortexa7))
            {
                Symbols.ArchCortexa7.Value = true;
                Symbols.ArchHaveAddrenv.Value = true;
                Symbols.ArchHaveElfExecutable.Value = true;
                Symbols.ArchHaveLowvectors.Value = true;
                Symbols.ArchHaveMulticpu.Value = true;
                Symbols.ArchNeedAddrenvMapping.Value = true;
                Symbols.Armv7aHaveGicv2.Value = true;
                Symbols.Armv7aHaveGtm.Value = true;
                Symbols.Armv7aHavePtm.Value = true;
            }
        });
    }
}
