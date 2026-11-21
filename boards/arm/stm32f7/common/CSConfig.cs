using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f7.Common;

internal sealed class CommonMenu : Menu
{
    public enum SpiBus1ClockMode { Mode0, Mode1, Mode2, Mode3 }
    public enum SpiBus2ClockMode { Mode0, Mode1, Mode2, Mode3 }
    public enum SpiBus3ClockMode { Mode0, Mode1, Mode2, Mode3 }
    public Config<bool> Stm32Romfs { get; private set; } = null!;
    public Config<int> Stm32RomfsDevMinor { get; private set; } = null!;
    public Config<string> Stm32RomfsMountpoint { get; private set; } = null!;
    public Config<string> Stm32RomfsImagefile { get; private set; } = null!;
    public Config<bool> Stm32SpiTest { get; private set; } = null!;
    public Config<string> Stm32SpiTestMessage { get; private set; } = null!;
    public Config<bool> Stm32Spi1Test { get; private set; } = null!;
    public Config<int> Stm32Spi1TestFreq { get; private set; } = null!;
    public Config<int> Stm32Spi1TestBits { get; private set; } = null!;
    public Choice<SpiBus1ClockMode> SelectedSpiBus1ClockMode { get; private set; } = null!;
    public Config<bool> Stm32Spi2Test { get; private set; } = null!;
    public Config<int> Stm32Spi2TestFreq { get; private set; } = null!;
    public Config<int> Stm32Spi2TestBits { get; private set; } = null!;
    public Choice<SpiBus2ClockMode> SelectedSpiBus2ClockMode { get; private set; } = null!;
    public Config<bool> Stm32Spi3Test { get; private set; } = null!;
    public Config<int> Stm32Spi3TestFreq { get; private set; } = null!;
    public Config<int> Stm32Spi3TestBits { get; private set; } = null!;
    public Choice<SpiBus3ClockMode> SelectedSpiBus3ClockMode { get; private set; } = null!;

    internal CommonMenu()
    {
        if (Symbols.FsRomfs.Value)
        {
            Stm32Romfs = this.Config<bool>("STM32_ROMFS")
                .Prompt("Automount baked-in ROMFS image")
                .Default(false)
                .Help("Select STM32_ROMFS_IMAGEFILE, STM32_ROMFS_DEV_MINOR, STM32_ROMFS_MOUNTPOINT");
        }

        if (Stm32Romfs.Value)
        {
            Stm32RomfsDevMinor = this.Config<int>("STM32_ROMFS_DEV_MINOR")
                .Prompt("Minor for the block device backing the data")
                .Default(64);
        }

        if (Stm32Romfs.Value)
        {
            Stm32RomfsMountpoint = this.Config<string>("STM32_ROMFS_MOUNTPOINT")
                .Prompt("Mountpoint of the custom romfs image")
                .Default("/rom");
        }

        if (Stm32Romfs.Value)
        {
            Stm32RomfsImagefile = this.Config<string>("STM32_ROMFS_IMAGEFILE")
                .Prompt("ROMFS image file to include into build")
                .Default("../../../rom.img");
        }

        Stm32SpiTest = this.Config<bool>("STM32_SPI_TEST")
            .Prompt("Enable SPI test")
            .Default(false)
            .Help("Enable Spi test - initialize and configure SPI to send\nSTM32_SPI_TEST_MESSAGE text. The text is sent on the\nselected SPI Buses with the configured parameters.\nNote the CS lines will not be asserted.");

        if (Stm32SpiTest.Value)
        {
            if (Stm32SpiTest.Value)
            {
                Stm32SpiTestMessage = this.Config<string>("STM32_SPI_TEST_MESSAGE")
                    .Prompt("Text to Send on SPI Bus(es)")
                    .Default("Hello World")
                    .Help("Text to sent on SPI bus(es)");
            }

            if (Stm32SpiTest.Value)
            {
                Stm32Spi1Test = this.Config<bool>("STM32_SPI1_TEST")
                    .Prompt("Test SPI bus 1")
                    .Default(false)
                    .Help("Enable Spi test - on SPI BUS 1");
            }

            if (Stm32Spi1Test.Value)
            {
                if (Stm32Spi1Test.Value)
                {
                    Stm32Spi1TestFreq = this.Config<int>("STM32_SPI1_TEST_FREQ")
                        .Prompt("SPI 1 Clock Freq in Hz")
                        .Default(1000000)
                        .Help("Sets SPI 1 Clock Freq");
                }

                if (Stm32Spi1Test.Value)
                {
                    Stm32Spi1TestBits = this.Config<int>("STM32_SPI1_TEST_BITS")
                        .Prompt("SPI 1 number of bits")
                        .Default(8)
                        .Help("Sets SPI 1 bit length");
                }

                SelectedSpiBus1ClockMode = this.Choice<SpiBus1ClockMode>(choice =>
                {
                    choice.Prompt("SPI BUS 1 Clock Mode");
                    choice.Default(SpiBus1ClockMode.Mode3);
                    choice.Help("Sets SPI 1 clock mode");

                    choice.Option(SpiBus1ClockMode.Mode0, "STM32_SPI1_TEST_MODE0", "CPOL=0 CPHA=0");

                    choice.Option(SpiBus1ClockMode.Mode1, "STM32_SPI1_TEST_MODE1", "CPOL=0 CPHA=1");

                    choice.Option(SpiBus1ClockMode.Mode2, "STM32_SPI1_TEST_MODE2", "CPOL=1 CPHA=0");

                    choice.Option(SpiBus1ClockMode.Mode3, "STM32_SPI1_TEST_MODE3", "CPOL=1 CPHA=1");
                });
            }

            if (Stm32SpiTest.Value)
            {
                Stm32Spi2Test = this.Config<bool>("STM32_SPI2_TEST")
                    .Prompt("Test SPI bus 2")
                    .Default(false)
                    .Help("Enable Spi test - on SPI BUS 2");
            }

            if (Stm32Spi2Test.Value)
            {
                if (Stm32Spi2Test.Value)
                {
                    Stm32Spi2TestFreq = this.Config<int>("STM32_SPI2_TEST_FREQ")
                        .Prompt("SPI 2 Clock Freq in Hz")
                        .Default(12000000)
                        .Help("Sets SPI 2 Clock Freq");
                }

                if (Stm32Spi2Test.Value)
                {
                    Stm32Spi2TestBits = this.Config<int>("STM32_SPI2_TEST_BITS")
                        .Prompt("SPI 2 number of bits")
                        .Default(8)
                        .Help("Sets SPI 2 bit length");
                }

                SelectedSpiBus2ClockMode = this.Choice<SpiBus2ClockMode>(choice =>
                {
                    choice.Prompt("SPI BUS 2 Clock Mode");
                    choice.Default(SpiBus2ClockMode.Mode3);
                    choice.Help("Sets SPI 2 clock mode");

                    choice.Option(SpiBus2ClockMode.Mode0, "STM32_SPI2_TEST_MODE0", "CPOL=0 CPHA=0");

                    choice.Option(SpiBus2ClockMode.Mode1, "STM32_SPI2_TEST_MODE1", "CPOL=0 CPHA=1");

                    choice.Option(SpiBus2ClockMode.Mode2, "STM32_SPI2_TEST_MODE2", "CPOL=1 CPHA=0");

                    choice.Option(SpiBus2ClockMode.Mode3, "STM32_SPI2_TEST_MODE3", "CPOL=1 CPHA=1");
                });
            }

            if (Stm32SpiTest.Value)
            {
                Stm32Spi3Test = this.Config<bool>("STM32_SPI3_TEST")
                    .Prompt("Test SPI bus 3")
                    .Default(false)
                    .Help("Enable Spi test - on SPI BUS 3");
            }

            if (Stm32Spi3Test.Value)
            {
                if (Stm32Spi3Test.Value)
                {
                    Stm32Spi3TestFreq = this.Config<int>("STM32_SPI3_TEST_FREQ")
                        .Prompt("SPI 3 Clock Freq in Hz")
                        .Default(40000000)
                        .Help("Sets SPI 3 Clock Freq");
                }

                if (Stm32Spi3Test.Value)
                {
                    Stm32Spi3TestBits = this.Config<int>("STM32_SPI3_TEST_BITS")
                        .Prompt("SPI 3 number of bits")
                        .Default(8)
                        .Help("Sets SPI 3 bit length");
                }

                SelectedSpiBus3ClockMode = this.Choice<SpiBus3ClockMode>(choice =>
                {
                    choice.Prompt("SPI BUS 3 Clock Mode");
                    choice.Default(SpiBus3ClockMode.Mode3);
                    choice.Help("Sets SPI 3 clock mode");

                    choice.Option(SpiBus3ClockMode.Mode0, "STM32_SPI3_TEST_MODE0", "CPOL=0 CPHA=0");

                    choice.Option(SpiBus3ClockMode.Mode1, "STM32_SPI3_TEST_MODE1", "CPOL=0 CPHA=1");

                    choice.Option(SpiBus3ClockMode.Mode2, "STM32_SPI3_TEST_MODE2", "CPOL=1 CPHA=0");

                    choice.Option(SpiBus3ClockMode.Mode3, "STM32_SPI3_TEST_MODE3", "CPOL=1 CPHA=1");
                });
            }
        }
    }
}
