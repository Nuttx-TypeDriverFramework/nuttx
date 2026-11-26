using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.Arm;

internal sealed class ArmMenu : Menu
{
    public Config<bool> LibcArchCrc32 { get; private set; } = null!;

    internal ArmMenu()
    {
        if (Symbols.ArchArmv7m.Value)
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.Arm.Armv7M.Armv7MMenu>();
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
