using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Lcd;

internal sealed class LcdMenu : Menu
{
    public LcdDriverSupportMenu DriverSupport { get; private set; } = null!;

    internal LcdMenu()
    {
        DriverSupport = this.Add(new LcdDriverSupportMenu());
    }
}

internal sealed class LcdDriverSupportMenu : Menu
{
    public Config<bool> Lcd { get; private set; } = null!;
    public Config<bool> LcdPackedmsfirst { get; private set; } = null!;
    public Config<bool> LcdDev { get; private set; } = null!;
    public Config<bool> LcdFramebuffer { get; private set; } = null!;
    public Config<bool> LcdExterninit { get; private set; } = null!;
    public LcdDriverSelectionMenu DriverSelection { get; private set; } = null!;
    public Config<bool> Slcd { get; private set; } = null!;
    public Config<bool> SlcdConsole { get; private set; } = null!;
    public Config<bool> LcdLcd1602 { get; private set; } = null!;
    public Config<bool> LcdBackpack { get; private set; } = null!;
    public Config<bool> LcdSt7032 { get; private set; } = null!;
    public Config<bool> LcdHt16k33 { get; private set; } = null!;
    public Config<bool> LcdHt16k33MultModule { get; private set; } = null!;
    public Config<int> LcdHt16k33NumberModules { get; private set; } = null!;
    public Config<bool> LcdOther { get; private set; } = null!;
    public Config<bool> LcdTda19988 { get; private set; } = null!;

    internal LcdDriverSupportMenu() : base("LCD Driver Support")
    {
        Lcd = this.Config<bool>("LCD", isMenu: true)
            .Prompt("Graphic LCD Driver Support")
            .Default(false)
            .Help("Drivers for parallel and serial LCD and OLED type devices.  These\ndrivers support interfaces as defined in include/nuttx/lcd/lcd.h\n\nThis selection is necessary to enable support for LCD drivers in\ndrivers/lcd as well as for board-specific LCD drivers in the boards/\nsubdirectories.");

        if (Lcd.Value)
        {
            LcdPackedmsfirst = this.Config<bool>("LCD_PACKEDMSFIRST")
                .Default(false);

            this.Comment("Common Graphic LCD Settings");

            LcdDev = this.Config<bool>("LCD_DEV")
                .Prompt("LCD character device")
                .Default(false)
                .Help("This option enables support for a character driver which exposes\nLCD operations to userspace via ioctl() commands. This is useful when\nnot using NXGraphics but an alternative graphics library such as LVGL.");

            LcdFramebuffer = this.Config<bool>("LCD_FRAMEBUFFER")
                .Prompt("LCD framebuffer front end")
                .Default(false)
                .Help("Enable a \"front end\" that converts an sequential LCD driver into a\nstandard, NuttX frame buffer driver.\n\nNOTE: Some LCD drivers implement an internal framebuffer for\nefficiency reasons but do not export a framebuffer interface.  So\nthose LCD cannot be used as framebuffer drivers.  If the option is\navailable, then such internal framebuffer support should be\ndisabled because this external common framebuffer interface will\nprovide the necessary buffering.");
            if (Symbols.LcdFramebuffer.Value)
            {
                Symbols.FbUpdate.Value = true;
            }

            if (LcdFramebuffer.Value)
            {
                LcdExterninit = this.Config<bool>("LCD_EXTERNINIT")
                    .Prompt("External LCD Initialization")
                    .Default(false)
                    .Help("Define to support external LCD initialization by platform-specific\ncode.  If this option is defined, then the LCD framebuffer\nemulation will call board_graphics_setup() to initialize the\ngraphics device.  This option is necessary if display is used that\ncannot be initialized using the standard LCD interfaces.");
            }

            DriverSelection = this.Add(new LcdDriverSelectionMenu());
        }

        this.Comment("Character/Segment LCD Devices");

        Slcd = this.Config<bool>("SLCD", isMenu: true)
            .Prompt("Alphanumeric/Segment LCD Devices")
            .Default(false)
            .Help("Drivers for Alphanumeric and Segment LCDs (SLCDs).  These\ndrivers support interfaces as defined in include/nuttx/lcd/slcd_ioctl.h\namd slcd_codec.h\n\nThis selection is necessary to enable support for SLCD drivers in\ndrivers/lcd as well as for board-specific LCD drivers in the boards/\nsubdirectories.");

        if (Slcd.Value)
        {
            SlcdConsole = this.Config<bool>("SLCD_CONSOLE")
                .Prompt("SLCD console output")
                .Default(false)
                .Help("It is possible to use an SLCD to provide console output.  This option\nenables that possibility.\n\nAt present, only one architecture supports this option (M16C).\nHowever, this feature could be provided by other architectures in\nthe future.");

            LcdLcd1602 = this.Config<bool>("LCD_LCD1602")
                .Prompt("LCD 1602")
                .Default(false)
                .Help("Enable support for LCD1602 devices.  LCD1602 is based on the Hitachi\nHD44780U LCD controller.  See also include/nuttx/lcd/hd4478ou.h.\n\nNOTE:  There is no common implementation of the LCD1602 driver.\nRather, there are board-by-board implementations.");

            if (Symbols.I2c.Value)
            {
                LcdBackpack = this.Config<bool>("LCD_BACKPACK")
                    .Prompt("PCF8574 LCD Backpack")
                    .Default(false)
                    .Help("Enable support for PCF8574 LCD Backpack driver. This driver supports\nan interface board that is based on the PCF8574 io expander and\nsupports the HD44780-based (or compatible) LCD modules.  There are\na myriad of different vendors of such, but they are principally the\nsame, save wiring and minor features like jumpers for I2C addresses.\nThis driver supports known and unknown variants.\n\nSee pcf8574_lcd_backpack_readme.txt");
                if (Symbols.LcdBackpack.Value)
                {
                    Symbols.LibcSlcdcodec.Value = true;
                }
            }

            if (Symbols.I2c.Value)
            {
                LcdSt7032 = this.Config<bool>("LCD_ST7032")
                    .Prompt("ST7032 over I2C (i.e. JLX1602G-390)")
                    .Default(false)
                    .Help("Enable support for ST7032i on I2C. This driver was tested with\nJLX1602G-390 that has 10 pins: CAP1N, CAP1P, VOUT, VCC, SHLS,\nSHLC, GND, SDA, SCL, XRESET. The XRESET pin is connected to a\npull-up resistor, then the module automatically executes power-on\nreset when power is supplied to the module. The pin SHLS is also\nconnected to a pull-up resistor and the pin SHLC is connected to\nthe ground. So only I2C pins SDA and SCL are used by NuttX.");
            }

            if (Symbols.I2c.Value)
            {
                LcdHt16k33 = this.Config<bool>("LCD_HT16K33")
                    .Prompt("Holtek HT16K33 4 Digits 14-Segment Display")
                    .Default(false)
                    .Help("Enable support for Holtek HT16K33 (and Vinka VK16K33) 4 Digits\n14-Segment module: 0.54\" 14-segment LED HT16K33 Backpack.");
            }

            if (LcdHt16k33.Value)
            {
                if (Symbols.I2c.Value)
                {
                    LcdHt16k33MultModule = this.Config<bool>("LCD_HT16K33_MULT_MODULE")
                        .Prompt("Enable support to multiple modules as a single display")
                        .Default(false)
                        .Help("It is possible to connect many HT16K33 modules with sequential\nI2C addresses to work as a single display to support length\ntext strings. The device at the I2C address 0x70 will display the\n4 more significant characters, the device 0x71 will display the\nprevious 4 more significant characters and so on.");
                }

                if (LcdHt16k33MultModule.Value)
                {
                    LcdHt16k33NumberModules = this.Config<int>("LCD_HT16K33_NUMBER_MODULES")
                        .Prompt("Quantity of HT16K33 modules to be used as a single display")
                        .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8"))
                        .Help("Quantity of sequential modules to be used to create a single\ndisplay. We can have up to 8 to I2C Addresses: 0x70 - 0x77.");
                }
            }
        }

        this.Comment("Other LCD-related Devices");

        LcdOther = this.Config<bool>("LCD_OTHER")
            .Default(false);

        if (Symbols.I2c.Value && Symbols.Experimental.Value)
        {
            LcdTda19988 = this.Config<bool>("LCD_TDA19988")
                .Prompt("TDA19988 HDMI Encoder")
                .Default(false)
                .Help("Enable support for the TI TDA19988 HDMI Encoder.  The TDA19988 is a\nvery low power and very small size High-Definition Multimedia\nInterface (HDMI) 1.4a transmitter.  This device is primarily\nintended for mobile applications like Digital Video Camera (DVC),\nDigital Still Camera (DSC), Portable Multimedia Player (PMP), Mobile\nPhone and Ultra-Mobile Personal Computer (UM PC), new PC tablet and\nMID where size and power are key for battery autonomy.");
            if (Symbols.LcdTda19988.Value)
            {
                Symbols.LcdOther.Value = true;
            }
        }
    }
}

internal sealed class LcdDriverSelectionMenu : Menu
{
    public enum Ssd1306Interface { Spi, I2c }
    public enum Ssd1351Interface { Parallel8bit, Spi3wire, Spi4wire }
    public enum LcdPresetResolutions { Gm11, Gm00, Gm01 }
    public enum St7796ColorDepth { Rgb444, Rgb565, Rgb666 }
    public enum St7796DisplayOrientation { Portrait, Landscape, Rportrait, Rlandscape }
    public enum St7796DisplayRotation { Value0, Value180 }
    public enum LcdDisplayModuleInitializationSequence { NhdC12864kgz, Erc128643, Aqm1248a }
    public enum Ssd1289InitializationProfile { Profile1, Profile2, Profile3 }
    public enum MemoryLcdModel { Ls013b7dh01, Ls013b7dh03, Ls027b7dh01a }
    public enum LcdOrientation { Landscape, Portrait, Rportrait, Rlandscape, DynOrientation }
    public enum LcdOrientation2 { Landscape, Portrait, Rlandscape, Rportrait }
    public enum ColorFormat { Rgb565 }
    public enum LcdOrientation3 { Landscape, Portrait, Rlandscape, Rportrait }
    public enum ColorFormat2 { Rgb565 }
    public enum LcdOrientation4 { Landscape, Portrait, Rlandscape, Rportrait }
    public enum ColorFormat3 { Rgb565 }
    public enum LcdOrientation5 { Landscape, Portrait, Rlandscape, Rportrait }
    public enum ColorFormat4 { Rgb565 }
    public enum McuInterfaceWidth { Value8bit, Value16bit }
    public enum Colors { Value256, Value65k }
    public enum FtdiFT80xPart { Ft800, Ft801 }
    public enum FtdiFT80xInterface { Spi, I2c }
    public enum DisplaySize { Wqvga, Qvga }
    public enum AudioShutdownOptions { Noshutdown, Mcushutdown, Gpioshutdown }
    public enum DisplayTypeAndSize { Ssd1680213V2, Ssd1680213Red, Ssd1680290, Ssd1680290Red, Ssd1681154 }
    public Config<bool> LcdNogetrun { get; private set; } = null!;
    public Config<int> LcdMaxcontrast { get; private set; } = null!;
    public Config<int> LcdMaxpower { get; private set; } = null!;
    public Config<bool> LcdApa102 { get; private set; } = null!;
    public Config<int> LcdApa102Xres { get; private set; } = null!;
    public Config<int> LcdApa102Yres { get; private set; } = null!;
    public Config<int> LcdApa102Frequency { get; private set; } = null!;
    public Config<bool> LcdP14201 { get; private set; } = null!;
    public Config<int> P14201Ninterfaces { get; private set; } = null!;
    public Config<int> P14201Spimode { get; private set; } = null!;
    public Config<int> P14201Frequency { get; private set; } = null!;
    public Config<bool> P14201Framebuffer { get; private set; } = null!;
    public Config<bool> LcdMax7219 { get; private set; } = null!;
    public Config<int> Max7219Nhorizontalblks { get; private set; } = null!;
    public Config<int> Max7219Nverticalblks { get; private set; } = null!;
    public Config<int> Max7219Intensity { get; private set; } = null!;
    public Config<bool> LcdMio283qt2 { get; private set; } = null!;
    public Config<bool> LcdMio283qt9a { get; private set; } = null!;
    public Config<bool> LcdUg9664hswag01 { get; private set; } = null!;
    public Config<int> Ug9664hswag01Spimode { get; private set; } = null!;
    public Config<int> Ug9664hswag01Frequency { get; private set; } = null!;
    public Config<int> Ug9664hswag01Ninterfaces { get; private set; } = null!;
    public Config<bool> Ug9664hswag01Power { get; private set; } = null!;
    public Config<bool> LcdSh1106Oled132 { get; private set; } = null!;
    public Config<bool> LcdUg2864hsweg01 { get; private set; } = null!;
    public Config<bool> LcdUg2832hsweg04 { get; private set; } = null!;
    public Config<bool> LcdDd12864wo4a { get; private set; } = null!;
    public Config<bool> LcdHiletgo { get; private set; } = null!;
    public Config<bool> LcdSsd1306Custom { get; private set; } = null!;
    public Config<int> LcdSsd1306CustomDevNativeXres { get; private set; } = null!;
    public Config<int> LcdSsd1306CustomDevNativeYres { get; private set; } = null!;
    public Config<int> LcdSsd1306CustomDevXoffset { get; private set; } = null!;
    public Config<int> LcdSsd1306CustomDevPages { get; private set; } = null!;
    public Config<int> LcdSsd1306CustomDevCmnpad { get; private set; } = null!;
    public Config<bool> LcdSsd1306 { get; private set; } = null!;
    public Config<int> Ssd1306Numdevs { get; private set; } = null!;
    public Choice<Ssd1306Interface> SelectedSsd1306Interface { get; private set; } = null!;
    public Config<int> Ssd1306Spimode { get; private set; } = null!;
    public Config<int> Ssd1306Frequency { get; private set; } = null!;
    public Config<int> Ssd1306I2caddr { get; private set; } = null!;
    public Config<int> Ssd1306I2cfreq { get; private set; } = null!;
    public Config<bool> Ssd1306PoweroffReconfigure { get; private set; } = null!;
    public Config<bool> LcdSsd1351 { get; private set; } = null!;
    public Choice<Ssd1351Interface> SelectedSsd1351Interface { get; private set; } = null!;
    public Config<int> Ssd1351Spimode { get; private set; } = null!;
    public Config<int> Ssd1351Spifreq { get; private set; } = null!;
    public Config<int> Ssd1351Ninterfaces { get; private set; } = null!;
    public Config<int> Ssd1351Xres { get; private set; } = null!;
    public Config<int> Ssd1351Yres { get; private set; } = null!;
    public Config<bool> Ssd1351Mirrorx { get; private set; } = null!;
    public Config<bool> Ssd1351Mirrory { get; private set; } = null!;
    public Config<bool> Ssd1351Invert { get; private set; } = null!;
    public Config<bool> Ssd1351Vddext { get; private set; } = null!;
    public Config<int> Ssd1351Trst { get; private set; } = null!;
    public Config<int> Ssd1351Tprechg1 { get; private set; } = null!;
    public Config<bool> Ssd1351Perfenhance { get; private set; } = null!;
    public Config<int> Ssd1351Clkdiv { get; private set; } = null!;
    public Config<int> Ssd1351Oscfreq { get; private set; } = null!;
    public Config<int> Ssd1351Tprechg2 { get; private set; } = null!;
    public Config<int> Ssd1351Vprechg { get; private set; } = null!;
    public Config<int> Ssd1351Vcomh { get; private set; } = null!;
    public Config<int> Ssd1351Contrasta { get; private set; } = null!;
    public Config<int> Ssd1351Contrastb { get; private set; } = null!;
    public Config<int> Ssd1351Contrastc { get; private set; } = null!;
    public Config<int> Ssd1351Mstrcontrast { get; private set; } = null!;
    public Config<bool> LcdSt7735 { get; private set; } = null!;
    public Choice<LcdPresetResolutions> SelectedLcdPresetResolutions { get; private set; } = null!;
    public Config<int> LcdSt7735Xres { get; private set; } = null!;
    public Config<int> LcdSt7735Yres { get; private set; } = null!;
    public Config<int> LcdSt7735Xoffset { get; private set; } = null!;
    public Config<int> LcdSt7735Yoffset { get; private set; } = null!;
    public Config<bool> LcdSt7735Bgr { get; private set; } = null!;
    public Config<bool> LcdSt7735Invcolor { get; private set; } = null!;
    public Config<int> LcdSt7735Bpp { get; private set; } = null!;
    public Config<int> LcdSt7735Spimode { get; private set; } = null!;
    public Config<int> LcdSt7735Frequency { get; private set; } = null!;
    public Config<bool> LcdSt7789 { get; private set; } = null!;
    public Config<bool> LcdSt77893wire { get; private set; } = null!;
    public Config<int> LcdSt7789Xres { get; private set; } = null!;
    public Config<int> LcdSt7789Yres { get; private set; } = null!;
    public Config<int> LcdSt7789Xoffset { get; private set; } = null!;
    public Config<int> LcdSt7789Yoffset { get; private set; } = null!;
    public Config<bool> LcdSt7789Mirrorx { get; private set; } = null!;
    public Config<bool> LcdSt7789Mirrory { get; private set; } = null!;
    public Config<bool> LcdSt7789Mirrorv { get; private set; } = null!;
    public Config<bool> LcdSt7789Invcolor { get; private set; } = null!;
    public Config<Hex> LcdSt7789DefaultColor { get; private set; } = null!;
    public Config<bool> LcdSt7789Bgr { get; private set; } = null!;
    public Config<int> LcdSt7789Bpp { get; private set; } = null!;
    public Config<int> LcdSt7789Spimode { get; private set; } = null!;
    public Config<int> LcdSt7789Frequency { get; private set; } = null!;
    public Config<int> LcdSt7789StartDelay { get; private set; } = null!;
    public Config<int> LcdSt7789StopDelay { get; private set; } = null!;
    public Config<int> LcdSt7789CsDelay { get; private set; } = null!;
    public Config<int> LcdSt7789Ifdelay { get; private set; } = null!;
    public Config<bool> LcdSt7789DataEndianLittle { get; private set; } = null!;
    public Config<bool> LcdSt7796 { get; private set; } = null!;
    public Config<int> LcdSt7796Xres { get; private set; } = null!;
    public Config<int> LcdSt7796Yres { get; private set; } = null!;
    public Choice<St7796ColorDepth> SelectedSt7796ColorDepth { get; private set; } = null!;
    public Config<int> LcdSt7796Bpp { get; private set; } = null!;
    public Config<int> LcdSt7796Frequency { get; private set; } = null!;
    public Config<int> LcdSt7796Spimode { get; private set; } = null!;
    public Config<bool> LcdSt7796Bgr { get; private set; } = null!;
    public Config<bool> LcdSt7796Invcolor { get; private set; } = null!;
    public Choice<St7796DisplayOrientation> SelectedSt7796DisplayOrientation { get; private set; } = null!;
    public Choice<St7796DisplayRotation> SelectedSt7796DisplayRotation { get; private set; } = null!;
    public Config<int> LcdSt7796Rotation { get; private set; } = null!;
    public Config<int> LcdSt7796FbSize { get; private set; } = null!;
    public Config<bool> LcdGc9a01 { get; private set; } = null!;
    public Config<int> LcdGc9a01Xres { get; private set; } = null!;
    public Config<int> LcdGc9a01Yres { get; private set; } = null!;
    public Config<int> LcdGc9a01Xoffset { get; private set; } = null!;
    public Config<int> LcdGc9a01Yoffset { get; private set; } = null!;
    public Config<bool> LcdGc9a01Bgr { get; private set; } = null!;
    public Config<int> LcdGc9a01Bpp { get; private set; } = null!;
    public Config<int> LcdGc9a01Spimode { get; private set; } = null!;
    public Config<int> LcdGc9a01Frequency { get; private set; } = null!;
    public Config<bool> LcdJd9851 { get; private set; } = null!;
    public Config<int> LcdJd9851Xres { get; private set; } = null!;
    public Config<int> LcdJd9851Yres { get; private set; } = null!;
    public Config<int> LcdJd9851Xoffset { get; private set; } = null!;
    public Config<int> LcdJd9851Yoffset { get; private set; } = null!;
    public Config<bool> LcdJd9851Bgr { get; private set; } = null!;
    public Config<int> LcdJd9851Bpp { get; private set; } = null!;
    public Config<int> LcdJd9851Spimode { get; private set; } = null!;
    public Config<int> LcdJd9851Frequency { get; private set; } = null!;
    public Config<bool> LcdJd9851Invert { get; private set; } = null!;
    public Config<bool> LcdJd9851Te { get; private set; } = null!;
    public Config<bool> LcdPcd8544 { get; private set; } = null!;
    public Config<int> Pcd8544Ninterfaces { get; private set; } = null!;
    public Config<int> Pcd8544Xres { get; private set; } = null!;
    public Config<int> Pcd8544Yres { get; private set; } = null!;
    public Config<bool> Pcd8544InverseVideo { get; private set; } = null!;
    public Config<bool> LcdSt7565 { get; private set; } = null!;
    public Choice<LcdDisplayModuleInitializationSequence> SelectedLcdDisplayModuleInitializationSequence { get; private set; } = null!;
    public Config<int> St7565Ninterfaces { get; private set; } = null!;
    public Config<int> St7565Xres { get; private set; } = null!;
    public Config<int> St7565Yres { get; private set; } = null!;
    public Config<bool> St7565MirrorX { get; private set; } = null!;
    public Config<bool> St7565MirrorY { get; private set; } = null!;
    public Config<bool> St7565InverseVideo { get; private set; } = null!;
    public Config<bool> LcdSt7567 { get; private set; } = null!;
    public Config<int> St7567Spimode { get; private set; } = null!;
    public Config<int> St7567Frequency { get; private set; } = null!;
    public Config<int> St7567Ninterfaces { get; private set; } = null!;
    public Config<bool> St7567Power { get; private set; } = null!;
    public Config<int> St7567Xres { get; private set; } = null!;
    public Config<int> St7567Yres { get; private set; } = null!;
    public Config<bool> LcdUg2864ambag01 { get; private set; } = null!;
    public Config<int> Ug2864ambag01Spimode { get; private set; } = null!;
    public Config<int> Ug2864ambag01Frequency { get; private set; } = null!;
    public Config<int> Ug2864ambag01Ninterfaces { get; private set; } = null!;
    public Config<bool> LcdSsd1289 { get; private set; } = null!;
    public Choice<Ssd1289InitializationProfile> SelectedSsd1289InitializationProfile { get; private set; } = null!;
    public Config<bool> LcdSharpMemlcd { get; private set; } = null!;
    public Choice<MemoryLcdModel> SelectedMemoryLcdModel { get; private set; } = null!;
    public Config<int> MemlcdNinterfaces { get; private set; } = null!;
    public Config<bool> MemlcdExtcominModeHw { get; private set; } = null!;
    public Config<int> MemlcdSpiFrequency { get; private set; } = null!;
    public Config<bool> MemlcdBytePerPixel { get; private set; } = null!;
    public Choice<LcdOrientation> SelectedLcdOrientation { get; private set; } = null!;
    public Config<bool> LcdLpm013m091a { get; private set; } = null!;
    public Config<bool> LcdIli9225 { get; private set; } = null!;
    public Config<int> LcdIli9225Xres { get; private set; } = null!;
    public Config<int> LcdIli9225Yres { get; private set; } = null!;
    public Config<int> LcdIli9225Bpp { get; private set; } = null!;
    public Config<int> LcdIli9225Spimode { get; private set; } = null!;
    public Config<int> LcdIli9225Frequency { get; private set; } = null!;
    public Config<bool> LcdIli9340 { get; private set; } = null!;
    public Config<int> LcdIli9340Ninterfaces { get; private set; } = null!;
    public Config<bool> LcdIli9340Iface0 { get; private set; } = null!;
    public Choice<LcdOrientation2> SelectedLcdOrientation2 { get; private set; } = null!;
    public Choice<ColorFormat> SelectedColorFormat { get; private set; } = null!;
    public Config<bool> LcdIli9340Iface1 { get; private set; } = null!;
    public Choice<LcdOrientation3> SelectedLcdOrientation3 { get; private set; } = null!;
    public Choice<ColorFormat2> SelectedColorFormat2 { get; private set; } = null!;
    public Config<bool> LcdIli9341 { get; private set; } = null!;
    public Config<bool> LcdIli9341Bgr { get; private set; } = null!;
    public Config<int> LcdIli9341Ninterfaces { get; private set; } = null!;
    public Config<bool> LcdIli9341Iface0 { get; private set; } = null!;
    public Config<int> LcdIli9341Iface0Width { get; private set; } = null!;
    public Config<int> LcdIli9341Iface0Height { get; private set; } = null!;
    public Choice<LcdOrientation4> SelectedLcdOrientation4 { get; private set; } = null!;
    public Choice<ColorFormat3> SelectedColorFormat3 { get; private set; } = null!;
    public Config<bool> LcdIli9341Iface1 { get; private set; } = null!;
    public Config<int> LcdIli9341Iface1Width { get; private set; } = null!;
    public Config<int> LcdIli9341Iface1Height { get; private set; } = null!;
    public Choice<LcdOrientation5> SelectedLcdOrientation5 { get; private set; } = null!;
    public Choice<ColorFormat4> SelectedColorFormat4 { get; private set; } = null!;
    public Config<bool> LcdLcddrvSpiif { get; private set; } = null!;
    public Config<int> LcdLcddrvSpeed { get; private set; } = null!;
    public Config<bool> LcdLcddrv3wire { get; private set; } = null!;
    public Config<bool> LcdRa8875 { get; private set; } = null!;
    public Choice<McuInterfaceWidth> SelectedMcuInterfaceWidth { get; private set; } = null!;
    public Choice<Colors> SelectedColors { get; private set; } = null!;
    public Config<bool> LcdRa8875Extended { get; private set; } = null!;
    public Config<bool> LcdFt80x { get; private set; } = null!;
    public Choice<FtdiFT80xPart> SelectedFtdiFT80xPart { get; private set; } = null!;
    public Choice<FtdiFT80xInterface> SelectedFtdiFT80xInterface { get; private set; } = null!;
    public Config<bool> LcdFt801Multitouch { get; private set; } = null!;
    public Choice<DisplaySize> SelectedDisplaySize { get; private set; } = null!;
    public Choice<AudioShutdownOptions> SelectedAudioShutdownOptions { get; private set; } = null!;
    public Config<int> LcdFt80xAudioGpio { get; private set; } = null!;
    public Config<bool> LcdSsd1680 { get; private set; } = null!;
    public Choice<DisplayTypeAndSize> SelectedDisplayTypeAndSize { get; private set; } = null!;
    public Config<int> Ssd1680Spimode { get; private set; } = null!;
    public Config<int> Ssd1680Frequency { get; private set; } = null!;

    internal LcdDriverSelectionMenu() : base("LCD driver selection")
    {
        LcdNogetrun = this.Config<bool>("LCD_NOGETRUN")
            .Prompt("Write-only LCD")
            .Default(false)
            .Help("Many LCD hardware interfaces provide only minimal graphics capability.  In\nparticularly, many simple LCD interfaces are write only.  That is we, can\nwrite graphics data to the LCD device memory, but we cannot read it back.\nIf the LCD hardware does not support reading the graphics memory, then\nthis option should be defined so that the NX layer can taking alternative\nmeasures when the LCD is not readable.  For example, if the LCD is not\nreadable, then NX will not attempt to support transparency.\n\nSee also NX_WRITEONLY in the graphics support menu.");

        LcdMaxcontrast = this.Config<int>("LCD_MAXCONTRAST")
            .Prompt("LCD maximum contrast")
            .Default(31, when: static () => Symbols.Aqm1248A.Value)
            .Default(63, when: static () => Symbols.LcdSharpMemlcd.Value)
            .Default(255, when: static () => Symbols.LcdP14201.Value || Symbols.LcdLcd1602.Value)
            .Default(63)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("255"))
            .Help("must be 63 with the Epson controller and 127 with\nthe Phillips controller.");

        LcdMaxpower = this.Config<int>("LCD_MAXPOWER")
            .Prompt("LCD maximum power")
            .Default(255, when: static () => Symbols.LcdLcd1602.Value)
            .Default(1)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("255"))
            .Help("Maximum value of LCD power setting.  This normally equates to brightness:\nThe brighter the screen, the high the power usage.\n\nOn LCDs that have a backlight, this value corresponds directly to that\nbacklight setting.  Board-specific logic may place restrictions on this\nvalue.");

        this.Comment("Graphic LCD Devices");

        if (Symbols.Spi.Value)
        {
            LcdApa102 = this.Config<bool>("LCD_APA102")
                .Prompt("APA102 RGB LED MATRIX as LCD")
                .Default(false);
        }

        if (LcdApa102.Value)
        {
            LcdApa102Xres = this.Config<int>("LCD_APA102_XRES")
                .Prompt("APA102 X Resolution")
                .Default(16)
                .Help("Specifies the X resolution of the LCD.");

            LcdApa102Yres = this.Config<int>("LCD_APA102_YRES")
                .Prompt("APA102 Y Resolution")
                .Default(16)
                .Help("Specifies the Y resolution of the LCD.");

            LcdApa102Frequency = this.Config<int>("LCD_APA102_FREQUENCY")
                .Prompt("SPI Frequency")
                .Default(1000000);
        }

        LcdP14201 = this.Config<bool>("LCD_P14201")
            .Prompt("Rit P1402 series display")
            .Default(false)
            .Help("p14201.c.  Driver for RiT P14201 series display with SD1329 IC\ncontroller.  This OLED is used with older versions of the\nTI/Luminary LM3S8962 Evaluation Kit.");

        if (LcdP14201.Value)
        {
            P14201Ninterfaces = this.Config<int>("P14201_NINTERFACES")
                .Prompt("Number of physical P14201 devices")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1"))
                .Help("Specifies the number of physical P14201\ndevices that will be supported.");

            P14201Spimode = this.Config<int>("P14201_SPIMODE")
                .Prompt("SPI mode")
                .Default(2)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Controls the SPI mode");

            P14201Frequency = this.Config<int>("P14201_FREQUENCY")
                .Prompt("SPI frequency")
                .Default(1000000)
                .Help("Define to use a different bus frequency,FIXME DEFAULT VALUE OK?");

            P14201Framebuffer = this.Config<bool>("P14201_FRAMEBUFFER")
                .Prompt("Enable P14201 GDDRAM cache")
                .Default(true)
                .Help("If defined, accesses will be performed\nusing an in-memory copy of the OLEDs GDDRAM.  This cost of this\nbuffer is 128 * 96 / 2 = 6Kb.  If this is defined, then the driver\nwill be fully functional. If not, then it will have the following\nlimitations:\n\nReading graphics memory cannot be supported, and\n\nAll pixel writes must be aligned to byte boundaries.\nThe latter limitation effectively reduces the 128x96 display to 64x96.\n\nNOTE: This option should not be used if CONFIG_LCD_FRAMBEBUFFER is\nenabled.  That options provides for a more generalized, external\nLCD framebuffer.  This internal framebuffer support should not be\nenabled with CONFIG_LCD_FRAMBEBUFFER because this external common\nframebuffer interface will provide the necessary buffering.");
        }

        LcdMax7219 = this.Config<bool>("LCD_MAX7219")
            .Prompt("Matrix of 8x8 LEDs controlled by MAX7219")
            .Default(false)
            .Help("Matrix of LEDs (8x8) controlled by MAX7219.\nYou can use cluster of 8x8 chained together.");

        if (LcdMax7219.Value)
        {
            Max7219Nhorizontalblks = this.Config<int>("MAX7219_NHORIZONTALBLKS")
                .Prompt("Number of 8x8 LEDs matrices in the horizontal (width)!")
                .Default(1)
                .Help("Specifies the number of physical 8x8 LED matrices that are\nconnected together in the horizontal. In fact we have only\na single strip, but it can be arranged in blocks creating\nphysically horizontal/vertical columns/rows.");

            Max7219Nverticalblks = this.Config<int>("MAX7219_NVERTICALBLKS")
                .Prompt("Number of 8x8 LEDs matrices in the vertical (height)!")
                .Default(1)
                .Help("Specifies the number of physical 8x8 LED matrices that are\nconnected together in the vertical. In fact we have only\na single strip, but it can be arranged in blocks creating\nphysically horizontal/vertical columns/rows.");

            Max7219Intensity = this.Config<int>("MAX7219_INTENSITY")
                .Prompt("Default LED Matrix bright intensity")
                .Default(10)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"))
                .Help("Specifies the default LEDs bright intensity to use.");
        }

        LcdMio283qt2 = this.Config<bool>("LCD_MIO283QT2")
            .Prompt("MIO283QT-2 TFT LCD Display Module")
            .Default(false)
            .Help("OLED Display Module, MIO283QT-2, Multi-Inno Technology, Co.\nbased on the Himax HX8347-D LCD controller.");

        LcdMio283qt9a = this.Config<bool>("LCD_MIO283QT9A")
            .Prompt("MIO283QT-9A TFT LCD Display Module")
            .Default(false)
            .Help("Selects the driver for the MI0283QT-9A LCD from Multi-Inno\nTechnology Co., Ltd.  This LCD is based on the Ilitek ILI9341\nLCD controller.");

        if (Symbols.Spi.Value)
        {
            LcdUg9664hswag01 = this.Config<bool>("LCD_UG9664HSWAG01")
                .Prompt("UG-9664HSWAG01 OLED Display Module")
                .Default(false)
                .Help("OLED Display Module, UG-9664HSWAG01, Univision Technology Inc.  Used\nwith the LPCXpresso and Embedded Artists base board.\n\nRequired LCD driver settings:\nLCD_MAXCONTRAST should be 255, but any value >0 and <=255 will be accepted.\nLCD_MAXPOWER should be 1:  0=off, 1=on\n\nRequired SPI driver settings:\nSPI_CMDDATA - Include support for cmd/data selection.");
        }

        if (LcdUg9664hswag01.Value)
        {
            Ug9664hswag01Spimode = this.Config<int>("UG9664HSWAG01_SPIMODE")
                .Prompt("UG-9664HSWAG01 SPI Mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Controls the SPI mode");

            Ug9664hswag01Frequency = this.Config<int>("UG9664HSWAG01_FREQUENCY")
                .Prompt("UG-9664HSWAG01 SPI Frequency")
                .Default(3500000)
                .Help("Define to use a different bus frequency");

            Ug9664hswag01Ninterfaces = this.Config<int>("UG9664HSWAG01_NINTERFACES")
                .Prompt("Number of UG-9664HSWAG01 Devices")
                .Default(1)
                .Help("Specifies the number of physical UG-9664HSWAG01 devices that will be\nsupported.  NOTE:  At present, this must be undefined or defined to be 1.");

            Ug9664hswag01Power = this.Config<bool>("UG9664HSWAG01_POWER")
                .Prompt("Power control")
                .Default(false)
                .Help("If the hardware supports a controllable OLED a power supply, this\nconfiguration should be defined.  In this case the system must\nprovide an interface ug_power().");
        }

        LcdSh1106Oled132 = this.Config<bool>("LCD_SH1106_OLED_132")
            .Prompt("Generic 0.96'' OLED Display Module (SH1106/SSD1306)")
            .Default(false)
            .Help("0.96'' OLED Display Module, featuring an SH1106, typically advertised as\nSSD1306. Mostly similar to \"UG2864HSWEG01\" although it uses the full\n132x28 pixels.\n\nRequired LCD driver settings:\nLCD_MAXCONTRAST should be 255, but any value >0 and <=255 will be accepted.\nLCD_MAXPOWER should be 1:  0=off, 1=on");
        if (Symbols.LcdSh1106Oled132.Value)
        {
            Symbols.LcdSsd1306.Value = true;
        }

        LcdUg2864hsweg01 = this.Config<bool>("LCD_UG2864HSWEG01")
            .Prompt("UG-2864HSWEG01 OLED Display Module (SSD1306)")
            .Default(false)
            .Help("OLED Display Module, UG-2864HSWEG01, Univision Technology Inc based\non the Solomon Tech SSD1306 LCD controller.\n\nRequired LCD driver settings:\nLCD_MAXCONTRAST should be 255, but any value >0 and <=255 will be accepted.\nLCD_MAXPOWER should be 1:  0=off, 1=on\n\nRequired SPI driver settings:\nSPI_CMDDATA - Include support for cmd/data selection.");
        if (Symbols.LcdUg2864hsweg01.Value)
        {
            Symbols.LcdSsd1306.Value = true;
        }

        LcdUg2832hsweg04 = this.Config<bool>("LCD_UG2832HSWEG04")
            .Prompt("UG-2832HSWEG04 OLED Display Module (SSD1306)")
            .Default(false)
            .Help("OLED Display Module, UG-UG2832HSWEG04, Univision Technology Inc\nbased on the Solomon Tech SSD1306 LCD controller.  Used with the\nAtmel SAM4L Xplained Pro board on the OLED1 module.\n\nRequired LCD driver settings:\nLCD_MAXCONTRAST should be 255, but any value >0 and <=255 will be accepted.\nLCD_MAXPOWER should be 1:  0=off, 1=on\n\nRequired SPI driver settings:\nSPI_CMDDATA - Include support for cmd/data selection.");
        if (Symbols.LcdUg2832hsweg04.Value)
        {
            Symbols.LcdSsd1306.Value = true;
        }

        LcdDd12864wo4a = this.Config<bool>("LCD_DD12864WO4A")
            .Prompt("DD-12864WO-4A OLED Display Module")
            .Default(false)
            .Help("OLED Display Module, DD-12864WO-4A, Densitron Technologies\nbased on the Solomon Tech SSD1309 LCD controller.  Used with the\nThingseeOne board.\n\nRequired LCD driver settings:\nLCD_MAXCONTRAST should be 255, but any value >0 and <=255 will be accepted.\nLCD_MAXPOWER should be 1:  0=off, 1=on\n\nRequired SPI driver settings:\nSPI_CMDDATA - Include support for cmd/data selection.");
        if (Symbols.LcdDd12864wo4a.Value)
        {
            Symbols.LcdSsd1306.Value = true;
            Symbols.SpiCmddata.Value = true;
        }

        LcdHiletgo = this.Config<bool>("LCD_HILETGO")
            .Prompt("HiletGO 128x64 OLED")
            .Default(false)
            .Help("HiletGo 129x64 OLED Display Module, featuring an SSD1306.\n\nRequired LCD driver settings:\nLCD_MAXCONTRAST should be 255, but any value >0 and <=255 will be accepted.\nLCD_MAXPOWER should be 1:  0=off, 1=on");
        if (Symbols.LcdHiletgo.Value)
        {
            Symbols.LcdSsd1306.Value = true;
            Symbols.SpiCmddata.Value = true;
        }

        LcdSsd1306Custom = this.Config<bool>("LCD_SSD1306_CUSTOM")
            .Prompt("Custom SSD1306-controlled OLED Display Module")
            .Default(false)
            .Help("Custom OLED Display Module,\ncontrolled by the Solomon Tech SSD1306 LCD controller.");
        if (Symbols.LcdSsd1306Custom.Value)
        {
            Symbols.LcdSsd1306.Value = true;
        }

        if (LcdSsd1306Custom.Value)
        {
            LcdSsd1306CustomDevNativeXres = this.Config<int>("LCD_SSD1306_CUSTOM_DEV_NATIVE_XRES")
                .Prompt("Custom LCD native X-resolution")
                .Default(128);

            LcdSsd1306CustomDevNativeYres = this.Config<int>("LCD_SSD1306_CUSTOM_DEV_NATIVE_YRES")
                .Prompt("Custom LCD native Y-resolution")
                .Default(32);

            LcdSsd1306CustomDevXoffset = this.Config<int>("LCD_SSD1306_CUSTOM_DEV_XOFFSET")
                .Prompt("Custom LCD X-offset")
                .Default(0);

            LcdSsd1306CustomDevPages = this.Config<int>("LCD_SSD1306_CUSTOM_DEV_PAGES")
                .Prompt("Custom LCD number of pages")
                .Default(4);

            LcdSsd1306CustomDevCmnpad = this.Config<int>("LCD_SSD1306_CUSTOM_DEV_CMNPAD")
                .Prompt("Custom LCD COM configuration (cmnpad)")
                .Default(2);
        }

        LcdSsd1306 = this.Config<bool>("LCD_SSD1306");

        if (LcdSsd1306.Value)
        {
            Ssd1306Numdevs = this.Config<int>("SSD1306_NUMDEVS")
                .Prompt("Number of SSD1306 displays")
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("256"))
                .Default(1)
                .Help("Specifies the number of SSD1306 devices present on the respective board.\nCurrently only multiple displays of the same type are supported.");

            SelectedSsd1306Interface = this.Choice<Ssd1306Interface>(choice =>
            {
                choice.Prompt("SSD1306 Interface");
                choice.Default(Ssd1306Interface.Spi);

                choice.Option(Ssd1306Interface.Spi, "LCD_SSD1306_SPI", "SSD1306 on SPI Interface")
                    .Help("Enables support for the SPI interface.");
                if (choice.Is(Ssd1306Interface.Spi))
                {
                    Symbols.Spi.Value = true;
                }

                choice.Option(Ssd1306Interface.I2c, "LCD_SSD1306_I2C", "SSD1306 on I2C Interface")
                    .Help("Enables support for the I2C interface");
                if (choice.Is(Ssd1306Interface.I2c))
                {
                    Symbols.I2c.Value = true;
                }
            });
        }

        if (SelectedSsd1306Interface.Is(Ssd1306Interface.Spi))
        {
            Ssd1306Spimode = this.Config<int>("SSD1306_SPIMODE")
                .Prompt("SSD1306 SPI Mode")
                .Default(0, when: () => !LcdDd12864wo4a.Value)
                .Default(3, when: () => LcdDd12864wo4a.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Selects the SPI mode used with the SSD1306 device");

            Ssd1306Frequency = this.Config<int>("SSD1306_FREQUENCY")
                .Prompt("SSD1306 SPI Frequency")
                .Default(3500000, when: () => !LcdDd12864wo4a.Value)
                .Default(10000000, when: () => LcdDd12864wo4a.Value)
                .Help("Selects the SPI bus frequency used with the SSD1306 device");
        }

        if (SelectedSsd1306Interface.Is(Ssd1306Interface.I2c))
        {
            Ssd1306I2caddr = this.Config<int>("SSD1306_I2CADDR")
                .Prompt("SSD1306 I2C Address")
                .Default(60)
                .Help("7-bit I2C Address of SSD1306.  Typical addresses are 0x3c (60) or\n0x3d (61).  NOTE that these correspond to the 8-bit addresses\n0x78 or 0x7a that you may see in documentation.");

            Ssd1306I2cfreq = this.Config<int>("SSD1306_I2CFREQ")
                .Prompt("SSD1306 I2C Frequency")
                .Default(400000)
                .Help("I2C Frequency to communicate with SSD1306");
        }

        Ssd1306PoweroffReconfigure = this.Config<bool>("SSD1306_POWEROFF_RECONFIGURE")
            .Prompt("Reconfigure SSD1306 after power off")
            .Default(false)
            .Help("Forces a (re)configuration of the SSD1306 after calling power off.");

        LcdSsd1351 = this.Config<bool>("LCD_SSD1351")
            .Prompt("SSD1351 OLED Display Module")
            .Default(false)
            .Help("OLED Display Module, SSD1351, Solomon Systech.");

        if (LcdSsd1351.Value)
        {
            SelectedSsd1351Interface = this.Choice<Ssd1351Interface>(choice =>
            {
                choice.Prompt("SSD1351 Interface");
                choice.Default(Ssd1351Interface.Spi4wire);

                choice.Option(Ssd1351Interface.Parallel8bit, "SSD1351_PARALLEL8BIT", "8-bit Parallel Interface")
                    .Help("Enables support for the 8-bit parallel interface.");

                choice.Option(Ssd1351Interface.Spi3wire, "SSD1351_SPI3WIRE", "3-wire SPI Interface")
                    .Help("Enables support for the 3-wire SPI interface.");
                if (choice.Is(Ssd1351Interface.Spi3wire))
                {
                    Symbols.Spi.Value = true;
                }

                choice.Option(Ssd1351Interface.Spi4wire, "SSD1351_SPI4WIRE", "4-wire SPI Interface")
                    .Help("Enables support for the 4-wire SPI interface.");
                if (choice.Is(Ssd1351Interface.Spi4wire))
                {
                    Symbols.Spi.Value = true;
                    Symbols.SpiCmddata.Value = true;
                }
            });

            if (SelectedSsd1351Interface.Is(Ssd1351Interface.Spi3wire) || SelectedSsd1351Interface.Is(Ssd1351Interface.Spi4wire))
            {
                Ssd1351Spimode = this.Config<int>("SSD1351_SPIMODE")
                    .Prompt("SPI Mode")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                    .Help("Specifies the SPI mode.");

                Ssd1351Spifreq = this.Config<int>("SSD1351_SPIFREQ")
                    .Prompt("SPI Frequency")
                    .Default(1000000)
                    .Help("Specifies the SPI frequency.");
            }

            Ssd1351Ninterfaces = this.Config<int>("SSD1351_NINTERFACES")
                .Prompt("Number of SSD1351 Devices")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1"))
                .Help("Specifies the number of physical SSD1351 devices that will\nbe supported.");

            Ssd1351Xres = this.Config<int>("SSD1351_XRES")
                .Prompt("X Resolution")
                .Default(128)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("128"))
                .Help("Specifies the X resolution of the display.");

            Ssd1351Yres = this.Config<int>("SSD1351_YRES")
                .Prompt("Y Resolution")
                .Default(128)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("128"))
                .Help("Specifies the Y resolution of the display.");

            Ssd1351Mirrorx = this.Config<bool>("SSD1351_MIRRORX")
                .Prompt("Mirror X")
                .Default(false)
                .Help("Mirrors the display along the X axis.");

            Ssd1351Mirrory = this.Config<bool>("SSD1351_MIRRORY")
                .Prompt("Mirror Y")
                .Default(false)
                .Help("Mirrors the display along the Y axis.");

            Ssd1351Invert = this.Config<bool>("SSD1351_INVERT")
                .Prompt("Invert Display")
                .Default(false)
                .Help("Inverts the display.");

            Ssd1351Vddext = this.Config<bool>("SSD1351_VDDEXT")
                .Prompt("External VDD")
                .Default(false)
                .Help("Specifies that VDD is external.");

            Ssd1351Trst = this.Config<int>("SSD1351_TRST")
                .Prompt("Reset Period")
                .Default(5)
                .Range(static () => RuleValue.From("5"), static () => RuleValue.From("31"))
                .Help("Specifies the reset period in DCLKs.");

            Ssd1351Tprechg1 = this.Config<int>("SSD1351_TPRECHG1")
                .Prompt("First Pre-charge Period")
                .Default(8)
                .Range(static () => RuleValue.From("3"), static () => RuleValue.From("15"))
                .Help("Specifies the first pre-charge period in DCLKs.");

            Ssd1351Perfenhance = this.Config<bool>("SSD1351_PERFENHANCE")
                .Prompt("Enhance Display Performance")
                .Default(false)
                .Help("Enhances the display performance.");

            Ssd1351Clkdiv = this.Config<int>("SSD1351_CLKDIV")
                .Prompt("Clock Divider")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("10"))
                .Help("Specifies the clock divider.");

            Ssd1351Oscfreq = this.Config<int>("SSD1351_OSCFREQ")
                .Prompt("Oscillator Frequency")
                .Default(15)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"))
                .Help("Specifies the oscillator frequency.");

            Ssd1351Tprechg2 = this.Config<int>("SSD1351_TPRECHG2")
                .Prompt("Second Pre-charge Period")
                .Default(8)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("15"))
                .Help("Specifies the second pre-charge period in DCLKs.");

            Ssd1351Vprechg = this.Config<int>("SSD1351_VPRECHG")
                .Prompt("Voltage Pre-charge Level")
                .Default(50)
                .Range(static () => RuleValue.From("20"), static () => RuleValue.From("60"))
                .Help("Specifies the pre-charge voltage level as a percentage of VCC.");

            Ssd1351Vcomh = this.Config<int>("SSD1351_VCOMH")
                .Prompt("COM Deselect Voltage Level")
                .Default(82)
                .Range(static () => RuleValue.From("72"), static () => RuleValue.From("86"))
                .Help("Specifies the COM deselect voltage level as a percentage of VCC.");

            Ssd1351Contrasta = this.Config<int>("SSD1351_CONTRASTA")
                .Prompt("Color A Contrast")
                .Default(138)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                .Help("Specifies the contrast of color A.");

            Ssd1351Contrastb = this.Config<int>("SSD1351_CONTRASTB")
                .Prompt("Color B Contrast")
                .Default(81)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                .Help("Specifies the contrast of color B.");

            Ssd1351Contrastc = this.Config<int>("SSD1351_CONTRASTC")
                .Prompt("Color C Contrast")
                .Default(138)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                .Help("Specifies the contrast of color C.");

            Ssd1351Mstrcontrast = this.Config<int>("SSD1351_MSTRCONTRAST")
                .Prompt("Master Contrast Ratio")
                .Default(16)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("16"))
                .Help("Specifies the master contrast ratio in sixteenths.");
        }

        LcdSt7735 = this.Config<bool>("LCD_ST7735")
            .Prompt("Sitronix ST7735 TFT Controller")
            .Default(false);

        if (LcdSt7735.Value)
        {
            SelectedLcdPresetResolutions = this.Choice<LcdPresetResolutions>(choice =>
            {
                choice.Prompt("LCD Preset Resolutions");
                choice.Optional();

                choice.Option(LcdPresetResolutions.Gm11, "LCD_ST7735_GM11", "128x160");

                choice.Option(LcdPresetResolutions.Gm00, "LCD_ST7735_GM00", "132x162");

                choice.Option(LcdPresetResolutions.Gm01, "LCD_ST7735_GM01", "132x132");
            });

            if (!SelectedLcdPresetResolutions.Is(LcdPresetResolutions.Gm00) && !SelectedLcdPresetResolutions.Is(LcdPresetResolutions.Gm01) && !SelectedLcdPresetResolutions.Is(LcdPresetResolutions.Gm11))
            {
                LcdSt7735Xres = this.Config<int>("LCD_ST7735_XRES")
                    .Prompt("ST7735 X Resolution")
                    .Default(128)
                    .Help("Specifies the X resolution of the LCD.");

                LcdSt7735Yres = this.Config<int>("LCD_ST7735_YRES")
                    .Prompt("ST7735 Y Resolution")
                    .Default(160)
                    .Help("Specifies the Y resolution of the LCD.");

                LcdSt7735Xoffset = this.Config<int>("LCD_ST7735_XOFFSET")
                    .Prompt("ST7735 X Offset")
                    .Default(0)
                    .Help("Specifies the X offset of the LCD.");

                LcdSt7735Yoffset = this.Config<int>("LCD_ST7735_YOFFSET")
                    .Prompt("ST7735 Y Offset")
                    .Default(0)
                    .Help("Specifies the Y offset of the LCD.");
            }

            LcdSt7735Bgr = this.Config<bool>("LCD_ST7735_BGR")
                .Prompt("Swap R & B channel")
                .Default(false);

            LcdSt7735Invcolor = this.Config<bool>("LCD_ST7735_INVCOLOR")
                .Prompt("Invert display color")
                .Default(false);

            LcdSt7735Bpp = this.Config<int>("LCD_ST7735_BPP")
                .Prompt("Bit Per Pixel (12, 16 or 18)")
                .Default(16);

            LcdSt7735Spimode = this.Config<int>("LCD_ST7735_SPIMODE")
                .Prompt("SPI Mode")
                .Default(0);

            LcdSt7735Frequency = this.Config<int>("LCD_ST7735_FREQUENCY")
                .Prompt("SPI Frequency")
                .Default(3000000);
        }

        LcdSt7789 = this.Config<bool>("LCD_ST7789")
            .Prompt("Sitronix ST7789 TFT Controller")
            .Default(false);

        if (LcdSt7789.Value)
        {
            LcdSt77893wire = this.Config<bool>("LCD_ST7789_3WIRE")
                .Prompt("Use 3 wire interface")
                .Default(false)
                .Help("Specifies whether 3 wire or 4 wire (default) interface is\nused. 3 wire interface drops CMD/DATA pin and uses 9th bit\nto determine data/command message.");

            LcdSt7789Xres = this.Config<int>("LCD_ST7789_XRES")
                .Prompt("ST7789 X Resolution")
                .Default(240)
                .Help("Specifies the X resolution of the LCD.");

            LcdSt7789Yres = this.Config<int>("LCD_ST7789_YRES")
                .Prompt("ST7789 Y Resolution")
                .Default(320)
                .Help("Specifies the Y resolution of the LCD.");

            LcdSt7789Xoffset = this.Config<int>("LCD_ST7789_XOFFSET")
                .Prompt("ST7789 X Offset")
                .Default(0)
                .Help("Specifies the X offset of the LCD.");

            LcdSt7789Yoffset = this.Config<int>("LCD_ST7789_YOFFSET")
                .Prompt("ST7789 Y Offset")
                .Default(0)
                .Help("Specifies the Y offset of the LCD.");

            LcdSt7789Mirrorx = this.Config<bool>("LCD_ST7789_MIRRORX")
                .Prompt("ST7789 Mirror X")
                .Default(false);

            LcdSt7789Mirrory = this.Config<bool>("LCD_ST7789_MIRRORY")
                .Prompt("ST7789 Mirror Y")
                .Default(false);

            LcdSt7789Mirrorv = this.Config<bool>("LCD_ST7789_MIRRORV")
                .Prompt("ST7789 Mirror V")
                .Default(false);

            LcdSt7789Invcolor = this.Config<bool>("LCD_ST7789_INVCOLOR")
                .Prompt("ST7789 Invert Color")
                .Default(true)
                .Help("Invert colors of the LCD display. This is useful for implementations\nthat assume that that colors are inverted by default.");

            LcdSt7789DefaultColor = this.Config<Hex>("LCD_ST7789_DEFAULT_COLOR")
                .Prompt("ST7789 Default Background Color")
                .Default(static () => RuleValue.From("0xffff"))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("0xffff"))
                .Help("This sets the default color of ST7789 display during its initialization.\nIt is the color that is filled to the display and remains there unless\nhigher layer (framebuffer/lcd) overwrites it.");

            LcdSt7789Bgr = this.Config<bool>("LCD_ST7789_BGR")
                .Prompt("ST7789 Use BGR Instead Of RGB")
                .Default(false)
                .Help("Use BGR color format instead of RGB color format.");

            LcdSt7789Bpp = this.Config<int>("LCD_ST7789_BPP")
                .Prompt("Bit Per Pixel (12 or 16)")
                .Default(16);

            LcdSt7789Spimode = this.Config<int>("LCD_ST7789_SPIMODE")
                .Prompt("SPI Mode")
                .Default(0);

            LcdSt7789Frequency = this.Config<int>("LCD_ST7789_FREQUENCY")
                .Prompt("SPI Frequency")
                .Default(1000000);

            if (Symbols.SpiDelayControl.Value)
            {
                LcdSt7789StartDelay = this.Config<int>("LCD_ST7789_START_DELAY")
                    .Prompt("ST7789 SPI start delay")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1000000"))
                    .Default(60)
                    .Help("The delay between CS active and first CLK. In ns.");
            }

            if (Symbols.SpiDelayControl.Value)
            {
                LcdSt7789StopDelay = this.Config<int>("LCD_ST7789_STOP_DELAY")
                    .Prompt("ST7789 SPI stop delay")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1000000"))
                    .Default(65)
                    .Help("The delay between last CLK and CS inactive. In ns.");
            }

            if (Symbols.SpiDelayControl.Value)
            {
                LcdSt7789CsDelay = this.Config<int>("LCD_ST7789_CS_DELAY")
                    .Prompt("ST7789 SPI chip select delay")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1000000"))
                    .Default(40)
                    .Help("The delay between CS inactive and CS active again. In ns.");
            }

            if (Symbols.SpiDelayControl.Value)
            {
                LcdSt7789Ifdelay = this.Config<int>("LCD_ST7789_IFDELAY")
                    .Prompt("ST7789 SPI frames delay")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1000000"))
                    .Default(50)
                    .Help("The delay between consecutive frames. In ns.");
            }

            LcdSt7789DataEndianLittle = this.Config<bool>("LCD_ST7789_DATA_ENDIAN_LITTLE")
                .Prompt("ST7789 RGB data endian little")
                .Default(false)
                .Help("The RGB data endian, MSB first by default(n).");
        }

        if (Symbols.Spi.Value)
        {
            if (Symbols.LcdFramebuffer.Value)
            {
                LcdSt7796 = this.Config<bool>("LCD_ST7796")
                    .Prompt("ST7796 LCD Display")
                    .Default(false)
                    .Help("Enable support for ST7796 LCD display driver.");
            }
        }

        if (LcdSt7796.Value)
        {
            LcdSt7796Xres = this.Config<int>("LCD_ST7796_XRES")
                .Prompt("ST7796 X Resolution (raw panel width)")
                .Default(320)
                .Help("Raw horizontal resolution of the ST7796 panel in pixels.\nFor the ST7796S this is 320. Effective display width\ndepends on the selected orientation.");

            LcdSt7796Yres = this.Config<int>("LCD_ST7796_YRES")
                .Prompt("ST7796 Y Resolution (raw panel height)")
                .Default(480)
                .Help("Raw vertical resolution of the ST7796 panel in pixels.\nFor the ST7796S this is 480. Effective display height\ndepends on the selected orientation.");

            SelectedSt7796ColorDepth = this.Choice<St7796ColorDepth>(choice =>
            {
                choice.Prompt("ST7796 Color Depth");
                choice.Default(St7796ColorDepth.Rgb565);

                choice.Option(St7796ColorDepth.Rgb444, "LCD_ST7796_RGB444", "12-bit RGB444")
                    .Help("12-bit color depth (4096 colors).\nLower memory usage but reduced color quality.");

                choice.Option(St7796ColorDepth.Rgb565, "LCD_ST7796_RGB565", "16-bit RGB565")
                    .Help("16-bit color depth (65536 colors).\nGood balance between color quality and memory usage.");

                choice.Option(St7796ColorDepth.Rgb666, "LCD_ST7796_RGB666", "18-bit RGB666")
                    .Help("18-bit color depth (262144 colors).\nHigher quality but more memory and slower SPI transfers.");
            });

            LcdSt7796Bpp = this.Config<int>("LCD_ST7796_BPP")
                .Default(12, when: () => SelectedSt7796ColorDepth.Is(St7796ColorDepth.Rgb444))
                .Default(16, when: () => SelectedSt7796ColorDepth.Is(St7796ColorDepth.Rgb565))
                .Default(18, when: () => SelectedSt7796ColorDepth.Is(St7796ColorDepth.Rgb666));

            LcdSt7796Frequency = this.Config<int>("LCD_ST7796_FREQUENCY")
                .Prompt("ST7796 SPI Frequency (Hz)")
                .Default(40000000)
                .Range(static () => RuleValue.From("1000000"), static () => RuleValue.From("80000000"))
                .Help("SPI bus frequency for ST7796 communication in Hz.\n40 MHz is the recommended safe default.\nHigher values require good signal integrity.");

            LcdSt7796Spimode = this.Config<int>("LCD_ST7796_SPIMODE")
                .Prompt("ST7796 SPI Mode")
                .Default(0)
                .Help("SPI mode for ST7796 (CPOL/CPHA).\nST7796 uses Mode 0 (CPOL=0, CPHA=0).");

            LcdSt7796Bgr = this.Config<bool>("LCD_ST7796_BGR")
                .Prompt("ST7796 Use BGR color order instead of RGB")
                .Default(false)
                .Help("Enable if colors appear swapped (red shown as blue).\nSets the BGR bit in the MADCTL register.");

            LcdSt7796Invcolor = this.Config<bool>("LCD_ST7796_INVCOLOR")
                .Prompt("ST7796 Invert display colors")
                .Default(false)
                .Help("Send INVON command during initialization to invert all\ndisplay colors. Disable to send INVOFF instead.");

            SelectedSt7796DisplayOrientation = this.Choice<St7796DisplayOrientation>(choice =>
            {
                choice.Prompt("ST7796 Display Orientation");
                choice.Default(St7796DisplayOrientation.Portrait);

                choice.Option(St7796DisplayOrientation.Portrait, "LCD_ST7796_PORTRAIT", "Portrait (320x480)")
                    .Help("Natural portrait orientation: 320 pixels wide,\n480 pixels tall.");

                choice.Option(St7796DisplayOrientation.Landscape, "LCD_ST7796_LANDSCAPE", "Landscape (480x320)")
                    .Help("Landscape orientation: 480 pixels wide, 320 pixels tall.");

                choice.Option(St7796DisplayOrientation.Rportrait, "LCD_ST7796_RPORTRAIT", "Reverse Portrait (320x480)")
                    .Help("Reverse portrait: 320 wide, 480 tall, rotated 180 degrees\nfrom normal portrait.");

                choice.Option(St7796DisplayOrientation.Rlandscape, "LCD_ST7796_RLANDSCAPE", "Reverse Landscape (480x320)")
                    .Help("Reverse landscape: 480 wide, 320 tall, rotated 270 degrees\nfrom normal portrait.");
            });

            SelectedSt7796DisplayRotation = this.Choice<St7796DisplayRotation>(choice =>
            {
                choice.Prompt("ST7796 Display Rotation");
                choice.Default(St7796DisplayRotation.Value0);

                choice.Option(St7796DisplayRotation.Value0, "LCD_ST7796_ROTATION_0", "0 degrees (no additional flip)")
                    .Help("No additional rotation applied after base orientation.");

                choice.Option(St7796DisplayRotation.Value180, "LCD_ST7796_ROTATION_180", "180 degrees (flip)")
                    .Help("Additional 180-degree flip after the base orientation.\nUse when the display is mounted upside down.");
            });

            LcdSt7796Rotation = this.Config<int>("LCD_ST7796_ROTATION")
                .Default(0, when: () => SelectedSt7796DisplayRotation.Is(St7796DisplayRotation.Value0))
                .Default(180, when: () => SelectedSt7796DisplayRotation.Is(St7796DisplayRotation.Value180));

            if (Symbols.VideoFb.Value)
            {
                LcdSt7796FbSize = this.Config<int>("LCD_ST7796_FB_SIZE")
                    .Prompt("ST7796 Framebuffer size (KB)")
                    .Default(300)
                    .Range(static () => RuleValue.From("150"), static () => RuleValue.From("600"))
                    .Help("Framebuffer allocation size in kilobytes.\nFull-screen requirements at 320x480:\n  RGB444 (12-bit): 225 KB\n  RGB565 (16-bit): 300 KB\n  RGB666 (18-bit): 450 KB");
            }
        }

        LcdGc9a01 = this.Config<bool>("LCD_GC9A01")
            .Prompt("Galaxycore GC9A01 TFT Controller")
            .Default(false);

        if (LcdGc9a01.Value)
        {
            LcdGc9a01Xres = this.Config<int>("LCD_GC9A01_XRES")
                .Prompt("GC9A01 X Resolution")
                .Default(240)
                .Help("Specifies the X resolution of the LCD.");

            LcdGc9a01Yres = this.Config<int>("LCD_GC9A01_YRES")
                .Prompt("GC9A01 Y Resolution")
                .Default(240)
                .Help("Specifies the Y resolution of the LCD.");

            LcdGc9a01Xoffset = this.Config<int>("LCD_GC9A01_XOFFSET")
                .Prompt("GC9A01 X Offset")
                .Default(0)
                .Help("Specifies the X offset of the LCD.");

            LcdGc9a01Yoffset = this.Config<int>("LCD_GC9A01_YOFFSET")
                .Prompt("GC9A01 Y Offset")
                .Default(0)
                .Help("Specifies the Y offset of the LCD.");

            LcdGc9a01Bgr = this.Config<bool>("LCD_GC9A01_BGR")
                .Prompt("Swap R & B channel")
                .Default(false);

            LcdGc9a01Bpp = this.Config<int>("LCD_GC9A01_BPP")
                .Prompt("Bit Per Pixel (12 or 16)")
                .Default(16);

            LcdGc9a01Spimode = this.Config<int>("LCD_GC9A01_SPIMODE")
                .Prompt("SPI Mode")
                .Default(0);

            LcdGc9a01Frequency = this.Config<int>("LCD_GC9A01_FREQUENCY")
                .Prompt("SPI Frequency")
                .Default(1000000);
        }

        LcdJd9851 = this.Config<bool>("LCD_JD9851")
            .Prompt("Fitipower JD9851 TFT Controller")
            .Default(false);

        if (LcdJd9851.Value)
        {
            LcdJd9851Xres = this.Config<int>("LCD_JD9851_XRES")
                .Prompt("JD9851 X Resolution")
                .Default(240)
                .Help("Specifies the X resolution of the LCD.");

            LcdJd9851Yres = this.Config<int>("LCD_JD9851_YRES")
                .Prompt("JD9851 Y Resolution")
                .Default(320)
                .Help("Specifies the Y resolution of the LCD.");

            LcdJd9851Xoffset = this.Config<int>("LCD_JD9851_XOFFSET")
                .Prompt("JD9851 X Offset")
                .Default(0)
                .Help("Specifies the X offset of the LCD.");

            LcdJd9851Yoffset = this.Config<int>("LCD_JD9851_YOFFSET")
                .Prompt("JD9851 Y Offset")
                .Default(0)
                .Help("Specifies the Y offset of the LCD.");

            LcdJd9851Bgr = this.Config<bool>("LCD_JD9851_BGR")
                .Prompt("Swap R & B channel")
                .Default(false);

            LcdJd9851Bpp = this.Config<int>("LCD_JD9851_BPP")
                .Prompt("Bit Per Pixel (16)")
                .Default(16);

            LcdJd9851Spimode = this.Config<int>("LCD_JD9851_SPIMODE")
                .Prompt("SPI Mode")
                .Default(0);

            LcdJd9851Frequency = this.Config<int>("LCD_JD9851_FREQUENCY")
                .Prompt("SPI Frequency")
                .Default(1000000);

            LcdJd9851Invert = this.Config<bool>("LCD_JD9851_INVERT")
                .Prompt("Enter into display inversion mode")
                .Default(false);

            LcdJd9851Te = this.Config<bool>("LCD_JD9851_TE")
                .Prompt("Tearing effect line on")
                .Default(false);
        }

        LcdPcd8544 = this.Config<bool>("LCD_PCD8544")
            .Prompt("Nokia 5110 LCD Display (Philips PCD8544)")
            .Default(false)
            .Help("LCD Display Module, PCD8544, Philips\n\nRequired LCD driver settings:\nLCD_MAXCONTRAST should be 255, but any value >0 and <=255 will be accepted.");

        if (LcdPcd8544.Value)
        {
            Pcd8544Ninterfaces = this.Config<int>("PCD8544_NINTERFACES")
                .Prompt("Number of PCD8544 Devices")
                .Default(1)
                .Help("Specifies the number of physical PCD8544 devices that will be\nsupported.  NOTE:  At present, this must be undefined or defined to be 1.");

            Pcd8544Xres = this.Config<int>("PCD8544_XRES")
                .Prompt("PCD8544 X Resolution")
                .Default(84)
                .Help("Specifies the X resolution of the LCD.");

            Pcd8544Yres = this.Config<int>("PCD8544_YRES")
                .Prompt("PCD8544 Y Resolution")
                .Default(48)
                .Help("Specifies the Y resolution of the LCD.");

            Pcd8544InverseVideo = this.Config<bool>("PCD8544_INVERSE_VIDEO")
                .Prompt("PCD8544 Inverse video")
                .Default(false)
                .Help("Inverse video on LCD.");
        }

        LcdSt7565 = this.Config<bool>("LCD_ST7565")
            .Prompt("ST7565 LCD Display Module")
            .Default(false)
            .Help("LCD Display Module, ST7565, Univision Technology Inc.\n\nRequired LCD driver settings:\nLCD_MAXCONTRAST should be 255, but any value >0 and <=255 will be accepted.");

        if (LcdSt7565.Value)
        {
            SelectedLcdDisplayModuleInitializationSequence = this.Choice<LcdDisplayModuleInitializationSequence>(choice =>
            {
                choice.Prompt("LCD Display Module initialization sequence");
                choice.Default(LcdDisplayModuleInitializationSequence.NhdC12864kgz);

                choice.Option(LcdDisplayModuleInitializationSequence.NhdC12864kgz, "NHD_C12864KGZ", "like NHD C12864KGZ");

                choice.Option(LcdDisplayModuleInitializationSequence.Erc128643, "ERC_12864_3", "like ERC12864-3");

                choice.Option(LcdDisplayModuleInitializationSequence.Aqm1248a, "AQM_1248A", "like AQM1248A");
            });

            St7565Ninterfaces = this.Config<int>("ST7565_NINTERFACES")
                .Prompt("Number of ST7565 Devices")
                .Default(1)
                .Help("Specifies the number of physical ST7565 devices that will be\nsupported.  NOTE:  At present, this must be undefined or defined to be 1.");

            St7565Xres = this.Config<int>("ST7565_XRES")
                .Prompt("ST7565 X Resolution")
                .Default(128)
                .Help("Specifies the X resolution of the LCD.");

            St7565Yres = this.Config<int>("ST7565_YRES")
                .Prompt("ST7565 Y Resolution")
                .Default(48, when: () => SelectedLcdDisplayModuleInitializationSequence.Is(LcdDisplayModuleInitializationSequence.Aqm1248a))
                .Default(64)
                .Help("Specifies the Y resolution of the LCD.");

            St7565MirrorX = this.Config<bool>("ST7565_MIRROR_X")
                .Prompt("ST7565 apply mirror on X")
                .Default(false)
                .Help("Mirror X on LCD.");

            St7565MirrorY = this.Config<bool>("ST7565_MIRROR_Y")
                .Prompt("ST7565 apply mirror on Y")
                .Default(() => SelectedLcdDisplayModuleInitializationSequence.Is(LcdDisplayModuleInitializationSequence.Aqm1248a))
                .Default(false)
                .Help("Mirror Y on LCD.");

            St7565InverseVideo = this.Config<bool>("ST7565_INVERSE_VIDEO")
                .Prompt("ST7565 Inverse video")
                .Default(false)
                .Help("Inverse video on LCD.");
        }

        LcdSt7567 = this.Config<bool>("LCD_ST7567")
            .Prompt("ST7567 LCD Display Module")
            .Default(false)
            .Help("LCD Display Module, ST7567, Univision Technology Inc.  Used\nwith the LPCXpresso and Embedded Artists base board.\n\nRequired LCD driver settings:\nLCD_MAXCONTRAST should be 255, but any value >0 and <=255 will be accepted.\nLCD_MAXPOWER should be 1:  0=off, 1=on\n\nRequired SPI driver settings:\nSPI_CMDDATA - Include support for cmd/data selection.");

        if (LcdSt7567.Value)
        {
            St7567Spimode = this.Config<int>("ST7567_SPIMODE")
                .Prompt("ST7567 SPI Mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Controls the SPI mode");

            St7567Frequency = this.Config<int>("ST7567_FREQUENCY")
                .Prompt("ST7567 SPI Frequency")
                .Default(3500000)
                .Help("Define to use a different bus frequency");

            St7567Ninterfaces = this.Config<int>("ST7567_NINTERFACES")
                .Prompt("Number of ST7567 Devices")
                .Default(1)
                .Help("Specifies the number of physical ST7567 devices that will be\nsupported.  NOTE:  At present, this must be undefined or defined to be 1.");

            St7567Power = this.Config<bool>("ST7567_POWER")
                .Prompt("Power control")
                .Default(false)
                .Help("If the hardware supports a controllable LCD a power supply, this\nconfiguration should be defined.  In this case the system must\nprovide an interface ug_power().");

            St7567Xres = this.Config<int>("ST7567_XRES")
                .Prompt("ST7567 X Resolution")
                .Default(128)
                .Help("Specifies the X resolution of the LCD.");

            St7567Yres = this.Config<int>("ST7567_YRES")
                .Prompt("ST7567 Y Resolution")
                .Default(64)
                .Help("Specifies the Y resolution of the LCD.");
        }

        LcdUg2864ambag01 = this.Config<bool>("LCD_UG2864AMBAG01")
            .Prompt("UG-2864AMBAG01 OLED Display Module")
            .Default(false)
            .Help("OLED Display Module, UG-2864AMBAG01, Univision Technology Inc.\n\nRequired LCD driver settings:\nLCD_MAXCONTRAST should be 255, but any value >0 and <=255 will be accepted.\nLCD_MAXPOWER should be 1:  0=off, 1=on\n\nRequired SPI driver settings:\nSPI_CMDDATA - Include support for cmd/data selection.");

        if (LcdUg2864ambag01.Value)
        {
            Ug2864ambag01Spimode = this.Config<int>("UG2864AMBAG01_SPIMODE")
                .Prompt("UG-2864AMBAG01 SPI Mode")
                .Default(3)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Controls the SPI mode");

            Ug2864ambag01Frequency = this.Config<int>("UG2864AMBAG01_FREQUENCY")
                .Prompt("UG-2864AMBAG01 SPI Frequency")
                .Default(3500000)
                .Help("Define to use a different bus frequency");

            Ug2864ambag01Ninterfaces = this.Config<int>("UG2864AMBAG01_NINTERFACES")
                .Prompt("Number of UG-2864AMBAG01 Devices")
                .Default(1)
                .Help("Specifies the number of physical UG-9664HSWAG01 devices that will be\nsupported.  NOTE:  At present, this must be undefined or defined to be 1.");
        }

        LcdSsd1289 = this.Config<bool>("LCD_SSD1289")
            .Prompt("LCD Based on SSD1289 Controller")
            .Default(false)
            .Help("Enables generic support for any LCD based on the Solomon Systech,\nLtd, SSD1289 Controller.  Use of this driver will usually require so\ndetailed customization of the LCD initialization code as necessary\nfor the specific LCD driven by the SSD1289 controller.");

        if (LcdSsd1289.Value)
        {
            SelectedSsd1289InitializationProfile = this.Choice<Ssd1289InitializationProfile>(choice =>
            {
                choice.Prompt("SSD1289 Initialization Profile");
                choice.Default(Ssd1289InitializationProfile.Profile1);

                choice.Option(Ssd1289InitializationProfile.Profile1, "SSD1289_PROFILE1", "Profile 1");

                choice.Option(Ssd1289InitializationProfile.Profile2, "SSD1289_PROFILE2", "Profile 2");

                choice.Option(Ssd1289InitializationProfile.Profile3, "SSD1289_PROFILE3", "Profile 3");
            });
        }

        LcdSharpMemlcd = this.Config<bool>("LCD_SHARP_MEMLCD")
            .Prompt("Sharp Memory LCD Suite")
            .Default(false)
            .Help("memlcd.c. Driver for Sharp Memory LCD Suite.");

        if (LcdSharpMemlcd.Value)
        {
            SelectedMemoryLcdModel = this.Choice<MemoryLcdModel>(choice =>
            {
                choice.Prompt("Memory LCD Model");
                choice.Default(MemoryLcdModel.Ls013b7dh03);

                choice.Option(MemoryLcdModel.Ls013b7dh01, "MEMLCD_LS013B7DH01", "LS013B7DH01")
                    .Help("Selects the LS013B7DH01 model");

                choice.Option(MemoryLcdModel.Ls013b7dh03, "MEMLCD_LS013B7DH03", "LS013B7DH03")
                    .Help("Selects the LS013B7DH03 model");

                choice.Option(MemoryLcdModel.Ls027b7dh01a, "MEMLCD_LS027B7DH01A", "LS027B7DH01A")
                    .Help("Selects the LS027B7DH01A model");
            });

            MemlcdNinterfaces = this.Config<int>("MEMLCD_NINTERFACES")
                .Prompt("Number of physical Memory LCD devices")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1"))
                .Help("Specifies the number of physical Memory LCD devices that will\nbe supported.");

            MemlcdExtcominModeHw = this.Config<bool>("MEMLCD_EXTCOMIN_MODE_HW")
                .Prompt("Use hardware mode for EXTCOMIN")
                .Default(false)
                .Help("If use hardware mode to toggle VCOM, we need to send specific\ncommand at a constant frequency to trigger the LCD internal\nhardware logic.  While use software mode, we set up a timer to\ntoggle EXTCOMIN connected IO, basically, it is a hardware\ntimer to ensure a constant frequency.");

            MemlcdSpiFrequency = this.Config<int>("MEMLCD_SPI_FREQUENCY")
                .Prompt("SPI frequency")
                .Default(3500000)
                .Help("Define to use a different bus frequency, FIXME DEFAULT VALUE OK?");

            MemlcdBytePerPixel = this.Config<bool>("MEMLCD_BYTE_PER_PIXEL")
                .Prompt("Byte-Per-Pixel Memory Model")
                .Default(false)
                .Help("Selects the Byte-Per-Pixel buffer model, instead of Bit-Per-Pixel.\nLVGL Graphics Library uses Byte-Per-Pixel memory model.");
        }

        if (Symbols.Lcd.Value)
        {
            SelectedLcdOrientation = this.Choice<LcdOrientation>(choice =>
            {
                choice.Prompt("LCD Orientation");
                choice.Default(LcdOrientation.Landscape);
                choice.Help("Some LCD drivers may support displays in different orientations.\nIf the LCD driver supports this capability, than these are configuration\noptions to select that display orientation.");

                choice.Option(LcdOrientation.Landscape, "LCD_LANDSCAPE", "Landscape orientation")
                    .Help("Define for \"landscape\" orientation support.  Landscape mode refers one\nof two orientations where the display is wider than it is tall\n(LCD_RLANDSCAPE is the other).  This is the default orientation.");

                choice.Option(LcdOrientation.Portrait, "LCD_PORTRAIT", "Portrait orientation")
                    .Help("Define for \"portrait\" orientation support.  Portrait mode refers one\nof two orientations where the display is taller than it is wide\n(LCD_RPORTAIT is the other).");

                choice.Option(LcdOrientation.Rportrait, "LCD_RPORTRAIT", "Reverse portrait display")
                    .Help("Define for \"reverse portrait\" orientation support.  Reverse portrait mode\nrefers one of two orientations where the display is taller than it is\nwide (LCD_PORTAIT is the other).");

                choice.Option(LcdOrientation.Rlandscape, "LCD_RLANDSCAPE", "Reverse landscape orientation")
                    .Help("Define for \"reverse landscape\" orientation support.  Reverse landscape mode\nrefers one of two orientations where the display is wider than it is\ntall (LCD_LANDSCAPE is the other).");

                choice.Option(LcdOrientation.DynOrientation, "LCD_DYN_ORIENTATION", "Dynamic orientation")
                    .Help("Instead of deciding for a fixed orientation while compile time, choose to\nhave the possibility to switch the orientation while runtime. Orientation\nis a parameter of lcdinitialize().");
            });
        }

        LcdLpm013m091a = this.Config<bool>("LCD_LPM013M091A")
            .Prompt("JDI LPM013M091A LCD Driver")
            .Default(false)
            .Help("JDI LPM013M091A LCD Driver.\nThis driver doesn't support reading data.\nRecommended to use DMA to transfer data or displayed image would be\nbroken.");

        LcdIli9225 = this.Config<bool>("LCD_ILI9225")
            .Prompt("ILI9225 LCD Single Chip Driver")
            .Default(false)
            .Help("LCD Single Chip Driver, ILI9225, ILI Technology Corp.");

        if (LcdIli9225.Value)
        {
            LcdIli9225Xres = this.Config<int>("LCD_ILI9225_XRES")
                .Prompt("ILI9225 X Resolution")
                .Default(176)
                .Help("Specifies the X resolution of the LCD.");

            LcdIli9225Yres = this.Config<int>("LCD_ILI9225_YRES")
                .Prompt("ILI9225 Y Resolution")
                .Default(220)
                .Help("Specifies the Y resolution of the LCD.");

            LcdIli9225Bpp = this.Config<int>("LCD_ILI9225_BPP")
                .Prompt("Bit Per Pixel (16)")
                .Default(16);

            LcdIli9225Spimode = this.Config<int>("LCD_ILI9225_SPIMODE")
                .Prompt("SPI Mode")
                .Default(0);

            LcdIli9225Frequency = this.Config<int>("LCD_ILI9225_FREQUENCY")
                .Prompt("SPI Frequency")
                .Default(1000000);
        }

        LcdIli9340 = this.Config<bool>("LCD_ILI9340")
            .Prompt("ILI9340 LCD Single Chip Driver")
            .Default(false)
            .Help("LCD Single Chip Driver, ILI9340, ILI Technology Corp.\n\nRequired LCD driver settings:\nLCD_MAXCONTRAST should be 255, but any value >0 and <=255 will be accepted.\nLCD_MAXPOWER should be 1:  0=off, 1=on");

        if (LcdIli9340.Value)
        {
            LcdIli9340Ninterfaces = this.Config<int>("LCD_ILI9340_NINTERFACES")
                .Prompt("Number of supported display driver")
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("2"))
                .Default(1)
                .Help("Define the number of supported  displays driven by a ili9340 LCD Single\nChip Driver.");
        }

        if (Symbols.LcdIli9340Ninterfaces.Raw == RuleValue.From("1") | Symbols.LcdIli9340Ninterfaces.Raw == RuleValue.From("2"))
        {
            LcdIli9340Iface0 = this.Config<bool>("LCD_ILI9340_IFACE0")
                .Prompt("(1) LCD Display")
                .Help("Configure first LCD Display.");
        }

        if (LcdIli9340Iface0.Value)
        {
            SelectedLcdOrientation2 = this.Choice<LcdOrientation2>(choice =>
            {
                choice.Prompt("LCD Orientation");
                choice.Default(LcdOrientation2.Landscape);
                choice.Help("Configure display orientation.");

                choice.Option(LcdOrientation2.Landscape, "LCD_ILI9340_IFACE0_LANDSCAPE", "Landscape orientation")
                    .Help("Define for \"landscape\" orientation support.");

                choice.Option(LcdOrientation2.Portrait, "LCD_ILI9340_IFACE0_PORTRAIT", "Portrait orientation")
                    .Help("Define for \"portrait\" orientation support.");

                choice.Option(LcdOrientation2.Rlandscape, "LCD_ILI9340_IFACE0_RLANDSCAPE", "Reverse landscape orientation")
                    .Help("Define for \"reverse landscape\" orientation support.");

                choice.Option(LcdOrientation2.Rportrait, "LCD_ILI9340_IFACE0_RPORTRAIT", "Reverse portrait display")
                    .Help("Define for \"reverse portrait\" orientation support.");
            });

            SelectedColorFormat = this.Choice<ColorFormat>(choice =>
            {
                choice.Prompt("Color format");
                choice.Default(ColorFormat.Rgb565);
                choice.Help("LCD color format.");

                choice.Option(ColorFormat.Rgb565, "LCD_ILI9340_IFACE0_RGB565", "16 bpp RGB565 color format")
                    .Help("16 bpp RGB565 color format");
            });
        }

        if (Symbols.LcdIli9340Ninterfaces.Raw == RuleValue.From("2"))
        {
            LcdIli9340Iface1 = this.Config<bool>("LCD_ILI9340_IFACE1")
                .Prompt("(2) LCD Display")
                .Help("Configure second LCD Display.");
        }

        if (LcdIli9340Iface1.Value)
        {
            SelectedLcdOrientation3 = this.Choice<LcdOrientation3>(choice =>
            {
                choice.Prompt("LCD Orientation");
                choice.Default(LcdOrientation3.Landscape);
                choice.Help("Configure display orientation.");

                choice.Option(LcdOrientation3.Landscape, "LCD_ILI9340_IFACE1_LANDSCAPE", "Landscape orientation")
                    .Help("Define for \"landscape\" orientation support.");

                choice.Option(LcdOrientation3.Portrait, "LCD_ILI9340_IFACE1_PORTRAIT", "Portrait orientation")
                    .Help("Define for \"portrait\" orientation support.");

                choice.Option(LcdOrientation3.Rlandscape, "LCD_ILI9340_IFACE1_RLANDSCAPE", "Reverse landscape orientation")
                    .Help("Define for \"reverse landscape\" orientation support.");

                choice.Option(LcdOrientation3.Rportrait, "LCD_ILI9340_IFACE1_RPORTRAIT", "Reverse portrait display")
                    .Help("Define for \"reverse portrait\" orientation support.");
            });

            SelectedColorFormat2 = this.Choice<ColorFormat2>(choice =>
            {
                choice.Prompt("Color format");
                choice.Default(ColorFormat2.Rgb565);
                choice.Help("LCD color format.");

                choice.Option(ColorFormat2.Rgb565, "LCD_ILI9340_IFACE1_RGB565", "16 bpp RGB565 color format")
                    .Help("16 bpp RGB565 color format");
            });
        }

        LcdIli9341 = this.Config<bool>("LCD_ILI9341")
            .Prompt("ILI9341 LCD Single Chip Driver")
            .Default(false)
            .Help("LCD Single Chip Driver, ILI9341, ILI Technology Corp. Used\nwith the STM32F429i Discovery Board.\n\nRequired LCD driver settings:\nLCD_MAXCONTRAST should be 255, but any value >0 and <=255 will be accepted.\nLCD_MAXPOWER should be 1:  0=off, 1=on");

        if (LcdIli9341.Value)
        {
            LcdIli9341Bgr = this.Config<bool>("LCD_ILI9341_BGR")
                .Prompt("Use BGR order for RGB colors.")
                .Default(false)
                .Help("Use BGR color order instead of RGB (Memory Access Control).");
        }

        if (LcdIli9341.Value)
        {
            LcdIli9341Ninterfaces = this.Config<int>("LCD_ILI9341_NINTERFACES")
                .Prompt("Number of supported display driver")
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("2"))
                .Default(1)
                .Help("Define the number of supported  displays driven by a ili9341 LCD Single\nChip Driver.");
        }

        if (Symbols.LcdIli9341Ninterfaces.Raw == RuleValue.From("1") | Symbols.LcdIli9341Ninterfaces.Raw == RuleValue.From("2"))
        {
            LcdIli9341Iface0 = this.Config<bool>("LCD_ILI9341_IFACE0")
                .Prompt("(1) LCD Display")
                .Help("Configure first LCD Display.");
        }

        if (LcdIli9341Iface0.Value)
        {
            LcdIli9341Iface0Width = this.Config<int>("LCD_ILI9341_IFACE0_WIDTH")
                .Prompt("Width of the display")
                .Default(240)
                .Help("Define the width of the display.");

            LcdIli9341Iface0Height = this.Config<int>("LCD_ILI9341_IFACE0_HEIGHT")
                .Prompt("Height of the display")
                .Default(320)
                .Help("Define the height of the display.");

            SelectedLcdOrientation4 = this.Choice<LcdOrientation4>(choice =>
            {
                choice.Prompt("LCD Orientation");
                choice.Default(LcdOrientation4.Landscape);
                choice.Help("Configure display orientation.");

                choice.Option(LcdOrientation4.Landscape, "LCD_ILI9341_IFACE0_LANDSCAPE", "Landscape orientation")
                    .Help("Define for \"landscape\" orientation support.");

                choice.Option(LcdOrientation4.Portrait, "LCD_ILI9341_IFACE0_PORTRAIT", "Portrait orientation")
                    .Help("Define for \"portrait\" orientation support.");

                choice.Option(LcdOrientation4.Rlandscape, "LCD_ILI9341_IFACE0_RLANDSCAPE", "Reverse landscape orientation")
                    .Help("Define for \"reverse landscape\" orientation support.");

                choice.Option(LcdOrientation4.Rportrait, "LCD_ILI9341_IFACE0_RPORTRAIT", "Reverse portrait display")
                    .Help("Define for \"reverse portrait\" orientation support.");
            });

            SelectedColorFormat3 = this.Choice<ColorFormat3>(choice =>
            {
                choice.Prompt("Color format");
                choice.Default(ColorFormat3.Rgb565);
                choice.Help("LCD color format.");

                choice.Option(ColorFormat3.Rgb565, "LCD_ILI9341_IFACE0_RGB565", "16 bpp RGB565 color format")
                    .Help("16 bpp RGB565 color format");
            });
        }

        if (Symbols.LcdIli9341Ninterfaces.Raw == RuleValue.From("2"))
        {
            LcdIli9341Iface1 = this.Config<bool>("LCD_ILI9341_IFACE1")
                .Prompt("(2) LCD Display")
                .Help("Configure second LCD Display.");
        }

        if (LcdIli9341Iface1.Value)
        {
            LcdIli9341Iface1Width = this.Config<int>("LCD_ILI9341_IFACE1_WIDTH")
                .Prompt("Width of the display")
                .Default(240)
                .Help("Define the width of the display.");

            LcdIli9341Iface1Height = this.Config<int>("LCD_ILI9341_IFACE1_HEIGHT")
                .Prompt("Height of the display")
                .Default(320)
                .Help("Define the height of the display.");

            SelectedLcdOrientation5 = this.Choice<LcdOrientation5>(choice =>
            {
                choice.Prompt("LCD Orientation");
                choice.Default(LcdOrientation5.Landscape);
                choice.Help("Configure display orientation.");

                choice.Option(LcdOrientation5.Landscape, "LCD_ILI9341_IFACE1_LANDSCAPE", "Landscape orientation")
                    .Help("Define for \"landscape\" orientation support.");

                choice.Option(LcdOrientation5.Portrait, "LCD_ILI9341_IFACE1_PORTRAIT", "Portrait orientation")
                    .Help("Define for \"portrait\" orientation support.");

                choice.Option(LcdOrientation5.Rlandscape, "LCD_ILI9341_IFACE1_RLANDSCAPE", "Reverse landscape orientation")
                    .Help("Define for \"reverse landscape\" orientation support.");

                choice.Option(LcdOrientation5.Rportrait, "LCD_ILI9341_IFACE1_RPORTRAIT", "Reverse portrait display")
                    .Help("Define for \"reverse portrait\" orientation support.");
            });

            SelectedColorFormat4 = this.Choice<ColorFormat4>(choice =>
            {
                choice.Prompt("Color format");
                choice.Default(ColorFormat4.Rgb565);
                choice.Help("LCD color format.");

                choice.Option(ColorFormat4.Rgb565, "LCD_ILI9341_IFACE1_RGB565", "16 bpp RGB565 color format")
                    .Help("16 bpp RGB565 color format");
            });
        }

        if (LcdIli9341.Value)
        {
            LcdLcddrvSpiif = this.Config<bool>("LCD_LCDDRV_SPIIF")
                .Prompt("Generic SPI Interface Driver (for ILI9341 or others)")
                .Default(false)
                .Help("SPI Interface shim to allow LCD and ePaper to be bound to\na normal SPI port.");
        }

        if (LcdLcddrvSpiif.Value)
        {
            LcdLcddrvSpeed = this.Config<int>("LCD_LCDDRV_SPEED")
                .Prompt("Generic SPI Interface speed")
                .Default(10000000)
                .Help("SPI Interface speed. According to the specification this is generally\nquite limited, but people have had success with much faster\nspeeds than the spec sheets say. YMMV.");
        }

        if (LcdLcddrvSpiif.Value)
        {
            LcdLcddrv3wire = this.Config<bool>("LCD_LCDDRV_3WIRE")
                .Prompt("Use 3-wire 9-bit SPI.")
                .Default(false)
                .Help("Specifies whether 3-wire or 4-wire (default) SPI is used.\n\n3-wire 9-bit SPI uses MSB to distinguish between CMD (0) or\nDATA (1). 4-wire 8-bit SPI uses dedicated CMD/DATA pin to\ndistinguish between CMD and DATA.");
        }

        if (Symbols.AllowBsdComponents.Value)
        {
            LcdRa8875 = this.Config<bool>("LCD_RA8875")
                .Prompt("RA8875 LCD Display Controller")
                .Default(false)
                .Help("LCD controller driver for RA8875 by RAiO Technologies Inc.");
        }

        if (LcdRa8875.Value)
        {
            SelectedMcuInterfaceWidth = this.Choice<McuInterfaceWidth>(choice =>
            {
                choice.Prompt("MCU Interface width");
                choice.Default(McuInterfaceWidth.Value8bit);
                choice.Help("Bit-width of MCU interface (8 or 16)");

                choice.Option(McuInterfaceWidth.Value8bit, "LCD_RA8875_8BIT", "8 bit");

                choice.Option(McuInterfaceWidth.Value16bit, "LCD_RA8875_16BIT", "16 bit");
            });

            SelectedColors = this.Choice<Colors>(choice =>
            {
                choice.Prompt("Colors");
                choice.Default(Colors.Value65k);
                choice.Help("Number of colors/color depth");

                choice.Option(Colors.Value256, "LCD_RA8875_256", "256 / 8 bit");

                choice.Option(Colors.Value65k, "LCD_RA8875_65K", "65k / 16 bit");
            });

            if (Symbols.BuildFlat.Value)
            {
                LcdRa8875Extended = this.Config<bool>("LCD_RA8875_EXTENDED")
                    .Prompt("Extended drawing interfaces")
                    .Default(false)
                    .Help("Build in some non-standard, custom drawing interfaces for the RA8875\nincluding the following: ra8875_drawrectangle(), ra8875_drawline(),\nra8875_drawtriangle(), and ra8875_drawcircle().  NOTE that these\nwill not be accessible by applications in protected or kernel build\nconfigurations.\n\nNOTE: The non-standard ra8875_clear(), ra8875_drawrectangle(),\nra8875_drawline() interfaces are always built and available for use\nbecause within the OS because these are used internally by the\ndriver anyway.");
            }
        }

        LcdFt80x = this.Config<bool>("LCD_FT80X")
            .Prompt("FTDI FT80x GUI Controller")
            .Default(false)
            .Help("Integrated LCD, Audio, Touchscreen controller driver for the FTDI\nFT80x \"EVE\" series.");
        if (Symbols.LcdFt80x.Value)
        {
            Symbols.SchedHpwork.Value = true;
        }

        if (LcdFt80x.Value)
        {
            SelectedFtdiFT80xPart = this.Choice<FtdiFT80xPart>(choice =>
            {
                choice.Prompt("FTDI FT80x part");
                choice.Default(FtdiFT80xPart.Ft800);

                choice.Option(FtdiFT80xPart.Ft800, "LCD_FT800", "FT800");

                choice.Option(FtdiFT80xPart.Ft801, "LCD_FT801", "FT801");
            });

            SelectedFtdiFT80xInterface = this.Choice<FtdiFT80xInterface>(choice =>
            {
                choice.Prompt("FTDI FT80x Interface");
                choice.Default(FtdiFT80xInterface.Spi);

                choice.Option(FtdiFT80xInterface.Spi, "LCD_FT80X_SPI", "SPI");
                if (choice.Is(FtdiFT80xInterface.Spi))
                {
                    Symbols.Spi.Value = true;
                }

                choice.Option(FtdiFT80xInterface.I2c, "LCD_FT80X_I2C", "I2C");
                if (choice.Is(FtdiFT80xInterface.I2c))
                {
                    Symbols.I2c.Value = true;
                }
            });

            if (SelectedFtdiFT80xPart.Is(FtdiFT80xPart.Ft801))
            {
                LcdFt801Multitouch = this.Config<bool>("LCD_FT801_MULTITOUCH")
                    .Prompt("FT801 Multi-touch")
                    .Default(false);
            }

            SelectedDisplaySize = this.Choice<DisplaySize>(choice =>
            {
                choice.Prompt("Display size");
                choice.Default(DisplaySize.Wqvga);

                choice.Option(DisplaySize.Wqvga, "LCD_FT80X_WQVGA", "WQVGA 480x272");

                choice.Option(DisplaySize.Qvga, "LCD_FT80X_QVGA", "QVGA 320x240");
            });

            SelectedAudioShutdownOptions = this.Choice<AudioShutdownOptions>(choice =>
            {
                choice.Prompt("Audio Shutdown Options");
                choice.Default(AudioShutdownOptions.Noshutdown);

                choice.Option(AudioShutdownOptions.Noshutdown, "LCD_FT80X_AUDIO_NOSHUTDOWN", "No amplifier shutdown control")
                    .Help("There is no audio amplifier or the audio amplifier is not under\nsoftware control.");

                choice.Option(AudioShutdownOptions.Mcushutdown, "LCD_FT80X_AUDIO_MCUSHUTDOWN", "MCU controls audio shutdown")
                    .Help("The audio amplifier is controlled via an MCU GPIO output pin.");

                choice.Option(AudioShutdownOptions.Gpioshutdown, "LCD_FT80X_AUDIO_GPIOSHUTDOWN", "FT80X controls audio shutdown")
                    .Help("The audio amplifier is controlled via an FT80x GPIO output pin.");
            });

            if (SelectedAudioShutdownOptions.Is(AudioShutdownOptions.Gpioshutdown))
            {
                LcdFt80xAudioGpio = this.Config<int>("LCD_FT80X_AUDIO_GPIO")
                    .Prompt("FT80x audio shutdown GPIO")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Identifies the GPIO pin used to control the amplifier shutdown\noutput.");
            }
        }

        LcdSsd1680 = this.Config<bool>("LCD_SSD1680")
            .Prompt("SSD1680/SSD1681 E-PAPER Single Chip Driver")
            .Default(false)
            .Help("e-paper Display Module based on SSD1680/SSD1681 controller.\n\nRequired SPI driver settings:\nSPI_CMDDATA - Include support for cmd/data selection.");
        if (Symbols.LcdSsd1680.Value)
        {
            Symbols.SpiCmddata.Value = true;
        }

        if (LcdSsd1680.Value)
        {
            SelectedDisplayTypeAndSize = this.Choice<DisplayTypeAndSize>(choice =>
            {
                choice.Prompt("Display type and size");
                choice.Default(DisplayTypeAndSize.Ssd1680290);

                choice.Option(DisplayTypeAndSize.Ssd1680213V2, "LCD_SSD1680_2_13_V2", "2.13 inch 122/250 mono v2");

                choice.Option(DisplayTypeAndSize.Ssd1680213Red, "LCD_SSD1680_2_13_RED", "2.13 inch 122/250 tri color (red)");

                choice.Option(DisplayTypeAndSize.Ssd1680290, "LCD_SSD1680_2_90", "2.9 inch 128/296 mono");

                choice.Option(DisplayTypeAndSize.Ssd1680290Red, "LCD_SSD1680_2_90_RED", "2.9 inch 128/296 tri color (red)");

                choice.Option(DisplayTypeAndSize.Ssd1681154, "LCD_SSD1681_1_54", "1.54 inch 200/200 mono")
                    .Help("1.54 inch 200x200 e-paper display module based on SSD1681 controller.");
            });

            Ssd1680Spimode = this.Config<int>("SSD1680_SPIMODE")
                .Prompt("SSD1680 SPI Mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Selects the SPI mode used with the SSD1680 device");

            Ssd1680Frequency = this.Config<int>("SSD1680_FREQUENCY")
                .Prompt("SSD1680 SPI Frequency")
                .Default(5000000)
                .Range(static () => RuleValue.From("100000"), static () => RuleValue.From("20000000"))
                .Help("Selects the SPI bus frequency used with the SSD1680 device.\nMax for read mode is 2.5 MHz, for write mode is 20 HHz");
        }
    }
}
