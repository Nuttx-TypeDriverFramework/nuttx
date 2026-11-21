using System.Text.Json;
using System.Text.RegularExpressions;

namespace Nuttx.PlatformConfig.Schema;

public sealed record PackageBindingDefinition(
    uint BindingId, uint FamilyId, uint BindingRole, uint OptionKind,
    ushort SchemaMajor, ushort SchemaMinor, SourceKey InputRoot,
    uint ParentFamilyId, uint ParentBindingRole, string? ParentConnectionRole,
    SourceKey? ConnectionRecord, string AdapterHeader, string AdapterSymbol,
    string AdapterSignature, string? ExecutionRoute, string? KconfigSymbol,
    IReadOnlyList<SourceKey> CapacityRoots);
public sealed record PackageDependencyDefinition(string Target,
    string Package, string Version);

public sealed record PackageModuleDefinition(
    string Target, string Kind, string Version, uint SdkAbi, uint SchemaAbi,
    string SourceDir, string NativeTarget,
    IReadOnlyList<PackageDependencyDefinition> Depends,
    string? HostProject, string SchemaDir, string? Kconfig,
    IReadOnlyList<PackageBindingDefinition> Bindings,
    SocPackageDefinition? Soc, BoardPackageDefinition? Board);
public sealed record SocPackageDefinition(string SelectionKconfig, string AliasKconfig,
    string SelectionSymbol, string SiliconSelectionSymbol,
    string SourceRoot, string IncludeRoot,
    string ArchId, string ChipId);
public sealed record BoardPackageDefinition(string ConfigRoot, string LinkerDir,
    string ToolchainFile, string LinkerScript,
    string BootOpsRegisterHeader, string BootOpsRegisterSymbol,
    string? HeapAdmitHeader, string? HeapAdmitPrecheckSymbol,
    string? HeapAdmitApplySymbol, string? HeapAdmitPostcheckSymbol,
    string? InternalUsageHeader, string? InternalOccupiedSymbol);

public static class PackageModuleReader
{
    public static PackageModuleDefinition Read(string path)
    {
        using var document = JsonDocument.Parse(File.ReadAllText(path));
        var root = document.RootElement;
        if (root.GetProperty("formatVersion").GetUInt32() != 1)
            throw Bad("unsupported module.json format");
        var kind = Text(root, "kind");
        if (kind is not ("SOC" or "BOARD" or "DRIVER" or "FS" or "NET" or "SERVICE"))
            throw Bad("invalid package kind");
        var target = Text(root, "target");
        var nativeTarget = Text(root, "nativeTarget");
        var version = Text(root, "version");
        var sourceDir = Text(root, "sourceDir");
        var schemaDir = Text(root, "schemaDir");
        if (target == nativeTarget || !ValidTarget(target) || !ValidTarget(nativeTarget) ||
            !Regex.IsMatch(version, @"^[0-9]+\.[0-9]+\.[0-9]+(?:[-+][A-Za-z0-9.-]+)?$") ||
            !(sourceDir == "." || RelativePath(sourceDir)) || !RelativePath(schemaDir))
            throw Bad("invalid package identity/path");
        var sdkAbi = root.GetProperty("sdkAbi").GetUInt32();
        var schemaAbi = root.GetProperty("schemaAbi").GetUInt32();
        if (sdkAbi == 0 || schemaAbi == 0) throw Bad("invalid package ABI");
        var depends = root.GetProperty("depends").EnumerateArray().Select(item =>
            new PackageDependencyDefinition(Text(item, "target"),
                Text(item, "package"), Text(item, "version"))).ToArray();
        if (depends.Any(item => !ValidTarget(item.Target) || item.Target == target ||
                !ValidIdentifier(item.Package) ||
                !Regex.IsMatch(item.Version,
                    @"^[0-9]+\.[0-9]+\.[0-9]+(?:[-+][A-Za-z0-9.-]+)?$")) ||
            depends.Select(item => item.Target).Distinct(StringComparer.Ordinal).Count() != depends.Length)
            throw Bad("invalid package dependencies");
        var hostProject = OptionalText(root, "hostProject");
        var kconfig = OptionalText(root, "kconfig");
        if (hostProject is not null && !RelativePath(hostProject) ||
            kconfig is not null && !RelativePath(kconfig))
            throw Bad("invalid package path");
        SocPackageDefinition? soc = null;
        BoardPackageDefinition? board = null;
        var hasSocFields = new[] { "socSelectionKconfig", "socAliasKconfig",
            "socSelectionSymbol", "siliconSelectionSymbol", "socSourceRoot",
            "socIncludeRoot", "archId", "chipId" }
            .Any(key => root.TryGetProperty(key, out _));
        var hasBoardFields = new[] { "boardConfigRoot", "linkerDir", "toolchainFile",
            "linkerScript", "bootOpsRegisterHeader", "bootOpsRegisterSymbol",
            "heapAdmitHeader", "heapAdmitPrecheckSymbol",
            "heapAdmitApplySymbol", "heapAdmitPostcheckSymbol",
            "internalUsageHeader", "internalOccupiedSymbol" }
            .Any(key => root.TryGetProperty(key, out _));
        if (kind == "SOC")
        {
            if (kconfig is null || hasBoardFields) throw Bad("invalid SOC module fields");
            soc = new(Text(root, "socSelectionKconfig"), Text(root, "socAliasKconfig"),
                Text(root, "socSelectionSymbol"),
                Text(root, "siliconSelectionSymbol"), Text(root, "socSourceRoot"),
                Text(root, "socIncludeRoot"), Text(root, "archId"), Text(root, "chipId"));
            if (!RelativePath(soc.SelectionKconfig) || !RelativePath(soc.AliasKconfig) ||
                !ValidIdentifier(soc.SelectionSymbol) ||
                !ValidIdentifier(soc.SiliconSelectionSymbol) ||
                soc.SelectionSymbol == soc.SiliconSelectionSymbol ||
                !RelativePath(soc.SourceRoot) ||
                !RelativePath(soc.IncludeRoot) || !ValidIdentifier(soc.ArchId) ||
                !ValidIdentifier(soc.ChipId))
                throw Bad("invalid SOC module path or selector");
        }
        else if (kind == "BOARD")
        {
            if (kconfig is null || hasSocFields || depends.Length != 1)
                throw Bad("invalid BOARD module fields");
            board = new(Text(root, "boardConfigRoot"), Text(root, "linkerDir"),
                Text(root, "toolchainFile"), Text(root, "linkerScript"),
                Text(root, "bootOpsRegisterHeader"),
                Text(root, "bootOpsRegisterSymbol"),
                OptionalText(root, "heapAdmitHeader"),
                OptionalText(root, "heapAdmitPrecheckSymbol"),
                OptionalText(root, "heapAdmitApplySymbol"),
                OptionalText(root, "heapAdmitPostcheckSymbol"),
                OptionalText(root, "internalUsageHeader"),
                OptionalText(root, "internalOccupiedSymbol"));
            if (!RelativePath(board.ConfigRoot) || !RelativePath(board.LinkerDir) ||
                !RelativePath(board.ToolchainFile) ||
                !RelativePath(board.LinkerScript) ||
                !RelativePath(board.BootOpsRegisterHeader) ||
                !ValidIdentifier(board.BootOpsRegisterSymbol) ||
                (board.HeapAdmitHeader is not null ||
                 board.HeapAdmitPrecheckSymbol is not null ||
                 board.HeapAdmitApplySymbol is not null ||
                 board.HeapAdmitPostcheckSymbol is not null) &&
                (board.HeapAdmitHeader is null ||
                 board.HeapAdmitPrecheckSymbol is null ||
                 board.HeapAdmitApplySymbol is null ||
                 board.HeapAdmitPostcheckSymbol is null ||
                 !RelativePath(board.HeapAdmitHeader) ||
                 !ValidIdentifier(board.HeapAdmitPrecheckSymbol) ||
                 !ValidIdentifier(board.HeapAdmitApplySymbol) ||
                 !ValidIdentifier(board.HeapAdmitPostcheckSymbol)) ||
                (board.InternalUsageHeader is null) !=
                    (board.InternalOccupiedSymbol is null) ||
                board.InternalUsageHeader is not null &&
                    !RelativePath(board.InternalUsageHeader) ||
                board.InternalOccupiedSymbol is not null &&
                    !ValidIdentifier(board.InternalOccupiedSymbol) ||
                !board.LinkerScript.Replace('\\', '/').StartsWith(
                    board.LinkerDir.Replace('\\', '/') + "/", StringComparison.Ordinal))
                throw Bad("invalid BOARD module path");
        }
        else if (hasSocFields || hasBoardFields)
            throw Bad("unexpected SOC/BOARD module fields");
        var bindings = new List<PackageBindingDefinition>();
        var ids = new HashSet<uint>();
        foreach (var item in root.GetProperty("bindings").EnumerateArray())
        {
            var bindingId = item.GetProperty("bindingId").GetUInt32();
            var inputRoot = ReadKey(item.GetProperty("inputRoot"), bindingId);
            SourceKey? connection = item.TryGetProperty("connectionRecord", out var connectionValue) &&
                connectionValue.ValueKind != JsonValueKind.Null ? ReadKey(connectionValue, bindingId) : null;
            var capacities = item.GetProperty("capacityRoots").EnumerateArray()
                .Select(value => ReadKey(value, bindingId)).ToArray();
            var adapterHeader = Text(item, "adapterHeader");
            var adapterSymbol = Text(item, "adapterSymbol");
            var signature = Text(item, "adapterSignature");
            var executionRoute = OptionalText(item, "executionRoute");
            var bindingMajor = checked((ushort)item.GetProperty("schemaMajor").GetUInt32());
            var bindingMinor = checked((ushort)item.GetProperty("schemaMinor").GetUInt32());
            var parentConnectionRole = OptionalText(item, "parentConnectionRole");
            var kconfigSymbol = OptionalText(item, "kconfigSymbol");
            if (bindingId == 0 || !ids.Add(bindingId) ||
                inputRoot.NamespaceBindingId != 0 &&
                inputRoot.NamespaceBindingId != bindingId ||
                bindingMajor != schemaAbi ||
                !RelativePath(adapterHeader) || !ValidIdentifier(adapterSymbol) ||
                signature is not ("BSP_FIXED_V1" or "EXTERNAL_PARENT_OPTIONS_V1") ||
                executionRoute is not null &&
                    (executionRoute != "FORWARDED" ||
                     item.GetProperty("familyId").GetUInt32() != 12 ||
                     item.GetProperty("parentFamilyId").GetUInt32() == 0 ||
                     signature != "EXTERNAL_PARENT_OPTIONS_V1") ||
                kconfigSymbol is not null && !ValidIdentifier(kconfigSymbol) ||
                connection is SourceKey connectionKey &&
                    connectionKey.NamespaceBindingId is not 0 &&
                    connectionKey.NamespaceBindingId != bindingId ||
                capacities.Any(key => key.NamespaceBindingId != 0 &&
                    key.NamespaceBindingId != bindingId) ||
                capacities.Distinct().Count() != capacities.Length)
                throw Bad($"invalid package binding {bindingId}");
            bindings.Add(new(bindingId, item.GetProperty("familyId").GetUInt32(),
                item.GetProperty("bindingRole").GetUInt32(), item.GetProperty("optionKind").GetUInt32(),
                bindingMajor, bindingMinor, inputRoot,
                item.GetProperty("parentFamilyId").GetUInt32(),
                item.GetProperty("parentBindingRole").GetUInt32(), parentConnectionRole,
                connection, adapterHeader, adapterSymbol, signature,
                executionRoute, kconfigSymbol, capacities));
        }
        return new(target, kind, version, sdkAbi, schemaAbi, sourceDir, nativeTarget,
            depends, hostProject, schemaDir, kconfig, bindings, soc, board);
    }

    private static SourceKey ReadKey(JsonElement item, uint defaultNamespace)
    {
        var ns = item.TryGetProperty("namespaceBindingId", out var namespaceValue) ?
            namespaceValue.GetUInt32() : defaultNamespace;
        var key = new SourceKey(ns, item.GetProperty("recordId").GetUInt32());
        if (!key.IsValid) throw Bad("invalid source key");
        return key;
    }
    private static string Text(JsonElement source, string key) =>
        source.GetProperty(key).GetString() is { Length: > 0 } value ? value :
        throw Bad($"missing {key}");
    private static string? OptionalText(JsonElement source, string key) =>
        source.TryGetProperty(key, out var value) && value.ValueKind != JsonValueKind.Null ?
            value.GetString() : null;
    private static bool RelativePath(string value) => value.Length != 0 &&
        !Path.IsPathRooted(value) && value.Replace('\\', '/').Split('/').All(part =>
            part.Length != 0 && part is not ("." or ".."));
    private static bool ValidTarget(string value) =>
        Regex.IsMatch(value, @"^[A-Za-z_][A-Za-z0-9_]*(?:::[A-Za-z_][A-Za-z0-9_]*)*$");
    private static bool ValidIdentifier(string value) =>
        Regex.IsMatch(value, @"^[A-Za-z_][A-Za-z0-9_]*$");
    private static InvalidDataException Bad(string reason) =>
        new($"OSCFG_SCHEMA_VERSION: {reason}");
}
