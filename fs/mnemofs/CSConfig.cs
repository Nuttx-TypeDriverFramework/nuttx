using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Fs.Mnemofs;

internal sealed class MnemofsMenu : Menu
{
    public Config<bool> FsMnemofs { get; private set; } = null!;

    internal MnemofsMenu()
    {
        if (!Symbols.DisableMountpoint.Value && Symbols.MtdNand.Value)
        {
            FsMnemofs = this.Config<bool>("FS_MNEMOFS")
                .Prompt("MNEMOFS NAND Flash File System")
                .Default(false)
                .Help("Build the mnemofs NAND flash file system.");
        }
    }
}
