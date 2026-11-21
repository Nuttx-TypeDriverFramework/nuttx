using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32SaiMenu : Menu
{
    public enum OperationMode { Polling, Interrupts, Dma }
    public enum Sai1SynchronizationEnable { BothAsync, ASyncWithB, BSyncWithA }
    public enum Sai2SynchronizationEnable { BothAsync, ASyncWithB, BSyncWithA }
    public Choice<OperationMode> SelectedOperationMode { get; private set; } = null!;
    public Choice<Sai1SynchronizationEnable> SelectedSai1SynchronizationEnable { get; private set; } = null!;
    public Choice<Sai2SynchronizationEnable> SelectedSai2SynchronizationEnable { get; private set; } = null!;
    public Config<bool> Stm32Sai1pll { get; private set; } = null!;
    public Config<bool> Stm32Sai2pll { get; private set; } = null!;
    public Config<bool> Stm32Saipll { get; private set; } = null!;

    internal Stm32SaiMenu()
    {
        if (Symbols.Stm32Sai.Value)
        {
            SelectedOperationMode = this.Choice<OperationMode>(choice =>
            {
                choice.Prompt("Operation mode");
                choice.Default(OperationMode.Dma);
                choice.Help("Select the operation mode the SAI driver should use.");

                choice.Option(OperationMode.Polling, "STM32_SAI_POLLING", "Polling")
                    .Help("The SAI registers are polled for events.");

                choice.Option(OperationMode.Interrupts, "STM32_SAI_INTERRUPTS", "Interrupt")
                    .Help("Select to enable interrupt driven SAI support.");

                choice.Option(OperationMode.Dma, "STM32_SAI_DMA", "DMA")
                    .Help("Use DMA to improve SAI transfer performance.");
            });
        }

        if (Symbols.Stm32Sai1A.Value && Symbols.Stm32Sai1B.Value)
        {
            SelectedSai1SynchronizationEnable = this.Choice<Sai1SynchronizationEnable>(choice =>
            {
                choice.Prompt("SAI1 synchronization enable");
                choice.Default(Sai1SynchronizationEnable.BothAsync);
                choice.Help("Select the synchronization mode of the SAI sub-blocks");

                choice.Option(Sai1SynchronizationEnable.BothAsync, "STM32_SAI1_BOTH_ASYNC", "Both asynchronous");

                choice.Option(Sai1SynchronizationEnable.ASyncWithB, "STM32_SAI1_A_SYNC_WITH_B", "Block A is synchronous with Block B");

                choice.Option(Sai1SynchronizationEnable.BSyncWithA, "STM32_SAI1_B_SYNC_WITH_A", "Block B is synchronous with Block A");
            });
        }

        if (Symbols.Stm32Sai2A.Value && Symbols.Stm32Sai2B.Value)
        {
            SelectedSai2SynchronizationEnable = this.Choice<Sai2SynchronizationEnable>(choice =>
            {
                choice.Prompt("SAI2 synchronization enable");
                choice.Default(Sai2SynchronizationEnable.BothAsync);
                choice.Help("Select the synchronization mode of the SAI sub-blocks");

                choice.Option(Sai2SynchronizationEnable.BothAsync, "STM32_SAI2_BOTH_ASYNC", "Both asynchronous");

                choice.Option(Sai2SynchronizationEnable.ASyncWithB, "STM32_SAI2_A_SYNC_WITH_B", "Block A is synchronous with Block B");

                choice.Option(Sai2SynchronizationEnable.BSyncWithA, "STM32_SAI2_B_SYNC_WITH_A", "Block B is synchronous with Block A");
            });
        }

        if (Symbols.Stm32CommonL4L5U5.Value)
        {
            Stm32Sai1pll = this.Config<bool>("STM32_SAI1PLL")
                .Prompt("SAI1PLL")
                .Help("The STM32L4 has a separate PLL for the SAI1 block.\nSet this true and provide configuration parameters in\nboard.h to use this PLL.");
        }

        if (Symbols.Stm32CommonL4L5U5.Value && Symbols.Stm32HaveSai2.Value)
        {
            Stm32Sai2pll = this.Config<bool>("STM32_SAI2PLL")
                .Prompt("SAI2PLL")
                .Help("The STM32L4 has a separate PLL for the SAI2 block.\nSet this true and provide configuration parameters in\nboard.h to use this PLL.");
        }

        if (Symbols.Stm32HaveSaipll.Value)
        {
            Stm32Saipll = this.Config<bool>("STM32_SAIPLL")
                .Prompt("SAIPLL")
                .Default(false)
                .Help("The STM32F446 has a separate PLL for the SAI block.\nSet this true and provide configuration parameters in\nboard.h to use this PLL.");
        }
    }
}
