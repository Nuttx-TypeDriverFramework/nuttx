using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Regex;

internal sealed class RegexMenu : Menu
{
    public Config<bool> LibcRegex { get; private set; } = null!;

    internal RegexMenu()
    {
        if (Symbols.AllowMitComponents.Value)
        {
            LibcRegex = this.Config<bool>("LIBC_REGEX")
                .Prompt("Enable regex")
                .Default(true)
                .Help("provide the regex related func, include regcomp, regexec.");
        }
    }
}
