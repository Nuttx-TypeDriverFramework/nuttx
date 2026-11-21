using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Input;

internal sealed class InputMenu : Menu
{
    public enum StmpeInterface { Spi, I2c }
    public Config<bool> Input { get; private set; } = null!;
    public Config<bool> InputGoldfishEvents { get; private set; } = null!;
    public Config<int> InputGoldfishNbuffer { get; private set; } = null!;
    public Config<bool> InputFf { get; private set; } = null!;
    public Config<bool> FfDummy { get; private set; } = null!;
    public Config<bool> FfAw86225 { get; private set; } = null!;
    public Config<bool> Aw86225RtpFileSupport { get; private set; } = null!;
    public Config<string> Aw86225RtpFilePath { get; private set; } = null!;
    public Config<bool> InputMouse { get; private set; } = null!;
    public Config<bool> InputMouseWheel { get; private set; } = null!;
    public Config<bool> InputTouchscreen { get; private set; } = null!;
    public Config<bool> InputKeyboard { get; private set; } = null!;
    public Config<bool> InputUinput { get; private set; } = null!;
    public Config<bool> UinputRpmsg { get; private set; } = null!;
    public Config<bool> UinputTouch { get; private set; } = null!;
    public Config<int> UinputTouchMaxpoint { get; private set; } = null!;
    public Config<int> UinputTouchBufnumber { get; private set; } = null!;
    public Config<bool> UinputButtons { get; private set; } = null!;
    public Config<bool> UinputKeyboard { get; private set; } = null!;
    public Config<int> UinputKeyboardBufnumber { get; private set; } = null!;
    public Config<bool> InputMax11802 { get; private set; } = null!;
    public Config<bool> InputTsc2007 { get; private set; } = null!;
    public Config<bool> Tsc20078bit { get; private set; } = null!;
    public Config<bool> Tsc2007Multiple { get; private set; } = null!;
    public Config<int> Tsc2007Npollwaiters { get; private set; } = null!;
    public Config<bool> InputFt5x06 { get; private set; } = null!;
    public Config<bool> InputFt5336 { get; private set; } = null!;
    public Config<bool> Ft5x06Pollmode { get; private set; } = null!;
    public Config<bool> Ft5x06Singlepoint { get; private set; } = null!;
    public Config<int> Ft5x06Threshx { get; private set; } = null!;
    public Config<int> Ft5x06Threshy { get; private set; } = null!;
    public Config<int> Ft5x06SampleNbuffer { get; private set; } = null!;
    public Config<bool> InputAds7843e { get; private set; } = null!;
    public Config<bool> Ads7843eMultiple { get; private set; } = null!;
    public Config<int> Ads7843eNpollwaiters { get; private set; } = null!;
    public Config<int> Ads7843eSpidev { get; private set; } = null!;
    public Config<int> Ads7843eDevminor { get; private set; } = null!;
    public Config<int> Ads7843eSpimode { get; private set; } = null!;
    public Config<int> Ads7843eFrequency { get; private set; } = null!;
    public Config<bool> Ads7843eSwapxy { get; private set; } = null!;
    public Config<int> Ads7843eThreshx { get; private set; } = null!;
    public Config<int> Ads7843eThreshy { get; private set; } = null!;
    public Config<bool> InputMxt { get; private set; } = null!;
    public Config<int> MxtThreshx { get; private set; } = null!;
    public Config<int> MxtThreshy { get; private set; } = null!;
    public Config<int> MxtNpollwaiters { get; private set; } = null!;
    public Config<bool> MxtDisableConfigDebugInfo { get; private set; } = null!;
    public Config<bool> InputStmpe811 { get; private set; } = null!;
    public Choice<StmpeInterface> SelectedStmpeInterface { get; private set; } = null!;
    public Config<bool> Stmpe811Activelow { get; private set; } = null!;
    public Config<bool> Stmpe811Edge { get; private set; } = null!;
    public Config<bool> Stmpe811Multiple { get; private set; } = null!;
    public Config<int> Stmpe811Npollwaiters { get; private set; } = null!;
    public Config<bool> Stmpe811TscDisable { get; private set; } = null!;
    public Config<bool> Stmpe811Swapxy { get; private set; } = null!;
    public Config<int> Stmpe811Offsetx { get; private set; } = null!;
    public Config<int> Stmpe811Offsety { get; private set; } = null!;
    public Config<int> Stmpe811Threshx { get; private set; } = null!;
    public Config<int> Stmpe811Threshy { get; private set; } = null!;
    public Config<bool> Stmpe811AdcDisable { get; private set; } = null!;
    public Config<bool> Stmpe811GpioDisable { get; private set; } = null!;
    public Config<bool> Stmpe811GpiointDisable { get; private set; } = null!;
    public Config<bool> Stmpe811TempDisable { get; private set; } = null!;
    public Config<bool> Stmpe811Regdebug { get; private set; } = null!;
    public Config<bool> InputCypressMbr3108 { get; private set; } = null!;
    public Config<bool> InputCypressMbr3108Debug { get; private set; } = null!;
    public Config<int> InputCypressMbr3108Npollwaiters { get; private set; } = null!;
    public Config<bool> InputGt9xx { get; private set; } = null!;
    public Config<int> InputGt9xxNpollwaiters { get; private set; } = null!;
    public Config<int> InputGt9xxI2cFrequency { get; private set; } = null!;
    public Config<bool> InputButtons { get; private set; } = null!;
    public Config<int> InputButtonsDebounceDelay { get; private set; } = null!;
    public Config<bool> InputButtonsLower { get; private set; } = null!;
    public Config<int> InputButtonsNpollwaiters { get; private set; } = null!;
    public Config<bool> InputSbutton { get; private set; } = null!;
    public Config<int> InputSbuttonKey1 { get; private set; } = null!;
    public Config<int> InputSbuttonKey2 { get; private set; } = null!;
    public Config<int> InputSbuttonBufsize { get; private set; } = null!;
    public Config<int> InputSbuttonKeyThreshMs { get; private set; } = null!;
    public Config<int> InputSbuttonKeyDebounceMs { get; private set; } = null!;
    public Config<bool> InputDjoystick { get; private set; } = null!;
    public Config<int> InputDjoystickNpollwaiters { get; private set; } = null!;
    public Config<bool> InputAjoystick { get; private set; } = null!;
    public Config<int> InputAjoystickNpollwaiters { get; private set; } = null!;
    public Config<bool> InputNunchuck { get; private set; } = null!;
    public Config<int> NunchuckNpollwaiters { get; private set; } = null!;
    public Config<bool> InputSpq10kbd { get; private set; } = null!;
    public Config<bool> Spq10kbdDjoy { get; private set; } = null!;
    public Config<bool> Spq10kbdRegdbg { get; private set; } = null!;
    public Config<int> Spq10kbdBufsize { get; private set; } = null!;
    public Config<int> Spq10kbdNpollwaiters { get; private set; } = null!;
    public Config<bool> InputKmatrix { get; private set; } = null!;
    public Config<int> InputKmatrixBufsize { get; private set; } = null!;
    public Config<int> InputKmatrixPollMs { get; private set; } = null!;
    public Config<int> InputKmatrixDebounce { get; private set; } = null!;
    public Config<string> InputKmatrixDevpath { get; private set; } = null!;
    public Config<bool> InputKmatrixI2c { get; private set; } = null!;
    public Config<bool> InputKmatrixI2cPcf8574 { get; private set; } = null!;
    public Config<bool> InputKmatrixI2cMcp23017 { get; private set; } = null!;
    public Config<bool> InputMpr121Keypad { get; private set; } = null!;
    public Config<int> InputMpr121KeypadBufsize { get; private set; } = null!;

    internal InputMenu()
    {
        Input = this.Config<bool>("INPUT", isMenu: true)
            .Prompt("Input Device Support")
            .Default(false)
            .Help("This directory holds implementations of input device drivers.\nThis includes such things as touchscreen and keypad drivers.\nSee include/nuttx/input/*.h for registration information.");

        if (Input.Value)
        {
            InputGoldfishEvents = this.Config<bool>("INPUT_GOLDFISH_EVENTS")
                .Prompt("Goldfish input events driver")
                .Default(false);
            if (Symbols.InputGoldfishEvents.Value)
            {
                Symbols.InputTouchscreen.Value = true;
                Symbols.InputKeyboard.Value = true;
                Symbols.InputMouse.Value = true;
            }

            if (InputGoldfishEvents.Value)
            {
                InputGoldfishNbuffer = this.Config<int>("INPUT_GOLDFISH_NBUFFER")
                    .Prompt("Number of goldfish events buffer")
                    .Default(8);
            }

            InputFf = this.Config<bool>("INPUT_FF")
                .Prompt("Support Force Feedback device")
                .Default(false)
                .Help("Enable support for force feedback devices.\nThe doc link: https://www.kernel.org/doc/html/v4.19/input/ff.html.");

            if (InputFf.Value)
            {
                FfDummy = this.Config<bool>("FF_DUMMY")
                    .Prompt("Enable dummy force feedback driver")
                    .Default(false)
                    .Help("Enable support for a dummy force feedback driver.");

                FfAw86225 = this.Config<bool>("FF_AW86225")
                    .Prompt("Enable aw86225 driver")
                    .Default(false)
                    .Help("Enable aw86225 haptic controller chip.");

                if (FfAw86225.Value)
                {
                    Aw86225RtpFileSupport = this.Config<bool>("AW86225_RTP_FILE_SUPPORT")
                        .Prompt("Enable aw86225 rtp file support")
                        .Default(false)
                        .Help("Enable support for aw86225 rtp file.");

                    Aw86225RtpFilePath = this.Config<string>("AW86225_RTP_FILE_PATH")
                        .Prompt("Path of aw86225 rtp file")
                        .Default("/etc")
                        .Help("File path depend on the opening of FF_AW86225.");
                }
            }

            InputMouse = this.Config<bool>("INPUT_MOUSE")
                .Default(false)
                .Help("Enable support for mouse devices.");

            if (InputMouse.Value)
            {
                InputMouseWheel = this.Config<bool>("INPUT_MOUSE_WHEEL")
                    .Prompt("Enable mouse wheel support")
                    .Default(false)
                    .Help("Enable support for a 4-button mouse report that includes a wheel\nposition.");
            }

            InputTouchscreen = this.Config<bool>("INPUT_TOUCHSCREEN")
                .Default(false);

            InputKeyboard = this.Config<bool>("INPUT_KEYBOARD")
                .Default(false);

            InputUinput = this.Config<bool>("INPUT_UINPUT")
                .Default(false)
                .Help("Enable support virtual input device driver");

            if (InputUinput.Value)
            {
                if (Symbols.Rpmsg.Value)
                {
                    UinputRpmsg = this.Config<bool>("UINPUT_RPMSG")
                        .Prompt("Enable uinput RPMSG")
                        .Default(false)
                        .Help("Enable support uinput cross core communication");
                }
            }

            UinputTouch = this.Config<bool>("UINPUT_TOUCH")
                .Prompt("Enable uinput touch")
                .Default(false)
                .Help("Enable support virtual input touch device driver");
            if (Symbols.UinputTouch.Value)
            {
                Symbols.InputTouchscreen.Value = true;
                Symbols.InputUinput.Value = true;
            }

            if (UinputTouch.Value)
            {
                UinputTouchMaxpoint = this.Config<int>("UINPUT_TOUCH_MAXPOINT")
                    .Prompt("Maximum number of touch points supported")
                    .Default(1);

                UinputTouchBufnumber = this.Config<int>("UINPUT_TOUCH_BUFNUMBER")
                    .Prompt("Number of touch data buffer")
                    .Default(8);
            }

            UinputButtons = this.Config<bool>("UINPUT_BUTTONS")
                .Prompt("Enable uinput buttons")
                .Default(false)
                .Help("Enable support virtual input button device driver");
            if (Symbols.UinputButtons.Value)
            {
                Symbols.InputButtons.Value = true;
                Symbols.InputUinput.Value = true;
            }

            UinputKeyboard = this.Config<bool>("UINPUT_KEYBOARD")
                .Prompt("Enable uinput keyboard")
                .Default(false)
                .Help("Enable support virtual input keyboard device driver");
            if (Symbols.UinputKeyboard.Value)
            {
                Symbols.InputKeyboard.Value = true;
                Symbols.InputUinput.Value = true;
            }

            if (UinputKeyboard.Value)
            {
                UinputKeyboardBufnumber = this.Config<int>("UINPUT_KEYBOARD_BUFNUMBER")
                    .Prompt("Number keyboard data buffer")
                    .Default(8);
            }

            InputMax11802 = this.Config<bool>("INPUT_MAX11802")
                .Prompt("MAX11802 touchscreen controller")
                .Default(false)
                .Help("Enable support for the MAX11802 touchscreen controller");
            if (Symbols.InputMax11802.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.InputTouchscreen.Value = true;
            }

            InputTsc2007 = this.Config<bool>("INPUT_TSC2007")
                .Prompt("TI TSC2007 touchscreen controller")
                .Default(false)
                .Help("Enable support for the TI TSC2007 touchscreen controller");
            if (Symbols.InputTsc2007.Value)
            {
                Symbols.I2c.Value = true;
                Symbols.InputTouchscreen.Value = true;
            }

            if (InputTsc2007.Value)
            {
                Tsc20078bit = this.Config<bool>("TSC2007_8BIT")
                    .Prompt("TSC2007 8-bit Conversions")
                    .Default(false)
                    .Help("Use faster, but less accurate, 8-bit conversions.  Default: 12-bit conversions.");

                Tsc2007Multiple = this.Config<bool>("TSC2007_MULTIPLE")
                    .Prompt("Multiple TSC2007 Devices")
                    .Default(false)
                    .Help("Can be defined to support multiple TSC2007 devices on board.");

                Tsc2007Npollwaiters = this.Config<int>("TSC2007_NPOLLWAITERS")
                    .Prompt("Number TSC2007 poll waiters")
                    .Default(4)
                    .Help("Maximum number of threads that can be waiting on poll()");
            }

            InputFt5x06 = this.Config<bool>("INPUT_FT5X06")
                .Prompt("FocalTech FT5x06 multi-touch, capacitive touch panel controller")
                .Default(false)
                .Help("Enable support for the FocalTech FT5x06 multi-touch, capacitive\ntouch panel controller");
            if (Symbols.InputFt5x06.Value)
            {
                Symbols.I2c.Value = true;
                Symbols.InputTouchscreen.Value = true;
            }

            if (Symbols.Experimental.Value)
            {
                InputFt5336 = this.Config<bool>("INPUT_FT5336")
                    .Prompt("FocalTech FT5336 multi-touch, capacitive touch panel controller")
                    .Default(false)
                    .Help("Enable support for the FocalTech FT5x06 multi-touch, capacitive\ntouch panel controller");
                if (Symbols.InputFt5336.Value)
                {
                    Symbols.I2c.Value = true;
                    Symbols.InputFt5x06.Value = true;
                    Symbols.InputTouchscreen.Value = true;
                }
            }

            if (InputFt5x06.Value)
            {
                Ft5x06Pollmode = this.Config<bool>("FT5X06_POLLMODE")
                    .Prompt("Polled mode")
                    .Default(false)
                    .Help("Run the FT5x06 in a non-interrupt driven polled mode.  Events will\nnot be driven by interrupts but rather based on a timed poll.\n\nThis is a non-optimal design both because (1) it will lead to delays\nin detecting touch related events and (2) it will consume a\nsignificant amount of CPU time to perform the polling.");

                Ft5x06Singlepoint = this.Config<bool>("FT5X06_SINGLEPOINT")
                    .Prompt("Single point")
                    .Default(false)
                    .Help("Do no report multi-touch events");

                if (Ft5x06Singlepoint.Value)
                {
                    Ft5x06Threshx = this.Config<int>("FT5X06_THRESHX")
                        .Prompt("X threshold")
                        .Default(12)
                        .Help("New touch positions will only be reported when the X or Y data changes by these\nthresholds. This trades reduced data rates for some loss in dragging accuracy.  For\n12-bit values the raw ranges are 0-4095. So for example, if your display is\n320x240, then THRESHX=13 and THRESHY=17 would correspond to one pixel.  Default: 12");

                    Ft5x06Threshy = this.Config<int>("FT5X06_THRESHY")
                        .Prompt("Y threshold")
                        .Default(12)
                        .Help("New touch positions will only be reported when the X or Y data changes by these\nthresholds. This trades reduced data rates for some loss in dragging accuracy.  For\n12-bit values the raw ranges are 0-4095. So for example, if your display is\n320x240, then THRESHX=13 and THRESHY=17 would correspond to one pixel.  Default: 12");
                }

                Ft5x06SampleNbuffer = this.Config<int>("FT5X06_SAMPLE_NBUFFER")
                    .Prompt("Number FT5336/FT5x06 sample buffers")
                    .Default(4)
                    .Help("Maximum number of samples buffered.");
            }

            InputAds7843e = this.Config<bool>("INPUT_ADS7843E")
                .Prompt("TI ADS7843/TSC2046 touchscreen controller")
                .Default(false)
                .Help("Enable support for the TI/Burr-Brown ADS7842 touchscreen controller.  I believe\nthat driver should be compatible with the TI/Burr-Brown TSC2046 and XPT2046\ntouchscreen controllers as well.");
            if (Symbols.InputAds7843e.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.InputTouchscreen.Value = true;
            }

            if (InputAds7843e.Value)
            {
                Ads7843eMultiple = this.Config<bool>("ADS7843E_MULTIPLE")
                    .Prompt("Multiple ADS7843E Devices")
                    .Default(false)
                    .Help("Can be defined to support multiple ADS7843E devices on board.");

                Ads7843eNpollwaiters = this.Config<int>("ADS7843E_NPOLLWAITERS")
                    .Prompt("Number poll waiters")
                    .Default(4)
                    .Help("Maximum number of threads that can be waiting on poll()");

                Ads7843eSpidev = this.Config<int>("ADS7843E_SPIDEV")
                    .Prompt("SPI bus number")
                    .Default(0)
                    .Help("Selects the SPI bus number identifying that SPI interface that\nconnects the ADS843E to the MCU.");

                Ads7843eDevminor = this.Config<int>("ADS7843E_DEVMINOR")
                    .Prompt("Input device minor number")
                    .Default(0)
                    .Help("The ADS7843E device will be registered as /dev/inputN where N is the\nvalue provided by this setting.");

                Ads7843eSpimode = this.Config<int>("ADS7843E_SPIMODE")
                    .Prompt("SPI mode")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                    .Help("Controls the SPI mode.  The device should work in mode 0, but\nsometimes you need to experiment.");

                Ads7843eFrequency = this.Config<int>("ADS7843E_FREQUENCY")
                    .Prompt("SPI frequency")
                    .Default(100000)
                    .Help("Define to use a different SPI bus frequency.");

                Ads7843eSwapxy = this.Config<bool>("ADS7843E_SWAPXY")
                    .Prompt("Swap X/Y")
                    .Default(false)
                    .Help("Reverse the meaning of X and Y to handle different LCD orientations.");

                Ads7843eThreshx = this.Config<int>("ADS7843E_THRESHX")
                    .Prompt("X threshold")
                    .Default(12)
                    .Help("New touch positions will only be reported when the X or Y data changes by these\nthresholds. This trades reduced data rates for some loss in dragging accuracy.  For\n12-bit values the raw ranges are 0-4095. So for example, if your display is\n320x240, then THRESHX=13 and THRESHY=17 would correspond to one pixel.  Default: 12");

                Ads7843eThreshy = this.Config<int>("ADS7843E_THRESHY")
                    .Prompt("Y threshold")
                    .Default(12)
                    .Help("New touch positions will only be reported when the X or Y data changes by these\nthresholds. This trades reduced data rates for some loss in dragging accuracy.  For\n12-bit values the raw ranges are 0-4095. So for example, if your display is\n320x240, then THRESHX=13 and THRESHY=17 would correspond to one pixel.  Default: 12");
            }

            InputMxt = this.Config<bool>("INPUT_MXT")
                .Prompt("Atmel maXTouch Driver")
                .Default(false)
                .Help("Enables support for the Atmel maXTouch driver");
            if (Symbols.InputMxt.Value)
            {
                Symbols.InputTouchscreen.Value = true;
            }

            if (InputMxt.Value)
            {
                MxtThreshx = this.Config<int>("MXT_THRESHX")
                    .Prompt("X threshold")
                    .Default(5)
                    .Help("New touch positions will only be reported when the X or Y data\nchanges by these thresholds. This trades reduced data rates for some\nloss in dragging accuracy.  For 12-bit values the raw ranges are\n0-4095. So for example, if your display is 800x480, then THRESHX=5\nand THRESHY=8 would correspond to a one pixel change. Default: 5\n\nNOTE: This does nothing to reduce the interrupt rate.  It only\nreduces the rate at which touch events are reports.");

                MxtThreshy = this.Config<int>("MXT_THRESHY")
                    .Prompt("Y threshold")
                    .Default(8)
                    .Help("New touch positions will only be reported when the X or Y data\nchanges by these thresholds. This trades reduced data rates for some\nloss in dragging accuracy.  For 12-bit values the raw ranges are\n0-4095. So for example, if your display is 800x480, then THRESHX=5\nand THRESHY=8 would correspond to a one pixel change. Default: 8\n\nNOTE: This does nothing to reduce the interrupt rate.  It only\nreduces the rate at which touch events are reports.");

                MxtNpollwaiters = this.Config<int>("MXT_NPOLLWAITERS")
                    .Prompt("Number poll waiters")
                    .Default(4)
                    .Help("Maximum number of threads that can be waiting on poll()");

                if (Symbols.DebugInputInfo.Value)
                {
                    MxtDisableConfigDebugInfo = this.Config<bool>("MXT_DISABLE_CONFIG_DEBUG_INFO")
                        .Prompt("Disable verbose debug output")
                        .Default(true)
                        .Help("The maXTouch tends to generate interrupts at a high rate during the\ncontact.  If verbose debug is enabled in this driver, you may not\nbe able to get anything done because of the high debug output rate.\n\nThis setting will allow you to keep verbose touchscreen debug output\nin other modules, but to specifically suppress the debug out from\nthe MXT driver.  Debug (non-verbose) errors will still be generated,\nbut the chit-chat level will be eliminated.");
                }
            }

            InputStmpe811 = this.Config<bool>("INPUT_STMPE811")
                .Prompt("STMicro STMPE811 Driver")
                .Default(false)
                .Help("Enables support for the STMPE811 driver");
            if (Symbols.InputStmpe811.Value)
            {
                Symbols.InputTouchscreen.Value = true;
            }

            if (InputStmpe811.Value)
            {
                SelectedStmpeInterface = this.Choice<StmpeInterface>(choice =>
                {
                    choice.Prompt("STMPE Interface");
                    choice.Default(StmpeInterface.I2c);

                    choice.Option(StmpeInterface.Spi, "STMPE811_SPI", "SPI Interface")
                        .Help("Enables support for the SPI interface (not currently supported)");
                    if (choice.Is(StmpeInterface.Spi))
                    {
                        Symbols.Spi.Value = true;
                    }

                    choice.Option(StmpeInterface.I2c, "STMPE811_I2C", "STMPE811 I2C Interface")
                        .Help("Enables support for the I2C interface");
                    if (choice.Is(StmpeInterface.I2c))
                    {
                        Symbols.I2c.Value = true;
                    }
                });

                Stmpe811Activelow = this.Config<bool>("STMPE811_ACTIVELOW")
                    .Prompt("Active Low Interrupt")
                    .Default(false)
                    .Help("The STMPE811 interrupt is provided by a discrete input (usually a\nGPIO interrupt on most MCU architectures).  This setting determines\nwhether the interrupt is active high (or rising edge triggered) or\nactive low (or falling edge triggered).  Default:  Active\nhigh/rising edge.");

                Stmpe811Edge = this.Config<bool>("STMPE811_EDGE")
                    .Prompt("Edge triggered Interrupt")
                    .Default(false)
                    .Help("The STMPE811 interrupt is provided by a discrete input (usually a\nGPIO interrupt on most MCU architectures).  This setting determines\nwhether the interrupt is edge or level triggered.  Default: Level\ntriggered.");

                Stmpe811Multiple = this.Config<bool>("STMPE811_MULTIPLE")
                    .Prompt("Multiple STMPE811 Devices")
                    .Default(false)
                    .Help("Can be defined to support multiple STMPE811 devices on board.");

                Stmpe811Npollwaiters = this.Config<int>("STMPE811_NPOLLWAITERS")
                    .Prompt("Number poll waiters")
                    .Default(4)
                    .Help("Maximum number of threads that can be waiting on poll()");

                Stmpe811TscDisable = this.Config<bool>("STMPE811_TSC_DISABLE")
                    .Prompt("Disable STMPE811 Touchscreen Support")
                    .Default(false)
                    .Help("Disable driver touchscreen functionality.");

                if (!Stmpe811TscDisable.Value)
                {
                    Stmpe811Swapxy = this.Config<bool>("STMPE811_SWAPXY")
                        .Prompt("Swap X/Y")
                        .Default(false)
                        .Help("Reverse the meaning of X and Y to handle different LCD orientations.");
                }

                if (!Stmpe811TscDisable.Value)
                {
                    Stmpe811Offsetx = this.Config<int>("STMPE811_OFFSETX")
                        .Prompt("X offset")
                        .Default(0)
                        .Help("Horizontal offset between the left edge of the touchscreen and\nthe left edge of the display area.");
                }

                if (!Stmpe811TscDisable.Value)
                {
                    Stmpe811Offsety = this.Config<int>("STMPE811_OFFSETY")
                        .Prompt("Y offset")
                        .Default(0)
                        .Help("Vertical offset between the top edge of the touchscreen and\nthe top edge of the display area.");
                }

                if (!Stmpe811TscDisable.Value)
                {
                    Stmpe811Threshx = this.Config<int>("STMPE811_THRESHX")
                        .Prompt("X threshold")
                        .Default(12)
                        .Help("STMPE811 touchscreen data comes in at a very high rate.  New touch\npositions will only be reported when the X or Y data changes by these\nthresholds.  This trades reduced data rates for some loss in dragging\naccuracy.  The STMPE811 is configured for 12-bit values; the raw ranges\nare 0-4095.  So for example, if your display is 320x240, then THRESHX=13\nand THRESHY=17 would correspond to one pixel.  Default: 12");
                }

                if (!Stmpe811TscDisable.Value)
                {
                    Stmpe811Threshy = this.Config<int>("STMPE811_THRESHY")
                        .Prompt("Y threshold")
                        .Default(12)
                        .Help("STMPE811 touchscreen data comes in at a very high rate.  New touch\npositions will only be reported when the X or Y data changes by these\nthresholds.  This trades reduced data rates for some loss in dragging\naccuracy.  The STMPE811 is configured for 12-bit values; the raw ranges\nare 0-4095. So for example, if your display is 320x240, then THRESHX=13\nand THRESHY=17 would correspond to one pixel.  Default: 12");
                }

                Stmpe811AdcDisable = this.Config<bool>("STMPE811_ADC_DISABLE")
                    .Prompt("Disable STMPE811 ADC Support")
                    .Default(true)
                    .Help("Disable driver ADC functionality.");

                Stmpe811GpioDisable = this.Config<bool>("STMPE811_GPIO_DISABLE")
                    .Prompt("Disable STMPE811 GPIO Support")
                    .Default(true)
                    .Help("Disable driver GPIO functionality.");

                if (!Stmpe811GpioDisable.Value)
                {
                    Stmpe811GpiointDisable = this.Config<bool>("STMPE811_GPIOINT_DISABLE")
                        .Prompt("Disable STMPE811 GPIO Interrupt Support")
                        .Default(true)
                        .Help("Disable driver GPIO interrupt functionality (ignored if GPIO\nfunctionality is disabled).");
                }

                Stmpe811TempDisable = this.Config<bool>("STMPE811_TEMP_DISABLE")
                    .Prompt("Disable STMPE811 Temperature Sensor Support")
                    .Default(true)
                    .Help("Disable driver temperature sensor functionality.");

                if (Symbols.DebugFeatures.Value)
                {
                    Stmpe811Regdebug = this.Config<bool>("STMPE811_REGDEBUG")
                        .Prompt("Enable Register-Level STMPE811 Debug")
                        .Default(false)
                        .Help("Enable very low register-level debug output.");
                }
            }

            InputCypressMbr3108 = this.Config<bool>("INPUT_CYPRESS_MBR3108")
                .Prompt("Enable Cypress MBR3108 CapSense driver")
                .Default(false)
                .Help("Enable support for Cypress MBR3108 CapSense touch button & proximity\ninput sensor.");
            if (Symbols.InputCypressMbr3108.Value)
            {
                Symbols.InputTouchscreen.Value = true;
            }

            if (InputCypressMbr3108.Value)
            {
                if (Symbols.DebugFeatures.Value)
                {
                    InputCypressMbr3108Debug = this.Config<bool>("INPUT_CYPRESS_MBR3108_DEBUG")
                        .Prompt("Enable debug support for Cypress sensor")
                        .Default(false)
                        .Help("Enable debugging traces for MBR3108 driver");
                }

                InputCypressMbr3108Npollwaiters = this.Config<int>("INPUT_CYPRESS_MBR3108_NPOLLWAITERS")
                    .Prompt("Number of waiters to poll")
                    .Default(1)
                    .Help("Maximum number of threads that can be waiting on poll()");
            }

            InputGt9xx = this.Config<bool>("INPUT_GT9XX")
                .Prompt("Goodix GT9xx Driver")
                .Default(false)
                .Help("Enable support for Goodix GT9xx touch panel.");
            if (Symbols.InputGt9xx.Value)
            {
                Symbols.InputTouchscreen.Value = true;
            }

            if (InputGt9xx.Value)
            {
                InputGt9xxNpollwaiters = this.Config<int>("INPUT_GT9XX_NPOLLWAITERS")
                    .Prompt("Number of waiters to poll")
                    .Default(1)
                    .Help("Maximum number of threads that can be waiting on poll()");

                InputGt9xxI2cFrequency = this.Config<int>("INPUT_GT9XX_I2C_FREQUENCY")
                    .Prompt("I2C frequency (Hz)")
                    .Default(400000)
                    .Help("I2C frequency in Hz");
            }

            InputButtons = this.Config<bool>("INPUT_BUTTONS")
                .Prompt("Button Inputs")
                .Default(false)
                .Help("Enable standard button upper half driver.");

            if (InputButtons.Value)
            {
                InputButtonsDebounceDelay = this.Config<int>("INPUT_BUTTONS_DEBOUNCE_DELAY")
                    .Prompt("Button Debounce Delay (millisecond)")
                    .Default(0)
                    .Help("Button Debounce Delay in ms");
            }

            if (InputButtons.Value)
            {
                if (Symbols.ArchButtons.Value && Symbols.ArchIrqbuttons.Value)
                {
                    InputButtonsLower = this.Config<bool>("INPUT_BUTTONS_LOWER")
                        .Prompt("Generic Lower Half Button Driver")
                        .Default(false)
                        .Help("If the board supports the standard button interfaces as defined in\ninclude/nuttx/board.h header file, then this standard button lower\nhalf driver might be usable.\n\nIn order for this generic driver to be usable:\n1. The board implementation must provide the button interfaces as\n   defined in include/nuttx/board.h\n2. The board implementation must support interrupts for each button.\n\nIf your board does not meet these requirements, then the\nbutton_lower.c file can still be copied to your board src/ directory\nand modified for your specific board requirements.");
                }

                InputButtonsNpollwaiters = this.Config<int>("INPUT_BUTTONS_NPOLLWAITERS")
                    .Prompt("Max Number of Poll Waiters")
                    .Default(2);
            }

            InputSbutton = this.Config<bool>("INPUT_SBUTTON")
                .Prompt("Single Button Multi Actions")
                .Default(false)
                .Help("Enable the Single Button Multi Actions upper half driver.\nThis driver allows using a single button to generate two\nevents (mapped to short press and long press). Using it\nis possible navigate a menu interface when using with a\nLCD/OLED display.");
            if (Symbols.InputSbutton.Value)
            {
                Symbols.InputKeyboard.Value = true;
            }

            if (InputSbutton.Value)
            {
                InputSbuttonKey1 = this.Config<int>("INPUT_SBUTTON_KEY1")
                    .Prompt("ASCII code to generate for short press")
                    .Default(9)
                    .Help("Which key will be generated when user do a short press.\nDefault key is TAB (ASCII 9)");

                InputSbuttonKey2 = this.Config<int>("INPUT_SBUTTON_KEY2")
                    .Prompt("ASCII code to generate for long press")
                    .Default(13)
                    .Help("Which key will be generated when user do a short press.\nDefault key is ENTER (ASCII 13)");

                InputSbuttonBufsize = this.Config<int>("INPUT_SBUTTON_BUFSIZE")
                    .Prompt("Buffer size to store keys")
                    .Default(8);

                InputSbuttonKeyThreshMs = this.Config<int>("INPUT_SBUTTON_KEY_THRESH_MS")
                    .Prompt("Threshold in milliseconds for short press")
                    .Default(500);

                InputSbuttonKeyDebounceMs = this.Config<int>("INPUT_SBUTTON_KEY_DEBOUNCE_MS")
                    .Prompt("Key Debounce value in milliseconds")
                    .Default(30);
            }

            InputDjoystick = this.Config<bool>("INPUT_DJOYSTICK")
                .Prompt("Discrete Joystick")
                .Default(false)
                .Help("Enable standard discrete joystick upper half driver.  A discrete\njoystick refers to a joystick that could be implemented entirely\nwith GPIO input pins.  So up, down, left, and right are all discrete\nvalues like buttons (as opposed to integer values like you might\nobtain from an analog joystick).");

            if (InputDjoystick.Value)
            {
                InputDjoystickNpollwaiters = this.Config<int>("INPUT_DJOYSTICK_NPOLLWAITERS")
                    .Prompt("Max Number of Poll Waiters")
                    .Default(2);
            }

            InputAjoystick = this.Config<bool>("INPUT_AJOYSTICK")
                .Prompt("Analog Joystick")
                .Default(false)
                .Help("Enable standard analog joystick upper half driver.  An analog\njoystick refers to a joystick that provides position data as an\ninteger value that might have been obtained through Analog-\nto-Digital Conversion (ADC).  The analog positional data may also\nbe accompanied by discrete button data.");

            if (InputAjoystick.Value)
            {
                InputAjoystickNpollwaiters = this.Config<int>("INPUT_AJOYSTICK_NPOLLWAITERS")
                    .Prompt("Max Number of Poll Waiters")
                    .Default(2);
            }

            InputNunchuck = this.Config<bool>("INPUT_NUNCHUCK")
                .Prompt("Nintendo Wii Nunchuck Joystick (White Model)")
                .Default(false)
                .Help("Enable a Nintendo Wii Nunchuck joystick upper half driver. The\nnunchuck joystick provides position data as an integer value.The\nanalog positional data may also be accompanied by discrete button\ndata.");
            if (Symbols.InputNunchuck.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (InputNunchuck.Value)
            {
                NunchuckNpollwaiters = this.Config<int>("NUNCHUCK_NPOLLWAITERS")
                    .Prompt("Max Number of Poll Waiters")
                    .Default(2);
            }

            InputSpq10kbd = this.Config<bool>("INPUT_SPQ10KBD")
                .Prompt("Solder Party Q10 BlackBerry Keyboard")
                .Default(false)
                .Help("Enable the Solder Party Q10 BlackBerry Keyboard support.  This\nexposes itself as a standard keyboard at /dev/keypadN.\nThis keyboard exists both as a standalone module and integrated\ninto the Solder Party Keyboard FeatherWing.  Information on this\ncan be found at https://www.solder.party/docs/keyboard-pmod/");
            if (Symbols.InputSpq10kbd.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (InputSpq10kbd.Value)
            {
                Spq10kbdDjoy = this.Config<bool>("SPQ10KBD_DJOY")
                    .Prompt("Joystick Interface for Buttons")
                    .Default(false);
                if (Symbols.Spq10kbdDjoy.Value)
                {
                    Symbols.InputDjoystick.Value = true;
                }

                Spq10kbdRegdbg = this.Config<bool>("SPQ10KBD_REGDBG")
                    .Prompt("Keyboard Register Debug")
                    .Default(false);

                Spq10kbdBufsize = this.Config<int>("SPQ10KBD_BUFSIZE")
                    .Prompt("Keyboard Buffer Size")
                    .Default(10);

                Spq10kbdNpollwaiters = this.Config<int>("SPQ10KBD_NPOLLWAITERS")
                    .Prompt("Max Number of Poll Waiters")
                    .Default(2);
            }

            InputKmatrix = this.Config<bool>("INPUT_KMATRIX")
                .Prompt("Keyboard Matrix Driver")
                .Default(false)
                .Help("Enable support for keyboard matrix input devices with polling-based\nscanning. This driver supports NxM key matrices with debounce and\nanti-ghosting using diodes.");
            if (Symbols.InputKmatrix.Value)
            {
                Symbols.InputKeyboard.Value = true;
            }

            if (InputKmatrix.Value)
            {
                InputKmatrixBufsize = this.Config<int>("INPUT_KMATRIX_BUFSIZE")
                    .Prompt("Keyboard matrix buffer size")
                    .Default(64)
                    .Help("Size of the keyboard event buffer for each open file descriptor.");

                InputKmatrixPollMs = this.Config<int>("INPUT_KMATRIX_POLL_MS")
                    .Prompt("Polling interval (milliseconds)")
                    .Default(10)
                    .Help("Time interval in milliseconds between matrix scans. Smaller values\nprovide lower latency but consume more CPU. Default: 10ms.");

                InputKmatrixDebounce = this.Config<int>("INPUT_KMATRIX_DEBOUNCE")
                    .Prompt("Debounce threshold (scan cycles)")
                    .Default(3)
                    .Help("Number of consecutive scan cycles a key must maintain the same state\nbefore generating a press/release event. Higher values provide more\nrobust debounce but increase latency. Default: 3 cycles.");

                InputKmatrixDevpath = this.Config<string>("INPUT_KMATRIX_DEVPATH")
                    .Prompt("Device path")
                    .Default("/dev/keypad0")
                    .Help("Path where the keyboard matrix device will be registered. Default: /dev/keypad0");

                if (InputKmatrix.Value && Symbols.I2c.Value)
                {
                    InputKmatrixI2c = this.Config<bool>("INPUT_KMATRIX_I2C")
                        .Prompt("Keyboard Matrix via I2C GPIO Expander")
                        .Default(false)
                        .Help("Enable keyboard matrix driver using I2C GPIO expander (PCF8574 or MCP23017).\nRequires I2C support to be enabled.");
                }

                if (InputKmatrixI2c.Value)
                {
                    InputKmatrixI2cPcf8574 = this.Config<bool>("INPUT_KMATRIX_I2C_PCF8574")
                        .Prompt("Use PCF8574 I2C Expander")
                        .Default(false)
                        .Help("Use PCF8574 I2C GPIO expander (8-bit, quasi-bidirectional I/O).\nThis is a simple, low-cost 8-bit I/O expander commonly used in hobbyist projects.");

                    InputKmatrixI2cMcp23017 = this.Config<bool>("INPUT_KMATRIX_I2C_MCP23017")
                        .Prompt("Use MCP23017 I2C Expander")
                        .Default(false)
                        .Help("Use MCP23017 I2C GPIO expander (16-bit, configurable I/O directions).\nThis offers more features and flexibility than PCF8574.");
                }
            }

            InputMpr121Keypad = this.Config<bool>("INPUT_MPR121_KEYPAD")
                .Prompt("MPR121 Touch Keypad Driver")
                .Default(false)
                .Help("Enable support for keypad matrix powered by MPR121.");
            if (Symbols.InputMpr121Keypad.Value)
            {
                Symbols.InputKeyboard.Value = true;
            }

            if (InputMpr121Keypad.Value)
            {
                InputMpr121KeypadBufsize = this.Config<int>("INPUT_MPR121_KEYPAD_BUFSIZE")
                    .Prompt("Keyboard matrix buffer size")
                    .Default(64)
                    .Help("Size of the keyboard event buffer for each open file descriptor.");
            }
        }
    }
}
