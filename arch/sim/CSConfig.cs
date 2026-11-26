using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Sim;

internal sealed class SimMenu : Menu
{
    public enum HostCpuType { X8664, X86, Arm, Arm64 }
    public enum ToolchainSelection { Gcc, Clang }
    public enum X6464Abi { Systemv, Microsoft }
    public enum SimulationAtAFixedCadenceInNearRealTime { Sleep, Signal }
    public enum SimulatedNetworkInterface { Netdev, Netusrsock }
    public enum SimulatedNetworkDeviceType { Tap, Vpnkit }
    public enum SimulationNetworkType { HostRoute, Bridge }
    public Choice<HostCpuType> SelectedHostCpuType { get; private set; } = null!;
    public Config<string> ArchChip { get; private set; } = null!;
    public Choice<ToolchainSelection> SelectedToolchainSelection { get; private set; } = null!;
    public Config<bool> SimM32 { get; private set; } = null!;
    public Config<bool> SimCygwinDecorated { get; private set; } = null!;
    public Config<bool> SimAsan { get; private set; } = null!;
    public Config<bool> SimUbsan { get; private set; } = null!;
    public Config<bool> SimUbsanDummy { get; private set; } = null!;
    public Config<bool> SimProfile { get; private set; } = null!;
    public Choice<X6464Abi> SelectedX6464Abi { get; private set; } = null!;
    public Choice<SimulationAtAFixedCadenceInNearRealTime> SelectedSimulationAtAFixedCadenceInNearRealTime { get; private set; } = null!;
    public Config<int> SimWalltimeRatio { get; private set; } = null!;
    public Config<int> SimLoopInterval { get; private set; } = null!;
    public Config<int> SimStacksizeAdjustment { get; private set; } = null!;
    public Config<bool> SimHostfs { get; private set; } = null!;
    public Config<bool> SimImagepathAsCwd { get; private set; } = null!;
    public Choice<SimulatedNetworkInterface> SelectedSimulatedNetworkInterface { get; private set; } = null!;
    public Choice<SimulatedNetworkDeviceType> SelectedSimulatedNetworkDeviceType { get; private set; } = null!;
    public Config<int> SimNetdevMtu { get; private set; } = null!;
    public Config<int> SimNetdevNumber { get; private set; } = null!;
    public Config<string> SimNetdevVpnkitPath { get; private set; } = null!;
    public Choice<SimulationNetworkType> SelectedSimulationNetworkType { get; private set; } = null!;
    public Config<string> SimNetBridgeDevice { get; private set; } = null!;
    public Config<int> SimOffloadNumBuffers { get; private set; } = null!;
    public Config<int> SimOffloadBufferNumbytes { get; private set; } = null!;
    public Config<string> SimCustomDataSection { get; private set; } = null!;

    internal SimMenu()
    {
        if (Symbols.ArchSim.Value)
        {
            this.Comment("Simulation Configuration Options");

            SelectedHostCpuType = this.Choice<HostCpuType>(choice =>
            {
                choice.Prompt("Host CPU Type");
                choice.Default(HostCpuType.X8664);

                choice.Option(HostCpuType.X8664, "HOST_X86_64", "x86_64");
                if (choice.Is(HostCpuType.X8664))
                {
                    if (!Symbols.SimM32.Value)
                    {
                        Symbols.Arch64Bit.Value = true;
                    }
                    Symbols.ArchHaveStackcheck.Value = true;
                    Symbols.ArchHaveMathH.Value = true;
                }

                choice.Option(HostCpuType.X86, "HOST_X86", "x86");
                if (choice.Is(HostCpuType.X86))
                {
                    Symbols.ArchHaveStackcheck.Value = true;
                }

                choice.Option(HostCpuType.Arm, "HOST_ARM", "arm");
                if (choice.Is(HostCpuType.Arm))
                {
                    Symbols.ArchHaveStackcheck.Value = true;
                }

                choice.Option(HostCpuType.Arm64, "HOST_ARM64", "arm64");
                if (choice.Is(HostCpuType.Arm64))
                {
                    if (!Symbols.SimM32.Value)
                    {
                        Symbols.Arch64Bit.Value = true;
                    }
                    Symbols.ArchHaveStackcheck.Value = true;
                }
            });

            ArchChip = this.Config<string>("ARCH_CHIP")
                .Default("sim");

            SelectedToolchainSelection = this.Choice<ToolchainSelection>(choice =>
            {
                choice.Prompt("Toolchain Selection");
                choice.Default(ToolchainSelection.Clang, when: static () => Symbols.HostMacos.Value);
                choice.Default(ToolchainSelection.Gcc);

                choice.Option(ToolchainSelection.Gcc, "SIM_TOOLCHAIN_GCC", "Generic GNU toolchain");
                if (choice.Is(ToolchainSelection.Gcc))
                {
                    Symbols.ArchToolchainGcc.Value = true;
                }

                choice.Option(ToolchainSelection.Clang, "SIM_TOOLCHAIN_CLANG", "LLVM Clang toolchain");
                if (choice.Is(ToolchainSelection.Clang))
                {
                    Symbols.ArchToolchainClang.Value = true;
                }
            });

            if (SelectedHostCpuType.Is(HostCpuType.X8664))
            {
                SimM32 = this.Config<bool>("SIM_M32")
                    .Prompt("Build 32-bit simulation on 64-bit machine")
                    .Default(false)
                    .Help("Simulation context switching is based on logic like setjmp and longjmp.  This\ncontext switching is only available for 32-bit targets.  On 64-bit machines,\nthis context switching will fail.\n\nThe workaround on 64-bit machines for now is to build for a 32-bit target on the\n64-bit machine.  The workaround for this issue has been included in NuttX 6.15 and\nbeyond.  For those versions, you must add SIM_M32=y to the .config file in\norder to enable building a 32-bit image on a 64-bit platform.");
            }

            if (Symbols.WindowsCygwin.Value)
            {
                SimCygwinDecorated = this.Config<bool>("SIM_CYGWIN_DECORATED")
                    .Prompt("Decorated Cygwin names")
                    .Default(false)
                    .Help("Older versions of Cygwin tools decorated C symbol names by adding an\nunderscore to the beginning of the symbol name.  Newer versions of\nCygwin do not seem to do this.\n\nHow do you know if you need this option?  You could look at the generated\nsymbol tables to see if there are underscore characters at the beginning\nof the symbol names.  Or, if you need this option, the simulation will not\nrun:  It will crash early, probably in some function due to the failure to\nallocate memory.");
            }

            if (!Symbols.MmKasan.Value && Symbols.MmUmmCustomizeManager.Value && Symbols.FramePointer.Value)
            {
                SimAsan = this.Config<bool>("SIM_ASAN")
                    .Prompt("Address Sanitizer")
                    .Default(false)
                    .Help("AddressSanitizer (ASan) is a fast compiler-based tool for detecting memory\nbugs in native code.");
            }

            if (!Symbols.MmUbsan.Value && Symbols.FramePointer.Value)
            {
                SimUbsan = this.Config<bool>("SIM_UBSAN")
                    .Prompt("Undefined Behaviour Sanitizer")
                    .Default(false)
                    .Help("Compile-time instrumentation is used to detect various undefined behaviours\nat runtime.");
            }

            if (SimUbsan.Value)
            {
                SimUbsanDummy = this.Config<bool>("SIM_UBSAN_DUMMY")
                    .Prompt("Bypass Undefined Behaviour Sanitizer")
                    .Default(false)
                    .Help("Keep SIM_UBSAN compile time but disable runtime actions.");
            }

            if (Symbols.ProfileNone.Value)
            {
                SimProfile = this.Config<bool>("SIM_PROFILE")
                    .Prompt("Enable gprof")
                    .Default(false)
                    .Help("Enable support gprof profiling tool.");
            }

            if ((RuleValue)(SelectedHostCpuType.Is(HostCpuType.X8664)) & !Symbols.Sim32.Raw)
            {
                SelectedX6464Abi = this.Choice<X6464Abi>(choice =>
                {
                    choice.Prompt("X64_64 ABI");
                    choice.Default(X6464Abi.Systemv, when: static () => Symbols.HostLinux.Value);
                    choice.Default(X6464Abi.Microsoft, when: static () => Symbols.HostWindows.Value);

                    choice.Option(X6464Abi.Systemv, "SIM_X8664_SYSTEMV", "System V AMD64 ABI")
                        .Help("The calling convention of the System V AMD64 ABI is followed on Solaris,\nLinux, FreeBSD, macOS, and other UNIX-like or POSIX-compliant operating\nsystems. The first six integer or pointer arguments are passed in registers\nRDI, RSI, RDX, RCX, R8, and R9, while XMM0, XMM1, XMM2, XMM3, XMM4, XMM5,\nXMM6 and XMM7 are used for floating point arguments. For system calls, R10\nis used instead of RCX.  As in the Microsoft x64 calling convention,\nadditional arguments are passed on the stack and the return value is stored\nin RAX.\n\nRegisters RBP, RBX, and R12-R15 are callee-save registers; all others must\nbe saved by the caller if they wish to preserve their values.\n\nUnlike the Microsoft calling convention, a shadow space is not provided; on\nfunction entry, the return address is adjacent to the seventh integer argument\non the stack.");

                    choice.Option(X6464Abi.Microsoft, "SIM_X8664_MICROSOFT", "Microsoft x64 calling convention")
                        .Help("The Microsoft x64 calling convention is followed on Microsoft Windows and\npre-boot UEFI (for long mode on x86-64). It uses registers RCX, RDX, R8,\nR9 for the first four integer or pointer arguments (in that order), and\nXMM0, XMM1, XMM2, XMM3 are used for floating point arguments. Additional\narguments are pushed onto the stack (right to left). Integer return\nvalues (similar to x86) are returned in RAX if 64 bits or less. Floating\npoint return values are returned in XMM0. Parameters less than 64 bits\nlong are not zero extended; the high bits are not zeroed.");
                });
            }

            SelectedSimulationAtAFixedCadenceInNearRealTime = this.Choice<SimulationAtAFixedCadenceInNearRealTime>(choice =>
            {
                choice.Prompt("Simulation at a fixed cadence in near real-time");
                choice.Default(SimulationAtAFixedCadenceInNearRealTime.Sleep);

                choice.Option(SimulationAtAFixedCadenceInNearRealTime.Sleep, "SIM_WALLTIME_SLEEP", "Execution the simulation in near real-time using host sleep")
                    .Help("NOTE: This configuration setting will cause the sim target's IDLE loop to delay\non each call so that the system \"timer interrupt\" is called at a rate approximately\ncorrect for the system timer tick rate.  With this definition in the configuration,\nsleep() behavior is more or less normal.");

                choice.Option(SimulationAtAFixedCadenceInNearRealTime.Signal, "SIM_WALLTIME_SIGNAL", "Execute the simulation using a host timer")
                    .Help("Run the NuttX simulation using a host timer that delivers periodic SIGALRM\nevents at a tick rate specified by CONFIG_USEC_PER_TICK. Enabling this option\nwill generate the timer 'tick' events from the host timer at a fixed rate.\nThe simulated 'tick' events from Idle task are no longer sent.");
            });

            SimWalltimeRatio = this.Config<int>("SIM_WALLTIME_RATIO")
                .Prompt("Simulated time ratio in percent relative to real time")
                .Default(100)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("100000"))
                .Help("Set the ratio of simulated time to real time in percent.\n100 means real-time (default).  200 means simulated time advances\ntwice as fast as real time.  50 means half speed.\nThis can also be overridden at runtime with --sim-rt-ratio=<percent>.");

            SimLoopInterval = this.Config<int>("SIM_LOOP_INTERVAL")
                .Prompt("loop interval in ms")
                .Default(10)
                .Help("Loop event sleep time");

            SimStacksizeAdjustment = this.Config<int>("SIM_STACKSIZE_ADJUSTMENT")
                .Prompt("The adjustment of stack size for sim")
                .Default(65536)
                .Help("The adjustment of stack size for sim. When the task is created,\nthe stack size is increased by this amount.");

            if (Symbols.FsHostfs.Value)
            {
                SimHostfs = this.Config<bool>("SIM_HOSTFS")
                    .Prompt("Simulated HostFS")
                    .Help("Access host filesystem through HostFS.");
            }

            SimImagepathAsCwd = this.Config<bool>("SIM_IMAGEPATH_AS_CWD")
                .Prompt("Simulator switch working directory")
                .Default(false)
                .Help("If this option is enabled, the working path of nuttx will be modified\nto the folder where the nuttx file is located.\nIt affects the file access of hostfs, which will start looking for\nfiles based on the nuttx image folder.\nOtherwise the default $CWD will be used as the starting path for the search.\nAbsolute paths are never affected.");

            if (Symbols.Net.Value)
            {
                SelectedSimulatedNetworkInterface = this.Choice<SimulatedNetworkInterface>(choice =>
                {
                    choice.Prompt("Simulated Network Interface");
                    choice.Default(SimulatedNetworkInterface.Netdev);
                    choice.Optional();

                    choice.Option(SimulatedNetworkInterface.Netdev, "SIM_NETDEV", "Simulated Network Device")
                        .Help("Build in support for a simulated network device.");
                    if (choice.Is(SimulatedNetworkInterface.Netdev))
                    {
                        Symbols.ArchHaveNetdevStatistics.Value = true;
                        Symbols.SchedLpwork.Value = true;
                        Symbols.NetEthernet.Value = true;
                    }

                    choice.Option(SimulatedNetworkInterface.Netusrsock, "SIM_NETUSRSOCK", "Simulated Network Device with Native Stack via usrsock")
                        .Help("Built-in support for a simulated network device using native stack via usrsock");
                    if (choice.Is(SimulatedNetworkInterface.Netusrsock))
                    {
                        Symbols.NetUsrsock.Value = true;
                    }
                });
            }

            if (SelectedSimulatedNetworkInterface.Is(SimulatedNetworkInterface.Netdev))
            {
                SelectedSimulatedNetworkDeviceType = this.Choice<SimulatedNetworkDeviceType>(choice =>
                {
                    choice.Prompt("Simulated Network Device Type");
                    choice.Default(SimulatedNetworkDeviceType.Tap);

                    if (Symbols.HostLinux.Value || Symbols.HostWindows.Value)
                    {
                        choice.Option(SimulatedNetworkDeviceType.Tap, "SIM_NETDEV_TAP", "Simulated Network Device with TAP/WPCAP")
                            .Help("Build in support for a simulated network device using a TAP device on Linux or\nWPCAP on Windows.");
                    }

                    choice.Option(SimulatedNetworkDeviceType.Vpnkit, "SIM_NETDEV_VPNKIT", "Simulated Network Device with VPNKit")
                        .Help("Build in support for a simulated network device using VPNKit.");
                });

                SimNetdevMtu = this.Config<int>("SIM_NETDEV_MTU")
                    .Prompt("The MTU of Simulated Network Device")
                    .Default(1500)
                    .Range(static () => RuleValue.From("1280"), static () => RuleValue.From("65535"), when: static () => Symbols.NetIpv6.Value)
                    .Range(static () => RuleValue.From("576"), static () => RuleValue.From("65535"), when: static () => !Symbols.NetIpv6.Value)
                    .Help("The MTU of the network devices.");

                if (SelectedSimulatedNetworkInterface.Is(SimulatedNetworkInterface.Netdev))
                {
                    SimNetdevNumber = this.Config<int>("SIM_NETDEV_NUMBER")
                        .Prompt("Number of Simulated Network Device")
                        .Default(1)
                        .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8"))
                        .Help("The number of simulated network devices.\n\nNote that only one network device will be brought up by netinit automatically,\nothers will be kept in DOWN state by default.");
                }
            }

            if (SelectedSimulatedNetworkDeviceType.Is(SimulatedNetworkDeviceType.Vpnkit))
            {
                SimNetdevVpnkitPath = this.Config<string>("SIM_NETDEV_VPNKIT_PATH")
                    .Prompt("Unix domain socket to communicate with VPNKit")
                    .Default("/tmp/vpnkit-nuttx");
            }

            if (Symbols.HostLinux.Value)
            {
                if (SelectedSimulatedNetworkDeviceType.Is(SimulatedNetworkDeviceType.Tap))
                {
                    SelectedSimulationNetworkType = this.Choice<SimulationNetworkType>(choice =>
                    {
                        choice.Prompt("Simulation Network Type");
                        choice.Default(SimulationNetworkType.HostRoute);

                        choice.Option(SimulationNetworkType.HostRoute, "SIM_NET_HOST_ROUTE", "Use local host route")
                            .Help("Add a host route for the simulation that points to the created tap device.  The\nsimulation will not be able to access the public network unless iptables is\nconfigured to masquerade for it.  See boards/sim/sim sim/NETWORK-LINUX.txt\nfor more information.");

                        choice.Option(SimulationNetworkType.Bridge, "SIM_NET_BRIDGE", "Attach to Linux bridge")
                            .Help("Add the created tap device to the specified bridge.  You will need to manually\nconfigure the bridge IP address (if any) and routes that point to the bridge.\nSee boards/sim/sim/sim/NETWORK-LINUX.txt for more information.");
                    });
                }
            }

            if (SelectedSimulationNetworkType.Is(SimulationNetworkType.Bridge))
            {
                SimNetBridgeDevice = this.Config<string>("SIM_NET_BRIDGE_DEVICE")
                    .Prompt("Bridge device to attach")
                    .Default("nuttx0")
                    .Help("The name of the bridge device (as passed to \"brctl create\") to which the simulation's\nTAP interface should be added.");
            }

            SimOffloadNumBuffers = this.Config<int>("SIM_OFFLOAD_NUM_BUFFERS")
                .Prompt("Number of offload buffers for audio processing")
                .Default(2)
                .Help("Specifies the number of offload buffers to allocate for audio processing.\nIf Driver Specified buffer sizes is enabled (below), then the\nlow-level drivers will have the opportunity to override this\nvalue.");

            SimOffloadBufferNumbytes = this.Config<int>("SIM_OFFLOAD_BUFFER_NUMBYTES")
                .Prompt("Size of each offload buffer for audio processing")
                .Default(32767)
                .Help("Specifies the allocation size for each offload buffer\nIf Driver Specified buffer sizes is enabled (below), then the\nlow-level drivers will have the opportunity to override this\nvalue.");

            SimCustomDataSection = this.Config<string>("SIM_CUSTOM_DATA_SECTION")
                .Prompt("Custom data section name for Simulator")
                .Default("")
                .Help("Custom data section name for Simulator to allow\ndeveloper to define special data sections.");
        }
    }
}
