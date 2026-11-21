using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Analog;

internal sealed class AnalogMenu : Menu
{
    public enum MaximMax1161xChipType { Value4chan, Value8chan, Value12chan }
    public enum Mcp47x6Variant { Mcp4706, Mcp4716, Mcp4726 }
    public enum Mcp48xxVariant { Mcp4802, Mcp4812, Mcp4822 }
    public Config<bool> Analog { get; private set; } = null!;
    public Config<bool> Adc { get; private set; } = null!;
    public Config<int> AdcFifosize { get; private set; } = null!;
    public Config<int> AdcNpollwaiters { get; private set; } = null!;
    public Config<bool> AdcAds1242 { get; private set; } = null!;
    public Config<bool> AdcAds125x { get; private set; } = null!;
    public Config<int> Ads1255Frequency { get; private set; } = null!;
    public Config<bool> AdcLtc1867l { get; private set; } = null!;
    public Config<int> Ltc1867lFrequency { get; private set; } = null!;
    public Config<bool> AdcPga11x { get; private set; } = null!;
    public Config<int> Pga11xSpifrequency { get; private set; } = null!;
    public Config<int> Pga11xSpimode { get; private set; } = null!;
    public Config<bool> Pga11xDaisychain { get; private set; } = null!;
    public Config<bool> Pga11xMultiple { get; private set; } = null!;
    public Config<bool> AdcAds7828 { get; private set; } = null!;
    public Config<int> Ads7828Frequency { get; private set; } = null!;
    public Config<bool> AdcMax1161x { get; private set; } = null!;
    public Config<int> Max1161xFrequency { get; private set; } = null!;
    public Choice<MaximMax1161xChipType> SelectedMaximMax1161xChipType { get; private set; } = null!;
    public Config<bool> AdcHx711 { get; private set; } = null!;
    public Config<bool> AdcHa711AddDelay { get; private set; } = null!;
    public Config<bool> AdcMcp3008 { get; private set; } = null!;
    public Config<int> AdcMcp3008SpiFrequency { get; private set; } = null!;
    public Config<bool> AdcMcp3008Differential { get; private set; } = null!;
    public Config<bool> AdcAds7046 { get; private set; } = null!;
    public Config<int> Ads7046Frequency { get; private set; } = null!;
    public Config<bool> AdcAds1115 { get; private set; } = null!;
    public Config<int> AdcAds1115I2cFrequency { get; private set; } = null!;
    public Config<Hex> AdcAds1115Addr { get; private set; } = null!;
    public Config<int> AdcAds1115Channel { get; private set; } = null!;
    public Config<int> AdcAds1115Pga { get; private set; } = null!;
    public Config<bool> AdcAds1115Continous { get; private set; } = null!;
    public Config<int> AdcAds1115Dr { get; private set; } = null!;
    public Config<bool> AdcAds1115CompMode { get; private set; } = null!;
    public Config<bool> AdcAds1115CompPol { get; private set; } = null!;
    public Config<bool> AdcAds1115CompLat { get; private set; } = null!;
    public Config<int> AdcAds1115CompQue { get; private set; } = null!;
    public Config<int> AdcAds1115HiThresh { get; private set; } = null!;
    public Config<int> AdcAds1115LoThresh { get; private set; } = null!;
    public Config<bool> Comp { get; private set; } = null!;
    public Config<bool> Dac { get; private set; } = null!;
    public Config<int> DacFifosize { get; private set; } = null!;
    public Config<bool> DacAd5410 { get; private set; } = null!;
    public Config<bool> Dac7571 { get; private set; } = null!;
    public Config<int> Dac7571I2cFrequency { get; private set; } = null!;
    public Config<bool> Dac7554 { get; private set; } = null!;
    public Config<bool> Mcp47x6 { get; private set; } = null!;
    public Choice<Mcp47x6Variant> SelectedMcp47x6Variant { get; private set; } = null!;
    public Config<int> Mcp47x6I2cFrequency { get; private set; } = null!;
    public Config<bool> Mcp48xx { get; private set; } = null!;
    public Choice<Mcp48xxVariant> SelectedMcp48xxVariant { get; private set; } = null!;
    public Config<int> Mcp48xxSpiFrequency { get; private set; } = null!;
    public Config<bool> Opamp { get; private set; } = null!;
    public Config<bool> Lmp92001 { get; private set; } = null!;
    public Config<int> Lmp92001I2cFrequency { get; private set; } = null!;

    internal AnalogMenu()
    {
        Analog = this.Config<bool>("ANALOG", isMenu: true)
            .Prompt("Analog Device(ADC/DAC) Support")
            .Default(false)
            .Help("This directory holds implementations of analog device drivers.\nThis includes drivers for Analog to Digital Conversion (ADC) as\nwell as drivers for Digital to Analog Conversion (DAC).\nSee include/nuttx/analog/*.h for registration information.");

        if (Analog.Value)
        {
            Adc = this.Config<bool>("ADC")
                .Prompt("Analog-to-Digital Conversion")
                .Default(false)
                .Help("Select to enable support for analog input device support.  This includes\nnot only Analog-to-Digital Converters (ADC) but also amplifiers and\nanalog multiplexers.\n\nThis selection enables:\n\n        - The upper half, device-independent ADC character driver, and\n        - Selection of common lower half ADC drivers.\n\nMCU-specific, lower half drivers may be selected independently of\nCONFIG_ADC.  However, if CONFIG_ADC is selected, then it is assume\nthat lower half ADC drivers will be used only with the common ADC\nupper half driver.");

            if (Adc.Value)
            {
                AdcFifosize = this.Config<int>("ADC_FIFOSIZE")
                    .Prompt("ADC buffer size")
                    .Default(8)
                    .Help("This variable defines the size of the ADC ring buffer that is used\nto queue received ADC data until they can be retrieved by the\napplication by reading from the ADC character device.  NOTE:  Since\nthis is a ring buffer, the actual number of bytes that can be\nretained in buffer is (ADC_FIFOSIZE - 1).");

                AdcNpollwaiters = this.Config<int>("ADC_NPOLLWAITERS")
                    .Prompt("Number of poll waiters")
                    .Default(2)
                    .Help("Maximum number of threads that can be waiting on poll.");

                AdcAds1242 = this.Config<bool>("ADC_ADS1242")
                    .Prompt("TI ADS1242 support")
                    .Default(false)
                    .Help("Enable driver support for the ADS1242 24-Bit SPI powered ADC.\n\nThis driver supports reading the ADC conversion result as well as\nconfiguring the ADC, setting the input channel, etc. is implemented\nvia ioctl calls. However, it does not yet implement the standard ADC\ninterface.");
                if (Symbols.AdcAds1242.Value)
                {
                    Symbols.Spi.Value = true;
                }

                if (Symbols.AllowBsdComponents.Value)
                {
                    AdcAds125x = this.Config<bool>("ADC_ADS125X")
                        .Prompt("TI ADS1255/ADS1256 support")
                        .Default(false);
                    if (Symbols.AdcAds125x.Value)
                    {
                        Symbols.Spi.Value = true;
                        Symbols.SchedHpwork.Value = true;
                    }
                }

                if (AdcAds125x.Value)
                {
                    Ads1255Frequency = this.Config<int>("ADS1255_FREQUENCY")
                        .Prompt("ADS1255/ADS1256 SPI frequency")
                        .Default(1000000);
                }

                AdcLtc1867l = this.Config<bool>("ADC_LTC1867L")
                    .Prompt("LTC 1863L/1867L support")
                    .Default(false)
                    .Help("Enable driver support for the LTC 1863L (12 bit) and LTC 1867L (16 bit) SPI powered ADC.\n\nNote that the ADC conversion is started via the ANIOC_TRIGGER iotcl.");
                if (Symbols.AdcLtc1867l.Value)
                {
                    Symbols.Spi.Value = true;
                }

                if (AdcLtc1867l.Value)
                {
                    Ltc1867lFrequency = this.Config<int>("LTC1867L_FREQUENCY")
                        .Prompt("LTC 1863L/1867L SPI frequency")
                        .Default(1000000)
                        .Help("LTC 1863L/1867L SPI frequency. Maximum is 20 MHz.");
                }

                AdcPga11x = this.Config<bool>("ADC_PGA11X")
                    .Prompt("TI PGA112/3/6/7 support")
                    .Default(false)
                    .Help("Enables support for the  PGA112, PGA113, PGA116, PGA117 Zero-Drift\nPROGRAMMABLE GAIN AMPLIFIER with MUX");
                if (Symbols.AdcPga11x.Value)
                {
                    Symbols.Spi.Value = true;
                }

                if (AdcPga11x.Value)
                {
                    Pga11xSpifrequency = this.Config<int>("PGA11X_SPIFREQUENCY")
                        .Prompt("TI PGA112/3/6/7 SPI frequency")
                        .Default(1000000)
                        .Help("PGA11x SPI frequency.");

                    Pga11xSpimode = this.Config<int>("PGA11X_SPIMODE")
                        .Prompt("TI PGA112/3/6/7 SPI mode")
                        .Default(0)
                        .Help("PGA11x SPI mode.  The specification says that the device operates in Mode 0 or\nMode 3.  But sometimes you need to tinker with this to get things to work\ncorrectly. Default:  Mode 0");

                    Pga11xDaisychain = this.Config<bool>("PGA11X_DAISYCHAIN")
                        .Prompt("TI PGA112/3/6/7 daisy chain mode")
                        .Default(false)
                        .Help("Enable support to use two PGA116/7's in Daisy Chain configuration.");

                    if (!Pga11xDaisychain.Value)
                    {
                        Pga11xMultiple = this.Config<bool>("PGA11X_MULTIPLE")
                            .Prompt("Multiple TI PGA112/3/6/7 support")
                            .Default(false)
                            .Help("Can be defined to support multiple PGA11X devices on board with separate\nchip selects (not daisy chained).  Each device will require a customized\nSPI interface to distinguish them when SPI_SELECT is called with\ndevid=SPIDEV_MUX(n).");
                    }
                }

                AdcAds7828 = this.Config<bool>("ADC_ADS7828")
                    .Prompt("TI ADS7828 support")
                    .Default(false)
                    .Help("Enable driver support for the ADS7828 12-Bit I2C powered ADC.\n\nThis driver supports reading single or multiple ADC conversion result\nas well as onfiguring the ADC, via ioctl calls.");
                if (Symbols.AdcAds7828.Value)
                {
                    Symbols.I2c.Value = true;
                }

                if (AdcAds7828.Value)
                {
                    Ads7828Frequency = this.Config<int>("ADS7828_FREQUENCY")
                        .Prompt("TI ADS7828 I2C frequency")
                        .Default(100000)
                        .Help("ADS7828 supports standard, fast, and high-speed I2C modes.");
                }

                AdcMax1161x = this.Config<bool>("ADC_MAX1161X")
                    .Prompt("Maxim MAX11612-11617 support")
                    .Default(false)
                    .Help("Enable driver support for the MAX1161X 12-Bit I2C powered ADC Family.\n\nThis driver supports reading single or multiple ADC conversion result\nas well as onfiguring the ADC, via ioctl calls.");
                if (Symbols.AdcMax1161x.Value)
                {
                    Symbols.I2c.Value = true;
                }

                if (AdcMax1161x.Value)
                {
                    Max1161xFrequency = this.Config<int>("MAX1161X_FREQUENCY")
                        .Prompt("Maxim MAX1161X I2C frequency")
                        .Default(100000)
                        .Help("MAX1161X supports standard, fast, and high-speed I2C modes.");

                    SelectedMaximMax1161xChipType = this.Choice<MaximMax1161xChipType>(choice =>
                    {
                        choice.Prompt("Maxim MAX1161X Chip Type");

                        choice.Option(MaximMax1161xChipType.Value4chan, "MAX1161X_4CHAN", "MAX11612/MAX11613 4 Channels");

                        choice.Option(MaximMax1161xChipType.Value8chan, "MAX1161X_8CHAN", "MAX11614/MAX11615 8 Channels");

                        choice.Option(MaximMax1161xChipType.Value12chan, "MAX1161X_12CHAN", "MAX11616/MAX11617 12 Channels");
                    });
                }

                AdcHx711 = this.Config<bool>("ADC_HX711")
                    .Prompt("Avia Semiconductor HX711 support")
                    .Default(false)
                    .Help("Enable driver to support Avia Semiconductor HX711 ADC\ndesigned for weight scales.\n\nDriver supports both 'a' and 'b' channels with 32, 64\nand 128 gain.\n\nDriver does not support continuous read and is not buffered.\nDriver uses interrupts to not hog the CPU while waiting\nfor hx711 to be ready.");

                if (AdcHx711.Value)
                {
                    AdcHa711AddDelay = this.Config<bool>("ADC_HA711_ADD_DELAY")
                        .Prompt("Add 1us delay between clock pulses")
                        .Default(true, when: static () => Symbols.BoardLoopspermsec.Raw >= RuleValue.From("15000"))
                        .Help("HX711 requires about 1us between clock pulses to work.\nThis is not an issue on slower chips, but faster chips\nwill most likely try to clock HX711 too fast, which\nwill result in data lose.\n\nIf this is enabled, code will insert 1us of delay to each\nclock change. Enable this only if you get data lose, or\nelse you will just introduce unnecessary delay to your\nprogram.\n\nBest way to know if you need this, is to compile\nHX711 demo program and run it. If there are no errors\nreported during runtime, you can turn this of. If you\nsee communication errors, then you should enable this.");
                }

                AdcMcp3008 = this.Config<bool>("ADC_MCP3008")
                    .Prompt("MCP3008 support")
                    .Default(false)
                    .Help("Enable driver support for the Microchip MCP3008 8-channel, 10-bit ADC.");
                if (Symbols.AdcMcp3008.Value)
                {
                    Symbols.Spi.Value = true;
                }

                if (AdcMcp3008.Value)
                {
                    AdcMcp3008SpiFrequency = this.Config<int>("ADC_MCP3008_SPI_FREQUENCY")
                        .Prompt("Frequency in Hz")
                        .Default(2340000)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3600000"))
                        .Help("The frequency of SPI communications to the MCP3008, which also has an\neffect on sample frequency. 3.6MHz is recommended for VDD >= 4V, 2.34MHz\nfor VDD >= 3.3V and 1.35MHz for VDD = 2.7V.");

                    AdcMcp3008Differential = this.Config<bool>("ADC_MCP3008_DIFFERENTIAL")
                        .Prompt("Differential mode")
                        .Default(false)
                        .Help("If yes, MCP3008 will be used in differential mode, which uses channel pairs\nto measure differential signals. Otherwise, single-ended mode is used which\nmeasures the voltage on each channel individually.");
                }

                AdcAds7046 = this.Config<bool>("ADC_ADS7046")
                    .Prompt("TI ADS7046 support")
                    .Default(false)
                    .Help("Enable driver support for the Texas Instruments ADS7046 12-bit ADC.");
                if (Symbols.AdcAds7046.Value)
                {
                    Symbols.Spi.Value = true;
                }

                if (AdcAds7046.Value)
                {
                    Ads7046Frequency = this.Config<int>("ADS7046_FREQUENCY")
                        .Prompt("TI ADS7046 SPI frequency")
                        .Default(1000000)
                        .Help("ADS7046 SPI frequency. Maximum is 60 MHz.");
                }

                AdcAds1115 = this.Config<bool>("ADC_ADS1115")
                    .Prompt("ADS1115 support")
                    .Default(false)
                    .Help("Enable driver support for the Texas Instruments ADS1115 16-bit ADC.\nCurrently support is experimental, especially the comparator and ALRT/RDY\npin functions.");
                if (Symbols.AdcAds1115.Value)
                {
                    Symbols.I2c.Value = true;
                }

                if (AdcAds1115.Value)
                {
                    AdcAds1115I2cFrequency = this.Config<int>("ADC_ADS1115_I2C_FREQUENCY")
                        .Prompt("ADS1115 I2C frequency")
                        .Default(100000)
                        .Help("ADS1115 I2C frequency.");

                    AdcAds1115Addr = this.Config<Hex>("ADC_ADS1115_ADDR")
                        .Prompt("ADS1115 I2C address")
                        .Default(static () => RuleValue.From("0x48"))
                        .Help("ADS1115 I2C address. Default is 0x48.");

                    AdcAds1115Channel = this.Config<int>("ADC_ADS1115_CHANNEL")
                        .Prompt("ADS1115 channel")
                        .Default(0)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                        .Help("Default ADS1115 channel/mux configuration.\n0-3 are the differential channels.\n4-7 are the single ended channels for A0 to A3\nSee the datasheet or ads1115.h for more info.");

                    AdcAds1115Pga = this.Config<int>("ADC_ADS1115_PGA")
                        .Prompt("ADS1115 PGA")
                        .Default(2)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                        .Help("ADS1115 PGA configuration.\n0 is +/-6.144V, 1 is +/-4.096V, 2 is +/-2.048V, 3 is +/-1.024V,\n4 is +/-0.512V, 5 is +/-0.256V, 6 is +/-0.256V, 7 is +/-0.256V.");

                    AdcAds1115Continous = this.Config<bool>("ADC_ADS1115_CONTINOUS")
                        .Prompt("ADS1115 continuous mode")
                        .Default(false)
                        .Help("ADS1115 continuous mode. The ADS1115 will repeatedly take conversions.\nIf changing channels in this mode, there is a chance of old data being\nread. To avoid this, use one shot mode or use the ALERT/RDY pin.");

                    AdcAds1115Dr = this.Config<int>("ADC_ADS1115_DR")
                        .Prompt("ADS1115 data rate")
                        .Default(4)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                        .Help("ADS1115 data rate.\n0 is 8sps, 1 is 16sps, 2 is 32sps, 3 is 64sps,\n4 is 128sps, 5 is 250sps, 6 is 475sps, 7 is 860sps.");

                    AdcAds1115CompMode = this.Config<bool>("ADC_ADS1115_COMP_MODE")
                        .Prompt("ADS1115 window comparator mode")
                        .Default(false)
                        .Help("ADS1115 window comparator mode.");

                    AdcAds1115CompPol = this.Config<bool>("ADC_ADS1115_COMP_POL")
                        .Prompt("ADS1115 comparator polarity")
                        .Default(false)
                        .Help("ADS1115 comparator polarity. n is active low, y is active high.");

                    AdcAds1115CompLat = this.Config<bool>("ADC_ADS1115_COMP_LAT")
                        .Prompt("ADS1115 comparator latching")
                        .Default(false)
                        .Help("ADS1115 comparator latching. n is non-latching, y is latching.\nNote that this is cleared when reading from the conversion register.");

                    AdcAds1115CompQue = this.Config<int>("ADC_ADS1115_COMP_QUE")
                        .Prompt("ADS1115 comparator queue")
                        .Default(3)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                        .Help("ADS1115 comparator queue. 0 is assert after 1 conversion, 1, is\nassert after 2 conversions, 2 is assert after 4 conversions, 3\nis disable comparator, and set ALERT/RDY to high-impedence.");

                    AdcAds1115HiThresh = this.Config<int>("ADC_ADS1115_HI_THRESH")
                        .Prompt("ADS1115 high threshold")
                        .Default(32767)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("65536"))
                        .Help("ADS1115 high threshold.");

                    AdcAds1115LoThresh = this.Config<int>("ADC_ADS1115_LO_THRESH")
                        .Prompt("ADS1115 low threshold")
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("65536"))
                        .Default(32768)
                        .Help("ADS1115 low threshold.");
                }
            }

            Comp = this.Config<bool>("COMP")
                .Prompt("Analog Comparator")
                .Default(false)
                .Help("Select to enable support for Analog Comparators (COMPs).");

            Dac = this.Config<bool>("DAC")
                .Prompt("Digital-to-Analog Conversion")
                .Default(false)
                .Help("Select to enable support for Digital-to-Analog Converters (DACs).");

            if (Dac.Value)
            {
                DacFifosize = this.Config<int>("DAC_FIFOSIZE")
                    .Prompt("DAC buffer size")
                    .Default(8)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("255"))
                    .Help("This variable defines the size of the DAC ring buffer that is used\nto queue sent DAC data until they can be retrieved by the\ncontroller. This size is limited to 255 to fit uint8_t type used\nin DAC driver.");

                if (Symbols.AllowBsdComponents.Value)
                {
                    DacAd5410 = this.Config<bool>("DAC_AD5410")
                        .Prompt("AD5410 support")
                        .Default(false);
                    if (Symbols.DacAd5410.Value)
                    {
                        Symbols.Spi.Value = true;
                    }
                }

                Dac7571 = this.Config<bool>("DAC7571")
                    .Prompt("DAC7571 support")
                    .Default(false)
                    .Help("Enable driver support for the Texas Instruments DAC7571 dac.");
                if (Symbols.Dac7571.Value)
                {
                    Symbols.I2c.Value = true;
                }

                if (Dac7571.Value)
                {
                    Dac7571I2cFrequency = this.Config<int>("DAC7571_I2C_FREQUENCY")
                        .Prompt("DAC7571 I2C frequency")
                        .Default(400000);
                }

                Dac7554 = this.Config<bool>("DAC7554")
                    .Prompt("DAC7554 support")
                    .Default(false)
                    .Help("Enable driver support for the Texas Instruments DAC7554 dac.");
                if (Symbols.Dac7554.Value)
                {
                    Symbols.Spi.Value = true;
                }

                Mcp47x6 = this.Config<bool>("MCP47X6")
                    .Prompt("MCP4706/4716/4726 support")
                    .Default(false)
                    .Help("Enable driver support for the Microchip MCP4706/4716/4726 DAC.");
                if (Symbols.Mcp47x6.Value)
                {
                    Symbols.I2c.Value = true;
                }

                if (Mcp47x6.Value)
                {
                    SelectedMcp47x6Variant = this.Choice<Mcp47x6Variant>(choice =>
                    {
                        choice.Prompt("MCP47X6 variant");
                        choice.Default(Mcp47x6Variant.Mcp4706);

                        choice.Option(Mcp47x6Variant.Mcp4706, "MCP4706", "MCP4706 (8-bit) DAC");

                        choice.Option(Mcp47x6Variant.Mcp4716, "MCP4716", "MCP4716 (10-bit) DAC");

                        choice.Option(Mcp47x6Variant.Mcp4726, "MCP4726", "MCP4726 (12-bit) DAC");
                    });
                }

                if (Mcp47x6.Value)
                {
                    Mcp47x6I2cFrequency = this.Config<int>("MCP47X6_I2C_FREQUENCY")
                        .Prompt("MCP47X6 I2C frequency")
                        .Default(400000);
                }

                Mcp48xx = this.Config<bool>("MCP48XX")
                    .Prompt("MCP4802/4812/4822 support")
                    .Default(false)
                    .Help("Enable driver support for the Microchip MCP4802/4812/4822 dac.");
                if (Symbols.Mcp48xx.Value)
                {
                    Symbols.Spi.Value = true;
                }

                if (Mcp48xx.Value)
                {
                    SelectedMcp48xxVariant = this.Choice<Mcp48xxVariant>(choice =>
                    {
                        choice.Prompt("MCP48XX variant");
                        choice.Default(Mcp48xxVariant.Mcp4802);

                        choice.Option(Mcp48xxVariant.Mcp4802, "MCP4802", "MCP4802 (8-bit) dac");

                        choice.Option(Mcp48xxVariant.Mcp4812, "MCP4812", "MCP4812 (10-bit) dac");

                        choice.Option(Mcp48xxVariant.Mcp4822, "MCP4822", "MCP4822 (12-bit) dac");
                    });
                }

                if (Mcp48xx.Value)
                {
                    Mcp48xxSpiFrequency = this.Config<int>("MCP48XX_SPI_FREQUENCY")
                        .Prompt("MCP48XX SPI frequency")
                        .Default(4000000);
                }
            }

            Opamp = this.Config<bool>("OPAMP")
                .Prompt("Operational Amplifier")
                .Default(false)
                .Help("Select to enable support for Operational Amplifiers (OPAMPs).");

            Lmp92001 = this.Config<bool>("LMP92001")
                .Prompt("LMP92001 support")
                .Default(false)
                .Help("Enable driver support for the Texas Instruments LMP92001.");
            if (Symbols.Lmp92001.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (Lmp92001.Value)
            {
                Lmp92001I2cFrequency = this.Config<int>("LMP92001_I2C_FREQUENCY")
                    .Prompt("LMP92001 I2C frequency")
                    .Default(400000);
            }
        }
    }
}
