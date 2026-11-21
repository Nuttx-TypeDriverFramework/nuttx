using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Arm;

internal sealed class ArmMenu : Menu
{
    public Config<bool> ArmAlignmentTrap { get; private set; } = null!;
    public Config<bool> ArmDcacheWritethrough { get; private set; } = null!;
    public Config<bool> ArmCacheRoundRobin { get; private set; } = null!;
    public Config<bool> ArmDcacheDisable { get; private set; } = null!;
    public Config<bool> ArmIcacheDisable { get; private set; } = null!;

    internal ArmMenu()
    {
        this.Comment("ARM Configuration Options");

        ArmAlignmentTrap = this.Config<bool>("ARM_ALIGNMENT_TRAP")
            .Prompt("Enable Alignment Check at __start")
            .Default(false);

        ArmDcacheWritethrough = this.Config<bool>("ARM_DCACHE_WRITETHROUGH")
            .Prompt("Enable DCACHE Write-Through at __start")
            .Default(false);

        ArmCacheRoundRobin = this.Config<bool>("ARM_CACHE_ROUND_ROBIN")
            .Prompt("Enable Cache Round Robin Replacement Policy at __start")
            .Default(false);

        ArmDcacheDisable = this.Config<bool>("ARM_DCACHE_DISABLE")
            .Prompt("Disable DCACHE at __start")
            .Default(false);

        ArmIcacheDisable = this.Config<bool>("ARM_ICACHE_DISABLE")
            .Prompt("Disable ICACHE at __start")
            .Default(false);
    }
}
