using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.Arm;

internal sealed class ArmMenu : Menu
{
    public Config<bool> LibcArchCrc32 { get; private set; } = null!;

    internal ArmMenu()
    {
        if (Symbols.ArchArm7tdmi.Value || Symbols.ArchArm920t.Value || Symbols.ArchArm926ejs.Value || Symbols.ArchArm1136j.Value || Symbols.ArchArm1156t2.Value || Symbols.ArchArm1176jz.Value)
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.Arm.Arm.ArmMenu>();
        }

        if (Symbols.ArchArmv7a.Value)
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.Arm.Armv7A.Armv7AMenu>();
        }

        if (Symbols.ArchArmv7r.Value)
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.Arm.Armv7R.Armv7RMenu>();
        }

        if (Symbols.ArchArmv6m.Value)
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.Arm.Armv6M.Armv6MMenu>();
        }

        if (Symbols.ArchArmv7m.Value)
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.Arm.Armv7M.Armv7MMenu>();
        }

        if (Symbols.ArchArmv8m.Value)
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.Arm.Armv8M.Armv8MMenu>();
        }

        if (Symbols.ArchArmv8r.Value)
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.Arm.Armv8R.Armv8RMenu>();
        }

        if (Symbols.ArchHaveCrc32.Value)
        {
            LibcArchCrc32 = this.Config<bool>("LIBC_ARCH_CRC32")
                .Prompt("Enable optimized crc32 for ARM")
                .Default(false)
                .Help("Enable optimized arm neon specific crc32 library function");
        }
    }
}
