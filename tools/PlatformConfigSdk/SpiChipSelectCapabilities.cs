namespace Nuttx.PlatformConfig;

public sealed class SpiChipSelectCapabilities
{
    internal SpiChipSelectCapabilities(string moduleTarget, string moduleVersion,
        string stableName, string controllerStableName, uint selector,
        uint kind, uint pinProviderResourceId, uint pinId, uint activeLevel,
        uint modeMask, uint wordBits, uint executionMask, uint maxRateHz,
        string sourcePath, string nativeHeader,
        IReadOnlyDictionary<uint, string> sourceMacros)
    {
        ModuleTarget = moduleTarget;
        ModuleVersion = moduleVersion;
        StableName = stableName;
        ControllerStableName = controllerStableName;
        Selector = selector;
        Kind = kind;
        PinProviderResourceId = pinProviderResourceId;
        PinId = pinId;
        ActiveLevel = activeLevel;
        ModeMask = modeMask;
        WordBits = wordBits;
        ExecutionMask = executionMask;
        MaxRateHz = maxRateHz;
        SourcePath = sourcePath;
        NativeHeader = nativeHeader;
        SourceMacros = sourceMacros.ToDictionary(item => item.Key,
            item => item.Value);
    }

    public string ModuleTarget { get; }
    public string ModuleVersion { get; }
    public string StableName { get; }
    public string ControllerStableName { get; }
    internal uint Selector { get; }
    public uint Kind { get; }
    public uint PinProviderResourceId { get; }
    public uint PinId { get; }
    public uint ActiveLevel { get; }
    public uint ModeMask { get; }
    public uint WordBits { get; }
    public uint ExecutionMask { get; }
    public uint MaxRateHz { get; }
    internal string SourcePath { get; }
    internal string NativeHeader { get; }
    internal IReadOnlyDictionary<uint, string> SourceMacros { get; }
}
