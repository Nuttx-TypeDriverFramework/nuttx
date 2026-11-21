namespace Nuttx.CSConfig.Staging;

public enum Transport { Pio, Irq, Dma }

public sealed record TypedFacts(string Board, string Part, string Cpu, long FlashBytes,
    bool HasDma, bool HasUart, Transport UartRx, Transport UartTx)
{
    public bool RequiresDma => UartRx == Transport.Dma || UartTx == Transport.Dma;
}

public sealed partial class StagingProfile(TypedFacts facts) : IConfigDescription
{
    public TypedFacts Facts { get; } = facts;

    public void Define(ConfigSchema schema)
    {
        if (Facts.RequiresDma && !Facts.HasDma)
            throw new InvalidDataException("The selected UART transport requires DMA but the device tree has no DMA controller.");
        if (Facts.HasUart)
            schema.Bool("CONFIG_OS_UART", true);
        if (Facts.HasDma)
        {
            schema.Bool("CONFIG_OS_DMA", Facts.RequiresDma);
            if (Facts.RequiresDma)
                schema.RequireEnabled("CONFIG_OS_DMA",
                    $"device tree {Facts.Board} selected UART RX={Facts.UartRx}, TX={Facts.UartTx}");
        }
    }
}
