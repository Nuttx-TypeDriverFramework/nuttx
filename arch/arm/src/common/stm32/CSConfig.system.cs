using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32SystemMenu : Menu
{
    public enum JtagConfiguration { Disable, FullEnable, NojntrstEnable, SwEnable }
    public enum SysTickClockSource { Coreclk, CoreclkDiv16 }
    public Config<bool> Stm32DisableIdleSleepDuringDebug { get; private set; } = null!;
    public Choice<JtagConfiguration> SelectedJtagConfiguration { get; private set; } = null!;
    public Config<bool> Stm32Dfu { get; private set; } = null!;
    public Config<int> Stm32TicklessTimer { get; private set; } = null!;
    public Config<int> Stm32TicklessChannel { get; private set; } = null!;
    public Config<bool> Stm32NoextVectors { get; private set; } = null!;
    public Choice<SysTickClockSource> SelectedSysTickClockSource { get; private set; } = null!;
    public Config<bool> ArchBoardStm32CustomClockconfig { get; private set; } = null!;
    public Config<bool> Stm32Forcepower { get; private set; } = null!;
    public Config<bool> Stm32DbgmcuHaveTimFzInCr { get; private set; } = null!;
    public Config<bool> Stm32DbgmcuHaveTimFzInApb2Fz { get; private set; } = null!;

    internal Stm32SystemMenu()
    {
        if (Symbols.Stm32CommonLegacy.Value || Symbols.Stm32CommonL4H5L5U5.Value || Symbols.ArchChipStm32wb.Value)
        {
            Stm32DisableIdleSleepDuringDebug = this.Config<bool>("STM32_DISABLE_IDLE_SLEEP_DURING_DEBUG")
                .Prompt("Disable IDLE Sleep (WFI) in debug mode")
                .Help("In debug configuration, disables the WFI instruction in the IDLE loop\nto prevent the JTAG from disconnecting.  With some JTAG debuggers, such\nas the ST-LINK2 with OpenOCD, if the ARM is put to sleep via the WFI\ninstruction, the debugger will disconnect, terminating the debug session.");
        }

        SelectedJtagConfiguration = this.Choice<JtagConfiguration>(choice =>
        {
            choice.Prompt("JTAG Configuration");
            choice.Default(JtagConfiguration.Disable);
            choice.Help("JTAG Enable settings (by default JTAG-DP and SW-DP are disabled)");

            choice.Option(JtagConfiguration.Disable, "STM32_JTAG_DISABLE", "Disable all JTAG clocking");

            choice.Option(JtagConfiguration.FullEnable, "STM32_JTAG_FULL_ENABLE", "Enable full SWJ (JTAG-DP + SW-DP)");

            choice.Option(JtagConfiguration.NojntrstEnable, "STM32_JTAG_NOJNTRST_ENABLE", "Enable full SWJ (JTAG-DP + SW-DP) but without JNTRST");

            choice.Option(JtagConfiguration.SwEnable, "STM32_JTAG_SW_ENABLE", "Set JTAG-DP disabled and SW-DP enabled");
        });

        if ((RuleValue)(Symbols.Stm32CommonLegacy.Value || Symbols.Stm32CommonF0L0G0C0.Value) & !(Symbols.Stm32f1Valueline.Raw | Symbols.Stm32f0Valueline.Raw))
        {
            Stm32Dfu = this.Config<bool>("STM32_DFU")
                .Prompt("DFU bootloader")
                .Help("Configure and position code for use with the STMicro DFU bootloader.  Do\nnot select this option if you will load code using JTAG/SWM.");
        }

        if (Symbols.SchedTickless.Value)
        {
            if (Symbols.Stm32CommonLegacy.Value && Symbols.Stm32Tim.Value || Symbols.Stm32CommonF7H7H5.Value || Symbols.ArchChipStm32wb.Value)
            {
                Stm32TicklessTimer = this.Config<int>("STM32_TICKLESS_TIMER")
                    .Prompt("Tickless hardware timer")
                    .Default(2)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("14"), when: static () => Symbols.Stm32CommonLegacy.Value || Symbols.ArchChipStm32f7.Value)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("17"), when: static () => Symbols.Stm32CommonH7H5.Value || Symbols.ArchChipStm32wb.Value)
                    .Help("If the Tickless OS feature is enabled, then one clock must be\nassigned to provided the timer needed by the OS.");
            }
        }

        if (Symbols.SchedTickless.Value)
        {
            if (Symbols.Stm32CommonLegacy.Value && Symbols.Stm32Tim.Value || Symbols.Stm32CommonF7H7H5.Value || Symbols.ArchChipStm32wb.Value)
            {
                Stm32TicklessChannel = this.Config<int>("STM32_TICKLESS_CHANNEL")
                    .Prompt("Tickless timer channel")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                    .Help("If the Tickless OS feature is enabled, the one clock must be\nassigned to provided the free-running timer needed by the OS\nand one channel on that clock is needed to handle intervals.");
            }
        }

        Stm32NoextVectors = this.Config<bool>("STM32_NOEXT_VECTORS")
            .Prompt("Disable the ARMv7-M EXT vectors")
            .Default(false)
            .Help("Sometimes you may not need any Vector support beyond SysTick\nand wish to save memory. This applies only to ARMv7-M architectures.");

        if (Symbols.Stm32CommonF0L0G0C0.Value)
        {
            SelectedSysTickClockSource = this.Choice<SysTickClockSource>(choice =>
            {
                choice.Prompt("SysTick clock source");
                choice.Default(SysTickClockSource.Coreclk);

                choice.Option(SysTickClockSource.Coreclk, "STM32_SYSTICK_CORECLK", "Cortex-M0 core clock");

                choice.Option(SysTickClockSource.CoreclkDiv16, "STM32_SYSTICK_CORECLK_DIV16", "Cortex-M0 core clock divided by 16");
            });
        }

        ArchBoardStm32CustomClockconfig = this.Config<bool>("ARCH_BOARD_STM32_CUSTOM_CLOCKCONFIG")
            .Prompt("Custom clock configuration")
            .Default(false)
            .Help("Enables special, board-specific STM32 clock configuration.");

        Stm32Forcepower = this.Config<bool>("STM32_FORCEPOWER")
            .Prompt("Force power")
            .Default(false)
            .Help("Timer and I2C devices may need to the following to force power to be applied\nunconditionally at power up.  (Otherwise, the device is powered when it is\ninitialized).");

        Stm32DbgmcuHaveTimFzInCr = this.Config<bool>("STM32_DBGMCU_HAVE_TIM_FZ_IN_CR");

        Stm32DbgmcuHaveTimFzInApb2Fz = this.Config<bool>("STM32_DBGMCU_HAVE_TIM_FZ_IN_APB2_FZ");
    }
}
