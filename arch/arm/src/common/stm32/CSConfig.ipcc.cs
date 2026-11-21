using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32IpccMenu : Menu
{
    public Config<int> Stm32IpccChan1RxSize { get; private set; } = null!;
    public Config<int> Stm32IpccChan1TxSize { get; private set; } = null!;
    public Config<bool> Stm32IpccChan2 { get; private set; } = null!;
    public Config<int> Stm32IpccChan2RxSize { get; private set; } = null!;
    public Config<int> Stm32IpccChan2TxSize { get; private set; } = null!;
    public Config<bool> Stm32IpccChan3 { get; private set; } = null!;
    public Config<int> Stm32IpccChan3RxSize { get; private set; } = null!;
    public Config<int> Stm32IpccChan3TxSize { get; private set; } = null!;
    public Config<bool> Stm32IpccChan4 { get; private set; } = null!;
    public Config<int> Stm32IpccChan4RxSize { get; private set; } = null!;
    public Config<int> Stm32IpccChan4TxSize { get; private set; } = null!;
    public Config<bool> Stm32IpccChan5 { get; private set; } = null!;
    public Config<int> Stm32IpccChan5RxSize { get; private set; } = null!;
    public Config<int> Stm32IpccChan5TxSize { get; private set; } = null!;
    public Config<bool> Stm32IpccChan6 { get; private set; } = null!;
    public Config<int> Stm32IpccChan6RxSize { get; private set; } = null!;
    public Config<int> Stm32IpccChan6TxSize { get; private set; } = null!;

    internal Stm32IpccMenu()
    {
        if (Symbols.Stm32Ipcc.Value)
        {
            Stm32IpccChan1RxSize = this.Config<int>("STM32_IPCC_CHAN1_RX_SIZE")
                .Prompt("Channel 1 RX size")
                .Default(256)
                .Help("Size of the receive buffer. Another CPU will write to this buffer and\nthe currently running CPU will read from it.");
        }

        if (Symbols.Stm32Ipcc.Value)
        {
            Stm32IpccChan1TxSize = this.Config<int>("STM32_IPCC_CHAN1_TX_SIZE")
                .Prompt("Channel 1 TX size")
                .Default(256)
                .Help("Size of the send buffer. Another CPU will read from this buffer and\nthe currently running CPU will write to it.");
        }

        if (Symbols.Stm32Ipcc.Value)
        {
            Stm32IpccChan2 = this.Config<bool>("STM32_IPCC_CHAN2")
                .Prompt("Enable channel 2");
        }

        if (Stm32IpccChan2.Value)
        {
            Stm32IpccChan2RxSize = this.Config<int>("STM32_IPCC_CHAN2_RX_SIZE")
                .Prompt("Channel 2 RX size")
                .Default(256);

            Stm32IpccChan2TxSize = this.Config<int>("STM32_IPCC_CHAN2_TX_SIZE")
                .Prompt("Channel 2 TX size")
                .Default(256);

            Stm32IpccChan3 = this.Config<bool>("STM32_IPCC_CHAN3")
                .Prompt("Enable channel 3");

            if (Stm32IpccChan3.Value)
            {
                Stm32IpccChan3RxSize = this.Config<int>("STM32_IPCC_CHAN3_RX_SIZE")
                    .Prompt("Channel 3 RX size")
                    .Default(256);

                Stm32IpccChan3TxSize = this.Config<int>("STM32_IPCC_CHAN3_TX_SIZE")
                    .Prompt("Channel 3 TX size")
                    .Default(256);

                Stm32IpccChan4 = this.Config<bool>("STM32_IPCC_CHAN4")
                    .Prompt("Enable channel 4");

                if (Stm32IpccChan4.Value)
                {
                    Stm32IpccChan4RxSize = this.Config<int>("STM32_IPCC_CHAN4_RX_SIZE")
                        .Prompt("Channel 4 RX size")
                        .Default(256);

                    Stm32IpccChan4TxSize = this.Config<int>("STM32_IPCC_CHAN4_TX_SIZE")
                        .Prompt("Channel 4 TX size")
                        .Default(256);

                    Stm32IpccChan5 = this.Config<bool>("STM32_IPCC_CHAN5")
                        .Prompt("Enable channel 5");

                    if (Stm32IpccChan5.Value)
                    {
                        Stm32IpccChan5RxSize = this.Config<int>("STM32_IPCC_CHAN5_RX_SIZE")
                            .Prompt("Channel 5 RX size")
                            .Default(256);

                        Stm32IpccChan5TxSize = this.Config<int>("STM32_IPCC_CHAN5_TX_SIZE")
                            .Prompt("Channel 5 TX size")
                            .Default(256);

                        Stm32IpccChan6 = this.Config<bool>("STM32_IPCC_CHAN6")
                            .Prompt("Enable channel 6");

                        if (Stm32IpccChan6.Value)
                        {
                            Stm32IpccChan6RxSize = this.Config<int>("STM32_IPCC_CHAN6_RX_SIZE")
                                .Prompt("Channel 6 RX size")
                                .Default(256);

                            Stm32IpccChan6TxSize = this.Config<int>("STM32_IPCC_CHAN6_TX_SIZE")
                                .Prompt("Channel 6 TX size")
                                .Default(256);
                        }
                    }
                }
            }
        }
    }
}
