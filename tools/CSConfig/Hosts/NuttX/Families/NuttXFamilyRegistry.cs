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
    private static readonly (string Key, string CFamilyEnumMacro, IFamilyPackage? Package, bool SessionParked, string? ResetFn, string? PostBootFn)[] Entries =
    [
        (NoneFamily.Ref.Name, "OS_FAMILY_NONE", null, false, null, null),
        (UartFamily.Ref.Name, UartFamily.Package.CFamilyEnumMacro, UartFamily.Package, true, "os_uart_family_reset", null),
        (SpiFamily.Ref.Name, SpiFamily.Package.CFamilyEnumMacro, SpiFamily.Package, true, "os_spi_family_reset", null),
        (I2cFamily.Ref.Name, I2cFamily.Package.CFamilyEnumMacro, I2cFamily.Package, true, "os_i2c_family_reset", null),
        (MtdFamily.Ref.Name, MtdFamily.Package.CFamilyEnumMacro, MtdFamily.Package, false, "os_mtd_family_reset", null),
        (BlockFamily.Ref.Name, BlockFamily.Package.CFamilyEnumMacro, BlockFamily.Package, true, "os_block_family_reset", "os_block_automount_boot"),
        (UsbDevFamily.Ref.Name, UsbDevFamily.Package.CFamilyEnumMacro, UsbDevFamily.Package, true, "os_usb_dev_family_reset", null),
        (UsbSerialFamily.Ref.Name, UsbSerialFamily.Package.CFamilyEnumMacro, UsbSerialFamily.Package, false, "os_usb_serial_family_reset", null),
        (UsbBulkFamily.Ref.Name, UsbBulkFamily.Package.CFamilyEnumMacro, UsbBulkFamily.Package, false, "os_usb_bulk_family_reset", null),
        (UsbMscFamily.Ref.Name, UsbMscFamily.Package.CFamilyEnumMacro, UsbMscFamily.Package, false, "os_usb_msc_family_reset", null),
        (UsbNetFamily.Ref.Name, UsbNetFamily.Package.CFamilyEnumMacro, UsbNetFamily.Package, false, "os_usb_net_family_reset", null),
        (GpioFamily.Ref.Name, GpioFamily.Package.CFamilyEnumMacro, GpioFamily.Package, false, "os_gpio_family_reset", null),
        (PwmFamily.Ref.Name, PwmFamily.Package.CFamilyEnumMacro, PwmFamily.Package, false, "os_pwm_family_reset", null),
        (AdcFamily.Ref.Name, AdcFamily.Package.CFamilyEnumMacro, AdcFamily.Package, false, "os_adc_family_reset", null),
        (AdcStreamFamily.Ref.Name, AdcStreamFamily.Package.CFamilyEnumMacro, AdcStreamFamily.Package, false, "os_adc_stream_family_reset", null),
        (CanFamily.Ref.Name, CanFamily.Package.CFamilyEnumMacro, CanFamily.Package, true, "os_can_family_reset", null),
        (EthFamily.Ref.Name, EthFamily.Package.CFamilyEnumMacro, EthFamily.Package, false, "os_eth_family_reset", null),
        (DisplayFamily.Ref.Name, DisplayFamily.Package.CFamilyEnumMacro, DisplayFamily.Package, true, "os_display_family_reset", null)
    ];

    private static readonly Dictionary<string, (int Order, string Key, string CFamilyEnumMacro, IFamilyPackage? Package, bool SessionParked, string? ResetFn, string? PostBootFn)> EntryByKey =
        Entries
            .Select((e, idx) => (Order: idx, e.Key, e.CFamilyEnumMacro, e.Package, e.SessionParked, e.ResetFn, e.PostBootFn))
            .ToDictionary(e => e.Key, StringComparer.OrdinalIgnoreCase);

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
        EthFamily.Package,
        DisplayFamily.Package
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

    public static int GetInitOrder(string? familyName)
    {
        if (!string.IsNullOrWhiteSpace(familyName) && EntryByKey.TryGetValue(familyName, out var entry))
            return entry.Order;

        return int.MaxValue;
    }

    public static bool IsSessionParked(string? familyName) =>
        !string.IsNullOrWhiteSpace(familyName) &&
        EntryByKey.TryGetValue(familyName, out var entry) &&
        entry.SessionParked;

    public static string MapResetFunction(string? familyName) =>
        !string.IsNullOrWhiteSpace(familyName) &&
        EntryByKey.TryGetValue(familyName, out var entry) &&
        !string.IsNullOrWhiteSpace(entry.ResetFn)
            ? entry.ResetFn
            : "NULL";

    public static string MapPostBootFunction(string? familyName) =>
        !string.IsNullOrWhiteSpace(familyName) &&
        EntryByKey.TryGetValue(familyName, out var entry) &&
        !string.IsNullOrWhiteSpace(entry.PostBootFn)
            ? entry.PostBootFn
            : "NULL";

    public static string DescribeDevice(IDeviceNode node)
    {
        ArgumentNullException.ThrowIfNull(node);
        if (TryGetPackage(node.Family, out var pkg) && pkg.DescribeDevice(node) is { Length: > 0 } summary)
            return summary;

        return node.Driver.Compatible;
    }
}
