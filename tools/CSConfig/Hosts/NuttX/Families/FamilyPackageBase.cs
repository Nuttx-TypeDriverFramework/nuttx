using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

/// <summary>
/// Minimal metadata-only <see cref="IFamilyPackage"/> base shared by typed driver families.
/// </summary>
public abstract class FamilyPackageBase : IFamilyPackage
{
    public abstract FamilyRef Family { get; }

    public abstract string CFamilyEnumMacro { get; }

    public virtual bool IsSessionParked => false;

    public virtual bool SupportsConsole => false;

    public virtual string? ConsoleOpsSymbol => null;

    public virtual string? ConsoleOpsHeader => null;

    public virtual string? ResetFunction => null;

    public virtual string? PostBootFunction => null;

    public virtual string? PosixBridgePathFunction => null;

    public virtual string? PosixBridgePathHeader => null;

    public virtual int TeardownOrder => 50;

    public abstract string? DescribeDevice(IDeviceNode node);

    public virtual IReadOnlyList<IDeviceNode> CompilePlatformDevices(
        IReadOnlyList<IDeviceNode> devices,
        PlatformCompileContext compileCtx,
        ValidationContext ctx) =>
        devices;

    public virtual void ValidateBoard(IPlatform platform, ValidationContext ctx) { }

    protected bool MatchesFamily(FamilyRef? family) =>
        IsFamilyName(family, Family.Name);

    internal static bool IsFamilyName(FamilyRef? family, string familyName) =>
        family is not null && string.Equals(family.Name, familyName, StringComparison.OrdinalIgnoreCase);
}
