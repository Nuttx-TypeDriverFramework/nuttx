using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32Menu : Menu
{
    public Stm32ConfigurationOptionsMenu ConfigurationOptions { get; private set; } = null!;

    internal Stm32Menu()
    {
        if (Symbols.ArchChipStm32.Value)
        {
            ConfigurationOptions = this.Add(new Stm32ConfigurationOptionsMenu());
        }
    }
}

internal sealed class Stm32ConfigurationOptionsMenu : Menu
{
    public Config<bool> Stm32CommonLegacy { get; private set; } = null!;
    public Config<bool> Stm32CommonF0L0G0C0 { get; private set; } = null!;
    public Config<bool> Stm32CommonF7H7 { get; private set; } = null!;
    public Config<bool> Stm32CommonH7H5 { get; private set; } = null!;
    public Config<bool> Stm32CommonF7H7H5 { get; private set; } = null!;
    public Config<bool> Stm32CommonL4L5U5 { get; private set; } = null!;
    public Config<bool> Stm32CommonL5U5 { get; private set; } = null!;
    public Config<bool> Stm32CommonL4H5L5U5 { get; private set; } = null!;
    public Config<bool> Stm32CommonFullFeatured { get; private set; } = null!;
    public Config<bool> Stm32CommonSram2Options { get; private set; } = null!;
    public Stm32AdcConfigurationMenu AdcConfiguration { get; private set; } = null!;
    public Stm32SdadcConfigurationMenu SdadcConfiguration { get; private set; } = null!;
    public Stm32CacheConfigurationMenu CacheConfiguration { get; private set; } = null!;
    public Stm32CanConfigurationMenu CanConfiguration { get; private set; } = null!;
    public Stm32FdcanConfigurationMenu FdcanConfiguration { get; private set; } = null!;
    public Stm32DacConfigurationMenu DacConfiguration { get; private set; } = null!;
    public Stm32DfsdmConfigurationMenu DfsdmConfiguration { get; private set; } = null!;
    public Stm32DmaConfigurationMenu DmaConfiguration { get; private set; } = null!;
    public Stm32EthernetConfigurationMenu EthernetConfiguration { get; private set; } = null!;
    public Stm32FlashConfigurationMenu FlashConfiguration { get; private set; } = null!;
    public Stm32FocConfigurationMenu FocConfiguration { get; private set; } = null!;
    public Stm32GpioConfigurationMenu GpioConfiguration { get; private set; } = null!;
    public Stm32I2cConfigurationMenu I2cConfiguration { get; private set; } = null!;
    public Stm32IpccConfigurationMenu IpccConfiguration { get; private set; } = null!;
    public Stm32BleConfigurationMenu BleConfiguration { get; private set; } = null!;
    public Stm32LtdcConfigurationMenu LtdcConfiguration { get; private set; } = null!;
    public Stm32MemoryConfigurationMenu MemoryConfiguration { get; private set; } = null!;
    public Stm32QspiOctospiConfigurationMenu QspiOctospiConfiguration { get; private set; } = null!;
    public Stm32RtcConfigurationMenu RtcConfiguration { get; private set; } = null!;
    public Stm32SaiConfigurationMenu SaiConfiguration { get; private set; } = null!;
    public Stm32SdioSdmmcConfigurationMenu SdioSdmmcConfiguration { get; private set; } = null!;
    public Stm32CompConfigurationMenu CompConfiguration { get; private set; } = null!;
    public Stm32DtsConfigurationMenu DtsConfiguration { get; private set; } = null!;
    public Stm32USArtConfigurationMenu USArtConfiguration { get; private set; } = null!;
    public Stm32SpiI2sConfigurationMenu SpiI2sConfiguration { get; private set; } = null!;
    public Stm32SystemConfigurationMenu SystemConfiguration { get; private set; } = null!;
    public Stm32TimerConfigurationMenu TimerConfiguration { get; private set; } = null!;
    public Stm32HrtimConfigurationMenu HrtimConfiguration { get; private set; } = null!;
    public Stm32UsbConfigurationMenu UsbConfiguration { get; private set; } = null!;

    internal Stm32ConfigurationOptionsMenu() : base("STM32 Configuration Options")
    {
        Stm32CommonLegacy = this.Config<bool>("STM32_COMMON_LEGACY")
            .Default(true, when: static () => Symbols.ArchChipStm32f1.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32f2.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32f3.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32f4.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32g4.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32l1.Value);

        Stm32CommonF0L0G0C0 = this.Config<bool>("STM32_COMMON_F0_L0_G0_C0")
            .Default(true, when: static () => Symbols.ArchChipStm32f0.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32l0.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32g0.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32c0.Value);

        Stm32CommonF7H7 = this.Config<bool>("STM32_COMMON_F7_H7")
            .Default(true, when: static () => Symbols.ArchChipStm32f7.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32h7.Raw);

        Stm32CommonH7H5 = this.Config<bool>("STM32_COMMON_H7_H5")
            .Default(true, when: static () => Symbols.ArchChipStm32h7.Raw)
            .Default(true, when: static () => Symbols.ArchChipStm32h5.Value);

        Stm32CommonF7H7H5 = this.Config<bool>("STM32_COMMON_F7_H7_H5")
            .Default(true, when: () => Stm32CommonF7H7.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32h5.Value);

        Stm32CommonL4L5U5 = this.Config<bool>("STM32_COMMON_L4_L5_U5")
            .Default(true, when: static () => Symbols.ArchChipStm32l4.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32l5.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32u5.Value);

        Stm32CommonL5U5 = this.Config<bool>("STM32_COMMON_L5_U5")
            .Default(true, when: static () => Symbols.ArchChipStm32l5.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32u5.Value);

        Stm32CommonL4H5L5U5 = this.Config<bool>("STM32_COMMON_L4_H5_L5_U5")
            .Default(true, when: () => Stm32CommonL4L5U5.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32h5.Value);

        Stm32CommonFullFeatured = this.Config<bool>("STM32_COMMON_FULL_FEATURED")
            .Default(true, when: () => Stm32CommonLegacy.Value)
            .Default(true, when: () => Stm32CommonF0L0G0C0.Value)
            .Default(true, when: () => Stm32CommonF7H7H5.Value)
            .Default(true, when: () => Stm32CommonL4L5U5.Value);

        Stm32CommonSram2Options = this.Config<bool>("STM32_COMMON_SRAM2_OPTIONS")
            .Default(true, when: static () => Symbols.ArchChipStm32l4.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32h5.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32l5.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32u5.Value && Symbols.Stm32Sram2.Value);

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32HaveMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32PeriphMenu>();

        if (Symbols.Stm32Adc.Value)
        {
            AdcConfiguration = this.Add(new Stm32AdcConfigurationMenu());
        }

        if (Symbols.Stm32Sdadc.Value)
        {
            SdadcConfiguration = this.Add(new Stm32SdadcConfigurationMenu());
        }

        CacheConfiguration = this.Add(new Stm32CacheConfigurationMenu());

        if (Symbols.Stm32Can.Value)
        {
            CanConfiguration = this.Add(new Stm32CanConfigurationMenu());
        }

        if (Symbols.Stm32Fdcan.Value)
        {
            FdcanConfiguration = this.Add(new Stm32FdcanConfigurationMenu());
        }

        if (Symbols.Stm32Dac.Value)
        {
            DacConfiguration = this.Add(new Stm32DacConfigurationMenu());
        }

        if (Symbols.Stm32Dfsdm1.Value || Symbols.Stm32Mdf1.Value || Symbols.Stm32Adf1.Value)
        {
            DfsdmConfiguration = this.Add(new Stm32DfsdmConfigurationMenu());
        }

        if (Symbols.Stm32Dma.Value || Symbols.Stm32Dma2d.Value)
        {
            DmaConfiguration = this.Add(new Stm32DmaConfigurationMenu());
        }

        if (Symbols.Stm32Ethmac.Value)
        {
            EthernetConfiguration = this.Add(new Stm32EthernetConfigurationMenu());
        }

        FlashConfiguration = this.Add(new Stm32FlashConfigurationMenu());

        if (Symbols.Stm32HaveCommonFoc.Value)
        {
            FocConfiguration = this.Add(new Stm32FocConfigurationMenu());
        }

        GpioConfiguration = this.Add(new Stm32GpioConfigurationMenu());

        if (Symbols.Stm32I2c.Value)
        {
            I2cConfiguration = this.Add(new Stm32I2cConfigurationMenu());
        }

        if (Symbols.Stm32Ipcc.Value || Symbols.Stm32HaveHsem.Value)
        {
            IpccConfiguration = this.Add(new Stm32IpccConfigurationMenu());
        }

        if (Symbols.Stm32Ble.Value || Symbols.Stm32Mbox.Value)
        {
            BleConfiguration = this.Add(new Stm32BleConfigurationMenu());
        }

        if (Symbols.Stm32Ltdc.Value)
        {
            LtdcConfiguration = this.Add(new Stm32LtdcConfigurationMenu());
        }

        MemoryConfiguration = this.Add(new Stm32MemoryConfigurationMenu());

        if (Symbols.Stm32Qspi.Value || Symbols.Stm32Qspi1.Value || Symbols.Stm32Octospi1.Value || Symbols.Stm32Octospi2.Value)
        {
            QspiOctospiConfiguration = this.Add(new Stm32QspiOctospiConfigurationMenu());
        }

        if (Symbols.Stm32Rtc.Value)
        {
            RtcConfiguration = this.Add(new Stm32RtcConfigurationMenu());
        }

        SaiConfiguration = this.Add(new Stm32SaiConfigurationMenu());

        if (Symbols.Stm32Sdio.Value || Symbols.Stm32Sdmmc.Value)
        {
            SdioSdmmcConfiguration = this.Add(new Stm32SdioSdmmcConfigurationMenu());
        }

        if (Symbols.Stm32Comp.Value)
        {
            CompConfiguration = this.Add(new Stm32CompConfigurationMenu());
        }

        if (Symbols.Stm32Dts.Value)
        {
            DtsConfiguration = this.Add(new Stm32DtsConfigurationMenu());
        }

        if (Symbols.Stm32Usart.Value)
        {
            USArtConfiguration = this.Add(new Stm32USArtConfigurationMenu());
        }

        if (Symbols.Stm32Spi.Value || Symbols.Stm32I2s.Value)
        {
            SpiI2sConfiguration = this.Add(new Stm32SpiI2sConfigurationMenu());
        }

        SystemConfiguration = this.Add(new Stm32SystemConfigurationMenu());

        if (Symbols.Stm32Tim.Value || Symbols.Stm32Lptim.Value)
        {
            TimerConfiguration = this.Add(new Stm32TimerConfigurationMenu());
        }

        if (Symbols.Stm32Hrtim.Value)
        {
            HrtimConfiguration = this.Add(new Stm32HrtimConfigurationMenu());
        }

        if (Symbols.Stm32Usb.Value || Symbols.Stm32Usbfs.Value || Symbols.Stm32Otgfs.Value || Symbols.Stm32Otghs.Value || Symbols.Stm32Otgfshs.Value)
        {
            UsbConfiguration = this.Add(new Stm32UsbConfigurationMenu());
        }
    }
}

internal sealed class Stm32AdcConfigurationMenu : Menu
{

    internal Stm32AdcConfigurationMenu() : base("ADC Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32AdcMenu>();
    }
}

internal sealed class Stm32SdadcConfigurationMenu : Menu
{

    internal Stm32SdadcConfigurationMenu() : base("SDADC Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32SdadcMenu>();
    }
}

internal sealed class Stm32CacheConfigurationMenu : Menu
{

    internal Stm32CacheConfigurationMenu() : base("Cache Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32CacheMenu>();
    }
}

internal sealed class Stm32CanConfigurationMenu : Menu
{

    internal Stm32CanConfigurationMenu() : base("CAN Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32CanMenu>();
    }
}

internal sealed class Stm32FdcanConfigurationMenu : Menu
{

    internal Stm32FdcanConfigurationMenu() : base("FDCAN Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32FdcanMenu>();
    }
}

internal sealed class Stm32DacConfigurationMenu : Menu
{

    internal Stm32DacConfigurationMenu() : base("DAC Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32DacMenu>();
    }
}

internal sealed class Stm32DfsdmConfigurationMenu : Menu
{

    internal Stm32DfsdmConfigurationMenu() : base("DFSDM Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32DfsdmMenu>();
    }
}

internal sealed class Stm32DmaConfigurationMenu : Menu
{

    internal Stm32DmaConfigurationMenu() : base("DMA Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32DmaMenu>();
    }
}

internal sealed class Stm32EthernetConfigurationMenu : Menu
{

    internal Stm32EthernetConfigurationMenu() : base("Ethernet Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32EthMenu>();
    }
}

internal sealed class Stm32FlashConfigurationMenu : Menu
{

    internal Stm32FlashConfigurationMenu() : base("Flash Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32FlashMenu>();
    }
}

internal sealed class Stm32FocConfigurationMenu : Menu
{

    internal Stm32FocConfigurationMenu() : base("FOC Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32FocMenu>();
    }
}

internal sealed class Stm32GpioConfigurationMenu : Menu
{

    internal Stm32GpioConfigurationMenu() : base("GPIO Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32GpioMenu>();
    }
}

internal sealed class Stm32I2cConfigurationMenu : Menu
{

    internal Stm32I2cConfigurationMenu() : base("I2C Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32I2cMenu>();
    }
}

internal sealed class Stm32IpccConfigurationMenu : Menu
{

    internal Stm32IpccConfigurationMenu() : base("IPCC Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32IpccMenu>();
    }
}

internal sealed class Stm32BleConfigurationMenu : Menu
{

    internal Stm32BleConfigurationMenu() : base("BLE Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32BleMenu>();
    }
}

internal sealed class Stm32LtdcConfigurationMenu : Menu
{

    internal Stm32LtdcConfigurationMenu() : base("LTDC Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32LtdcMenu>();
    }
}

internal sealed class Stm32MemoryConfigurationMenu : Menu
{

    internal Stm32MemoryConfigurationMenu() : base("Memory Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32MemoryMenu>();
    }
}

internal sealed class Stm32QspiOctospiConfigurationMenu : Menu
{

    internal Stm32QspiOctospiConfigurationMenu() : base("QSPI/OCTOSPI Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32QspiMenu>();
    }
}

internal sealed class Stm32RtcConfigurationMenu : Menu
{

    internal Stm32RtcConfigurationMenu() : base("RTC Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32RtcMenu>();
    }
}

internal sealed class Stm32SaiConfigurationMenu : Menu
{

    internal Stm32SaiConfigurationMenu() : base("SAI Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32SaiMenu>();
    }
}

internal sealed class Stm32SdioSdmmcConfigurationMenu : Menu
{

    internal Stm32SdioSdmmcConfigurationMenu() : base("SDIO/SDMMC Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32SdioMenu>();
    }
}

internal sealed class Stm32CompConfigurationMenu : Menu
{

    internal Stm32CompConfigurationMenu() : base("COMP Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32CompMenu>();
    }
}

internal sealed class Stm32DtsConfigurationMenu : Menu
{

    internal Stm32DtsConfigurationMenu() : base("DTS Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32DtsMenu>();
    }
}

internal sealed class Stm32USArtConfigurationMenu : Menu
{

    internal Stm32USArtConfigurationMenu() : base("U[S]ART Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32UartMenu>();
    }
}

internal sealed class Stm32SpiI2sConfigurationMenu : Menu
{

    internal Stm32SpiI2sConfigurationMenu() : base("SPI/I2S Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32SpiMenu>();
    }
}

internal sealed class Stm32SystemConfigurationMenu : Menu
{

    internal Stm32SystemConfigurationMenu() : base("System Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32SystemMenu>();
    }
}

internal sealed class Stm32TimerConfigurationMenu : Menu
{

    internal Stm32TimerConfigurationMenu() : base("Timer Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32TimMenu>();
    }
}

internal sealed class Stm32HrtimConfigurationMenu : Menu
{

    internal Stm32HrtimConfigurationMenu() : base("HRTIM Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32HrtimMenu>();
    }
}

internal sealed class Stm32UsbConfigurationMenu : Menu
{

    internal Stm32UsbConfigurationMenu() : base("USB Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32UsbMenu>();
    }
}
