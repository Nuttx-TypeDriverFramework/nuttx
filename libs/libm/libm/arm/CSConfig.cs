using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libm.Libm.Arm;

internal sealed class ArmMenu : Menu
{

    internal ArmMenu()
    {
        if (Symbols.ArchArmv7m.Value)
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libm.Libm.Arm.Armv7M.Armv7MMenu>();
        }
    }
}
