using CSConfig.Hosting;

[assembly: HostAdapter(typeof(CSConfig.NuttX.NuttXHostAdapter))]

namespace CSConfig.NuttX;

public sealed class NuttXHostAdapter : IHostAdapter
{
    public HostMetadata Metadata { get; } = new(
        Id: "nuttx",
        DisplayName: "NuttX",
        CliDescription: "CSConfig unified NuttX software configuration and executable C# DeviceTree compiler.",
        BannerTitle: "CSConfig  /  NuttX 配置",
        DefaultUserConfigFileName: "product.csconfig",
        DefaultHeaderFileName: "config.h",
        DefaultResolvedConfigName: ".config",
        SourceRootDialogTitle: "选择含 nuttx 和 apps 的 C# 源码目录",
        RestoreInstructions: "请用 ProjectInit/project.py register <包根目录> 注册所需版本，然后点击“重试自动恢复”。",
        BaselineDialogTitle: "选择基线 .csconfig、.config 或 defconfig",
        BaselineDialogFilter: "CSConfig 基线 (*.csconfig)|*.csconfig|配置文件|.config;defconfig;*.config|所有文件|*.*",
        HeaderDialogFilter: "C 头文件|*.h");

    public IWorkspaceService Workspace => NuttXWorkspaceService.Instance;
    public IHardwareLoader Hardware => NuttXHardwareLoader.Instance;
    public IConfigExporter ConfigExporter => NuttXConfigExporter.Instance;
    public IFirmwareGenerator FirmwareGenerator => NuttXFirmwareGenerator.Instance;
    public ISourceOriginMapper SourceOrigins => NuttXSourceOriginMapper.Instance;
}
