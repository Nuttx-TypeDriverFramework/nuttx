using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards;

internal sealed class BoardsMenu : Menu
{
    public enum SelectTargetBoard { Sim }
    public enum BoardCrashdumpMethod { CoredumpSyslog, CoredumpBlkdev, CoredumpMtddev, CrashdumpCustom, CrashdumpNone }
    public Choice<SelectTargetBoard> SelectedSelectTargetBoard { get; private set; } = null!;
    public Config<string> ArchBoard { get; private set; } = null!;
    public Config<bool> ArchHaveLeds { get; private set; } = null!;
    public Config<bool> ArchHaveButtons { get; private set; } = null!;
    public Config<bool> ArchHaveIrqbuttons { get; private set; } = null!;
    public Choice<BoardCrashdumpMethod> SelectedBoardCrashdumpMethod { get; private set; } = null!;
    public Config<string> BoardCoredumpDevpath { get; private set; } = null!;
    public Config<bool> BoardCoredumpFull { get; private set; } = null!;
    public Config<bool> BoardCoredumpCompression { get; private set; } = null!;
    public Config<bool> BoardCoredumpBase64stream { get; private set; } = null!;
    public Config<bool> BoardEntropyPool { get; private set; } = null!;
    public Config<bool> BoardInitrngseed { get; private set; } = null!;
    public Config<bool> Boardctl { get; private set; } = null!;
    public Config<bool> BoardctlFinalinit { get; private set; } = null!;
    public Config<bool> BoardctlPoweroff { get; private set; } = null!;
    public Config<bool> BoardctlReset { get; private set; } = null!;
    public Config<int> BoardResetOnAssert { get; private set; } = null!;
    public Config<int> BoardAssertResetValue { get; private set; } = null!;
    public Config<bool> BoardctlResetCause { get; private set; } = null!;
    public Config<bool> BoardctlUniqueid { get; private set; } = null!;
    public Config<int> BoardctlUniqueidSize { get; private set; } = null!;
    public Config<bool> BoardctlUniquekey { get; private set; } = null!;
    public Config<int> BoardctlUniquekeySize { get; private set; } = null!;
    public Config<bool> BoardctlSwitchBoot { get; private set; } = null!;
    public Config<bool> BoardctlBootImage { get; private set; } = null!;
    public Config<bool> BoardctlMkrd { get; private set; } = null!;
    public Config<bool> BoardctlRomdisk { get; private set; } = null!;
    public Config<bool> BoardctlAppSymtab { get; private set; } = null!;
    public Config<bool> BoardctlOsSymtab { get; private set; } = null!;
    public Config<bool> BoardctlSpinlock { get; private set; } = null!;
    public Config<bool> BoardctlIrqAffinity { get; private set; } = null!;
    public Config<bool> BoardctlStartCpu { get; private set; } = null!;
    public Config<bool> BoardctlMacaddr { get; private set; } = null!;
    public Config<string> BoardMemoryRange { get; private set; } = null!;
    public Config<bool> BoardEtcRomfsPasswdEnable { get; private set; } = null!;
    public Config<string> BoardEtcRomfsPasswdUser { get; private set; } = null!;
    public Config<string> BoardEtcRomfsPasswdPassword { get; private set; } = null!;
    public Config<int> BoardEtcRomfsPasswdUid { get; private set; } = null!;
    public Config<int> BoardEtcRomfsPasswdGid { get; private set; } = null!;
    public Config<string> BoardEtcRomfsPasswdHome { get; private set; } = null!;

    internal BoardsMenu()
    {
        SelectedSelectTargetBoard = this.Choice<SelectTargetBoard>(choice =>
        {
            choice.Prompt("Select target board");
            choice.Help("Select the board hosting the architecture.  You must first select the\nexact MCU part number, then the boards supporting that part will\nbe available for selection.  Use ARCH_BOARD_CUSTOM to create a new\nboard configuration.");

            if (Symbols.ArchSim.Value)
            {
                choice.Option(SelectTargetBoard.Sim, "ARCH_BOARD_SIM", "User mode simulation")
                    .Help("A user-mode port of NuttX to the x86 Linux/Cygwin platform is available.\nThe purpose of this port is primarily to support OS feature development.\nThis port does not support interrupts or a real timer (and hence no\nround robin scheduler)  Otherwise, it is complete.");
                if (choice.Is(SelectTargetBoard.Sim))
                {
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }
        });

        ArchBoard = this.Config<string>("ARCH_BOARD")
            .Default("sim", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Sim));

        this.Comment("Common Board Options");

        ArchHaveLeds = this.Config<bool>("ARCH_HAVE_LEDS");

        ArchHaveButtons = this.Config<bool>("ARCH_HAVE_BUTTONS");

        ArchHaveIrqbuttons = this.Config<bool>("ARCH_HAVE_IRQBUTTONS");

        this.Comment("Board-Specific Options");

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Sim))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Sim.Sim.Sim.SimMenu>();
        }

        this.Comment("Board-Common Options");

        SelectedBoardCrashdumpMethod = this.Choice<BoardCrashdumpMethod>(choice =>
        {
            choice.Prompt("BOARD crashdump method");
            choice.Default(BoardCrashdumpMethod.CrashdumpNone);
            choice.Help("If selected up_assert will call out to board_crashdump, in the case\nof an assertion failure, prior to calling exit. Or in the\ncase of a hardfault prior to looping indefinitely. board_crashdump\nthen has a chance to save the state of the machine.\n\nThe purpose of board_crashdump is to save as much information as it can\nabout the cause of the fault and then most likely reset the system.\n\nN.B. There is limited system resources that can be used, who knows\nwhat memory is trashed? So all we can expect to do is save the\n\"machine state\" in a place where on the next reset can write it\nto more sophisticated storage in a sane operating environment.");

            if (Symbols.Coredump.Value)
            {
                choice.Option(BoardCrashdumpMethod.CoredumpSyslog, "BOARD_COREDUMP_SYSLOG", "Enable Core dump to syslog")
                    .Help("Enable put coredump to syslog when crash.");
            }

            if (Symbols.Coredump.Value)
            {
                choice.Option(BoardCrashdumpMethod.CoredumpBlkdev, "BOARD_COREDUMP_BLKDEV", "Enable Core Dump to block device")
                    .Help("Enable save coredump to block device when crash.");
            }

            if (Symbols.Coredump.Value)
            {
                choice.Option(BoardCrashdumpMethod.CoredumpMtddev, "BOARD_COREDUMP_MTDDEV", "Enable Core Dump to mtd device")
                    .Help("Enable save coredump to mtd device when crash.");
            }

            choice.Option(BoardCrashdumpMethod.CrashdumpCustom, "BOARD_CRASHDUMP_CUSTOM", "Enable Core Dump with custom method")
                .Help("Enable save coredump with custom method. only work with\nboard_crashdump api.");

            choice.Option(BoardCrashdumpMethod.CrashdumpNone, "BOARD_CRASHDUMP_NONE", "No Board level crash dump");
        });

        if (SelectedBoardCrashdumpMethod.Is(BoardCrashdumpMethod.CoredumpBlkdev) || SelectedBoardCrashdumpMethod.Is(BoardCrashdumpMethod.CoredumpMtddev))
        {
            BoardCoredumpDevpath = this.Config<string>("BOARD_COREDUMP_DEVPATH")
                .Prompt("Save Core Dump data with device PATH")
                .Help("Save coredump file into block/mtd device path.");
        }

        if (!SelectedBoardCrashdumpMethod.Is(BoardCrashdumpMethod.CrashdumpNone))
        {
            BoardCoredumpFull = this.Config<bool>("BOARD_COREDUMP_FULL")
                .Prompt("Core Dump all thread registers and stacks")
                .Default(true)
                .Help("Enable to support for the dump all task registers and stacks.");
        }

        if (Symbols.LibcLzf.Value && !SelectedBoardCrashdumpMethod.Is(BoardCrashdumpMethod.CrashdumpNone))
        {
            BoardCoredumpCompression = this.Config<bool>("BOARD_COREDUMP_COMPRESSION")
                .Prompt("Enable Core Dump compression")
                .Default(() => SelectedBoardCrashdumpMethod.Is(BoardCrashdumpMethod.CoredumpSyslog))
                .Help("Enable LZF compression algorithm for core dump content");
        }

        if (SelectedBoardCrashdumpMethod.Is(BoardCrashdumpMethod.CoredumpSyslog))
        {
            BoardCoredumpBase64stream = this.Config<bool>("BOARD_COREDUMP_BASE64STREAM")
                .Prompt("Enable base64 encoding for output stream")
                .Default(false)
                .Help("Enable based64 encoded stream instead of default hexstream.");
        }

        if (Symbols.CryptoRandomPool.Value)
        {
            BoardEntropyPool = this.Config<bool>("BOARD_ENTROPY_POOL")
                .Prompt("Enable Board level storing of entropy pool structure")
                .Default(false)
                .Help("Entropy pool structure can be provided by board source.\nUse for this is, for example, to allocate entropy pool\nfrom special area of RAM which content is kept over\nsystem reset.");
        }

        if (Symbols.CryptoRandomPool.Value)
        {
            BoardInitrngseed = this.Config<bool>("BOARD_INITRNGSEED")
                .Prompt("Enable Board level initial seeding of entropy pool RNG")
                .Default(false)
                .Help("If enabled, entropy pool random number generator will call\nboard_init_rndseed() upon initialization. This function\ncan then provide early entropy seed to the pool through\nentropy injection APIs provided at 'nuttx/random.h'.");
        }

        Boardctl = this.Config<bool>("BOARDCTL")
            .Prompt("Enable boardctl() interface")
            .Default(false)
            .Help("Enables support for the boardctl() interface.");

        if (Boardctl.Value)
        {
            BoardctlFinalinit = this.Config<bool>("BOARDCTL_FINALINIT")
                .Prompt("Enable board app final init")
                .Default(false)
                .Help("Enables support for the BOARDIOC_FINALINIT boardctl() command.\nArchitecture specific logic must provide board_app_finalinitialize()\ninterface.");

            if (Symbols.ArchHavePoweroff.Value)
            {
                BoardctlPoweroff = this.Config<bool>("BOARDCTL_POWEROFF")
                    .Prompt("Enable power off interfaces")
                    .Default(false)
                    .Help("Enables support for the BOARDIOC_POWEROFF boardctl() command.\nArchitecture specific logic must provide the board_power_off()\ninterface.");
            }

            if (Symbols.ArchHaveReset.Value)
            {
                BoardctlReset = this.Config<bool>("BOARDCTL_RESET")
                    .Prompt("Enable reset interfaces")
                    .Default(false)
                    .Help("Enables support for the BOARDIOC_RESET boardctl() command.\nArchitecture specific logic must provide the board_reset()\ninterface.");
            }

            if (BoardctlReset.Value)
            {
                BoardResetOnAssert = this.Config<int>("BOARD_RESET_ON_ASSERT")
                    .Prompt("Enable Board Reset after assert")
                    .Default(0)
                    .Help("== 0 up_assert never reset the machine\n>= 1 up_assert from interrupt handler or kernel thread will reset\n     the machine\n>= 2 up_assert from user or kernel thread will reset the machine.\n     The default behavior just kill the asserting thread.");
            }

            if (BoardctlReset.Value)
            {
                BoardAssertResetValue = this.Config<int>("BOARD_ASSERT_RESET_VALUE")
                    .Prompt("Board reset argument")
                    .Default(1)
                    .Help("Parameter that will be passed to board_reset() by when an\nassertion occurs.  This may be used by board_reset()\nimplementations to handle the reset differently for the\ncase of a crash.");
            }

            if (Symbols.ArchHaveReset.Value)
            {
                BoardctlResetCause = this.Config<bool>("BOARDCTL_RESET_CAUSE")
                    .Prompt("Return reset cause")
                    .Default(false)
                    .Help("Enables support for the BOARDIOC_RESET_CAUSE boardctl() command.\nArchitecture specific logic must provide the board_reset_cause()\ninterface.");
            }

            BoardctlUniqueid = this.Config<bool>("BOARDCTL_UNIQUEID")
                .Prompt("Return board unique ID")
                .Default(false)
                .Help("Enables support for the BOARDIOC_UNIQUEID boardctl() command.\nArchitecture specific logic must provide the board_uniqueid()\ninterface.");

            if (BoardctlUniqueid.Value)
            {
                BoardctlUniqueidSize = this.Config<int>("BOARDCTL_UNIQUEID_SIZE")
                    .Prompt("Size of the board unique ID (bytes)")
                    .Default(16)
                    .Help("Provides the size of the memory buffer that must be provided by the\ncaller of board_uniqueid() in which to receive the board unique ID.");
            }

            BoardctlUniquekey = this.Config<bool>("BOARDCTL_UNIQUEKEY")
                .Prompt("Return board unique KEY")
                .Default(false)
                .Help("Enables support for the BOARDIOC_UNIQUEKEY boardctl() command.\nArchitecture specific logic must provide the board_uniquekey()\ninterface.");

            if (BoardctlUniquekey.Value)
            {
                BoardctlUniquekeySize = this.Config<int>("BOARDCTL_UNIQUEKEY_SIZE")
                    .Prompt("Size of the board unique KEY (bytes)")
                    .Default(16)
                    .Help("Provides the size of the memory buffer that must be provided by the\ncaller of board_uniquekey() in which to receive the board unique KEY.");
            }

            BoardctlSwitchBoot = this.Config<bool>("BOARDCTL_SWITCH_BOOT")
                .Prompt("Enable switch boot system support")
                .Default(false)
                .Help("BOARDIOC_SWITCH_BOOT is required to communicate the boot partition\nfrom userspace (OTA subsystem) to board for A/B boot or single boot\ncase. It can be used to change the system boot behavior. For instance,\nonce a firmware updated successfully, this boardctl can be used to\nmodify FLASH bank selection.");

            BoardctlBootImage = this.Config<bool>("BOARDCTL_BOOT_IMAGE")
                .Prompt("Boot a new application firmware image")
                .Default(false)
                .Help("Boot a new application firmware image.\nArchitecture-specific logic must provide the board_boot_image()\ninterface for executing the required actions for booting a new\napplication firmware image (e.g. deinitialize peripherals, load the\nProgram Counter register with the application firmware image entry\npoint address).");

            if (!Symbols.DisableMountpoint.Value)
            {
                BoardctlMkrd = this.Config<bool>("BOARDCTL_MKRD")
                    .Prompt("Enable application space creation of RAM disks")
                    .Default(false)
                    .Help("Enables support for the BOARDIOC_MKRD boardctl() command.");
                if (Symbols.BoardctlMkrd.Value)
                {
                    Symbols.DrvrMkrd.Value = true;
                }
            }

            if (!Symbols.DisableMountpoint.Value)
            {
                BoardctlRomdisk = this.Config<bool>("BOARDCTL_ROMDISK")
                    .Prompt("Enable application space creation of ROM disks")
                    .Default(false)
                    .Help("Enables support for the BOARDIOC_MKRD boardctl() command.");
            }

            if (Symbols.LibcExecfuncs.Value)
            {
                BoardctlAppSymtab = this.Config<bool>("BOARDCTL_APP_SYMTAB")
                    .Prompt("Enable application symbol table interfaces")
                    .Default(false)
                    .Help("Enables support for the BOARDIOC_APP_SYMTAB boardctl() command.");
            }

            if (Symbols.Module.Value)
            {
                BoardctlOsSymtab = this.Config<bool>("BOARDCTL_OS_SYMTAB")
                    .Prompt("Enable kernel module symbol table interfaces")
                    .Default(false)
                    .Help("Enables support for the BOARDIOC_OS_SYMTAB boardctl() command.");
            }

            BoardctlSpinlock = this.Config<bool>("BOARDCTL_SPINLOCK")
                .Prompt("spinlock specific operation")
                .Default(false)
                .Help("Enables support for the BOARDIOC_SPINLOCK boardctl() command.");

            if (Symbols.Smp.Value)
            {
                BoardctlIrqAffinity = this.Config<bool>("BOARDCTL_IRQ_AFFINITY")
                    .Prompt("Set an IRQ affinity to CPUs by software")
                    .Default(false)
                    .Help("Enables support for Set an IRQ affinity to CPUs by software.");
            }

            BoardctlStartCpu = this.Config<bool>("BOARDCTL_START_CPU")
                .Prompt("Start slave cpu")
                .Default(false)
                .Help("Enables support for the BOARDIOC_START_CPU boardctl() command.\nArchitecture specific logic must provide the board_start_cpu()\ninterface.");

            BoardctlMacaddr = this.Config<bool>("BOARDCTL_MACADDR")
                .Prompt("Get network MAC address")
                .Default(false)
                .Help("Enables support for the BOARDIOC_MACADDR boardctl() command.\nArchitecture specific logic must provide the board_macaddr()\ninterface.");
        }

        BoardMemoryRange = this.Config<string>("BOARD_MEMORY_RANGE")
            .Prompt("Board memory range")
            .Default("")
            .Help("Memory range of board. format: <start>,<end>,<flags>,....\nstart: start address of memory range\nend: end address of memory range\nflags: Executable 0x1, Writable 0x2, Readable 0x4\nexample:{0x1000,0x2000,0x4},{0x2000,0x3000,0x6},{0x3000,0x4000,0x7} ... {0x0,0x0,0x0}");

        if (Symbols.EtcRomfs.Value)
        {
            BoardEtcRomfsPasswdEnable = this.Config<bool>("BOARD_ETC_ROMFS_PASSWD_ENABLE")
                .Prompt("Auto-generate /etc/passwd at build time")
                .Default(false)
                .Help("Generate the /etc/passwd file at build time from a user-supplied\npassword.  This avoids shipping a hard-coded default password\n(CWE-798).  When enabled, the build will fail if no password\nis configured, forcing each build to set its own credentials.\n\nThe password is hashed at build time by the host tool\ntools/mkpasswd (compiled from tools/mkpasswd.c) using the Tiny\nEncryption Algorithm (TEA) \u2014 the same algorithm used at runtime\nin libs/libc/misc/lib_tea_encrypt.c.  The plaintext password is\nnever stored in the firmware image.\n\nSee Documentation/components/passwd_autogen.rst for details.");
        }

        if (BoardEtcRomfsPasswdEnable.Value)
        {
            BoardEtcRomfsPasswdUser = this.Config<string>("BOARD_ETC_ROMFS_PASSWD_USER")
                .Prompt("Admin username")
                .Default("root")
                .Help("The username for the auto-generated /etc/passwd entry.");

            BoardEtcRomfsPasswdPassword = this.Config<string>("BOARD_ETC_ROMFS_PASSWD_PASSWORD")
                .Prompt("Admin password (required)")
                .Default("Administrator")
                .Help("The plaintext password for the auto-generated /etc/passwd entry.\nThis value is hashed with TEA at build time; the plaintext is NOT\nstored in the firmware image.  The build will fail if this is left\nempty or shorter than 8 characters.  Set this via\n'make menuconfig'.");

            BoardEtcRomfsPasswdUid = this.Config<int>("BOARD_ETC_ROMFS_PASSWD_UID")
                .Prompt("Admin user ID")
                .Default(0);

            BoardEtcRomfsPasswdGid = this.Config<int>("BOARD_ETC_ROMFS_PASSWD_GID")
                .Prompt("Admin group ID")
                .Default(0);

            BoardEtcRomfsPasswdHome = this.Config<string>("BOARD_ETC_ROMFS_PASSWD_HOME")
                .Prompt("Admin home directory")
                .Default("/");
        }
    }
}
