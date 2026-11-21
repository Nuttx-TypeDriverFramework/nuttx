using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.I2c;

internal sealed class I2cMenu : Menu
{
    public Config<bool> ArchHaveI2creset { get; private set; } = null!;
    public Config<bool> BoardHaveI2cmux { get; private set; } = null!;
    public Config<bool> I2c { get; private set; } = null!;
    public Config<bool> I2cSlave { get; private set; } = null!;
    public I2cSlaveSupportMenu SlaveSupport { get; private set; } = null!;
    public Config<bool> I2cPolled { get; private set; } = null!;
    public Config<bool> I2cReset { get; private set; } = null!;
    public Config<bool> I2cTrace { get; private set; } = null!;
    public Config<int> I2cNtrace { get; private set; } = null!;
    public Config<bool> I2cBitbang { get; private set; } = null!;
    public Config<bool> I2cBitbangNoDelay { get; private set; } = null!;
    public Config<int> I2cBitbangGpioOverhead { get; private set; } = null!;
    public Config<int> I2cBitbangTimeout { get; private set; } = null!;
    public Config<bool> I2cBitbangClockStretching { get; private set; } = null!;
    public Config<bool> I2cBitbangIoexpander { get; private set; } = null!;
    public Config<bool> I2cDriver { get; private set; } = null!;
    public I2cMultiplexerSupportMenu MultiplexerSupport { get; private set; } = null!;

    internal I2cMenu()
    {
        ArchHaveI2creset = this.Config<bool>("ARCH_HAVE_I2CRESET")
            .Default(false);

        BoardHaveI2cmux = this.Config<bool>("BOARD_HAVE_I2CMUX")
            .Default(false);

        I2c = this.Config<bool>("I2C", isMenu: true)
            .Prompt("I2C Driver Support")
            .Default(false)
            .Help("This selection enables building of the \"upper-half\" I2C driver.\nSee include/nuttx/i2c/i2c_master.h for further I2C driver information.");

        if (I2c.Value)
        {
            I2cSlave = this.Config<bool>("I2C_SLAVE")
                .Prompt("I2C Slave")
                .Default(false);

            SlaveSupport = this.Add(new I2cSlaveSupportMenu());

            I2cPolled = this.Config<bool>("I2C_POLLED")
                .Prompt("Polled I2C (no interrupts)")
                .Default(false);

            if (ArchHaveI2creset.Value)
            {
                I2cReset = this.Config<bool>("I2C_RESET")
                    .Prompt("Support I2C reset interface method")
                    .Default(false);
            }

            I2cTrace = this.Config<bool>("I2C_TRACE")
                .Prompt("Enable I2C trace debug")
                .Default(false);

            if (I2cTrace.Value)
            {
                I2cNtrace = this.Config<int>("I2C_NTRACE")
                    .Prompt("Number of I2C trace records")
                    .Default(32);
            }

            I2cBitbang = this.Config<bool>("I2C_BITBANG")
                .Prompt("I2C bitbang implementation")
                .Default(false)
                .Help("Enable support for a bitbang implementation of I2C");

            if (I2cBitbang.Value)
            {
                I2cBitbangNoDelay = this.Config<bool>("I2C_BITBANG_NO_DELAY")
                    .Prompt("Do not add delay")
                    .Default(false)
                    .Help("If you want to go full speed (depending on how fast pins can be toggled)\nyou can enable this option. This will not respect the desired frequency\nset during the I2C transfer operation.");

                if (!I2cBitbangNoDelay.Value)
                {
                    I2cBitbangGpioOverhead = this.Config<int>("I2C_BITBANG_GPIO_OVERHEAD")
                        .Prompt("GPIO overhead")
                        .Default(0)
                        .Help("Overhead of GPIO toggling operation to consider when computing\ndelays. This overhead will be subtracted from sleep times to achieve\ndesired frequency.");
                }

                I2cBitbangTimeout = this.Config<int>("I2C_BITBANG_TIMEOUT")
                    .Prompt("I2C timeout")
                    .Default(1000)
                    .Help("Timeout (microseconds) to abort wait on slave.");

                I2cBitbangClockStretching = this.Config<bool>("I2C_BITBANG_CLOCK_STRETCHING")
                    .Prompt("Support clock stretching")
                    .Default(false)
                    .Help("This enables I2C clock stretching. This requires the hardware to set\nthe pin into open-collector mode (master sets SCL high and waits until\nslave stops holding it low).");

                if (Symbols.Ioexpander.Value)
                {
                    I2cBitbangIoexpander = this.Config<bool>("I2C_BITBANG_IOEXPANDER")
                        .Prompt("Support the ioexpander lower half of i2c bitbang")
                        .Default(false)
                        .Help("Using ioexpander to control gpio to implement i2c bitbang function.");
                }
            }

            I2cDriver = this.Config<bool>("I2C_DRIVER")
                .Prompt("I2C character driver")
                .Default(false)
                .Help("Build in support for a character driver at /dev/i2c[N] that may be\nused to perform I2C bus transfers from applications.  The intent of\nthis driver is to support I2C testing.  It is not suitable for use\nin any real driver application.");

            MultiplexerSupport = this.Add(new I2cMultiplexerSupportMenu());
        }
    }
}

internal sealed class I2cSlaveSupportMenu : Menu
{
    public Config<bool> I2cSlaveDriver { get; private set; } = null!;
    public Config<int> I2cSlaveReadbufsize { get; private set; } = null!;
    public Config<int> I2cSlaveWritebufsize { get; private set; } = null!;
    public Config<int> I2cSlaveNpollwaiters { get; private set; } = null!;

    internal I2cSlaveSupportMenu() : base("I2C Slave Support")
    {
        I2cSlaveDriver = this.Config<bool>("I2C_SLAVE_DRIVER")
            .Prompt("I2C Slave driver")
            .Default(false)
            .Help("Enable I2C Slave driver");

        if (I2cSlaveDriver.Value)
        {
            I2cSlaveReadbufsize = this.Config<int>("I2C_SLAVE_READBUFSIZE")
                .Prompt("I2C Slave driver read buffer size")
                .Default(32)
                .Help("I2C Slave read buffer size");
        }

        if (I2cSlaveDriver.Value)
        {
            I2cSlaveWritebufsize = this.Config<int>("I2C_SLAVE_WRITEBUFSIZE")
                .Prompt("I2C Slave driver write buffer size")
                .Default(32)
                .Help("I2C Slave write buffer size");
        }

        if (I2cSlaveDriver.Value)
        {
            I2cSlaveNpollwaiters = this.Config<int>("I2C_SLAVE_NPOLLWAITERS")
                .Prompt("Number of i2c slave poll waiters")
                .Default(1)
                .Help("Number of waiters to i2c slave poll");
        }
    }
}

internal sealed class I2cMultiplexerSupportMenu : Menu
{
    public Config<bool> I2cmultiplexerPca9540bdp { get; private set; } = null!;
    public Config<bool> I2cmultiplexerTca9548a { get; private set; } = null!;

    internal I2cMultiplexerSupportMenu() : base("I2C Multiplexer Support")
    {
        if (Symbols.I2c.Value)
        {
            I2cmultiplexerPca9540bdp = this.Config<bool>("I2CMULTIPLEXER_PCA9540BDP")
                .Prompt("PCA9540BDP NXP multiplexer")
                .Default(false)
                .Help("Enable support for the NXP PCA9540BDP i2c multiplexer");
            if (Symbols.I2cmultiplexerPca9540bdp.Value)
            {
                Symbols.BoardHaveI2cmux.Value = true;
            }
        }

        if (Symbols.I2c.Value)
        {
            I2cmultiplexerTca9548a = this.Config<bool>("I2CMULTIPLEXER_TCA9548A")
                .Prompt("TCA9548A TI multiplexer")
                .Default(false)
                .Help("Enable support for the TI TCA9548A i2c multiplexer");
            if (Symbols.I2cmultiplexerTca9548a.Value)
            {
                Symbols.BoardHaveI2cmux.Value = true;
            }
        }
    }
}
