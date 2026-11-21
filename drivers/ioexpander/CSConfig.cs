using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Ioexpander;

internal sealed class IoexpanderMenu : Menu
{
    public IoexpanderIoExpanderGpioSupportMenu IoExpanderGpioSupport { get; private set; } = null!;

    internal IoexpanderMenu()
    {
        IoExpanderGpioSupport = this.Add(new IoexpanderIoExpanderGpioSupportMenu());
    }
}

internal sealed class IoexpanderIoExpanderGpioSupportMenu : Menu
{
    public Config<bool> Ioexpander { get; private set; } = null!;
    public Config<bool> IoexpanderRpmsg { get; private set; } = null!;
    public Config<int> IoexpanderRpmsgIntNcallbacks { get; private set; } = null!;
    public Config<bool> IoexpanderDummy { get; private set; } = null!;
    public Config<int> IoexpanderDummyIntNcallbacks { get; private set; } = null!;
    public Config<int> IoexpanderDummyIntPolldelay { get; private set; } = null!;
    public Config<bool> IoexpanderIcjx { get; private set; } = null!;
    public Config<bool> IcjxMultiple { get; private set; } = null!;
    public Config<bool> IcjxIntEnable { get; private set; } = null!;
    public Config<bool> IoexpanderIso1h812g { get; private set; } = null!;
    public Config<bool> Iso1h812gMultiple { get; private set; } = null!;
    public Config<bool> IoexpanderIso1i813t { get; private set; } = null!;
    public Config<bool> Iso1i813tMultiple { get; private set; } = null!;
    public Config<bool> IoexpanderMcp23x08 { get; private set; } = null!;
    public Config<bool> Mcp23x08Multiple { get; private set; } = null!;
    public Config<bool> Mcp23x08IntEnable { get; private set; } = null!;
    public Config<int> Mcp23x08IntNcallbacks { get; private set; } = null!;
    public Config<bool> Mcp23x08IntPoll { get; private set; } = null!;
    public Config<int> Mcp23x08IntPolldelay { get; private set; } = null!;
    public Config<bool> IoexpanderMcp23x17 { get; private set; } = null!;
    public Config<bool> Mcp23x17Multiple { get; private set; } = null!;
    public Config<bool> Mcp23x17IntEnable { get; private set; } = null!;
    public Config<bool> Mcp23x17IntMirror { get; private set; } = null!;
    public Config<int> Mcp23x17IntNcallbacks { get; private set; } = null!;
    public Config<bool> Mcp23x17IntPoll { get; private set; } = null!;
    public Config<int> Mcp23x17IntPolldelay { get; private set; } = null!;
    public Config<bool> IoexpanderPca9555 { get; private set; } = null!;
    public Config<bool> Pca9555Multiple { get; private set; } = null!;
    public Config<bool> Pca9555IntEnable { get; private set; } = null!;
    public Config<int> Pca9555IntNcallbacks { get; private set; } = null!;
    public Config<bool> Pca9555ShadowMode { get; private set; } = null!;
    public Config<bool> Pca9555Retry { get; private set; } = null!;
    public Config<bool> IoexpanderPca9538 { get; private set; } = null!;
    public Config<bool> Pca9538Multiple { get; private set; } = null!;
    public Config<bool> Pca9538IntEnable { get; private set; } = null!;
    public Config<int> Pca9538IntNcallbacks { get; private set; } = null!;
    public Config<bool> Pca9538ShadowMode { get; private set; } = null!;
    public Config<bool> Pca9538Retry { get; private set; } = null!;
    public Config<bool> IoexpanderPca9557 { get; private set; } = null!;
    public Config<bool> Pca9557ShadowMode { get; private set; } = null!;
    public Config<bool> Pca9557Retry { get; private set; } = null!;
    public Config<bool> IoexpanderTca64xx { get; private set; } = null!;
    public Config<bool> Tca64xxMultiple { get; private set; } = null!;
    public Config<bool> Tca64xxIntEnable { get; private set; } = null!;
    public Config<int> Tca64xxIntNcallbacks { get; private set; } = null!;
    public Config<bool> Tca64xxIntPoll { get; private set; } = null!;
    public Config<int> Tca64xxIntPolldelay { get; private set; } = null!;
    public Config<bool> IoexpanderPcf8574 { get; private set; } = null!;
    public Config<bool> Pcf8574Multiple { get; private set; } = null!;
    public Config<bool> Pcf8574IntEnable { get; private set; } = null!;
    public Config<int> Pcf8574IntNcallbacks { get; private set; } = null!;
    public Config<bool> Pcf8574IntPoll { get; private set; } = null!;
    public Config<int> Pcf8574IntPolldelay { get; private set; } = null!;
    public Config<bool> IoexpanderPcf8575 { get; private set; } = null!;
    public Config<bool> Pcf8575Multiple { get; private set; } = null!;
    public Config<bool> IoexpanderSx1509 { get; private set; } = null!;
    public Config<bool> Sx1509Multiple { get; private set; } = null!;
    public Config<bool> Sx1509IntEnable { get; private set; } = null!;
    public Config<bool> Sx1509LedEnable { get; private set; } = null!;
    public Config<int> Sx1509IntNcallbacks { get; private set; } = null!;
    public Config<bool> Sx1509Retry { get; private set; } = null!;
    public Config<bool> IoexpanderAw9523b { get; private set; } = null!;
    public Config<bool> Aw9523bMultiple { get; private set; } = null!;
    public Config<bool> Aw9523bLedEnable { get; private set; } = null!;
    public Config<bool> Aw9523bIntEnable { get; private set; } = null!;
    public Config<int> Aw9523bIntNcallbacks { get; private set; } = null!;
    public Config<bool> Aw9523bShadowMode { get; private set; } = null!;
    public Config<bool> Aw9523bRetry { get; private set; } = null!;
    public Config<bool> IoexpanderIntEnable { get; private set; } = null!;
    public Config<bool> IoexpanderLedEnable { get; private set; } = null!;
    public Config<int> IoexpanderNpins { get; private set; } = null!;
    public Config<bool> IoexpanderMultipin { get; private set; } = null!;
    public Config<bool> DevGpio { get; private set; } = null!;
    public Config<int> DevGpioNpollwaiters { get; private set; } = null!;
    public Config<int> DevGpioNsignals { get; private set; } = null!;
    public Config<bool> GpioLowerHalf { get; private set; } = null!;
    public Config<int> GpioLowerHalfInttype { get; private set; } = null!;

    internal IoexpanderIoExpanderGpioSupportMenu() : base("IO Expander/GPIO Support")
    {
        Ioexpander = this.Config<bool>("IOEXPANDER")
            .Prompt("Enable IO Expander Support")
            .Default(false)
            .Help("This directory holds implementations of IO expander drivers.\nSee include/nuttx/ioexpander/ioexpander.h for registration information.");

        if (Ioexpander.Value)
        {
            if (Symbols.Rpmsg.Value)
            {
                IoexpanderRpmsg = this.Config<bool>("IOEXPANDER_RPMSG")
                    .Prompt("IO expander RPMSG server and client")
                    .Default(false)
                    .Help("This settings enable ioexpander RPMSG server and client.");
                if (Symbols.IoexpanderRpmsg.Value)
                {
                    Symbols.IoexpanderIntEnable.Value = true;
                }
            }

            if (IoexpanderRpmsg.Value)
            {
                IoexpanderRpmsgIntNcallbacks = this.Config<int>("IOEXPANDER_RPMSG_INT_NCALLBACKS")
                    .Prompt("number of ioexpander RPMSG interrupt callbacks")
                    .Default(32)
                    .Help("This set the IO expander number in interrupt callbacks.");
            }

            IoexpanderDummy = this.Config<bool>("IOEXPANDER_DUMMY")
                .Prompt("Simulated I/O Expander")
                .Default(false)
                .Help("Build a simple, simulated I/O Expander chip simulation (for testing\npurposes only).");
            if (Symbols.IoexpanderDummy.Value)
            {
                Symbols.IoexpanderIntEnable.Value = true;
            }

            if (IoexpanderDummy.Value)
            {
                IoexpanderDummyIntNcallbacks = this.Config<int>("IOEXPANDER_DUMMY_INT_NCALLBACKS")
                    .Prompt("Max number of interrupt callbacks")
                    .Default(4)
                    .Help("This is the maximum number of interrupt callbacks supported");

                IoexpanderDummyIntPolldelay = this.Config<int>("IOEXPANDER_DUMMY_INT_POLLDELAY")
                    .Prompt("Interrupt poll delay (used)")
                    .Default(500000)
                    .Help("This microsecond delay defines the polling rate for missed interrupts.");
            }

            if (Symbols.Spi.Value)
            {
                IoexpanderIcjx = this.Config<bool>("IOEXPANDER_ICJX")
                    .Prompt("iC-JX SPI IO expander")
                    .Default(false)
                    .Help("Enable support for the iC-JX expander from iC-Haus GmbH manufacturer.\nSPI peripheral is used for the communication.");
            }

            if (IoexpanderIcjx.Value)
            {
                IcjxMultiple = this.Config<bool>("ICJX_MULTIPLE")
                    .Prompt("Multiple iC-JX Devices")
                    .Default(false)
                    .Help("Can be defined to support multiple iC-JX devices on board.");

                IcjxIntEnable = this.Config<bool>("ICJX_INT_ENABLE")
                    .Prompt("Enable iC-JX Interrupt Support")
                    .Default(false)
                    .Help("Enable driver interrupt functionality");
                if (Symbols.IcjxIntEnable.Value)
                {
                    Symbols.IoexpanderIntEnable.Value = true;
                }
            }

            if (Symbols.Spi.Value)
            {
                IoexpanderIso1h812g = this.Config<bool>("IOEXPANDER_ISO1H812G")
                    .Prompt("ISO1H812G SPI IO expander")
                    .Default(false)
                    .Help("Enable support for the ISO1H812G SPI IO expander.");
            }

            if (IoexpanderIso1h812g.Value)
            {
                Iso1h812gMultiple = this.Config<bool>("ISO1H812G_MULTIPLE")
                    .Prompt("Multiple ISO1H812G Devices")
                    .Default(false)
                    .Help("Can be defined to support multiple ISO1H812G devices on board.");
            }

            if (Symbols.Spi.Value)
            {
                IoexpanderIso1i813t = this.Config<bool>("IOEXPANDER_ISO1I813T")
                    .Prompt("ISO1I813T SPI IO expander")
                    .Default(false)
                    .Help("Enable support for the ISO1I813T SPI IO expander.");
            }

            if (IoexpanderIso1i813t.Value)
            {
                Iso1i813tMultiple = this.Config<bool>("ISO1I813T_MULTIPLE")
                    .Prompt("Multiple ISO1I813T Devices")
                    .Default(false)
                    .Help("Can be defined to support multiple ISO1I813T devices on board.");
            }

            if (Symbols.I2c.Value)
            {
                IoexpanderMcp23x08 = this.Config<bool>("IOEXPANDER_MCP23X08")
                    .Prompt("MCP23008/MCP23S08 I2C/SPI IO expander")
                    .Default(false)
                    .Help("Enable support for the MCP23008/MCP23S08 IO Expander");
            }

            if (IoexpanderMcp23x08.Value)
            {
                Mcp23x08Multiple = this.Config<bool>("MCP23X08_MULTIPLE")
                    .Prompt("Multiple MCP23x08 Devices")
                    .Default(false)
                    .Help("Can be defined to support multiple MCP23x08 devices on board.");

                Mcp23x08IntEnable = this.Config<bool>("MCP23X08_INT_ENABLE")
                    .Prompt("Enable MCP23x08 Interrupt Support")
                    .Default(false)
                    .Help("Enable driver interrupt functionality");
                if (Symbols.Mcp23x08IntEnable.Value)
                {
                    Symbols.IoexpanderIntEnable.Value = true;
                }

                if (Mcp23x08IntEnable.Value)
                {
                    Mcp23x08IntNcallbacks = this.Config<int>("MCP23X08_INT_NCALLBACKS")
                        .Prompt("Max number of interrupt callbacks")
                        .Default(4)
                        .Help("This is the maximum number of interrupt callbacks supported");
                }

                Mcp23x08IntPoll = this.Config<bool>("MCP23X08_INT_POLL")
                    .Prompt("Enable interrupt poll")
                    .Default(false)
                    .Help("Enable polling for missed interrupts.");

                if (Mcp23x08IntPoll.Value)
                {
                    Mcp23x08IntPolldelay = this.Config<int>("MCP23X08_INT_POLLDELAY")
                        .Prompt("Interrupt poll delay (used)")
                        .Default(500000)
                        .Help("This microsecond delay defines the polling rate for missed interrupts.");
                }
            }

            if (Symbols.I2c.Value)
            {
                IoexpanderMcp23x17 = this.Config<bool>("IOEXPANDER_MCP23X17")
                    .Prompt("MCP23017/MCP23S17 I2C/SPI IO expander")
                    .Default(false)
                    .Help("Enable support for the MCP23017/MCP23S17 IO Expander");
            }

            if (IoexpanderMcp23x17.Value)
            {
                Mcp23x17Multiple = this.Config<bool>("MCP23X17_MULTIPLE")
                    .Prompt("Multiple MCP23x17 Devices")
                    .Default(false)
                    .Help("Can be defined to support multiple MCP23x17 devices on board.");

                Mcp23x17IntEnable = this.Config<bool>("MCP23X17_INT_ENABLE")
                    .Prompt("Enable MCP23x17 Interrupt Support")
                    .Default(false)
                    .Help("Enable driver interrupt functionality");
                if (Symbols.Mcp23x17IntEnable.Value)
                {
                    Symbols.IoexpanderIntEnable.Value = true;
                }

                Mcp23x17IntMirror = this.Config<bool>("MCP23X17_INT_MIRROR")
                    .Prompt("Enable MCP23x17 Interrupt Mirror")
                    .Default(false)
                    .Help("Enable driver interrupt mirror functionality");
                if (Symbols.Mcp23x17IntMirror.Value)
                {
                    Symbols.Mcp23x17IntEnable.Value = true;
                }

                if (Mcp23x17IntEnable.Value)
                {
                    Mcp23x17IntNcallbacks = this.Config<int>("MCP23X17_INT_NCALLBACKS")
                        .Prompt("Max number of interrupt callbacks")
                        .Default(4)
                        .Help("This is the maximum number of interrupt callbacks supported");
                }

                Mcp23x17IntPoll = this.Config<bool>("MCP23X17_INT_POLL")
                    .Prompt("Enable interrupt poll")
                    .Default(false)
                    .Help("Enable polling for missed interrupts.");

                if (Mcp23x17IntPoll.Value)
                {
                    Mcp23x17IntPolldelay = this.Config<int>("MCP23X17_INT_POLLDELAY")
                        .Prompt("Interrupt poll delay (used)")
                        .Default(500000)
                        .Help("This microsecond delay defines the polling rate for missed interrupts.");
                }
            }

            if (Symbols.I2c.Value)
            {
                IoexpanderPca9555 = this.Config<bool>("IOEXPANDER_PCA9555")
                    .Prompt("PCA9555 I2C IO expander")
                    .Default(false)
                    .Help("Enable support for the NXP PCA9555 IO Expander");
            }

            if (IoexpanderPca9555.Value)
            {
                Pca9555Multiple = this.Config<bool>("PCA9555_MULTIPLE")
                    .Prompt("Multiple PCA9555 Devices")
                    .Default(false)
                    .Help("Can be defined to support multiple PCA9555 devices on board.");

                Pca9555IntEnable = this.Config<bool>("PCA9555_INT_ENABLE")
                    .Prompt("Enable PCA9555 Interrupt Support")
                    .Default(false)
                    .Help("Enable driver interrupt functionality");
                if (Symbols.Pca9555IntEnable.Value)
                {
                    Symbols.IoexpanderIntEnable.Value = true;
                }

                if (Pca9555IntEnable.Value)
                {
                    Pca9555IntNcallbacks = this.Config<int>("PCA9555_INT_NCALLBACKS")
                        .Prompt("Max number of interrupt callbacks")
                        .Default(4)
                        .Help("This is the maximum number of interrupt callbacks supported");
                }

                Pca9555ShadowMode = this.Config<bool>("PCA9555_SHADOW_MODE")
                    .Prompt("Use Shadow Mode instead of Read-Modify-Write Operations")
                    .Default(false)
                    .Help("This setting enables a mode where the output and pin\nconfiguration registers are held in RAM.\nWith this for example we do not need to read back the\noutput-register every time we want to change one pin.\nWe do instead change the bit in the internal register\nand then just write this register to the IO-Expander.\nThis reduces bus traffic and eliminates the problem of\nEMC-caused toggling of output pins.");

                Pca9555Retry = this.Config<bool>("PCA9555_RETRY")
                    .Prompt("Retry to send commands and data at I2C communication errors")
                    .Default(false)
                    .Help("Retry to send commands and data if a I2C-communication\nerror occurs (eg. caused by EMC).");
            }

            if (Symbols.I2c.Value)
            {
                IoexpanderPca9538 = this.Config<bool>("IOEXPANDER_PCA9538")
                    .Prompt("PCA9538 I2C IO expander")
                    .Default(false)
                    .Help("Enable support for the NXP PCA9538 IO Expander");
            }

            if (IoexpanderPca9538.Value)
            {
                Pca9538Multiple = this.Config<bool>("PCA9538_MULTIPLE")
                    .Prompt("Multiple PCA9538 Devices")
                    .Default(false)
                    .Help("Can be defined to support multiple PCA9538 devices on board.");

                Pca9538IntEnable = this.Config<bool>("PCA9538_INT_ENABLE")
                    .Prompt("Enable PCA9538 Interrupt Support")
                    .Default(false)
                    .Help("Enable driver interrupt functionality");
                if (Symbols.Pca9538IntEnable.Value)
                {
                    Symbols.IoexpanderIntEnable.Value = true;
                }

                if (Pca9538IntEnable.Value)
                {
                    Pca9538IntNcallbacks = this.Config<int>("PCA9538_INT_NCALLBACKS")
                        .Prompt("Max number of interrupt callbacks")
                        .Default(4)
                        .Help("This is the maximum number of interrupt callbacks supported");
                }

                Pca9538ShadowMode = this.Config<bool>("PCA9538_SHADOW_MODE")
                    .Prompt("Use Shadow Mode instead of Read-Modify-Write Operations")
                    .Default(false)
                    .Help("This setting enables a mode where the output and pin\nconfiguration registers are held in RAM.\nWith this for example we do not need to read back the\noutput-register every time we want to change one pin.\nWe do instead change the bit in the internal register\nand then just write this register to the IO-Expander.\nThis reduces bus traffic and eliminates the problem of\nEMC-caused toggling of output pins.");

                Pca9538Retry = this.Config<bool>("PCA9538_RETRY")
                    .Prompt("Retry to send commands and data at I2C communication errors")
                    .Default(false)
                    .Help("Retry to send commands and data if a I2C-communication\nerror occurs (eg. caused by EMC).");
            }

            if (Symbols.I2c.Value)
            {
                IoexpanderPca9557 = this.Config<bool>("IOEXPANDER_PCA9557")
                    .Prompt("PCA9557 I2C IO expander")
                    .Default(false)
                    .Help("Enable support for the NXP PCA9557 IO Expander");
            }

            if (IoexpanderPca9557.Value)
            {
                Pca9557ShadowMode = this.Config<bool>("PCA9557_SHADOW_MODE")
                    .Prompt("Use Shadow Mode instead of Read-Modify-Write Operations")
                    .Default(false)
                    .Help("This setting enables a mode where the output and pin\nconfiguration registers are held in RAM.\nWith this for example we do not need to read back the\noutput-register every time we want to change one pin.\nWe do instead change the bit in the internal register\nand then just write this register to the IO-Expander.\nThis reduces bus traffic and eliminates the problem of\nEMC-caused toggling of output pins.");

                Pca9557Retry = this.Config<bool>("PCA9557_RETRY")
                    .Prompt("Retry to send commands and data at I2C communication errors")
                    .Default(false)
                    .Help("Retry to send commands and data if a I2C-communication\nerror occurs (eg. caused by EMC).");
            }

            if (Symbols.I2c.Value && Symbols.Experimental.Value)
            {
                IoexpanderTca64xx = this.Config<bool>("IOEXPANDER_TCA64XX")
                    .Prompt("TCA64XX I2C IO expander")
                    .Default(false)
                    .Help("Enable support for the TCA64XX IO Expander");
            }

            if (IoexpanderTca64xx.Value)
            {
                Tca64xxMultiple = this.Config<bool>("TCA64XX_MULTIPLE")
                    .Prompt("Multiple TCA64XX Devices")
                    .Default(false)
                    .Help("Can be defined to support multiple TCA64XX devices on board.");

                Tca64xxIntEnable = this.Config<bool>("TCA64XX_INT_ENABLE")
                    .Prompt("Enable TCA64XX Interrupt Support")
                    .Default(false)
                    .Help("Enable driver interrupt functionality");
                if (Symbols.Tca64xxIntEnable.Value)
                {
                    Symbols.IoexpanderIntEnable.Value = true;
                }

                if (Tca64xxIntEnable.Value)
                {
                    Tca64xxIntNcallbacks = this.Config<int>("TCA64XX_INT_NCALLBACKS")
                        .Prompt("Max number of interrupt callbacks")
                        .Default(4)
                        .Help("This is the maximum number of interrupt callbacks supported");
                }

                Tca64xxIntPoll = this.Config<bool>("TCA64XX_INT_POLL")
                    .Prompt("Enable interrupt poll")
                    .Default(false)
                    .Help("Enable polling for missed interrupts.");

                if (Tca64xxIntPoll.Value)
                {
                    Tca64xxIntPolldelay = this.Config<int>("TCA64XX_INT_POLLDELAY")
                        .Prompt("Interrupt poll delay (used)")
                        .Default(500000)
                        .Help("This microsecond delay defines the polling rate for missed interrupts.");
                }
            }

            if (Symbols.I2c.Value && Symbols.Experimental.Value)
            {
                IoexpanderPcf8574 = this.Config<bool>("IOEXPANDER_PCF8574")
                    .Prompt("PCF8574 I2C IO expander")
                    .Default(false)
                    .Help("Enable support for the PCF8574 IO Expander");
            }

            if (IoexpanderPcf8574.Value)
            {
                Pcf8574Multiple = this.Config<bool>("PCF8574_MULTIPLE")
                    .Prompt("Multiple PCF8574 Devices")
                    .Default(false)
                    .Help("Can be defined to support multiple PCF8574 devices on board.");

                Pcf8574IntEnable = this.Config<bool>("PCF8574_INT_ENABLE")
                    .Prompt("Enable PCF8574 Interrupt Support")
                    .Default(false)
                    .Help("Enable driver interrupt functionality");
                if (Symbols.Pcf8574IntEnable.Value)
                {
                    Symbols.IoexpanderIntEnable.Value = true;
                }

                if (Pcf8574IntEnable.Value)
                {
                    Pcf8574IntNcallbacks = this.Config<int>("PCF8574_INT_NCALLBACKS")
                        .Prompt("Max number of interrupt callbacks")
                        .Default(4)
                        .Help("This is the maximum number of interrupt callbacks supported");
                }

                Pcf8574IntPoll = this.Config<bool>("PCF8574_INT_POLL")
                    .Prompt("Enable interrupt poll")
                    .Default(false)
                    .Help("Enable polling for missed interrupts.");

                if (Pcf8574IntPoll.Value)
                {
                    Pcf8574IntPolldelay = this.Config<int>("PCF8574_INT_POLLDELAY")
                        .Prompt("Interrupt poll delay (used)")
                        .Default(500000)
                        .Help("This microsecond delay defines the polling rate for missed interrupts.");
                }
            }

            if (Symbols.I2c.Value)
            {
                IoexpanderPcf8575 = this.Config<bool>("IOEXPANDER_PCF8575")
                    .Prompt("PCF8575 I2C IO expander")
                    .Default(false)
                    .Help("Enable support for 16 bit PCF8575 IO Expander. Software driver\ninterrupt is currently not supported therefore decated HW interrupt\npin should be used.");
            }

            if (IoexpanderPcf8575.Value)
            {
                Pcf8575Multiple = this.Config<bool>("PCF8575_MULTIPLE")
                    .Prompt("Multiple PCF8575 Devices")
                    .Default(false)
                    .Help("Can be defined to support multiple PCF8575 devices on board.");
            }

            if (Symbols.I2c.Value)
            {
                IoexpanderSx1509 = this.Config<bool>("IOEXPANDER_SX1509")
                    .Prompt("SX1509 I2C IO expander")
                    .Default(false)
                    .Help("Enable support for the SX1509 IO Expander");
            }

            if (IoexpanderSx1509.Value)
            {
                Sx1509Multiple = this.Config<bool>("SX1509_MULTIPLE")
                    .Prompt("Multiple SX1509 Devices")
                    .Default(false)
                    .Help("Can be defined to support multiple SX1509 devices on board.");

                Sx1509IntEnable = this.Config<bool>("SX1509_INT_ENABLE")
                    .Prompt("Enable SX1509 Interrupt Support")
                    .Default(false)
                    .Help("Enable driver interrupt functionality");
                if (Symbols.Sx1509IntEnable.Value)
                {
                    Symbols.IoexpanderIntEnable.Value = true;
                }

                Sx1509LedEnable = this.Config<bool>("SX1509_LED_ENABLE")
                    .Prompt("Enable SX1509 LED Support")
                    .Default(false)
                    .Help("Enable driver LED functionality");
                if (Symbols.Sx1509LedEnable.Value)
                {
                    Symbols.IoexpanderLedEnable.Value = true;
                }

                if (Sx1509IntEnable.Value)
                {
                    Sx1509IntNcallbacks = this.Config<int>("SX1509_INT_NCALLBACKS")
                        .Prompt("Max number of interrupt callbacks")
                        .Default(4)
                        .Help("This is the maximum number of interrupt callbacks supported");
                }

                Sx1509Retry = this.Config<bool>("SX1509_RETRY")
                    .Prompt("Retry to send commands and data at I2C communication errors")
                    .Default(false)
                    .Help("Retry to send commands and data if a I2C-communication\nerror occurs (eg. caused by EMC).");
            }

            if (Symbols.I2c.Value)
            {
                IoexpanderAw9523b = this.Config<bool>("IOEXPANDER_AW9523B")
                    .Prompt("AW9523B I2C IO expander")
                    .Default(false)
                    .Help("Enable support for the Awinic AW9523B IO Expander");
            }

            if (IoexpanderAw9523b.Value)
            {
                Aw9523bMultiple = this.Config<bool>("AW9523B_MULTIPLE")
                    .Prompt("Multiple AW9523B Devices")
                    .Default(false)
                    .Help("Can be defined to support multiple AW9523B devices on board.");

                Aw9523bLedEnable = this.Config<bool>("AW9523B_LED_ENABLE")
                    .Prompt("Enable AW9523B LED Support")
                    .Default(true)
                    .Help("Enable driver LED functionality");

                Aw9523bIntEnable = this.Config<bool>("AW9523B_INT_ENABLE")
                    .Prompt("Enable AW9523B Interrupt Support")
                    .Default(false)
                    .Help("Enable driver interrupt functionality");
                if (Symbols.Aw9523bIntEnable.Value)
                {
                    Symbols.IoexpanderIntEnable.Value = true;
                }

                if (Aw9523bIntEnable.Value)
                {
                    Aw9523bIntNcallbacks = this.Config<int>("AW9523B_INT_NCALLBACKS")
                        .Prompt("Max number of interrupt callbacks")
                        .Default(4)
                        .Help("This is the maximum number of interrupt callbacks supported");
                }

                Aw9523bShadowMode = this.Config<bool>("AW9523B_SHADOW_MODE")
                    .Prompt("Use Shadow Mode instead of Read-Modify-Write Operations")
                    .Default(false)
                    .Help("This setting enables a mode where the output and pin\nconfiguration registers are held in RAM.\nWith this for example we do not need to read back the\noutput-register every time we want to change one pin.\nWe do instead change the bit in the internal register\nand then just write this register to the IO-Expander.\nThis reduces bus traffic and eliminates the problem of\nEMC-caused toggling of output pins.");

                Aw9523bRetry = this.Config<bool>("AW9523B_RETRY")
                    .Prompt("Retry to send commands and data at I2C communication errors")
                    .Default(false)
                    .Help("Retry to send commands and data if a I2C-communication\nerror occurs (eg. caused by EMC).");
            }

            IoexpanderIntEnable = this.Config<bool>("IOEXPANDER_INT_ENABLE")
                .Default(false)
                .Help("This is the global INT supported flag for io expanders");

            IoexpanderLedEnable = this.Config<bool>("IOEXPANDER_LED_ENABLE")
                .Default(false)
                .Help("This is the global LED supported flag for io expanders");
            if (Symbols.IoexpanderLedEnable.Value)
            {
                Symbols.Userled.Value = true;
            }

            IoexpanderNpins = this.Config<int>("IOEXPANDER_NPINS")
                .Prompt("Number of pins")
                .Default(16)
                .Help("Maximum number of pins supported per driver.");

            IoexpanderMultipin = this.Config<bool>("IOEXPANDER_MULTIPIN")
                .Prompt("Support multi-pin access routines")
                .Default(false)
                .Help("This settings enable the definition of routines for\noptimized simultaneous access to multiple pins.");
        }

        DevGpio = this.Config<bool>("DEV_GPIO")
            .Prompt("GPIO driver")
            .Default(false)
            .Help("Enables a simple GPIO input/output driver to support application-\nspace testing of hardware.");

        if (DevGpio.Value)
        {
            DevGpioNpollwaiters = this.Config<int>("DEV_GPIO_NPOLLWAITERS")
                .Prompt("Max number of polls")
                .Default(1)
                .Help("The maximum number of polls that can be registered with the GPIO\ndriver");
        }

        if (DevGpio.Value && !Symbols.DisableAllSignals.Value)
        {
            DevGpioNsignals = this.Config<int>("DEV_GPIO_NSIGNALS")
                .Prompt("Max number of signals")
                .Default(1)
                .Help("The maximum number of signals that can be registered with the GPIO\ndriver");
        }

        if (DevGpio.Value && Ioexpander.Value)
        {
            GpioLowerHalf = this.Config<bool>("GPIO_LOWER_HALF")
                .Prompt("GPIO Lower Half")
                .Default(false)
                .Help("Enable support for a lower half driver that provides GPIO driver\nsupport for I/O expander pins.");
        }

        if (GpioLowerHalf.Value)
        {
            GpioLowerHalfInttype = this.Config<int>("GPIO_LOWER_HALF_INTTYPE")
                .Prompt("default interrupt type for GPIO_INTERRUPT_PIN pintype")
                .Default(14)
                .Help("This is the default interrupt type (IOEXPANDER_VAL_BOTH) for\nGPIO_INTERRUPT_PIN pintype in gplf driver register.");
        }
    }
}
