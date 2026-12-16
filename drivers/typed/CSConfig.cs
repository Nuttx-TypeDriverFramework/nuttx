using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed;

internal sealed class TypedMenu : Menu
{
    public Config<bool> TypedDriverFramework { get; private set; } = null!;
    public Config<bool> OsDma { get; private set; } = null!;
    public Config<int> OsPlatformOverlayMaxBytes { get; private set; } = null!;
    public Config<int> OsPlatformOverlayMaxDevices { get; private set; } = null!;

    internal TypedMenu()
    {
        if (Symbols.BuildFlat.Value)
        {
            TypedDriverFramework = this.Config<bool>("TYPED_DRIVER_FRAMEWORK")
                .Prompt("C typed device and driver framework")
                .Default(false)
                .Help("Build the v2 typed device and driver framework runtime.");
            if (Symbols.TypedDriverFramework.Value)
            {
                Symbols.BoardLateInitialize.Value = true;
            }
        }

        if (TypedDriverFramework.Value)
        {
            OsDma = this.Config<bool>("OS_DMA")
                .Default(false);

            OsPlatformOverlayMaxBytes = this.Config<int>("OS_PLATFORM_OVERLAY_MAX_BYTES")
                .Prompt("Maximum runtime DTB overlay blob size (bytes)")
                .Range(512, 262144)
                .Default(16384)
                .Help("Upper bound in bytes accepted by os_platform_apply_dtb().");

            OsPlatformOverlayMaxDevices = this.Config<int>("OS_PLATFORM_OVERLAY_MAX_DEVICES")
                .Prompt("Maximum runtime DTB overlay device count")
                .Range(1, 256)
                .Default(64)
                .Help("Upper bound on device nodes accepted in a single runtime DTB overlay.");

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Uart.UartMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Gpio.GpioMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Pwm.PwmMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Adc.AdcMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Spi.SpiMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.I2c.I2cMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Can.CanMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Mtd.MtdMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Block.BlockMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Sdmmc.SdmmcMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Usb.UsbMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Net.NetMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Display.DisplayMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Gfx2d.Gfx2dMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Jpeg.JpegMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Input.InputMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Rtc.RtcMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Wdt.WdtMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Crc.CrcMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Rng.RngMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Dac.DacMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Timer.TimerMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Console.ConsoleMenu>();
        }
    }
}
