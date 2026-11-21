using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Armv7R;

internal sealed class Armv7RMenu : Menu
{
    public Config<bool> Armv7rHaveGICv2 { get; private set; } = null!;
    public Config<bool> Armv7rGicEoimode { get; private set; } = null!;
    public Config<bool> Armv7rHavePtm { get; private set; } = null!;
    public Config<bool> Armv7rMeminit { get; private set; } = null!;
    public Config<bool> Armv7rHaveL2cc { get; private set; } = null!;
    public Config<bool> Armv7rHaveL2ccPl310 { get; private set; } = null!;
    public Armv7RL2CacheConfigurationMenu L2CacheConfiguration { get; private set; } = null!;
    public Config<bool> Armv7rHaveDecodefiq { get; private set; } = null!;
    public Config<bool> Armv7rDecodefiq { get; private set; } = null!;
    public Config<bool> Armv7rAlignmentTrap { get; private set; } = null!;
    public Config<bool> Armv7rCacheRoundRobin { get; private set; } = null!;
    public Config<bool> Armv7rDcacheDisable { get; private set; } = null!;
    public Config<bool> Armv7rIcacheDisable { get; private set; } = null!;
    public Config<bool> Armv7rSctlrCcp15ben { get; private set; } = null!;
    public Config<bool> Armv7rBackgroundRegion { get; private set; } = null!;
    public Config<bool> Armv7rDiv0Fault { get; private set; } = null!;
    public Config<bool> Armv7rFastInterrupt { get; private set; } = null!;
    public Config<bool> Armv7rImplVectors { get; private set; } = null!;
    public Config<bool> Armv7rNonmaskableFiq { get; private set; } = null!;

    internal Armv7RMenu()
    {
        this.Comment("ARMv7-R Configuration Options");

        Armv7rHaveGICv2 = this.Config<bool>("ARMV7R_HAVE_GICv2")
            .Prompt("ARMV7R_GICv2 support")
            .Default(true)
            .Help("Selected by the configuration tool if the architecture supports the\nGeneric Interrupt Controller (GIC)");
        if (Symbols.Armv7rHaveGicv2.Value)
        {
            Symbols.ArchHaveIrqtrigger.Value = true;
        }

        if (Armv7rHaveGICv2.Value)
        {
            Armv7rGicEoimode = this.Config<bool>("ARMV7R_GIC_EOIMODE")
                .Default(false)
                .Help("Enable GICC_CTLR.EOImode, this will separates the priority drop and interrupt\ndeactivation operations.");
        }

        Armv7rHavePtm = this.Config<bool>("ARMV7R_HAVE_PTM")
            .Default(false)
            .Help("Selected by the configuration tool if the architecture supports the\nper-processor Private Timers (PTMs)");
        if (Symbols.Armv7rHavePtm.Value)
        {
            Symbols.Oneshot.Value = true;
            Symbols.OneshotCount.Value = true;
        }

        Armv7rMeminit = this.Config<bool>("ARMV7R_MEMINIT")
            .Default(static () => Symbols.BootSdramData.Value)
            .Help("If this configuration *not* selected, then it is assumed that all\nmemory resources are initialized via arm_data_initialize() and\navailable at power-up reset time.  Other memories, such as SDRAM or\nsome ECC SRAM memories, require some platform-specific\ninitialization first.  In that case, this option should be selected\nand the platform-specific implementation of arm_boot() must perform\nthe memory initialization first, then explicitly call\narm_data_initialize().");

        Armv7rHaveL2cc = this.Config<bool>("ARMV7R_HAVE_L2CC")
            .Default(false)
            .Help("Selected by the configuration tool if the architecture supports any\nkind of L2 cache.");

        Armv7rHaveL2ccPl310 = this.Config<bool>("ARMV7R_HAVE_L2CC_PL310")
            .Default(false)
            .Help("Set by architecture-specific code if the hardware supports a PL310\nr3p2 L2 cache (only version r3p2 is supported).");
        if (Symbols.Armv7rHaveL2ccPl310.Value)
        {
            Symbols.Armv7rHaveL2cc.Value = true;
        }

        if (Armv7rHaveL2cc.Value)
        {
            L2CacheConfiguration = this.Add(new Armv7RL2CacheConfigurationMenu());
        }

        Armv7rHaveDecodefiq = this.Config<bool>("ARMV7R_HAVE_DECODEFIQ")
            .Default(false);

        if (Armv7rHaveDecodefiq.Value)
        {
            Armv7rDecodefiq = this.Config<bool>("ARMV7R_DECODEFIQ")
                .Prompt("FIQ Handler")
                .Default(false)
                .Help("Select this option if your platform supports the function\narm_decodefiq().");
        }

        Armv7rAlignmentTrap = this.Config<bool>("ARMV7R_ALIGNMENT_TRAP")
            .Prompt("Enable Alignment Check at __start")
            .Default(false);

        Armv7rCacheRoundRobin = this.Config<bool>("ARMV7R_CACHE_ROUND_ROBIN")
            .Prompt("Enable Cache Round Robin Replacement Policy at __start")
            .Default(false);

        Armv7rDcacheDisable = this.Config<bool>("ARMV7R_DCACHE_DISABLE")
            .Prompt("Disable DCACHE at __start")
            .Default(false);

        Armv7rIcacheDisable = this.Config<bool>("ARMV7R_ICACHE_DISABLE")
            .Prompt("Disable ICACHE at __start")
            .Default(false);

        Armv7rSctlrCcp15ben = this.Config<bool>("ARMV7R_SCTLR_CCP15BEN")
            .Prompt("Enable CP15 Barrier at __start")
            .Default(true);

        Armv7rBackgroundRegion = this.Config<bool>("ARMV7R_BACKGROUND_REGION")
            .Prompt("Enable MPU Background region at __start")
            .Default(true);

        Armv7rDiv0Fault = this.Config<bool>("ARMV7R_DIV0_FAULT")
            .Prompt("Enable DIV0 Fault at __start")
            .Default(false);

        Armv7rFastInterrupt = this.Config<bool>("ARMV7R_FAST_INTERRUPT")
            .Prompt("Enable Fast Interrupts at __start")
            .Default(false);

        Armv7rImplVectors = this.Config<bool>("ARMV7R_IMPL_VECTORS")
            .Prompt("Enable Interrupt Vector at __start")
            .Default(false);

        Armv7rNonmaskableFiq = this.Config<bool>("ARMV7R_NONMASKABLE_FIQ")
            .Prompt("Enable Non-maskable FIQ Support at __start")
            .Default(false);
    }
}

internal sealed class Armv7RL2CacheConfigurationMenu : Menu
{
    public enum L2CacheAssociativity { Value8way, Value16way }
    public enum L2CacheWaySize { Value16kb, Value32kb, Value64kb, Value128kb, Value256kb, Value512kb }
    public Config<bool> Armv7rL2ccPl310 { get; private set; } = null!;
    public Config<bool> Pl310LockdownByMaster { get; private set; } = null!;
    public Config<bool> Pl310LockdownByLine { get; private set; } = null!;
    public Config<bool> Pl310AddressFiltering { get; private set; } = null!;
    public Config<bool> Pl310Trcr { get; private set; } = null!;
    public Config<int> Pl310TrcrTsetlat { get; private set; } = null!;
    public Config<int> Pl310TrcrTrdlat { get; private set; } = null!;
    public Config<int> Pl310TrcrTwrlat { get; private set; } = null!;
    public Config<bool> Pl310Drcr { get; private set; } = null!;
    public Config<int> Pl310DrcrDsetlat { get; private set; } = null!;
    public Config<int> Pl310DrcrDrdlat { get; private set; } = null!;
    public Config<int> Pl310DrcrDwrlat { get; private set; } = null!;
    public Choice<L2CacheAssociativity> SelectedL2CacheAssociativity { get; private set; } = null!;
    public Choice<L2CacheWaySize> SelectedL2CacheWaySize { get; private set; } = null!;

    internal Armv7RL2CacheConfigurationMenu() : base("L2 Cache Configuration")
    {
        if (Symbols.Armv7rHaveL2ccPl310.Value)
        {
            Armv7rL2ccPl310 = this.Config<bool>("ARMV7R_L2CC_PL310")
                .Prompt("ARMv7-R L2CC P310 Support")
                .Default(false)
                .Help("Enable the 2 Cache Controller (L2CC) is based on the L2CC-PL310 ARM\nmulti-way cache macrocell, version r3p2.  The addition of an on-chip\nsecondary cache, also referred to as a Level 2 or L2 cache, is a\nmethod of improving the system performance when significant memory\ntraffic is generated by the processor.");
            if (Symbols.Armv7rL2ccPl310.Value)
            {
                Symbols.ArchL2cache.Value = true;
            }
        }

        if (Symbols.ArchL2cache.Value)
        {
            if (Armv7rL2ccPl310.Value)
            {
                Pl310LockdownByMaster = this.Config<bool>("PL310_LOCKDOWN_BY_MASTER")
                    .Prompt("PL310 Lockdown by Master")
                    .Default(false);

                Pl310LockdownByLine = this.Config<bool>("PL310_LOCKDOWN_BY_LINE")
                    .Prompt("PL310 Lockdown by Line")
                    .Default(false);

                Pl310AddressFiltering = this.Config<bool>("PL310_ADDRESS_FILTERING")
                    .Prompt("PL310 Address Filtering by Line")
                    .Default(false);

                Pl310Trcr = this.Config<bool>("PL310_TRCR")
                    .Prompt("PL310 TRCR set by usr")
                    .Default(false);

                if (Pl310Trcr.Value)
                {
                    Pl310TrcrTsetlat = this.Config<int>("PL310_TRCR_TSETLAT")
                        .Prompt("PL310 TRCR setup latency")
                        .Default(1);

                    Pl310TrcrTrdlat = this.Config<int>("PL310_TRCR_TRDLAT")
                        .Prompt("PL310 TRCR read access latency")
                        .Default(1);

                    Pl310TrcrTwrlat = this.Config<int>("PL310_TRCR_TWRLAT")
                        .Prompt("PL310 TRCR write access latency")
                        .Default(1);
                }

                Pl310Drcr = this.Config<bool>("PL310_DRCR")
                    .Prompt("PL310 DRCR set by usr")
                    .Default(false);

                if (Pl310Drcr.Value)
                {
                    Pl310DrcrDsetlat = this.Config<int>("PL310_DRCR_DSETLAT")
                        .Prompt("PL310 DRCR setup latency")
                        .Default(1);

                    Pl310DrcrDrdlat = this.Config<int>("PL310_DRCR_DRDLAT")
                        .Prompt("PL310 DRCR read access latency")
                        .Default(1);

                    Pl310DrcrDwrlat = this.Config<int>("PL310_DRCR_DWRLAT")
                        .Prompt("PL310 DRCR write access latency")
                        .Default(1);
                }
            }

            if (Symbols.ArchL2cache.Value)
            {
                SelectedL2CacheAssociativity = this.Choice<L2CacheAssociativity>(choice =>
                {
                    choice.Prompt("L2 Cache Associativity");
                    choice.Default(L2CacheAssociativity.Value8way);
                    choice.Help("This choice specifies the associativity of L2 cache in terms of the\nnumber of ways.  This value could be obtained by querying cache\nconfiguration registers.  However, by defining a configuration\nsetting instead, we can avoid using RAM memory to hold information\nabout properties of the memory.");

                    choice.Option(L2CacheAssociativity.Value8way, "ARMV7R_ASSOCIATIVITY_8WAY", "8-Way Associativity");

                    choice.Option(L2CacheAssociativity.Value16way, "ARMV7R_ASSOCIATIVITY_16WAY", "16-Way Associativity");
                });
            }

            if (Symbols.ArchL2cache.Value)
            {
                SelectedL2CacheWaySize = this.Choice<L2CacheWaySize>(choice =>
                {
                    choice.Prompt("L2 Cache Way Size");
                    choice.Default(L2CacheWaySize.Value16kb);
                    choice.Help("This choice specifies size of each way. This value can be obtained\nby querying cache configuration registers.  However, by defining a\nconfiguration setting instead, we can avoid using RAM memory to hold\ninformation");

                    choice.Option(L2CacheWaySize.Value16kb, "ARMV7R_WAYSIZE_16KB", "16 KiB");

                    choice.Option(L2CacheWaySize.Value32kb, "ARMV7R_WAYSIZE_32KB", "32 KiB");

                    choice.Option(L2CacheWaySize.Value64kb, "ARMV7R_WAYSIZE_64KB", "64 KiB");

                    choice.Option(L2CacheWaySize.Value128kb, "ARMV7R_WAYSIZE_128KB", "128 KiB");

                    choice.Option(L2CacheWaySize.Value256kb, "ARMV7R_WAYSIZE_256KB", "256 KiB");

                    choice.Option(L2CacheWaySize.Value512kb, "ARMV7R_WAYSIZE_512KB", "512 KiB");
                });
            }
        }
    }
}
