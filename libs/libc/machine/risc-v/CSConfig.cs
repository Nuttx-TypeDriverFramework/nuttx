using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.RiscV;

internal sealed class RiscVMenu : Menu
{
    public Config<bool> RiscvStringFunction { get; private set; } = null!;
    public Config<bool> RiscvMemcpy { get; private set; } = null!;
    public Config<bool> RiscvMemset { get; private set; } = null!;
    public Config<bool> RiscvStrcmp { get; private set; } = null!;

    internal RiscVMenu()
    {
        if (Symbols.ArchToolchainGnu.Value)
        {
            RiscvStringFunction = this.Config<bool>("RISCV_STRING_FUNCTION")
                .Prompt("Enable optimized RISC-V specific string function")
                .Default(false);
            if (Symbols.RiscvStringFunction.Value)
            {
                Symbols.RiscvMemcpy.Value = true;
                Symbols.RiscvMemset.Value = true;
                Symbols.RiscvStrcmp.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            RiscvMemcpy = this.Config<bool>("RISCV_MEMCPY")
                .Prompt("Enable optimized memcpy() for RISC-V")
                .Help("Enable optimized RISC-V specific memcpy() library function");
            if (Symbols.RiscvMemcpy.Value)
            {
                Symbols.LibcArchMemcpy.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            RiscvMemset = this.Config<bool>("RISCV_MEMSET")
                .Prompt("Enable optimized memset() for RISC-V")
                .Default(false)
                .Help("Enable optimized RISC-V specific memset() library function");
            if (Symbols.RiscvMemset.Value)
            {
                Symbols.LibcArchMemset.Value = true;
            }
        }

        if (Symbols.ArchToolchainGnu.Value)
        {
            RiscvStrcmp = this.Config<bool>("RISCV_STRCMP")
                .Prompt("Enable optimized strcmp() for RISC-V")
                .Default(false)
                .Help("Enable optimized RISC-V specific strcmp() library function");
            if (Symbols.RiscvStrcmp.Value)
            {
                Symbols.LibcArchStrcmp.Value = true;
            }
        }
    }
}
