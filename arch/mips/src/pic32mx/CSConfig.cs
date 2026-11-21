using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Mips.Src.Pic32mx;

internal sealed class Pic32mxMenu : Menu
{
    public enum Pic32mxChipSelection { Pic32mx110f016b, Pic32mx110f016c, Pic32mx110f016d, Pic32mx120f032b, Pic32mx120f032c, Pic32mx120f032d, Pic32mx130f064b, Pic32mx130f064c, Pic32mx130f064d, Pic32mx150f128b, Pic32mx150f128c, Pic32mx150f128d, Pic32mx210f016b, Pic32mx210f016c, Pic32mx210f016d, Pic32mx220f032b, Pic32mx220f032c, Pic32mx220f032d, Pic32mx230f064b, Pic32mx230f064c, Pic32mx230f064d, Pic32mx250f128b, Pic32mx250f128c, Pic32mx250f128d, Pic32mx320f032h, Pic32mx320f064h, Pic32mx320f128h, Pic32mx320f128l, Pic32mx340f128h, Pic32mx340f256h, Pic32mx340f512h, Pic32mx340f128l, Pic32mx360f256l, Pic32mx360f512l, Pic32mx420f032h, Pic32mx440f128h, Pic32mx440f128l, Pic32mx440f256h, Pic32mx440f512h, Pic32mx460f256l, Pic32mx460f512l, Pic32mx534f064h, Pic32mx534f064l, Pic32mx564f064h, Pic32mx564f064l, Pic32mx564f128h, Pic32mx564f128l, Pic32mx575f256h, Pic32mx575f256l, Pic32mx575f512h, Pic32mx575f512l, Pic32mx664f064h, Pic32mx664f064l, Pic32mx664f128h, Pic32mx664f128l, Pic32mx675f256h, Pic32mx675f256l, Pic32mx675f512h, Pic32mx675f512l, Pic32mx695f512h, Pic32mx695f512l, Pic32mx764f128h, Pic32mx764f128l, Pic32mx775f256h, Pic32mx775f256l, Pic32mx775f512h, Pic32mx775f512l, Pic32mx795f512h, Pic32mx795f512l }
    public Choice<Pic32mxChipSelection> SelectedPic32mxChipSelection { get; private set; } = null!;
    public Config<bool> ArchChipPic32mx1 { get; private set; } = null!;
    public Config<bool> ArchChipPic32mx2 { get; private set; } = null!;
    public Config<bool> ArchChipPic32mx3 { get; private set; } = null!;
    public Config<bool> ArchChipPic32mx4 { get; private set; } = null!;
    public Config<bool> ArchChipPic32mx5 { get; private set; } = null!;
    public Config<bool> ArchChipPic32mx6 { get; private set; } = null!;
    public Config<bool> ArchChipPic32mx7 { get; private set; } = null!;
    public Config<bool> Pic32mxMvec { get; private set; } = null!;
    public Config<bool> Pic32mxSpi { get; private set; } = null!;
    public Config<bool> Pic32mxT1 { get; private set; } = null!;
    public Pic32mxPeripheralSupportMenu PeripheralSupport { get; private set; } = null!;
    public Pic32mxPeripheralInterruptPrioritiesMenu PeripheralInterruptPriorities { get; private set; } = null!;
    public Config<bool> Pic32mxGpioirq { get; private set; } = null!;
    public Config<bool> Pic32mxJtagEnable { get; private set; } = null!;
    public Pic32mxSpiDriverConfigurationMenu SpiDriverConfiguration { get; private set; } = null!;
    public Pic32mxPhyEthernetDeviceDriverSettingsMenu PhyEthernetDeviceDriverSettings { get; private set; } = null!;
    public Pic32mxDeviceConfiguration0Devcfg0Menu DeviceConfiguration0Devcfg0 { get; private set; } = null!;
    public Pic32mxDeviceConfiguration1Devcfg1Menu DeviceConfiguration1Devcfg1 { get; private set; } = null!;
    public Pic32mxDeviceConfiguration3Devcfg3Menu DeviceConfiguration3Devcfg3 { get; private set; } = null!;

    internal Pic32mxMenu()
    {
        if (Symbols.ArchChipPic32mx.Value)
        {
            this.Comment("PIC32MX Configuration Options");

            SelectedPic32mxChipSelection = this.Choice<Pic32mxChipSelection>(choice =>
            {
                choice.Prompt("PIC32MX chip selection");
                choice.Default(Pic32mxChipSelection.Pic32mx460f512l);

                choice.Option(Pic32mxChipSelection.Pic32mx110f016b, "ARCH_CHIP_PIC32MX110F016B", "PIC32MX110F016B")
                    .Help("Microchip PIC32MX110F016B (MPS32 M4K)\nARCH_CHIP_PIC32MX1");
                if (choice.Is(Pic32mxChipSelection.Pic32mx110f016b))
                {
                    Symbols.ArchChipPic32mx1.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx110f016c, "ARCH_CHIP_PIC32MX110F016C", "PIC32MX110F016C")
                    .Help("Microchip PIC32MX110F016C (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx110f016c))
                {
                    Symbols.ArchChipPic32mx1.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx110f016d, "ARCH_CHIP_PIC32MX110F016D", "PIC32MX110F016D")
                    .Help("Microchip PIC32MX110F016D (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx110f016d))
                {
                    Symbols.ArchChipPic32mx1.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx120f032b, "ARCH_CHIP_PIC32MX120F032B", "PIC32MX120F032B")
                    .Help("Microchip PIC32MX120F032B (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx120f032b))
                {
                    Symbols.ArchChipPic32mx1.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx120f032c, "ARCH_CHIP_PIC32MX120F032C", "PIC32MX120F032C")
                    .Help("Microchip PIC32MX120F032C (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx120f032c))
                {
                    Symbols.ArchChipPic32mx1.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx120f032d, "ARCH_CHIP_PIC32MX120F032D", "PIC32MX120F032D")
                    .Help("Microchip PIC32MX120F032D (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx120f032d))
                {
                    Symbols.ArchChipPic32mx1.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx130f064b, "ARCH_CHIP_PIC32MX130F064B", "PIC32MX130F064B")
                    .Help("Microchip PIC32MX130F064B (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx130f064b))
                {
                    Symbols.ArchChipPic32mx1.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx130f064c, "ARCH_CHIP_PIC32MX130F064C", "PIC32MX130F064C")
                    .Help("Microchip PIC32MX130F064C (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx130f064c))
                {
                    Symbols.ArchChipPic32mx1.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx130f064d, "ARCH_CHIP_PIC32MX130F064D", "PIC32MX130F064D")
                    .Help("Microchip PIC32MX130F064D (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx130f064d))
                {
                    Symbols.ArchChipPic32mx1.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx150f128b, "ARCH_CHIP_PIC32MX150F128B", "PIC32MX150F128B")
                    .Help("Microchip PIC32MX150F128B (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx150f128b))
                {
                    Symbols.ArchChipPic32mx1.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx150f128c, "ARCH_CHIP_PIC32MX150F128C", "PIC32MX150F128C")
                    .Help("Microchip PIC32MX150F128C (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx150f128c))
                {
                    Symbols.ArchChipPic32mx1.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx150f128d, "ARCH_CHIP_PIC32MX150F128D", "PIC32MX150F128D")
                    .Help("Microchip PIC32MX150F128D (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx150f128d))
                {
                    Symbols.ArchChipPic32mx1.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx210f016b, "ARCH_CHIP_PIC32MX210F016B", "PIC32MX210F016B")
                    .Help("Microchip PIC32MX210F016B (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx210f016b))
                {
                    Symbols.ArchChipPic32mx2.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx210f016c, "ARCH_CHIP_PIC32MX210F016C", "PIC32MX210F016C")
                    .Help("Microchip PIC32MX210F016C (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx210f016c))
                {
                    Symbols.ArchChipPic32mx2.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx210f016d, "ARCH_CHIP_PIC32MX210F016D", "PIC32MX210F016D")
                    .Help("Microchip PIC32MX210F016D (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx210f016d))
                {
                    Symbols.ArchChipPic32mx2.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx220f032b, "ARCH_CHIP_PIC32MX220F032B", "PIC32MX220F032B")
                    .Help("Microchip PIC32MX220F032B (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx220f032b))
                {
                    Symbols.ArchChipPic32mx2.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx220f032c, "ARCH_CHIP_PIC32MX220F032C", "PIC32MX220F032C")
                    .Help("Microchip PIC32MX220F032C (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx220f032c))
                {
                    Symbols.ArchChipPic32mx2.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx220f032d, "ARCH_CHIP_PIC32MX220F032D", "PIC32MX220F032D")
                    .Help("Microchip PIC32MX220F032D (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx220f032d))
                {
                    Symbols.ArchChipPic32mx2.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx230f064b, "ARCH_CHIP_PIC32MX230F064B", "PIC32MX230F064B")
                    .Help("Microchip PIC32MX230F064B (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx230f064b))
                {
                    Symbols.ArchChipPic32mx2.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx230f064c, "ARCH_CHIP_PIC32MX230F064C", "PIC32MX230F064C")
                    .Help("Microchip PIC32MX230F064C (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx230f064c))
                {
                    Symbols.ArchChipPic32mx2.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx230f064d, "ARCH_CHIP_PIC32MX230F064D", "PIC32MX230F064D")
                    .Help("Microchip PIC32MX230F064D (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx230f064d))
                {
                    Symbols.ArchChipPic32mx2.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx250f128b, "ARCH_CHIP_PIC32MX250F128B", "PIC32MX250F128B")
                    .Help("Microchip PIC32MX250F128B (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx250f128b))
                {
                    Symbols.ArchChipPic32mx2.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx250f128c, "ARCH_CHIP_PIC32MX250F128C", "PIC32MX250F128C")
                    .Help("Microchip PIC32MX250F128C (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx250f128c))
                {
                    Symbols.ArchChipPic32mx2.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx250f128d, "ARCH_CHIP_PIC32MX250F128D", "PIC32MX250F128D")
                    .Help("Microchip PIC32MX250F128D (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx250f128d))
                {
                    Symbols.ArchChipPic32mx2.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx320f032h, "ARCH_CHIP_PIC32MX320F032H", "PIC32MX320F032H")
                    .Help("Microchip PIC32MX320F032H (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx320f032h))
                {
                    Symbols.ArchChipPic32mx3.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx320f064h, "ARCH_CHIP_PIC32MX320F064H", "PIC32MX320F064H")
                    .Help("Microchip PIC32MX320F064H (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx320f064h))
                {
                    Symbols.ArchChipPic32mx3.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx320f128h, "ARCH_CHIP_PIC32MX320F128H", "PIC32MX320F128H")
                    .Help("Microchip PIC32MX320F128H (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx320f128h))
                {
                    Symbols.ArchChipPic32mx3.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx320f128l, "ARCH_CHIP_PIC32MX320F128L", "PIC32MX320F128L")
                    .Help("Microchip PIC32MX320F128L (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx320f128l))
                {
                    Symbols.ArchChipPic32mx3.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx340f128h, "ARCH_CHIP_PIC32MX340F128H", "PIC32MX340F128H")
                    .Help("Microchip PIC32MX340F128H (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx340f128h))
                {
                    Symbols.ArchChipPic32mx3.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx340f256h, "ARCH_CHIP_PIC32MX340F256H", "PIC32MX340F256H")
                    .Help("Microchip PIC32MX340F256H (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx340f256h))
                {
                    Symbols.ArchChipPic32mx3.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx340f512h, "ARCH_CHIP_PIC32MX340F512H", "PIC32MX340F512H")
                    .Help("Microchip PIC32MX340F512H (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx340f512h))
                {
                    Symbols.ArchChipPic32mx3.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx340f128l, "ARCH_CHIP_PIC32MX340F128L", "PIC32MX340F128L")
                    .Help("Microchip PIC32MX340F128L (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx340f128l))
                {
                    Symbols.ArchChipPic32mx3.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx360f256l, "ARCH_CHIP_PIC32MX360F256L", "PIC32MX360F256L")
                    .Help("Microchip PIC32MX360F256L (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx360f256l))
                {
                    Symbols.ArchChipPic32mx3.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx360f512l, "ARCH_CHIP_PIC32MX360F512L", "PIC32MX360F512L")
                    .Help("Microchip PIC32MX360F512L (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx360f512l))
                {
                    Symbols.ArchChipPic32mx3.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx420f032h, "ARCH_CHIP_PIC32MX420F032H", "PIC32MX420F032H")
                    .Help("Microchip PIC32MX420F032H (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx420f032h))
                {
                    Symbols.ArchChipPic32mx4.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx440f128h, "ARCH_CHIP_PIC32MX440F128H", "PIC32MX440F128H")
                    .Help("Microchip PIC32MX440F128H (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx440f128h))
                {
                    Symbols.ArchChipPic32mx4.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx440f128l, "ARCH_CHIP_PIC32MX440F128L", "PIC32MX440F128L")
                    .Help("Microchip PIC32MX440F128L (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx440f128l))
                {
                    Symbols.ArchChipPic32mx4.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx440f256h, "ARCH_CHIP_PIC32MX440F256H", "PIC32MX440F256H")
                    .Help("Microchip PIC32MX440F256H (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx440f256h))
                {
                    Symbols.ArchChipPic32mx4.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx440f512h, "ARCH_CHIP_PIC32MX440F512H", "PIC32MX440F512H")
                    .Help("Microchip PIC32MX440F512H (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx440f512h))
                {
                    Symbols.ArchChipPic32mx4.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx460f256l, "ARCH_CHIP_PIC32MX460F256L", "PIC32MX460F256L")
                    .Help("Microchip PIC32MX460F256L (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx460f256l))
                {
                    Symbols.ArchChipPic32mx4.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx460f512l, "ARCH_CHIP_PIC32MX460F512L", "PIC32MX460F512L")
                    .Help("Microchip PIC32MX460F512L (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx460f512l))
                {
                    Symbols.ArchChipPic32mx4.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx534f064h, "ARCH_CHIP_PIC32MX534F064H", "PIC32MX534F064H")
                    .Help("Microchip PIC32MX534F064H (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx534f064h))
                {
                    Symbols.ArchChipPic32mx5.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx534f064l, "ARCH_CHIP_PIC32MX534F064L", "PIC32MX534F064L")
                    .Help("Microchip PIC32MX534F064L (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx534f064l))
                {
                    Symbols.ArchChipPic32mx5.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx564f064h, "ARCH_CHIP_PIC32MX564F064H", "PIC32MX564F064H")
                    .Help("Microchip PIC32MX564F064H (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx564f064h))
                {
                    Symbols.ArchChipPic32mx5.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx564f064l, "ARCH_CHIP_PIC32MX564F064L", "PIC32MX564F064L")
                    .Help("Microchip PIC32MX564F064L (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx564f064l))
                {
                    Symbols.ArchChipPic32mx5.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx564f128h, "ARCH_CHIP_PIC32MX564F128H", "PIC32MX564F128H")
                    .Help("Microchip PIC32MX564F128H (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx564f128h))
                {
                    Symbols.ArchChipPic32mx5.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx564f128l, "ARCH_CHIP_PIC32MX564F128L", "PIC32MX564F128L")
                    .Help("Microchip PIC32MX564F128L (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx564f128l))
                {
                    Symbols.ArchChipPic32mx5.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx575f256h, "ARCH_CHIP_PIC32MX575F256H", "PIC32MX575F256H")
                    .Help("Microchip PIC32MX575F256H (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx575f256h))
                {
                    Symbols.ArchChipPic32mx5.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx575f256l, "ARCH_CHIP_PIC32MX575F256L", "PIC32MX575F256L")
                    .Help("Microchip PIC32MX575F256L (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx575f256l))
                {
                    Symbols.ArchChipPic32mx5.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx575f512h, "ARCH_CHIP_PIC32MX575F512H", "PIC32MX575F512H")
                    .Help("Microchip PIC32MX575F512H (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx575f512h))
                {
                    Symbols.ArchChipPic32mx5.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx575f512l, "ARCH_CHIP_PIC32MX575F512L", "PIC32MX575F512L")
                    .Help("Microchip PIC32MX575F512L (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx575f512l))
                {
                    Symbols.ArchChipPic32mx5.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx664f064h, "ARCH_CHIP_PIC32MX664F064H", "PIC32MX664F064H")
                    .Help("Microchip PIC32MX664F064H (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx664f064h))
                {
                    Symbols.ArchChipPic32mx6.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx664f064l, "ARCH_CHIP_PIC32MX664F064L", "PIC32MX664F064L")
                    .Help("Microchip PIC32MX664F064L (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx664f064l))
                {
                    Symbols.ArchChipPic32mx6.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx664f128h, "ARCH_CHIP_PIC32MX664F128H", "PIC32MX664F128H")
                    .Help("Microchip PIC32MX664F128H (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx664f128h))
                {
                    Symbols.ArchChipPic32mx6.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx664f128l, "ARCH_CHIP_PIC32MX664F128L", "PIC32MX664F128L")
                    .Help("Microchip PIC32MX664F128L (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx664f128l))
                {
                    Symbols.ArchChipPic32mx6.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx675f256h, "ARCH_CHIP_PIC32MX675F256H", "PIC32MX675F256H")
                    .Help("Microchip PIC32MX675F256H (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx675f256h))
                {
                    Symbols.ArchChipPic32mx6.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx675f256l, "ARCH_CHIP_PIC32MX675F256L", "PIC32MX675F256L")
                    .Help("Microchip PIC32MX675F256L (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx675f256l))
                {
                    Symbols.ArchChipPic32mx6.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx675f512h, "ARCH_CHIP_PIC32MX675F512H", "PIC32MX675F512H")
                    .Help("Microchip PIC32MX675F512H (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx675f512h))
                {
                    Symbols.ArchChipPic32mx6.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx675f512l, "ARCH_CHIP_PIC32MX675F512L", "PIC32MX675F512L")
                    .Help("Microchip PIC32MX675F512L (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx675f512l))
                {
                    Symbols.ArchChipPic32mx6.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx695f512h, "ARCH_CHIP_PIC32MX695F512H", "PIC32MX695F512H")
                    .Help("Microchip PIC32MX695F512H (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx695f512h))
                {
                    Symbols.ArchChipPic32mx6.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx695f512l, "ARCH_CHIP_PIC32MX695F512L", "PIC32MX695F512L")
                    .Help("Microchip PIC32MX695F512L (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx695f512l))
                {
                    Symbols.ArchChipPic32mx6.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx764f128h, "ARCH_CHIP_PIC32MX764F128H", "PIC32MX764F128H")
                    .Help("Microchip PIC32MX764F128H (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx764f128h))
                {
                    Symbols.ArchChipPic32mx7.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx764f128l, "ARCH_CHIP_PIC32MX764F128L", "PIC32MX764F128L")
                    .Help("Microchip PIC32MX764F128L (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx764f128l))
                {
                    Symbols.ArchChipPic32mx7.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx775f256h, "ARCH_CHIP_PIC32MX775F256H", "PIC32MX775F256H")
                    .Help("Microchip PIC32MX775F256H (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx775f256h))
                {
                    Symbols.ArchChipPic32mx7.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx775f256l, "ARCH_CHIP_PIC32MX775F256L", "PIC32MX775F256L")
                    .Help("Microchip PIC32MX775F256L (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx775f256l))
                {
                    Symbols.ArchChipPic32mx7.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx775f512h, "ARCH_CHIP_PIC32MX775F512H", "PIC32MX775F512H")
                    .Help("Microchip PIC32MX775F512H (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx775f512h))
                {
                    Symbols.ArchChipPic32mx7.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx775f512l, "ARCH_CHIP_PIC32MX775F512L", "PIC32MX775F512L")
                    .Help("Microchip PIC32MX775F512L (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx775f512l))
                {
                    Symbols.ArchChipPic32mx7.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx795f512h, "ARCH_CHIP_PIC32MX795F512H", "PIC32MX795F512H")
                    .Help("Microchip PIC32MX795F512H (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx795f512h))
                {
                    Symbols.ArchChipPic32mx7.Value = true;
                }

                choice.Option(Pic32mxChipSelection.Pic32mx795f512l, "ARCH_CHIP_PIC32MX795F512L", "PIC32MX795F512L")
                    .Help("Microchip PIC32MX795F512L (MPS32 M4K)");
                if (choice.Is(Pic32mxChipSelection.Pic32mx795f512l))
                {
                    Symbols.ArchChipPic32mx7.Value = true;
                }
            });

            ArchChipPic32mx1 = this.Config<bool>("ARCH_CHIP_PIC32MX1")
                .Default(false);
            if (Symbols.ArchChipPic32mx1.Value)
            {
                Symbols.ArchMipsM4k.Value = true;
            }

            ArchChipPic32mx2 = this.Config<bool>("ARCH_CHIP_PIC32MX2")
                .Default(false);
            if (Symbols.ArchChipPic32mx2.Value)
            {
                Symbols.ArchMipsM4k.Value = true;
            }

            ArchChipPic32mx3 = this.Config<bool>("ARCH_CHIP_PIC32MX3")
                .Default(false);
            if (Symbols.ArchChipPic32mx3.Value)
            {
                Symbols.ArchMipsM4k.Value = true;
            }

            ArchChipPic32mx4 = this.Config<bool>("ARCH_CHIP_PIC32MX4")
                .Default(false);
            if (Symbols.ArchChipPic32mx4.Value)
            {
                Symbols.ArchMipsM4k.Value = true;
            }

            ArchChipPic32mx5 = this.Config<bool>("ARCH_CHIP_PIC32MX5")
                .Default(false);
            if (Symbols.ArchChipPic32mx5.Value)
            {
                Symbols.ArchMipsM4k.Value = true;
            }

            ArchChipPic32mx6 = this.Config<bool>("ARCH_CHIP_PIC32MX6")
                .Default(false);
            if (Symbols.ArchChipPic32mx6.Value)
            {
                Symbols.ArchMipsM4k.Value = true;
            }

            ArchChipPic32mx7 = this.Config<bool>("ARCH_CHIP_PIC32MX7")
                .Default(false);
            if (Symbols.ArchChipPic32mx7.Value)
            {
                Symbols.ArchMipsM4k.Value = true;
            }

            Pic32mxMvec = this.Config<bool>("PIC32MX_MVEC")
                .Default(false);

            Pic32mxSpi = this.Config<bool>("PIC32MX_SPI")
                .Default(false);

            Pic32mxT1 = this.Config<bool>("PIC32MX_T1")
                .Default(true);

            PeripheralSupport = this.Add(new Pic32mxPeripheralSupportMenu());

            PeripheralInterruptPriorities = this.Add(new Pic32mxPeripheralInterruptPrioritiesMenu());

            if (Symbols.Experimental.Value)
            {
                Pic32mxGpioirq = this.Config<bool>("PIC32MX_GPIOIRQ")
                    .Prompt("GPIO Interrupt")
                    .Default(false)
                    .Help("Build in support for interrupts based on GPIO inputs from IOPorts");
            }

            if (ArchChipPic32mx3.Value || ArchChipPic32mx4.Value || ArchChipPic32mx5.Value || ArchChipPic32mx6.Value || ArchChipPic32mx7.Value)
            {
                Pic32mxJtagEnable = this.Config<bool>("PIC32MX_JTAG_ENABLE")
                    .Prompt("Enable JTAG")
                    .Default(false)
                    .Help("Enable JTAG on power-up.  This is a run-time setting needed for the 3xx/4xx/5xx/6xx/7xx series.\nPIC32MX devices are hardwired to enable JTAG by default at boot time.  NuttX disables JTAG by\ndefault in order to prevent unintentional data leakage over JTAG.");
            }

            if (Pic32mxSpi.Value)
            {
                SpiDriverConfiguration = this.Add(new Pic32mxSpiDriverConfigurationMenu());
            }

            if (Symbols.Pic32mxEthernet.Value)
            {
                PhyEthernetDeviceDriverSettings = this.Add(new Pic32mxPhyEthernetDeviceDriverSettingsMenu());
            }

            DeviceConfiguration0Devcfg0 = this.Add(new Pic32mxDeviceConfiguration0Devcfg0Menu());

            DeviceConfiguration1Devcfg1 = this.Add(new Pic32mxDeviceConfiguration1Devcfg1Menu());

            DeviceConfiguration3Devcfg3 = this.Add(new Pic32mxDeviceConfiguration3Devcfg3Menu());
        }
    }
}

internal sealed class Pic32mxPeripheralSupportMenu : Menu
{
    public Config<bool> Pic32mxWdt { get; private set; } = null!;
    public Config<bool> Pic32mxT2 { get; private set; } = null!;
    public Config<bool> Pic32mxT3 { get; private set; } = null!;
    public Config<bool> Pic32mxT4 { get; private set; } = null!;
    public Config<bool> Pic32mxT5 { get; private set; } = null!;
    public Config<bool> Pic32mxIc1 { get; private set; } = null!;
    public Config<bool> Pic32mxIc2 { get; private set; } = null!;
    public Config<bool> Pic32mxIc3 { get; private set; } = null!;
    public Config<bool> Pic32mxIc4 { get; private set; } = null!;
    public Config<bool> Pic32mxIc5 { get; private set; } = null!;
    public Config<bool> Pic32mxOc1 { get; private set; } = null!;
    public Config<bool> Pic32mxOc2 { get; private set; } = null!;
    public Config<bool> Pic32mxOc3 { get; private set; } = null!;
    public Config<bool> Pic32mxOc4 { get; private set; } = null!;
    public Config<bool> Pic32mxOc5 { get; private set; } = null!;
    public Config<bool> Pic32mxI2c1 { get; private set; } = null!;
    public Config<bool> Pic32mxI2c2 { get; private set; } = null!;
    public Config<bool> Pic32mxI2c3 { get; private set; } = null!;
    public Config<bool> Pic32mxI2c4 { get; private set; } = null!;
    public Config<bool> Pic32mxI2c5 { get; private set; } = null!;
    public Config<bool> Pic32mxSpi1 { get; private set; } = null!;
    public Config<bool> Pic32mxSpi2 { get; private set; } = null!;
    public Config<bool> Pic32mxSpi3 { get; private set; } = null!;
    public Config<bool> Pic32mxSpi4 { get; private set; } = null!;
    public Config<bool> Pic32mxUart1 { get; private set; } = null!;
    public Config<bool> Pic32mxUart2 { get; private set; } = null!;
    public Config<bool> Pic32mxUart3 { get; private set; } = null!;
    public Config<bool> Pic32mxUart4 { get; private set; } = null!;
    public Config<bool> Pic32mxUart5 { get; private set; } = null!;
    public Config<bool> Pic32mxUart6 { get; private set; } = null!;
    public Config<bool> Pic32mxAdc { get; private set; } = null!;
    public Config<bool> Pic32mxPmp { get; private set; } = null!;
    public Config<bool> Pic32mxCm1 { get; private set; } = null!;
    public Config<bool> Pic32mxCm2 { get; private set; } = null!;
    public Config<bool> Pic32mxCm3 { get; private set; } = null!;
    public Config<bool> Pic32mxRtcc { get; private set; } = null!;
    public Config<bool> Pic32mxDma { get; private set; } = null!;
    public Config<bool> Pic32mxFlash { get; private set; } = null!;
    public Config<bool> Pic32mxUsbdev { get; private set; } = null!;
    public Config<bool> Pic32mxUsbhost { get; private set; } = null!;
    public Config<bool> Pic32mxCan1 { get; private set; } = null!;
    public Config<bool> Pic32mxCan2 { get; private set; } = null!;
    public Config<bool> Pic32mxEthernet { get; private set; } = null!;
    public Config<bool> Pic32mxCtmu { get; private set; } = null!;

    internal Pic32mxPeripheralSupportMenu() : base("PIC32MX Peripheral Support")
    {
        Pic32mxWdt = this.Config<bool>("PIC32MX_WDT")
            .Prompt("Watchdog timer (WDT)")
            .Default(false);

        Pic32mxT2 = this.Config<bool>("PIC32MX_T2")
            .Prompt("Timer 2 (T2)")
            .Default(false);

        Pic32mxT3 = this.Config<bool>("PIC32MX_T3")
            .Prompt("Timer 3 (T3)")
            .Default(false);

        Pic32mxT4 = this.Config<bool>("PIC32MX_T4")
            .Prompt("Timer 4 (T4)")
            .Default(false);

        Pic32mxT5 = this.Config<bool>("PIC32MX_T5")
            .Prompt("Timer 5 (T5)")
            .Default(false);

        Pic32mxIc1 = this.Config<bool>("PIC32MX_IC1")
            .Prompt("Input Capture 1 (IC1)")
            .Default(false);

        Pic32mxIc2 = this.Config<bool>("PIC32MX_IC2")
            .Prompt("Input Capture 2 (IC2)")
            .Default(false);

        Pic32mxIc3 = this.Config<bool>("PIC32MX_IC3")
            .Prompt("Input Capture 3 (IC3)")
            .Default(false);

        Pic32mxIc4 = this.Config<bool>("PIC32MX_IC4")
            .Prompt("Input Capture 4 (IC4)")
            .Default(false);

        Pic32mxIc5 = this.Config<bool>("PIC32MX_IC5")
            .Prompt("Input Capture 5 (IC5)")
            .Default(false);

        Pic32mxOc1 = this.Config<bool>("PIC32MX_OC1")
            .Prompt("Output Compare 1 (OC1)")
            .Default(false);

        Pic32mxOc2 = this.Config<bool>("PIC32MX_OC2")
            .Prompt("Output Compare 2 (OC2)")
            .Default(false);

        Pic32mxOc3 = this.Config<bool>("PIC32MX_OC3")
            .Prompt("Output Compare 3 (OC3)")
            .Default(false);

        Pic32mxOc4 = this.Config<bool>("PIC32MX_OC4")
            .Prompt("Output Compare 4 (OC4)")
            .Default(false);

        Pic32mxOc5 = this.Config<bool>("PIC32MX_OC5")
            .Prompt("Output Compare 5 (OC5)")
            .Default(false);

        Pic32mxI2c1 = this.Config<bool>("PIC32MX_I2C1")
            .Prompt("I2C1")
            .Default(false);

        Pic32mxI2c2 = this.Config<bool>("PIC32MX_I2C2")
            .Prompt("I2C2")
            .Default(false);

        Pic32mxI2c3 = this.Config<bool>("PIC32MX_I2C3")
            .Prompt("I2C3")
            .Default(false);

        Pic32mxI2c4 = this.Config<bool>("PIC32MX_I2C4")
            .Prompt("I2C4")
            .Default(false);

        Pic32mxI2c5 = this.Config<bool>("PIC32MX_I2C5")
            .Prompt("I2C5")
            .Default(false);

        Pic32mxSpi1 = this.Config<bool>("PIC32MX_SPI1")
            .Prompt("SPI1")
            .Default(false);
        if (Symbols.Pic32mxSpi1.Value)
        {
            Symbols.Pic32mxSpi.Value = true;
        }

        Pic32mxSpi2 = this.Config<bool>("PIC32MX_SPI2")
            .Prompt("SPI2")
            .Default(false);
        if (Symbols.Pic32mxSpi2.Value)
        {
            Symbols.Pic32mxSpi.Value = true;
        }

        Pic32mxSpi3 = this.Config<bool>("PIC32MX_SPI3")
            .Prompt("SPI3")
            .Default(false);
        if (Symbols.Pic32mxSpi3.Value)
        {
            Symbols.Pic32mxSpi.Value = true;
        }

        Pic32mxSpi4 = this.Config<bool>("PIC32MX_SPI4")
            .Prompt("SPI4")
            .Default(false);
        if (Symbols.Pic32mxSpi4.Value)
        {
            Symbols.Pic32mxSpi.Value = true;
        }

        Pic32mxUart1 = this.Config<bool>("PIC32MX_UART1")
            .Prompt("UART1")
            .Default(false);
        if (Symbols.Pic32mxUart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Pic32mxUart2 = this.Config<bool>("PIC32MX_UART2")
            .Prompt("UART2")
            .Default(false);
        if (Symbols.Pic32mxUart2.Value)
        {
            Symbols.Uart2Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Pic32mxUart3 = this.Config<bool>("PIC32MX_UART3")
            .Prompt("UART3")
            .Default(false);
        if (Symbols.Pic32mxUart3.Value)
        {
            Symbols.Uart3Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Pic32mxUart4 = this.Config<bool>("PIC32MX_UART4")
            .Prompt("UART4")
            .Default(false);
        if (Symbols.Pic32mxUart4.Value)
        {
            Symbols.Uart4Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Pic32mxUart5 = this.Config<bool>("PIC32MX_UART5")
            .Prompt("UART5")
            .Default(false);
        if (Symbols.Pic32mxUart5.Value)
        {
            Symbols.Uart5Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Pic32mxUart6 = this.Config<bool>("PIC32MX_UART6")
            .Prompt("UART6")
            .Default(false);
        if (Symbols.Pic32mxUart6.Value)
        {
            Symbols.Uart6Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Pic32mxAdc = this.Config<bool>("PIC32MX_ADC")
            .Prompt("ADC1")
            .Default(false);

        Pic32mxPmp = this.Config<bool>("PIC32MX_PMP")
            .Prompt("Parallel Master Port (PMP)")
            .Default(false);

        Pic32mxCm1 = this.Config<bool>("PIC32MX_CM1")
            .Prompt("Comparator 1 (CM1)")
            .Default(false);

        Pic32mxCm2 = this.Config<bool>("PIC32MX_CM2")
            .Prompt("Comparator 2 (CM2)")
            .Default(false);

        Pic32mxCm3 = this.Config<bool>("PIC32MX_CM3")
            .Prompt("Comparator 3 (CM3)")
            .Default(false);

        Pic32mxRtcc = this.Config<bool>("PIC32MX_RTCC")
            .Prompt("Real-Time Clock and Calendar (RTCC)")
            .Default(false);

        Pic32mxDma = this.Config<bool>("PIC32MX_DMA")
            .Prompt("DMA")
            .Default(false);
        if (Symbols.Pic32mxDma.Value)
        {
            Symbols.ArchDma.Value = true;
        }

        Pic32mxFlash = this.Config<bool>("PIC32MX_FLASH")
            .Prompt("FLASH")
            .Default(false);

        Pic32mxUsbdev = this.Config<bool>("PIC32MX_USBDEV")
            .Prompt("USB device")
            .Default(false);

        Pic32mxUsbhost = this.Config<bool>("PIC32MX_USBHOST")
            .Prompt("USB host")
            .Default(false);

        Pic32mxCan1 = this.Config<bool>("PIC32MX_CAN1")
            .Prompt("Controller area network 1 (CAN1)")
            .Default(false);

        Pic32mxCan2 = this.Config<bool>("PIC32MX_CAN2")
            .Prompt("Controller area network 2 (CAN2)")
            .Default(false);

        Pic32mxEthernet = this.Config<bool>("PIC32MX_ETHERNET")
            .Prompt("Ethernet")
            .Default(false);
        if (Symbols.Pic32mxEthernet.Value)
        {
            Symbols.Netdevices.Value = true;
            Symbols.ArchHavePhy.Value = true;
            Symbols.ArchHaveNetdevStatistics.Value = true;
        }

        Pic32mxCtmu = this.Config<bool>("PIC32MX_CTMU")
            .Prompt("Charge Time Measurement Unit (CMTU)")
            .Default(false);
    }
}

internal sealed class Pic32mxPeripheralInterruptPrioritiesMenu : Menu
{
    public Config<int> Pic32mxCtprio { get; private set; } = null!;
    public Config<int> Pic32mxCs0prio { get; private set; } = null!;
    public Config<int> Pic32mxCs1prio { get; private set; } = null!;
    public Config<int> Pic32mxInt0prio { get; private set; } = null!;
    public Config<int> Pic32mxInt1prio { get; private set; } = null!;
    public Config<int> Pic32mxInt2prio { get; private set; } = null!;
    public Config<int> Pic32mxInt3prio { get; private set; } = null!;
    public Config<int> Pic32mxInt4prio { get; private set; } = null!;
    public Config<int> Pic32mxFscmprio { get; private set; } = null!;
    public Config<int> Pic32mxT1prio { get; private set; } = null!;
    public Config<int> Pic32mxT2prio { get; private set; } = null!;
    public Config<int> Pic32mxT3prio { get; private set; } = null!;
    public Config<int> Pic32mxT4prio { get; private set; } = null!;
    public Config<int> Pic32mxT5prio { get; private set; } = null!;
    public Config<int> Pic32mxIc1prio { get; private set; } = null!;
    public Config<int> Pic32mxIc2prio { get; private set; } = null!;
    public Config<int> Pic32mxIc3prio { get; private set; } = null!;
    public Config<int> Pic32mxIc4prio { get; private set; } = null!;
    public Config<int> Pic32mxIc5prio { get; private set; } = null!;
    public Config<int> Pic32mxOc1prio { get; private set; } = null!;
    public Config<int> Pic32mxOc2prio { get; private set; } = null!;
    public Config<int> Pic32mxOc3prio { get; private set; } = null!;
    public Config<int> Pic32mxOc4prio { get; private set; } = null!;
    public Config<int> Pic32mxOc5prio { get; private set; } = null!;
    public Config<int> Pic32mxI2c1prio { get; private set; } = null!;
    public Config<int> Pic32mxI2c2prio { get; private set; } = null!;
    public Config<int> Pic32mxI2c3prio { get; private set; } = null!;
    public Config<int> Pic32mxI2c4prio { get; private set; } = null!;
    public Config<int> Pic32mxI2c5prio { get; private set; } = null!;
    public Config<int> Pic32mxSpi1prio { get; private set; } = null!;
    public Config<int> Pic32mxSpi2prio { get; private set; } = null!;
    public Config<int> Pic32mxUart1prio { get; private set; } = null!;
    public Config<int> Pic32mxUart2prio { get; private set; } = null!;
    public Config<int> Pic32mxCnprio { get; private set; } = null!;
    public Config<int> Pic32mxAdcprio { get; private set; } = null!;
    public Config<int> Pic32mxPmpprio { get; private set; } = null!;
    public Config<int> Pic32mxCm1prio { get; private set; } = null!;
    public Config<int> Pic32mxCm2prio { get; private set; } = null!;
    public Config<int> Pic32mxRtccprio { get; private set; } = null!;
    public Config<int> Pic32mxDma0prio { get; private set; } = null!;
    public Config<int> Pic32mxDma1prio { get; private set; } = null!;
    public Config<int> Pic32mxDma2prio { get; private set; } = null!;
    public Config<int> Pic32mxDma3prio { get; private set; } = null!;
    public Config<int> Pic32mxDma4prio { get; private set; } = null!;
    public Config<int> Pic32mxDma5prio { get; private set; } = null!;
    public Config<int> Pic32mxDma6prio { get; private set; } = null!;
    public Config<int> Pic32mxDma7prio { get; private set; } = null!;
    public Config<int> Pic32mxFceprio { get; private set; } = null!;
    public Config<int> Pic32mxUsbprio { get; private set; } = null!;

    internal Pic32mxPeripheralInterruptPrioritiesMenu() : base("PIC32MX Peripheral Interrupt Priorities")
    {
        Pic32mxCtprio = this.Config<int>("PIC32MX_CTPRIO")
            .Prompt("Core Timer Interrupt (CT)")
            .Default(16)
            .Help("Core Timer Interrupt.  Range 4-31, Default 16.");

        Pic32mxCs0prio = this.Config<int>("PIC32MX_CS0PRIO")
            .Prompt("Core Software Interrupt 0 (CS0)")
            .Default(16)
            .Help("Core Software Interrupt 0.  Range 4-31, Default 16.");

        Pic32mxCs1prio = this.Config<int>("PIC32MX_CS1PRIO")
            .Prompt("Core Software Interrupt 1 (CS1)")
            .Default(16)
            .Help("Core Software Interrupt 1.  Range 4-31, Default 16.");

        Pic32mxInt0prio = this.Config<int>("PIC32MX_INT0PRIO")
            .Prompt("External Interrupt 0 (INT0)")
            .Default(16)
            .Help("External Interrupt 0.  Range 4-31, Default 16.");

        Pic32mxInt1prio = this.Config<int>("PIC32MX_INT1PRIO")
            .Prompt("External Interrupt 1 (INT1)")
            .Default(16)
            .Help("External Interrupt 1.  Range 4-31, Default 16.");

        Pic32mxInt2prio = this.Config<int>("PIC32MX_INT2PRIO")
            .Prompt("External Interrupt 2 (INT2)")
            .Default(16)
            .Help("External Interrupt 2.  Range 4-31, Default 16.");

        Pic32mxInt3prio = this.Config<int>("PIC32MX_INT3PRIO")
            .Prompt("External Interrupt 3 (INT3)")
            .Default(16)
            .Help("External Interrupt 3.  Range 4-31, Default 16.");

        Pic32mxInt4prio = this.Config<int>("PIC32MX_INT4PRIO")
            .Prompt("External Interrupt 4 (INT4)")
            .Default(16)
            .Help("External Interrupt 4.  Range 4-31, Default 16.");

        if (Symbols.Pic32mx.Raw)
        {
            Pic32mxFscmprio = this.Config<int>("PIC32MX_FSCMPRIO")
                .Prompt("Fail-Safe Clock Monitor (FSCM)")
                .Default(16)
                .Help("Fail-Safe Clock Monitor.  Range 4-31, Default 16.");
        }

        Pic32mxT1prio = this.Config<int>("PIC32MX_T1PRIO")
            .Prompt("Timer 1 (T1)")
            .Default(16)
            .Help("Timer 1 (System timer) priority.  Range 4-31, Default 16.");

        if (Symbols.Pic32mxT2.Value)
        {
            Pic32mxT2prio = this.Config<int>("PIC32MX_T2PRIO")
                .Prompt("Timer 2 (T2)")
                .Default(16)
                .Help("Timer 2 priority.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxT3.Value)
        {
            Pic32mxT3prio = this.Config<int>("PIC32MX_T3PRIO")
                .Prompt("Timer 3 (T3)")
                .Default(16)
                .Help("Timer 3 priority.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxT4.Value)
        {
            Pic32mxT4prio = this.Config<int>("PIC32MX_T4PRIO")
                .Prompt("Timer 4 (T4)")
                .Default(16)
                .Help("Timer 4 priority.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mx.Raw)
        {
            Pic32mxT5prio = this.Config<int>("PIC32MX_T5PRIO")
                .Prompt("Timer 5 (T5)")
                .Default(16)
                .Help("Timer 5 priority.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxIc1.Value)
        {
            Pic32mxIc1prio = this.Config<int>("PIC32MX_IC1PRIO")
                .Prompt("Input Capture 1 (IC1)")
                .Default(16)
                .Help("Input Capture 1.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxIc2.Value)
        {
            Pic32mxIc2prio = this.Config<int>("PIC32MX_IC2PRIO")
                .Prompt("Input Capture 2 (IC2)")
                .Default(16)
                .Help("Input Capture 2.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxIc3.Value)
        {
            Pic32mxIc3prio = this.Config<int>("PIC32MX_IC3PRIO")
                .Prompt("Input Capture 3 (IC3)")
                .Default(16)
                .Help("Input Capture 3.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxIc4.Value)
        {
            Pic32mxIc4prio = this.Config<int>("PIC32MX_IC4PRIO")
                .Prompt("Input Capture 4 (IC4)")
                .Default(16)
                .Help("Input Capture 4.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxIc5.Value)
        {
            Pic32mxIc5prio = this.Config<int>("PIC32MX_IC5PRIO")
                .Prompt("Input Capture 5 (IC5)")
                .Default(16)
                .Help("Input Capture 5.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxOc1.Value)
        {
            Pic32mxOc1prio = this.Config<int>("PIC32MX_OC1PRIO")
                .Prompt("Output Compare 1 (OC1)")
                .Default(16)
                .Help("Output Compare 1.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxOc2.Value)
        {
            Pic32mxOc2prio = this.Config<int>("PIC32MX_OC2PRIO")
                .Prompt("Output Compare 2 (OC2)")
                .Default(16)
                .Help("Output Compare 2.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxOc3.Value)
        {
            Pic32mxOc3prio = this.Config<int>("PIC32MX_OC3PRIO")
                .Prompt("Output Compare 3 (OC3)")
                .Default(16)
                .Help("Output Compare 3.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxOc4.Value)
        {
            Pic32mxOc4prio = this.Config<int>("PIC32MX_OC4PRIO")
                .Prompt("Output Compare 4 (OC4)")
                .Default(16)
                .Help("Output Compare 4.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxOc5.Value)
        {
            Pic32mxOc5prio = this.Config<int>("PIC32MX_OC5PRIO")
                .Prompt("Output Compare 5 (OC5)")
                .Default(16)
                .Help("Output Compare 5.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxI2c1.Value)
        {
            Pic32mxI2c1prio = this.Config<int>("PIC32MX_I2C1PRIO")
                .Prompt("I2C1")
                .Default(16)
                .Help("I2C 1.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxI2c3.Value)
        {
            Pic32mxI2c2prio = this.Config<int>("PIC32MX_I2C2PRIO")
                .Prompt("I2C2")
                .Default(16)
                .Help("I2C 2.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxI2c3.Value)
        {
            Pic32mxI2c3prio = this.Config<int>("PIC32MX_I2C3PRIO")
                .Prompt("I2C3")
                .Default(16)
                .Help("I2C 3.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxI2c4.Value)
        {
            Pic32mxI2c4prio = this.Config<int>("PIC32MX_I2C4PRIO")
                .Prompt("I2C4")
                .Default(16)
                .Help("I2C 4.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxI2c5.Value)
        {
            Pic32mxI2c5prio = this.Config<int>("PIC32MX_I2C5PRIO")
                .Prompt("I2C5")
                .Default(16)
                .Help("I2C 5.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxSpi1.Value)
        {
            Pic32mxSpi1prio = this.Config<int>("PIC32MX_SPI1PRIO")
                .Prompt("SPI1")
                .Default(16)
                .Help("SPI 2");
        }

        if (Symbols.Pic32mxSpi2.Value)
        {
            Pic32mxSpi2prio = this.Config<int>("PIC32MX_SPI2PRIO")
                .Prompt("SPI2")
                .Default(16)
                .Help("SPI 2");
        }

        if (Symbols.Pic32mxUart1.Value)
        {
            Pic32mxUart1prio = this.Config<int>("PIC32MX_UART1PRIO")
                .Prompt("UART1")
                .Default(16)
                .Help("UART 1.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxUart2.Value)
        {
            Pic32mxUart2prio = this.Config<int>("PIC32MX_UART2PRIO")
                .Prompt("UART2")
                .Default(16)
                .Help("UART 2.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxCn.Raw)
        {
            Pic32mxCnprio = this.Config<int>("PIC32MX_CNPRIO")
                .Prompt("CN")
                .Default(16)
                .Help("Input Change Interrupt.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxAdc1.Raw)
        {
            Pic32mxAdcprio = this.Config<int>("PIC32MX_ADCPRIO")
                .Prompt("ADC1")
                .Default(16)
                .Help("ADC1 Convert Done.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxPmp.Value)
        {
            Pic32mxPmpprio = this.Config<int>("PIC32MX_PMPPRIO")
                .Prompt("Parallel Master Port (PMP)")
                .Default(16)
                .Help("Parallel Master Port.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxCm1.Value)
        {
            Pic32mxCm1prio = this.Config<int>("PIC32MX_CM1PRIO")
                .Prompt("Comparator 1 (CM1)")
                .Default(16)
                .Help("Comparator 1.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxCm2.Value)
        {
            Pic32mxCm2prio = this.Config<int>("PIC32MX_CM2PRIO")
                .Prompt("Comparator 2 (CM2)")
                .Default(16)
                .Help("Comparator 2.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxRtcc.Value)
        {
            Pic32mxRtccprio = this.Config<int>("PIC32MX_RTCCPRIO")
                .Prompt("Real-Time Clock and Calendar (RTCC)")
                .Default(16)
                .Help("Real-Time Clock and Calendar.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxDma.Value)
        {
            Pic32mxDma0prio = this.Config<int>("PIC32MX_DMA0PRIO")
                .Prompt("DMA0")
                .Default(16)
                .Help("DMA Channel 0.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxDma.Value)
        {
            Pic32mxDma1prio = this.Config<int>("PIC32MX_DMA1PRIO")
                .Prompt("DMA1")
                .Default(16)
                .Help("DMA Channel 1.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxDma.Value)
        {
            Pic32mxDma2prio = this.Config<int>("PIC32MX_DMA2PRIO")
                .Prompt("DMA2")
                .Default(16)
                .Help("DMA Channel 2.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxDma.Value)
        {
            Pic32mxDma3prio = this.Config<int>("PIC32MX_DMA3PRIO")
                .Prompt("DMA3")
                .Default(16)
                .Help("DMA Channel 3.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxDma.Value)
        {
            Pic32mxDma4prio = this.Config<int>("PIC32MX_DMA4PRIO")
                .Prompt("DMA4")
                .Default(16)
                .Help("DMA Channel 4.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxDma.Value)
        {
            Pic32mxDma5prio = this.Config<int>("PIC32MX_DMA5PRIO")
                .Prompt("DMA5")
                .Default(16)
                .Help("DMA Channel 5.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxDma.Value)
        {
            Pic32mxDma6prio = this.Config<int>("PIC32MX_DMA6PRIO")
                .Prompt("DMA6")
                .Default(16)
                .Help("DMA Channel 6.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxDma.Value)
        {
            Pic32mxDma7prio = this.Config<int>("PIC32MX_DMA7PRIO")
                .Prompt("DMA7")
                .Default(16)
                .Help("DMA Channel 7.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxFlash.Value)
        {
            Pic32mxFceprio = this.Config<int>("PIC32MX_FCEPRIO")
                .Prompt("FCE")
                .Default(16)
                .Help("Flash Control Event.  Range 4-31, Default 16.");
        }

        if (Symbols.Pic32mxUsbdev.Value || Symbols.Pic32mxUsbhost.Value)
        {
            Pic32mxUsbprio = this.Config<int>("PIC32MX_USBPRIO")
                .Prompt("USB")
                .Default(16)
                .Help("USB.  Range 4-31, Default 16.");
        }
    }
}

internal sealed class Pic32mxSpiDriverConfigurationMenu : Menu
{
    public Config<bool> Pic32mxSpiInterrupts { get; private set; } = null!;
    public Config<bool> Pic32mxSpiEnhbuf { get; private set; } = null!;
    public Config<bool> Pic32mxSpiRegdebug { get; private set; } = null!;

    internal Pic32mxSpiDriverConfigurationMenu() : base("SPI Driver Configuration")
    {
        if (Symbols.Experimental.Value)
        {
            Pic32mxSpiInterrupts = this.Config<bool>("PIC32MX_SPI_INTERRUPTS")
                .Prompt("SPI Interrupt Driven")
                .Default(false);
        }

        if (Symbols.Experimental.Value)
        {
            Pic32mxSpiEnhbuf = this.Config<bool>("PIC32MX_SPI_ENHBUF")
                .Prompt("SPI Enhanced Buffer Mode")
                .Default(false);
        }

        if (Symbols.DebugInfo.Value)
        {
            Pic32mxSpiRegdebug = this.Config<bool>("PIC32MX_SPI_REGDEBUG")
                .Prompt("SPI Register level debug")
                .Default(false)
                .Help("Output detailed register-level SPI device debug information.\nRequires also CONFIG_DEBUG_FEATURES.");
        }
    }
}

internal sealed class Pic32mxPhyEthernetDeviceDriverSettingsMenu : Menu
{
    public Config<bool> Pic32mxPhyAutoneg { get; private set; } = null!;
    public Config<bool> Pic32mxPhySpeed100 { get; private set; } = null!;
    public Config<bool> Pic32mxPhyFduplex { get; private set; } = null!;
    public Config<int> Pic32mxEthNtxdesc { get; private set; } = null!;
    public Config<int> Pic32mxEthNrxdesc { get; private set; } = null!;
    public Config<int> Pic32mxEthPriority { get; private set; } = null!;
    public Config<bool> Pic32mxMulticast { get; private set; } = null!;
    public Config<bool> NetRegdebug { get; private set; } = null!;

    internal Pic32mxPhyEthernetDeviceDriverSettingsMenu() : base("PIC32MX PHY/Ethernet device driver settings")
    {
        if (Symbols.Pic32mxEthernet.Value)
        {
            Pic32mxPhyAutoneg = this.Config<bool>("PIC32MX_PHY_AUTONEG")
                .Prompt("Auto-negotiation")
                .Default(true)
                .Help("Enable auto-negotiation");
        }

        if (Symbols.Pic32mxEthernet.Value && !Pic32mxPhyAutoneg.Value)
        {
            Pic32mxPhySpeed100 = this.Config<bool>("PIC32MX_PHY_SPEED100")
                .Prompt("100Mbps speed")
                .Default(false)
                .Help("Select 100Mbit vs. 10Mbit speed.");
        }

        if (Symbols.Pic32mxEthernet.Value && !Pic32mxPhyAutoneg.Value)
        {
            Pic32mxPhyFduplex = this.Config<bool>("PIC32MX_PHY_FDUPLEX")
                .Prompt("Full duplex")
                .Default(false)
                .Help("Select full (vs. half) duplex");
        }

        if (Symbols.Pic32mxEthernet.Value)
        {
            Pic32mxEthNtxdesc = this.Config<int>("PIC32MX_ETH_NTXDESC")
                .Prompt("Number Tx descriptors")
                .Default(2)
                .Help("Configured number of Tx descriptors. Default: 2");
        }

        if (Symbols.Pic32mxEthernet.Value)
        {
            Pic32mxEthNrxdesc = this.Config<int>("PIC32MX_ETH_NRXDESC")
                .Prompt("Number Rx descriptors")
                .Default(4)
                .Help("Configured number of Rx descriptors. Default: 4");
        }

        if (Symbols.Pic32mxEthernet.Value)
        {
            Pic32mxEthPriority = this.Config<int>("PIC32MX_ETH_PRIORITY")
                .Prompt("")
                .Default(28)
                .Help("Ethernet interrupt priority.  The is default is the highest priority.");
        }

        if (Symbols.Pic32mxEthernet.Value)
        {
            Pic32mxMulticast = this.Config<bool>("PIC32MX_MULTICAST")
                .Prompt("Multicast")
                .Default(static () => Symbols.NetMcastgroup.Value)
                .Help("Enable receipt of multicast (and unicast) frames. Automatically set if\nNET_MCASTGROUP is selected.");
        }

        if (Symbols.Pic32mxEthernet.Value && Symbols.DebugNetInfo.Value)
        {
            NetRegdebug = this.Config<bool>("NET_REGDEBUG")
                .Prompt("Register level debug")
                .Default(false)
                .Help("Enabled low level register debug.  Also needs CONFIG_DEBUG_FEATURES.");
        }
    }
}

internal sealed class Pic32mxDeviceConfiguration0Devcfg0Menu : Menu
{
    public Config<int> Pic32mxDebugger { get; private set; } = null!;
    public Config<int> Pic32mxIcesel { get; private set; } = null!;
    public Config<Hex> Pic32mxProgflashwp { get; private set; } = null!;
    public Config<int> Pic32mxBootflashwp { get; private set; } = null!;
    public Config<int> Pic32mxCodewp { get; private set; } = null!;

    internal Pic32mxDeviceConfiguration0Devcfg0Menu() : base("Device Configuration 0 (DEVCFG0)")
    {
        Pic32mxDebugger = this.Config<int>("PIC32MX_DEBUGGER")
            .Prompt("Debugger")
            .Default(3)
            .Help("Background Debugger Enable. Default 3 (disabled). The value 2 enables.");

        Pic32mxIcesel = this.Config<int>("PIC32MX_ICESEL")
            .Prompt("ICE channel")
            .Default(1)
            .Help("In-Circuit Emulator/Debugger Communication Channel Select. Default 1 (PG2)");

        Pic32mxProgflashwp = this.Config<Hex>("PIC32MX_PROGFLASHWP")
            .Prompt("Program FLASH write protect")
            .Default(static () => RuleValue.From("0x3ff"), when: static () => Symbols.ArchChipPic32mx1.Value || Symbols.ArchChipPic32mx2.Value)
            .Default(static () => RuleValue.From("0xff"), when: static () => !Symbols.ArchChipPic32mx1.Value && !Symbols.ArchChipPic32mx2.Value)
            .Help("Program FLASH write protect.  Default 0xff (disabled)");

        Pic32mxBootflashwp = this.Config<int>("PIC32MX_BOOTFLASHWP")
            .Prompt("Boot FLASH write protect")
            .Default(1)
            .Help("Default 1 (disabled)");

        Pic32mxCodewp = this.Config<int>("PIC32MX_CODEWP")
            .Prompt("Code write protect")
            .Default(1)
            .Help("Default 1 (disabled)");
    }
}

internal sealed class Pic32mxDeviceConfiguration1Devcfg1Menu : Menu
{
    public Config<int> Pic32mxOscout { get; private set; } = null!;

    internal Pic32mxDeviceConfiguration1Devcfg1Menu() : base("Device Configuration 1 (DEVCFG1)")
    {
        if (Symbols.ArchChipPic32mx1.Value || Symbols.ArchChipPic32mx2.Value)
        {
            Pic32mxOscout = this.Config<int>("PIC32MX_OSCOUT")
                .Prompt("USB ID")
                .Default(0)
                .Help("USB USBID Selection.  Default 1 if USB enabled (USBID pin is controlled by the USB\nmodule), but 0 (GPIO) otherwise.");
        }
    }
}

internal sealed class Pic32mxDeviceConfiguration3Devcfg3Menu : Menu
{
    public Config<int> Pic32mxUsbido { get; private set; } = null!;
    public Config<int> Pic32mxVbusio { get; private set; } = null!;
    public Config<bool> Pic32mxWdenable { get; private set; } = null!;
    public Config<int> Pic32mxFethio { get; private set; } = null!;
    public Config<int> Pic32mxFmiien { get; private set; } = null!;

    internal Pic32mxDeviceConfiguration3Devcfg3Menu() : base("Device Configuration 3 (DEVCFG3)")
    {
        Pic32mxUsbido = this.Config<int>("PIC32MX_USBIDO")
            .Prompt("USB ID")
            .Default(1, when: static () => Symbols.Pic32mxUsb.Raw)
            .Default(0, when: static () => !Symbols.Pic32mxUsb.Raw)
            .Help("USB USBID Selection.  Default 1 if USB enabled (USBID pin is controlled by the USB\nmodule), but 0 (GPIO) otherwise.");

        Pic32mxVbusio = this.Config<int>("PIC32MX_VBUSIO")
            .Prompt("USB VBUSON")
            .Default(1, when: static () => Symbols.Pic32mxUsb.Raw)
            .Default(0, when: static () => !Symbols.Pic32mxUsb.Raw)
            .Help("USB VBUSON Selection (Default 1 if USB enabled (VBUSON pin is controlled by the USB\nmodule, but 0 (GPIO) otherwise.");

        Pic32mxWdenable = this.Config<bool>("PIC32MX_WDENABLE")
            .Prompt("Watchdog enable")
            .Default(static () => RuleValue.From("0"))
            .Help("Enabled watchdog on power up.  Default 0 (watchdog can be enabled later by software).");

        Pic32mxFethio = this.Config<int>("PIC32MX_FETHIO")
            .Prompt("Ethernet I/O pins")
            .Default(1)
            .Help("Ethernet I/O Pin Selection bit:\n\n1 = Default Ethernet I/O Pins\n0 = Alternate Ethernet I/O Pins");

        Pic32mxFmiien = this.Config<int>("PIC32MX_FMIIEN")
            .Prompt("Ethernet MII")
            .Default(1)
            .Help("Ethernet MII Enable bit\n\n1 = MII enabled\n0 = RMII enabled");
    }
}
