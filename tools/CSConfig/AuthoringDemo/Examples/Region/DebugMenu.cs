namespace CSConfig.AuthoringDemo;

public sealed class DebugMenu
{
    public Config<bool> Enabled { get; }
    public Config<int> Level { get; }

    public DebugMenu(IMenu menu)
    {
        Enabled = menu.Config("enabled", "开启调试", false);
        Level = menu.Config("level", "日志级别", 1);
        Level.IsVisible = Enabled.Value;
        Enabled.Changed += (_, _) => Level.IsVisible = Enabled.Value;
    }
}
