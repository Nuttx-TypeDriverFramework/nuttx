using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.X8664.Src.Common;

internal sealed class CommonMenu : Menu
{
    public enum X8664IdleLoopOptions { Default, Nop, Mwait }
    public Config<int> ArchX8664PgpoolSize { get; private set; } = null!;
    public Config<bool> ArchX8664Acpi { get; private set; } = null!;
    public Config<bool> ArchX8664AcpiDump { get; private set; } = null!;
    public Config<bool> ArchX8664AcpiBios { get; private set; } = null!;
    public Choice<X8664IdleLoopOptions> SelectedX8664IdleLoopOptions { get; private set; } = null!;
    public Config<Hex> ArchX8664IdleMwaitEcx { get; private set; } = null!;
    public Config<bool> ArchX8664HaveXsave { get; private set; } = null!;
    public Config<bool> ArchX8664Mmx { get; private set; } = null!;
    public Config<bool> ArchX8664Sse { get; private set; } = null!;
    public Config<bool> ArchX8664Sse2 { get; private set; } = null!;
    public Config<bool> ArchX8664Sse3 { get; private set; } = null!;
    public Config<bool> ArchX8664Ssse3 { get; private set; } = null!;
    public Config<bool> ArchX8664Sse41 { get; private set; } = null!;
    public Config<bool> ArchX8664Sse42 { get; private set; } = null!;
    public Config<bool> ArchX8664Sse4a { get; private set; } = null!;
    public Config<bool> ArchX8664Fma { get; private set; } = null!;
    public Config<bool> ArchX8664Avx { get; private set; } = null!;
    public Config<bool> ArchX8664Avx512 { get; private set; } = null!;
    public Config<bool> ArchX8664Avx512pf { get; private set; } = null!;
    public Config<bool> ArchX8664Avx512er { get; private set; } = null!;
    public Config<bool> ArchX8664Avx512cd { get; private set; } = null!;
    public Config<bool> ArchX8664Avx512vl { get; private set; } = null!;
    public Config<bool> ArchX8664Avx512bw { get; private set; } = null!;
    public Config<bool> ArchX8664Avx512dq { get; private set; } = null!;
    public Config<bool> ArchX8664Avx512ifma { get; private set; } = null!;
    public Config<bool> ArchX8664Avx512vbmi { get; private set; } = null!;

    internal CommonMenu()
    {
        if (Symbols.ArchX8664.Value)
        {
            this.Comment("Common Configuration Options");

            if (!Symbols.ArchPgpoolMapping.Value && Symbols.MmPgalloc.Value)
            {
                ArchX8664PgpoolSize = this.Config<int>("ARCH_X86_64_PGPOOL_SIZE")
                    .Prompt("Page pool size")
                    .Default(8192000)
                    .Help("Page pool size if ARCH_PGPOOL_MAPPING is not enabled");
            }

            ArchX8664Acpi = this.Config<bool>("ARCH_X86_64_ACPI")
                .Prompt("ACPI support")
                .Default(true)
                .Help("Select to enable ACPI parser.");

            if (ArchX8664Acpi.Value)
            {
                ArchX8664AcpiDump = this.Config<bool>("ARCH_X86_64_ACPI_DUMP")
                    .Prompt("ACPI dump")
                    .Default(static () => Symbols.DebugFeatures.Value)
                    .Help("Select to dump ACPI tables.");

                ArchX8664AcpiBios = this.Config<bool>("ARCH_X86_64_ACPI_BIOS")
                    .Prompt("Look for ACPI RSDP in BIOS legacy region")
                    .Default(true)
                    .Help("Look for RSDP in BIOS legacy region (0x000e0000-0x000fffff).");
            }

            SelectedX8664IdleLoopOptions = this.Choice<X8664IdleLoopOptions>(choice =>
            {
                choice.Prompt("x86_64 Idle Loop Options");
                choice.Default(X8664IdleLoopOptions.Default);

                choice.Option(X8664IdleLoopOptions.Default, "ARCH_X86_64_IDLE_DEFAULT", "Idle Loop - HLT")
                    .Help("Use HLT instruction in IDLE loop.");

                choice.Option(X8664IdleLoopOptions.Nop, "ARCH_X86_64_IDLE_NOP", "Idle Loop - NOP")
                    .Help("Use NOP instruction in IDLE loop.\nThis can prevent VM exit in some virtualized environments,\nthereby improving real-time performance.");

                choice.Option(X8664IdleLoopOptions.Mwait, "ARCH_X86_64_IDLE_MWAIT", "Idle Loop - MWAIT")
                    .Help("Use MONITOR/MWAIT instruction in IDLE loop.");
            });

            if (SelectedX8664IdleLoopOptions.Is(X8664IdleLoopOptions.Mwait))
            {
                ArchX8664IdleMwaitEcx = this.Config<Hex>("ARCH_X86_64_IDLE_MWAIT_ECX")
                    .Prompt("Idle MWAIT ECX value")
                    .Default(static () => RuleValue.From("0x0"))
                    .Range(static () => RuleValue.From("0x0"), static () => RuleValue.From("0xF"))
                    .Help("MWAIT ECX indicates the C-States\n(0x0 for C1, 0x1 for C1E and so on).");
            }

            ArchX8664HaveXsave = this.Config<bool>("ARCH_X86_64_HAVE_XSAVE")
                .Prompt("XSAVE support")
                .Default(true)
                .Help("Select to enable the use of XSAVE and FPU/SSE/AVX functions\nof x86_64");

            if (Symbols.ArchHaveMmx.Value)
            {
                ArchX8664Mmx = this.Config<bool>("ARCH_X86_64_MMX")
                    .Prompt("MMX support")
                    .Default(true);
            }

            if (Symbols.ArchHaveSse.Value)
            {
                ArchX8664Sse = this.Config<bool>("ARCH_X86_64_SSE")
                    .Prompt("SSE support")
                    .Default(true);
            }

            if (Symbols.ArchHaveSse2.Value)
            {
                ArchX8664Sse2 = this.Config<bool>("ARCH_X86_64_SSE2")
                    .Prompt("SSE2 support")
                    .Default(true);
            }

            if (Symbols.ArchHaveSse3.Value)
            {
                ArchX8664Sse3 = this.Config<bool>("ARCH_X86_64_SSE3")
                    .Prompt("SSE3 support")
                    .Default(false);
            }

            if (Symbols.ArchHaveSsse3.Value)
            {
                ArchX8664Ssse3 = this.Config<bool>("ARCH_X86_64_SSSE3")
                    .Prompt("SSSE3 support")
                    .Default(false);
            }

            if (Symbols.ArchHaveSse41.Value)
            {
                ArchX8664Sse41 = this.Config<bool>("ARCH_X86_64_SSE41")
                    .Prompt("SSE41 support")
                    .Default(false);
            }

            if (Symbols.ArchHaveSse42.Value)
            {
                ArchX8664Sse42 = this.Config<bool>("ARCH_X86_64_SSE42")
                    .Prompt("SSE42 support")
                    .Default(false);
            }

            if (Symbols.ArchHaveSse4a.Value)
            {
                ArchX8664Sse4a = this.Config<bool>("ARCH_X86_64_SSE4A")
                    .Prompt("SSE4A support")
                    .Default(false);
            }

            if (Symbols.ArchHaveFma.Value && Symbols.ArchX8664Avx.Value)
            {
                ArchX8664Fma = this.Config<bool>("ARCH_X86_64_FMA")
                    .Prompt("FMA support")
                    .Default(false);
            }

            if (Symbols.ArchHaveAvx.Value)
            {
                ArchX8664Avx = this.Config<bool>("ARCH_X86_64_AVX")
                    .Prompt("AVX support")
                    .Default(false);
            }

            if (Symbols.ArchHaveAvx512.Value)
            {
                ArchX8664Avx512 = this.Config<bool>("ARCH_X86_64_AVX512")
                    .Prompt("AVX512 support")
                    .Default(false);
            }

            if (ArchX8664Avx512.Value)
            {
                ArchX8664Avx512pf = this.Config<bool>("ARCH_X86_64_AVX512PF")
                    .Prompt("AVX512 Prefetch Instructions (AVX512PF)")
                    .Default(false);

                ArchX8664Avx512er = this.Config<bool>("ARCH_X86_64_AVX512ER")
                    .Prompt("AVX512 Exponential and Reciprocal Instructions (AVX512ER)")
                    .Default(false);

                ArchX8664Avx512cd = this.Config<bool>("ARCH_X86_64_AVX512CD")
                    .Prompt("AVX512 Conflict Detection Instructions (AVX512CD)")
                    .Default(false);

                ArchX8664Avx512vl = this.Config<bool>("ARCH_X86_64_AVX512VL")
                    .Prompt("AVX512 Vector Length Extensions (AVX512VL)")
                    .Default(false);

                ArchX8664Avx512bw = this.Config<bool>("ARCH_X86_64_AVX512BW")
                    .Prompt("AVX512 Byte and Word Instructions (AVX512BW)")
                    .Default(false);

                ArchX8664Avx512dq = this.Config<bool>("ARCH_X86_64_AVX512DQ")
                    .Prompt("AVX512 Doubleword and Quadword Instructions (AVX512DQ)")
                    .Default(false);

                ArchX8664Avx512ifma = this.Config<bool>("ARCH_X86_64_AVX512IFMA")
                    .Prompt("AVX512 Integer Fused Multiply-Add Instructions (AVX512IFMA)")
                    .Default(false);

                ArchX8664Avx512vbmi = this.Config<bool>("ARCH_X86_64_AVX512VBMI")
                    .Prompt("AVX512 Vector Bit Manipulation Instructions (AVX512VBMI)")
                    .Default(false);
            }
        }
    }
}
