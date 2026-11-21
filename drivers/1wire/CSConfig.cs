using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers._1wire;

internal sealed class Value1wireMenu : Menu
{
    public Config<bool> Value1wire { get; private set; } = null!;
    public Config<bool> Value1wireDs28e17 { get; private set; } = null!;
    public Config<bool> Value1wireEeDs2xxx { get; private set; } = null!;
    public Config<int> Value1wireEeDs2xxxMemsonbus { get; private set; } = null!;

    internal Value1wireMenu()
    {
        Value1wire = this.Config<bool>("1WIRE", isMenu: true)
            .Prompt("1wire Device Support")
            .Default(false)
            .Help("Drivers for various 1wire devices.");

        if (Value1wire.Value)
        {
            if (Symbols.I2c.Value)
            {
                Value1wireDs28e17 = this.Config<bool>("1WIRE_DS28E17")
                    .Prompt("DS28E17 1-wire to I2C converter")
                    .Default(false)
                    .Help("Enable support for the Maxim DS28E17 1-wire to I2C converter");
            }

            if (Value1wire.Value)
            {
                Value1wireEeDs2xxx = this.Config<bool>("1WIRE_EE_DS2XXX")
                    .Prompt("Support for Maxim/Analog Devices 1wire DS2XXX EEPROM devices")
                    .Default(false)
                    .Help("Enable support for 1WIRE DS2XXX EEPROMs.\nThe list of supported devices:\nDS2430:   32 bytes, 1 page\nDS2431:   128 bytes, 4 pages\nDS2432:   128 bytes, 4 pages\nDS2433:   512 bytes, 16 pages\nDS28E04:  512 bytes, 16 pages\nDS28E07:  128 bytes, 4 pages\nDS28EC20: 2560 bytes, 32 pages");
            }

            if (Value1wireEeDs2xxx.Value)
            {
                Value1wireEeDs2xxxMemsonbus = this.Config<int>("1WIRE_EE_DS2XXX_MEMSONBUS")
                    .Prompt("Maximum number of DS2XXX eeproms on the same bus")
                    .Default(10);
            }
        }
    }
}
