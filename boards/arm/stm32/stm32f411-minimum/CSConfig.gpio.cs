using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm32f411Minimum;

internal sealed class Stm32f411MinimumGpioMenu : Menu
{
    public enum PinType { Out, In, Int }
    public enum OutputType { Od, Pp }
    public enum DefaultState { Set, Clear }
    public enum Pull { Up, Down, Float }
    public enum Speed { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType2 { Out, In, Int }
    public enum OutputType2 { Od, Pp }
    public enum DefaultState2 { Set, Clear }
    public enum Pull2 { Up, Down, Float }
    public enum Speed2 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType3 { Out, In, Int }
    public enum OutputType3 { Od, Pp }
    public enum DefaultState3 { Set, Clear }
    public enum Pull3 { Up, Down, Float }
    public enum Speed3 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType4 { Out, In, Int }
    public enum OutputType4 { Od, Pp }
    public enum DefaultState4 { Set, Clear }
    public enum Pull4 { Up, Down, Float }
    public enum Speed4 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType5 { Out, In, Int }
    public enum OutputType5 { Od, Pp }
    public enum DefaultState5 { Set, Clear }
    public enum Pull5 { Up, Down, Float }
    public enum Speed5 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType6 { Out, In, Int }
    public enum OutputType6 { Od, Pp }
    public enum DefaultState6 { Set, Clear }
    public enum Pull6 { Up, Down, Float }
    public enum Speed6 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType7 { Out, In, Int }
    public enum OutputType7 { Od, Pp }
    public enum DefaultState7 { Set, Clear }
    public enum Pull7 { Up, Down, Float }
    public enum Speed7 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType8 { Out, In, Int }
    public enum OutputType8 { Od, Pp }
    public enum DefaultState8 { Set, Clear }
    public enum Pull8 { Up, Down, Float }
    public enum Speed8 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType9 { Out, In, Int }
    public enum OutputType9 { Od, Pp }
    public enum DefaultState9 { Set, Clear }
    public enum Pull9 { Up, Down, Float }
    public enum Speed9 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType10 { Out, In, Int }
    public enum OutputType10 { Od, Pp }
    public enum DefaultState10 { Set, Clear }
    public enum Pull10 { Up, Down, Float }
    public enum Speed10 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType11 { Out, In, Int }
    public enum OutputType11 { Od, Pp }
    public enum DefaultState11 { Set, Clear }
    public enum Pull11 { Up, Down, Float }
    public enum Speed11 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType12 { Out, In, Int }
    public enum OutputType12 { Od, Pp }
    public enum DefaultState12 { Set, Clear }
    public enum Pull12 { Up, Down, Float }
    public enum Speed12 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType13 { Out, In, Int }
    public enum OutputType13 { Od, Pp }
    public enum DefaultState13 { Set, Clear }
    public enum Pull13 { Up, Down, Float }
    public enum Speed13 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType14 { Out, In, Int }
    public enum OutputType14 { Od, Pp }
    public enum DefaultState14 { Set, Clear }
    public enum Pull14 { Up, Down, Float }
    public enum Speed14 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType15 { Out, In, Int }
    public enum OutputType15 { Od, Pp }
    public enum DefaultState15 { Set, Clear }
    public enum Pull15 { Up, Down, Float }
    public enum Speed15 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType16 { Out, In, Int }
    public enum OutputType16 { Od, Pp }
    public enum DefaultState16 { Set, Clear }
    public enum Pull16 { Up, Down, Float }
    public enum Speed16 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType17 { Out, In, Int }
    public enum OutputType17 { Od, Pp }
    public enum DefaultState17 { Set, Clear }
    public enum Pull17 { Up, Down, Float }
    public enum Speed17 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType18 { Out, In, Int }
    public enum OutputType18 { Od, Pp }
    public enum DefaultState18 { Set, Clear }
    public enum Pull18 { Up, Down, Float }
    public enum Speed18 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType19 { Out, In, Int }
    public enum OutputType19 { Od, Pp }
    public enum DefaultState19 { Set, Clear }
    public enum Pull19 { Up, Down, Float }
    public enum Speed19 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType20 { Out, In, Int }
    public enum OutputType20 { Od, Pp }
    public enum DefaultState20 { Set, Clear }
    public enum Pull20 { Up, Down, Float }
    public enum Speed20 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType21 { Out, In, Int }
    public enum OutputType21 { Od, Pp }
    public enum DefaultState21 { Set, Clear }
    public enum Pull21 { Up, Down, Float }
    public enum Speed21 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType22 { Out, In, Int }
    public enum OutputType22 { Od, Pp }
    public enum DefaultState22 { Set, Clear }
    public enum Pull22 { Up, Down, Float }
    public enum Speed22 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType23 { Out, In, Int }
    public enum OutputType23 { Od, Pp }
    public enum DefaultState23 { Set, Clear }
    public enum Pull23 { Up, Down, Float }
    public enum Speed23 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType24 { Out, In, Int }
    public enum OutputType24 { Od, Pp }
    public enum DefaultState24 { Set, Clear }
    public enum Pull24 { Up, Down, Float }
    public enum Speed24 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType25 { Out, In, Int }
    public enum OutputType25 { Od, Pp }
    public enum DefaultState25 { Set, Clear }
    public enum Pull25 { Up, Down, Float }
    public enum Speed25 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType26 { Out, In, Int }
    public enum OutputType26 { Od, Pp }
    public enum DefaultState26 { Set, Clear }
    public enum Pull26 { Up, Down, Float }
    public enum Speed26 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType27 { Out, In, Int }
    public enum OutputType27 { Od, Pp }
    public enum DefaultState27 { Set, Clear }
    public enum Pull27 { Up, Down, Float }
    public enum Speed27 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType28 { Out, In, Int }
    public enum OutputType28 { Od, Pp }
    public enum DefaultState28 { Set, Clear }
    public enum Pull28 { Up, Down, Float }
    public enum Speed28 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType29 { Out, In, Int }
    public enum OutputType29 { Od, Pp }
    public enum DefaultState29 { Set, Clear }
    public enum Pull29 { Up, Down, Float }
    public enum Speed29 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType30 { Out, In, Int }
    public enum OutputType30 { Od, Pp }
    public enum DefaultState30 { Set, Clear }
    public enum Pull30 { Up, Down, Float }
    public enum Speed30 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType31 { Out, In, Int }
    public enum OutputType31 { Od, Pp }
    public enum DefaultState31 { Set, Clear }
    public enum Pull31 { Up, Down, Float }
    public enum Speed31 { Value2MHz, Value25MHz, Value50MHz }
    public enum PinType32 { Out, In, Int }
    public enum OutputType32 { Od, Pp }
    public enum DefaultState32 { Set, Clear }
    public enum Pull32 { Up, Down, Float }
    public enum Speed32 { Value2MHz, Value25MHz, Value50MHz }
    public Config<bool> Stm32f411minimumGpioA0 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioA0Name { get; private set; } = null!;
    public Choice<PinType> SelectedPinType { get; private set; } = null!;
    public Choice<OutputType> SelectedOutputType { get; private set; } = null!;
    public Choice<DefaultState> SelectedDefaultState { get; private set; } = null!;
    public Choice<Pull> SelectedPull { get; private set; } = null!;
    public Choice<Speed> SelectedSpeed { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioA1 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioA1Name { get; private set; } = null!;
    public Choice<PinType2> SelectedPinType2 { get; private set; } = null!;
    public Choice<OutputType2> SelectedOutputType2 { get; private set; } = null!;
    public Choice<DefaultState2> SelectedDefaultState2 { get; private set; } = null!;
    public Choice<Pull2> SelectedPull2 { get; private set; } = null!;
    public Choice<Speed2> SelectedSpeed2 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioA2 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioA2Name { get; private set; } = null!;
    public Choice<PinType3> SelectedPinType3 { get; private set; } = null!;
    public Choice<OutputType3> SelectedOutputType3 { get; private set; } = null!;
    public Choice<DefaultState3> SelectedDefaultState3 { get; private set; } = null!;
    public Choice<Pull3> SelectedPull3 { get; private set; } = null!;
    public Choice<Speed3> SelectedSpeed3 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioA3 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioA3Name { get; private set; } = null!;
    public Choice<PinType4> SelectedPinType4 { get; private set; } = null!;
    public Choice<OutputType4> SelectedOutputType4 { get; private set; } = null!;
    public Choice<DefaultState4> SelectedDefaultState4 { get; private set; } = null!;
    public Choice<Pull4> SelectedPull4 { get; private set; } = null!;
    public Choice<Speed4> SelectedSpeed4 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioA4 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioA4Name { get; private set; } = null!;
    public Choice<PinType5> SelectedPinType5 { get; private set; } = null!;
    public Choice<OutputType5> SelectedOutputType5 { get; private set; } = null!;
    public Choice<DefaultState5> SelectedDefaultState5 { get; private set; } = null!;
    public Choice<Pull5> SelectedPull5 { get; private set; } = null!;
    public Choice<Speed5> SelectedSpeed5 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioA5 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioA5Name { get; private set; } = null!;
    public Choice<PinType6> SelectedPinType6 { get; private set; } = null!;
    public Choice<OutputType6> SelectedOutputType6 { get; private set; } = null!;
    public Choice<DefaultState6> SelectedDefaultState6 { get; private set; } = null!;
    public Choice<Pull6> SelectedPull6 { get; private set; } = null!;
    public Choice<Speed6> SelectedSpeed6 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioA6 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioA6Name { get; private set; } = null!;
    public Choice<PinType7> SelectedPinType7 { get; private set; } = null!;
    public Choice<OutputType7> SelectedOutputType7 { get; private set; } = null!;
    public Choice<DefaultState7> SelectedDefaultState7 { get; private set; } = null!;
    public Choice<Pull7> SelectedPull7 { get; private set; } = null!;
    public Choice<Speed7> SelectedSpeed7 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioA7 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioA7Name { get; private set; } = null!;
    public Choice<PinType8> SelectedPinType8 { get; private set; } = null!;
    public Choice<OutputType8> SelectedOutputType8 { get; private set; } = null!;
    public Choice<DefaultState8> SelectedDefaultState8 { get; private set; } = null!;
    public Choice<Pull8> SelectedPull8 { get; private set; } = null!;
    public Choice<Speed8> SelectedSpeed8 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioA8 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioA8Name { get; private set; } = null!;
    public Choice<PinType9> SelectedPinType9 { get; private set; } = null!;
    public Choice<OutputType9> SelectedOutputType9 { get; private set; } = null!;
    public Choice<DefaultState9> SelectedDefaultState9 { get; private set; } = null!;
    public Choice<Pull9> SelectedPull9 { get; private set; } = null!;
    public Choice<Speed9> SelectedSpeed9 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioA9 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioA9Name { get; private set; } = null!;
    public Choice<PinType10> SelectedPinType10 { get; private set; } = null!;
    public Choice<OutputType10> SelectedOutputType10 { get; private set; } = null!;
    public Choice<DefaultState10> SelectedDefaultState10 { get; private set; } = null!;
    public Choice<Pull10> SelectedPull10 { get; private set; } = null!;
    public Choice<Speed10> SelectedSpeed10 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioA10 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioA10Name { get; private set; } = null!;
    public Choice<PinType11> SelectedPinType11 { get; private set; } = null!;
    public Choice<OutputType11> SelectedOutputType11 { get; private set; } = null!;
    public Choice<DefaultState11> SelectedDefaultState11 { get; private set; } = null!;
    public Choice<Pull11> SelectedPull11 { get; private set; } = null!;
    public Choice<Speed11> SelectedSpeed11 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioA11 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioA11Name { get; private set; } = null!;
    public Choice<PinType12> SelectedPinType12 { get; private set; } = null!;
    public Choice<OutputType12> SelectedOutputType12 { get; private set; } = null!;
    public Choice<DefaultState12> SelectedDefaultState12 { get; private set; } = null!;
    public Choice<Pull12> SelectedPull12 { get; private set; } = null!;
    public Choice<Speed12> SelectedSpeed12 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioA12 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioA12Name { get; private set; } = null!;
    public Choice<PinType13> SelectedPinType13 { get; private set; } = null!;
    public Choice<OutputType13> SelectedOutputType13 { get; private set; } = null!;
    public Choice<DefaultState13> SelectedDefaultState13 { get; private set; } = null!;
    public Choice<Pull13> SelectedPull13 { get; private set; } = null!;
    public Choice<Speed13> SelectedSpeed13 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioA15 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioA15Name { get; private set; } = null!;
    public Choice<PinType14> SelectedPinType14 { get; private set; } = null!;
    public Choice<OutputType14> SelectedOutputType14 { get; private set; } = null!;
    public Choice<DefaultState14> SelectedDefaultState14 { get; private set; } = null!;
    public Choice<Pull14> SelectedPull14 { get; private set; } = null!;
    public Choice<Speed14> SelectedSpeed14 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioB0 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioB0Name { get; private set; } = null!;
    public Choice<PinType15> SelectedPinType15 { get; private set; } = null!;
    public Choice<OutputType15> SelectedOutputType15 { get; private set; } = null!;
    public Choice<DefaultState15> SelectedDefaultState15 { get; private set; } = null!;
    public Choice<Pull15> SelectedPull15 { get; private set; } = null!;
    public Choice<Speed15> SelectedSpeed15 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioB1 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioB1Name { get; private set; } = null!;
    public Choice<PinType16> SelectedPinType16 { get; private set; } = null!;
    public Choice<OutputType16> SelectedOutputType16 { get; private set; } = null!;
    public Choice<DefaultState16> SelectedDefaultState16 { get; private set; } = null!;
    public Choice<Pull16> SelectedPull16 { get; private set; } = null!;
    public Choice<Speed16> SelectedSpeed16 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioB2 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioB2Name { get; private set; } = null!;
    public Choice<PinType17> SelectedPinType17 { get; private set; } = null!;
    public Choice<OutputType17> SelectedOutputType17 { get; private set; } = null!;
    public Choice<DefaultState17> SelectedDefaultState17 { get; private set; } = null!;
    public Choice<Pull17> SelectedPull17 { get; private set; } = null!;
    public Choice<Speed17> SelectedSpeed17 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioB3 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioB3Name { get; private set; } = null!;
    public Choice<PinType18> SelectedPinType18 { get; private set; } = null!;
    public Choice<OutputType18> SelectedOutputType18 { get; private set; } = null!;
    public Choice<DefaultState18> SelectedDefaultState18 { get; private set; } = null!;
    public Choice<Pull18> SelectedPull18 { get; private set; } = null!;
    public Choice<Speed18> SelectedSpeed18 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioB4 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioB4Name { get; private set; } = null!;
    public Choice<PinType19> SelectedPinType19 { get; private set; } = null!;
    public Choice<OutputType19> SelectedOutputType19 { get; private set; } = null!;
    public Choice<DefaultState19> SelectedDefaultState19 { get; private set; } = null!;
    public Choice<Pull19> SelectedPull19 { get; private set; } = null!;
    public Choice<Speed19> SelectedSpeed19 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioB5 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioB5Name { get; private set; } = null!;
    public Choice<PinType20> SelectedPinType20 { get; private set; } = null!;
    public Choice<OutputType20> SelectedOutputType20 { get; private set; } = null!;
    public Choice<DefaultState20> SelectedDefaultState20 { get; private set; } = null!;
    public Choice<Pull20> SelectedPull20 { get; private set; } = null!;
    public Choice<Speed20> SelectedSpeed20 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioB6 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioB6Name { get; private set; } = null!;
    public Choice<PinType21> SelectedPinType21 { get; private set; } = null!;
    public Choice<OutputType21> SelectedOutputType21 { get; private set; } = null!;
    public Choice<DefaultState21> SelectedDefaultState21 { get; private set; } = null!;
    public Choice<Pull21> SelectedPull21 { get; private set; } = null!;
    public Choice<Speed21> SelectedSpeed21 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioB7 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioB7Name { get; private set; } = null!;
    public Choice<PinType22> SelectedPinType22 { get; private set; } = null!;
    public Choice<OutputType22> SelectedOutputType22 { get; private set; } = null!;
    public Choice<DefaultState22> SelectedDefaultState22 { get; private set; } = null!;
    public Choice<Pull22> SelectedPull22 { get; private set; } = null!;
    public Choice<Speed22> SelectedSpeed22 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioB8 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioB8Name { get; private set; } = null!;
    public Choice<PinType23> SelectedPinType23 { get; private set; } = null!;
    public Choice<OutputType23> SelectedOutputType23 { get; private set; } = null!;
    public Choice<DefaultState23> SelectedDefaultState23 { get; private set; } = null!;
    public Choice<Pull23> SelectedPull23 { get; private set; } = null!;
    public Choice<Speed23> SelectedSpeed23 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioB9 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioB9Name { get; private set; } = null!;
    public Choice<PinType24> SelectedPinType24 { get; private set; } = null!;
    public Choice<OutputType24> SelectedOutputType24 { get; private set; } = null!;
    public Choice<DefaultState24> SelectedDefaultState24 { get; private set; } = null!;
    public Choice<Pull24> SelectedPull24 { get; private set; } = null!;
    public Choice<Speed24> SelectedSpeed24 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioB10 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioB10Name { get; private set; } = null!;
    public Choice<PinType25> SelectedPinType25 { get; private set; } = null!;
    public Choice<OutputType25> SelectedOutputType25 { get; private set; } = null!;
    public Choice<DefaultState25> SelectedDefaultState25 { get; private set; } = null!;
    public Choice<Pull25> SelectedPull25 { get; private set; } = null!;
    public Choice<Speed25> SelectedSpeed25 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioB12 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioB12Name { get; private set; } = null!;
    public Choice<PinType26> SelectedPinType26 { get; private set; } = null!;
    public Choice<OutputType26> SelectedOutputType26 { get; private set; } = null!;
    public Choice<DefaultState26> SelectedDefaultState26 { get; private set; } = null!;
    public Choice<Pull26> SelectedPull26 { get; private set; } = null!;
    public Choice<Speed26> SelectedSpeed26 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioB13 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioB13Name { get; private set; } = null!;
    public Choice<PinType27> SelectedPinType27 { get; private set; } = null!;
    public Choice<OutputType27> SelectedOutputType27 { get; private set; } = null!;
    public Choice<DefaultState27> SelectedDefaultState27 { get; private set; } = null!;
    public Choice<Pull27> SelectedPull27 { get; private set; } = null!;
    public Choice<Speed27> SelectedSpeed27 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioB14 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioB14Name { get; private set; } = null!;
    public Choice<PinType28> SelectedPinType28 { get; private set; } = null!;
    public Choice<OutputType28> SelectedOutputType28 { get; private set; } = null!;
    public Choice<DefaultState28> SelectedDefaultState28 { get; private set; } = null!;
    public Choice<Pull28> SelectedPull28 { get; private set; } = null!;
    public Choice<Speed28> SelectedSpeed28 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioB15 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioB15Name { get; private set; } = null!;
    public Choice<PinType29> SelectedPinType29 { get; private set; } = null!;
    public Choice<OutputType29> SelectedOutputType29 { get; private set; } = null!;
    public Choice<DefaultState29> SelectedDefaultState29 { get; private set; } = null!;
    public Choice<Pull29> SelectedPull29 { get; private set; } = null!;
    public Choice<Speed29> SelectedSpeed29 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioC13 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioC13Name { get; private set; } = null!;
    public Choice<PinType30> SelectedPinType30 { get; private set; } = null!;
    public Choice<OutputType30> SelectedOutputType30 { get; private set; } = null!;
    public Choice<DefaultState30> SelectedDefaultState30 { get; private set; } = null!;
    public Choice<Pull30> SelectedPull30 { get; private set; } = null!;
    public Choice<Speed30> SelectedSpeed30 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioC14 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioC14Name { get; private set; } = null!;
    public Choice<PinType31> SelectedPinType31 { get; private set; } = null!;
    public Choice<OutputType31> SelectedOutputType31 { get; private set; } = null!;
    public Choice<DefaultState31> SelectedDefaultState31 { get; private set; } = null!;
    public Choice<Pull31> SelectedPull31 { get; private set; } = null!;
    public Choice<Speed31> SelectedSpeed31 { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpioC15 { get; private set; } = null!;
    public Config<string> Stm32f411minimumGpioC15Name { get; private set; } = null!;
    public Choice<PinType32> SelectedPinType32 { get; private set; } = null!;
    public Choice<OutputType32> SelectedOutputType32 { get; private set; } = null!;
    public Choice<DefaultState32> SelectedDefaultState32 { get; private set; } = null!;
    public Choice<Pull32> SelectedPull32 { get; private set; } = null!;
    public Choice<Speed32> SelectedSpeed32 { get; private set; } = null!;

    internal Stm32f411MinimumGpioMenu()
    {
        Stm32f411minimumGpioA0 = this.Config<bool>("STM32F411MINIMUM_GPIO_A0")
            .Prompt("enable pin A0")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_A0 device node.");

        if (Stm32f411minimumGpioA0.Value)
        {
            Stm32f411minimumGpioA0Name = this.Config<string>("STM32F411MINIMUM_GPIO_A0_NAME")
                .Prompt("Pin name")
                .Default("gpio_a0")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType = this.Choice<PinType>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType.Out);

                choice.Option(PinType.Out, "STM32F411MINIMUM_GPIO_A0_OUT", "output");

                choice.Option(PinType.In, "STM32F411MINIMUM_GPIO_A0_IN", "input");

                choice.Option(PinType.Int, "STM32F411MINIMUM_GPIO_A0_INT", "interrupt");
            });

            if (SelectedPinType.Is(PinType.Out))
            {
                SelectedOutputType = this.Choice<OutputType>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType.Od);

                    choice.Option(OutputType.Od, "STM32F411MINIMUM_GPIO_A0_OUT_OD", "open drain");

                    choice.Option(OutputType.Pp, "STM32F411MINIMUM_GPIO_A0_OUT_PP", "push pull");
                });

                SelectedDefaultState = this.Choice<DefaultState>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState.Set);

                    choice.Option(DefaultState.Set, "STM32F411MINIMUM_GPIO_A0_OUT_SET", "set");

                    choice.Option(DefaultState.Clear, "STM32F411MINIMUM_GPIO_A0_OUT_CLEAR", "clear");
                });
            }

            SelectedPull = this.Choice<Pull>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull.Up);

                choice.Option(Pull.Up, "STM32F411MINIMUM_GPIO_A0_PULL_UP", "pull up");

                choice.Option(Pull.Down, "STM32F411MINIMUM_GPIO_A0_PULL_DOWN", "pull down");

                choice.Option(Pull.Float, "STM32F411MINIMUM_GPIO_A0_PULL_FLOAT", "float");
            });

            SelectedSpeed = this.Choice<Speed>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed.Value2MHz);

                choice.Option(Speed.Value2MHz, "STM32F411MINIMUM_GPIO_A0_SPEED_2MHz", "2MHz");

                choice.Option(Speed.Value25MHz, "STM32F411MINIMUM_GPIO_A0_SPEED_25MHz", "25MHz");

                choice.Option(Speed.Value50MHz, "STM32F411MINIMUM_GPIO_A0_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioA1 = this.Config<bool>("STM32F411MINIMUM_GPIO_A1")
            .Prompt("enable pin A1")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_A1 device node.");

        if (Stm32f411minimumGpioA1.Value)
        {
            Stm32f411minimumGpioA1Name = this.Config<string>("STM32F411MINIMUM_GPIO_A1_NAME")
                .Prompt("Pin name")
                .Default("gpio_a1")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType2 = this.Choice<PinType2>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType2.Out);

                choice.Option(PinType2.Out, "STM32F411MINIMUM_GPIO_A1_OUT", "output");

                choice.Option(PinType2.In, "STM32F411MINIMUM_GPIO_A1_IN", "input");

                choice.Option(PinType2.Int, "STM32F411MINIMUM_GPIO_A1_INT", "interrupt");
            });

            if (SelectedPinType2.Is(PinType2.Out))
            {
                SelectedOutputType2 = this.Choice<OutputType2>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType2.Od);

                    choice.Option(OutputType2.Od, "STM32F411MINIMUM_GPIO_A1_OUT_OD", "open drain");

                    choice.Option(OutputType2.Pp, "STM32F411MINIMUM_GPIO_A1_OUT_PP", "push pull");
                });

                SelectedDefaultState2 = this.Choice<DefaultState2>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState2.Set);

                    choice.Option(DefaultState2.Set, "STM32F411MINIMUM_GPIO_A1_OUT_SET", "set");

                    choice.Option(DefaultState2.Clear, "STM32F411MINIMUM_GPIO_A1_OUT_CLEAR", "clear");
                });
            }

            SelectedPull2 = this.Choice<Pull2>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull2.Up);

                choice.Option(Pull2.Up, "STM32F411MINIMUM_GPIO_A1_PULL_UP", "pull up");

                choice.Option(Pull2.Down, "STM32F411MINIMUM_GPIO_A1_PULL_DOWN", "pull down");

                choice.Option(Pull2.Float, "STM32F411MINIMUM_GPIO_A1_PULL_FLOAT", "float");
            });

            SelectedSpeed2 = this.Choice<Speed2>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed2.Value2MHz);

                choice.Option(Speed2.Value2MHz, "STM32F411MINIMUM_GPIO_A1_SPEED_2MHz", "2MHz");

                choice.Option(Speed2.Value25MHz, "STM32F411MINIMUM_GPIO_A1_SPEED_25MHz", "25MHz");

                choice.Option(Speed2.Value50MHz, "STM32F411MINIMUM_GPIO_A1_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioA2 = this.Config<bool>("STM32F411MINIMUM_GPIO_A2")
            .Prompt("enable pin A2")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_A2 device node.");

        if (Stm32f411minimumGpioA2.Value)
        {
            Stm32f411minimumGpioA2Name = this.Config<string>("STM32F411MINIMUM_GPIO_A2_NAME")
                .Prompt("Pin name")
                .Default("gpio_a2")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType3 = this.Choice<PinType3>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType3.Out);

                choice.Option(PinType3.Out, "STM32F411MINIMUM_GPIO_A2_OUT", "output");

                choice.Option(PinType3.In, "STM32F411MINIMUM_GPIO_A2_IN", "input");

                choice.Option(PinType3.Int, "STM32F411MINIMUM_GPIO_A2_INT", "interrupt");
            });

            if (SelectedPinType3.Is(PinType3.Out))
            {
                SelectedOutputType3 = this.Choice<OutputType3>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType3.Od);

                    choice.Option(OutputType3.Od, "STM32F411MINIMUM_GPIO_A2_OUT_OD", "open drain");

                    choice.Option(OutputType3.Pp, "STM32F411MINIMUM_GPIO_A2_OUT_PP", "push pull");
                });

                SelectedDefaultState3 = this.Choice<DefaultState3>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState3.Set);

                    choice.Option(DefaultState3.Set, "STM32F411MINIMUM_GPIO_A2_OUT_SET", "set");

                    choice.Option(DefaultState3.Clear, "STM32F411MINIMUM_GPIO_A2_OUT_CLEAR", "clear");
                });
            }

            SelectedPull3 = this.Choice<Pull3>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull3.Up);

                choice.Option(Pull3.Up, "STM32F411MINIMUM_GPIO_A2_PULL_UP", "pull up");

                choice.Option(Pull3.Down, "STM32F411MINIMUM_GPIO_A2_PULL_DOWN", "pull down");

                choice.Option(Pull3.Float, "STM32F411MINIMUM_GPIO_A2_PULL_FLOAT", "float");
            });

            SelectedSpeed3 = this.Choice<Speed3>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed3.Value2MHz);

                choice.Option(Speed3.Value2MHz, "STM32F411MINIMUM_GPIO_A2_SPEED_2MHz", "2MHz");

                choice.Option(Speed3.Value25MHz, "STM32F411MINIMUM_GPIO_A2_SPEED_25MHz", "25MHz");

                choice.Option(Speed3.Value50MHz, "STM32F411MINIMUM_GPIO_A2_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioA3 = this.Config<bool>("STM32F411MINIMUM_GPIO_A3")
            .Prompt("enable pin A3")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_A3 device node.");

        if (Stm32f411minimumGpioA3.Value)
        {
            Stm32f411minimumGpioA3Name = this.Config<string>("STM32F411MINIMUM_GPIO_A3_NAME")
                .Prompt("Pin name")
                .Default("gpio_a3")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType4 = this.Choice<PinType4>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType4.Out);

                choice.Option(PinType4.Out, "STM32F411MINIMUM_GPIO_A3_OUT", "output");

                choice.Option(PinType4.In, "STM32F411MINIMUM_GPIO_A3_IN", "input");

                choice.Option(PinType4.Int, "STM32F411MINIMUM_GPIO_A3_INT", "interrupt");
            });

            if (SelectedPinType4.Is(PinType4.Out))
            {
                SelectedOutputType4 = this.Choice<OutputType4>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType4.Od);

                    choice.Option(OutputType4.Od, "STM32F411MINIMUM_GPIO_A3_OUT_OD", "open drain");

                    choice.Option(OutputType4.Pp, "STM32F411MINIMUM_GPIO_A3_OUT_PP", "push pull");
                });

                SelectedDefaultState4 = this.Choice<DefaultState4>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState4.Set);

                    choice.Option(DefaultState4.Set, "STM32F411MINIMUM_GPIO_A3_OUT_SET", "set");

                    choice.Option(DefaultState4.Clear, "STM32F411MINIMUM_GPIO_A3_OUT_CLEAR", "clear");
                });
            }

            SelectedPull4 = this.Choice<Pull4>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull4.Up);

                choice.Option(Pull4.Up, "STM32F411MINIMUM_GPIO_A3_PULL_UP", "pull up");

                choice.Option(Pull4.Down, "STM32F411MINIMUM_GPIO_A3_PULL_DOWN", "pull down");

                choice.Option(Pull4.Float, "STM32F411MINIMUM_GPIO_A3_PULL_FLOAT", "float");
            });

            SelectedSpeed4 = this.Choice<Speed4>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed4.Value2MHz);

                choice.Option(Speed4.Value2MHz, "STM32F411MINIMUM_GPIO_A3_SPEED_2MHz", "2MHz");

                choice.Option(Speed4.Value25MHz, "STM32F411MINIMUM_GPIO_A3_SPEED_25MHz", "25MHz");

                choice.Option(Speed4.Value50MHz, "STM32F411MINIMUM_GPIO_A3_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioA4 = this.Config<bool>("STM32F411MINIMUM_GPIO_A4")
            .Prompt("enable pin A4")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_A4 device node.");

        if (Stm32f411minimumGpioA4.Value)
        {
            Stm32f411minimumGpioA4Name = this.Config<string>("STM32F411MINIMUM_GPIO_A4_NAME")
                .Prompt("Pin name")
                .Default("gpio_a4")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType5 = this.Choice<PinType5>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType5.Out);

                choice.Option(PinType5.Out, "STM32F411MINIMUM_GPIO_A4_OUT", "output");

                choice.Option(PinType5.In, "STM32F411MINIMUM_GPIO_A4_IN", "input");

                choice.Option(PinType5.Int, "STM32F411MINIMUM_GPIO_A4_INT", "interrupt");
            });

            if (SelectedPinType5.Is(PinType5.Out))
            {
                SelectedOutputType5 = this.Choice<OutputType5>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType5.Od);

                    choice.Option(OutputType5.Od, "STM32F411MINIMUM_GPIO_A4_OUT_OD", "open drain");

                    choice.Option(OutputType5.Pp, "STM32F411MINIMUM_GPIO_A4_OUT_PP", "push pull");
                });

                SelectedDefaultState5 = this.Choice<DefaultState5>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState5.Set);

                    choice.Option(DefaultState5.Set, "STM32F411MINIMUM_GPIO_A4_OUT_SET", "set");

                    choice.Option(DefaultState5.Clear, "STM32F411MINIMUM_GPIO_A4_OUT_CLEAR", "clear");
                });
            }

            SelectedPull5 = this.Choice<Pull5>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull5.Up);

                choice.Option(Pull5.Up, "STM32F411MINIMUM_GPIO_A4_PULL_UP", "pull up");

                choice.Option(Pull5.Down, "STM32F411MINIMUM_GPIO_A4_PULL_DOWN", "pull down");

                choice.Option(Pull5.Float, "STM32F411MINIMUM_GPIO_A4_PULL_FLOAT", "float");
            });

            SelectedSpeed5 = this.Choice<Speed5>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed5.Value2MHz);

                choice.Option(Speed5.Value2MHz, "STM32F411MINIMUM_GPIO_A4_SPEED_2MHz", "2MHz");

                choice.Option(Speed5.Value25MHz, "STM32F411MINIMUM_GPIO_A4_SPEED_25MHz", "25MHz");

                choice.Option(Speed5.Value50MHz, "STM32F411MINIMUM_GPIO_A4_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioA5 = this.Config<bool>("STM32F411MINIMUM_GPIO_A5")
            .Prompt("enable pin A5")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_A5 device node.");

        if (Stm32f411minimumGpioA5.Value)
        {
            Stm32f411minimumGpioA5Name = this.Config<string>("STM32F411MINIMUM_GPIO_A5_NAME")
                .Prompt("Pin name")
                .Default("gpio_a5")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType6 = this.Choice<PinType6>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType6.Out);

                choice.Option(PinType6.Out, "STM32F411MINIMUM_GPIO_A5_OUT", "output");

                choice.Option(PinType6.In, "STM32F411MINIMUM_GPIO_A5_IN", "input");

                choice.Option(PinType6.Int, "STM32F411MINIMUM_GPIO_A5_INT", "interrupt");
            });

            if (SelectedPinType6.Is(PinType6.Out))
            {
                SelectedOutputType6 = this.Choice<OutputType6>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType6.Od);

                    choice.Option(OutputType6.Od, "STM32F411MINIMUM_GPIO_A5_OUT_OD", "open drain");

                    choice.Option(OutputType6.Pp, "STM32F411MINIMUM_GPIO_A5_OUT_PP", "push pull");
                });

                SelectedDefaultState6 = this.Choice<DefaultState6>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState6.Set);

                    choice.Option(DefaultState6.Set, "STM32F411MINIMUM_GPIO_A5_OUT_SET", "set");

                    choice.Option(DefaultState6.Clear, "STM32F411MINIMUM_GPIO_A5_OUT_CLEAR", "clear");
                });
            }

            SelectedPull6 = this.Choice<Pull6>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull6.Up);

                choice.Option(Pull6.Up, "STM32F411MINIMUM_GPIO_A5_PULL_UP", "pull up");

                choice.Option(Pull6.Down, "STM32F411MINIMUM_GPIO_A5_PULL_DOWN", "pull down");

                choice.Option(Pull6.Float, "STM32F411MINIMUM_GPIO_A5_PULL_FLOAT", "float");
            });

            SelectedSpeed6 = this.Choice<Speed6>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed6.Value2MHz);

                choice.Option(Speed6.Value2MHz, "STM32F411MINIMUM_GPIO_A5_SPEED_2MHz", "2MHz");

                choice.Option(Speed6.Value25MHz, "STM32F411MINIMUM_GPIO_A5_SPEED_25MHz", "25MHz");

                choice.Option(Speed6.Value50MHz, "STM32F411MINIMUM_GPIO_A5_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioA6 = this.Config<bool>("STM32F411MINIMUM_GPIO_A6")
            .Prompt("enable pin A6")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_A6 device node.");

        if (Stm32f411minimumGpioA6.Value)
        {
            Stm32f411minimumGpioA6Name = this.Config<string>("STM32F411MINIMUM_GPIO_A6_NAME")
                .Prompt("Pin name")
                .Default("gpio_a6")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType7 = this.Choice<PinType7>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType7.Out);

                choice.Option(PinType7.Out, "STM32F411MINIMUM_GPIO_A6_OUT", "output");

                choice.Option(PinType7.In, "STM32F411MINIMUM_GPIO_A6_IN", "input");

                choice.Option(PinType7.Int, "STM32F411MINIMUM_GPIO_A6_INT", "interrupt");
            });

            if (SelectedPinType7.Is(PinType7.Out))
            {
                SelectedOutputType7 = this.Choice<OutputType7>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType7.Od);

                    choice.Option(OutputType7.Od, "STM32F411MINIMUM_GPIO_A6_OUT_OD", "open drain");

                    choice.Option(OutputType7.Pp, "STM32F411MINIMUM_GPIO_A6_OUT_PP", "push pull");
                });

                SelectedDefaultState7 = this.Choice<DefaultState7>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState7.Set);

                    choice.Option(DefaultState7.Set, "STM32F411MINIMUM_GPIO_A6_OUT_SET", "set");

                    choice.Option(DefaultState7.Clear, "STM32F411MINIMUM_GPIO_A6_OUT_CLEAR", "clear");
                });
            }

            SelectedPull7 = this.Choice<Pull7>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull7.Up);

                choice.Option(Pull7.Up, "STM32F411MINIMUM_GPIO_A6_PULL_UP", "pull up");

                choice.Option(Pull7.Down, "STM32F411MINIMUM_GPIO_A6_PULL_DOWN", "pull down");

                choice.Option(Pull7.Float, "STM32F411MINIMUM_GPIO_A6_PULL_FLOAT", "float");
            });

            SelectedSpeed7 = this.Choice<Speed7>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed7.Value2MHz);

                choice.Option(Speed7.Value2MHz, "STM32F411MINIMUM_GPIO_A6_SPEED_2MHz", "2MHz");

                choice.Option(Speed7.Value25MHz, "STM32F411MINIMUM_GPIO_A6_SPEED_25MHz", "25MHz");

                choice.Option(Speed7.Value50MHz, "STM32F411MINIMUM_GPIO_A6_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioA7 = this.Config<bool>("STM32F411MINIMUM_GPIO_A7")
            .Prompt("enable pin A7")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_A7 device node.");

        if (Stm32f411minimumGpioA7.Value)
        {
            Stm32f411minimumGpioA7Name = this.Config<string>("STM32F411MINIMUM_GPIO_A7_NAME")
                .Prompt("Pin name")
                .Default("gpio_a7")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType8 = this.Choice<PinType8>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType8.Out);

                choice.Option(PinType8.Out, "STM32F411MINIMUM_GPIO_A7_OUT", "output");

                choice.Option(PinType8.In, "STM32F411MINIMUM_GPIO_A7_IN", "input");

                choice.Option(PinType8.Int, "STM32F411MINIMUM_GPIO_A7_INT", "interrupt");
            });

            if (SelectedPinType8.Is(PinType8.Out))
            {
                SelectedOutputType8 = this.Choice<OutputType8>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType8.Od);

                    choice.Option(OutputType8.Od, "STM32F411MINIMUM_GPIO_A7_OUT_OD", "open drain");

                    choice.Option(OutputType8.Pp, "STM32F411MINIMUM_GPIO_A7_OUT_PP", "push pull");
                });

                SelectedDefaultState8 = this.Choice<DefaultState8>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState8.Set);

                    choice.Option(DefaultState8.Set, "STM32F411MINIMUM_GPIO_A7_OUT_SET", "set");

                    choice.Option(DefaultState8.Clear, "STM32F411MINIMUM_GPIO_A7_OUT_CLEAR", "clear");
                });
            }

            SelectedPull8 = this.Choice<Pull8>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull8.Up);

                choice.Option(Pull8.Up, "STM32F411MINIMUM_GPIO_A7_PULL_UP", "pull up");

                choice.Option(Pull8.Down, "STM32F411MINIMUM_GPIO_A7_PULL_DOWN", "pull down");

                choice.Option(Pull8.Float, "STM32F411MINIMUM_GPIO_A7_PULL_FLOAT", "float");
            });

            SelectedSpeed8 = this.Choice<Speed8>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed8.Value2MHz);

                choice.Option(Speed8.Value2MHz, "STM32F411MINIMUM_GPIO_A7_SPEED_2MHz", "2MHz");

                choice.Option(Speed8.Value25MHz, "STM32F411MINIMUM_GPIO_A7_SPEED_25MHz", "25MHz");

                choice.Option(Speed8.Value50MHz, "STM32F411MINIMUM_GPIO_A7_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioA8 = this.Config<bool>("STM32F411MINIMUM_GPIO_A8")
            .Prompt("enable pin A8")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_A8 device node.");

        if (Stm32f411minimumGpioA8.Value)
        {
            Stm32f411minimumGpioA8Name = this.Config<string>("STM32F411MINIMUM_GPIO_A8_NAME")
                .Prompt("Pin name")
                .Default("gpio_a8")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType9 = this.Choice<PinType9>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType9.Out);

                choice.Option(PinType9.Out, "STM32F411MINIMUM_GPIO_A8_OUT", "output");

                choice.Option(PinType9.In, "STM32F411MINIMUM_GPIO_A8_IN", "input");

                choice.Option(PinType9.Int, "STM32F411MINIMUM_GPIO_A8_INT", "interrupt");
            });

            if (SelectedPinType9.Is(PinType9.Out))
            {
                SelectedOutputType9 = this.Choice<OutputType9>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType9.Od);

                    choice.Option(OutputType9.Od, "STM32F411MINIMUM_GPIO_A8_OUT_OD", "open drain");

                    choice.Option(OutputType9.Pp, "STM32F411MINIMUM_GPIO_A8_OUT_PP", "push pull");
                });

                SelectedDefaultState9 = this.Choice<DefaultState9>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState9.Set);

                    choice.Option(DefaultState9.Set, "STM32F411MINIMUM_GPIO_A8_OUT_SET", "set");

                    choice.Option(DefaultState9.Clear, "STM32F411MINIMUM_GPIO_A8_OUT_CLEAR", "clear");
                });
            }

            SelectedPull9 = this.Choice<Pull9>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull9.Up);

                choice.Option(Pull9.Up, "STM32F411MINIMUM_GPIO_A8_PULL_UP", "pull up");

                choice.Option(Pull9.Down, "STM32F411MINIMUM_GPIO_A8_PULL_DOWN", "pull down");

                choice.Option(Pull9.Float, "STM32F411MINIMUM_GPIO_A8_PULL_FLOAT", "float");
            });

            SelectedSpeed9 = this.Choice<Speed9>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed9.Value2MHz);

                choice.Option(Speed9.Value2MHz, "STM32F411MINIMUM_GPIO_A8_SPEED_2MHz", "2MHz");

                choice.Option(Speed9.Value25MHz, "STM32F411MINIMUM_GPIO_A8_SPEED_25MHz", "25MHz");

                choice.Option(Speed9.Value50MHz, "STM32F411MINIMUM_GPIO_A8_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioA9 = this.Config<bool>("STM32F411MINIMUM_GPIO_A9")
            .Prompt("enable pin A9")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_A9 device node.");

        if (Stm32f411minimumGpioA9.Value)
        {
            Stm32f411minimumGpioA9Name = this.Config<string>("STM32F411MINIMUM_GPIO_A9_NAME")
                .Prompt("Pin name")
                .Default("gpio_a9")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType10 = this.Choice<PinType10>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType10.Out);

                choice.Option(PinType10.Out, "STM32F411MINIMUM_GPIO_A9_OUT", "output");

                choice.Option(PinType10.In, "STM32F411MINIMUM_GPIO_A9_IN", "input");

                choice.Option(PinType10.Int, "STM32F411MINIMUM_GPIO_A9_INT", "interrupt");
            });

            if (SelectedPinType10.Is(PinType10.Out))
            {
                SelectedOutputType10 = this.Choice<OutputType10>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType10.Od);

                    choice.Option(OutputType10.Od, "STM32F411MINIMUM_GPIO_A9_OUT_OD", "open drain");

                    choice.Option(OutputType10.Pp, "STM32F411MINIMUM_GPIO_A9_OUT_PP", "push pull");
                });

                SelectedDefaultState10 = this.Choice<DefaultState10>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState10.Set);

                    choice.Option(DefaultState10.Set, "STM32F411MINIMUM_GPIO_A9_OUT_SET", "set");

                    choice.Option(DefaultState10.Clear, "STM32F411MINIMUM_GPIO_A9_OUT_CLEAR", "clear");
                });
            }

            SelectedPull10 = this.Choice<Pull10>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull10.Up);

                choice.Option(Pull10.Up, "STM32F411MINIMUM_GPIO_A9_PULL_UP", "pull up");

                choice.Option(Pull10.Down, "STM32F411MINIMUM_GPIO_A9_PULL_DOWN", "pull down");

                choice.Option(Pull10.Float, "STM32F411MINIMUM_GPIO_A9_PULL_FLOAT", "float");
            });

            SelectedSpeed10 = this.Choice<Speed10>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed10.Value2MHz);

                choice.Option(Speed10.Value2MHz, "STM32F411MINIMUM_GPIO_A9_SPEED_2MHz", "2MHz");

                choice.Option(Speed10.Value25MHz, "STM32F411MINIMUM_GPIO_A9_SPEED_25MHz", "25MHz");

                choice.Option(Speed10.Value50MHz, "STM32F411MINIMUM_GPIO_A9_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioA10 = this.Config<bool>("STM32F411MINIMUM_GPIO_A10")
            .Prompt("enable pin A10")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_A10 device node.");

        if (Stm32f411minimumGpioA10.Value)
        {
            Stm32f411minimumGpioA10Name = this.Config<string>("STM32F411MINIMUM_GPIO_A10_NAME")
                .Prompt("Pin name")
                .Default("gpio_a10")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType11 = this.Choice<PinType11>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType11.Out);

                choice.Option(PinType11.Out, "STM32F411MINIMUM_GPIO_A10_OUT", "output");

                choice.Option(PinType11.In, "STM32F411MINIMUM_GPIO_A10_IN", "input");

                choice.Option(PinType11.Int, "STM32F411MINIMUM_GPIO_A10_INT", "interrupt");
            });

            if (SelectedPinType11.Is(PinType11.Out))
            {
                SelectedOutputType11 = this.Choice<OutputType11>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType11.Od);

                    choice.Option(OutputType11.Od, "STM32F411MINIMUM_GPIO_A10_OUT_OD", "open drain");

                    choice.Option(OutputType11.Pp, "STM32F411MINIMUM_GPIO_A10_OUT_PP", "push pull");
                });

                SelectedDefaultState11 = this.Choice<DefaultState11>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState11.Set);

                    choice.Option(DefaultState11.Set, "STM32F411MINIMUM_GPIO_A10_OUT_SET", "set");

                    choice.Option(DefaultState11.Clear, "STM32F411MINIMUM_GPIO_A10_OUT_CLEAR", "clear");
                });
            }

            SelectedPull11 = this.Choice<Pull11>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull11.Up);

                choice.Option(Pull11.Up, "STM32F411MINIMUM_GPIO_A10_PULL_UP", "pull up");

                choice.Option(Pull11.Down, "STM32F411MINIMUM_GPIO_A10_PULL_DOWN", "pull down");

                choice.Option(Pull11.Float, "STM32F411MINIMUM_GPIO_A10_PULL_FLOAT", "float");
            });

            SelectedSpeed11 = this.Choice<Speed11>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed11.Value2MHz);

                choice.Option(Speed11.Value2MHz, "STM32F411MINIMUM_GPIO_A10_SPEED_2MHz", "2MHz");

                choice.Option(Speed11.Value25MHz, "STM32F411MINIMUM_GPIO_A10_SPEED_25MHz", "25MHz");

                choice.Option(Speed11.Value50MHz, "STM32F411MINIMUM_GPIO_A10_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioA11 = this.Config<bool>("STM32F411MINIMUM_GPIO_A11")
            .Prompt("enable pin A11")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_A11 device node.");

        if (Stm32f411minimumGpioA11.Value)
        {
            Stm32f411minimumGpioA11Name = this.Config<string>("STM32F411MINIMUM_GPIO_A11_NAME")
                .Prompt("Pin name")
                .Default("gpio_a11")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType12 = this.Choice<PinType12>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType12.Out);

                choice.Option(PinType12.Out, "STM32F411MINIMUM_GPIO_A11_OUT", "output");

                choice.Option(PinType12.In, "STM32F411MINIMUM_GPIO_A11_IN", "input");

                choice.Option(PinType12.Int, "STM32F411MINIMUM_GPIO_A11_INT", "interrupt");
            });

            if (SelectedPinType12.Is(PinType12.Out))
            {
                SelectedOutputType12 = this.Choice<OutputType12>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType12.Od);

                    choice.Option(OutputType12.Od, "STM32F411MINIMUM_GPIO_A11_OUT_OD", "open drain");

                    choice.Option(OutputType12.Pp, "STM32F411MINIMUM_GPIO_A11_OUT_PP", "push pull");
                });

                SelectedDefaultState12 = this.Choice<DefaultState12>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState12.Set);

                    choice.Option(DefaultState12.Set, "STM32F411MINIMUM_GPIO_A11_OUT_SET", "set");

                    choice.Option(DefaultState12.Clear, "STM32F411MINIMUM_GPIO_A11_OUT_CLEAR", "clear");
                });
            }

            SelectedPull12 = this.Choice<Pull12>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull12.Up);

                choice.Option(Pull12.Up, "STM32F411MINIMUM_GPIO_A11_PULL_UP", "pull up");

                choice.Option(Pull12.Down, "STM32F411MINIMUM_GPIO_A11_PULL_DOWN", "pull down");

                choice.Option(Pull12.Float, "STM32F411MINIMUM_GPIO_A11_PULL_FLOAT", "float");
            });

            SelectedSpeed12 = this.Choice<Speed12>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed12.Value2MHz);

                choice.Option(Speed12.Value2MHz, "STM32F411MINIMUM_GPIO_A11_SPEED_2MHz", "2MHz");

                choice.Option(Speed12.Value25MHz, "STM32F411MINIMUM_GPIO_A11_SPEED_25MHz", "25MHz");

                choice.Option(Speed12.Value50MHz, "STM32F411MINIMUM_GPIO_A11_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioA12 = this.Config<bool>("STM32F411MINIMUM_GPIO_A12")
            .Prompt("enable pin A12")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_A12 device node.");

        if (Stm32f411minimumGpioA12.Value)
        {
            Stm32f411minimumGpioA12Name = this.Config<string>("STM32F411MINIMUM_GPIO_A12_NAME")
                .Prompt("Pin name")
                .Default("gpio_a12")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType13 = this.Choice<PinType13>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType13.Out);

                choice.Option(PinType13.Out, "STM32F411MINIMUM_GPIO_A12_OUT", "output");

                choice.Option(PinType13.In, "STM32F411MINIMUM_GPIO_A12_IN", "input");

                choice.Option(PinType13.Int, "STM32F411MINIMUM_GPIO_A12_INT", "interrupt");
            });

            if (SelectedPinType13.Is(PinType13.Out))
            {
                SelectedOutputType13 = this.Choice<OutputType13>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType13.Od);

                    choice.Option(OutputType13.Od, "STM32F411MINIMUM_GPIO_A12_OUT_OD", "open drain");

                    choice.Option(OutputType13.Pp, "STM32F411MINIMUM_GPIO_A12_OUT_PP", "push pull");
                });

                SelectedDefaultState13 = this.Choice<DefaultState13>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState13.Set);

                    choice.Option(DefaultState13.Set, "STM32F411MINIMUM_GPIO_A12_OUT_SET", "set");

                    choice.Option(DefaultState13.Clear, "STM32F411MINIMUM_GPIO_A12_OUT_CLEAR", "clear");
                });
            }

            SelectedPull13 = this.Choice<Pull13>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull13.Up);

                choice.Option(Pull13.Up, "STM32F411MINIMUM_GPIO_A12_PULL_UP", "pull up");

                choice.Option(Pull13.Down, "STM32F411MINIMUM_GPIO_A12_PULL_DOWN", "pull down");

                choice.Option(Pull13.Float, "STM32F411MINIMUM_GPIO_A12_PULL_FLOAT", "float");
            });

            SelectedSpeed13 = this.Choice<Speed13>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed13.Value2MHz);

                choice.Option(Speed13.Value2MHz, "STM32F411MINIMUM_GPIO_A12_SPEED_2MHz", "2MHz");

                choice.Option(Speed13.Value25MHz, "STM32F411MINIMUM_GPIO_A12_SPEED_25MHz", "25MHz");

                choice.Option(Speed13.Value50MHz, "STM32F411MINIMUM_GPIO_A12_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioA15 = this.Config<bool>("STM32F411MINIMUM_GPIO_A15")
            .Prompt("enable pin A15")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_A15 device node.");

        if (Stm32f411minimumGpioA15.Value)
        {
            Stm32f411minimumGpioA15Name = this.Config<string>("STM32F411MINIMUM_GPIO_A15_NAME")
                .Prompt("Pin name")
                .Default("gpio_a15")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType14 = this.Choice<PinType14>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType14.Out);

                choice.Option(PinType14.Out, "STM32F411MINIMUM_GPIO_A15_OUT", "output");

                choice.Option(PinType14.In, "STM32F411MINIMUM_GPIO_A15_IN", "input");

                choice.Option(PinType14.Int, "STM32F411MINIMUM_GPIO_A15_INT", "interrupt");
            });

            if (SelectedPinType14.Is(PinType14.Out))
            {
                SelectedOutputType14 = this.Choice<OutputType14>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType14.Od);

                    choice.Option(OutputType14.Od, "STM32F411MINIMUM_GPIO_A15_OUT_OD", "open drain");

                    choice.Option(OutputType14.Pp, "STM32F411MINIMUM_GPIO_A15_OUT_PP", "push pull");
                });

                SelectedDefaultState14 = this.Choice<DefaultState14>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState14.Set);

                    choice.Option(DefaultState14.Set, "STM32F411MINIMUM_GPIO_A15_OUT_SET", "set");

                    choice.Option(DefaultState14.Clear, "STM32F411MINIMUM_GPIO_A15_OUT_CLEAR", "clear");
                });
            }

            SelectedPull14 = this.Choice<Pull14>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull14.Up);

                choice.Option(Pull14.Up, "STM32F411MINIMUM_GPIO_A15_PULL_UP", "pull up");

                choice.Option(Pull14.Down, "STM32F411MINIMUM_GPIO_A15_PULL_DOWN", "pull down");

                choice.Option(Pull14.Float, "STM32F411MINIMUM_GPIO_A15_PULL_FLOAT", "float");
            });

            SelectedSpeed14 = this.Choice<Speed14>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed14.Value2MHz);

                choice.Option(Speed14.Value2MHz, "STM32F411MINIMUM_GPIO_A15_SPEED_2MHz", "2MHz");

                choice.Option(Speed14.Value25MHz, "STM32F411MINIMUM_GPIO_A15_SPEED_25MHz", "25MHz");

                choice.Option(Speed14.Value50MHz, "STM32F411MINIMUM_GPIO_A15_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioB0 = this.Config<bool>("STM32F411MINIMUM_GPIO_B0")
            .Prompt("enable pin B0")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_B0 device node.");

        if (Stm32f411minimumGpioB0.Value)
        {
            Stm32f411minimumGpioB0Name = this.Config<string>("STM32F411MINIMUM_GPIO_B0_NAME")
                .Prompt("Pin name")
                .Default("gpio_b0")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType15 = this.Choice<PinType15>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType15.Out);

                choice.Option(PinType15.Out, "STM32F411MINIMUM_GPIO_B0_OUT", "output");

                choice.Option(PinType15.In, "STM32F411MINIMUM_GPIO_B0_IN", "input");

                choice.Option(PinType15.Int, "STM32F411MINIMUM_GPIO_B0_INT", "interrupt");
            });

            if (SelectedPinType15.Is(PinType15.Out))
            {
                SelectedOutputType15 = this.Choice<OutputType15>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType15.Od);

                    choice.Option(OutputType15.Od, "STM32F411MINIMUM_GPIO_B0_OUT_OD", "open drain");

                    choice.Option(OutputType15.Pp, "STM32F411MINIMUM_GPIO_B0_OUT_PP", "push pull");
                });

                SelectedDefaultState15 = this.Choice<DefaultState15>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState15.Set);

                    choice.Option(DefaultState15.Set, "STM32F411MINIMUM_GPIO_B0_OUT_SET", "set");

                    choice.Option(DefaultState15.Clear, "STM32F411MINIMUM_GPIO_B0_OUT_CLEAR", "clear");
                });
            }

            SelectedPull15 = this.Choice<Pull15>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull15.Up);

                choice.Option(Pull15.Up, "STM32F411MINIMUM_GPIO_B0_PULL_UP", "pull up");

                choice.Option(Pull15.Down, "STM32F411MINIMUM_GPIO_B0_PULL_DOWN", "pull down");

                choice.Option(Pull15.Float, "STM32F411MINIMUM_GPIO_B0_PULL_FLOAT", "float");
            });

            SelectedSpeed15 = this.Choice<Speed15>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed15.Value2MHz);

                choice.Option(Speed15.Value2MHz, "STM32F411MINIMUM_GPIO_B0_SPEED_2MHz", "2MHz");

                choice.Option(Speed15.Value25MHz, "STM32F411MINIMUM_GPIO_B0_SPEED_25MHz", "25MHz");

                choice.Option(Speed15.Value50MHz, "STM32F411MINIMUM_GPIO_B0_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioB1 = this.Config<bool>("STM32F411MINIMUM_GPIO_B1")
            .Prompt("enable pin B1")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_B1 device node.");

        if (Stm32f411minimumGpioB1.Value)
        {
            Stm32f411minimumGpioB1Name = this.Config<string>("STM32F411MINIMUM_GPIO_B1_NAME")
                .Prompt("Pin name")
                .Default("gpio_b1")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType16 = this.Choice<PinType16>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType16.Out);

                choice.Option(PinType16.Out, "STM32F411MINIMUM_GPIO_B1_OUT", "output");

                choice.Option(PinType16.In, "STM32F411MINIMUM_GPIO_B1_IN", "input");

                choice.Option(PinType16.Int, "STM32F411MINIMUM_GPIO_B1_INT", "interrupt");
            });

            if (SelectedPinType16.Is(PinType16.Out))
            {
                SelectedOutputType16 = this.Choice<OutputType16>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType16.Od);

                    choice.Option(OutputType16.Od, "STM32F411MINIMUM_GPIO_B1_OUT_OD", "open drain");

                    choice.Option(OutputType16.Pp, "STM32F411MINIMUM_GPIO_B1_OUT_PP", "push pull");
                });

                SelectedDefaultState16 = this.Choice<DefaultState16>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState16.Set);

                    choice.Option(DefaultState16.Set, "STM32F411MINIMUM_GPIO_B1_OUT_SET", "set");

                    choice.Option(DefaultState16.Clear, "STM32F411MINIMUM_GPIO_B1_OUT_CLEAR", "clear");
                });
            }

            SelectedPull16 = this.Choice<Pull16>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull16.Up);

                choice.Option(Pull16.Up, "STM32F411MINIMUM_GPIO_B1_PULL_UP", "pull up");

                choice.Option(Pull16.Down, "STM32F411MINIMUM_GPIO_B1_PULL_DOWN", "pull down");

                choice.Option(Pull16.Float, "STM32F411MINIMUM_GPIO_B1_PULL_FLOAT", "float");
            });

            SelectedSpeed16 = this.Choice<Speed16>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed16.Value2MHz);

                choice.Option(Speed16.Value2MHz, "STM32F411MINIMUM_GPIO_B1_SPEED_2MHz", "2MHz");

                choice.Option(Speed16.Value25MHz, "STM32F411MINIMUM_GPIO_B1_SPEED_25MHz", "25MHz");

                choice.Option(Speed16.Value50MHz, "STM32F411MINIMUM_GPIO_B1_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioB2 = this.Config<bool>("STM32F411MINIMUM_GPIO_B2")
            .Prompt("enable pin B2")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_B2 device node.");

        if (Stm32f411minimumGpioB2.Value)
        {
            Stm32f411minimumGpioB2Name = this.Config<string>("STM32F411MINIMUM_GPIO_B2_NAME")
                .Prompt("Pin name")
                .Default("gpio_b2")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType17 = this.Choice<PinType17>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType17.Out);

                choice.Option(PinType17.Out, "STM32F411MINIMUM_GPIO_B2_OUT", "output");

                choice.Option(PinType17.In, "STM32F411MINIMUM_GPIO_B2_IN", "input");

                choice.Option(PinType17.Int, "STM32F411MINIMUM_GPIO_B2_INT", "interrupt");
            });

            if (SelectedPinType17.Is(PinType17.Out))
            {
                SelectedOutputType17 = this.Choice<OutputType17>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType17.Od);

                    choice.Option(OutputType17.Od, "STM32F411MINIMUM_GPIO_B2_OUT_OD", "open drain");

                    choice.Option(OutputType17.Pp, "STM32F411MINIMUM_GPIO_B2_OUT_PP", "push pull");
                });

                SelectedDefaultState17 = this.Choice<DefaultState17>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState17.Set);

                    choice.Option(DefaultState17.Set, "STM32F411MINIMUM_GPIO_B2_OUT_SET", "set");

                    choice.Option(DefaultState17.Clear, "STM32F411MINIMUM_GPIO_B2_OUT_CLEAR", "clear");
                });
            }

            SelectedPull17 = this.Choice<Pull17>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull17.Up);

                choice.Option(Pull17.Up, "STM32F411MINIMUM_GPIO_B2_PULL_UP", "pull up");

                choice.Option(Pull17.Down, "STM32F411MINIMUM_GPIO_B2_PULL_DOWN", "pull down");

                choice.Option(Pull17.Float, "STM32F411MINIMUM_GPIO_B2_PULL_FLOAT", "float");
            });

            SelectedSpeed17 = this.Choice<Speed17>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed17.Value2MHz);

                choice.Option(Speed17.Value2MHz, "STM32F411MINIMUM_GPIO_B2_SPEED_2MHz", "2MHz");

                choice.Option(Speed17.Value25MHz, "STM32F411MINIMUM_GPIO_B2_SPEED_25MHz", "25MHz");

                choice.Option(Speed17.Value50MHz, "STM32F411MINIMUM_GPIO_B2_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioB3 = this.Config<bool>("STM32F411MINIMUM_GPIO_B3")
            .Prompt("enable pin B3")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_B3 device node.");

        if (Stm32f411minimumGpioB3.Value)
        {
            Stm32f411minimumGpioB3Name = this.Config<string>("STM32F411MINIMUM_GPIO_B3_NAME")
                .Prompt("Pin name")
                .Default("gpio_b3")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType18 = this.Choice<PinType18>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType18.Out);

                choice.Option(PinType18.Out, "STM32F411MINIMUM_GPIO_B3_OUT", "output");

                choice.Option(PinType18.In, "STM32F411MINIMUM_GPIO_B3_IN", "input");

                choice.Option(PinType18.Int, "STM32F411MINIMUM_GPIO_B3_INT", "interrupt");
            });

            if (SelectedPinType18.Is(PinType18.Out))
            {
                SelectedOutputType18 = this.Choice<OutputType18>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType18.Od);

                    choice.Option(OutputType18.Od, "STM32F411MINIMUM_GPIO_B3_OUT_OD", "open drain");

                    choice.Option(OutputType18.Pp, "STM32F411MINIMUM_GPIO_B3_OUT_PP", "push pull");
                });

                SelectedDefaultState18 = this.Choice<DefaultState18>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState18.Set);

                    choice.Option(DefaultState18.Set, "STM32F411MINIMUM_GPIO_B3_OUT_SET", "set");

                    choice.Option(DefaultState18.Clear, "STM32F411MINIMUM_GPIO_B3_OUT_CLEAR", "clear");
                });
            }

            SelectedPull18 = this.Choice<Pull18>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull18.Up);

                choice.Option(Pull18.Up, "STM32F411MINIMUM_GPIO_B3_PULL_UP", "pull up");

                choice.Option(Pull18.Down, "STM32F411MINIMUM_GPIO_B3_PULL_DOWN", "pull down");

                choice.Option(Pull18.Float, "STM32F411MINIMUM_GPIO_B3_PULL_FLOAT", "float");
            });

            SelectedSpeed18 = this.Choice<Speed18>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed18.Value2MHz);

                choice.Option(Speed18.Value2MHz, "STM32F411MINIMUM_GPIO_B3_SPEED_2MHz", "2MHz");

                choice.Option(Speed18.Value25MHz, "STM32F411MINIMUM_GPIO_B3_SPEED_25MHz", "25MHz");

                choice.Option(Speed18.Value50MHz, "STM32F411MINIMUM_GPIO_B3_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioB4 = this.Config<bool>("STM32F411MINIMUM_GPIO_B4")
            .Prompt("enable pin B4")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_B4 device node.");

        if (Stm32f411minimumGpioB4.Value)
        {
            Stm32f411minimumGpioB4Name = this.Config<string>("STM32F411MINIMUM_GPIO_B4_NAME")
                .Prompt("Pin name")
                .Default("gpio_b4")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType19 = this.Choice<PinType19>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType19.Out);

                choice.Option(PinType19.Out, "STM32F411MINIMUM_GPIO_B4_OUT", "output");

                choice.Option(PinType19.In, "STM32F411MINIMUM_GPIO_B4_IN", "input");

                choice.Option(PinType19.Int, "STM32F411MINIMUM_GPIO_B4_INT", "interrupt");
            });

            if (SelectedPinType19.Is(PinType19.Out))
            {
                SelectedOutputType19 = this.Choice<OutputType19>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType19.Od);

                    choice.Option(OutputType19.Od, "STM32F411MINIMUM_GPIO_B4_OUT_OD", "open drain");

                    choice.Option(OutputType19.Pp, "STM32F411MINIMUM_GPIO_B4_OUT_PP", "push pull");
                });

                SelectedDefaultState19 = this.Choice<DefaultState19>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState19.Set);

                    choice.Option(DefaultState19.Set, "STM32F411MINIMUM_GPIO_B4_OUT_SET", "set");

                    choice.Option(DefaultState19.Clear, "STM32F411MINIMUM_GPIO_B4_OUT_CLEAR", "clear");
                });
            }

            SelectedPull19 = this.Choice<Pull19>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull19.Up);

                choice.Option(Pull19.Up, "STM32F411MINIMUM_GPIO_B4_PULL_UP", "pull up");

                choice.Option(Pull19.Down, "STM32F411MINIMUM_GPIO_B4_PULL_DOWN", "pull down");

                choice.Option(Pull19.Float, "STM32F411MINIMUM_GPIO_B4_PULL_FLOAT", "float");
            });

            SelectedSpeed19 = this.Choice<Speed19>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed19.Value2MHz);

                choice.Option(Speed19.Value2MHz, "STM32F411MINIMUM_GPIO_B4_SPEED_2MHz", "2MHz");

                choice.Option(Speed19.Value25MHz, "STM32F411MINIMUM_GPIO_B4_SPEED_25MHz", "25MHz");

                choice.Option(Speed19.Value50MHz, "STM32F411MINIMUM_GPIO_B4_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioB5 = this.Config<bool>("STM32F411MINIMUM_GPIO_B5")
            .Prompt("enable pin B5")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_B5 device node.");

        if (Stm32f411minimumGpioB5.Value)
        {
            Stm32f411minimumGpioB5Name = this.Config<string>("STM32F411MINIMUM_GPIO_B5_NAME")
                .Prompt("Pin name")
                .Default("gpio_b5")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType20 = this.Choice<PinType20>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType20.Out);

                choice.Option(PinType20.Out, "STM32F411MINIMUM_GPIO_B5_OUT", "output");

                choice.Option(PinType20.In, "STM32F411MINIMUM_GPIO_B5_IN", "input");

                choice.Option(PinType20.Int, "STM32F411MINIMUM_GPIO_B5_INT", "interrupt");
            });

            if (SelectedPinType20.Is(PinType20.Out))
            {
                SelectedOutputType20 = this.Choice<OutputType20>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType20.Od);

                    choice.Option(OutputType20.Od, "STM32F411MINIMUM_GPIO_B5_OUT_OD", "open drain");

                    choice.Option(OutputType20.Pp, "STM32F411MINIMUM_GPIO_B5_OUT_PP", "push pull");
                });

                SelectedDefaultState20 = this.Choice<DefaultState20>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState20.Set);

                    choice.Option(DefaultState20.Set, "STM32F411MINIMUM_GPIO_B5_OUT_SET", "set");

                    choice.Option(DefaultState20.Clear, "STM32F411MINIMUM_GPIO_B5_OUT_CLEAR", "clear");
                });
            }

            SelectedPull20 = this.Choice<Pull20>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull20.Up);

                choice.Option(Pull20.Up, "STM32F411MINIMUM_GPIO_B5_PULL_UP", "pull up");

                choice.Option(Pull20.Down, "STM32F411MINIMUM_GPIO_B5_PULL_DOWN", "pull down");

                choice.Option(Pull20.Float, "STM32F411MINIMUM_GPIO_B5_PULL_FLOAT", "float");
            });

            SelectedSpeed20 = this.Choice<Speed20>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed20.Value2MHz);

                choice.Option(Speed20.Value2MHz, "STM32F411MINIMUM_GPIO_B5_SPEED_2MHz", "2MHz");

                choice.Option(Speed20.Value25MHz, "STM32F411MINIMUM_GPIO_B5_SPEED_25MHz", "25MHz");

                choice.Option(Speed20.Value50MHz, "STM32F411MINIMUM_GPIO_B5_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioB6 = this.Config<bool>("STM32F411MINIMUM_GPIO_B6")
            .Prompt("enable pin B6")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_B6 device node.");

        if (Stm32f411minimumGpioB6.Value)
        {
            Stm32f411minimumGpioB6Name = this.Config<string>("STM32F411MINIMUM_GPIO_B6_NAME")
                .Prompt("Pin name")
                .Default("gpio_b6")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType21 = this.Choice<PinType21>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType21.Out);

                choice.Option(PinType21.Out, "STM32F411MINIMUM_GPIO_B6_OUT", "output");

                choice.Option(PinType21.In, "STM32F411MINIMUM_GPIO_B6_IN", "input");

                choice.Option(PinType21.Int, "STM32F411MINIMUM_GPIO_B6_INT", "interrupt");
            });

            if (SelectedPinType21.Is(PinType21.Out))
            {
                SelectedOutputType21 = this.Choice<OutputType21>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType21.Od);

                    choice.Option(OutputType21.Od, "STM32F411MINIMUM_GPIO_B6_OUT_OD", "open drain");

                    choice.Option(OutputType21.Pp, "STM32F411MINIMUM_GPIO_B6_OUT_PP", "push pull");
                });

                SelectedDefaultState21 = this.Choice<DefaultState21>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState21.Set);

                    choice.Option(DefaultState21.Set, "STM32F411MINIMUM_GPIO_B6_OUT_SET", "set");

                    choice.Option(DefaultState21.Clear, "STM32F411MINIMUM_GPIO_B6_OUT_CLEAR", "clear");
                });
            }

            SelectedPull21 = this.Choice<Pull21>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull21.Up);

                choice.Option(Pull21.Up, "STM32F411MINIMUM_GPIO_B6_PULL_UP", "pull up");

                choice.Option(Pull21.Down, "STM32F411MINIMUM_GPIO_B6_PULL_DOWN", "pull down");

                choice.Option(Pull21.Float, "STM32F411MINIMUM_GPIO_B6_PULL_FLOAT", "float");
            });

            SelectedSpeed21 = this.Choice<Speed21>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed21.Value2MHz);

                choice.Option(Speed21.Value2MHz, "STM32F411MINIMUM_GPIO_B6_SPEED_2MHz", "2MHz");

                choice.Option(Speed21.Value25MHz, "STM32F411MINIMUM_GPIO_B6_SPEED_25MHz", "25MHz");

                choice.Option(Speed21.Value50MHz, "STM32F411MINIMUM_GPIO_B6_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioB7 = this.Config<bool>("STM32F411MINIMUM_GPIO_B7")
            .Prompt("enable pin B7")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_B7 device node.");

        if (Stm32f411minimumGpioB7.Value)
        {
            Stm32f411minimumGpioB7Name = this.Config<string>("STM32F411MINIMUM_GPIO_B7_NAME")
                .Prompt("Pin name")
                .Default("gpio_b7")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType22 = this.Choice<PinType22>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType22.Out);

                choice.Option(PinType22.Out, "STM32F411MINIMUM_GPIO_B7_OUT", "output");

                choice.Option(PinType22.In, "STM32F411MINIMUM_GPIO_B7_IN", "input");

                choice.Option(PinType22.Int, "STM32F411MINIMUM_GPIO_B7_INT", "interrupt");
            });

            if (SelectedPinType22.Is(PinType22.Out))
            {
                SelectedOutputType22 = this.Choice<OutputType22>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType22.Od);

                    choice.Option(OutputType22.Od, "STM32F411MINIMUM_GPIO_B7_OUT_OD", "open drain");

                    choice.Option(OutputType22.Pp, "STM32F411MINIMUM_GPIO_B7_OUT_PP", "push pull");
                });

                SelectedDefaultState22 = this.Choice<DefaultState22>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState22.Set);

                    choice.Option(DefaultState22.Set, "STM32F411MINIMUM_GPIO_B7_OUT_SET", "set");

                    choice.Option(DefaultState22.Clear, "STM32F411MINIMUM_GPIO_B7_OUT_CLEAR", "clear");
                });
            }

            SelectedPull22 = this.Choice<Pull22>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull22.Up);

                choice.Option(Pull22.Up, "STM32F411MINIMUM_GPIO_B7_PULL_UP", "pull up");

                choice.Option(Pull22.Down, "STM32F411MINIMUM_GPIO_B7_PULL_DOWN", "pull down");

                choice.Option(Pull22.Float, "STM32F411MINIMUM_GPIO_B7_PULL_FLOAT", "float");
            });

            SelectedSpeed22 = this.Choice<Speed22>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed22.Value2MHz);

                choice.Option(Speed22.Value2MHz, "STM32F411MINIMUM_GPIO_B7_SPEED_2MHz", "2MHz");

                choice.Option(Speed22.Value25MHz, "STM32F411MINIMUM_GPIO_B7_SPEED_25MHz", "25MHz");

                choice.Option(Speed22.Value50MHz, "STM32F411MINIMUM_GPIO_B7_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioB8 = this.Config<bool>("STM32F411MINIMUM_GPIO_B8")
            .Prompt("enable pin B8")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_B8 device node.");

        if (Stm32f411minimumGpioB8.Value)
        {
            Stm32f411minimumGpioB8Name = this.Config<string>("STM32F411MINIMUM_GPIO_B8_NAME")
                .Prompt("Pin name")
                .Default("gpio_b8")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType23 = this.Choice<PinType23>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType23.Out);

                choice.Option(PinType23.Out, "STM32F411MINIMUM_GPIO_B8_OUT", "output");

                choice.Option(PinType23.In, "STM32F411MINIMUM_GPIO_B8_IN", "input");

                choice.Option(PinType23.Int, "STM32F411MINIMUM_GPIO_B8_INT", "interrupt");
            });

            if (SelectedPinType23.Is(PinType23.Out))
            {
                SelectedOutputType23 = this.Choice<OutputType23>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType23.Od);

                    choice.Option(OutputType23.Od, "STM32F411MINIMUM_GPIO_B8_OUT_OD", "open drain");

                    choice.Option(OutputType23.Pp, "STM32F411MINIMUM_GPIO_B8_OUT_PP", "push pull");
                });

                SelectedDefaultState23 = this.Choice<DefaultState23>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState23.Set);

                    choice.Option(DefaultState23.Set, "STM32F411MINIMUM_GPIO_B8_OUT_SET", "set");

                    choice.Option(DefaultState23.Clear, "STM32F411MINIMUM_GPIO_B8_OUT_CLEAR", "clear");
                });
            }

            SelectedPull23 = this.Choice<Pull23>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull23.Up);

                choice.Option(Pull23.Up, "STM32F411MINIMUM_GPIO_B8_PULL_UP", "pull up");

                choice.Option(Pull23.Down, "STM32F411MINIMUM_GPIO_B8_PULL_DOWN", "pull down");

                choice.Option(Pull23.Float, "STM32F411MINIMUM_GPIO_B8_PULL_FLOAT", "float");
            });

            SelectedSpeed23 = this.Choice<Speed23>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed23.Value2MHz);

                choice.Option(Speed23.Value2MHz, "STM32F411MINIMUM_GPIO_B8_SPEED_2MHz", "2MHz");

                choice.Option(Speed23.Value25MHz, "STM32F411MINIMUM_GPIO_B8_SPEED_25MHz", "25MHz");

                choice.Option(Speed23.Value50MHz, "STM32F411MINIMUM_GPIO_B8_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioB9 = this.Config<bool>("STM32F411MINIMUM_GPIO_B9")
            .Prompt("enable pin B9")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_B9 device node.");

        if (Stm32f411minimumGpioB9.Value)
        {
            Stm32f411minimumGpioB9Name = this.Config<string>("STM32F411MINIMUM_GPIO_B9_NAME")
                .Prompt("Pin name")
                .Default("gpio_b9")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType24 = this.Choice<PinType24>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType24.Out);

                choice.Option(PinType24.Out, "STM32F411MINIMUM_GPIO_B9_OUT", "output");

                choice.Option(PinType24.In, "STM32F411MINIMUM_GPIO_B9_IN", "input");

                choice.Option(PinType24.Int, "STM32F411MINIMUM_GPIO_B9_INT", "interrupt");
            });

            if (SelectedPinType24.Is(PinType24.Out))
            {
                SelectedOutputType24 = this.Choice<OutputType24>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType24.Od);

                    choice.Option(OutputType24.Od, "STM32F411MINIMUM_GPIO_B9_OUT_OD", "open drain");

                    choice.Option(OutputType24.Pp, "STM32F411MINIMUM_GPIO_B9_OUT_PP", "push pull");
                });

                SelectedDefaultState24 = this.Choice<DefaultState24>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState24.Set);

                    choice.Option(DefaultState24.Set, "STM32F411MINIMUM_GPIO_B9_OUT_SET", "set");

                    choice.Option(DefaultState24.Clear, "STM32F411MINIMUM_GPIO_B9_OUT_CLEAR", "clear");
                });
            }

            SelectedPull24 = this.Choice<Pull24>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull24.Up);

                choice.Option(Pull24.Up, "STM32F411MINIMUM_GPIO_B9_PULL_UP", "pull up");

                choice.Option(Pull24.Down, "STM32F411MINIMUM_GPIO_B9_PULL_DOWN", "pull down");

                choice.Option(Pull24.Float, "STM32F411MINIMUM_GPIO_B9_PULL_FLOAT", "float");
            });

            SelectedSpeed24 = this.Choice<Speed24>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed24.Value2MHz);

                choice.Option(Speed24.Value2MHz, "STM32F411MINIMUM_GPIO_B9_SPEED_2MHz", "2MHz");

                choice.Option(Speed24.Value25MHz, "STM32F411MINIMUM_GPIO_B9_SPEED_25MHz", "25MHz");

                choice.Option(Speed24.Value50MHz, "STM32F411MINIMUM_GPIO_B9_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioB10 = this.Config<bool>("STM32F411MINIMUM_GPIO_B10")
            .Prompt("enable pin B10")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_B10 device node.");

        if (Stm32f411minimumGpioB10.Value)
        {
            Stm32f411minimumGpioB10Name = this.Config<string>("STM32F411MINIMUM_GPIO_B10_NAME")
                .Prompt("Pin name")
                .Default("gpio_b10")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType25 = this.Choice<PinType25>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType25.Out);

                choice.Option(PinType25.Out, "STM32F411MINIMUM_GPIO_B10_OUT", "output");

                choice.Option(PinType25.In, "STM32F411MINIMUM_GPIO_B10_IN", "input");

                choice.Option(PinType25.Int, "STM32F411MINIMUM_GPIO_B10_INT", "interrupt");
            });

            if (SelectedPinType25.Is(PinType25.Out))
            {
                SelectedOutputType25 = this.Choice<OutputType25>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType25.Od);

                    choice.Option(OutputType25.Od, "STM32F411MINIMUM_GPIO_B10_OUT_OD", "open drain");

                    choice.Option(OutputType25.Pp, "STM32F411MINIMUM_GPIO_B10_OUT_PP", "push pull");
                });

                SelectedDefaultState25 = this.Choice<DefaultState25>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState25.Set);

                    choice.Option(DefaultState25.Set, "STM32F411MINIMUM_GPIO_B10_OUT_SET", "set");

                    choice.Option(DefaultState25.Clear, "STM32F411MINIMUM_GPIO_B10_OUT_CLEAR", "clear");
                });
            }

            SelectedPull25 = this.Choice<Pull25>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull25.Up);

                choice.Option(Pull25.Up, "STM32F411MINIMUM_GPIO_B10_PULL_UP", "pull up");

                choice.Option(Pull25.Down, "STM32F411MINIMUM_GPIO_B10_PULL_DOWN", "pull down");

                choice.Option(Pull25.Float, "STM32F411MINIMUM_GPIO_B10_PULL_FLOAT", "float");
            });

            SelectedSpeed25 = this.Choice<Speed25>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed25.Value2MHz);

                choice.Option(Speed25.Value2MHz, "STM32F411MINIMUM_GPIO_B10_SPEED_2MHz", "2MHz");

                choice.Option(Speed25.Value25MHz, "STM32F411MINIMUM_GPIO_B10_SPEED_25MHz", "25MHz");

                choice.Option(Speed25.Value50MHz, "STM32F411MINIMUM_GPIO_B10_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioB12 = this.Config<bool>("STM32F411MINIMUM_GPIO_B12")
            .Prompt("enable pin B12")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_B12 device node.");

        if (Stm32f411minimumGpioB12.Value)
        {
            Stm32f411minimumGpioB12Name = this.Config<string>("STM32F411MINIMUM_GPIO_B12_NAME")
                .Prompt("Pin name")
                .Default("gpio_b12")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType26 = this.Choice<PinType26>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType26.Out);

                choice.Option(PinType26.Out, "STM32F411MINIMUM_GPIO_B12_OUT", "output");

                choice.Option(PinType26.In, "STM32F411MINIMUM_GPIO_B12_IN", "input");

                choice.Option(PinType26.Int, "STM32F411MINIMUM_GPIO_B12_INT", "interrupt");
            });

            if (SelectedPinType26.Is(PinType26.Out))
            {
                SelectedOutputType26 = this.Choice<OutputType26>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType26.Od);

                    choice.Option(OutputType26.Od, "STM32F411MINIMUM_GPIO_B12_OUT_OD", "open drain");

                    choice.Option(OutputType26.Pp, "STM32F411MINIMUM_GPIO_B12_OUT_PP", "push pull");
                });

                SelectedDefaultState26 = this.Choice<DefaultState26>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState26.Set);

                    choice.Option(DefaultState26.Set, "STM32F411MINIMUM_GPIO_B12_OUT_SET", "set");

                    choice.Option(DefaultState26.Clear, "STM32F411MINIMUM_GPIO_B12_OUT_CLEAR", "clear");
                });
            }

            SelectedPull26 = this.Choice<Pull26>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull26.Up);

                choice.Option(Pull26.Up, "STM32F411MINIMUM_GPIO_B12_PULL_UP", "pull up");

                choice.Option(Pull26.Down, "STM32F411MINIMUM_GPIO_B12_PULL_DOWN", "pull down");

                choice.Option(Pull26.Float, "STM32F411MINIMUM_GPIO_B12_PULL_FLOAT", "float");
            });

            SelectedSpeed26 = this.Choice<Speed26>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed26.Value2MHz);

                choice.Option(Speed26.Value2MHz, "STM32F411MINIMUM_GPIO_B12_SPEED_2MHz", "2MHz");

                choice.Option(Speed26.Value25MHz, "STM32F411MINIMUM_GPIO_B12_SPEED_25MHz", "25MHz");

                choice.Option(Speed26.Value50MHz, "STM32F411MINIMUM_GPIO_B12_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioB13 = this.Config<bool>("STM32F411MINIMUM_GPIO_B13")
            .Prompt("enable pin B13")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_B13 device node.");

        if (Stm32f411minimumGpioB13.Value)
        {
            Stm32f411minimumGpioB13Name = this.Config<string>("STM32F411MINIMUM_GPIO_B13_NAME")
                .Prompt("Pin name")
                .Default("gpio_b13")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType27 = this.Choice<PinType27>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType27.Out);

                choice.Option(PinType27.Out, "STM32F411MINIMUM_GPIO_B13_OUT", "output");

                choice.Option(PinType27.In, "STM32F411MINIMUM_GPIO_B13_IN", "input");

                choice.Option(PinType27.Int, "STM32F411MINIMUM_GPIO_B13_INT", "interrupt");
            });

            if (SelectedPinType27.Is(PinType27.Out))
            {
                SelectedOutputType27 = this.Choice<OutputType27>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType27.Od);

                    choice.Option(OutputType27.Od, "STM32F411MINIMUM_GPIO_B13_OUT_OD", "open drain");

                    choice.Option(OutputType27.Pp, "STM32F411MINIMUM_GPIO_B13_OUT_PP", "push pull");
                });

                SelectedDefaultState27 = this.Choice<DefaultState27>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState27.Set);

                    choice.Option(DefaultState27.Set, "STM32F411MINIMUM_GPIO_B13_OUT_SET", "set");

                    choice.Option(DefaultState27.Clear, "STM32F411MINIMUM_GPIO_B13_OUT_CLEAR", "clear");
                });
            }

            SelectedPull27 = this.Choice<Pull27>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull27.Up);

                choice.Option(Pull27.Up, "STM32F411MINIMUM_GPIO_B13_PULL_UP", "pull up");

                choice.Option(Pull27.Down, "STM32F411MINIMUM_GPIO_B13_PULL_DOWN", "pull down");

                choice.Option(Pull27.Float, "STM32F411MINIMUM_GPIO_B13_PULL_FLOAT", "float");
            });

            SelectedSpeed27 = this.Choice<Speed27>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed27.Value2MHz);

                choice.Option(Speed27.Value2MHz, "STM32F411MINIMUM_GPIO_B13_SPEED_2MHz", "2MHz");

                choice.Option(Speed27.Value25MHz, "STM32F411MINIMUM_GPIO_B13_SPEED_25MHz", "25MHz");

                choice.Option(Speed27.Value50MHz, "STM32F411MINIMUM_GPIO_B13_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioB14 = this.Config<bool>("STM32F411MINIMUM_GPIO_B14")
            .Prompt("enable pin B14")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_B14 device node.");

        if (Stm32f411minimumGpioB14.Value)
        {
            Stm32f411minimumGpioB14Name = this.Config<string>("STM32F411MINIMUM_GPIO_B14_NAME")
                .Prompt("Pin name")
                .Default("gpio_b14")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType28 = this.Choice<PinType28>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType28.Out);

                choice.Option(PinType28.Out, "STM32F411MINIMUM_GPIO_B14_OUT", "output");

                choice.Option(PinType28.In, "STM32F411MINIMUM_GPIO_B14_IN", "input");

                choice.Option(PinType28.Int, "STM32F411MINIMUM_GPIO_B14_INT", "interrupt");
            });

            if (SelectedPinType28.Is(PinType28.Out))
            {
                SelectedOutputType28 = this.Choice<OutputType28>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType28.Od);

                    choice.Option(OutputType28.Od, "STM32F411MINIMUM_GPIO_B14_OUT_OD", "open drain");

                    choice.Option(OutputType28.Pp, "STM32F411MINIMUM_GPIO_B14_OUT_PP", "push pull");
                });

                SelectedDefaultState28 = this.Choice<DefaultState28>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState28.Set);

                    choice.Option(DefaultState28.Set, "STM32F411MINIMUM_GPIO_B14_OUT_SET", "set");

                    choice.Option(DefaultState28.Clear, "STM32F411MINIMUM_GPIO_B14_OUT_CLEAR", "clear");
                });
            }

            SelectedPull28 = this.Choice<Pull28>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull28.Up);

                choice.Option(Pull28.Up, "STM32F411MINIMUM_GPIO_B14_PULL_UP", "pull up");

                choice.Option(Pull28.Down, "STM32F411MINIMUM_GPIO_B14_PULL_DOWN", "pull down");

                choice.Option(Pull28.Float, "STM32F411MINIMUM_GPIO_B14_PULL_FLOAT", "float");
            });

            SelectedSpeed28 = this.Choice<Speed28>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed28.Value2MHz);

                choice.Option(Speed28.Value2MHz, "STM32F411MINIMUM_GPIO_B14_SPEED_2MHz", "2MHz");

                choice.Option(Speed28.Value25MHz, "STM32F411MINIMUM_GPIO_B14_SPEED_25MHz", "25MHz");

                choice.Option(Speed28.Value50MHz, "STM32F411MINIMUM_GPIO_B14_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioB15 = this.Config<bool>("STM32F411MINIMUM_GPIO_B15")
            .Prompt("enable pin B15")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_B15 device node.");

        if (Stm32f411minimumGpioB15.Value)
        {
            Stm32f411minimumGpioB15Name = this.Config<string>("STM32F411MINIMUM_GPIO_B15_NAME")
                .Prompt("Pin name")
                .Default("gpio_b15")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType29 = this.Choice<PinType29>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType29.Out);

                choice.Option(PinType29.Out, "STM32F411MINIMUM_GPIO_B15_OUT", "output");

                choice.Option(PinType29.In, "STM32F411MINIMUM_GPIO_B15_IN", "input");

                choice.Option(PinType29.Int, "STM32F411MINIMUM_GPIO_B15_INT", "interrupt");
            });

            if (SelectedPinType29.Is(PinType29.Out))
            {
                SelectedOutputType29 = this.Choice<OutputType29>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType29.Od);

                    choice.Option(OutputType29.Od, "STM32F411MINIMUM_GPIO_B15_OUT_OD", "open drain");

                    choice.Option(OutputType29.Pp, "STM32F411MINIMUM_GPIO_B15_OUT_PP", "push pull");
                });

                SelectedDefaultState29 = this.Choice<DefaultState29>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState29.Set);

                    choice.Option(DefaultState29.Set, "STM32F411MINIMUM_GPIO_B15_OUT_SET", "set");

                    choice.Option(DefaultState29.Clear, "STM32F411MINIMUM_GPIO_B15_OUT_CLEAR", "clear");
                });
            }

            SelectedPull29 = this.Choice<Pull29>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull29.Up);

                choice.Option(Pull29.Up, "STM32F411MINIMUM_GPIO_B15_PULL_UP", "pull up");

                choice.Option(Pull29.Down, "STM32F411MINIMUM_GPIO_B15_PULL_DOWN", "pull down");

                choice.Option(Pull29.Float, "STM32F411MINIMUM_GPIO_B15_PULL_FLOAT", "float");
            });

            SelectedSpeed29 = this.Choice<Speed29>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed29.Value2MHz);

                choice.Option(Speed29.Value2MHz, "STM32F411MINIMUM_GPIO_B15_SPEED_2MHz", "2MHz");

                choice.Option(Speed29.Value25MHz, "STM32F411MINIMUM_GPIO_B15_SPEED_25MHz", "25MHz");

                choice.Option(Speed29.Value50MHz, "STM32F411MINIMUM_GPIO_B15_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioC13 = this.Config<bool>("STM32F411MINIMUM_GPIO_C13")
            .Prompt("enable pin C13")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_C13 device node.");

        if (Stm32f411minimumGpioC13.Value)
        {
            Stm32f411minimumGpioC13Name = this.Config<string>("STM32F411MINIMUM_GPIO_C13_NAME")
                .Prompt("Pin name")
                .Default("gpio_c13")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType30 = this.Choice<PinType30>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType30.Out);

                choice.Option(PinType30.Out, "STM32F411MINIMUM_GPIO_C13_OUT", "output");

                choice.Option(PinType30.In, "STM32F411MINIMUM_GPIO_C13_IN", "input");

                choice.Option(PinType30.Int, "STM32F411MINIMUM_GPIO_C13_INT", "interrupt");
            });

            if (SelectedPinType30.Is(PinType30.Out))
            {
                SelectedOutputType30 = this.Choice<OutputType30>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType30.Od);

                    choice.Option(OutputType30.Od, "STM32F411MINIMUM_GPIO_C13_OUT_OD", "open drain");

                    choice.Option(OutputType30.Pp, "STM32F411MINIMUM_GPIO_C13_OUT_PP", "push pull");
                });

                SelectedDefaultState30 = this.Choice<DefaultState30>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState30.Set);

                    choice.Option(DefaultState30.Set, "STM32F411MINIMUM_GPIO_C13_OUT_SET", "set");

                    choice.Option(DefaultState30.Clear, "STM32F411MINIMUM_GPIO_C13_OUT_CLEAR", "clear");
                });
            }

            SelectedPull30 = this.Choice<Pull30>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull30.Up);

                choice.Option(Pull30.Up, "STM32F411MINIMUM_GPIO_C13_PULL_UP", "pull up");

                choice.Option(Pull30.Down, "STM32F411MINIMUM_GPIO_C13_PULL_DOWN", "pull down");

                choice.Option(Pull30.Float, "STM32F411MINIMUM_GPIO_C13_PULL_FLOAT", "float");
            });

            SelectedSpeed30 = this.Choice<Speed30>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed30.Value2MHz);

                choice.Option(Speed30.Value2MHz, "STM32F411MINIMUM_GPIO_C13_SPEED_2MHz", "2MHz");

                choice.Option(Speed30.Value25MHz, "STM32F411MINIMUM_GPIO_C13_SPEED_25MHz", "25MHz");

                choice.Option(Speed30.Value50MHz, "STM32F411MINIMUM_GPIO_C13_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioC14 = this.Config<bool>("STM32F411MINIMUM_GPIO_C14")
            .Prompt("enable pin C14")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_C14 device node.");

        if (Stm32f411minimumGpioC14.Value)
        {
            Stm32f411minimumGpioC14Name = this.Config<string>("STM32F411MINIMUM_GPIO_C14_NAME")
                .Prompt("Pin name")
                .Default("gpio_c14")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType31 = this.Choice<PinType31>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType31.Out);

                choice.Option(PinType31.Out, "STM32F411MINIMUM_GPIO_C14_OUT", "output");

                choice.Option(PinType31.In, "STM32F411MINIMUM_GPIO_C14_IN", "input");

                choice.Option(PinType31.Int, "STM32F411MINIMUM_GPIO_C14_INT", "interrupt");
            });

            if (SelectedPinType31.Is(PinType31.Out))
            {
                SelectedOutputType31 = this.Choice<OutputType31>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType31.Od);

                    choice.Option(OutputType31.Od, "STM32F411MINIMUM_GPIO_C14_OUT_OD", "open drain");

                    choice.Option(OutputType31.Pp, "STM32F411MINIMUM_GPIO_C14_OUT_PP", "push pull");
                });

                SelectedDefaultState31 = this.Choice<DefaultState31>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState31.Set);

                    choice.Option(DefaultState31.Set, "STM32F411MINIMUM_GPIO_C14_OUT_SET", "set");

                    choice.Option(DefaultState31.Clear, "STM32F411MINIMUM_GPIO_C14_OUT_CLEAR", "clear");
                });
            }

            SelectedPull31 = this.Choice<Pull31>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull31.Up);

                choice.Option(Pull31.Up, "STM32F411MINIMUM_GPIO_C14_PULL_UP", "pull up");

                choice.Option(Pull31.Down, "STM32F411MINIMUM_GPIO_C14_PULL_DOWN", "pull down");

                choice.Option(Pull31.Float, "STM32F411MINIMUM_GPIO_C14_PULL_FLOAT", "float");
            });

            SelectedSpeed31 = this.Choice<Speed31>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed31.Value2MHz);

                choice.Option(Speed31.Value2MHz, "STM32F411MINIMUM_GPIO_C14_SPEED_2MHz", "2MHz");

                choice.Option(Speed31.Value25MHz, "STM32F411MINIMUM_GPIO_C14_SPEED_25MHz", "25MHz");

                choice.Option(Speed31.Value50MHz, "STM32F411MINIMUM_GPIO_C14_SPEED_50MHz", "50MHz");
            });
        }

        Stm32f411minimumGpioC15 = this.Config<bool>("STM32F411MINIMUM_GPIO_C15")
            .Prompt("enable pin C15")
            .Help("Assume direct control over this pin. You will not be able to use this\npin for anything else other than general input/output access via\n/dev/gpio_C15 device node.");

        if (Stm32f411minimumGpioC15.Value)
        {
            Stm32f411minimumGpioC15Name = this.Config<string>("STM32F411MINIMUM_GPIO_C15_NAME")
                .Prompt("Pin name")
                .Default("gpio_c15")
                .Help("Pin name, it will accessible via /dev/%s file");

            SelectedPinType32 = this.Choice<PinType32>(choice =>
            {
                choice.Prompt("Pin type");
                choice.Default(PinType32.Out);

                choice.Option(PinType32.Out, "STM32F411MINIMUM_GPIO_C15_OUT", "output");

                choice.Option(PinType32.In, "STM32F411MINIMUM_GPIO_C15_IN", "input");

                choice.Option(PinType32.Int, "STM32F411MINIMUM_GPIO_C15_INT", "interrupt");
            });

            if (SelectedPinType32.Is(PinType32.Out))
            {
                SelectedOutputType32 = this.Choice<OutputType32>(choice =>
                {
                    choice.Prompt("output type");
                    choice.Default(OutputType32.Od);

                    choice.Option(OutputType32.Od, "STM32F411MINIMUM_GPIO_C15_OUT_OD", "open drain");

                    choice.Option(OutputType32.Pp, "STM32F411MINIMUM_GPIO_C15_OUT_PP", "push pull");
                });

                SelectedDefaultState32 = this.Choice<DefaultState32>(choice =>
                {
                    choice.Prompt("default state");
                    choice.Default(DefaultState32.Set);

                    choice.Option(DefaultState32.Set, "STM32F411MINIMUM_GPIO_C15_OUT_SET", "set");

                    choice.Option(DefaultState32.Clear, "STM32F411MINIMUM_GPIO_C15_OUT_CLEAR", "clear");
                });
            }

            SelectedPull32 = this.Choice<Pull32>(choice =>
            {
                choice.Prompt("pull");
                choice.Default(Pull32.Up);

                choice.Option(Pull32.Up, "STM32F411MINIMUM_GPIO_C15_PULL_UP", "pull up");

                choice.Option(Pull32.Down, "STM32F411MINIMUM_GPIO_C15_PULL_DOWN", "pull down");

                choice.Option(Pull32.Float, "STM32F411MINIMUM_GPIO_C15_PULL_FLOAT", "float");
            });

            SelectedSpeed32 = this.Choice<Speed32>(choice =>
            {
                choice.Prompt("speed");
                choice.Default(Speed32.Value2MHz);

                choice.Option(Speed32.Value2MHz, "STM32F411MINIMUM_GPIO_C15_SPEED_2MHz", "2MHz");

                choice.Option(Speed32.Value25MHz, "STM32F411MINIMUM_GPIO_C15_SPEED_25MHz", "25MHz");

                choice.Option(Speed32.Value50MHz, "STM32F411MINIMUM_GPIO_C15_SPEED_50MHz", "50MHz");
            });
        }
    }
}
