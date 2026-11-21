using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32CanMenu : Menu
{
    public enum CanCharacterDriverOrSocketCANSupport { Chardriver, Socket }
    public Choice<CanCharacterDriverOrSocketCANSupport> SelectedCanCharacterDriverOrSocketCANSupport { get; private set; } = null!;
    public Config<int> Stm32Can1Baud { get; private set; } = null!;
    public Config<int> Stm32Can2Baud { get; private set; } = null!;
    public Config<int> Stm32Can3Baud { get; private set; } = null!;
    public Config<int> Stm32CanTseg1 { get; private set; } = null!;
    public Config<int> Stm32CanTseg2 { get; private set; } = null!;
    public Config<bool> Stm32CanRegdebug { get; private set; } = null!;

    internal Stm32CanMenu()
    {
        SelectedCanCharacterDriverOrSocketCANSupport = this.Choice<CanCharacterDriverOrSocketCANSupport>(choice =>
        {
            choice.Prompt("CAN character driver or SocketCAN support");
            choice.Default(CanCharacterDriverOrSocketCANSupport.Chardriver);

            choice.Option(CanCharacterDriverOrSocketCANSupport.Chardriver, "STM32_CAN_CHARDRIVER", "STM32 CAN character driver support");
            if (choice.Is(CanCharacterDriverOrSocketCANSupport.Chardriver))
            {
                Symbols.ArchHaveCanErrors.Value = true;
                Symbols.Can.Value = true;
            }

            choice.Option(CanCharacterDriverOrSocketCANSupport.Socket, "STM32_CAN_SOCKET", "STM32 CAN SocketCAN support");
            if (choice.Is(CanCharacterDriverOrSocketCANSupport.Socket))
            {
                Symbols.NetCanHaveErrors.Value = true;
            }
        });

        if (Symbols.Stm32Can1.Value)
        {
            Stm32Can1Baud = this.Config<int>("STM32_CAN1_BAUD")
                .Prompt("CAN1 BAUD")
                .Default(250000)
                .Help("CAN1 BAUD rate.  Required if CONFIG_STM32_CAN1 is defined.");
        }

        if (Symbols.Stm32Can2.Value)
        {
            Stm32Can2Baud = this.Config<int>("STM32_CAN2_BAUD")
                .Prompt("CAN2 BAUD")
                .Default(250000)
                .Help("CAN2 BAUD rate.  Required if CONFIG_STM32_CAN2 is defined.");
        }

        if (Symbols.Stm32Can3.Value)
        {
            Stm32Can3Baud = this.Config<int>("STM32_CAN3_BAUD")
                .Prompt("CAN3 BAUD")
                .Default(250000)
                .Help("CAN3 BAUD rate. Required if CONFIG_STM32_CAN3 is defined.");
        }

        Stm32CanTseg1 = this.Config<int>("STM32_CAN_TSEG1")
            .Prompt("TSEG1 quanta")
            .Default(6)
            .Help("The number of CAN time quanta in segment 1. Default: 6");

        Stm32CanTseg2 = this.Config<int>("STM32_CAN_TSEG2")
            .Prompt("TSEG2 quanta")
            .Default(7)
            .Help("The number of CAN time quanta in segment 2. Default: 7");

        if (Symbols.DebugCanInfo.Value)
        {
            Stm32CanRegdebug = this.Config<bool>("STM32_CAN_REGDEBUG")
                .Prompt("CAN Register level debug")
                .Help("Output detailed register-level CAN device debug information.\nRequires also CONFIG_DEBUG_CAN_INFO.");
        }
    }
}
