using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.I2s;

internal sealed class I2sMenu : Menu
{
    public Config<bool> I2s { get; private set; } = null!;
    public Config<bool> AudioI2schar { get; private set; } = null!;
    public Config<int> AudioI2scharRxtimeout { get; private set; } = null!;
    public Config<int> AudioI2scharTxtimeout { get; private set; } = null!;

    internal I2sMenu()
    {
        I2s = this.Config<bool>("I2S", isMenu: true)
            .Prompt("I2S Driver Support")
            .Default(false)
            .Help("This selection enables selection of common I2S options.  This option\nshould be enabled by all platforms that support I2S interfaces.\nSee include/nuttx/audio/i2s.h for further I2S driver information.");

        if (I2s.Value)
        {
            AudioI2schar = this.Config<bool>("AUDIO_I2SCHAR")
                .Prompt("I2S character driver (for testing only)")
                .Default(false)
                .Help("This selection enables a simple character driver that supports I2S\ntransfers via a read() and write().  The intent of this driver is to\nsupport I2S testing.  It is not an audio driver but does conform to\nsome of the buffer management heuristics of an audio driver.  It is\nnot suitable for use in any real driver application in its current\nform.");

            if (AudioI2schar.Value)
            {
                AudioI2scharRxtimeout = this.Config<int>("AUDIO_I2SCHAR_RXTIMEOUT")
                    .Prompt("RX timeout")
                    .Default(0)
                    .Help("This is a fixed timeout value that will be used for all receiver\ntransfers.  This is in units of system clock ticks (configurable).\nThe special value of zero disables RX timeouts.  Default: 0");

                AudioI2scharTxtimeout = this.Config<int>("AUDIO_I2SCHAR_TXTIMEOUT")
                    .Prompt("TX timeout")
                    .Default(0)
                    .Help("This is a fixed timeout value that will be used for all transmitter\ntransfers.  This is in units of system clock ticks (configurable).\nThe special value of zero disables RX timeouts.  Default: 0");
            }
        }
    }
}
