using System.Globalization;
using System.Security.Cryptography;
using System.Text;

namespace Nuttx.DeviceTree;

public sealed record PackageVersion(string Id, string Version);
public sealed record SelectedProject(string BoardModule, string BoardConfig, PackageVersion[] Packages);

public sealed record BoardBuildContext(string ConfigName, string AuthorFile,
    string? BoardHeader = null, string? LinkerScript = null, SelectedProject? Project = null);

public interface IBoardDefinition
{
    IPlatformHardware BuildHardware(BoardBuildContext context);
}

public sealed record ClockSelection(uint ExternalHz, uint CpuHz, uint BusHz, uint[]? PeripheralBusDividers = null);

public sealed record PlatformDomain(ulong ProductId, uint Revision, string CpuCompatible,
    ulong ClockProviderId, uint CpuClockResourceId, uint CpuMasterId);

public sealed record PinSelection(string Name, int PhysicalPosition, uint PinId, uint Function,
    string Pull, string Drive, uint Slew);

public sealed record InterruptSelection(string Name, int Number, byte Priority);

public sealed record DmaSelection(string Controller, int Stream, string Request, int RequestNumber,
    InterruptSelection Interrupt, uint ResourceId, uint RouteId, uint ChannelId,
    uint MasterId, bool AllowBounce = false)
{
    public static readonly DmaSelection None = new("", -1, "", -1, new("", -1, 0), 0, 0, 0, 0, false);
    public bool IsAssigned => !string.IsNullOrEmpty(Controller);
}

public sealed record DmaPoolBudget(uint BlockBytes, uint BlockCount);

public sealed record VendorHalSelection(string Field, string Option);

public sealed record ConfigSymbol(string Name, string Type, string Value);

public sealed record ConfigRequirement(string Symbol, bool DefaultValue, bool Required, string[] Sources)
{
    public string? Reason => Sources.Length == 0 ? null : string.Join(", ", Sources);
}

public sealed record EarlySelection(string ConsoleInstance);

public sealed record EarlyConsoleSelection(string Instance, PinSelection TxPin,
    string ClockSource, uint KernelHz, uint BaudRate);

public sealed record DeviceCapacityProfile(
    uint Sessions = 0,
    uint Requests = 0,
    uint Subscriptions = 0,
    uint EventRingDepth = 0,
    uint DmaMappings = 0,
    (string Name, uint Value)[]? SumMacros = null,
    (string Name, uint Value)[]? MaxMacros = null)
{
    public static readonly DeviceCapacityProfile Empty = new();
}

public sealed class NodeValidationContext
{
    private static readonly UTF8Encoding StrictUtf8 = new(false, true);

    public HashSet<string> Instances { get; } = new(StringComparer.OrdinalIgnoreCase);
    public Dictionary<(string Controller, int Stream), string> AllocatedStreams { get; } = new();
    public HashSet<(string Kind, uint Id)> Resources { get; } = new();
    public HashSet<ulong> Devices { get; } = new();
    public HashSet<string> Paths { get; } = new(StringComparer.Ordinal);
    public bool UsesBouncePool { get; set; }

    public void Check(bool ok, string field)
    {
        if (!ok) throw new InvalidDataException($"Invalid platform hardware: {field}.");
    }

    // Match os_typed_registry_path_valid for registered paths (255 UTF-8 bytes).
    public void DevicePath(string path, string field)
    {
        if (!string.IsNullOrEmpty(path) && path[0] == '/' && !path.Contains('\0') &&
            path[1..].Split('/').All(segment => segment is not ("" or "." or "..")))
        {
            try { if (StrictUtf8.GetByteCount(path) <= 255) return; }
            catch (EncoderFallbackException ex) { throw new InvalidDataException($"{field} invalid UTF-16", ex); }
        }
        throw new InvalidDataException($"Invalid platform hardware: {field} invalid device path '{path}'.");
    }

    public static bool IsTransportMode(string value) => value is "dma" or "irq" or "pio";

    public void ClaimDma(IPlatformHardware owner, DmaSelection dma, string transport, string source)
    {
        Check(!dma.AllowBounce || transport == "dma", $"bounce requires DMA at {source}");
        if (transport != "dma")
            return;
        Check(dma.IsAssigned &&
              owner.Peripherals.Contains(dma.Controller, StringComparer.OrdinalIgnoreCase) &&
              dma.Stream >= 0 && dma.RequestNumber >= 0 && dma.Interrupt.Number >= 0 &&
              Resources.Add(("dma", dma.ResourceId)), $"DMA route {source}");
        var stream = (dma.Controller.ToUpperInvariant(), dma.Stream);
        if (!AllocatedStreams.TryAdd(stream, source))
            throw new InvalidDataException($"DMA stream {stream} claimed by {AllocatedStreams[stream]} and {source}");
    }
}

public interface IDeviceNode
{
    private static readonly HashSet<string> EmptyFields = new(StringComparer.Ordinal);

    string Instance { get; }
    string Path { get; }
    string Compatible { get; }
    ulong DeviceId { get; }
    ulong ParentDeviceId => 0UL;
    string Source { get; }
    bool Enabled { get; }
    string Summary { get; }
    DeviceCapacityProfile CapacityProfile => DeviceCapacityProfile.Empty;
    IReadOnlySet<string> ExcludedDtbFields => EmptyFields;

    void Validate(IPlatformHardware owner, NodeValidationContext ctx);
    IReadOnlyList<ConfigRequirement> GetConfigRequirements(IPlatformHardware owner);
    void WriteDtbBinding(IPlatformHardware owner, Action<string, ReadOnlySpan<byte>> writeProperty);
    void AppendFingerprint(StringBuilder builder);
}

public interface IEarlyConsoleNode : IDeviceNode
{
    EarlyConsoleSelection EarlyConsole { get; }
}

public interface IPlatformExporter
{
    void WriteNative(string directory, PlatformHardware hardware, bool externalDtb);
    string BoardHeader(PlatformHardware hardware);
    void WriteNodeDtbBinding(PlatformHardware hardware, IDeviceNode node, Action<string, ReadOnlySpan<byte>> writeProperty);
}

public interface IPlatformHardware
{
    int FormatVersion { get; }
    string Board { get; }
    string Part { get; }
    string NuttxPart { get; }
    string Package { get; }
    string Cpu { get; }
    string Architecture { get; }
    string ArchFamily { get; }
    string ChipId { get; }
    string Isa { get; }
    string CpuFlags { get; }
    string CmsisPartDefine { get; }
    string? LinkerScript { get; }
    string? BoardHeaderFile { get; }
    uint FlashBytes { get; }
    string[] Peripherals { get; }
    string[] Errata { get; }
    PlatformDomain Domain { get; }
    ClockSelection Clocks { get; }
    IReadOnlyList<IDeviceNode> Nodes { get; }
    IReadOnlyList<IDeviceNode> EnabledNodes { get; }
    EarlySelection Early { get; }
    EarlyConsoleSelection? EarlyConsole { get; }
    SelectedProject? Project { get; }
    VendorHalSelection[]? VendorHal { get; }
    DmaPoolBudget? BouncePool { get; }
    IReadOnlyList<ConfigSymbol> ConfigSymbols { get; }
    IReadOnlyList<ConfigRequirement> ConfigRequirements { get; }

    TNode[] EnabledNodesOfType<TNode>() where TNode : IDeviceNode;
    void Validate();
    string Fingerprint();
    void EmitGeneratedFiles(string generatedDir, bool externalDtb = false);
    string EmitBoardHeader();
    void WriteNodeDtbBinding(IDeviceNode node, Action<string, ReadOnlySpan<byte>> writeProperty);
    void WriteHardwareCmake(string path);
}

public sealed record PlatformHardware(int FormatVersion, string Board, string Part, string NuttxPart,
    string Package, string Cpu, string Architecture, string Isa, uint FlashBytes, string[] Peripherals,
    string[] Errata, PlatformDomain Domain, ClockSelection Clocks, IDeviceNode[] Nodes,
    EarlySelection Early, SelectedProject? Project = null,
    VendorHalSelection[]? VendorHal = null, DmaPoolBudget? BouncePool = null) : IPlatformHardware
{
    public string ArchFamily { get; init; } = "";
    public string ChipId { get; init; } = "";
    public string CpuFlags { get; init; } = "";
    public string CmsisPartDefine { get; init; } = "";
    public string? LinkerScript { get; init; }
    public string? BoardHeaderFile { get; init; }
    public ConfigSymbol[] ConfigSymbols { get; init; } = [];
    public ConfigRequirement[] ConfigRequirements { get; init; } = [];
    public IPlatformExporter? Exporter { get; init; }

    IReadOnlyList<IDeviceNode> IPlatformHardware.Nodes => Nodes;
    public IReadOnlyList<IDeviceNode> EnabledNodes => Nodes.Where(n => n.Enabled).ToArray();
    IReadOnlyList<ConfigSymbol> IPlatformHardware.ConfigSymbols => ConfigSymbols;
    IReadOnlyList<ConfigRequirement> IPlatformHardware.ConfigRequirements => ConfigRequirements;

    public TNode[] EnabledNodesOfType<TNode>() where TNode : IDeviceNode =>
        Nodes.OfType<TNode>().Where(n => n.Enabled).ToArray();

    public EarlyConsoleSelection? EarlyConsole =>
        string.IsNullOrEmpty(Early.ConsoleInstance)
            ? null
            : EnabledNodesOfType<IEarlyConsoleNode>().Single(n => n.Instance == Early.ConsoleInstance).EarlyConsole;

    public void EmitGeneratedFiles(string generatedDir, bool externalDtb = false)
    {
        Validate();
        var exporter = Exporter ?? throw new InvalidOperationException($"Board {Board} has no platform exporter.");
        Directory.CreateDirectory(generatedDir);
        exporter.WriteNative(generatedDir, this, externalDtb);
        if (!externalDtb)
        {
            CSConfig.Runtime.ProductProfileEmitter.Write(generatedDir, this);
            if (!string.IsNullOrWhiteSpace(BoardHeaderFile))
            {
                string target = Path.Combine(generatedDir, BoardHeaderFile);
                File.WriteAllText(target, exporter.BoardHeader(this), new UTF8Encoding(false));
            }
        }
    }

    public string EmitBoardHeader()
    {
        var exporter = Exporter ?? throw new InvalidOperationException($"Board {Board} has no platform exporter.");
        return exporter.BoardHeader(this);
    }

    public void WriteNodeDtbBinding(IDeviceNode node, Action<string, ReadOnlySpan<byte>> writeProperty)
    {
        var exporter = Exporter ?? throw new InvalidOperationException($"Board {Board} has no platform exporter.");
        exporter.WriteNodeDtbBinding(this, node, writeProperty);
    }

    public string Fingerprint()
    {
        Validate();
        var sb = new StringBuilder();
        sb.Append(FormatVersion).Append('|').Append(Board).Append('|').Append(Part).Append('|')
            .Append(NuttxPart).Append('|').Append(Package).Append('|').Append(Cpu).Append('|')
            .Append(Architecture).Append('|').Append(ArchFamily).Append('|').Append(ChipId).Append('|')
            .Append(Isa).Append('|').Append(CpuFlags).Append('|').Append(CmsisPartDefine).Append('|')
            .Append(LinkerScript).Append('|').Append(BoardHeaderFile).Append('|').Append(FlashBytes).Append('\n');
        foreach (var p in Peripherals) sb.Append("periph:").Append(p).Append('\n');
        foreach (var e in Errata) sb.Append("errata:").Append(e).Append('\n');
        sb.Append("domain:").Append(Domain).Append('\n');
        sb.Append("clocks:").Append(Clocks.ExternalHz).Append('|').Append(Clocks.CpuHz).Append('|').Append(Clocks.BusHz);
        if (Clocks.PeripheralBusDividers != null)
            foreach (var d in Clocks.PeripheralBusDividers) sb.Append('|').Append(d);
        sb.Append('\n');
        foreach (var node in Nodes) node.AppendFingerprint(sb);
        sb.Append("early:").Append(Early.ConsoleInstance).Append('\n');
        if (VendorHal != null)
            foreach (var v in VendorHal) sb.Append("vhal:").Append(v.Field).Append('=').Append(v.Option).Append('\n');
        if (BouncePool != null) sb.Append("pool:").Append(BouncePool).Append('\n');
        foreach (var s in ConfigSymbols) sb.Append("sym:").Append(s.Name).Append(':').Append(s.Type).Append('=').Append(s.Value).Append('\n');
        foreach (var r in ConfigRequirements)
            sb.Append("req:").Append(r.Symbol).Append(':').Append(r.DefaultValue).Append(':').Append(r.Required).Append(':').Append(r.Reason).Append('\n');
        return Convert.ToHexStringLower(SHA256.HashData(Encoding.UTF8.GetBytes(sb.ToString())));
    }

    public void WriteHardwareCmake(string path)
    {
        string fingerprint = Fingerprint();
        var sb = new StringBuilder("# Generated by CSConfig from in-memory IPlatformHardware; do not edit.\n");
        static void Set(StringBuilder outSb, string name, string? val)
        {
            val ??= "";
            string eq = "=";
            while (val.Contains("]" + eq + "]", StringComparison.Ordinal)) eq += "=";
            outSb.Append("set(").Append(name).Append(" [").Append(eq).Append('[').Append(val).Append(']').Append(eq).Append("])\n");
        }
        Set(sb, "NUTTX_HARDWARE_BOARD", Board);
        Set(sb, "NUTTX_HARDWARE_PART", Part);
        Set(sb, "NUTTX_HARDWARE_NUTTX_PART", NuttxPart);
        Set(sb, "NUTTX_HARDWARE_PACKAGE", Package);
        Set(sb, "NUTTX_HARDWARE_CPU", Cpu);
        Set(sb, "NUTTX_HARDWARE_ARCH", Architecture);
        Set(sb, "NUTTX_HARDWARE_ARCH_FAMILY", ArchFamily);
        Set(sb, "NUTTX_HARDWARE_CHIP_ID", ChipId);
        Set(sb, "NUTTX_HARDWARE_ISA", Isa);
        Set(sb, "NUTTX_HARDWARE_CPU_FLAGS", CpuFlags);
        Set(sb, "NUTTX_HARDWARE_CMSIS_PART_DEFINE", CmsisPartDefine);
        Set(sb, "NUTTX_HARDWARE_LINKER_SCRIPT", LinkerScript);
        Set(sb, "NUTTX_HARDWARE_BOARD_HEADER", BoardHeaderFile);
        Set(sb, "NUTTX_HARDWARE_FLASH_BYTES", FlashBytes.ToString(CultureInfo.InvariantCulture));
        Set(sb, "NUTTX_HARDWARE_FINGERPRINT", fingerprint);
        string fullPath = Path.GetFullPath(path);
        byte[] bytes = new UTF8Encoding(false).GetBytes(sb.ToString());
        if (File.Exists(fullPath) && File.ReadAllBytes(fullPath).AsSpan().SequenceEqual(bytes))
            return;
        Directory.CreateDirectory(Path.GetDirectoryName(fullPath)!);
        string temp = fullPath + "." + Guid.NewGuid().ToString("N") + ".tmp";
        try
        {
            File.WriteAllBytes(temp, bytes);
            File.Move(temp, fullPath, overwrite: true);
        }
        finally
        {
            if (File.Exists(temp)) File.Delete(temp);
        }
    }

    public void Validate()
    {
        var ctx = new NodeValidationContext();
        if (VendorHal is not null)
        {
            ctx.Check(VendorHal.All(x => x is not null && !string.IsNullOrWhiteSpace(x.Field) &&
                      !string.IsNullOrWhiteSpace(x.Option)) &&
                      VendorHal.Select(x => x.Field).Distinct(StringComparer.Ordinal).Count() == VendorHal.Length,
                      "vendor HAL fields");
        }
        ctx.Check(ConfigSymbols.All(s => s is not null && !string.IsNullOrWhiteSpace(s.Name) &&
                  !s.Name.StartsWith("CONFIG_", StringComparison.Ordinal) &&
                  s.Type is "bool" or "tristate" or "int" or "hex" or "string" && s.Value is not null) &&
                  ConfigSymbols.Select(s => s.Name).Distinct(StringComparer.Ordinal).Count() == ConfigSymbols.Length,
                  "hardware config symbols");
        ctx.Check(ConfigRequirements.All(r => r is not null && !string.IsNullOrWhiteSpace(r.Symbol) &&
                  !r.Symbol.StartsWith("CONFIG_", StringComparison.Ordinal) &&
                  (!r.Required || (r.DefaultValue && !string.IsNullOrWhiteSpace(r.Reason)))) &&
                  ConfigRequirements.Select(r => r.Symbol).Distinct(StringComparer.Ordinal).Count() == ConfigRequirements.Length,
                  "hardware config requirements");
        ctx.Check(FormatVersion == 1, $"formatVersion {FormatVersion}");
        ctx.Check(new[] { Board, Part, NuttxPart, Package, Cpu, Architecture, Isa }
            .All(v => !string.IsNullOrWhiteSpace(v)) && FlashBytes > 0, "chip identity");
        if (Project != null)
        {
            ctx.Check(Project.BoardConfig.StartsWith(Board + ":", StringComparison.Ordinal) &&
                      Project.BoardConfig.Length > Board.Length + 1, "selected board configuration");
            ctx.Check(Project.Packages.All(p => p != null && !string.IsNullOrWhiteSpace(p.Id) &&
                          !string.IsNullOrWhiteSpace(p.Version)) &&
                      Project.Packages.Select(p => p.Id).Distinct().Count() == Project.Packages.Length &&
                      Project.Packages.Any(p => p.Id == Project.BoardModule), "selected packages");
        }
        ctx.Check(Peripherals.All(v => !string.IsNullOrWhiteSpace(v)) &&
                  Peripherals.Distinct(StringComparer.OrdinalIgnoreCase).Count() == Peripherals.Length,
                  "peripherals");
        ctx.Check(Clocks.CpuHz > 0 && Clocks.BusHz > 0 &&
                  (Clocks.PeripheralBusDividers?.All(d => d > 0) ?? true), "clocks");
        ctx.Check(Errata.All(e => !string.IsNullOrWhiteSpace(e)) && Domain.ProductId > 0 &&
                  Domain.ClockProviderId > 0 && Domain.CpuClockResourceId > 0 &&
                  Domain.CpuMasterId > 0, "platform domain");
        ctx.Resources.Add(("clock", Domain.CpuClockResourceId));
        ctx.Devices.Add(Domain.ClockProviderId);
        ctx.Check(Nodes is not null, "nodes");
        foreach (var node in Nodes!)
        {
            if (node == null) throw new InvalidDataException("Null device node in platform hardware.");
            node.Validate(this, ctx);
        }
        ctx.Check(string.IsNullOrEmpty(Early.ConsoleInstance) ||
                  EnabledNodesOfType<IEarlyConsoleNode>().Count(n => n.Instance == Early.ConsoleInstance) == 1, "early console");
        ctx.Check(ctx.UsesBouncePool == (BouncePool is not null) && (!ctx.UsesBouncePool ||
                  (BouncePool!.BlockBytes > 0 && BouncePool.BlockCount > 0 &&
                   (ulong)BouncePool.BlockBytes * BouncePool.BlockCount <= uint.MaxValue)), "DMA bounce pool budget");
    }
}
