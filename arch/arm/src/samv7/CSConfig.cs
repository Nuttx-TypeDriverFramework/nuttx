using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Samv7;

internal sealed class Samv7Menu : Menu
{
    public enum AtmelSamv7ChipSelection { Same70q19, Same70q20, Same70q21, Same70n19, Same70n20, Same70n21, Same70j19, Same70j20, Same70j21, Samv71q19, Samv71q20, Samv71q21, Samv71n19, Samv71n20, Samv71n21, Samv71j19, Samv71j20, Samv71j21, Pic32czca70064, Pic32czca70100, Pic32czca70144 }
    public enum JtagIoConfiguration { Disable, FullEnable, FullSwEnable, SwEnable }
    public enum ErasePinConfiguration { Disable, Enable }
    public Choice<AtmelSamv7ChipSelection> SelectedAtmelSamv7ChipSelection { get; private set; } = null!;
    public Config<bool> ArchChipSame70 { get; private set; } = null!;
    public Config<bool> ArchChipSame70q { get; private set; } = null!;
    public Config<bool> ArchChipSame70n { get; private set; } = null!;
    public Config<bool> ArchChipSame70j { get; private set; } = null!;
    public Config<bool> ArchChipSamv71 { get; private set; } = null!;
    public Config<bool> ArchChipSamv71q { get; private set; } = null!;
    public Config<bool> ArchChipSamv71n { get; private set; } = null!;
    public Config<bool> ArchChipSamv71j { get; private set; } = null!;
    public Config<bool> ArchChipPic32czca70 { get; private set; } = null!;
    public Config<bool> Samv7MemFlash512 { get; private set; } = null!;
    public Config<bool> Samv7MemFlash1024 { get; private set; } = null!;
    public Config<bool> Samv7MemFlash2048 { get; private set; } = null!;
    public Config<Hex> ArchChipSamv7MemFlash { get; private set; } = null!;
    public Config<bool> Samv7MemRam256 { get; private set; } = null!;
    public Config<bool> Samv7MemRam384 { get; private set; } = null!;
    public Config<bool> Samv7MemRam512 { get; private set; } = null!;
    public Config<Hex> ArchChipSamv7MemRam { get; private set; } = null!;
    public Config<bool> Samv7Mcan { get; private set; } = null!;
    public Config<bool> Samv7HaveMcan1 { get; private set; } = null!;
    public Config<bool> Samv7Afec { get; private set; } = null!;
    public Config<bool> Samv7Dac { get; private set; } = null!;
    public Config<bool> Samv7Qencoder { get; private set; } = null!;
    public Config<bool> Samv7HaveDac1 { get; private set; } = null!;
    public Config<bool> Samv7HaveEbi { get; private set; } = null!;
    public Config<bool> Samv7Eefc { get; private set; } = null!;
    public Config<bool> Samv7Emac { get; private set; } = null!;
    public Config<bool> Samv7Hsmci { get; private set; } = null!;
    public Config<bool> Samv7HaveHsmci0 { get; private set; } = null!;
    public Config<bool> Samv7HaveIsi8 { get; private set; } = null!;
    public Config<bool> Samv7HaveMedialb { get; private set; } = null!;
    public Config<bool> Samv7Pwm { get; private set; } = null!;
    public Config<bool> Samv7HaveSdramc { get; private set; } = null!;
    public Config<bool> Samv7HaveSpi0 { get; private set; } = null!;
    public Config<bool> Samv7HaveSpi1 { get; private set; } = null!;
    public Config<bool> Samv7QspiIsSpi { get; private set; } = null!;
    public Config<bool> Samv7Ssc { get; private set; } = null!;
    public Config<bool> Samv7HaveTc { get; private set; } = null!;
    public Config<bool> Samv7HaveTwihs2 { get; private set; } = null!;
    public Config<bool> Samv7HaveUsbfs { get; private set; } = null!;
    public Config<bool> Samv7HaveUsbhs { get; private set; } = null!;
    public Config<bool> Samv71wiredriver { get; private set; } = null!;
    public Config<bool> Samv7LinSocket { get; private set; } = null!;
    public Config<bool> Samv7UsartIsSpiMaster { get; private set; } = null!;
    public Config<bool> Samv7HaveUsart0 { get; private set; } = null!;
    public Config<bool> Samv7HaveUsart1 { get; private set; } = null!;
    public Config<bool> Samv7HaveUsart2 { get; private set; } = null!;
    public Config<bool> Samv7Spi { get; private set; } = null!;
    public Config<bool> Samv7SpiMaster { get; private set; } = null!;
    public Config<bool> Samv7SpiSlave { get; private set; } = null!;
    public Samv7PeripheralSelectionMenu PeripheralSelection { get; private set; } = null!;
    public Choice<JtagIoConfiguration> SelectedJtagIoConfiguration { get; private set; } = null!;
    public Choice<ErasePinConfiguration> SelectedErasePinConfiguration { get; private set; } = null!;
    public Config<bool> Samv7Systemreset { get; private set; } = null!;
    public Config<int> Samv7ExtresetErst { get; private set; } = null!;
    public Config<bool> Samv7GpioIrq { get; private set; } = null!;
    public Config<bool> Samv7GpioaIrq { get; private set; } = null!;
    public Config<bool> Samv7GpiobIrq { get; private set; } = null!;
    public Config<bool> Samv7GpiocIrq { get; private set; } = null!;
    public Config<bool> Samv7GpiodIrq { get; private set; } = null!;
    public Config<bool> Samv7GpioeIrq { get; private set; } = null!;
    public Samv7WatchdogConfigurationMenu WatchdogConfiguration { get; private set; } = null!;
    public Config<bool> Samv7Progmem { get; private set; } = null!;
    public Config<int> Samv7ProgmemNsectors { get; private set; } = null!;
    public Config<bool> Samv7UserSignature { get; private set; } = null!;
    public Samv7SdramConfigurationMenu SdramConfiguration { get; private set; } = null!;
    public Samv7SerialDriverConfigurationMenu SerialDriverConfiguration { get; private set; } = null!;
    public Samv7SpiDeviceDriverConfigurationMenu SpiDeviceDriverConfiguration { get; private set; } = null!;
    public Samv7QspiDeviceDriverConfigurationMenu QspiDeviceDriverConfiguration { get; private set; } = null!;
    public Samv7TwihsDeviceDriverOptionsMenu TwihsDeviceDriverOptions { get; private set; } = null!;
    public Samv7SscConfigurationMenu SscConfiguration { get; private set; } = null!;
    public Samv7TimerCounterConfigurationMenu TimerCounterConfiguration { get; private set; } = null!;
    public Samv7DacDeviceDriverConfigurationMenu DacDeviceDriverConfiguration { get; private set; } = null!;
    public Samv7HsmciDeviceDriverOptionsMenu HsmciDeviceDriverOptions { get; private set; } = null!;
    public Samv7EmacDeviceDriverOptionsMenu EmacDeviceDriverOptions { get; private set; } = null!;
    public Samv7UsbHighSpeedDeviceControllerDriverDcdOptionsMenu UsbHighSpeedDeviceControllerDriverDcdOptions { get; private set; } = null!;
    public Config<bool> Samv7McanQueueMode { get; private set; } = null!;
    public Samv7McanDeviceDriverOptionsMenu McanDeviceDriverOptions { get; private set; } = null!;
    public Samv7QEncoderDriverMenu QEncoderDriver { get; private set; } = null!;

    internal Samv7Menu()
    {
        if (Symbols.ArchChipSamv7.Value)
        {
            this.Comment("SAMV7 Configuration Options");

            SelectedAtmelSamv7ChipSelection = this.Choice<AtmelSamv7ChipSelection>(choice =>
            {
                choice.Prompt("Atmel SAMV7 Chip Selection");
                choice.Default(AtmelSamv7ChipSelection.Samv71q21);

                choice.Option(AtmelSamv7ChipSelection.Same70q19, "ARCH_CHIP_SAME70Q19", "SAME70Q19");
                if (choice.Is(AtmelSamv7ChipSelection.Same70q19))
                {
                    Symbols.ArchChipSame70q.Value = true;
                    Symbols.Samv7MemFlash512.Value = true;
                    Symbols.Samv7MemRam256.Value = true;
                }

                choice.Option(AtmelSamv7ChipSelection.Same70q20, "ARCH_CHIP_SAME70Q20", "SAME70Q20");
                if (choice.Is(AtmelSamv7ChipSelection.Same70q20))
                {
                    Symbols.ArchChipSame70q.Value = true;
                    Symbols.Samv7MemFlash1024.Value = true;
                    Symbols.Samv7MemRam384.Value = true;
                }

                choice.Option(AtmelSamv7ChipSelection.Same70q21, "ARCH_CHIP_SAME70Q21", "SAME70Q21");
                if (choice.Is(AtmelSamv7ChipSelection.Same70q21))
                {
                    Symbols.ArchChipSame70q.Value = true;
                    Symbols.Samv7MemFlash2048.Value = true;
                    Symbols.Samv7MemRam384.Value = true;
                }

                choice.Option(AtmelSamv7ChipSelection.Same70n19, "ARCH_CHIP_SAME70N19", "SAME70N19");
                if (choice.Is(AtmelSamv7ChipSelection.Same70n19))
                {
                    Symbols.ArchChipSame70n.Value = true;
                    Symbols.Samv7MemFlash512.Value = true;
                    Symbols.Samv7MemRam256.Value = true;
                }

                choice.Option(AtmelSamv7ChipSelection.Same70n20, "ARCH_CHIP_SAME70N20", "SAME70N20");
                if (choice.Is(AtmelSamv7ChipSelection.Same70n20))
                {
                    Symbols.ArchChipSame70n.Value = true;
                    Symbols.Samv7MemFlash1024.Value = true;
                    Symbols.Samv7MemRam384.Value = true;
                }

                choice.Option(AtmelSamv7ChipSelection.Same70n21, "ARCH_CHIP_SAME70N21", "SAME70N21");
                if (choice.Is(AtmelSamv7ChipSelection.Same70n21))
                {
                    Symbols.ArchChipSame70n.Value = true;
                    Symbols.Samv7MemFlash2048.Value = true;
                    Symbols.Samv7MemRam384.Value = true;
                }

                choice.Option(AtmelSamv7ChipSelection.Same70j19, "ARCH_CHIP_SAME70J19", "SAME70J10");
                if (choice.Is(AtmelSamv7ChipSelection.Same70j19))
                {
                    Symbols.ArchChipSame70j.Value = true;
                    Symbols.Samv7MemFlash512.Value = true;
                    Symbols.Samv7MemRam256.Value = true;
                }

                choice.Option(AtmelSamv7ChipSelection.Same70j20, "ARCH_CHIP_SAME70J20", "SAME70J20");
                if (choice.Is(AtmelSamv7ChipSelection.Same70j20))
                {
                    Symbols.ArchChipSame70j.Value = true;
                    Symbols.Samv7MemFlash1024.Value = true;
                    Symbols.Samv7MemRam384.Value = true;
                }

                choice.Option(AtmelSamv7ChipSelection.Same70j21, "ARCH_CHIP_SAME70J21", "SAME70J21");
                if (choice.Is(AtmelSamv7ChipSelection.Same70j21))
                {
                    Symbols.ArchChipSame70j.Value = true;
                    Symbols.Samv7MemFlash2048.Value = true;
                    Symbols.Samv7MemRam384.Value = true;
                }

                choice.Option(AtmelSamv7ChipSelection.Samv71q19, "ARCH_CHIP_SAMV71Q19", "SAMV71Q19");
                if (choice.Is(AtmelSamv7ChipSelection.Samv71q19))
                {
                    Symbols.ArchChipSamv71q.Value = true;
                    Symbols.Samv7MemFlash512.Value = true;
                    Symbols.Samv7MemRam256.Value = true;
                }

                choice.Option(AtmelSamv7ChipSelection.Samv71q20, "ARCH_CHIP_SAMV71Q20", "SAMV71Q20");
                if (choice.Is(AtmelSamv7ChipSelection.Samv71q20))
                {
                    Symbols.ArchChipSamv71q.Value = true;
                    Symbols.Samv7MemFlash1024.Value = true;
                    Symbols.Samv7MemRam384.Value = true;
                }

                choice.Option(AtmelSamv7ChipSelection.Samv71q21, "ARCH_CHIP_SAMV71Q21", "SAMV71Q21");
                if (choice.Is(AtmelSamv7ChipSelection.Samv71q21))
                {
                    Symbols.ArchChipSamv71q.Value = true;
                    Symbols.Samv7MemFlash2048.Value = true;
                    Symbols.Samv7MemRam384.Value = true;
                }

                choice.Option(AtmelSamv7ChipSelection.Samv71n19, "ARCH_CHIP_SAMV71N19", "SAMV71N19");
                if (choice.Is(AtmelSamv7ChipSelection.Samv71n19))
                {
                    Symbols.ArchChipSamv71n.Value = true;
                    Symbols.Samv7MemFlash512.Value = true;
                    Symbols.Samv7MemRam256.Value = true;
                }

                choice.Option(AtmelSamv7ChipSelection.Samv71n20, "ARCH_CHIP_SAMV71N20", "SAMV71N20");
                if (choice.Is(AtmelSamv7ChipSelection.Samv71n20))
                {
                    Symbols.ArchChipSamv71n.Value = true;
                    Symbols.Samv7MemFlash1024.Value = true;
                    Symbols.Samv7MemRam384.Value = true;
                }

                choice.Option(AtmelSamv7ChipSelection.Samv71n21, "ARCH_CHIP_SAMV71N21", "SAMV71N21");
                if (choice.Is(AtmelSamv7ChipSelection.Samv71n21))
                {
                    Symbols.ArchChipSamv71n.Value = true;
                    Symbols.Samv7MemFlash2048.Value = true;
                    Symbols.Samv7MemRam384.Value = true;
                }

                choice.Option(AtmelSamv7ChipSelection.Samv71j19, "ARCH_CHIP_SAMV71J19", "SAMV71J19");
                if (choice.Is(AtmelSamv7ChipSelection.Samv71j19))
                {
                    Symbols.ArchChipSamv71j.Value = true;
                    Symbols.Samv7MemFlash512.Value = true;
                    Symbols.Samv7MemRam256.Value = true;
                }

                choice.Option(AtmelSamv7ChipSelection.Samv71j20, "ARCH_CHIP_SAMV71J20", "SAMV71J20");
                if (choice.Is(AtmelSamv7ChipSelection.Samv71j20))
                {
                    Symbols.ArchChipSamv71j.Value = true;
                    Symbols.Samv7MemFlash1024.Value = true;
                    Symbols.Samv7MemRam384.Value = true;
                }

                choice.Option(AtmelSamv7ChipSelection.Samv71j21, "ARCH_CHIP_SAMV71J21", "SAMV71J21");
                if (choice.Is(AtmelSamv7ChipSelection.Samv71j21))
                {
                    Symbols.ArchChipSamv71j.Value = true;
                    Symbols.Samv7MemFlash2048.Value = true;
                    Symbols.Samv7MemRam384.Value = true;
                }

                choice.Option(AtmelSamv7ChipSelection.Pic32czca70064, "ARCH_CHIP_PIC32CZCA70064", "PIC32CZ CA70 064");
                if (choice.Is(AtmelSamv7ChipSelection.Pic32czca70064))
                {
                    Symbols.ArchChipPic32czca70.Value = true;
                    Symbols.Samv7MemFlash2048.Value = true;
                    Symbols.Samv7MemRam512.Value = true;
                    Symbols.Samv7QspiIsSpi.Value = true;
                    Symbols.Samv7HaveUsbfs.Value = true;
                    Symbols.Samv7HaveIsi8.Value = true;
                }

                choice.Option(AtmelSamv7ChipSelection.Pic32czca70100, "ARCH_CHIP_PIC32CZCA70100", "PIC32CZ CA70 100");
                if (choice.Is(AtmelSamv7ChipSelection.Pic32czca70100))
                {
                    Symbols.ArchChipPic32czca70.Value = true;
                    Symbols.Samv7MemFlash2048.Value = true;
                    Symbols.Samv7MemRam512.Value = true;
                    Symbols.Samv7QspiIsSpi.Value = true;
                    Symbols.Samv7HaveMcan1.Value = true;
                    if (!Symbols.Samv7Emac0.Value)
                    {
                        Symbols.Samv7HaveDac1.Value = true;
                    }
                    Symbols.Samv7HaveHsmci0.Value = true;
                    Symbols.Samv7HaveSpi0.Value = true;
                    Symbols.Samv7HaveTwihs2.Value = true;
                    Symbols.Samv7HaveUsbhs.Value = true;
                    Symbols.Samv7HaveUsart0.Value = true;
                    Symbols.Samv7HaveUsart1.Value = true;
                    Symbols.Samv7HaveUsart2.Value = true;
                }

                choice.Option(AtmelSamv7ChipSelection.Pic32czca70144, "ARCH_CHIP_PIC32CZCA70144", "PIC32CZ CA70 144");
                if (choice.Is(AtmelSamv7ChipSelection.Pic32czca70144))
                {
                    Symbols.ArchChipPic32czca70.Value = true;
                    Symbols.Samv7MemFlash2048.Value = true;
                    Symbols.Samv7MemRam512.Value = true;
                    Symbols.Samv7QspiIsSpi.Value = true;
                    Symbols.Samv7HaveMcan1.Value = true;
                    if (!Symbols.Samv7Emac0.Value)
                    {
                        Symbols.Samv7HaveDac1.Value = true;
                    }
                    Symbols.Samv7HaveEbi.Value = true;
                    Symbols.Samv7HaveHsmci0.Value = true;
                    Symbols.Samv7HaveSdramc.Value = true;
                    Symbols.Samv7HaveSpi0.Value = true;
                    Symbols.Samv7HaveSpi1.Value = true;
                    Symbols.Samv7HaveTwihs2.Value = true;
                    Symbols.Samv7HaveUsbhs.Value = true;
                    Symbols.Samv7HaveUsart0.Value = true;
                    Symbols.Samv7HaveUsart1.Value = true;
                    Symbols.Samv7HaveUsart2.Value = true;
                }
            });

            ArchChipSame70 = this.Config<bool>("ARCH_CHIP_SAME70")
                .Default(false);
            if (Symbols.ArchChipSame70.Value)
            {
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveDpfpu.Value = true;
                Symbols.Armv7mHaveIcache.Value = true;
                Symbols.Armv7mHaveDcache.Value = true;
                Symbols.Armv7mHaveItcm.Value = true;
                Symbols.Armv7mHaveDtcm.Value = true;
            }

            ArchChipSame70q = this.Config<bool>("ARCH_CHIP_SAME70Q")
                .Default(false);
            if (Symbols.ArchChipSame70q.Value)
            {
                Symbols.ArchChipSame70.Value = true;
                Symbols.Samv7QspiIsSpi.Value = true;
                Symbols.Samv7HaveMcan1.Value = true;
                if (!Symbols.Samv7Emac0.Value)
                {
                    Symbols.Samv7HaveDac1.Value = true;
                }
                Symbols.Samv7HaveEbi.Value = true;
                Symbols.Samv7HaveHsmci0.Value = true;
                Symbols.Samv7HaveSdramc.Value = true;
                Symbols.Samv7HaveSpi0.Value = true;
                Symbols.Samv7HaveSpi1.Value = true;
                Symbols.Samv7HaveTwihs2.Value = true;
                Symbols.Samv7HaveUsbhs.Value = true;
                Symbols.Samv7HaveUsart0.Value = true;
                Symbols.Samv7HaveUsart1.Value = true;
                Symbols.Samv7HaveUsart2.Value = true;
            }

            ArchChipSame70n = this.Config<bool>("ARCH_CHIP_SAME70N")
                .Default(false);
            if (Symbols.ArchChipSame70n.Value)
            {
                Symbols.ArchChipSame70.Value = true;
                Symbols.Samv7QspiIsSpi.Value = true;
                Symbols.Samv7HaveMcan1.Value = true;
                if (!Symbols.Samv7Emac0.Value)
                {
                    Symbols.Samv7HaveDac1.Value = true;
                }
                Symbols.Samv7HaveHsmci0.Value = true;
                Symbols.Samv7HaveSpi0.Value = true;
                Symbols.Samv7HaveTwihs2.Value = true;
                Symbols.Samv7HaveUsbhs.Value = true;
                Symbols.Samv7HaveUsart0.Value = true;
                Symbols.Samv7HaveUsart1.Value = true;
                Symbols.Samv7HaveUsart2.Value = true;
            }

            ArchChipSame70j = this.Config<bool>("ARCH_CHIP_SAME70J")
                .Default(false);
            if (Symbols.ArchChipSame70j.Value)
            {
                Symbols.ArchChipSame70.Value = true;
                Symbols.Samv7QspiIsSpi.Value = true;
                Symbols.Samv7HaveUsbfs.Value = true;
                Symbols.Samv7HaveIsi8.Value = true;
                Symbols.Samv7HaveUsart0.Value = true;
                Symbols.Samv7HaveUsart1.Value = true;
            }

            ArchChipSamv71 = this.Config<bool>("ARCH_CHIP_SAMV71")
                .Default(false);
            if (Symbols.ArchChipSamv71.Value)
            {
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveDpfpu.Value = true;
                Symbols.Armv7mHaveIcache.Value = true;
                Symbols.Armv7mHaveDcache.Value = true;
                Symbols.Armv7mHaveItcm.Value = true;
                Symbols.Armv7mHaveDtcm.Value = true;
                Symbols.Samv7HaveMedialb.Value = true;
            }

            ArchChipSamv71q = this.Config<bool>("ARCH_CHIP_SAMV71Q")
                .Default(false);
            if (Symbols.ArchChipSamv71q.Value)
            {
                Symbols.ArchChipSamv71.Value = true;
                Symbols.Samv7QspiIsSpi.Value = true;
                Symbols.Samv7HaveMcan1.Value = true;
                if (!Symbols.Samv7Emac0.Value)
                {
                    Symbols.Samv7HaveDac1.Value = true;
                }
                Symbols.Samv7HaveEbi.Value = true;
                Symbols.Samv7HaveHsmci0.Value = true;
                Symbols.Samv7HaveSdramc.Value = true;
                Symbols.Samv7HaveSpi0.Value = true;
                Symbols.Samv7HaveSpi1.Value = true;
                Symbols.Samv7HaveTwihs2.Value = true;
                Symbols.Samv7HaveUsbhs.Value = true;
                Symbols.Samv7HaveUsart0.Value = true;
                Symbols.Samv7HaveUsart1.Value = true;
                Symbols.Samv7HaveUsart2.Value = true;
            }

            ArchChipSamv71n = this.Config<bool>("ARCH_CHIP_SAMV71N")
                .Default(false);
            if (Symbols.ArchChipSamv71n.Value)
            {
                Symbols.ArchChipSamv71.Value = true;
                Symbols.Samv7QspiIsSpi.Value = true;
                Symbols.Samv7HaveMcan1.Value = true;
                if (!Symbols.Samv7Emac0.Value)
                {
                    Symbols.Samv7HaveDac1.Value = true;
                }
                Symbols.Samv7HaveHsmci0.Value = true;
                Symbols.Samv7HaveSpi0.Value = true;
                Symbols.Samv7HaveTwihs2.Value = true;
                Symbols.Samv7HaveUsbhs.Value = true;
                Symbols.Samv7HaveUsart0.Value = true;
                Symbols.Samv7HaveUsart1.Value = true;
                Symbols.Samv7HaveUsart2.Value = true;
            }

            ArchChipSamv71j = this.Config<bool>("ARCH_CHIP_SAMV71J")
                .Default(false);
            if (Symbols.ArchChipSamv71j.Value)
            {
                Symbols.ArchChipSamv71.Value = true;
                Symbols.Samv7QspiIsSpi.Value = true;
                Symbols.Samv7HaveUsbfs.Value = true;
                Symbols.Samv7HaveIsi8.Value = true;
                Symbols.Samv7HaveUsart0.Value = true;
                Symbols.Samv7HaveUsart1.Value = true;
            }

            ArchChipPic32czca70 = this.Config<bool>("ARCH_CHIP_PIC32CZCA70")
                .Default(false);
            if (Symbols.ArchChipPic32czca70.Value)
            {
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveDpfpu.Value = true;
                Symbols.Armv7mHaveIcache.Value = true;
                Symbols.Armv7mHaveDcache.Value = true;
                Symbols.Armv7mHaveItcm.Value = true;
                Symbols.Armv7mHaveDtcm.Value = true;
            }

            Samv7MemFlash512 = this.Config<bool>("SAMV7_MEM_FLASH_512")
                .Default(false);

            Samv7MemFlash1024 = this.Config<bool>("SAMV7_MEM_FLASH_1024")
                .Default(false);

            Samv7MemFlash2048 = this.Config<bool>("SAMV7_MEM_FLASH_2048")
                .Default(false);

            ArchChipSamv7MemFlash = this.Config<Hex>("ARCH_CHIP_SAMV7_MEM_FLASH")
                .Default(static () => RuleValue.From("0x80000"), when: () => Samv7MemFlash512.Value)
                .Default(static () => RuleValue.From("0x100000"), when: () => Samv7MemFlash1024.Value)
                .Default(static () => RuleValue.From("0x200000"), when: () => Samv7MemFlash2048.Value);

            Samv7MemRam256 = this.Config<bool>("SAMV7_MEM_RAM_256")
                .Default(false);

            Samv7MemRam384 = this.Config<bool>("SAMV7_MEM_RAM_384")
                .Default(false);

            Samv7MemRam512 = this.Config<bool>("SAMV7_MEM_RAM_512")
                .Default(false);

            ArchChipSamv7MemRam = this.Config<Hex>("ARCH_CHIP_SAMV7_MEM_RAM")
                .Default(static () => RuleValue.From("0x40000"), when: () => Samv7MemRam256.Value)
                .Default(static () => RuleValue.From("0x60000"), when: () => Samv7MemRam384.Value)
                .Default(static () => RuleValue.From("0x80000"), when: () => Samv7MemRam512.Value);

            Samv7Mcan = this.Config<bool>("SAMV7_MCAN")
                .Default(false);

            Samv7HaveMcan1 = this.Config<bool>("SAMV7_HAVE_MCAN1")
                .Default(false);

            Samv7Afec = this.Config<bool>("SAMV7_AFEC")
                .Default(false);

            Samv7Dac = this.Config<bool>("SAMV7_DAC")
                .Default(false);

            Samv7Qencoder = this.Config<bool>("SAMV7_QENCODER")
                .Default(false);

            Samv7HaveDac1 = this.Config<bool>("SAMV7_HAVE_DAC1")
                .Default(false);

            Samv7HaveEbi = this.Config<bool>("SAMV7_HAVE_EBI")
                .Default(false);

            Samv7Eefc = this.Config<bool>("SAMV7_EEFC")
                .Default(false);

            Samv7Emac = this.Config<bool>("SAMV7_EMAC")
                .Default(false)
                .Help("NOTE that write-through caching is automatically selected.  This is\nto work around issues with the RX and TX descriptors with are 8-bytes\nin size.  But the D-Cache cache line size is 32-bytes.  That means\nthat you cannot reload, clean or invalidate a descriptor without also\neffecting three neighboring descriptors.  Setting write through mode\neliminates the need for cleaning.  If only reloading and invalidating\nare done, then there is no problem.");
            if (Symbols.Samv7Emac.Value)
            {
                if (Symbols.Armv7mDcache.Value)
                {
                    Symbols.Armv7mDcacheWritethrough.Value = true;
                }
                Symbols.ArchHaveNetdevStatistics.Value = true;
            }

            Samv7Hsmci = this.Config<bool>("SAMV7_HSMCI")
                .Default(false);

            Samv7HaveHsmci0 = this.Config<bool>("SAMV7_HAVE_HSMCI0")
                .Default(false);

            Samv7HaveIsi8 = this.Config<bool>("SAMV7_HAVE_ISI8")
                .Default(false);

            Samv7HaveMedialb = this.Config<bool>("SAMV7_HAVE_MEDIALB")
                .Default(false);

            Samv7Pwm = this.Config<bool>("SAMV7_PWM")
                .Default(false);
            if (Symbols.Samv7Pwm.Value)
            {
                Symbols.ArchHavePwmOverwrite.Value = true;
                Symbols.ArchHavePwmDeadtime.Value = true;
            }

            Samv7HaveSdramc = this.Config<bool>("SAMV7_HAVE_SDRAMC")
                .Default(false);

            Samv7HaveSpi0 = this.Config<bool>("SAMV7_HAVE_SPI0")
                .Default(false);

            Samv7HaveSpi1 = this.Config<bool>("SAMV7_HAVE_SPI1")
                .Default(false);

            Samv7QspiIsSpi = this.Config<bool>("SAMV7_QSPI_IS_SPI")
                .Default(false);

            Samv7Ssc = this.Config<bool>("SAMV7_SSC")
                .Default(false);

            Samv7HaveTc = this.Config<bool>("SAMV7_HAVE_TC")
                .Default(false);

            Samv7HaveTwihs2 = this.Config<bool>("SAMV7_HAVE_TWIHS2")
                .Default(false);

            Samv7HaveUsbfs = this.Config<bool>("SAMV7_HAVE_USBFS")
                .Default(false);

            Samv7HaveUsbhs = this.Config<bool>("SAMV7_HAVE_USBHS")
                .Default(false);

            Samv71wiredriver = this.Config<bool>("SAMV7_1WIREDRIVER")
                .Default(false);

            Samv7LinSocket = this.Config<bool>("SAMV7_LIN_SOCKET")
                .Default(false);

            Samv7UsartIsSpiMaster = this.Config<bool>("SAMV7_USART_IS_SPI_MASTER")
                .Default(false);

            Samv7HaveUsart0 = this.Config<bool>("SAMV7_HAVE_USART0")
                .Default(false);

            Samv7HaveUsart1 = this.Config<bool>("SAMV7_HAVE_USART1")
                .Default(false);

            Samv7HaveUsart2 = this.Config<bool>("SAMV7_HAVE_USART2")
                .Default(false);

            Samv7Spi = this.Config<bool>("SAMV7_SPI")
                .Default(false);

            Samv7SpiMaster = this.Config<bool>("SAMV7_SPI_MASTER")
                .Default(false);

            Samv7SpiSlave = this.Config<bool>("SAMV7_SPI_SLAVE")
                .Default(false);

            PeripheralSelection = this.Add(new Samv7PeripheralSelectionMenu());

            SelectedJtagIoConfiguration = this.Choice<JtagIoConfiguration>(choice =>
            {
                choice.Prompt("JTAG IO Configuration");
                choice.Default(JtagIoConfiguration.FullEnable);
                choice.Help("JTAG Enable settings (by default the IO for JTAG-DP and SW-DP are\nenabled)");

                choice.Option(JtagIoConfiguration.Disable, "SAMV7_JTAG_DISABLE", "Disable all JTAG IO")
                    .Help("JTAG Enable settings (by default the IO for JTAG-DP and SW-DP are\nenabled)\n\nWhen JTAG is disabled PB4-BP7 is assigned as a GPIO and can be\nconfigured for use as GPIO or a Peripheral");

                choice.Option(JtagIoConfiguration.FullEnable, "SAMV7_JTAG_FULL_ENABLE", "Enable full JTAG IO to use JTAG-DP + SW-DP")
                    .Help("The JTAG IO is configured for both JTAG-DP + SW-DP\"\n\nPB4 is TDI\nPB5 is TDO/TRACESWO\nPB6 is TMS/SWDIO\nPB7 is TCK/SWCLK");

                choice.Option(JtagIoConfiguration.FullSwEnable, "SAMV7_JTAG_FULL_SW_ENABLE", "Set JTAG-DP IO disabled and Full SW-DP IO enabled")
                    .Help("JTAG  IO is configured for SW-DP with Trace\"\n\nPB5 is TDO/TRACESWO\nPB6 is TMS/SWDIO\nPB7 is TCK/SWCLK");

                choice.Option(JtagIoConfiguration.SwEnable, "SAMV7_JTAG_SW_ENABLE", "Set JTAG-DP IO disabled and SW-DP IO enabled")
                    .Help("JTAG  IO is configured for SW-DP without Trace \"\n\nPB6 is TMS/SWDIO\nPB7 is TCK/SWCLK");
            });

            SelectedErasePinConfiguration = this.Choice<ErasePinConfiguration>(choice =>
            {
                choice.Prompt("ERASE Pin Configuration");
                choice.Default(ErasePinConfiguration.Enable);
                choice.Help("ERASE Pin Enable settings (by default ERASE pin is enabled)");

                choice.Option(ErasePinConfiguration.Disable, "SAMV7_ERASE_DISABLE", "Disable ERASE Pin")
                    .Help("ERASE Pin Enable settings (by default ERASE pin is enabled)\n\nWhen the ERASE pin is disabled PB12 is assigned as a GPIO and can be\nconfigured for use as GPIO or a Peripheral.\n\nN.B. a low level must be ensured at startup to prevent Flash erase before\nthe user application sets PB12 into PIO mode,");

                choice.Option(ErasePinConfiguration.Enable, "SAMV7_ERASE_ENABLE", "Enable ERASE Pin")
                    .Help("The ERASE pin is configured to reinitialize the Flash content.");
            });

            Samv7Systemreset = this.Config<bool>("SAMV7_SYSTEMRESET", isMenu: true)
                .Prompt("Enable System Reset")
                .Help("Enable up_systemreset");
            if (Symbols.Samv7Systemreset.Value)
            {
                Symbols.ArchHaveReset.Value = true;
            }

            if (Samv7Systemreset.Value)
            {
                Samv7ExtresetErst = this.Config<int>("SAMV7_EXTRESET_ERST")
                    .Prompt("Drive External nRST duration")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("16"))
                    .Help("Define if the external reset (nRST) will be generated in up_systemreset\nand for how long:\n\n- A value of 0 will not drive the external reset\n- A value of 1-6 will drive the external reset for 2^SAMV7_EXTRESET_ERST\n  slow clock cycles.");
            }

            Samv7GpioIrq = this.Config<bool>("SAMV7_GPIO_IRQ", isMenu: true)
                .Prompt("GPIO pin interrupts")
                .Help("Enable support for interrupting GPIO pins");

            if (Samv7GpioIrq.Value)
            {
                Samv7GpioaIrq = this.Config<bool>("SAMV7_GPIOA_IRQ")
                    .Prompt("GPIOA interrupts")
                    .Default(false);

                Samv7GpiobIrq = this.Config<bool>("SAMV7_GPIOB_IRQ")
                    .Prompt("GPIOB interrupts")
                    .Default(false);

                Samv7GpiocIrq = this.Config<bool>("SAMV7_GPIOC_IRQ")
                    .Prompt("GPIOC interrupts")
                    .Default(false);

                Samv7GpiodIrq = this.Config<bool>("SAMV7_GPIOD_IRQ")
                    .Prompt("GPIOD interrupts")
                    .Default(false);

                Samv7GpioeIrq = this.Config<bool>("SAMV7_GPIOE_IRQ")
                    .Prompt("GPIOE interrupts")
                    .Default(false);
            }

            if (Symbols.Samv7Wdt.Value || Symbols.Samv7Rswdt.Value)
            {
                WatchdogConfiguration = this.Add(new Samv7WatchdogConfigurationMenu());
            }

            Samv7Progmem = this.Config<bool>("SAMV7_PROGMEM", isMenu: true)
                .Prompt("FLASH program memory")
                .Default(false)
                .Help("Enable support FLASH interfaces as defined in include/nuttx/progmem.h");
            if (Symbols.Samv7Progmem.Value)
            {
                Symbols.ArchHaveProgmem.Value = true;
                Symbols.Samv7Eefc.Value = true;
            }

            if (Samv7Progmem.Value)
            {
                Samv7ProgmemNsectors = this.Config<int>("SAMV7_PROGMEM_NSECTORS")
                    .Prompt("Number of 128KB sectors")
                    .Default(4, when: () => Samv7MemFlash512.Value)
                    .Default(8, when: () => Samv7MemFlash1024.Value)
                    .Default(16, when: () => Samv7MemFlash2048.Value)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("16"))
                    .Help("This is the number of 128KB FLASH sectors at the end of the program\nflash memory that will be reserved for use with by the interfaces\nprototyped in include/nuttx/progmem.h");
            }

            Samv7UserSignature = this.Config<bool>("SAMV7_USER_SIGNATURE")
                .Prompt("FLASH user signature")
                .Default(false)
                .Help("Each SAMv7 product contains a user signature area of 512 bytes in\nembedded flash. It is possible to read, write and erase this area.\nData stored in this area are not erased by asserting ERASE pin or by\nsoftware ERASE command.");
            if (Symbols.Samv7UserSignature.Value)
            {
                Symbols.Samv7Eefc.Value = true;
            }

            if (Symbols.Samv7Sdramc.Value)
            {
                SdramConfiguration = this.Add(new Samv7SdramConfigurationMenu());
            }

            if (Samv7HaveUsart0.Value || Samv7HaveUsart1.Value || Samv7HaveUsart2.Value)
            {
                SerialDriverConfiguration = this.Add(new Samv7SerialDriverConfigurationMenu());
            }

            if (Samv7Spi.Value)
            {
                SpiDeviceDriverConfiguration = this.Add(new Samv7SpiDeviceDriverConfigurationMenu());
            }

            if (Symbols.Samv7Qspi.Value && !Symbols.Samv7QspiSpiMode.Value)
            {
                QspiDeviceDriverConfiguration = this.Add(new Samv7QspiDeviceDriverConfigurationMenu());
            }

            if (Symbols.Samv7Twihs0.Value || Symbols.Samv7Twihs1.Value || Symbols.Samv7Twihs2.Value)
            {
                TwihsDeviceDriverOptions = this.Add(new Samv7TwihsDeviceDriverOptionsMenu());
            }

            if (Samv7Ssc.Value)
            {
                SscConfiguration = this.Add(new Samv7SscConfigurationMenu());
            }

            if (Samv7HaveTc.Value)
            {
                TimerCounterConfiguration = this.Add(new Samv7TimerCounterConfigurationMenu());
            }

            if (Samv7Dac.Value)
            {
                DacDeviceDriverConfiguration = this.Add(new Samv7DacDeviceDriverConfigurationMenu());
            }

            if (Samv7Hsmci.Value)
            {
                HsmciDeviceDriverOptions = this.Add(new Samv7HsmciDeviceDriverOptionsMenu());
            }

            if (Symbols.Samv7Emac0.Value)
            {
                EmacDeviceDriverOptions = this.Add(new Samv7EmacDeviceDriverOptionsMenu());
            }

            if (Symbols.Samv7Usbdevhs.Value)
            {
                UsbHighSpeedDeviceControllerDriverDcdOptions = this.Add(new Samv7UsbHighSpeedDeviceControllerDriverDcdOptionsMenu());
            }

            if (Samv7Mcan.Value)
            {
                Samv7McanQueueMode = this.Config<bool>("SAMV7_MCAN_QUEUE_MODE")
                    .Prompt("MCAN QUEUE mode (vs FIFO mode)")
                    .Default(false);

                McanDeviceDriverOptions = this.Add(new Samv7McanDeviceDriverOptionsMenu());
            }

            if (Symbols.SensorsQencoder.Value)
            {
                if (Samv7HaveTc.Value)
                {
                    QEncoderDriver = this.Add(new Samv7QEncoderDriverMenu());
                }
            }
        }
    }
}

internal sealed class Samv7PeripheralSelectionMenu : Menu
{
    public enum AfecTriggerMode { Tioatrig, Pwmtrig, Swtrig }
    public enum AfecTriggerMode2 { Tioatrig, Pwmtrig, Swtrig }
    public enum Uart0DriverConfiguration { Serialdriver, Value1wiredriver }
    public enum Uart1DriverConfiguration { Serialdriver, Value1wiredriver }
    public enum Uart2DriverConfiguration { Serialdriver, Value1wiredriver }
    public enum Uart3DriverConfiguration { Serialdriver, Value1wiredriver }
    public enum Uart4DriverConfiguration { Serialdriver, Value1wiredriver }
    public enum Usart0DriverConfiguration { Serialdriver, Value1wiredriver, LinSocket, SpiMaster }
    public enum Usart1DriverConfiguration { Serialdriver, Value1wiredriver, LinSocket, SpiMaster }
    public enum Usart2DriverConfiguration { Serialdriver, Value1wiredriver, LinSocket, SpiMaster }
    public Config<bool> Samv7Acc { get; private set; } = null!;
    public Config<bool> Samv7Adc { get; private set; } = null!;
    public Config<bool> Samv7AfecSwtrig { get; private set; } = null!;
    public Config<bool> Samv7AfecTioatrig { get; private set; } = null!;
    public Config<bool> Samv7AfecPwmtrig { get; private set; } = null!;
    public Config<bool> Samv7Afec0 { get; private set; } = null!;
    public Config<int> Samv7Afec0Res { get; private set; } = null!;
    public Config<bool> Samv7AfecDma { get; private set; } = null!;
    public Config<int> Samv7AfecDmasamples { get; private set; } = null!;
    public Choice<AfecTriggerMode> SelectedAfecTriggerMode { get; private set; } = null!;
    public Config<int> Samv7Afec0Tioafreq { get; private set; } = null!;
    public Config<int> Samv7Afec0Tioachan { get; private set; } = null!;
    public Config<int> Samv7Afec0Pwmevent { get; private set; } = null!;
    public Config<bool> Samv7Afec1 { get; private set; } = null!;
    public Config<int> Samv7Afec1Res { get; private set; } = null!;
    public Config<bool> Samv7AfecDma2 { get; private set; } = null!;
    public Config<int> Samv7AfecDmasamples2 { get; private set; } = null!;
    public Choice<AfecTriggerMode2> SelectedAfecTriggerMode2 { get; private set; } = null!;
    public Config<int> Samv7Afec1Tioafreq { get; private set; } = null!;
    public Config<int> Samv7Afec1Tioachan { get; private set; } = null!;
    public Config<int> Samv7Afec1Pwmevent { get; private set; } = null!;
    public Config<bool> Samv7Mcan0 { get; private set; } = null!;
    public Config<bool> Samv7Mcan1 { get; private set; } = null!;
    public Config<bool> Samv7Dac0 { get; private set; } = null!;
    public Config<bool> Samv7Dac1 { get; private set; } = null!;
    public Config<bool> Samv7Ebi { get; private set; } = null!;
    public Config<bool> Samv7Emac0 { get; private set; } = null!;
    public Config<bool> Samv7Xdmac { get; private set; } = null!;
    public Config<bool> Samv7Hsmci0 { get; private set; } = null!;
    public Config<bool> Samv7Isi { get; private set; } = null!;
    public Config<bool> Samv7Mlb { get; private set; } = null!;
    public Config<bool> Samv7Pwm0 { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Sync { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Ch0 { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Ch0Lonly { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Ch0Comp { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Ch1 { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Ch1Lonly { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Ch1Comp { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Ch1Sync { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Ch2 { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Ch2Lonly { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Ch2Comp { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Ch2Sync { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Ch3 { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Ch3Lonly { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Ch3Comp { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Ch3Sync { get; private set; } = null!;
    public Samv7PwmComparisonUnitsMenu PwmComparisonUnits { get; private set; } = null!;
    public Samv7PwmFaultInputsMenu PwmFaultInputs { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Event0 { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Event1 { get; private set; } = null!;
    public Config<bool> Samv7Pwm1 { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Sync { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Ch0 { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Ch0Lonly { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Ch0Comp { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Ch1 { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Ch1Lonly { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Ch1Comp { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Ch1Sync { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Ch2 { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Ch2Lonly { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Ch2Comp { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Ch2Sync { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Ch3 { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Ch3Lonly { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Ch3Comp { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Ch3Sync { get; private set; } = null!;
    public Samv7PwmComparisonUnitsMenu2 PwmComparisonUnits2 { get; private set; } = null!;
    public Samv7PwmFaultInputsMenu2 PwmFaultInputs2 { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Event0 { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Event1 { get; private set; } = null!;
    public Config<bool> Samv7Qspi { get; private set; } = null!;
    public Config<bool> Samv7QspiSpiMode { get; private set; } = null!;
    public Config<bool> Samv7Rtc { get; private set; } = null!;
    public Config<bool> Samv7Rtt { get; private set; } = null!;
    public Config<bool> Samv7Sdramc { get; private set; } = null!;
    public Config<bool> Samv7Smc { get; private set; } = null!;
    public Config<bool> Samv7Spi0 { get; private set; } = null!;
    public Config<bool> Samv7Spi1 { get; private set; } = null!;
    public Config<bool> Samv7Ssc0 { get; private set; } = null!;
    public Config<bool> Samv7Tc0 { get; private set; } = null!;
    public Config<bool> Samv7Tc1 { get; private set; } = null!;
    public Config<bool> Samv7Tc2 { get; private set; } = null!;
    public Config<bool> Samv7Tc3 { get; private set; } = null!;
    public Config<bool> Samv7Trng { get; private set; } = null!;
    public Config<bool> Samv7Twihs0 { get; private set; } = null!;
    public Config<bool> Samv7Twihs1 { get; private set; } = null!;
    public Config<bool> Samv7Twihs2 { get; private set; } = null!;
    public Config<bool> Samv7Uart0 { get; private set; } = null!;
    public Choice<Uart0DriverConfiguration> SelectedUart0DriverConfiguration { get; private set; } = null!;
    public Config<bool> Samv7Uart1 { get; private set; } = null!;
    public Choice<Uart1DriverConfiguration> SelectedUart1DriverConfiguration { get; private set; } = null!;
    public Config<bool> Samv7Uart2 { get; private set; } = null!;
    public Choice<Uart2DriverConfiguration> SelectedUart2DriverConfiguration { get; private set; } = null!;
    public Config<bool> Samv7Uart3 { get; private set; } = null!;
    public Choice<Uart3DriverConfiguration> SelectedUart3DriverConfiguration { get; private set; } = null!;
    public Config<bool> Samv7Uart4 { get; private set; } = null!;
    public Choice<Uart4DriverConfiguration> SelectedUart4DriverConfiguration { get; private set; } = null!;
    public Config<bool> Samv7Usbdevfs { get; private set; } = null!;
    public Config<bool> Samv7Usbdevhs { get; private set; } = null!;
    public Config<bool> Samv7Usbhostfs { get; private set; } = null!;
    public Config<bool> Samv7Usbhosths { get; private set; } = null!;
    public Config<bool> Samv7Usart0 { get; private set; } = null!;
    public Choice<Usart0DriverConfiguration> SelectedUsart0DriverConfiguration { get; private set; } = null!;
    public Config<bool> Samv7Usart0Rs485mode { get; private set; } = null!;
    public Config<int> Samv7Usart0LinBaud { get; private set; } = null!;
    public Config<bool> Samv7Usart1 { get; private set; } = null!;
    public Choice<Usart1DriverConfiguration> SelectedUsart1DriverConfiguration { get; private set; } = null!;
    public Config<bool> Samv7Usart1Rs485mode { get; private set; } = null!;
    public Config<int> Samv7Usart1LinBaud { get; private set; } = null!;
    public Config<bool> Samv7Usart2 { get; private set; } = null!;
    public Choice<Usart2DriverConfiguration> SelectedUsart2DriverConfiguration { get; private set; } = null!;
    public Config<bool> Samv7Usart2Rs485mode { get; private set; } = null!;
    public Config<int> Samv7Usart2LinBaud { get; private set; } = null!;
    public Config<bool> Samv7LinRegdebug { get; private set; } = null!;
    public Config<bool> Samv7Wdt { get; private set; } = null!;
    public Config<bool> Samv7Rswdt { get; private set; } = null!;

    internal Samv7PeripheralSelectionMenu() : base("SAMV7 Peripheral Selection")
    {
        Samv7Acc = this.Config<bool>("SAMV7_ACC")
            .Prompt("Analog Comparator (ACC)")
            .Default(false);

        Samv7Adc = this.Config<bool>("SAMV7_ADC")
            .Prompt("12-bit ADC Controller (ADC)")
            .Default(false);

        Samv7AfecSwtrig = this.Config<bool>("SAMV7_AFEC_SWTRIG")
            .Default(false);

        Samv7AfecTioatrig = this.Config<bool>("SAMV7_AFEC_TIOATRIG")
            .Default(false);

        Samv7AfecPwmtrig = this.Config<bool>("SAMV7_AFEC_PWMTRIG")
            .Default(false);

        Samv7Afec0 = this.Config<bool>("SAMV7_AFEC0", isMenu: true)
            .Prompt("Analog Front End 0 (AFEC0)")
            .Default(false)
            .Help("Support for AFEC0 (ADC) driver.");
        if (Symbols.Samv7Afec0.Value)
        {
            Symbols.Samv7Afec.Value = true;
        }

        if (Samv7Afec0.Value)
        {
            Samv7Afec0Res = this.Config<int>("SAMV7_AFEC0_RES")
                .Prompt("AFEC0 Resolution")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"))
                .Help("0               no average\n1               low resolution\n2               OSR4\n3               OSR16\n4               OSR64\n5               OSR256");

            if (Symbols.Samv7Xdmac.Value)
            {
                Samv7AfecDma = this.Config<bool>("SAMV7_AFEC_DMA")
                    .Prompt("DMA Support")
                    .Default(false)
                    .Help("Enables transfer of converted data over DMA.");
            }

            if (Symbols.Samv7AfecDma.Value)
            {
                Samv7AfecDmasamples = this.Config<int>("SAMV7_AFEC_DMASAMPLES")
                    .Prompt("Number of DMA samples")
                    .Default(2)
                    .Help("Number of DMA samples to be transferred. Number of samples less than\n2 might be inneficient.");
            }

            SelectedAfecTriggerMode = this.Choice<AfecTriggerMode>(choice =>
            {
                choice.Prompt("AFEC Trigger mode");
                choice.Default(AfecTriggerMode.Tioatrig);

                choice.Option(AfecTriggerMode.Tioatrig, "SAMV7_AFEC0_TIOATRIG", "Timer/counter trigger")
                    .Help("Use output of Timer/Counter as a trigger.");
                if (choice.Is(AfecTriggerMode.Tioatrig))
                {
                    Symbols.Samv7AfecTioatrig.Value = true;
                }

                choice.Option(AfecTriggerMode.Pwmtrig, "SAMV7_AFEC0_PWMTRIG", "PWM trigger")
                    .Help("Use output of PWM as a trigger.");
                if (choice.Is(AfecTriggerMode.Pwmtrig))
                {
                    Symbols.Samv7AfecPwmtrig.Value = true;
                }

                choice.Option(AfecTriggerMode.Swtrig, "SAMV7_AFEC0_SWTRIG", "Software trigger")
                    .Help("Use software trigger.");
                if (choice.Is(AfecTriggerMode.Swtrig))
                {
                    Symbols.Samv7AfecSwtrig.Value = true;
                }
            });

            if (SelectedAfecTriggerMode.Is(AfecTriggerMode.Tioatrig))
            {
                Samv7Afec0Tioafreq = this.Config<int>("SAMV7_AFEC0_TIOAFREQ")
                    .Prompt("AFEC sampling frequency")
                    .Default(1000)
                    .Help("This setting provides the rate at which the timer will driver AFEC\nsampling.");

                Samv7Afec0Tioachan = this.Config<int>("SAMV7_AFEC0_TIOACHAN")
                    .Prompt("Timer/counter channel number")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                    .Help("Number of TC channel to trigger the AFEC conversion.");
            }

            if (SelectedAfecTriggerMode.Is(AfecTriggerMode.Pwmtrig))
            {
                Samv7Afec0Pwmevent = this.Config<int>("SAMV7_AFEC0_PWMEVENT")
                    .Prompt("PWM Event Line")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("PWM event line used for AFEC triggering. Can be either 0 or 1.");
            }
        }

        Samv7Afec1 = this.Config<bool>("SAMV7_AFEC1", isMenu: true)
            .Prompt("Analog Front End 1 (AFEC1)")
            .Default(false)
            .Help("Support for AFEC1 (ADC) driver.");
        if (Symbols.Samv7Afec1.Value)
        {
            Symbols.Samv7Afec.Value = true;
        }

        if (Samv7Afec1.Value)
        {
            Samv7Afec1Res = this.Config<int>("SAMV7_AFEC1_RES")
                .Prompt("AFEC1 Resolution")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"))
                .Help("0               no average\n1               low resolution\n2               OSR4\n3               OSR16\n4               OSR64\n5               OSR256");

            if (Symbols.Samv7Xdmac.Value)
            {
                Samv7AfecDma2 = this.Config<bool>("SAMV7_AFEC_DMA")
                    .Prompt("DMA Support")
                    .Default(false)
                    .Help("Enables transfer of converted data over DMA.");
            }

            if (Symbols.Samv7AfecDma.Value)
            {
                Samv7AfecDmasamples2 = this.Config<int>("SAMV7_AFEC_DMASAMPLES")
                    .Prompt("Number of DMA samples")
                    .Default(2)
                    .Help("Number of DMA samples to be transferred. Number of samples less than\n2 might be inneficient.");
            }

            SelectedAfecTriggerMode2 = this.Choice<AfecTriggerMode2>(choice =>
            {
                choice.Prompt("AFEC Trigger mode");
                choice.Default(AfecTriggerMode2.Tioatrig);

                choice.Option(AfecTriggerMode2.Tioatrig, "SAMV7_AFEC1_TIOATRIG", "Timer/counter trigger")
                    .Help("Use output of Timer/Counter as a trigger.");
                if (choice.Is(AfecTriggerMode2.Tioatrig))
                {
                    Symbols.Samv7AfecTioatrig.Value = true;
                }

                choice.Option(AfecTriggerMode2.Pwmtrig, "SAMV7_AFEC1_PWMTRIG", "PWM trigger")
                    .Help("Use output of PWM as a trigger.");
                if (choice.Is(AfecTriggerMode2.Pwmtrig))
                {
                    Symbols.Samv7AfecPwmtrig.Value = true;
                }

                choice.Option(AfecTriggerMode2.Swtrig, "SAMV7_AFEC1_SWTRIG", "Software trigger")
                    .Help("Use software trigger.");
                if (choice.Is(AfecTriggerMode2.Swtrig))
                {
                    Symbols.Samv7AfecSwtrig.Value = true;
                }
            });

            if (SelectedAfecTriggerMode2.Is(AfecTriggerMode2.Tioatrig))
            {
                Samv7Afec1Tioafreq = this.Config<int>("SAMV7_AFEC1_TIOAFREQ")
                    .Prompt("AFEC sampling frequency")
                    .Default(1000)
                    .Help("This setting provides the rate at which the timer will driver ADC\nsampling.");

                Samv7Afec1Tioachan = this.Config<int>("SAMV7_AFEC1_TIOACHAN")
                    .Prompt("Timer/counter channel number")
                    .Default(3)
                    .Range(static () => RuleValue.From("3"), static () => RuleValue.From("5"))
                    .Help("Number of TC channel to trigger the AFEC conversion.");
            }

            if (SelectedAfecTriggerMode2.Is(AfecTriggerMode2.Pwmtrig))
            {
                Samv7Afec1Pwmevent = this.Config<int>("SAMV7_AFEC1_PWMEVENT")
                    .Prompt("PWM Event Line")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("PWM event line used for AFEC triggering. Can be either 0 or 1.");
            }
        }

        Samv7Mcan0 = this.Config<bool>("SAMV7_MCAN0")
            .Prompt("CAN controller 0 (MCAN0)")
            .Default(false);
        if (Symbols.Samv7Mcan0.Value)
        {
            Symbols.Can.Value = true;
            Symbols.ArchHaveCanErrors.Value = true;
            Symbols.CanTxready.Value = true;
            Symbols.Samv7Mcan.Value = true;
        }

        if (Symbols.Samv7HaveMcan1.Value)
        {
            Samv7Mcan1 = this.Config<bool>("SAMV7_MCAN1")
                .Prompt("CAN controller 1 (MCAN1)")
                .Default(false);
            if (Symbols.Samv7Mcan1.Value)
            {
                Symbols.Can.Value = true;
                Symbols.ArchHaveCanErrors.Value = true;
                Symbols.CanTxready.Value = true;
                Symbols.Samv7Mcan.Value = true;
            }
        }

        Samv7Dac0 = this.Config<bool>("SAMV7_DAC0")
            .Prompt("Digital To Analog Converter 0 (DAC0)")
            .Default(false);
        if (Symbols.Samv7Dac0.Value)
        {
            Symbols.Samv7Dac.Value = true;
        }

        if (Symbols.Samv7HaveDac1.Value)
        {
            Samv7Dac1 = this.Config<bool>("SAMV7_DAC1")
                .Prompt("Digital To Analog Converter 1 (DAC1)")
                .Default(false);
            if (Symbols.Samv7Dac1.Value)
            {
                Symbols.Samv7Dac.Value = true;
            }
        }

        if (Symbols.Samv7HaveEbi.Value)
        {
            Samv7Ebi = this.Config<bool>("SAMV7_EBI")
                .Prompt("External Bus Interface (EBI)")
                .Default(false);
        }

        Samv7Emac0 = this.Config<bool>("SAMV7_EMAC0")
            .Prompt("Ethernet MAC (GMAC)")
            .Default(false);
        if (Symbols.Samv7Emac0.Value)
        {
            Symbols.Samv7Emac.Value = true;
            Symbols.Netdevices.Value = true;
            Symbols.ArchHavePhy.Value = true;
        }

        Samv7Xdmac = this.Config<bool>("SAMV7_XDMAC")
            .Prompt("Central DMA (XDMA)")
            .Default(false);
        if (Symbols.Samv7Xdmac.Value)
        {
            Symbols.ArchDma.Value = true;
        }

        if (Symbols.Samv7HaveHsmci0.Value)
        {
            Samv7Hsmci0 = this.Config<bool>("SAMV7_HSMCI0")
                .Prompt("High Speed Multimedia Card Interface (HSMCI)")
                .Default(false);
            if (Symbols.Samv7Hsmci0.Value)
            {
                Symbols.Samv7Hsmci.Value = true;
                Symbols.ArchHaveSdio.Value = true;
                Symbols.Mmcsd.Value = true;
            }
        }

        Samv7Isi = this.Config<bool>("SAMV7_ISI")
            .Prompt("Image Sensor Interface (ISI)")
            .Default(false);

        if (Symbols.Samv7HaveMedialb.Value)
        {
            Samv7Mlb = this.Config<bool>("SAMV7_MLB")
                .Prompt("Media LB Interface")
                .Default(false);
        }

        Samv7Pwm0 = this.Config<bool>("SAMV7_PWM0", isMenu: true)
            .Prompt("Pulse Width Modulation Controller 0 (PWM0)")
            .Default(false)
            .Help("Support for PWM0 controller");
        if (Symbols.Samv7Pwm0.Value)
        {
            Symbols.Samv7Pwm.Value = true;
        }

        if (Samv7Pwm0.Value)
        {
            Samv7Pwm0Sync = this.Config<bool>("SAMV7_PWM0_SYNC")
                .Prompt("PWM0 synchronous channels")
                .Default(false)
                .Help("This option makes the synchronization between channels possible.\nThis means every synchronized channel has the same clock, the\nsame period and the same alignment. If any channel is defined\nas synchronous, channel 0 is defined as synchronous too because\nchannel 0's counter is used by other synchronous channels.\nThis option automatically defines channel 0 as synchronous.");

            Samv7Pwm0Ch0 = this.Config<bool>("SAMV7_PWM0_CH0")
                .Prompt("PWM0 Channel 0")
                .Default(false);

            if (Samv7Pwm0Ch0.Value)
            {
                Samv7Pwm0Ch0Lonly = this.Config<bool>("SAMV7_PWM0_CH0_LONLY")
                    .Prompt("Use only L output")
                    .Default(false);

                if (!Samv7Pwm0Ch0Lonly.Value)
                {
                    Samv7Pwm0Ch0Comp = this.Config<bool>("SAMV7_PWM0_CH0_COMP")
                        .Prompt("Use complementary output")
                        .Default(false);
                }
            }

            Samv7Pwm0Ch1 = this.Config<bool>("SAMV7_PWM0_CH1")
                .Prompt("PWM0 Channel 1")
                .Default(false);

            if (Samv7Pwm0Ch1.Value)
            {
                Samv7Pwm0Ch1Lonly = this.Config<bool>("SAMV7_PWM0_CH1_LONLY")
                    .Prompt("Use only L output")
                    .Default(false);

                if (!Samv7Pwm0Ch1Lonly.Value)
                {
                    Samv7Pwm0Ch1Comp = this.Config<bool>("SAMV7_PWM0_CH1_COMP")
                        .Prompt("Use complementary output")
                        .Default(false);
                }

                if (Samv7Pwm0Sync.Value)
                {
                    Samv7Pwm0Ch1Sync = this.Config<bool>("SAMV7_PWM0_CH1_SYNC")
                        .Prompt("Synchronous channel")
                        .Default(false);
                }
            }

            Samv7Pwm0Ch2 = this.Config<bool>("SAMV7_PWM0_CH2")
                .Prompt("PWM0 Channel 2")
                .Default(false);

            if (Samv7Pwm0Ch2.Value)
            {
                Samv7Pwm0Ch2Lonly = this.Config<bool>("SAMV7_PWM0_CH2_LONLY")
                    .Prompt("Use only L output")
                    .Default(false);

                if (!Samv7Pwm0Ch2Lonly.Value)
                {
                    Samv7Pwm0Ch2Comp = this.Config<bool>("SAMV7_PWM0_CH2_COMP")
                        .Prompt("Use complementary output")
                        .Default(false);
                }

                if (Samv7Pwm0Sync.Value)
                {
                    Samv7Pwm0Ch2Sync = this.Config<bool>("SAMV7_PWM0_CH2_SYNC")
                        .Prompt("Synchronous channel")
                        .Default(false);
                }
            }

            Samv7Pwm0Ch3 = this.Config<bool>("SAMV7_PWM0_CH3")
                .Prompt("PWM0 Channel 3")
                .Default(false);

            if (Samv7Pwm0Ch3.Value)
            {
                Samv7Pwm0Ch3Lonly = this.Config<bool>("SAMV7_PWM0_CH3_LONLY")
                    .Prompt("Use only L output")
                    .Default(false);

                if (!Samv7Pwm0Ch3Lonly.Value)
                {
                    Samv7Pwm0Ch3Comp = this.Config<bool>("SAMV7_PWM0_CH3_COMP")
                        .Prompt("Use complementary output")
                        .Default(false);
                }

                if (Samv7Pwm0Sync.Value)
                {
                    Samv7Pwm0Ch3Sync = this.Config<bool>("SAMV7_PWM0_CH3_SYNC")
                        .Prompt("Synchronous channel")
                        .Default(false);
                }
            }

            PwmComparisonUnits = this.Add(new Samv7PwmComparisonUnitsMenu());

            PwmFaultInputs = this.Add(new Samv7PwmFaultInputsMenu());

            Samv7Pwm0Event0 = this.Config<bool>("SAMV7_PWM0_EVENT0")
                .Prompt("Generate trigger on Event Line 0")
                .Default(false)
                .Help("PWM allows trigger generation on event lines. This can be\nused for ADC conversion triggering for example. It is\nnecessary to set a comparison unit in order to generate an\nevent.");

            Samv7Pwm0Event1 = this.Config<bool>("SAMV7_PWM0_EVENT1")
                .Prompt("Generate trigger on Event Line 1")
                .Default(false)
                .Help("PWM allows trigger generation on event lines. This can be\nused for ADC conversion triggering for example. It is\nnecessary to set a comparison unit in order to generate an\nevent.");
        }

        Samv7Pwm1 = this.Config<bool>("SAMV7_PWM1", isMenu: true)
            .Prompt("Pulse Width Modulation Controller 1 (PWM1)")
            .Default(false)
            .Help("Support for PWM1 controller");
        if (Symbols.Samv7Pwm1.Value)
        {
            Symbols.Samv7Pwm.Value = true;
        }

        if (Samv7Pwm1.Value)
        {
            Samv7Pwm1Sync = this.Config<bool>("SAMV7_PWM1_SYNC")
                .Prompt("PWM1 synchronous channels")
                .Default(false)
                .Help("This option makes the synchronization between channels possible.\nThis means every synchronized channel has the same clock, the\nsame period and the same alignment. If any channel is defined\nas synchronous, channel 0 is defined as synchronous too because\nchannel 0's counter is used by other synchronous channels.\nThis option automatically defines channel 0 as synchronous.");

            Samv7Pwm1Ch0 = this.Config<bool>("SAMV7_PWM1_CH0")
                .Prompt("PWM1 Channel 0")
                .Default(false);

            if (Samv7Pwm1Ch0.Value)
            {
                Samv7Pwm1Ch0Lonly = this.Config<bool>("SAMV7_PWM1_CH0_LONLY")
                    .Prompt("Use only L output")
                    .Default(false);

                if (!Samv7Pwm1Ch0Lonly.Value)
                {
                    Samv7Pwm1Ch0Comp = this.Config<bool>("SAMV7_PWM1_CH0_COMP")
                        .Prompt("Use complementary output")
                        .Default(false);
                }
            }

            Samv7Pwm1Ch1 = this.Config<bool>("SAMV7_PWM1_CH1")
                .Prompt("PWM1 Channel 1")
                .Default(false);

            if (Samv7Pwm1Ch1.Value)
            {
                Samv7Pwm1Ch1Lonly = this.Config<bool>("SAMV7_PWM1_CH1_LONLY")
                    .Prompt("Use only L output")
                    .Default(false);

                if (!Samv7Pwm1Ch1Lonly.Value)
                {
                    Samv7Pwm1Ch1Comp = this.Config<bool>("SAMV7_PWM1_CH1_COMP")
                        .Prompt("Use complementary output")
                        .Default(false);
                }

                if (Samv7Pwm1Sync.Value)
                {
                    Samv7Pwm1Ch1Sync = this.Config<bool>("SAMV7_PWM1_CH1_SYNC")
                        .Prompt("Synchronous channel")
                        .Default(false);
                }
            }

            Samv7Pwm1Ch2 = this.Config<bool>("SAMV7_PWM1_CH2")
                .Prompt("PWM1 Channel 2")
                .Default(false);

            if (Samv7Pwm1Ch2.Value)
            {
                Samv7Pwm1Ch2Lonly = this.Config<bool>("SAMV7_PWM1_CH2_LONLY")
                    .Prompt("Use only L output")
                    .Default(false);

                if (!Samv7Pwm1Ch2Lonly.Value)
                {
                    Samv7Pwm1Ch2Comp = this.Config<bool>("SAMV7_PWM1_CH2_COMP")
                        .Prompt("Use complementary output")
                        .Default(false);
                }

                if (Samv7Pwm1Sync.Value)
                {
                    Samv7Pwm1Ch2Sync = this.Config<bool>("SAMV7_PWM1_CH2_SYNC")
                        .Prompt("Synchronous channel")
                        .Default(false);
                }
            }

            Samv7Pwm1Ch3 = this.Config<bool>("SAMV7_PWM1_CH3")
                .Prompt("PWM1 Channel 3")
                .Default(false);

            if (Samv7Pwm1Ch3.Value)
            {
                Samv7Pwm1Ch3Lonly = this.Config<bool>("SAMV7_PWM1_CH3_LONLY")
                    .Prompt("Use only L output")
                    .Default(false);

                if (!Samv7Pwm1Ch3Lonly.Value)
                {
                    Samv7Pwm1Ch3Comp = this.Config<bool>("SAMV7_PWM1_CH3_COMP")
                        .Prompt("Use complementary output")
                        .Default(false);
                }

                if (Samv7Pwm1Sync.Value)
                {
                    Samv7Pwm1Ch3Sync = this.Config<bool>("SAMV7_PWM1_CH3_SYNC")
                        .Prompt("Synchronous channel")
                        .Default(false);
                }
            }

            PwmComparisonUnits2 = this.Add(new Samv7PwmComparisonUnitsMenu2());

            PwmFaultInputs2 = this.Add(new Samv7PwmFaultInputsMenu2());

            Samv7Pwm1Event0 = this.Config<bool>("SAMV7_PWM1_EVENT0")
                .Prompt("Generate trigger on Event Line 0")
                .Default(false)
                .Help("PWM allows trigger generation on event lines. This can be\nused for ADC conversion triggering for example. It is\nnecessary to set a comparison unit in order to generate an\nevent.");

            Samv7Pwm1Event1 = this.Config<bool>("SAMV7_PWM1_EVENT1")
                .Prompt("Generate trigger on Event Line 1")
                .Default(false)
                .Help("PWM allows trigger generation on event lines. This can be\nused for ADC conversion triggering for example. It is\nnecessary to set a comparison unit in order to generate an\nevent.");
        }

        Samv7Qspi = this.Config<bool>("SAMV7_QSPI")
            .Prompt("Quad SPI (QSPI)")
            .Default(false);
        if (Symbols.Samv7Qspi.Value)
        {
            Symbols.ArchUseMpu.Value = true;
            Symbols.ArmMpu.Value = true;
        }

        if (Samv7Qspi.Value)
        {
            if (Symbols.Samv7QspiIsSpi.Value)
            {
                Samv7QspiSpiMode = this.Config<bool>("SAMV7_QSPI_SPI_MODE")
                    .Prompt("SPI Mode")
                    .Default(false)
                    .Help("Use Quad SPI in SPI mode");
            }
        }

        Samv7Rtc = this.Config<bool>("SAMV7_RTC")
            .Prompt("Real Time Clock (RTC)")
            .Default(false);

        Samv7Rtt = this.Config<bool>("SAMV7_RTT")
            .Prompt("Real Time Timer (RTT)")
            .Default(false);

        if (Symbols.Samv7HaveSdramc.Value)
        {
            Samv7Sdramc = this.Config<bool>("SAMV7_SDRAMC")
                .Prompt("SDRAM Controller (SDRAMC)")
                .Default(false);
        }

        Samv7Smc = this.Config<bool>("SAMV7_SMC")
            .Prompt("Static Memory Controller (SMC)")
            .Default(false);

        if (Symbols.Samv7HaveSpi0.Value)
        {
            Samv7Spi0 = this.Config<bool>("SAMV7_SPI0")
                .Prompt("Serial Peripheral Interface 0 (SPI0)")
                .Default(false);
            if (Symbols.Samv7Spi0.Value)
            {
                Symbols.Samv7Spi.Value = true;
                Symbols.Spi.Value = true;
            }
        }

        if (Symbols.Samv7HaveSpi1.Value)
        {
            Samv7Spi1 = this.Config<bool>("SAMV7_SPI1")
                .Prompt("Serial Peripheral Interface 1 (SPI1)")
                .Default(false);
            if (Symbols.Samv7Spi1.Value)
            {
                Symbols.Samv7Spi.Value = true;
                Symbols.Spi.Value = true;
            }
        }

        Samv7Ssc0 = this.Config<bool>("SAMV7_SSC0")
            .Prompt("Synchronous Serial Controller (SSC)")
            .Default(false);
        if (Symbols.Samv7Ssc0.Value)
        {
            Symbols.Samv7Ssc.Value = true;
        }

        Samv7Tc0 = this.Config<bool>("SAMV7_TC0")
            .Prompt("Timer Counter 0 (ch. 0, 1, 2) (TC0)")
            .Default(false);
        if (Symbols.Samv7Tc0.Value)
        {
            Symbols.Samv7HaveTc.Value = true;
        }

        Samv7Tc1 = this.Config<bool>("SAMV7_TC1")
            .Prompt("Timer Counter 1 (ch. 3, 4, 5) (TC1)")
            .Default(false);
        if (Symbols.Samv7Tc1.Value)
        {
            Symbols.Samv7HaveTc.Value = true;
        }

        Samv7Tc2 = this.Config<bool>("SAMV7_TC2")
            .Prompt("Timer Counter 2 (ch. 6, 7, 8) (TC2)")
            .Default(false);
        if (Symbols.Samv7Tc2.Value)
        {
            Symbols.Samv7HaveTc.Value = true;
        }

        Samv7Tc3 = this.Config<bool>("SAMV7_TC3")
            .Prompt("Timer Counter 3 (ch. 9, 10, 11) (TC3)")
            .Default(false);
        if (Symbols.Samv7Tc3.Value)
        {
            Symbols.Samv7HaveTc.Value = true;
        }

        Samv7Trng = this.Config<bool>("SAMV7_TRNG")
            .Prompt("True Random Number Generator (TRNG)")
            .Default(false);
        if (Symbols.Samv7Trng.Value)
        {
            Symbols.ArchHaveRng.Value = true;
        }

        Samv7Twihs0 = this.Config<bool>("SAMV7_TWIHS0")
            .Prompt("Two-wire Interface 0 (TWIHS0)")
            .Default(false);

        Samv7Twihs1 = this.Config<bool>("SAMV7_TWIHS1")
            .Prompt("Two-wire Interface 1 (TWIHS1)")
            .Default(false);

        if (Symbols.Samv7HaveTwihs2.Value)
        {
            Samv7Twihs2 = this.Config<bool>("SAMV7_TWIHS2")
                .Prompt("Two-wire Interface 2 (TWIHS2)")
                .Default(false);
        }

        Samv7Uart0 = this.Config<bool>("SAMV7_UART0", isMenu: true)
            .Prompt("UART 0")
            .Default(true);

        if (Samv7Uart0.Value)
        {
            if (Samv7Uart0.Value)
            {
                SelectedUart0DriverConfiguration = this.Choice<Uart0DriverConfiguration>(choice =>
                {
                    choice.Prompt("UART0 Driver Configuration");
                    choice.Default(Uart0DriverConfiguration.Serialdriver);

                    choice.Option(Uart0DriverConfiguration.Serialdriver, "SAMV7_UART0_SERIALDRIVER", "Standard serial driver");
                    if (choice.Is(Uart0DriverConfiguration.Serialdriver))
                    {
                        Symbols.Uart0Serialdriver.Value = true;
                        Symbols.ArchHaveSerialTermios.Value = true;
                    }

                    choice.Option(Uart0DriverConfiguration.Value1wiredriver, "SAMV7_UART0_1WIREDRIVER", "1-Wire driver");
                    if (choice.Is(Uart0DriverConfiguration.Value1wiredriver))
                    {
                        Symbols.Samv71Wiredriver.Value = true;
                    }
                });
            }
        }

        Samv7Uart1 = this.Config<bool>("SAMV7_UART1", isMenu: true)
            .Prompt("UART 1")
            .Default(false);

        if (Samv7Uart1.Value)
        {
            if (Samv7Uart1.Value)
            {
                SelectedUart1DriverConfiguration = this.Choice<Uart1DriverConfiguration>(choice =>
                {
                    choice.Prompt("UART1 Driver Configuration");
                    choice.Default(Uart1DriverConfiguration.Serialdriver);

                    choice.Option(Uart1DriverConfiguration.Serialdriver, "SAMV7_UART1_SERIALDRIVER", "Standard serial driver");
                    if (choice.Is(Uart1DriverConfiguration.Serialdriver))
                    {
                        Symbols.Uart1Serialdriver.Value = true;
                        Symbols.ArchHaveSerialTermios.Value = true;
                    }

                    choice.Option(Uart1DriverConfiguration.Value1wiredriver, "SAMV7_UART1_1WIREDRIVER", "1-Wire driver");
                    if (choice.Is(Uart1DriverConfiguration.Value1wiredriver))
                    {
                        Symbols.Samv71Wiredriver.Value = true;
                    }
                });
            }
        }

        Samv7Uart2 = this.Config<bool>("SAMV7_UART2", isMenu: true)
            .Prompt("UART 2")
            .Default(true);

        if (Samv7Uart2.Value)
        {
            if (Samv7Uart2.Value)
            {
                SelectedUart2DriverConfiguration = this.Choice<Uart2DriverConfiguration>(choice =>
                {
                    choice.Prompt("UART2 Driver Configuration");
                    choice.Default(Uart2DriverConfiguration.Serialdriver);

                    choice.Option(Uart2DriverConfiguration.Serialdriver, "SAMV7_UART2_SERIALDRIVER", "Standard serial driver");
                    if (choice.Is(Uart2DriverConfiguration.Serialdriver))
                    {
                        Symbols.Uart2Serialdriver.Value = true;
                        Symbols.ArchHaveSerialTermios.Value = true;
                    }

                    choice.Option(Uart2DriverConfiguration.Value1wiredriver, "SAMV7_UART2_1WIREDRIVER", "1-Wire driver");
                    if (choice.Is(Uart2DriverConfiguration.Value1wiredriver))
                    {
                        Symbols.Samv71Wiredriver.Value = true;
                    }
                });
            }
        }

        Samv7Uart3 = this.Config<bool>("SAMV7_UART3", isMenu: true)
            .Prompt("UART 3")
            .Default(false);

        if (Samv7Uart3.Value)
        {
            if (Samv7Uart3.Value)
            {
                SelectedUart3DriverConfiguration = this.Choice<Uart3DriverConfiguration>(choice =>
                {
                    choice.Prompt("UART3 Driver Configuration");
                    choice.Default(Uart3DriverConfiguration.Serialdriver);

                    choice.Option(Uart3DriverConfiguration.Serialdriver, "SAMV7_UART3_SERIALDRIVER", "Standard serial driver");
                    if (choice.Is(Uart3DriverConfiguration.Serialdriver))
                    {
                        Symbols.Uart3Serialdriver.Value = true;
                        Symbols.ArchHaveSerialTermios.Value = true;
                    }

                    choice.Option(Uart3DriverConfiguration.Value1wiredriver, "SAMV7_UART3_1WIREDRIVER", "1-Wire driver");
                    if (choice.Is(Uart3DriverConfiguration.Value1wiredriver))
                    {
                        Symbols.Samv71Wiredriver.Value = true;
                    }
                });
            }
        }

        Samv7Uart4 = this.Config<bool>("SAMV7_UART4", isMenu: true)
            .Prompt("UART 4")
            .Default(true);

        if (Samv7Uart4.Value)
        {
            if (Samv7Uart4.Value)
            {
                SelectedUart4DriverConfiguration = this.Choice<Uart4DriverConfiguration>(choice =>
                {
                    choice.Prompt("UART4 Driver Configuration");
                    choice.Default(Uart4DriverConfiguration.Serialdriver);

                    choice.Option(Uart4DriverConfiguration.Serialdriver, "SAMV7_UART4_SERIALDRIVER", "Standard serial driver");
                    if (choice.Is(Uart4DriverConfiguration.Serialdriver))
                    {
                        Symbols.Uart4Serialdriver.Value = true;
                        Symbols.ArchHaveSerialTermios.Value = true;
                    }

                    choice.Option(Uart4DriverConfiguration.Value1wiredriver, "SAMV7_UART4_1WIREDRIVER", "1-Wire driver");
                    if (choice.Is(Uart4DriverConfiguration.Value1wiredriver))
                    {
                        Symbols.Samv71Wiredriver.Value = true;
                    }
                });
            }
        }

        if (Symbols.Samv7HaveUsbfs.Value)
        {
            Samv7Usbdevfs = this.Config<bool>("SAMV7_USBDEVFS")
                .Prompt("USB Device Full Speed (USBFS)")
                .Default(false);
            if (Symbols.Samv7Usbdevfs.Value)
            {
                Symbols.Usbdev.Value = true;
            }
        }

        if (Symbols.Samv7HaveUsbhs.Value)
        {
            Samv7Usbdevhs = this.Config<bool>("SAMV7_USBDEVHS")
                .Prompt("USB Device High Speed (USBHS)")
                .Default(false);
            if (Symbols.Samv7Usbdevhs.Value)
            {
                Symbols.Usbdev.Value = true;
            }
        }

        if (Symbols.Samv7HaveUsbfs.Value)
        {
            Samv7Usbhostfs = this.Config<bool>("SAMV7_USBHOSTFS")
                .Prompt("USB Host Full Speed (USBFS)")
                .Default(false);
            if (Symbols.Samv7Usbhostfs.Value)
            {
                Symbols.Usbhost.Value = true;
            }
        }

        if (Symbols.Samv7HaveUsbhs.Value)
        {
            Samv7Usbhosths = this.Config<bool>("SAMV7_USBHOSTHS")
                .Prompt("USB Host High Speed (USBHS)")
                .Default(false);
            if (Symbols.Samv7Usbhosths.Value)
            {
                Symbols.Usbhost.Value = true;
            }
        }

        if (Symbols.Samv7HaveUsart0.Value)
        {
            Samv7Usart0 = this.Config<bool>("SAMV7_USART0", isMenu: true)
                .Prompt("USART 0")
                .Default(false);
        }

        if (Samv7Usart0.Value)
        {
            if (Samv7Usart0.Value)
            {
                SelectedUsart0DriverConfiguration = this.Choice<Usart0DriverConfiguration>(choice =>
                {
                    choice.Prompt("USART0 Driver Configuration");
                    choice.Default(Usart0DriverConfiguration.Serialdriver);

                    choice.Option(Usart0DriverConfiguration.Serialdriver, "SAMV7_USART0_SERIALDRIVER", "Standard serial driver");
                    if (choice.Is(Usart0DriverConfiguration.Serialdriver))
                    {
                        Symbols.Usart0Serialdriver.Value = true;
                        Symbols.ArchHaveSerialTermios.Value = true;
                    }

                    choice.Option(Usart0DriverConfiguration.Value1wiredriver, "SAMV7_USART0_1WIREDRIVER", "1-Wire driver");
                    if (choice.Is(Usart0DriverConfiguration.Value1wiredriver))
                    {
                        Symbols.Samv71Wiredriver.Value = true;
                    }

                    if (Symbols.NetCan.Value)
                    {
                        choice.Option(Usart0DriverConfiguration.LinSocket, "SAMV7_USART0_LIN_SOCKET", "LIN driver over SocketCAN");
                        if (choice.Is(Usart0DriverConfiguration.LinSocket))
                        {
                            Symbols.Samv7LinSocket.Value = true;
                        }
                    }

                    choice.Option(Usart0DriverConfiguration.SpiMaster, "SAMV7_USART0_SPI_MASTER", "USART0 as SPI Master driver")
                        .Help("Switch USART0 to SPI master (host) mode. In this mode USART is used\nto emulate SPI peripheral. Pin configuration is following:\n\n        TXD - MOSI\n        RXD - MISO\n        SCK - SCK\n        RTS - NSS (chip select)\n\nThere is only one chip select therefore SPI master can be used to\ncommunicate only with one slave device.");
                    if (choice.Is(Usart0DriverConfiguration.SpiMaster))
                    {
                        Symbols.Samv7UsartIsSpiMaster.Value = true;
                    }
                });
            }

            if (SelectedUsart0DriverConfiguration.Is(Usart0DriverConfiguration.Serialdriver))
            {
                Samv7Usart0Rs485mode = this.Config<bool>("SAMV7_USART0_RS485MODE")
                    .Prompt("RS-485 on USART0")
                    .Default(false)
                    .Help("Enable RS-485 interface on USART0. Please note that the pin is set\nto logical 1 before the serial driver is opened. Board specific\nlogic is required to set the pin to logical 0 before the driver is\nopened for the first time.");
            }

            if (SelectedUsart0DriverConfiguration.Is(Usart0DriverConfiguration.LinSocket))
            {
                Samv7Usart0LinBaud = this.Config<int>("SAMV7_USART0_LIN_BAUD")
                    .Prompt("BAUD rate")
                    .Default(19200)
                    .Help("The configured BAUD of the LIN bus.");
            }
        }

        if (Symbols.Samv7HaveUsart1.Value)
        {
            Samv7Usart1 = this.Config<bool>("SAMV7_USART1", isMenu: true)
                .Prompt("USART 1")
                .Default(false);
        }

        if (Samv7Usart1.Value)
        {
            if (Samv7Usart1.Value)
            {
                SelectedUsart1DriverConfiguration = this.Choice<Usart1DriverConfiguration>(choice =>
                {
                    choice.Prompt("USART1 Driver Configuration");
                    choice.Default(Usart1DriverConfiguration.Serialdriver);

                    choice.Option(Usart1DriverConfiguration.Serialdriver, "SAMV7_USART1_SERIALDRIVER", "Standard serial driver");
                    if (choice.Is(Usart1DriverConfiguration.Serialdriver))
                    {
                        Symbols.Usart1Serialdriver.Value = true;
                        Symbols.ArchHaveSerialTermios.Value = true;
                    }

                    choice.Option(Usart1DriverConfiguration.Value1wiredriver, "SAMV7_USART1_1WIREDRIVER", "1-Wire driver");
                    if (choice.Is(Usart1DriverConfiguration.Value1wiredriver))
                    {
                        Symbols.Samv71Wiredriver.Value = true;
                    }

                    if (Symbols.NetCan.Value)
                    {
                        choice.Option(Usart1DriverConfiguration.LinSocket, "SAMV7_USART1_LIN_SOCKET", "LIN driver over SocketCAN");
                        if (choice.Is(Usart1DriverConfiguration.LinSocket))
                        {
                            Symbols.Samv7LinSocket.Value = true;
                        }
                    }

                    choice.Option(Usart1DriverConfiguration.SpiMaster, "SAMV7_USART1_SPI_MASTER", "USART1 as SPI Master driver")
                        .Help("Switch USART1 to SPI master (host) mode. In this mode USART is used\nto emulate SPI peripheral. Pin configuration is following:\n\n        TXD - MOSI\n        RXD - MISO\n        SCK - SCK\n        RTS - NSS (chip select)\n\nThere is only one chip select therefore SPI master can be used to\ncommunicate only with one slave device.");
                    if (choice.Is(Usart1DriverConfiguration.SpiMaster))
                    {
                        Symbols.Samv7UsartIsSpiMaster.Value = true;
                    }
                });
            }

            if (SelectedUsart1DriverConfiguration.Is(Usart1DriverConfiguration.Serialdriver))
            {
                Samv7Usart1Rs485mode = this.Config<bool>("SAMV7_USART1_RS485MODE")
                    .Prompt("RS-485 on USART1")
                    .Default(false)
                    .Help("Enable RS-485 interface on USART1. Please note that the pin is set\nto logical 1 before the serial driver is opened. Board specific\nlogic is required to set the pin to logical 0 before the driver is\nopened for the first time.");
            }

            if (SelectedUsart1DriverConfiguration.Is(Usart1DriverConfiguration.LinSocket))
            {
                Samv7Usart1LinBaud = this.Config<int>("SAMV7_USART1_LIN_BAUD")
                    .Prompt("BAUD rate")
                    .Default(19200)
                    .Help("The configured BAUD of the LIN bus.");
            }
        }

        if (Symbols.Samv7HaveUsart2.Value)
        {
            Samv7Usart2 = this.Config<bool>("SAMV7_USART2", isMenu: true)
                .Prompt("USART 2")
                .Default(false);
        }

        if (Samv7Usart2.Value)
        {
            if (Samv7Usart2.Value)
            {
                SelectedUsart2DriverConfiguration = this.Choice<Usart2DriverConfiguration>(choice =>
                {
                    choice.Prompt("USART2 Driver Configuration");
                    choice.Default(Usart2DriverConfiguration.Serialdriver);

                    choice.Option(Usart2DriverConfiguration.Serialdriver, "SAMV7_USART2_SERIALDRIVER", "Standard serial driver");
                    if (choice.Is(Usart2DriverConfiguration.Serialdriver))
                    {
                        Symbols.Usart2Serialdriver.Value = true;
                        Symbols.ArchHaveSerialTermios.Value = true;
                    }

                    choice.Option(Usart2DriverConfiguration.Value1wiredriver, "SAMV7_USART2_1WIREDRIVER", "1-Wire driver");
                    if (choice.Is(Usart2DriverConfiguration.Value1wiredriver))
                    {
                        Symbols.Samv71Wiredriver.Value = true;
                    }

                    if (Symbols.NetCan.Value)
                    {
                        choice.Option(Usart2DriverConfiguration.LinSocket, "SAMV7_USART2_LIN_SOCKET", "LIN driver over SocketCAN");
                        if (choice.Is(Usart2DriverConfiguration.LinSocket))
                        {
                            Symbols.Samv7LinSocket.Value = true;
                        }
                    }

                    choice.Option(Usart2DriverConfiguration.SpiMaster, "SAMV7_USART2_SPI_MASTER", "USART2 as SPI Master driver")
                        .Help("Switch USART2 to SPI master (host) mode. In this mode USART is used\nto emulate SPI peripheral. Pin configuration is following:\n\n        TXD - MOSI\n        RXD - MISO\n        SCK - SCK\n        RTS - NSS (chip select)\n\nThere is only one chip select therefore SPI master can be used to\ncommunicate only with one slave device.");
                    if (choice.Is(Usart2DriverConfiguration.SpiMaster))
                    {
                        Symbols.Samv7UsartIsSpiMaster.Value = true;
                    }
                });
            }

            if (SelectedUsart2DriverConfiguration.Is(Usart2DriverConfiguration.Serialdriver))
            {
                Samv7Usart2Rs485mode = this.Config<bool>("SAMV7_USART2_RS485MODE")
                    .Prompt("RS-485 on USART2")
                    .Default(false)
                    .Help("Enable RS-485 interface on USART2. Please note that the pin is set\nto logical 1 before the serial driver is opened. Board specific\nlogic is required to set the pin to logical 0 before the driver is\nopened for the first time.");
            }

            if (SelectedUsart2DriverConfiguration.Is(Usart2DriverConfiguration.LinSocket))
            {
                Samv7Usart2LinBaud = this.Config<int>("SAMV7_USART2_LIN_BAUD")
                    .Prompt("BAUD rate")
                    .Default(19200)
                    .Help("The configured BAUD of the LIN bus.");
            }
        }

        if (Symbols.Samv7LinSocket.Value)
        {
            if (Symbols.DebugNetInfo.Value)
            {
                Samv7LinRegdebug = this.Config<bool>("SAMV7_LIN_REGDEBUG")
                    .Prompt("Register level debug")
                    .Default(false)
                    .Help("Output detailed register-level LIN device debug information.\nRequires also CONFIG_DEBUG_NET_INFO.");
            }
        }

        Samv7Wdt = this.Config<bool>("SAMV7_WDT")
            .Prompt("Watchdog Timer (WDT)")
            .Default(false);
        if (Symbols.Samv7Wdt.Value)
        {
            Symbols.Watchdog.Value = true;
        }

        Samv7Rswdt = this.Config<bool>("SAMV7_RSWDT")
            .Prompt("Reinforced Safety Watchdog Timer (RSWDT)")
            .Default(false);
        if (Symbols.Samv7Rswdt.Value)
        {
            Symbols.Watchdog.Value = true;
        }
    }
}

internal sealed class Samv7WatchdogConfigurationMenu : Menu
{
    public Config<bool> Samv7WdtInterrupt { get; private set; } = null!;
    public Config<bool> Samv7WdtDebughalt { get; private set; } = null!;
    public Config<bool> Samv7WdtIdlehalt { get; private set; } = null!;
    public Config<bool> Samv7WdtRegdebug { get; private set; } = null!;
    public Config<bool> Samv7RswdtInterrupt { get; private set; } = null!;
    public Config<bool> Samv7RswdtDebughalt { get; private set; } = null!;
    public Config<bool> Samv7RswdtIdlehalt { get; private set; } = null!;
    public Config<bool> Samv7RswdtRegdebug { get; private set; } = null!;

    internal Samv7WatchdogConfigurationMenu() : base("Watchdog Configuration")
    {
        if (Symbols.Samv7Wdt.Value)
        {
            this.Comment("Watchdog Configuration");

            Samv7WdtInterrupt = this.Config<bool>("SAMV7_WDT_INTERRUPT")
                .Prompt("Interrupt on timeout")
                .Default(false)
                .Help("The normal behavior is to reset everything when a watchdog timeout\noccurs.  An alternative behavior is to simply interrupt when the\ntimeout occurs.  This setting enables that alternative behavior.");

            Samv7WdtDebughalt = this.Config<bool>("SAMV7_WDT_DEBUGHALT")
                .Prompt("Halt on DEBUG")
                .Default(static () => Symbols.DebugFeatures.Value)
                .Help("Halt the watchdog timer in the debug state");

            Samv7WdtIdlehalt = this.Config<bool>("SAMV7_WDT_IDLEHALT")
                .Prompt("Halt in IDLE")
                .Default(true)
                .Help("Halt the watchdog timer in the IDLE state");

            if (Symbols.DebugWatchdogInfo.Value)
            {
                Samv7WdtRegdebug = this.Config<bool>("SAMV7_WDT_REGDEBUG")
                    .Prompt("Register level debug")
                    .Default(false)
                    .Help("Enable low-level register debug output");
            }
        }

        if (Symbols.Samv7Rswdt.Value)
        {
            this.Comment("Reinforced Safety Watchdog Configuration");

            Samv7RswdtInterrupt = this.Config<bool>("SAMV7_RSWDT_INTERRUPT")
                .Prompt("Interrupt on timeout")
                .Default(false)
                .Help("The normal behavior is to reset everything when a watchdog timeout\noccurs.  An alternative behavior is to simply interrupt when the\ntimeout occurs.  This setting enables that alternative behavior.");

            Samv7RswdtDebughalt = this.Config<bool>("SAMV7_RSWDT_DEBUGHALT")
                .Prompt("Halt on DEBUG")
                .Default(static () => Symbols.DebugFeatures.Value)
                .Help("Halt the watchdog timer in the debug state");

            Samv7RswdtIdlehalt = this.Config<bool>("SAMV7_RSWDT_IDLEHALT")
                .Prompt("Halt in IDLE")
                .Default(true)
                .Help("Halt the watchdog timer in the IDLE state");

            if (Symbols.DebugWatchdogInfo.Value)
            {
                Samv7RswdtRegdebug = this.Config<bool>("SAMV7_RSWDT_REGDEBUG")
                    .Prompt("Register level debug")
                    .Default(false)
                    .Help("Enable low-level register debug output");
            }
        }
    }
}

internal sealed class Samv7SdramConfigurationMenu : Menu
{
    public Config<int> Samv7Sdramsize { get; private set; } = null!;
    public Config<bool> Samv7Sdramheap { get; private set; } = null!;

    internal Samv7SdramConfigurationMenu() : base("SDRAM Configuration")
    {
        Samv7Sdramsize = this.Config<int>("SAMV7_SDRAMSIZE")
            .Prompt("SDRAM size (bytes)")
            .Default(0)
            .Help("This is the usable size of the SDRAM.  This may be a value less that\nthe actual size of the SDRAM if, for some reason, you wish to\nreserve the end of SDRAM memory for some other purpose.");

        Samv7Sdramheap = this.Config<bool>("SAMV7_SDRAMHEAP")
            .Prompt("SDRAM heap")
            .Default(true)
            .Help("Add the first SAMV7_SDRAMSIZE bytes of SDRAM to the heap.  NOTE that\nthis requires also that MM_REGIONS be incremented to support another memory region.");
    }
}

internal sealed class Samv7SerialDriverConfigurationMenu : Menu
{
    public Config<int> Samv7SerialRxdmaBuffer { get; private set; } = null!;
    public Config<int> Samv7SerialDmaTimeout { get; private set; } = null!;

    internal Samv7SerialDriverConfigurationMenu() : base("Serial Driver Configuration")
    {
        if (Symbols.Samv7HaveUsart0.Value || Symbols.Samv7HaveUsart1.Value || Symbols.Samv7HaveUsart2.Value)
        {
            Samv7SerialRxdmaBuffer = this.Config<int>("SAMV7_SERIAL_RXDMA_BUFFER")
                .Prompt("Rx DMA buffer size")
                .Default(128)
                .Range(static () => RuleValue.From("32"), static () => RuleValue.From("4096"))
                .Help("The DMA buffer size when using RX DMA to emulate a FIFO.");
        }

        if (Symbols.Samv7HaveUsart0.Value || Symbols.Samv7HaveUsart1.Value || Symbols.Samv7HaveUsart2.Value)
        {
            Samv7SerialDmaTimeout = this.Config<int>("SAMV7_SERIAL_DMA_TIMEOUT")
                .Prompt("Rx DMA timeout")
                .Default(30)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("131071"))
                .Help("USART support timeout interrupt for idle bus. This ensures the reception of bytes\nthat did not filled the entire RX buffer. This option can be turn off by setting\ntimeout to zero but then some other polling is required. This is not supported for\nUART, only for USART driver. SAMV7_SERIAL_DMA_TIMEOUT is in bit times and the delay\nis in seconds.\n\nThe delay is calculated as: Delay = SAMV7_SERIAL_DMA_TIMEOUT * bit_period");
        }
    }
}

internal sealed class Samv7SpiDeviceDriverConfigurationMenu : Menu
{
    public enum Spi0Configuration { Master, Slave }
    public enum Spi1Configuration { Master, Slave }
    public Choice<Spi0Configuration> SelectedSpi0Configuration { get; private set; } = null!;
    public Choice<Spi1Configuration> SelectedSpi1Configuration { get; private set; } = null!;
    public Config<bool> Samv7SpiCsDecoding { get; private set; } = null!;
    public Config<bool> Samv7SpiVarselect { get; private set; } = null!;
    public Config<bool> Samv7SpiDma { get; private set; } = null!;
    public Config<int> Samv7SpiDmathreshold { get; private set; } = null!;
    public Config<bool> Samv7SpiDmadebug { get; private set; } = null!;
    public Config<int> Samv7SpiSlaveQsize { get; private set; } = null!;
    public Config<bool> Samv7SpiRegdebug { get; private set; } = null!;

    internal Samv7SpiDeviceDriverConfigurationMenu() : base("SPI Device Driver Configuration")
    {
        if (Symbols.Samv7Spi0.Value)
        {
            SelectedSpi0Configuration = this.Choice<Spi0Configuration>(choice =>
            {
                choice.Prompt("SPI0 Configuration");
                choice.Default(Spi0Configuration.Master);

                choice.Option(Spi0Configuration.Master, "SAMV7_SPI0_MASTER", "Master")
                    .Help("Configure SPI0 as an SPI master driver.  Default: Master");
                if (choice.Is(Spi0Configuration.Master))
                {
                    Symbols.Samv7SpiMaster.Value = true;
                }

                if (Symbols.Experimental.Value)
                {
                    choice.Option(Spi0Configuration.Slave, "SAMV7_SPI0_SLAVE", "Slave")
                        .Help("Configure SPI0 as an SPI slave driver.  Default: Master");
                    if (choice.Is(Spi0Configuration.Slave))
                    {
                        Symbols.Samv7SpiSlave.Value = true;
                    }
                }
            });
        }

        if (Symbols.Samv7Spi1.Value)
        {
            SelectedSpi1Configuration = this.Choice<Spi1Configuration>(choice =>
            {
                choice.Prompt("SPI1 Configuration");
                choice.Default(Spi1Configuration.Master);

                choice.Option(Spi1Configuration.Master, "SAMV7_SPI1_MASTER", "Master")
                    .Help("Configure SPI1 as an SPI master driver.  Default: Master");
                if (choice.Is(Spi1Configuration.Master))
                {
                    Symbols.Samv7SpiMaster.Value = true;
                }

                if (Symbols.Experimental.Value)
                {
                    choice.Option(Spi1Configuration.Slave, "SAMV7_SPI1_SLAVE", "Slave")
                        .Help("Configure SPI1 as an SPI slave driver.  Default: Master");
                    if (choice.Is(Spi1Configuration.Slave))
                    {
                        Symbols.Samv7SpiSlave.Value = true;
                    }
                }
            });
        }

        if (Symbols.Samv7SpiMaster.Value)
        {
            this.Comment("SPI Master Configuration");

            Samv7SpiCsDecoding = this.Config<bool>("SAMV7_SPI_CS_DECODING")
                .Prompt("SPI Peripheral Chip Select Decoding")
                .Default(false)
                .Help("Use Peripheral Chip Select Decoding on SPI Master");

            Samv7SpiVarselect = this.Config<bool>("SAMV7_SPI_VARSELECT")
                .Prompt("SPI Variable Peripheral Select Mode")
                .Default(false)
                .Help("When enabled, the spi device is working in the \"Variable Peripheral\nSelect Mode\" (VARMODE) instead of the \"Fixed Peripheral Select Mode\"\n(FIXEDMODE).\n\nIn FIXEDMODE the ChipSelect is set (once) with a call to spi_select and\nstays the same value all the time. In addition an eventually signaled\nLASTXFER has to be written to the global control register (SPI_CR).\nWithin the VARMODE, the ChipSelect can be changed with each datablock\ntransferred via spi_exchange because it is encoded by the driver\nwithin the data.\n\nThe same behavior applies for the LASTXFER bit.");

            if (Symbols.Samv7Xdmac.Value)
            {
                Samv7SpiDma = this.Config<bool>("SAMV7_SPI_DMA")
                    .Prompt("SPI DMA")
                    .Default(false)
                    .Help("Use DMA to improve SPI transfer performance.");
            }

            if (Samv7SpiDma.Value)
            {
                Samv7SpiDmathreshold = this.Config<int>("SAMV7_SPI_DMATHRESHOLD")
                    .Prompt("SPI DMA threshold")
                    .Default(4)
                    .Help("When SPI DMA is enabled, small DMA transfers will still be performed\nby polling logic.  But we need a threshold value to determine what\nis small.  That value is provided by SAMV7_SPI_DMATHRESHOLD.");
            }

            if (Samv7SpiDma.Value && Symbols.DebugFeatures.Value && Symbols.DebugDma.Value)
            {
                Samv7SpiDmadebug = this.Config<bool>("SAMV7_SPI_DMADEBUG")
                    .Prompt("SPI DMA transfer debug")
                    .Default(false)
                    .Help("Enable special debug instrumentation analyze SPI DMA data transfers.\nThis logic is as non-invasive as possible:  It samples DMA\nregisters at key points in the data transfer and then dumps all of\nthe registers at the end of the transfer.");
            }
        }

        if (Symbols.Samv7SpiSlave.Value)
        {
            this.Comment("SPI Slave Configuration");

            Samv7SpiSlaveQsize = this.Config<int>("SAMV7_SPI_SLAVE_QSIZE")
                .Prompt("Output queue size")
                .Default(8)
                .Help("The number of words that an be retained in the controller driver's\noutput queue.");
        }

        if (Symbols.DebugSpiInfo.Value)
        {
            Samv7SpiRegdebug = this.Config<bool>("SAMV7_SPI_REGDEBUG")
                .Prompt("SPI Register level debug")
                .Default(false)
                .Help("Output detailed register-level SPI device debug information.\nRequires also CONFIG_DEBUG_SPI_INFO.");
        }
    }
}

internal sealed class Samv7QspiDeviceDriverConfigurationMenu : Menu
{
    public Config<int> Samv7QspiDlybs { get; private set; } = null!;
    public Config<int> Samv7QspiDlybct { get; private set; } = null!;
    public Config<bool> Samv7QspiDma { get; private set; } = null!;
    public Config<int> Samv7QspiDmathreshold { get; private set; } = null!;
    public Config<bool> Samv7QspiDmadebug { get; private set; } = null!;
    public Config<bool> Samv7QspiRegdebug { get; private set; } = null!;

    internal Samv7QspiDeviceDriverConfigurationMenu() : base("QSPI Device Driver Configuration")
    {
        Samv7QspiDlybs = this.Config<int>("SAMV7_QSPI_DLYBS")
            .Prompt("Delay Before QSCK (nsec)")
            .Default(0);

        Samv7QspiDlybct = this.Config<int>("SAMV7_QSPI_DLYBCT")
            .Prompt("Delay Between Consecutive Transfers (nsec)")
            .Default(0);

        if (Symbols.Samv7Xdmac.Value)
        {
            Samv7QspiDma = this.Config<bool>("SAMV7_QSPI_DMA")
                .Prompt("QSPI DMA")
                .Default(false)
                .Help("Use DMA to improve SPI transfer performance.");
        }

        if (Samv7QspiDma.Value)
        {
            Samv7QspiDmathreshold = this.Config<int>("SAMV7_QSPI_DMATHRESHOLD")
                .Prompt("QSPI DMA threshold")
                .Default(4)
                .Help("When ASPI DMA is enabled, small DMA transfers will still be performed\nby polling logic.  But we need a threshold value to determine what\nis small.  That value is provided by SAMV7_QSPI_DMATHRESHOLD.");
        }

        if (Samv7QspiDma.Value && Symbols.DebugFeatures.Value && Symbols.DebugDma.Value)
        {
            Samv7QspiDmadebug = this.Config<bool>("SAMV7_QSPI_DMADEBUG")
                .Prompt("QSPI DMA transfer debug")
                .Default(false)
                .Help("Enable special debug instrumentation analyze QSPI DMA data transfers.\nThis logic is as non-invasive as possible:  It samples DMA\nregisters at key points in the data transfer and then dumps all of\nthe registers at the end of the transfer.");
        }

        if (Symbols.DebugSpiInfo.Value)
        {
            Samv7QspiRegdebug = this.Config<bool>("SAMV7_QSPI_REGDEBUG")
                .Prompt("QSPI Register level debug")
                .Default(false)
                .Help("Output detailed register-level QSPI device debug information.\nRequires also CONFIG_DEBUG_SPI_INFO.");
        }
    }
}

internal sealed class Samv7TwihsDeviceDriverOptionsMenu : Menu
{
    public Config<int> Samv7Twihs0Frequency { get; private set; } = null!;
    public Config<int> Samv7Twihs0GlitchFilter { get; private set; } = null!;
    public Config<bool> Samv7Twihs0SingleMaster { get; private set; } = null!;
    public Config<int> Samv7Twihs1Frequency { get; private set; } = null!;
    public Config<int> Samv7Twihs1GlitchFilter { get; private set; } = null!;
    public Config<bool> Samv7Twihs1SingleMaster { get; private set; } = null!;
    public Config<int> Samv7Twihs2Frequency { get; private set; } = null!;
    public Config<int> Samv7Twihs2GlitchFilter { get; private set; } = null!;
    public Config<bool> Samv7Twihs2SingleMaster { get; private set; } = null!;
    public Config<bool> Samv7TwihsRegdebug { get; private set; } = null!;

    internal Samv7TwihsDeviceDriverOptionsMenu() : base("TWIHS device driver options")
    {
        if (Symbols.Samv7Twihs0.Value)
        {
            Samv7Twihs0Frequency = this.Config<int>("SAMV7_TWIHS0_FREQUENCY")
                .Prompt("TWIHS0 Frequency")
                .Default(100000);
        }

        if (Symbols.Samv7Twihs0.Value)
        {
            Samv7Twihs0GlitchFilter = this.Config<int>("SAMV7_TWIHS0_GLITCH_FILTER")
                .Prompt("TWIHS0 Glitch Filter Time")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                .Help("Apply filtering on TWIHS Inputs. Given number is the maximum pulse width\n(defined in peripheral CLKs) of spikes to be suppressed by the input filter.\nSetting this value to zero will disable glitch filtering.");
        }

        if (Symbols.Samv7Twihs0.Value)
        {
            if (Symbols.I2cReset.Value)
            {
                Samv7Twihs0SingleMaster = this.Config<bool>("SAMV7_TWIHS0_SINGLE_MASTER")
                    .Prompt("TWIHS0 Single Master Mode")
                    .Default(true)
                    .Help("Enables a mode, where errors on the I2C-Bus (e.g. by EMC or\nstuck slaves) are automatically handled by the driver.\nIn an error-case the I2C-Bus is reset so further communication\non the bus can take place.\nThis option is default on because the TWI-Driver can't handle\nMulti-Master I2C anyways.");
            }
        }

        if (Symbols.Samv7Twihs1.Value)
        {
            Samv7Twihs1Frequency = this.Config<int>("SAMV7_TWIHS1_FREQUENCY")
                .Prompt("TWIHS1 Frequency")
                .Default(100000);
        }

        if (Symbols.Samv7Twihs1.Value)
        {
            Samv7Twihs1GlitchFilter = this.Config<int>("SAMV7_TWIHS1_GLITCH_FILTER")
                .Prompt("TWIHS1 Glitch Filter Time")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                .Help("Apply filtering on TWIHS Inputs. Given number is the maximum pulse width\n(defined in peripheral CLKs) of spikes to be suppressed by the input filter.\nSetting this value to zero will disable glitch filtering.");
        }

        if (Symbols.Samv7Twihs1.Value)
        {
            if (Symbols.I2cReset.Value)
            {
                Samv7Twihs1SingleMaster = this.Config<bool>("SAMV7_TWIHS1_SINGLE_MASTER")
                    .Prompt("TWIHS1 Single Master Mode")
                    .Default(true)
                    .Help("Enables a mode, where errors on the I2C-Bus (e.g. by EMC or\nstuck slaves) are automatically handled by the driver.\nIn an error-case the I2C-Bus is reset so further communication\non the bus can take place.\nThis option is default on because the TWI-Driver can't handle\nMulti-Master I2C anyways.");
            }
        }

        if (Symbols.Samv7Twihs2.Value)
        {
            Samv7Twihs2Frequency = this.Config<int>("SAMV7_TWIHS2_FREQUENCY")
                .Prompt("TWIHS2 Frequency")
                .Default(100000);
        }

        if (Symbols.Samv7Twihs2.Value)
        {
            Samv7Twihs2GlitchFilter = this.Config<int>("SAMV7_TWIHS2_GLITCH_FILTER")
                .Prompt("TWIHS2 Glitch Filter Time")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                .Help("Apply filtering on TWIHS Inputs. Given number is the maximum pulse width\n(defined in peripheral CLKs) of spikes to be suppressed by the input filter.\nSetting this value to zero will disable glitch filtering.");
        }

        if (Symbols.Samv7Twihs2.Value)
        {
            if (Symbols.I2cReset.Value)
            {
                Samv7Twihs2SingleMaster = this.Config<bool>("SAMV7_TWIHS2_SINGLE_MASTER")
                    .Prompt("TWIHS2 Single Master Mode")
                    .Default(true)
                    .Help("Enables a mode, where errors on the I2C-Bus (e.g. by EMC or\nstuck slaves) are automatically handled by the driver.\nIn an error-case the I2C-Bus is reset so further communication\non the bus can take place.\nThis option is default on because the TWI-Driver can't handle\nMulti-Master I2C anyways.");
            }
        }

        if (Symbols.DebugI2cInfo.Value)
        {
            Samv7TwihsRegdebug = this.Config<bool>("SAMV7_TWIHS_REGDEBUG")
                .Prompt("TWIHS register level debug")
                .Default(false)
                .Help("Output detailed register-level TWIHS device debug information.\nVery invasive! Requires also CONFIG_DEBUG_I2C_INFO.");
        }
    }
}

internal sealed class Samv7SscConfigurationMenu : Menu
{
    public enum ReceiverClockSource { Rkinput, Txclk, Mckdiv }
    public enum ReceiverOutputClock { None, Cont, Xfr }
    public enum TransmitterClockSource { Tkinput, Rxclk, Mckdiv }
    public enum TransmitterOutputClock { None, Cont, Xfr }
    public enum ReceiverClockSource2 { Rkinput, Txclk, Mckdiv }
    public enum ReceiverOutputClock2 { None, Cont, Xfr }
    public enum TransmitterClockSource2 { Tkinput, Rxclk, Mckdiv }
    public enum TransmitterOutputClock2 { None, Cont, Xfr }
    public Config<int> Samv7SscMaxinflight { get; private set; } = null!;
    public Config<int> Samv7Ssc0Datalen { get; private set; } = null!;
    public Config<bool> Samv7Ssc0Rx { get; private set; } = null!;
    public Choice<ReceiverClockSource> SelectedReceiverClockSource { get; private set; } = null!;
    public Choice<ReceiverOutputClock> SelectedReceiverOutputClock { get; private set; } = null!;
    public Config<int> Samv7Ssc0RxFslen { get; private set; } = null!;
    public Config<int> Samv7Ssc0RxSttdly { get; private set; } = null!;
    public Config<bool> Samv7Ssc0Tx { get; private set; } = null!;
    public Choice<TransmitterClockSource> SelectedTransmitterClockSource { get; private set; } = null!;
    public Choice<TransmitterOutputClock> SelectedTransmitterOutputClock { get; private set; } = null!;
    public Config<int> Samv7Ssc0TxFslen { get; private set; } = null!;
    public Config<int> Samv7Ssc0TxSttdly { get; private set; } = null!;
    public Config<int> Samv7Ssc0MckdivSamplerate { get; private set; } = null!;
    public Config<bool> Samv7Ssc0Loopback { get; private set; } = null!;
    public Config<int> Samv7Ssc1Datalen { get; private set; } = null!;
    public Config<bool> Samv7Ssc1Rx { get; private set; } = null!;
    public Choice<ReceiverClockSource2> SelectedReceiverClockSource2 { get; private set; } = null!;
    public Choice<ReceiverOutputClock2> SelectedReceiverOutputClock2 { get; private set; } = null!;
    public Config<int> Samv7Ssc1RxFslen { get; private set; } = null!;
    public Config<int> Samv7Ssc1RxSttdly { get; private set; } = null!;
    public Config<bool> Samv7Ssc1Tx { get; private set; } = null!;
    public Choice<TransmitterClockSource2> SelectedTransmitterClockSource2 { get; private set; } = null!;
    public Choice<TransmitterOutputClock2> SelectedTransmitterOutputClock2 { get; private set; } = null!;
    public Config<int> Samv7Ssc1TxFslen { get; private set; } = null!;
    public Config<int> Samv7Ssc1TxSttdly { get; private set; } = null!;
    public Config<int> Samv7Ssc1MckdivSamplerate { get; private set; } = null!;
    public Config<bool> Samv7Ssc1Loopback { get; private set; } = null!;
    public Config<bool> Samv7SscDmadebug { get; private set; } = null!;
    public Config<bool> Samv7SscRegdebug { get; private set; } = null!;
    public Config<bool> Samv7SscQdebug { get; private set; } = null!;
    public Config<bool> Samv7SscDumpbuffers { get; private set; } = null!;

    internal Samv7SscConfigurationMenu() : base("SSC Configuration")
    {
        Samv7SscMaxinflight = this.Config<int>("SAMV7_SSC_MAXINFLIGHT")
            .Prompt("SSC queue size")
            .Default(16)
            .Help("This is the total number of transfers, both RX and TX, that can be\nenqueue before the caller is required to wait.  This setting\ndetermines the number certain queue data structures that will be\npre-allocated.");

        if (Symbols.Samv7Ssc0.Value)
        {
            this.Comment("SSC0 Configuration");

            Samv7Ssc0Datalen = this.Config<int>("SAMV7_SSC0_DATALEN")
                .Prompt("Data width (bits)")
                .Default(16)
                .Help("Data width in bits.  This is a default value and may be change\nvia the I2S interface");

            Samv7Ssc0Rx = this.Config<bool>("SAMV7_SSC0_RX")
                .Prompt("Enable I2C receiver")
                .Default(false)
                .Help("Enable I2S receipt logic");

            if (Samv7Ssc0Rx.Value)
            {
                SelectedReceiverClockSource = this.Choice<ReceiverClockSource>(choice =>
                {
                    choice.Prompt("Receiver clock source");
                    choice.Default(ReceiverClockSource.Mckdiv);

                    choice.Option(ReceiverClockSource.Rkinput, "SAMV7_SSC0_RX_RKINPUT", "RK input")
                        .Help("The SSC receiver clock is an external clock provided on the RK input\npin.  Sample rate determined by the external clock frequency.");

                    choice.Option(ReceiverClockSource.Txclk, "SAMV7_SSC0_RX_TXCLK", "Transmitter Clock")
                        .Help("The SSC receiver clock is transmitter clock.  RX sample rate is the same\nas the TX sample rate.");

                    choice.Option(ReceiverClockSource.Mckdiv, "SAMV7_SSC0_RX_MCKDIV", "MCK/2")
                        .Help("The SSC receiver clock is the MCK/2 divided by a up to 4095.  Desired\nsample rate must be provided below.");
                });

                if (!SelectedReceiverClockSource.Is(ReceiverClockSource.Rkinput))
                {
                    SelectedReceiverOutputClock = this.Choice<ReceiverOutputClock>(choice =>
                    {
                        choice.Prompt("Receiver output clock");
                        choice.Default(ReceiverOutputClock.None);

                        choice.Option(ReceiverOutputClock.None, "SAMV7_SSC0_RX_RKOUTPUT_NONE", "None");

                        choice.Option(ReceiverOutputClock.Cont, "SAMV7_SSC0_RX_RKOUTPUT_CONT", "Continuous");

                        choice.Option(ReceiverOutputClock.Xfr, "SAMV7_SSC0_RX_RKOUTPUT_XFR", "Only during transfers");
                    });
                }

                Samv7Ssc0RxFslen = this.Config<int>("SAMV7_SSC0_RX_FSLEN")
                    .Prompt("Receive Frame Sync Length")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("255"))
                    .Help("This setting determines the pulse length of the Receive Frame Sync\nsignal in units of receive clock periods.");

                Samv7Ssc0RxSttdly = this.Config<int>("SAMV7_SSC0_RX_STTDLY")
                    .Prompt("Receive Start Delay Length")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                    .Help("This setting determines the pulse length to the start of data in\nreceive clock periods.  It must be greater than or equal to the RX\nframe synch length.  Zero means no start delay.");
            }

            Samv7Ssc0Tx = this.Config<bool>("SAMV7_SSC0_TX")
                .Prompt("Enable I2S transmitter")
                .Default(false)
                .Help("Enable I2S transmission logic");

            if (Samv7Ssc0Tx.Value)
            {
                SelectedTransmitterClockSource = this.Choice<TransmitterClockSource>(choice =>
                {
                    choice.Prompt("Transmitter clock source");
                    choice.Default(TransmitterClockSource.Mckdiv);

                    choice.Option(TransmitterClockSource.Tkinput, "SAMV7_SSC0_TX_TKINPUT", "TK input")
                        .Help("The SSC transmitter clock is an external clock provided on the TK input\npin.  Sample rate determined by the external clock frequency.");

                    choice.Option(TransmitterClockSource.Rxclk, "SAMV7_SSC0_TX_RXCLK", "Receiver Clock")
                        .Help("The SSC transmitter clock is receiver clock.  TX sample rate is the same\nas the RX sample rate.");

                    choice.Option(TransmitterClockSource.Mckdiv, "SAMV7_SSC0_TX_MCKDIV", "MCK/2")
                        .Help("The SSC transmitter clock is the MCK/2 divided by a up to 4095.  Desired\nsample rate must be provided below.");
                });

                if (!SelectedTransmitterClockSource.Is(TransmitterClockSource.Tkinput))
                {
                    SelectedTransmitterOutputClock = this.Choice<TransmitterOutputClock>(choice =>
                    {
                        choice.Prompt("Transmitter output clock");
                        choice.Default(TransmitterOutputClock.None);

                        choice.Option(TransmitterOutputClock.None, "SAMV7_SSC0_TX_TKOUTPUT_NONE", "None");

                        choice.Option(TransmitterOutputClock.Cont, "SAMV7_SSC0_TX_TKOUTPUT_CONT", "Continuous");

                        choice.Option(TransmitterOutputClock.Xfr, "SAMV7_SSC0_TX_TKOUTPUT_XFR", "Only during transfers");
                    });
                }

                Samv7Ssc0TxFslen = this.Config<int>("SAMV7_SSC0_TX_FSLEN")
                    .Prompt("Transmit Frame Sync Length")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                    .Help("This setting defines the length of the Transmit Frame Sync signal in\nunits of transmit clock periods.  A value of zero disables this\nfeature.  In that case the TD line is driven with the default value\nduring the Transmit Frame Sync signal.");

                Samv7Ssc0TxSttdly = this.Config<int>("SAMV7_SSC0_TX_STTDLY")
                    .Prompt("Transmit Start Delay Length")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                    .Help("This setting determines the pulse length to the start of data in\ntransmit clock periods.  It must be greater than or equal to the RX\nframe synch length.  Zero means no start delay.");
            }

            if (SelectedReceiverClockSource.Is(ReceiverClockSource.Mckdiv) || SelectedTransmitterClockSource.Is(TransmitterClockSource.Mckdiv))
            {
                Samv7Ssc0MckdivSamplerate = this.Config<int>("SAMV7_SSC0_MCKDIV_SAMPLERATE")
                    .Prompt("Sample rate")
                    .Default(48000)
                    .Help("If the either the receiver or transmitter clock is provided by MCK/2 divided\ndown, then the sample rate must be provided.  The bit rate will be the product\nof the sample rate and the data width.  The SSC driver will determine the best\ndivider to obtain that bit rate (up to 4095).  If the bit rate can be realized\nby dividing down the MCK/2, a compile time error will occur.");
            }

            if (Samv7Ssc0Tx.Value && Samv7Ssc0Rx.Value)
            {
                Samv7Ssc0Loopback = this.Config<bool>("SAMV7_SSC0_LOOPBACK")
                    .Prompt("Loopback mode")
                    .Default(false)
                    .Help("If both the receiver and transmitter are enabled, then the SSC can\nbe configured in loopback mode.  This setting selects SSC loopback\nand will cause the LOOP bit to be set in the SSC_RFMR register. In\nthis case, RD is connected to TD, RF is connected to TF and RK is\nconnected to TK.");
            }
        }

        if (Symbols.Samv7Ssc1.Raw)
        {
            this.Comment("SSC1 Configuration");

            Samv7Ssc1Datalen = this.Config<int>("SAMV7_SSC1_DATALEN")
                .Prompt("Data width (bits)")
                .Default(16)
                .Help("Data width in bits.  This is a default value and may be change\nvia the I2S interface");

            Samv7Ssc1Rx = this.Config<bool>("SAMV7_SSC1_RX")
                .Prompt("Enable I2C receiver")
                .Default(false)
                .Help("Enable I2S receipt logic");

            if (Samv7Ssc1Rx.Value)
            {
                SelectedReceiverClockSource2 = this.Choice<ReceiverClockSource2>(choice =>
                {
                    choice.Prompt("Receiver clock source");
                    choice.Default(ReceiverClockSource2.Mckdiv);

                    choice.Option(ReceiverClockSource2.Rkinput, "SAMV7_SSC1_RX_RKINPUT", "RK input")
                        .Help("The SSC receiver clock is an external clock provided on the RK input\npin.  Sample rate determined by the external clock frequency.");

                    choice.Option(ReceiverClockSource2.Txclk, "SAMV7_SSC1_RX_TXCLK", "Transmitter Clock")
                        .Help("The SSC receiver clock is transmitter clock.  RX sample rate is the same\nas the TX sample rate.");

                    choice.Option(ReceiverClockSource2.Mckdiv, "SAMV7_SSC1_RX_MCKDIV", "MCK/2")
                        .Help("The SSC receiver clock is the MCK/2 divided by a up to 4095.  Desired\nsample rate must be provided below.");
                });

                if (!SelectedReceiverClockSource2.Is(ReceiverClockSource2.Rkinput))
                {
                    SelectedReceiverOutputClock2 = this.Choice<ReceiverOutputClock2>(choice =>
                    {
                        choice.Prompt("Receiver output clock");
                        choice.Default(ReceiverOutputClock2.None);

                        choice.Option(ReceiverOutputClock2.None, "SAMV7_SSC1_RX_RKOUTPUT_NONE", "None");

                        choice.Option(ReceiverOutputClock2.Cont, "SAMV7_SSC1_RX_RKOUTPUT_CONT", "Continuous");

                        choice.Option(ReceiverOutputClock2.Xfr, "SAMV7_SSC1_RX_RKOUTPUT_XFR", "Only during transfers");
                    });
                }

                Samv7Ssc1RxFslen = this.Config<int>("SAMV7_SSC1_RX_FSLEN")
                    .Prompt("Receive Frame Sync Length")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("255"))
                    .Help("This setting determines the pulse length of the Receive Frame Sync\nsignal in units of receive clock periods.");

                Samv7Ssc1RxSttdly = this.Config<int>("SAMV7_SSC1_RX_STTDLY")
                    .Prompt("Receive Start Delay Length")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                    .Help("This setting determines the pulse length to the start of data of\nreceive clock periods.  It must be greater than or equal to the RX\nframe synch length.  Zero means no start delay.");
            }

            Samv7Ssc1Tx = this.Config<bool>("SAMV7_SSC1_TX")
                .Prompt("Enable I2S transmitter")
                .Default(false)
                .Help("Enable I2S transmission logic");

            if (Samv7Ssc1Tx.Value)
            {
                SelectedTransmitterClockSource2 = this.Choice<TransmitterClockSource2>(choice =>
                {
                    choice.Prompt("Transmitter clock source");
                    choice.Default(TransmitterClockSource2.Mckdiv);

                    choice.Option(TransmitterClockSource2.Tkinput, "SAMV7_SSC1_TX_TKINPUT", "TK input")
                        .Help("The SSC transmitter clock is an external clock provided on the TK input\npin.  Sample rate determined by the external clock frequency.");

                    choice.Option(TransmitterClockSource2.Rxclk, "SAMV7_SSC1_TX_RXCLK", "Receiver Clock")
                        .Help("The SSC transmitter clock is receiver clock.  TX sample rate is the same\nas the RX sample rate.");

                    choice.Option(TransmitterClockSource2.Mckdiv, "SAMV7_SSC1_TX_MCKDIV", "MCK/2")
                        .Help("The SSC transmitter clock is the MCK/2 divided by a up to 4095.  Desired\nsample rate must be provided below.");
                });

                if (!SelectedTransmitterClockSource2.Is(TransmitterClockSource2.Tkinput))
                {
                    SelectedTransmitterOutputClock2 = this.Choice<TransmitterOutputClock2>(choice =>
                    {
                        choice.Prompt("Transmitter output clock");
                        choice.Default(TransmitterOutputClock2.None);

                        choice.Option(TransmitterOutputClock2.None, "SAMV7_SSC1_TX_TKOUTPUT_NONE", "None");

                        choice.Option(TransmitterOutputClock2.Cont, "SAMV7_SSC1_TX_TKOUTPUT_CONT", "Continuous");

                        choice.Option(TransmitterOutputClock2.Xfr, "SAMV7_SSC1_TX_TKOUTPUT_XFR", "Only during transfers");
                    });
                }

                Samv7Ssc1TxFslen = this.Config<int>("SAMV7_SSC1_TX_FSLEN")
                    .Prompt("Receive Frame Sync Length")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                    .Help("This setting defines the length of the Transmit Frame Sync signal in\nunits of transmit clock periods.  A value of zero disables this\nfeature.  In that case the TD line is driven with the default value\nduring the Transmit Frame Sync signal.");

                Samv7Ssc1TxSttdly = this.Config<int>("SAMV7_SSC1_TX_STTDLY")
                    .Prompt("Transmit Start Delay Length")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                    .Help("This setting determines the pulse length to the start of data in\ntransmit clock periods.  It must be greater than or equal to the RX\nframe synch length.  Zero means no start delay.");
            }

            if (SelectedReceiverClockSource2.Is(ReceiverClockSource2.Mckdiv) || SelectedTransmitterClockSource2.Is(TransmitterClockSource2.Mckdiv))
            {
                Samv7Ssc1MckdivSamplerate = this.Config<int>("SAMV7_SSC1_MCKDIV_SAMPLERATE")
                    .Prompt("Sample rate")
                    .Default(48000)
                    .Help("If the either the receiver or transmitter clock is provided by MCK/2 divided\ndown, then the sample rate must be provided.  The bit rate will be the product\nof the sample rate and the data width.  The SSC driver will determine the best\ndivider to obtain that bit rate (up to 4095).  If the bit rate can be realized\nby dividing down the MCK/2, a compile time error will occur.");
            }

            if (Samv7Ssc1Tx.Value && Samv7Ssc1Rx.Value)
            {
                Samv7Ssc1Loopback = this.Config<bool>("SAMV7_SSC1_LOOPBACK")
                    .Prompt("Loopback mode")
                    .Default(false)
                    .Help("If both the receiver and transmitter are enabled, then the SSC can\nbe configured in loopback mode.  This setting selects SSC loopback\nand will cause the LOOP bit to be set in the SSC_RFMR register. In\nthis case, RD is connected to TD, RF is connected to TF and RK is\nconnected to TK.");
            }
        }

        if (Symbols.DebugFeatures.Value && Symbols.DebugDma.Value)
        {
            Samv7SscDmadebug = this.Config<bool>("SAMV7_SSC_DMADEBUG")
                .Prompt("SSC DMA transfer debug")
                .Default(false)
                .Help("Enable special debug instrumentation analyze SSC DMA data transfers.\nThis logic is as non-invasive as possible:  It samples DMA\nregisters at key points in the data transfer and then dumps all of\nthe registers at the end of the transfer.");
        }

        if (Symbols.DebugI2sInfo.Value)
        {
            Samv7SscRegdebug = this.Config<bool>("SAMV7_SSC_REGDEBUG")
                .Prompt("SSC Register level debug")
                .Default(false)
                .Help("Output detailed register-level SSC device debug information.\nVery invasive! Requires also CONFIG_DEBUG_I2S_INFO.");
        }

        if (Symbols.DebugI2s.Value)
        {
            Samv7SscQdebug = this.Config<bool>("SAMV7_SSC_QDEBUG")
                .Prompt("SSC Queue debug")
                .Default(false)
                .Help("Enable instrumentation to debug audio buffer queue logic.");
        }

        if (Symbols.DebugI2s.Value)
        {
            Samv7SscDumpbuffers = this.Config<bool>("SAMV7_SSC_DUMPBUFFERS")
                .Prompt("Dump Buffers")
                .Default(false)
                .Help("Enable instrumentation to dump TX and RX buffers.");
        }
    }
}

internal sealed class Samv7TimerCounterConfigurationMenu : Menu
{
    public Config<bool> Samv7Tc0Clk0 { get; private set; } = null!;
    public Config<bool> Samv7Tc0Tioa0 { get; private set; } = null!;
    public Config<bool> Samv7Tc0Tiob0 { get; private set; } = null!;
    public Config<bool> Samv7Tc0Clk1 { get; private set; } = null!;
    public Config<bool> Samv7Tc0Tioa1 { get; private set; } = null!;
    public Config<bool> Samv7Tc0Tiob1 { get; private set; } = null!;
    public Config<bool> Samv7Tc0Clk2 { get; private set; } = null!;
    public Config<bool> Samv7Tc0Tioa2 { get; private set; } = null!;
    public Config<bool> Samv7Tc0Tiob2 { get; private set; } = null!;
    public Config<bool> Samv7Tc1Clk3 { get; private set; } = null!;
    public Config<bool> Samv7Tc1Tioa3 { get; private set; } = null!;
    public Config<bool> Samv7Tc1Tiob3 { get; private set; } = null!;
    public Config<bool> Samv7Tc1Clk4 { get; private set; } = null!;
    public Config<bool> Samv7Tc1Tioa4 { get; private set; } = null!;
    public Config<bool> Samv7Tc1Tiob4 { get; private set; } = null!;
    public Config<bool> Samv7Tc1Clk5 { get; private set; } = null!;
    public Config<bool> Samv7Tc1Tioa5 { get; private set; } = null!;
    public Config<bool> Samv7Tc1Tiob5 { get; private set; } = null!;
    public Config<bool> Samv7Tc2Clk6 { get; private set; } = null!;
    public Config<bool> Samv7Tc2Tioa6 { get; private set; } = null!;
    public Config<bool> Samv7Tc2Tiob6 { get; private set; } = null!;
    public Config<bool> Samv7Tc2Clk7 { get; private set; } = null!;
    public Config<bool> Samv7Tc2Tioa7 { get; private set; } = null!;
    public Config<bool> Samv7Tc2Tiob7 { get; private set; } = null!;
    public Config<bool> Samv7Tc2Clk8 { get; private set; } = null!;
    public Config<bool> Samv7Tc2Tioa8 { get; private set; } = null!;
    public Config<bool> Samv7Tc2Tiob8 { get; private set; } = null!;
    public Config<bool> Samv7Tc3Clk9 { get; private set; } = null!;
    public Config<bool> Samv7Tc3Tioa9 { get; private set; } = null!;
    public Config<bool> Samv7Tc3Tiob9 { get; private set; } = null!;
    public Config<bool> Samv7Tc3Clk10 { get; private set; } = null!;
    public Config<bool> Samv7Tc3Tioa10 { get; private set; } = null!;
    public Config<bool> Samv7Tc3Tiob10 { get; private set; } = null!;
    public Config<bool> Samv7Tc3Clk11 { get; private set; } = null!;
    public Config<bool> Samv7Tc3Tioa11 { get; private set; } = null!;
    public Config<bool> Samv7Tc3Tiob11 { get; private set; } = null!;
    public Config<bool> Samv7Oneshot { get; private set; } = null!;
    public Config<bool> Samv7Freerun { get; private set; } = null!;
    public Config<int> Samv7TicklessOneshot { get; private set; } = null!;
    public Config<int> Samv7TicklessFreerun { get; private set; } = null!;
    public Config<bool> Samv7TcDebug { get; private set; } = null!;
    public Config<bool> Samv7TcRegdebug { get; private set; } = null!;

    internal Samv7TimerCounterConfigurationMenu() : base("Timer/counter Configuration")
    {
        if (Symbols.Samv7Tc0.Value)
        {
            Samv7Tc0Clk0 = this.Config<bool>("SAMV7_TC0_CLK0")
                .Prompt("Enable TC0 channel 0 clock input pin")
                .Default(false);

            Samv7Tc0Tioa0 = this.Config<bool>("SAMV7_TC0_TIOA0")
                .Prompt("Enable TC0 channel 0 output A")
                .Default(false);

            Samv7Tc0Tiob0 = this.Config<bool>("SAMV7_TC0_TIOB0")
                .Prompt("Enable TC0 channel 0 output B")
                .Default(false);

            Samv7Tc0Clk1 = this.Config<bool>("SAMV7_TC0_CLK1")
                .Prompt("Enable TC0 channel 1 clock input pin")
                .Default(false);

            Samv7Tc0Tioa1 = this.Config<bool>("SAMV7_TC0_TIOA1")
                .Prompt("Enable TC0 channel 1 output A")
                .Default(false);

            Samv7Tc0Tiob1 = this.Config<bool>("SAMV7_TC0_TIOB1")
                .Prompt("Enable TC0 channel 1 output B")
                .Default(false);

            Samv7Tc0Clk2 = this.Config<bool>("SAMV7_TC0_CLK2")
                .Prompt("Enable TC0 channel 2 clock input pin")
                .Default(false);

            Samv7Tc0Tioa2 = this.Config<bool>("SAMV7_TC0_TIOA2")
                .Prompt("Enable TC0 channel 2 output A")
                .Default(false);

            Samv7Tc0Tiob2 = this.Config<bool>("SAMV7_TC0_TIOB2")
                .Prompt("Enable TC0 channel 2 output B")
                .Default(false);
        }

        if (Symbols.Samv7Tc1.Value)
        {
            Samv7Tc1Clk3 = this.Config<bool>("SAMV7_TC1_CLK3")
                .Prompt("Enable TC1 channel 3 clock input pin")
                .Default(false);

            Samv7Tc1Tioa3 = this.Config<bool>("SAMV7_TC1_TIOA3")
                .Prompt("Enable TC1 channel 3 output A")
                .Default(false);

            Samv7Tc1Tiob3 = this.Config<bool>("SAMV7_TC1_TIOB3")
                .Prompt("Enable TC1 channel 3 output B")
                .Default(false);

            Samv7Tc1Clk4 = this.Config<bool>("SAMV7_TC1_CLK4")
                .Prompt("Enable TC1 channel 4 clock input pin")
                .Default(false);

            Samv7Tc1Tioa4 = this.Config<bool>("SAMV7_TC1_TIOA4")
                .Prompt("Enable TC1 channel 4 output A")
                .Default(false);

            Samv7Tc1Tiob4 = this.Config<bool>("SAMV7_TC1_TIOB4")
                .Prompt("Enable TC1 channel 4 output B")
                .Default(false);

            Samv7Tc1Clk5 = this.Config<bool>("SAMV7_TC1_CLK5")
                .Prompt("Enable TC1 channel 5 clock input pin")
                .Default(false);

            Samv7Tc1Tioa5 = this.Config<bool>("SAMV7_TC1_TIOA5")
                .Prompt("Enable TC1 channel 5 output A")
                .Default(false);

            Samv7Tc1Tiob5 = this.Config<bool>("SAMV7_TC1_TIOB5")
                .Prompt("Enable TC1 channel 5 output B")
                .Default(false);
        }

        if (Symbols.Samv7Tc2.Value)
        {
            Samv7Tc2Clk6 = this.Config<bool>("SAMV7_TC2_CLK6")
                .Prompt("Enable TC2 channel 6 clock input pin")
                .Default(false);

            Samv7Tc2Tioa6 = this.Config<bool>("SAMV7_TC2_TIOA6")
                .Prompt("Enable TC2 channel 6 output A")
                .Default(false);

            Samv7Tc2Tiob6 = this.Config<bool>("SAMV7_TC2_TIOB6")
                .Prompt("Enable TC2 channel 6 output B")
                .Default(false);

            Samv7Tc2Clk7 = this.Config<bool>("SAMV7_TC2_CLK7")
                .Prompt("Enable TC2 channel 7 clock input pin")
                .Default(false);

            Samv7Tc2Tioa7 = this.Config<bool>("SAMV7_TC2_TIOA7")
                .Prompt("Enable TC2 channel 7 output A")
                .Default(false);

            Samv7Tc2Tiob7 = this.Config<bool>("SAMV7_TC2_TIOB7")
                .Prompt("Enable TC2 channel 7 output B")
                .Default(false);

            Samv7Tc2Clk8 = this.Config<bool>("SAMV7_TC2_CLK8")
                .Prompt("Enable TC2 channel 8 clock input pin")
                .Default(false);

            Samv7Tc2Tioa8 = this.Config<bool>("SAMV7_TC2_TIOA8")
                .Prompt("Enable TC2 channel 8 output A")
                .Default(false);

            Samv7Tc2Tiob8 = this.Config<bool>("SAMV7_TC2_TIOB8")
                .Prompt("Enable TC2 channel 8 output B")
                .Default(false);
        }

        if (Symbols.Samv7Tc3.Value)
        {
            Samv7Tc3Clk9 = this.Config<bool>("SAMV7_TC3_CLK9")
                .Prompt("Enable TC3 channel 9 clock input pin")
                .Default(false);

            Samv7Tc3Tioa9 = this.Config<bool>("SAMV7_TC3_TIOA9")
                .Prompt("Enable TC3 channel 9 output A")
                .Default(false);

            Samv7Tc3Tiob9 = this.Config<bool>("SAMV7_TC3_TIOB9")
                .Prompt("Enable TC3 channel 9 output B")
                .Default(false);

            Samv7Tc3Clk10 = this.Config<bool>("SAMV7_TC3_CLK10")
                .Prompt("Enable TC3 channel 10 clock input pin")
                .Default(false);

            Samv7Tc3Tioa10 = this.Config<bool>("SAMV7_TC3_TIOA10")
                .Prompt("Enable TC3 channel 10 output A")
                .Default(false);

            Samv7Tc3Tiob10 = this.Config<bool>("SAMV7_TC3_TIOB10")
                .Prompt("Enable TC3 channel 10 output B")
                .Default(false);

            Samv7Tc3Clk11 = this.Config<bool>("SAMV7_TC3_CLK11")
                .Prompt("Enable TC3 channel 11 clock input pin")
                .Default(false);

            Samv7Tc3Tioa11 = this.Config<bool>("SAMV7_TC3_TIOA11")
                .Prompt("Enable TC3 channel 11 output A")
                .Default(false);

            Samv7Tc3Tiob11 = this.Config<bool>("SAMV7_TC3_TIOB11")
                .Prompt("Enable TC3 channel 11 output B")
                .Default(false);
        }

        Samv7Oneshot = this.Config<bool>("SAMV7_ONESHOT")
            .Prompt("TC one-shot wrapper")
            .Default(static () => Symbols.SchedTickless.Value)
            .Help("Enable a wrapper around the low level timer/counter functions to\nsupport one-shot timer.");

        Samv7Freerun = this.Config<bool>("SAMV7_FREERUN")
            .Prompt("TC free-running wrapper")
            .Default(static () => Symbols.SchedTickless.Value)
            .Help("Enable a wrapper around the low level timer/counter functions to\nsupport a free-running timer.");

        if (Symbols.SchedTickless.Value)
        {
            Samv7TicklessOneshot = this.Config<int>("SAMV7_TICKLESS_ONESHOT")
                .Prompt("Tickless one-shot timer channel")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"))
                .Help("If the Tickless OS feature is enabled, the one clock must be\nassigned to provided the one-shot timer needed by the OS.");

            Samv7TicklessFreerun = this.Config<int>("SAMV7_TICKLESS_FREERUN")
                .Prompt("Tickless free-running timer channel")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"))
                .Help("If the Tickless OS feature is enabled, the one clock must be\nassigned to provided the free-running timer needed by the OS.");
        }

        if (Symbols.DebugFeatures.Value)
        {
            Samv7TcDebug = this.Config<bool>("SAMV7_TC_DEBUG")
                .Prompt("TC debug")
                .Default(false)
                .Help("Output high level Timer/Counter device debug information.\nRequires also CONFIG_DEBUG_FEATURES.  If this option AND CONFIG_DEBUG_INFO are\nenabled, then the system will be overwhelmed the timer debug\noutput.  If CONFIG_DEBUG_INFO is disabled, then debug output will\nonly indicate if/when timer-related errors occur.  This\nlatter mode is completely usable.");
        }

        if (Symbols.DebugTimerInfo.Value)
        {
            Samv7TcRegdebug = this.Config<bool>("SAMV7_TC_REGDEBUG")
                .Prompt("TC register level debug")
                .Default(false)
                .Help("Output detailed register-level Timer/Counter device debug\ninformation. Very invasive! Requires also CONFIG_DEBUG_TIMER_INFO.");
        }
    }
}

internal sealed class Samv7DacDeviceDriverConfigurationMenu : Menu
{
    public Config<int> Samv7DacPrescal { get; private set; } = null!;
    public Config<bool> Samv7DacTrigger { get; private set; } = null!;
    public Config<int> Samv7DacTriggerFrequency { get; private set; } = null!;
    public Config<int> Samv7DacTriggerSelect { get; private set; } = null!;

    internal Samv7DacDeviceDriverConfigurationMenu() : base("DAC device driver configuration")
    {
        Samv7DacPrescal = this.Config<int>("SAMV7_DAC_PRESCAL")
            .Prompt("DAC MCK prescaler")
            .Default(7)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"))
            .Help("Define PRESCALER (Peripheral Clock to DAC Clock Ratio)\n\n 0 -> 2 periods of DAC Clock\n 1 -> 3 periods of DAC Clock\n 2 -> 4 periods of DAC Clock\n 3 -> 5 periods of DAC Clock\n 4 -> 6 periods of DAC Clock\n 5 -> 7 periods of DAC Clock\n 6 -> 8 periods of DAC Clock\n 7 -> 9 periods of DAC Clock\n 8 -> 10 periods of DAC Clock\n 9 -> 11 periods of DAC Clock\n10 -> 12 periods of DAC Clock\n11 -> 13 periods of DAC Clock\n12 -> 14 periods of DAC Clock\n13 -> 15 periods of DAC Clock\n14 -> 16 periods of DAC Clock\n15 -> 17 periods of DAC Clock");

        Samv7DacTrigger = this.Config<bool>("SAMV7_DAC_TRIGGER")
            .Prompt("DAC trigger mode")
            .Default(false)
            .Help("Enable DAC trigger mode");

        if (Samv7DacTrigger.Value)
        {
            Samv7DacTriggerFrequency = this.Config<int>("SAMV7_DAC_TRIGGER_FREQUENCY")
                .Prompt("DAC trigger frequency")
                .Default(1000)
                .Help("Define DAC trigger frequency");

            Samv7DacTriggerSelect = this.Config<int>("SAMV7_DAC_TRIGGER_SELECT")
                .Prompt("DAC trigger source")
                .Default(3)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("3"))
                .Help("Define DAC trigger source.  Only support for TC0, TC1, TC2 output is\ncurrently implemented:\n\n1 -> TC0\n2 -> TC1\n3 -> TC2");
        }
    }
}

internal sealed class Samv7HsmciDeviceDriverOptionsMenu : Menu
{
    public Config<bool> Samv7HsmciSwCarddetect { get; private set; } = null!;
    public Config<bool> Samv7HsmciDma { get; private set; } = null!;
    public Config<bool> Samv7HsmciRdproof { get; private set; } = null!;
    public Config<bool> Samv7HsmciWrproof { get; private set; } = null!;
    public Config<bool> Samv7HsmciUnaligned { get; private set; } = null!;
    public Config<bool> Samv7HsmciXfrdebug { get; private set; } = null!;
    public Config<bool> Samv7HsmciCmddebug { get; private set; } = null!;
    public Config<bool> Samv7HsmciRegdebug { get; private set; } = null!;

    internal Samv7HsmciDeviceDriverOptionsMenu() : base("HSMCI device driver options")
    {
        if (Symbols.MmcsdHaveCarddetect.Value)
        {
            Samv7HsmciSwCarddetect = this.Config<bool>("SAMV7_HSMCI_SW_CARDDETECT")
                .Prompt("MMC/SD card detect is SW on CD/DAT3")
                .Default(false)
                .Help("Some SD card connectors do not have separate card detection pin. In that\ncase card detection has to be done on CD/DAT3 data line. This means software\n(i.e. architecture level driver) has to take care of pin configuration switching\n(pin has to be set as data pin in case of transfer and as interrupt card detection\npin when there is no action on data line). SAMv7 HSMCI driver offers this method\nof SD card detection. Following macros have to be defined in include/board.h:\n\n        GPIO_HSMCI0_CD - detection pin (same as CD/DAT3 but with IRQ)\n        IRQ_HSMCI0_CD  - IRQ number for the pin");
        }

        Samv7HsmciDma = this.Config<bool>("SAMV7_HSMCI_DMA")
            .Prompt("Support DMA data transfers")
            .Default(true)
            .Help("Support DMA data transfers.\nEnable SD card DMA data transfers.  This is marginally optional.\nFor most usages, SD accesses will cause data overruns if used without\nDMA.");
        if (Symbols.Samv7HsmciDma.Value)
        {
            Symbols.SdioDma.Value = true;
        }

        Samv7HsmciRdproof = this.Config<bool>("SAMV7_HSMCI_RDPROOF")
            .Prompt("Read Proof Enable")
            .Default(false)
            .Help("Enabling Read Proof allows to stop the HSMCI Clock during read\naccess if the internal FIFO is full. This will guarantee data\nintegrity, not bandwidth.");

        Samv7HsmciWrproof = this.Config<bool>("SAMV7_HSMCI_WRPROOF")
            .Prompt("Write Proof Enable")
            .Default(false)
            .Help("Enabling Write Proof allows to stop the HSMCI Clock during write\naccess if the internal FIFO is full. This will guarantee data\nintegrity, not bandwidth.");

        Samv7HsmciUnaligned = this.Config<bool>("SAMV7_HSMCI_UNALIGNED")
            .Prompt("Unaligned I/O buffers")
            .Default(false)
            .Help("This option enables additional logic to handle unaligned buffers for\nread and write SDIO operations.  Normally this support is not\nrequired because the HSCMI driver functions like a block driver and,\nfor example, when used with the FAT file system only transfers\naligned blocks of data.\n\nBut under certain circumstances, the FAT file system WILL read\ndirectly into the user buffer and then strict 32-bit alignment is\nrequired.  That condition is:  When the user reads from the\nbeginning of a sector and at least a whole sector is being read.\n\nThis option is not recommended.  There are better ways to handle\nthe unaligned case:\n\n        # CONFIG_SAMV7_HSMCI_UNALIGNED is not set\n                Just return -EFAULT if unaligned\n        CONFIG_FAT_DIRECT_RETRY=y\n                If -EFAULT is returned, then try again with aligned\n                sector buffers.");

        if (Symbols.DebugFsInfo.Value)
        {
            Samv7HsmciXfrdebug = this.Config<bool>("SAMV7_HSMCI_XFRDEBUG")
                .Prompt("HSMCI transfer debug")
                .Default(false)
                .Help("Enable special debug instrumentation analyze HSMCI data transfers.\nThis logic is as non-invasive as possible:  It samples HSMCI\nregisters at key points in the data transfer and then dumps all of\nthe registers at the end of the transfer.  If DEBUG_DMA is also\nenabled, then DMA register will be collected as well.  Requires also\nDEBUG_FS and CONFIG_DEBUG_INFO.");
        }

        if (Symbols.DebugFsInfo.Value)
        {
            Samv7HsmciCmddebug = this.Config<bool>("SAMV7_HSMCI_CMDDEBUG")
                .Prompt("HSMCI command debug")
                .Default(false)
                .Help("Enable special debug instrumentation analyze HSMCI commands. This\nlogic is as non-invasive as possible:  It samples HSMCI registers at\nkey points in the data transfer and then dumps all of the registers\nat the end of the transfer.  If DEBUG_DMA is also enabled, then DMA\nregister will be collected as well.  Requires also DEBUG_FS and\nCONFIG_DEBUG_INFO.");
        }

        if (Symbols.DebugMemcardInfo.Value)
        {
            Samv7HsmciRegdebug = this.Config<bool>("SAMV7_HSMCI_REGDEBUG")
                .Prompt("HSMCI Register level debug")
                .Default(false)
                .Help("Output detailed register-level HSCMI device debug information.\nVery invasive! Requires also DEBUG_MEMCARD_INFO.");
        }
    }
}

internal sealed class Samv7EmacDeviceDriverOptionsMenu : Menu
{
    public enum PhyInterface { Mii, Rmii }
    public Config<int> Samv7Emac0Nrxbuffers { get; private set; } = null!;
    public Config<int> Samv7Emac0Ntxbuffers { get; private set; } = null!;
    public Config<int> Samv7Emac0Phyaddr { get; private set; } = null!;
    public Config<bool> Samv7Emac0Phyinit { get; private set; } = null!;
    public Choice<PhyInterface> SelectedPhyInterface { get; private set; } = null!;
    public Config<bool> Samv7Emac0Clause45 { get; private set; } = null!;
    public Config<bool> Samv7Emac0Autoneg { get; private set; } = null!;
    public Config<bool> Samv7Emac0Ethfd { get; private set; } = null!;
    public Config<bool> Samv7Emac0Eth100mbps { get; private set; } = null!;
    public Config<int> Samv7Emac0Physr { get; private set; } = null!;
    public Config<bool> Samv7Emac0PhysrAltconfig { get; private set; } = null!;
    public Config<Hex> Samv7Emac0PhysrAltmode { get; private set; } = null!;
    public Config<Hex> Samv7Emac0Physr10hd { get; private set; } = null!;
    public Config<Hex> Samv7Emac0Physr100hd { get; private set; } = null!;
    public Config<Hex> Samv7Emac0Physr10fd { get; private set; } = null!;
    public Config<Hex> Samv7Emac0Physr100fd { get; private set; } = null!;
    public Config<Hex> Samv7Emac0PhysrSpeed { get; private set; } = null!;
    public Config<Hex> Samv7Emac0Physr100mbps { get; private set; } = null!;
    public Config<Hex> Samv7Emac0PhysrMode { get; private set; } = null!;
    public Config<Hex> Samv7Emac0PhysrFullduplex { get; private set; } = null!;
    public Config<bool> Samv7Emac0Iseth0 { get; private set; } = null!;
    public Config<bool> Samv7EmacPreallocate { get; private set; } = null!;
    public Config<bool> Samv7EmacNbc { get; private set; } = null!;
    public Config<bool> Samv7EmacDebug { get; private set; } = null!;
    public Config<bool> Samv7EmacRegdebug { get; private set; } = null!;

    internal Samv7EmacDeviceDriverOptionsMenu() : base("EMAC device driver options")
    {
        Samv7Emac0Nrxbuffers = this.Config<int>("SAMV7_EMAC0_NRXBUFFERS")
            .Prompt("Number of RX buffers")
            .Default(16)
            .Help("EMAC buffer memory is segmented into 128 byte units (not\nconfigurable).  This setting provides the number of such 128 byte\nunits used for reception.  This is also equal to the number of RX\ndescriptors that will be allocated  The selected value must be an\neven power of 2.\n\nNOTE that the default of 16 correspond to a total of only 2Kb of\nRX buffering.  That can easily exceeded on a busy network or with\nlarge packet MTUs.  You will know if this happens because you will\nsee the \"Buffer Not Available (BNA)\" receive error.");

        Samv7Emac0Ntxbuffers = this.Config<int>("SAMV7_EMAC0_NTXBUFFERS")
            .Prompt("Number of TX buffers")
            .Default(8)
            .Help("EMAC buffer memory is segmented into full Ethernet packets (size\nCONFIG_NET_BUFSIZE bytes).  This setting provides the number of such\npackets that can be in flight.  This is also equal to the number of TX\ndescriptors that will be allocated.");

        Samv7Emac0Phyaddr = this.Config<int>("SAMV7_EMAC0_PHYADDR")
            .Prompt("PHY address")
            .Default(1)
            .Help("The 5-bit address of the PHY on the board.  Default: 1");

        Samv7Emac0Phyinit = this.Config<bool>("SAMV7_EMAC0_PHYINIT")
            .Prompt("Board-specific PHY Initialization")
            .Default(false)
            .Help("Some boards require specialized initialization of the PHY before it can be used.\nThis may include such things as configuring GPIOs, resetting the PHY, etc.  If\nSAMV7_EMAC0_PHYINIT is defined in the configuration then the board specific logic must\nprovide sam_phyinitialize();  The SAMV7 EMAC driver will call this function\none time before it first uses the PHY.");

        SelectedPhyInterface = this.Choice<PhyInterface>(choice =>
        {
            choice.Prompt("PHY interface");
            choice.Default(PhyInterface.Mii);

            choice.Option(PhyInterface.Mii, "SAMV7_EMAC0_MII", "MII")
                .Help("Support Ethernet MII interface (vs RMII).");

            choice.Option(PhyInterface.Rmii, "SAMV7_EMAC0_RMII", "RMII")
                .Help("Support Ethernet RMII interface (vs MII).");
        });

        if (SelectedPhyInterface.Is(PhyInterface.Mii))
        {
            Samv7Emac0Clause45 = this.Config<bool>("SAMV7_EMAC0_CLAUSE45")
                .Prompt("Clause 45 MII")
                .Help("MDIO was originally defined in Clause 22 of IEEE RFC802.3. In the\noriginal specification, a single MDIO interface is able to access up\nto 32 registers in 32 different PHY devices.  To meet the needs the\nexpanding needs of 10-Gigabit Ethernet devices, Clause 45 of the\n802.3ae specification provided the following additions to MDIO:\n\n- Ability to access 65,536 registers in 32 different devices on\n  32 different ports\n- Additional OP-code and ST-code for Indirect Address register\n  access for 10 Gigabit Ethernet\n- End-to-end fault signaling\n- Multiple loopback points\n- Low voltage electrical specification\n\nBy default, Clause 22 PHYs will be supported unless this option is\nselected.");
        }

        Samv7Emac0Autoneg = this.Config<bool>("SAMV7_EMAC0_AUTONEG")
            .Prompt("Use autonegotiation")
            .Default(true)
            .Help("Use PHY autonegotiation to determine speed and mode");

        if (!Samv7Emac0Autoneg.Value)
        {
            Samv7Emac0Ethfd = this.Config<bool>("SAMV7_EMAC0_ETHFD")
                .Prompt("Full duplex")
                .Default(false)
                .Help("If SAMV7_EMAC0_AUTONEG is not defined, then this may be defined to select full duplex\nmode. Default: half-duplex");
        }

        if (!Samv7Emac0Autoneg.Value)
        {
            Samv7Emac0Eth100mbps = this.Config<bool>("SAMV7_EMAC0_ETH100MBPS")
                .Prompt("100 Mbps")
                .Default(false)
                .Help("If SAMV7_EMAC0_AUTONEG is not defined, then this may be defined to select 100 MBps\nspeed.  Default: 10 Mbps");
        }

        if (Samv7Emac0Autoneg.Value)
        {
            Samv7Emac0Physr = this.Config<int>("SAMV7_EMAC0_PHYSR")
                .Prompt("PHY Status Register Address (decimal)")
                .Help("This must be provided if SAMV7_EMAC0_AUTONEG is defined.  The PHY status register\naddress may diff from PHY to PHY.  This configuration sets the address of\nthe PHY status register.");
        }

        if (Samv7Emac0Autoneg.Value)
        {
            Samv7Emac0PhysrAltconfig = this.Config<bool>("SAMV7_EMAC0_PHYSR_ALTCONFIG")
                .Prompt("PHY Status Alternate Bit Layout")
                .Default(false)
                .Help("Different PHYs present speed and mode information in different ways.  Some\nwill present separate information for speed and mode (this is the default).\nThose PHYs, for example, may provide a 10/100 Mbps indication and a separate\nfull/half duplex indication. This options selects an alternative representation\nwhere speed and mode information are combined.  This might mean, for example,\nseparate bits for 10HD, 100HD, 10FD and 100FD.");
        }

        if (Samv7Emac0Autoneg.Value)
        {
            if (Samv7Emac0PhysrAltconfig.Value)
            {
                Samv7Emac0PhysrAltmode = this.Config<Hex>("SAMV7_EMAC0_PHYSR_ALTMODE")
                    .Prompt("PHY Mode Mask")
                    .Help("This must be provided if SAMV7_EMAC0_AUTONEG is defined.  This provide bit mask\nfor isolating the speed and full/half duplex mode bits.");

                Samv7Emac0Physr10hd = this.Config<Hex>("SAMV7_EMAC0_PHYSR_10HD")
                    .Prompt("10MBase-T Half Duplex Value")
                    .Help("This must be provided if SAMV7_EMAC0_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 10Mbps, half duplex setting.");

                Samv7Emac0Physr100hd = this.Config<Hex>("SAMV7_EMAC0_PHYSR_100HD")
                    .Prompt("100Base-T Half Duplex Value")
                    .Help("This must be provided if SAMV7_EMAC0_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 100Mbps, half duplex setting.");

                Samv7Emac0Physr10fd = this.Config<Hex>("SAMV7_EMAC0_PHYSR_10FD")
                    .Prompt("10Base-T Full Duplex Value")
                    .Help("This must be provided if SAMV7_EMAC0_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 10Mbps, full duplex setting.");

                Samv7Emac0Physr100fd = this.Config<Hex>("SAMV7_EMAC0_PHYSR_100FD")
                    .Prompt("100Base-T Full Duplex Value")
                    .Help("This must be provided if SAMV7_EMAC0_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 100Mbps, full duplex setting.");
            }

            if (!Samv7Emac0PhysrAltconfig.Value)
            {
                Samv7Emac0PhysrSpeed = this.Config<Hex>("SAMV7_EMAC0_PHYSR_SPEED")
                    .Prompt("PHY Speed Mask")
                    .Help("This must be provided if SAMV7_EMAC0_AUTONEG is defined.  This provides bit mask\nfor isolating the 10 or 100MBps speed indication.");

                Samv7Emac0Physr100mbps = this.Config<Hex>("SAMV7_EMAC0_PHYSR_100MBPS")
                    .Prompt("PHY 100Mbps Speed Value")
                    .Help("This must be provided if SAMV7_EMAC0_AUTONEG is defined.  This provides the value\nof the speed bit(s) indicating 100MBps speed.");

                Samv7Emac0PhysrMode = this.Config<Hex>("SAMV7_EMAC0_PHYSR_MODE")
                    .Prompt("PHY Mode Mask")
                    .Help("This must be provided if SAMV7_EMAC0_AUTONEG is defined.  This provides the\nbit mask for isolating the full or half duplex mode bits.");

                Samv7Emac0PhysrFullduplex = this.Config<Hex>("SAMV7_EMAC0_PHYSR_FULLDUPLEX")
                    .Prompt("PHY Full Duplex Mode Value")
                    .Help("This must be provided if SAMV7_EMAC0_AUTONEG is defined.  This provides the\nvalue of the mode bits indicating full duplex mode.");
            }
        }

        Samv7Emac0Iseth0 = this.Config<bool>("SAMV7_EMAC0_ISETH0")
            .Default(true);

        Samv7EmacPreallocate = this.Config<bool>("SAMV7_EMAC_PREALLOCATE")
            .Prompt("Preallocate buffers")
            .Default(false)
            .Help("Buffer an descriptor many may either be allocated from the memory\npool or pre-allocated to lie in .bss.  This options selected pre-\nallocated buffer memory.");

        Samv7EmacNbc = this.Config<bool>("SAMV7_EMAC_NBC")
            .Prompt("Disable Broadcast")
            .Default(false)
            .Help("Select to disable receipt of broadcast packets.");

        if (Symbols.DebugFeatures.Value && !Symbols.DebugNet.Value)
        {
            Samv7EmacDebug = this.Config<bool>("SAMV7_EMAC_DEBUG")
                .Prompt("Force EMAC0/1 DEBUG")
                .Default(false)
                .Help("This option will force debug output from EMAC driver even without\nnetwork debug output enabled.  This is not normally something\nthat would want to do but is convenient if you are debugging the\ndriver and do not want to get overloaded with other\nnetwork-related debug output.");
        }

        if (Symbols.DebugNetInfo.Value)
        {
            Samv7EmacRegdebug = this.Config<bool>("SAMV7_EMAC_REGDEBUG")
                .Prompt("Register-Level Debug")
                .Default(false)
                .Help("Enable very low-level register access debug.  Depends on CONFIG_DEBUG_NET_INFO.");
        }
    }
}

internal sealed class Samv7UsbHighSpeedDeviceControllerDriverDcdOptionsMenu : Menu
{
    public Config<bool> Samv7UsbdevhsLowpower { get; private set; } = null!;
    public Config<bool> Samv7UsbhsScattergather { get; private set; } = null!;
    public Config<int> Samv7UsbhsNdtds { get; private set; } = null!;
    public Config<bool> Samv7UsbhsPreallocate { get; private set; } = null!;
    public Config<bool> Samv7UsbhsEp7dmaWar { get; private set; } = null!;
    public Config<bool> Samv7UsbhsRegdebug { get; private set; } = null!;

    internal Samv7UsbHighSpeedDeviceControllerDriverDcdOptionsMenu() : base("USB High Speed Device Controller driver (DCD) options")
    {
        Samv7UsbdevhsLowpower = this.Config<bool>("SAMV7_USBDEVHS_LOWPOWER")
            .Prompt("Low-power mode")
            .Default(false)
            .Help("The USBHS can work in two modes:\n\n- Normal mode where High speed, Full speed and Low speed are\n  available.\n- Low-power mode where only Full speed and Low speed are available.\n\nThis options selects the low-power mode.  In order to use high speed\nmode, this option must be disabled and USBDEV_DUALSPEED must be\nenabled.");

        if (Symbols.Experimental.Value)
        {
            Samv7UsbhsScattergather = this.Config<bool>("SAMV7_USBHS_SCATTERGATHER")
                .Default(false)
                .Help("Scatter gather DMA is not yet supported");
        }

        Samv7UsbhsNdtds = this.Config<int>("SAMV7_USBHS_NDTDS")
            .Prompt("Number of USBHS DMA transfer descriptors")
            .Default(8)
            .Help("DMA transfer descriptors are allocated in a pool at boot time.  This\nsetting provides the number of DMA transfer descriptors to be\nallocated.");

        Samv7UsbhsPreallocate = this.Config<bool>("SAMV7_USBHS_PREALLOCATE")
            .Prompt("Pre-allocate DMA transfer descriptors")
            .Default(true)
            .Help("If this option is selected then DMA transfer descriptors will be\npre-allocated in .bss.  Otherwise, the descriptors will be allocated\nat start-up time with kmm_malloc().  This might be important if a larger\nmemory pool is available after startup.");

        Samv7UsbhsEp7dmaWar = this.Config<bool>("SAMV7_USBHS_EP7DMA_WAR")
            .Prompt("EP7 DMA errata workaround")
            .Default(false)
            .Help("Normally EP1..7 should support, but according an ERRATA in\n\"Atmel-11296D-ATARM-SAM E70-Datasheet_19-Jan-16\"  only the EP1..6\nsupport the DMA transfer.  This option suppresses DMA on EP7.");

        if (Symbols.DebugUsbInfo.Value)
        {
            Samv7UsbhsRegdebug = this.Config<bool>("SAMV7_USBHS_REGDEBUG")
                .Prompt("Enable low-level USBHS register debug")
                .Default(false);
        }
    }
}

internal sealed class Samv7McanDeviceDriverOptionsMenu : Menu
{
    public enum McanClockSourcePck5 { Slow, Main, Plla, Upll, Mck }
    public Choice<McanClockSourcePck5> SelectedMcanClockSourcePck5 { get; private set; } = null!;
    public Config<int> Samv7McanClksrcPrescaler { get; private set; } = null!;
    public Samv7Mcan0DeviceDriverOptionsMenu Mcan0DeviceDriverOptions { get; private set; } = null!;
    public Samv7Mcan1DeviceDriverOptionsMenu Mcan1DeviceDriverOptions { get; private set; } = null!;
    public Config<bool> Samv7McanRegdebug { get; private set; } = null!;

    internal Samv7McanDeviceDriverOptionsMenu() : base("MCAN device driver options")
    {
        SelectedMcanClockSourcePck5 = this.Choice<McanClockSourcePck5>(choice =>
        {
            choice.Prompt("MCAN clock source (PCK5)");
            choice.Default(McanClockSourcePck5.Mck);

            choice.Option(McanClockSourcePck5.Slow, "SAMV7_MCAN_CLKSRC_SLOW", "Slow clock");

            choice.Option(McanClockSourcePck5.Main, "SAMV7_MCAN_CLKSRC_MAIN", "Main clock");

            choice.Option(McanClockSourcePck5.Plla, "SAMV7_MCAN_CLKSRC_PLLA", "PLLA clock");

            choice.Option(McanClockSourcePck5.Upll, "SAMV7_MCAN_CLKSRC_UPLL", "UPLL clock");

            choice.Option(McanClockSourcePck5.Mck, "SAMV7_MCAN_CLKSRC_MCK", "Master clock");
        });

        Samv7McanClksrcPrescaler = this.Config<int>("SAMV7_MCAN_CLKSRC_PRESCALER")
            .Prompt("MCAN clock prescaler")
            .Default(1)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1024"))
            .Help("The frequency associated with time quanta is derived by dividing\ndown the input frequency. This setting provides prescaler/divider\nmust lie the range of 1 to 1024.");

        if (Symbols.Samv7Mcan0.Value)
        {
            Mcan0DeviceDriverOptions = this.Add(new Samv7Mcan0DeviceDriverOptionsMenu());
        }

        if (Symbols.Samv7Mcan1.Value)
        {
            Mcan1DeviceDriverOptions = this.Add(new Samv7Mcan1DeviceDriverOptionsMenu());
        }

        if (Symbols.DebugCanInfo.Value)
        {
            Samv7McanRegdebug = this.Config<bool>("SAMV7_MCAN_REGDEBUG")
                .Prompt("CAN Register level debug")
                .Default(false)
                .Help("Output detailed register-level CAN device debug information.\nRequires also CONFIG_DEBUG_CAN_INFO.");
        }
    }
}

internal sealed class Samv7QEncoderDriverMenu : Menu
{
    public Config<bool> Samv7Tc0Qe { get; private set; } = null!;
    public Config<bool> Samv7Tc1Qe { get; private set; } = null!;
    public Config<bool> Samv7Tc2Qe { get; private set; } = null!;
    public Config<bool> Samv7Tc3Qe { get; private set; } = null!;
    public Config<bool> Samv7QencoderEnableGetindex { get; private set; } = null!;
    public Config<bool> Samv7QencoderFilter { get; private set; } = null!;

    internal Samv7QEncoderDriverMenu() : base("QEncoder Driver")
    {
        if (Symbols.Samv7Tc0.Value)
        {
            Samv7Tc0Qe = this.Config<bool>("SAMV7_TC0_QE")
                .Prompt("TC0")
                .Default(false)
                .Help("Reserve TC0 for use by QEncoder.");
            if (Symbols.Samv7Tc0Qe.Value)
            {
                Symbols.Samv7Qencoder.Value = true;
                Symbols.Samv7Tc0Tioa0.Value = true;
                Symbols.Samv7Tc0Tiob0.Value = true;
            }
        }

        if (Symbols.Samv7Tc1.Value)
        {
            Samv7Tc1Qe = this.Config<bool>("SAMV7_TC1_QE")
                .Prompt("TC1")
                .Default(false)
                .Help("Reserve TC1 for use by QEncoder.");
            if (Symbols.Samv7Tc1Qe.Value)
            {
                Symbols.Samv7Qencoder.Value = true;
                Symbols.Samv7Tc1Tioa3.Value = true;
                Symbols.Samv7Tc1Tiob3.Value = true;
            }
        }

        if (Symbols.Samv7Tc2.Value)
        {
            Samv7Tc2Qe = this.Config<bool>("SAMV7_TC2_QE")
                .Prompt("TC2")
                .Default(false)
                .Help("Reserve TC2 for use by QEncoder.");
            if (Symbols.Samv7Tc2Qe.Value)
            {
                Symbols.Samv7Qencoder.Value = true;
                Symbols.Samv7Tc2Tioa6.Value = true;
                Symbols.Samv7Tc2Tiob6.Value = true;
            }
        }

        if (Symbols.Samv7Tc3.Value)
        {
            Samv7Tc3Qe = this.Config<bool>("SAMV7_TC3_QE")
                .Prompt("TC3")
                .Default(false)
                .Help("Reserve TC3 for use by QEncoder.");
            if (Symbols.Samv7Tc3Qe.Value)
            {
                Symbols.Samv7Qencoder.Value = true;
                Symbols.Samv7Tc3Tioa9.Value = true;
                Symbols.Samv7Tc3Tiob9.Value = true;
            }
        }

        Samv7QencoderEnableGetindex = this.Config<bool>("SAMV7_QENCODER_ENABLE_GETINDEX")
            .Prompt("Support ioctl GETINDEX call")
            .Default(false)
            .Help("Index signal does not reset the internal counter.\nHowever, each time index is hit, capture A and B registers\nare used to save the counter's value instead of\nresetting it.\n\nThis provides support for the GETINDEX ioctl call\nwith the qe_index_s struct. The 16 to 32 bit extension\nof the driver's counter is also done.");

        Samv7QencoderFilter = this.Config<bool>("SAMV7_QENCODER_FILTER")
            .Prompt("Enable filtering on SAMV7 QEncoder input")
            .Default(true);
    }
}

internal sealed class Samv7PwmComparisonUnitsMenu : Menu
{
    public Config<int> Samv7Pwm0Trig0 { get; private set; } = null!;
    public Config<int> Samv7Pwm0Trig1 { get; private set; } = null!;
    public Config<int> Samv7Pwm0Trig2 { get; private set; } = null!;
    public Config<int> Samv7Pwm0Trig3 { get; private set; } = null!;
    public Config<int> Samv7Pwm0Trig4 { get; private set; } = null!;
    public Config<int> Samv7Pwm0Trig5 { get; private set; } = null!;
    public Config<int> Samv7Pwm0Trig6 { get; private set; } = null!;
    public Config<int> Samv7Pwm0Trig7 { get; private set; } = null!;
    public Config<bool> Samv7Pwm { get; private set; } = null!;

    internal Samv7PwmComparisonUnitsMenu() : base("PWM Comparison units")
    {
        Samv7Pwm0Trig0 = this.Config<int>("SAMV7_PWM0_TRIG0")
            .Prompt("PWM0 Comparison Unit 0 value")
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("100"))
            .Default(0)
            .Help("Timer value on which the comparison unit generates\nan event. Value is in percentages.");

        Samv7Pwm0Trig1 = this.Config<int>("SAMV7_PWM0_TRIG1")
            .Prompt("PWM0 Comparison Unit 1 value")
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("100"))
            .Default(0)
            .Help("Timer value on which the comparison unit generates\nan event. Value is in percentages.");

        Samv7Pwm0Trig2 = this.Config<int>("SAMV7_PWM0_TRIG2")
            .Prompt("PWM0 Comparison Unit 2 value")
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("100"))
            .Default(0)
            .Help("Timer value on which the comparison unit generates\nan event. Value is in percentages.");

        Samv7Pwm0Trig3 = this.Config<int>("SAMV7_PWM0_TRIG3")
            .Prompt("PWM0 Comparison Unit 3 value")
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("100"))
            .Default(0)
            .Help("Timer value on which the comparison unit generates\nan event. Value is in percentages.");

        Samv7Pwm0Trig4 = this.Config<int>("SAMV7_PWM0_TRIG4")
            .Prompt("PWM0 Comparison Unit 4 value")
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("100"))
            .Default(0)
            .Help("Timer value on which the comparison unit generates\nan event. Value is in percentages.");

        Samv7Pwm0Trig5 = this.Config<int>("SAMV7_PWM0_TRIG5")
            .Prompt("PWM0 Comparison Unit 5 value")
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("100"))
            .Default(0)
            .Help("Timer value on which the comparison unit generates\nan event. Value is in percentages.");

        Samv7Pwm0Trig6 = this.Config<int>("SAMV7_PWM0_TRIG6")
            .Prompt("PWM0 Comparison Unit 6 value")
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("100"))
            .Default(0)
            .Help("Timer value on which the comparison unit generates\nan event. Value is in percentages.");

        Samv7Pwm0Trig7 = this.Config<int>("SAMV7_PWM0_TRIG7")
            .Prompt("PWM0 Comparison Unit 7 value")
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("100"))
            .Default(0)
            .Help("Timer value on which the comparison unit generates\nan event. Value is in percentages.");

        Samv7Pwm = this.Config<bool>("SAMV7_PWM", typeSpecified: false);
    }
}

internal sealed class Samv7PwmFaultInputsMenu : Menu
{
    public Config<bool> Samv7Pwm0Pa9 { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Pa9Pol { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Pa9Latched { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Pd8 { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Pd8Pol { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Pd8Latched { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Pd9 { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Pd9Pol { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Pd9Latched { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Pmc { get; private set; } = null!;
    public Config<bool> Samv7Pwm0PmcLatched { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Afec0 { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Afec0Latched { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Afec1 { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Afec1Latched { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Acc { get; private set; } = null!;
    public Config<bool> Samv7Pwm0AccLatched { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Tim0 { get; private set; } = null!;
    public Config<bool> Samv7Pwm0Tim0Latched { get; private set; } = null!;

    internal Samv7PwmFaultInputsMenu() : base("PWM Fault inputs")
    {
        Samv7Pwm0Pa9 = this.Config<bool>("SAMV7_PWM0_PA9")
            .Prompt("External fault input from PA9")
            .Default(false);

        if (Samv7Pwm0Pa9.Value)
        {
            Samv7Pwm0Pa9Pol = this.Config<bool>("SAMV7_PWM0_PA9_POL")
                .Prompt("Inverted polarity")
                .Default(false)
                .Help("Fault input is by default active on high level. This config\ninverts the logic and makes fault active on low level.");

            Samv7Pwm0Pa9Latched = this.Config<bool>("SAMV7_PWM0_PA9_LATCHED")
                .Prompt("Latched fault")
                .Default(false)
                .Help("When this option is selected, the fault input remains active until it\nis cleared by the software. When this option is not selected, the\nfault is cleared once the fault input changes its polarity level back\nto normal state.");
        }

        Samv7Pwm0Pd8 = this.Config<bool>("SAMV7_PWM0_PD8")
            .Prompt("External fault input from PD8")
            .Default(false);

        if (Samv7Pwm0Pd8.Value)
        {
            Samv7Pwm0Pd8Pol = this.Config<bool>("SAMV7_PWM0_PD8_POL")
                .Prompt("Inverted polarity")
                .Default(false)
                .Help("Fault input is by default active on high level. This config\ninverts the logic and makes fault active on low level.");

            Samv7Pwm0Pd8Latched = this.Config<bool>("SAMV7_PWM0_PD8_LATCHED")
                .Prompt("Latched fault")
                .Default(false)
                .Help("When this option is selected, the fault input remains active until it\nis cleared by the software. When this option is not selected, the\nfault is cleared once the fault input changes its polarity level back\nto normal state.");
        }

        Samv7Pwm0Pd9 = this.Config<bool>("SAMV7_PWM0_PD9")
            .Prompt("External fault input from PD9")
            .Default(false);

        if (Samv7Pwm0Pd9.Value)
        {
            Samv7Pwm0Pd9Pol = this.Config<bool>("SAMV7_PWM0_PD9_POL")
                .Prompt("Inverted polarity")
                .Default(false)
                .Help("Fault input is by default active on high level. This config\ninverts the logic and makes fault active on low level.");

            Samv7Pwm0Pd9Latched = this.Config<bool>("SAMV7_PWM0_PD9_LATCHED")
                .Prompt("Latched fault")
                .Default(false)
                .Help("When this option is selected, the fault input remains active until it\nis cleared by the software. When this option is not selected, the\nfault is cleared once the fault input changes its polarity level back\nto normal state.");
        }

        Samv7Pwm0Pmc = this.Config<bool>("SAMV7_PWM0_PMC")
            .Prompt("External fault input from PMC")
            .Default(false);

        if (Samv7Pwm0Pmc.Value)
        {
            Samv7Pwm0PmcLatched = this.Config<bool>("SAMV7_PWM0_PMC_LATCHED")
                .Prompt("Latched fault")
                .Default(false)
                .Help("When this option is selected, the fault input remains active until it\nis cleared by the software. When this option is not selected, the\nfault is cleared once the fault input changes its polarity level back\nto normal state.");
        }

        Samv7Pwm0Afec0 = this.Config<bool>("SAMV7_PWM0_AFEC0")
            .Prompt("External fault input from AFEC0")
            .Default(false);

        if (Samv7Pwm0Afec0.Value)
        {
            Samv7Pwm0Afec0Latched = this.Config<bool>("SAMV7_PWM0_AFEC0_LATCHED")
                .Prompt("Latched fault")
                .Default(false)
                .Help("When this option is selected, the fault input remains active until it\nis cleared by the software. When this option is not selected, the\nfault is cleared once the fault input changes its polarity level back\nto normal state.");
        }

        Samv7Pwm0Afec1 = this.Config<bool>("SAMV7_PWM0_AFEC1")
            .Prompt("External fault input from AFEC1")
            .Default(false);

        if (Samv7Pwm0Afec1.Value)
        {
            Samv7Pwm0Afec1Latched = this.Config<bool>("SAMV7_PWM0_AFEC1_LATCHED")
                .Prompt("Latched fault")
                .Default(false)
                .Help("When this option is selected, the fault input remains active until it\nis cleared by the software. When this option is not selected, the\nfault is cleared once the fault input changes its polarity level back\nto normal state.");
        }

        Samv7Pwm0Acc = this.Config<bool>("SAMV7_PWM0_ACC")
            .Prompt("External fault input from ACC")
            .Default(false);

        if (Samv7Pwm0Acc.Value)
        {
            Samv7Pwm0AccLatched = this.Config<bool>("SAMV7_PWM0_ACC_LATCHED")
                .Prompt("Latched fault")
                .Default(false)
                .Help("When this option is selected, the fault input remains active until it\nis cleared by the software. When this option is not selected, the\nfault is cleared once the fault input changes its polarity level back\nto normal state.");
        }

        Samv7Pwm0Tim0 = this.Config<bool>("SAMV7_PWM0_TIM0")
            .Prompt("External fault input from Timer 0")
            .Default(false);

        if (Samv7Pwm0Tim0.Value)
        {
            Samv7Pwm0Tim0Latched = this.Config<bool>("SAMV7_PWM0_TIM0_LATCHED")
                .Prompt("Latched fault")
                .Default(false)
                .Help("When this option is selected, the fault input remains active until it\nis cleared by the software. When this option is not selected, the\nfault is cleared once the fault input changes its polarity level back\nto normal state.");
        }
    }
}

internal sealed class Samv7PwmComparisonUnitsMenu2 : Menu
{
    public Config<int> Samv7Pwm1Trig0 { get; private set; } = null!;
    public Config<int> Samv7Pwm1Trig1 { get; private set; } = null!;
    public Config<int> Samv7Pwm1Trig2 { get; private set; } = null!;
    public Config<int> Samv7Pwm1Trig3 { get; private set; } = null!;
    public Config<int> Samv7Pwm1Trig4 { get; private set; } = null!;
    public Config<int> Samv7Pwm1Trig5 { get; private set; } = null!;
    public Config<int> Samv7Pwm1Trig6 { get; private set; } = null!;
    public Config<int> Samv7Pwm1Trig7 { get; private set; } = null!;

    internal Samv7PwmComparisonUnitsMenu2() : base("PWM Comparison units")
    {
        Samv7Pwm1Trig0 = this.Config<int>("SAMV7_PWM1_TRIG0")
            .Prompt("PWM1 Comparison Unit 0 value")
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("100"))
            .Default(0)
            .Help("Timer value on which the comparison unit generates\nan event. Value is in percentages.");

        Samv7Pwm1Trig1 = this.Config<int>("SAMV7_PWM1_TRIG1")
            .Prompt("PWM1 Comparison Unit 1 value")
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("100"))
            .Default(0)
            .Help("Timer value on which the comparison unit generates\nan event. Value is in percentages.");

        Samv7Pwm1Trig2 = this.Config<int>("SAMV7_PWM1_TRIG2")
            .Prompt("PWM1 Comparison Unit 2 value")
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("100"))
            .Default(0)
            .Help("Timer value on which the comparison unit generates\nan event. Value is in percentages.");

        Samv7Pwm1Trig3 = this.Config<int>("SAMV7_PWM1_TRIG3")
            .Prompt("PWM1 Comparison Unit 3 value")
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("100"))
            .Default(0)
            .Help("Timer value on which the comparison unit generates\nan event. Value is in percentages.");

        Samv7Pwm1Trig4 = this.Config<int>("SAMV7_PWM1_TRIG4")
            .Prompt("PWM1 Comparison Unit 4 value")
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("100"))
            .Default(0)
            .Help("Timer value on which the comparison unit generates\nan event. Value is in percentages.");

        Samv7Pwm1Trig5 = this.Config<int>("SAMV7_PWM1_TRIG5")
            .Prompt("PWM1 Comparison Unit 5 value")
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("100"))
            .Default(0)
            .Help("Timer value on which the comparison unit generates\nan event. Value is in percentages.");

        Samv7Pwm1Trig6 = this.Config<int>("SAMV7_PWM1_TRIG6")
            .Prompt("PWM1 Comparison Unit 6 value")
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("100"))
            .Default(0)
            .Help("Timer value on which the comparison unit generates\nan event. Value is in percentages.");

        Samv7Pwm1Trig7 = this.Config<int>("SAMV7_PWM1_TRIG7")
            .Prompt("PWM1 Comparison Unit 7 value")
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("100"))
            .Default(0)
            .Help("Timer value on which the comparison unit generates\nan event. Value is in percentages.");
    }
}

internal sealed class Samv7PwmFaultInputsMenu2 : Menu
{
    public Config<bool> Samv7Pwm1Pa21 { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Pa21Pol { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Pa21Latched { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Pa26 { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Pa26Pol { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Pa26Latched { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Pa28 { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Pa28Pol { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Pa28Latched { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Pmc { get; private set; } = null!;
    public Config<bool> Samv7Pwm1PmcLatched { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Afec0 { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Afec0Latched { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Afec1 { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Afec1Latched { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Acc { get; private set; } = null!;
    public Config<bool> Samv7Pwm1AccLatched { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Tim0 { get; private set; } = null!;
    public Config<bool> Samv7Pwm1Tim0Latched { get; private set; } = null!;

    internal Samv7PwmFaultInputsMenu2() : base("PWM Fault inputs")
    {
        Samv7Pwm1Pa21 = this.Config<bool>("SAMV7_PWM1_PA21")
            .Prompt("External fault input from PA21")
            .Default(false);

        if (Samv7Pwm1Pa21.Value)
        {
            Samv7Pwm1Pa21Pol = this.Config<bool>("SAMV7_PWM1_PA21_POL")
                .Prompt("Inverted polarity")
                .Default(false)
                .Help("Fault input is by default active on high level. This config\ninverts the logic and makes fault active on low level.");

            Samv7Pwm1Pa21Latched = this.Config<bool>("SAMV7_PWM1_PA21_LATCHED")
                .Prompt("Latched fault")
                .Default(false)
                .Help("When this option is selected, the fault input remains active until it\nis cleared by the software. When this option is not selected, the\nfault is cleared once the fault input changes its polarity level back\nto normal state.");
        }

        Samv7Pwm1Pa26 = this.Config<bool>("SAMV7_PWM1_PA26")
            .Prompt("External fault input from PA26")
            .Default(false);

        if (Samv7Pwm1Pa26.Value)
        {
            Samv7Pwm1Pa26Pol = this.Config<bool>("SAMV7_PWM1_PA26_POL")
                .Prompt("Inverted polarity")
                .Default(false)
                .Help("Fault input is by default active on high level. This config\ninverts the logic and makes fault active on low level.");

            Samv7Pwm1Pa26Latched = this.Config<bool>("SAMV7_PWM1_PA26_LATCHED")
                .Prompt("Latched fault")
                .Default(false)
                .Help("When this option is selected, the fault input remains active until it\nis cleared by the software. When this option is not selected, the\nfault is cleared once the fault input changes its polarity level back\nto normal state.");
        }

        Samv7Pwm1Pa28 = this.Config<bool>("SAMV7_PWM1_PA28")
            .Prompt("External fault input from PA28")
            .Default(false);

        if (Samv7Pwm1Pa28.Value)
        {
            Samv7Pwm1Pa28Pol = this.Config<bool>("SAMV7_PWM1_PA28_POL")
                .Prompt("Inverted polarity")
                .Default(false)
                .Help("Fault input is by default active on high level. This config\ninverts the logic and makes fault active on low level.");

            Samv7Pwm1Pa28Latched = this.Config<bool>("SAMV7_PWM1_PA28_LATCHED")
                .Prompt("Latched fault")
                .Default(false)
                .Help("When this option is selected, the fault input remains active until it\nis cleared by the software. When this option is not selected, the\nfault is cleared once the fault input changes its polarity level back\nto normal state.");
        }

        Samv7Pwm1Pmc = this.Config<bool>("SAMV7_PWM1_PMC")
            .Prompt("External fault input from PMC")
            .Default(false);

        if (Samv7Pwm1Pmc.Value)
        {
            Samv7Pwm1PmcLatched = this.Config<bool>("SAMV7_PWM1_PMC_LATCHED")
                .Prompt("Latched fault")
                .Default(false)
                .Help("When this option is selected, the fault input remains active until it\nis cleared by the software. When this option is not selected, the\nfault is cleared once the fault input changes its polarity level back\nto normal state.");
        }

        Samv7Pwm1Afec0 = this.Config<bool>("SAMV7_PWM1_AFEC0")
            .Prompt("External fault input from AFEC0")
            .Default(false);

        if (Samv7Pwm1Afec0.Value)
        {
            Samv7Pwm1Afec0Latched = this.Config<bool>("SAMV7_PWM1_AFEC0_LATCHED")
                .Prompt("Latched fault")
                .Default(false)
                .Help("When this option is selected, the fault input remains active until it\nis cleared by the software. When this option is not selected, the\nfault is cleared once the fault input changes its polarity level back\nto normal state.");
        }

        Samv7Pwm1Afec1 = this.Config<bool>("SAMV7_PWM1_AFEC1")
            .Prompt("External fault input from AFEC1")
            .Default(false);

        if (Samv7Pwm1Afec1.Value)
        {
            Samv7Pwm1Afec1Latched = this.Config<bool>("SAMV7_PWM1_AFEC1_LATCHED")
                .Prompt("Latched fault")
                .Default(false)
                .Help("When this option is selected, the fault input remains active until it\nis cleared by the software. When this option is not selected, the\nfault is cleared once the fault input changes its polarity level back\nto normal state.");
        }

        Samv7Pwm1Acc = this.Config<bool>("SAMV7_PWM1_ACC")
            .Prompt("External fault input from ACC")
            .Default(false);

        if (Samv7Pwm1Acc.Value)
        {
            Samv7Pwm1AccLatched = this.Config<bool>("SAMV7_PWM1_ACC_LATCHED")
                .Prompt("Latched fault")
                .Default(false)
                .Help("When this option is selected, the fault input remains active until it\nis cleared by the software. When this option is not selected, the\nfault is cleared once the fault input changes its polarity level back\nto normal state.");
        }

        Samv7Pwm1Tim0 = this.Config<bool>("SAMV7_PWM1_TIM0")
            .Prompt("External fault input from Timer 0")
            .Default(false);

        if (Samv7Pwm1Tim0.Value)
        {
            Samv7Pwm1Tim0Latched = this.Config<bool>("SAMV7_PWM1_TIM0_LATCHED")
                .Prompt("Latched fault")
                .Default(false)
                .Help("When this option is selected, the fault input remains active until it\nis cleared by the software. When this option is not selected, the\nfault is cleared once the fault input changes its polarity level back\nto normal state.");
        }
    }
}

internal sealed class Samv7Mcan0DeviceDriverOptionsMenu : Menu
{
    public enum Mcan0Mode { Iso118991, Fd, FdBsw }
    public enum Mcan0RxFifo0ElementSize { Value8bytes, Value12bytes, Value16bytes, Value20bytes, Value24bytes, Value32bytes, Value48bytes, Value64bytes }
    public enum Mcan0RxFifo1ElementSize { Value8bytes, Value12bytes, Value16bytes, Value20bytes, Value24bytes, Value32bytes, Value48bytes, Value64bytes }
    public enum Mcan0RxBufferElementSize { Value8bytes, Value12bytes, Value16bytes, Value20bytes, Value24bytes, Value32bytes, Value48bytes, Value64bytes }
    public enum Mcan0TxBufferElementSize { Value8bytes, Value12bytes, Value16bytes, Value20bytes, Value24bytes, Value32bytes, Value48bytes, Value64bytes }
    public Choice<Mcan0Mode> SelectedMcan0Mode { get; private set; } = null!;
    public Config<bool> Samv7Mcan0Loopback { get; private set; } = null!;
    public Config<int> Samv7Mcan0Bitrate { get; private set; } = null!;
    public Config<int> Samv7Mcan0Propseg { get; private set; } = null!;
    public Config<int> Samv7Mcan0Phaseseg1 { get; private set; } = null!;
    public Config<int> Samv7Mcan0Phaseseg2 { get; private set; } = null!;
    public Config<int> Samv7Mcan0Fsjw { get; private set; } = null!;
    public Config<int> Samv7Mcan0Fbitrate { get; private set; } = null!;
    public Config<int> Samv7Mcan0Fpropseg { get; private set; } = null!;
    public Config<int> Samv7Mcan0Fphaseseg1 { get; private set; } = null!;
    public Config<int> Samv7Mcan0Fphaseseg2 { get; private set; } = null!;
    public Config<int> Samv7Mcan0Ffsjw { get; private set; } = null!;
    public Config<int> Samv7Mcan0Nstdfilters { get; private set; } = null!;
    public Config<int> Samv7Mcan0Nextfilters { get; private set; } = null!;
    public Choice<Mcan0RxFifo0ElementSize> SelectedMcan0RxFifo0ElementSize { get; private set; } = null!;
    public Config<int> Samv7Mcan0Rxfifo0Size { get; private set; } = null!;
    public Choice<Mcan0RxFifo1ElementSize> SelectedMcan0RxFifo1ElementSize { get; private set; } = null!;
    public Config<int> Samv7Mcan0Rxfifo1Size { get; private set; } = null!;
    public Choice<Mcan0RxBufferElementSize> SelectedMcan0RxBufferElementSize { get; private set; } = null!;
    public Config<int> Samv7Mcan0DedicatedRxbufferSize { get; private set; } = null!;
    public Choice<Mcan0TxBufferElementSize> SelectedMcan0TxBufferElementSize { get; private set; } = null!;
    public Config<int> Samv7Mcan0DedicatedTxbufferSize { get; private set; } = null!;
    public Config<int> Samv7Mcan0TxfifoqSize { get; private set; } = null!;
    public Config<int> Samv7Mcan0TxeventfifoSize { get; private set; } = null!;

    internal Samv7Mcan0DeviceDriverOptionsMenu() : base("MCAN0 device driver options")
    {
        SelectedMcan0Mode = this.Choice<Mcan0Mode>(choice =>
        {
            choice.Prompt("MCAN0 mode");
            choice.Default(Mcan0Mode.Iso118991);

            choice.Option(Mcan0Mode.Iso118991, "SAMV7_MCAN0_ISO11899_1", "ISO11898-1")
                .Help("Enable ISO11898-1 mode");

            if (Symbols.CanFd.Value)
            {
                choice.Option(Mcan0Mode.Fd, "SAMV7_MCAN0_FD", "FD")
                    .Help("Enable FD mode");
            }

            if (Symbols.CanFd.Value)
            {
                choice.Option(Mcan0Mode.FdBsw, "SAMV7_MCAN0_FD_BSW", "FD with fast bit rate switching")
                    .Help("Enable FD mode with fast bit rate switching mode.");
            }
        });

        Samv7Mcan0Loopback = this.Config<bool>("SAMV7_MCAN0_LOOPBACK")
            .Prompt("Enable MCAN0 loopback mode")
            .Default(false)
            .Help("Enable the MCAN0 local loopback mode for testing purposes.");

        Samv7Mcan0Bitrate = this.Config<int>("SAMV7_MCAN0_BITRATE")
            .Prompt("MCAN0 bitrate")
            .Default(500000)
            .Help("MCAN0 bitrate in bits per second.  Required if SAMV7_MCAN0 is defined.");

        Samv7Mcan0Propseg = this.Config<int>("SAMV7_MCAN0_PROPSEG")
            .Prompt("MCAN0 PropSeg")
            .Default(2)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("63"))
            .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

        Samv7Mcan0Phaseseg1 = this.Config<int>("SAMV7_MCAN0_PHASESEG1")
            .Prompt("MCAN0 PhaseSeg1")
            .Default(9)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("63"))
            .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

        Samv7Mcan0Phaseseg2 = this.Config<int>("SAMV7_MCAN0_PHASESEG2")
            .Prompt("MCAN0 PhaseSeg2")
            .Default(1)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("63"))
            .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

        Samv7Mcan0Fsjw = this.Config<int>("SAMV7_MCAN0_FSJW")
            .Prompt("MCAN0 synchronization jump width")
            .Default(2)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("5"))
            .Help("The duration of a synchronization jump is Tcan_clk x FSJW.");

        Samv7Mcan0Fbitrate = this.Config<int>("SAMV7_MCAN0_FBITRATE")
            .Prompt("MCAN0 fast bitrate")
            .Default(2000000)
            .Help("MCAN0 bitrate in bits per second.  Required if SAMV7_MCAN0 is\ndefined.");

        Samv7Mcan0Fpropseg = this.Config<int>("SAMV7_MCAN0_FPROPSEG")
            .Prompt("MCAN0 fast PropSeg")
            .Default(2)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("63"))
            .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

        Samv7Mcan0Fphaseseg1 = this.Config<int>("SAMV7_MCAN0_FPHASESEG1")
            .Prompt("MCAN0 fast PhaseSeg1")
            .Default(9)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("63"))
            .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

        Samv7Mcan0Fphaseseg2 = this.Config<int>("SAMV7_MCAN0_FPHASESEG2")
            .Prompt("MCAN0 fast PhaseSeg2")
            .Default(1)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("63"))
            .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

        Samv7Mcan0Ffsjw = this.Config<int>("SAMV7_MCAN0_FFSJW")
            .Prompt("MCAN0 fast synchronization jump width")
            .Default(2)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("5"))
            .Help("The duration of a synchronization jump is Tcan_clk x FSJW.");

        Samv7Mcan0Nstdfilters = this.Config<int>("SAMV7_MCAN0_NSTDFILTERS")
            .Prompt("MCAN0 number of standard filters")
            .Default(8)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("128"))
            .Help("Number of standard message ID filters.");

        if (Symbols.CanExtid.Value)
        {
            Samv7Mcan0Nextfilters = this.Config<int>("SAMV7_MCAN0_NEXTFILTERS")
                .Prompt("MCAN0 number of extended filters")
                .Default(8)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("64"))
                .Help("Number of extended message ID filters.");
        }

        SelectedMcan0RxFifo0ElementSize = this.Choice<Mcan0RxFifo0ElementSize>(choice =>
        {
            choice.Prompt("MCAN0 RX FIFO0 element size");
            choice.Default(Mcan0RxFifo0ElementSize.Value8bytes);

            choice.Option(Mcan0RxFifo0ElementSize.Value8bytes, "SAMV7_MCAN0_RXFIFO0_8BYTES", "8 bytes");

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0RxFifo0ElementSize.Value12bytes, "SAMV7_MCAN0_RXFIFO0_12BYTES", "12 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0RxFifo0ElementSize.Value16bytes, "SAMV7_MCAN0_RXFIFO0_16BYTES", "16 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0RxFifo0ElementSize.Value20bytes, "SAMV7_MCAN0_RXFIFO0_20BYTES", "20 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0RxFifo0ElementSize.Value24bytes, "SAMV7_MCAN0_RXFIFO0_24BYTES", "24 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0RxFifo0ElementSize.Value32bytes, "SAMV7_MCAN0_RXFIFO0_32BYTES", "32 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0RxFifo0ElementSize.Value48bytes, "SAMV7_MCAN0_RXFIFO0_48BYTES", "48 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0RxFifo0ElementSize.Value64bytes, "SAMV7_MCAN0_RXFIFO0_64BYTES", "64 bytes");
            }
        });

        Samv7Mcan0Rxfifo0Size = this.Config<int>("SAMV7_MCAN0_RXFIFO0_SIZE")
            .Prompt("MCAN0 RX FIFO0 size")
            .Default(8)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("64"))
            .Help("Number of receive FIFO 0 elements.  Zero disables FIFO 0.");

        SelectedMcan0RxFifo1ElementSize = this.Choice<Mcan0RxFifo1ElementSize>(choice =>
        {
            choice.Prompt("MCAN0 RX FIFO1 element size");
            choice.Default(Mcan0RxFifo1ElementSize.Value8bytes);

            choice.Option(Mcan0RxFifo1ElementSize.Value8bytes, "SAMV7_MCAN0_RXFIFO1_8BYTES", "8 bytes");

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0RxFifo1ElementSize.Value12bytes, "SAMV7_MCAN0_RXFIFO1_12BYTES", "12 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0RxFifo1ElementSize.Value16bytes, "SAMV7_MCAN0_RXFIFO1_16BYTES", "16 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0RxFifo1ElementSize.Value20bytes, "SAMV7_MCAN0_RXFIFO1_20BYTES", "20 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0RxFifo1ElementSize.Value24bytes, "SAMV7_MCAN0_RXFIFO1_24BYTES", "24 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0RxFifo1ElementSize.Value32bytes, "SAMV7_MCAN0_RXFIFO1_32BYTES", "32 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0RxFifo1ElementSize.Value48bytes, "SAMV7_MCAN0_RXFIFO1_48BYTES", "48 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0RxFifo1ElementSize.Value64bytes, "SAMV7_MCAN0_RXFIFO1_64BYTES", "64 bytes");
            }
        });

        Samv7Mcan0Rxfifo1Size = this.Config<int>("SAMV7_MCAN0_RXFIFO1_SIZE")
            .Prompt("MCAN0 RX FIFO1 size")
            .Default(4)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("64"))
            .Help("Number of receive FIFO 1 elements for MCAN0.  Zero disables FIFO 1.");

        SelectedMcan0RxBufferElementSize = this.Choice<Mcan0RxBufferElementSize>(choice =>
        {
            choice.Prompt("MCAN0 RX buffer element size");
            choice.Default(Mcan0RxBufferElementSize.Value8bytes);

            choice.Option(Mcan0RxBufferElementSize.Value8bytes, "SAMV7_MCAN0_RXBUFFER_8BYTES", "8 bytes");

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0RxBufferElementSize.Value12bytes, "SAMV7_MCAN0_RXBUFFER_12BYTES", "12 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0RxBufferElementSize.Value16bytes, "SAMV7_MCAN0_RXBUFFER_16BYTES", "16 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0RxBufferElementSize.Value20bytes, "SAMV7_MCAN0_RXBUFFER_20BYTES", "20 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0RxBufferElementSize.Value24bytes, "SAMV7_MCAN0_RXBUFFER_24BYTES", "24 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0RxBufferElementSize.Value32bytes, "SAMV7_MCAN0_RXBUFFER_32BYTES", "32 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0RxBufferElementSize.Value48bytes, "SAMV7_MCAN0_RXBUFFER_48BYTES", "48 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0RxBufferElementSize.Value64bytes, "SAMV7_MCAN0_RXBUFFER_64BYTES", "64 bytes");
            }
        });

        if (Symbols.Experimental.Value)
        {
            Samv7Mcan0DedicatedRxbufferSize = this.Config<int>("SAMV7_MCAN0_DEDICATED_RXBUFFER_SIZE")
                .Prompt("MCAN0 dedicated RX buffer size")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("64"))
                .Help("Number of dedicated RX buffer elements for MCAN0.\n\nNOTE: Dedicated RX buffers are not used in the current MCAN design.");
        }

        SelectedMcan0TxBufferElementSize = this.Choice<Mcan0TxBufferElementSize>(choice =>
        {
            choice.Prompt("MCAN0 TX buffer element size");
            choice.Default(Mcan0TxBufferElementSize.Value8bytes);

            choice.Option(Mcan0TxBufferElementSize.Value8bytes, "SAMV7_MCAN0_TXBUFFER_8BYTES", "8 bytes");

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0TxBufferElementSize.Value12bytes, "SAMV7_MCAN0_TXBUFFER_12BYTES", "12 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0TxBufferElementSize.Value16bytes, "SAMV7_MCAN0_TXBUFFER_16BYTES", "16 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0TxBufferElementSize.Value20bytes, "SAMV7_MCAN0_TXBUFFER_20BYTES", "20 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0TxBufferElementSize.Value24bytes, "SAMV7_MCAN0_TXBUFFER_24BYTES", "24 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0TxBufferElementSize.Value32bytes, "SAMV7_MCAN0_TXBUFFER_32BYTES", "32 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0TxBufferElementSize.Value48bytes, "SAMV7_MCAN0_TXBUFFER_48BYTES", "48 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd) || SelectedMcan0Mode.Is(Mcan0Mode.FdBsw))
            {
                choice.Option(Mcan0TxBufferElementSize.Value64bytes, "SAMV7_MCAN0_TXBUFFER_64BYTES", "64 bytes");
            }
        });

        if (Symbols.Experimental.Value)
        {
            Samv7Mcan0DedicatedTxbufferSize = this.Config<int>("SAMV7_MCAN0_DEDICATED_TXBUFFER_SIZE")
                .Prompt("MCAN0 dedicated TX buffer size")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("32"))
                .Help("Number of dedicated TX buffer elements for MCAN0.\n\nNOTE: Dedicated TX buffers are not used in the current MCAN design.");
        }

        Samv7Mcan0TxfifoqSize = this.Config<int>("SAMV7_MCAN0_TXFIFOQ_SIZE")
            .Prompt("MCAN0 TX FIFO queue size")
            .Default(4)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("32"))
            .Help("Number of dedicated TX buffer elements for MCAN0.");

        if (Symbols.Experimental.Value)
        {
            Samv7Mcan0TxeventfifoSize = this.Config<int>("SAMV7_MCAN0_TXEVENTFIFO_SIZE")
                .Prompt("MCAN0 TX event FIFO size")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("32"))
                .Help("Number of TX event FIFO elements for MCAN0.  Zero disables TX event FIFO.");
        }
    }
}

internal sealed class Samv7Mcan1DeviceDriverOptionsMenu : Menu
{
    public enum Mcan1Mode { Iso118991, Fd, FdBsw }
    public enum Mcan1RxFifo0ElementSize { Value8bytes, Value12bytes, Value16bytes, Value20bytes, Value24bytes, Value32bytes, Value48bytes, Value64bytes }
    public enum Mcan1RxFifo1ElementSize { Value8bytes, Value12bytes, Value16bytes, Value20bytes, Value24bytes, Value32bytes, Value48bytes, Value64bytes }
    public enum Mcan1RxBufferElementSize { Value8bytes, Value12bytes, Value16bytes, Value20bytes, Value24bytes, Value32bytes, Value48bytes, Value64bytes }
    public enum Mcan1TxBufferElementSize { Value8bytes, Value12bytes, Value16bytes, Value20bytes, Value24bytes, Value32bytes, Value48bytes, Value64bytes }
    public Choice<Mcan1Mode> SelectedMcan1Mode { get; private set; } = null!;
    public Config<bool> Samv7Mcan1Loopback { get; private set; } = null!;
    public Config<int> Samv7Mcan1Bitrate { get; private set; } = null!;
    public Config<int> Samv7Mcan1Propseg { get; private set; } = null!;
    public Config<int> Samv7Mcan1Phaseseg1 { get; private set; } = null!;
    public Config<int> Samv7Mcan1Phaseseg2 { get; private set; } = null!;
    public Config<int> Samv7Mcan1Fsjw { get; private set; } = null!;
    public Config<int> Samv7Mcan1Fbitrate { get; private set; } = null!;
    public Config<int> Samv7Mcan1Fpropseg { get; private set; } = null!;
    public Config<int> Samv7Mcan1Fphaseseg1 { get; private set; } = null!;
    public Config<int> Samv7Mcan1Fphaseseg2 { get; private set; } = null!;
    public Config<int> Samv7Mcan1Ffsjw { get; private set; } = null!;
    public Config<int> Samv7Mcan1Nstdfilters { get; private set; } = null!;
    public Config<int> Samv7Mcan1Nextfilters { get; private set; } = null!;
    public Choice<Mcan1RxFifo0ElementSize> SelectedMcan1RxFifo0ElementSize { get; private set; } = null!;
    public Config<int> Samv7Mcan1Rxfifo0Size { get; private set; } = null!;
    public Choice<Mcan1RxFifo1ElementSize> SelectedMcan1RxFifo1ElementSize { get; private set; } = null!;
    public Config<int> Samv7Mcan1Rxfifo1Size { get; private set; } = null!;
    public Choice<Mcan1RxBufferElementSize> SelectedMcan1RxBufferElementSize { get; private set; } = null!;
    public Config<int> Samv7Mcan1DedicatedRxbufferSize { get; private set; } = null!;
    public Choice<Mcan1TxBufferElementSize> SelectedMcan1TxBufferElementSize { get; private set; } = null!;
    public Config<int> Samv7Mcan1TxeventfifoSize { get; private set; } = null!;
    public Config<int> Samv7Mcan1DedicatedTxbufferSize { get; private set; } = null!;
    public Config<int> Samv7Mcan1TxfifoqSize { get; private set; } = null!;

    internal Samv7Mcan1DeviceDriverOptionsMenu() : base("MCAN1 device driver options")
    {
        SelectedMcan1Mode = this.Choice<Mcan1Mode>(choice =>
        {
            choice.Prompt("MCAN1 mode");
            choice.Default(Mcan1Mode.Iso118991);

            choice.Option(Mcan1Mode.Iso118991, "SAMV7_MCAN1_ISO11899_1", "ISO11898-1")
                .Help("Enable ISO11898-1 mode");

            if (Symbols.CanFd.Value)
            {
                choice.Option(Mcan1Mode.Fd, "SAMV7_MCAN1_FD", "FD")
                    .Help("Enable FD mode");
            }

            if (Symbols.CanFd.Value)
            {
                choice.Option(Mcan1Mode.FdBsw, "SAMV7_MCAN1_FD_BSW", "FD with fast bit rate switching")
                    .Help("Enable FD mode with fast bit rate switching mode.");
            }
        });

        Samv7Mcan1Loopback = this.Config<bool>("SAMV7_MCAN1_LOOPBACK")
            .Prompt("Enable MCAN1 loopback mode")
            .Default(false)
            .Help("Enable the MCAN1 local loopback mode for testing purposes.");

        Samv7Mcan1Bitrate = this.Config<int>("SAMV7_MCAN1_BITRATE")
            .Prompt("MCAN1 bitrate")
            .Default(500000)
            .Help("MCAN1 bitrate in bits per second.  Required if SAMV7_MCAN1 is\ndefined.");

        Samv7Mcan1Propseg = this.Config<int>("SAMV7_MCAN1_PROPSEG")
            .Prompt("MCAN1 PropSeg")
            .Default(2)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("63"))
            .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

        Samv7Mcan1Phaseseg1 = this.Config<int>("SAMV7_MCAN1_PHASESEG1")
            .Prompt("MCAN1 PhaseSeg1")
            .Default(9)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("63"))
            .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

        Samv7Mcan1Phaseseg2 = this.Config<int>("SAMV7_MCAN1_PHASESEG2")
            .Prompt("MCAN1 PhaseSeg2")
            .Default(1)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("63"))
            .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

        Samv7Mcan1Fsjw = this.Config<int>("SAMV7_MCAN1_FSJW")
            .Prompt("MCAN1 synchronization jump width")
            .Default(2)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("5"))
            .Help("The duration of a synchronization jump is Tcan_clk x FSJW.");

        Samv7Mcan1Fbitrate = this.Config<int>("SAMV7_MCAN1_FBITRATE")
            .Prompt("MCAN1 fast bitrate")
            .Default(2000000)
            .Help("MCAN1 bitrate in bits per second.  Required if SAMV7_MCAN1 is\ndefined.");

        Samv7Mcan1Fpropseg = this.Config<int>("SAMV7_MCAN1_FPROPSEG")
            .Prompt("MCAN1 fast PropSeg")
            .Default(2)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("63"))
            .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

        Samv7Mcan1Fphaseseg1 = this.Config<int>("SAMV7_MCAN1_FPHASESEG1")
            .Prompt("MCAN1 fast PhaseSeg1")
            .Default(9)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("63"))
            .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

        Samv7Mcan1Fphaseseg2 = this.Config<int>("SAMV7_MCAN1_FPHASESEG2")
            .Prompt("MCAN1 fast PhaseSeg2")
            .Default(1)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("63"))
            .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

        Samv7Mcan1Ffsjw = this.Config<int>("SAMV7_MCAN1_FFSJW")
            .Prompt("MCAN1 fast synchronization jump width")
            .Default(2)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("5"))
            .Help("The duration of a synchronization jump is Tcan_clk x FSJW.");

        Samv7Mcan1Nstdfilters = this.Config<int>("SAMV7_MCAN1_NSTDFILTERS")
            .Prompt("MCAN1 number of standard filters")
            .Default(8)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("128"))
            .Help("Number of standard message ID filters.");

        if (Symbols.CanExtid.Value)
        {
            Samv7Mcan1Nextfilters = this.Config<int>("SAMV7_MCAN1_NEXTFILTERS")
                .Prompt("MCAN1 number of extended filters")
                .Default(8)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("64"))
                .Help("Number of extended message ID filters.");
        }

        SelectedMcan1RxFifo0ElementSize = this.Choice<Mcan1RxFifo0ElementSize>(choice =>
        {
            choice.Prompt("MCAN1 RX FIFO0 element size");
            choice.Default(Mcan1RxFifo0ElementSize.Value8bytes);

            choice.Option(Mcan1RxFifo0ElementSize.Value8bytes, "SAMV7_MCAN1_RXFIFO0_8BYTES", "8 bytes");

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1RxFifo0ElementSize.Value12bytes, "SAMV7_MCAN1_RXFIFO0_12BYTES", "12 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1RxFifo0ElementSize.Value16bytes, "SAMV7_MCAN1_RXFIFO0_16BYTES", "16 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1RxFifo0ElementSize.Value20bytes, "SAMV7_MCAN1_RXFIFO0_20BYTES", "20 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1RxFifo0ElementSize.Value24bytes, "SAMV7_MCAN1_RXFIFO0_24BYTES", "24 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1RxFifo0ElementSize.Value32bytes, "SAMV7_MCAN1_RXFIFO0_32BYTES", "32 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1RxFifo0ElementSize.Value48bytes, "SAMV7_MCAN1_RXFIFO0_48BYTES", "48 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1RxFifo0ElementSize.Value64bytes, "SAMV7_MCAN1_RXFIFO0_64BYTES", "64 bytes");
            }
        });

        Samv7Mcan1Rxfifo0Size = this.Config<int>("SAMV7_MCAN1_RXFIFO0_SIZE")
            .Prompt("MCAN1 RX FIFO0 size")
            .Default(8)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("64"))
            .Help("Number of receive FIFO 0 elements.  Zero disables FIFO 0.");

        SelectedMcan1RxFifo1ElementSize = this.Choice<Mcan1RxFifo1ElementSize>(choice =>
        {
            choice.Prompt("MCAN1 RX FIFO1 element size");
            choice.Default(Mcan1RxFifo1ElementSize.Value8bytes);

            choice.Option(Mcan1RxFifo1ElementSize.Value8bytes, "SAMV7_MCAN1_RXFIFO1_8BYTES", "8 bytes");

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1RxFifo1ElementSize.Value12bytes, "SAMV7_MCAN1_RXFIFO1_12BYTES", "12 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1RxFifo1ElementSize.Value16bytes, "SAMV7_MCAN1_RXFIFO1_16BYTES", "16 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1RxFifo1ElementSize.Value20bytes, "SAMV7_MCAN1_RXFIFO1_20BYTES", "20 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1RxFifo1ElementSize.Value24bytes, "SAMV7_MCAN1_RXFIFO1_24BYTES", "24 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1RxFifo1ElementSize.Value32bytes, "SAMV7_MCAN1_RXFIFO1_32BYTES", "32 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1RxFifo1ElementSize.Value48bytes, "SAMV7_MCAN1_RXFIFO1_48BYTES", "48 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1RxFifo1ElementSize.Value64bytes, "SAMV7_MCAN1_RXFIFO1_64BYTES", "64 bytes");
            }
        });

        Samv7Mcan1Rxfifo1Size = this.Config<int>("SAMV7_MCAN1_RXFIFO1_SIZE")
            .Prompt("MCAN1 RX FIFO1 size")
            .Default(4)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("64"))
            .Help("Number of receive FIFO 1 elements for MCAN1.  Zero disables FIFO 1.");

        SelectedMcan1RxBufferElementSize = this.Choice<Mcan1RxBufferElementSize>(choice =>
        {
            choice.Prompt("MCAN1 RX buffer element size");
            choice.Default(Mcan1RxBufferElementSize.Value8bytes);

            choice.Option(Mcan1RxBufferElementSize.Value8bytes, "SAMV7_MCAN1_RXBUFFER_8BYTES", "8 bytes");

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1RxBufferElementSize.Value12bytes, "SAMV7_MCAN1_RXBUFFER_12BYTES", "12 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1RxBufferElementSize.Value16bytes, "SAMV7_MCAN1_RXBUFFER_16BYTES", "16 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1RxBufferElementSize.Value20bytes, "SAMV7_MCAN1_RXBUFFER_20BYTES", "20 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1RxBufferElementSize.Value24bytes, "SAMV7_MCAN1_RXBUFFER_24BYTES", "24 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1RxBufferElementSize.Value32bytes, "SAMV7_MCAN1_RXBUFFER_32BYTES", "32 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1RxBufferElementSize.Value48bytes, "SAMV7_MCAN1_RXBUFFER_48BYTES", "48 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1RxBufferElementSize.Value64bytes, "SAMV7_MCAN1_RXBUFFER_64BYTES", "64 bytes");
            }
        });

        if (Symbols.Experimental.Value)
        {
            Samv7Mcan1DedicatedRxbufferSize = this.Config<int>("SAMV7_MCAN1_DEDICATED_RXBUFFER_SIZE")
                .Prompt("MCAN1 dedicated RX buffer size")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("64"))
                .Help("Number of dedicated RX buffer elements for MCAN1.\n\nNOTE: Dedicated RX buffers are not used in the current MCAN design.");
        }

        SelectedMcan1TxBufferElementSize = this.Choice<Mcan1TxBufferElementSize>(choice =>
        {
            choice.Prompt("MCAN1 TX buffer element size");
            choice.Default(Mcan1TxBufferElementSize.Value8bytes);

            choice.Option(Mcan1TxBufferElementSize.Value8bytes, "SAMV7_MCAN1_TXBUFFER_8BYTES", "8 bytes");

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1TxBufferElementSize.Value12bytes, "SAMV7_MCAN1_TXBUFFER_12BYTES", "12 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1TxBufferElementSize.Value16bytes, "SAMV7_MCAN1_TXBUFFER_16BYTES", "16 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1TxBufferElementSize.Value20bytes, "SAMV7_MCAN1_TXBUFFER_20BYTES", "20 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1TxBufferElementSize.Value24bytes, "SAMV7_MCAN1_TXBUFFER_24BYTES", "24 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1TxBufferElementSize.Value32bytes, "SAMV7_MCAN1_TXBUFFER_32BYTES", "32 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1TxBufferElementSize.Value48bytes, "SAMV7_MCAN1_TXBUFFER_48BYTES", "48 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd) || SelectedMcan1Mode.Is(Mcan1Mode.FdBsw))
            {
                choice.Option(Mcan1TxBufferElementSize.Value64bytes, "SAMV7_MCAN1_TXBUFFER_64BYTES", "64 bytes");
            }
        });

        if (Symbols.Experimental.Value)
        {
            Samv7Mcan1TxeventfifoSize = this.Config<int>("SAMV7_MCAN1_TXEVENTFIFO_SIZE")
                .Prompt("MCAN1 TX event FIFO size")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("32"))
                .Help("Number of TX event FIFO elements for MCAN1.  Zero disables TX event FIFO.");
        }

        if (Symbols.Experimental.Value)
        {
            Samv7Mcan1DedicatedTxbufferSize = this.Config<int>("SAMV7_MCAN1_DEDICATED_TXBUFFER_SIZE")
                .Prompt("MCAN1 dedicated TX buffer size")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("32"))
                .Help("Number of dedicated TX buffer elements for MCAN1.\n\nNOTE: Dedicated TX buffers are not used in the current MCAN design.");
        }

        Samv7Mcan1TxfifoqSize = this.Config<int>("SAMV7_MCAN1_TXFIFOQ_SIZE")
            .Prompt("MCAN1 TX FIFO queue")
            .Default(4)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("32"))
            .Help("Number of dedicated TX buffer elements for MCAN1.");
    }
}
