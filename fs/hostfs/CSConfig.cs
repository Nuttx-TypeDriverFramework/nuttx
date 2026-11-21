using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Fs.Hostfs;

internal sealed class HostfsMenu : Menu
{
    public Config<bool> FsHostfs { get; private set; } = null!;

    internal HostfsMenu()
    {
        if (!Symbols.DisableMountpoint.Value)
        {
            FsHostfs = this.Config<bool>("FS_HOSTFS")
                .Prompt("Host File System")
                .Default(false)
                .Help("The Host file system provides a mechanism to mount directories\nfrom the host OS during simulation mode.  The host directory\nto be \"mounted\" is specified during the mount command using\nthe -o command line switch, such as:\n\n        mount -t hostfs -o fs=/home/user/nuttx_root /host\n\nFor non-NSH operation, the option \"fs=home/user/nuttx_root\" would\nbe passed to the 'mount()' routine using the optional 'void *data'\nparameter.\n\nThe backend implementation is arch-dependent.\nAs of writing this, it's implemented for sim, arm and xtensa.\n\nNote: depending on the backend implementations, hostfs might\nonly provide very restricted subset of filesystem operations.\n\nSim: It's implemented with direct calls to the host OS API.\nIt likely consumes a lot of stack than ordinary NuttX codebase.\nYou likely need to make task stack sizes huge (e.g. 64KB) to\navoid stack overrun.\n\nArm, xtensa: It's implemented using a special CPU instruction\nto trigger a trap for a hypervisor.\nIf you are using qemu, it has the `-semihosting` command line\noption to enable the handling of the trap.\nTheoretically, it can work for other environments as well.\nE.g. a real hardware + JTAG + OpenOCD.");
        }
    }
}
