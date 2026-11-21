using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine;

internal sealed class MachineMenu : Menu
{
    public MachineArchitectureSpecificSupportMenu ArchitectureSpecificSupport { get; private set; } = null!;

    internal MachineMenu()
    {
        ArchitectureSpecificSupport = this.Add(new MachineArchitectureSpecificSupportMenu());
    }
}

internal sealed class MachineArchitectureSpecificSupportMenu : Menu
{
    public Config<bool> LibcArchAtomic { get; private set; } = null!;
    public Config<bool> ArchLowputc { get; private set; } = null!;
    public Config<bool> ArchRomgetc { get; private set; } = null!;
    public Config<bool> LibcArchMemchr { get; private set; } = null!;
    public Config<bool> LibcArchMemcpy { get; private set; } = null!;
    public Config<bool> LibcArchMemcmp { get; private set; } = null!;
    public Config<bool> LibcArchMemmove { get; private set; } = null!;
    public Config<bool> LibcArchMemset { get; private set; } = null!;
    public Config<bool> LibcArchStrchr { get; private set; } = null!;
    public Config<bool> LibcArchStrchrnul { get; private set; } = null!;
    public Config<bool> LibcArchStrcmp { get; private set; } = null!;
    public Config<bool> LibcArchStrncmp { get; private set; } = null!;
    public Config<bool> LibcArchStrcpy { get; private set; } = null!;
    public Config<bool> LibcArchStrlcat { get; private set; } = null!;
    public Config<bool> LibcArchStrlcpy { get; private set; } = null!;
    public Config<bool> LibcArchStrncpy { get; private set; } = null!;
    public Config<bool> LibcArchStrlen { get; private set; } = null!;
    public Config<bool> LibcArchStrnlen { get; private set; } = null!;
    public Config<bool> LibcArchStrrchr { get; private set; } = null!;
    public Config<bool> LibcArchStrcat { get; private set; } = null!;
    public Config<bool> LibcArchStrncat { get; private set; } = null!;
    public Config<bool> LibcArchStrcasecmp { get; private set; } = null!;
    public Config<bool> LibcArchStrncasecmp { get; private set; } = null!;
    public Config<bool> LibcArchStpcpy { get; private set; } = null!;
    public Config<bool> LibcArchStpncpy { get; private set; } = null!;
    public Config<bool> LibcArchElf { get; private set; } = null!;
    public Config<bool> LibcPreventString { get; private set; } = null!;
    public Config<bool> LibcPreventStringKernel { get; private set; } = null!;
    public Config<bool> LibcPreventStringUser { get; private set; } = null!;
    public Config<bool> LibcPreventMemchr { get; private set; } = null!;
    public Config<bool> LibcPreventMemchrKernel { get; private set; } = null!;
    public Config<bool> LibcPreventMemchrUser { get; private set; } = null!;
    public Config<bool> LibcPreventMemcmp { get; private set; } = null!;
    public Config<bool> LibcPreventMemcmpKernel { get; private set; } = null!;
    public Config<bool> LibcPreventMemcmpUser { get; private set; } = null!;
    public Config<bool> LibcPreventMemcpy { get; private set; } = null!;
    public Config<bool> LibcPreventMemcpyKernel { get; private set; } = null!;
    public Config<bool> LibcPreventMemcpyUser { get; private set; } = null!;
    public Config<bool> LibcPreventMemmove { get; private set; } = null!;
    public Config<bool> LibcPreventMemmoveKernel { get; private set; } = null!;
    public Config<bool> LibcPreventMemmoveUser { get; private set; } = null!;
    public Config<bool> LibcPreventMemset { get; private set; } = null!;
    public Config<bool> LibcPreventMemsetKernel { get; private set; } = null!;
    public Config<bool> LibcPreventMemsetUser { get; private set; } = null!;
    public Config<bool> LibcPreventStrcat { get; private set; } = null!;
    public Config<bool> LibcPreventStrcatKernel { get; private set; } = null!;
    public Config<bool> LibcPreventStrcatUser { get; private set; } = null!;
    public Config<bool> LibcPreventStrcasecmp { get; private set; } = null!;
    public Config<bool> LibcPreventStrcasecmpKernel { get; private set; } = null!;
    public Config<bool> LibcPreventStrcasecmpUser { get; private set; } = null!;
    public Config<bool> LibcPreventStrchr { get; private set; } = null!;
    public Config<bool> LibcPreventStrchrKernel { get; private set; } = null!;
    public Config<bool> LibcPreventStrchrUser { get; private set; } = null!;
    public Config<bool> LibcPreventStrchrnul { get; private set; } = null!;
    public Config<bool> LibcPreventStrchrnulKernel { get; private set; } = null!;
    public Config<bool> LibcPreventStrchrnulUser { get; private set; } = null!;
    public Config<bool> LibcPreventStrcmp { get; private set; } = null!;
    public Config<bool> LibcPreventStrcmpKernel { get; private set; } = null!;
    public Config<bool> LibcPreventStrcmpUser { get; private set; } = null!;
    public Config<bool> LibcPreventStrcpy { get; private set; } = null!;
    public Config<bool> LibcPreventStrcpyKernel { get; private set; } = null!;
    public Config<bool> LibcPreventStrcpyUser { get; private set; } = null!;
    public Config<bool> LibcPreventStrlcat { get; private set; } = null!;
    public Config<bool> LibcPreventStrlcatKernel { get; private set; } = null!;
    public Config<bool> LibcPreventStrlcatUser { get; private set; } = null!;
    public Config<bool> LibcPreventStrlen { get; private set; } = null!;
    public Config<bool> LibcPreventStrlenKernel { get; private set; } = null!;
    public Config<bool> LibcPreventStrlenUser { get; private set; } = null!;
    public Config<bool> LibcPreventStrlcpy { get; private set; } = null!;
    public Config<bool> LibcPreventStrlcpyKernel { get; private set; } = null!;
    public Config<bool> LibcPreventStrlcpyUser { get; private set; } = null!;
    public Config<bool> LibcPreventStrncasecmp { get; private set; } = null!;
    public Config<bool> LibcPreventStrncasecmpKernel { get; private set; } = null!;
    public Config<bool> LibcPreventStrncasecmpUser { get; private set; } = null!;
    public Config<bool> LibcPreventStrncat { get; private set; } = null!;
    public Config<bool> LibcPreventStrncatKernel { get; private set; } = null!;
    public Config<bool> LibcPreventStrncatUser { get; private set; } = null!;
    public Config<bool> LibcPreventStrnlen { get; private set; } = null!;
    public Config<bool> LibcPreventStrnlenKernel { get; private set; } = null!;
    public Config<bool> LibcPreventStrnlenUser { get; private set; } = null!;
    public Config<bool> LibcPreventStrncmp { get; private set; } = null!;
    public Config<bool> LibcPreventStrncmpKernel { get; private set; } = null!;
    public Config<bool> LibcPreventStrncmpUser { get; private set; } = null!;
    public Config<bool> LibcPreventStrncpy { get; private set; } = null!;
    public Config<bool> LibcPreventStrncpyKernel { get; private set; } = null!;
    public Config<bool> LibcPreventStrncpyUser { get; private set; } = null!;
    public Config<bool> LibcPreventStrrchr { get; private set; } = null!;
    public Config<bool> LibcPreventStrrchrKernel { get; private set; } = null!;
    public Config<bool> LibcPreventStrrchrUser { get; private set; } = null!;

    internal MachineArchitectureSpecificSupportMenu() : base("Architecture-Specific Support")
    {
        LibcArchAtomic = this.Config<bool>("LIBC_ARCH_ATOMIC")
            .Prompt("arch_atomic")
            .Default(false)
            .Help("If this configuration is selected and <include/nuttx/atomic.h> is\nincluded, arch_atomic.c will be linked instead of built-in\natomic function.");

        ArchLowputc = this.Config<bool>("ARCH_LOWPUTC")
            .Prompt("Low-level console output")
            .Default(true)
            .Help("architecture supports low-level, boot time console output");

        ArchRomgetc = this.Config<bool>("ARCH_ROMGETC")
            .Prompt("Support for ROM string access")
            .Default(false)
            .Help("In Harvard architectures, data accesses and instruction accesses\noccur on different buses, perhaps concurrently.  All data accesses\nare performed on the data bus unless special machine instructions\nare used to read data from the instruction address space.  Also, in\nthe typical MCU, the available SRAM data memory is much smaller that\nthe non-volatile FLASH instruction memory.  So if the application\nrequires many constant strings, the only practical solution may be\nto store those constant strings in FLASH memory where they can only\nbe accessed using architecture-specific machine instructions.\n\nIf ARCH_ROMGETC is defined, then the architecture logic must export\nthe function up_romgetc().  up_romgetc() will simply read one byte\nof data from the instruction space.\n\nIf ARCH_ROMGETC is selected, certain C stdio functions are effected: (1)\nAll format strings in printf, fprintf, sprintf, etc. are assumed to lie\nin FLASH (string arguments for %s are still assumed to reside in SRAM).\nAnd (2), the string argument to puts and fputs is assumed to reside\nin FLASH.  Clearly, these assumptions may have to modified for the\nparticular needs of your environment.  There is no \"one-size-fits-all\"\nsolution for this problem.");

        LibcArchMemchr = this.Config<bool>("LIBC_ARCH_MEMCHR")
            .Default(false);

        LibcArchMemcpy = this.Config<bool>("LIBC_ARCH_MEMCPY")
            .Default(false);

        LibcArchMemcmp = this.Config<bool>("LIBC_ARCH_MEMCMP")
            .Default(false);

        LibcArchMemmove = this.Config<bool>("LIBC_ARCH_MEMMOVE")
            .Default(false);

        LibcArchMemset = this.Config<bool>("LIBC_ARCH_MEMSET")
            .Default(false);

        LibcArchStrchr = this.Config<bool>("LIBC_ARCH_STRCHR")
            .Default(false);

        LibcArchStrchrnul = this.Config<bool>("LIBC_ARCH_STRCHRNUL")
            .Default(false);

        LibcArchStrcmp = this.Config<bool>("LIBC_ARCH_STRCMP")
            .Default(false);

        LibcArchStrncmp = this.Config<bool>("LIBC_ARCH_STRNCMP")
            .Default(false);

        LibcArchStrcpy = this.Config<bool>("LIBC_ARCH_STRCPY")
            .Default(false);

        LibcArchStrlcat = this.Config<bool>("LIBC_ARCH_STRLCAT")
            .Default(false);

        LibcArchStrlcpy = this.Config<bool>("LIBC_ARCH_STRLCPY")
            .Default(false);

        LibcArchStrncpy = this.Config<bool>("LIBC_ARCH_STRNCPY")
            .Default(false);

        LibcArchStrlen = this.Config<bool>("LIBC_ARCH_STRLEN")
            .Default(false);

        LibcArchStrnlen = this.Config<bool>("LIBC_ARCH_STRNLEN")
            .Default(false);

        LibcArchStrrchr = this.Config<bool>("LIBC_ARCH_STRRCHR")
            .Default(false);

        LibcArchStrcat = this.Config<bool>("LIBC_ARCH_STRCAT")
            .Default(false);

        LibcArchStrncat = this.Config<bool>("LIBC_ARCH_STRNCAT")
            .Default(false);

        LibcArchStrcasecmp = this.Config<bool>("LIBC_ARCH_STRCASECMP")
            .Default(false);

        LibcArchStrncasecmp = this.Config<bool>("LIBC_ARCH_STRNCASECMP")
            .Default(false);

        LibcArchStpcpy = this.Config<bool>("LIBC_ARCH_STPCPY")
            .Default(false);

        LibcArchStpncpy = this.Config<bool>("LIBC_ARCH_STPNCPY")
            .Default(false);

        LibcArchElf = this.Config<bool>("LIBC_ARCH_ELF")
            .Default(false);

        LibcPreventString = this.Config<bool>("LIBC_PREVENT_STRING")
            .Default(false);
        if (Symbols.LibcPreventString.Value)
        {
            Symbols.LibcPreventStringKernel.Value = true;
            Symbols.LibcPreventStringUser.Value = true;
        }

        LibcPreventStringKernel = this.Config<bool>("LIBC_PREVENT_STRING_KERNEL")
            .Default(false);
        if (Symbols.LibcPreventStringKernel.Value)
        {
            Symbols.LibcPreventMemchrKernel.Value = true;
            Symbols.LibcPreventMemcmpKernel.Value = true;
            Symbols.LibcPreventMemcpyKernel.Value = true;
            Symbols.LibcPreventMemmoveKernel.Value = true;
            Symbols.LibcPreventMemsetKernel.Value = true;
            Symbols.LibcPreventStrcatKernel.Value = true;
            Symbols.LibcPreventStrcasecmpKernel.Value = true;
            Symbols.LibcPreventStrchrKernel.Value = true;
            Symbols.LibcPreventStrchrnulKernel.Value = true;
            Symbols.LibcPreventStrcmpKernel.Value = true;
            Symbols.LibcPreventStrcpyKernel.Value = true;
            Symbols.LibcPreventStrlcatKernel.Value = true;
            Symbols.LibcPreventStrlenKernel.Value = true;
            Symbols.LibcPreventStrlcpyKernel.Value = true;
            Symbols.LibcPreventStrncasecmpKernel.Value = true;
            Symbols.LibcPreventStrncatKernel.Value = true;
            Symbols.LibcPreventStrnlenKernel.Value = true;
            Symbols.LibcPreventStrncmpKernel.Value = true;
            Symbols.LibcPreventStrncpyKernel.Value = true;
            Symbols.LibcPreventStrrchrKernel.Value = true;
        }

        LibcPreventStringUser = this.Config<bool>("LIBC_PREVENT_STRING_USER")
            .Default(false);
        if (Symbols.LibcPreventStringUser.Value)
        {
            Symbols.LibcPreventMemchrUser.Value = true;
            Symbols.LibcPreventMemcmpUser.Value = true;
            Symbols.LibcPreventMemcpyUser.Value = true;
            Symbols.LibcPreventMemmoveUser.Value = true;
            Symbols.LibcPreventMemsetUser.Value = true;
            Symbols.LibcPreventStrcatUser.Value = true;
            Symbols.LibcPreventStrcasecmpUser.Value = true;
            Symbols.LibcPreventStrchrUser.Value = true;
            Symbols.LibcPreventStrchrnulUser.Value = true;
            Symbols.LibcPreventStrcmpUser.Value = true;
            Symbols.LibcPreventStrcpyUser.Value = true;
            Symbols.LibcPreventStrlcatUser.Value = true;
            Symbols.LibcPreventStrlenUser.Value = true;
            Symbols.LibcPreventStrlcpyUser.Value = true;
            Symbols.LibcPreventStrncasecmpUser.Value = true;
            Symbols.LibcPreventStrncatUser.Value = true;
            Symbols.LibcPreventStrnlenUser.Value = true;
            Symbols.LibcPreventStrncmpUser.Value = true;
            Symbols.LibcPreventStrncpyUser.Value = true;
            Symbols.LibcPreventStrrchrUser.Value = true;
        }

        LibcPreventMemchr = this.Config<bool>("LIBC_PREVENT_MEMCHR")
            .Default(false);
        if (Symbols.LibcPreventMemchr.Value)
        {
            Symbols.LibcPreventMemchrKernel.Value = true;
            Symbols.LibcPreventMemchrUser.Value = true;
        }

        LibcPreventMemchrKernel = this.Config<bool>("LIBC_PREVENT_MEMCHR_KERNEL")
            .Default(false)
            .Help("Prevent any implementation of the libc memchr from being built and linked\nin the kernel, including NuttX's software-defined version of the libc memchr\nor any other architecture-specific version of it. The ROM-defined\nversion should be linked instead. This option is particularly useful\nwhen it's required that the ROM-defined libc memchr to be used by the kernel\n(for accessing some driver resource, for instance) but the userspace\nis forbidden to use the same ROM-defined versions. In this case,\nNuttX's software-defined version of the libc memchr or arch-specific\nassembly version is built instead.");

        LibcPreventMemchrUser = this.Config<bool>("LIBC_PREVENT_MEMCHR_USER")
            .Default(false)
            .Help("Prevent any implementation of the libc memchr from being built and linked\nin the userspace, including NuttX's software-defined version of the\nlibc memchr or any other architecture-specific version of it. A ROM-defined\nversion of the libc memchr may be linked to the userspace by the linker.");

        LibcPreventMemcmp = this.Config<bool>("LIBC_PREVENT_MEMCMP")
            .Default(false);
        if (Symbols.LibcPreventMemcmp.Value)
        {
            Symbols.LibcPreventMemcmpKernel.Value = true;
            Symbols.LibcPreventMemcmpUser.Value = true;
        }

        LibcPreventMemcmpKernel = this.Config<bool>("LIBC_PREVENT_MEMCMP_KERNEL")
            .Default(false)
            .Help("Prevent any implementation of the libc memcmp from being built and linked\nin the kernel, including NuttX's software-defined version of the libc memcmp\nor any other architecture-specific version of it. The ROM-defined\nversion should be linked instead. This option is particularly useful\nwhen it's required that the ROM-defined libc to be used by the kernel\n(for accessing some driver resource, for instance) but the userspace\nis forbidden to use the same ROM-defined versions. In this case,\nNuttX's software-defined version of the libc memcmp or arch-specific\nassembly version is built instead.");

        LibcPreventMemcmpUser = this.Config<bool>("LIBC_PREVENT_MEMCMP_USER")
            .Default(false)
            .Help("Prevent any implementation of the libc memcmp from being built and linked\nin the userspace, including NuttX's software-defined version of the\nlibc memcmp or any other architecture-specific version of it. A ROM-defined\nversion of the libc memcmp may be linked to the userspace by the linker.");

        LibcPreventMemcpy = this.Config<bool>("LIBC_PREVENT_MEMCPY")
            .Default(false);
        if (Symbols.LibcPreventMemcpy.Value)
        {
            Symbols.LibcPreventMemcpyKernel.Value = true;
            Symbols.LibcPreventMemcpyUser.Value = true;
        }

        LibcPreventMemcpyKernel = this.Config<bool>("LIBC_PREVENT_MEMCPY_KERNEL")
            .Default(false)
            .Help("Prevent any implementation of the libc memcpy from being built and linked\nin the kernel, including NuttX's software-defined version of the libc memcpy\nor any other architecture-specific version of it. The ROM-defined\nversion should be linked instead. This option is particularly useful\nwhen it's required that the ROM-defined libc memcpy to be used by the kernel\n(for accessing some driver resource, for instance) but the userspace\nis forbidden to use the same ROM-defined versions. In this case,\nNuttX's software-defined version of the libc memcpy or arch-specific\nassembly version is built instead.");

        LibcPreventMemcpyUser = this.Config<bool>("LIBC_PREVENT_MEMCPY_USER")
            .Default(false)
            .Help("Prevent any implementation of the libc memcpy from being built and linked\nin the userspace, including NuttX's software-defined version of the\nlibc memcpy or any other architecture-specific version of it. A ROM-defined\nversion of the libc memcpy may be linked to the userspace by the linker.");

        LibcPreventMemmove = this.Config<bool>("LIBC_PREVENT_MEMMOVE")
            .Default(false);
        if (Symbols.LibcPreventMemmove.Value)
        {
            Symbols.LibcPreventMemmoveKernel.Value = true;
            Symbols.LibcPreventMemmoveUser.Value = true;
        }

        LibcPreventMemmoveKernel = this.Config<bool>("LIBC_PREVENT_MEMMOVE_KERNEL")
            .Default(false)
            .Help("Prevent any implementation of the libc memmove from being built and linked\nin the kernel, including NuttX's software-defined version of the libc memmove\nor any other architecture-specific version of it. The ROM-defined\nversion should be linked instead. This option is particularly useful\nwhen it's required that the ROM-defined libc memmove to be used by the kernel\n(for accessing some driver resource, for instance) but the userspace\nis forbidden to use the same ROM-defined versions. In this case,\nNuttX's software-defined version of the libc memmove or arch-specific\nassembly version is built instead.");

        LibcPreventMemmoveUser = this.Config<bool>("LIBC_PREVENT_MEMMOVE_USER")
            .Default(false)
            .Help("Prevent any implementation of the libc memmove from being built and linked\nin the userspace, including NuttX's software-defined version of the\nlibc memmove or any other architecture-specific version of it. A ROM-defined\nversion of the libc memmove may be linked to the userspace by the linker.");

        LibcPreventMemset = this.Config<bool>("LIBC_PREVENT_MEMSET")
            .Default(false);
        if (Symbols.LibcPreventMemset.Value)
        {
            Symbols.LibcPreventMemsetKernel.Value = true;
            Symbols.LibcPreventMemsetUser.Value = true;
        }

        LibcPreventMemsetKernel = this.Config<bool>("LIBC_PREVENT_MEMSET_KERNEL")
            .Default(false)
            .Help("Prevent any implementation of the libc memset from being built and linked\nin the kernel, including NuttX's software-defined version of the libc memset\nor any other architecture-specific version of it. The ROM-defined\nversion should be linked instead. This option is particularly useful\nwhen it's required that the ROM-defined libc to be used by the kernel\n(for accessing some driver resource, for instance) but the userspace\nis forbidden to use the same ROM-defined versions. In this case,\nNuttX's software-defined version of the libc memset or arch-specific\nassembly version is built instead.");

        LibcPreventMemsetUser = this.Config<bool>("LIBC_PREVENT_MEMSET_USER")
            .Default(false)
            .Help("Prevent any implementation of the libc memset from being built and linked\nin the userspace, including NuttX's software-defined version of the\nlibc memset or any other architecture-specific version of it. A ROM-defined\nversion of the libc memset may be linked to the userspace by the linker.");

        LibcPreventStrcat = this.Config<bool>("LIBC_PREVENT_STRCAT")
            .Default(false);
        if (Symbols.LibcPreventStrcat.Value)
        {
            Symbols.LibcPreventStrcatKernel.Value = true;
            Symbols.LibcPreventStrcatUser.Value = true;
        }

        LibcPreventStrcatKernel = this.Config<bool>("LIBC_PREVENT_STRCAT_KERNEL")
            .Default(false)
            .Help("Prevent any implementation of the libc strcat from being built and linked\nin the kernel, including NuttX's software-defined version of the libc strcat\nor any other architecture-specific version of it. The ROM-defined\nversion should be linked instead. This option is particularly useful\nwhen it's required that the ROM-defined libc strcat to be used by the kernel\n(for accessing some driver resource, for instance) but the userspace\nis forbidden to use the same ROM-defined versions. In this case,\nNuttX's software-defined version of the libc strcat or arch-specific\nassembly version is built instead.");

        LibcPreventStrcatUser = this.Config<bool>("LIBC_PREVENT_STRCAT_USER")
            .Default(false)
            .Help("Prevent any implementation of the libc strcat from being built and linked\nin the userspace, including NuttX's software-defined version of the\nlibc strcat or any other architecture-specific version of it. A ROM-defined\nversion of the libc strcat may be linked to the userspace by the linker.");

        LibcPreventStrcasecmp = this.Config<bool>("LIBC_PREVENT_STRCASECMP")
            .Default(false);
        if (Symbols.LibcPreventStrcasecmp.Value)
        {
            Symbols.LibcPreventStrcasecmpKernel.Value = true;
            Symbols.LibcPreventStrcasecmpUser.Value = true;
        }

        LibcPreventStrcasecmpKernel = this.Config<bool>("LIBC_PREVENT_STRCASECMP_KERNEL")
            .Default(false)
            .Help("Prevent any implementation of the libc strcasecmp from being built and linked\nin the kernel, including NuttX's software-defined version of the libc strcasecmp\nor any other architecture-specific version of it. The ROM-defined\nversion should be linked instead. This option is particularly useful\nwhen it's required that the ROM-defined libc strcasecmp to be used by the kernel\n(for accessing some driver resource, for instance) but the userspace\nis forbidden to use the same ROM-defined versions. In this case,\nNuttX's software-defined version of the libc strcasecmp or arch-specific\nassembly version is built instead.");

        LibcPreventStrcasecmpUser = this.Config<bool>("LIBC_PREVENT_STRCASECMP_USER")
            .Default(false)
            .Help("Prevent any implementation of the libc strcasecmp from being built and linked\nin the userspace, including NuttX's software-defined version of the\nlibc strcasecmp or any other architecture-specific version of it. A ROM-defined\nversion of the libc strcasecmp may be linked to the userspace by the linker.");

        LibcPreventStrchr = this.Config<bool>("LIBC_PREVENT_STRCHR")
            .Default(false);
        if (Symbols.LibcPreventStrchr.Value)
        {
            Symbols.LibcPreventStrchrKernel.Value = true;
            Symbols.LibcPreventStrchrUser.Value = true;
        }

        LibcPreventStrchrKernel = this.Config<bool>("LIBC_PREVENT_STRCHR_KERNEL")
            .Default(false)
            .Help("Prevent any implementation of the libc strchr from being built and linked\nin the kernel, including NuttX's software-defined version of the libc strchr\nor any other architecture-specific version of it. The ROM-defined\nversion should be linked instead. This option is particularly useful\nwhen it's required that the ROM-defined libc to be used by the kernel\n(for accessing some driver resource, for instance) but the userspace\nis forbidden to use the same ROM-defined versions. In this case,\nNuttX's software-defined version of the libc strchr or arch-specific\nassembly version is built instead.");

        LibcPreventStrchrUser = this.Config<bool>("LIBC_PREVENT_STRCHR_USER")
            .Default(false)
            .Help("Prevent any implementation of the libc strchr from being built and linked\nin the userspace, including NuttX's software-defined version of the\nlibc strchr or any other architecture-specific version of it. A ROM-defined\nversion of the libc strchr may be linked to the userspace by the linker.");

        LibcPreventStrchrnul = this.Config<bool>("LIBC_PREVENT_STRCHRNUL")
            .Default(false);
        if (Symbols.LibcPreventStrchrnul.Value)
        {
            Symbols.LibcPreventStrchrnulKernel.Value = true;
            Symbols.LibcPreventStrchrnulUser.Value = true;
        }

        LibcPreventStrchrnulKernel = this.Config<bool>("LIBC_PREVENT_STRCHRNUL_KERNEL")
            .Default(false)
            .Help("Prevent any implementation of the libc strchrnul from being built and linked\nin the kernel, including NuttX's software-defined version of the libc strchrnul\nor any other architecture-specific version of it. The ROM-defined\nversion should be linked instead. This option is particularly useful\nwhen it's required that the ROM-defined libc strchrnul to be used by the kernel\n(for accessing some driver resource, for instance) but the userspace\nis forbidden to use the same ROM-defined versions. In this case,\nNuttX's software-defined version of the libc strchrnul or arch-specific\nassembly version is built instead.");

        LibcPreventStrchrnulUser = this.Config<bool>("LIBC_PREVENT_STRCHRNUL_USER")
            .Default(false)
            .Help("Prevent any implementation of the libc strchrnul from being built and linked\nin the userspace, including NuttX's software-defined version of the\nlibc strchrnul or any other architecture-specific version of it. A ROM-defined\nversion of the libc strchrnul may be linked to the userspace by the linker.");

        LibcPreventStrcmp = this.Config<bool>("LIBC_PREVENT_STRCMP")
            .Default(false);
        if (Symbols.LibcPreventStrcmp.Value)
        {
            Symbols.LibcPreventStrcmpKernel.Value = true;
            Symbols.LibcPreventStrcmpUser.Value = true;
        }

        LibcPreventStrcmpKernel = this.Config<bool>("LIBC_PREVENT_STRCMP_KERNEL")
            .Default(false)
            .Help("Prevent any implementation of the libc strcmp from being built and linked\nin the kernel, including NuttX's software-defined version of the libc strcmp\nor any other architecture-specific version of it. The ROM-defined\nversion should be linked instead. This option is particularly useful\nwhen it's required that the ROM-defined libc strcmp to be used by the kernel\n(for accessing some driver resource, for instance) but the userspace\nis forbidden to use the same ROM-defined versions. In this case,\nNuttX's software-defined version of the libc strcmp or arch-specific\nassembly version is built instead.");

        LibcPreventStrcmpUser = this.Config<bool>("LIBC_PREVENT_STRCMP_USER")
            .Default(false)
            .Help("Prevent any implementation of the libc strcmp from being built and linked\nin the userspace, including NuttX's software-defined version of the\nlibc strcmp or any other architecture-specific version of it. A ROM-defined\nversion of the libc strcmp may be linked to the userspace by the linker.");

        LibcPreventStrcpy = this.Config<bool>("LIBC_PREVENT_STRCPY")
            .Default(false);
        if (Symbols.LibcPreventStrcpy.Value)
        {
            Symbols.LibcPreventStrcpyKernel.Value = true;
            Symbols.LibcPreventStrcpyUser.Value = true;
        }

        LibcPreventStrcpyKernel = this.Config<bool>("LIBC_PREVENT_STRCPY_KERNEL")
            .Default(false)
            .Help("Prevent any implementation of the libc strcpy from being built and linked\nin the kernel, including NuttX's software-defined version of the libc strcpy\nor any other architecture-specific version of it. The ROM-defined\nversion should be linked instead. This option is particularly useful\nwhen it's required that the ROM-defined libc strcpy to be used by the kernel\n(for accessing some driver resource, for instance) but the userspace\nis forbidden to use the same ROM-defined versions. In this case,\nNuttX's software-defined version of the libc strcpy or arch-specific\nassembly version is built instead.");

        LibcPreventStrcpyUser = this.Config<bool>("LIBC_PREVENT_STRCPY_USER")
            .Default(false)
            .Help("Prevent any implementation of the libc strcpy from being built and linked\nin the userspace, including NuttX's software-defined version of the\nlibc strcpy or any other architecture-specific version of it. A ROM-defined\nversion of the libc strcpy may be linked to the userspace by the linker.");

        LibcPreventStrlcat = this.Config<bool>("LIBC_PREVENT_STRLCAT")
            .Default(false);
        if (Symbols.LibcPreventStrlcat.Value)
        {
            Symbols.LibcPreventStrlcatKernel.Value = true;
            Symbols.LibcPreventStrlcatUser.Value = true;
        }

        LibcPreventStrlcatKernel = this.Config<bool>("LIBC_PREVENT_STRLCAT_KERNEL")
            .Default(false)
            .Help("Prevent any implementation of the libc strlcat from being built and linked\nin the kernel, including NuttX's software-defined version of the libc strlcat\nor any other architecture-specific version of it. The ROM-defined\nversion should be linked instead. This option is particularly useful\nwhen it's required that the ROM-defined libc strlcat to be used by the kernel\n(for accessing some driver resource, for instance) but the userspace\nis forbidden to use the same ROM-defined versions. In this case,\nNuttX's software-defined version of the libc strlcat or arch-specific\nassembly version is built instead.");

        LibcPreventStrlcatUser = this.Config<bool>("LIBC_PREVENT_STRLCAT_USER")
            .Default(false)
            .Help("Prevent any implementation of the libc strlcat from being built and linked\nin the userspace, including NuttX's software-defined version of the\nlibc strlcat or any other architecture-specific version of it. A ROM-defined\nversion of the libc strlcat may be linked to the userspace by the linker.");

        LibcPreventStrlen = this.Config<bool>("LIBC_PREVENT_STRLEN")
            .Default(false);
        if (Symbols.LibcPreventStrlen.Value)
        {
            Symbols.LibcPreventStrlenKernel.Value = true;
            Symbols.LibcPreventStrlenUser.Value = true;
        }

        LibcPreventStrlenKernel = this.Config<bool>("LIBC_PREVENT_STRLEN_KERNEL")
            .Default(false)
            .Help("Prevent any implementation of the libc strlen from being built and linked\nin the kernel, including NuttX's software-defined version of the libc strlen\nor any other architecture-specific version of it. The ROM-defined\nversion should be linked instead. This option is particularly useful\nwhen it's required that the ROM-defined libc strlen to be used by the kernel\n(for accessing some driver resource, for instance) but the userspace\nis forbidden to use the same ROM-defined versions. In this case,\nNuttX's software-defined version of the libc strlen or arch-specific\nassembly version is built instead.");

        LibcPreventStrlenUser = this.Config<bool>("LIBC_PREVENT_STRLEN_USER")
            .Default(false)
            .Help("Prevent any implementation of the libc strlen from being built and linked\nin the userspace, including NuttX's software-defined version of the\nlibc strlen or any other architecture-specific version of it. A ROM-defined\nversion of the libc strlen may be linked to the userspace by the linker.");

        LibcPreventStrlcpy = this.Config<bool>("LIBC_PREVENT_STRLCPY")
            .Default(false);
        if (Symbols.LibcPreventStrlcpy.Value)
        {
            Symbols.LibcPreventStrlcpyKernel.Value = true;
            Symbols.LibcPreventStrlcpyUser.Value = true;
        }

        LibcPreventStrlcpyKernel = this.Config<bool>("LIBC_PREVENT_STRLCPY_KERNEL")
            .Default(false)
            .Help("Prevent any implementation of the libc strlcpy from being built and linked\nin the kernel, including NuttX's software-defined version of the libc strlcpy\nor any other architecture-specific version of it. The ROM-defined\nversion should be linked instead. This option is particularly useful\nwhen it's required that the ROM-defined libc strlcpy to be used by the kernel\n(for accessing some driver resource, for instance) but the userspace\nis forbidden to use the same ROM-defined versions. In this case,\nNuttX's software-defined version of the libc strlcpy or arch-specific\nassembly version is built instead.");

        LibcPreventStrlcpyUser = this.Config<bool>("LIBC_PREVENT_STRLCPY_USER")
            .Default(false)
            .Help("Prevent any implementation of the libc strlcpy from being built and linked\nin the userspace, including NuttX's software-defined version of the\nlibc strlcpy or any other architecture-specific version of it. A ROM-defined\nversion of the libc strlcpy may be linked to the userspace by the linker.");

        LibcPreventStrncasecmp = this.Config<bool>("LIBC_PREVENT_STRNCASECMP")
            .Default(false);
        if (Symbols.LibcPreventStrncasecmp.Value)
        {
            Symbols.LibcPreventStrncasecmpKernel.Value = true;
            Symbols.LibcPreventStrncasecmpUser.Value = true;
        }

        LibcPreventStrncasecmpKernel = this.Config<bool>("LIBC_PREVENT_STRNCASECMP_KERNEL")
            .Default(false)
            .Help("Prevent any implementation of the libc strncasecmp from being built and linked\nin the kernel, including NuttX's software-defined version of the libc strncasecmp\nor any other architecture-specific version of it. The ROM-defined\nversion should be linked instead. This option is particularly useful\nwhen it's required that the ROM-defined libc strncasecmp to be used by the kernel\n(for accessing some driver resource, for instance) but the userspace\nis forbidden to use the same ROM-defined versions. In this case,\nNuttX's software-defined version of the libc strncasecmp or arch-specific\nassembly version is built instead.");

        LibcPreventStrncasecmpUser = this.Config<bool>("LIBC_PREVENT_STRNCASECMP_USER")
            .Default(false)
            .Help("Prevent any implementation of the libc strncasecmp from being built and linked\nin the userspace, including NuttX's software-defined version of the\nlibc strncasecmp or any other architecture-specific version of it. A ROM-defined\nversion of the libc strncasecmp may be linked to the userspace by the linker.");

        LibcPreventStrncat = this.Config<bool>("LIBC_PREVENT_STRNCAT")
            .Default(false);
        if (Symbols.LibcPreventStrncat.Value)
        {
            Symbols.LibcPreventStrncatKernel.Value = true;
            Symbols.LibcPreventStrncatUser.Value = true;
        }

        LibcPreventStrncatKernel = this.Config<bool>("LIBC_PREVENT_STRNCAT_KERNEL")
            .Default(false)
            .Help("Prevent any implementation of the libc strncat from being built and linked\nin the kernel, including NuttX's software-defined version of the libc strncat\nor any other architecture-specific version of it. The ROM-defined\nversion should be linked instead. This option is particularly useful\nwhen it's required that the ROM-defined libc strncat to be used by the kernel\n(for accessing some driver resource, for instance) but the userspace\nis forbidden to use the same ROM-defined versions. In this case,\nNuttX's software-defined version of the libc strncat or arch-specific\nassembly version is built instead.");

        LibcPreventStrncatUser = this.Config<bool>("LIBC_PREVENT_STRNCAT_USER")
            .Default(false)
            .Help("Prevent any implementation of the libc strncat from being built and linked\nin the userspace, including NuttX's software-defined version of the\nlibc strncat or any other architecture-specific version of it. A ROM-defined\nversion of the libc strncat may be linked to the userspace by the linker.");

        LibcPreventStrnlen = this.Config<bool>("LIBC_PREVENT_STRNLEN")
            .Default(false);
        if (Symbols.LibcPreventStrnlen.Value)
        {
            Symbols.LibcPreventStrnlenKernel.Value = true;
            Symbols.LibcPreventStrnlenUser.Value = true;
        }

        LibcPreventStrnlenKernel = this.Config<bool>("LIBC_PREVENT_STRNLEN_KERNEL")
            .Default(false)
            .Help("Prevent any implementation of the libc strnlen from being built and linked\nin the kernel, including NuttX's software-defined version of the libc strnlen\nor any other architecture-specific version of it. The ROM-defined\nversion should be linked instead. This option is particularly useful\nwhen it's required that the ROM-defined libc strnlen to be used by the kernel\n(for accessing some driver resource, for instance) but the userspace\nis forbidden to use the same ROM-defined versions. In this case,\nNuttX's software-defined version of the libc strnlen or arch-specific\nassembly version is built instead.");

        LibcPreventStrnlenUser = this.Config<bool>("LIBC_PREVENT_STRNLEN_USER")
            .Default(false)
            .Help("Prevent any implementation of the libc strnlen from being built and linked\nin the userspace, including NuttX's software-defined version of the\nlibc strnlen or any other architecture-specific version of it. A ROM-defined\nversion of the libc strnlen may be linked to the userspace by the linker.");

        LibcPreventStrncmp = this.Config<bool>("LIBC_PREVENT_STRNCMP")
            .Default(false);
        if (Symbols.LibcPreventStrncmp.Value)
        {
            Symbols.LibcPreventStrncmpKernel.Value = true;
            Symbols.LibcPreventStrncmpUser.Value = true;
        }

        LibcPreventStrncmpKernel = this.Config<bool>("LIBC_PREVENT_STRNCMP_KERNEL")
            .Default(false)
            .Help("Prevent any implementation of the libc strncmp from being built and linked\nin the kernel, including NuttX's software-defined version of the libc strncmp\nor any other architecture-specific version of it. The ROM-defined\nversion should be linked instead. This option is particularly useful\nwhen it's required that the ROM-defined libc to be used by the kernel\n(for accessing some driver resource, for instance) but the userspace\nis forbidden to use the same ROM-defined versions. In this case,\nNuttX's software-defined version of the libc or arch-specific\nassembly version is built instead.");

        LibcPreventStrncmpUser = this.Config<bool>("LIBC_PREVENT_STRNCMP_USER")
            .Default(false)
            .Help("Prevent any implementation of the libc strncmp from being built and linked\nin the userspace, including NuttX's software-defined version of the\nlibc strncmp or any other architecture-specific version of it. A ROM-defined\nversion of the libc strncmp may be linked to the userspace by the linker.");

        LibcPreventStrncpy = this.Config<bool>("LIBC_PREVENT_STRNCPY")
            .Default(false);
        if (Symbols.LibcPreventStrncpy.Value)
        {
            Symbols.LibcPreventStrncpyKernel.Value = true;
            Symbols.LibcPreventStrncpyUser.Value = true;
        }

        LibcPreventStrncpyKernel = this.Config<bool>("LIBC_PREVENT_STRNCPY_KERNEL")
            .Default(false)
            .Help("Prevent any implementation of the libc strncpy from being built and linked\nin the kernel, including NuttX's software-defined version of the libc strncpy\nor any other architecture-specific version of it. The ROM-defined\nversion should be linked instead. This option is particularly useful\nwhen it's required that the ROM-defined libc strncpy to be used by the kernel\n(for accessing some driver resource, for instance) but the userspace\nis forbidden to use the same ROM-defined versions. In this case,\nNuttX's software-defined version of the libc strncpy or arch-specific\nassembly version is built instead.");

        LibcPreventStrncpyUser = this.Config<bool>("LIBC_PREVENT_STRNCPY_USER")
            .Default(false)
            .Help("Prevent any implementation of the libc strncpy from being built and linked\nin the userspace, including NuttX's software-defined version of the\nlibc strncpy or any other architecture-specific version of it. A ROM-defined\nversion of the libc strncpy may be linked to the userspace by the linker.");

        LibcPreventStrrchr = this.Config<bool>("LIBC_PREVENT_STRRCHR")
            .Default(false);
        if (Symbols.LibcPreventStrrchr.Value)
        {
            Symbols.LibcPreventStrrchrKernel.Value = true;
            Symbols.LibcPreventStrrchrUser.Value = true;
        }

        LibcPreventStrrchrKernel = this.Config<bool>("LIBC_PREVENT_STRRCHR_KERNEL")
            .Default(false)
            .Help("Prevent any implementation of the libc strrchr from being built and linked\nin the kernel, including NuttX's software-defined version of the libc strrchr\nor any other architecture-specific version of it. The ROM-defined\nversion should be linked instead. This option is particularly useful\nwhen it's required that the ROM-defined libc strrchr to be used by the kernel\n(for accessing some driver resource, for instance) but the userspace\nis forbidden to use the same ROM-defined versions. In this case,\nNuttX's software-defined version of the libc strrchr or arch-specific\nassembly version is built instead.");

        LibcPreventStrrchrUser = this.Config<bool>("LIBC_PREVENT_STRRCHR_USER")
            .Default(false)
            .Help("Prevent any implementation of the libc strrchr from being built and linked\nin the userspace, including NuttX's software-defined version of the\nlibc strrchr or any other architecture-specific version of it. A ROM-defined\nversion of the libc strrchr may be linked to the userspace by the linker.");

        if (Symbols.ArchArm.Value)
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.Arm.ArmMenu>();
        }

        if (Symbols.ArchArm64.Value)
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.Arm64.Arm64Menu>();
        }

        if (Symbols.ArchRiscv.Value)
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.RiscV.RiscVMenu>();
        }

        if (Symbols.ArchSim.Value)
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.Sim.SimMenu>();
        }

        if (Symbols.ArchX86.Value)
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.X86.X86Menu>();
        }

        if (Symbols.ArchX8664.Value)
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.X8664.X8664Menu>();
        }

        if (Symbols.ArchXtensa.Value)
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.Xtensa.XtensaMenu>();
        }

        if (Symbols.ArchRenesas.Value)
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.Renesas.RenesasMenu>();
        }

        if (Symbols.ArchSparc.Value)
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.Sparc.SparcMenu>();
        }
    }
}
