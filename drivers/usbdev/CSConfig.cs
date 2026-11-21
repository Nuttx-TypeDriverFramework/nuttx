using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Usbdev;

internal sealed class UsbdevMenu : Menu
{
    public enum SelectUsbDevicePowered { Selfpowered, Buspowered }
    public Config<bool> Usbdev { get; private set; } = null!;
    public Config<bool> UsbdevIsochronous { get; private set; } = null!;
    public Config<bool> UsbdevDualspeed { get; private set; } = null!;
    public Config<bool> UsbdevSuperspeed { get; private set; } = null!;
    public Config<int> UsbdevEpbufferAlignment { get; private set; } = null!;
    public Choice<SelectUsbDevicePowered> SelectedSelectUsbDevicePowered { get; private set; } = null!;
    public Config<int> UsbdevMaxpower { get; private set; } = null!;
    public Config<bool> UsbdevSofinterrupt { get; private set; } = null!;
    public Config<bool> UsbdevDma { get; private set; } = null!;
    public Config<bool> UsbdevDmamemory { get; private set; } = null!;
    public Config<bool> ArchUsbdevStallqueue { get; private set; } = null!;
    public Config<bool> UsbdevTrace { get; private set; } = null!;
    public Config<int> UsbdevTraceNrecords { get; private set; } = null!;
    public Config<bool> UsbdevTraceStrings { get; private set; } = null!;
    public Config<int> UsbdevTraceInitialidset { get; private set; } = null!;
    public Config<bool> UsbdevCustomTxfifoSize { get; private set; } = null!;
    public Config<int> UsbdevEp0TxfifoSize { get; private set; } = null!;
    public Config<int> UsbdevEp1TxfifoSize { get; private set; } = null!;
    public Config<int> UsbdevEp2TxfifoSize { get; private set; } = null!;
    public Config<int> UsbdevEp3TxfifoSize { get; private set; } = null!;
    public Config<int> UsbdevEp4TxfifoSize { get; private set; } = null!;
    public Config<int> UsbdevEp5TxfifoSize { get; private set; } = null!;
    public Config<int> UsbdevEp6TxfifoSize { get; private set; } = null!;
    public Config<int> UsbdevEp7TxfifoSize { get; private set; } = null!;
    public Config<int> UsbdevEp8TxfifoSize { get; private set; } = null!;
    public Config<bool> UsbdevComposite { get; private set; } = null!;
    public Config<bool> CompositeIad { get; private set; } = null!;
    public Config<int> CompositeEp0maxpacket { get; private set; } = null!;
    public Config<Hex> CompositeVendorid { get; private set; } = null!;
    public Config<string> CompositeVendorstr { get; private set; } = null!;
    public Config<Hex> CompositeProductid { get; private set; } = null!;
    public Config<string> CompositeProductstr { get; private set; } = null!;
    public Config<string> CompositeSerialstr { get; private set; } = null!;
    public Config<string> CompositeConfigstr { get; private set; } = null!;
    public Config<Hex> CompositeVersionno { get; private set; } = null!;
    public Config<bool> CompositeMsftOsDescriptors { get; private set; } = null!;
    public Config<int> CompositeDevices { get; private set; } = null!;
    public Config<bool> Pl2303 { get; private set; } = null!;
    public Config<bool> Pl2303Console { get; private set; } = null!;
    public Config<int> Pl2303Epintin { get; private set; } = null!;
    public Config<int> Pl2303Epbulkout { get; private set; } = null!;
    public Config<int> Pl2303Epbulkin { get; private set; } = null!;
    public Config<int> Pl2303Ep0maxpacket { get; private set; } = null!;
    public Config<int> Pl2303EpbulkFssize { get; private set; } = null!;
    public Config<int> Pl2303EpbulkHssize { get; private set; } = null!;
    public Config<int> Pl2303EpbulkSssize { get; private set; } = null!;
    public Config<int> Pl2303EpbulkMaxburst { get; private set; } = null!;
    public Config<int> Pl2303EpbulkMaxstream { get; private set; } = null!;
    public Config<int> Pl2303Nwrreqs { get; private set; } = null!;
    public Config<int> Pl2303Nrdreqs { get; private set; } = null!;
    public Config<int> Pl2303BulkinReqlen { get; private set; } = null!;
    public Config<int> Pl2303Rxbufsize { get; private set; } = null!;
    public Config<int> Pl2303Txbufsize { get; private set; } = null!;
    public Config<Hex> Pl2303Vendorid { get; private set; } = null!;
    public Config<Hex> Pl2303Productid { get; private set; } = null!;
    public Config<string> Pl2303Vendorstr { get; private set; } = null!;
    public Config<string> Pl2303Productstr { get; private set; } = null!;
    public Config<bool> Cdcacm { get; private set; } = null!;
    public Config<bool> CdcacmConsole { get; private set; } = null!;
    public Config<bool> CdcacmHaveEpintin { get; private set; } = null!;
    public Config<bool> CdcacmIflowcontrol { get; private set; } = null!;
    public Config<bool> CdcacmOflowcontrol { get; private set; } = null!;
    public Config<bool> CdcacmComposite { get; private set; } = null!;
    public Config<int> CdcacmEp0maxpacket { get; private set; } = null!;
    public Config<int> CdcacmEpintin { get; private set; } = null!;
    public Config<int> CdcacmEpintinFssize { get; private set; } = null!;
    public Config<int> CdcacmEpintinHssize { get; private set; } = null!;
    public Config<int> CdcacmEpintinSssize { get; private set; } = null!;
    public Config<int> CdcacmEpintinMaxburst { get; private set; } = null!;
    public Config<int> CdcacmEpbulkout { get; private set; } = null!;
    public Config<int> CdcacmEpbulkoutFssize { get; private set; } = null!;
    public Config<int> CdcacmEpbulkoutHssize { get; private set; } = null!;
    public Config<int> CdcacmEpbulkoutSssize { get; private set; } = null!;
    public Config<int> CdcacmEpbulkoutMaxburst { get; private set; } = null!;
    public Config<int> CdcacmEpbulkoutMaxstream { get; private set; } = null!;
    public Config<int> CdcacmEpbulkin { get; private set; } = null!;
    public Config<int> CdcacmEpbulkinFssize { get; private set; } = null!;
    public Config<int> CdcacmEpbulkinHssize { get; private set; } = null!;
    public Config<int> CdcacmEpbulkinSssize { get; private set; } = null!;
    public Config<int> CdcacmEpbulkinMaxburst { get; private set; } = null!;
    public Config<int> CdcacmEpbulkinMaxstream { get; private set; } = null!;
    public Config<int> CdcacmNrdreqs { get; private set; } = null!;
    public Config<int> CdcacmNwrreqs { get; private set; } = null!;
    public Config<int> CdcacmBulkoutReqlen { get; private set; } = null!;
    public Config<int> CdcacmBulkinReqlen { get; private set; } = null!;
    public Config<bool> CdcacmDisableRxbuf { get; private set; } = null!;
    public Config<int> CdcacmRxbufsize { get; private set; } = null!;
    public Config<bool> CdcacmDisableTxbuf { get; private set; } = null!;
    public Config<int> CdcacmTxbufsize { get; private set; } = null!;
    public Config<Hex> CdcacmVendorid { get; private set; } = null!;
    public Config<Hex> CdcacmProductid { get; private set; } = null!;
    public Config<string> CdcacmVendorstr { get; private set; } = null!;
    public Config<string> CdcacmProductstr { get; private set; } = null!;
    public Config<bool> Usbadb { get; private set; } = null!;
    public Config<bool> Usbfastboot { get; private set; } = null!;
    public Config<bool> UsbadbComposite { get; private set; } = null!;
    public Config<int> UsbadbEp0maxpacket { get; private set; } = null!;
    public Config<int> UsbadbEpbulkout { get; private set; } = null!;
    public Config<int> UsbadbEpbulkin { get; private set; } = null!;
    public Config<int> UsbadbEpbulkoutFssize { get; private set; } = null!;
    public Config<int> UsbadbEpbulkoutHssize { get; private set; } = null!;
    public Config<int> UsbadbEpbulkoutSssize { get; private set; } = null!;
    public Config<int> UsbadbEpbulkoutMaxburst { get; private set; } = null!;
    public Config<int> UsbadbEpbulkoutMaxstream { get; private set; } = null!;
    public Config<int> UsbadbEpbulkinFssize { get; private set; } = null!;
    public Config<int> UsbadbEpbulkinHssize { get; private set; } = null!;
    public Config<int> UsbadbEpbulkinSssize { get; private set; } = null!;
    public Config<int> UsbadbEpbulkinMaxburst { get; private set; } = null!;
    public Config<int> UsbadbEpbulkinMaxstream { get; private set; } = null!;
    public Config<int> UsbadbNrdreqs { get; private set; } = null!;
    public Config<int> UsbadbNwrreqs { get; private set; } = null!;
    public Config<Hex> UsbadbVendorid { get; private set; } = null!;
    public Config<Hex> UsbadbProductid { get; private set; } = null!;
    public Config<string> UsbadbVendorstr { get; private set; } = null!;
    public Config<string> UsbadbProductstr { get; private set; } = null!;
    public Config<string> UsbadbSerialstr { get; private set; } = null!;
    public Config<string> UsbadbConfigstr { get; private set; } = null!;
    public Config<string> UsbadbInterfacestr { get; private set; } = null!;
    public Config<bool> Usbuvc { get; private set; } = null!;
    public Config<bool> UsbuvcComposite { get; private set; } = null!;
    public Config<int> UsbuvcEpbulkin { get; private set; } = null!;
    public Config<int> UsbuvcEp0maxpacket { get; private set; } = null!;
    public Config<int> UsbuvcEpbulkinFssize { get; private set; } = null!;
    public Config<int> UsbuvcNwrreqs { get; private set; } = null!;
    public Config<int> UsbuvcNpollwaiters { get; private set; } = null!;
    public Config<bool> Usbmsc { get; private set; } = null!;
    public Config<bool> UsbmscComposite { get; private set; } = null!;
    public Config<int> UsbmscEp0maxpacket { get; private set; } = null!;
    public Config<int> UsbmscEpbulkout { get; private set; } = null!;
    public Config<int> UsbmscEpbulkin { get; private set; } = null!;
    public Config<int> UsbmscNwrreqs { get; private set; } = null!;
    public Config<int> UsbmscNrdreqs { get; private set; } = null!;
    public Config<bool> UsbmscWrmultiple { get; private set; } = null!;
    public Config<int> UsbmscBulkinreqlen { get; private set; } = null!;
    public Config<int> UsbmscBulkoutreqlen { get; private set; } = null!;
    public Config<int> UsbmscIfnobase { get; private set; } = null!;
    public Config<Hex> UsbmscVendorid { get; private set; } = null!;
    public Config<string> UsbmscVendorstr { get; private set; } = null!;
    public Config<Hex> UsbmscProductid { get; private set; } = null!;
    public Config<string> UsbmscProductstr { get; private set; } = null!;
    public Config<Hex> UsbmscVersionno { get; private set; } = null!;
    public Config<bool> UsbmscRemovable { get; private set; } = null!;
    public Config<int> UsbmscScsiPrio { get; private set; } = null!;
    public Config<int> UsbmscScsiStacksize { get; private set; } = null!;
    public Config<bool> UsbmscNotStallBulkep { get; private set; } = null!;
    public Config<bool> Rndis { get; private set; } = null!;
    public Config<int> RndisNwrreqs { get; private set; } = null!;
    public Config<bool> RndisComposite { get; private set; } = null!;
    public Config<Hex> RndisVendorid { get; private set; } = null!;
    public Config<string> RndisVendorstr { get; private set; } = null!;
    public Config<Hex> RndisProductid { get; private set; } = null!;
    public Config<string> RndisProductstr { get; private set; } = null!;
    public Config<string> RndisSerialstr { get; private set; } = null!;
    public Config<Hex> RndisVersionno { get; private set; } = null!;
    public Config<int> RndisEpbulkin { get; private set; } = null!;
    public Config<int> RndisEpbulkout { get; private set; } = null!;
    public Config<int> RndisEpintin { get; private set; } = null!;
    public Config<bool> Dfu { get; private set; } = null!;
    public Config<bool> DfuMsftOsDescriptors { get; private set; } = null!;
    public Config<string> DfuInterfaceName { get; private set; } = null!;
    public Config<string> DfuInterfaceGuid { get; private set; } = null!;
    public Config<bool> NetCdcecm { get; private set; } = null!;
    public Config<bool> CdcecmComposite { get; private set; } = null!;
    public Config<int> CdcecmEp0maxpacket { get; private set; } = null!;
    public Config<int> CdcecmEpintin { get; private set; } = null!;
    public Config<int> CdcecmEpintinFssize { get; private set; } = null!;
    public Config<int> CdcecmEpintinHssize { get; private set; } = null!;
    public Config<int> CdcecmEpintinSssize { get; private set; } = null!;
    public Config<int> CdcecmEpintinMaxburst { get; private set; } = null!;
    public Config<int> CdcecmEpbulkout { get; private set; } = null!;
    public Config<int> CdcecmEpbulkoutFssize { get; private set; } = null!;
    public Config<int> CdcecmEpbulkoutHssize { get; private set; } = null!;
    public Config<int> CdcecmEpbulkoutSssize { get; private set; } = null!;
    public Config<int> CdcecmEpbulkoutMaxburst { get; private set; } = null!;
    public Config<int> CdcecmEpbulkoutMaxstream { get; private set; } = null!;
    public Config<int> CdcecmEpbulkin { get; private set; } = null!;
    public Config<int> CdcecmEpbulkinFssize { get; private set; } = null!;
    public Config<int> CdcecmEpbulkinHssize { get; private set; } = null!;
    public Config<int> CdcecmEpbulkinSssize { get; private set; } = null!;
    public Config<int> CdcecmEpbulkinMaxburst { get; private set; } = null!;
    public Config<int> CdcecmEpbulkinMaxstream { get; private set; } = null!;
    public Config<Hex> CdcecmVendorid { get; private set; } = null!;
    public Config<Hex> CdcecmProductid { get; private set; } = null!;
    public Config<string> CdcecmVendorstr { get; private set; } = null!;
    public Config<string> CdcecmProductstr { get; private set; } = null!;
    public Config<bool> NetCdcncm { get; private set; } = null!;
    public Config<bool> NetCdcmbim { get; private set; } = null!;
    public Config<bool> CdcncmComposite { get; private set; } = null!;
    public Config<int> CdcncmEp0maxpacket { get; private set; } = null!;
    public Config<int> CdcncmEpintin { get; private set; } = null!;
    public Config<int> CdcncmEpintinFssize { get; private set; } = null!;
    public Config<int> CdcncmEpintinHssize { get; private set; } = null!;
    public Config<int> CdcncmEpintinSssize { get; private set; } = null!;
    public Config<int> CdcncmEpintinMaxburst { get; private set; } = null!;
    public Config<int> CdcncmEpbulkout { get; private set; } = null!;
    public Config<int> CdcncmEpbulkoutFssize { get; private set; } = null!;
    public Config<int> CdcncmEpbulkoutHssize { get; private set; } = null!;
    public Config<int> CdcncmEpbulkoutSssize { get; private set; } = null!;
    public Config<int> CdcncmEpbulkoutMaxburst { get; private set; } = null!;
    public Config<int> CdcncmEpbulkoutMaxstream { get; private set; } = null!;
    public Config<int> CdcncmEpbulkin { get; private set; } = null!;
    public Config<int> CdcncmEpbulkinFssize { get; private set; } = null!;
    public Config<int> CdcncmEpbulkinHssize { get; private set; } = null!;
    public Config<int> CdcncmEpbulkinSssize { get; private set; } = null!;
    public Config<int> CdcncmEpbulkinMaxburst { get; private set; } = null!;
    public Config<int> CdcncmEpbulkinMaxstream { get; private set; } = null!;
    public Config<Hex> CdcncmVendorid { get; private set; } = null!;
    public Config<Hex> CdcncmProductid { get; private set; } = null!;
    public Config<string> CdcncmVendorstr { get; private set; } = null!;
    public Config<string> CdcncmProductstr { get; private set; } = null!;
    public Config<string> CdcmbimProductstr { get; private set; } = null!;
    public Config<int> CdcncmQuotaTx { get; private set; } = null!;
    public Config<int> CdcncmQuotaRx { get; private set; } = null!;
    public Config<bool> UsbdevFs { get; private set; } = null!;
    public Config<int> UsbdevFsEpnum { get; private set; } = null!;
    public Config<int> UsbdevFsNpollwaiters { get; private set; } = null!;
    public Config<int> UsbdevFsNep0reqs { get; private set; } = null!;
    public Config<bool> Usbmtp { get; private set; } = null!;
    public Config<bool> UsbmtpComposite { get; private set; } = null!;
    public Config<int> UsbmtpEp0maxpacket { get; private set; } = null!;
    public Config<int> UsbmtpEpbulkin { get; private set; } = null!;
    public Config<int> UsbmtpEpbulkout { get; private set; } = null!;
    public Config<int> UsbmtpEpintin { get; private set; } = null!;
    public Config<int> UsbmtpEpbulkoutFssize { get; private set; } = null!;
    public Config<int> UsbmtpEpbulkoutHssize { get; private set; } = null!;
    public Config<int> UsbmtpEpbulkoutSssize { get; private set; } = null!;
    public Config<int> UsbmtpEpbulkoutMaxburst { get; private set; } = null!;
    public Config<int> UsbmtpEpbulkoutMaxstream { get; private set; } = null!;
    public Config<int> UsbmtpEpbulkinFssize { get; private set; } = null!;
    public Config<int> UsbmtpEpbulkinHssize { get; private set; } = null!;
    public Config<int> UsbmtpEpbulkinSssize { get; private set; } = null!;
    public Config<int> UsbmtpEpbulkinMaxburst { get; private set; } = null!;
    public Config<int> UsbmtpEpbulkinMaxstream { get; private set; } = null!;
    public Config<int> UsbmtpEpintinSize { get; private set; } = null!;
    public Config<int> UsbmtpEpintinInterval { get; private set; } = null!;
    public Config<int> UsbmtpEpintinMaxburst { get; private set; } = null!;
    public Config<int> UsbmtpNrdreqs { get; private set; } = null!;
    public Config<int> UsbmtpNwrreqs { get; private set; } = null!;
    public Config<Hex> UsbmtpVendorid { get; private set; } = null!;
    public Config<Hex> UsbmtpProductid { get; private set; } = null!;
    public Config<string> UsbmtpVendorstr { get; private set; } = null!;
    public Config<string> UsbmtpProductstr { get; private set; } = null!;
    public Config<string> UsbmtpSerialstr { get; private set; } = null!;
    public Config<string> UsbmtpConfigstr { get; private set; } = null!;
    public Config<string> UsbmtpInterfacestr { get; private set; } = null!;

    internal UsbdevMenu()
    {
        Usbdev = this.Config<bool>("USBDEV", isMenu: true)
            .Prompt("USB Device Driver Support")
            .Default(false)
            .Help("USB device drivers.  See also include/nuttx/usb/usbdev.h");

        if (Usbdev.Value)
        {
            this.Comment("USB Device Controller Driver Options");

            UsbdevIsochronous = this.Config<bool>("USBDEV_ISOCHRONOUS")
                .Prompt("Enable isochronous")
                .Default(false)
                .Help("Build in extra support for isochronous endpoints");

            UsbdevDualspeed = this.Config<bool>("USBDEV_DUALSPEED")
                .Prompt("Enable high and full speed")
                .Default(false)
                .Help("Hardware handles high and full speed operation (USB 2.0)");

            UsbdevSuperspeed = this.Config<bool>("USBDEV_SUPERSPEED")
                .Prompt("Enable super speed")
                .Default(false)
                .Help("Hardware handles super speed operation (USB 3.2)");

            UsbdevEpbufferAlignment = this.Config<int>("USBDEV_EPBUFFER_ALIGNMENT")
                .Prompt("The usbdev ep req buffer aligned bytes")
                .Default(0)
                .Help("The aligned bytes of usbdev ep req buffer");

            SelectedSelectUsbDevicePowered = this.Choice<SelectUsbDevicePowered>(choice =>
            {
                choice.Prompt("Select USB device powered");
                choice.Default(SelectUsbDevicePowered.Selfpowered);

                choice.Option(SelectUsbDevicePowered.Selfpowered, "USBDEV_SELFPOWERED", "Self powered")
                    .Help("Will cause USB features to indicate that the device is self-powered");

                choice.Option(SelectUsbDevicePowered.Buspowered, "USBDEV_BUSPOWERED", "Bus powered")
                    .Help("Will cause USB features to indicate that the device is not self-powered");
            });

            UsbdevMaxpower = this.Config<int>("USBDEV_MAXPOWER")
                .Prompt("Maximum power consumption in mA")
                .Default(100)
                .Help("Maximum power consumption in mA.  This selection should only apply if\nthe device is bus powered (USBDEV_BUSPOWERED).  It is, however, used\nunconditionally in several USB device drivers.");

            UsbdevSofinterrupt = this.Config<bool>("USBDEV_SOFINTERRUPT")
                .Prompt("Enable USB device SOF interrupts")
                .Default(false)
                .Help("Enable USB start-of-frame interrupts.\nCan be used for synchronizing to host clock rate.\nBoard logic must provide usbdev_sof_irq() function.");

            UsbdevDma = this.Config<bool>("USBDEV_DMA")
                .Prompt("Enable DMA methods")
                .Default(false)
                .Help("Select this enable DMA-related methods in USB device controller driver\ninterface.  These methods include the DMA buffer allocation methods:\nallobuffer() and freebuffer().\n\nThe USB class driver allocates packet I/O buffers for data transfer by\ncalling the driver allocbuffer() and freebuffer() methods.  Those methods\nare only available if USBDEV_DMA is defined in the system configuration.");

            if (UsbdevDma.Value)
            {
                UsbdevDmamemory = this.Config<bool>("USBDEV_DMAMEMORY")
                    .Prompt("Board DMA Allocation Hooks")
                    .Default(false)
                    .Help("The USB class driver allocates packet I/O buffers for data transfer by\ncalling the driver allocbuffer() and freebuffer() methods.  Those methods\nare only available if USBDEV_DMA is defined in the system configuration.\n\nIf USBDEV_DMAMEMORY is also defined in the NuttX configuration, then\nthe driver implementations of the allocbuffer() and freebuffer()\nmethods may use board-specific usbdev_dma_alloc() and usbdev_dma_free().\nIf USBDEV_DMA and USBDEV_DMAMEMORY are both defined, then the board-\nspecific logic must provide the functions usbdev_dma_alloc() and\nusbdev_dma_free(): usbdev_dma_alloc() will allocate DMA-capable\nmemory of the specified size; usbdev_dma_free() is the corresponding\nfunction that will be called to free the DMA-capable memory.");
            }

            ArchUsbdevStallqueue = this.Config<bool>("ARCH_USBDEV_STALLQUEUE")
                .Default(false)
                .Help("This option is set by the USB device controller driver (DCD)\nselection.  These selection means that the DCD can support\nqueuing of stall requests.  By this, it is meant that, (1) the\nstall is not sent until all write requests preceding the stall\nrequest are sent, (2) the stall is sent, and then after the\nstall is cleared, (3) all write requests queued after the stall\nare sent.\n\nIf the driver does not support this feature, that the class drivers\nwill enable some hokey and inefficient delay logic to workaround\nthe lack of queuing.");

            UsbdevTrace = this.Config<bool>("USBDEV_TRACE", isMenu: true)
                .Prompt("Enable USB tracing for debug")
                .Default(false)
                .Help("Enables USB tracing for debug");
            if (Symbols.UsbdevTrace.Value)
            {
                Symbols.HaveUsbtrace.Value = true;
            }

            if (UsbdevTrace.Value)
            {
                UsbdevTraceNrecords = this.Config<int>("USBDEV_TRACE_NRECORDS")
                    .Prompt("Number of trace entries to remember")
                    .Default(128)
                    .Help("Number of trace entries to remember");

                if (Symbols.DebugUsb.Value)
                {
                    UsbdevTraceStrings = this.Config<bool>("USBDEV_TRACE_STRINGS")
                        .Prompt("Decode device controller events")
                        .Default(false)
                        .Help("If USBDEV_TRACE_STRINGS is defined, then the USB device controller\ndriver must provide arrays of strings to support decoding of device-\nspecific trace events.  These arrays of strings (and the type struct\ntrace_msg_t) are defined in include/nuttx/usb/usbdev_trace.h:\n\n#ifdef CONFIG_USBDEV_TRACE_STRINGS\nextern const struct trace_msg_t g_usb_trace_strings_deverror[];\nextern const struct trace_msg_t g_usb_trace_strings_intdecode[];\n#endif");
                }
            }

            UsbdevTraceInitialidset = this.Config<int>("USBDEV_TRACE_INITIALIDSET")
                .Prompt("Initial enable bits")
                .Default(0)
                .Help("This is the set of initial USB features that are enabled at boot\ntime.  See the event ID class bit definitions in\ninclude/nuttx/usbdev_trace.h.");

            UsbdevCustomTxfifoSize = this.Config<bool>("USBDEV_CUSTOM_TXFIFO_SIZE", isMenu: true)
                .Prompt("Custom TX Fifo size")
                .Default(false)
                .Help("Enables custom TX Fifo size");

            if (UsbdevCustomTxfifoSize.Value)
            {
                UsbdevEp0TxfifoSize = this.Config<int>("USBDEV_EP0_TXFIFO_SIZE")
                    .Prompt("USBDEV_EP0_TXFIFO_SIZE")
                    .Default(64);

                UsbdevEp1TxfifoSize = this.Config<int>("USBDEV_EP1_TXFIFO_SIZE")
                    .Prompt("USBDEV_EP1_TXFIFO_SIZE")
                    .Default(0);

                UsbdevEp2TxfifoSize = this.Config<int>("USBDEV_EP2_TXFIFO_SIZE")
                    .Prompt("USBDEV_EP2_TXFIFO_SIZE")
                    .Default(0);

                UsbdevEp3TxfifoSize = this.Config<int>("USBDEV_EP3_TXFIFO_SIZE")
                    .Prompt("USBDEV_EP3_TXFIFO_SIZE")
                    .Default(0);

                UsbdevEp4TxfifoSize = this.Config<int>("USBDEV_EP4_TXFIFO_SIZE")
                    .Prompt("USBDEV_EP4_TXFIFO_SIZE")
                    .Default(0);

                UsbdevEp5TxfifoSize = this.Config<int>("USBDEV_EP5_TXFIFO_SIZE")
                    .Prompt("USBDEV_EP5_TXFIFO_SIZE")
                    .Default(0);

                UsbdevEp6TxfifoSize = this.Config<int>("USBDEV_EP6_TXFIFO_SIZE")
                    .Prompt("USBDEV_EP6_TXFIFO_SIZE")
                    .Default(0);

                UsbdevEp7TxfifoSize = this.Config<int>("USBDEV_EP7_TXFIFO_SIZE")
                    .Prompt("USBDEV_EP7_TXFIFO_SIZE")
                    .Default(0);

                UsbdevEp8TxfifoSize = this.Config<int>("USBDEV_EP8_TXFIFO_SIZE")
                    .Prompt("USBDEV_EP8_TXFIFO_SIZE")
                    .Default(0);
            }

            this.Comment("USB Device Class Driver Options");

            UsbdevComposite = this.Config<bool>("USBDEV_COMPOSITE", isMenu: true)
                .Prompt("USB composite device support")
                .Default(false)
                .Help("Enables USB composite device support");

            if (UsbdevComposite.Value)
            {
                CompositeIad = this.Config<bool>("COMPOSITE_IAD")
                    .Prompt("Use Interface Associate Descriptor (IAD)")
                    .Default(false)
                    .Help("If one of the members of the composite has multiple interfaces\n(such as CDC/ACM), then an Interface Association Descriptor (IAD)\nwill be necessary.  Default:  IAD will be used automatically if\nneeded.  It should not be necessary to set this.");

                CompositeEp0maxpacket = this.Config<int>("COMPOSITE_EP0MAXPACKET")
                    .Prompt("Max packet size for endpoint 0")
                    .Default(64)
                    .Help("Max packet size for endpoint 0");

                CompositeVendorid = this.Config<Hex>("COMPOSITE_VENDORID")
                    .Prompt("Composite vendor ID")
                    .Default(static () => RuleValue.From("0x0000"));

                CompositeVendorstr = this.Config<string>("COMPOSITE_VENDORSTR")
                    .Prompt("Composite vendor string")
                    .Default("NuttX")
                    .Help("The vendor ID code/string");

                CompositeProductid = this.Config<Hex>("COMPOSITE_PRODUCTID")
                    .Prompt("Composite product id")
                    .Default(static () => RuleValue.From("0x0000"));

                CompositeProductstr = this.Config<string>("COMPOSITE_PRODUCTSTR")
                    .Prompt("Composite product string")
                    .Default("Composite device")
                    .Help("The product ID code/string");

                if (!Symbols.BoardUsbdevSerialstr.Value)
                {
                    CompositeSerialstr = this.Config<string>("COMPOSITE_SERIALSTR")
                        .Prompt("Composite serial string")
                        .Default("001")
                        .Help("Device serial number string");
                }

                CompositeConfigstr = this.Config<string>("COMPOSITE_CONFIGSTR")
                    .Prompt("Configuration string")
                    .Default("NuttX COMPOSITE config")
                    .Help("Configuration string");

                CompositeVersionno = this.Config<Hex>("COMPOSITE_VERSIONNO")
                    .Prompt("Composite version number")
                    .Default(static () => RuleValue.From("0x1010"))
                    .Help("Interface version number.");

                CompositeMsftOsDescriptors = this.Config<bool>("COMPOSITE_MSFT_OS_DESCRIPTORS")
                    .Prompt("Add support for Microsoft OS Descriptors")
                    .Default(false)
                    .Help("Microsoft Windows cannot always automatically determine appropriate\ndrivers for different interfaces of a USB composite device. There is\na vendor-specific mechanism called \"Microsoft OS Descriptors\" that\nallows the interface to provide further ID code to help with driver\nloading. See https://msdn.microsoft.com/en-us/windows/hardware/gg463179\nEnabling this feature in composite driver will pass these requests\nonwards to the interface drivers.");

                CompositeDevices = this.Config<int>("COMPOSITE_DEVICES")
                    .Prompt("Max class object for composite device")
                    .Default(8)
                    .Help("Composite device class object number.");
            }

            Pl2303 = this.Config<bool>("PL2303")
                .Prompt("Prolific PL2303 serial/USB converter emulation")
                .Default(false)
                .Help("This logic emulates the Prolific PL2303 serial/USB converter");
            if (Symbols.Pl2303.Value)
            {
                Symbols.SerialRemovable.Value = true;
            }

            if (Pl2303.Value)
            {
                Pl2303Console = this.Config<bool>("PL2303_CONSOLE")
                    .Prompt("PL2303 console device")
                    .Default(false)
                    .Help("Register the USB device as /dev/console so that is will be used\nas the console device.");

                Pl2303Epintin = this.Config<int>("PL2303_EPINTIN")
                    .Prompt("Interrupt IN endpoint number")
                    .Default(1);

                Pl2303Epbulkout = this.Config<int>("PL2303_EPBULKOUT")
                    .Prompt("Bulk OUT endpoint number")
                    .Default(2);

                Pl2303Epbulkin = this.Config<int>("PL2303_EPBULKIN")
                    .Prompt("Bulk IN endpoint number")
                    .Default(3);

                Pl2303Ep0maxpacket = this.Config<int>("PL2303_EP0MAXPACKET")
                    .Prompt("Packet and request buffer sizes")
                    .Default(64);

                Pl2303EpbulkFssize = this.Config<int>("PL2303_EPBULK_FSSIZE")
                    .Prompt("BULK endpoints full speed MAXPACKET size")
                    .Default(64)
                    .Help("Max package size for the bulk endpoint if full speed mode.\nDefault 64.");

                if (UsbdevDualspeed.Value)
                {
                    Pl2303EpbulkHssize = this.Config<int>("PL2303_EPBULK_HSSIZE")
                        .Prompt("BULK endpoints high speed MAXPACKET size")
                        .Default(512)
                        .Help("Max package size for the bulk endpoint if high speed mode.\nDefault 512.");
                }

                if (UsbdevSuperspeed.Value)
                {
                    Pl2303EpbulkSssize = this.Config<int>("PL2303_EPBULK_SSSIZE")
                        .Prompt("BULK endpoints super speed MAXPACKET size")
                        .Default(1024)
                        .Help("Max package size for the bulk endpoint if super speed mode.\nDefault 1024.");

                    Pl2303EpbulkMaxburst = this.Config<int>("PL2303_EPBULK_MAXBURST")
                        .Prompt("BULK endpoints super speed MAXBURST size")
                        .Default(0)
                        .Help("Max burst size for the bulk endpoint if super speed mode.\nDefault 0.");

                    Pl2303EpbulkMaxstream = this.Config<int>("PL2303_EPBULK_MAXSTREAM")
                        .Prompt("BULK endpoints super speed MAXSTREAM size")
                        .Default(0)
                        .Help("Max stream size for the bulk endpoint if super speed mode.\nDefault 0.");
                }

                Pl2303Nwrreqs = this.Config<int>("PL2303_NWRREQS")
                    .Prompt("Number of read requests that can be in flight")
                    .Default(4)
                    .Help("The number of read requests that can be in flight");

                Pl2303Nrdreqs = this.Config<int>("PL2303_NRDREQS")
                    .Prompt("Number of write requests that can be in flight")
                    .Default(4)
                    .Help("The number of write/read requests that can be in flight");

                Pl2303BulkinReqlen = this.Config<int>("PL2303_BULKIN_REQLEN")
                    .Prompt("Size of one write request buffer")
                    .Default(768, when: () => UsbdevDualspeed.Value)
                    .Default(96, when: () => !UsbdevDualspeed.Value)
                    .Help("Ideally, the BULKOUT request size should *not* be the same size as\nthe maxpacket size.  That is because IN transfers of exactly the\nmaxpacket size will be followed by a NULL packet.  The BULKOUT,\non the other hand, request buffer size is always the same as the\nmaxpacket size.\n\nThere is also no reason from PL2303_BULKIN_REQLEN to be greater\nthan PL2303_TXBUFSIZE-1, since a request larger than the TX\nbuffer can never be sent.");

                Pl2303Rxbufsize = this.Config<int>("PL2303_RXBUFSIZE")
                    .Prompt("Receive buffer size")
                    .Default(513, when: () => UsbdevDualspeed.Value)
                    .Default(257, when: () => !UsbdevDualspeed.Value)
                    .Help("Size of the serial receive buffers.  The actual amount of data that\ncan be held in the buffer is this number minus one due to the way\nthat the circular buffer is managed.  So an RX buffer size of 257\nwill hold four full-speed, 64 byte packets; a buffer size of 513\nwill hold one high-speed, 512 byte packet.");

                Pl2303Txbufsize = this.Config<int>("PL2303_TXBUFSIZE")
                    .Prompt("Transmit buffer size")
                    .Default(769, when: () => UsbdevDualspeed.Value)
                    .Default(193, when: () => !UsbdevDualspeed.Value)
                    .Help("Size of the serial transmit buffers.  The actual amount of data that\ncan be held in the buffer is this number minus one due to the way\nthat the circular buffer is managed.  So a TX buffer size of 769\nwill hold one request of size 768; a buffer size of 193 will hold\ntwo requests of size 96 bytes.");

                Pl2303Vendorid = this.Config<Hex>("PL2303_VENDORID")
                    .Prompt("Vendor ID")
                    .Default(static () => RuleValue.From("0x067b"));

                Pl2303Productid = this.Config<Hex>("PL2303_PRODUCTID")
                    .Prompt("Product ID")
                    .Default(static () => RuleValue.From("0x2303"));

                Pl2303Vendorstr = this.Config<string>("PL2303_VENDORSTR")
                    .Prompt("Vendor string")
                    .Default("NuttX");

                Pl2303Productstr = this.Config<string>("PL2303_PRODUCTSTR")
                    .Prompt("Product string")
                    .Default("PL2303 Emulation");
            }

            Cdcacm = this.Config<bool>("CDCACM", isMenu: true)
                .Prompt("USB Modem (CDC/ACM) support")
                .Default(false)
                .Help("Enables USB Modem (CDC/ACM) support");
            if (Symbols.Cdcacm.Value)
            {
                Symbols.SerialRemovable.Value = true;
                if (!Symbols.CdcacmDisableRxbuf.Value)
                {
                    Symbols.SerialRxdma.Value = true;
                }
                if (!Symbols.CdcacmDisableTxbuf.Value)
                {
                    Symbols.SerialTxdma.Value = true;
                }
            }

            if (Cdcacm.Value)
            {
                CdcacmConsole = this.Config<bool>("CDCACM_CONSOLE")
                    .Prompt("CDC/ACM console device")
                    .Default(false)
                    .Help("Register the USB device as /dev/console so that is will be used\nas the console device.");

                CdcacmHaveEpintin = this.Config<bool>("CDCACM_HAVE_EPINTIN")
                    .Prompt("CDC/ACM have interrupt IN endpoint")
                    .Default(true)
                    .Help("Using the interrupt endpoint as notification element to transmit\nasynchronous event information from device to host.");

                if (CdcacmHaveEpintin.Value)
                {
                    CdcacmIflowcontrol = this.Config<bool>("CDCACM_IFLOWCONTROL")
                        .Prompt("CDC/ACM RTS flow control")
                        .Default(false)
                        .Help("Enable CDC/ACM RTS flow control");
                    if (Symbols.CdcacmIflowcontrol.Value)
                    {
                        Symbols.SerialIflowcontrol.Value = true;
                    }
                }

                if (Symbols.Experimental.Value)
                {
                    CdcacmOflowcontrol = this.Config<bool>("CDCACM_OFLOWCONTROL")
                        .Prompt("CDC/ACM CTS flow control")
                        .Default(false)
                        .Help("Enable CDC/ACM CTS flow control");
                    if (Symbols.CdcacmOflowcontrol.Value)
                    {
                        Symbols.SerialOflowcontrol.Value = true;
                    }
                }

                if (UsbdevComposite.Value)
                {
                    CdcacmComposite = this.Config<bool>("CDCACM_COMPOSITE", isMenu: true)
                        .Prompt("CDC/ACM composite support")
                        .Default(false)
                        .Help("Configure the CDC serial driver as part of a composite driver\n(only if USBDEV_COMPOSITE is also defined)");
                }

                if (!CdcacmComposite.Value)
                {
                    CdcacmEp0maxpacket = this.Config<int>("CDCACM_EP0MAXPACKET")
                        .Prompt("Endpoint 0 max packet size")
                        .Default(64)
                        .Help("Endpoint 0 max packet size. Default 64.");

                    CdcacmEpintin = this.Config<int>("CDCACM_EPINTIN")
                        .Prompt("Interrupt IN endpoint number")
                        .Default(1)
                        .Help("The logical 7-bit address of a hardware endpoint that supports\ninterrupt IN operation.  Default 1.");
                }

                CdcacmEpintinFssize = this.Config<int>("CDCACM_EPINTIN_FSSIZE")
                    .Prompt("Interrupt IN full speed MAXPACKET size")
                    .Default(64)
                    .Help("Max package size for the interrupt IN endpoint if full speed mode.\nDefault 64.");

                if (UsbdevDualspeed.Value)
                {
                    CdcacmEpintinHssize = this.Config<int>("CDCACM_EPINTIN_HSSIZE")
                        .Prompt("Interrupt IN high speed MAXPACKET size")
                        .Default(64)
                        .Help("Max package size for the interrupt IN endpoint if high speed mode.\nDefault 64.");
                }

                if (UsbdevSuperspeed.Value)
                {
                    CdcacmEpintinSssize = this.Config<int>("CDCACM_EPINTIN_SSSIZE")
                        .Prompt("Interrupt IN super speed MAXPACKET size")
                        .Default(64)
                        .Help("Max package size for the interrupt IN endpoint if super speed mode.\nDefault 64.");

                    CdcacmEpintinMaxburst = this.Config<int>("CDCACM_EPINTIN_MAXBURST")
                        .Prompt("Interrupt IN super speed MAXBURST size")
                        .Default(0)
                        .Help("Max burst size for the interrupt IN endpoint if super speed mode.\nDefault 0.");
                }

                if (!CdcacmComposite.Value)
                {
                    CdcacmEpbulkout = this.Config<int>("CDCACM_EPBULKOUT")
                        .Prompt("Bulk OUT endpoint number")
                        .Default(3)
                        .Help("The logical 7-bit address of a hardware endpoint that supports\nbulk OUT operation.  Default: 3");
                }

                CdcacmEpbulkoutFssize = this.Config<int>("CDCACM_EPBULKOUT_FSSIZE")
                    .Prompt("Bulk OUT full speed MAXPACKET size")
                    .Default(64)
                    .Help("Max package size for the bulk OUT endpoint if full speed mode.\nDefault 64.");

                if (UsbdevDualspeed.Value)
                {
                    CdcacmEpbulkoutHssize = this.Config<int>("CDCACM_EPBULKOUT_HSSIZE")
                        .Prompt("Bulk OUT high speed MAXPACKET size")
                        .Default(512)
                        .Help("Max package size for the bulk OUT endpoint if high speed mode.\nDefault 512.");
                }

                if (UsbdevSuperspeed.Value)
                {
                    CdcacmEpbulkoutSssize = this.Config<int>("CDCACM_EPBULKOUT_SSSIZE")
                        .Prompt("Bulk OUT super speed MAXPACKET size")
                        .Default(1024)
                        .Help("Max package size for the bulk OUT endpoint if super speed mode.\nDefault 1024.");

                    CdcacmEpbulkoutMaxburst = this.Config<int>("CDCACM_EPBULKOUT_MAXBURST")
                        .Prompt("Bulk OUT super speed MAXBURST size")
                        .Default(0)
                        .Help("Max burst size for the bulk OUT endpoint if super speed mode.\nDefault 0.");

                    CdcacmEpbulkoutMaxstream = this.Config<int>("CDCACM_EPBULKOUT_MAXSTREAM")
                        .Prompt("Bulk OUT super speed MAXSTREAM size")
                        .Default(0)
                        .Help("Max stream size for the bulk OUT endpoint if super speed mode.\nDefault 0.");
                }

                if (!CdcacmComposite.Value)
                {
                    CdcacmEpbulkin = this.Config<int>("CDCACM_EPBULKIN")
                        .Prompt("Bulk IN endpoint number")
                        .Default(2)
                        .Help("The logical 7-bit address of a hardware endpoint that supports\nbulk IN operation.  Default: 2");
                }

                CdcacmEpbulkinFssize = this.Config<int>("CDCACM_EPBULKIN_FSSIZE")
                    .Prompt("Bulk IN full speed MAXPACKET size")
                    .Default(64)
                    .Help("Max package size for the bulk IN endpoint if full speed mode.\nDefault 64.");

                if (UsbdevDualspeed.Value)
                {
                    CdcacmEpbulkinHssize = this.Config<int>("CDCACM_EPBULKIN_HSSIZE")
                        .Prompt("Bulk IN high speed MAXPACKET size")
                        .Default(512)
                        .Help("Max package size for the bulk IN endpoint if high speed mode.\nDefault 512.");
                }

                if (UsbdevSuperspeed.Value)
                {
                    CdcacmEpbulkinSssize = this.Config<int>("CDCACM_EPBULKIN_SSSIZE")
                        .Prompt("Bulk IN super speed MAXPACKET size")
                        .Default(1024)
                        .Help("Max package size for the bulk IN endpoint if super speed mode.\nDefault 1024.");

                    CdcacmEpbulkinMaxburst = this.Config<int>("CDCACM_EPBULKIN_MAXBURST")
                        .Prompt("Bulk IN super speed MAXBURST size")
                        .Default(0)
                        .Help("Max burst size for the bulk IN endpoint if super speed mode.\nDefault 0.");

                    CdcacmEpbulkinMaxstream = this.Config<int>("CDCACM_EPBULKIN_MAXSTREAM")
                        .Prompt("Bulk IN super speed MAXSTREAM size")
                        .Default(0)
                        .Help("Max stream size for the bulk IN endpoint if super speed mode.\nDefault 0.");
                }

                CdcacmNrdreqs = this.Config<int>("CDCACM_NRDREQS")
                    .Prompt("Number of read requests that can be in flight")
                    .Default(4)
                    .Help("The number of read requests that can be in flight");

                CdcacmNwrreqs = this.Config<int>("CDCACM_NWRREQS")
                    .Prompt("Number of write requests that can be in flight")
                    .Default(4)
                    .Help("The number of write/read requests that can be in flight");

                CdcacmBulkoutReqlen = this.Config<int>("CDCACM_BULKOUT_REQLEN")
                    .Prompt("Size of one read request buffer")
                    .Default(512, when: () => UsbdevDualspeed.Value)
                    .Default(256, when: () => !UsbdevDualspeed.Value)
                    .Help("Read buffer size maybe larger than the maxpacket size. Increasing\nthe buffer size can effectively improve the transmission speed.");

                CdcacmBulkinReqlen = this.Config<int>("CDCACM_BULKIN_REQLEN")
                    .Prompt("Size of one write request buffer")
                    .Default(768, when: () => UsbdevDualspeed.Value)
                    .Default(96, when: () => !UsbdevDualspeed.Value)
                    .Help("Ideally, the BULKOUT request size should *not* be the same size as\nthe maxpacket size.  That is because IN transfers of exactly the\nmaxpacket size will be followed by a NULL packet.  The BULKOUT,\non the other hand, request buffer size is always the same as the\nmaxpacket size.\n\nThere is also no reason from CDCACM_BULKIN_REQLEN to be greater\nthan CDCACM_TXBUFSIZE-1, since a request larger than the TX\nbuffer can never be sent.");

                CdcacmDisableRxbuf = this.Config<bool>("CDCACM_DISABLE_RXBUF")
                    .Prompt("CDC/ACM use usb rx req buf directly")
                    .Default(false)
                    .Help("The interaction between cdcacm and serial uses usb req buf\ndirectly instead of using a separate buffer.");

                if (!CdcacmDisableRxbuf.Value)
                {
                    CdcacmRxbufsize = this.Config<int>("CDCACM_RXBUFSIZE")
                        .Prompt("Receive buffer size")
                        .Default(513, when: () => UsbdevDualspeed.Value)
                        .Default(257, when: () => !UsbdevDualspeed.Value)
                        .Help("Size of the serial receive buffers.  The actual amount of data that\ncan be held in the buffer is this number minus one due to the way\nthat the circular buffer is managed.  So an RX buffer size of 257\nwill hold four full-speed, 64 byte packets; a buffer size of 513\nwill hold one high-speed, 512 byte packet.");
                }

                CdcacmDisableTxbuf = this.Config<bool>("CDCACM_DISABLE_TXBUF")
                    .Prompt("CDC/ACM use usb tx req buf directly")
                    .Default(false)
                    .Help("The interaction between cdcacm and serial uses usb req buf\ndirectly instead of using a separate buffer.");

                if (!CdcacmDisableTxbuf.Value)
                {
                    CdcacmTxbufsize = this.Config<int>("CDCACM_TXBUFSIZE")
                        .Prompt("Transmit buffer size")
                        .Default(769, when: () => UsbdevDualspeed.Value)
                        .Default(193, when: () => !UsbdevDualspeed.Value)
                        .Help("Size of the serial transmit buffers.  The actual amount of data that\ncan be held in the buffer is this number minus one due to the way\nthat the circular buffer is managed.  So a TX buffer size of 769\nwill hold one request of size 768; a buffer size of 193 will hold\ntwo requests of size 96 bytes.");
                }

                if (!CdcacmComposite.Value)
                {
                    CdcacmVendorid = this.Config<Hex>("CDCACM_VENDORID")
                        .Prompt("Vendor ID")
                        .Default(static () => RuleValue.From("0x0525"))
                        .Help("The vendor ID code/string.  Default 0x0525 and \"NuttX\"\n0x0525 is the Netchip vendor and should not be used in any\nproducts.  This default VID was selected for compatibility with\nthe Linux CDC ACM default VID.");

                    CdcacmProductid = this.Config<Hex>("CDCACM_PRODUCTID")
                        .Prompt("Product ID")
                        .Default(static () => RuleValue.From("0xa4a7"))
                        .Help("The product ID code/string. Default 0xa4a7 and \"CDC/ACM Serial\"\n0xa4a7 was selected for compatibility with the Linux CDC ACM\ndefault PID.");

                    CdcacmVendorstr = this.Config<string>("CDCACM_VENDORSTR")
                        .Prompt("Vendor string")
                        .Default("NuttX");

                    CdcacmProductstr = this.Config<string>("CDCACM_PRODUCTSTR")
                        .Prompt("Product string")
                        .Default("CDC/ACM Serial");
                }
            }

            Usbadb = this.Config<bool>("USBADB", isMenu: true)
                .Prompt("USB Android Debug Bridge (ADB) support")
                .Default(false)
                .Help("Enables USB Android Debug Bridge (ADB) support");
            if (Symbols.Usbadb.Value)
            {
                Symbols.UsbdevFs.Value = true;
            }

            if (Usbadb.Value)
            {
                Usbfastboot = this.Config<bool>("USBFASTBOOT")
                    .Prompt("USB Android Debug Bridge (FASTBOOT) support")
                    .Default(false)
                    .Help("Enables USB Android Debug Bridge (FASTBOOT) support");

                if (UsbdevComposite.Value)
                {
                    UsbadbComposite = this.Config<bool>("USBADB_COMPOSITE", isMenu: true)
                        .Prompt("USBADB composite support")
                        .Default(false)
                        .Help("Configure the ADB driver as part of a composite driver\n(only if USBDEV_COMPOSITE is also defined)");
                }

                if (!UsbadbComposite.Value)
                {
                    UsbadbEp0maxpacket = this.Config<int>("USBADB_EP0MAXPACKET")
                        .Prompt("Endpoint 0 max packet size")
                        .Default(64)
                        .Help("Endpoint 0 max packet size. Default 64.");

                    UsbadbEpbulkout = this.Config<int>("USBADB_EPBULKOUT")
                        .Prompt("Bulk OUT endpoint number")
                        .Default(1)
                        .Help("The logical 7-bit address of a hardware endpoint that supports\nbulk OUT operation.  Default: 3");

                    UsbadbEpbulkin = this.Config<int>("USBADB_EPBULKIN")
                        .Prompt("Bulk IN endpoint number")
                        .Default(2)
                        .Help("The logical 7-bit address of a hardware endpoint that supports\nbulk IN operation.  Default: 2");
                }

                UsbadbEpbulkoutFssize = this.Config<int>("USBADB_EPBULKOUT_FSSIZE")
                    .Prompt("Bulk OUT full speed MAXPACKET size")
                    .Default(64)
                    .Help("Max package size for the bulk OUT endpoint if full speed mode.\nDefault 64.");

                if (UsbdevDualspeed.Value)
                {
                    UsbadbEpbulkoutHssize = this.Config<int>("USBADB_EPBULKOUT_HSSIZE")
                        .Prompt("Bulk OUT high speed MAXPACKET size")
                        .Default(512)
                        .Help("Max package size for the bulk OUT endpoint if high speed mode.\nDefault 512.");
                }

                if (UsbdevSuperspeed.Value)
                {
                    UsbadbEpbulkoutSssize = this.Config<int>("USBADB_EPBULKOUT_SSSIZE")
                        .Prompt("Bulk OUT super speed MAXPACKET size")
                        .Default(1024)
                        .Help("Max package size for the bulk OUT endpoint if super speed mode.\nDefault 1024.");

                    UsbadbEpbulkoutMaxburst = this.Config<int>("USBADB_EPBULKOUT_MAXBURST")
                        .Prompt("Bulk OUT super speed MAXBURST size")
                        .Default(0)
                        .Help("Max burst size for the bulk OUT endpoint if super speed mode.\nDefault 0.");

                    UsbadbEpbulkoutMaxstream = this.Config<int>("USBADB_EPBULKOUT_MAXSTREAM")
                        .Prompt("Bulk OUT super speed MAXBSTREAM size")
                        .Default(0)
                        .Help("Max stream size for the bulk OUT endpoint if super speed mode.\nDefault 0.");
                }

                UsbadbEpbulkinFssize = this.Config<int>("USBADB_EPBULKIN_FSSIZE")
                    .Prompt("Bulk IN full speed MAXPACKET size")
                    .Default(64)
                    .Help("Max package size for the bulk IN endpoint if full speed mode.\nDefault 64.");

                if (UsbdevDualspeed.Value)
                {
                    UsbadbEpbulkinHssize = this.Config<int>("USBADB_EPBULKIN_HSSIZE")
                        .Prompt("Bulk IN high speed MAXPACKET size")
                        .Default(512)
                        .Help("Max package size for the bulk IN endpoint if high speed mode.\nDefault 512.");
                }

                if (UsbdevSuperspeed.Value)
                {
                    UsbadbEpbulkinSssize = this.Config<int>("USBADB_EPBULKIN_SSSIZE")
                        .Prompt("Bulk IN super speed MAXPACKET size")
                        .Default(1024)
                        .Help("Max package size for the bulk IN endpoint if super speed mode.\nDefault 1024.");

                    UsbadbEpbulkinMaxburst = this.Config<int>("USBADB_EPBULKIN_MAXBURST")
                        .Prompt("Bulk IN super speed MAXBURST size")
                        .Default(0)
                        .Help("Max burst size for the bulk IN endpoint if super speed mode.\nDefault 0.");

                    UsbadbEpbulkinMaxstream = this.Config<int>("USBADB_EPBULKIN_MAXSTREAM")
                        .Prompt("Bulk IN super speed MAXBSTREAM size")
                        .Default(0)
                        .Help("Max stream size for the bulk IN endpoint if super speed mode.\nDefault 0.");
                }

                UsbadbNrdreqs = this.Config<int>("USBADB_NRDREQS")
                    .Prompt("Number of read requests that can be in flight")
                    .Default(4)
                    .Help("The number of read requests that can be in flight");

                UsbadbNwrreqs = this.Config<int>("USBADB_NWRREQS")
                    .Prompt("Number of write requests that can be in flight")
                    .Default(4)
                    .Help("The number of write/read requests that can be in flight");

                if (!UsbadbComposite.Value)
                {
                    UsbadbVendorid = this.Config<Hex>("USBADB_VENDORID")
                        .Prompt("Vendor ID")
                        .Default(static () => RuleValue.From("0x18d1"))
                        .Help("The vendor ID code/string. Default is Google Inc.");

                    UsbadbProductid = this.Config<Hex>("USBADB_PRODUCTID")
                        .Prompt("Product ID")
                        .Default(static () => RuleValue.From("0x4e11"))
                        .Help("The product ID code/string. Default is Nexus One.");

                    UsbadbVendorstr = this.Config<string>("USBADB_VENDORSTR")
                        .Prompt("Vendor string")
                        .Default("NuttX");

                    UsbadbProductstr = this.Config<string>("USBADB_PRODUCTSTR")
                        .Prompt("Product string")
                        .Default("Debug Bridge");

                    if (!Symbols.BoardUsbdevSerialstr.Value)
                    {
                        UsbadbSerialstr = this.Config<string>("USBADB_SERIALSTR")
                            .Prompt("Serial string")
                            .Default("1234");
                    }
                }

                UsbadbConfigstr = this.Config<string>("USBADB_CONFIGSTR")
                    .Prompt("Configuration descriptor string")
                    .Default("ADB Config");

                UsbadbInterfacestr = this.Config<string>("USBADB_INTERFACESTR")
                    .Prompt("Interface descriptor string")
                    .Default("ADB Interface");
            }

            if (Usbdev.Value)
            {
                Usbuvc = this.Config<bool>("USBUVC", isMenu: true)
                    .Prompt("USB Video Class (UVC) gadget support")
                    .Default(false)
                    .Help("Enables USB Video Class (UVC) gadget device support.\nThe device appears as a USB webcam to the host.");
            }

            if (Usbuvc.Value)
            {
                if (UsbdevComposite.Value)
                {
                    UsbuvcComposite = this.Config<bool>("USBUVC_COMPOSITE")
                        .Prompt("UVC composite support")
                        .Default(false)
                        .Help("Configure the UVC driver as part of a composite USB device.\nWhen enabled, the UVC gadget can be combined with other USB\nclass drivers (e.g., CDC/ACM) in a single composite device.");
                }

                if (!UsbuvcComposite.Value)
                {
                    UsbuvcEpbulkin = this.Config<int>("USBUVC_EPBULKIN")
                        .Prompt("Bulk IN endpoint number")
                        .Default(1);

                    UsbuvcEp0maxpacket = this.Config<int>("USBUVC_EP0MAXPACKET")
                        .Prompt("Max packet size for EP0")
                        .Default(64);
                }

                UsbuvcEpbulkinFssize = this.Config<int>("USBUVC_EPBULKIN_FSSIZE")
                    .Prompt("Bulk IN full-speed max packet size")
                    .Default(64);

                UsbuvcNwrreqs = this.Config<int>("USBUVC_NWRREQS")
                    .Prompt("Number of write requests")
                    .Default(4);

                UsbuvcNpollwaiters = this.Config<int>("USBUVC_NPOLLWAITERS")
                    .Prompt("Number of poll waiters")
                    .Default(2);
            }

            Usbmsc = this.Config<bool>("USBMSC", isMenu: true)
                .Prompt("USB Mass storage class device")
                .Default(false)
                .Help("References:\n\"Universal Serial Bus Mass Storage Class, Specification Overview,\"\nRevision 1.2,  USB Implementer's Forum, June 23, 2003.\n\n\"Universal Serial Bus Mass Storage Class, Bulk-Only Transport,\"\nRevision 1.0, USB Implementer's Forum, September 31, 1999.\n\n\"SCSI Primary Commands - 3 (SPC-3),\"  American National Standard\nfor Information Technology, May 4, 2005\n\n\"SCSI Primary Commands - 4 (SPC-4),\"  American National Standard\nfor Information Technology, July 19, 2008\n\n\"SCSI Block Commands -2 (SBC-2),\" American National Standard\nfor Information Technology, November 13, 2004\n\n\"SCSI Multimedia Commands - 3 (MMC-3),\"  American National Standard\nfor Information Technology, November 12, 2001");

            if (Usbmsc.Value)
            {
                if (UsbdevComposite.Value)
                {
                    UsbmscComposite = this.Config<bool>("USBMSC_COMPOSITE")
                        .Prompt("Mass storage composite support")
                        .Default(false)
                        .Help("Configure the mass storage driver as part of a composite driver\n(only if USBDEV_COMPOSITE is also defined)");
                }

                if (!UsbmscComposite.Value)
                {
                    UsbmscEp0maxpacket = this.Config<int>("USBMSC_EP0MAXPACKET")
                        .Prompt("Max packet size for endpoint 0")
                        .Default(64)
                        .Help("Max packet size for endpoint 0");

                    UsbmscEpbulkout = this.Config<int>("USBMSC_EPBULKOUT")
                        .Prompt("Bulk OUT endpoint number")
                        .Default(2)
                        .Help("The logical 7-bit address of a hardware endpoints that support\nbulk OUT and IN operations");

                    UsbmscEpbulkin = this.Config<int>("USBMSC_EPBULKIN")
                        .Prompt("Bulk IN endpoint number")
                        .Default(3)
                        .Help("The logical 7-bit address of a hardware endpoints that support\nbulk OUT and IN operations");
                }

                UsbmscNwrreqs = this.Config<int>("USBMSC_NWRREQS")
                    .Prompt("The number of write requests that can be in flight")
                    .Default(4)
                    .Help("The number of write/read requests that can be in flight");

                UsbmscNrdreqs = this.Config<int>("USBMSC_NRDREQS")
                    .Prompt("The number of read requests that can be in flight")
                    .Default(4)
                    .Help("The number of write/read requests that can be in flight");

                UsbmscWrmultiple = this.Config<bool>("USBMSC_WRMULTIPLE")
                    .Prompt("Write multiple blocks at once if possible")
                    .Default(false)
                    .Help("Store multiple blocks and write them in a single request.  This\nspeeds up the writing significantly with eMMC devices, for example,\nbecause writing 512 bytes may be as fast as writing the complete\nSUPER_PAGE_SIZE (see extended CSD [225] bits 0-3), which may be up\nto 64Kb.  Real-life example with different block sizes, using the\ndd command with argument bs=512, bs=8k (USBMSC_NWRREQS = 4, and 16):\n512b: 470 kb/s, 8k: 5.3 Mb/s.  This is more than a tenfold increase\nin the throughput.  Without this option enabled, the block driver's\nblock size is always used, which is usually 512 bytes.");

                UsbmscBulkinreqlen = this.Config<int>("USBMSC_BULKINREQLEN")
                    .Prompt("Bulk IN request size")
                    .Default(512, when: () => UsbdevDualspeed.Value)
                    .Default(64, when: () => !UsbdevDualspeed.Value)
                    .Help("The size of the buffer in each WRITE request.  This value should to be\nat least as large as the endpoint maxpacket size .  Most DCDs can divide\na large request buffer down and enqueue the smaller, outgoing packets\nfor better performance.  So, ideally, the size of write request buffer\nshould be the size of one block device sector which is, often, 512\nbytes.  The default, however, is the minimum size of 512 or 64 bytes\n(depending upon if dual speed operation is supported or not).");

                UsbmscBulkoutreqlen = this.Config<int>("USBMSC_BULKOUTREQLEN")
                    .Prompt("Bulk OUT request size")
                    .Default(512, when: () => UsbdevDualspeed.Value)
                    .Default(64, when: () => !UsbdevDualspeed.Value)
                    .Help("The size of the buffer in each READ request.  This value should to be\nat least as large as the endpoint maxpacket size.  Most DCDs will return\nthe completed READ request to the caller as each packet is received.\nTherefore, there is no benefit in increasing the size of this buffer\nbeyond the maximum size of one packet.  Default:  512 or 64 bytes\n(depending upon if dual speed operation is supported or not).");

                if (UsbmscComposite.Value)
                {
                    UsbmscIfnobase = this.Config<int>("USBMSC_IFNOBASE")
                        .Prompt("Mass storage interface number")
                        .Default(0)
                        .Help("With composite USB drivers, the interface is not guaranteed to be zero\nbut rather, may vary according to the order in which the devices are\ndeclared in the board_composite_connect() -function. This function may\nbe found in the corresponding board file. This index number may need to\nbe adjusted to match the proper interface number.");
                }

                if (!UsbmscComposite.Value)
                {
                    UsbmscVendorid = this.Config<Hex>("USBMSC_VENDORID")
                        .Prompt("Mass storage Vendor ID")
                        .Default(static () => RuleValue.From("0x584e"))
                        .Help("The vendor ID (VID).  The value here is bogus.  You should not use\nit in any commercial products!  You must go through the proper\nchannels to request a vendor ID for your company if you do not\nalready have one!");

                    UsbmscVendorstr = this.Config<string>("USBMSC_VENDORSTR")
                        .Prompt("Mass storage vendor string")
                        .Default("NuttX")
                        .Help("The vendor ID code/string");

                    UsbmscProductid = this.Config<Hex>("USBMSC_PRODUCTID")
                        .Prompt("Mass storage Product ID")
                        .Default(static () => RuleValue.From("0x5342"))
                        .Help("The product ID (PID).");

                    UsbmscProductstr = this.Config<string>("USBMSC_PRODUCTSTR")
                        .Prompt("Mass storage product string")
                        .Default("Mass Storage");
                }

                UsbmscVersionno = this.Config<Hex>("USBMSC_VERSIONNO")
                    .Prompt("USB MSC Version Number")
                    .Default(static () => RuleValue.From("0x399"));

                UsbmscRemovable = this.Config<bool>("USBMSC_REMOVABLE")
                    .Prompt("Mass storage removable")
                    .Default(false)
                    .Help("Select if the media is removable\nUSB Composite Device Configuration");

                UsbmscScsiPrio = this.Config<int>("USBMSC_SCSI_PRIO")
                    .Prompt("USBMSC SCSI daemon priority")
                    .Default(128)
                    .Help("Priority of the SCSI kernel thread.  This must be a relatively high\npriority so that the SCSI daemon can be response to USB block driver\naccesses.");

                UsbmscScsiStacksize = this.Config<int>("USBMSC_SCSI_STACKSIZE")
                    .Prompt("USBMSC SCSI daemon stack size")
                    .Default(static () => Symbols.DefaultTaskStacksize.Raw)
                    .Help("Stack size used with the SCSI kernel thread.  The default value\nis not tuned.");

                UsbmscNotStallBulkep = this.Config<bool>("USBMSC_NOT_STALL_BULKEP")
                    .Prompt("Not stall USBMSC bulk endpoints for workaround")
                    .Default(false)
                    .Help("Not stall USBMSC bulk endpoints in some conditions.\nBecause RP2040 usbdev driver cannot handle stalling/resuming bulk\nendpoints well, this workaround is required.");
            }

            Rndis = this.Config<bool>("RNDIS", isMenu: true)
                .Prompt("RNDIS Ethernet-over-USB")
                .Default(false)
                .Help("References:\n- \"MS-RNDIS: Remote Network Driver Interface Specification (RNDIS)\n   Protocol\"\n- \"Remote NDIS To USB Mapping\"\n\nThis option may required CONFIG_NETDEV_LATEINIT=y otherwise, the\npower-up initialization may call the non-existent xxx_netinitialize().\nThis option is not automatically selected because it may be that\nyou have an additional network device that requires the early\nxxx_netinitialize() call.");

            if (Rndis.Value)
            {
                RndisNwrreqs = this.Config<int>("RNDIS_NWRREQS")
                    .Prompt("The number of write requests that can be in flight")
                    .Default(4, when: static () => Symbols.NetTcpWriteBuffers.Value)
                    .Default(2, when: static () => !Symbols.NetTcpWriteBuffers.Value)
                    .Help("The number of write/read requests that can be in flight");

                if (UsbdevComposite.Value)
                {
                    RndisComposite = this.Config<bool>("RNDIS_COMPOSITE")
                        .Prompt("RNDIS composite support")
                        .Default(false)
                        .Help("Configure the RNDIS driver as part of a composite driver\n(only if USBDEV_COMPOSITE is also defined)");
                }

                if (!RndisComposite.Value)
                {
                    RndisVendorid = this.Config<Hex>("RNDIS_VENDORID")
                        .Prompt("RNDIS Vendor ID")
                        .Default(static () => RuleValue.From("0x584e"))
                        .Help("The vendor ID (VID).  The value here is bogus.  You should not use\nit in any commercial products!  You must go through the proper\nchannels to request a vendor ID for your company if you do not\nalready have one!");

                    RndisVendorstr = this.Config<string>("RNDIS_VENDORSTR")
                        .Prompt("RNDIS vendor string")
                        .Default("NuttX")
                        .Help("The vendor ID code/string");

                    RndisProductid = this.Config<Hex>("RNDIS_PRODUCTID")
                        .Prompt("RNDIS Product ID")
                        .Default(static () => RuleValue.From("0x5342"))
                        .Help("The product ID (PID).");

                    RndisProductstr = this.Config<string>("RNDIS_PRODUCTSTR")
                        .Prompt("RNDIS product string")
                        .Default("RNDIS gadget");

                    if (!Symbols.BoardUsbdevSerialstr.Value)
                    {
                        RndisSerialstr = this.Config<string>("RNDIS_SERIALSTR")
                            .Prompt("RNDIS serial string")
                            .Default("1234");
                    }

                    RndisVersionno = this.Config<Hex>("RNDIS_VERSIONNO")
                        .Prompt("RNDIS Version Number")
                        .Default(static () => RuleValue.From("0x0001"));

                    RndisEpbulkin = this.Config<int>("RNDIS_EPBULKIN")
                        .Prompt("RNDIS bulk in endpoint number")
                        .Default(1);

                    RndisEpbulkout = this.Config<int>("RNDIS_EPBULKOUT")
                        .Prompt("RNDIS bulk out endpoint number")
                        .Default(2);

                    RndisEpintin = this.Config<int>("RNDIS_EPINTIN")
                        .Prompt("RNDIS interrupt in endpoint number")
                        .Default(3);
                }
            }

            Dfu = this.Config<bool>("DFU", isMenu: true)
                .Prompt("DFU Device Firmware Upgrade")
                .Default(false)
                .Help("References:\n  - \"Universal Serial Bus Device Class Specification for Device\n     Firmware Upgrade, Version 1.1, Aug 5, 2004\"\n\nThis driver implements the application-part of DFU protocol. It enables\na host application to send DFU_DETACH request and to cause the device\nto reboot into a bootloader mode.");

            if (Dfu.Value)
            {
                if (CompositeMsftOsDescriptors.Value)
                {
                    DfuMsftOsDescriptors = this.Config<bool>("DFU_MSFT_OS_DESCRIPTORS")
                        .Prompt("Microsoft OS descriptor support")
                        .Default(false)
                        .Help("Enabling this option will cause the DFU driver to return \"WINUSB\" as\nthe compatible ID of the DFU interface. This will automatically load\nthe appropriate driver for use with e.g. libusb and dfu-util.\nNote that as of 2018 there are some issues with libusb and\ncomposite devices, you may need a patched version:\nhttps://sourceforge.net/p/libusb/mailman/message/36304399/");
                }

                DfuInterfaceName = this.Config<string>("DFU_INTERFACE_NAME")
                    .Prompt("DFU interface string")
                    .Default("DFU interface")
                    .Help("String to assign as a name for the DFU interface.");

                if (DfuMsftOsDescriptors.Value)
                {
                    DfuInterfaceGuid = this.Config<string>("DFU_INTERFACE_GUID")
                        .Prompt("DFU interface GUID")
                        .Default("{8FE6D4D7-49DD-41E7-9486-49AFC6BFE475}")
                        .Help("DeviceInterfaceGUID to use for DFU interface in Microsoft OS descriptors.\nActual value does not matter for libusb, but if using WinUSB API directly\nyou can request your device by this GUID.");
                }
            }

            NetCdcecm = this.Config<bool>("NET_CDCECM", isMenu: true)
                .Prompt("CDC-ECM Ethernet-over-USB")
                .Default(false)
                .Help("References:\n- \"Universal Serial Bus - Communications Class - Subclass\n   Specification for Ethernet Control Model Devices,\n   Revision 1.2, February 9, 2007\"\n\nThis option may require CONFIG_NETDEV_LATEINIT=y, otherwise the\npower-up initialization may call the non-existent xxx_netinitialize().\nThis option is not automatically selected because it may be that\nyou have an additional network device that requires the early\nxxx_netinitialize() call.");
            if (Symbols.NetCdcecm.Value)
            {
                Symbols.Netdevices.Value = true;
                Symbols.Net.Value = true;
                Symbols.NetEthernet.Value = true;
            }

            if (NetCdcecm.Value)
            {
                if (UsbdevComposite.Value)
                {
                    CdcecmComposite = this.Config<bool>("CDCECM_COMPOSITE", isMenu: true)
                        .Prompt("CDC/ECM composite support")
                        .Default(false)
                        .Help("Configure the CDC Ethernet Control Model driver as part of a\ncomposite driver (only if USBDEV_COMPOSITE is also defined)");
                }

                if (!CdcecmComposite.Value)
                {
                    CdcecmEp0maxpacket = this.Config<int>("CDCECM_EP0MAXPACKET")
                        .Prompt("Endpoint 0 max packet size")
                        .Default(64)
                        .Help("Endpoint 0 max packet size. Default 64.");

                    CdcecmEpintin = this.Config<int>("CDCECM_EPINTIN")
                        .Prompt("Interrupt IN endpoint number")
                        .Default(1)
                        .Help("The logical 7-bit address of a hardware endpoint that supports\ninterrupt IN operation.  Default 1.");
                }

                CdcecmEpintinFssize = this.Config<int>("CDCECM_EPINTIN_FSSIZE")
                    .Prompt("Interrupt IN full speed MAXPACKET size")
                    .Default(16)
                    .Help("Max package size for the interrupt IN endpoint if full speed mode.\nDefault 16.");

                if (UsbdevDualspeed.Value)
                {
                    CdcecmEpintinHssize = this.Config<int>("CDCECM_EPINTIN_HSSIZE")
                        .Prompt("Interrupt IN high speed MAXPACKET size")
                        .Default(64)
                        .Help("Max package size for the interrupt IN endpoint if high speed mode.\nDefault 64.");
                }

                if (UsbdevSuperspeed.Value)
                {
                    CdcecmEpintinSssize = this.Config<int>("CDCECM_EPINTIN_SSSIZE")
                        .Prompt("Interrupt IN super speed MAXPACKET size")
                        .Default(64)
                        .Help("Max package size for the interrupt IN endpoint if super speed mode.\nDefault 64.");

                    CdcecmEpintinMaxburst = this.Config<int>("CDCECM_EPINTIN_MAXBURST")
                        .Prompt("Interrupt IN super speed MAXBURST size")
                        .Default(0)
                        .Help("Max burst size for the interrupt IN endpoint if super speed mode.\nDefault 0.");
                }

                if (!CdcecmComposite.Value)
                {
                    CdcecmEpbulkout = this.Config<int>("CDCECM_EPBULKOUT")
                        .Prompt("Bulk OUT endpoint number")
                        .Default(5)
                        .Help("The logical 7-bit address of a hardware endpoint that supports\nbulk OUT operation.  Default: 5");
                }

                CdcecmEpbulkoutFssize = this.Config<int>("CDCECM_EPBULKOUT_FSSIZE")
                    .Prompt("Bulk OUT full speed MAXPACKET size")
                    .Default(64)
                    .Help("Max package size for the bulk OUT endpoint if full speed mode.\nDefault 64.");

                if (UsbdevDualspeed.Value)
                {
                    CdcecmEpbulkoutHssize = this.Config<int>("CDCECM_EPBULKOUT_HSSIZE")
                        .Prompt("Bulk OUT high speed MAXPACKET size")
                        .Default(512)
                        .Help("Max package size for the bulk OUT endpoint if high speed mode.\nDefault 512.");
                }

                if (UsbdevSuperspeed.Value)
                {
                    CdcecmEpbulkoutSssize = this.Config<int>("CDCECM_EPBULKOUT_SSSIZE")
                        .Prompt("Bulk OUT super speed MAXPACKET size")
                        .Default(1024)
                        .Help("Max package size for the bulk OUT endpoint if super speed mode.\nDefault 1024.");

                    CdcecmEpbulkoutMaxburst = this.Config<int>("CDCECM_EPBULKOUT_MAXBURST")
                        .Prompt("Bulk OUT super speed MAXBURST size")
                        .Default(0)
                        .Help("Max burst size for the bulk OUT endpoint if super speed mode.\nDefault 0.");

                    CdcecmEpbulkoutMaxstream = this.Config<int>("CDCECM_EPBULKOUT_MAXSTREAM")
                        .Prompt("Bulk OUT super speed MAXSTREAM size")
                        .Default(0)
                        .Help("Max stream size for the bulk OUT endpoint if super speed mode.\nDefault 0.");
                }

                if (!CdcecmComposite.Value)
                {
                    CdcecmEpbulkin = this.Config<int>("CDCECM_EPBULKIN")
                        .Prompt("Bulk IN endpoint number")
                        .Default(2)
                        .Help("The logical 7-bit address of a hardware endpoint that supports\nbulk IN operation.  Default: 2");
                }

                CdcecmEpbulkinFssize = this.Config<int>("CDCECM_EPBULKIN_FSSIZE")
                    .Prompt("Bulk IN full speed MAXPACKET size")
                    .Default(64)
                    .Help("Max package size for the bulk IN endpoint if full speed mode.\nDefault 64.");

                if (UsbdevDualspeed.Value)
                {
                    CdcecmEpbulkinHssize = this.Config<int>("CDCECM_EPBULKIN_HSSIZE")
                        .Prompt("Bulk IN high speed MAXPACKET size")
                        .Default(512)
                        .Help("Max package size for the bulk IN endpoint if high speed mode.\nDefault 512.");
                }

                if (UsbdevSuperspeed.Value)
                {
                    CdcecmEpbulkinSssize = this.Config<int>("CDCECM_EPBULKIN_SSSIZE")
                        .Prompt("Bulk IN super speed MAXPACKET size")
                        .Default(1024)
                        .Help("Max package size for the bulk IN endpoint if super speed mode.\nDefault 1024.");

                    CdcecmEpbulkinMaxburst = this.Config<int>("CDCECM_EPBULKIN_MAXBURST")
                        .Prompt("Bulk IN super speed MAXBURST size")
                        .Default(0)
                        .Help("Max burst size for the bulk IN endpoint if super speed mode.\nDefault 0.");

                    CdcecmEpbulkinMaxstream = this.Config<int>("CDCECM_EPBULKIN_MAXSTREAM")
                        .Prompt("Bulk IN super speed MAXSTREAM size")
                        .Default(0)
                        .Help("Max stream size for the bulk IN endpoint if super speed mode.\nDefault 0.");
                }

                if (!CdcecmComposite.Value)
                {
                    CdcecmVendorid = this.Config<Hex>("CDCECM_VENDORID")
                        .Prompt("Vendor ID")
                        .Default(static () => RuleValue.From("0x0525"))
                        .Help("The vendor ID code/string.  Default 0x0525 and \"NuttX\"\n0x0525 is the Netchip vendor and should not be used in any\nproducts.  This default VID was selected for compatibility with\nthe Linux CDC ECM default VID.");

                    CdcecmProductid = this.Config<Hex>("CDCECM_PRODUCTID")
                        .Prompt("Product ID")
                        .Default(static () => RuleValue.From("0xa4a2"))
                        .Help("The product ID code/string. Default 0xa4a2 and \"CDC/ECM Ethernet\"\n0xa4a2 was selected for compatibility with the Linux CDC ECM\ndefault PID.");

                    CdcecmVendorstr = this.Config<string>("CDCECM_VENDORSTR")
                        .Prompt("Vendor string")
                        .Default("NuttX");

                    CdcecmProductstr = this.Config<string>("CDCECM_PRODUCTSTR")
                        .Prompt("Product string")
                        .Default("CDC/ECM Ethernet");
                }
            }

            if (Symbols.SchedWorkqueue.Value)
            {
                if (Symbols.Netdevices.Value)
                {
                    if (Symbols.Net.Value)
                    {
                        if (Symbols.NetEthernet.Value)
                        {
                            NetCdcncm = this.Config<bool>("NET_CDCNCM", isMenu: true)
                                .Prompt("CDC-NCM Ethernet-over-USB")
                                .Default(false)
                                .Help("References:\n- \"Universal Serial Bus - Communications Class - Subclass\n   Specification for Ethernet Control Model Devices,\n   Revision 1.2, February 9, 2007\"\n\nThis option may require CONFIG_NETDEV_LATEINIT=y, otherwise the\npower-up initialization may call the non-existent xxx_netinitialize().\nThis option is not automatically selected because it may be that\nyou have an additional network device that requires the early\nxxx_netinitialize() call.");
                        }
                    }
                }
            }

            if (NetCdcncm.Value)
            {
                NetCdcmbim = this.Config<bool>("NET_CDCMBIM")
                    .Prompt("CDC-MBIM Ethernet-over-USB")
                    .Default(false)
                    .Help("This option may require CONFIG_NETDEV_LATEINIT=y, otherwise the\npower-up initialization may call the non-existent xxx_netinitialize().\nThis option is not automatically selected because it may be that\nyou have an additional network device that requires the early\nxxx_netinitialize() call.");

                if (UsbdevComposite.Value)
                {
                    CdcncmComposite = this.Config<bool>("CDCNCM_COMPOSITE", isMenu: true)
                        .Prompt("CDC/NCM composite support")
                        .Default(false)
                        .Help("Configure the CDC Ethernet Control Model driver as part of a\ncomposite driver (only if USBDEV_COMPOSITE is also defined)");
                }

                if (!CdcncmComposite.Value)
                {
                    CdcncmEp0maxpacket = this.Config<int>("CDCNCM_EP0MAXPACKET")
                        .Prompt("Endpoint 0 max packet size")
                        .Default(64)
                        .Help("Endpoint 0 max packet size. Default 64.");

                    CdcncmEpintin = this.Config<int>("CDCNCM_EPINTIN")
                        .Prompt("Interrupt IN endpoint number")
                        .Default(1)
                        .Help("The logical 7-bit address of a hardware endpoint that supports\ninterrupt IN operation.  Default 1.");
                }

                CdcncmEpintinFssize = this.Config<int>("CDCNCM_EPINTIN_FSSIZE")
                    .Prompt("Interrupt IN full speed MAXPACKET size")
                    .Default(16)
                    .Help("Max package size for the interrupt IN endpoint if full speed mode.\nDefault 16.");

                if (UsbdevDualspeed.Value)
                {
                    CdcncmEpintinHssize = this.Config<int>("CDCNCM_EPINTIN_HSSIZE")
                        .Prompt("Interrupt IN high speed MAXPACKET size")
                        .Default(64)
                        .Help("Max package size for the interrupt IN endpoint if high speed mode.\nDefault 64.");
                }

                if (UsbdevSuperspeed.Value)
                {
                    CdcncmEpintinSssize = this.Config<int>("CDCNCM_EPINTIN_SSSIZE")
                        .Prompt("Interrupt IN super speed MAXPACKET size")
                        .Default(64)
                        .Help("Max package size for the interrupt IN endpoint if super speed mode.\nDefault 64.");

                    CdcncmEpintinMaxburst = this.Config<int>("CDCNCM_EPINTIN_MAXBURST")
                        .Prompt("Interrupt IN super speed MAXBURST size")
                        .Default(0)
                        .Help("Max burst size for the interrupt IN endpoint if super speed mode.\nDefault 0.");
                }

                if (!CdcncmComposite.Value)
                {
                    CdcncmEpbulkout = this.Config<int>("CDCNCM_EPBULKOUT")
                        .Prompt("Bulk OUT endpoint number")
                        .Default(5)
                        .Help("The logical 7-bit address of a hardware endpoint that supports\nbulk OUT operation.  Default: 5");
                }

                CdcncmEpbulkoutFssize = this.Config<int>("CDCNCM_EPBULKOUT_FSSIZE")
                    .Prompt("Bulk OUT full speed MAXPACKET size")
                    .Default(64)
                    .Help("Max package size for the bulk OUT endpoint if full speed mode.\nDefault 64.");

                if (UsbdevDualspeed.Value)
                {
                    CdcncmEpbulkoutHssize = this.Config<int>("CDCNCM_EPBULKOUT_HSSIZE")
                        .Prompt("Bulk OUT high speed MAXPACKET size")
                        .Default(512)
                        .Help("Max package size for the bulk OUT endpoint if high speed mode.\nDefault 512.");
                }

                if (UsbdevSuperspeed.Value)
                {
                    CdcncmEpbulkoutSssize = this.Config<int>("CDCNCM_EPBULKOUT_SSSIZE")
                        .Prompt("Bulk OUT super speed MAXPACKET size")
                        .Default(1024)
                        .Help("Max package size for the bulk OUT endpoint if super speed mode.\nDefault 1024.");

                    CdcncmEpbulkoutMaxburst = this.Config<int>("CDCNCM_EPBULKOUT_MAXBURST")
                        .Prompt("Bulk OUT super speed MAXBURST size")
                        .Default(0)
                        .Help("Max burst size for the bulk OUT endpoint if super speed mode.\nDefault 0.");

                    CdcncmEpbulkoutMaxstream = this.Config<int>("CDCNCM_EPBULKOUT_MAXSTREAM")
                        .Prompt("Bulk OUT super speed MAXSTREAM size")
                        .Default(0)
                        .Help("Max stream size for the bulk OUT endpoint if super speed mode.\nDefault 0.");
                }

                if (!CdcncmComposite.Value)
                {
                    CdcncmEpbulkin = this.Config<int>("CDCNCM_EPBULKIN")
                        .Prompt("Bulk IN endpoint number")
                        .Default(2)
                        .Help("The logical 7-bit address of a hardware endpoint that supports\nbulk IN operation.  Default: 2");
                }

                CdcncmEpbulkinFssize = this.Config<int>("CDCNCM_EPBULKIN_FSSIZE")
                    .Prompt("Bulk IN full speed MAXPACKET size")
                    .Default(64)
                    .Help("Max package size for the bulk IN endpoint if full speed mode.\nDefault 64.");

                if (UsbdevDualspeed.Value)
                {
                    CdcncmEpbulkinHssize = this.Config<int>("CDCNCM_EPBULKIN_HSSIZE")
                        .Prompt("Bulk IN high speed MAXPACKET size")
                        .Default(512)
                        .Help("Max package size for the bulk IN endpoint if high speed mode.\nDefault 512.");
                }

                if (UsbdevSuperspeed.Value)
                {
                    CdcncmEpbulkinSssize = this.Config<int>("CDCNCM_EPBULKIN_SSSIZE")
                        .Prompt("Bulk IN super speed MAXPACKET size")
                        .Default(1024)
                        .Help("Max package size for the bulk IN endpoint if super speed mode.\nDefault 1024.");

                    CdcncmEpbulkinMaxburst = this.Config<int>("CDCNCM_EPBULKIN_MAXBURST")
                        .Prompt("Bulk IN super speed MAXBURST size")
                        .Default(0)
                        .Help("Max burst size for the bulk IN endpoint if super speed mode.\nDefault 0.");

                    CdcncmEpbulkinMaxstream = this.Config<int>("CDCNCM_EPBULKIN_MAXSTREAM")
                        .Prompt("Bulk IN super speed MAXSTREAM size")
                        .Default(0)
                        .Help("Max stream size for the bulk IN endpoint if super speed mode.\nDefault 0.");
                }

                if (!CdcncmComposite.Value)
                {
                    CdcncmVendorid = this.Config<Hex>("CDCNCM_VENDORID")
                        .Prompt("Vendor ID")
                        .Default(static () => RuleValue.From("0x0525"))
                        .Help("The vendor ID code/string.  Default 0x0525 and \"NuttX\"\n0x0525 is the Netchip vendor and should not be used in any\nproducts.  This default VID was selected for compatibility with\nthe Linux CDC NCM default VID.");

                    CdcncmProductid = this.Config<Hex>("CDCNCM_PRODUCTID")
                        .Prompt("Product ID")
                        .Default(static () => RuleValue.From("0xa4a2"))
                        .Help("The product ID code/string. Default 0xa4a2 and \"CDC/NCM Ethernet\"\n0xa4a2 was selected for compatibility with the Linux CDC NCM\ndefault PID.");

                    CdcncmVendorstr = this.Config<string>("CDCNCM_VENDORSTR")
                        .Prompt("Vendor string")
                        .Default("NuttX");

                    CdcncmProductstr = this.Config<string>("CDCNCM_PRODUCTSTR")
                        .Prompt("CDCNCM Product string")
                        .Default("CDC/NCM Ethernet");

                    if (NetCdcmbim.Value)
                    {
                        CdcmbimProductstr = this.Config<string>("CDCMBIM_PRODUCTSTR")
                            .Prompt("CDCMBIM Product string")
                            .Default("CDC/MBIM Ethernet");
                    }
                }

                CdcncmQuotaTx = this.Config<int>("CDCNCM_QUOTA_TX")
                    .Prompt("The drive holds the maximum quota of TX")
                    .Default(8);

                CdcncmQuotaRx = this.Config<int>("CDCNCM_QUOTA_RX")
                    .Prompt("The drive holds the maximum quota of RX")
                    .Default(8);
            }

            UsbdevFs = this.Config<bool>("USBDEV_FS")
                .Default(false)
                .Help("Enables USBDEV FS support, userspace can use fs to control USB device.");
            if (Symbols.UsbdevFs.Value)
            {
                Symbols.SchedHpwork.Value = true;
            }

            if (UsbdevFs.Value)
            {
                UsbdevFsEpnum = this.Config<int>("USBDEV_FS_EPNUM")
                    .Prompt("Number of EP for USBDEV FS")
                    .Default(4)
                    .Help("Maximum number of eps for USBDEV FS.");

                UsbdevFsNpollwaiters = this.Config<int>("USBDEV_FS_NPOLLWAITERS")
                    .Prompt("Number of poll waiters for USBDEV FS")
                    .Default(2)
                    .Help("Maximum number of threads that can be waiting on poll().");

                UsbdevFsNep0reqs = this.Config<int>("USBDEV_FS_NEP0REQS")
                    .Prompt("Number of ep0 requests that can be in flight")
                    .Default(4)
                    .Help("The number of ep0 requests that can be in flight");
            }

            Usbmtp = this.Config<bool>("USBMTP", isMenu: true)
                .Prompt("USB Media Transfer Protocol (MTP) support")
                .Default(false)
                .Help("Enables USB Media Transfer Protocol (MTP) support");
            if (Symbols.Usbmtp.Value)
            {
                Symbols.UsbdevFs.Value = true;
            }

            if (Usbmtp.Value)
            {
                if (UsbdevComposite.Value)
                {
                    UsbmtpComposite = this.Config<bool>("USBMTP_COMPOSITE", isMenu: true)
                        .Prompt("USBMTP composite support")
                        .Default(false)
                        .Help("Configure the MTP driver as part of a composite driver\n(only if USBDEV_COMPOSITE is also defined)");
                }

                if (!UsbmtpComposite.Value)
                {
                    UsbmtpEp0maxpacket = this.Config<int>("USBMTP_EP0MAXPACKET")
                        .Prompt("Endpoint 0 max packet size")
                        .Default(64)
                        .Help("Endpoint 0 max packet size. Default 64.");

                    UsbmtpEpbulkin = this.Config<int>("USBMTP_EPBULKIN")
                        .Prompt("Bulk IN endpoint number")
                        .Default(1)
                        .Help("The logical 7-bit address of a hardware endpoint that supports\nbulk IN operation.  Default: 1");

                    UsbmtpEpbulkout = this.Config<int>("USBMTP_EPBULKOUT")
                        .Prompt("Bulk OUT endpoint number")
                        .Default(2)
                        .Help("The logical 7-bit address of a hardware endpoint that supports\nbulk OUT operation.  Default: 2");

                    UsbmtpEpintin = this.Config<int>("USBMTP_EPINTIN")
                        .Prompt("Interrupt IN endpoint number")
                        .Default(5)
                        .Help("The logical 7-bit address of a hardware endpoint that supports\ninterrupt IN operation.  Default: 5");
                }

                UsbmtpEpbulkoutFssize = this.Config<int>("USBMTP_EPBULKOUT_FSSIZE")
                    .Prompt("Bulk OUT Full Speed MAXPACKET size")
                    .Default(64)
                    .Help("Max package size for the bulk OUT endpoint if Full Speed mode.\nDefault 64.");

                if (UsbdevDualspeed.Value)
                {
                    UsbmtpEpbulkoutHssize = this.Config<int>("USBMTP_EPBULKOUT_HSSIZE")
                        .Prompt("Bulk OUT High Speed MAXPACKET size")
                        .Default(512)
                        .Help("Max package size for the bulk OUT endpoint if High Speed mode.\nDefault 512.");
                }

                if (UsbdevSuperspeed.Value)
                {
                    UsbmtpEpbulkoutSssize = this.Config<int>("USBMTP_EPBULKOUT_SSSIZE")
                        .Prompt("Bulk OUT Super Speed MAXPACKET size")
                        .Default(1024)
                        .Help("Max package size for the bulk OUT endpoint if Super Speed mode.\nDefault 1024.");

                    UsbmtpEpbulkoutMaxburst = this.Config<int>("USBMTP_EPBULKOUT_MAXBURST")
                        .Prompt("Bulk OUT Super Speed MAXBURST size")
                        .Default(0)
                        .Help("Max burst size for the bulk OUT endpoint if Super Speed mode.\nDefault 0.");

                    UsbmtpEpbulkoutMaxstream = this.Config<int>("USBMTP_EPBULKOUT_MAXSTREAM")
                        .Prompt("Bulk OUT Super Speed MAXSTREAM size")
                        .Default(0)
                        .Help("Max stream size for the bulk OUT endpoint if Super Speed mode.\nDefault 0.");
                }

                UsbmtpEpbulkinFssize = this.Config<int>("USBMTP_EPBULKIN_FSSIZE")
                    .Prompt("Bulk IN Full Speed MAXPACKET size")
                    .Default(64)
                    .Help("Max package size for the bulk IN endpoint if Full Speed mode.\nDefault 64.");

                if (UsbdevDualspeed.Value)
                {
                    UsbmtpEpbulkinHssize = this.Config<int>("USBMTP_EPBULKIN_HSSIZE")
                        .Prompt("Bulk IN High Speed MAXPACKET size")
                        .Default(512)
                        .Help("Max package size for the bulk IN endpoint if High Speed mode.\nDefault 512.");
                }

                if (UsbdevSuperspeed.Value)
                {
                    UsbmtpEpbulkinSssize = this.Config<int>("USBMTP_EPBULKIN_SSSIZE")
                        .Prompt("Bulk IN Super Speed MAXPACKET size")
                        .Default(1024)
                        .Help("Max package size for the bulk IN endpoint if Super Speed mode.\nDefault 1024.");

                    UsbmtpEpbulkinMaxburst = this.Config<int>("USBMTP_EPBULKIN_MAXBURST")
                        .Prompt("Bulk IN Super Speed MAXBURST size")
                        .Default(0)
                        .Help("Max burst size for the bulk IN endpoint if Super Speed mode.\nDefault 0.");

                    UsbmtpEpbulkinMaxstream = this.Config<int>("USBMTP_EPBULKIN_MAXSTREAM")
                        .Prompt("Bulk IN Super Speed MAXSTREAM size")
                        .Default(0)
                        .Help("Max stream size for the bulk IN endpoint if Super Speed mode.\nDefault 0.");
                }

                UsbmtpEpintinSize = this.Config<int>("USBMTP_EPINTIN_SIZE")
                    .Prompt("Interrupt IN MAXPACKET size")
                    .Default(28)
                    .Help("Max package size for the Interrupt IN endpoint, Default 28.");

                UsbmtpEpintinInterval = this.Config<int>("USBMTP_EPINTIN_INTERVAL")
                    .Prompt("Interrupt IN poll interval")
                    .Default(10)
                    .Help("The poll interval for the Interrupt IN endpoint, Default 10.");

                if (UsbdevSuperspeed.Value)
                {
                    UsbmtpEpintinMaxburst = this.Config<int>("USBMTP_EPINTIN_MAXBURST")
                        .Prompt("Interrupt IN Super Speed MAXBURST size")
                        .Default(0)
                        .Help("Max burst size for the Interrupt IN endpoint if Super Speed mode.\nDefault 0.");
                }

                UsbmtpNrdreqs = this.Config<int>("USBMTP_NRDREQS")
                    .Prompt("Number of read requests that can be in flight")
                    .Default(4)
                    .Help("The number of read requests that can be in flight");

                UsbmtpNwrreqs = this.Config<int>("USBMTP_NWRREQS")
                    .Prompt("Number of write requests that can be in flight")
                    .Default(4)
                    .Help("The number of write/read requests that can be in flight");

                if (!UsbmtpComposite.Value)
                {
                    UsbmtpVendorid = this.Config<Hex>("USBMTP_VENDORID")
                        .Prompt("Vendor ID")
                        .Default(static () => RuleValue.From("0x18d1"))
                        .Help("The vendor ID code/string. Default is Google Inc.");

                    UsbmtpProductid = this.Config<Hex>("USBMTP_PRODUCTID")
                        .Prompt("Product ID")
                        .Default(static () => RuleValue.From("0x4e11"))
                        .Help("The product ID code/string. Default is Nexus One.");

                    UsbmtpVendorstr = this.Config<string>("USBMTP_VENDORSTR")
                        .Prompt("Vendor string")
                        .Default("NuttX");

                    UsbmtpProductstr = this.Config<string>("USBMTP_PRODUCTSTR")
                        .Prompt("Product string")
                        .Default("Nuttx MTP");

                    if (!Symbols.UsbmtpBoardSerialstr.Raw)
                    {
                        UsbmtpSerialstr = this.Config<string>("USBMTP_SERIALSTR")
                            .Prompt("Serial string")
                            .Default("1234");
                    }
                }

                UsbmtpConfigstr = this.Config<string>("USBMTP_CONFIGSTR")
                    .Prompt("Configuration descriptor string")
                    .Default("MTP Config");

                UsbmtpInterfacestr = this.Config<string>("USBMTP_INTERFACESTR")
                    .Prompt("Interface descriptor string")
                    .Default("MTP Interface");
            }
        }
    }
}
