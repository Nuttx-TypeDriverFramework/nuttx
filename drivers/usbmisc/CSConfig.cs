using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Usbmisc;

internal sealed class UsbmiscMenu : Menu
{
    public Config<bool> Usbmisc { get; private set; } = null!;
    public Config<bool> Fusb301 { get; private set; } = null!;
    public Config<int> Fusb301I2cFrequency { get; private set; } = null!;
    public Config<bool> DebugFusb301 { get; private set; } = null!;
    public Config<int> Fusb301Npollwaiters { get; private set; } = null!;
    public Config<bool> Fusb302 { get; private set; } = null!;
    public Config<int> Fusb302Npollwaiters { get; private set; } = null!;
    public Config<bool> DebugFusb302Reg { get; private set; } = null!;
    public Config<bool> Fusb303 { get; private set; } = null!;
    public Config<int> Fusb303I2cFrequency { get; private set; } = null!;
    public Config<bool> DebugFusb303 { get; private set; } = null!;
    public Config<int> Fusb303Npollwaiters { get; private set; } = null!;
    public Config<bool> Stusb4500 { get; private set; } = null!;
    public Config<int> Stusb4500I2cFrequency { get; private set; } = null!;
    public Config<bool> DebugStusb4500 { get; private set; } = null!;
    public Config<int> Stusb4500Npollwaiters { get; private set; } = null!;

    internal UsbmiscMenu()
    {
        Usbmisc = this.Config<bool>("USBMISC", isMenu: true)
            .Prompt("USB Miscellaneous drivers")
            .Default(false)
            .Help("USB Miscellaneous drivers.");

        if (Usbmisc.Value)
        {
            Fusb301 = this.Config<bool>("FUSB301")
                .Prompt("On Semiconductor FUSB301 USB Type-C controller support")
                .Default(false)
                .Help("Enable device driver for Fairchild/On Semiconductor USB Type-C controller");
            if (Symbols.Fusb301.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (Fusb301.Value)
            {
                Fusb301I2cFrequency = this.Config<int>("FUSB301_I2C_FREQUENCY")
                    .Prompt("FUSB301 I2C frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"));

                DebugFusb301 = this.Config<bool>("DEBUG_FUSB301")
                    .Prompt("Enable debug support for the FUSB301")
                    .Default(false)
                    .Help("Enables debug support for the FUSB301");

                Fusb301Npollwaiters = this.Config<int>("FUSB301_NPOLLWAITERS")
                    .Prompt("Number of waiters to poll")
                    .Default(2)
                    .Help("Maximum number of threads that can be waiting on poll()");
            }

            Fusb302 = this.Config<bool>("FUSB302")
                .Prompt("On Semiconductor FUSB302 USB Type-C controller support")
                .Default(false)
                .Help("Enable device driver for Fairchild/On Semiconductor USB Type-C controller");
            if (Symbols.Fusb302.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (Fusb302.Value)
            {
                Fusb302Npollwaiters = this.Config<int>("FUSB302_NPOLLWAITERS")
                    .Prompt("Number of waiters to poll")
                    .Default(2)
                    .Help("Maximum number of threads that can be waiting on poll()");

                DebugFusb302Reg = this.Config<bool>("DEBUG_FUSB302_REG")
                    .Prompt("Enable register dumps for debug")
                    .Default(false);
            }

            Fusb303 = this.Config<bool>("FUSB303")
                .Prompt("On Semiconductor FUSB303 USB Type-C controller support")
                .Default(false)
                .Help("Enable device driver for Fairchild/On Semiconductor USB Type-C controller");
            if (Symbols.Fusb303.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (Fusb303.Value)
            {
                Fusb303I2cFrequency = this.Config<int>("FUSB303_I2C_FREQUENCY")
                    .Prompt("FUSB303 I2C frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"));

                DebugFusb303 = this.Config<bool>("DEBUG_FUSB303")
                    .Prompt("Enable debug support for the FUSB303")
                    .Default(false)
                    .Help("Enables debug support for the FUSB303");

                Fusb303Npollwaiters = this.Config<int>("FUSB303_NPOLLWAITERS")
                    .Prompt("Number of waiters to poll")
                    .Default(2)
                    .Help("Maximum number of threads that can be waiting on poll()");
            }

            Stusb4500 = this.Config<bool>("STUSB4500")
                .Prompt("ST standalone USB PD sink controller")
                .Default(false)
                .Help("Enable device driver for ST standalone USB PD (power delivery) sink\ncontroller that addresses sink up to 100 W (20 V; 5 A).");
            if (Symbols.Stusb4500.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (Stusb4500.Value)
            {
                Stusb4500I2cFrequency = this.Config<int>("STUSB4500_I2C_FREQUENCY")
                    .Prompt("STUSB4500 I2C frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"));

                DebugStusb4500 = this.Config<bool>("DEBUG_STUSB4500")
                    .Prompt("Enable debug support for the STUSB4500")
                    .Default(false)
                    .Help("Enables debug support for the STUSB4500");

                Stusb4500Npollwaiters = this.Config<int>("STUSB4500_NPOLLWAITERS")
                    .Prompt("Number of waiters to poll")
                    .Default(2)
                    .Help("Maximum number of threads that can be waiting on poll()");
            }
        }
    }
}
