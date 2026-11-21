using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm64.Qemu.QemuArmv8a;

internal sealed class QemuArmv8aMenu : Menu
{

    internal QemuArmv8aMenu()
    {
        if (Symbols.ArchBoardQemuArmv8a.Value)
        {
        }
    }
}
