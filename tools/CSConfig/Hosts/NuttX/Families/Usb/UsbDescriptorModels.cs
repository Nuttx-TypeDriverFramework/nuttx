using CSConfig.Hardware;

namespace CSConfig.NuttX.Families.Usb;

public enum UsbPhyKind : byte
{
    EmbeddedFs = 0,
    ExternalUlpiHs = 1
}

public enum UsbFunctionKind : byte
{
    CdcAcm = 0,
    VendorBulk = 1,
    CdcNcm = 2,
    MscBot = 3
}

public static class UsbDescriptorLimits
{
    public const uint DeviceDescMaxBytes = 18u;
    public const uint DeviceQualifierDescMaxBytes = 10u;
    public const uint FsConfigDescMaxBytes = 1024u;
    public const uint HsConfigDescMaxBytes = 1024u;
    public const uint BosDescMaxBytes = 256u;
    public const uint MsOs20DescMaxBytes = 512u;
    public const uint StringTableMaxBytes = 512u;

    public const byte DefaultMsOs20VendorCode = 0x20;
    public const ushort FsMaxPacketSize = 64;
    public const ushort HsMaxPacketSize = 512;
    public const ushort IntMaxPacketSize = 16;
}

public interface IUsbFifoPlan { }

public sealed record UsbFifoPlanInput(
    UsbPhyKind Phy,
    TransportMode Transport,
    bool HsCapable,
    byte MaxDeviceEndpoints,
    IReadOnlyDictionary<string, CompiledUsbFunctionAllocation> Allocations);

public interface IUsbFifoPlanner
{
    IUsbFifoPlan? Plan(
        UsbFifoPlanInput input,
        ValidationContext ctx,
        SourceRef source,
        string deviceName);
}

public sealed record UsbDeviceIdentity(
    ushort VendorId,
    ushort ProductId,
    ushort BcdDevice,
    string Manufacturer,
    string Product,
    string DefaultSerial,
    ushort MaxPowerMa = 250,
    bool SelfPowered = true);

public sealed record CompiledUsbFunctionAllocation(
    string FunctionName,
    UsbFunctionKind Kind,
    byte FirstInterface,
    byte InterfaceCount,
    byte EpIntIn,
    byte EpBulkIn,
    byte EpBulkOut,
    ushort FsMps,
    ushort HsMps,
    byte InterfaceStringIndex,
    byte MacStringIndex,
    byte[]? MacBytes = null);

public sealed record CompiledUsbTopology(
    UsbPhyKind Phy,
    TransportMode Transport,
    bool HsCapable,
    byte MsOs20VendorCode,
    byte[] DeviceDesc,
    byte[] DeviceQualifierDesc,
    byte[] FsConfigDesc,
    byte[] HsConfigDesc,
    byte[] BosDesc,
    byte[] MsOs20Desc,
    byte[] StringTable,
    IReadOnlyDictionary<string, CompiledUsbFunctionAllocation> Allocations,
    IUsbFifoPlan? FifoPlan = null);

public interface IUsbDeviceNode : IDeviceNode
{
    UsbPhyKind Phy { get; }
    TransportMode Transport { get; }
    byte MaxDeviceEndpoints { get; }
    UsbDeviceIdentity Identity { get; }
    byte MsOs20VendorCode => UsbDescriptorLimits.DefaultMsOs20VendorCode;
    uint CacheLineBytes => ChipCacheGeometry.MinDmaAlignBytes;
    IUsbFifoPlanner? FifoPlanner => null;
    CompiledUsbTopology? CompiledTopology { get; }

    IUsbDeviceNode WithCompiledTopology(CompiledUsbTopology topology);
}

public interface IUsbFunctionNode : IDeviceNode
{
    UsbFunctionKind FunctionKind { get; }
    string InterfaceName { get; }
    byte? ManualIntInEp { get; }
    byte? ManualBulkInEp { get; }
    byte? ManualBulkOutEp { get; }
    CompiledUsbFunctionAllocation? CompiledAllocation { get; }

    IUsbFunctionNode WithCompiledAllocation(IUsbDeviceNode compiledParent, CompiledUsbFunctionAllocation allocation);
}

public interface IUsbBulkFunctionNode : IUsbFunctionNode
{
    string? WinUsbInterfaceGuid { get; }
}

public interface IUsbNetFunctionNode : IUsbFunctionNode
{
    string MacAddress { get; }
    ushort MaxSegmentSize { get; }
}

internal static class UsbClassHelpers
{
    public static uint ResolveCacheLineBytes(IUsbDeviceNode? parent) =>
        parent is not null
            ? parent.CacheLineBytes
            : FamilyDmaValidation.ResolveDcacheLineBytes(null);

    public static uint ResolveMaxMps(IUsbDeviceNode? parent, CompiledUsbFunctionAllocation? alloc)
    {
        if (alloc is not null)
            return Math.Max((uint)alloc.HsMps, (uint)alloc.FsMps);

        return parent is not null && parent.Phy == UsbPhyKind.ExternalUlpiHs
            ? UsbDescriptorLimits.HsMaxPacketSize
            : UsbDescriptorLimits.FsMaxPacketSize;
    }
}
