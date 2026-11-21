namespace CSConfig.AuthoringDemo;

public static class NetworkSettings
{
    public static void Define(IMenu menu)
    {
        var network = menu.Config("enabled", "网络", false);
        var upload = menu.Config("upload", "日志上传", false);
        var diagnostics = menu.Config("diagnostics", "远程诊断", false);
        var advanced = menu.Config("advanced", "高级设置", false);
        var timeout = menu.Config("timeout", "网络超时（秒）", 30);

        network.RequireTrue(upload);
        network.RequireTrue(diagnostics);
        timeout.IsVisible = advanced.Value;
        timeout.IsActive = network.Value;
        advanced.Changed += (_, _) => timeout.IsVisible = advanced.Value;
        network.Changed += (_, _) => timeout.IsActive = network.Value;
    }

    public static void DefineCycle(IMenu menu)
    {
        var enabled = menu.Config("enabled", "测试循环要求", false);
        var a = menu.Config("a", "A", false);
        var b = menu.Config("b", "B", false);
        enabled.Changed += (_, _) => { if (enabled.Value) a.Value = true; };
        a.Changed += (_, _) => { if (enabled.Value) b.Value = a.Value; };
        b.Changed += (_, _) => { if (enabled.Value) a.Value = !b.Value; };
    }
}
