using CSConfig.Hardware;
using CSConfig.NuttX.Families.Usb;

namespace CSConfig.NuttX.Families;

public interface IDmaTransportNode
{
    bool UsesDmaTransport { get; }
}

public interface IExtraConfigNode
{
    IReadOnlyList<string> ExtraConfigSymbols { get; }
}

public static class NuttXFamilyRegistry
{
    private static readonly (string Key, string CFamilyEnumMacro, IFamilyPackage? Package)[] Entries =
    [
        (NoneFamily.Ref.Name, "OS_FAMILY_NONE", null),
        (UartFamily.Ref.Name, UartFamily.Package.CFamilyEnumMacro, UartFamily.Package),
        (SpiFamily.Ref.Name, SpiFamily.Package.CFamilyEnumMacro, SpiFamily.Package),
        (I2cFamily.Ref.Name, I2cFamily.Package.CFamilyEnumMacro, I2cFamily.Package),
        (MtdFamily.Ref.Name, MtdFamily.Package.CFamilyEnumMacro, MtdFamily.Package),
        (BlockFamily.Ref.Name, BlockFamily.Package.CFamilyEnumMacro, BlockFamily.Package),
        (UsbDevFamily.Ref.Name, UsbDevFamily.Package.CFamilyEnumMacro, UsbDevFamily.Package),
        (UsbSerialFamily.Ref.Name, UsbSerialFamily.Package.CFamilyEnumMacro, UsbSerialFamily.Package),
        (UsbBulkFamily.Ref.Name, UsbBulkFamily.Package.CFamilyEnumMacro, UsbBulkFamily.Package),
        (UsbMscFamily.Ref.Name, UsbMscFamily.Package.CFamilyEnumMacro, UsbMscFamily.Package),
        (UsbNetFamily.Ref.Name, UsbNetFamily.Package.CFamilyEnumMacro, UsbNetFamily.Package),
        (GpioFamily.Ref.Name, GpioFamily.Package.CFamilyEnumMacro, GpioFamily.Package),
        (PwmFamily.Ref.Name, PwmFamily.Package.CFamilyEnumMacro, PwmFamily.Package),
        (AdcFamily.Ref.Name, AdcFamily.Package.CFamilyEnumMacro, AdcFamily.Package),
        (AdcStreamFamily.Ref.Name, AdcStreamFamily.Package.CFamilyEnumMacro, AdcStreamFamily.Package),
        (CanFamily.Ref.Name, CanFamily.Package.CFamilyEnumMacro, CanFamily.Package),
        (EthFamily.Ref.Name, EthFamily.Package.CFamilyEnumMacro, EthFamily.Package)
    ];

    private static readonly Dictionary<string, (string Key, string CFamilyEnumMacro, IFamilyPackage? Package)> EntryByKey =
        Entries.ToDictionary(e => e.Key, StringComparer.OrdinalIgnoreCase);

    public static IReadOnlyList<IFamilyPackage> All { get; } =
    [
        UartFamily.Package,
        SpiFamily.Package,
        I2cFamily.Package,
        MtdFamily.Package,
        BlockFamily.Package,
        UsbDevFamily.Package,
        UsbSerialFamily.Package,
        UsbBulkFamily.Package,
        UsbMscFamily.Package,
        UsbNetFamily.Package,
        GpioFamily.Package,
        PwmFamily.Package,
        AdcFamily.Package,
        AdcStreamFamily.Package,
        CanFamily.Package,
        EthFamily.Package
    ];

    public static bool TryGetPackage(FamilyRef? family, out IFamilyPackage package)
    {
        if (family is not null &&
            !string.IsNullOrWhiteSpace(family.Name) &&
            EntryByKey.TryGetValue(family.Name, out var entry) &&
            entry.Package is { } pkg)
        {
            package = pkg;
            return true;
        }

        package = null!;
        return false;
    }

    public static bool IsSupported(string? familyName) =>
        !string.IsNullOrWhiteSpace(familyName) && EntryByKey.ContainsKey(familyName);

    public static string MapCFamilyEnumMacro(string? familyName)
    {
        if (!string.IsNullOrWhiteSpace(familyName) && EntryByKey.TryGetValue(familyName, out var entry))
            return entry.CFamilyEnumMacro;

        throw new InvalidDataException($"OSCFG_TOPOLOGY: Unsupported family '{familyName}' in TypedFirmwareEmitter.");
    }

    public static string DescribeDevice(IDeviceNode node)
    {
        ArgumentNullException.ThrowIfNull(node);
        if (TryGetPackage(node.Family, out var pkg) && pkg.DescribeDevice(node) is { Length: > 0 } summary)
            return summary;

        return node.Driver.Compatible;
    }
}
