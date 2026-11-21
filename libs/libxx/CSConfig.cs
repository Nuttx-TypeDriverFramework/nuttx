using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libxx;

internal sealed class LibxxMenu : Menu
{
    public enum CLibrary { Libcxxnone, Libcxxtoolchain, Libcxx, Uclibcxx }
    public enum CLowLevelLibrarySelect { Libminiabi, Libcxxabi, Libsupcxx, LibsupcxxToolchain }
    public enum CLocaleAndStreamSelect { NoLocalization, MiniLocalization, Localization }
    public Config<bool> HaveCxx { get; private set; } = null!;
    public Config<bool> HaveCxxinitialize { get; private set; } = null!;
    public Choice<CLibrary> SelectedCLibrary { get; private set; } = null!;
    public Config<bool> Etl { get; private set; } = null!;
    public Choice<CLowLevelLibrarySelect> SelectedCLowLevelLibrarySelect { get; private set; } = null!;
    public Config<string> LibcxxabiVersion { get; private set; } = null!;
    public Config<string> LibstdcxxVersion { get; private set; } = null!;
    public Config<string> CxxStandard { get; private set; } = null!;
    public Config<bool> CxxException { get; private set; } = null!;
    public Config<bool> CxxRtti { get; private set; } = null!;
    public Config<bool> CxxWchar { get; private set; } = null!;
    public Choice<CLocaleAndStreamSelect> SelectedCLocaleAndStreamSelect { get; private set; } = null!;
    public Config<int> UclibcxxBufsize { get; private set; } = null!;
    public Config<string> LibcxxVersion { get; private set; } = null!;
    public Config<bool> LibcxxTest { get; private set; } = null!;

    internal LibxxMenu()
    {
        this.Comment("Basic CXX Support");

        HaveCxx = this.Config<bool>("HAVE_CXX")
            .Prompt("Have C++ compiler")
            .Default(false)
            .Help("Toolchain supports C++ and CXX, CXXFLAGS, and COMPILEXX have been\ndefined in the configurations Make.defs file.");

        HaveCxxinitialize = this.Config<bool>("HAVE_CXXINITIALIZE")
            .Prompt("Have C++ initialization")
            .Default(false)
            .Help("The platform-specific logic includes support for initialization\nof static C++ instances for this architecture and for the selected\ntoolchain.");

        if (HaveCxx.Value)
        {
            SelectedCLibrary = this.Choice<CLibrary>(choice =>
            {
                choice.Prompt("C++ Library");
                choice.Default(CLibrary.Libcxxnone);

                choice.Option(CLibrary.Libcxxnone, "LIBCXXNONE", "No default C++ Standard Template Library");

                choice.Option(CLibrary.Libcxxtoolchain, "LIBCXXTOOLCHAIN", "Toolchain C++ support")
                    .Help("Use Standard C++ library from toolchain.");
                if (choice.Is(CLibrary.Libcxxtoolchain))
                {
                    Symbols.HaveCxxinitialize.Value = true;
                }

                if (Symbols.TlsNelem.Raw > RuleValue.From("0"))
                {
                    choice.Option(CLibrary.Libcxx, "LIBCXX", "LLVM libc++ C++ Standard Library")
                        .Help("LLVM \"libc++\" C++ Standard Library\nhttps://libcxx.llvm.org/");
                    if (choice.Is(CLibrary.Libcxx))
                    {
                        Symbols.HaveCxxinitialize.Value = true;
                        Symbols.PthreadMutexTypes.Value = true;
                    }
                }

                if (Symbols.AllowGplComponents.Value)
                {
                    choice.Option(CLibrary.Uclibcxx, "UCLIBCXX", "uClibc++ Standard C++ Library")
                        .Help("uClibc++ C++ library\nhttps://cxx.uclibc.org/");
                    if (choice.Is(CLibrary.Uclibcxx))
                    {
                        Symbols.HaveCxxinitialize.Value = true;
                    }
                }
            });

            if (Symbols.AllowMitComponents.Value)
            {
                Etl = this.Config<bool>("ETL")
                    .Prompt("Embedded Template Library (ETL)")
                    .Help("ETL A C++ Template library for Embedded applications\nImplements C++ templates such as containers, string\nsingleton math without C++ STL libraries");
            }

            SelectedCLowLevelLibrarySelect = this.Choice<CLowLevelLibrarySelect>(choice =>
            {
                choice.Prompt("C++ low level library select");
                choice.Default(CLowLevelLibrarySelect.Libminiabi, when: () => SelectedCLibrary.Is(CLibrary.Libcxxnone));
                choice.Default(CLowLevelLibrarySelect.LibsupcxxToolchain);

                choice.Option(CLowLevelLibrarySelect.Libminiabi, "LIBMINIABI", "Basic C++ support")
                    .Help("A fragmentary C++ library that will allow to build only\nthe simplest of C++ applications. Only contain basic C++\nruntime support function.");

                choice.Option(CLowLevelLibrarySelect.Libcxxabi, "LIBCXXABI", "LLVM low level C++ Library")
                    .Help("LLVM \"libc++abi\" C++ Standard Library\nhttps://libcxxabi.llvm.org/\nSelect if your use libc++abi as lower level c++ library");

                choice.Option(CLowLevelLibrarySelect.Libsupcxx, "LIBSUPCXX", "GNU compile low level libsupc++")
                    .Help("Select if your compile libsupc++ and use libsupc++ as lower\nlevel c++ library.");

                choice.Option(CLowLevelLibrarySelect.LibsupcxxToolchain, "LIBSUPCXX_TOOLCHAIN", "GNU low level libsupc++")
                    .Help("Select if your toolchain provides libsupc++ and use toolchain libsupc++ as lower\nlevel c++ library.");
            });

            if (SelectedCLowLevelLibrarySelect.Is(CLowLevelLibrarySelect.Libcxxabi))
            {
                LibcxxabiVersion = this.Config<string>("LIBCXXABI_VERSION")
                    .Prompt("Select libcxxabi version")
                    .Default(static () => Symbols.LibcxxVersion.Raw, when: () => SelectedCLibrary.Is(CLibrary.Libcxx))
                    .Default("17.0.6", when: () => !SelectedCLibrary.Is(CLibrary.Libcxx));
            }

            if (SelectedCLowLevelLibrarySelect.Is(CLowLevelLibrarySelect.Libsupcxx))
            {
                LibstdcxxVersion = this.Config<string>("LIBSTDCXX_VERSION")
                    .Prompt("Select libstdcxx version")
                    .Default("14.2.0");
            }

            CxxStandard = this.Config<string>("CXX_STANDARD")
                .Prompt("Language standard")
                .Default("c++14", when: static () => Symbols.TricoreToolchainTasking.Value)
                .Default("gnu++20", when: () => SelectedCLibrary.Is(CLibrary.Libcxx))
                .Default("gnu++17", when: () => !SelectedCLibrary.Is(CLibrary.Libcxx))
                .Help("Possible values:\ngnu++98/c++98, gnu++11/c++11, gnu++14/c++14, gnu++17/c++17 and gnu++20/c++20");

            CxxException = this.Config<bool>("CXX_EXCEPTION")
                .Prompt("Enable Exception Support");

            CxxRtti = this.Config<bool>("CXX_RTTI")
                .Prompt("Enable RTTI Support");

            CxxWchar = this.Config<bool>("CXX_WCHAR")
                .Prompt("Enable Wide Character Support");

            SelectedCLocaleAndStreamSelect = this.Choice<CLocaleAndStreamSelect>(choice =>
            {
                choice.Prompt("C++ Locale and Stream select");
                choice.Default(CLocaleAndStreamSelect.NoLocalization);

                choice.Option(CLocaleAndStreamSelect.NoLocalization, "CXX_NO_LOCALIZATION", "No Locale and Stream Support");

                choice.Option(CLocaleAndStreamSelect.MiniLocalization, "CXX_MINI_LOCALIZATION", "Enable mini Locale and Stream Support");

                if (Symbols.LibcLocale.Value)
                {
                    choice.Option(CLocaleAndStreamSelect.Localization, "CXX_LOCALIZATION", "Enable Locale and Stream Support");
                }
            });

            if (SelectedCLibrary.Is(CLibrary.Uclibcxx))
            {
                UclibcxxBufsize = this.Config<int>("UCLIBCXX_BUFSIZE")
                    .Prompt("IO Stream/Container Buffer Size")
                    .Default(32);
            }

            if (SelectedCLibrary.Is(CLibrary.Libcxx))
            {
                LibcxxVersion = this.Config<string>("LIBCXX_VERSION")
                    .Prompt("Select libcxx version")
                    .Default("17.0.6");
            }

            if (SelectedCLibrary.Is(CLibrary.Libcxx) && CxxException.Value)
            {
                LibcxxTest = this.Config<bool>("LIBCXX_TEST")
                    .Prompt("LLVM Libcxx Library Test")
                    .Default(false);
            }
        }
    }
}
