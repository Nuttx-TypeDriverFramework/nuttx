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
    public enum SelectSimWiFiPlatform { Host, Pseudo }
    public enum SimulationNetworkType { HostRoute, Bridge }
    public enum SimulatedSoundType { Alsa }
    public enum SimulatedCameraDeviceType { V4l2, Avfoundation }
    public enum SimulatedI2cBusType { Linux }
    public enum SimulatedSpiType { Linux }
    public enum SimulatedGpiochipType { Linux }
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
    public Config<bool> SimCandev { get; private set; } = null!;
    public Config<bool> SimCandevChar { get; private set; } = null!;
    public Config<bool> SimCandevSock { get; private set; } = null!;
    public Choice<SimulatedNetworkDeviceType> SelectedSimulatedNetworkDeviceType { get; private set; } = null!;
    public Config<int> SimNetdevMtu { get; private set; } = null!;
    public Config<int> SimNetdevNumber { get; private set; } = null!;
    public Config<int> SimWifidevNumber { get; private set; } = null!;
    public Choice<SelectSimWiFiPlatform> SelectedSelectSimWiFiPlatform { get; private set; } = null!;
    public Config<string> SimNetdevVpnkitPath { get; private set; } = null!;
    public Choice<SimulationNetworkType> SelectedSimulationNetworkType { get; private set; } = null!;
    public Config<string> SimNetBridgeDevice { get; private set; } = null!;
    public Config<bool> SimSound { get; private set; } = null!;
    public Choice<SimulatedSoundType> SelectedSimulatedSoundType { get; private set; } = null!;
    public Config<int> SimOffloadNumBuffers { get; private set; } = null!;
    public Config<int> SimOffloadBufferNumbytes { get; private set; } = null!;
    public Config<bool> SimCamera { get; private set; } = null!;
    public Choice<SimulatedCameraDeviceType> SelectedSimulatedCameraDeviceType { get; private set; } = null!;
    public Config<string> SimCameraDevPath { get; private set; } = null!;
    public SimulatedV4l2m2mSupportMenu ulatedV4l2m2mSupport { get; private set; } = null!;
    public SimulatedGraphicsInputMenu ulatedGraphicsInput { get; private set; } = null!;
    public Config<bool> SimHcisocket { get; private set; } = null!;
    public Config<int> SimHcisocketDevid { get; private set; } = null!;
    public Config<bool> SimI2cbus { get; private set; } = null!;
    public Choice<SimulatedI2cBusType> SelectedSimulatedI2cBusType { get; private set; } = null!;
    public Config<int> SimI2cbusId { get; private set; } = null!;
    public Config<bool> SimSpi { get; private set; } = null!;
    public Choice<SimulatedSpiType> SelectedSimulatedSpiType { get; private set; } = null!;
    public Config<string> SimSpidevName { get; private set; } = null!;
    public Config<bool> SimGpiochip { get; private set; } = null!;
    public Choice<SimulatedGpiochipType> SelectedSimulatedGpiochipType { get; private set; } = null!;
    public Config<string> SimGpiochipName { get; private set; } = null!;
    public SimulatedUartMenu ulatedUart { get; private set; } = null!;
    public Config<bool> SimUsbDev { get; private set; } = null!;
    public Config<bool> SimUsbRawGadget { get; private set; } = null!;
    public Config<bool> SimUsbHost { get; private set; } = null!;
    public Config<bool> SimLibusb { get; private set; } = null!;
    public Config<Hex> SimUsbVid { get; private set; } = null!;
    public Config<Hex> SimUsbPid { get; private set; } = null!;
    public Config<int> SimUsbStacksize { get; private set; } = null!;
    public Config<int> SimUsbPrio { get; private set; } = null!;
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

            if (Symbols.HostLinux.Value)
            {
                SimCandev = this.Config<bool>("SIM_CANDEV")
                    .Prompt("Simulated CAN Device")
                    .Default(false)
                    .Help("Build in support for a simulated CAN device.");
            }

            if (SimCandev.Value)
            {
                if (Symbols.Can.Value)
                {
                    SimCandevChar = this.Config<bool>("SIM_CANDEV_CHAR")
                        .Prompt("Simulated CAN Device as CAN character driver")
                        .Default(false);
                    if (Symbols.SimCandevChar.Value)
                    {
                        Symbols.ArchHaveCanErrors.Value = true;
                    }
                }

                if (Symbols.NetCan.Value)
                {
                    SimCandevSock = this.Config<bool>("SIM_CANDEV_SOCK")
                        .Prompt("Simulated CAN Device as SocketCAN")
                        .Default(false);
                    if (Symbols.SimCandevSock.Value)
                    {
                        Symbols.NetCanHaveErrors.Value = true;
                        Symbols.NetCanHaveCanfd.Value = true;
                    }
                }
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

                if (SelectedSimulatedNetworkInterface.Is(SimulatedNetworkInterface.Netdev) && Symbols.DriversIeee80211.Value && Symbols.NetdevWirelessHandler.Value)
                {
                    SimWifidevNumber = this.Config<int>("SIM_WIFIDEV_NUMBER")
                        .Prompt("Number of Simulated WiFi Device")
                        .Default(0)
                        .Range(static () => RuleValue.From("0"), static () => Symbols.SimNetdevNumber.Raw)
                        .Help("The number of simulated wifi network devices.\n\nNote that only one network device will be brought up by netinit automatically,\nothers will be kept in DOWN state by default.");

                    if (Symbols.SimWifidevNumber.Raw != RuleValue.From("0"))
                    {
                        SelectedSelectSimWiFiPlatform = this.Choice<SelectSimWiFiPlatform>(choice =>
                        {
                            choice.Prompt("Select SimWiFi Platform");
                            choice.Default(SelectSimWiFiPlatform.Host);

                            choice.Option(SelectSimWiFiPlatform.Host, "SIM_WIFIDEV_HOST", "Use the host Wi-Fi interfaces")
                                .Help("Use the host Wi-Fi interfaces, which are either simulated by\nhwsim or the real wireless network cards.");

                            if (Symbols.DriversWifiSim.Value)
                            {
                                choice.Option(SelectSimWiFiPlatform.Pseudo, "SIM_WIFIDEV_PSEUDO", "Use the Simulated Wi-Fi devices")
                                    .Help("Use the Simulated Wi-Fi devices, which are supported by the bss file.");
                            }
                        });
                    }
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

            if (Symbols.Audio.Value)
            {
                SimSound = this.Config<bool>("SIM_SOUND")
                    .Prompt("Simulated sound support")
                    .Default(true);
            }

            if (SimSound.Value)
            {
                SelectedSimulatedSoundType = this.Choice<SimulatedSoundType>(choice =>
                {
                    choice.Prompt("Simulated sound Type");
                    choice.Default(SimulatedSoundType.Alsa);

                    if (Symbols.HostLinux.Value)
                    {
                        if (Symbols.AudioutilsLibmad.Value)
                        {
                            if (Symbols.AudioutilsLame.Value)
                            {
                                choice.Option(SimulatedSoundType.Alsa, "SIM_SOUND_ALSA", "alsa support on sim");
                            }
                        }
                    }
                });
            }

            SimOffloadNumBuffers = this.Config<int>("SIM_OFFLOAD_NUM_BUFFERS")
                .Prompt("Number of offload buffers for audio processing")
                .Default(2)
                .Help("Specifies the number of offload buffers to allocate for audio processing.\nIf Driver Specified buffer sizes is enabled (below), then the\nlow-level drivers will have the opportunity to override this\nvalue.");

            SimOffloadBufferNumbytes = this.Config<int>("SIM_OFFLOAD_BUFFER_NUMBYTES")
                .Prompt("Size of each offload buffer for audio processing")
                .Default(32767)
                .Help("Specifies the allocation size for each offload buffer\nIf Driver Specified buffer sizes is enabled (below), then the\nlow-level drivers will have the opportunity to override this\nvalue.");

            if (Symbols.Video.Value)
            {
                SimCamera = this.Config<bool>("SIM_CAMERA")
                    .Prompt("Simulated camera support")
                    .Default(true);
            }

            if (SimCamera.Value)
            {
                SelectedSimulatedCameraDeviceType = this.Choice<SimulatedCameraDeviceType>(choice =>
                {
                    choice.Prompt("Simulated camera device type");
                    choice.Default(SimulatedCameraDeviceType.V4l2, when: static () => Symbols.HostLinux.Value);
                    choice.Default(SimulatedCameraDeviceType.Avfoundation, when: static () => Symbols.HostMacos.Value);

                    if (Symbols.HostLinux.Value)
                    {
                        choice.Option(SimulatedCameraDeviceType.V4l2, "SIM_CAMERA_V4L2", "V4L2 camera support on sim");
                    }

                    if (Symbols.HostMacos.Value)
                    {
                        choice.Option(SimulatedCameraDeviceType.Avfoundation, "SIM_CAMERA_AVFOUNDATION", "AVFoundation camera support on sim");
                    }
                });

                SimCameraDevPath = this.Config<string>("SIM_CAMERA_DEV_PATH")
                    .Prompt("NuttX video device path prefix")
                    .Default("/dev/video");
            }

            ulatedV4l2m2mSupport = this.Add(new SimulatedV4l2m2mSupportMenu());

            ulatedGraphicsInput = this.Add(new SimulatedGraphicsInputMenu());

            if (Symbols.HostLinux.Value && (Symbols.UartBth4.Value || Symbols.UartBth5.Value || Symbols.WirelessBluetooth.Value))
            {
                SimHcisocket = this.Config<bool>("SIM_HCISOCKET")
                    .Prompt("Attach Host Bluetooth")
                    .Default(static () => Symbols.False.Raw)
                    .Help("Attached the local bluetooth device to the simulation\ntarget via HCI_CHANNEL_USER. This gives NuttX full\ncontrol of the device, but is abstracted from the\nphysical interface which is still handled by Linux.");
            }

            if (SimHcisocket.Value)
            {
                SimHcisocketDevid = this.Config<int>("SIM_HCISOCKET_DEVID")
                    .Prompt("Bluetooth Device ID")
                    .Default(0)
                    .Help("Attached the local bluetooth device use specific\nBluetooth HCI number id.");
            }

            SimI2cbus = this.Config<bool>("SIM_I2CBUS")
                .Prompt("Simulated I2C Bus")
                .Default(false)
                .Help("Build in support for simulated i2c bus");
            if (Symbols.SimI2cbus.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SimI2cbus.Value)
            {
                SelectedSimulatedI2cBusType = this.Choice<SimulatedI2cBusType>(choice =>
                {
                    choice.Prompt("Simulated I2C Bus Type");
                    choice.Default(SimulatedI2cBusType.Linux);

                    if (Symbols.HostLinux.Value)
                    {
                        choice.Option(SimulatedI2cBusType.Linux, "SIM_I2CBUS_LINUX", "Linux I2C Bus Character Dev")
                            .Help("Attach a Linux I2C bus via the character device\ninterface. This should be used with caution as it\ncould interfere with devices internal to the system.\nIt is recommended to use this with a USB<>I2C device\nlike the MCP2221 and set udev rules so that only\nthe bus provided by this device can be controlled\nby the user running the simulator.\nhttps://www.kernel.org/doc/html/latest/i2c/dev-interface.html");
                    }
                });

                if (SimI2cbus.Value)
                {
                    SimI2cbusId = this.Config<int>("SIM_I2CBUS_ID")
                        .Prompt("I2C host bus ID to attach to simulator")
                        .Default(0)
                        .Help("This is the bus identifier that should be used by the host implementation to\nattach to the simulator driver.");
                }
            }

            SimSpi = this.Config<bool>("SIM_SPI")
                .Prompt("Simulated SPI port")
                .Default(false)
                .Help("Build in support for simulated spi port");
            if (Symbols.SimSpi.Value)
            {
                Symbols.Spi.Value = true;
            }

            if (SimSpi.Value)
            {
                SelectedSimulatedSpiType = this.Choice<SimulatedSpiType>(choice =>
                {
                    choice.Prompt("Simulated SPI Type");
                    choice.Default(SimulatedSpiType.Linux);

                    if (Symbols.HostLinux.Value)
                    {
                        choice.Option(SimulatedSpiType.Linux, "SIM_SPI_LINUX", "Linux SPI Character Dev")
                            .Help("Attach a Linux SPI port via the character device\ninterface. To achieve a SPI port on Linux host, it is\nrecommended to use a USB<>SPI device such as CH341A/B.");
                    }
                });

                if (SimSpi.Value)
                {
                    SimSpidevName = this.Config<string>("SIM_SPIDEV_NAME")
                        .Prompt("the name of SPI host dev to attach to simulator")
                        .Default("/dev/spidev0.0")
                        .Help("This is the name of the SPI device on the host implementation to\nattach to the simulator driver.");
                }
            }

            if (Symbols.Ioexpander.Value)
            {
                SimGpiochip = this.Config<bool>("SIM_GPIOCHIP")
                    .Prompt("Simulated gpiochip")
                    .Default(false)
                    .Help("Build in support for simulated gpiochip");
            }

            if (SimGpiochip.Value)
            {
                SelectedSimulatedGpiochipType = this.Choice<SimulatedGpiochipType>(choice =>
                {
                    choice.Prompt("Simulated GPIOCHIP Type");
                    choice.Default(SimulatedGpiochipType.Linux);

                    if (Symbols.HostLinux.Value)
                    {
                        choice.Option(SimulatedGpiochipType.Linux, "SIM_GPIOCHIP_LINUX", "Linux Gpiochip Character Dev")
                            .Help("Attach a Linux Gpiochip via the character device\ninterface. To achieve a SPI port on Linux host, it is\nrecommended to use a USB<>GPIO device such as CH341A/B.");
                    }
                });

                SimGpiochipName = this.Config<string>("SIM_GPIOCHIP_NAME")
                    .Prompt("the name of host gpiochip dev to attach to simulator")
                    .Default("/dev/gpiochip0")
                    .Help("This is the name of the gpiochip device on the host implementation to\nattach to the simulator driver.");
            }

            ulatedUart = this.Add(new SimulatedUartMenu());

            SimUsbDev = this.Config<bool>("SIM_USB_DEV")
                .Prompt("Linux USB Device")
                .Help("Build in support for simulated usb device");
            if (Symbols.SimUsbDev.Value)
            {
                Symbols.Usbdev.Value = true;
            }

            if (SimUsbDev.Value)
            {
                if (Symbols.HostLinux.Value)
                {
                    SimUsbRawGadget = this.Config<bool>("SIM_USB_RAW_GADGET")
                        .Prompt("Simulated USB Raw Gadget Dev")
                        .Default(false)
                        .Help("Use USB Raw Gadget and Dummy HCD/UDC to set up virtual\nUSB Device and Host controller that connected to each\nother inside the kernel.\n\nGet Raw Gadget:\nGet Raw Gadget code at https://github.com/xairy/raw-gadget.\n\nMake Raw Gadget:\nRun make in the raw_gadget and dummy_hcd directory. If raw_gadget\nbuild fail, you need to check which register interface meets your\nkernel version, usb_gadget_probe_driver or usb_gadget_register_driver.\n\nInstall Raw Gadget:\nRun ./insmod.sh in the raw_gadget and dummy_hcd directory.");
                }
            }

            SimUsbHost = this.Config<bool>("SIM_USB_HOST")
                .Prompt("Linux USB Host")
                .Help("Build in support for simulated usb host");
            if (Symbols.SimUsbHost.Value)
            {
                Symbols.Usbhost.Value = true;
                Symbols.UsbhostHaveAsynch.Value = true;
                Symbols.UsbhostAsynch.Value = true;
            }

            if (SimUsbHost.Value)
            {
                if (Symbols.HostLinux.Value)
                {
                    SimLibusb = this.Config<bool>("SIM_LIBUSB")
                        .Prompt("Simulated USB Host use libusb")
                        .Default(false)
                        .Help("Use libusb to set up virtual USB Host controller.");
                }

                SimUsbVid = this.Config<Hex>("SIM_USB_VID")
                    .Prompt("Simulated USB Dev VID")
                    .Default(static () => RuleValue.From("0x18d1"));

                SimUsbPid = this.Config<Hex>("SIM_USB_PID")
                    .Prompt("Simulated USB Dev PID")
                    .Default(static () => RuleValue.From("0x4e11"));

                SimUsbStacksize = this.Config<int>("SIM_USB_STACKSIZE")
                    .Prompt("Simulated USB waiter stack size")
                    .Default(1024);

                SimUsbPrio = this.Config<int>("SIM_USB_PRIO")
                    .Prompt("Simulated USB waiter task priority")
                    .Default(100);
            }

            SimCustomDataSection = this.Config<string>("SIM_CUSTOM_DATA_SECTION")
                .Prompt("Custom data section name for Simulator")
                .Default("")
                .Help("Custom data section name for Simulator to allow\ndeveloper to define special data sections.");
        }
    }
}

internal sealed class SimulatedV4l2m2mSupportMenu : Menu
{
    public Config<bool> SimVideoDecoder { get; private set; } = null!;
    public Config<string> SimVideoDecoderDevPath { get; private set; } = null!;
    public Config<bool> SimVideoEncoder { get; private set; } = null!;
    public Config<string> SimVideoEncoderDevPath { get; private set; } = null!;

    internal SimulatedV4l2m2mSupportMenu() : base("Simulated v4l2m2m support")
    {
        if (Symbols.Video.Value)
        {
            if (Symbols.VideoutilsOpenh264.Value)
            {
                SimVideoDecoder = this.Config<bool>("SIM_VIDEO_DECODER")
                    .Prompt("Video decoder support on sim")
                    .Default(false)
                    .Help("v4l2m2m simlator decoder, dependent on videoutils_openh264.");
            }
        }

        if (SimVideoDecoder.Value)
        {
            SimVideoDecoderDevPath = this.Config<string>("SIM_VIDEO_DECODER_DEV_PATH")
                .Prompt("Video decoder device path")
                .Default("/dev/video1");
        }

        if (Symbols.Video.Value)
        {
            if (Symbols.VideoutilsLibx264.Value)
            {
                SimVideoEncoder = this.Config<bool>("SIM_VIDEO_ENCODER")
                    .Prompt("Video encoder support on sim")
                    .Default(false)
                    .Help("v4l2m2m simlator encoder, dependent on videoutils_libx264.");
            }
        }

        if (SimVideoEncoder.Value)
        {
            SimVideoEncoderDevPath = this.Config<string>("SIM_VIDEO_ENCODER_DEV_PATH")
                .Prompt("Video encoder device path")
                .Default("/dev/video2");
        }
    }
}

internal sealed class SimulatedGraphicsInputMenu : Menu
{
    public enum GraphicsDevice { Lcddriver, Framebuffer }
    public enum InputDevice { Touchscreen, Ajoystick, Buttons, Noinput }
    public Config<bool> SimX11fb { get; private set; } = null!;
    public Config<bool> SimX11noshm { get; private set; } = null!;
    public Config<int> SimX11updateInterval { get; private set; } = null!;
    public SimWindowConfigurationMenu WindowConfiguration { get; private set; } = null!;
    public Choice<GraphicsDevice> SelectedGraphicsDevice { get; private set; } = null!;
    public Config<int> SimX11eventInterval { get; private set; } = null!;
    public Choice<InputDevice> SelectedInputDevice { get; private set; } = null!;
    public Config<bool> SimKeyboard { get; private set; } = null!;
    public Config<int> SimKeyboardBuffsize { get; private set; } = null!;

    internal SimulatedGraphicsInputMenu() : base("Simulated Graphics/Input")
    {
        SimX11fb = this.Config<bool>("SIM_X11FB")
            .Prompt("X11 graphics/input")
            .Default(false)
            .Help("Use X11 to provide graphics and input emulation to interact with host.");
        if (Symbols.SimX11fb.Value)
        {
            Symbols.SchedLpwork.Value = true;
        }

        if (SimX11fb.Value)
        {
            SimX11noshm = this.Config<bool>("SIM_X11NOSHM")
                .Prompt("Don't use shared memory with X11")
                .Default(false)
                .Help("Don't use shared memory with the X11 graphics device emulation.");

            SimX11updateInterval = this.Config<int>("SIM_X11UPDATE_INTERVAL")
                .Prompt("X11 update interval in ms")
                .Default(16)
                .Help("X11 update sleep time");

            WindowConfiguration = this.Add(new SimWindowConfigurationMenu());

            SelectedGraphicsDevice = this.Choice<GraphicsDevice>(choice =>
            {
                choice.Prompt("Graphics Device");
                choice.Default(GraphicsDevice.Framebuffer);
                choice.Help("Choose which kind of graphics device to emulate");

                if (Symbols.Lcd.Value)
                {
                    choice.Option(GraphicsDevice.Lcddriver, "SIM_LCDDRIVER", "LCD device")
                        .Help("Emulate an LCD driver");
                }

                if (Symbols.VideoFb.Value)
                {
                    choice.Option(GraphicsDevice.Framebuffer, "SIM_FRAMEBUFFER", "Framebuffer")
                        .Help("Emulate a framebuffer");
                }
            });
        }

        if (Symbols.Input.Value)
        {
            if (SimX11fb.Value)
            {
                SimX11eventInterval = this.Config<int>("SIM_X11EVENT_INTERVAL")
                    .Prompt("X11 event interval in ms")
                    .Default(8)
                    .Help("X11 event sleep time");
            }

            SelectedInputDevice = this.Choice<InputDevice>(choice =>
            {
                choice.Prompt("Input Device");
                choice.Default(InputDevice.Noinput);

                if (SimX11fb.Value)
                {
                    choice.Option(InputDevice.Touchscreen, "SIM_TOUCHSCREEN", "X11 mouse-based touchscreen emulation")
                        .Help("Support an X11 mouse-based touchscreen emulation.  Also needs INPUT=y");
                    if (choice.Is(InputDevice.Touchscreen))
                    {
                        Symbols.InputTouchscreen.Value = true;
                    }
                }

                if (SimX11fb.Value)
                {
                    choice.Option(InputDevice.Ajoystick, "SIM_AJOYSTICK", "X11 mouse-based analog joystick emulation")
                        .Help("Support an X11 mouse-based analog joystick emulation.  Also needs INPUT=y");
                }

                if (SimX11fb.Value)
                {
                    choice.Option(InputDevice.Buttons, "SIM_BUTTONS", "X11 mouse-based button emulation")
                        .Help("Support an X11 mouse-based button emulation\n(left-click mapped to button press). Also needs INPUT=y");
                }

                choice.Option(InputDevice.Noinput, "SIM_NOINPUT", "No input device");
            });

            if (SimX11fb.Value)
            {
                SimKeyboard = this.Config<bool>("SIM_KEYBOARD")
                    .Prompt("X11 keyboard")
                    .Help("Support an X11 mouse-based keyboard emulation.  Also needs INPUT=y");
                if (Symbols.SimKeyboard.Value)
                {
                    Symbols.InputKeyboard.Value = true;
                }
            }

            if (SimKeyboard.Value)
            {
                SimKeyboardBuffsize = this.Config<int>("SIM_KEYBOARD_BUFFSIZE")
                    .Prompt("sim keyboard buffer size")
                    .Default(64)
                    .Help("Emulator keyboard buffer size");
            }
        }
    }
}

internal sealed class SimulatedUartMenu : Menu
{
    public Config<bool> SimUartDma { get; private set; } = null!;
    public Config<int> SimUartNumber { get; private set; } = null!;
    public Config<int> SimUartBufferSize { get; private set; } = null!;
    public Config<string> SimUart0Name { get; private set; } = null!;
    public Config<string> SimUart1Name { get; private set; } = null!;
    public Config<string> SimUart2Name { get; private set; } = null!;
    public Config<string> SimUart3Name { get; private set; } = null!;
    public Config<bool> SimRamUart { get; private set; } = null!;
    public Config<bool> SimRamUart0 { get; private set; } = null!;
    public Config<bool> SimRamUart0Slave { get; private set; } = null!;
    public Config<bool> SimRamUart1 { get; private set; } = null!;
    public Config<bool> SimRamUart1Slave { get; private set; } = null!;
    public Config<bool> SimRamUart2 { get; private set; } = null!;
    public Config<bool> SimRamUart2Slave { get; private set; } = null!;

    internal SimulatedUartMenu() : base("Simulated UART")
    {
        SimUartDma = this.Config<bool>("SIM_UART_DMA")
            .Prompt("SIM UART use DMA mode")
            .Default(true)
            .Help("console use DMA mode or single char mode");
        if (Symbols.SimUartDma.Value)
        {
            Symbols.SerialTxdma.Value = true;
            Symbols.SerialRxdma.Value = true;
        }

        SimUartNumber = this.Config<int>("SIM_UART_NUMBER")
            .Prompt("Number of simulated UART ports")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
            .Help("Under simulation, a NuttX port can be bound to a serial\nport on the host machine. This way NuttX can access the\nhost's hardware directly.\n\nThere are two possibilities regarding the host's port:\nit can be either a physical one, or a simulated one.\n\nIn case of a physical port, NuttX will be able to open\nthis port and communicate with any actual hardware that\nit is connected to. This is useful for testing code that\nuses external hardware (e.g. sensors or other boards).\nIn order for this to work, NuttX port name must be set to\nthe same name that the host is using for this port (e.g.\n/dev/ttyUSB0).\n\nAlternatively, a \"simulated\" host port may be used to.\nThis is useful if you need to also simulate the external\nhardware, or to have NuttX communicate with any other\nsoftware in your system.\nYou can create a \"simulated\" port in your host,\nby running:\n\n        socat PTY,link=/dev/ttySIM0 PTY,link=/dev/ttyNX0\n        stty -F /dev/ttySIM0 raw\n        stty -F /dev/ttyNX0 raw\n\nThis will create two new ports on your system.\nNuttX will use the ttySIM0 port, and another software\nmay open and use the ttyNX0 port.\nAnything sent to the one of these ports will be relayed\nautomatically to the other, and vice-versa.");

        if (Symbols.SimUartNumber.Raw >= RuleValue.From("1"))
        {
            SimUartBufferSize = this.Config<int>("SIM_UART_BUFFER_SIZE")
                .Prompt("UART buffer size")
                .Default(256)
                .Help("The size of the transmit and receive buffers of the\nsimulated UART ports.\n\nNote that all ports will have the same buffer size.");
        }

        if (Symbols.SimUartNumber.Raw >= RuleValue.From("1"))
        {
            SimUart0Name = this.Config<string>("SIM_UART0_NAME")
                .Prompt("UART port 0 name")
                .Default("/dev/ttySIM0")
                .Help("This is the name of the simulated UART port.\nThe port will be mounted in NuttX under this name.\n\nA UART port must also exist on the host system\nwith the exact same name specified here.");
        }

        if (Symbols.SimUartNumber.Raw >= RuleValue.From("2"))
        {
            SimUart1Name = this.Config<string>("SIM_UART1_NAME")
                .Prompt("UART port 1 name")
                .Default("/dev/ttySIM1")
                .Help("This is the name of the simulated UART port.\nThe port will be mounted in NuttX under this name.\n\nA UART port must also exist on the host system\nwith the exact same name specified here.");
        }

        if (Symbols.SimUartNumber.Raw >= RuleValue.From("3"))
        {
            SimUart2Name = this.Config<string>("SIM_UART2_NAME")
                .Prompt("UART port 2 name")
                .Default("/dev/ttySIM2")
                .Help("This is the name of the simulated UART port.\nThe port will be mounted in NuttX under this name.\n\nA UART port must also exist on the host system\nwith the exact same name specified here.");
        }

        if (Symbols.SimUartNumber.Raw >= RuleValue.From("4"))
        {
            SimUart3Name = this.Config<string>("SIM_UART3_NAME")
                .Prompt("UART port 3 name")
                .Default("/dev/ttySIM3")
                .Help("This is the name of the simulated UART port.\nThe port will be mounted in NuttX under this name.\n\nA UART port must also exist on the host system\nwith the exact same name specified here.");
        }

        if (Symbols.RamUart.Value)
        {
            SimRamUart = this.Config<bool>("SIM_RAM_UART")
                .Prompt("SIM RAM UART Device")
                .Default(false)
                .Help("SIM RAM UART. It emulates a UART device but using a RAM memory\ninstead a physical peripheral.");
        }

        if (SimRamUart.Value)
        {
            SimRamUart0 = this.Config<bool>("SIM_RAM_UART0")
                .Prompt("SIM RAM UART Device 0")
                .Default(false)
                .Help("sim ram uart device 0");

            if (SimRamUart0.Value)
            {
                SimRamUart0Slave = this.Config<bool>("SIM_RAM_UART0_SLAVE")
                    .Prompt("SIM_RAM_UART0 is slave")
                    .Default(false)
                    .Help("The sim ram uart0 is slave");
            }

            SimRamUart1 = this.Config<bool>("SIM_RAM_UART1")
                .Prompt("SIM RAM UART Device 1")
                .Default(false)
                .Help("sim ram uart device 1");

            if (SimRamUart1.Value)
            {
                SimRamUart1Slave = this.Config<bool>("SIM_RAM_UART1_SLAVE")
                    .Prompt("SIM_RAM_UART1 is slave")
                    .Default(false)
                    .Help("The sim ram uart1 is slave");
            }

            SimRamUart2 = this.Config<bool>("SIM_RAM_UART2")
                .Prompt("SIM RAM UART Device 2")
                .Default(false)
                .Help("sim ram uart device 2");

            if (SimRamUart2.Value)
            {
                SimRamUart2Slave = this.Config<bool>("SIM_RAM_UART2_SLAVE")
                    .Prompt("SIM_RAM_UART2 is slave")
                    .Default(false)
                    .Help("The sim ram uart2 is slave");
            }
        }
    }
}

internal sealed class SimWindowConfigurationMenu : Menu
{
    public Config<int> SimFbheight { get; private set; } = null!;
    public Config<int> SimFbwidth { get; private set; } = null!;
    public Config<int> SimFbbpp { get; private set; } = null!;
    public Config<int> SimFramebufferCount { get; private set; } = null!;
    public Config<int> SimFbIntervalLine { get; private set; } = null!;

    internal SimWindowConfigurationMenu() : base("Window Configuration")
    {
        SimFbheight = this.Config<int>("SIM_FBHEIGHT")
            .Prompt("Display height")
            .Default(240)
            .Help("Simulated display height.  Default: 240");

        SimFbwidth = this.Config<int>("SIM_FBWIDTH")
            .Prompt("Display width")
            .Default(320)
            .Help("Simulated width of the display.  Default: 320");

        SimFbbpp = this.Config<int>("SIM_FBBPP")
            .Prompt("Pixel depth in bits")
            .Default(32)
            .Help("Pixel depth in bits.  Valid choices are 4, 8, 16, 24, or 32.\nIf you use the X11 display emulation, the selected BPP must match the BPP\nof your graphics hardware (probably 32 bits).  Default: 32");

        if (Symbols.SimFramebuffer.Value)
        {
            SimFramebufferCount = this.Config<int>("SIM_FRAMEBUFFER_COUNT")
                .Prompt("Framebuffer count")
                .Default(2)
                .Help("Framebuffer count.\nSimulated framebuffer count.  Default: 2");
        }

        if (Symbols.SimFramebuffer.Raw & Symbols.SimFramebufferCount.Raw > RuleValue.From("1"))
        {
            SimFbIntervalLine = this.Config<int>("SIM_FB_INTERVAL_LINE")
                .Prompt("The line between non-consecutive framebuffers")
                .Default(0)
                .Help("When SIM_FB_INTERVAL_LINE = 0, the framebuffers are consecutive.\nWhen SIM_FB_INTERVAL_LINE > 0, the first buffer is not consecutive with\nthe second buffer, and the interval between discontinuous buffers is\nSIM_FB_INTERVAL_LINE * stride.  Default: 0");
        }
    }
}
