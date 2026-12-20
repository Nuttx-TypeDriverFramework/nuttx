using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX;

/// <summary>
/// NuttX kernel module node for unified resource-tree instantiation (<c>new NuttXKernel(mcu)</c>).
/// </summary>
[CSConfigModule("NuttX.kernel")]
public sealed record NuttXKernel : IKernelModuleNode
{
    public NuttXKernel(
        IChip chip,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
    {
        ArgumentNullException.ThrowIfNull(chip);
        Chip = chip;
        Source = string.IsNullOrWhiteSpace(callerFile)
            ? null
            : new SourceRef(callerFile, string.IsNullOrWhiteSpace(callerMember) ? nameof(NuttXKernel) : callerMember);
    }

    public IChip Chip { get; }
    public string ModuleId => "NuttX.kernel";
    public SourceRef? Source { get; }
}

/// <summary>
/// NuttX apps module node (NSH and built-in applications) depending on <see cref="NuttXKernel"/>.
/// </summary>
[CSConfigModule("NuttX.apps")]
public sealed record NuttXApps : IServiceModuleNode
{
    public NuttXApps(
        NuttXKernel kernel,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
    {
        ArgumentNullException.ThrowIfNull(kernel);
        Kernel = kernel;
        Source = string.IsNullOrWhiteSpace(callerFile)
            ? null
            : new SourceRef(callerFile, string.IsNullOrWhiteSpace(callerMember) ? nameof(NuttXApps) : callerMember);
    }

    public NuttXKernel Kernel { get; }
    IKernelModuleNode IServiceModuleNode.Kernel => Kernel;
    public string ModuleId => "NuttX.apps";
    public SourceRef? Source { get; }
}
