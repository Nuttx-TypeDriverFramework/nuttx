using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Gd32f4;

internal sealed class Gd32f4Menu : Menu
{
    public enum Gd32f4ChipSelection { Gd32f405vg, Gd32f407vg, Gd32f407zk, Gd32f450vk, Gd32f450zk, Gd32f450zi, Gd32f450ik, Gd32f470zk, Gd32f470ik }
    public enum OverrideFlashSizeDesignator { Default, E, G, I, K }
    public enum JtagConfiguration { Disable, FullEnable, NojntrstEnable, SwEnable }
    public Choice<Gd32f4ChipSelection> SelectedGd32f4ChipSelection { get; private set; } = null!;
    public Choice<OverrideFlashSizeDesignator> SelectedOverrideFlashSizeDesignator { get; private set; } = null!;
    public Config<bool> Gd32f4Gd32f4xx { get; private set; } = null!;
    public Config<bool> Gd32f4Gd32f405 { get; private set; } = null!;
    public Config<bool> Gd32f4Gd32f407 { get; private set; } = null!;
    public Config<bool> Gd32f4Gd32f450zI { get; private set; } = null!;
    public Config<bool> Gd32f4Gd32f470zI { get; private set; } = null!;
    public Config<bool> Gd32f4Gd32f450xi { get; private set; } = null!;
    public Config<bool> Gd32f4Gd32f450v { get; private set; } = null!;
    public Config<bool> Gd32f4Gd32f450 { get; private set; } = null!;
    public Config<bool> Gd32f4Gd32f470 { get; private set; } = null!;
    public Config<bool> Gd32f4Dfu { get; private set; } = null!;
    public Gd32f4Gd32PeripheralSupportMenu Gd32PeripheralSupport { get; private set; } = null!;
    public Config<bool> Gd32f4Adc { get; private set; } = null!;
    public Config<bool> Gd32f4Can { get; private set; } = null!;
    public Config<bool> Gd32f4Dac { get; private set; } = null!;
    public Config<bool> Gd32f4Dma { get; private set; } = null!;
    public Config<bool> Gd32f4Exmc { get; private set; } = null!;
    public Config<bool> Gd32f4Ipa { get; private set; } = null!;
    public Config<bool> Gd32f4I2c { get; private set; } = null!;
    public Config<bool> Gd32f4I2s { get; private set; } = null!;
    public Config<bool> Gd32f4Spi { get; private set; } = null!;
    public Config<bool> Gd32f4Timer { get; private set; } = null!;
    public Config<bool> Gd32f4Usart { get; private set; } = null!;
    public Config<bool> Gd32f4Wdgt { get; private set; } = null!;
    public Config<bool> Gd32f4NoextVectors { get; private set; } = null!;
    public Choice<JtagConfiguration> SelectedJtagConfiguration { get; private set; } = null!;
    public Config<bool> Gd32f4DisableIdleSleepDuringDebug { get; private set; } = null!;
    public Config<bool> Gd32f4Forcepower { get; private set; } = null!;
    public Config<bool> ArchBoardGd32f4CustomClockconfig { get; private set; } = null!;
    public Config<bool> Gd32f4Tcmexclude { get; private set; } = null!;
    public Config<bool> Gd32f4TcmProcfs { get; private set; } = null!;
    public Config<bool> Gd32f4ExternalRam { get; private set; } = null!;
    public Gd32f4TimerConfigurationMenu TimerConfiguration { get; private set; } = null!;
    public Gd32f4AdcConfigurationMenu AdcConfiguration { get; private set; } = null!;
    public Gd32f4DacConfigurationMenu DacConfiguration { get; private set; } = null!;
    public Config<bool> Gd32f4UsartRxdma { get; private set; } = null!;
    public Config<bool> Gd32f4Serialdriver { get; private set; } = null!;
    public Config<bool> Gd32f41wiredriver { get; private set; } = null!;
    public Gd32f4UsartConfigurationMenu UsartConfiguration { get; private set; } = null!;
    public Gd32f4I2cConfigurationMenu I2cConfiguration { get; private set; } = null!;
    public Config<bool> Gd32f4HaveRtcCounter { get; private set; } = null!;
    public Config<bool> Gd32f4HaveRtcSubseconds { get; private set; } = null!;
    public Gd32f4RtcConfigurationMenu RtcConfiguration { get; private set; } = null!;
    public Gd32f4SdioConfigurationMenu SdioConfiguration { get; private set; } = null!;
    public Gd32f4SpiConfigurationMenu SpiConfiguration { get; private set; } = null!;
    public Gd32f4I2sConfigurationMenu I2sConfiguration { get; private set; } = null!;
    public Config<bool> Gd32f4Bkpdsram { get; private set; } = null!;
    public Config<int> Gd32f4BkpdsramFiles { get; private set; } = null!;
    public Config<bool> Gd32f4SaveCrashdump { get; private set; } = null!;
    public Gd32f4EthernetMacConfigurationMenu EthernetMacConfiguration { get; private set; } = null!;
    public Config<bool> Gd32f4Usbhost { get; private set; } = null!;
    public Gd32f4UsbFsHostConfigurationMenu UsbFsHostConfiguration { get; private set; } = null!;
    public Gd32f4UsbHsHostConfigurationMenu UsbHsHostConfiguration { get; private set; } = null!;
    public Gd32f4UsbHostDebugConfigurationMenu UsbHostDebugConfiguration { get; private set; } = null!;
    public Config<bool> Gd32f4UsbItrmp { get; private set; } = null!;
    public Gd32f4CanDriverConfigurationMenu CanDriverConfiguration { get; private set; } = null!;
    public Gd32f4TliConfigurationMenu TliConfiguration { get; private set; } = null!;
    public Gd32f4QEncoderDriverMenu QEncoderDriver { get; private set; } = null!;

    internal Gd32f4Menu()
    {
        this.Comment("GD32F4 Configuration Options");

        if (Symbols.ArchChipGd32f4.Value)
        {
            SelectedGd32f4ChipSelection = this.Choice<Gd32f4ChipSelection>(choice =>
            {
                choice.Prompt("GD32F4 Chip Selection");
                choice.Default(Gd32f4ChipSelection.Gd32f450zk);

                choice.Option(Gd32f4ChipSelection.Gd32f405vg, "ARCH_CHIP_GD32F405VG", "GD32F405VG")
                    .Help("GD32 F4 Cortex M4, 1024 Kb FLASH, 192 Kb SRAM");
                if (choice.Is(Gd32f4ChipSelection.Gd32f405vg))
                {
                    Symbols.Gd32f4Gd32f4xx.Value = true;
                    Symbols.Gd32f4Gd32f405.Value = true;
                }

                choice.Option(Gd32f4ChipSelection.Gd32f407vg, "ARCH_CHIP_GD32F407VG", "GD32F407VG")
                    .Help("GD32 F4 Cortex M4, 1024 Kb FLASH, 192 Kb SRAM");
                if (choice.Is(Gd32f4ChipSelection.Gd32f407vg))
                {
                    Symbols.Gd32f4Gd32f4xx.Value = true;
                    Symbols.Gd32f4Gd32f407.Value = true;
                }

                choice.Option(Gd32f4ChipSelection.Gd32f407zk, "ARCH_CHIP_GD32F407ZK", "GD32F450ZK")
                    .Help("GD32 F4 Cortex M4, 3072 Kb FLASH, 256 Kb SRAM");
                if (choice.Is(Gd32f4ChipSelection.Gd32f407zk))
                {
                    Symbols.Gd32f4Gd32f4xx.Value = true;
                    Symbols.Gd32f4Gd32f407.Value = true;
                }

                choice.Option(Gd32f4ChipSelection.Gd32f450vk, "ARCH_CHIP_GD32F450VK", "GD32F450VK")
                    .Help("GD32 F4 Cortex M4, 3072 Kb FLASH, 192 Kb SRAM");
                if (choice.Is(Gd32f4ChipSelection.Gd32f450vk))
                {
                    Symbols.Gd32f4Gd32f4xx.Value = true;
                    Symbols.Gd32f4Gd32f450v.Value = true;
                }

                choice.Option(Gd32f4ChipSelection.Gd32f450zk, "ARCH_CHIP_GD32F450ZK", "GD32F450ZK")
                    .Help("GD32 F4 Cortex M4, 3072 Kb FLASH, 256 Kb SRAM");
                if (choice.Is(Gd32f4ChipSelection.Gd32f450zk))
                {
                    Symbols.Gd32f4Gd32f4xx.Value = true;
                    Symbols.Gd32f4Gd32f450zI.Value = true;
                }

                choice.Option(Gd32f4ChipSelection.Gd32f450zi, "ARCH_CHIP_GD32F450ZI", "GD32F450ZI");
                if (choice.Is(Gd32f4ChipSelection.Gd32f450zi))
                {
                    Symbols.Gd32f4Gd32f4xx.Value = true;
                    Symbols.Gd32f4Gd32f450zI.Value = true;
                    Symbols.Gd32f4Gd32f450xi.Value = true;
                }

                choice.Option(Gd32f4ChipSelection.Gd32f450ik, "ARCH_CHIP_GD32F450IK", "GD32F450IK")
                    .Help("GD32 F4 Cortex M4, 3072 Kb FLASH, 256 Kb SRAM");
                if (choice.Is(Gd32f4ChipSelection.Gd32f450ik))
                {
                    Symbols.Gd32f4Gd32f4xx.Value = true;
                    Symbols.Gd32f4Gd32f450zI.Value = true;
                }

                choice.Option(Gd32f4ChipSelection.Gd32f470zk, "ARCH_CHIP_GD32F470ZK", "GD32F470ZK")
                    .Help("GD32 F4 Cortex M4, 3072 Kb FLASH, 256 Kb SRAM");
                if (choice.Is(Gd32f4ChipSelection.Gd32f470zk))
                {
                    Symbols.Gd32f4Gd32f4xx.Value = true;
                    Symbols.Gd32f4Gd32f470zI.Value = true;
                }

                choice.Option(Gd32f4ChipSelection.Gd32f470ik, "ARCH_CHIP_GD32F470IK", "GD32F470IK")
                    .Help("GD32 F4 Cortex M4, 3072 Kb FLASH, 256 Kb SRAM");
                if (choice.Is(Gd32f4ChipSelection.Gd32f470ik))
                {
                    Symbols.Gd32f4Gd32f4xx.Value = true;
                    Symbols.Gd32f4Gd32f470zI.Value = true;
                }
            });
        }

        if (Symbols.ArchChipGd32f4.Value)
        {
            SelectedOverrideFlashSizeDesignator = this.Choice<OverrideFlashSizeDesignator>(choice =>
            {
                choice.Prompt("Override Flash Size Designator");
                choice.Default(OverrideFlashSizeDesignator.Default);
                choice.Help("GD32F4 series parts numbering (sans the package type)\nends with a number or letter that designates the FLASH size.\n\n                Designator  Size in KiB\n                   E    512\n                   G    1024\n                   I    2048\n                   K    3072\n\nThis configuration option defaults to using the configuration based\non that designator or the default smaller size if there is no last\ncharacter designator is present in the GD32F4 Chip Selection.\n\nExamples:\n   If the GD32F407VE is chosen, the Flash configuration would be\n   'E', if a variant of the part with a 2048 KiB Flash is released\n   in the future one could simply select the 'I' designator here.\n\n   If an GD32F450xx or  Series parts is chosen the default Flash\n   configuration will be 'E' and can be set herein to 'K' to choose\n   the larger FLASH part.");

                choice.Option(OverrideFlashSizeDesignator.Default, "GD32F4_FLASH_CONFIG_DEFAULT", "Default");

                choice.Option(OverrideFlashSizeDesignator.E, "GD32F4_FLASH_CONFIG_E", "E 512KiB");

                choice.Option(OverrideFlashSizeDesignator.G, "GD32F4_FLASH_CONFIG_G", "G 1024KiB");

                choice.Option(OverrideFlashSizeDesignator.I, "GD32F4_FLASH_CONFIG_I", "I 2048KiB");

                choice.Option(OverrideFlashSizeDesignator.K, "GD32F4_FLASH_CONFIG_K", "K 3072KiB");
            });
        }

        Gd32f4Gd32f4xx = this.Config<bool>("GD32F4_GD32F4XX")
            .Default(false);
        if (Symbols.Gd32f4Gd32f4xx.Value)
        {
            Symbols.ArchHaveFpu.Value = true;
            Symbols.Gd32f4HaveTcm.Value = true;
            Symbols.Gd32f4HaveOverdrive.Value = true;
            Symbols.Gd32f4HaveExmc.Value = true;
        }

        Gd32f4Gd32f405 = this.Config<bool>("GD32F4_GD32F405")
            .Default(false);

        Gd32f4Gd32f407 = this.Config<bool>("GD32F4_GD32F407")
            .Default(false);
        if (Symbols.Gd32f4Gd32f407.Value)
        {
            Symbols.Gd32f4HaveEnetmac.Value = true;
        }

        Gd32f4Gd32f450zI = this.Config<bool>("GD32F4_GD32F450Z_I")
            .Default(false);
        if (Symbols.Gd32f4Gd32f450zI.Value)
        {
            Symbols.Gd32f4Gd32f450.Value = true;
            Symbols.Gd32f4HaveSpi5.Value = true;
        }

        Gd32f4Gd32f470zI = this.Config<bool>("GD32F4_GD32F470Z_I")
            .Default(false);
        if (Symbols.Gd32f4Gd32f470zI.Value)
        {
            Symbols.Gd32f4Gd32f470.Value = true;
            Symbols.Gd32f4HaveSpi5.Value = true;
            Symbols.Gd32f4HaveSdio.Raw = "y";
        }

        Gd32f4Gd32f450xi = this.Config<bool>("GD32F4_GD32F450XI")
            .Default(false);

        Gd32f4Gd32f450v = this.Config<bool>("GD32F4_GD32F450V")
            .Default(false);
        if (Symbols.Gd32f4Gd32f450v.Value)
        {
            Symbols.Gd32f4Gd32f450.Value = true;
        }

        Gd32f4Gd32f450 = this.Config<bool>("GD32F4_GD32F450")
            .Default(false);
        if (Symbols.Gd32f4Gd32f450.Value)
        {
            Symbols.Gd32f4HaveEnetmac.Value = true;
            Symbols.Gd32f4HaveIpa.Value = true;
            Symbols.Gd32f4HaveSpi3.Value = true;
            Symbols.Gd32f4HaveSpi4.Value = true;
            Symbols.Gd32f4HaveTli.Value = true;
            Symbols.Gd32f4HaveUart6.Value = true;
            Symbols.Gd32f4HaveUart7.Value = true;
        }

        Gd32f4Gd32f470 = this.Config<bool>("GD32F4_GD32F470")
            .Default(false);
        if (Symbols.Gd32f4Gd32f470.Value)
        {
            Symbols.Gd32f4HaveEnetmac.Value = true;
            Symbols.Gd32f4HaveIpa.Value = true;
            Symbols.Gd32f4HaveSpi3.Value = true;
            Symbols.Gd32f4HaveSpi4.Value = true;
            Symbols.Gd32f4HaveTli.Value = true;
            Symbols.Gd32f4HaveUart6.Value = true;
            Symbols.Gd32f4HaveUart7.Value = true;
        }

        if (!Symbols.Gd32f4Valueline.Raw)
        {
            Gd32f4Dfu = this.Config<bool>("GD32F4_DFU")
                .Prompt("DFU bootloader")
                .Default(false)
                .Help("Configure and position code for use with the GD MCU DFU bootloader.  Do\nnot select this option if you will load code using JTAG/SWM.");
        }

        Gd32PeripheralSupport = this.Add(new Gd32f4Gd32PeripheralSupportMenu());

        Gd32f4Adc = this.Config<bool>("GD32F4_ADC")
            .Default(false);

        Gd32f4Can = this.Config<bool>("GD32F4_CAN")
            .Default(false);

        Gd32f4Dac = this.Config<bool>("GD32F4_DAC")
            .Default(false);

        Gd32f4Dma = this.Config<bool>("GD32F4_DMA")
            .Default(false);

        Gd32f4Exmc = this.Config<bool>("GD32F4_EXMC")
            .Default(false);

        Gd32f4Ipa = this.Config<bool>("GD32F4_IPA")
            .Default(false);

        Gd32f4I2c = this.Config<bool>("GD32F4_I2C")
            .Default(false);

        Gd32f4I2s = this.Config<bool>("GD32F4_I2S")
            .Default(false);

        Gd32f4Spi = this.Config<bool>("GD32F4_SPI")
            .Default(false);

        Gd32f4Timer = this.Config<bool>("GD32F4_TIMER")
            .Default(false);

        Gd32f4Usart = this.Config<bool>("GD32F4_USART")
            .Default(false);

        Gd32f4Wdgt = this.Config<bool>("GD32F4_WDGT")
            .Default(false);

        Gd32f4NoextVectors = this.Config<bool>("GD32F4_NOEXT_VECTORS")
            .Prompt("Disable the ARMv7-M EXT vectors")
            .Default(false)
            .Help("Sometimes you may not need any Vector support beyond SysTick\nand wish to save memory. This applies only to ARMv7-M architectures.");

        SelectedJtagConfiguration = this.Choice<JtagConfiguration>(choice =>
        {
            choice.Prompt("JTAG Configuration");
            choice.Default(JtagConfiguration.Disable);
            choice.Help("JTAG Enable settings (by default JTAG-DP and SW-DP are disabled)");

            choice.Option(JtagConfiguration.Disable, "GD32F4_JTAG_DISABLE", "Disable all JTAG clocking");

            choice.Option(JtagConfiguration.FullEnable, "GD32F4_JTAG_FULL_ENABLE", "Enable full SWJ (JTAG-DP + SW-DP)");

            choice.Option(JtagConfiguration.NojntrstEnable, "GD32F4_JTAG_NOJNTRST_ENABLE", "Enable full SWJ (JTAG-DP + SW-DP) but without JNTRST");

            choice.Option(JtagConfiguration.SwEnable, "GD32F4_JTAG_SW_ENABLE", "Set JTAG-DP disabled and SW-DP enabled");
        });

        Gd32f4DisableIdleSleepDuringDebug = this.Config<bool>("GD32F4_DISABLE_IDLE_SLEEP_DURING_DEBUG")
            .Prompt("Disable IDLE Sleep (WFI) in debug mode")
            .Default(false)
            .Help("In debug configuration, disables the WFI instruction in the IDLE loop\nto prevent the JTAG from disconnecting.");

        Gd32f4Forcepower = this.Config<bool>("GD32F4_FORCEPOWER")
            .Prompt("Force power")
            .Default(false)
            .Help("Timer and I2C devices may need to the following to force power to be applied\nunconditionally at power up.  (Otherwise, the device is powered when it is\ninitialized).");

        ArchBoardGd32f4CustomClockconfig = this.Config<bool>("ARCH_BOARD_GD32F4_CUSTOM_CLOCKCONFIG")
            .Prompt("Custom clock configuration")
            .Default(false)
            .Help("Enables special, board-specific GD32F4 clock configuration.");

        if (Symbols.Gd32f4HaveTcm.Value)
        {
            Gd32f4Tcmexclude = this.Config<bool>("GD32F4_TCMEXCLUDE")
                .Prompt("Exclude TCM SRAM from the heap")
                .Default(static () => Symbols.ArchDma.Value || Symbols.LibcArchElf.Value)
                .Help("Exclude TCM SRAM from the HEAP because it cannot be used for DMA\nand it appears to be impossible to execute ELF modules from TCM\nRAM.");
        }

        if (!Symbols.DisableMountpoint.Value && Symbols.FsProcfs.Value && Symbols.FsProcfsRegister.Value)
        {
            Gd32f4TcmProcfs = this.Config<bool>("GD32F4_TCM_PROCFS")
                .Prompt("TCM PROCFS support")
                .Default(false)
                .Help("Select to build in support for /proc/tcm.  Reading from /proc/tcm\nwill provide statistics about TCM memory use similar to what you\nwould get from mallinfo() for the user heap.");
        }

        if (Symbols.Gd32f4Exmc.Value)
        {
            Gd32f4ExternalRam = this.Config<bool>("GD32F4_EXTERNAL_RAM")
                .Prompt("External RAM on EXMC")
                .Default(false)
                .Help("In addition to internal SRAM, external RAM may be available through the EXMC.");
            if (Symbols.Gd32f4ExternalRam.Value)
            {
                Symbols.ArchHaveHeap2.Value = true;
            }
        }

        if (Gd32f4Timer.Value)
        {
            TimerConfiguration = this.Add(new Gd32f4TimerConfigurationMenu());
        }

        if (Gd32f4Adc.Value)
        {
            AdcConfiguration = this.Add(new Gd32f4AdcConfigurationMenu());
        }

        if (Gd32f4Dac.Value)
        {
            DacConfiguration = this.Add(new Gd32f4DacConfigurationMenu());
        }

        Gd32f4UsartRxdma = this.Config<bool>("GD32F4_USART_RXDMA")
            .Default(false);

        Gd32f4Serialdriver = this.Config<bool>("GD32F4_SERIALDRIVER")
            .Default(false);

        Gd32f41wiredriver = this.Config<bool>("GD32F4_1WIREDRIVER")
            .Default(false);

        if (Gd32f4Usart.Value)
        {
            UsartConfiguration = this.Add(new Gd32f4UsartConfigurationMenu());
        }

        if (Gd32f4I2c.Value)
        {
            I2cConfiguration = this.Add(new Gd32f4I2cConfigurationMenu());
        }

        Gd32f4HaveRtcCounter = this.Config<bool>("GD32F4_HAVE_RTC_COUNTER")
            .Default(false);

        Gd32f4HaveRtcSubseconds = this.Config<bool>("GD32F4_HAVE_RTC_SUBSECONDS")
            .Default(false);
        if (Symbols.Gd32f4HaveRtcSubseconds.Value)
        {
            Symbols.ArchHaveRtcSubseconds.Value = true;
        }

        if (Symbols.Gd32f4Rtc.Value)
        {
            RtcConfiguration = this.Add(new Gd32f4RtcConfigurationMenu());
        }

        if (Symbols.Gd32f4Sdio.Value)
        {
            SdioConfiguration = this.Add(new Gd32f4SdioConfigurationMenu());
        }

        if (Gd32f4Spi.Value)
        {
            SpiConfiguration = this.Add(new Gd32f4SpiConfigurationMenu());
        }

        if (Symbols.Gd32f4I2s1.Value || Symbols.Gd32f4I2s2.Value)
        {
            I2sConfiguration = this.Add(new Gd32f4I2sConfigurationMenu());
        }

        if (Symbols.Gd32f4Bkpsram.Value)
        {
            Gd32f4Bkpdsram = this.Config<bool>("GD32F4_BKPDSRAM")
                .Prompt("Backup domain SRAM File Support")
                .Default(false);
        }

        if (Symbols.Gd32f4Bkpsram.Value)
        {
            Gd32f4BkpdsramFiles = this.Config<int>("GD32F4_BKPDSRAM_FILES")
                .Prompt("Max Files to support in Backup domain SRAM")
                .Default(4);
        }

        if (Symbols.Gd32f4Bkpsram.Value)
        {
            Gd32f4SaveCrashdump = this.Config<bool>("GD32F4_SAVE_CRASHDUMP")
                .Prompt("Enable Saving Panic to Backup domain SRAM")
                .Default(false);
        }

        if (Symbols.Gd32f4Enetmac.Value)
        {
            EthernetMacConfiguration = this.Add(new Gd32f4EthernetMacConfigurationMenu());
        }

        if (Symbols.Gd32f4Otgfs.Raw | Symbols.Gd32f4Otghs.Raw)
        {
            Gd32f4Usbhost = this.Config<bool>("GD32F4_USBHOST")
                .Prompt("Enable USB Host Support")
                .Default(false);
            if (Symbols.Gd32f4Usbhost.Value)
            {
                Symbols.Usbhost.Value = true;
            }
        }

        if (Symbols.Gd32f4Otgfs.Raw & (RuleValue)(Gd32f4Usbhost.Value))
        {
            UsbFsHostConfiguration = this.Add(new Gd32f4UsbFsHostConfigurationMenu());
        }

        if (Symbols.Gd32f4Otghs.Raw & (RuleValue)(Gd32f4Usbhost.Value))
        {
            UsbHsHostConfiguration = this.Add(new Gd32f4UsbHsHostConfigurationMenu());
        }

        if (Gd32f4Usbhost.Value)
        {
            UsbHostDebugConfiguration = this.Add(new Gd32f4UsbHostDebugConfigurationMenu());
        }

        this.Comment("USB Device Configuration");

        if (Symbols.Gd32f4Usb.Raw & (RuleValue)(Gd32f4Gd32f4xx.Value))
        {
            Gd32f4UsbItrmp = this.Config<bool>("GD32F4_USB_ITRMP")
                .Prompt("Re-map USB interrupt")
                .Default(static () => Symbols.Gd32f4Can1.Value)
                .Help("The legacy USB in the F1 series shared interrupt lines with USB\ndevice and CAN1.  In the F3 series, a hardware options was added to\neither retain the legacy F1 behavior or to map the USB interrupts to\ntheir own dedicated vectors.  The option is available only for the\nF3 family and selects the use of the dedicated USB interrupts.");
        }

        if (Gd32f4Can.Value)
        {
            CanDriverConfiguration = this.Add(new Gd32f4CanDriverConfigurationMenu());
        }

        if (Symbols.Gd32f4Tli.Value)
        {
            if (Symbols.Gd32f4Tli.Value)
            {
                TliConfiguration = this.Add(new Gd32f4TliConfigurationMenu());
            }
        }

        if (Symbols.SensorsQencoder.Value)
        {
            if (Symbols.Gd32f4Timer0.Value || Symbols.Gd32f4Timer1.Value || Symbols.Gd32f4Timer2.Value || Symbols.Gd32f4Timer3.Value || Symbols.Gd32f4Timer4.Value || Symbols.Gd32f4Timer7.Value)
            {
                QEncoderDriver = this.Add(new Gd32f4QEncoderDriverMenu());
            }
        }
    }
}

internal sealed class Gd32f4Gd32PeripheralSupportMenu : Menu
{
    public Config<bool> Gd32f4HaveOverdrive { get; private set; } = null!;
    public Config<bool> Gd32f4HaveEnetmac { get; private set; } = null!;
    public Config<bool> Gd32f4HaveExmc { get; private set; } = null!;
    public Config<bool> Gd32f4HaveIpa { get; private set; } = null!;
    public Config<bool> Gd32f4HaveSpi3 { get; private set; } = null!;
    public Config<bool> Gd32f4HaveSpi4 { get; private set; } = null!;
    public Config<bool> Gd32f4HaveSpi5 { get; private set; } = null!;
    public Config<bool> Gd32f4HaveUart6 { get; private set; } = null!;
    public Config<bool> Gd32f4HaveUart7 { get; private set; } = null!;
    public Config<bool> Gd32f4HaveTcm { get; private set; } = null!;
    public Config<bool> Gd32f4HaveTli { get; private set; } = null!;
    public Config<bool> Gd32f4Adc0 { get; private set; } = null!;
    public Config<bool> Gd32f4Adc1 { get; private set; } = null!;
    public Config<bool> Gd32f4Adc2 { get; private set; } = null!;
    public Config<bool> Gd32f4Bkpsram { get; private set; } = null!;
    public Config<bool> Gd32f4Can0 { get; private set; } = null!;
    public Config<bool> Gd32f4Can1 { get; private set; } = null!;
    public Config<bool> Gd32f4Crc { get; private set; } = null!;
    public Config<bool> Gd32f4Ctc { get; private set; } = null!;
    public Config<bool> Gd32f4Dac0 { get; private set; } = null!;
    public Config<bool> Gd32f4Dac1 { get; private set; } = null!;
    public Config<bool> Gd32f4Dbg { get; private set; } = null!;
    public Config<bool> Gd32f4Dci { get; private set; } = null!;
    public Config<bool> Gd32f4Dma0 { get; private set; } = null!;
    public Config<bool> Gd32f4Dma1 { get; private set; } = null!;
    public Config<bool> Gd32f4Enetmac { get; private set; } = null!;
    public Config<bool> Gd32f4Exmc { get; private set; } = null!;
    public Config<bool> Gd32f4Fmc { get; private set; } = null!;
    public Config<bool> Gd32f4Progmem { get; private set; } = null!;
    public Config<bool> Gd32f4Mtd { get; private set; } = null!;
    public Config<bool> Gd32f4Fwdgt { get; private set; } = null!;
    public Config<bool> Gd32f4Ipa { get; private set; } = null!;
    public Config<bool> Gd32f4Iref { get; private set; } = null!;
    public Config<bool> Gd32f4I2c0 { get; private set; } = null!;
    public Config<bool> Gd32f4I2c1 { get; private set; } = null!;
    public Config<bool> Gd32f4I2c2 { get; private set; } = null!;
    public Config<bool> Gd32f4I2s1 { get; private set; } = null!;
    public Config<bool> Gd32f4I2s2 { get; private set; } = null!;
    public Config<bool> Gd32f4Rtc { get; private set; } = null!;
    public Config<bool> Gd32f4Pmu { get; private set; } = null!;
    public Config<bool> Gd32f4Sdio { get; private set; } = null!;
    public Config<bool> Gd32f4Spi0 { get; private set; } = null!;
    public Config<bool> Gd32f4Spi1 { get; private set; } = null!;
    public Config<bool> Gd32f4Spi2 { get; private set; } = null!;
    public Config<bool> Gd32f4Spi3 { get; private set; } = null!;
    public Config<bool> Gd32f4Spi4 { get; private set; } = null!;
    public Config<bool> Gd32f4Spi5 { get; private set; } = null!;
    public Config<bool> Gd32f4Syscfg { get; private set; } = null!;
    public Config<bool> Gd32f4Tcmsram { get; private set; } = null!;
    public Config<bool> Gd32f4Timer0 { get; private set; } = null!;
    public Config<bool> Gd32f4Timer1 { get; private set; } = null!;
    public Config<bool> Gd32f4Timer2 { get; private set; } = null!;
    public Config<bool> Gd32f4Timer3 { get; private set; } = null!;
    public Config<bool> Gd32f4Timer4 { get; private set; } = null!;
    public Config<bool> Gd32f4Timer5 { get; private set; } = null!;
    public Config<bool> Gd32f4Timer6 { get; private set; } = null!;
    public Config<bool> Gd32f4Timer7 { get; private set; } = null!;
    public Config<bool> Gd32f4Timer8 { get; private set; } = null!;
    public Config<bool> Gd32f4Timer9 { get; private set; } = null!;
    public Config<bool> Gd32f4Timer10 { get; private set; } = null!;
    public Config<bool> Gd32f4Timer11 { get; private set; } = null!;
    public Config<bool> Gd32f4Timer12 { get; private set; } = null!;
    public Config<bool> Gd32f4Timer13 { get; private set; } = null!;
    public Config<bool> Gd32f4Tli { get; private set; } = null!;
    public Config<bool> Gd32f4Trng { get; private set; } = null!;
    public Config<bool> Gd32f4Usart0 { get; private set; } = null!;
    public Config<bool> Gd32f4Usart1 { get; private set; } = null!;
    public Config<bool> Gd32f4Usart2 { get; private set; } = null!;
    public Config<bool> Gd32f4Uart3 { get; private set; } = null!;
    public Config<bool> Gd32f4Uart4 { get; private set; } = null!;
    public Config<bool> Gd32f4Usart5 { get; private set; } = null!;
    public Config<bool> Gd32f4Uart6 { get; private set; } = null!;
    public Config<bool> Gd32f4Uart7 { get; private set; } = null!;
    public Config<bool> Gd32f4Usbfs { get; private set; } = null!;
    public Config<bool> Gd32f4Usbhs { get; private set; } = null!;
    public Config<bool> Gd32f4Wwdgt { get; private set; } = null!;

    internal Gd32f4Gd32PeripheralSupportMenu() : base("GD32 Peripheral Support")
    {
        Gd32f4HaveOverdrive = this.Config<bool>("GD32F4_HAVE_OVERDRIVE")
            .Default(false);

        Gd32f4HaveEnetmac = this.Config<bool>("GD32F4_HAVE_ENETMAC")
            .Default(false);

        Gd32f4HaveExmc = this.Config<bool>("GD32F4_HAVE_EXMC")
            .Default(false);

        Gd32f4HaveIpa = this.Config<bool>("GD32F4_HAVE_IPA")
            .Default(false);

        Gd32f4HaveSpi3 = this.Config<bool>("GD32F4_HAVE_SPI3")
            .Default(false);

        Gd32f4HaveSpi4 = this.Config<bool>("GD32F4_HAVE_SPI4")
            .Default(false);

        Gd32f4HaveSpi5 = this.Config<bool>("GD32F4_HAVE_SPI5")
            .Default(false);

        Gd32f4HaveUart6 = this.Config<bool>("GD32F4_HAVE_UART6")
            .Default(false);

        Gd32f4HaveUart7 = this.Config<bool>("GD32F4_HAVE_UART7")
            .Default(false);

        Gd32f4HaveTcm = this.Config<bool>("GD32F4_HAVE_TCM")
            .Default(false);

        Gd32f4HaveTli = this.Config<bool>("GD32F4_HAVE_TLI")
            .Default(false);

        Gd32f4Adc0 = this.Config<bool>("GD32F4_ADC0")
            .Prompt("ADC0")
            .Default(false);
        if (Symbols.Gd32f4Adc0.Value)
        {
            Symbols.Gd32f4Adc.Value = true;
            if (Symbols.Gd32f4Dma1.Value)
            {
                Symbols.Gd32f4HaveAdc0Dma.Raw = "y";
            }
        }

        Gd32f4Adc1 = this.Config<bool>("GD32F4_ADC1")
            .Prompt("ADC1")
            .Default(false);
        if (Symbols.Gd32f4Adc1.Value)
        {
            Symbols.Gd32f4Adc.Value = true;
            if (Symbols.Gd32f4Dma1.Value)
            {
                Symbols.Gd32f4HaveAdc1Dma.Raw = "y";
            }
        }

        Gd32f4Adc2 = this.Config<bool>("GD32F4_ADC2")
            .Prompt("ADC2")
            .Default(false);
        if (Symbols.Gd32f4Adc2.Value)
        {
            Symbols.Gd32f4Adc.Value = true;
            if (Symbols.Gd32f4Dma1.Value)
            {
                Symbols.Gd32f4HaveAdc2Dma.Raw = "y";
            }
        }

        Gd32f4Bkpsram = this.Config<bool>("GD32F4_BKPSRAM")
            .Prompt("Enable BKP SRAM Domain")
            .Default(false);

        Gd32f4Can0 = this.Config<bool>("GD32F4_CAN0")
            .Prompt("CAN0")
            .Default(false);
        if (Symbols.Gd32f4Can0.Value)
        {
            Symbols.Can.Value = true;
            Symbols.Gd32f4Can.Value = true;
        }

        Gd32f4Can1 = this.Config<bool>("GD32F4_CAN1")
            .Prompt("CAN1")
            .Default(false);
        if (Symbols.Gd32f4Can1.Value)
        {
            Symbols.Can.Value = true;
            Symbols.Gd32f4Can.Value = true;
        }

        Gd32f4Crc = this.Config<bool>("GD32F4_CRC")
            .Prompt("CRC")
            .Default(false);

        Gd32f4Ctc = this.Config<bool>("GD32F4_CTC")
            .Prompt("CTC")
            .Default(false);

        Gd32f4Dac0 = this.Config<bool>("GD32F4_DAC0")
            .Prompt("DAC0")
            .Default(false);
        if (Symbols.Gd32f4Dac0.Value)
        {
            Symbols.Gd32f4Dac.Value = true;
        }

        Gd32f4Dac1 = this.Config<bool>("GD32F4_DAC1")
            .Prompt("DAC1")
            .Default(false);
        if (Symbols.Gd32f4Dac1.Value)
        {
            Symbols.Gd32f4Dac.Value = true;
        }

        Gd32f4Dbg = this.Config<bool>("GD32F4_DBG")
            .Prompt("DBG")
            .Default(false);

        Gd32f4Dci = this.Config<bool>("GD32F4_DCI")
            .Prompt("DCI")
            .Default(false);

        Gd32f4Dma0 = this.Config<bool>("GD32F4_DMA0")
            .Prompt("DMA0")
            .Default(false);
        if (Symbols.Gd32f4Dma0.Value)
        {
            Symbols.Gd32f4Dma.Value = true;
            Symbols.ArchDma.Value = true;
        }

        Gd32f4Dma1 = this.Config<bool>("GD32F4_DMA1")
            .Prompt("DMA1")
            .Default(false);
        if (Symbols.Gd32f4Dma1.Value)
        {
            Symbols.Gd32f4Dma.Value = true;
            Symbols.ArchDma.Value = true;
        }

        if (Gd32f4HaveEnetmac.Value)
        {
            Gd32f4Enetmac = this.Config<bool>("GD32F4_ENETMAC")
                .Prompt("Ethernet MAC")
                .Default(false);
            if (Symbols.Gd32f4Enetmac.Value)
            {
                Symbols.Netdevices.Value = true;
                Symbols.ArchHavePhy.Value = true;
            }
        }

        if (Gd32f4HaveExmc.Value)
        {
            Gd32f4Exmc = this.Config<bool>("GD32F4_EXMC")
                .Prompt("EXMC")
                .Default(false);
        }

        Gd32f4Fmc = this.Config<bool>("GD32F4_FMC")
            .Prompt("FMC")
            .Default(false);

        if (Gd32f4Fmc.Value)
        {
            Gd32f4Progmem = this.Config<bool>("GD32F4_PROGMEM")
                .Prompt("PROGMEM")
                .Default(false)
                .Help("Use a part of GD32F4xx's internal flash memory as a\nMemory-Technology-Device (MTD).");
            if (Symbols.Gd32f4Progmem.Value)
            {
                Symbols.ArchHaveProgmem.Value = true;
                Symbols.MtdProgmem.Value = true;
            }
        }

        if (Gd32f4Fmc.Value)
        {
            Gd32f4Mtd = this.Config<bool>("GD32F4_MTD")
                .Prompt("MTD driver")
                .Default(false)
                .Help("Initialize an MTD driver for the GD32F4xx on chip Flash, which will\nadd an entry at /dev for application access from userspace.");
            if (Symbols.Gd32f4Mtd.Value)
            {
                Symbols.Mtd.Value = true;
                Symbols.MtdByteWrite.Value = true;
            }
        }

        Gd32f4Fwdgt = this.Config<bool>("GD32F4_FWDGT")
            .Prompt("FWDGT")
            .Default(false);
        if (Symbols.Gd32f4Fwdgt.Value)
        {
            Symbols.Gd32f4Wdgt.Value = true;
            Symbols.Watchdog.Value = true;
        }

        if (Gd32f4HaveIpa.Value)
        {
            Gd32f4Ipa = this.Config<bool>("GD32F4_IPA")
                .Prompt("IPA")
                .Default(false);
        }

        Gd32f4Iref = this.Config<bool>("GD32F4_IREF")
            .Prompt("IREF")
            .Default(false);

        Gd32f4I2c0 = this.Config<bool>("GD32F4_I2C0")
            .Prompt("I2C0")
            .Default(false);
        if (Symbols.Gd32f4I2c0.Value)
        {
            Symbols.Gd32f4I2c.Value = true;
        }

        Gd32f4I2c1 = this.Config<bool>("GD32F4_I2C1")
            .Prompt("I2C1")
            .Default(false);
        if (Symbols.Gd32f4I2c1.Value)
        {
            Symbols.Gd32f4I2c.Value = true;
        }

        Gd32f4I2c2 = this.Config<bool>("GD32F4_I2C2")
            .Prompt("I2C2")
            .Default(false);
        if (Symbols.Gd32f4I2c2.Value)
        {
            Symbols.Gd32f4I2c.Value = true;
        }

        Gd32f4I2s1 = this.Config<bool>("GD32F4_I2S1")
            .Prompt("I2S1")
            .Default(false);
        if (Symbols.Gd32f4I2s1.Value)
        {
            Symbols.Spi.Value = true;
            Symbols.Gd32f4I2s.Value = true;
        }

        Gd32f4I2s2 = this.Config<bool>("GD32F4_I2S2")
            .Prompt("I2S2")
            .Default(false);
        if (Symbols.Gd32f4I2s2.Value)
        {
            Symbols.Spi.Value = true;
            Symbols.Gd32f4I2s.Value = true;
        }

        Gd32f4Rtc = this.Config<bool>("GD32F4_RTC")
            .Prompt("RTC")
            .Default(false);

        Gd32f4Pmu = this.Config<bool>("GD32F4_PMU")
            .Prompt("PMU")
            .Default(false);

        Gd32f4Sdio = this.Config<bool>("GD32F4_SDIO")
            .Prompt("SDIO")
            .Default(false);
        if (Symbols.Gd32f4Sdio.Value)
        {
            Symbols.ArchHaveSdio.Value = true;
            Symbols.ArchHaveSdiowaitWrcomplete.Value = true;
            Symbols.ArchHaveSdioPreflight.Value = true;
        }

        Gd32f4Spi0 = this.Config<bool>("GD32F4_SPI0")
            .Prompt("SPI0")
            .Default(false);
        if (Symbols.Gd32f4Spi0.Value)
        {
            Symbols.Spi.Value = true;
            Symbols.Gd32f4Spi.Value = true;
        }

        Gd32f4Spi1 = this.Config<bool>("GD32F4_SPI1")
            .Prompt("SPI1")
            .Default(false);
        if (Symbols.Gd32f4Spi1.Value)
        {
            Symbols.Spi.Value = true;
            Symbols.Gd32f4Spi.Value = true;
        }

        Gd32f4Spi2 = this.Config<bool>("GD32F4_SPI2")
            .Prompt("SPI2")
            .Default(false);
        if (Symbols.Gd32f4Spi2.Value)
        {
            Symbols.Spi.Value = true;
            Symbols.Gd32f4Spi.Value = true;
        }

        if (Gd32f4HaveSpi3.Value)
        {
            Gd32f4Spi3 = this.Config<bool>("GD32F4_SPI3")
                .Prompt("SPI3")
                .Default(false);
            if (Symbols.Gd32f4Spi3.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.Gd32f4Spi.Value = true;
            }
        }

        if (Gd32f4HaveSpi4.Value)
        {
            Gd32f4Spi4 = this.Config<bool>("GD32F4_SPI4")
                .Prompt("SPI4")
                .Default(false);
            if (Symbols.Gd32f4Spi4.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.Gd32f4Spi.Value = true;
            }
        }

        if (Gd32f4HaveSpi5.Value)
        {
            Gd32f4Spi5 = this.Config<bool>("GD32F4_SPI5")
                .Prompt("SPI5")
                .Default(false);
            if (Symbols.Gd32f4Spi5.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.Gd32f4Spi.Value = true;
            }
        }

        Gd32f4Syscfg = this.Config<bool>("GD32F4_SYSCFG")
            .Prompt("SYSCFG")
            .Default(true);

        Gd32f4Tcmsram = this.Config<bool>("GD32F4_TCMSRAM")
            .Prompt("CMD/DATA TCMSRAM")
            .Default(false);

        Gd32f4Timer0 = this.Config<bool>("GD32F4_TIMER0")
            .Prompt("TIMER0")
            .Default(false);
        if (Symbols.Gd32f4Timer0.Value)
        {
            Symbols.Gd32f4Timer.Value = true;
        }

        Gd32f4Timer1 = this.Config<bool>("GD32F4_TIMER1")
            .Prompt("TIMER1")
            .Default(false);
        if (Symbols.Gd32f4Timer1.Value)
        {
            Symbols.Gd32f4Timer.Value = true;
        }

        Gd32f4Timer2 = this.Config<bool>("GD32F4_TIMER2")
            .Prompt("TIMER2")
            .Default(false);
        if (Symbols.Gd32f4Timer2.Value)
        {
            Symbols.Gd32f4Timer.Value = true;
        }

        Gd32f4Timer3 = this.Config<bool>("GD32F4_TIMER3")
            .Prompt("TIMER3")
            .Default(false);
        if (Symbols.Gd32f4Timer3.Value)
        {
            Symbols.Gd32f4Timer.Value = true;
        }

        Gd32f4Timer4 = this.Config<bool>("GD32F4_TIMER4")
            .Prompt("TIMER4")
            .Default(false);
        if (Symbols.Gd32f4Timer4.Value)
        {
            Symbols.Gd32f4Timer.Value = true;
        }

        Gd32f4Timer5 = this.Config<bool>("GD32F4_TIMER5")
            .Prompt("TIMER5")
            .Default(false);
        if (Symbols.Gd32f4Timer5.Value)
        {
            Symbols.Gd32f4Timer.Value = true;
        }

        Gd32f4Timer6 = this.Config<bool>("GD32F4_TIMER6")
            .Prompt("TIMER6")
            .Default(false);
        if (Symbols.Gd32f4Timer6.Value)
        {
            Symbols.Gd32f4Timer.Value = true;
        }

        Gd32f4Timer7 = this.Config<bool>("GD32F4_TIMER7")
            .Prompt("TIMER7")
            .Default(false);
        if (Symbols.Gd32f4Timer7.Value)
        {
            Symbols.Gd32f4Timer.Value = true;
        }

        Gd32f4Timer8 = this.Config<bool>("GD32F4_TIMER8")
            .Prompt("TIMER8")
            .Default(false);
        if (Symbols.Gd32f4Timer8.Value)
        {
            Symbols.Gd32f4Timer.Value = true;
        }

        Gd32f4Timer9 = this.Config<bool>("GD32F4_TIMER9")
            .Prompt("TIMER9")
            .Default(false);
        if (Symbols.Gd32f4Timer9.Value)
        {
            Symbols.Gd32f4Timer.Value = true;
        }

        Gd32f4Timer10 = this.Config<bool>("GD32F4_TIMER10")
            .Prompt("TIMER10")
            .Default(false);
        if (Symbols.Gd32f4Timer10.Value)
        {
            Symbols.Gd32f4Timer.Value = true;
        }

        Gd32f4Timer11 = this.Config<bool>("GD32F4_TIMER11")
            .Prompt("TIMER11")
            .Default(false);
        if (Symbols.Gd32f4Timer11.Value)
        {
            Symbols.Gd32f4Timer.Value = true;
        }

        Gd32f4Timer12 = this.Config<bool>("GD32F4_TIMER12")
            .Prompt("TIMER12")
            .Default(false);
        if (Symbols.Gd32f4Timer12.Value)
        {
            Symbols.Gd32f4Timer.Value = true;
        }

        Gd32f4Timer13 = this.Config<bool>("GD32F4_TIMER13")
            .Prompt("TIMER13")
            .Default(false);
        if (Symbols.Gd32f4Timer13.Value)
        {
            Symbols.Gd32f4Timer.Value = true;
        }

        Gd32f4Tli = this.Config<bool>("GD32F4_TLI")
            .Prompt("TLI")
            .Default(false);

        Gd32f4Trng = this.Config<bool>("GD32F4_TRNG")
            .Prompt("TRNG")
            .Default(false);

        Gd32f4Usart0 = this.Config<bool>("GD32F4_USART0")
            .Prompt("USART0")
            .Default(true);
        if (Symbols.Gd32f4Usart0.Value)
        {
            Symbols.Gd32f4Usart.Value = true;
        }

        Gd32f4Usart1 = this.Config<bool>("GD32F4_USART1")
            .Prompt("USART1")
            .Default(false);
        if (Symbols.Gd32f4Usart1.Value)
        {
            Symbols.Gd32f4Usart.Value = true;
        }

        Gd32f4Usart2 = this.Config<bool>("GD32F4_USART2")
            .Prompt("USART2")
            .Default(false);
        if (Symbols.Gd32f4Usart2.Value)
        {
            Symbols.Gd32f4Usart.Value = true;
        }

        Gd32f4Uart3 = this.Config<bool>("GD32F4_UART3")
            .Prompt("UART3")
            .Default(false);
        if (Symbols.Gd32f4Uart3.Value)
        {
            Symbols.Gd32f4Usart.Value = true;
        }

        Gd32f4Uart4 = this.Config<bool>("GD32F4_UART4")
            .Prompt("UART4")
            .Default(false);
        if (Symbols.Gd32f4Uart4.Value)
        {
            Symbols.Gd32f4Usart.Value = true;
        }

        Gd32f4Usart5 = this.Config<bool>("GD32F4_USART5")
            .Prompt("USART5")
            .Default(false);
        if (Symbols.Gd32f4Usart5.Value)
        {
            Symbols.Gd32f4Usart.Value = true;
        }

        if (Gd32f4HaveUart6.Value)
        {
            Gd32f4Uart6 = this.Config<bool>("GD32F4_UART6")
                .Prompt("UART6")
                .Default(false);
            if (Symbols.Gd32f4Uart6.Value)
            {
                Symbols.Gd32f4Usart.Value = true;
            }
        }

        if (Gd32f4HaveUart7.Value)
        {
            Gd32f4Uart7 = this.Config<bool>("GD32F4_UART7")
                .Prompt("UART7")
                .Default(false);
            if (Symbols.Gd32f4Uart7.Value)
            {
                Symbols.Gd32f4Usart.Value = true;
            }
        }

        Gd32f4Usbfs = this.Config<bool>("GD32F4_USBFS")
            .Prompt("USBFS")
            .Default(false);

        Gd32f4Usbhs = this.Config<bool>("GD32F4_USBHS")
            .Prompt("USBHS")
            .Default(false);

        Gd32f4Wwdgt = this.Config<bool>("GD32F4_WWDGT")
            .Prompt("WWDGT")
            .Default(false);
        if (Symbols.Gd32f4Wwdgt.Value)
        {
            Symbols.Gd32f4Wdgt.Value = true;
            Symbols.Watchdog.Value = true;
        }
    }
}

internal sealed class Gd32f4TimerConfigurationMenu : Menu
{
    public enum SelectTimer0AdcChannel { Adc0, Adc1, Adc2 }
    public enum SelectTimerDacChannel { Dac0, Dac1 }
    public Config<int> Gd32f4TicklessTimer { get; private set; } = null!;
    public Config<int> Gd32f4TicklessChannel { get; private set; } = null!;
    public Config<bool> Gd32f4Freerun { get; private set; } = null!;
    public Config<bool> Gd32f4Oneshot { get; private set; } = null!;
    public Config<int> Gd32f4OneshotMaxtimers { get; private set; } = null!;
    public Config<bool> Gd32f4Timer0Pwm { get; private set; } = null!;
    public Config<int> Gd32f4Timer0Mode { get; private set; } = null!;
    public Config<int> Gd32f4Timer0Fdts { get; private set; } = null!;
    public Config<int> Gd32f4Timer0Deadtime { get; private set; } = null!;
    public Config<bool> Gd32f4Timer0Channel0 { get; private set; } = null!;
    public Config<int> Gd32f4Timer0Ch1mode { get; private set; } = null!;
    public Config<bool> Gd32f4Timer0Ch0o { get; private set; } = null!;
    public Config<bool> Gd32f4Timer0Ch0on { get; private set; } = null!;
    public Config<bool> Gd32f4Timer0Channel1 { get; private set; } = null!;
    public Config<int> Gd32f4Timer0Ch1mode2 { get; private set; } = null!;
    public Config<bool> Gd32f4Timer0Ch1o { get; private set; } = null!;
    public Config<bool> Gd32f4Timer0Ch1on { get; private set; } = null!;
    public Config<bool> Gd32f4Timer0Channel2 { get; private set; } = null!;
    public Config<int> Gd32f4Timer0Ch2mode { get; private set; } = null!;
    public Config<bool> Gd32f4Timer0Ch2o { get; private set; } = null!;
    public Config<bool> Gd32f4Timer0Ch2on { get; private set; } = null!;
    public Config<bool> Gd32f4Timer0Channel3 { get; private set; } = null!;
    public Config<int> Gd32f4Timer0Ch3mode { get; private set; } = null!;
    public Config<bool> Gd32f4Timer0Ch3o { get; private set; } = null!;
    public Config<bool> Gd32f4Timer0Ch3on { get; private set; } = null!;
    public Config<bool> Gd32f4Timer0Adc { get; private set; } = null!;
    public Choice<SelectTimer0AdcChannel> SelectedSelectTimer0AdcChannel { get; private set; } = null!;
    public Config<bool> Gd32f4HaveAdc0Timer { get; private set; } = null!;
    public Config<bool> Gd32f4HaveAdc1Timer { get; private set; } = null!;
    public Config<bool> Gd32f4HaveAdc2Timer { get; private set; } = null!;
    public Config<int> Gd32f4Adc0SampleFrequency { get; private set; } = null!;
    public Config<int> Gd32f4Adc0Timertrig { get; private set; } = null!;
    public Config<int> Gd32f4Adc1SampleFrequency { get; private set; } = null!;
    public Config<int> Gd32f4Adc1Timertrig { get; private set; } = null!;
    public Config<int> Gd32f4Adc2SampleFrequency { get; private set; } = null!;
    public Config<int> Gd32f4Adc2Timertrig { get; private set; } = null!;
    public Config<bool> Gd32f4Timer0Dac { get; private set; } = null!;
    public Choice<SelectTimerDacChannel> SelectedSelectTimerDacChannel { get; private set; } = null!;
    public Config<bool> Gd32f4Timer0Cap { get; private set; } = null!;
    public Gd32f4TimerOutputsConfigurationMenu TimerOutputsConfiguration { get; private set; } = null!;

    internal Gd32f4TimerConfigurationMenu() : base("Timer Configuration")
    {
        if (Symbols.SchedTickless.Value)
        {
            Gd32f4TicklessTimer = this.Config<int>("GD32F4_TICKLESS_TIMER")
                .Prompt("Tickless by hardware timer")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("13"))
                .Help("If the Tickless OS feature is enabled, then one clock must be\nassigned to provided the timer needed by the OS.");

            Gd32f4TicklessChannel = this.Config<int>("GD32F4_TICKLESS_CHANNEL")
                .Prompt("Tickless timer channel")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("If the Tickless OS feature is enabled, the one clock must be\nassigned to provided the free-running timer needed by the OS\nand one channel on that clock is needed to handle intervals.");
        }

        Gd32f4Freerun = this.Config<bool>("GD32F4_FREERUN")
            .Prompt("Timer free-running wrapper")
            .Default(false)
            .Help("Enable a wrapper around the low level timer/counter functions to\nsupport a free-running timer.");

        Gd32f4Oneshot = this.Config<bool>("GD32F4_ONESHOT")
            .Prompt("Timer one-shot wrapper")
            .Default(false)
            .Help("Enable a wrapper around the low level timer/counter functions to\nsupport one-shot timer.");

        if (Gd32f4Oneshot.Value)
        {
            Gd32f4OneshotMaxtimers = this.Config<int>("GD32F4_ONESHOT_MAXTIMERS")
                .Prompt("Maximum number of oneshot timers")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8"))
                .Help("Determines the maximum number of oneshot timers that can be\nsupported.  This setting pre-allocates some minimal support for each\nof the timers and places an upper limit on the number of oneshot\ntimers that you can use.");
        }

        if (Symbols.Gd32f4Timer0.Value)
        {
            Gd32f4Timer0Pwm = this.Config<bool>("GD32F4_TIMER0_PWM")
                .Prompt("TIMER0 PWM")
                .Default(false)
                .Help("Reserve timer 0 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.\nIf GD32F4_TIMER0 is defined then THIS following may also be defined\nto indicate that the timer is intended to be used for pulsed output\nmodulation.");
        }

        if (Gd32f4Timer0Pwm.Value)
        {
            Gd32f4Timer0Mode = this.Config<int>("GD32F4_TIMER0_MODE")
                .Prompt("TIMER0 Mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Specifies the timer mode.");
        }

        if (Gd32f4Timer0Pwm.Value)
        {
            Gd32f4Timer0Fdts = this.Config<int>("GD32F4_TIMER0_FDTS")
                .Prompt("TIMER0 CKDIV for f_DTS")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                .Help("The CKDIV bits can be configured by software to specify division ratio\nbetween the timer clock (TIMER_CK) and the dead-time and sampling clock (DTS),\nwhich is used by the dead-time generators and the digital filters.");
        }

        if (Gd32f4Timer0Pwm.Value)
        {
            Gd32f4Timer0Deadtime = this.Config<int>("GD32F4_TIMER0_DEADTIME")
                .Prompt("TIMER0 Dead-time configure")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                .Help("This controls the value of the dead-time, which is inserted before the\noutput transitions.");
        }

        if (Gd32f4Timer0Pwm.Value)
        {
            Gd32f4Timer0Channel0 = this.Config<bool>("GD32F4_TIMER0_CHANNEL0")
                .Prompt("TIMER0 PWM Channel 0")
                .Default(false)
                .Help("Enables channel 0.");
        }

        if (Gd32f4Timer0Channel0.Value)
        {
            Gd32f4Timer0Ch1mode = this.Config<int>("GD32F4_TIMER0_CH1MODE")
                .Prompt("TIMER0 Channel 0 compare output mode control")
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                .Help("This controls the behavior of the output reference signal O0CPRE\nwhich drives CH0_O and CH0_ON.");
        }

        if (Gd32f4Timer0Channel0.Value)
        {
            Gd32f4Timer0Ch0o = this.Config<bool>("GD32F4_TIMER0_CH0O")
                .Prompt("TIMER0 Channel 0 Output")
                .Default(false)
                .Help("Enables channel 0 output.");
        }

        if (Gd32f4Timer0Channel0.Value)
        {
            Gd32f4Timer0Ch0on = this.Config<bool>("GD32F4_TIMER0_CH0ON")
                .Prompt("TIMER0 Channel 0 Complementary Output")
                .Default(false)
                .Help("Enables channel 0 Complementary Output.");
        }

        if (Gd32f4Timer0Pwm.Value)
        {
            Gd32f4Timer0Channel1 = this.Config<bool>("GD32F4_TIMER0_CHANNEL1")
                .Prompt("TIMER0 PWM Channel 1")
                .Default(false)
                .Help("Enables channel 1.");
        }

        if (Gd32f4Timer0Channel1.Value)
        {
            Gd32f4Timer0Ch1mode2 = this.Config<int>("GD32F4_TIMER0_CH1MODE")
                .Prompt("TIMER0 Channel 1 compare output mode control")
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                .Help("This controls the behavior of the output reference signal O1CPRE\nwhich drives CH1_O and CH1_ON.");
        }

        if (Gd32f4Timer0Channel1.Value)
        {
            Gd32f4Timer0Ch1o = this.Config<bool>("GD32F4_TIMER0_CH1O")
                .Prompt("TIMER0 Channel 1 Output")
                .Default(false)
                .Help("Enables channel 1 output.");
        }

        if (Gd32f4Timer0Channel1.Value)
        {
            Gd32f4Timer0Ch1on = this.Config<bool>("GD32F4_TIMER0_CH1ON")
                .Prompt("TIMER0 Channel 1 Complementary Output")
                .Default(false)
                .Help("Enables channel 1 Complementary Output.");
        }

        if (Gd32f4Timer0Pwm.Value)
        {
            Gd32f4Timer0Channel2 = this.Config<bool>("GD32F4_TIMER0_CHANNEL2")
                .Prompt("TIMER0 PWM Channel 2")
                .Default(false)
                .Help("Enables channel 2.");
        }

        if (Gd32f4Timer0Channel2.Value)
        {
            Gd32f4Timer0Ch2mode = this.Config<int>("GD32F4_TIMER0_CH2MODE")
                .Prompt("TIMER0 Channel 2 compare output mode control")
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                .Help("This controls the behavior of the output reference signal O2CPRE\nwhich drives CH2_O and CH2_ON.");
        }

        if (Gd32f4Timer0Channel2.Value)
        {
            Gd32f4Timer0Ch2o = this.Config<bool>("GD32F4_TIMER0_CH2O")
                .Prompt("TIMER0 Channel 2 Output")
                .Default(false)
                .Help("Enables channel 2 output.");
        }

        if (Gd32f4Timer0Channel2.Value)
        {
            Gd32f4Timer0Ch2on = this.Config<bool>("GD32F4_TIMER0_CH2ON")
                .Prompt("TIMER0 Channel 2 Complementary Output")
                .Default(false)
                .Help("Enables channel 2 Complementary Output.");
        }

        if (Gd32f4Timer0Pwm.Value)
        {
            Gd32f4Timer0Channel3 = this.Config<bool>("GD32F4_TIMER0_CHANNEL3")
                .Prompt("TIMER0 PWM Channel 3")
                .Default(false)
                .Help("Enables channel 3.");
        }

        if (Gd32f4Timer0Channel3.Value)
        {
            Gd32f4Timer0Ch3mode = this.Config<int>("GD32F4_TIMER0_CH3MODE")
                .Prompt("TIMER0 Channel 3 compare output mode control")
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                .Help("This controls the behavior of the output reference signal O3CPRE\nwhich drives CH3_O and CH3_ON.");
        }

        if (Gd32f4Timer0Channel3.Value)
        {
            Gd32f4Timer0Ch3o = this.Config<bool>("GD32F4_TIMER0_CH3O")
                .Prompt("TIMER0 Channel 3 Output")
                .Default(false)
                .Help("Enables channel 3 output.");
        }

        if (Gd32f4Timer0Channel3.Value)
        {
            Gd32f4Timer0Ch3on = this.Config<bool>("GD32F4_TIMER0_CH3ON")
                .Prompt("TIMER0 Channel 3 Complementary Output")
                .Default(false)
                .Help("Enables channel 3 Complementary Output.");
        }

        if (Symbols.Gd32f4Timer0.Value && Symbols.Gd32f4Adc.Value)
        {
            Gd32f4Timer0Adc = this.Config<bool>("GD32F4_TIMER0_ADC")
                .Prompt("TIMER0 ADC")
                .Default(false)
                .Help("Reserve timer 0 for use by ADC\n\nTimer can be used for different purposes. When the timer0\nis intended to be used for ADC conversion, the GD32F4_TIMER0\nand GD32F4_ADC should be defined before. There requires two\ndefinition for ADC usage:  First, assign which timer is used to\ntrigger the ADC. Second, and configure which ADC to sample.");
        }

        if (Gd32f4Timer0Adc.Value)
        {
            SelectedSelectTimer0AdcChannel = this.Choice<SelectTimer0AdcChannel>(choice =>
            {
                choice.Prompt("Select TIMER0 ADC channel");
                choice.Default(SelectTimer0AdcChannel.Adc0);

                if (Symbols.Gd32f4Adc0.Value)
                {
                    choice.Option(SelectTimer0AdcChannel.Adc0, "GD32F4_TIMER0_ADC0", "TIMER0 ADC channel 0")
                        .Help("Reserve TIMER0 to trigger ADC0");
                    if (choice.Is(SelectTimer0AdcChannel.Adc0))
                    {
                        Symbols.Gd32f4HaveAdc0Timer.Value = true;
                    }
                }

                if (Symbols.Gd32f4Adc1.Value)
                {
                    choice.Option(SelectTimer0AdcChannel.Adc1, "GD32F4_TIMER0_ADC1", "TIMER0 ADC channel 1")
                        .Help("Reserve TIMER0 to trigger ADC1");
                    if (choice.Is(SelectTimer0AdcChannel.Adc1))
                    {
                        Symbols.Gd32f4HaveAdc1Timer.Value = true;
                    }
                }

                if (Symbols.Gd32f4Adc2.Value)
                {
                    choice.Option(SelectTimer0AdcChannel.Adc2, "GD32F4_TIMER0_ADC2", "TIMER0 ADC channel 2")
                        .Help("Reserve TIMER0 to trigger ADC2");
                    if (choice.Is(SelectTimer0AdcChannel.Adc2))
                    {
                        Symbols.Gd32f4HaveAdc2Timer.Value = true;
                    }
                }
            });
        }

        Gd32f4HaveAdc0Timer = this.Config<bool>("GD32F4_HAVE_ADC0_TIMER")
            .Default(false);

        Gd32f4HaveAdc1Timer = this.Config<bool>("GD32F4_HAVE_ADC1_TIMER")
            .Default(false);

        Gd32f4HaveAdc2Timer = this.Config<bool>("GD32F4_HAVE_ADC2_TIMER")
            .Default(false);

        if (Gd32f4HaveAdc0Timer.Value)
        {
            Gd32f4Adc0SampleFrequency = this.Config<int>("GD32F4_ADC0_SAMPLE_FREQUENCY")
                .Prompt("ADC0 Sampling Frequency")
                .Default(500)
                .Help("ADC0 sampling frequency.  Default:  500Hz");
        }

        if (Gd32f4HaveAdc0Timer.Value)
        {
            Gd32f4Adc0Timertrig = this.Config<int>("GD32F4_ADC0_TIMERTRIG")
                .Prompt("ADC0 Timer Trigger Select")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Values 0:CH0 1:CH1 2:CH2 3:CH3 4:TRGO");
        }

        if (Gd32f4HaveAdc1Timer.Value)
        {
            Gd32f4Adc1SampleFrequency = this.Config<int>("GD32F4_ADC1_SAMPLE_FREQUENCY")
                .Prompt("ADC0 Sampling Frequency")
                .Default(500)
                .Help("ADC0 sampling frequency.  Default:  500Hz");
        }

        if (Gd32f4HaveAdc1Timer.Value)
        {
            Gd32f4Adc1Timertrig = this.Config<int>("GD32F4_ADC1_TIMERTRIG")
                .Prompt("ADC0 Timer Trigger Select")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Values 0:CH0 1:CH1 2:CH2 3:CH3 4:TRGO");
        }

        if (Gd32f4HaveAdc2Timer.Value)
        {
            Gd32f4Adc2SampleFrequency = this.Config<int>("GD32F4_ADC2_SAMPLE_FREQUENCY")
                .Prompt("ADC0 Sampling Frequency")
                .Default(500)
                .Help("ADC0 sampling frequency.  Default:  500Hz");
        }

        if (Gd32f4HaveAdc2Timer.Value)
        {
            Gd32f4Adc2Timertrig = this.Config<int>("GD32F4_ADC2_TIMERTRIG")
                .Prompt("ADC0 Timer Trigger Select")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Values 0:CH0 1:CH1 2:CH2 3:CH3 4:TRGO");
        }

        if (Symbols.Gd32f4Timer0.Value && Symbols.Gd32f4Dac.Value)
        {
            Gd32f4Timer0Dac = this.Config<bool>("GD32F4_TIMER0_DAC")
                .Prompt("TIMER0 DAC")
                .Default(false)
                .Help("Reserve timer 0 for use by DAC\n\nTimer can be used for different purposes. When the timer0\nis intended to be used for DAC conversion, the GD32F4_TIMER0\nand GD32F4_DAC should be defined before. There requires two\ndefinition for DAC usage:  First, assign which timer is used to\ntrigger the DAC. Second, and configure which DAC channel to work.");
        }

        if (Gd32f4Timer0Dac.Value)
        {
            SelectedSelectTimerDacChannel = this.Choice<SelectTimerDacChannel>(choice =>
            {
                choice.Prompt("Select TIMER DAC channel");
                choice.Default(SelectTimerDacChannel.Dac0);

                choice.Option(SelectTimerDacChannel.Dac0, "GD32F4_TIMER0_DAC0", "TIMER0 DAC channel 0")
                    .Help("Reserve TIMER0 to trigger DAC0");

                choice.Option(SelectTimerDacChannel.Dac1, "GD32F4_TIMER0_DAC1", "TIMER0 DAC channel 1")
                    .Help("Reserve TIMER0 to trigger DAC1");
            });
        }

        if (Symbols.Gd32f4Timer0.Value)
        {
            Gd32f4Timer0Cap = this.Config<bool>("GD32F4_TIMER0_CAP")
                .Prompt("TIMER0 Capture")
                .Default(false)
                .Help("Reserve timer 0 for use by Capture\n\nTimer can be used for different purposes. To capture input is\none of the usual purpose.");
        }

        TimerOutputsConfiguration = this.Add(new Gd32f4TimerOutputsConfigurationMenu());
    }
}

internal sealed class Gd32f4AdcConfigurationMenu : Menu
{
    public Config<int> Gd32f4Adc0Resolution { get; private set; } = null!;
    public Config<int> Gd32f4Adc1Resolution { get; private set; } = null!;
    public Config<int> Gd32f4Adc2Resolution { get; private set; } = null!;
    public Config<int> Gd32f4AdcMaxSamples { get; private set; } = null!;
    public Config<bool> Gd32f4AdcNoint { get; private set; } = null!;
    public Config<bool> Gd32f4AdcLlOps { get; private set; } = null!;
    public Config<bool> Gd32f4AdcChangeSampletime { get; private set; } = null!;
    public Config<bool> Gd32f4Adc0Dma { get; private set; } = null!;
    public Config<bool> Gd32f4Adc0Scan { get; private set; } = null!;
    public Config<int> Gd32f4Adc0DmaCfg { get; private set; } = null!;
    public Config<int> Gd32f4Adc0AniocSwtrig { get; private set; } = null!;
    public Config<bool> Gd32f4Adc1Dma { get; private set; } = null!;
    public Config<bool> Gd32f4Adc1Scan { get; private set; } = null!;
    public Config<int> Gd32f4Adc1DmaCfg { get; private set; } = null!;
    public Config<int> Gd32f4Adc1AniocSwtrig { get; private set; } = null!;
    public Config<bool> Gd32f4Adc2Dma { get; private set; } = null!;
    public Config<bool> Gd32f4Adc2Scan { get; private set; } = null!;
    public Config<int> Gd32f4Adc2DmaCfg { get; private set; } = null!;
    public Config<int> Gd32f4Adc2AniocSwtrig { get; private set; } = null!;
    public Config<int> Gd32f4Adc0InjectedChannel { get; private set; } = null!;
    public Config<int> Gd32f4Adc1InjectedChannel { get; private set; } = null!;
    public Config<int> Gd32f4Adc2InjectedChannel { get; private set; } = null!;
    public Config<bool> Gd32f4Adc0ExttrigRegular { get; private set; } = null!;
    public Config<bool> Gd32f4Adc1ExttrigRegular { get; private set; } = null!;
    public Config<bool> Gd32f4Adc2ExttrigRegular { get; private set; } = null!;
    public Config<bool> Gd32f4Adc0ExttrigInserted { get; private set; } = null!;
    public Config<bool> Gd32f4Adc1ExttrigInserted { get; private set; } = null!;
    public Config<bool> Gd32f4Adc2ExttrigInserted { get; private set; } = null!;

    internal Gd32f4AdcConfigurationMenu() : base("ADC Configuration")
    {
        if (Symbols.Gd32f4Adc0.Value)
        {
            Gd32f4Adc0Resolution = this.Config<int>("GD32F4_ADC0_RESOLUTION")
                .Prompt("ADC0 resolution")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("ADC0 data resolution. 0: 12 bit, 1: 10 bit,\n2: 8 bit, 3: 6 bit");
        }

        if (Symbols.Gd32f4Adc1.Value)
        {
            Gd32f4Adc1Resolution = this.Config<int>("GD32F4_ADC1_RESOLUTION")
                .Prompt("ADC1 resolution")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("ADC1 data resolution. 0: 12 bit, 1: 10 bit,\n2: 8 bit, 3: 6 bit");
        }

        if (Symbols.Gd32f4Adc2.Value)
        {
            Gd32f4Adc2Resolution = this.Config<int>("GD32F4_ADC2_RESOLUTION")
                .Prompt("ADC2 resolution")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("ADC2 data resolution. 0: 12 bit, 1: 10 bit,\n2: 8 bit, 3: 6 bit");
        }

        Gd32f4AdcMaxSamples = this.Config<int>("GD32F4_ADC_MAX_SAMPLES")
            .Prompt("The maximum number of channels that can be sampled")
            .Default(16)
            .Help("The ADC supports 19 multiplexed channels and two groups: regular and inserted channel group.\nThe maximum number of samples for regular group can be 16, for inserted channel group\ncan be 4.\nUser can change the default value according to the board initialize.  The user should\ncorrectly configure this value.");

        Gd32f4AdcNoint = this.Config<bool>("GD32F4_ADC_NOINT")
            .Prompt("Do not use ADC interrupts")
            .Default(false)
            .Help("Do not use ADC interrupts handlers.");

        Gd32f4AdcLlOps = this.Config<bool>("GD32F4_ADC_LL_OPS")
            .Prompt("ADC low level operations")
            .Default(false)
            .Help("Enable low level ADC operations.");

        if (Gd32f4AdcLlOps.Value)
        {
            Gd32f4AdcChangeSampletime = this.Config<bool>("GD32F4_ADC_CHANGE_SAMPLETIME")
                .Prompt("ADC sample time configuration")
                .Default(false)
                .Help("Enable ADC sample time configuration (SMPTx registers).");
        }

        if (Symbols.Gd32f4Adc0.Raw & Symbols.Gd32f4HaveAdc0Dma.Raw)
        {
            Gd32f4Adc0Dma = this.Config<bool>("GD32F4_ADC0_DMA")
                .Prompt("ADC0 DMA")
                .Default(false)
                .Help("When the ADC is configured to support DMA transfer,\nthe DMA should be selected. When multiple channels are read\nor if very high trigger frequencies are used, the ADC DMA transfer\nis necessary.");
        }

        if (Symbols.Gd32f4Adc0.Value)
        {
            Gd32f4Adc0Scan = this.Config<bool>("GD32F4_ADC0_SCAN")
                .Prompt("ADC0 scan mode")
                .Default(() => Gd32f4Adc0Dma.Value);
        }

        if (Gd32f4Adc0Dma.Value)
        {
            Gd32f4Adc0DmaCfg = this.Config<int>("GD32F4_ADC0_DMA_CFG")
                .Prompt("ADC0 DMA configuration")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Default(0)
                .Help("0 - ADC0 DMA in Circular Mode disable, 1 - ADC0 DMA in Circular Mode enable");
        }

        if (Symbols.Gd32f4Adc0.Value)
        {
            Gd32f4Adc0AniocSwtrig = this.Config<int>("GD32F4_ADC0_ANIOC_SWTRIG")
                .Prompt("ADC0 software trigger (ANIOC_TRIGGER) configuration")
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("3"))
                .Default(3)
                .Help("1 - ANIOC_TRIGGER only trigger regular conversion\n2 - ANIOC_TRIGGER only trigger injected conversion\n3 - ANIOC_TRIGGER trigger both regular and injected conversions");
        }

        if (Symbols.Gd32f4Adc1.Raw & Symbols.Gd32f4HaveAdc1Dma.Raw)
        {
            Gd32f4Adc1Dma = this.Config<bool>("GD32F4_ADC1_DMA")
                .Prompt("ADC1 DMA")
                .Default(false)
                .Help("When the ADC is configured to support DMA transfer,\nthe DMA should be selected. When multiple channels are read\nor if very high trigger frequencies are used, the ADC DMA transfer\nis necessary.");
        }

        if (Symbols.Gd32f4Adc1.Value)
        {
            Gd32f4Adc1Scan = this.Config<bool>("GD32F4_ADC1_SCAN")
                .Prompt("ADC1 scan mode")
                .Default(() => Gd32f4Adc1Dma.Value);
        }

        if (Gd32f4Adc1Dma.Value)
        {
            Gd32f4Adc1DmaCfg = this.Config<int>("GD32F4_ADC1_DMA_CFG")
                .Prompt("ADC1 DMA configuration")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Default(0)
                .Help("0 - ADC0 DMA in Circular Mode disable, 1 - ADC0 DMA in Circular Mode enable");
        }

        if (Symbols.Gd32f4Adc1.Value)
        {
            Gd32f4Adc1AniocSwtrig = this.Config<int>("GD32F4_ADC1_ANIOC_SWTRIG")
                .Prompt("ADC1 software trigger (ANIOC_TRIGGER) configuration")
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("3"))
                .Default(3)
                .Help("1 - ANIOC_TRIGGER only trigger regular conversion\n2 - ANIOC_TRIGGER only trigger injected conversion\n3 - ANIOC_TRIGGER trigger both regular and injected conversions");
        }

        if (Symbols.Gd32f4Adc2.Raw & Symbols.Gd32f4HaveAdc2Dma.Raw)
        {
            Gd32f4Adc2Dma = this.Config<bool>("GD32F4_ADC2_DMA")
                .Prompt("ADC2 DMA")
                .Default(false)
                .Help("When the ADC is configured to support DMA transfer,\nthe DMA should be selected. When multiple channels are read\nor if very high trigger frequencies are used, the ADC DMA transfer\nis necessary.");
        }

        if (Symbols.Gd32f4Adc2.Value)
        {
            Gd32f4Adc2Scan = this.Config<bool>("GD32F4_ADC2_SCAN")
                .Prompt("ADC2 scan mode")
                .Default(() => Gd32f4Adc2Dma.Value);
        }

        if (Gd32f4Adc2Dma.Value)
        {
            Gd32f4Adc2DmaCfg = this.Config<int>("GD32F4_ADC2_DMA_CFG")
                .Prompt("ADC2 DMA configuration")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Default(0)
                .Help("0 - ADC0 DMA in Circular Mode disable, 1 - ADC0 DMA in Circular Mode enable");
        }

        if (Symbols.Gd32f4Adc2.Value)
        {
            Gd32f4Adc2AniocSwtrig = this.Config<int>("GD32F4_ADC2_ANIOC_SWTRIG")
                .Prompt("ADC2 software trigger (ANIOC_TRIGGER) configuration")
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("3"))
                .Default(3)
                .Help("1 - ANIOC_TRIGGER only trigger regular conversion\n2 - ANIOC_TRIGGER only trigger injected conversion\n3 - ANIOC_TRIGGER trigger both regular and injected conversions");
        }

        if (Symbols.Gd32f4Adc0.Value)
        {
            Gd32f4Adc0InjectedChannel = this.Config<int>("GD32F4_ADC0_INJECTED_CHANNEL")
                .Prompt("ADC0 injected channels")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Default(0)
                .Help("Support for ADC0 injected channels.");
        }

        if (Symbols.Gd32f4Adc1.Value)
        {
            Gd32f4Adc1InjectedChannel = this.Config<int>("GD32F4_ADC1_INJECTED_CHANNEL")
                .Prompt("ADC2 injected channels")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Default(0)
                .Help("Support for ADC1 injected channels.");
        }

        if (Symbols.Gd32f4Adc2.Value)
        {
            Gd32f4Adc2InjectedChannel = this.Config<int>("GD32F4_ADC2_INJECTED_CHANNEL")
                .Prompt("ADC2 injected channels")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Default(0)
                .Help("Support for ADC2 injected channels.");
        }

        if (Symbols.Gd32f4Adc0.Value && !Symbols.Gd32f4HaveAdc0Timer.Value)
        {
            Gd32f4Adc0ExttrigRegular = this.Config<bool>("GD32F4_ADC0_EXTTRIG_REGULAR")
                .Prompt("ADC0 external trigger for regular group")
                .Default(false)
                .Help("Enable EXTTRIG_REGULAR for ADC0.");
        }

        if (Symbols.Gd32f4Adc1.Value && !Symbols.Gd32f4HaveAdc1Timer.Value)
        {
            Gd32f4Adc1ExttrigRegular = this.Config<bool>("GD32F4_ADC1_EXTTRIG_REGULAR")
                .Prompt("ADC1 external trigger for regular group")
                .Default(false)
                .Help("Enable EXTTRIG_REGULAR for ADC1.");
        }

        if (Symbols.Gd32f4Adc2.Value && !Symbols.Gd32f4HaveAdc2Timer.Value)
        {
            Gd32f4Adc2ExttrigRegular = this.Config<bool>("GD32F4_ADC2_EXTTRIG_REGULAR")
                .Prompt("ADC2 external trigger for regular group")
                .Default(false)
                .Help("Enable EXTTRIG_REGULAR for ADC2.");
        }

        if (Symbols.Gd32f4Adc0.Value)
        {
            Gd32f4Adc0ExttrigInserted = this.Config<bool>("GD32F4_ADC0_EXTTRIG_INSERTED")
                .Prompt("ADC0 external trigger for injected group")
                .Default(false)
                .Help("Enable EXTTRIG_INSERTED for ADC0.");
        }

        if (Symbols.Gd32f4Adc1.Value)
        {
            Gd32f4Adc1ExttrigInserted = this.Config<bool>("GD32F4_ADC1_EXTTRIG_INSERTED")
                .Prompt("ADC1 external trigger for injected group")
                .Default(false)
                .Help("Enable EXTTRIG_INSERTED for ADC1.");
        }

        if (Symbols.Gd32f4Adc2.Value)
        {
            Gd32f4Adc2ExttrigInserted = this.Config<bool>("GD32F4_ADC2_EXTTRIG_INSERTED")
                .Prompt("ADC2 external trigger for injected group")
                .Default(false)
                .Help("Enable EXTTRIG_INSERTED for ADC2.");
        }
    }
}

internal sealed class Gd32f4DacConfigurationMenu : Menu
{
    public Config<bool> Gd32f4Dac0OutputBuffer { get; private set; } = null!;
    public Config<int> Gd32f4Dac0Data { get; private set; } = null!;
    public Config<bool> Gd32f4Dac0Trig { get; private set; } = null!;
    public Config<int> Gd32f4Dac0TrigMode { get; private set; } = null!;
    public Config<int> Gd32f4Dac0TimerFrequency { get; private set; } = null!;
    public Config<bool> Gd32f4Dac0Dma { get; private set; } = null!;
    public Config<int> Gd32f4Dac0DmaBufferSize { get; private set; } = null!;
    public Config<bool> Gd32f4Dac1OutputBuffer { get; private set; } = null!;
    public Config<int> Gd32f4Dac1Data { get; private set; } = null!;
    public Config<bool> Gd32f4Dac1Trig { get; private set; } = null!;
    public Config<int> Gd32f4Dac1TrigMode { get; private set; } = null!;
    public Config<int> Gd32f4Dac1TimerFrequency { get; private set; } = null!;
    public Config<bool> Gd32f4Dac1Dma { get; private set; } = null!;
    public Config<int> Gd32f4Dac1DmaBufferSize { get; private set; } = null!;

    internal Gd32f4DacConfigurationMenu() : base("DAC Configuration")
    {
        if (Symbols.Gd32f4Dac0.Value)
        {
            Gd32f4Dac0OutputBuffer = this.Config<bool>("GD32F4_DAC0_OUTPUT_BUFFER")
                .Prompt("DAC0 output buffer enable")
                .Default(true)
                .Help("DAC0 output buffer configuration");
        }

        if (Symbols.Gd32f4Dac0.Value)
        {
            Gd32f4Dac0Data = this.Config<int>("GD32F4_DAC0_DATA")
                .Prompt("DAC0 data configuration")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                .Default(0)
                .Help("0 - data right 12 bit alignment,\n1 - data left 12 bit alignment,\n2 - data right 8 bit alignment");
        }

        if (Symbols.Gd32f4Dac0.Value)
        {
            Gd32f4Dac0Trig = this.Config<bool>("GD32F4_DAC0_TRIG")
                .Prompt("DAC0 trigger enable")
                .Default(true)
                .Help("DAC0 trigger configuration");
        }

        if (Symbols.Gd32f4Dac0.Value && Gd32f4Dac0Trig.Value)
        {
            Gd32f4Dac0TrigMode = this.Config<int>("GD32F4_DAC0_TRIG_MODE")
                .Prompt("DAC0 trigger source select")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                .Help("0 - TIMER5 TRGO, 1 - TIMER7 TRGO, 2 - TIMER6 TRGO, 3 - TIMER4 TRGO,\n4 - TIMER1 TRGO, 5 - TIMER2 TRGO, 6 - EXTI interrupt line9 event, 7 - software trigger");
        }

        if (Symbols.Gd32f4Dac0.Value && Gd32f4Dac0Trig.Value)
        {
            Gd32f4Dac0TimerFrequency = this.Config<int>("GD32F4_DAC0_TIMER_FREQUENCY")
                .Prompt("DAC0 timer frequency")
                .Default(1000)
                .Help("DAC0 output frequency, only in timer triggrer mode is useful.\nDefault:  1000Hz");
        }

        if (Symbols.Gd32f4Dac0.Value && Gd32f4Dac0Trig.Value)
        {
            Gd32f4Dac0Dma = this.Config<bool>("GD32F4_DAC0_DMA")
                .Prompt("DAC0 DMA")
                .Default(false)
                .Help("When the external trigger is enabled, the DMA request can be enabled by setting the\nDDMAENx bits of the DAC_CTL register. A DMA request will be generated by DAC when an\nexternal hardware trigger (not a software trigger) occurs. The user should note that\nwhen use DMA.\nThe timer and output frequency must also be provided to support the DMA transfer,\nwhen the timer is selected to trigger DAC DMA.");
        }

        if (Gd32f4Dac0Dma.Value)
        {
            Gd32f4Dac0DmaBufferSize = this.Config<int>("GD32F4_DAC0_DMA_BUFFER_SIZE")
                .Prompt("DAC0 DMA buffer size")
                .Default(64);
        }

        if (Symbols.Gd32f4Dac1.Value)
        {
            Gd32f4Dac1OutputBuffer = this.Config<bool>("GD32F4_DAC1_OUTPUT_BUFFER")
                .Prompt("DAC1 output buffer enable")
                .Default(true)
                .Help("DAC0 output buffer configuration");
        }

        if (Symbols.Gd32f4Dac1.Value)
        {
            Gd32f4Dac1Data = this.Config<int>("GD32F4_DAC1_DATA")
                .Prompt("DAC1 data configuration")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                .Default(0)
                .Help("0 - data right 12 bit alignment,\n1 - data left 12 bit alignment,\n2 - data right 8 bit alignment");
        }

        if (Symbols.Gd32f4Dac1.Value)
        {
            Gd32f4Dac1Trig = this.Config<bool>("GD32F4_DAC1_TRIG")
                .Prompt("DAC1 trigger enable")
                .Default(true)
                .Help("DAC1 trigger configuration");
        }

        if (Symbols.Gd32f4Dac1.Value && Gd32f4Dac1Trig.Value)
        {
            Gd32f4Dac1TrigMode = this.Config<int>("GD32F4_DAC1_TRIG_MODE")
                .Prompt("DAC1 trigger source select")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                .Help("0 - TIMER5 TRGO, 1 - TIMER7 TRGO, 2 - TIMER6 TRGO, 3 - TIMER4 TRGO,\n4 - TIMER1 TRGO, 5 - TIMER2 TRGO, 6 - EXTI interrupt line9 event, 7 - software trigger");
        }

        if (Symbols.Gd32f4Dac1.Value && Gd32f4Dac1Trig.Value)
        {
            Gd32f4Dac1TimerFrequency = this.Config<int>("GD32F4_DAC1_TIMER_FREQUENCY")
                .Prompt("DAC1 timer frequency")
                .Default(1000)
                .Help("DAC1 output frequency, only in timer triggrer mode is useful.\nDefault:  1000Hz");
        }

        if (Symbols.Gd32f4Dac1.Value && Gd32f4Dac1Trig.Value)
        {
            Gd32f4Dac1Dma = this.Config<bool>("GD32F4_DAC1_DMA")
                .Prompt("DAC1 DMA")
                .Default(false)
                .Help("When the external trigger is enabled, the DMA request can be enabled by setting the\nDDMAENx bits of the DAC_CTL register. A DMA request will be generated by DAC when an\nexternal hardware trigger (not a software trigger) occurs. The user should note that\nwhen use DMA.\nThe timer and output frequency must also be provided to support the DMA transfer,\nwhen the timer is selected to trigger DAC DMA.");
        }

        if (Gd32f4Dac1Dma.Value)
        {
            Gd32f4Dac1DmaBufferSize = this.Config<int>("GD32F4_DAC1_DMA_BUFFER_SIZE")
                .Prompt("DAC1 DMA buffer size")
                .Default(64);
        }
    }
}

internal sealed class Gd32f4UsartConfigurationMenu : Menu
{
    public enum Usart0DriverConfiguration { Serialdriver, Value1wiredriver }
    public enum Usart1DriverConfiguration { Serialdriver, Value1wiredriver }
    public enum Usart2DriverConfiguration { Serialdriver, Value1wiredriver }
    public enum Uart3DriverConfiguration { Serialdriver, Value1wiredriver }
    public enum Uart4DriverConfiguration { Serialdriver, Value1wiredriver }
    public enum Usart5DriverConfiguration { Serialdriver, Value1wiredriver }
    public enum Uart6DriverConfiguration { Serialdriver, Value1wiredriver }
    public enum Uart7DriverConfiguration { Serialdriver, Value1wiredriver }
    public Choice<Usart0DriverConfiguration> SelectedUsart0DriverConfiguration { get; private set; } = null!;
    public Config<bool> Usart0Rs485 { get; private set; } = null!;
    public Config<int> Usart0Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Gd32f4Usart0Rxdma { get; private set; } = null!;
    public Config<bool> Gd32f4Usart0Txdma { get; private set; } = null!;
    public Choice<Usart1DriverConfiguration> SelectedUsart1DriverConfiguration { get; private set; } = null!;
    public Config<bool> Usart1Rs485 { get; private set; } = null!;
    public Config<int> Usart1Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Gd32f4Usart1Rxdma { get; private set; } = null!;
    public Config<bool> Gd32f4Usart1Txdma { get; private set; } = null!;
    public Choice<Usart2DriverConfiguration> SelectedUsart2DriverConfiguration { get; private set; } = null!;
    public Config<bool> Usart2Rs485 { get; private set; } = null!;
    public Config<int> Usart2Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Gd32f4Usart2Rxdma { get; private set; } = null!;
    public Config<bool> Gd32f4Usart2Txdma { get; private set; } = null!;
    public Choice<Uart3DriverConfiguration> SelectedUart3DriverConfiguration { get; private set; } = null!;
    public Config<bool> Uart3Rs485 { get; private set; } = null!;
    public Config<int> Uart3Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Gd32f4Uart3Rxdma { get; private set; } = null!;
    public Config<bool> Gd32f4Uart3Txdma { get; private set; } = null!;
    public Choice<Uart4DriverConfiguration> SelectedUart4DriverConfiguration { get; private set; } = null!;
    public Config<bool> Uart4Rs485 { get; private set; } = null!;
    public Config<int> Uart4Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Gd32f4Uart4Rxdma { get; private set; } = null!;
    public Config<bool> Gd32f4Uart4Txdma { get; private set; } = null!;
    public Choice<Usart5DriverConfiguration> SelectedUsart5DriverConfiguration { get; private set; } = null!;
    public Config<bool> Usart5Rs485 { get; private set; } = null!;
    public Config<int> Usart5Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Gd32f4Usart5Rxdma { get; private set; } = null!;
    public Config<bool> Gd32f4Usart5Txdma { get; private set; } = null!;
    public Choice<Uart6DriverConfiguration> SelectedUart6DriverConfiguration { get; private set; } = null!;
    public Config<bool> Uart6Rs485 { get; private set; } = null!;
    public Config<int> Uart6Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Gd32f4Uart6Rxdma { get; private set; } = null!;
    public Config<bool> Gd32f4Uart6Txdma { get; private set; } = null!;
    public Choice<Uart7DriverConfiguration> SelectedUart7DriverConfiguration { get; private set; } = null!;
    public Config<bool> Uart7Rs485 { get; private set; } = null!;
    public Config<int> Uart7Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Gd32f4Uart7Rxdma { get; private set; } = null!;
    public Config<bool> Gd32f4Uart7Txdma { get; private set; } = null!;
    public Gd32f4SerialDriverConfigurationMenu SerialDriverConfiguration { get; private set; } = null!;
    public Config<int> Gd32f4PmSerialActivity { get; private set; } = null!;

    internal Gd32f4UsartConfigurationMenu() : base("USART Configuration")
    {
        this.Comment("USART Device Configuration");

        if (Symbols.Gd32f4Usart0.Value)
        {
            SelectedUsart0DriverConfiguration = this.Choice<Usart0DriverConfiguration>(choice =>
            {
                choice.Prompt("USART0 Driver Configuration");
                choice.Default(Usart0DriverConfiguration.Serialdriver);

                choice.Option(Usart0DriverConfiguration.Serialdriver, "GD32F4_USART0_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Usart0DriverConfiguration.Serialdriver))
                {
                    Symbols.Usart0Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.Gd32f4Serialdriver.Value = true;
                }

                choice.Option(Usart0DriverConfiguration.Value1wiredriver, "GD32F4_USART0_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Usart0DriverConfiguration.Value1wiredriver))
                {
                    Symbols.Gd32f41Wiredriver.Value = true;
                }
            });
        }

        if (SelectedUsart0DriverConfiguration.Is(Usart0DriverConfiguration.Serialdriver))
        {
            Usart0Rs485 = this.Config<bool>("USART0_RS485")
                .Prompt("Enable RS-485 on USART0")
                .Default(false)
                .Help("USART0 RS-485 function configuration. If the user configure the RS-485 on\nUSART, the user's should to provide GPIO_USART0_RS485_DIR pin definition\nin board initialization.\nAnd it cannot be used with GD32F4_USART0_RXDMA currently.");

            if (Usart0Rs485.Value)
            {
                Usart0Rs485DirPolarity = this.Config<int>("USART0_RS485_DIR_POLARITY")
                    .Prompt("Configure USART0 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of GPIO_USART0_RS485_DIR pin for RS-485 on USART0.\nThe state on DIR pin: 0 - receive , 1 - transmit.");
            }

            if (Symbols.Gd32f4Dma1.Value)
            {
                Gd32f4Usart0Rxdma = this.Config<bool>("GD32F4_USART0_RXDMA")
                    .Prompt("USART0 Rx DMA")
                    .Default(false)
                    .Help("To reduce the burden of the processor in fast data transmit, DMA can be used to\naccess the receiving data buffer.");
                if (Symbols.Gd32f4Usart0Rxdma.Value)
                {
                    Symbols.Gd32f4UsartRxdma.Value = true;
                    Symbols.Usart0Rxdma.Value = true;
                }
            }

            if (Symbols.Gd32f4Dma1.Value)
            {
                Gd32f4Usart0Txdma = this.Config<bool>("GD32F4_USART0_TXDMA")
                    .Prompt("USART0 Tx DMA")
                    .Default(false)
                    .Help("To reduce the burden of the processor in fast data transmit, DMA can be used to\naccess the transmitting data buffer.");
                if (Symbols.Gd32f4Usart0Txdma.Value)
                {
                    Symbols.Gd32f4UsartTxdma.Raw = "y";
                    Symbols.Usart0Txdma.Value = true;
                }
            }
        }

        if (Symbols.Gd32f4Usart1.Value)
        {
            SelectedUsart1DriverConfiguration = this.Choice<Usart1DriverConfiguration>(choice =>
            {
                choice.Prompt("USART1 Driver Configuration");
                choice.Default(Usart1DriverConfiguration.Serialdriver);

                choice.Option(Usart1DriverConfiguration.Serialdriver, "GD32F4_USART1_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Usart1DriverConfiguration.Serialdriver))
                {
                    Symbols.Usart1Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.Gd32f4Serialdriver.Value = true;
                }

                choice.Option(Usart1DriverConfiguration.Value1wiredriver, "GD32F4_USART1_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Usart1DriverConfiguration.Value1wiredriver))
                {
                    Symbols.Gd32f41Wiredriver.Value = true;
                }
            });
        }

        if (SelectedUsart1DriverConfiguration.Is(Usart1DriverConfiguration.Serialdriver))
        {
            Usart1Rs485 = this.Config<bool>("USART1_RS485")
                .Prompt("Enable RS-485 on USART1")
                .Default(false)
                .Help("USART1 RS-485 function configuration. If the user configure the RS-485 on\nUSART, the user's should to provide GPIO_USART0_RS485_DIR pin definition\nin board initialization.\nAnd it cannot be used with GD32F4_USART1_RXDMA currently.");

            if (Usart1Rs485.Value)
            {
                Usart1Rs485DirPolarity = this.Config<int>("USART1_RS485_DIR_POLARITY")
                    .Prompt("Configure USART1 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of GPIO_USART1_RS485_DIR pin for RS-485 on USART1.\nThe state on DIR pin: 0 - receive , 1 - transmit.");
            }

            if (Symbols.Gd32f4Dma0.Value)
            {
                Gd32f4Usart1Rxdma = this.Config<bool>("GD32F4_USART1_RXDMA")
                    .Prompt("USART1 Rx DMA")
                    .Default(false)
                    .Help("To reduce the burden of the processor in fast data transmit, DMA can be used to\naccess the receiving data buffer.");
                if (Symbols.Gd32f4Usart1Rxdma.Value)
                {
                    Symbols.Gd32f4UsartRxdma.Value = true;
                    Symbols.Usart1Rxdma.Value = true;
                }
            }

            if (Symbols.Gd32f4Dma0.Value)
            {
                Gd32f4Usart1Txdma = this.Config<bool>("GD32F4_USART1_TXDMA")
                    .Prompt("USART1 Tx DMA")
                    .Default(false)
                    .Help("To reduce the burden of the processor in fast data transmit, DMA can be used to\naccess the transmitting data buffer.");
                if (Symbols.Gd32f4Usart1Txdma.Value)
                {
                    Symbols.Gd32f4UsartTxdma.Raw = "y";
                    Symbols.Usart1Txdma.Value = true;
                }
            }
        }

        if (Symbols.Gd32f4Usart2.Value)
        {
            SelectedUsart2DriverConfiguration = this.Choice<Usart2DriverConfiguration>(choice =>
            {
                choice.Prompt("USART2 Driver Configuration");
                choice.Default(Usart2DriverConfiguration.Serialdriver);

                choice.Option(Usart2DriverConfiguration.Serialdriver, "GD32F4_USART2_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Usart2DriverConfiguration.Serialdriver))
                {
                    Symbols.Usart2Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.Gd32f4Serialdriver.Value = true;
                }

                choice.Option(Usart2DriverConfiguration.Value1wiredriver, "GD32F4_USART2_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Usart2DriverConfiguration.Value1wiredriver))
                {
                    Symbols.Gd32f41Wiredriver.Value = true;
                }
            });
        }

        if (SelectedUsart2DriverConfiguration.Is(Usart2DriverConfiguration.Serialdriver))
        {
            Usart2Rs485 = this.Config<bool>("USART2_RS485")
                .Prompt("Enable RS-485 on USART2")
                .Default(false)
                .Help("USART2 RS-485 function configuration. If the user configure the RS-485 on\nUSART, the user's should to provide GPIO_USART2_RS485_DIR pin definition\nin board initialization.\nAnd it cannot be used with GD32F4_USART2_RXDMA currently.");

            if (Usart1Rs485.Value)
            {
                Usart2Rs485DirPolarity = this.Config<int>("USART2_RS485_DIR_POLARITY")
                    .Prompt("Configure USART2 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of GPIO_USART2_RS485_DIR pin for RS-485 on USART2.\nThe state on DIR pin: 0 - receive , 1 - transmit.");
            }

            if (Symbols.Gd32f4Dma0.Value)
            {
                Gd32f4Usart2Rxdma = this.Config<bool>("GD32F4_USART2_RXDMA")
                    .Prompt("USART2 Rx DMA")
                    .Default(false)
                    .Help("To reduce the burden of the processor in fast data transmit, DMA can be used to\naccess the receiving data buffer.");
                if (Symbols.Gd32f4Usart2Rxdma.Value)
                {
                    Symbols.Gd32f4UsartRxdma.Value = true;
                    Symbols.Usart2Rxdma.Value = true;
                }
            }

            if (Symbols.Gd32f4Dma0.Value)
            {
                Gd32f4Usart2Txdma = this.Config<bool>("GD32F4_USART2_TXDMA")
                    .Prompt("USART2 Tx DMA")
                    .Default(false)
                    .Help("To reduce the burden of the processor in fast data transmit, DMA can be used to\naccess the transmitting data buffer.");
                if (Symbols.Gd32f4Usart2Txdma.Value)
                {
                    Symbols.Gd32f4UsartTxdma.Raw = "y";
                    Symbols.Usart2Txdma.Value = true;
                }
            }
        }

        if (Symbols.Gd32f4Uart3.Value)
        {
            SelectedUart3DriverConfiguration = this.Choice<Uart3DriverConfiguration>(choice =>
            {
                choice.Prompt("UART3 Driver Configuration");
                choice.Default(Uart3DriverConfiguration.Serialdriver);

                choice.Option(Uart3DriverConfiguration.Serialdriver, "GD32F4_UART3_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Uart3DriverConfiguration.Serialdriver))
                {
                    Symbols.Uart3Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.Gd32f4Serialdriver.Value = true;
                }

                choice.Option(Uart3DriverConfiguration.Value1wiredriver, "GD32F4_UART3_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Uart3DriverConfiguration.Value1wiredriver))
                {
                    Symbols.Gd32f41Wiredriver.Value = true;
                }
            });
        }

        if (SelectedUart3DriverConfiguration.Is(Uart3DriverConfiguration.Serialdriver))
        {
            Uart3Rs485 = this.Config<bool>("UART3_RS485")
                .Prompt("Enable RS-485 on UART3")
                .Default(false)
                .Help("UART3 RS-485 function configuration. If the user configure the RS-485 on\nUART, the user's should to provide UART3_RS485_DIR_POLARITY pin definition\nin board initialization.\nAnd it cannot be used with GD32F4_UART3_RXDMA currently.");

            if (Uart3Rs485.Value)
            {
                Uart3Rs485DirPolarity = this.Config<int>("UART3_RS485_DIR_POLARITY")
                    .Prompt("Configure UART3 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of GPIO_UART3_RS485_DIR pin for RS-485 on UART3.\nThe state on DIR pin: 0 - receive , 1 - transmit.");
            }

            if (Symbols.Gd32f4Dma0.Value)
            {
                Gd32f4Uart3Rxdma = this.Config<bool>("GD32F4_UART3_RXDMA")
                    .Prompt("UART3 Rx DMA")
                    .Default(false)
                    .Help("To reduce the burden of the processor in fast data transmit, DMA can be used to\naccess the receiving data buffer.");
                if (Symbols.Gd32f4Uart3Rxdma.Value)
                {
                    Symbols.Gd32f4UsartRxdma.Value = true;
                    Symbols.Uart3Rxdma.Value = true;
                }
            }

            if (Symbols.Gd32f4Dma0.Value)
            {
                Gd32f4Uart3Txdma = this.Config<bool>("GD32F4_UART3_TXDMA")
                    .Prompt("UART3 Tx DMA")
                    .Default(false)
                    .Help("To reduce the burden of the processor in fast data transmit, DMA can be used to\naccess the transmit data buffer.");
                if (Symbols.Gd32f4Uart3Txdma.Value)
                {
                    Symbols.Gd32f4UsartTxdma.Raw = "y";
                    Symbols.Uart3Txdma.Value = true;
                }
            }
        }

        if (Symbols.Gd32f4Uart4.Value)
        {
            SelectedUart4DriverConfiguration = this.Choice<Uart4DriverConfiguration>(choice =>
            {
                choice.Prompt("UART4 Driver Configuration");
                choice.Default(Uart4DriverConfiguration.Serialdriver);

                choice.Option(Uart4DriverConfiguration.Serialdriver, "GD32F4_UART4_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Uart4DriverConfiguration.Serialdriver))
                {
                    Symbols.Uart4Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.Gd32f4Serialdriver.Value = true;
                }

                choice.Option(Uart4DriverConfiguration.Value1wiredriver, "GD32F4_UART4_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Uart4DriverConfiguration.Value1wiredriver))
                {
                    Symbols.Gd32f41Wiredriver.Value = true;
                }
            });
        }

        if (SelectedUart4DriverConfiguration.Is(Uart4DriverConfiguration.Serialdriver))
        {
            Uart4Rs485 = this.Config<bool>("UART4_RS485")
                .Prompt("Enable RS-485 on UART4")
                .Default(false)
                .Help("UART4 RS-485 function configuration. If the user configure the RS-485 on\nUART, the user's should to provide UART4_RS485_DIR_POLARITY pin definition\nin board initialization.\nAnd it cannot be used with GD32F4_UART4_RXDMA currently.");

            if (Uart4Rs485.Value)
            {
                Uart4Rs485DirPolarity = this.Config<int>("UART4_RS485_DIR_POLARITY")
                    .Prompt("Configure UART4 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of GPIO_UART4_RS485_DIR pin for RS-485 on UART4.\nThe state on DIR pin: 0 - receive , 1 - transmit.");
            }

            if (Symbols.Gd32f4Dma0.Value)
            {
                Gd32f4Uart4Rxdma = this.Config<bool>("GD32F4_UART4_RXDMA")
                    .Prompt("UART4 Rx DMA")
                    .Default(false)
                    .Help("To reduce the burden of the processor in fast data transmit, DMA can be used to\naccess the receiving data buffer.");
                if (Symbols.Gd32f4Uart4Rxdma.Value)
                {
                    Symbols.Gd32f4UsartRxdma.Value = true;
                    Symbols.Uart4Rxdma.Value = true;
                }
            }

            if (Symbols.Gd32f4Dma0.Value)
            {
                Gd32f4Uart4Txdma = this.Config<bool>("GD32F4_UART4_TXDMA")
                    .Prompt("UART4 Tx DMA")
                    .Default(false)
                    .Help("To reduce the burden of the processor in fast data transmit, DMA can be used to\naccess the transmit data buffer.");
                if (Symbols.Gd32f4Uart4Txdma.Value)
                {
                    Symbols.Gd32f4UsartTxdma.Raw = "y";
                    Symbols.Uart4Txdma.Value = true;
                }
            }
        }

        if (Symbols.Gd32f4Usart5.Value)
        {
            SelectedUsart5DriverConfiguration = this.Choice<Usart5DriverConfiguration>(choice =>
            {
                choice.Prompt("USART5 Driver Configuration");
                choice.Default(Usart5DriverConfiguration.Serialdriver);

                choice.Option(Usart5DriverConfiguration.Serialdriver, "GD32F4_USART5_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Usart5DriverConfiguration.Serialdriver))
                {
                    Symbols.Usart5Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.Gd32f4Serialdriver.Value = true;
                }

                choice.Option(Usart5DriverConfiguration.Value1wiredriver, "GD32F4_USART5_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Usart5DriverConfiguration.Value1wiredriver))
                {
                    Symbols.Gd32f41Wiredriver.Value = true;
                }
            });
        }

        if (SelectedUsart5DriverConfiguration.Is(Usart5DriverConfiguration.Serialdriver))
        {
            Usart5Rs485 = this.Config<bool>("USART5_RS485")
                .Prompt("Enable RS-485 on USART5")
                .Default(false)
                .Help("USART5 RS-485 function configuration. If the user configure the RS-485 on\nUSART, the user's should to provide GPIO_USART5_RS485_DIR pin definition\nin board initialization.\nAnd it cannot be used with GD32F4_USART5_RXDMA currently.");

            if (Usart1Rs485.Value)
            {
                Usart5Rs485DirPolarity = this.Config<int>("USART5_RS485_DIR_POLARITY")
                    .Prompt("Configure USART5 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of GPIO_USART5_RS485_DIR pin for RS-485 on USART5.\nThe state on DIR pin: 0 - receive , 1 - transmit.");
            }

            if (Symbols.Gd32f4Dma1.Value)
            {
                Gd32f4Usart5Rxdma = this.Config<bool>("GD32F4_USART5_RXDMA")
                    .Prompt("USART5 Rx DMA")
                    .Default(false)
                    .Help("To reduce the burden of the processor in fast data transmit, DMA can be used to\naccess the receiving data buffer.");
                if (Symbols.Gd32f4Usart5Rxdma.Value)
                {
                    Symbols.Gd32f4UsartRxdma.Value = true;
                    Symbols.Usart5Rxdma.Value = true;
                }
            }

            if (Symbols.Gd32f4Dma1.Value)
            {
                Gd32f4Usart5Txdma = this.Config<bool>("GD32F4_USART5_TXDMA")
                    .Prompt("USART5 Tx DMA")
                    .Default(false)
                    .Help("To reduce the burden of the processor in fast data transmit, DMA can be used to\naccess the transmitting data buffer.");
                if (Symbols.Gd32f4Usart5Txdma.Value)
                {
                    Symbols.Gd32f4UsartTxdma.Raw = "y";
                    Symbols.Usart5Txdma.Value = true;
                }
            }
        }

        if (Symbols.Gd32f4Uart6.Value)
        {
            SelectedUart6DriverConfiguration = this.Choice<Uart6DriverConfiguration>(choice =>
            {
                choice.Prompt("UART6 Driver Configuration");
                choice.Default(Uart6DriverConfiguration.Serialdriver);

                choice.Option(Uart6DriverConfiguration.Serialdriver, "GD32F4_UART6_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Uart6DriverConfiguration.Serialdriver))
                {
                    Symbols.Uart6Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.Gd32f4Serialdriver.Value = true;
                }

                choice.Option(Uart6DriverConfiguration.Value1wiredriver, "GD32F4_UART6_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Uart6DriverConfiguration.Value1wiredriver))
                {
                    Symbols.Gd32f41Wiredriver.Value = true;
                }
            });
        }

        if (SelectedUart6DriverConfiguration.Is(Uart6DriverConfiguration.Serialdriver))
        {
            Uart6Rs485 = this.Config<bool>("UART6_RS485")
                .Prompt("Enable RS-485 on UART6")
                .Default(false)
                .Help("UART6 RS-485 function configuration. If the user configure the RS-485 on\nUART, the user's should to provide UART6_RS485_DIR_POLARITY pin definition\nin board initialization.\nAnd it cannot be used with GD32F4_UART6_RXDMA currently.");

            if (Uart6Rs485.Value)
            {
                Uart6Rs485DirPolarity = this.Config<int>("UART6_RS485_DIR_POLARITY")
                    .Prompt("Configure UART6 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of GPIO_UART6_RS485_DIR pin for RS-485 on UART6.\nThe state on DIR pin: 0 - receive , 1 - transmit.");
            }

            if (Symbols.Gd32f4Dma0.Value)
            {
                Gd32f4Uart6Rxdma = this.Config<bool>("GD32F4_UART6_RXDMA")
                    .Prompt("UART6 Rx DMA")
                    .Default(false)
                    .Help("To reduce the burden of the processor in fast data transmit, DMA can be used to\naccess the receiving data buffer.");
                if (Symbols.Gd32f4Uart6Rxdma.Value)
                {
                    Symbols.Gd32f4UsartRxdma.Value = true;
                    Symbols.Uart6Rxdma.Value = true;
                }
            }

            if (Symbols.Gd32f4Dma0.Value)
            {
                Gd32f4Uart6Txdma = this.Config<bool>("GD32F4_UART6_TXDMA")
                    .Prompt("UART6 Tx DMA")
                    .Default(false)
                    .Help("To reduce the burden of the processor in fast data transmit, DMA can be used to\naccess the transmit data buffer.");
                if (Symbols.Gd32f4Uart6Txdma.Value)
                {
                    Symbols.Gd32f4UsartTxdma.Raw = "y";
                    Symbols.Uart6Txdma.Value = true;
                }
            }
        }

        if (Symbols.Gd32f4Uart7.Value)
        {
            SelectedUart7DriverConfiguration = this.Choice<Uart7DriverConfiguration>(choice =>
            {
                choice.Prompt("UART7 Driver Configuration");
                choice.Default(Uart7DriverConfiguration.Serialdriver);

                choice.Option(Uart7DriverConfiguration.Serialdriver, "GD32F4_UART7_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Uart7DriverConfiguration.Serialdriver))
                {
                    Symbols.Uart7Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.Gd32f4Serialdriver.Value = true;
                }

                choice.Option(Uart7DriverConfiguration.Value1wiredriver, "GD32F4_UART7_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Uart7DriverConfiguration.Value1wiredriver))
                {
                    Symbols.Gd32f41Wiredriver.Value = true;
                }
            });
        }

        if (SelectedUart7DriverConfiguration.Is(Uart7DriverConfiguration.Serialdriver))
        {
            Uart7Rs485 = this.Config<bool>("UART7_RS485")
                .Prompt("Enable RS-485 on UART7")
                .Default(false)
                .Help("UART7 RS-485 function configuration. If the user configure the RS-485 on\nUART, the user's should to provide UART7_RS485_DIR_POLARITY pin definition\nin board initialization.\nAnd it cannot be used with GD32F4_UART7_RXDMA currently.");

            if (Uart7Rs485.Value)
            {
                Uart7Rs485DirPolarity = this.Config<int>("UART7_RS485_DIR_POLARITY")
                    .Prompt("Configure UART7 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of GPIO_UART7_RS485_DIR pin for RS-485 on UART7.\nThe state on DIR pin: 0 - receive , 1 - transmit.");
            }

            if (Symbols.Gd32f4Dma0.Value)
            {
                Gd32f4Uart7Rxdma = this.Config<bool>("GD32F4_UART7_RXDMA")
                    .Prompt("UART7 Rx DMA")
                    .Default(false)
                    .Help("To reduce the burden of the processor in fast data transmit, DMA can be used to\naccess the receiving data buffer.");
                if (Symbols.Gd32f4Uart7Rxdma.Value)
                {
                    Symbols.Gd32f4UsartRxdma.Value = true;
                    Symbols.Uart7Rxdma.Value = true;
                }
            }

            if (Symbols.Gd32f4Dma0.Value)
            {
                Gd32f4Uart7Txdma = this.Config<bool>("GD32F4_UART7_TXDMA")
                    .Prompt("UART7 Tx DMA")
                    .Default(false)
                    .Help("To reduce the burden of the processor in fast data transmit, DMA can be used to\naccess the transmit data buffer.");
                if (Symbols.Gd32f4Uart7Txdma.Value)
                {
                    Symbols.Gd32f4UsartTxdma.Raw = "y";
                    Symbols.Uart7Txdma.Value = true;
                }
            }
        }

        if (Symbols.Gd32f4Serialdriver.Value)
        {
            SerialDriverConfiguration = this.Add(new Gd32f4SerialDriverConfigurationMenu());
        }

        if (Symbols.Pm.Value)
        {
            Gd32f4PmSerialActivity = this.Config<int>("GD32F4_PM_SERIAL_ACTIVITY")
                .Prompt("PM serial activity")
                .Default(10)
                .Help("PM activity reported to power management logic on every serial\ninterrupt.");
        }
    }
}

internal sealed class Gd32f4I2cConfigurationMenu : Menu
{
    public Config<bool> Gd32f4I2cDyntimeo { get; private set; } = null!;
    public Config<int> Gd32f4I2cDyntimeoUsecperbyte { get; private set; } = null!;
    public Config<int> Gd32f4I2cDyntimeoStartstop { get; private set; } = null!;
    public Config<int> Gd32f4I2cTimeosec { get; private set; } = null!;
    public Config<int> Gd32f4I2cTimeoms { get; private set; } = null!;
    public Config<int> Gd32f4I2cTimeoticks { get; private set; } = null!;
    public Config<bool> Gd32f4I2cDuty169 { get; private set; } = null!;
    public Config<bool> Gd32f4I2cDma { get; private set; } = null!;

    internal Gd32f4I2cConfigurationMenu() : base("I2C Configuration")
    {
        if (Symbols.Gd32f4I2c.Value)
        {
            Gd32f4I2cDyntimeo = this.Config<bool>("GD32F4_I2C_DYNTIMEO")
                .Prompt("Use dynamic timeouts")
                .Default(false);
        }

        if (Gd32f4I2cDyntimeo.Value)
        {
            Gd32f4I2cDyntimeoUsecperbyte = this.Config<int>("GD32F4_I2C_DYNTIMEO_USECPERBYTE")
                .Prompt("Timeout microseconds per Byte")
                .Default(500);
        }

        if (Gd32f4I2cDyntimeo.Value)
        {
            Gd32f4I2cDyntimeoStartstop = this.Config<int>("GD32F4_I2C_DYNTIMEO_STARTSTOP")
                .Prompt("Timeout for Start/stop (milliseconds)")
                .Default(1000);
        }

        if (Symbols.Gd32f4I2c.Value)
        {
            Gd32f4I2cTimeosec = this.Config<int>("GD32F4_I2C_TIMEOSEC")
                .Prompt("Timeout seconds")
                .Default(0);
        }

        if (Symbols.Gd32f4I2c.Value && !Gd32f4I2cDyntimeo.Value)
        {
            Gd32f4I2cTimeoms = this.Config<int>("GD32F4_I2C_TIMEOMS")
                .Prompt("Timeout milliseconds")
                .Default(500);
        }

        if (Symbols.Gd32f4I2c.Value && !Gd32f4I2cDyntimeo.Value)
        {
            Gd32f4I2cTimeoticks = this.Config<int>("GD32F4_I2C_TIMEOTICKS")
                .Prompt("Timeout for Done and Stop (ticks)")
                .Default(500);
        }

        if (Symbols.Gd32f4I2c.Value)
        {
            Gd32f4I2cDuty169 = this.Config<bool>("GD32F4_I2C_DUTY16_9")
                .Prompt("Frequency with Tlow/Thigh = 16/9")
                .Default(false);
        }

        if (Symbols.Gd32f4I2c.Value && Symbols.Gd32f4Dma0.Value && !Symbols.I2cPolled.Value)
        {
            Gd32f4I2cDma = this.Config<bool>("GD32F4_I2C_DMA")
                .Prompt("I2C DMA Support")
                .Default(false)
                .Help("This option enables the DMA for I2C transfers.\nNote: The user can define CONFIG_I2C_DMAPRIO: a custom priority value for the\nI2C dma channel, else the default priority level is set to medium.");
        }
    }
}

internal sealed class Gd32f4RtcConfigurationMenu : Menu
{
    public enum RtcClockSource { Lxtalclock, Irc16mclock, Hxtalclock }
    public Config<int> Gd32f4RtcMagicReg { get; private set; } = null!;
    public Config<Hex> Gd32f4RtcMagic { get; private set; } = null!;
    public Config<Hex> Gd32f4RtcMagicTimeSet { get; private set; } = null!;
    public Choice<RtcClockSource> SelectedRtcClockSource { get; private set; } = null!;

    internal Gd32f4RtcConfigurationMenu() : base("RTC Configuration")
    {
        if (!Symbols.Gd32f4HaveRtcCounter.Value)
        {
            Gd32f4RtcMagicReg = this.Config<int>("GD32F4_RTC_MAGIC_REG")
                .Prompt("BKP register")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("19"))
                .Help("The BKP register used to store/check the Magic value to determine if\nRTC is already setup");
        }

        if (!Symbols.Gd32f4HaveRtcCounter.Value)
        {
            Gd32f4RtcMagic = this.Config<Hex>("GD32F4_RTC_MAGIC")
                .Prompt("RTC Magic 1")
                .Default(static () => RuleValue.From("0xfacefeed"))
                .Help("Value used as Magic to determine if the RTC is already setup");
        }

        if (!Symbols.Gd32f4HaveRtcCounter.Value)
        {
            Gd32f4RtcMagicTimeSet = this.Config<Hex>("GD32F4_RTC_MAGIC_TIME_SET")
                .Prompt("RTC Magic 2")
                .Default(static () => RuleValue.From("0xf00dface"))
                .Help("Value used as Magic to determine if the RTC has been setup and has\ntime set");
        }

        SelectedRtcClockSource = this.Choice<RtcClockSource>(choice =>
        {
            choice.Prompt("RTC clock source");
            choice.Default(RtcClockSource.Lxtalclock);

            choice.Option(RtcClockSource.Lxtalclock, "GD32F4_RTC_LXTALCLOCK", "LXTAL clock")
                .Help("The RTC clock source is the LXTAL clock");

            choice.Option(RtcClockSource.Irc16mclock, "GD32F4_RTC_IRC16MCLOCK", "IRC16M clock")
                .Help("The RTC clock source is the IRC16M clock");

            choice.Option(RtcClockSource.Hxtalclock, "GD32F4_RTC_HXTALCLOCK", "HXTAL clock")
                .Help("The RTC clock source is the HXTAL clock, divided down to 1MHz.");
        });
    }
}

internal sealed class Gd32f4SdioConfigurationMenu : Menu
{
    public Config<bool> Gd32f4SdioCard { get; private set; } = null!;
    public Config<bool> Gd32f4SdioPullup { get; private set; } = null!;
    public Config<bool> Gd32f4SdioDma { get; private set; } = null!;
    public Config<bool> Gd32f4SdioWidthD1Only { get; private set; } = null!;

    internal Gd32f4SdioConfigurationMenu() : base("SDIO Configuration")
    {
        Gd32f4SdioCard = this.Config<bool>("GD32F4_SDIO_CARD")
            .Prompt("SDIO Card support")
            .Default(false)
            .Help("Build in additional support needed only for SDIO cards (vs. SD\nmemory cards)");

        Gd32f4SdioPullup = this.Config<bool>("GD32F4_SDIO_PULLUP")
            .Prompt("Enable internal Pull-Ups")
            .Default(false)
            .Help("If you are using an external SDCard module that does not have the\npull-up resistors for the SDIO interface (like the Gadgeteer SD Card\nModule) then enable this option to activate the internal pull-up\nresistors.");

        if (Symbols.Gd32f4Dma1.Value)
        {
            Gd32f4SdioDma = this.Config<bool>("GD32F4_SDIO_DMA")
                .Prompt("Support DMA data transfers")
                .Help("Support DMA data transfers.  Requires GD32_SDIO and config GD32_DMA1.");
            if (Symbols.Gd32f4SdioDma.Value)
            {
                Symbols.SdioDma.Value = true;
            }
        }

        Gd32f4SdioWidthD1Only = this.Config<bool>("GD32F4_SDIO_WIDTH_D1_ONLY")
            .Prompt("Use D1 only")
            .Default(false)
            .Help("Select 1-bit transfer mode.  Default: 4-bit transfer mode.");
    }
}

internal sealed class Gd32f4SpiConfigurationMenu : Menu
{
    public Config<bool> Gd32f4SpiInterrupt { get; private set; } = null!;
    public Config<bool> Gd32f4SpiDma { get; private set; } = null!;
    public Config<int> Gd32f4SpiDmathreshold { get; private set; } = null!;
    public Config<bool> Gd32f4Spi0Dma { get; private set; } = null!;
    public Config<int> Gd32f4Spi0DmaBuffer { get; private set; } = null!;
    public Config<bool> Gd32f4Spi1Dma { get; private set; } = null!;
    public Config<int> Gd32f4Spi1DmaBuffer { get; private set; } = null!;
    public Config<bool> Gd32f4Spi2Dma { get; private set; } = null!;
    public Config<int> Gd32f4Spi2DmaBuffer { get; private set; } = null!;
    public Config<bool> Gd32f3Spi3Dma { get; private set; } = null!;
    public Config<int> Gd32f4Spi3DmaBuffer { get; private set; } = null!;
    public Config<bool> Gd32f4Spi4Dma { get; private set; } = null!;
    public Config<int> Gd32f4Spi4DmaBuffer { get; private set; } = null!;
    public Config<bool> Gd32f4Spi5Dma { get; private set; } = null!;
    public Config<int> Gd32f4Spi5DmaBuffer { get; private set; } = null!;

    internal Gd32f4SpiConfigurationMenu() : base("SPI Configuration")
    {
        Gd32f4SpiInterrupt = this.Config<bool>("GD32F4_SPI_INTERRUPT")
            .Prompt("Support SPI interrupt")
            .Default(false)
            .Help("Select to support SPI interrupt. Non-interrupt-driven,poll-waiting is recommended\nif the interrupt rate would be to high in the interrupt driven case.");

        if (Symbols.Gd32f4Dma.Value && !Gd32f4SpiInterrupt.Value)
        {
            Gd32f4SpiDma = this.Config<bool>("GD32F4_SPI_DMA")
                .Prompt("SPI DMA")
                .Default(false)
                .Help("Use DMA to improve SPI transfer performance.\nShould not used with GD32F4_SPI_INTERRUPT at the same time.");
        }

        if (Gd32f4SpiDma.Value)
        {
            Gd32f4SpiDmathreshold = this.Config<int>("GD32F4_SPI_DMATHRESHOLD")
                .Prompt("SPI DMA threshold")
                .Default(4)
                .Help("When SPI DMA is enabled, if transfers size is less than GD32F4_SPI_DMATHRESHOLD,\nthe data transfer will still be performed by polling logic.");
        }

        if (Symbols.Gd32f4Spi0.Value && Gd32f4SpiDma.Value)
        {
            Gd32f4Spi0Dma = this.Config<bool>("GD32F4_SPI0_DMA")
                .Prompt("SPI0 DMA")
                .Default(false)
                .Help("Use DMA to improve SPI0 transfer performance.\nShould enable GD32F4 DMA1.");
        }

        if (Gd32f4Spi0Dma.Value)
        {
            Gd32f4Spi0DmaBuffer = this.Config<int>("GD32F4_SPI0_DMA_BUFFER")
                .Prompt("SPI0 DMA buffer size")
                .Default(0)
                .Help("DMA buffer for SPI0 RX and TX DMA, recommended buffer size is a multiple of 4.");
        }

        if (Symbols.Gd32f4Spi1.Value && Gd32f4SpiDma.Value)
        {
            Gd32f4Spi1Dma = this.Config<bool>("GD32F4_SPI1_DMA")
                .Prompt("SPI1 DMA")
                .Default(false)
                .Help("Use DMA to improve SPI1 transfer performance.\nShould enable GD32F4 DMA0.");
        }

        if (Gd32f4Spi1Dma.Value)
        {
            Gd32f4Spi1DmaBuffer = this.Config<int>("GD32F4_SPI1_DMA_BUFFER")
                .Prompt("SPI1 DMA buffer size")
                .Default(0)
                .Help("DMA buffer for SPI1 RX and TX DMA, recommended buffer size is a multiple of 4.");
        }

        if (Symbols.Gd32f4Spi2.Value && Gd32f4SpiDma.Value)
        {
            Gd32f4Spi2Dma = this.Config<bool>("GD32F4_SPI2_DMA")
                .Prompt("SPI2 DMA")
                .Default(false)
                .Help("Use DMA to improve SPI1 transfer performance.\nShould enable GD32F4 DMA0.");
        }

        if (Gd32f4Spi2Dma.Value)
        {
            Gd32f4Spi2DmaBuffer = this.Config<int>("GD32F4_SPI2_DMA_BUFFER")
                .Prompt("SPI2 DMA buffer size")
                .Default(0)
                .Help("DMA buffer for SPI2 RX and TX DMA, recommended buffer size is a multiple of 4.");
        }

        if (Symbols.Gd32f4Spi3.Value && Gd32f4SpiDma.Value)
        {
            Gd32f3Spi3Dma = this.Config<bool>("GD32F3_SPI3_DMA")
                .Prompt("SPI3 DMA")
                .Default(false)
                .Help("Use DMA to improve SPI3 transfer performance.\nShould enable GD32F4 DMA1.");
        }

        if (Symbols.Gd32f4Spi3Dma.Raw)
        {
            Gd32f4Spi3DmaBuffer = this.Config<int>("GD32F4_SPI3_DMA_BUFFER")
                .Prompt("SPI3 DMA buffer size")
                .Default(0)
                .Help("DMA buffer for SPI3 RX and TX DMA, recommended buffer size is a multiple of 4.");
        }

        if (Symbols.Gd32f4Spi4.Value && Gd32f4SpiDma.Value)
        {
            Gd32f4Spi4Dma = this.Config<bool>("GD32F4_SPI4_DMA")
                .Prompt("SPI4 DMA")
                .Default(false)
                .Help("Use DMA to improve SPI4 transfer performance.\nShould enable GD32F4 DMA1.");
        }

        if (Gd32f4Spi4Dma.Value)
        {
            Gd32f4Spi4DmaBuffer = this.Config<int>("GD32F4_SPI4_DMA_BUFFER")
                .Prompt("SPI4 DMA buffer size")
                .Default(0)
                .Help("DMA buffer for SPI4 RX and TX DMA, recommended buffer size is a multiple of 4.");
        }

        if (Symbols.Gd32f4Spi5.Value && Gd32f4SpiDma.Value)
        {
            Gd32f4Spi5Dma = this.Config<bool>("GD32F4_SPI5_DMA")
                .Prompt("SPI5 DMA")
                .Default(false)
                .Help("Use DMA to improve SPI5 transfer performance.\nShould enable GD32F4 DMA1.");
        }

        if (Gd32f4Spi5Dma.Value)
        {
            Gd32f4Spi5DmaBuffer = this.Config<int>("GD32F4_SPI5_DMA_BUFFER")
                .Prompt("SPI5 DMA buffer size")
                .Default(0)
                .Help("DMA buffer for SPI5 RX and TX DMA, recommended buffer size is a multiple of 4.");
        }
    }
}

internal sealed class Gd32f4I2sConfigurationMenu : Menu
{

    internal Gd32f4I2sConfigurationMenu() : base("I2S Configuration")
    {
    }
}

internal sealed class Gd32f4EthernetMacConfigurationMenu : Menu
{
    public enum MiiClockConfiguration { Ckout0, Ckout1, Extclk }
    public enum RmiiClockConfiguration { Ckout0, Ckout1, Extclk }
    public Config<int> Gd32f4PhyAddr { get; private set; } = null!;
    public Config<bool> Gd32f4PhyInit { get; private set; } = null!;
    public Config<bool> Gd32f4Mii { get; private set; } = null!;
    public Choice<MiiClockConfiguration> SelectedMiiClockConfiguration { get; private set; } = null!;
    public Config<bool> Gd32f4AutoNegotiation { get; private set; } = null!;
    public Config<bool> Gd32f4EnetModeFullduplex { get; private set; } = null!;
    public Config<bool> Gd32f4EnetSpeedmode100m { get; private set; } = null!;
    public Config<int> Gd32f4PhySr { get; private set; } = null!;
    public Config<bool> Gd32f4PhySrAltconfig { get; private set; } = null!;
    public Config<Hex> Gd32f4PhySrSpeed { get; private set; } = null!;
    public Config<Hex> Gd32f4PhySr100m { get; private set; } = null!;
    public Config<Hex> Gd32f4PhySrMode { get; private set; } = null!;
    public Config<Hex> Gd32f4PhySrFullduplex { get; private set; } = null!;
    public Config<Hex> Gd32f4PhySrAltmode { get; private set; } = null!;
    public Config<Hex> Gd32f4PhySr10hd { get; private set; } = null!;
    public Config<Hex> Gd32f4PhySr100hd { get; private set; } = null!;
    public Config<Hex> Gd32f4PhySr10fd { get; private set; } = null!;
    public Config<Hex> Gd32f4PhySr100fd { get; private set; } = null!;
    public Config<bool> Gd32f4EnetPtp { get; private set; } = null!;
    public Config<bool> Gd32f4Rmii { get; private set; } = null!;
    public Choice<RmiiClockConfiguration> SelectedRmiiClockConfiguration { get; private set; } = null!;
    public Config<bool> Gd32f4EnetMacRegdebug { get; private set; } = null!;

    internal Gd32f4EthernetMacConfigurationMenu() : base("Ethernet MAC configuration")
    {
        Gd32f4PhyAddr = this.Config<int>("GD32F4_PHY_ADDR")
            .Prompt("PHY address")
            .Default(1)
            .Help("The 5-bit address of the PHY on the board.  Default: 1");

        Gd32f4PhyInit = this.Config<bool>("GD32F4_PHY_INIT")
            .Prompt("Board-specific PHY Initialization")
            .Default(false)
            .Help("Before the PHY can be used, Some boards require specialized initialization of it.\nThis may include such things as configuring GPIOs, clock, resetting the PHY, etc.\nIf GD32F4_PHY_INIT is defined in the configuration then the board specific logic must\nprovide the function of phyinitialize();  Before first uses the PHY, the GD32F4 Ethernet\ndriver will call this function one time .");

        Gd32f4Mii = this.Config<bool>("GD32F4_MII")
            .Prompt("Use the media-independent interface (MII) interface")
            .Default(false)
            .Help("Select Ethernet MII interface. The application can only select one of\nthe MII or RMII mode.");

        if (Gd32f4Mii.Value)
        {
            SelectedMiiClockConfiguration = this.Choice<MiiClockConfiguration>(choice =>
            {
                choice.Prompt("MII clock configuration");
                choice.Default(MiiClockConfiguration.Ckout0);

                choice.Option(MiiClockConfiguration.Ckout0, "GD32F4_MII_CKOUT0", "Use CKOUT0 as MII clock")
                    .Help("Use CKOUT0 to clock the MII interface.");

                choice.Option(MiiClockConfiguration.Ckout1, "GD32F4_MII_CKOUT1", "Use CKOUT1 as MII clock")
                    .Help("Use CKOUT1 to clock the MII interface.");

                choice.Option(MiiClockConfiguration.Extclk, "GD32F4_MII_EXTCLK", "External MII clock")
                    .Help("MII clock is provided by external clock. And not use CKOUT for\nMII clock.");
            });
        }

        Gd32f4AutoNegotiation = this.Config<bool>("GD32F4_AUTO_NEGOTIATION")
            .Prompt("Use autonegotiation")
            .Default(true)
            .Help("Use PHY's autonegotiation mode, and according to the negotiation result\nto determine the speed and mode.");

        if (!Gd32f4AutoNegotiation.Value)
        {
            Gd32f4EnetModeFullduplex = this.Config<bool>("GD32F4_ENET_MODE_FULLDUPLEX")
                .Prompt("Full duplex mode")
                .Default(true)
                .Help("If GD32F4_AUTO_NEGOTIATION is not defined, then the ENET full duplex mode\nshould be configured.");
        }

        if (!Gd32f4AutoNegotiation.Value)
        {
            Gd32f4EnetSpeedmode100m = this.Config<bool>("GD32F4_ENET_SPEEDMODE_100M")
                .Prompt("100 Mbps")
                .Default(true)
                .Help("If GD32F4_AUTO_NEGOTIATION is not defined, then the ENET 100 Mbps mode\nshould be configured.");
        }

        if (Gd32f4AutoNegotiation.Value)
        {
            Gd32f4PhySr = this.Config<int>("GD32F4_PHY_SR")
                .Prompt("PHY Status Register Address (decimal)")
                .Help("This must be provided if GD32F4_AUTO_NEGOTIATION is defined. Because of the\nPHY status register address may different from PHY to PHY, the user should set\nthe address of the PHY status register according to the PHY on board.");
        }

        if (Gd32f4AutoNegotiation.Value)
        {
            Gd32f4PhySrAltconfig = this.Config<bool>("GD32F4_PHY_SR_ALTCONFIG")
                .Prompt("PHY Status Alternate Bit Layout")
                .Default(false)
                .Help("Different PHYs present speed and mode information in different ways.  Some\nwill present separate information for speed and mode (this is the default).\nThose PHYs, for example, may provide a 10/100 Mbps indication and a separate\nfull/half duplex indication. This options selects an alternative representation\nwhere speed and mode information are combined.  This might mean, for example,\nseparate bits for 10HD, 100HD, 10FD and 100FD.");
        }

        if (Gd32f4AutoNegotiation.Value && !Gd32f4PhySrAltconfig.Value)
        {
            Gd32f4PhySrSpeed = this.Config<Hex>("GD32F4_PHY_SR_SPEED")
                .Prompt("PHY Speed Mask")
                .Help("This must be provided if GD32F4_AUTO_NEGOTIATION is defined. This provides bit mask\nfor isolating the 10 or 100MBps speed indication.");
        }

        if (Gd32f4AutoNegotiation.Value && !Gd32f4PhySrAltconfig.Value)
        {
            Gd32f4PhySr100m = this.Config<Hex>("GD32F4_PHY_SR_100M")
                .Prompt("PHY 100Mbps Speed Value")
                .Help("This must be provided if GD32F4_AUTO_NEGOTIATION is defined. This provides the value\nof the speed bit(s) indicating 100MBps speed.");
        }

        if (Gd32f4AutoNegotiation.Value && !Gd32f4PhySrAltconfig.Value)
        {
            Gd32f4PhySrMode = this.Config<Hex>("GD32F4_PHY_SR_MODE")
                .Prompt("PHY Mode Mask")
                .Help("This must be provided if GD32F4_AUTO_NEGOTIATION is defined. This provide bit mask\nfor isolating the full or half duplex mode bits.");
        }

        if (Gd32f4AutoNegotiation.Value && !Gd32f4PhySrAltconfig.Value)
        {
            Gd32f4PhySrFullduplex = this.Config<Hex>("GD32F4_PHY_SR_FULLDUPLEX")
                .Prompt("PHY Full Duplex Mode Value")
                .Help("This must be provided if GD32F4_AUTO_NEGOTIATION is defined. This provides the\nvalue of the mode bits indicating full duplex mode.");
        }

        if (Gd32f4AutoNegotiation.Value && Gd32f4PhySrAltconfig.Value)
        {
            Gd32f4PhySrAltmode = this.Config<Hex>("GD32F4_PHY_SR_ALTMODE")
                .Prompt("PHY Mode Mask")
                .Help("This must be provided if GD32F4_AUTO_NEGOTIATION is defined. This provide bit mask\nfor isolating the speed and full/half duplex mode bits.");
        }

        if (Gd32f4AutoNegotiation.Value && Gd32f4PhySrAltconfig.Value)
        {
            Gd32f4PhySr10hd = this.Config<Hex>("GD32F4_PHY_SR_10HD")
                .Prompt("10MBase-T Half Duplex Value")
                .Help("This must be provided if GD32F4_AUTO_NEGOTIATION is defined. This is the value\nunder the bit mask that represents the 10Mbps, half duplex setting.");
        }

        if (Gd32f4AutoNegotiation.Value && Gd32f4PhySrAltconfig.Value)
        {
            Gd32f4PhySr100hd = this.Config<Hex>("GD32F4_PHY_SR_100HD")
                .Prompt("100Base-T Half Duplex Value")
                .Help("This must be provided if GD32F4_AUTO_NEGOTIATION is defined. This is the value\nunder the bit mask that represents the 100Mbps, half duplex setting.");
        }

        if (Gd32f4AutoNegotiation.Value && Gd32f4PhySrAltconfig.Value)
        {
            Gd32f4PhySr10fd = this.Config<Hex>("GD32F4_PHY_SR_10FD")
                .Prompt("10Base-T Full Duplex Value")
                .Help("This must be provided if GD32F4_AUTO_NEGOTIATION is defined. This is the value\nunder the bit mask that represents the 10Mbps, full duplex setting.");
        }

        if (Gd32f4AutoNegotiation.Value && Gd32f4PhySrAltconfig.Value)
        {
            Gd32f4PhySr100fd = this.Config<Hex>("GD32F4_PHY_SR_100FD")
                .Prompt("100Base-T Full Duplex Value")
                .Help("This must be provided if GD32F4_AUTO_NEGOTIATION is defined. This is the value\nunder the bit mask that represents the 100Mbps, full duplex setting.");
        }

        Gd32f4EnetPtp = this.Config<bool>("GD32F4_ENET_PTP")
            .Prompt("Precision Time Protocol (PTP)")
            .Default(false)
            .Help("Precision Time Protocol (PTP). Not supported but some hooks are indicated\nwith this condition.");

        Gd32f4Rmii = this.Config<bool>("GD32F4_RMII")
            .Prompt("Use the reduced media-independent interface (RMII) interface")
            .Default(() => !Gd32f4Mii.Value)
            .Help("Select Ethernet MII interface. The application can only select one of\nthe MII or RMII mode.");

        if (Gd32f4Rmii.Value)
        {
            SelectedRmiiClockConfiguration = this.Choice<RmiiClockConfiguration>(choice =>
            {
                choice.Prompt("RMII clock configuration");
                choice.Default(RmiiClockConfiguration.Ckout0);

                choice.Option(RmiiClockConfiguration.Ckout0, "GD32F4_RMII_CKOUT0", "Use CKOUT0 as RMII clock")
                    .Help("Use CKOUT0 to clock the RMII interface.");

                choice.Option(RmiiClockConfiguration.Ckout1, "GD32F4_RMII_CKOUT1", "Use CKOUT1 as RMII clock")
                    .Help("Use CKOUT1 to clock the RMII interface.");

                choice.Option(RmiiClockConfiguration.Extclk, "GD32F4_RMII_EXTCLK", "External RMII clock")
                    .Help("Clocking is provided by external clock. And not use CKOUT for\nRMII clock.");
            });
        }

        if (Symbols.DebugNetInfo.Value)
        {
            Gd32f4EnetMacRegdebug = this.Config<bool>("GD32F4_ENET_MAC_REGDEBUG")
                .Prompt("Register Level Debug")
                .Default(false)
                .Help("Enable very low-level register access debug. Depends on CONFIG_DEBUG_FEATURES.");
        }
    }
}

internal sealed class Gd32f4UsbFsHostConfigurationMenu : Menu
{

    internal Gd32f4UsbFsHostConfigurationMenu() : base("USB FS Host Configuration")
    {
    }
}

internal sealed class Gd32f4UsbHsHostConfigurationMenu : Menu
{

    internal Gd32f4UsbHsHostConfigurationMenu() : base("USB HS Host Configuration")
    {
    }
}

internal sealed class Gd32f4UsbHostDebugConfigurationMenu : Menu
{

    internal Gd32f4UsbHostDebugConfigurationMenu() : base("USB Host Debug Configuration")
    {
    }
}

internal sealed class Gd32f4CanDriverConfigurationMenu : Menu
{

    internal Gd32f4CanDriverConfigurationMenu() : base("CAN driver configuration")
    {
    }
}

internal sealed class Gd32f4TliConfigurationMenu : Menu
{

    internal Gd32f4TliConfigurationMenu() : base("TLI Configuration")
    {
    }
}

internal sealed class Gd32f4QEncoderDriverMenu : Menu
{

    internal Gd32f4QEncoderDriverMenu() : base("GD32F4 QEncoder Driver")
    {
    }
}

internal sealed class Gd32f4TimerOutputsConfigurationMenu : Menu
{
    public Config<int> Gd32f4Timer0Ch0p { get; private set; } = null!;
    public Config<int> Gd32f4Timer0Ch0idle { get; private set; } = null!;
    public Config<int> Gd32f4Timer0Ch0np { get; private set; } = null!;
    public Config<int> Gd32f4Timer0Ch0nidle { get; private set; } = null!;

    internal Gd32f4TimerOutputsConfigurationMenu() : base("GD32F4 TIMER Outputs Configuration")
    {
        if (Symbols.Gd32f4Timer0Ch0o.Value)
        {
            Gd32f4Timer0Ch0p = this.Config<int>("GD32F4_TIMER0_CH0P")
                .Prompt("TIMER0 Channel 0 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIMER0 Channel 0 output polarity");
        }

        if (Symbols.Gd32f4Timer0Ch0o.Value)
        {
            Gd32f4Timer0Ch0idle = this.Config<int>("GD32F4_TIMER0_CH0IDLE")
                .Prompt("TIMER0 Idle State of Channel 0 Output")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIMER0 channel 0 output idle state");
        }

        if (Symbols.Gd32f4Timer0Ch0on.Value)
        {
            Gd32f4Timer0Ch0np = this.Config<int>("GD32F4_TIMER0_CH0NP")
                .Prompt("TIMER0 Channel 0 Complementary Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIMER0 Channel 0 Complementary Output polarity");
        }

        if (Symbols.Gd32f4Timer0Ch0on.Value)
        {
            Gd32f4Timer0Ch0nidle = this.Config<int>("GD32F4_TIMER0_CH0NIDLE")
                .Prompt("TIMER0 Idle State of Channel 0 Complementary Output")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIMER0 channel 0 complementary output idle state");
        }
    }
}

internal sealed class Gd32f4SerialDriverConfigurationMenu : Menu
{
    public Config<int> Gd32f4SerialRxdmaBufferSize { get; private set; } = null!;
    public Config<bool> Gd32f4SerialDisableReordering { get; private set; } = null!;
    public Config<bool> Gd32f4FlowcontrolBroken { get; private set; } = null!;
    public Config<bool> Gd32f4UsartBreaks { get; private set; } = null!;
    public Config<bool> Gd32f4SerialbrkBsdcompat { get; private set; } = null!;
    public Config<bool> Gd32f4UsartSinglewire { get; private set; } = null!;
    public Config<bool> Gd32f4UsartInvert { get; private set; } = null!;

    internal Gd32f4SerialDriverConfigurationMenu() : base("Serial Driver Configuration")
    {
        if (Symbols.Gd32f4UsartRxdma.Value)
        {
            Gd32f4SerialRxdmaBufferSize = this.Config<int>("GD32F4_SERIAL_RXDMA_BUFFER_SIZE")
                .Prompt("Rx DMA buffer size")
                .Default(32)
                .Range(static () => RuleValue.From("32"), static () => RuleValue.From("4096"))
                .Help("The RX DMA buffer size when using RX DMA receive data.\nRecommended size value given here is multiple of 4 bytes.");
        }

        Gd32f4SerialDisableReordering = this.Config<bool>("GD32F4_SERIAL_DISABLE_REORDERING")
            .Prompt("Disable reordering of ttySx devices.")
            .Default(false)
            .Help("NuttX per default reorders the serial ports (/dev/ttySx) so that the\nconsole is always on /dev/ttyS0. If more than one UART is in use this\ncan, however, have the side-effect that all port mappings\n(hardware USART0 -> /dev/ttyS0) change if the console is moved to another\nUSART. This is in particular relevant if a project uses the USB console\nin some boards and a serial console in other boards, but does not\nwant the side effect of having all serial port names change when just\nthe console is moved from serial to USB.");

        Gd32f4FlowcontrolBroken = this.Config<bool>("GD32F4_FLOWCONTROL_BROKEN")
            .Prompt("Use Software UART RTS flow control")
            .Default(false)
            .Help("Enable USART RTS flow control using Software. When implement USART RTS by\nhardware, the nRTS pin should be configured.");

        Gd32f4UsartBreaks = this.Config<bool>("GD32F4_USART_BREAKS")
            .Prompt("Add TIOxSBRK to support sending Breaks")
            .Default(false)
            .Help("Add TIOCxBRK routines to send a line break per the GD32F4 manual, the\nbreak will be a pulse based on the value M. This is not a BSD compatible\nbreak.");

        if (Gd32f4UsartBreaks.Value)
        {
            Gd32f4SerialbrkBsdcompat = this.Config<bool>("GD32F4_SERIALBRK_BSDCOMPAT")
                .Prompt("Use GPIO To send Break")
                .Default(false)
                .Help("Enable using GPIO on the TX pin to send a BSD compatible break:\nTIOCSBRK will start the break and TIOCCBRK will end the break.\nThe current GD32F4 USARTS have no way to leave the break on\n(TX=LOW) because software starts the break and then the hardware\nautomatically clears the break. This makes it difficult to send\na long break.");
        }

        if (Symbols.Gd32f4Usart.Value)
        {
            Gd32f4UsartSinglewire = this.Config<bool>("GD32F4_USART_SINGLEWIRE")
                .Prompt("Single Wire Support")
                .Default(false)
                .Help("Enable USART half-duplex mode.  The option enables support for the\nTIOCSSINGLEWIRE ioctl in the GD32F4 serial driver.");
        }

        if (Symbols.Gd32f4Usart0.Value || Symbols.Gd32f4Usart1.Value || Symbols.Gd32f4Usart1.Value || Symbols.Gd32f4Usart5.Value)
        {
            Gd32f4UsartInvert = this.Config<bool>("GD32F4_USART_INVERT")
                .Prompt("Signal inversion support for RX/TX pin")
                .Default(false)
                .Help("Enable signal inversion support for USART RX/TX pin . The option enables\nsupport for the TIOCSINVERT ioctl in the gd32f4 serial driver.\nRX/TX inversion only support for USART0, 1, 2, 5");
        }
    }
}
