using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers;

internal sealed class DriversMenu : Menu
{
    public Config<bool> SpecificDrivers { get; private set; } = null!;

    internal DriversMenu()
    {
        SpecificDrivers = this.Config<bool>("SPECIFIC_DRIVERS")
            .Prompt("Board Specific drivers")
            .Default(false);

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Crypto.CryptoMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.TypedMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Loop.LoopMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Can.CanMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Clk.ClkMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.I2c.I2cMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.I3c.I3cMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Spi.SpiMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.I2s.I2sMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Ipcc.IpccMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Timers.TimersMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Analog.AnalogMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Audio.AudioMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Vhost.VhostMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Video.VideoMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Virtio.VirtioMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Bch.BchMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Input.InputMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Ioexpander.IoexpanderMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Lcd.LcdMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Leds.LedsMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Misc.MiscMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Mmcsd.MmcsdMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Modem.ModemMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Mtd.MtdMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Eeprom.EepromMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Efuse.EfuseMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Net.NetMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Note.NoteMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Pinctrl.PinctrlMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Pipes.PipesMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Power.PowerMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Regmap.RegmapMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Rpmsg.RpmsgMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Rptun.RptunMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Sensors.SensorsMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Serial.SerialMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Thermal.ThermalMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Usbdev.UsbdevMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Usbhost.UsbhostMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Usbmisc.UsbmiscMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Usbmonitor.UsbmonitorMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Wireless.WirelessMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Contactless.ContactlessMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers._1wire.Value1wireMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Syslog.SyslogMenu>();

        this.Mount(ConfigMount.PlatformDrivers);

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Rf.RfMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Rc.RcMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Motor.MotorMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Math.MathMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Segger.SeggerMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Usrsock.UsrsockMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Dma.DmaMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Devicetree.DevicetreeMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Reset.ResetMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Pci.PciMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Coresight.CoresightMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Aie.AieMenu>();
    }
}
