using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Fs.Partition;

internal sealed class PartitionMenu : Menu
{
    public PartitionTableMenu Table { get; private set; } = null!;

    internal PartitionMenu()
    {
        if (!Symbols.DisableMountpoint.Value)
        {
            Table = this.Add(new PartitionTableMenu());
        }
    }
}

internal sealed class PartitionTableMenu : Menu
{
    public Config<bool> PtablePartition { get; private set; } = null!;
    public Config<bool> MbrPartition { get; private set; } = null!;
    public Config<bool> GptPartition { get; private set; } = null!;
    public Config<bool> TxtablePartition { get; private set; } = null!;
    public Config<int> TxtablePartitionMaxNum { get; private set; } = null!;
    public Config<int> TxtableDefaultPartition { get; private set; } = null!;
    public Config<string> TxtableDefaultPartitionPath { get; private set; } = null!;

    internal PartitionTableMenu() : base("Partition Table")
    {
        PtablePartition = this.Config<bool>("PTABLE_PARTITION")
            .Prompt("PTABLE support")
            .Default(false);

        MbrPartition = this.Config<bool>("MBR_PARTITION")
            .Prompt("MBR support")
            .Default(false);

        GptPartition = this.Config<bool>("GPT_PARTITION")
            .Prompt("GPT support")
            .Default(false);

        TxtablePartition = this.Config<bool>("TXTABLE_PARTITION")
            .Prompt("TXTABLE support")
            .Default(false);

        if (TxtablePartition.Value)
        {
            TxtablePartitionMaxNum = this.Config<int>("TXTABLE_PARTITION_MAX_NUM")
                .Prompt("Max num of TXTABLE partition(s)")
                .Default(16)
                .Help("Include one pseudo partition named \"txtable\"");

            TxtableDefaultPartition = this.Config<int>("TXTABLE_DEFAULT_PARTITION")
                .Prompt("Enable default txtable")
                .Default(0)
                .Help("0: Disable\n1: Enable");

            if (Symbols.TxtableDefaultPartition.Raw != RuleValue.From("0"))
            {
                TxtableDefaultPartitionPath = this.Config<string>("TXTABLE_DEFAULT_PARTITION_PATH")
                    .Prompt("Path of default txtable in device")
                    .Default("/etc/txtable.txt");
            }
        }
    }
}
