using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Sam34;

internal sealed class Sam34Menu : Menu
{
    public enum At91sam34ChipSelection { Atsam3u4e, Atsam3u4c, Atsam3u2e, Atsam3u2c, Atsam3u1e, Atsam3u1c, Atsam3x8e, Atsam3x8c, Atsam3x4e, Atsam3x4c, Atsam3a8c, Atsam3a4c, Atsam4cmp16b, Atsam4lc2c, Atsam4lc2b, Atsam4lc2a, Atsam4lc4c, Atsam4lc4b, Atsam4lc4a, Atsam4ls2c, Atsam4ls2b, Atsam4ls2a, Atsam4ls4c, Atsam4ls4b, Atsam4ls4a, Atsam4sd32c, Atsam4sd32b, Atsam4sd16c, Atsam4sd16b, Atsam4sa16c, Atsam4sa16b, Atsam4s16c, Atsam4s16b, Atsam4s8c, Atsam4s8b, Atsam4s4c, Atsam4e16e, Atsam4e16c, Atsam4e8e, Atsam4e8c }
    public Choice<At91sam34ChipSelection> SelectedAt91sam34ChipSelection { get; private set; } = null!;
    public Config<bool> ArchChipSam3u { get; private set; } = null!;
    public Config<bool> ArchChipSam3x { get; private set; } = null!;
    public Config<bool> ArchChipSam3a { get; private set; } = null!;
    public Config<bool> ArchChipSam4cm { get; private set; } = null!;
    public Config<bool> ArchChipSam4l { get; private set; } = null!;
    public Config<bool> ArchChipSam4e { get; private set; } = null!;
    public Config<bool> ArchChipSam4s { get; private set; } = null!;
    public Sam34At91sam34PeripheralSupportMenu At91sam34PeripheralSupport { get; private set; } = null!;
    public Sam34At91sam34ClockConfigurationMenu At91sam34ClockConfiguration { get; private set; } = null!;
    public Sam34At91sam34ExternalMemoryConfigurationMenu At91sam34ExternalMemoryConfiguration { get; private set; } = null!;
    public Sam34At91sam34GpioInterruptConfigurationMenu At91sam34GpioInterruptConfiguration { get; private set; } = null!;
    public Sam34At91sam34TimerCounterConfigurationMenu At91sam34TimerCounterConfiguration { get; private set; } = null!;
    public Sam34At91sam34SpiDeviceDriverOptionsMenu At91sam34SpiDeviceDriverOptions { get; private set; } = null!;
    public Sam34At91sam34TwiMasterDeviceDriverOptionsMenu At91sam34TwiMasterDeviceDriverOptions { get; private set; } = null!;
    public Sam34At91sam34EmacDeviceDriverOptionsMenu At91sam34EmacDeviceDriverOptions { get; private set; } = null!;
    public Sam34At91sam34HsmciDeviceDriverOptionsMenu At91sam34HsmciDeviceDriverOptions { get; private set; } = null!;
    public Sam34At91sam34UsbFullSpeedDeviceControllerDriverDcdOptionsMenu At91sam34UsbFullSpeedDeviceControllerDriverDcdOptions { get; private set; } = null!;
    public Config<bool> Sam34Tc { get; private set; } = null!;
    public Sam34At91sam34TimerCounterOptionsMenu At91sam34TimerCounterOptions { get; private set; } = null!;
    public Sam34At91sam34WatchdogConfigurationMenu At91sam34WatchdogConfiguration { get; private set; } = null!;

    internal Sam34Menu()
    {
        this.Comment("AT91SAM3/4 Configuration Options");

        if (Symbols.ArchChipSam34.Value)
        {
            SelectedAt91sam34ChipSelection = this.Choice<At91sam34ChipSelection>(choice =>
            {
                choice.Prompt("AT91SAM3/4 Chip Selection");
                choice.Default(At91sam34ChipSelection.Atsam3u4e);

                choice.Option(At91sam34ChipSelection.Atsam3u4e, "ARCH_CHIP_ATSAM3U4E", "ATSAM3U4E");
                if (choice.Is(At91sam34ChipSelection.Atsam3u4e))
                {
                    Symbols.ArchCortexm3.Value = true;
                    Symbols.ArchChipSam3u.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam3u4c, "ARCH_CHIP_ATSAM3U4C", "ATSAM3U4C");
                if (choice.Is(At91sam34ChipSelection.Atsam3u4c))
                {
                    Symbols.ArchCortexm3.Value = true;
                    Symbols.ArchChipSam3u.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam3u2e, "ARCH_CHIP_ATSAM3U2E", "ATSAM3U2E");
                if (choice.Is(At91sam34ChipSelection.Atsam3u2e))
                {
                    Symbols.ArchCortexm3.Value = true;
                    Symbols.ArchChipSam3u.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam3u2c, "ARCH_CHIP_ATSAM3U2C", "ATSAM3U2C");
                if (choice.Is(At91sam34ChipSelection.Atsam3u2c))
                {
                    Symbols.ArchCortexm3.Value = true;
                    Symbols.ArchChipSam3u.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam3u1e, "ARCH_CHIP_ATSAM3U1E", "ATSAM3U1E");
                if (choice.Is(At91sam34ChipSelection.Atsam3u1e))
                {
                    Symbols.ArchCortexm3.Value = true;
                    Symbols.ArchChipSam3u.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam3u1c, "ARCH_CHIP_ATSAM3U1C", "ATSAM3U1C");
                if (choice.Is(At91sam34ChipSelection.Atsam3u1c))
                {
                    Symbols.ArchCortexm3.Value = true;
                    Symbols.ArchChipSam3u.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam3x8e, "ARCH_CHIP_ATSAM3X8E", "ATSAM3X8E");
                if (choice.Is(At91sam34ChipSelection.Atsam3x8e))
                {
                    Symbols.ArchCortexm3.Value = true;
                    Symbols.ArchChipSam3x.Value = true;
                    Symbols.Sam34HaveExtnor.Value = true;
                    Symbols.Sam34HaveExtnand.Value = true;
                    Symbols.Sam34HaveExtsram0.Value = true;
                    Symbols.Sam34HaveExtsram1.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam3x8c, "ARCH_CHIP_ATSAM3X8C", "ATSAM3X8C");
                if (choice.Is(At91sam34ChipSelection.Atsam3x8c))
                {
                    Symbols.ArchCortexm3.Value = true;
                    Symbols.ArchChipSam3x.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam3x4e, "ARCH_CHIP_ATSAM3X4E", "ATSAM3X4E");
                if (choice.Is(At91sam34ChipSelection.Atsam3x4e))
                {
                    Symbols.ArchCortexm3.Value = true;
                    Symbols.ArchChipSam3x.Value = true;
                    Symbols.Sam34HaveExtnor.Value = true;
                    Symbols.Sam34HaveExtnand.Value = true;
                    Symbols.Sam34HaveExtsram0.Value = true;
                    Symbols.Sam34HaveExtsram1.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam3x4c, "ARCH_CHIP_ATSAM3X4C", "ATSAM3X4C");
                if (choice.Is(At91sam34ChipSelection.Atsam3x4c))
                {
                    Symbols.ArchCortexm3.Value = true;
                    Symbols.ArchChipSam3x.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam3a8c, "ARCH_CHIP_ATSAM3A8C", "ATSAM3A8C");
                if (choice.Is(At91sam34ChipSelection.Atsam3a8c))
                {
                    Symbols.ArchCortexm3.Value = true;
                    Symbols.ArchChipSam3a.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam3a4c, "ARCH_CHIP_ATSAM3A4C", "ATSAM3A4C");
                if (choice.Is(At91sam34ChipSelection.Atsam3a4c))
                {
                    Symbols.ArchCortexm3.Value = true;
                    Symbols.ArchChipSam3a.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4cmp16b, "ARCH_CHIP_ATSAM4CMP16B", "ATSAM4CMP16B");
                if (choice.Is(At91sam34ChipSelection.Atsam4cmp16b))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4cm.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4lc2c, "ARCH_CHIP_ATSAM4LC2C", "ATSAM4LC2C");
                if (choice.Is(At91sam34ChipSelection.Atsam4lc2c))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4l.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4lc2b, "ARCH_CHIP_ATSAM4LC2B", "ATSAM4LC2B");
                if (choice.Is(At91sam34ChipSelection.Atsam4lc2b))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4l.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4lc2a, "ARCH_CHIP_ATSAM4LC2A", "ATSAM4LC2A");
                if (choice.Is(At91sam34ChipSelection.Atsam4lc2a))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4l.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4lc4c, "ARCH_CHIP_ATSAM4LC4C", "ATSAM4LC4C");
                if (choice.Is(At91sam34ChipSelection.Atsam4lc4c))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4l.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4lc4b, "ARCH_CHIP_ATSAM4LC4B", "ATSAM4LC4B");
                if (choice.Is(At91sam34ChipSelection.Atsam4lc4b))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4l.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4lc4a, "ARCH_CHIP_ATSAM4LC4A", "ATSAM4LC4A");
                if (choice.Is(At91sam34ChipSelection.Atsam4lc4a))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4l.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4ls2c, "ARCH_CHIP_ATSAM4LS2C", "ATSAM4LS2C");
                if (choice.Is(At91sam34ChipSelection.Atsam4ls2c))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4l.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4ls2b, "ARCH_CHIP_ATSAM4LS2B", "ATSAM4LS2B");
                if (choice.Is(At91sam34ChipSelection.Atsam4ls2b))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4l.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4ls2a, "ARCH_CHIP_ATSAM4LS2A", "ATSAM4LS2A");
                if (choice.Is(At91sam34ChipSelection.Atsam4ls2a))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4l.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4ls4c, "ARCH_CHIP_ATSAM4LS4C", "ATSAM4LS4C");
                if (choice.Is(At91sam34ChipSelection.Atsam4ls4c))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4l.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4ls4b, "ARCH_CHIP_ATSAM4LS4B", "ATSAM4LS4B");
                if (choice.Is(At91sam34ChipSelection.Atsam4ls4b))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4l.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4ls4a, "ARCH_CHIP_ATSAM4LS4A", "ATSAM4LS4A");
                if (choice.Is(At91sam34ChipSelection.Atsam4ls4a))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4l.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4sd32c, "ARCH_CHIP_ATSAM4SD32C", "ATSAM4SD32C");
                if (choice.Is(At91sam34ChipSelection.Atsam4sd32c))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4s.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4sd32b, "ARCH_CHIP_ATSAM4SD32B", "ATSAM4SD32B");
                if (choice.Is(At91sam34ChipSelection.Atsam4sd32b))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4s.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4sd16c, "ARCH_CHIP_ATSAM4SD16C", "ATSAM4SD16C");
                if (choice.Is(At91sam34ChipSelection.Atsam4sd16c))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4s.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4sd16b, "ARCH_CHIP_ATSAM4SD16B", "ATSAM4SD16B");
                if (choice.Is(At91sam34ChipSelection.Atsam4sd16b))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4s.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4sa16c, "ARCH_CHIP_ATSAM4SA16C", "ATSAM4SA16C");
                if (choice.Is(At91sam34ChipSelection.Atsam4sa16c))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4s.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4sa16b, "ARCH_CHIP_ATSAM4SA16B", "ATSAM4SA16B");
                if (choice.Is(At91sam34ChipSelection.Atsam4sa16b))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4s.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4s16c, "ARCH_CHIP_ATSAM4S16C", "ATSAM4S16C");
                if (choice.Is(At91sam34ChipSelection.Atsam4s16c))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4s.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4s16b, "ARCH_CHIP_ATSAM4S16B", "ATSAM4S16B");
                if (choice.Is(At91sam34ChipSelection.Atsam4s16b))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4s.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4s8c, "ARCH_CHIP_ATSAM4S8C", "ATSAM4S8C");
                if (choice.Is(At91sam34ChipSelection.Atsam4s8c))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4s.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4s8b, "ARCH_CHIP_ATSAM4S8B", "ATSAM4S8B");
                if (choice.Is(At91sam34ChipSelection.Atsam4s8b))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4s.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4s4c, "ARCH_CHIP_ATSAM4S4C", "ATSAM4S4C");
                if (choice.Is(At91sam34ChipSelection.Atsam4s4c))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4s.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4e16e, "ARCH_CHIP_ATSAM4E16E", "ATSAM4E16E");
                if (choice.Is(At91sam34ChipSelection.Atsam4e16e))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4e.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4e16c, "ARCH_CHIP_ATSAM4E16C", "ATSAM4E16C");
                if (choice.Is(At91sam34ChipSelection.Atsam4e16c))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4e.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4e8e, "ARCH_CHIP_ATSAM4E8E", "ATSAM4E8E");
                if (choice.Is(At91sam34ChipSelection.Atsam4e8e))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4e.Value = true;
                }

                choice.Option(At91sam34ChipSelection.Atsam4e8c, "ARCH_CHIP_ATSAM4E8C", "ATSAM4E8C");
                if (choice.Is(At91sam34ChipSelection.Atsam4e8c))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchChipSam4e.Value = true;
                }
            });
        }

        ArchChipSam3u = this.Config<bool>("ARCH_CHIP_SAM3U")
            .Default(false);
        if (Symbols.ArchChipSam3u.Value)
        {
            Symbols.Sam34HaveExtnor.Value = true;
            Symbols.Sam34HaveExtnand.Value = true;
            Symbols.Sam34HaveExtsram0.Value = true;
            Symbols.Sam34HaveExtsram1.Value = true;
        }

        ArchChipSam3x = this.Config<bool>("ARCH_CHIP_SAM3X")
            .Default(false);
        if (Symbols.ArchChipSam3x.Value)
        {
            Symbols.Sam34HaveGpiodIrq.Value = true;
            Symbols.Sam34HaveGpioeIrq.Value = true;
            Symbols.Sam34HaveGpiofIrq.Value = true;
        }

        ArchChipSam3a = this.Config<bool>("ARCH_CHIP_SAM3A")
            .Default(false);
        if (Symbols.ArchChipSam3a.Value)
        {
            Symbols.Sam34HaveGpiodIrq.Value = true;
            Symbols.Sam34HaveGpioeIrq.Value = true;
            Symbols.Sam34HaveGpiofIrq.Value = true;
        }

        ArchChipSam4cm = this.Config<bool>("ARCH_CHIP_SAM4CM")
            .Default(false);
        if (Symbols.ArchChipSam4cm.Value)
        {
            Symbols.ArchHaveMulticpu.Value = true;
            Symbols.ArchHaveTickless.Value = true;
            Symbols.ArchHaveCustomVectors.Value = true;
        }

        ArchChipSam4l = this.Config<bool>("ARCH_CHIP_SAM4L")
            .Default(false);
        if (Symbols.ArchChipSam4l.Value)
        {
            Symbols.ArchHaveRamfuncs.Value = true;
        }

        ArchChipSam4e = this.Config<bool>("ARCH_CHIP_SAM4E")
            .Default(false);
        if (Symbols.ArchChipSam4e.Value)
        {
            Symbols.Sam34HaveExtnor.Value = true;
            Symbols.Sam34HaveExtnand.Value = true;
            Symbols.Sam34HaveExtsram0.Value = true;
            Symbols.Sam34HaveExtsram1.Value = true;
            Symbols.Sam34HaveGpiodIrq.Value = true;
            Symbols.Sam34HaveGpioeIrq.Value = true;
            Symbols.Sam34HaveGpiofIrq.Value = true;
        }

        ArchChipSam4s = this.Config<bool>("ARCH_CHIP_SAM4S")
            .Default(false);
        if (Symbols.ArchChipSam4s.Value)
        {
            Symbols.Sam34HaveExtnor.Value = true;
            Symbols.Sam34HaveExtnand.Value = true;
            Symbols.Sam34HaveExtsram0.Value = true;
            Symbols.Sam34HaveExtsram1.Value = true;
        }

        At91sam34PeripheralSupport = this.Add(new Sam34At91sam34PeripheralSupportMenu());

        if (ArchChipSam4l.Value)
        {
            At91sam34ClockConfiguration = this.Add(new Sam34At91sam34ClockConfigurationMenu());
        }

        At91sam34ExternalMemoryConfiguration = this.Add(new Sam34At91sam34ExternalMemoryConfigurationMenu());

        At91sam34GpioInterruptConfiguration = this.Add(new Sam34At91sam34GpioInterruptConfigurationMenu());

        if (Symbols.Sam34Tc.Value && ArchChipSam4cm.Value)
        {
            At91sam34TimerCounterConfiguration = this.Add(new Sam34At91sam34TimerCounterConfigurationMenu());
        }

        if (Symbols.Sam34Spi0.Value || Symbols.Sam34Spi1.Value)
        {
            At91sam34SpiDeviceDriverOptions = this.Add(new Sam34At91sam34SpiDeviceDriverOptionsMenu());
        }

        if (Symbols.Sam34Twim.Value)
        {
            At91sam34TwiMasterDeviceDriverOptions = this.Add(new Sam34At91sam34TwiMasterDeviceDriverOptionsMenu());
        }

        if (Symbols.Sam34Emac.Value)
        {
            At91sam34EmacDeviceDriverOptions = this.Add(new Sam34At91sam34EmacDeviceDriverOptionsMenu());
        }

        if (Symbols.Sam34Hsmci.Value)
        {
            At91sam34HsmciDeviceDriverOptions = this.Add(new Sam34At91sam34HsmciDeviceDriverOptionsMenu());
        }

        if (Symbols.Sam34Udp.Value)
        {
            At91sam34UsbFullSpeedDeviceControllerDriverDcdOptions = this.Add(new Sam34At91sam34UsbFullSpeedDeviceControllerDriverDcdOptionsMenu());
        }

        Sam34Tc = this.Config<bool>("SAM34_TC")
            .Default(false);
        if (Symbols.Sam34Tc.Value)
        {
            Symbols.ArchHaveExtclk.Value = true;
        }

        if (Sam34Tc.Value)
        {
            At91sam34TimerCounterOptions = this.Add(new Sam34At91sam34TimerCounterOptionsMenu());
        }

        if (Symbols.Sam34Wdt.Value)
        {
            At91sam34WatchdogConfiguration = this.Add(new Sam34At91sam34WatchdogConfigurationMenu());
        }
    }
}

internal sealed class Sam34At91sam34PeripheralSupportMenu : Menu
{
    public Config<bool> Sam34Abdacb { get; private set; } = null!;
    public Config<bool> Sam34Acc { get; private set; } = null!;
    public Config<bool> Sam34Adc { get; private set; } = null!;
    public Config<bool> Sam34Adc12b { get; private set; } = null!;
    public Config<bool> Sam34Aes { get; private set; } = null!;
    public Config<bool> Sam34Aesa { get; private set; } = null!;
    public Config<bool> Sam34Afec0 { get; private set; } = null!;
    public Config<bool> Sam34Afec1 { get; private set; } = null!;
    public Config<bool> Sam34Apba { get; private set; } = null!;
    public Config<bool> Sam34Ast { get; private set; } = null!;
    public Config<bool> Sam34Can0 { get; private set; } = null!;
    public Config<bool> Sam34Can1 { get; private set; } = null!;
    public Config<bool> Sam34Catb { get; private set; } = null!;
    public Config<bool> Sam34Chipid { get; private set; } = null!;
    public Config<bool> Sam34Cmcc { get; private set; } = null!;
    public Config<bool> Sam34Crccu { get; private set; } = null!;
    public Config<bool> Sam34Dacc { get; private set; } = null!;
    public Config<bool> Sam34Eic { get; private set; } = null!;
    public Config<bool> Sam34Dmac { get; private set; } = null!;
    public Config<bool> Sam34Dmac0 { get; private set; } = null!;
    public Config<bool> Sam34Dmac1 { get; private set; } = null!;
    public Config<bool> Sam34Emac { get; private set; } = null!;
    public Config<bool> Sam34Freqm { get; private set; } = null!;
    public Config<bool> Sam34Gloc { get; private set; } = null!;
    public Config<bool> Sam34Hmatrix { get; private set; } = null!;
    public Config<bool> Sam34Hramc1 { get; private set; } = null!;
    public Config<bool> Sam34Hsmci { get; private set; } = null!;
    public Config<bool> Sam34Iisc { get; private set; } = null!;
    public Config<bool> Sam34Slcdc { get; private set; } = null!;
    public Config<bool> Sam34Lcdca { get; private set; } = null!;
    public Config<bool> Sam34Nand { get; private set; } = null!;
    public Config<bool> Sam34Ocd { get; private set; } = null!;
    public Config<bool> Sam34Parc { get; private set; } = null!;
    public Config<bool> Sam34Pdca { get; private set; } = null!;
    public Config<bool> Sam34Pevc { get; private set; } = null!;
    public Config<bool> SamPicocache { get; private set; } = null!;
    public Config<bool> Sam34Picouart { get; private set; } = null!;
    public Config<bool> Sam34Pwm { get; private set; } = null!;
    public Config<bool> Sam34Rtc { get; private set; } = null!;
    public Config<bool> Sam34Rtt { get; private set; } = null!;
    public Config<bool> Sam34Sdramc { get; private set; } = null!;
    public Config<bool> Sam34Smc { get; private set; } = null!;
    public Config<bool> Sam34Spi0 { get; private set; } = null!;
    public Config<bool> Sam34Spi1 { get; private set; } = null!;
    public Config<bool> Sam34Ssc { get; private set; } = null!;
    public Config<bool> Sam34Tc0 { get; private set; } = null!;
    public Config<bool> Sam34Tc1 { get; private set; } = null!;
    public Config<bool> Sam34Tc2 { get; private set; } = null!;
    public Config<bool> Sam34Tc3 { get; private set; } = null!;
    public Config<bool> Sam34Tc4 { get; private set; } = null!;
    public Config<bool> Sam34Tc5 { get; private set; } = null!;
    public Config<bool> Sam34Tc6 { get; private set; } = null!;
    public Config<bool> Sam34Tc7 { get; private set; } = null!;
    public Config<bool> Sam34Tc8 { get; private set; } = null!;
    public Config<bool> Sam34Trng { get; private set; } = null!;
    public Config<bool> Sam34Twi { get; private set; } = null!;
    public Config<bool> Sam34Twim { get; private set; } = null!;
    public Config<bool> Sam34Twis { get; private set; } = null!;
    public Config<bool> Sam34Twim0 { get; private set; } = null!;
    public Config<bool> Sam34Twis0 { get; private set; } = null!;
    public Config<bool> Sam34Twim1 { get; private set; } = null!;
    public Config<bool> Sam34Twis1 { get; private set; } = null!;
    public Config<bool> Sam34Twim2 { get; private set; } = null!;
    public Config<bool> Sam34Twim3 { get; private set; } = null!;
    public Config<bool> Sam34Uart0 { get; private set; } = null!;
    public Config<bool> Sam34Uart1 { get; private set; } = null!;
    public Config<bool> Sam34Uart1Optical { get; private set; } = null!;
    public Config<bool> Sam34Udp { get; private set; } = null!;
    public Config<bool> Sam34Udphs { get; private set; } = null!;
    public Config<bool> Sam34Uotghs { get; private set; } = null!;
    public Config<bool> Sam34Usbc { get; private set; } = null!;
    public Config<bool> Sam34Usart0 { get; private set; } = null!;
    public Config<bool> Sam34Usart1 { get; private set; } = null!;
    public Config<bool> Sam34Usart2 { get; private set; } = null!;
    public Config<bool> Sam34Usart3 { get; private set; } = null!;
    public Config<bool> Sam34Wdt { get; private set; } = null!;

    internal Sam34At91sam34PeripheralSupportMenu() : base("AT91SAM3/4 Peripheral Support")
    {
        if (Symbols.ArchChipSam4l.Value)
        {
            Sam34Abdacb = this.Config<bool>("SAM34_ABDACB")
                .Prompt("Audio Bitstream DAC (ABDAC)")
                .Default(false);
        }

        if (Symbols.ArchChipSam4l.Value || Symbols.ArchChipSam4s.Value || Symbols.ArchChipSam4e.Value)
        {
            Sam34Acc = this.Config<bool>("SAM34_ACC")
                .Prompt("Analog Comparator (ACC/ACMP)")
                .Default(false);
        }

        if (Symbols.ArchChipSam3u.Value)
        {
            Sam34Adc = this.Config<bool>("SAM34_ADC")
                .Prompt("10-bit ADC Controller (ADC)")
                .Default(false);
        }

        if (!Symbols.ArchChipSam4e.Value)
        {
            Sam34Adc12b = this.Config<bool>("SAM34_ADC12B")
                .Prompt("12-bit ADC Controller (ADC12)")
                .Default(false);
        }

        if (Symbols.ArchChipSam4cm.Value || Symbols.ArchChipSam4e.Value)
        {
            Sam34Aes = this.Config<bool>("SAM34_AES")
                .Prompt("Advanced Encryption Standard (AES)")
                .Default(false);
        }

        if (Symbols.ArchChipSam4l.Value)
        {
            Sam34Aesa = this.Config<bool>("SAM34_AESA")
                .Prompt("Advanced Encryption Standard (AESA)")
                .Default(false);
        }

        if (Symbols.ArchChipSam4e.Value)
        {
            Sam34Afec0 = this.Config<bool>("SAM34_AFEC0")
                .Prompt("Analog Front End 0 (AFEC0)")
                .Default(false);
        }

        if (Symbols.ArchChipSam4e.Value)
        {
            Sam34Afec1 = this.Config<bool>("SAM34_AFEC1")
                .Prompt("Analog Front End 1 (AFEC1)")
                .Default(false);
        }

        if (Symbols.ArchChipSam4l.Value)
        {
            Sam34Apba = this.Config<bool>("SAM34_APBA")
                .Prompt("APBA bridge (APBA)")
                .Default(false);
        }

        if (Symbols.ArchChipSam4l.Value)
        {
            Sam34Ast = this.Config<bool>("SAM34_AST")
                .Prompt("Asynchronous Timer (AST)")
                .Default(false);
        }

        if (Symbols.ArchChipSam3x.Value || Symbols.ArchChipSam3a.Value || Symbols.ArchChipSam4e.Value)
        {
            Sam34Can0 = this.Config<bool>("SAM34_CAN0")
                .Prompt("CAN0")
                .Default(false);
        }

        if (Symbols.ArchChipSam3x.Value || Symbols.ArchChipSam3a.Value || Symbols.ArchChipSam4e.Value)
        {
            Sam34Can1 = this.Config<bool>("SAM34_CAN1")
                .Prompt("CAN1")
                .Default(false);
        }

        if (Symbols.ArchChipSam4l.Value)
        {
            Sam34Catb = this.Config<bool>("SAM34_CATB")
                .Prompt("Capacitive Touch Module B (CATB)")
                .Default(false);
        }

        if (Symbols.ArchChipSam4l.Value || Symbols.ArchChipSam4e.Value)
        {
            Sam34Chipid = this.Config<bool>("SAM34_CHIPID")
                .Prompt("Chip ID")
                .Default(false);
        }

        if (Symbols.ArchChipSam4e.Value)
        {
            Sam34Cmcc = this.Config<bool>("SAM34_CMCC")
                .Prompt("Cortex M Cache Controller (CMCC)")
                .Default(false);
        }

        if (Symbols.ArchChipSam4l.Value || Symbols.ArchChipSam4s.Value)
        {
            Sam34Crccu = this.Config<bool>("SAM34_CRCCU")
                .Prompt("CRC Calculation Unit (CRCCU)")
                .Default(false);
        }

        if (Symbols.ArchChipSam3x.Value || Symbols.ArchChipSam3a.Value || Symbols.ArchChipSam4l.Value || Symbols.ArchChipSam4s.Value || Symbols.ArchChipSam4e.Value)
        {
            Sam34Dacc = this.Config<bool>("SAM34_DACC")
                .Prompt("Digital To Analog Converter (DACC)")
                .Default(false);
        }

        if (Symbols.ArchChipSam4l.Value || Symbols.ArchChipSam4e.Value)
        {
            Sam34Eic = this.Config<bool>("SAM34_EIC")
                .Prompt("External Interrupt Controller (EIC)")
                .Default(false);
        }

        Sam34Dmac = this.Config<bool>("SAM34_DMAC")
            .Default(false);

        if (Symbols.ArchChipSam3u.Value || Symbols.ArchChipSam3x.Value || Symbols.ArchChipSam3a.Value || Symbols.ArchChipSam4e.Value)
        {
            Sam34Dmac0 = this.Config<bool>("SAM34_DMAC0")
                .Prompt("DMA controller (DMAC0)")
                .Default(false);
            if (Symbols.Sam34Dmac0.Value)
            {
                Symbols.ArchDma.Value = true;
                Symbols.Sam34Dmac.Value = true;
            }
        }

        Sam34Dmac1 = this.Config<bool>("SAM34_DMAC1")
            .Default(false);
        if (Symbols.Sam34Dmac1.Value)
        {
            Symbols.Sam34Dmac.Value = true;
        }

        if (Symbols.ArchChipSam3x.Value || Symbols.ArchChipSam3a.Value || Symbols.ArchChipSam4e.Value)
        {
            Sam34Emac = this.Config<bool>("SAM34_EMAC")
                .Prompt("Ethernet MAC (EMAC)")
                .Default(false);
            if (Symbols.Sam34Emac.Value)
            {
                Symbols.Netdevices.Value = true;
                Symbols.ArchHavePhy.Value = true;
            }
        }

        if (Symbols.ArchChipSam4l.Value)
        {
            Sam34Freqm = this.Config<bool>("SAM34_FREQM")
                .Prompt("Frequency Meter (FREQM)")
                .Default(false);
        }

        if (Symbols.ArchChipSam4l.Value)
        {
            Sam34Gloc = this.Config<bool>("SAM34_GLOC")
                .Prompt("GLOC")
                .Default(false);
        }

        if (Symbols.ArchChipSam4l.Value)
        {
            Sam34Hmatrix = this.Config<bool>("SAM34_HMATRIX")
                .Prompt("HMATRIX")
                .Default(false);
        }

        if (Symbols.ArchChipSam4l.Value)
        {
            Sam34Hramc1 = this.Config<bool>("SAM34_HRAMC1")
                .Prompt("HRAMC1 (picoCache RAM)")
                .Default(false);
        }

        if (Symbols.ArchChipSam3u.Value || Symbols.ArchChipSam3x.Value || Symbols.ArchChipSam3a.Value || Symbols.ArchChipSam4s.Value || Symbols.ArchChipSam4e.Value)
        {
            Sam34Hsmci = this.Config<bool>("SAM34_HSMCI")
                .Prompt("High Speed Multimedia Card Interface (HSMCI)")
                .Default(false);
            if (Symbols.Sam34Hsmci.Value)
            {
                Symbols.ArchHaveSdio.Value = true;
                Symbols.Mmcsd.Value = true;
            }
        }

        if (Symbols.ArchChipSam4l.Value)
        {
            Sam34Iisc = this.Config<bool>("SAM34_IISC")
                .Prompt("Inter-IC Sound (I2S) Controller")
                .Default(false);
        }

        if (Symbols.ArchChipSam4cm.Value)
        {
            Sam34Slcdc = this.Config<bool>("SAM34_SLCDC")
                .Prompt("Segment LCD Controller (SLCDC)")
                .Default(false);
        }

        if (Symbols.ArchChipSam4l.Value)
        {
            Sam34Lcdca = this.Config<bool>("SAM34_LCDCA")
                .Prompt("LCD Controller A (LCDCA)")
                .Default(false);
        }

        if (Symbols.ArchChipSam3u.Value || Symbols.ArchChipSam4e.Value)
        {
            Sam34Nand = this.Config<bool>("SAM34_NAND")
                .Prompt("NAND support")
                .Default(false);
        }

        if (Symbols.ArchChipSam4l.Value)
        {
            Sam34Ocd = this.Config<bool>("SAM34_OCD")
                .Prompt("On-chip DEBUG (OCD)")
                .Default(static () => Symbols.DebugSymbols.Value);
        }

        if (Symbols.ArchChipSam4l.Value)
        {
            Sam34Parc = this.Config<bool>("SAM34_PARC")
                .Prompt("Parallel Capture (PARC)")
                .Default(false);
        }

        if (Symbols.ArchChipSam4l.Value || Symbols.ArchChipSam4s.Value || Symbols.ArchChipSam4e.Value)
        {
            Sam34Pdca = this.Config<bool>("SAM34_PDCA")
                .Prompt("Peripheral DMA controller (PDC)")
                .Default(false);
            if (Symbols.Sam34Pdca.Value)
            {
                Symbols.ArchDma.Value = true;
            }
        }

        if (Symbols.ArchChipSam4l.Value)
        {
            Sam34Pevc = this.Config<bool>("SAM34_PEVC")
                .Prompt("Peripheral Event Controller")
                .Default(false);
        }

        if (Symbols.ArchChipSam4l.Value)
        {
            SamPicocache = this.Config<bool>("SAM_PICOCACHE")
                .Prompt("PicoCACHE")
                .Default(true);
        }

        if (Symbols.ArchChipSam4l.Value)
        {
            Sam34Picouart = this.Config<bool>("SAM34_PICOUART")
                .Prompt("PicoUART")
                .Default(false);
            if (Symbols.Sam34Picouart.Value)
            {
                Symbols.UartSerialdriver.Value = true;
            }
        }

        if (Symbols.ArchChipSam3u.Value || Symbols.ArchChipSam3x.Value || Symbols.ArchChipSam3a.Value || Symbols.ArchChipSam4s.Value || Symbols.ArchChipSam4e.Value)
        {
            Sam34Pwm = this.Config<bool>("SAM34_PWM")
                .Prompt("Pulse Width Modulation (PWM) Controller")
                .Default(false);
        }

        if (Symbols.ArchChipSam3u.Value || Symbols.ArchChipSam3x.Value || Symbols.ArchChipSam3a.Value || Symbols.ArchChipSam4s.Value || Symbols.ArchChipSam4e.Value)
        {
            Sam34Rtc = this.Config<bool>("SAM34_RTC")
                .Prompt("Real Time Clock (RTC)")
                .Default(false);
        }

        if (Symbols.ArchChipSam3u.Value || Symbols.ArchChipSam3x.Value || Symbols.ArchChipSam3a.Value || Symbols.ArchChipSam4s.Value || Symbols.ArchChipSam4e.Value)
        {
            Sam34Rtt = this.Config<bool>("SAM34_RTT")
                .Prompt("Real Time Timer (RTT)")
                .Default(false);
        }

        if (Symbols.ArchChipSam3x.Value || Symbols.ArchChipSam3a.Value)
        {
            Sam34Sdramc = this.Config<bool>("SAM34_SDRAMC")
                .Prompt("SDRAM Controller (SDRAMC)")
                .Default(false);
        }

        if (Symbols.ArchChipSam3u.Value || Symbols.ArchChipSam3x.Value || Symbols.ArchChipSam3a.Value || Symbols.ArchChipSam4s.Value || Symbols.ArchChipSam4e.Value)
        {
            Sam34Smc = this.Config<bool>("SAM34_SMC")
                .Prompt("Static Memory Controller (SMC)")
                .Default(false);
        }

        Sam34Spi0 = this.Config<bool>("SAM34_SPI0")
            .Prompt("Serial Peripheral Interface 0 (SPI0)")
            .Default(false);
        if (Symbols.Sam34Spi0.Value)
        {
            Symbols.Spi.Value = true;
        }

        if (Symbols.ArchChipSam3x.Value || Symbols.ArchChipSam3a.Value)
        {
            Sam34Spi1 = this.Config<bool>("SAM34_SPI1")
                .Prompt("Serial Peripheral Interface 1 (SPI1)")
                .Default(false);
            if (Symbols.Sam34Spi1.Value)
            {
                Symbols.Spi.Value = true;
            }
        }

        if (Symbols.ArchChipSam3u.Value || Symbols.ArchChipSam3x.Value || Symbols.ArchChipSam3a.Value || Symbols.ArchChipSam4s.Value)
        {
            Sam34Ssc = this.Config<bool>("SAM34_SSC")
                .Prompt("Synchronous Serial Controller (SSC)")
                .Default(false);
        }

        Sam34Tc0 = this.Config<bool>("SAM34_TC0")
            .Prompt("Timer/Counter 0 (TC0)")
            .Default(false);
        if (Symbols.Sam34Tc0.Value)
        {
            Symbols.Sam34Tc.Value = true;
        }

        Sam34Tc1 = this.Config<bool>("SAM34_TC1")
            .Prompt("Timer/Counter 1 (TC1)")
            .Default(false);
        if (Symbols.Sam34Tc1.Value)
        {
            Symbols.Sam34Tc.Value = true;
        }

        if (Symbols.ArchChipSam3u.Value || Symbols.ArchChipSam3x.Value || Symbols.ArchChipSam3a.Value || Symbols.ArchChipSam4s.Value || Symbols.ArchChipSam4e.Value)
        {
            Sam34Tc2 = this.Config<bool>("SAM34_TC2")
                .Prompt("Timer/Counter 2 (TC2)")
                .Default(false);
            if (Symbols.Sam34Tc2.Value)
            {
                Symbols.Sam34Tc.Value = true;
            }
        }

        if (Symbols.ArchChipSam3x.Value || Symbols.ArchChipSam3a.Value || Symbols.ArchChipSam4s.Value || Symbols.ArchChipSam4e.Value)
        {
            Sam34Tc3 = this.Config<bool>("SAM34_TC3")
                .Prompt("Timer/Counter 3 (TC3)")
                .Default(false);
            if (Symbols.Sam34Tc3.Value)
            {
                Symbols.Sam34Tc.Value = true;
            }
        }

        if (Symbols.ArchChipSam3x.Value || Symbols.ArchChipSam3a.Value || Symbols.ArchChipSam4s.Value || Symbols.ArchChipSam4e.Value)
        {
            Sam34Tc4 = this.Config<bool>("SAM34_TC4")
                .Prompt("Timer/Counter 4 (TC4)")
                .Default(false);
            if (Symbols.Sam34Tc4.Value)
            {
                Symbols.Sam34Tc.Value = true;
            }
        }

        if (Symbols.ArchChipSam3x.Value || Symbols.ArchChipSam3a.Value || Symbols.ArchChipSam4s.Value || Symbols.ArchChipSam4e.Value)
        {
            Sam34Tc5 = this.Config<bool>("SAM34_TC5")
                .Prompt("Timer/Counter 5 (TC5)")
                .Default(false);
            if (Symbols.Sam34Tc5.Value)
            {
                Symbols.Sam34Tc.Value = true;
            }
        }

        if (Symbols.ArchChipSam3x.Value || Symbols.ArchChipSam3a.Value || Symbols.ArchChipSam4e.Value)
        {
            Sam34Tc6 = this.Config<bool>("SAM34_TC6")
                .Prompt("Timer/Counter 6 (TC6)")
                .Default(false);
            if (Symbols.Sam34Tc6.Value)
            {
                Symbols.Sam34Tc.Value = true;
            }
        }

        if (Symbols.ArchChipSam3x.Value || Symbols.ArchChipSam3a.Value || Symbols.ArchChipSam4e.Value)
        {
            Sam34Tc7 = this.Config<bool>("SAM34_TC7")
                .Prompt("Timer/Counter 7 (TC7)")
                .Default(false);
            if (Symbols.Sam34Tc7.Value)
            {
                Symbols.Sam34Tc.Value = true;
            }
        }

        if (Symbols.ArchChipSam3x.Value || Symbols.ArchChipSam3a.Value || Symbols.ArchChipSam4e.Value)
        {
            Sam34Tc8 = this.Config<bool>("SAM34_TC8")
                .Prompt("Timer/Counter 8 (TC8)")
                .Default(false);
            if (Symbols.Sam34Tc8.Value)
            {
                Symbols.Sam34Tc.Value = true;
            }
        }

        if (Symbols.ArchChipSam3x.Value || Symbols.ArchChipSam3a.Value || Symbols.ArchChipSam4l.Value)
        {
            Sam34Trng = this.Config<bool>("SAM34_TRNG")
                .Prompt("True Random Number Generator (TRNG)")
                .Default(false);
            if (Symbols.Sam34Trng.Value)
            {
                Symbols.ArchHaveRng.Value = true;
            }
        }

        Sam34Twi = this.Config<bool>("SAM34_TWI")
            .Default(false);

        Sam34Twim = this.Config<bool>("SAM34_TWIM")
            .Default(false);

        Sam34Twis = this.Config<bool>("SAM34_TWIS")
            .Default(false);

        Sam34Twim0 = this.Config<bool>("SAM34_TWIM0")
            .Prompt("Two-wire Master Interface 0 (TWIM0)")
            .Default(false);
        if (Symbols.Sam34Twim0.Value)
        {
            Symbols.Sam34Twi.Value = true;
            Symbols.Sam34Twim.Value = true;
        }

        Sam34Twis0 = this.Config<bool>("SAM34_TWIS0")
            .Prompt("Two-wire Slave Interface 0 (TWIS0)")
            .Default(false);
        if (Symbols.Sam34Twis0.Value)
        {
            Symbols.Sam34Twi.Value = true;
            Symbols.Sam34Twis.Value = true;
        }

        Sam34Twim1 = this.Config<bool>("SAM34_TWIM1")
            .Prompt("Two-wire Master Interface 1 (TWIM1)")
            .Default(false);
        if (Symbols.Sam34Twim1.Value)
        {
            Symbols.Sam34Twi.Value = true;
            Symbols.Sam34Twim.Value = true;
        }

        Sam34Twis1 = this.Config<bool>("SAM34_TWIS1")
            .Prompt("Two-wire Slave Interface 1 (TWIS1)")
            .Default(false);
        if (Symbols.Sam34Twis1.Value)
        {
            Symbols.Sam34Twi.Value = true;
            Symbols.Sam34Twis.Value = true;
        }

        if (Symbols.ArchChipSam4l.Value)
        {
            Sam34Twim2 = this.Config<bool>("SAM34_TWIM2")
                .Prompt("Two-wire Master Interface 2 (TWIM2)")
                .Default(false);
            if (Symbols.Sam34Twim2.Value)
            {
                Symbols.Sam34Twi.Value = true;
                Symbols.Sam34Twim.Value = true;
            }
        }

        if (Symbols.ArchChipSam4l.Value)
        {
            Sam34Twim3 = this.Config<bool>("SAM34_TWIM3")
                .Prompt("Two-wire Master Interface 3 (TWIM3)")
                .Default(false);
            if (Symbols.Sam34Twim3.Value)
            {
                Symbols.Sam34Twi.Value = true;
                Symbols.Sam34Twim.Value = true;
            }
        }

        if (Symbols.ArchChipSam3u.Value || Symbols.ArchChipSam3x.Value || Symbols.ArchChipSam3a.Value || Symbols.ArchChipSam4cm.Value || Symbols.ArchChipSam4s.Value || Symbols.ArchChipSam4e.Value)
        {
            Sam34Uart0 = this.Config<bool>("SAM34_UART0")
                .Prompt("UART 0")
                .Default(true);
            if (Symbols.Sam34Uart0.Value)
            {
                Symbols.Uart0Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }
        }

        if (Symbols.ArchChipSam4cm.Value || Symbols.ArchChipSam4s.Value || Symbols.ArchChipSam4e.Value)
        {
            Sam34Uart1 = this.Config<bool>("SAM34_UART1")
                .Prompt("UART 1")
                .Default(false);
            if (Symbols.Sam34Uart1.Value)
            {
                Symbols.Uart1Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }
        }

        if (Sam34Uart1.Value && Symbols.ArchChipSam4cm.Value)
        {
            Sam34Uart1Optical = this.Config<bool>("SAM34_UART1_OPTICAL")
                .Prompt("UART 1 is optical")
                .Default(false);
        }

        if (Symbols.ArchChipSam4s.Value || Symbols.ArchChipSam4e.Value)
        {
            Sam34Udp = this.Config<bool>("SAM34_UDP")
                .Prompt("USB Device Full Speed (UDP)")
                .Default(false);
            if (Symbols.Sam34Udp.Value)
            {
                Symbols.ArchUsbdevStallqueue.Value = true;
            }
        }

        if (Symbols.ArchChipSam3u.Value)
        {
            Sam34Udphs = this.Config<bool>("SAM34_UDPHS")
                .Prompt("USB Device High Speed (UDPHS)")
                .Default(false);
        }

        if (Symbols.ArchChipSam3a.Value || Symbols.ArchChipSam3x.Value)
        {
            Sam34Uotghs = this.Config<bool>("SAM34_UOTGHS")
                .Prompt("USB OTG High Speed (UOTGHS)")
                .Default(false);
        }

        if (Symbols.ArchChipSam4l.Value)
        {
            Sam34Usbc = this.Config<bool>("SAM34_USBC")
                .Prompt("USB 2.0 Interface (USBC)")
                .Default(false);
        }

        Sam34Usart0 = this.Config<bool>("SAM34_USART0")
            .Prompt("USART 0")
            .Default(false);
        if (Symbols.Sam34Usart0.Value)
        {
            Symbols.Usart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Sam34Usart1 = this.Config<bool>("SAM34_USART1")
            .Prompt("USART 1")
            .Default(false);
        if (Symbols.Sam34Usart1.Value)
        {
            Symbols.Usart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        if (Symbols.ArchChipSam3u.Value || Symbols.ArchChipSam3x.Value || Symbols.ArchChipSam3a.Value || Symbols.ArchChipSam4cm.Value || Symbols.ArchChipSam4l.Value)
        {
            Sam34Usart2 = this.Config<bool>("SAM34_USART2")
                .Prompt("USART 2")
                .Default(false);
            if (Symbols.Sam34Usart2.Value)
            {
                Symbols.Usart2Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }
        }

        if (Symbols.ArchChipSam3u.Value || Symbols.ArchChipSam3x.Value || Symbols.ArchChipSam3a.Value || Symbols.ArchChipSam4cm.Value || Symbols.ArchChipSam4l.Value)
        {
            Sam34Usart3 = this.Config<bool>("SAM34_USART3")
                .Prompt("USART 3")
                .Default(false);
            if (Symbols.Sam34Usart3.Value)
            {
                Symbols.Usart3Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }
        }

        Sam34Wdt = this.Config<bool>("SAM34_WDT")
            .Prompt("Watchdog Timer (WDT)")
            .Default(false);
    }
}

internal sealed class Sam34At91sam34ClockConfigurationMenu : Menu
{
    public enum FastRcOscillatorSpeed { Rcfast12m, Rcfast8m, Rcfast4m }
    public Config<bool> Sam34ResetPeriphclks { get; private set; } = null!;
    public Config<bool> Sam34Osc0 { get; private set; } = null!;
    public Config<bool> Sam34Osc32k { get; private set; } = null!;
    public Config<bool> Sam34Rc80m { get; private set; } = null!;
    public Config<bool> Sam34Rcfast { get; private set; } = null!;
    public Choice<FastRcOscillatorSpeed> SelectedFastRcOscillatorSpeed { get; private set; } = null!;
    public Config<bool> Sam34Rc1m { get; private set; } = null!;
    public Config<bool> Sam34Rc32k { get; private set; } = null!;

    internal Sam34At91sam34ClockConfigurationMenu() : base("AT91SAM3/4 Clock Configuration")
    {
        Sam34ResetPeriphclks = this.Config<bool>("SAM34_RESET_PERIPHCLKS")
            .Prompt("Enable all peripheral clocks on reset")
            .Default(false)
            .Help("By default, only a few necessary peripheral clocks are enabled at\nreset. If this setting is enabled, then all clocking will be enabled\nto all of the selected peripherals on reset.");

        Sam34Osc0 = this.Config<bool>("SAM34_OSC0")
            .Prompt("External oscillator 0")
            .Default(false)
            .Help("Oscillator 0 might be automatically selected for several reasons:\nOscillator 0 might be the system clock or the source clock for\neither PLL0 or DFPLL.  It might also be needed if OSC0 is the source\nclock for GCLK9.  By selecting SAM34_OSC0, you can also force the\nclock to be enabled at boot time for other uses.");

        Sam34Osc32k = this.Config<bool>("SAM34_OSC32K")
            .Prompt("32.768KHz external oscillator")
            .Default(false)
            .Help("The 32K oscillator might be automatically selected for several\nreasons: The 32K oscillator may be the source clock for DFPLL0 or\nthe source clock for GLK9 that might be used to driver PLL0.  By\nselecting SAM34_OSC32K, you can also force the clock to be enabled\nat boot time.  OSC32 may needed by other devices as well (AST, WDT,\nPICUART, RTC).");

        Sam34Rc80m = this.Config<bool>("SAM34_RC80M")
            .Prompt("80MHz RC oscillator")
            .Default(false)
            .Help("The 80MHz RC oscillator might be automatically selected for several\nreasons: This might be the system clock or the source clock for the\nDFPLL or it could be the source for GCLK9 that drives PLL0. By\nselecting SAM34_RC80M, you can also force the clock to be enabled at\nboot time for other uses.");

        Sam34Rcfast = this.Config<bool>("SAM34_RCFAST")
            .Prompt("Fast RC oscillator")
            .Default(false)
            .Help("The fast RC oscillator might be automatically selected for several\nreasons: The 12/8/4 fast RC oscillator may be used as the system\nclock or as the source for GLCK9 that drives PLL0. If not then, it\nmay be enabled by setting the SAM34_RCFASTxM configuration variable.");

        if (Sam34Rcfast.Value)
        {
            SelectedFastRcOscillatorSpeed = this.Choice<FastRcOscillatorSpeed>(choice =>
            {
                choice.Prompt("Fast RC Oscillator Speed");
                choice.Default(FastRcOscillatorSpeed.Rcfast8m);

                choice.Option(FastRcOscillatorSpeed.Rcfast12m, "SAM34_RCFAST12M", "12MHz");

                choice.Option(FastRcOscillatorSpeed.Rcfast8m, "SAM34_RCFAST8M", "8MHz");

                choice.Option(FastRcOscillatorSpeed.Rcfast4m, "SAM34_RCFAST4M", "4MHz");
            });
        }

        Sam34Rc1m = this.Config<bool>("SAM34_RC1M")
            .Prompt("1MHz RC oscillator")
            .Default(false)
            .Help("The 1MHz RC oscillator might be automatically selected for several\nreasons: The 1MHz RC oscillator may be used as the system block or\nmay be the source clock for GLCK9 that drives PLL0.  By selecting\nSAM34_RC1M, you can also force the clock to be enabled at boot time\nfor other purposes.");

        Sam34Rc32k = this.Config<bool>("SAM34_RC32K")
            .Prompt("32KHz RC oscillator")
            .Default(false)
            .Help("The 32KHz RC oscillator might be automatically selected for several\nreasons: The 32KHz RC oscillator may be used as the input to DFLL0\nor as the input to GCLK9 that drives PLL0. By selecting SAM34_RC32K,\nyou can also force the clock to be enabled at boot time for other\npurposes.");
    }
}

internal sealed class Sam34At91sam34ExternalMemoryConfigurationMenu : Menu
{
    public enum SdramWidthSelection { Value8bit, Value16bit, Value32bit }
    public Config<bool> Sam34HaveExtnand { get; private set; } = null!;
    public Config<bool> Sam34HaveExtnor { get; private set; } = null!;
    public Config<bool> Sam34HaveExtdram { get; private set; } = null!;
    public Config<bool> Sam34HaveExtsram0 { get; private set; } = null!;
    public Config<bool> Sam34HaveExtsram1 { get; private set; } = null!;
    public Config<bool> Sam34Extnand { get; private set; } = null!;
    public Config<int> Sam34Extnandsize { get; private set; } = null!;
    public Config<bool> Sam34HaveNand { get; private set; } = null!;
    public Config<bool> Sam34NandDump { get; private set; } = null!;
    public Config<bool> Sam34Extnor { get; private set; } = null!;
    public Config<int> Sam34Extnorsize { get; private set; } = null!;
    public Config<bool> Sam34Extdram { get; private set; } = null!;
    public Config<int> Sam34Extdramsize { get; private set; } = null!;
    public Choice<SdramWidthSelection> SelectedSdramWidthSelection { get; private set; } = null!;
    public Config<bool> Sam34Extdramheap { get; private set; } = null!;
    public Config<bool> Sam34Extsram0 { get; private set; } = null!;
    public Config<int> Sam34Extsram0size { get; private set; } = null!;
    public Config<bool> Sam34Extsram0heap { get; private set; } = null!;
    public Config<bool> Sam34Extsram1 { get; private set; } = null!;
    public Config<int> Sam34Extsram1size { get; private set; } = null!;
    public Config<bool> Sam34Extsram1heap { get; private set; } = null!;

    internal Sam34At91sam34ExternalMemoryConfigurationMenu() : base("AT91SAM3/4 External Memory Configuration")
    {
        Sam34HaveExtnand = this.Config<bool>("SAM34_HAVE_EXTNAND");

        Sam34HaveExtnor = this.Config<bool>("SAM34_HAVE_EXTNOR");

        Sam34HaveExtdram = this.Config<bool>("SAM34_HAVE_EXTDRAM");

        Sam34HaveExtsram0 = this.Config<bool>("SAM34_HAVE_EXTSRAM0");

        Sam34HaveExtsram1 = this.Config<bool>("SAM34_HAVE_EXTSRAM1");

        if (Sam34HaveExtnand.Value)
        {
            Sam34Extnand = this.Config<bool>("SAM34_EXTNAND")
                .Prompt("Configure external NAND")
                .Default(false)
                .Help("Configure external NAND memory and, if applicable, map then external\nNAND into the memory map.");
        }

        if (Sam34Extnand.Value)
        {
            Sam34Extnandsize = this.Config<int>("SAM34_EXTNANDSIZE")
                .Prompt("External NAND size")
                .Default(0)
                .Help("Size of the external NAND in bytes.");

            Sam34HaveNand = this.Config<bool>("SAM34_HAVE_NAND")
                .Default(false);

            if (Symbols.DebugFeatures.Value && Symbols.DebugFs.Value)
            {
                Sam34NandDump = this.Config<bool>("SAM34_NAND_DUMP")
                    .Prompt("NAND data dump")
                    .Default(false)
                    .Help("Dump the contents of all data read and written to FLASH.  Depends on\nCONFIG_DEBUG_FEATURES and DEBUG_FS.");
            }
        }

        if (Sam34HaveExtnor.Value)
        {
            Sam34Extnor = this.Config<bool>("SAM34_EXTNOR")
                .Prompt("Configure external NOR memory")
                .Default(false)
                .Help("Configure external NOR memory and, if applicable, map then external\nNOR into the memory map.");
        }

        if (Sam34Extnor.Value)
        {
            Sam34Extnorsize = this.Config<int>("SAM34_EXTNORSIZE")
                .Prompt("External NOR size")
                .Default(0)
                .Help("Size of the external NOR in bytes.");
        }

        if (Sam34HaveExtdram.Value)
        {
            Sam34Extdram = this.Config<bool>("SAM34_EXTDRAM")
                .Prompt("Configure external DRAM")
                .Default(false)
                .Help("Configure external DRAM memory and, if applicable, map then external\nDRAM into the memory map.");
            if (Symbols.Sam34Extdram.Value)
            {
                Symbols.ArchHaveSdram.Value = true;
            }
        }

        if (Sam34Extdram.Value)
        {
            Sam34Extdramsize = this.Config<int>("SAM34_EXTDRAMSIZE")
                .Prompt("External SDRAM size")
                .Default(0)
                .Help("Size of the external SDRAM in bytes.");

            SelectedSdramWidthSelection = this.Choice<SdramWidthSelection>(choice =>
            {
                choice.Prompt("SDRAM Width Selection");
                choice.Default(SdramWidthSelection.Value16bit);

                choice.Option(SdramWidthSelection.Value8bit, "SAM34_SDRAM_8BIT", "8-bit");

                choice.Option(SdramWidthSelection.Value16bit, "SAM34_SDRAM_16BIT", "16-bit");

                choice.Option(SdramWidthSelection.Value32bit, "SAM34_SDRAM_32BIT", "32-bit");
            });

            Sam34Extdramheap = this.Config<bool>("SAM34_EXTDRAMHEAP")
                .Prompt("Add external SDRAM to the heap")
                .Default(true)
                .Help("Add the external SDRAM into the heap.");
        }

        if (Sam34HaveExtsram0.Value)
        {
            Sam34Extsram0 = this.Config<bool>("SAM34_EXTSRAM0")
                .Prompt("Configure external SRAM (Bank 0)")
                .Default(false)
                .Help("Configure external SRAM Bank 0 memory and, if applicable, map then\nexternal SRAM Bank 0 into the memory map.");
        }

        if (Sam34Extsram0.Value)
        {
            Sam34Extsram0size = this.Config<int>("SAM34_EXTSRAM0SIZE")
                .Prompt("External SRAM size")
                .Default(0)
                .Help("Size of the external SRAM Bank 0 in bytes.");

            Sam34Extsram0heap = this.Config<bool>("SAM34_EXTSRAM0HEAP")
                .Prompt("Add external SRAM (Bank 0) to the heap")
                .Default(true)
                .Help("Add external SRAM Bank 0 into the heap.");
        }

        if (Sam34HaveExtsram1.Value)
        {
            Sam34Extsram1 = this.Config<bool>("SAM34_EXTSRAM1")
                .Prompt("Configure external SRAM (Bank 1)")
                .Default(false)
                .Help("Configure external SRAM Bank 1 memory and, if applicable, map then\nexternal SRAM Bank 1 into the memory map.");
        }

        if (Sam34Extsram1.Value)
        {
            Sam34Extsram1size = this.Config<int>("SAM34_EXTSRAM1SIZE")
                .Prompt("External SRAM1 size")
                .Default(0)
                .Help("Size of the external SRAM Bank 1 in bytes.");

            Sam34Extsram1heap = this.Config<bool>("SAM34_EXTSRAM1HEAP")
                .Prompt("Add external SRAM (Bank 1) to the heap")
                .Default(true)
                .Help("Add external SRAM Bank 1 into the heap.");
        }
    }
}

internal sealed class Sam34At91sam34GpioInterruptConfigurationMenu : Menu
{
    public Config<bool> Sam34HaveGpiodIrq { get; private set; } = null!;
    public Config<bool> Sam34HaveGpioeIrq { get; private set; } = null!;
    public Config<bool> Sam34HaveGpiofIrq { get; private set; } = null!;
    public Config<bool> Sam34GpioIrq { get; private set; } = null!;
    public Config<bool> Sam34GpioaIrq { get; private set; } = null!;
    public Config<bool> Sam34GpiobIrq { get; private set; } = null!;
    public Config<bool> Sam34GpiocIrq { get; private set; } = null!;
    public Config<bool> Sam34GpiodIrq { get; private set; } = null!;
    public Config<bool> Sam34GpioeIrq { get; private set; } = null!;
    public Config<bool> Sam34GpiofIrq { get; private set; } = null!;

    internal Sam34At91sam34GpioInterruptConfigurationMenu() : base("AT91SAM3/4 GPIO Interrupt Configuration")
    {
        Sam34HaveGpiodIrq = this.Config<bool>("SAM34_HAVE_GPIOD_IRQ")
            .Default(false);

        Sam34HaveGpioeIrq = this.Config<bool>("SAM34_HAVE_GPIOE_IRQ")
            .Default(false);

        Sam34HaveGpiofIrq = this.Config<bool>("SAM34_HAVE_GPIOF_IRQ")
            .Default(false);

        if (!Symbols.ArchChipSam4l.Value)
        {
            Sam34GpioIrq = this.Config<bool>("SAM34_GPIO_IRQ")
                .Prompt("GPIO pin interrupts")
                .Help("Enable support for interrupting GPIO pins");
        }

        if (Sam34GpioIrq.Value)
        {
            Sam34GpioaIrq = this.Config<bool>("SAM34_GPIOA_IRQ")
                .Prompt("GPIOA interrupts")
                .Default(false);

            Sam34GpiobIrq = this.Config<bool>("SAM34_GPIOB_IRQ")
                .Prompt("GPIOB interrupts")
                .Default(false);

            Sam34GpiocIrq = this.Config<bool>("SAM34_GPIOC_IRQ")
                .Prompt("GPIOC interrupts")
                .Default(false);

            if (Sam34HaveGpiodIrq.Value)
            {
                Sam34GpiodIrq = this.Config<bool>("SAM34_GPIOD_IRQ")
                    .Prompt("GPIOD interrupts")
                    .Default(false);
            }

            if (Sam34HaveGpioeIrq.Value)
            {
                Sam34GpioeIrq = this.Config<bool>("SAM34_GPIOE_IRQ")
                    .Prompt("GPIOE interrupts")
                    .Default(false);
            }

            if (Sam34HaveGpiofIrq.Value)
            {
                Sam34GpiofIrq = this.Config<bool>("SAM34_GPIOF_IRQ")
                    .Prompt("GPIOF interrupts")
                    .Default(false);
            }
        }
    }
}

internal sealed class Sam34At91sam34TimerCounterConfigurationMenu : Menu
{
    public Config<bool> Sam34Tc0Clk { get; private set; } = null!;
    public Config<bool> Sam34Tc0Tioa { get; private set; } = null!;
    public Config<bool> Sam34Tc0Tiob { get; private set; } = null!;
    public Config<bool> Sam34Tc1Clk { get; private set; } = null!;
    public Config<bool> Sam34Tc1Tioa { get; private set; } = null!;
    public Config<bool> Sam34Tc1Tiob { get; private set; } = null!;
    public Config<bool> Sam34Tc2Clk { get; private set; } = null!;
    public Config<bool> Sam34Tc2Tioa2 { get; private set; } = null!;
    public Config<bool> Sam34Tc2Tiob2 { get; private set; } = null!;
    public Config<bool> Sam34Tc3Clk { get; private set; } = null!;
    public Config<bool> Sam34Tc3Tioa { get; private set; } = null!;
    public Config<bool> Sam34Tc3Tiob { get; private set; } = null!;
    public Config<bool> Sam34Tc4Clk { get; private set; } = null!;
    public Config<bool> Sam34Tc4Tioa { get; private set; } = null!;
    public Config<bool> Sam34Tc4Tiob { get; private set; } = null!;
    public Config<bool> Sam34Tc5Clk { get; private set; } = null!;
    public Config<bool> Sam34Tc5Tioa { get; private set; } = null!;
    public Config<bool> Sam34Tc5Tiob { get; private set; } = null!;
    public Config<bool> Sam34Oneshot { get; private set; } = null!;
    public Config<bool> Sam34Freerun { get; private set; } = null!;
    public Config<int> Sam34TicklessOneshot { get; private set; } = null!;
    public Config<int> Sam34TicklessFreerun { get; private set; } = null!;

    internal Sam34At91sam34TimerCounterConfigurationMenu() : base("AT91SAM3/4 Timer/Counter Configuration")
    {
        if (Symbols.Sam34Tc0.Value)
        {
            Sam34Tc0Clk = this.Config<bool>("SAM34_TC0_CLK")
                .Prompt("Enable TC channel 0 clock input pin")
                .Default(false);
        }

        if (Symbols.Sam34Tc0.Value)
        {
            Sam34Tc0Tioa = this.Config<bool>("SAM34_TC0_TIOA")
                .Prompt("Enable TC channel 0 output A")
                .Default(false);
        }

        if (Symbols.Sam34Tc0.Value)
        {
            Sam34Tc0Tiob = this.Config<bool>("SAM34_TC0_TIOB")
                .Prompt("Enable TC channel 0 output B")
                .Default(false);
        }

        if (Symbols.Sam34Tc1.Value)
        {
            Sam34Tc1Clk = this.Config<bool>("SAM34_TC1_CLK")
                .Prompt("Enable TC channel 1 clock input pin")
                .Default(false);
        }

        if (Symbols.Sam34Tc1.Value)
        {
            Sam34Tc1Tioa = this.Config<bool>("SAM34_TC1_TIOA")
                .Prompt("Enable TC channel 1 output A")
                .Default(false);
        }

        if (Symbols.Sam34Tc1.Value)
        {
            Sam34Tc1Tiob = this.Config<bool>("SAM34_TC1_TIOB")
                .Prompt("Enable TC channel 1 output B")
                .Default(false);
        }

        if (Symbols.Sam34Tc2.Value)
        {
            Sam34Tc2Clk = this.Config<bool>("SAM34_TC2_CLK")
                .Prompt("Enable TC channel 2 clock input pin")
                .Default(false);
        }

        if (Symbols.Sam34Tc2.Value)
        {
            Sam34Tc2Tioa2 = this.Config<bool>("SAM34_TC2_TIOA2")
                .Prompt("Enable TC channel 2 output A")
                .Default(false);
        }

        if (Symbols.Sam34Tc2.Value)
        {
            Sam34Tc2Tiob2 = this.Config<bool>("SAM34_TC2_TIOB2")
                .Prompt("Enable TC channel 2 output B")
                .Default(false);
        }

        if (Symbols.Sam34Tc3.Value)
        {
            Sam34Tc3Clk = this.Config<bool>("SAM34_TC3_CLK")
                .Prompt("Enable TC channel 3 clock input pin")
                .Default(false);
        }

        if (Symbols.Sam34Tc3.Value)
        {
            Sam34Tc3Tioa = this.Config<bool>("SAM34_TC3_TIOA")
                .Prompt("Enable TC channel 3 output A")
                .Default(false);
        }

        if (Symbols.Sam34Tc3.Value)
        {
            Sam34Tc3Tiob = this.Config<bool>("SAM34_TC3_TIOB")
                .Prompt("Enable TC channel 3 output B")
                .Default(false);
        }

        if (Symbols.Sam34Tc4.Value)
        {
            Sam34Tc4Clk = this.Config<bool>("SAM34_TC4_CLK")
                .Prompt("Enable TC channel 4 clock input pin")
                .Default(false);
        }

        if (Symbols.Sam34Tc4.Value)
        {
            Sam34Tc4Tioa = this.Config<bool>("SAM34_TC4_TIOA")
                .Prompt("Enable TC channel 4 output A")
                .Default(false);
        }

        if (Symbols.Sam34Tc4.Value)
        {
            Sam34Tc4Tiob = this.Config<bool>("SAM34_TC4_TIOB")
                .Prompt("Enable TC channel 4 output B")
                .Default(false);
        }

        if (Symbols.Sam34Tc5.Value)
        {
            Sam34Tc5Clk = this.Config<bool>("SAM34_TC5_CLK")
                .Prompt("Enable TC channel 5 clock input pin")
                .Default(false);
        }

        if (Symbols.Sam34Tc5.Value)
        {
            Sam34Tc5Tioa = this.Config<bool>("SAM34_TC5_TIOA")
                .Prompt("Enable TC channel 5 output A")
                .Default(false);
        }

        if (Symbols.Sam34Tc5.Value)
        {
            Sam34Tc5Tiob = this.Config<bool>("SAM34_TC5_TIOB")
                .Prompt("Enable TC channel 5 output B")
                .Default(false);
        }

        Sam34Oneshot = this.Config<bool>("SAM34_ONESHOT")
            .Prompt("TC one-shot wrapper")
            .Default(static () => Symbols.SchedTickless.Value)
            .Help("Enable a wrapper around the low level timer/counter functions to\nsupport one-shot timer.");

        Sam34Freerun = this.Config<bool>("SAM34_FREERUN")
            .Prompt("TC free-running wrapper")
            .Default(static () => Symbols.SchedTickless.Value)
            .Help("Enable a wrapper around the low level timer/counter functions to\nsupport a free-running timer.");

        if (Symbols.SchedTickless.Value)
        {
            Sam34TicklessOneshot = this.Config<int>("SAM34_TICKLESS_ONESHOT")
                .Prompt("Tickless one-shot timer channel")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("8"))
                .Help("If the Tickless OS feature is enabled, the one clock must be\nassigned to provided the one-shot timer needed by the OS.");

            Sam34TicklessFreerun = this.Config<int>("SAM34_TICKLESS_FREERUN")
                .Prompt("Tickless free-running timer channel")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("8"))
                .Help("If the Tickless OS feature is enabled, the one clock must be\nassigned to provided the free-running timer needed by the OS.");
        }
    }
}

internal sealed class Sam34At91sam34SpiDeviceDriverOptionsMenu : Menu
{
    public Config<bool> Sam34SpiDma { get; private set; } = null!;
    public Config<int> Sam34SpiDmathreshold { get; private set; } = null!;
    public Config<bool> Sam34SpiDmadebug { get; private set; } = null!;
    public Config<bool> Sam34SpiRegdebug { get; private set; } = null!;

    internal Sam34At91sam34SpiDeviceDriverOptionsMenu() : base("AT91SAM3/4 SPI device driver options")
    {
        if (Symbols.Sam34Dmac0.Value && Symbols.Sam34Spi0.Value || Symbols.Sam34Dmac1.Value && Symbols.Sam34Spi1.Value)
        {
            Sam34SpiDma = this.Config<bool>("SAM34_SPI_DMA")
                .Prompt("SPI DMA")
                .Default(false)
                .Help("Use DMA to improve SPI transfer performance.");
        }

        if (Sam34SpiDma.Value)
        {
            Sam34SpiDmathreshold = this.Config<int>("SAM34_SPI_DMATHRESHOLD")
                .Prompt("SPI DMA threshold")
                .Default(4)
                .Help("When SPI DMA is enabled, small DMA transfers will still be performed\nby polling logic.  But we need a threshold value to determine what\nis small.  That value is provided by SAM34_SPI_DMATHRESHOLD.");
        }

        if (Sam34SpiDma.Value && Symbols.DebugFeatures.Value && Symbols.DebugDma.Value)
        {
            Sam34SpiDmadebug = this.Config<bool>("SAM34_SPI_DMADEBUG")
                .Prompt("SPI DMA transfer debug")
                .Default(false)
                .Help("Enable special debug instrumentation analyze SPI DMA data transfers.\nThis logic is as non-invasive as possible:  It samples DMA\nregisters at key points in the data transfer and then dumps all of\nthe registers at the end of the transfer.");
        }

        if (Symbols.DebugSpiInfo.Value)
        {
            Sam34SpiRegdebug = this.Config<bool>("SAM34_SPI_REGDEBUG")
                .Prompt("SPI Register level debug")
                .Default(false)
                .Help("Output detailed register-level SPI device debug information.\nRequires also CONFIG_SPI_INFO.");
        }
    }
}

internal sealed class Sam34At91sam34TwiMasterDeviceDriverOptionsMenu : Menu
{
    public Config<int> Sam34Twim0Frequency { get; private set; } = null!;
    public Config<int> Sam34Twim1Frequency { get; private set; } = null!;
    public Config<int> Sam34Twim2Frequency { get; private set; } = null!;
    public Config<int> Sam34Twim3Frequency { get; private set; } = null!;
    public Config<bool> Sam34TwiRegdebug { get; private set; } = null!;

    internal Sam34At91sam34TwiMasterDeviceDriverOptionsMenu() : base("AT91SAM3/4 TWI master device driver options")
    {
        if (Symbols.Sam34Twim0.Value)
        {
            Sam34Twim0Frequency = this.Config<int>("SAM34_TWIM0_FREQUENCY")
                .Prompt("TWI0 Frequency")
                .Default(100000);
        }

        if (Symbols.Sam34Twim1.Value)
        {
            Sam34Twim1Frequency = this.Config<int>("SAM34_TWIM1_FREQUENCY")
                .Prompt("TWI1 Frequency")
                .Default(100000);
        }

        if (Symbols.Sam34Twim2.Value)
        {
            Sam34Twim2Frequency = this.Config<int>("SAM34_TWIM2_FREQUENCY")
                .Prompt("TWI2 Frequency")
                .Default(100000);
        }

        if (Symbols.Sam34Twim3.Value)
        {
            Sam34Twim3Frequency = this.Config<int>("SAM34_TWIM3_FREQUENCY")
                .Prompt("TWI3 Frequency")
                .Default(100000);
        }

        if (Symbols.DebugI2cInfo.Value)
        {
            Sam34TwiRegdebug = this.Config<bool>("SAM34_TWI_REGDEBUG")
                .Prompt("TWI register level debug")
                .Default(false)
                .Help("Output detailed register-level TWI device debug information.\nVery invasive! Requires also CONFIG_DEBUG_I2C_INFO.");
        }
    }
}

internal sealed class Sam34At91sam34EmacDeviceDriverOptionsMenu : Menu
{
    public enum PhyInterface { Mii, Rmii }
    public Config<int> Sam34EmacNrxbuffers { get; private set; } = null!;
    public Config<int> Sam34EmacNtxbuffers { get; private set; } = null!;
    public Config<bool> Sam34EmacPreallocate { get; private set; } = null!;
    public Config<bool> Sam34EmacNbc { get; private set; } = null!;
    public Config<int> Sam34EmacPhyaddr { get; private set; } = null!;
    public Config<bool> Sam34EmacPhyinit { get; private set; } = null!;
    public Choice<PhyInterface> SelectedPhyInterface { get; private set; } = null!;
    public Config<bool> Sam34EmacClause45 { get; private set; } = null!;
    public Config<bool> Sam34EmacAutoneg { get; private set; } = null!;
    public Config<bool> Sam34EmacEthfd { get; private set; } = null!;
    public Config<bool> Sam34EmacEth100mbps { get; private set; } = null!;
    public Config<int> Sam34EmacPhysr { get; private set; } = null!;
    public Config<bool> Sam34EmacPhysrAltconfig { get; private set; } = null!;
    public Config<Hex> Sam34EmacPhysrSpeed { get; private set; } = null!;
    public Config<Hex> Sam34EmacPhysr100mbps { get; private set; } = null!;
    public Config<Hex> Sam34EmacPhysrMode { get; private set; } = null!;
    public Config<Hex> Sam34EmacPhysrFullduplex { get; private set; } = null!;
    public Config<Hex> Sam34EmacPhysrAltmode { get; private set; } = null!;
    public Config<Hex> Sam34EmacPhysr10hd { get; private set; } = null!;
    public Config<Hex> Sam34EmacPhysr100hd { get; private set; } = null!;
    public Config<Hex> Sam34EmacPhysr10fd { get; private set; } = null!;
    public Config<Hex> Sam34EmacPhysr100fd { get; private set; } = null!;
    public Config<bool> Sam34EmacIseth0 { get; private set; } = null!;
    public Config<bool> Sam34EmacRegdebug { get; private set; } = null!;

    internal Sam34At91sam34EmacDeviceDriverOptionsMenu() : base("AT91SAM3/4 EMAC device driver options")
    {
        Sam34EmacNrxbuffers = this.Config<int>("SAM34_EMAC_NRXBUFFERS")
            .Prompt("Number of RX buffers")
            .Default(16)
            .Help("EMAC buffer memory is segmented into 128 byte units (not\nconfigurable).  This setting provides the number of such 128 byte\nunits used for reception.  This is also equal to the number of RX\ndescriptors that will be allocated  The selected value must be an\neven power of 2.");

        Sam34EmacNtxbuffers = this.Config<int>("SAM34_EMAC_NTXBUFFERS")
            .Prompt("Number of TX buffers")
            .Default(8)
            .Help("EMAC buffer memory is segmented into full Ethernet packets (size\nNET_BUFSIZE bytes).  This setting provides the number of such packets\nthat can be in flight.  This is also equal to the number of TX\ndescriptors that will be allocated.");

        Sam34EmacPreallocate = this.Config<bool>("SAM34_EMAC_PREALLOCATE")
            .Prompt("Preallocate buffers")
            .Default(false)
            .Help("Buffer an descriptor many may either be allocated from the memory\npool or pre-allocated to lie in .bss.  This options selected pre-\nallocated buffer memory.");

        Sam34EmacNbc = this.Config<bool>("SAM34_EMAC_NBC")
            .Prompt("Disable Broadcast")
            .Default(false)
            .Help("Select to disable receipt of broadcast packets.");

        Sam34EmacPhyaddr = this.Config<int>("SAM34_EMAC_PHYADDR")
            .Prompt("PHY address")
            .Default(1)
            .Help("The 5-bit address of the PHY on the board.  Default: 1");

        Sam34EmacPhyinit = this.Config<bool>("SAM34_EMAC_PHYINIT")
            .Prompt("Board-specific PHY Initialization")
            .Default(false)
            .Help("Some boards require specialized initialization of the PHY before it can be used.\nThis may include such things as configuring GPIOs, resetting the PHY, etc.  If\nSAM34_EMAC_PHYINIT is defined in the configuration then the board specific logic must\nprovide sam_phyinitialize();  The SAM34 EMAC driver will call this function\none time before it first uses the PHY.");

        SelectedPhyInterface = this.Choice<PhyInterface>(choice =>
        {
            choice.Prompt("PHY interface");
            choice.Default(PhyInterface.Mii);

            choice.Option(PhyInterface.Mii, "SAM34_EMAC_MII", "MII")
                .Help("Support Ethernet MII interface (vs RMII).");

            if (!Symbols.ArchChipSam4e.Value)
            {
                choice.Option(PhyInterface.Rmii, "SAM34_EMAC_RMII", "RMII")
                    .Help("Support Ethernet RMII interface (vs MII).");
            }
        });

        if (SelectedPhyInterface.Is(PhyInterface.Mii))
        {
            Sam34EmacClause45 = this.Config<bool>("SAM34_EMAC_CLAUSE45")
                .Prompt("Clause 45 MII")
                .Help("MDIO was originally defined in Clause 22 of IEEE RFC802.3. In the\noriginal specification, a single MDIO interface is able to access up\nto 32 registers in 32 different PHY devices.  To meet the needs the\nexpanding needs of 10-Gigabit Ethernet devices, Clause 45 of the\n802.3ae specification provided the following additions to MDIO:\n\n- Ability to access 65,536 registers in 32 different devices on\n  32 different ports\n- Additional OP-code and ST-code for Indirect Address register\n  access for 10 Gigabit Ethernet\n- End-to-end fault signaling\n- Multiple loopback points\n- Low voltage electrical specification\n\nBy default, Clause 22 PHYs will be supported unless this option is\nselected.");
        }

        Sam34EmacAutoneg = this.Config<bool>("SAM34_EMAC_AUTONEG")
            .Prompt("Use autonegotiation")
            .Default(true)
            .Help("Use PHY autonegotiation to determine speed and mode");

        if (!Sam34EmacAutoneg.Value)
        {
            Sam34EmacEthfd = this.Config<bool>("SAM34_EMAC_ETHFD")
                .Prompt("Full duplex")
                .Default(false)
                .Help("If SAM34_EMAC_AUTONEG is not defined, then this may be defined to select full duplex\nmode. Default: half-duplex");
        }

        if (!Sam34EmacAutoneg.Value)
        {
            Sam34EmacEth100mbps = this.Config<bool>("SAM34_EMAC_ETH100MBPS")
                .Prompt("100 Mbps")
                .Default(false)
                .Help("If SAM34_EMAC_AUTONEG is not defined, then this may be defined to select 100 MBps\nspeed.  Default: 10 Mbps");
        }

        if (Sam34EmacAutoneg.Value)
        {
            Sam34EmacPhysr = this.Config<int>("SAM34_EMAC_PHYSR")
                .Prompt("PHY Status Register Address (decimal)")
                .Help("This must be provided if SAM34_EMAC_AUTONEG is defined.  The PHY status register\naddress may diff from PHY to PHY.  This configuration sets the address of\nthe PHY status register.");
        }

        if (Sam34EmacAutoneg.Value)
        {
            Sam34EmacPhysrAltconfig = this.Config<bool>("SAM34_EMAC_PHYSR_ALTCONFIG")
                .Prompt("PHY Status Alternate Bit Layout")
                .Default(false)
                .Help("Different PHYs present speed and mode information in different ways.  Some\nwill present separate information for speed and mode (this is the default).\nThose PHYs, for example, may provide a 10/100 Mbps indication and a separate\nfull/half duplex indication. This options selects an alternative representation\nwhere speed and mode information are combined.  This might mean, for example,\nseparate bits for 10HD, 100HD, 10FD and 100FD.");
        }

        if (Sam34EmacAutoneg.Value && !Sam34EmacPhysrAltconfig.Value)
        {
            Sam34EmacPhysrSpeed = this.Config<Hex>("SAM34_EMAC_PHYSR_SPEED")
                .Prompt("PHY Speed Mask")
                .Help("This must be provided if SAM34_EMAC_AUTONEG is defined.  This provides bit mask\nfor isolating the 10 or 100MBps speed indication.");
        }

        if (Sam34EmacAutoneg.Value && !Sam34EmacPhysrAltconfig.Value)
        {
            Sam34EmacPhysr100mbps = this.Config<Hex>("SAM34_EMAC_PHYSR_100MBPS")
                .Prompt("PHY 100Mbps Speed Value")
                .Help("This must be provided if SAM34_EMAC_AUTONEG is defined.  This provides the value\nof the speed bit(s) indicating 100MBps speed.");
        }

        if (Sam34EmacAutoneg.Value && !Sam34EmacPhysrAltconfig.Value)
        {
            Sam34EmacPhysrMode = this.Config<Hex>("SAM34_EMAC_PHYSR_MODE")
                .Prompt("PHY Mode Mask")
                .Help("This must be provided if SAM34_EMAC_AUTONEG is defined.  This provide bit mask\nfor isolating the full or half duplex mode bits.");
        }

        if (Sam34EmacAutoneg.Value && !Sam34EmacPhysrAltconfig.Value)
        {
            Sam34EmacPhysrFullduplex = this.Config<Hex>("SAM34_EMAC_PHYSR_FULLDUPLEX")
                .Prompt("PHY Full Duplex Mode Value")
                .Help("This must be provided if SAM34_EMAC_AUTONEG is defined.  This provides the\nvalue of the mode bits indicating full duplex mode.");
        }

        if (Sam34EmacAutoneg.Value && Sam34EmacPhysrAltconfig.Value)
        {
            Sam34EmacPhysrAltmode = this.Config<Hex>("SAM34_EMAC_PHYSR_ALTMODE")
                .Prompt("PHY Mode Mask")
                .Help("This must be provided if SAM34_EMAC_AUTONEG is defined.  This provide bit mask\nfor isolating the speed and full/half duplex mode bits.");
        }

        if (Sam34EmacAutoneg.Value && Sam34EmacPhysrAltconfig.Value)
        {
            Sam34EmacPhysr10hd = this.Config<Hex>("SAM34_EMAC_PHYSR_10HD")
                .Prompt("10MBase-T Half Duplex Value")
                .Help("This must be provided if SAM34_EMAC_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 10Mbps, half duplex setting.");
        }

        if (Sam34EmacAutoneg.Value && Sam34EmacPhysrAltconfig.Value)
        {
            Sam34EmacPhysr100hd = this.Config<Hex>("SAM34_EMAC_PHYSR_100HD")
                .Prompt("100Base-T Half Duplex Value")
                .Help("This must be provided if SAM34_EMAC_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 100Mbps, half duplex setting.");
        }

        if (Sam34EmacAutoneg.Value && Sam34EmacPhysrAltconfig.Value)
        {
            Sam34EmacPhysr10fd = this.Config<Hex>("SAM34_EMAC_PHYSR_10FD")
                .Prompt("10Base-T Full Duplex Value")
                .Help("This must be provided if SAM34_EMAC_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 10Mbps, full duplex setting.");
        }

        if (Sam34EmacAutoneg.Value && Sam34EmacPhysrAltconfig.Value)
        {
            Sam34EmacPhysr100fd = this.Config<Hex>("SAM34_EMAC_PHYSR_100FD")
                .Prompt("100Base-T Full Duplex Value")
                .Help("This must be provided if SAM34_EMAC_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 100Mbps, full duplex setting.");
        }

        Sam34EmacIseth0 = this.Config<bool>("SAM34_EMAC_ISETH0")
            .Default(true);

        if (Symbols.DebugNetInfo.Value)
        {
            Sam34EmacRegdebug = this.Config<bool>("SAM34_EMAC_REGDEBUG")
                .Prompt("Register-Level Debug")
                .Default(false)
                .Help("Enable very low-level register access debug.  Depends on CONFIG_DEBUG_NET_INFO.");
        }
    }
}

internal sealed class Sam34At91sam34HsmciDeviceDriverOptionsMenu : Menu
{
    public Config<bool> Sam34HsmciDma { get; private set; } = null!;
    public Config<bool> Sam34HsmciRdproof { get; private set; } = null!;
    public Config<bool> Sam34HsmciWrproof { get; private set; } = null!;
    public Config<bool> Sam34HsmciXfrdebug { get; private set; } = null!;
    public Config<bool> Sam34HsmciCmddebug { get; private set; } = null!;

    internal Sam34At91sam34HsmciDeviceDriverOptionsMenu() : base("AT91SAM3/4 HSMCI device driver options")
    {
        Sam34HsmciDma = this.Config<bool>("SAM34_HSMCI_DMA")
            .Prompt("Support DMA data transfers")
            .Default(true)
            .Help("Support DMA data transfers.\nEnable SD card DMA data transfers.  This is marginally optional.\nFor most usages, SD accesses will cause data overruns if used without\nDMA.");
        if (Symbols.Sam34HsmciDma.Value)
        {
            Symbols.SdioDma.Value = true;
        }

        Sam34HsmciRdproof = this.Config<bool>("SAM34_HSMCI_RDPROOF")
            .Prompt("Read Proof Enable")
            .Default(false)
            .Help("Enabling Read Proof allows to stop the HSMCI Clock during read\naccess if the internal FIFO is full. This will guarantee data\nintegrity, not bandwidth.");

        Sam34HsmciWrproof = this.Config<bool>("SAM34_HSMCI_WRPROOF")
            .Prompt("Write Proof Enable")
            .Default(false)
            .Help("Enabling Write Proof allows to stop the HSMCI Clock during write\naccess if the internal FIFO is full. This will guarantee data\nintegrity, not bandwidth.");

        if (Symbols.DebugFsInfo.Value)
        {
            Sam34HsmciXfrdebug = this.Config<bool>("SAM34_HSMCI_XFRDEBUG")
                .Prompt("HSMCI transfer debug")
                .Default(false)
                .Help("Enable special debug instrumentation analyze HSMCI data transfers.\nThis logic is as non-invasive as possible:  It samples HSMCI\nregisters at key points in the data transfer and then dumps all of\nthe registers at the end of the transfer.  If DEBUG_DMA is also\nenabled, then DMA register will be collected as well.  Requires also\nDEBUG_FS and CONFIG_DEBUG_INFO.");
        }

        if (Symbols.DebugFsInfo.Value)
        {
            Sam34HsmciCmddebug = this.Config<bool>("SAM34_HSMCI_CMDDEBUG")
                .Prompt("HSMCI command debug")
                .Default(false)
                .Help("Enable special debug instrumentation analyze HSMCI commands. This\nlogic is as non-invasive as possible:  It samples HSMCI registers at\nkey points in the data transfer and then dumps all of the registers\nat the end of the transfer.  If DEBUG_DMA is also enabled, then DMA\nregister will be collected as well.  Requires also DEBUG_FS and\nCONFIG_DEBUG_INFO.");
        }
    }
}

internal sealed class Sam34At91sam34UsbFullSpeedDeviceControllerDriverDcdOptionsMenu : Menu
{
    public Config<bool> Sam34UdpRegdebug { get; private set; } = null!;

    internal Sam34At91sam34UsbFullSpeedDeviceControllerDriverDcdOptionsMenu() : base("AT91SAM3/4 USB Full Speed Device Controller driver (DCD) options")
    {
        if (Symbols.DebugUsbInfo.Value)
        {
            Sam34UdpRegdebug = this.Config<bool>("SAM34_UDP_REGDEBUG")
                .Prompt("Enable low-level UDP register debug")
                .Default(false);
        }
    }
}

internal sealed class Sam34At91sam34TimerCounterOptionsMenu : Menu
{
    public Config<bool> Sam34TcRegdebug { get; private set; } = null!;

    internal Sam34At91sam34TimerCounterOptionsMenu() : base("AT91SAM3/4 Timer/Counter options")
    {
        if (Symbols.DebugTimerInfo.Value)
        {
            Sam34TcRegdebug = this.Config<bool>("SAM34_TC_REGDEBUG")
                .Prompt("Enable low-level timer/counter register debug")
                .Default(false);
        }
    }
}

internal sealed class Sam34At91sam34WatchdogConfigurationMenu : Menu
{
    public Config<bool> WdtEnabledOnReset { get; private set; } = null!;
    public Config<bool> WdtDisableOnReset { get; private set; } = null!;
    public Config<int> WdtTimeout { get; private set; } = null!;
    public Config<int> WdtMintime { get; private set; } = null!;
    public Config<bool> WdtThread { get; private set; } = null!;
    public Config<string> WdtThreadName { get; private set; } = null!;
    public Config<int> WdtThreadInterval { get; private set; } = null!;
    public Config<int> WdtThreadPriority { get; private set; } = null!;
    public Config<int> WdtThreadStacksize { get; private set; } = null!;

    internal Sam34At91sam34WatchdogConfigurationMenu() : base("AT91SAM3/4 Watchdog Configuration")
    {
        WdtEnabledOnReset = this.Config<bool>("WDT_ENABLED_ON_RESET")
            .Prompt("Watchdog Enabled on reset")
            .Default(false)
            .Help("The WDT can be enabled at reset. This is controlled by the WDTAUTO\nfuse. The WDT will be set in basic mode, RCSYS is set as source for\nCLK_CNT, and PSEL will be set to a value giving Tpsel above 100 ms\n(SAM4L)\n\nThis setting informs that start-up logic that the watchdog is\nenabled.");

        if (WdtEnabledOnReset.Value)
        {
            WdtDisableOnReset = this.Config<bool>("WDT_DISABLE_ON_RESET")
                .Prompt("Disable watchdog on reset")
                .Default(false)
                .Help("If the WDT can be enabled at reset then this setting may be used to\nconfigure and disable the watchdog timer very early in the boot\nsequence.");
        }

        if (!WdtDisableOnReset.Value)
        {
            WdtTimeout = this.Config<int>("WDT_TIMEOUT")
                .Prompt("Watchdog Timeout (ms)")
                .Default(5000)
                .Help("Watchdog timeout value in milliseconds.");
        }

        if (!WdtDisableOnReset.Value)
        {
            WdtMintime = this.Config<int>("WDT_MINTIME")
                .Prompt("Watchdog Minimum Time (ms)")
                .Default(2500)
                .Help("Minimum watchdog kick interval");
        }

        if (!WdtDisableOnReset.Value)
        {
            WdtThread = this.Config<bool>("WDT_THREAD", isMenu: true)
                .Prompt("Watchdog Kicker Thread")
                .Default(true);
        }

        if (WdtThread.Value)
        {
            WdtThreadName = this.Config<string>("WDT_THREAD_NAME")
                .Prompt("Watchdog Thread Name")
                .Default("wdog");

            WdtThreadInterval = this.Config<int>("WDT_THREAD_INTERVAL")
                .Prompt("Watchdog Thread Interval (ms)")
                .Default(2500);

            WdtThreadPriority = this.Config<int>("WDT_THREAD_PRIORITY")
                .Prompt("Watchdog Thread Priority")
                .Default(200);

            WdtThreadStacksize = this.Config<int>("WDT_THREAD_STACKSIZE")
                .Prompt("Watchdog Thread Stacksize")
                .Default(1024);
        }
    }
}
