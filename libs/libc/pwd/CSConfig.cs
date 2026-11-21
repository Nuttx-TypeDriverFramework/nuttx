using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Pwd;

internal sealed class PwdMenu : Menu
{
    public Config<bool> LibcPasswdFile { get; private set; } = null!;
    public Config<string> LibcPasswdFilepath { get; private set; } = null!;
    public Config<int> LibcPasswdLinesize { get; private set; } = null!;

    internal PwdMenu()
    {
        LibcPasswdFile = this.Config<bool>("LIBC_PASSWD_FILE")
            .Prompt("Have passwd file")
            .Default(false)
            .Help("Have a passwd file.  The format of the password file is:\n\n    user:x:uid:gid:home\n\n  Where:\n    user:  User name\n    x:     Encrypted password\n    uid:   User ID\n    gid:   Group ID\n    home:  Login directory");

        if (LibcPasswdFile.Value)
        {
            LibcPasswdFilepath = this.Config<string>("LIBC_PASSWD_FILEPATH")
                .Prompt("Path to passwd file")
                .Default("/etc/passwd")
                .Help("Provides the location of the passwd file.  The default is /etc/passwd");

            LibcPasswdLinesize = this.Config<int>("LIBC_PASSWD_LINESIZE")
                .Prompt("Maximum line size")
                .Default(80)
                .Help("The maximum length of one line in the passwd file.  This determines\nthe size of the I/O buffer used to access the passwd file.");
        }
    }
}
