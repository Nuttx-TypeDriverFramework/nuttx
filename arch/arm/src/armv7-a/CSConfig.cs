using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Armv7A;

internal sealed class Armv7AMenu : Menu
{
    public Config<bool> Armv7aHaveGICv2 { get; private set; } = null!;
    public Config<bool> Armv7aGICv2Dump { get; private set; } = null!;
    public Config<bool> Armv7aGicEoimode { get; private set; } = null!;
    public Config<int> Armv7aGicv2LegacyIrq0 { get; private set; } = null!;
    public Config<bool> Armv7aGICv2M { get; private set; } = null!;
    public Config<bool> Armv7aHaveGtm { get; private set; } = null!;
    public Config<bool> Armv7aHavePtm { get; private set; } = null!;
    public Config<bool> Armv7aHaveL2cc { get; private set; } = null!;
    public Config<bool> Armv7aHaveL2ccPl310 { get; private set; } = null!;
    public Armv7AL2CacheConfigurationMenu L2CacheConfiguration { get; private set; } = null!;
    public Config<bool> Armv7aAlignmentTrap { get; private set; } = null!;
    public Config<bool> Armv7aCacheRoundRobin { get; private set; } = null!;
    public Config<bool> Armv7aDcacheDisable { get; private set; } = null!;
    public Config<bool> Armv7aIcacheDisable { get; private set; } = null!;
    public Config<bool> Armv7aAfeEnable { get; private set; } = null!;

    internal Armv7AMenu()
    {
        this.Comment("ARMv7-A Configuration Options");

        Armv7aHaveGICv2 = this.Config<bool>("ARMV7A_HAVE_GICv2")
            .Default(false)
            .Help("Selected by the configuration tool if the architecture supports the\nGeneric Interrupt Controller (GIC)");
        if (Symbols.Armv7aHaveGicv2.Value)
        {
            Symbols.ArchHaveIrqtrigger.Value = true;
            Symbols.ArchHaveIrqprio.Value = true;
            Symbols.ArchHaveHipriInterrupt.Value = true;
        }

        if (Armv7aHaveGICv2.Value)
        {
            Armv7aGICv2Dump = this.Config<bool>("ARMV7A_GICv2_DUMP")
                .Prompt("Dump the gic register")
                .Default(static () => Symbols.DebugIrqInfo.Value);

            Armv7aGicEoimode = this.Config<bool>("ARMV7A_GIC_EOIMODE")
                .Prompt("Enable GIC EOImode")
                .Default(false)
                .Help("Enable GICC_CTLR.EOImode, this will separates the priority drop and interrupt\ndeactivation operations.");

            Armv7aGicv2LegacyIrq0 = this.Config<int>("ARMV7A_GICV2_LEGACY_IRQ0")
                .Prompt("pci legacy irq0 default val")
                .Default(35)
                .Help("The qemu pci legacy irq0 default is 35. -1 means disable");

            if (Symbols.PciMsix.Value)
            {
                Armv7aGICv2M = this.Config<bool>("ARMV7A_GICv2M")
                    .Prompt("gic support msi irq")
                    .Default(false);
            }
        }

        Armv7aHaveGtm = this.Config<bool>("ARMV7A_HAVE_GTM")
            .Default(false)
            .Help("Selected by the configuration tool if the architecture supports the\nGlobal Timer (GTM)");

        Armv7aHavePtm = this.Config<bool>("ARMV7A_HAVE_PTM")
            .Default(false)
            .Help("Selected by the configuration tool if the architecture supports the\nper-processor Private Timers (PTMs)");
        if (Symbols.Armv7aHavePtm.Value)
        {
            Symbols.Oneshot.Value = true;
            Symbols.OneshotCount.Value = true;
            Symbols.OneshotFastDivision.Value = true;
        }

        Armv7aHaveL2cc = this.Config<bool>("ARMV7A_HAVE_L2CC")
            .Default(false)
            .Help("Selected by the configuration tool if the architecture supports any\nkind of L2 cache.");

        Armv7aHaveL2ccPl310 = this.Config<bool>("ARMV7A_HAVE_L2CC_PL310")
            .Default(false)
            .Help("Set by architecture-specific code if the hardware supports a PL310\nr3p2 L2 cache (only version r3p2 is supported).");
        if (Symbols.Armv7aHaveL2ccPl310.Value)
        {
            Symbols.Armv7aHaveL2cc.Value = true;
        }

        if (Armv7aHaveL2cc.Value)
        {
            L2CacheConfiguration = this.Add(new Armv7AL2CacheConfigurationMenu());
        }

        Armv7aAlignmentTrap = this.Config<bool>("ARMV7A_ALIGNMENT_TRAP")
            .Prompt("Enable Alignment Check at __start")
            .Default(false);

        Armv7aCacheRoundRobin = this.Config<bool>("ARMV7A_CACHE_ROUND_ROBIN")
            .Prompt("Enable Cache Round Robin Replacement Policy at __start")
            .Default(false);

        Armv7aDcacheDisable = this.Config<bool>("ARMV7A_DCACHE_DISABLE")
            .Prompt("Disable DCACHE at __start")
            .Default(false);

        Armv7aIcacheDisable = this.Config<bool>("ARMV7A_ICACHE_DISABLE")
            .Prompt("Disable ICACHE at __start")
            .Default(false);

        Armv7aAfeEnable = this.Config<bool>("ARMV7A_AFE_ENABLE")
            .Prompt("Enable Access Flag at __start")
            .Default(false);
    }
}

internal sealed class Armv7AL2CacheConfigurationMenu : Menu
{
    public enum L2CacheAssociativity { Value8way, Value16way }
    public enum L2CacheWaySize { Value16kb, Value32kb, Value64kb, Value128kb, Value256kb, Value512kb }
    public Config<bool> Armv7aL2ccPl310 { get; private set; } = null!;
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

    internal Armv7AL2CacheConfigurationMenu() : base("L2 Cache Configuration")
    {
        if (Symbols.Armv7aHaveL2ccPl310.Value)
        {
            Armv7aL2ccPl310 = this.Config<bool>("ARMV7A_L2CC_PL310")
                .Prompt("ARMv7-A L2CC P310 Support")
                .Default(false)
                .Help("Enable the 2 Cache Controller (L2CC) is based on the L2CC-PL310 ARM\nmulti-way cache macrocell, version r3p2.  The addition of an on-chip\nsecondary cache, also referred to as a Level 2 or L2 cache, is a\nmethod of improving the system performance when significant memory\ntraffic is generated by the processor.");
            if (Symbols.Armv7aL2ccPl310.Value)
            {
                Symbols.ArchL2cache.Value = true;
            }
        }

        if (Symbols.ArchL2cache.Value)
        {
            if (Armv7aL2ccPl310.Value)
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

                    choice.Option(L2CacheAssociativity.Value8way, "ARMV7A_ASSOCIATIVITY_8WAY", "8-Way Associativity");

                    choice.Option(L2CacheAssociativity.Value16way, "ARMV7A_ASSOCIATIVITY_16WAY", "16-Way Associativity");
                });
            }

            if (Symbols.ArchL2cache.Value)
            {
                SelectedL2CacheWaySize = this.Choice<L2CacheWaySize>(choice =>
                {
                    choice.Prompt("L2 Cache Way Size");
                    choice.Default(L2CacheWaySize.Value16kb);
                    choice.Help("This choice specifies size of each way. This value can be obtained\nby querying cache configuration registers.  However, by defining a\nconfiguration setting instead, we can avoid using RAM memory to hold\ninformation");

                    choice.Option(L2CacheWaySize.Value16kb, "ARMV7A_WAYSIZE_16KB", "16 KiB");

                    choice.Option(L2CacheWaySize.Value32kb, "ARMV7A_WAYSIZE_32KB", "32 KiB");

                    choice.Option(L2CacheWaySize.Value64kb, "ARMV7A_WAYSIZE_64KB", "64 KiB");

                    choice.Option(L2CacheWaySize.Value128kb, "ARMV7A_WAYSIZE_128KB", "128 KiB");

                    choice.Option(L2CacheWaySize.Value256kb, "ARMV7A_WAYSIZE_256KB", "256 KiB");

                    choice.Option(L2CacheWaySize.Value512kb, "ARMV7A_WAYSIZE_512KB", "512 KiB");
                });
            }
        }
    }
}
