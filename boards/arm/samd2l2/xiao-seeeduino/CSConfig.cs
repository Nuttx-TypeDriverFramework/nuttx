using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Samd2l2.XiaoSeeeduino;

internal sealed class XiaoSeeeduinoMenu : Menu
{
    public XiaoSeeeduinoXiaoSeeeduinoMenu XiaoSeeeduino { get; private set; } = null!;

    internal XiaoSeeeduinoMenu()
    {
        if (Symbols.ArchBoardXiaoSeeeduino.Value)
        {
            XiaoSeeeduino = this.Add(new XiaoSeeeduinoXiaoSeeeduinoMenu());
        }
    }
}

internal sealed class XiaoSeeeduinoXiaoSeeeduinoMenu : Menu
{

    internal XiaoSeeeduinoXiaoSeeeduinoMenu() : base("XIAO Seeeduino")
    {
    }
}
