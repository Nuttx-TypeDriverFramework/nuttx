using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Syscall;

internal sealed class SyscallMenu : Menu
{
    public Config<bool> LibSyscall { get; private set; } = null!;
    public Config<int> SysNnest { get; private set; } = null!;

    internal SyscallMenu()
    {
        LibSyscall = this.Config<bool>("LIB_SYSCALL", isMenu: true)
            .Prompt("System call support")
            .Default(false)
            .Help("Build in support for \"system calls\".  System calls are used to\nimplement a call gate mechanism that can be be used to call from\nuser code into the kernel.  This is only useful for user code that\nlies outside of the kernel such as when the BUILD_PROTECTED or\nBUILD_KERNEL builds are selected.\n\nThis permits calls from user-mode code into kernel mode; the call\ngate will change the mode of operation from user to supervisor mode,\nthen call into the OS code on behalf of the user-mode application.\n\nIf if there are no privilege issues preventing the call, system\ncalls may also be of value because it can eliminate the need for\nsymbol tables when linking external modules to the NuttX base code.\nThe selection will build libsyscall.  External modules can then link\nwith libsyscall when they are built and they can call into the OS\nwith no knowledge of the actual address in the OS.  In this case,\nthey call into a proxy that is link with the external code; that\nproxy then marshals the call parameter and invokes the system call\nto accomplish the interface.");

        if (LibSyscall.Value)
        {
            SysNnest = this.Config<int>("SYS_NNEST")
                .Prompt("Number of nested system calls")
                .Default(2)
                .Help("This is architecture dependent.  Most architectures allocate\nresources to manage a fixed, maximum number of nested system calls.\nA nested system call occurs in the following scenario:  (1) A non-\nprivileged user thread executes a system call, (2) part of the\nsystem call processing cause a call back into the user space code,\nand (3) the user space code performs another system call.\n\nI don't believe that any nested system calls will occur in the\ncurrent design so the default maximum nesting level of 2 should be\nmore than sufficient.");
        }
    }
}
