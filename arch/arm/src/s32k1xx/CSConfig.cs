using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.S32k1xx;

internal sealed class S32k1xxMenu : Menu
{
    public enum S32k1xxChipSelection { S32k116, S32k118, S32k142, S32k144, S32k146, S32k148 }
    public Choice<S32k1xxChipSelection> SelectedS32k1xxChipSelection { get; private set; } = null!;
    public Config<bool> ArchChipS32k11x { get; private set; } = null!;
    public Config<bool> ArchChipS32k14x { get; private set; } = null!;
    public Config<bool> S32k1xxHaveEnet { get; private set; } = null!;
    public Config<bool> S32k1xxHaveEwm { get; private set; } = null!;
    public Config<bool> S32k1xxHaveFircCmu { get; private set; } = null!;
    public Config<bool> S32k1xxHaveFtm2 { get; private set; } = null!;
    public Config<bool> S32k1xxHaveFtm3 { get; private set; } = null!;
    public Config<bool> S32k1xxHaveFtm4 { get; private set; } = null!;
    public Config<bool> S32k1xxHaveFtm5 { get; private set; } = null!;
    public Config<bool> S32k1xxHaveFtm6 { get; private set; } = null!;
    public Config<bool> S32k1xxHaveFtm7 { get; private set; } = null!;
    public Config<bool> S32k1xxHaveHsrun { get; private set; } = null!;
    public Config<bool> S32k1xxHaveLmem { get; private set; } = null!;
    public Config<bool> S32k1xxHaveLpi2c1 { get; private set; } = null!;
    public Config<bool> S32k1xxHaveLpspi1 { get; private set; } = null!;
    public Config<bool> S32k1xxHaveLpspi2 { get; private set; } = null!;
    public Config<bool> S32k1xxHaveFlexcan1 { get; private set; } = null!;
    public Config<bool> S32k1xxHaveFlexcan2 { get; private set; } = null!;
    public Config<bool> S32k1xxHaveQspi { get; private set; } = null!;
    public Config<bool> S32k1xxHaveSai { get; private set; } = null!;
    public Config<bool> S32k1xxHaveSpll { get; private set; } = null!;
    public Config<bool> S32k1xxFtm { get; private set; } = null!;
    public Config<bool> S32k1xxLpuart { get; private set; } = null!;
    public Config<bool> S32k1xxLpi2c { get; private set; } = null!;
    public Config<bool> S32k1xxLpspi { get; private set; } = null!;
    public Config<bool> S32k1xxFlexcan { get; private set; } = null!;
    public S32k1xxPeripheralSelectionMenu PeripheralSelection { get; private set; } = null!;
    public S32k1xxS32K1xxResetControlModuleRcmMenu S32K1xxResetControlModuleRcm { get; private set; } = null!;
    public S32k1xxFtmPwmConfigurationMenu FtmPwmConfiguration { get; private set; } = null!;
    public Config<bool> S32k1xxWdtDisable { get; private set; } = null!;
    public S32k1xxS32K1xxGpioInterruptConfigurationMenu S32K1xxGpioInterruptConfiguration { get; private set; } = null!;
    public S32k1xxS32K1xxFlashConfigurationMenu S32K1xxFlashConfiguration { get; private set; } = null!;
    public S32k1xxEDMAConfigurationMenu EDMAConfiguration { get; private set; } = null!;
    public S32k1xxLpspiConfigurationMenu LpspiConfiguration { get; private set; } = null!;
    public S32k1xxLpi2cConfigurationMenu Lpi2cConfiguration { get; private set; } = null!;
    public S32k1xxLpuartConfigurationMenu LpuartConfiguration { get; private set; } = null!;
    public S32k1xxEthernetConfigurationMenu EthernetConfiguration { get; private set; } = null!;
    public S32k1xxFlexcan0ConfigurationMenu Flexcan0Configuration { get; private set; } = null!;
    public S32k1xxFlexcan1ConfigurationMenu Flexcan1Configuration { get; private set; } = null!;
    public S32k1xxFlexcan2ConfigurationMenu Flexcan2Configuration { get; private set; } = null!;
    public S32k1xxProgmemConfigurationMenu ProgmemConfiguration { get; private set; } = null!;

    internal S32k1xxMenu()
    {
        if (Symbols.ArchChipS32k1xx.Value)
        {
            SelectedS32k1xxChipSelection = this.Choice<S32k1xxChipSelection>(choice =>
            {
                choice.Prompt("S32K1XX Chip Selection");
                choice.Default(S32k1xxChipSelection.S32k146);

                choice.Option(S32k1xxChipSelection.S32k116, "ARCH_CHIP_S32K116", "S32K116")
                    .Help("Cortex-M0+, 128Kb FLASH, 17Kb RAM incl. 2Kb FlexRAM");
                if (choice.Is(S32k1xxChipSelection.S32k116))
                {
                    Symbols.ArchChipS32k11x.Value = true;
                }

                choice.Option(S32k1xxChipSelection.S32k118, "ARCH_CHIP_S32K118", "S32K118")
                    .Help("Cortex-M0+, 256Kb FLASH, 25Kb RAM incl. 2Kb FlexRAM");
                if (choice.Is(S32k1xxChipSelection.S32k118))
                {
                    Symbols.ArchChipS32k11x.Value = true;
                    Symbols.S32k1xxHaveLpspi1.Value = true;
                }

                choice.Option(S32k1xxChipSelection.S32k142, "ARCH_CHIP_S32K142", "S32K142")
                    .Help("Cortex-M4F, 256Kb FLASH, 32Kb RAM incl. 4Kb FlexRAM");
                if (choice.Is(S32k1xxChipSelection.S32k142))
                {
                    Symbols.ArchChipS32k14x.Value = true;
                    Symbols.S32k1xxHaveFlexcan1.Value = true;
                }

                choice.Option(S32k1xxChipSelection.S32k144, "ARCH_CHIP_S32K144", "S32K144")
                    .Help("Cortex-M4F, 512Kb FLASH, 64Kb RAM incl. 4Kb FlexRAM");
                if (choice.Is(S32k1xxChipSelection.S32k144))
                {
                    Symbols.ArchChipS32k14x.Value = true;
                    Symbols.S32k1xxHaveLpspi2.Value = true;
                    Symbols.S32k1xxHaveFlexcan1.Value = true;
                    Symbols.S32k1xxHaveFlexcan2.Value = true;
                }

                choice.Option(S32k1xxChipSelection.S32k146, "ARCH_CHIP_S32K146", "S32K146")
                    .Help("Cortex-M4F, 1Mb FLASH, 128Kb RAM incl. 4Kb FlexRAM");
                if (choice.Is(S32k1xxChipSelection.S32k146))
                {
                    Symbols.ArchChipS32k14x.Value = true;
                    Symbols.S32k1xxHaveFtm4.Value = true;
                    Symbols.S32k1xxHaveFtm5.Value = true;
                    Symbols.S32k1xxHaveLpspi2.Value = true;
                    Symbols.S32k1xxHaveFlexcan1.Value = true;
                    Symbols.S32k1xxHaveFlexcan2.Value = true;
                }

                choice.Option(S32k1xxChipSelection.S32k148, "ARCH_CHIP_S32K148", "S32K148")
                    .Help("Cortex-M4F, 2Mb FLASH, 256Kb RAM incl. 4Kb FlexRAM");
                if (choice.Is(S32k1xxChipSelection.S32k148))
                {
                    Symbols.ArchChipS32k14x.Value = true;
                    Symbols.S32k1xxHaveEnet.Value = true;
                    Symbols.S32k1xxHaveFtm4.Value = true;
                    Symbols.S32k1xxHaveFtm5.Value = true;
                    Symbols.S32k1xxHaveFtm6.Value = true;
                    Symbols.S32k1xxHaveFtm7.Value = true;
                    Symbols.S32k1xxHaveLpi2c1.Value = true;
                    Symbols.S32k1xxHaveLpspi2.Value = true;
                    Symbols.S32k1xxHaveSai.Value = true;
                    Symbols.S32k1xxHaveFlexcan1.Value = true;
                    Symbols.S32k1xxHaveFlexcan2.Value = true;
                }
            });

            ArchChipS32k11x = this.Config<bool>("ARCH_CHIP_S32K11X");
            if (Symbols.ArchChipS32k11x.Value)
            {
                Symbols.ArchCortexm0.Value = true;
                Symbols.S32k1xxHaveFircCmu.Value = true;
            }

            ArchChipS32k14x = this.Config<bool>("ARCH_CHIP_S32K14X");
            if (Symbols.ArchChipS32k14x.Value)
            {
                Symbols.ArchCortexm4.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveFetchadd.Value = true;
                Symbols.S32k1xxHaveEwm.Value = true;
                Symbols.S32k1xxHaveFtm2.Value = true;
                Symbols.S32k1xxHaveFtm3.Value = true;
                Symbols.S32k1xxHaveSpll.Value = true;
                Symbols.S32k1xxHaveHsrun.Value = true;
                Symbols.S32k1xxHaveLmem.Value = true;
                Symbols.S32k1xxHaveLpspi1.Value = true;
            }

            S32k1xxHaveEnet = this.Config<bool>("S32K1XX_HAVE_ENET")
                .Default(false);
            if (Symbols.S32k1xxHaveEnet.Value)
            {
                Symbols.ArchHavePhy.Value = true;
                Symbols.ArchPhyInterrupt.Value = true;
                Symbols.ArchHaveNetdevStatistics.Value = true;
            }

            S32k1xxHaveEwm = this.Config<bool>("S32K1XX_HAVE_EWM")
                .Default(false);

            S32k1xxHaveFircCmu = this.Config<bool>("S32K1XX_HAVE_FIRC_CMU")
                .Default(false);

            S32k1xxHaveFtm2 = this.Config<bool>("S32K1XX_HAVE_FTM2")
                .Default(false);

            S32k1xxHaveFtm3 = this.Config<bool>("S32K1XX_HAVE_FTM3")
                .Default(false);

            S32k1xxHaveFtm4 = this.Config<bool>("S32K1XX_HAVE_FTM4")
                .Default(false);

            S32k1xxHaveFtm5 = this.Config<bool>("S32K1XX_HAVE_FTM5")
                .Default(false);

            S32k1xxHaveFtm6 = this.Config<bool>("S32K1XX_HAVE_FTM6")
                .Default(false);

            S32k1xxHaveFtm7 = this.Config<bool>("S32K1XX_HAVE_FTM7")
                .Default(false);

            S32k1xxHaveHsrun = this.Config<bool>("S32K1XX_HAVE_HSRUN")
                .Default(false);

            S32k1xxHaveLmem = this.Config<bool>("S32K1XX_HAVE_LMEM")
                .Default(false);

            S32k1xxHaveLpi2c1 = this.Config<bool>("S32K1XX_HAVE_LPI2C1")
                .Default(false);

            S32k1xxHaveLpspi1 = this.Config<bool>("S32K1XX_HAVE_LPSPI1")
                .Default(false);

            S32k1xxHaveLpspi2 = this.Config<bool>("S32K1XX_HAVE_LPSPI2")
                .Default(false);

            S32k1xxHaveFlexcan1 = this.Config<bool>("S32K1XX_HAVE_FLEXCAN1")
                .Default(false);

            S32k1xxHaveFlexcan2 = this.Config<bool>("S32K1XX_HAVE_FLEXCAN2")
                .Default(false);

            S32k1xxHaveQspi = this.Config<bool>("S32K1XX_HAVE_QSPI")
                .Default(false);

            S32k1xxHaveSai = this.Config<bool>("S32K1XX_HAVE_SAI")
                .Default(false);

            S32k1xxHaveSpll = this.Config<bool>("S32K1XX_HAVE_SPLL")
                .Default(false);

            S32k1xxFtm = this.Config<bool>("S32K1XX_FTM")
                .Default(false);

            S32k1xxLpuart = this.Config<bool>("S32K1XX_LPUART")
                .Default(false);

            S32k1xxLpi2c = this.Config<bool>("S32K1XX_LPI2C")
                .Default(false);

            S32k1xxLpspi = this.Config<bool>("S32K1XX_LPSPI")
                .Default(false);

            S32k1xxFlexcan = this.Config<bool>("S32K1XX_FLEXCAN")
                .Default(false);
            if (Symbols.S32k1xxFlexcan.Value)
            {
                Symbols.NetCanHaveCanfd.Value = true;
            }

            PeripheralSelection = this.Add(new S32k1xxPeripheralSelectionMenu());

            S32K1xxResetControlModuleRcm = this.Add(new S32k1xxS32K1xxResetControlModuleRcmMenu());

            if (S32k1xxFtm.Value)
            {
                FtmPwmConfiguration = this.Add(new S32k1xxFtmPwmConfigurationMenu());
            }

            S32k1xxWdtDisable = this.Config<bool>("S32K1XX_WDT_DISABLE")
                .Prompt("Disable watchdog on reset")
                .Default(true);

            S32K1xxGpioInterruptConfiguration = this.Add(new S32k1xxS32K1xxGpioInterruptConfigurationMenu());

            S32K1xxFlashConfiguration = this.Add(new S32k1xxS32K1xxFlashConfigurationMenu());

            if (Symbols.S32k1xxEdma.Value)
            {
                EDMAConfiguration = this.Add(new S32k1xxEDMAConfigurationMenu());
            }

            if (S32k1xxLpspi.Value)
            {
                LpspiConfiguration = this.Add(new S32k1xxLpspiConfigurationMenu());
            }

            if (S32k1xxLpi2c.Value)
            {
                Lpi2cConfiguration = this.Add(new S32k1xxLpi2cConfigurationMenu());
            }

            LpuartConfiguration = this.Add(new S32k1xxLpuartConfigurationMenu());

            if (Symbols.S32k1xxEnet.Value)
            {
                EthernetConfiguration = this.Add(new S32k1xxEthernetConfigurationMenu());
            }

            if (Symbols.S32k1xxFlexcan0.Value)
            {
                Flexcan0Configuration = this.Add(new S32k1xxFlexcan0ConfigurationMenu());
            }

            if (Symbols.S32k1xxFlexcan1.Value)
            {
                Flexcan1Configuration = this.Add(new S32k1xxFlexcan1ConfigurationMenu());
            }

            if (Symbols.S32k1xxFlexcan2.Value)
            {
                Flexcan2Configuration = this.Add(new S32k1xxFlexcan2ConfigurationMenu());
            }

            if (Symbols.S32k1xxProgmem.Value)
            {
                ProgmemConfiguration = this.Add(new S32k1xxProgmemConfigurationMenu());
            }
        }
    }
}

internal sealed class S32k1xxPeripheralSelectionMenu : Menu
{
    public Config<bool> S32k1xxEdma { get; private set; } = null!;
    public Config<bool> S32k1xxEnet { get; private set; } = null!;
    public Config<bool> S32k1xxFlexcan0 { get; private set; } = null!;
    public Config<bool> S32k1xxFlexcan1 { get; private set; } = null!;
    public Config<bool> S32k1xxFlexcan2 { get; private set; } = null!;
    public Config<bool> S32k1xxFlexioI2c { get; private set; } = null!;
    public Config<bool> S32k1xxFtm0 { get; private set; } = null!;
    public Config<bool> S32k1xxFtm1 { get; private set; } = null!;
    public Config<bool> S32k1xxFtm2 { get; private set; } = null!;
    public Config<bool> S32k1xxFtm3 { get; private set; } = null!;
    public Config<bool> S32k1xxFtm4 { get; private set; } = null!;
    public Config<bool> S32k1xxFtm5 { get; private set; } = null!;
    public Config<bool> S32k1xxFtm6 { get; private set; } = null!;
    public Config<bool> S32k1xxFtm7 { get; private set; } = null!;
    public Config<bool> S32k1xxLpi2c0 { get; private set; } = null!;
    public Config<bool> S32k1xxLpi2c1 { get; private set; } = null!;
    public Config<bool> S32k1xxLpspi0 { get; private set; } = null!;
    public Config<bool> S32k1xxLpspi1 { get; private set; } = null!;
    public Config<bool> S32k1xxLpspi2 { get; private set; } = null!;
    public Config<bool> S32k1xxLpuart0 { get; private set; } = null!;
    public Config<bool> S32k1xxLpuart1 { get; private set; } = null!;
    public Config<bool> S32k1xxLpuart2 { get; private set; } = null!;
    public Config<bool> S32k1xxRtc { get; private set; } = null!;
    public Config<bool> S32k1xxProgmem { get; private set; } = null!;
    public Config<bool> S32k1xxEeeprom { get; private set; } = null!;

    internal S32k1xxPeripheralSelectionMenu() : base("S32K1XX Peripheral Selection")
    {
        S32k1xxEdma = this.Config<bool>("S32K1XX_EDMA")
            .Prompt("eDMA")
            .Default(false);
        if (Symbols.S32k1xxEdma.Value)
        {
            Symbols.ArchDma.Value = true;
        }

        if (Symbols.S32k1xxHaveEnet.Value)
        {
            S32k1xxEnet = this.Config<bool>("S32K1XX_ENET")
                .Prompt("Ethernet")
                .Default(false);
        }

        S32k1xxFlexcan0 = this.Config<bool>("S32K1XX_FLEXCAN0")
            .Prompt("FLEXCAN0")
            .Default(false);
        if (Symbols.S32k1xxFlexcan0.Value)
        {
            Symbols.S32k1xxFlexcan.Value = true;
            Symbols.NetCanHaveTxDeadline.Value = true;
        }

        if (Symbols.S32k1xxHaveFlexcan1.Value)
        {
            S32k1xxFlexcan1 = this.Config<bool>("S32K1XX_FLEXCAN1")
                .Prompt("FLEXCAN1")
                .Default(false);
            if (Symbols.S32k1xxFlexcan1.Value)
            {
                Symbols.S32k1xxFlexcan.Value = true;
                Symbols.NetCanHaveTxDeadline.Value = true;
            }
        }

        if (Symbols.S32k1xxHaveFlexcan2.Value)
        {
            S32k1xxFlexcan2 = this.Config<bool>("S32K1XX_FLEXCAN2")
                .Prompt("FLEXCAN2")
                .Default(false);
            if (Symbols.S32k1xxFlexcan2.Value)
            {
                Symbols.S32k1xxFlexcan.Value = true;
                Symbols.NetCanHaveTxDeadline.Value = true;
            }
        }

        S32k1xxFlexioI2c = this.Config<bool>("S32K1XX_FLEXIO_I2C")
            .Prompt("FlexIO I2C (emulated I2C)")
            .Default(false);

        S32k1xxFtm0 = this.Config<bool>("S32K1XX_FTM0")
            .Prompt("FTM0")
            .Default(false);
        if (Symbols.S32k1xxFtm0.Value)
        {
            Symbols.S32k1xxFtm.Value = true;
        }

        S32k1xxFtm1 = this.Config<bool>("S32K1XX_FTM1")
            .Prompt("FTM1")
            .Default(false);
        if (Symbols.S32k1xxFtm1.Value)
        {
            Symbols.S32k1xxFtm.Value = true;
        }

        if (Symbols.S32k1xxHaveFtm2.Value)
        {
            S32k1xxFtm2 = this.Config<bool>("S32K1XX_FTM2")
                .Prompt("FTM2")
                .Default(false);
            if (Symbols.S32k1xxFtm2.Value)
            {
                Symbols.S32k1xxFtm.Value = true;
            }
        }

        if (Symbols.S32k1xxHaveFtm3.Value)
        {
            S32k1xxFtm3 = this.Config<bool>("S32K1XX_FTM3")
                .Prompt("FTM3")
                .Default(false);
            if (Symbols.S32k1xxFtm3.Value)
            {
                Symbols.S32k1xxFtm.Value = true;
            }
        }

        if (Symbols.S32k1xxHaveFtm4.Value)
        {
            S32k1xxFtm4 = this.Config<bool>("S32K1XX_FTM4")
                .Prompt("FTM4")
                .Default(false);
            if (Symbols.S32k1xxFtm4.Value)
            {
                Symbols.S32k1xxFtm.Value = true;
            }
        }

        if (Symbols.S32k1xxHaveFtm5.Value)
        {
            S32k1xxFtm5 = this.Config<bool>("S32K1XX_FTM5")
                .Prompt("FTM5")
                .Default(false);
            if (Symbols.S32k1xxFtm5.Value)
            {
                Symbols.S32k1xxFtm.Value = true;
            }
        }

        if (Symbols.S32k1xxHaveFtm6.Value)
        {
            S32k1xxFtm6 = this.Config<bool>("S32K1XX_FTM6")
                .Prompt("FTM6")
                .Default(false);
            if (Symbols.S32k1xxFtm6.Value)
            {
                Symbols.S32k1xxFtm.Value = true;
            }
        }

        if (Symbols.S32k1xxHaveFtm7.Value)
        {
            S32k1xxFtm7 = this.Config<bool>("S32K1XX_FTM7")
                .Prompt("FTM7")
                .Default(false);
            if (Symbols.S32k1xxFtm7.Value)
            {
                Symbols.S32k1xxFtm.Value = true;
            }
        }

        S32k1xxLpi2c0 = this.Config<bool>("S32K1XX_LPI2C0")
            .Prompt("LPI2C0")
            .Default(false);
        if (Symbols.S32k1xxLpi2c0.Value)
        {
            Symbols.S32k1xxLpi2c.Value = true;
        }

        if (Symbols.S32k1xxHaveLpi2c1.Value)
        {
            S32k1xxLpi2c1 = this.Config<bool>("S32K1XX_LPI2C1")
                .Prompt("LPI2C1")
                .Default(false);
            if (Symbols.S32k1xxLpi2c1.Value)
            {
                Symbols.S32k1xxLpi2c.Value = true;
            }
        }

        S32k1xxLpspi0 = this.Config<bool>("S32K1XX_LPSPI0")
            .Prompt("LPSPI0")
            .Default(false);
        if (Symbols.S32k1xxLpspi0.Value)
        {
            Symbols.S32k1xxLpspi.Value = true;
            Symbols.Spi.Value = true;
        }

        if (Symbols.S32k1xxHaveLpspi1.Value)
        {
            S32k1xxLpspi1 = this.Config<bool>("S32K1XX_LPSPI1")
                .Prompt("LPSPI1")
                .Default(false);
            if (Symbols.S32k1xxLpspi1.Value)
            {
                Symbols.S32k1xxLpspi.Value = true;
                Symbols.Spi.Value = true;
            }
        }

        if (Symbols.S32k1xxHaveLpspi2.Value)
        {
            S32k1xxLpspi2 = this.Config<bool>("S32K1XX_LPSPI2")
                .Prompt("LPSPI2")
                .Default(false);
            if (Symbols.S32k1xxLpspi2.Value)
            {
                Symbols.S32k1xxLpspi.Value = true;
                Symbols.Spi.Value = true;
            }
        }

        S32k1xxLpuart0 = this.Config<bool>("S32K1XX_LPUART0")
            .Prompt("LPUART0")
            .Default(false);
        if (Symbols.S32k1xxLpuart0.Value)
        {
            Symbols.S32k1xxLpuart.Value = true;
            Symbols.Lpuart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        S32k1xxLpuart1 = this.Config<bool>("S32K1XX_LPUART1")
            .Prompt("LPUART1")
            .Default(false);
        if (Symbols.S32k1xxLpuart1.Value)
        {
            Symbols.S32k1xxLpuart.Value = true;
            Symbols.Lpuart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        S32k1xxLpuart2 = this.Config<bool>("S32K1XX_LPUART2")
            .Prompt("LPUART2")
            .Default(false);
        if (Symbols.S32k1xxLpuart2.Value)
        {
            Symbols.S32k1xxLpuart.Value = true;
            Symbols.Lpuart2Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        S32k1xxRtc = this.Config<bool>("S32K1XX_RTC")
            .Prompt("RTC")
            .Default(false);

        if (Symbols.ArchChipS32k11x.Value || Symbols.ArchChipS32k14x.Value && !Symbols.ArchChipS32k148.Value)
        {
            S32k1xxProgmem = this.Config<bool>("S32K1XX_PROGMEM")
                .Prompt("PROGMEM")
                .Default(false)
                .Help("Use the FlexNVM 32/64 KB of d-flash memory as a\nMemory-Technology-Device (MTD).");
            if (Symbols.S32k1xxProgmem.Value)
            {
                Symbols.ArchHaveProgmem.Value = true;
            }
        }

        S32k1xxEeeprom = this.Config<bool>("S32K1XX_EEEPROM")
            .Prompt("Emulated EEPROM")
            .Default(false)
            .Help("Enables Emulated EEPROM function which uses the FlexRAM and FlexNVM\nmemory to emulate non-volatile memory. The EEEPROM will be registered\nas a ramdisk block device");
    }
}

internal sealed class S32k1xxS32K1xxResetControlModuleRcmMenu : Menu
{
    public Config<bool> S32k1xxResetcauseProcfs { get; private set; } = null!;

    internal S32k1xxS32K1xxResetControlModuleRcmMenu() : base("S32K1xx Reset Control Module (RCM)")
    {
        if (!Symbols.DisableMountpoint.Value && Symbols.FsProcfs.Value && Symbols.FsProcfsRegister.Value)
        {
            S32k1xxResetcauseProcfs = this.Config<bool>("S32K1XX_RESETCAUSE_PROCFS")
                .Prompt("S32K1XX MCU Reset Cause PROCFS entry")
                .Default(false);
        }
    }
}

internal sealed class S32k1xxFtmPwmConfigurationMenu : Menu
{
    public Config<bool> S32k1xxFtm0Pwm { get; private set; } = null!;
    public Config<int> S32k1xxFtm0Channel { get; private set; } = null!;
    public Config<bool> S32k1xxFtm1Pwm { get; private set; } = null!;
    public Config<int> S32k1xxFtm1Channel { get; private set; } = null!;
    public Config<bool> S32k1xxFtm2Pwm { get; private set; } = null!;
    public Config<int> S32k1xxFtm2Channel { get; private set; } = null!;
    public Config<bool> S32k1xxFtm3Pwm { get; private set; } = null!;
    public Config<int> S32k1xxFtm3Channel { get; private set; } = null!;
    public Config<bool> S32k1xxFtm4Pwm { get; private set; } = null!;
    public Config<int> S32k1xxFtm4Channel { get; private set; } = null!;
    public Config<bool> S32k1xxFtm5Pwm { get; private set; } = null!;
    public Config<int> S32k1xxFtm5Channel { get; private set; } = null!;
    public Config<bool> S32k1xxFtm6Pwm { get; private set; } = null!;
    public Config<int> S32k1xxFtm6Channel { get; private set; } = null!;
    public Config<bool> S32k1xxFtm7Pwm { get; private set; } = null!;
    public Config<int> S32k1xxFtm7Channel { get; private set; } = null!;

    internal S32k1xxFtmPwmConfigurationMenu() : base("S32K1XX FTM PWM Configuration")
    {
        if (Symbols.S32k1xxFtm0.Value)
        {
            S32k1xxFtm0Pwm = this.Config<bool>("S32K1XX_FTM0_PWM")
                .Prompt("FTM0 PWM")
                .Default(false);
        }

        if (S32k1xxFtm0Pwm.Value)
        {
            S32k1xxFtm0Channel = this.Config<int>("S32K1XX_FTM0_CHANNEL")
                .Prompt("FTM0 PWM Output Channel")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"));
        }

        if (Symbols.S32k1xxFtm1.Value)
        {
            S32k1xxFtm1Pwm = this.Config<bool>("S32K1XX_FTM1_PWM")
                .Prompt("FTM1 PWM")
                .Default(false);
        }

        if (S32k1xxFtm1Pwm.Value)
        {
            S32k1xxFtm1Channel = this.Config<int>("S32K1XX_FTM1_CHANNEL")
                .Prompt("FTM1 PWM Output Channel")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"));
        }

        if (Symbols.S32k1xxFtm2.Value)
        {
            S32k1xxFtm2Pwm = this.Config<bool>("S32K1XX_FTM2_PWM")
                .Prompt("FTM2 PWM")
                .Default(false);
        }

        if (S32k1xxFtm2Pwm.Value)
        {
            S32k1xxFtm2Channel = this.Config<int>("S32K1XX_FTM2_CHANNEL")
                .Prompt("FTM2 PWM Output Channel")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"));
        }

        if (Symbols.S32k1xxFtm3.Value)
        {
            S32k1xxFtm3Pwm = this.Config<bool>("S32K1XX_FTM3_PWM")
                .Prompt("FTM3 PWM")
                .Default(false);
        }

        if (S32k1xxFtm3Pwm.Value)
        {
            S32k1xxFtm3Channel = this.Config<int>("S32K1XX_FTM3_CHANNEL")
                .Prompt("FTM3 PWM Output Channel")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"));
        }

        if (Symbols.S32k1xxFtm4.Value)
        {
            S32k1xxFtm4Pwm = this.Config<bool>("S32K1XX_FTM4_PWM")
                .Prompt("FTM4 PWM")
                .Default(false);
        }

        if (S32k1xxFtm4Pwm.Value)
        {
            S32k1xxFtm4Channel = this.Config<int>("S32K1XX_FTM4_CHANNEL")
                .Prompt("FTM4 PWM Output Channel")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"));
        }

        if (Symbols.S32k1xxFtm5.Value)
        {
            S32k1xxFtm5Pwm = this.Config<bool>("S32K1XX_FTM5_PWM")
                .Prompt("FTM5 PWM")
                .Default(false);
        }

        if (S32k1xxFtm5Pwm.Value)
        {
            S32k1xxFtm5Channel = this.Config<int>("S32K1XX_FTM5_CHANNEL")
                .Prompt("FTM5 PWM Output Channel")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"));
        }

        if (Symbols.S32k1xxFtm6.Value)
        {
            S32k1xxFtm6Pwm = this.Config<bool>("S32K1XX_FTM6_PWM")
                .Prompt("FTM6 PWM")
                .Default(false);
        }

        if (S32k1xxFtm6Pwm.Value)
        {
            S32k1xxFtm6Channel = this.Config<int>("S32K1XX_FTM6_CHANNEL")
                .Prompt("FTM6 PWM Output Channel")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"));
        }

        if (Symbols.S32k1xxFtm7.Value)
        {
            S32k1xxFtm7Pwm = this.Config<bool>("S32K1XX_FTM7_PWM")
                .Prompt("FTM7 PWM")
                .Default(false);
        }

        if (S32k1xxFtm7Pwm.Value)
        {
            S32k1xxFtm7Channel = this.Config<int>("S32K1XX_FTM7_CHANNEL")
                .Prompt("FTM7 PWM Output Channel")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"));
        }
    }
}

internal sealed class S32k1xxS32K1xxGpioInterruptConfigurationMenu : Menu
{
    public Config<bool> S32k1xxGpioirq { get; private set; } = null!;
    public Config<bool> S32k1xxPortaints { get; private set; } = null!;
    public Config<bool> S32k1xxPortbints { get; private set; } = null!;
    public Config<bool> S32k1xxPortcints { get; private set; } = null!;
    public Config<bool> S32k1xxPortdints { get; private set; } = null!;
    public Config<bool> S32k1xxPorteints { get; private set; } = null!;

    internal S32k1xxS32K1xxGpioInterruptConfigurationMenu() : base("S32K1xx GPIO Interrupt Configuration")
    {
        S32k1xxGpioirq = this.Config<bool>("S32K1XX_GPIOIRQ")
            .Prompt("GPIO pin interrupts")
            .Help("Enable support for interrupting GPIO pins");

        if (S32k1xxGpioirq.Value)
        {
            S32k1xxPortaints = this.Config<bool>("S32K1XX_PORTAINTS")
                .Prompt("GPIOA interrupts")
                .Help("Enable support for 32 interrupts from GPIO port A pins");

            S32k1xxPortbints = this.Config<bool>("S32K1XX_PORTBINTS")
                .Prompt("GPIOB interrupts")
                .Help("Enable support for 32 interrupts from GPIO port B pins");

            S32k1xxPortcints = this.Config<bool>("S32K1XX_PORTCINTS")
                .Prompt("GPIOC interrupts")
                .Help("Enable support for 32 interrupts from GPIO port C pins");

            S32k1xxPortdints = this.Config<bool>("S32K1XX_PORTDINTS")
                .Prompt("GPIOD interrupts")
                .Help("Enable support for 32 interrupts from GPIO port D pins");

            S32k1xxPorteints = this.Config<bool>("S32K1XX_PORTEINTS")
                .Prompt("GPIOE interrupts")
                .Help("Enable support for 32 interrupts from GPIO port E pins");
        }
    }
}

internal sealed class S32k1xxS32K1xxFlashConfigurationMenu : Menu
{
    public Config<Hex> S32k1xxFlashcfgBackdoor1 { get; private set; } = null!;
    public Config<Hex> S32k1xxFlashcfgBackdoor2 { get; private set; } = null!;
    public Config<Hex> S32k1xxFlashcfgFprot { get; private set; } = null!;
    public Config<Hex> S32k1xxFlashcfgFsec { get; private set; } = null!;
    public Config<Hex> S32k1xxFlashcfgFopt { get; private set; } = null!;
    public Config<Hex> S32k1xxFlashcfgFeprot { get; private set; } = null!;
    public Config<Hex> S32k1xxFlashcfgFdprot { get; private set; } = null!;

    internal S32k1xxS32K1xxFlashConfigurationMenu() : base("S32K1xx FLASH Configuration")
    {
        this.Comment("CAREFUL: Bad selections may lock up your board");

        S32k1xxFlashcfgBackdoor1 = this.Config<Hex>("S32K1XX_FLASHCFG_BACKDOOR1")
            .Prompt("Backdoor comparison key 1")
            .Default(static () => RuleValue.From("0xffffffff"))
            .Help("Refer to the S32K1xx reference manual for a description of the\nbackdoor key.  This option selects the first 32-bit word in\nmemory.");

        S32k1xxFlashcfgBackdoor2 = this.Config<Hex>("S32K1XX_FLASHCFG_BACKDOOR2")
            .Prompt("Backdoor comparison key 2")
            .Default(static () => RuleValue.From("0xffffffff"))
            .Help("Refer to the S32K1xx reference manual for a description of the\nbackdoor key.  This option selects the second 32-bit word in\nmemory");

        S32k1xxFlashcfgFprot = this.Config<Hex>("S32K1XX_FLASHCFG_FPROT")
            .Prompt("Program flash protection bytes")
            .Default(static () => RuleValue.From("0xffffffff"))
            .Help("Refer to the S32K1xx reference manual or to hardware/s32k1xx_flashcfg.h\nfor a description of the FPROT bitfields.");

        S32k1xxFlashcfgFsec = this.Config<Hex>("S32K1XX_FLASHCFG_FSEC")
            .Prompt("Flash security byte")
            .Default(static () => RuleValue.From("0xfe"))
            .Help("Refer to the S32K1xx reference manual or to hardware/s32k1xx_flashcfg.h\nfor a description of the FSEC bitfields.");

        S32k1xxFlashcfgFopt = this.Config<Hex>("S32K1XX_FLASHCFG_FOPT")
            .Prompt("Flash nonvolatile option byte")
            .Default(static () => RuleValue.From("0x7f"))
            .Help("Refer to the S32K1xx reference manual or to hardware/s32k1xx_flashcfg.h\nfor a description of the FOPT bitfields.");

        S32k1xxFlashcfgFeprot = this.Config<Hex>("S32K1XX_FLASHCFG_FEPROT")
            .Prompt("EEPROM protection byte")
            .Default(static () => RuleValue.From("0xff"))
            .Help("Refer to the S32K1xx reference manual or to hardware/s32k1xx_flashcfg.h\nfor a description of the FEPROT bitfields.");

        S32k1xxFlashcfgFdprot = this.Config<Hex>("S32K1XX_FLASHCFG_FDPROT")
            .Prompt("Data flash protection byte")
            .Default(static () => RuleValue.From("0xff"))
            .Help("Refer to the S32K1xx reference manual or to hardware/s32k1xx_flashcfg.h\nfor a description of the FDPROT bitfields.");
    }
}

internal sealed class S32k1xxEDMAConfigurationMenu : Menu
{
    public Config<int> S32k1xxEdmaNtcd { get; private set; } = null!;
    public Config<bool> S32k1xxEdmaElink { get; private set; } = null!;
    public Config<bool> S32k1xxEdmaErca { get; private set; } = null!;
    public Config<bool> S32k1xxEdmaHoe { get; private set; } = null!;
    public Config<bool> S32k1xxEdmaClm { get; private set; } = null!;
    public Config<bool> S32k1xxEdmaEmlim { get; private set; } = null!;
    public Config<bool> S32k1xxEdmaEdbg { get; private set; } = null!;

    internal S32k1xxEDMAConfigurationMenu() : base("eDMA Configuration")
    {
        S32k1xxEdmaNtcd = this.Config<int>("S32K1XX_EDMA_NTCD")
            .Prompt("Number of transfer descriptors")
            .Default(0)
            .Help("Number of pre-allocated transfer descriptors.  Needed for scatter-\ngather DMA.  Make to be set to zero to disable in-memory TCDs in\nwhich case only the TCD channel registers will be used and scatter-\nwill not be supported.");

        S32k1xxEdmaElink = this.Config<bool>("S32K1XX_EDMA_ELINK")
            .Prompt("Channeling Linking")
            .Default(false)
            .Help("This option enables optional minor or major loop channel linking:\n\nMinor loop channel linking:  As the channel completes the minor\nloop, this flag enables linking to another channel. The link target\nchannel initiates a channel service request via an internal\nmechanism that sets the TCDn_CSR[START] bit of the specified\nchannel.\n\nIf minor loop channel linking is disabled, this link mechanism is\nsuppressed in favor of the major loop channel linking.\n\nMajor loop channel linking:  As the channel completes the minor\nloop, this option enables the linking to another channel. The link\ntarget channel initiates a channel service request via an internal\nmechanism that sets the TCDn_CSR[START] bit of the linked channel.");

        S32k1xxEdmaErca = this.Config<bool>("S32K1XX_EDMA_ERCA")
            .Prompt("Round Robin Channel Arbitration")
            .Default(false)
            .Help("Normally, a fixed priority arbitration is used for channel\nselection.  If this option is selected, round robin arbitration is\nused for channel selection.");

        S32k1xxEdmaHoe = this.Config<bool>("S32K1XX_EDMA_HOE")
            .Prompt("Halt On Error")
            .Default(true)
            .Help("Any error causes the HALT bit to set. Subsequently, all service\nrequests are ignored until the HALT bit is cleared.");

        S32k1xxEdmaClm = this.Config<bool>("S32K1XX_EDMA_CLM")
            .Prompt("Continuous Link Mode")
            .Default(false)
            .Help("By default, A minor loop channel link made to itself goes through\nchannel arbitration before being activated again.  If this option is\nselected, a minor loop channel link made to itself does not go\nthrough channel arbitration before being activated again. Upon minor\nloop completion, the channel activates again if that channel has a\nminor loop channel link enabled and the link channel is itself. This\neffectively applies the minor loop offsets and restarts the next\nminor loop.");

        S32k1xxEdmaEmlim = this.Config<bool>("S32K1XX_EDMA_EMLIM")
            .Prompt("Minor Loop Mapping")
            .Default(false)
            .Help("Normally TCD word 2 is a 32-bit NBYTES field.  When this option is\nenabled, TCD word 2 is redefined to include individual enable fields,\nan offset field, and the NBYTES field.  The individual enable fields\nallow the minor loop offset to be applied to the source address, the\ndestination address, or both. The NBYTES field is reduced when either\noffset is enabled.");

        S32k1xxEdmaEdbg = this.Config<bool>("S32K1XX_EDMA_EDBG")
            .Prompt("Enable Debug")
            .Default(false)
            .Help("When in debug mode, the DMA stalls the start of a new channel. Executing\nchannels are allowed to complete. Channel execution resumes when the\nsystem exits debug mode or the EDBG bit is cleared");
    }
}

internal sealed class S32k1xxLpspiConfigurationMenu : Menu
{
    public Config<bool> S32k1xxLpspiDword { get; private set; } = null!;
    public Config<bool> S32k1xxLpspiDma { get; private set; } = null!;
    public Config<bool> S32k1xxLpspi0Dma { get; private set; } = null!;
    public Config<bool> S32k1xxLpspi1Dma { get; private set; } = null!;
    public Config<bool> S32k1xxLpspi2Dma { get; private set; } = null!;
    public Config<int> S32k1xxLpspiDmathreshold { get; private set; } = null!;
    public Config<bool> S32k1xxLpspiHwpcs { get; private set; } = null!;

    internal S32k1xxLpspiConfigurationMenu() : base("LPSPI Configuration")
    {
        S32k1xxLpspiDword = this.Config<bool>("S32K1XX_LPSPI_DWORD")
            .Prompt("DWORD up to 64 bit transfer support")
            .Default(false);

        if (Symbols.S32k1xxEdma.Value)
        {
            S32k1xxLpspiDma = this.Config<bool>("S32K1XX_LPSPI_DMA")
                .Prompt("SPI DMA")
                .Default(false)
                .Help("Use DMA to improve SPI transfer performance.");
        }

        if (Symbols.S32k1xxLpspi0.Value && S32k1xxLpspiDma.Value)
        {
            S32k1xxLpspi0Dma = this.Config<bool>("S32K1XX_LPSPI0_DMA")
                .Prompt("LPSPI0 DMA")
                .Default(false)
                .Help("Use DMA to improve LPSPI0 transfer performance.");
        }

        if (Symbols.S32k1xxLpspi1.Value && S32k1xxLpspiDma.Value)
        {
            S32k1xxLpspi1Dma = this.Config<bool>("S32K1XX_LPSPI1_DMA")
                .Prompt("LPSPI1 DMA")
                .Default(false)
                .Help("Use DMA to improve LPSPI1 transfer performance.");
        }

        if (Symbols.S32k1xxLpspi2.Value && S32k1xxLpspiDma.Value)
        {
            S32k1xxLpspi2Dma = this.Config<bool>("S32K1XX_LPSPI2_DMA")
                .Prompt("LPSPI2 DMA")
                .Default(false)
                .Help("Use DMA to improve LPSPI2 transfer performance.");
        }

        if (S32k1xxLpspiDma.Value)
        {
            S32k1xxLpspiDmathreshold = this.Config<int>("S32K1XX_LPSPI_DMATHRESHOLD")
                .Prompt("SPI DMA threshold")
                .Default(4)
                .Help("When SPI DMA is enabled, small DMA transfers will still be performed\nby polling logic.  But we need a threshold value to determine what\nis small.");
        }

        S32k1xxLpspiHwpcs = this.Config<bool>("S32K1XX_LPSPI_HWPCS")
            .Prompt("Use native hardware peripheral chip selects instead of GPIO pins")
            .Default(false);
    }
}

internal sealed class S32k1xxLpi2cConfigurationMenu : Menu
{
    public Config<bool> S32k1xxLpi2cDma { get; private set; } = null!;
    public Config<int> S32k1xxLpi2cDmaMaxmsg { get; private set; } = null!;
    public Config<bool> S32k1xxLpi2cDyntimeo { get; private set; } = null!;
    public Config<int> S32k1xxLpi2cDyntimeoUsecperbyte { get; private set; } = null!;
    public Config<int> S32k1xxLpi2cDyntimeoStartstop { get; private set; } = null!;
    public Config<int> S32k1xxLpi2cTimeosec { get; private set; } = null!;
    public Config<int> S32k1xxLpi2cTimeoms { get; private set; } = null!;
    public Config<int> S32k1xxLpi2cTimeoticks { get; private set; } = null!;
    public S32k1xxLpi2c0MasterConfigurationMenu Lpi2c0MasterConfiguration { get; private set; } = null!;
    public S32k1xxLpi2c0SlaveConfigurationMenu Lpi2c0SlaveConfiguration { get; private set; } = null!;
    public S32k1xxLpi2c1MasterConfigurationMenu Lpi2c1MasterConfiguration { get; private set; } = null!;
    public S32k1xxLpi2c1SlaveConfigurationMenu Lpi2c1SlaveConfiguration { get; private set; } = null!;

    internal S32k1xxLpi2cConfigurationMenu() : base("LPI2C Configuration")
    {
        if (Symbols.S32k1xxLpi2c.Value && Symbols.S32k1xxEdma.Value && !Symbols.I2cPolled.Value)
        {
            S32k1xxLpi2cDma = this.Config<bool>("S32K1XX_LPI2C_DMA")
                .Prompt("I2C DMA Support")
                .Default(false)
                .Help("This option enables the DMA for I2C transfers.\nNote: The user can define CONFIG_I2C_DMAPRIO: a custom priority value\nfor the I2C dma streams, else the default priority level is set to\nmedium.");
        }

        if (S32k1xxLpi2cDma.Value)
        {
            S32k1xxLpi2cDmaMaxmsg = this.Config<int>("S32K1XX_LPI2C_DMA_MAXMSG")
                .Prompt("Maximum number messages that will be DMAed")
                .Default(8)
                .Help("This option set the number of mesg that can be in a transfer.\nIt is used to allocate space for the 16 bit LPI2C commands\nthat will be DMA-ed to the LPI2C device.");
        }

        if (Symbols.S32k1xxLpi2c.Value)
        {
            S32k1xxLpi2cDyntimeo = this.Config<bool>("S32K1XX_LPI2C_DYNTIMEO")
                .Prompt("Use dynamic timeouts")
                .Default(false);
        }

        if (S32k1xxLpi2cDyntimeo.Value)
        {
            S32k1xxLpi2cDyntimeoUsecperbyte = this.Config<int>("S32K1XX_LPI2C_DYNTIMEO_USECPERBYTE")
                .Prompt("Timeout Microseconds per Byte")
                .Default(500);
        }

        if (S32k1xxLpi2cDyntimeo.Value)
        {
            S32k1xxLpi2cDyntimeoStartstop = this.Config<int>("S32K1XX_LPI2C_DYNTIMEO_STARTSTOP")
                .Prompt("Timeout for Start/Stop (Milliseconds)")
                .Default(1000);
        }

        if (Symbols.S32k1xxLpi2c.Value)
        {
            S32k1xxLpi2cTimeosec = this.Config<int>("S32K1XX_LPI2C_TIMEOSEC")
                .Prompt("Timeout seconds")
                .Default(0);
        }

        if (Symbols.S32k1xxLpi2c.Value && !S32k1xxLpi2cDyntimeo.Value)
        {
            S32k1xxLpi2cTimeoms = this.Config<int>("S32K1XX_LPI2C_TIMEOMS")
                .Prompt("Timeout Milliseconds")
                .Default(500);
        }

        if (Symbols.S32k1xxLpi2c.Value && !S32k1xxLpi2cDyntimeo.Value)
        {
            S32k1xxLpi2cTimeoticks = this.Config<int>("S32K1XX_LPI2C_TIMEOTICKS")
                .Prompt("Timeout for Done and Stop (ticks)")
                .Default(500);
        }

        if (Symbols.S32k1xxLpi2c0.Value)
        {
            Lpi2c0MasterConfiguration = this.Add(new S32k1xxLpi2c0MasterConfigurationMenu());
        }

        if (Symbols.S32k1xxLpi2c0.Value)
        {
            Lpi2c0SlaveConfiguration = this.Add(new S32k1xxLpi2c0SlaveConfigurationMenu());
        }

        if (Symbols.S32k1xxLpi2c1.Value)
        {
            Lpi2c1MasterConfiguration = this.Add(new S32k1xxLpi2c1MasterConfigurationMenu());
        }

        if (Symbols.S32k1xxLpi2c1.Value)
        {
            Lpi2c1SlaveConfiguration = this.Add(new S32k1xxLpi2c1SlaveConfigurationMenu());
        }
    }
}

internal sealed class S32k1xxLpuartConfigurationMenu : Menu
{
    public Config<bool> S32k1xxLpuartInvert { get; private set; } = null!;
    public Config<int> S32k1xxLpuartRxdmaBufferSize { get; private set; } = null!;

    internal S32k1xxLpuartConfigurationMenu() : base("LPUART Configuration")
    {
        this.Comment("LP Uart Driver Configuration");

        if (Symbols.S32k1xxLpuart.Value)
        {
            S32k1xxLpuartInvert = this.Config<bool>("S32K1XX_LPUART_INVERT")
                .Prompt("Signal Invert Support")
                .Default(false);
        }

        if (Symbols.Lpuart0Rxdma.Value || Symbols.Lpuart1Rxdma.Value || Symbols.Lpuart2Rxdma.Value)
        {
            S32k1xxLpuartRxdmaBufferSize = this.Config<int>("S32K1XX_LPUART_RXDMA_BUFFER_SIZE")
                .Prompt("Rx DMA buffer size")
                .Default(64)
                .Help("The DMA buffer size when using RX DMA to emulate a FIFO.\n\nWhen streaming data, the generic serial layer will be called\nevery time the FIFO receives half this number of bytes.");
        }
    }
}

internal sealed class S32k1xxEthernetConfigurationMenu : Menu
{
    public Config<int> MxrtEnetNrxbuffers { get; private set; } = null!;
    public Config<int> S32k1xxEnetNtxbuffers { get; private set; } = null!;
    public Config<bool> S32k1xxEnetEnhancedbd { get; private set; } = null!;
    public Config<int> S32k1xxEnetNethifs { get; private set; } = null!;
    public Config<bool> S32k1xxEnetPhyinit { get; private set; } = null!;

    internal S32k1xxEthernetConfigurationMenu() : base("Ethernet Configuration")
    {
        MxrtEnetNrxbuffers = this.Config<int>("MXRT_ENET_NRXBUFFERS")
            .Prompt("Number Rx buffers")
            .Default(6);

        S32k1xxEnetNtxbuffers = this.Config<int>("S32K1XX_ENET_NTXBUFFERS")
            .Prompt("Number Tx buffers")
            .Default(2);

        S32k1xxEnetEnhancedbd = this.Config<bool>("S32K1XX_ENET_ENHANCEDBD")
            .Default(false);

        S32k1xxEnetNethifs = this.Config<int>("S32K1XX_ENET_NETHIFS")
            .Default(1);

        S32k1xxEnetPhyinit = this.Config<bool>("S32K1XX_ENET_PHYINIT")
            .Prompt("Board-specific PHY Initialization")
            .Default(false)
            .Help("Some boards require specialized initialization of the PHY before it\ncan be used.  This may include such things as configuring GPIOs,\nresetting the PHY, etc.  If CONFIG_S32K1XX_ENET_PHYINIT is defined in\nthe configuration then the board specific logic must provide\nimxrt_phy_boardinitialize();  The i.MXRT ENET driver will call this\nfunction one time before it first uses the PHY.");
    }
}

internal sealed class S32k1xxFlexcan0ConfigurationMenu : Menu
{
    public Config<int> Flexcan0Bitrate { get; private set; } = null!;
    public Config<int> Flexcan0Samplep { get; private set; } = null!;
    public Config<int> Flexcan0ArbiBitrate { get; private set; } = null!;
    public Config<int> Flexcan0ArbiSamplep { get; private set; } = null!;
    public Config<int> Flexcan0DataBitrate { get; private set; } = null!;
    public Config<int> Flexcan0DataSamplep { get; private set; } = null!;

    internal S32k1xxFlexcan0ConfigurationMenu() : base("FLEXCAN0 Configuration")
    {
        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan0Bitrate = this.Config<int>("FLEXCAN0_BITRATE")
                .Prompt("CAN bitrate")
                .Default(1000000);
        }

        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan0Samplep = this.Config<int>("FLEXCAN0_SAMPLEP")
                .Prompt("CAN sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan0ArbiBitrate = this.Config<int>("FLEXCAN0_ARBI_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(1000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan0ArbiSamplep = this.Config<int>("FLEXCAN0_ARBI_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan0DataBitrate = this.Config<int>("FLEXCAN0_DATA_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(4000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan0DataSamplep = this.Config<int>("FLEXCAN0_DATA_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(90);
        }
    }
}

internal sealed class S32k1xxFlexcan1ConfigurationMenu : Menu
{
    public Config<int> Flexcan1Bitrate { get; private set; } = null!;
    public Config<int> Flexcan1Samplep { get; private set; } = null!;
    public Config<int> Flexcan1ArbiBitrate { get; private set; } = null!;
    public Config<int> Flexcan1ArbiSamplep { get; private set; } = null!;
    public Config<int> Flexcan1DataBitrate { get; private set; } = null!;
    public Config<int> Flexcan1DataSamplep { get; private set; } = null!;

    internal S32k1xxFlexcan1ConfigurationMenu() : base("FLEXCAN1 Configuration")
    {
        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan1Bitrate = this.Config<int>("FLEXCAN1_BITRATE")
                .Prompt("CAN bitrate")
                .Default(1000000);
        }

        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan1Samplep = this.Config<int>("FLEXCAN1_SAMPLEP")
                .Prompt("CAN sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan1ArbiBitrate = this.Config<int>("FLEXCAN1_ARBI_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(1000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan1ArbiSamplep = this.Config<int>("FLEXCAN1_ARBI_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan1DataBitrate = this.Config<int>("FLEXCAN1_DATA_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(4000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan1DataSamplep = this.Config<int>("FLEXCAN1_DATA_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(90);
        }
    }
}

internal sealed class S32k1xxFlexcan2ConfigurationMenu : Menu
{
    public Config<int> Flexcan2Bitrate { get; private set; } = null!;
    public Config<int> Flexcan2Samplep { get; private set; } = null!;
    public Config<int> Flexcan2ArbiBitrate { get; private set; } = null!;
    public Config<int> Flexcan2ArbiSamplep { get; private set; } = null!;
    public Config<int> Flexcan2DataBitrate { get; private set; } = null!;
    public Config<int> Flexcan2DataSamplep { get; private set; } = null!;

    internal S32k1xxFlexcan2ConfigurationMenu() : base("FLEXCAN2 Configuration")
    {
        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan2Bitrate = this.Config<int>("FLEXCAN2_BITRATE")
                .Prompt("CAN bitrate")
                .Default(1000000);
        }

        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan2Samplep = this.Config<int>("FLEXCAN2_SAMPLEP")
                .Prompt("CAN sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan2ArbiBitrate = this.Config<int>("FLEXCAN2_ARBI_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(1000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan2ArbiSamplep = this.Config<int>("FLEXCAN2_ARBI_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan2DataBitrate = this.Config<int>("FLEXCAN2_DATA_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(4000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan2DataSamplep = this.Config<int>("FLEXCAN2_DATA_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(90);
        }
    }
}

internal sealed class S32k1xxProgmemConfigurationMenu : Menu
{
    public Config<int> ProgmemSize { get; private set; } = null!;

    internal S32k1xxProgmemConfigurationMenu() : base("PROGMEM Configuration")
    {
        ProgmemSize = this.Config<int>("PROGMEM_SIZE")
            .Prompt("Progmem size (KB)")
            .Default(64, when: static () => Symbols.ArchChipS32k14x.Value)
            .Default(32, when: static () => Symbols.ArchChipS32k11x.Value);
    }
}

internal sealed class S32k1xxLpi2c0MasterConfigurationMenu : Menu
{
    public Config<int> Lpi2c0Busyidle { get; private set; } = null!;
    public Config<bool> Lpi2c0Dma { get; private set; } = null!;
    public Config<int> Lpi2c0Filtscl { get; private set; } = null!;
    public Config<int> Lpi2c0Filtsda { get; private set; } = null!;

    internal S32k1xxLpi2c0MasterConfigurationMenu() : base("LPI2C0 Master Configuration")
    {
        Lpi2c0Busyidle = this.Config<int>("LPI2C0_BUSYIDLE")
            .Prompt("Bus idle timeout period in clock cycles")
            .Default(0);

        if (Symbols.S32k1xxLpi2cDma.Value)
        {
            Lpi2c0Dma = this.Config<bool>("LPI2C0_DMA")
                .Prompt("Enable DMA for I2C0")
                .Default(false);
        }

        Lpi2c0Filtscl = this.Config<int>("LPI2C0_FILTSCL")
            .Prompt("I2C master digital glitch filters for SCL input in clock cycles")
            .Default(0);

        Lpi2c0Filtsda = this.Config<int>("LPI2C0_FILTSDA")
            .Prompt("I2C master digital glitch filters for SDA input in clock cycles")
            .Default(0);
    }
}

internal sealed class S32k1xxLpi2c0SlaveConfigurationMenu : Menu
{
    public Config<int> Lpi2c0SlaveAddress { get; private set; } = null!;
    public Config<bool> Lpi2c0SlaveBus { get; private set; } = null!;

    internal S32k1xxLpi2c0SlaveConfigurationMenu() : base("LPI2C0 Slave Configuration")
    {
        Lpi2c0SlaveAddress = this.Config<int>("LPI2C0_SLAVE_ADDRESS")
            .Prompt("7-bit I2C address in decimal")
            .Default(8)
            .Range(static () => RuleValue.From("8"), static () => RuleValue.From("119"));

        Lpi2c0SlaveBus = this.Config<bool>("LPI2C0_SLAVE_BUS")
            .Prompt("Separate I2C slave bus")
            .Default(false)
            .Help("When selected, the LPI2C slave will use separate SDA/SCL pins from\nthe LPI2C master.  These pins need to be defined in the board.h.");
    }
}

internal sealed class S32k1xxLpi2c1MasterConfigurationMenu : Menu
{
    public Config<bool> Lpi2c1Dma { get; private set; } = null!;
    public Config<int> Lpi2c1Busyidle { get; private set; } = null!;
    public Config<int> Lpi2c1Filtscl { get; private set; } = null!;
    public Config<int> Lpi2c1Filtsda { get; private set; } = null!;

    internal S32k1xxLpi2c1MasterConfigurationMenu() : base("LPI2C1 Master Configuration")
    {
        if (Symbols.S32k1xxLpi2cDma.Value)
        {
            Lpi2c1Dma = this.Config<bool>("LPI2C1_DMA")
                .Prompt("Enable DMA for I2C1")
                .Default(false);
        }

        Lpi2c1Busyidle = this.Config<int>("LPI2C1_BUSYIDLE")
            .Prompt("Bus idle timeout period in clock cycles")
            .Default(0);

        Lpi2c1Filtscl = this.Config<int>("LPI2C1_FILTSCL")
            .Prompt("I2C master digital glitch filters for SCL input in clock cycles")
            .Default(0);

        Lpi2c1Filtsda = this.Config<int>("LPI2C1_FILTSDA")
            .Prompt("I2C master digital glitch filters for SDA input in clock cycles")
            .Default(0);
    }
}

internal sealed class S32k1xxLpi2c1SlaveConfigurationMenu : Menu
{
    public Config<int> Lpi2c1SlaveAddress { get; private set; } = null!;
    public Config<bool> Lpi2c1SlaveBus { get; private set; } = null!;

    internal S32k1xxLpi2c1SlaveConfigurationMenu() : base("LPI2C1 Slave Configuration")
    {
        Lpi2c1SlaveAddress = this.Config<int>("LPI2C1_SLAVE_ADDRESS")
            .Prompt("7-bit I2C address in decimal")
            .Default(9)
            .Range(static () => RuleValue.From("8"), static () => RuleValue.From("119"));

        Lpi2c1SlaveBus = this.Config<bool>("LPI2C1_SLAVE_BUS")
            .Prompt("Separate I2C slave bus")
            .Default(false)
            .Help("When selected, the LPI2C slave will use separate SDA/SCL pins from\nthe LPI2C master.  These pins need to be defined in the board.h.");
    }
}
