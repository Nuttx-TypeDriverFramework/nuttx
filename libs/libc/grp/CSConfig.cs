using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Grp;

internal sealed class GrpMenu : Menu
{
    public Config<bool> LibcGroupFile { get; private set; } = null!;
    public Config<string> LibcGroupFilepath { get; private set; } = null!;
    public Config<int> LibcGroupNusers { get; private set; } = null!;
    public Config<int> LibcGroupLinesize { get; private set; } = null!;

    internal GrpMenu()
    {
        LibcGroupFile = this.Config<bool>("LIBC_GROUP_FILE")
            .Prompt("Have group file")
            .Default(false)
            .Help("Have a group file.  The format of the group file is:\n\n    group:x:gid:users\n\n  Where:\n    group:  The group name\n    x:      Group password\n    gid:    Group ID\n    users:  A comma separated list of members of the group");

        if (LibcGroupFile.Value)
        {
            LibcGroupFilepath = this.Config<string>("LIBC_GROUP_FILEPATH")
                .Prompt("Path to group file")
                .Default("/etc/group")
                .Help("Provides the location of the group file.  The default is /etc/group");

            LibcGroupNusers = this.Config<int>("LIBC_GROUP_NUSERS")
                .Prompt("Maximum group members")
                .Default(8)
                .Help("The maximum length number of user names that can be reported for a\ngroup.");

            LibcGroupLinesize = this.Config<int>("LIBC_GROUP_LINESIZE")
                .Prompt("Maximum line size")
                .Default(80)
                .Help("The maximum length of one line in the group file.  This determines\nthe size of the I/O buffer used to access the group file.");
        }
    }
}
