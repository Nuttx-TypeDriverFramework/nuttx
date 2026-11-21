using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Tricore;

internal sealed class TricoreMenu : Menu
{
    public enum TricoreToolchainSelection { Tasking, Gnu }
    public Choice<TricoreToolchainSelection> SelectedTricoreToolchainSelection { get; private set; } = null!;
    public Config<bool> ArchTc1v6 { get; private set; } = null!;
    public Config<bool> ArchTc1v8 { get; private set; } = null!;
    public Config<string> ArchFamily { get; private set; } = null!;
    public Config<bool> ArchChipTc3xx { get; private set; } = null!;
    public Config<bool> ArchChipTc4xx { get; private set; } = null!;
    public Config<bool> ArchChipTc397 { get; private set; } = null!;
    public Config<bool> ArchChipTc4da { get; private set; } = null!;
    public Config<string> ArchChip { get; private set; } = null!;
    public Config<Hex> ArchDcacheAddr { get; private set; } = null!;
    public Config<int> ArchMpuNsets { get; private set; } = null!;
    public Config<int> ArchMpuDataNregions { get; private set; } = null!;
    public Config<int> ArchMpuCodeNregions { get; private set; } = null!;
    public Config<bool> HaveSecurityCore { get; private set; } = null!;
    public Config<int> CpuCoreid { get; private set; } = null!;

    internal TricoreMenu()
    {
        if (Symbols.ArchTricore.Value)
        {
            this.Comment("Tricore Options");

            SelectedTricoreToolchainSelection = this.Choice<TricoreToolchainSelection>(choice =>
            {
                choice.Prompt("Tricore Toolchain Selection");
                choice.Default(TricoreToolchainSelection.Gnu);

                choice.Option(TricoreToolchainSelection.Tasking, "TRICORE_TOOLCHAIN_TASKING", "AURIX Tasking C/C++ toolchain");
                if (choice.Is(TricoreToolchainSelection.Tasking))
                {
                    Symbols.ArchToolchainTasking.Value = true;
                }

                choice.Option(TricoreToolchainSelection.Gnu, "TRICORE_TOOLCHAIN_GNU", "Generic GNU toolchain")
                    .Help("This option should work for any modern GNU toolchain (GCC 4.5 or newer)");
                if (choice.Is(TricoreToolchainSelection.Gnu))
                {
                    Symbols.ArchToolchainGnu.Value = true;
                }
            });

            ArchTc1v6 = this.Config<bool>("ARCH_TC1V6")
                .Default(false);
            if (Symbols.ArchTc1v6.Value)
            {
                Symbols.ArchHaveDebug.Value = true;
                Symbols.ArchHaveMpu.Value = true;
                Symbols.ArchHaveIrqtrigger.Value = true;
                Symbols.ArchHavePerfEvents.Value = true;
                Symbols.ArchHavePoweroff.Value = true;
                Symbols.ArchHavePerfEventsUserAccess.Value = true;
                Symbols.ArchHaveSetjmp.Value = true;
                Symbols.ArchHaveReset.Value = true;
                Symbols.ArchHaveTestset.Value = true;
                Symbols.ArchSetjmpH.Value = true;
            }

            ArchTc1v8 = this.Config<bool>("ARCH_TC1V8")
                .Default(false);
            if (Symbols.ArchTc1v8.Value)
            {
                Symbols.ArchDcache.Value = true;
                Symbols.ArchHaveDebug.Value = true;
                Symbols.ArchIcache.Value = true;
                Symbols.ArchHaveMpu.Value = true;
                Symbols.ArchHaveIrqtrigger.Value = true;
                Symbols.ArchHavePerfEvents.Value = true;
                Symbols.ArchHavePerfEventsUserAccess.Value = true;
                Symbols.ArchHavePoweroff.Value = true;
                Symbols.ArchHaveSetjmp.Value = true;
                Symbols.ArchHaveReset.Value = true;
                Symbols.ArchHaveTestset.Value = true;
                Symbols.ArchSetjmpH.Value = true;
            }

            ArchFamily = this.Config<string>("ARCH_FAMILY")
                .Default("tc1v6", when: () => ArchTc1v6.Value)
                .Default("tc1v8", when: () => ArchTc1v8.Value);

            ArchChipTc3xx = this.Config<bool>("ARCH_CHIP_TC3XX")
                .Help("Infineon aurix tc3xx (six cores)");
            if (Symbols.ArchChipTc3xx.Value)
            {
                Symbols.ArchTc1v6.Value = true;
                Symbols.ArchHaveAddrenv.Value = true;
                Symbols.ArchHaveI2creset.Value = true;
                Symbols.ArchMinimalVectortable.Value = true;
                Symbols.ArchMinimalVectortableDynamic.Value = true;
                Symbols.AlarmArch.Value = true;
                Symbols.Oneshot.Value = true;
                Symbols.OneshotCount.Value = true;
            }

            ArchChipTc4xx = this.Config<bool>("ARCH_CHIP_TC4XX")
                .Help("Infineon aurix tc4xx (six cores and one security core)");
            if (Symbols.ArchChipTc4xx.Value)
            {
                Symbols.ArchTc1v8.Value = true;
                Symbols.ArchHaveAddrenv.Value = true;
                if (!Symbols.TricoreCsrm.Raw)
                {
                    Symbols.ArchHaveFpu.Value = true;
                }
                Symbols.ArchHaveI2creset.Value = true;
                Symbols.ArchMinimalVectortable.Value = true;
                Symbols.ArchMinimalVectortableDynamic.Value = true;
                Symbols.AlarmArch.Value = true;
                Symbols.Oneshot.Value = true;
                Symbols.OneshotCount.Value = true;
                Symbols.HaveSecurityCore.Value = true;
            }

            ArchChipTc397 = this.Config<bool>("ARCH_CHIP_TC397")
                .Prompt("AURIX CHIP TC397");
            if (Symbols.ArchChipTc397.Value)
            {
                Symbols.ArchChipTc3xx.Value = true;
            }

            ArchChipTc4da = this.Config<bool>("ARCH_CHIP_TC4DA")
                .Prompt("AURIX CHIP TC4DA");
            if (Symbols.ArchChipTc4da.Value)
            {
                Symbols.ArchChipTc4xx.Value = true;
            }

            ArchChip = this.Config<string>("ARCH_CHIP")
                .Default("tc397", when: () => ArchChipTc397.Value)
                .Default("tc4da", when: () => ArchChipTc4da.Value);

            ArchDcacheAddr = this.Config<Hex>("ARCH_DCACHE_ADDR")
                .Prompt("AURIX Dcache base address")
                .Default(static () => RuleValue.From("0x7003C000"))
                .Help("AURIX Dcache base address, dcache line clear and invalidate need\nuse the address.");

            ArchMpuNsets = this.Config<int>("ARCH_MPU_NSETS")
                .Prompt("Protection sets number")
                .Default(7)
                .Help("The protection sets count");

            ArchMpuDataNregions = this.Config<int>("ARCH_MPU_DATA_NREGIONS")
                .Prompt("Data regions number")
                .Default(23)
                .Help("The data regions count");

            ArchMpuCodeNregions = this.Config<int>("ARCH_MPU_CODE_NREGIONS")
                .Prompt("Code regions variables")
                .Default(15)
                .Help("The code regions count");

            HaveSecurityCore = this.Config<bool>("HAVE_SECURITY_CORE")
                .Help("In addition to the 6 cores, tc4xx also has one more security core.");

            CpuCoreid = this.Config<int>("CPU_COREID")
                .Prompt("TRICORE CPU CORE ID")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("6"));

            if (ArchChipTc3xx.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Tricore.Src.Tc3xx.Tc3xxMenu>();
            }

            if (ArchChipTc4xx.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Tricore.Src.Tc4xx.Tc4xxMenu>();
            }

            if (ArchChipTc397.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Tricore.Src.Tc397.Tc397Menu>();
            }

            if (ArchChipTc4da.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Tricore.Src.Tc4da.Tc4daMenu>();
            }
        }
    }
}
