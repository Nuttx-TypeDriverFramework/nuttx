using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public static class NoneFamily
{
    public static FamilyRef Ref { get; } = new(
        Name: "none",
        ConfigSymbol: "",
        DeviceType: new CType("void", ""),
        FamilyConfigType: new CType("void", ""),
        PublicHeader: "",
        StorageHeader: "");

    public static bool IsNoneFamily(FamilyRef? family) =>
        family is not null && string.Equals(family.Name, Ref.Name, StringComparison.OrdinalIgnoreCase);
}
