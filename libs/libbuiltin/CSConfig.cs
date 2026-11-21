using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libbuiltin;

internal sealed class LibbuiltinMenu : Menu
{
    public enum BuiltinToolchainSupport { CompilerRt, Toolchain }
    public enum CodeCoverageAnalysisSupport { CompilerRt, Mini, Toolchain, None }
    public enum BuiltinProfileSupport { Mini, None }
    public Config<bool> LibBuiltin { get; private set; } = null!;
    public Config<bool> LibCompilerRt { get; private set; } = null!;
    public Choice<BuiltinToolchainSupport> SelectedBuiltinToolchainSupport { get; private set; } = null!;
    public Choice<CodeCoverageAnalysisSupport> SelectedCodeCoverageAnalysisSupport { get; private set; } = null!;
    public Config<bool> CoverageGcovDumpReboot { get; private set; } = null!;
    public Config<string> CoverageDefaultPrefixStrip { get; private set; } = null!;
    public Config<string> CoverageDefaultPrefix { get; private set; } = null!;
    public Choice<BuiltinProfileSupport> SelectedBuiltinProfileSupport { get; private set; } = null!;
    public Config<bool> CoverageAll { get; private set; } = null!;
    public Config<bool> ProfileAll { get; private set; } = null!;
    public Config<string> LibCompilerRtVersion { get; private set; } = null!;
    public Config<bool> LibCompilerRtHasBfloat16 { get; private set; } = null!;

    internal LibbuiltinMenu()
    {
        this.Comment("Toolchain Library Support");

        LibBuiltin = this.Config<bool>("LIB_BUILTIN");

        LibCompilerRt = this.Config<bool>("LIB_COMPILER_RT");

        SelectedBuiltinToolchainSupport = this.Choice<BuiltinToolchainSupport>(choice =>
        {
            choice.Prompt("Builtin toolchain support");
            choice.Default(BuiltinToolchainSupport.Toolchain);
            choice.Help("Select the builtin library");

            if (Symbols.ArchToolchainGnu.Value)
            {
                choice.Option(BuiltinToolchainSupport.CompilerRt, "BUILTIN_COMPILER_RT", "Builtin LLVM libclang_rt.builtins")
                    .Help("Compile the LLVM Compiler-rt library into the OS.");
                if (choice.Is(BuiltinToolchainSupport.CompilerRt))
                {
                    Symbols.LibBuiltin.Value = true;
                    Symbols.LibCompilerRt.Value = true;
                }
            }

            choice.Option(BuiltinToolchainSupport.Toolchain, "BUILTIN_TOOLCHAIN", "Link toolchain builtin library to the OS");
        });

        SelectedCodeCoverageAnalysisSupport = this.Choice<CodeCoverageAnalysisSupport>(choice =>
        {
            choice.Prompt("Code coverage analysis support");
            choice.Default(CodeCoverageAnalysisSupport.None);
            choice.Help("Select the code coverage analysis library");

            if (Symbols.ArchToolchainClang.Value)
            {
                choice.Option(CodeCoverageAnalysisSupport.CompilerRt, "COVERAGE_COMPILER_RT", "Builtin libclang_rt.profile")
                    .Help("Compile the LLVM Compiler-rt library into the OS.\nSupport adding native rich compilation options \"-fprofile-xxx\"");
                if (choice.Is(CodeCoverageAnalysisSupport.CompilerRt))
                {
                    Symbols.LibBuiltin.Value = true;
                    Symbols.LibCompilerRt.Value = true;
                }
            }

            choice.Option(CodeCoverageAnalysisSupport.Mini, "COVERAGE_MINI", "Builtin code coverage analysis mini library")
                .Help("This is a mini version of the library, which is\nused for code coverage analysis. If the toolchain\nis clang, only support the compilation option\n\"-fprofile-instr-generate -fcoverage-mapping\"");
            if (choice.Is(CodeCoverageAnalysisSupport.Mini))
            {
                Symbols.LibBuiltin.Value = true;
            }

            if (Symbols.ArchToolchainGcc.Value)
            {
                if (Symbols.HaveCxxinitialize.Value)
                {
                    choice.Option(CodeCoverageAnalysisSupport.Toolchain, "COVERAGE_TOOLCHAIN", "Link toolchain gcov library to the OS")
                        .Help("Link the toolchain coverage library to the OS.");
                }
            }

            choice.Option(CodeCoverageAnalysisSupport.None, "COVERAGE_NONE", "Disable coverage function");
        });

        CoverageGcovDumpReboot = this.Config<bool>("COVERAGE_GCOV_DUMP_REBOOT")
            .Prompt("Dump gcov data on reboot")
            .Default(false)
            .Help("Dump gcov data on reboot, this will cause the gcov data to be\ndumped to the default path when the system is rebooted.");

        CoverageDefaultPrefixStrip = this.Config<string>("COVERAGE_DEFAULT_PREFIX_STRIP")
            .Prompt("Default gcov dump path prefix strip")
            .Default("0")
            .Help("The default prefix strip of the gcov data");

        CoverageDefaultPrefix = this.Config<string>("COVERAGE_DEFAULT_PREFIX")
            .Prompt("Default gcov dump path prefix")
            .Default("/data")
            .Help("The default prefix to store the gcov data");

        SelectedBuiltinProfileSupport = this.Choice<BuiltinProfileSupport>(choice =>
        {
            choice.Prompt("Builtin profile support");
            choice.Default(BuiltinProfileSupport.None);
            choice.Help("Select the profile library");

            choice.Option(BuiltinProfileSupport.Mini, "PROFILE_MINI", "Enable mini gprof profiling")
                .Help("Enable gprof profiling support.  This will cause the compiler to\ngenerate additional code to support profiling.  This will also\ncause the linker to include the gmon.out file in the final\nexecutable.\nAdd the \"-pg\" parameter to the Makefile when compiling to obtain\nthe function call graph of the specified module. If you do this,\nplease enable \"CONFIG_FRAME_POINTER\"");
            if (choice.Is(BuiltinProfileSupport.Mini))
            {
                Symbols.LibBuiltin.Value = true;
            }

            choice.Option(BuiltinProfileSupport.None, "PROFILE_NONE", "None profile support");
        });

        if (!SelectedCodeCoverageAnalysisSupport.Is(CodeCoverageAnalysisSupport.None))
        {
            CoverageAll = this.Config<bool>("COVERAGE_ALL")
                .Prompt("Enable code coverage for all module")
                .Default(false)
                .Help("Enable code coverage for all code, it will instrument\nall code, which will cause a large performance penalty for the code.\nIf use GCC, it will add the '-fprofile-generate\n-ftest-coverage' parameter to all module.\nIf use Clang, it will add the '-fprofile-instr-generate\n-fcoverage-mapping' parameter to all module.\nThe data can then be printed nsh run \"gcov dump -d /xxx/xxx\"");
        }

        if (Symbols.FramePointer.Value && !SelectedBuiltinProfileSupport.Is(BuiltinProfileSupport.None))
        {
            ProfileAll = this.Config<bool>("PROFILE_ALL")
                .Prompt("Enable gprof call graph for all modules")
                .Default(false)
                .Help("Enable gprof profiling for all code, it will instrument\nall code, which will cause a large performance penalty for the code.\nYou can add the '-pg' parameter to the specified module in the\nmakefile to only analyze the content of the module.");
        }

        if (LibCompilerRt.Value)
        {
            LibCompilerRtVersion = this.Config<string>("LIB_COMPILER_RT_VERSION")
                .Prompt("Select LLVM Compiler-rt version")
                .Default("17.0.1");
        }

        if (LibCompilerRt.Value)
        {
            LibCompilerRtHasBfloat16 = this.Config<bool>("LIB_COMPILER_RT_HAS_BFLOAT16")
                .Prompt("Enable support for bfloat16 in Compiler-rt")
                .Default(false);
        }
    }
}
