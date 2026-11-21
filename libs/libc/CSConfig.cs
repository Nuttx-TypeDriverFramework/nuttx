using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc;

internal sealed class LibcMenu : Menu
{

    internal LibcMenu()
    {
        this.Comment("Standard C Library Options");

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Stdio.StdioMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Audio.AudioMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.MachineMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Stdlib.StdlibMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Unistd.UnistdMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.String.StringMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Pthread.PthreadMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Dlfcn.DlfcnMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Elf.ElfMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Gdbstub.GdbstubMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Grp.GrpMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Pwd.PwdMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Locale.LocaleMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Lzf.LzfMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Time.TimeMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Tls.TlsMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Net.NetMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Netdb.NetdbMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Misc.MiscMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Wqueue.WqueueMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Hex2bin.Hex2binMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Userfs.UserfsMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Builtin.BuiltinMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Symtab.SymtabMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Stream.StreamMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Regex.RegexMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Gnssutils.GnssutilsMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Fdt.FdtMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Queue.QueueMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Ics.IcsMenu>();
    }
}
