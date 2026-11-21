using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Qemu.QemuArmv7r;

internal sealed class QemuArmv7rMenu : Menu
{

    internal QemuArmv7rMenu()
    {
        if (Symbols.ArchBoardQemuArmv7r.Value)
        {
        }
    }
}
