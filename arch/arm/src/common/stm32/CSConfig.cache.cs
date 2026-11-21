using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32CacheMenu : Menu
{
    public Stm32CacheIcacheConfigurationMenu IcacheConfiguration { get; private set; } = null!;

    internal Stm32CacheMenu()
    {
        if (Symbols.Stm32Icache.Value)
        {
            IcacheConfiguration = this.Add(new Stm32CacheIcacheConfigurationMenu());
        }
    }
}

internal sealed class Stm32CacheIcacheConfigurationMenu : Menu
{
    public Config<bool> Stm32IcacheMonitorEn { get; private set; } = null!;
    public Config<bool> Stm32IcacheDirect { get; private set; } = null!;
    public Stm32CacheIcacheInterruptConfigurationMenu IcacheInterruptConfiguration { get; private set; } = null!;
    public Stm32CacheIcacheRegionConfigurationMenu IcacheRegionConfiguration { get; private set; } = null!;

    internal Stm32CacheIcacheConfigurationMenu() : base("ICACHE Configuration")
    {
        Stm32IcacheMonitorEn = this.Config<bool>("STM32_ICACHE_MONITOR_EN")
            .Prompt("Enable ICACHE Hit/Miss Counters")
            .Default(false);

        Stm32IcacheDirect = this.Config<bool>("STM32_ICACHE_DIRECT")
            .Prompt("Enable 1-Way Direct Mapped Cache (N-Way = default)")
            .Default(false);

        if (Symbols.Stm32Icache.Value)
        {
            IcacheInterruptConfiguration = this.Add(new Stm32CacheIcacheInterruptConfigurationMenu());
        }

        if (Symbols.Stm32Icache.Value)
        {
            IcacheRegionConfiguration = this.Add(new Stm32CacheIcacheRegionConfigurationMenu());
        }
    }
}

internal sealed class Stm32CacheIcacheInterruptConfigurationMenu : Menu
{
    public Config<bool> Stm32IcacheInvInt { get; private set; } = null!;
    public Config<bool> Stm32IcacheErrInt { get; private set; } = null!;

    internal Stm32CacheIcacheInterruptConfigurationMenu() : base("ICACHE Interrupt Configuration")
    {
        Stm32IcacheInvInt = this.Config<bool>("STM32_ICACHE_INV_INT")
            .Prompt("Enable interrupts on full invalidation completion.")
            .Default(false);

        Stm32IcacheErrInt = this.Config<bool>("STM32_ICACHE_ERR_INT")
            .Prompt("Enable interrupts on occurrences of cache errors.")
            .Default(false);
    }
}

internal sealed class Stm32CacheIcacheRegionConfigurationMenu : Menu
{
    public Config<bool> Stm32IcacheRegion0 { get; private set; } = null!;
    public Config<bool> Stm32IcacheRegion1 { get; private set; } = null!;
    public Config<bool> Stm32IcacheRegion2 { get; private set; } = null!;
    public Config<bool> Stm32IcacheRegion3 { get; private set; } = null!;
    public Stm32CacheRegion0ConfigurationMenu Region0Configuration { get; private set; } = null!;
    public Stm32CacheRegion1ConfigurationMenu Region1Configuration { get; private set; } = null!;
    public Stm32CacheRegion2ConfigurationMenu Region2Configuration { get; private set; } = null!;
    public Stm32CacheRegion3ConfigurationMenu Region3Configuration { get; private set; } = null!;

    internal Stm32CacheIcacheRegionConfigurationMenu() : base("ICACHE Region Configuration")
    {
        Stm32IcacheRegion0 = this.Config<bool>("STM32_ICACHE_REGION0")
            .Prompt("Enable Configuration of ICACHE Region 0")
            .Default(false);

        Stm32IcacheRegion1 = this.Config<bool>("STM32_ICACHE_REGION1")
            .Prompt("Enable Configuration of ICACHE Region 1")
            .Default(false);

        Stm32IcacheRegion2 = this.Config<bool>("STM32_ICACHE_REGION2")
            .Prompt("Enable Configuration of ICACHE Region 2")
            .Default(false);

        Stm32IcacheRegion3 = this.Config<bool>("STM32_ICACHE_REGION3")
            .Prompt("Enable Configuration of ICACHE Region 3")
            .Default(false);

        if ((RuleValue)(Stm32IcacheRegion0.Value) & Symbols.Stm32HaveIcacheRemap.Raw)
        {
            Region0Configuration = this.Add(new Stm32CacheRegion0ConfigurationMenu());
        }

        if ((RuleValue)(Stm32IcacheRegion1.Value) & Symbols.Stm32HaveIcacheRemap.Raw)
        {
            Region1Configuration = this.Add(new Stm32CacheRegion1ConfigurationMenu());
        }

        if ((RuleValue)(Stm32IcacheRegion2.Value) & Symbols.Stm32HaveIcacheRemap.Raw)
        {
            Region2Configuration = this.Add(new Stm32CacheRegion2ConfigurationMenu());
        }

        if ((RuleValue)(Stm32IcacheRegion3.Value) & Symbols.Stm32HaveIcacheRemap.Raw)
        {
            Region3Configuration = this.Add(new Stm32CacheRegion3ConfigurationMenu());
        }
    }
}

internal sealed class Stm32CacheRegion0ConfigurationMenu : Menu
{
    public Config<Hex> Stm32IcacheRegion0Baddr { get; private set; } = null!;
    public Config<int> Stm32IcacheRegion0Rsize { get; private set; } = null!;
    public Config<Hex> Stm32IcacheRegion0Remapaddr { get; private set; } = null!;
    public Config<int> Stm32IcacheRegion0Mstsel { get; private set; } = null!;
    public Config<int> Stm32IcacheRegion0Hburst { get; private set; } = null!;

    internal Stm32CacheRegion0ConfigurationMenu() : base("Region 0 Configuration")
    {
        if (Symbols.Stm32IcacheRegion0.Value)
        {
            Stm32IcacheRegion0Baddr = this.Config<Hex>("STM32_ICACHE_REGION0_BADDR")
                .Prompt("ICACHE Region 0 Base Address Bits [28:21]")
                .Default(static () => RuleValue.From("0"))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                .Help("Set bits [28:21] of the base address for ICACHE Region 0.");
        }

        if (Symbols.Stm32IcacheRegion0.Value)
        {
            Stm32IcacheRegion0Rsize = this.Config<int>("STM32_ICACHE_REGION0_RSIZE")
                .Prompt("ICACHE Region 0 Size")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("7"))
                .Help("Set the size of Region 0.\n1 = 2 Mbytes, 2 = 4 Mbytes, 3 = 8 Mbytes, 4 = 16 Mbytes,\n5 = 2 Mbytes, 6 = 64 Mbytes, 7 = 128 Mbytes.");
        }

        if (Symbols.Stm32IcacheRegion0.Value)
        {
            Stm32IcacheRegion0Remapaddr = this.Config<Hex>("STM32_ICACHE_REGION0_REMAPADDR")
                .Prompt("ICACHE Region 0 Remap Address Bits [31:21]")
                .Default(static () => RuleValue.From("0"))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2047"))
                .Help("Set bits [31:21] of ICACHE Region 0 Remap Address..");
        }

        if (Symbols.Stm32IcacheRegion0.Value)
        {
            Stm32IcacheRegion0Mstsel = this.Config<int>("STM32_ICACHE_REGION0_MSTSEL")
                .Prompt("ICACHE Region 0 Master Select (0 or 1)")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Select ICACHE Region 0 Master 1 (0) or Master 2 (1).");
        }

        if (Symbols.Stm32IcacheRegion0.Value)
        {
            Stm32IcacheRegion0Hburst = this.Config<int>("STM32_ICACHE_REGION0_HBURST")
                .Prompt("ICACHE Region 0 Output Burst Type (0 = Wrap, 1 = Incr)")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Select Wrap (0) or Increment (1) Output Burst Type.");
        }
    }
}

internal sealed class Stm32CacheRegion1ConfigurationMenu : Menu
{
    public Config<Hex> Stm32IcacheRegion1Baddr { get; private set; } = null!;
    public Config<int> Stm32IcacheRegion1Rsize { get; private set; } = null!;
    public Config<Hex> Stm32IcacheRegion1Remapaddr { get; private set; } = null!;
    public Config<int> Stm32IcacheRegion1Mstsel { get; private set; } = null!;
    public Config<int> Stm32IcacheRegion1Hburst { get; private set; } = null!;

    internal Stm32CacheRegion1ConfigurationMenu() : base("Region 1 Configuration")
    {
        if (Symbols.Stm32IcacheRegion1.Value)
        {
            Stm32IcacheRegion1Baddr = this.Config<Hex>("STM32_ICACHE_REGION1_BADDR")
                .Prompt("ICACHE Region 1 Base Address Bits [28:21]")
                .Default(static () => RuleValue.From("0"))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                .Help("Set bits [28:21] of the base address for ICACHE Region 1.");
        }

        if (Symbols.Stm32IcacheRegion1.Value)
        {
            Stm32IcacheRegion1Rsize = this.Config<int>("STM32_ICACHE_REGION1_RSIZE")
                .Prompt("ICACHE Region 1 Size")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("7"))
                .Help("Set the size of Region 1.\n1 = 2 Mbytes, 2 = 4 Mbytes, 3 = 8 Mbytes, 4 = 16 Mbytes,\n5 = 2 Mbytes, 6 = 64 Mbytes, 7 = 128 Mbytes.");
        }

        if (Symbols.Stm32IcacheRegion1.Value)
        {
            Stm32IcacheRegion1Remapaddr = this.Config<Hex>("STM32_ICACHE_REGION1_REMAPADDR")
                .Prompt("ICACHE Region 1 Remap Address Bits [31:21]")
                .Default(static () => RuleValue.From("0"))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2047"))
                .Help("Set bits [31:21] of ICACHE Region 1 Remap Address..");
        }

        if (Symbols.Stm32IcacheRegion1.Value)
        {
            Stm32IcacheRegion1Mstsel = this.Config<int>("STM32_ICACHE_REGION1_MSTSEL")
                .Prompt("ICACHE Region 1 Master Select (0 or 1)")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Select ICACHE Region 1 Master 1 (0) or Master 2 (1).");
        }

        if (Symbols.Stm32IcacheRegion1.Value)
        {
            Stm32IcacheRegion1Hburst = this.Config<int>("STM32_ICACHE_REGION1_HBURST")
                .Prompt("ICACHE Region 1 Output Burst Type (0 = Wrap, 1 = Incr)")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Select Wrap (0) or Increment (1) Output Burst Type.");
        }
    }
}

internal sealed class Stm32CacheRegion2ConfigurationMenu : Menu
{
    public Config<Hex> Stm32IcacheRegion2Baddr { get; private set; } = null!;
    public Config<int> Stm32IcacheRegion2Rsize { get; private set; } = null!;
    public Config<Hex> Stm32IcacheRegion2Remapaddr { get; private set; } = null!;
    public Config<int> Stm32IcacheRegion2Mstsel { get; private set; } = null!;
    public Config<int> Stm32IcacheRegion2Hburst { get; private set; } = null!;

    internal Stm32CacheRegion2ConfigurationMenu() : base("Region 2 Configuration")
    {
        if (Symbols.Stm32IcacheRegion2.Value)
        {
            Stm32IcacheRegion2Baddr = this.Config<Hex>("STM32_ICACHE_REGION2_BADDR")
                .Prompt("ICACHE Region 2 Base Address Bits [28:21]")
                .Default(static () => RuleValue.From("0"))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                .Help("Set bits [28:21] of the base address for ICACHE Region 2.");
        }

        if (Symbols.Stm32IcacheRegion2.Value)
        {
            Stm32IcacheRegion2Rsize = this.Config<int>("STM32_ICACHE_REGION2_RSIZE")
                .Prompt("ICACHE Region 2 Size")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("7"))
                .Help("Set the size of Region 2.\n1 = 2 Mbytes, 2 = 4 Mbytes, 3 = 8 Mbytes, 4 = 16 Mbytes,\n5 = 2 Mbytes, 6 = 64 Mbytes, 7 = 128 Mbytes.");
        }

        if (Symbols.Stm32IcacheRegion2.Value)
        {
            Stm32IcacheRegion2Remapaddr = this.Config<Hex>("STM32_ICACHE_REGION2_REMAPADDR")
                .Prompt("ICACHE Region 2 Remap Address Bits [31:21]")
                .Default(static () => RuleValue.From("0"))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2047"))
                .Help("Set bits [31:21] of ICACHE Region 2 Remap Address..");
        }

        if (Symbols.Stm32IcacheRegion2.Value)
        {
            Stm32IcacheRegion2Mstsel = this.Config<int>("STM32_ICACHE_REGION2_MSTSEL")
                .Prompt("ICACHE Region 2 Master Select (0 or 1)")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Select ICACHE Region 2 Master 1 (0) or Master 2 (1).");
        }

        if (Symbols.Stm32IcacheRegion2.Value)
        {
            Stm32IcacheRegion2Hburst = this.Config<int>("STM32_ICACHE_REGION2_HBURST")
                .Prompt("ICACHE Region 2 Output Burst Type (0 = Wrap, 1 = Incr)")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Select Wrap (0) or Increment (1) Output Burst Type.");
        }
    }
}

internal sealed class Stm32CacheRegion3ConfigurationMenu : Menu
{
    public Config<Hex> Stm32IcacheRegion3Baddr { get; private set; } = null!;
    public Config<int> Stm32IcacheRegion3Rsize { get; private set; } = null!;
    public Config<Hex> Stm32IcacheRegion3Remapaddr { get; private set; } = null!;
    public Config<int> Stm32IcacheRegion3Mstsel { get; private set; } = null!;
    public Config<int> Stm32IcacheRegion3Hburst { get; private set; } = null!;

    internal Stm32CacheRegion3ConfigurationMenu() : base("Region 3 Configuration")
    {
        if (Symbols.Stm32IcacheRegion3.Value)
        {
            Stm32IcacheRegion3Baddr = this.Config<Hex>("STM32_ICACHE_REGION3_BADDR")
                .Prompt("ICACHE Region 3 Base Address Bits [28:21]")
                .Default(static () => RuleValue.From("0"))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                .Help("Set bits [28:21] of the base address for ICACHE Region 3.");
        }

        if (Symbols.Stm32IcacheRegion3.Value)
        {
            Stm32IcacheRegion3Rsize = this.Config<int>("STM32_ICACHE_REGION3_RSIZE")
                .Prompt("ICACHE Region 3 Size")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("7"))
                .Help("Set the size of Region 3.\n1 = 2 Mbytes, 2 = 4 Mbytes, 3 = 8 Mbytes, 4 = 16 Mbytes,\n5 = 2 Mbytes, 6 = 64 Mbytes, 7 = 128 Mbytes.");
        }

        if (Symbols.Stm32IcacheRegion3.Value)
        {
            Stm32IcacheRegion3Remapaddr = this.Config<Hex>("STM32_ICACHE_REGION3_REMAPADDR")
                .Prompt("ICACHE Region 3 Remap Address Bits [31:21]")
                .Default(static () => RuleValue.From("0"))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2047"))
                .Help("Set bits [31:21] of ICACHE Region 3 Remap Address..");
        }

        if (Symbols.Stm32IcacheRegion3.Value)
        {
            Stm32IcacheRegion3Mstsel = this.Config<int>("STM32_ICACHE_REGION3_MSTSEL")
                .Prompt("ICACHE Region 3 Master Select (0 or 1)")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Select ICACHE Region 3 Master 1 (0) or Master 2 (1).");
        }

        if (Symbols.Stm32IcacheRegion3.Value)
        {
            Stm32IcacheRegion3Hburst = this.Config<int>("STM32_ICACHE_REGION3_HBURST")
                .Prompt("ICACHE Region 3 Output Burst Type (0 = Wrap, 1 = Incr)")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Select Wrap (0) or Increment (1) Output Burst Type.");
        }
    }
}
