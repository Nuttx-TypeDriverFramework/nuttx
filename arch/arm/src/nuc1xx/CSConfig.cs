using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Nuc1xx;

internal sealed class Nuc1xxMenu : Menu
{
    public enum NuvotonNUC1xxChipSelection { Nuc100lc1bn, Nuc100ld1bn, Nuc100ld2bn, Nuc100rc1bn, Nuc100rd1bn, Nuc100rd2bn, Nuc100ld3an, Nuc100le3an, Nuc100rd3an, Nuc100re3an, Nuc100vd2an, Nuc100vd3an, Nuc100ve3an, Nuc120lc1bn, Nuc120ld1bn, Nuc120ld2bn, Nuc120rc1bn, Nuc120rd1bn, Nuc120rd2bn, Nuc120ld3an, Nuc120le3an, Nuc120rd3an, Nuc120re3an, Nuc120vd2an, Nuc120vd3an, Nuc120ve3an }
    public enum SysTickClockSource { Coreclk, Xtalhi, Xtallo, XTALHId2, HCLKd2, INTHId2 }
    public enum NucUartClockSource { Xtalhi, Pll, Inthi }
    public Choice<NuvotonNUC1xxChipSelection> SelectedNuvotonNUC1xxChipSelection { get; private set; } = null!;
    public Config<bool> ArchFamilyNuc100 { get; private set; } = null!;
    public Config<bool> ArchFamilyNuc120 { get; private set; } = null!;
    public Config<bool> ArchNucLowdensity { get; private set; } = null!;
    public Config<bool> ArchNucMediumdensity { get; private set; } = null!;
    public Config<bool> NucHaveUart2 { get; private set; } = null!;
    public Nuc1xxPeripheralSupportMenu PeripheralSupport { get; private set; } = null!;
    public Config<bool> NucXtallo { get; private set; } = null!;
    public Config<bool> NucInthi { get; private set; } = null!;
    public Choice<SysTickClockSource> SelectedSysTickClockSource { get; private set; } = null!;
    public Choice<NucUartClockSource> SelectedNucUartClockSource { get; private set; } = null!;

    internal Nuc1xxMenu()
    {
        this.Comment("NUC100/120 Configuration Options");

        if (Symbols.ArchChipNuc1xx.Value)
        {
            SelectedNuvotonNUC1xxChipSelection = this.Choice<NuvotonNUC1xxChipSelection>(choice =>
            {
                choice.Prompt("Nuvoton NUC1xx Chip Selection");
                choice.Default(NuvotonNUC1xxChipSelection.Nuc120le3an);

                choice.Option(NuvotonNUC1xxChipSelection.Nuc100lc1bn, "ARCH_CHIP_NUC100LC1BN", "NUC100LC1BN")
                    .Help("Nuvoton NUC100 low density chip: Flash 32K SRAM 4K, LQFP48 package");
                if (choice.Is(NuvotonNUC1xxChipSelection.Nuc100lc1bn))
                {
                    Symbols.ArchFamilyNuc100.Value = true;
                    Symbols.ArchNucLowdensity.Value = true;
                }

                choice.Option(NuvotonNUC1xxChipSelection.Nuc100ld1bn, "ARCH_CHIP_NUC100LD1BN", "NUC100LD1BN")
                    .Help("Nuvoton NUC100 low density chip: Flash 64K SRAM 4K, LQFP48 package");
                if (choice.Is(NuvotonNUC1xxChipSelection.Nuc100ld1bn))
                {
                    Symbols.ArchFamilyNuc100.Value = true;
                    Symbols.ArchNucLowdensity.Value = true;
                }

                choice.Option(NuvotonNUC1xxChipSelection.Nuc100ld2bn, "ARCH_CHIP_NUC100LD2BN", "NUC100LD2BN")
                    .Help("Nuvoton NUC100 low density chip: Flash 64K SRAM 8K, LQFP48 package");
                if (choice.Is(NuvotonNUC1xxChipSelection.Nuc100ld2bn))
                {
                    Symbols.ArchFamilyNuc100.Value = true;
                    Symbols.ArchNucLowdensity.Value = true;
                }

                choice.Option(NuvotonNUC1xxChipSelection.Nuc100rc1bn, "ARCH_CHIP_NUC100RC1BN", "NUC100RC1BN")
                    .Help("Nuvoton NUC100 low density chip: Flash 32K SRAM 4K, LQFP64 package");
                if (choice.Is(NuvotonNUC1xxChipSelection.Nuc100rc1bn))
                {
                    Symbols.ArchFamilyNuc100.Value = true;
                    Symbols.ArchNucLowdensity.Value = true;
                }

                choice.Option(NuvotonNUC1xxChipSelection.Nuc100rd1bn, "ARCH_CHIP_NUC100RD1BN", "NUC100RD1BN")
                    .Help("Nuvoton NUC100 low density chip: Flash 64K SRAM 4K, LQFP64 package");
                if (choice.Is(NuvotonNUC1xxChipSelection.Nuc100rd1bn))
                {
                    Symbols.ArchFamilyNuc100.Value = true;
                    Symbols.ArchNucLowdensity.Value = true;
                }

                choice.Option(NuvotonNUC1xxChipSelection.Nuc100rd2bn, "ARCH_CHIP_NUC100RD2BN", "NUC100RD2BN")
                    .Help("Nuvoton NUC100 low density chip: Flash 64K SRAM 8K, LQFP64 package");
                if (choice.Is(NuvotonNUC1xxChipSelection.Nuc100rd2bn))
                {
                    Symbols.ArchFamilyNuc100.Value = true;
                    Symbols.ArchNucLowdensity.Value = true;
                }

                choice.Option(NuvotonNUC1xxChipSelection.Nuc100ld3an, "ARCH_CHIP_NUC100LD3AN", "NUC100LD3AN")
                    .Help("Nuvoton NUC100 medium density chip: Flash 64K SRAM 16K, LQFP48 package");
                if (choice.Is(NuvotonNUC1xxChipSelection.Nuc100ld3an))
                {
                    Symbols.ArchFamilyNuc100.Value = true;
                    Symbols.ArchNucMediumdensity.Value = true;
                }

                choice.Option(NuvotonNUC1xxChipSelection.Nuc100le3an, "ARCH_CHIP_NUC100LE3AN", "NUC100LE3AN")
                    .Help("Nuvoton NUC100 medium density chip: Flash 128K SRAM 16K, LQFP48 package");
                if (choice.Is(NuvotonNUC1xxChipSelection.Nuc100le3an))
                {
                    Symbols.ArchFamilyNuc100.Value = true;
                    Symbols.ArchNucMediumdensity.Value = true;
                }

                choice.Option(NuvotonNUC1xxChipSelection.Nuc100rd3an, "ARCH_CHIP_NUC100RD3AN", "NUC100RD3AN")
                    .Help("Nuvoton NUC100 medium density chip: Flash 64K SRAM 16K, LQFP64 package");
                if (choice.Is(NuvotonNUC1xxChipSelection.Nuc100rd3an))
                {
                    Symbols.ArchFamilyNuc100.Value = true;
                    Symbols.ArchNucMediumdensity.Value = true;
                    Symbols.NucHaveUart2.Value = true;
                }

                choice.Option(NuvotonNUC1xxChipSelection.Nuc100re3an, "ARCH_CHIP_NUC100RE3AN", "NUC100RE3AN")
                    .Help("Nuvoton NUC100 medium density chip: Flash 128K SRAM 16K, LQFP64 package");
                if (choice.Is(NuvotonNUC1xxChipSelection.Nuc100re3an))
                {
                    Symbols.ArchFamilyNuc100.Value = true;
                    Symbols.ArchNucMediumdensity.Value = true;
                    Symbols.NucHaveUart2.Value = true;
                }

                choice.Option(NuvotonNUC1xxChipSelection.Nuc100vd2an, "ARCH_CHIP_NUC100VD2AN", "NUC100VD2AN")
                    .Help("Nuvoton NUC100 medium density chip: Flash 64K SRAM 8K, LQFP100 package");
                if (choice.Is(NuvotonNUC1xxChipSelection.Nuc100vd2an))
                {
                    Symbols.ArchFamilyNuc100.Value = true;
                    Symbols.ArchNucMediumdensity.Value = true;
                    Symbols.NucHaveUart2.Value = true;
                }

                choice.Option(NuvotonNUC1xxChipSelection.Nuc100vd3an, "ARCH_CHIP_NUC100VD3AN", "NUC100VD3AN")
                    .Help("Nuvoton NUC100 medium density chip: Flash 64K SRAM 16K, LQFP100 package");
                if (choice.Is(NuvotonNUC1xxChipSelection.Nuc100vd3an))
                {
                    Symbols.ArchFamilyNuc100.Value = true;
                    Symbols.ArchNucMediumdensity.Value = true;
                    Symbols.NucHaveUart2.Value = true;
                }

                choice.Option(NuvotonNUC1xxChipSelection.Nuc100ve3an, "ARCH_CHIP_NUC100VE3AN", "NUC100VE3AN")
                    .Help("Nuvoton NUC100 medium density chip: Flash 128K SRAM 8K, LQFP100 package");
                if (choice.Is(NuvotonNUC1xxChipSelection.Nuc100ve3an))
                {
                    Symbols.ArchFamilyNuc100.Value = true;
                    Symbols.ArchNucMediumdensity.Value = true;
                    Symbols.NucHaveUart2.Value = true;
                }

                choice.Option(NuvotonNUC1xxChipSelection.Nuc120lc1bn, "ARCH_CHIP_NUC120LC1BN", "NUC120LC1BN")
                    .Help("Nuvoton NUC120 low density chip: Flash 32K SRAM 4K, LQFP48 package");
                if (choice.Is(NuvotonNUC1xxChipSelection.Nuc120lc1bn))
                {
                    Symbols.ArchFamilyNuc120.Value = true;
                    Symbols.ArchNucLowdensity.Value = true;
                }

                choice.Option(NuvotonNUC1xxChipSelection.Nuc120ld1bn, "ARCH_CHIP_NUC120LD1BN", "NUC120LD1BN")
                    .Help("Nuvoton NUC120 low density chip: Flash 64K SRAM 4K, LQFP48 package");
                if (choice.Is(NuvotonNUC1xxChipSelection.Nuc120ld1bn))
                {
                    Symbols.ArchFamilyNuc120.Value = true;
                    Symbols.ArchNucLowdensity.Value = true;
                }

                choice.Option(NuvotonNUC1xxChipSelection.Nuc120ld2bn, "ARCH_CHIP_NUC120LD2BN", "NUC120LD2BN")
                    .Help("Nuvoton NUC120 low density chip: Flash 64K SRAM 8K, LQFP48 package");
                if (choice.Is(NuvotonNUC1xxChipSelection.Nuc120ld2bn))
                {
                    Symbols.ArchFamilyNuc120.Value = true;
                    Symbols.ArchNucLowdensity.Value = true;
                }

                choice.Option(NuvotonNUC1xxChipSelection.Nuc120rc1bn, "ARCH_CHIP_NUC120RC1BN", "NUC120RC1BN")
                    .Help("Nuvoton NUC120 low density chip: Flash 32K SRAM 4K, LQFP64 package");
                if (choice.Is(NuvotonNUC1xxChipSelection.Nuc120rc1bn))
                {
                    Symbols.ArchFamilyNuc120.Value = true;
                    Symbols.ArchNucLowdensity.Value = true;
                }

                choice.Option(NuvotonNUC1xxChipSelection.Nuc120rd1bn, "ARCH_CHIP_NUC120RD1BN", "NUC120RD1BN")
                    .Help("Nuvoton NUC120 low density chip: Flash 64K SRAM 4K, LQFP64 package");
                if (choice.Is(NuvotonNUC1xxChipSelection.Nuc120rd1bn))
                {
                    Symbols.ArchFamilyNuc120.Value = true;
                    Symbols.ArchNucLowdensity.Value = true;
                }

                choice.Option(NuvotonNUC1xxChipSelection.Nuc120rd2bn, "ARCH_CHIP_NUC120RD2BN", "NUC120RD2BN")
                    .Help("Nuvoton NUC120 low density chip: Flash 64K SRAM 8K, LQFP64 package");
                if (choice.Is(NuvotonNUC1xxChipSelection.Nuc120rd2bn))
                {
                    Symbols.ArchFamilyNuc120.Value = true;
                    Symbols.ArchNucLowdensity.Value = true;
                }

                choice.Option(NuvotonNUC1xxChipSelection.Nuc120ld3an, "ARCH_CHIP_NUC120LD3AN", "NUC120LD3AN")
                    .Help("Nuvoton NUC120 medium density chip: Flash 64K SRAM 16K, LQFP48 package");
                if (choice.Is(NuvotonNUC1xxChipSelection.Nuc120ld3an))
                {
                    Symbols.ArchFamilyNuc120.Value = true;
                    Symbols.ArchNucMediumdensity.Value = true;
                }

                choice.Option(NuvotonNUC1xxChipSelection.Nuc120le3an, "ARCH_CHIP_NUC120LE3AN", "NUC120LE3AN")
                    .Help("Nuvoton NUC120 medium density chip: Flash 128K SRAM 16K, LQFP48 package");
                if (choice.Is(NuvotonNUC1xxChipSelection.Nuc120le3an))
                {
                    Symbols.ArchFamilyNuc120.Value = true;
                    Symbols.ArchNucMediumdensity.Value = true;
                }

                choice.Option(NuvotonNUC1xxChipSelection.Nuc120rd3an, "ARCH_CHIP_NUC120RD3AN", "NUC120RD3AN")
                    .Help("Nuvoton NUC120 medium density chip: Flash 64K SRAM 16K, LQFP64 package");
                if (choice.Is(NuvotonNUC1xxChipSelection.Nuc120rd3an))
                {
                    Symbols.ArchFamilyNuc120.Value = true;
                    Symbols.ArchNucMediumdensity.Value = true;
                }

                choice.Option(NuvotonNUC1xxChipSelection.Nuc120re3an, "ARCH_CHIP_NUC120RE3AN", "NUC120RE3AN")
                    .Help("Nuvoton NUC120 medium density chip: Flash 128K SRAM 16K, LQFP64 package");
                if (choice.Is(NuvotonNUC1xxChipSelection.Nuc120re3an))
                {
                    Symbols.ArchFamilyNuc120.Value = true;
                    Symbols.ArchNucMediumdensity.Value = true;
                }

                choice.Option(NuvotonNUC1xxChipSelection.Nuc120vd2an, "ARCH_CHIP_NUC120VD2AN", "NUC120VD2AN")
                    .Help("Nuvoton NUC120 medium density chip: Flash 64K SRAM 8K, LQFP100 package");
                if (choice.Is(NuvotonNUC1xxChipSelection.Nuc120vd2an))
                {
                    Symbols.ArchFamilyNuc120.Value = true;
                    Symbols.ArchNucMediumdensity.Value = true;
                    Symbols.NucHaveUart2.Value = true;
                }

                choice.Option(NuvotonNUC1xxChipSelection.Nuc120vd3an, "ARCH_CHIP_NUC120VD3AN", "NUC120VD3AN")
                    .Help("Nuvoton NUC120 medium density chip: Flash 64K SRAM 16K, LQFP100 package");
                if (choice.Is(NuvotonNUC1xxChipSelection.Nuc120vd3an))
                {
                    Symbols.ArchFamilyNuc120.Value = true;
                    Symbols.ArchNucMediumdensity.Value = true;
                    Symbols.NucHaveUart2.Value = true;
                }

                choice.Option(NuvotonNUC1xxChipSelection.Nuc120ve3an, "ARCH_CHIP_NUC120VE3AN", "NUC120VE3AN")
                    .Help("Nuvoton NUC120 medium density chip: Flash 128K SRAM 16K, LQFP100 package");
                if (choice.Is(NuvotonNUC1xxChipSelection.Nuc120ve3an))
                {
                    Symbols.ArchFamilyNuc120.Value = true;
                    Symbols.ArchNucMediumdensity.Value = true;
                    Symbols.NucHaveUart2.Value = true;
                }
            });
        }

        ArchFamilyNuc100 = this.Config<bool>("ARCH_FAMILY_NUC100");

        ArchFamilyNuc120 = this.Config<bool>("ARCH_FAMILY_NUC120");

        ArchNucLowdensity = this.Config<bool>("ARCH_NUC_LOWDENSITY");

        ArchNucMediumdensity = this.Config<bool>("ARCH_NUC_MEDIUMDENSITY");

        NucHaveUart2 = this.Config<bool>("NUC_HAVE_UART2");

        PeripheralSupport = this.Add(new Nuc1xxPeripheralSupportMenu());

        NucXtallo = this.Config<bool>("NUC_XTALLO");

        NucInthi = this.Config<bool>("NUC_INTHI");

        SelectedSysTickClockSource = this.Choice<SysTickClockSource>(choice =>
        {
            choice.Prompt("SysTick clock source");
            choice.Default(SysTickClockSource.Coreclk);

            choice.Option(SysTickClockSource.Coreclk, "NUC_SYSTICK_CORECLK", "Cortex-M0 core clock");

            choice.Option(SysTickClockSource.Xtalhi, "NUC_SYSTICK_XTALHI", "High speed XTAL clock");

            choice.Option(SysTickClockSource.Xtallo, "NUC_SYSTICK_XTALLO", "Low speed XTAL clock");
            if (choice.Is(SysTickClockSource.Xtallo))
            {
                Symbols.NucXtallo.Value = true;
            }

            choice.Option(SysTickClockSource.XTALHId2, "NUC_SYSTICK_XTALHId2", "High speed XTAL clock/2");

            choice.Option(SysTickClockSource.HCLKd2, "NUC_SYSTICK_HCLKd2", "HCLK/2");

            choice.Option(SysTickClockSource.INTHId2, "NUC_SYSTICK_INTHId2", "Internal high speed clock/2");
            if (choice.Is(SysTickClockSource.INTHId2))
            {
                Symbols.NucInthi.Value = true;
            }
        });

        if (Symbols.NucUart0.Value || Symbols.NucUart1.Value || Symbols.NucUart2.Value)
        {
            SelectedNucUartClockSource = this.Choice<NucUartClockSource>(choice =>
            {
                choice.Prompt("NUC UART clock source");
                choice.Default(NucUartClockSource.Inthi);

                choice.Option(NucUartClockSource.Xtalhi, "NUC_UARTCLK_XTALHI", "External 4-24MHz high speed crystal");

                choice.Option(NucUartClockSource.Pll, "NUC_UARTCLK_PLL", "PLL output");

                choice.Option(NucUartClockSource.Inthi, "NUC_UARTCLK_INTHI", "Internal 22.1184 high speed clock");
                if (choice.Is(NucUartClockSource.Inthi))
                {
                    Symbols.NucInthi.Value = true;
                }
            });
        }
    }
}

internal sealed class Nuc1xxPeripheralSupportMenu : Menu
{
    public Config<bool> NucPdma { get; private set; } = null!;
    public Config<bool> NucFmc { get; private set; } = null!;
    public Config<bool> NucEbi { get; private set; } = null!;
    public Config<bool> NucWdt { get; private set; } = null!;
    public Config<bool> NucRtc { get; private set; } = null!;
    public Config<bool> NucTmr0 { get; private set; } = null!;
    public Config<bool> NucTmr1 { get; private set; } = null!;
    public Config<bool> NucTimr2 { get; private set; } = null!;
    public Config<bool> NucTimr3 { get; private set; } = null!;
    public Config<bool> NucI2c0 { get; private set; } = null!;
    public Config<bool> NucI2c1 { get; private set; } = null!;
    public Config<bool> NucSpi0 { get; private set; } = null!;
    public Config<bool> NucSpi1 { get; private set; } = null!;
    public Config<bool> NucSpi2 { get; private set; } = null!;
    public Config<bool> NucSpi3 { get; private set; } = null!;
    public Config<bool> NucPwm0 { get; private set; } = null!;
    public Config<bool> NucPwm1 { get; private set; } = null!;
    public Config<bool> NucPwm2 { get; private set; } = null!;
    public Config<bool> NucPwm3 { get; private set; } = null!;
    public Config<bool> NucPwm4 { get; private set; } = null!;
    public Config<bool> NucPwm5 { get; private set; } = null!;
    public Config<bool> NucPwm6 { get; private set; } = null!;
    public Config<bool> NucPwm7 { get; private set; } = null!;
    public Config<bool> NucUart0 { get; private set; } = null!;
    public Config<bool> NucUart1 { get; private set; } = null!;
    public Config<bool> NucUart2 { get; private set; } = null!;
    public Config<bool> NucUsbd { get; private set; } = null!;
    public Config<bool> NucAcmp { get; private set; } = null!;
    public Config<bool> NucAdc { get; private set; } = null!;
    public Config<bool> NucPs2 { get; private set; } = null!;
    public Config<bool> NucI2s { get; private set; } = null!;

    internal Nuc1xxPeripheralSupportMenu() : base("NUC1XX Peripheral Support")
    {
        NucPdma = this.Config<bool>("NUC_PDMA")
            .Prompt("Peripheral DMA")
            .Default(false);

        NucFmc = this.Config<bool>("NUC_FMC")
            .Prompt("Flash memory")
            .Default(false);

        NucEbi = this.Config<bool>("NUC_EBI")
            .Prompt("External bus interface")
            .Default(false);

        NucWdt = this.Config<bool>("NUC_WDT")
            .Prompt("Watchdog timer")
            .Default(false);

        NucRtc = this.Config<bool>("NUC_RTC")
            .Prompt("Real time clock (RTC)")
            .Default(false);

        NucTmr0 = this.Config<bool>("NUC_TMR0")
            .Prompt("Timer0")
            .Default(false);

        NucTmr1 = this.Config<bool>("NUC_TMR1")
            .Prompt("Timer1")
            .Default(false);

        NucTimr2 = this.Config<bool>("NUC_TIMR2")
            .Prompt("Timer2")
            .Default(false);

        NucTimr3 = this.Config<bool>("NUC_TIMR3")
            .Prompt("Timer3")
            .Default(false);

        NucI2c0 = this.Config<bool>("NUC_I2C0")
            .Prompt("I2C0 interface")
            .Default(false);

        NucI2c1 = this.Config<bool>("NUC_I2C1")
            .Prompt("I2C1 interface")
            .Default(false);

        NucSpi0 = this.Config<bool>("NUC_SPI0")
            .Prompt("SPI0 master/slave")
            .Default(false);

        NucSpi1 = this.Config<bool>("NUC_SPI1")
            .Prompt("SPI1 master/slave")
            .Default(false);

        NucSpi2 = this.Config<bool>("NUC_SPI2")
            .Prompt("SPI2 master/slave")
            .Default(false);

        NucSpi3 = this.Config<bool>("NUC_SPI3")
            .Prompt("SPI3 master/slave")
            .Default(false);

        NucPwm0 = this.Config<bool>("NUC_PWM0")
            .Prompt("PWM0")
            .Default(false);

        NucPwm1 = this.Config<bool>("NUC_PWM1")
            .Prompt("PWM1")
            .Default(false);

        NucPwm2 = this.Config<bool>("NUC_PWM2")
            .Prompt("PWM2")
            .Default(false);

        NucPwm3 = this.Config<bool>("NUC_PWM3")
            .Prompt("PWM3")
            .Default(false);

        NucPwm4 = this.Config<bool>("NUC_PWM4")
            .Prompt("PWM4")
            .Default(false);

        NucPwm5 = this.Config<bool>("NUC_PWM5")
            .Prompt("PWM5")
            .Default(false);

        NucPwm6 = this.Config<bool>("NUC_PWM6")
            .Prompt("PWM6")
            .Default(false);

        NucPwm7 = this.Config<bool>("NUC_PWM7")
            .Prompt("PWM7")
            .Default(false);

        NucUart0 = this.Config<bool>("NUC_UART0")
            .Prompt("UART0")
            .Default(true);
        if (Symbols.NucUart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        NucUart1 = this.Config<bool>("NUC_UART1")
            .Prompt("UART1")
            .Default(false);
        if (Symbols.NucUart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        if (Symbols.NucHaveUart2.Value)
        {
            NucUart2 = this.Config<bool>("NUC_UART2")
                .Prompt("UART2")
                .Default(false);
            if (Symbols.NucUart2.Value)
            {
                Symbols.Uart2Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }
        }

        if (Symbols.ArchFamilyNuc120.Value)
        {
            NucUsbd = this.Config<bool>("NUC_USBD")
                .Prompt("USB 2.0 FS device controller")
                .Default(false);
        }

        NucAcmp = this.Config<bool>("NUC_ACMP")
            .Prompt("Analog comparator")
            .Default(false);

        NucAdc = this.Config<bool>("NUC_ADC")
            .Prompt("Analog-digital-converter (ADC)")
            .Default(false);

        NucPs2 = this.Config<bool>("NUC_PS2")
            .Prompt("PS/2 interface")
            .Default(false);

        NucI2s = this.Config<bool>("NUC_I2S")
            .Prompt("I2S interface")
            .Default(false);
    }
}
