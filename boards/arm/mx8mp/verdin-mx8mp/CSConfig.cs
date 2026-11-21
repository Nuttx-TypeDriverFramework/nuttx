using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Mx8mp.VerdinMx8mp;

internal sealed class VerdinMx8mpMenu : Menu
{
    public Config<bool> Mx8mpRunFromItcm { get; private set; } = null!;

    internal VerdinMx8mpMenu()
    {
        Mx8mpRunFromItcm = this.Config<bool>("MX8MP_RUN_FROM_ITCM")
            .Prompt("Run from Instruction Tightly Coupled Memory (ITCM)")
            .Default(false)
            .Help("Run software from ITCM instead of DDR memory");
    }
}
