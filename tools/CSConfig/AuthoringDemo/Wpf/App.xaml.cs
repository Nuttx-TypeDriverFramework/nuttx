using System.Windows;

namespace CSConfig.AuthoringDemo.Wpf;

public partial class App : Application
{
    protected override void OnStartup(StartupEventArgs e)
    {
        base.OnStartup(e);
        MainWindow? window = e.Args.Select(arg => arg.ToLowerInvariant()).ToArray() switch
        {
            [] => new MainWindow(RegionSettings.Define),
            ["--scale"] => new MainWindow(ScaleSettings.Define, "配置作者样板 · 规模演示"),
            ["--network-topology"] => Wpf.MainWindow.NetworkTopologyDemo(),
            ["--logic"] => Wpf.MainWindow.LogicDemo(),
            ["--nested", "100"] => Wpf.MainWindow.NestedDemo(100),
            ["--nested", "1000"] => Wpf.MainWindow.NestedDemo(1000),
            _ => null
        };
        if (window == null)
        {
            MessageBox.Show("启动参数可选 --network-topology、--logic、--scale、--nested 100 或 --nested 1000。", "配置作者样板");
            Shutdown(2);
            return;
        }
        window.Show();
    }
}
