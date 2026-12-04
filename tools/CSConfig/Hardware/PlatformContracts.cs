namespace CSConfig.Hardware;

[Flags]
public enum MemoryAccess
{
    None = 0,
    Read = 1 << 0,
    Write = 1 << 1,
    Execute = 1 << 2,
    ReadWrite = Read | Write,
    ReadExecute = Read | Execute,
    ReadWriteExecute = Read | Write | Execute
}

public enum CachePolicy
{
    None = 0,
    WriteThrough = 1,
    WriteBack = 2
}

public sealed record MemoryWindow(
    string Name,
    ulong CpuBase,
    ulong DmaBase,
    ulong Size,
    ulong MasterMask,
    MemoryAccess Access,
    CachePolicy CachePolicy,
    uint CacheLineBytes = 0);

public interface IMemoryWindowContributor
{
    IEnumerable<MemoryWindow> MemoryWindows { get; }
}

public interface IChip
{
    string Name { get; }
    string Architecture { get; }
    IReadOnlyDictionary<string, string> Identity { get; }
    IReadOnlyList<MemoryWindow> MemoryWindows { get; }
    IReadOnlyList<IProviderNode> Providers { get; }
    IReadOnlyList<CObjectDecl> BuildFirmwareObjects(IPlatform mainPlatform, IReadOnlyList<IDeviceNode> firmwareDevices)
    {
        if (mainPlatform.Clock.BuildFirmwareObject(firmwareDevices) is { } clkObj)
            return [clkObj];
        return [];
    }
}

public interface IClockPlan
{
    ulong SystemClockHz { get; }
    CValue Config { get; }
    SourceRef? Source => null;
    CObjectDecl? BuildFirmwareObject(IReadOnlyList<IDeviceNode> firmwareDevices) => null;
    void Validate(ValidationContext ctx, IChip chip);
}

public interface IPlatform
{
    string BoardName { get; }
    bool IsDerived { get; }
    SourceRef? Source => null;
    IChip Chip { get; }
    IClockPlan Clock { get; }
    FirmwareDecl Firmware { get; }
    IReadOnlyList<IDeviceNode> Devices { get; }
    IReadOnlyList<IProviderNode> Providers { get; }
    IReadOnlyList<MemoryWindow> MemoryWindows { get; }
    Aliases Aliases { get; }
    Chosen Chosen { get; }
    IReadOnlyList<DriverRef> IncludedDrivers { get; }
    IReadOnlyList<FamilyRef> IncludedFamilies { get; }
    void Validate(ValidationContext ctx);
}
