using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Leds;

internal sealed class LedsMenu : Menu
{
    public LedsLedSupportMenu LedSupport { get; private set; } = null!;

    internal LedsMenu()
    {
        LedSupport = this.Add(new LedsLedSupportMenu());
    }
}

internal sealed class LedsLedSupportMenu : Menu
{
    public Config<bool> Userled { get; private set; } = null!;
    public Config<bool> UserledLower { get; private set; } = null!;
    public Config<bool> UserledLowerReadstate { get; private set; } = null!;
    public Config<bool> UserledEffects { get; private set; } = null!;
    public Config<bool> LedsApa102 { get; private set; } = null!;
    public Config<bool> Ktd2052 { get; private set; } = null!;
    public Config<bool> LedsMax7219 { get; private set; } = null!;
    public Config<bool> Rgbled { get; private set; } = null!;
    public Config<int> RgbledPwmFreq { get; private set; } = null!;
    public Config<bool> RgbledInvert { get; private set; } = null!;
    public Config<bool> RgbledLightnessCorrection { get; private set; } = null!;
    public Config<bool> Lp503x { get; private set; } = null!;
    public Config<bool> Lp503xLogMode { get; private set; } = null!;
    public Config<bool> Lp503xPowerSave { get; private set; } = null!;
    public Config<bool> Lp503xDitherMode { get; private set; } = null!;
    public Config<bool> Lp503xMaxCurrent { get; private set; } = null!;
    public Config<bool> Lp503xGlobalShutdown { get; private set; } = null!;
    public Config<bool> DebugLp503x { get; private set; } = null!;
    public Config<bool> Pca9635pw { get; private set; } = null!;
    public Config<bool> Ncp5623c { get; private set; } = null!;
    public Config<bool> Ws2812 { get; private set; } = null!;
    public Config<bool> Ws2812NonSpiDriver { get; private set; } = null!;
    public Config<int> Ws2812LedCount { get; private set; } = null!;
    public Config<bool> Ws2812HasWhite { get; private set; } = null!;
    public Config<int> Ws2812Frequency { get; private set; } = null!;

    internal LedsLedSupportMenu() : base("LED Support")
    {
        Userled = this.Config<bool>("USERLED")
            .Prompt("LED driver")
            .Default(false)
            .Help("Enable standard user LED upper half driver.");

        if (Userled.Value)
        {
            if (Symbols.ArchHaveLeds.Value)
            {
                UserledLower = this.Config<bool>("USERLED_LOWER")
                    .Prompt("Generic Lower Half LED Driver")
                    .Default(false)
                    .Help("If the board supports the standard LED interfaces as\ndefined in include/nuttx/board.h header file, then this\nstandard LED lower half driver might be usable.\n\nIn order for this generic driver to be usable:\n\n1. The board implementation must provide the LED\n   interfaces as defined in include/nuttx/board.h\n\nIf your board does not meet these requirements, then the\nuserled_lower.c file can still be copied to your your\nboard src/ directory and modified for your specific board\nrequirements.");
            }

            if (UserledLower.Value)
            {
                UserledLowerReadstate = this.Config<bool>("USERLED_LOWER_READSTATE")
                    .Prompt("LED Driver Read Actual Pin State")
                    .Default(false)
                    .Help("Extends the standard LED interface as defined in the\ninclude/nuttx/board.h header file with a function that\nchecks the actual state of the pin controlling the LED,\nwhich can be used to find malfunctioning LEDs.");
            }

            UserledEffects = this.Config<bool>("USERLED_EFFECTS")
                .Prompt("LED driver supports LED effects")
                .Default(false)
                .Help("Enable support for LED effects (PWM, blinking, breathing).");
        }

        LedsApa102 = this.Config<bool>("LEDS_APA102")
            .Prompt("APA102 LED Strip")
            .Default(false)
            .Help("Enable support for the APA102 LED Strip driver.");
        if (Symbols.LedsApa102.Value)
        {
            Symbols.Spi.Value = true;
        }

        Ktd2052 = this.Config<bool>("KTD2052")
            .Prompt("KTD2052 I2C LED Driver")
            .Default(false)
            .Help("Enable support for the KTD2052 LED driver");
        if (Symbols.Ktd2052.Value)
        {
            Symbols.I2c.Value = true;
        }

        LedsMax7219 = this.Config<bool>("LEDS_MAX7219")
            .Prompt("MAX7219 Numeric Display")
            .Default(false)
            .Help("Enable support for the MAX7219 to control 7-segment displays.");
        if (Symbols.LedsMax7219.Value)
        {
            Symbols.Spi.Value = true;
        }

        if (Symbols.PwmNchannels.Raw >= RuleValue.From("3"))
        {
            Rgbled = this.Config<bool>("RGBLED")
                .Prompt("RGB LED Driver Support")
                .Default(false)
                .Help("This selection enables building of the \"upper-half\" RGB LED driver.\nSee include/nuttx/rgbled.h for further PWM driver information.");
        }

        if (Rgbled.Value)
        {
            RgbledPwmFreq = this.Config<int>("RGBLED_PWM_FREQ")
                .Prompt("PWM Frequency (Hz)")
                .Default(100)
                .Help("This controls the frequency of the PWM channel powering each led.");
        }

        if (Rgbled.Value)
        {
            RgbledInvert = this.Config<bool>("RGBLED_INVERT")
                .Prompt("Invert RGB LED Output")
                .Default(false)
                .Help("If the board has a common anode RGB LED (a LOW output turns ON\neach LED), this selection inverts the outputs so that the\ncolors are displayed correctly.");
        }

        if (Rgbled.Value)
        {
            RgbledLightnessCorrection = this.Config<bool>("RGBLED_LIGHTNESS_CORRECTION")
                .Prompt("Apply Lightness Correction")
                .Default(false)
                .Help("This selection enables an approximate CIE 1931 lightness\ncorrection which helps the RGB LED visually fade and blend\nin a more linear, smooth, and visually appealing fashion.");
        }

        Lp503x = this.Config<bool>("LP503X")
            .Prompt("LP503X I2C LED Driver")
            .Default(false)
            .Help("Enable support for the TI LP503X LED driver which can be\nutilized to drive up to 36 (12 RGB) LEDs.");
        if (Symbols.Lp503x.Value)
        {
            Symbols.I2c.Value = true;
        }

        if (Lp503x.Value)
        {
            Lp503xLogMode = this.Config<bool>("LP503X_LOG_MODE")
                .Prompt("Enable logarithmic mode (y) or linear mode (n)")
                .Default(true)
                .Help("Determines whether brightness scale is logarithmic or linear");

            Lp503xPowerSave = this.Config<bool>("LP503X_POWER_SAVE")
                .Prompt("Enable power save mode")
                .Default(true)
                .Help("Enable/disable automatic power saving mode");

            Lp503xDitherMode = this.Config<bool>("LP503X_DITHER_MODE")
                .Prompt("Enable PWM dithering")
                .Default(true)
                .Help("Enable/disable PWM dithering mode");

            Lp503xMaxCurrent = this.Config<bool>("LP503X_MAX_CURRENT")
                .Prompt("Enable Max current option (25.5mA (n), or 35mA (y))")
                .Default(false)
                .Help("Sets maximum output current to 25.5mA (default) or 35mA");

            Lp503xGlobalShutdown = this.Config<bool>("LP503X_GLOBAL_SHUTDOWN")
                .Prompt("Enable global LED shutdown")
                .Default(false)
                .Help("When enabled (y), all LEDs will be turned off/disabled until re-enabled");

            DebugLp503x = this.Config<bool>("DEBUG_LP503X")
                .Prompt("Enable debug support for the LP503X")
                .Default(false)
                .Help("Enables debug support for the LP503X");
        }

        Pca9635pw = this.Config<bool>("PCA9635PW")
            .Prompt("PCA9635PW I2C LED Driver")
            .Default(false)
            .Help("Enable support for the NXP PCA9635PW LED driver which can be\nutilized to drive up to 16 LED's.");
        if (Symbols.Pca9635pw.Value)
        {
            Symbols.I2c.Value = true;
        }

        Ncp5623c = this.Config<bool>("NCP5623C")
            .Prompt("NCP5623C I2C LED Driver")
            .Default(false)
            .Help("Enable support for the onsemi NCP5623C LED driver which can be\nutilized to drive up to 3 LED's.");
        if (Symbols.Ncp5623c.Value)
        {
            Symbols.I2c.Value = true;
        }

        Ws2812 = this.Config<bool>("WS2812")
            .Prompt("WS2812 LED Driver")
            .Default(false)
            .Help("Enable support for the Worldsemi WS2812 LED driver which commonly\nfound in LED strips.\nNOTE: Depending on the board selected, this device may require\nexclusive use of an SPI bus as ws2812 LEDs have no CS or\nRESET line.");
        if (Symbols.Ws2812.Value)
        {
            Symbols.Spi.Value = true;
        }

        if (Ws2812.Value)
        {
            Ws2812NonSpiDriver = this.Config<bool>("WS2812_NON_SPI_DRIVER")
                .Prompt("Support the new non-SPI WS2812 driver.")
                .Default(false)
                .Help("The original driver used SPI hardware to clock bits to the\npixels.  The driver is being re-designed to support other\nimplementations.  Selecting this option builds the new\nmodel driver.");
        }

        if (Ws2812.Value)
        {
            Ws2812LedCount = this.Config<int>("WS2812_LED_COUNT")
                .Prompt("Number of ws2812s connected.")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("65535"))
                .Help("The number of ws2812s chained to this port.  Although the\ndriver allows up to 65,535 ws2812s the practical limit will\ndepend on processor speed and other resources.");
        }

        if (Ws2812.Value)
        {
            Ws2812HasWhite = this.Config<bool>("WS2812_HAS_WHITE")
                .Prompt("ws2812s have white LED.")
                .Default(false)
                .Help("Some ws2812 work-alike chips have a white LED in addition\nto the standard red, green, and blue LEDs.  This option\nenables support for such chips.  Note that the driver does\nnot support chains with a mix of RGB and RGBW pixels.");
        }

        if (Ws2812.Value)
        {
            Ws2812Frequency = this.Config<int>("WS2812_FREQUENCY")
                .Prompt("WS2812 Bit Frequency (Hz)")
                .Default(800000)
                .Help("Frequency in Hz.\nOn SPI mode (WS2812_NON_SPI_DRIVER not selected), this is\nthe SPI frequency (commonly a few MHz) to generate the required\nwaveforms to represent a 0/1 symbol.\nOn non SPI mode (WS2812_NON_SPI_DRIVER selected), this should be set\nto the bit frequency of the ws2812s being used. Newer chips use an\n800 kHz bit frequency (the default); although, some older chips run\nat 400 kHz.");
        }
    }
}
