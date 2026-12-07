using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Crc;

internal sealed class CrcMenu : Menu
{
    public Config<bool> OsCrc { get; private set; } = null!;
    public Config<int> OsCrcSliceBytes { get; private set; } = null!;

    internal CrcMenu()
    {
        OsCrc = this.Config<bool>("OS_CRC")
            .Default(false);

        if (OsCrc.Value)
        {
            OsCrcSliceBytes = this.Config<int>("OS_CRC_SLICE_BYTES")
                .Prompt("CRC hardware preemption slice size (bytes)")
                .Default(4096)
                .Range(static () => RuleValue.From("64"), static () => RuleValue.From("65536"))
                .Help("Maximum bytes processed per hw_lock acquisition in os_crc_stream_update_timed().");
        }
    }
}
