using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Z80.Src.Z8;

internal sealed class Z8Menu : Menu
{
    public enum Z8ChipSelection { Z8f6403, Z8f6423 }
    public enum ZdsIiToolchainVersion { V500, V522 }
    public Config<bool> ArchChipZ8f640x { get; private set; } = null!;
    public Config<bool> ArchChipZ8f642x { get; private set; } = null!;
    public Choice<Z8ChipSelection> SelectedZ8ChipSelection { get; private set; } = null!;
    public Config<bool> Z8Uart0 { get; private set; } = null!;
    public Config<bool> Z8Uart1 { get; private set; } = null!;
    public Config<bool> Z8ToolchainZdsii { get; private set; } = null!;
    public Choice<ZdsIiToolchainVersion> SelectedZdsIiToolchainVersion { get; private set; } = null!;

    internal Z8Menu()
    {
        if (Symbols.ArchChipZ8.Value)
        {
            ArchChipZ8f640x = this.Config<bool>("ARCH_CHIP_Z8F640X");

            ArchChipZ8f642x = this.Config<bool>("ARCH_CHIP_Z8F642X");

            SelectedZ8ChipSelection = this.Choice<Z8ChipSelection>(choice =>
            {
                choice.Prompt("z8 Chip Selection");
                choice.Default(Z8ChipSelection.Z8f6403);

                choice.Option(Z8ChipSelection.Z8f6403, "ARCH_CHIP_Z8F6403", "Z8F6403")
                    .Help("ZiLOG Z8F6403 (z8 Encore)");
                if (choice.Is(Z8ChipSelection.Z8f6403))
                {
                    Symbols.ArchChipZ8f640x.Value = true;
                }

                choice.Option(Z8ChipSelection.Z8f6423, "ARCH_CHIP_Z8F6423", "Z8F6423")
                    .Help("ZiLOG Z8F6423 (z8 Encore)");
                if (choice.Is(Z8ChipSelection.Z8f6423))
                {
                    Symbols.ArchChipZ8f642x.Value = true;
                }
            });

            Z8Uart0 = this.Config<bool>("Z8_UART0")
                .Default(true);
            if (Symbols.Z8Uart0.Value)
            {
                Symbols.Uart0Serialdriver.Value = true;
            }

            Z8Uart1 = this.Config<bool>("Z8_UART1")
                .Default(true);
            if (Symbols.Z8Uart1.Value)
            {
                Symbols.Uart1Serialdriver.Value = true;
            }

            Z8ToolchainZdsii = this.Config<bool>("Z8_TOOLCHAIN_ZDSII")
                .Default(static () => Symbols.ArchChipZ8.Value);

            SelectedZdsIiToolchainVersion = this.Choice<ZdsIiToolchainVersion>(choice =>
            {
                choice.Prompt("ZDS-II Toolchain version");
                choice.Default(ZdsIiToolchainVersion.V522);

                choice.Option(ZdsIiToolchainVersion.V500, "Z8_ZDSII_V500", "ZDS-II 5.0.0");

                choice.Option(ZdsIiToolchainVersion.V522, "Z8_ZDSII_V522", "ZDS-II 5.2.2");
            });
        }
    }
}
