using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32CompMenu : Menu
{
    public Config<bool> Stm32Comp1Out { get; private set; } = null!;
    public Config<int> Stm32Comp1Inm { get; private set; } = null!;
    public Config<int> Stm32Comp1Inp { get; private set; } = null!;
    public Config<int> Stm32Comp1Pol { get; private set; } = null!;
    public Config<int> Stm32Comp1Hyst { get; private set; } = null!;
    public Config<int> Stm32Comp1Blanksel { get; private set; } = null!;
    public Config<int> Stm32Comp1Lock { get; private set; } = null!;
    public Config<bool> Stm32Comp2Out { get; private set; } = null!;
    public Config<int> Stm32Comp2Inm { get; private set; } = null!;
    public Config<int> Stm32Comp2Inp { get; private set; } = null!;
    public Config<int> Stm32Comp2Pol { get; private set; } = null!;
    public Config<int> Stm32Comp2Hyst { get; private set; } = null!;
    public Config<int> Stm32Comp2Blanksel { get; private set; } = null!;
    public Config<int> Stm32Comp2Lock { get; private set; } = null!;
    public Config<bool> Stm32Comp3Out { get; private set; } = null!;
    public Config<int> Stm32Comp3Inm { get; private set; } = null!;
    public Config<int> Stm32Comp3Inp { get; private set; } = null!;
    public Config<int> Stm32Comp3Pol { get; private set; } = null!;
    public Config<int> Stm32Comp3Hyst { get; private set; } = null!;
    public Config<int> Stm32Comp3Blanksel { get; private set; } = null!;
    public Config<int> Stm32Comp3Lock { get; private set; } = null!;
    public Config<bool> Stm32Comp4Out { get; private set; } = null!;
    public Config<int> Stm32Comp4Inm { get; private set; } = null!;
    public Config<int> Stm32Comp4Inp { get; private set; } = null!;
    public Config<int> Stm32Comp4Pol { get; private set; } = null!;
    public Config<int> Stm32Comp4Hyst { get; private set; } = null!;
    public Config<int> Stm32Comp4Blanksel { get; private set; } = null!;
    public Config<int> Stm32Comp4Lock { get; private set; } = null!;
    public Config<bool> Stm32Comp5Out { get; private set; } = null!;
    public Config<int> Stm32Comp5Inm { get; private set; } = null!;
    public Config<int> Stm32Comp5Inp { get; private set; } = null!;
    public Config<int> Stm32Comp5Pol { get; private set; } = null!;
    public Config<int> Stm32Comp5Hyst { get; private set; } = null!;
    public Config<int> Stm32Comp5Blanksel { get; private set; } = null!;
    public Config<int> Stm32Comp5Lock { get; private set; } = null!;
    public Config<bool> Stm32Comp6Out { get; private set; } = null!;
    public Config<int> Stm32Comp6Inm { get; private set; } = null!;
    public Config<int> Stm32Comp6Inp { get; private set; } = null!;
    public Config<int> Stm32Comp6Pol { get; private set; } = null!;
    public Config<int> Stm32Comp6Hyst { get; private set; } = null!;
    public Config<int> Stm32Comp6Blanksel { get; private set; } = null!;
    public Config<int> Stm32Comp6Lock { get; private set; } = null!;
    public Config<bool> Stm32Comp7Out { get; private set; } = null!;
    public Config<int> Stm32Comp7Inm { get; private set; } = null!;
    public Config<int> Stm32Comp7Inp { get; private set; } = null!;
    public Config<int> Stm32Comp7Pol { get; private set; } = null!;
    public Config<int> Stm32Comp7Hyst { get; private set; } = null!;
    public Config<int> Stm32Comp7Blanksel { get; private set; } = null!;
    public Config<int> Stm32Comp7Lock { get; private set; } = null!;

    internal Stm32CompMenu()
    {
        if (Symbols.Stm32HaveIpCompM3m4V2.Value)
        {
            if (Symbols.Stm32Comp1.Value)
            {
                Stm32Comp1Out = this.Config<bool>("STM32_COMP1_OUT")
                    .Prompt("COMP1 GPIO Output")
                    .Default(false)
                    .Help("Enables COMP1 output.");

                Stm32Comp1Inm = this.Config<int>("STM32_COMP1_INM")
                    .Prompt("COMP1 inverting input assignment")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                    .Default(0)
                    .Help("Selects COMP1 inverting input pin.");

                Stm32Comp1Inp = this.Config<int>("STM32_COMP1_INP")
                    .Prompt("COMP1 non-inverting input assignment")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Default(0)
                    .Help("Selects COMP1 non-inverting input pin.");

                Stm32Comp1Pol = this.Config<int>("STM32_COMP1_POL")
                    .Prompt("COMP1 polarity")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Default(0)
                    .Help("Selects COMP1 output polarity.");

                if (Symbols.Stm32Stm32g4xxx.Value)
                {
                    Stm32Comp1Hyst = this.Config<int>("STM32_COMP1_HYST")
                        .Prompt("COMP1 hysteresis")
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                        .Default(0)
                        .Help("Selects the hysteresis of the COMP1.");
                }

                Stm32Comp1Blanksel = this.Config<int>("STM32_COMP1_BLANKSEL")
                    .Prompt("COMP1 blanking signal select")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                    .Default(0)
                    .Help("Selects the blanking signal for comparator COMP1.");

                Stm32Comp1Lock = this.Config<int>("STM32_COMP1_LOCK")
                    .Prompt("COMP1 COMP_CxCSR register lock")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Default(0)
                    .Help("Locks COMP_CxCSR register.\n  0 - Unlock 1 - Lock");
            }

            if (Symbols.Stm32Comp2.Value)
            {
                Stm32Comp2Out = this.Config<bool>("STM32_COMP2_OUT")
                    .Prompt("COMP2 GPIO Output")
                    .Default(false)
                    .Help("Enables COMP2 output.");

                Stm32Comp2Inm = this.Config<int>("STM32_COMP2_INM")
                    .Prompt("COMP2 inverting input assignment")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                    .Default(0)
                    .Help("Selects COMP2 inverting input pin.");

                Stm32Comp2Inp = this.Config<int>("STM32_COMP2_INP")
                    .Prompt("COMP2 non-inverting input assignment")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Default(0)
                    .Help("Selects COMP2 non-inverting input pin.");

                Stm32Comp2Pol = this.Config<int>("STM32_COMP2_POL")
                    .Prompt("COMP2 polarity")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Default(0)
                    .Help("Selects COMP2 output polarity.");

                if (Symbols.Stm32Stm32g4xxx.Value)
                {
                    Stm32Comp2Hyst = this.Config<int>("STM32_COMP2_HYST")
                        .Prompt("COMP2 hysteresis")
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                        .Default(0)
                        .Help("Selects the hysteresis of the COMP2.");
                }

                Stm32Comp2Blanksel = this.Config<int>("STM32_COMP2_BLANKSEL")
                    .Prompt("COMP2 blanking signal select")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                    .Default(0)
                    .Help("Selects the blanking signal for comparator COMP2.");

                Stm32Comp2Lock = this.Config<int>("STM32_COMP2_LOCK")
                    .Prompt("COMP2 COMP_CxCSR register lock")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Default(0)
                    .Help("Locks COMP_CxCSR register.\n  0 - Unlock 1 - Lock");
            }

            if (Symbols.Stm32Comp3.Value)
            {
                Stm32Comp3Out = this.Config<bool>("STM32_COMP3_OUT")
                    .Prompt("COMP3 GPIO Output")
                    .Default(false)
                    .Help("Enables COMP3 output.");

                Stm32Comp3Inm = this.Config<int>("STM32_COMP3_INM")
                    .Prompt("COMP3 inverting input assignment")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                    .Default(0)
                    .Help("Selects COMP3 inverting input pin.");

                Stm32Comp3Inp = this.Config<int>("STM32_COMP3_INP")
                    .Prompt("COMP3 non-inverting input assignment")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Default(0)
                    .Help("Selects COMP3 non-inverting input pin.");

                Stm32Comp3Pol = this.Config<int>("STM32_COMP3_POL")
                    .Prompt("COMP3 polarity")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Default(0)
                    .Help("Selects COMP3 output polarity.");

                if (Symbols.Stm32Stm32g4xxx.Value)
                {
                    Stm32Comp3Hyst = this.Config<int>("STM32_COMP3_HYST")
                        .Prompt("COMP3 hysteresis")
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                        .Default(0)
                        .Help("Selects the hysteresis of the COMP3.");
                }

                Stm32Comp3Blanksel = this.Config<int>("STM32_COMP3_BLANKSEL")
                    .Prompt("COMP3 blanking signal select")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                    .Default(0)
                    .Help("Selects the blanking signal for comparator COMP3.");

                Stm32Comp3Lock = this.Config<int>("STM32_COMP3_LOCK")
                    .Prompt("COMP3 COMP_CxCSR register lock")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Default(0)
                    .Help("Locks COMP_CxCSR register.\n  0 - Unlock 1 - Lock");
            }

            if (Symbols.Stm32Comp4.Value)
            {
                Stm32Comp4Out = this.Config<bool>("STM32_COMP4_OUT")
                    .Prompt("COMP4 GPIO Output")
                    .Default(false)
                    .Help("Enables COMP4 output.");

                Stm32Comp4Inm = this.Config<int>("STM32_COMP4_INM")
                    .Prompt("COMP4 inverting input assignment")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                    .Default(0)
                    .Help("Selects COMP4 inverting input pin.");

                Stm32Comp4Inp = this.Config<int>("STM32_COMP4_INP")
                    .Prompt("COMP4 non-inverting input assignment")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Default(0)
                    .Help("Selects COMP4 non-inverting input pin.");

                Stm32Comp4Pol = this.Config<int>("STM32_COMP4_POL")
                    .Prompt("COMP4 polarity")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Default(0)
                    .Help("Selects COMP4 output polarity.");

                if (Symbols.Stm32Stm32g4xxx.Value)
                {
                    Stm32Comp4Hyst = this.Config<int>("STM32_COMP4_HYST")
                        .Prompt("COMP4 hysteresis")
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                        .Default(0)
                        .Help("Selects the hysteresis of the COMP4.");
                }

                Stm32Comp4Blanksel = this.Config<int>("STM32_COMP4_BLANKSEL")
                    .Prompt("COMP4 blanking signal select")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                    .Default(0)
                    .Help("Selects the blanking signal for comparator COMP4.");

                Stm32Comp4Lock = this.Config<int>("STM32_COMP4_LOCK")
                    .Prompt("COMP4 COMP_CxCSR register lock")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Default(0)
                    .Help("Locks COMP_CxCSR register.\n  0 - Unlock 1 - Lock");
            }

            if (Symbols.Stm32Comp5.Value)
            {
                Stm32Comp5Out = this.Config<bool>("STM32_COMP5_OUT")
                    .Prompt("COMP5 GPIO Output")
                    .Default(false)
                    .Help("Enables COMP5 output.");

                Stm32Comp5Inm = this.Config<int>("STM32_COMP5_INM")
                    .Prompt("COMP5 inverting input assignment")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                    .Default(0)
                    .Help("Selects COMP5 inverting input pin.");

                Stm32Comp5Inp = this.Config<int>("STM32_COMP5_INP")
                    .Prompt("COMP5 non-inverting input assignment")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Default(0)
                    .Help("Selects COMP5 non-inverting input pin.");

                Stm32Comp5Pol = this.Config<int>("STM32_COMP5_POL")
                    .Prompt("COMP5 polarity")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Default(0)
                    .Help("Selects COMP5 output polarity.");

                if (Symbols.Stm32Stm32g4xxx.Value)
                {
                    Stm32Comp5Hyst = this.Config<int>("STM32_COMP5_HYST")
                        .Prompt("COMP5 hysteresis")
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                        .Default(0)
                        .Help("Selects the hysteresis of the COMP5.");
                }

                Stm32Comp5Blanksel = this.Config<int>("STM32_COMP5_BLANKSEL")
                    .Prompt("COMP5 blanking signal select")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                    .Default(0)
                    .Help("Selects the blanking signal for comparator COMP5.");

                Stm32Comp5Lock = this.Config<int>("STM32_COMP5_LOCK")
                    .Prompt("COMP5 COMP_CxCSR register lock")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Default(0)
                    .Help("Locks COMP_CxCSR register.\n  0 - Unlock 1 - Lock");
            }

            if (Symbols.Stm32Comp6.Value)
            {
                Stm32Comp6Out = this.Config<bool>("STM32_COMP6_OUT")
                    .Prompt("COMP6 GPIO Output")
                    .Default(false)
                    .Help("Enables COMP6 output.");

                Stm32Comp6Inm = this.Config<int>("STM32_COMP6_INM")
                    .Prompt("COMP6 inverting input assignment")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                    .Default(0)
                    .Help("Selects COMP6 inverting input pin.");

                Stm32Comp6Inp = this.Config<int>("STM32_COMP6_INP")
                    .Prompt("COMP6 non-inverting input assignment")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Default(0)
                    .Help("Selects COMP6 non-inverting input pin.");

                Stm32Comp6Pol = this.Config<int>("STM32_COMP6_POL")
                    .Prompt("COMP6 polarity")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Default(0)
                    .Help("Selects COMP6 output polarity.");

                if (Symbols.Stm32Stm32g4xxx.Value)
                {
                    Stm32Comp6Hyst = this.Config<int>("STM32_COMP6_HYST")
                        .Prompt("COMP6 hysteresis")
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                        .Default(0)
                        .Help("Selects the hysteresis of the COMP6.");
                }

                Stm32Comp6Blanksel = this.Config<int>("STM32_COMP6_BLANKSEL")
                    .Prompt("COMP6 blanking signal select")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                    .Default(0)
                    .Help("Selects the blanking signal for comparator COMP6.");

                Stm32Comp6Lock = this.Config<int>("STM32_COMP6_LOCK")
                    .Prompt("COMP6 COMP_CxCSR register lock")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Default(0)
                    .Help("Locks COMP_CxCSR register.\n  0 - Unlock 1 - Lock");
            }

            if (Symbols.Stm32Comp7.Value)
            {
                Stm32Comp7Out = this.Config<bool>("STM32_COMP7_OUT")
                    .Prompt("COMP7 GPIO Output")
                    .Default(false)
                    .Help("Enables COMP7 output.");

                Stm32Comp7Inm = this.Config<int>("STM32_COMP7_INM")
                    .Prompt("COMP7 inverting input assignment")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                    .Default(0)
                    .Help("Selects COMP7 inverting input pin.");

                Stm32Comp7Inp = this.Config<int>("STM32_COMP7_INP")
                    .Prompt("COMP7 non-inverting input assignment")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Default(0)
                    .Help("Selects COMP7 non-inverting input pin.");

                Stm32Comp7Pol = this.Config<int>("STM32_COMP7_POL")
                    .Prompt("COMP7 polarity")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Default(0)
                    .Help("Selects COMP7 output polarity.");

                if (Symbols.Stm32Stm32g4xxx.Value)
                {
                    Stm32Comp7Hyst = this.Config<int>("STM32_COMP7_HYST")
                        .Prompt("COMP7 hysteresis")
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                        .Default(0)
                        .Help("Selects the hysteresis of the COMP7.");
                }

                Stm32Comp7Blanksel = this.Config<int>("STM32_COMP7_BLANKSEL")
                    .Prompt("COMP7 blanking signal select")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                    .Default(0)
                    .Help("Selects the blanking signal for comparator COMP7.");

                Stm32Comp7Lock = this.Config<int>("STM32_COMP7_LOCK")
                    .Prompt("COMP7 COMP_CxCSR register lock")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Default(0)
                    .Help("Locks COMP_CxCSR register.\n  0 - Unlock 1 - Lock");
            }
        }
    }
}
