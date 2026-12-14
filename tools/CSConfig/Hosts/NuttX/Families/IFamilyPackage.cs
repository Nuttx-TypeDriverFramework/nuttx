using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public sealed record FamilyStoragePool(
    string Symbol,
    CType ElementType,
    uint Count,
    uint Align = 0,
    string? MemoryDomain = null,
    bool IsDevicePool = false,
    string? FamilyName = null,
    string? CFamilyEnumMacro = null);

public sealed record FamilyDmaCaps(
    TransportMode TxMode = TransportMode.Irq,
    byte TxMasterId = 0,
    ushort TxAlignBytes = 1,
    uint TxMaxStepBytes = 0,
    TransportMode RxMode = TransportMode.Irq,
    byte RxMasterId = 0,
    ushort RxAlignBytes = 1,
    uint RxMaxStepBytes = 0,
    bool AllowBounce = true)
{
    public static readonly CType CStructType = new("os_family_dma_caps", "<nuttx/typed/dma.h>");

    public static readonly CStruct SchemaPrototype = new(
        CStructType,
        [
            new CField("tx_mode", MapTransportMode(TransportMode.Irq)),
            new CField("tx_master_id", new CInt(0, CIntKind.U8)),
            new CField("tx_align_bytes", new CInt(1, CIntKind.U16)),
            new CField("tx_max_step_bytes", new CInt(0, CIntKind.U32)),
            new CField("rx_mode", MapTransportMode(TransportMode.Irq)),
            new CField("rx_master_id", new CInt(0, CIntKind.U8)),
            new CField("rx_align_bytes", new CInt(1, CIntKind.U16)),
            new CField("rx_max_step_bytes", new CInt(0, CIntKind.U32)),
            new CField("allow_bounce", new CBool(true))
        ]);

    public CStruct ToCStruct() => new(
        CStructType,
        [
            new CField("tx_mode", MapTransportMode(TxMode)),
            new CField("tx_master_id", new CInt(TxMasterId, CIntKind.U8)),
            new CField("tx_align_bytes", new CInt(TxAlignBytes > 0 ? TxAlignBytes : 1u, CIntKind.U16)),
            new CField("tx_max_step_bytes", new CInt(TxMaxStepBytes, CIntKind.U32)),
            new CField("rx_mode", MapTransportMode(RxMode)),
            new CField("rx_master_id", new CInt(RxMasterId, CIntKind.U8)),
            new CField("rx_align_bytes", new CInt(RxAlignBytes > 0 ? RxAlignBytes : 1u, CIntKind.U16)),
            new CField("rx_max_step_bytes", new CInt(RxMaxStepBytes, CIntKind.U32)),
            new CField("allow_bounce", new CBool(AllowBounce))
        ]);

    public static CIdent MapTransportMode(TransportMode mode) => mode switch
    {
        TransportMode.Poll => new CIdent("OS_TRANSPORT_POLL", "<nuttx/typed/dma.h>", 0UL, CIntKind.U8),
        TransportMode.Dma => new CIdent("OS_TRANSPORT_DMA", "<nuttx/typed/dma.h>", 2UL, CIntKind.U8),
        _ => new CIdent("OS_TRANSPORT_IRQ", "<nuttx/typed/dma.h>", 1UL, CIntKind.U8)
    };
}

public sealed class PlatformCompileContext
{
    private readonly Dictionary<IDeviceNode, IDeviceNode> replacements = new(ReferenceEqualityComparer.Instance);
    private readonly HashSet<IChosenPolicy> handledPolicies = new(ReferenceEqualityComparer.Instance);

    public PlatformCompileContext(
        Chosen chosen,
        Aliases aliases,
        string boardName,
        bool isDerived,
        string boardSourceFile,
        string? sourceRootDirectory)
    {
        Chosen = chosen ?? throw new ArgumentNullException(nameof(chosen));
        Aliases = aliases ?? throw new ArgumentNullException(nameof(aliases));
        BoardName = boardName ?? throw new ArgumentNullException(nameof(boardName));
        IsDerived = isDerived;
        BoardSourceFile = boardSourceFile ?? throw new ArgumentNullException(nameof(boardSourceFile));
        SourceRootDirectory = sourceRootDirectory;
    }

    public Chosen Chosen { get; }
    public Aliases Aliases { get; }
    public string BoardName { get; }
    public bool IsDerived { get; }
    public string BoardSourceFile { get; }
    public string? SourceRootDirectory { get; }

    public void RecordReplacement(IDeviceNode original, IDeviceNode replacement)
    {
        ArgumentNullException.ThrowIfNull(original);
        ArgumentNullException.ThrowIfNull(replacement);
        if (!ReferenceEquals(original, replacement))
            replacements[original] = replacement;
    }

    public void MarkPolicyHandled(IChosenPolicy policy)
    {
        ArgumentNullException.ThrowIfNull(policy);
        handledPolicies.Add(policy);
    }

    internal bool HasPendingReplacements => replacements.Count > 0;

    internal IReadOnlyDictionary<IDeviceNode, IDeviceNode> ConsumeReplacements()
    {
        var snapshot = new Dictionary<IDeviceNode, IDeviceNode>(replacements, ReferenceEqualityComparer.Instance);
        replacements.Clear();
        return snapshot;
    }

    internal bool IsPolicyHandled(IChosenPolicy policy) => handledPolicies.Contains(policy);
}

public interface IFamilyPackage
{
    FamilyRef Family { get; }

    string CFamilyEnumMacro { get; }

    bool IsSessionParked => false;

    bool SupportsConsole => false;

    string? ConsoleOpsSymbol => null;

    string? ConsoleOpsHeader => null;

    string? ResetFunction => null;

    string? PostBootFunction => null;

    string? PosixBridgePathFunction => null;

    string? PosixBridgePathHeader => null;

    /// <summary>
    /// Ascending emission rank in <c>g_os_families[]</c>; <c>boot.c</c> resets families
    /// in reverse order, so lower ranks (e.g. GPIO, PWM) are torn down last.
    /// </summary>
    int TeardownOrder => 50;

    string? DescribeDevice(IDeviceNode node);

    IReadOnlyDictionary<string, uint> AggregateUsage(IEnumerable<IDeviceNode> devices);

    IReadOnlyDictionary<string, uint> MergeCapacity(
        IEnumerable<IDeviceNode> mainDevices,
        IEnumerable<DriverSupport> alsoSupport,
        IEnumerable<FamilyCapacity> explicitCapacities,
        ValidationContext ctx,
        SourceRef? defaultCapacitySource = null);

    IReadOnlyDictionary<string, uint> MergeCapacity(
        IEnumerable<IDeviceNode> mainDevices,
        IEnumerable<DriverSupport> alsoSupport,
        IEnumerable<FamilyCapacity> explicitCapacities,
        ValidationContext ctx,
        SourceRef? defaultCapacitySource,
        uint cacheLineBytes) =>
        MergeCapacity(mainDevices, alsoSupport, explicitCapacities, ctx, defaultCapacitySource);

    bool CheckSubset(
        IEnumerable<IDeviceNode> boardDevices,
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        ValidationContext ctx,
        SourceRef boardSource);

    bool CheckSubset(
        IEnumerable<IDeviceNode> boardDevices,
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        ValidationContext ctx,
        SourceRef boardSource,
        uint cacheLineBytes) =>
        CheckSubset(boardDevices, firmwareCapacity, ctx, boardSource);

    IReadOnlyList<FamilyStoragePool> BuildStoragePools(
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        IEnumerable<IDeviceNode> devices);

    IReadOnlyList<FamilyStoragePool> BuildStoragePools(
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        IEnumerable<IDeviceNode> devices,
        uint cacheLineBytes) =>
        BuildStoragePools(firmwareCapacity, devices);

    IReadOnlyList<IDeviceNode> CompilePlatformDevices(
        IReadOnlyList<IDeviceNode> devices,
        PlatformCompileContext compileCtx,
        ValidationContext ctx) =>
        devices;

    void ValidateBoard(IPlatform platform, ValidationContext ctx) { }
}
