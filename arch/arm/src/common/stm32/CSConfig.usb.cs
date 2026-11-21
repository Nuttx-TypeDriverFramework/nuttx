using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32UsbMenu : Menu
{
    public Stm32UsbUsbFullSpeedHostConfigurationMenu UsbFullSpeedHostConfiguration { get; private set; } = null!;
    public Config<bool> Stm32OtgSofoutput { get; private set; } = null!;
    public Config<bool> Stm32OtgUsbregen { get; private set; } = null!;
    public Config<bool> Stm32UsbhostRegdebug { get; private set; } = null!;
    public Config<bool> Stm32UsbhostPktdump { get; private set; } = null!;
    public Config<bool> Stm32UsbfsRegdebug { get; private set; } = null!;
    public Config<bool> OtgIdGpioDisable { get; private set; } = null!;
    public Stm32UsbStm32OtgHsConfigurationMenu Stm32OtgHsConfiguration { get; private set; } = null!;
    public Stm32UsbOtgHsConfigurationMenu OtgHsConfiguration { get; private set; } = null!;
    public Stm32UsbOtgConfigurationMenu OtgConfiguration { get; private set; } = null!;
    public Stm32UsbUsbFsHostConfigurationMenu UsbFsHostConfiguration { get; private set; } = null!;
    public Stm32UsbUsbHsHostConfigurationMenu UsbHsHostConfiguration { get; private set; } = null!;
    public Config<bool> Stm32UsbdevRegdebug { get; private set; } = null!;
    public Config<bool> Stm32UsbItrmp { get; private set; } = null!;

    internal Stm32UsbMenu()
    {
        if (Symbols.Stm32HaveUsbdrdHost.Value && Symbols.Stm32UsbfsHost.Value)
        {
            UsbFullSpeedHostConfiguration = this.Add(new Stm32UsbUsbFullSpeedHostConfigurationMenu());
        }

        if (Symbols.Stm32HaveOtgH7.Value)
        {
            Stm32OtgSofoutput = this.Config<bool>("STM32_OTG_SOFOUTPUT")
                .Prompt("OTG SOF output")
                .Default(false);
        }

        if (Symbols.Stm32HaveOtgH7.Value)
        {
            Stm32OtgUsbregen = this.Config<bool>("STM32_OTG_USBREGEN")
                .Prompt("Enable USB voltage regulator")
                .Default(false);
        }

        if (Symbols.Stm32CommonLegacy.Value && Symbols.Stm32Usbhost.Value && Symbols.Stm32Usbhost.Value && Symbols.DebugUsbInfo.Value || Symbols.Stm32CommonF7H7.Value && Symbols.Usbhost.Value)
        {
            Stm32UsbhostRegdebug = this.Config<bool>("STM32_USBHOST_REGDEBUG")
                .Prompt("Register-Level Debug")
                .Help("Enable very low-level register access debug.");
        }

        if (Symbols.Stm32CommonLegacy.Value && Symbols.Stm32Usbhost.Value && Symbols.Stm32Usbhost.Value && Symbols.DebugUsbInfo.Value || Symbols.Stm32CommonF7H7.Value && Symbols.Usbhost.Value)
        {
            Stm32UsbhostPktdump = this.Config<bool>("STM32_USBHOST_PKTDUMP")
                .Prompt("Packet Dump Debug")
                .Help("Dump all incoming and outgoing USB packets.");
        }

        if ((Symbols.Stm32CommonLegacy.Value || Symbols.ArchChipStm32h5.Value) && Symbols.Stm32Usbfs.Value && Symbols.Stm32Usbfs.Value && Symbols.DebugUsbInfo.Value)
        {
            Stm32UsbfsRegdebug = this.Config<bool>("STM32_USBFS_REGDEBUG")
                .Prompt("Register-Level Debug")
                .Help("Enable very low-level register access debug.");
        }

        if ((RuleValue)((Symbols.Stm32CommonLegacy.Value || Symbols.ArchChipStm32f7.Value) && Symbols.Stm32Otgfs.Value) | Symbols.ArchChipStm32h7.Raw & (RuleValue)(Symbols.Stm32Otgfs.Value || Symbols.Stm32Otghs.Value))
        {
            OtgIdGpioDisable = this.Config<bool>("OTG_ID_GPIO_DISABLE")
                .Prompt("Disable the use of GPIO_OTG_ID pin.")
                .Help("Disables/Enables the use of GPIO_OTG_ID pin. This allows non OTG use\ncases to reuse this GPIO pin and ensure it is not set incorrectlty\nduring OS boot.");
        }

        if (Symbols.ArchChipStm32f7.Value && Symbols.Stm32Otgfshs.Value)
        {
            Stm32OtgHsConfiguration = this.Add(new Stm32UsbStm32OtgHsConfigurationMenu());
        }

        if (Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Otghs.Raw)
        {
            OtgHsConfiguration = this.Add(new Stm32UsbOtgHsConfigurationMenu());
        }

        if (Symbols.ArchChipStm32h7.Raw & (RuleValue)(Symbols.Stm32Otgfs.Value || Symbols.Stm32Otghs.Value))
        {
            OtgConfiguration = this.Add(new Stm32UsbOtgConfigurationMenu());
        }

        if (Symbols.Stm32CommonLegacy.Value && Symbols.Stm32Otgfs.Value && Symbols.Stm32Usbhost.Value)
        {
            UsbFsHostConfiguration = this.Add(new Stm32UsbUsbFsHostConfigurationMenu());
        }

        if (Symbols.Stm32CommonLegacy.Value && Symbols.Stm32Otghs.Value && Symbols.Stm32Usbhost.Value)
        {
            UsbHsHostConfiguration = this.Add(new Stm32UsbUsbHsHostConfigurationMenu());
        }

        if (Symbols.Stm32CommonF7H7.Value && Symbols.Usbdev.Value)
        {
            Stm32UsbdevRegdebug = this.Config<bool>("STM32_USBDEV_REGDEBUG")
                .Prompt("OTG USBDEV REGDEBUG");
        }

        this.Comment("USB Device Configuration");

        if (Symbols.Stm32Usb.Value && Symbols.Stm32Stm32f30xx.Value)
        {
            Stm32UsbItrmp = this.Config<bool>("STM32_USB_ITRMP")
                .Prompt("Re-map USB interrupt")
                .Default(static () => Symbols.Stm32Can1.Value)
                .Help("The legacy USB in the F1 series shared interrupt lines with USB\ndevice and CAN1.  In the F3 series, a hardware options was added to\neither retain the legacy F1 behavior or to map the USB interrupts to\ntheir own dedicated vectors.  The option is available only for the\nF3 family and selects the use of the dedicated USB interrupts.");
        }
    }
}

internal sealed class Stm32UsbUsbFullSpeedHostConfigurationMenu : Menu
{
    public Config<int> Stm32UsbdrdNchannels { get; private set; } = null!;
    public Config<int> Stm32UsbdrdDescsize { get; private set; } = null!;

    internal Stm32UsbUsbFullSpeedHostConfigurationMenu() : base("USB Full Speed Host Configuration")
    {
        if (Symbols.Stm32HaveUsbdrdHost.Value && Symbols.Stm32UsbfsHost.Value)
        {
            Stm32UsbdrdNchannels = this.Config<int>("STM32_USBDRD_NCHANNELS")
                .Prompt("Number of host channels")
                .Default(8)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8"))
                .Help("Number of USB host channels to use.");
        }

        if (Symbols.Stm32HaveUsbdrdHost.Value && Symbols.Stm32UsbfsHost.Value)
        {
            Stm32UsbdrdDescsize = this.Config<int>("STM32_USBDRD_DESCSIZE")
                .Prompt("Descriptor buffer size")
                .Default(128)
                .Help("Size of descriptor/request buffers.");
        }
    }
}

internal sealed class Stm32UsbStm32OtgHsConfigurationMenu : Menu
{
    public enum UlpiSelection { NoUlpi, ExternalUlpi, InternalUlpi }
    public Choice<UlpiSelection> SelectedUlpiSelection { get; private set; } = null!;

    internal Stm32UsbStm32OtgHsConfigurationMenu() : base("STM32_OTG_HS Configuration")
    {
        SelectedUlpiSelection = this.Choice<UlpiSelection>(choice =>
        {
            choice.Prompt("ULPI Selection");
            choice.Default(UlpiSelection.NoUlpi);

            choice.Option(UlpiSelection.NoUlpi, "STM32_NO_ULPI", "No External ULPI")
                .Help("Select to enable the presence of an external ULPI PHY");

            if (Symbols.Stm32HaveExternalUlpi.Value)
            {
                choice.Option(UlpiSelection.ExternalUlpi, "STM32_EXTERNAL_ULPI", "External ULPI")
                    .Help("Select to enable the presence of an external ULPI PHY");
            }

            if (Symbols.Stm32HaveInternalUlpi.Value)
            {
                choice.Option(UlpiSelection.InternalUlpi, "STM32_INTERNAL_ULPI", "Internal ULPI PHY")
                    .Help("Select to enable the internal ULPI for USB HS");
            }
        });
    }
}

internal sealed class Stm32UsbOtgHsConfigurationMenu : Menu
{
    public enum UlpiSelection { NoUlpi, ExternalUlpi }
    public Config<bool> Stm32OtghsFs { get; private set; } = null!;
    public Choice<UlpiSelection> SelectedUlpiSelection { get; private set; } = null!;

    internal Stm32UsbOtgHsConfigurationMenu() : base("OTG_HS Configuration")
    {
        Stm32OtghsFs = this.Config<bool>("STM32_OTGHS_FS")
            .Prompt("OTGHS in FS mode")
            .Default(false);

        SelectedUlpiSelection = this.Choice<UlpiSelection>(choice =>
        {
            choice.Prompt("ULPI Selection");
            choice.Default(UlpiSelection.NoUlpi);

            choice.Option(UlpiSelection.NoUlpi, "STM32_OTGHS_NO_ULPI", "No External ULPI on board.")
                .Help("Select to indicate that there is no external ULPI PHY. This means\nthe OTG_HS peripheral must use the internal full-speed PHY and will\nbe limited to full-speed mode.");

            choice.Option(UlpiSelection.ExternalUlpi, "STM32_OTGHS_EXTERNAL_ULPI", "External ULPI")
                .Help("Select to indicate the presence of an external ULPI PHY and use it.");
        });
    }
}

internal sealed class Stm32UsbOtgConfigurationMenu : Menu
{
    public enum Stm32h7OtgfsRole { Usbdev, Host }
    public enum Stm32h7OtghsRoleOnlyUsbdevSupportedForNow { Usbdev }
    public Choice<Stm32h7OtgfsRole> SelectedStm32h7OtgfsRole { get; private set; } = null!;
    public Choice<Stm32h7OtghsRoleOnlyUsbdevSupportedForNow> SelectedStm32h7OtghsRoleOnlyUsbdevSupportedForNow { get; private set; } = null!;

    internal Stm32UsbOtgConfigurationMenu() : base("OTG Configuration")
    {
        if (Symbols.Stm32Otgfs.Value)
        {
            SelectedStm32h7OtgfsRole = this.Choice<Stm32h7OtgfsRole>(choice =>
            {
                choice.Prompt("STM32H7 OTGFS role");
                choice.Default(Stm32h7OtgfsRole.Usbdev, when: static () => Symbols.Usbdev.Value);
                choice.Default(Stm32h7OtgfsRole.Host, when: static () => !Symbols.Usbdev.Value && Symbols.Usbhost.Value);

                if (Symbols.Usbdev.Value)
                {
                    choice.Option(Stm32h7OtgfsRole.Usbdev, "STM32_OTGFS_USBDEV", "OTGFS as USBDEV");
                }

                if (Symbols.Usbhost.Value)
                {
                    choice.Option(Stm32h7OtgfsRole.Host, "STM32_OTGFS_HOST", "OTGFS as HOST");
                }
            });
        }

        if (Symbols.Stm32Otghs.Value)
        {
            SelectedStm32h7OtghsRoleOnlyUsbdevSupportedForNow = this.Choice<Stm32h7OtghsRoleOnlyUsbdevSupportedForNow>(choice =>
            {
                choice.Prompt("STM32H7 OTGHS role (only USBDEV supported for now)");
                choice.Default(Stm32h7OtghsRoleOnlyUsbdevSupportedForNow.Usbdev, when: static () => Symbols.Usbdev.Value);

                if (Symbols.Usbdev.Value)
                {
                    choice.Option(Stm32h7OtghsRoleOnlyUsbdevSupportedForNow.Usbdev, "STM32_OTGHS_USBDEV", "OTGHS as USBDEV");
                }
            });
        }
    }
}

internal sealed class Stm32UsbUsbFsHostConfigurationMenu : Menu
{
    public Config<int> Stm32OtgfsRxfifoSize { get; private set; } = null!;
    public Config<int> Stm32OtgfsNptxfifoSize { get; private set; } = null!;
    public Config<int> Stm32OtgfsPtxfifoSize { get; private set; } = null!;
    public Config<int> Stm32OtgfsDescsize { get; private set; } = null!;
    public Config<bool> Stm32OtgfsSofintr { get; private set; } = null!;
    public Config<bool> Stm32OtgfsVbusControl { get; private set; } = null!;

    internal Stm32UsbUsbFsHostConfigurationMenu() : base("USB FS Host Configuration")
    {
        Stm32OtgfsRxfifoSize = this.Config<int>("STM32_OTGFS_RXFIFO_SIZE")
            .Prompt("Rx Packet Size")
            .Default(128)
            .Help("Size of the RX FIFO in 32-bit words. Default 128 (512 bytes)");

        Stm32OtgfsNptxfifoSize = this.Config<int>("STM32_OTGFS_NPTXFIFO_SIZE")
            .Prompt("Non-periodic Tx FIFO Size")
            .Default(96)
            .Help("Size of the non-periodic Tx FIFO in 32-bit words.  Default 96 (384 bytes)");

        Stm32OtgfsPtxfifoSize = this.Config<int>("STM32_OTGFS_PTXFIFO_SIZE")
            .Prompt("Periodic Tx FIFO size")
            .Default(128)
            .Help("Size of the periodic Tx FIFO in 32-bit words.  Default 96 (384 bytes)");

        Stm32OtgfsDescsize = this.Config<int>("STM32_OTGFS_DESCSIZE")
            .Prompt("Descriptor Size")
            .Default(128)
            .Help("Maximum size to allocate for descriptor memory descriptor.  Default: 128");

        Stm32OtgfsSofintr = this.Config<bool>("STM32_OTGFS_SOFINTR")
            .Prompt("Enable SOF interrupts")
            .Default(false)
            .Help("Enable SOF interrupts.  Why would you ever want to do that?");

        Stm32OtgfsVbusControl = this.Config<bool>("STM32_OTGFS_VBUS_CONTROL")
            .Prompt("Enable VBus Control")
            .Default(true)
            .Help("Enable VBus control.  Used when the board has VBus sensing and\na power switch for the OTG FS USB port.  Disable this config\nif the board lacks this USB VBus control circuitry.");
    }
}

internal sealed class Stm32UsbUsbHsHostConfigurationMenu : Menu
{
    public Config<int> Stm32OtghsRxfifoSize { get; private set; } = null!;
    public Config<int> Stm32OtghsNptxfifoSize { get; private set; } = null!;
    public Config<int> Stm32OtghsPtxfifoSize { get; private set; } = null!;
    public Config<int> Stm32OtghsDescsize { get; private set; } = null!;
    public Config<bool> Stm32OtghsSofintr { get; private set; } = null!;
    public Config<bool> Stm32OtghsVbusControl { get; private set; } = null!;

    internal Stm32UsbUsbHsHostConfigurationMenu() : base("USB HS Host Configuration")
    {
        Stm32OtghsRxfifoSize = this.Config<int>("STM32_OTGHS_RXFIFO_SIZE")
            .Prompt("Rx Packet Size")
            .Default(128)
            .Help("Size of the RX FIFO in 32-bit words. Default 128 (512 bytes)");

        Stm32OtghsNptxfifoSize = this.Config<int>("STM32_OTGHS_NPTXFIFO_SIZE")
            .Prompt("Non-periodic Tx FIFO Size")
            .Default(96)
            .Help("Size of the non-periodic Tx FIFO in 32-bit words.  Default 96 (384 bytes)");

        Stm32OtghsPtxfifoSize = this.Config<int>("STM32_OTGHS_PTXFIFO_SIZE")
            .Prompt("Periodic Tx FIFO size")
            .Default(128)
            .Help("Size of the periodic Tx FIFO in 32-bit words.  Default 96 (384 bytes)");

        Stm32OtghsDescsize = this.Config<int>("STM32_OTGHS_DESCSIZE")
            .Prompt("Descriptor Size")
            .Default(128)
            .Help("Maximum size to allocate for descriptor memory descriptor.  Default: 128");

        Stm32OtghsSofintr = this.Config<bool>("STM32_OTGHS_SOFINTR")
            .Prompt("Enable SOF interrupts")
            .Default(false)
            .Help("Enable SOF interrupts.  Why would you ever want to do that?");

        Stm32OtghsVbusControl = this.Config<bool>("STM32_OTGHS_VBUS_CONTROL")
            .Prompt("Enable VBus Control")
            .Default(true)
            .Help("Enable VBus control.  Used when the board has VBus sensing and\na power switch for the OTG HS USB port.  Disable this config\nif the board lacks this USB VBus control circuitry.");
    }
}
