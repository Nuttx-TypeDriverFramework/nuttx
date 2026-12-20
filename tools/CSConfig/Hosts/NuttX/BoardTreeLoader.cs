using System.Collections.Concurrent;
using System.Globalization;
using System.IO.Enumeration;
using System.Reflection;
using System.Runtime.Loader;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using CSConfig.Hardware;
using CSConfig.NuttX.Families;
using CSConfig.Runtime;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;
using Microsoft.CodeAnalysis.CSharp.Syntax;
using Microsoft.CodeAnalysis.Text;

namespace CSConfig.NuttX;

public static class BoardTreeLoader
{
    private sealed record LoadedSocAssembly(
        Assembly Assembly,
        string LoadDllPath,
        string PureIlDllPath,
        string SocHash,
        string SdkFileName);

    private sealed record LoadedDeviceAssembly(
        Assembly Assembly,
        string PureIlDllPath,
        string DevHash,
        string SdkFileName);

    private sealed record LoadedBoardManifestTypes(
        Type MainType,
        string MainSourceFile,
        IReadOnlyList<(Type DerivedType, string SourceFile)> DerivedTypes,
        string BoardPureIlDllPath,
        string BoardSdkFileName);

    internal readonly record struct DirStat(string FullPath, long LastWriteTimeUtcTicks);
    internal readonly record struct FileStat(string FullPath, long Length, long LastWriteTimeUtcTicks);
    private readonly record struct ReadFileSnapshot(string FullPath, byte[] Bytes, long PreReadLength, long PreReadLastWriteTimeUtcTicks);

    internal readonly record struct SocStatSnapshot(
        IReadOnlyList<string> AbsentDirs,
        IReadOnlyList<DirStat> VisitedDirs,
        IReadOnlyList<FileStat> Files);

    private const string SocCacheCategory = "soc";
    private const bool SocEnableReadyToRun = true;

    private static readonly AssemblyLoadContext HostAlc =
        AssemblyLoadContext.GetLoadContext(typeof(BoardTreeLoader).Assembly) ?? AssemblyLoadContext.Default;

    private static readonly ConcurrentDictionary<string, LoadedSocAssembly> LoadedSocAssemblies =
        new(StringComparer.Ordinal);
    private static readonly ConcurrentDictionary<string, LoadedDeviceAssembly> LoadedDeviceAssemblies =
        new(StringComparer.Ordinal);
    private static readonly ConcurrentDictionary<string, LoadedBoardManifestTypes> LoadedBoardTypes =
        new(StringComparer.Ordinal);

    private static readonly StringComparer PathComparer =
        OperatingSystem.IsWindows() ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal;

    private static bool IsMaterializedPath(string cachedPath, string expectedPath) =>
        PathComparer.Equals(Path.GetFullPath(cachedPath), Path.GetFullPath(expectedPath)) &&
        File.Exists(cachedPath);

    private static T GetOrMaterialize<T>(
        ConcurrentDictionary<string, T> cache,
        string key,
        Func<T, bool> isStillMaterialized,
        Func<string, T> factory)
    {
        if (cache.TryGetValue(key, out var existing) && isStillMaterialized(existing))
            return existing;
        T created = factory(key);
        cache[key] = created;
        return created;
    }

    private static MetadataReference[] HostBridgeReferences() =>
    [
        MetadataReference.CreateFromFile(typeof(CSConfig.Config.IHardwareFacts).Assembly.Location),
        MetadataReference.CreateFromFile(typeof(IChip).Assembly.Location),
        MetadataReference.CreateFromFile(typeof(NuttXFamilyRegistry).Assembly.Location)
    ];

    private static string? TryGetNonEmptyString(JsonElement obj, string propertyName) =>
        obj.TryGetProperty(propertyName, out var prop) && prop.ValueKind == JsonValueKind.String
            ? prop.GetString() is { Length: > 0 } value ? value : null
            : null;

    private static void RequireModuleKind(JsonElement obj, string expectedKind, string manifestPath)
    {
        if (obj.TryGetProperty("formatVersion", out _))
            throw new InvalidDataException($"Manifest {manifestPath} must not contain legacy 'formatVersion'.");
        if (TryGetNonEmptyString(obj, "id") == null)
            throw new InvalidDataException($"Manifest {manifestPath} is missing canonical 'id'.");
        string? kind = TryGetNonEmptyString(obj, "kind");
        if (!string.Equals(kind, expectedKind, StringComparison.Ordinal))
            throw new InvalidDataException($"Manifest {manifestPath} expected kind '{expectedKind}', found '{kind ?? "<missing>"}'.");
    }

    private static string? ResolveOptionalDir(string modRoot, JsonElement obj, string propertyName, string defaultRel)
    {
        if (TryGetNonEmptyString(obj, propertyName) is { } explicitRel)
        {
            string resolved = Path.GetFullPath(Path.Combine(modRoot, explicitRel));
            if (!Directory.Exists(resolved))
                throw new DirectoryNotFoundException($"Missing {propertyName} directory: {resolved}");
            return resolved;
        }
        string convention = Path.GetFullPath(Path.Combine(modRoot, defaultRel));
        return Directory.Exists(convention) ? convention : null;
    }

    public static Assembly LoadDeviceAssembly(string moduleManifestPath)
    {
        string manifest = Path.GetFullPath(moduleManifestPath);
        string modRoot = Path.GetDirectoryName(manifest)
            ?? throw new InvalidDataException($"Invalid device manifest path: {manifest}");
        using var doc = JsonDocument.Parse(File.ReadAllBytes(manifest));
        var root = doc.RootElement;
        if (root.TryGetProperty("formatVersion", out _))
            throw new InvalidDataException($"Manifest {manifest} must not contain legacy 'formatVersion'.");
        string devId = TryGetNonEmptyString(root, "id")
            ?? throw new InvalidDataException($"Manifest {manifest} is missing canonical 'id'.");
        string? hostDir = ResolveOptionalDir(modRoot, root, "hostDir", "host")
            ?? throw new DirectoryNotFoundException($"Device module {manifest} has no host directory.");
        return GetOrLoadDeviceAssembly(devId, modRoot, manifest, hostDir).Assembly;
    }

    public static HardwareProfile Load(
        string boardManifestPath,
        string socManifestPath,
        SelectedProject? project = null,
        IReadOnlyList<string>? extraModuleManifests = null)
    {
        string boardManifest = Path.GetFullPath(boardManifestPath);
        string socManifest = Path.GetFullPath(socManifestPath);
        string boardRoot = Path.GetDirectoryName(boardManifest)
            ?? throw new InvalidDataException($"Invalid board manifest path: {boardManifest}");
        string socRoot = Path.GetDirectoryName(socManifest)
            ?? throw new InvalidDataException($"Invalid SoC manifest path: {socManifest}");

        using var boardDoc = JsonDocument.Parse(File.ReadAllBytes(boardManifest));
        using var socDoc = JsonDocument.Parse(File.ReadAllBytes(socManifest));
        var boardJson = boardDoc.RootElement;
        var socJson = socDoc.RootElement;

        RequireModuleKind(boardJson, "board", boardManifest);
        RequireModuleKind(socJson, "soc", socManifest);

        string authorRel = TryGetNonEmptyString(boardJson, "deviceTreeAuthor") ?? "devicetree/board.cs";
        string? linkerScript = null;
        if (TryGetNonEmptyString(boardJson, "linkerScript") is { } boardLd)
            linkerScript = boardLd;
        else if (File.Exists(Path.Combine(boardRoot, "native", "scripts", "flash.ld")))
            linkerScript = "native/scripts/flash.ld";
        else if (TryGetNonEmptyString(socJson, "linkerScript") is { } socLd)
            linkerScript = socLd;
        else if (File.Exists(Path.Combine(socRoot, "native", "scripts", "flash.ld")))
            linkerScript = "native/scripts/flash.ld";
        string? boardHostDir = ResolveOptionalDir(boardRoot, boardJson, "hostDir", "host");

        string socTreeRel = TryGetNonEmptyString(socJson, "deviceTreeRoot") ?? "devicetree";
        string socHostRel = TryGetNonEmptyString(socJson, "hostDir") ?? "host";

        string authorFile = Path.GetFullPath(Path.Combine(boardRoot, authorRel));
        if (!File.Exists(authorFile))
            throw new FileNotFoundException($"Missing board DeviceTree author {authorFile}.", authorFile);
        string authorDir = Path.GetDirectoryName(authorFile)!;
        string socTreeDir = Path.GetFullPath(Path.Combine(socRoot, socTreeRel));
        string socHostDir = Path.GetFullPath(Path.Combine(socRoot, socHostRel));

        string socModId = TryGetNonEmptyString(socJson, "id") ?? Path.GetFileName(socRoot);
        string boardModId = TryGetNonEmptyString(boardJson, "id") ?? Path.GetFileName(boardRoot);

        var socInfo = GetOrLoadSocAssembly(socModId, socRoot, socManifest, socTreeDir, socHostDir);

        var selectedModuleRoots = new List<(string LogicalPrefix, string DirectoryPath)>();
        selectedModuleRoots.Add(("modules/" + socModId, socRoot));
        selectedModuleRoots.Add(("modules/" + boardModId, boardRoot));

        var deviceAssemblies = LoadDependentDeviceAssemblies(boardManifest, socManifest, extraModuleManifests, selectedModuleRoots);

        var pathCmp = OperatingSystem.IsWindows() ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal;
        IEnumerable<string> mainCsSources = CollectFiles(authorDir, "*.cs", excludeSubdir: "derived").Append(authorFile);
        if (boardHostDir != null)
            mainCsSources = mainCsSources.Concat(CollectFiles(boardHostDir, "*.cs"));

        string[] mainCsFiles = mainCsSources
            .Distinct(pathCmp)
            .OrderBy(p => Path.GetRelativePath(boardRoot, p).Replace('\\', '/'), StringComparer.Ordinal)
            .ToArray();

        string derivedDir = Path.Combine(authorDir, "derived");
        string[] derivedCsFiles = Directory.Exists(derivedDir)
            ? CollectFiles(derivedDir, "*.cs")
                .Where(p => !pathCmp.Equals(p, authorFile))
                .Distinct(pathCmp)
                .OrderBy(p => Path.GetRelativePath(boardRoot, p).Replace('\\', '/'), StringComparer.Ordinal)
                .ToArray()
            : [];

        var loadedTypes = GetOrLoadBoardTypes(
            boardModId,
            boardRoot,
            boardManifest,
            authorFile,
            mainCsFiles,
            derivedCsFiles,
            socInfo,
            deviceAssemblies);

        var mainBoard = InstantiateBoard(loadedTypes.MainType, loadedTypes.MainSourceFile, boardRoot);
        var derivedBoards = new List<(BoardDefinition Board, string SourceFile)>(loadedTypes.DerivedTypes.Count);
        foreach (var (derivedType, sourceFile) in loadedTypes.DerivedTypes)
        {
            derivedBoards.Add((InstantiateBoard(derivedType, sourceFile, boardRoot), sourceFile));
        }

        var sdkAssemblies = new List<SdkAssemblyArtifact>(2 + deviceAssemblies.Count)
        {
            new(socInfo.SdkFileName, socInfo.PureIlDllPath),
            new(loadedTypes.BoardSdkFileName, loadedTypes.BoardPureIlDllPath)
        };
        foreach (var dev in deviceAssemblies)
            sdkAssemblies.Add(new(dev.SdkFileName, dev.PureIlDllPath));
        sdkAssemblies.Sort(static (a, b) => StringComparer.Ordinal.Compare(a.FileName, b.FileName));

        return HardwareProfile.From(
            mainBoard,
            derivedBoards,
            boardId: null,
            linkerScript: linkerScript,
            project: project,
            mainSourceFile: loadedTypes.MainSourceFile,
            sourceRootDirectory: boardRoot,
            selectedModuleRoots: selectedModuleRoots,
            sdkAssemblies: sdkAssemblies);
    }

    public static HardwareProfile LoadFromBoardAssembly(
        string boardDllPath,
        SelectedProject? project = null,
        string? linkerScript = null,
        IReadOnlyList<(string LogicalPrefix, string DirectoryPath)>? selectedModuleRoots = null)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(boardDllPath);
        string fullPath = Path.GetFullPath(boardDllPath);
        if (!File.Exists(fullPath))
            throw new FileNotFoundException($"Board DeviceTree assembly not found: {fullPath}", fullPath);

        string boardDir = Path.GetDirectoryName(fullPath) ?? Directory.GetCurrentDirectory();
        string boardFileName = Path.GetFileName(fullPath);

        var (boardAssembly, _) = SdkAssemblyLoadContext.LoadBoardProjectAssembly(HostAlc, fullPath);

        Type[] boardCandidates = StandaloneDtbCompiler.GetAssemblyTypesOrThrow(
                boardAssembly,
                boardFileName,
                nameof(BoardDefinition))
            .Where(t => !t.IsAbstract && !t.IsInterface && !t.ContainsGenericParameters && typeof(BoardDefinition).IsAssignableFrom(t))
            .ToArray();

        Type[] mainTypes = boardCandidates.Where(t => !BoardDefinition.IsDerivedBoardType(t)).ToArray();
        if (mainTypes.Length != 1)
        {
            throw new InvalidDataException(
                $"{boardFileName}:BoardDefinition OSCFG_TOPOLOGY: Expected exactly one main BoardDefinition in board assembly '{boardFileName}', found {mainTypes.Length}.");
        }

        CheckNoConfigNameReflection(mainTypes[0], boardFileName);
        var mainBoard = InstantiateBoard(mainTypes[0], boardFileName, boardDir);

        var derivedBoards = new List<(BoardDefinition Board, string SourceFile)>();
        foreach (var derivedType in boardCandidates
                     .Where(BoardDefinition.IsDerivedBoardType)
                     .OrderBy(t => t.FullName, StringComparer.Ordinal))
        {
            CheckNoConfigNameReflection(derivedType, boardFileName);
            derivedBoards.Add((InstantiateBoard(derivedType, boardFileName, boardDir), boardFileName));
        }

        SdkAssemblyArtifact[] sdkAssemblies = [new SdkAssemblyArtifact(boardFileName, fullPath)];

        return HardwareProfile.From(
            mainBoard,
            derivedBoards,
            boardId: null,
            linkerScript: linkerScript,
            project: project,
            mainSourceFile: boardFileName,
            sourceRootDirectory: boardDir,
            selectedModuleRoots: selectedModuleRoots,
            sdkAssemblies: sdkAssemblies);
    }

    /// <summary>
    /// Traverses the actual instantiated objects of a <see cref="BoardDefinition"/> and any
    /// derived boards (chip, declared devices + nested children/references, system/service
    /// modules + referenced devices, and <see cref="FirmwareDecl.AlsoSupport"/> entries) and
    /// returns the sorted, deduplicated set of active module IDs (D4, D22, D26).
    /// Referenced assemblies that were never instantiated via <c>new</c> are NOT included.
    /// </summary>
    public static IReadOnlyList<string> CollectActiveModuleIds(
        BoardDefinition board,
        IEnumerable<BoardDefinition>? derivedBoards = null)
    {
        ArgumentNullException.ThrowIfNull(board);

        var activeIds = new HashSet<string>(StringComparer.Ordinal);
        var visitedDevices = new HashSet<IDeviceNode>(ReferenceEqualityComparer.Instance);
        var visitedModules = new HashSet<IModuleNode>(ReferenceEqualityComparer.Instance);
        var visitedBoards = new HashSet<BoardDefinition>(ReferenceEqualityComparer.Instance);
        var assemblyModuleMap = new Dictionary<Assembly, string>(ReferenceEqualityComparer.Instance);
        var boardAssemblies = new HashSet<Assembly>(ReferenceEqualityComparer.Instance) { board.GetType().Assembly };
        if (derivedBoards is not null)
        {
            foreach (var d in derivedBoards)
            {
                if (d is not null)
                    boardAssemblies.Add(d.GetType().Assembly);
            }
        }

        void RecordObject(object? instance, bool allowAssemblyFallback)
        {
            if (instance is null)
                return;

            if (instance is IModuleNode modNode && !string.IsNullOrWhiteSpace(modNode.ModuleId))
            {
                activeIds.Add(modNode.ModuleId.Trim());
                return;
            }

            var type = instance.GetType();
            if (type.GetCustomAttribute<CSConfigModuleAttribute>(inherit: true) is { ModuleId.Length: > 0 } typeAttr)
            {
                activeIds.Add(typeAttr.ModuleId);
                if (!boardAssemblies.Contains(type.Assembly))
                    assemblyModuleMap.TryAdd(type.Assembly, typeAttr.ModuleId);
                return;
            }

            if (!allowAssemblyFallback || boardAssemblies.Contains(type.Assembly))
                return;

            if (assemblyModuleMap.TryGetValue(type.Assembly, out string? mappedModuleId))
            {
                activeIds.Add(mappedModuleId);
                return;
            }

            string? asmName = type.Assembly.GetName().Name;
            if (string.IsNullOrWhiteSpace(asmName) || SdkAssemblyLoadContext.IsHostOrCoreAssemblyName(asmName))
                return;

            if (asmName.EndsWith(".soc", StringComparison.OrdinalIgnoreCase))
                asmName = asmName[..^4];
            else if (asmName.EndsWith(".device", StringComparison.OrdinalIgnoreCase))
                asmName = asmName[..^7];

            if (asmName.Length > 0)
                activeIds.Add(asmName);
        }

        void VisitDevice(IDeviceNode? node)
        {
            if (node is null || !visitedDevices.Add(node))
                return;

            RecordObject(node, allowAssemblyFallback: true);

            try
            {
                if (node.Driver?.ModuleId is { Length: > 0 } drvModId)
                    activeIds.Add(drvModId.Trim());
            }
            catch
            {
                // Ignore malformed Driver getter; validation pipeline reports diagnostics.
            }

            if (node is IHasChildDevices container)
            {
                try
                {
                    if (container.ChildDevices is { } children)
                    {
                        foreach (var child in children)
                            VisitDevice(child);
                    }
                }
                catch
                {
                    // Ignore malformed ChildDevices getter so sibling devices still get collected.
                }
            }

            if (node is IBindableDeviceNode bindable)
            {
                try
                {
                    if (bindable.DeclaredReferences is { } refs)
                    {
                        foreach (var refDev in refs)
                            VisitDevice(refDev);
                    }
                }
                catch
                {
                    // Ignore malformed DeclaredReferences getter so sibling devices still get collected.
                }
            }
        }

        void VisitModule(IModuleNode? mod)
        {
            if (mod is null || !visitedModules.Add(mod))
                return;

            RecordObject(mod, allowAssemblyFallback: true);

            if (mod is IKernelModuleNode kernel)
            {
                try
                {
                    RecordObject(kernel.Chip, allowAssemblyFallback: true);
                }
                catch
                {
                    // Ignore malformed Kernel.Chip getter.
                }
            }
            else if (mod is IServiceModuleNode svc)
            {
                try
                {
                    VisitModule(svc.Kernel);
                }
                catch
                {
                    // Ignore malformed Service.Kernel getter.
                }

                try
                {
                    if (svc.ReferencedDevices is { } refDevs)
                    {
                        foreach (var refDev in refDevs)
                            VisitDevice(refDev);
                    }
                }
                catch
                {
                    // Ignore malformed ReferencedDevices getter.
                }
            }
        }

        void VisitBoard(BoardDefinition currentBoard)
        {
            if (!visitedBoards.Add(currentBoard))
                return;

            RecordObject(currentBoard, allowAssemblyFallback: false);

            try
            {
                RecordObject(currentBoard.Chip, allowAssemblyFallback: true);
            }
            catch
            {
                // Ignore malformed Chip getter; validation pipeline reports diagnostics.
            }

            try
            {
                if (currentBoard.GetDeclaredDevices() is { } devices)
                {
                    foreach (var dev in devices)
                        VisitDevice(dev);
                }
            }
            catch
            {
                // Ignore malformed Devices getter; validation pipeline reports diagnostics.
            }

            try
            {
                if (currentBoard.GetDeclaredModules() is { } modules)
                {
                    foreach (var mod in modules)
                        VisitModule(mod);
                }
            }
            catch
            {
                // Ignore malformed Modules getter; validation pipeline reports diagnostics.
            }

            try
            {
                if (currentBoard.Firmware?.AlsoSupport is { } alsoSupport)
                {
                    foreach (var sup in alsoSupport)
                    {
                        if (sup?.Driver is { } drv)
                        {
                            if (!string.IsNullOrWhiteSpace(drv.ModuleId))
                                activeIds.Add(drv.ModuleId.Trim());
                            RecordObject(drv, allowAssemblyFallback: true);
                        }
                    }
                }
            }
            catch
            {
                // Ignore malformed Firmware.AlsoSupport getter; validation pipeline reports diagnostics.
            }
        }

        VisitBoard(board);
        if (derivedBoards is not null)
        {
            foreach (var derived in derivedBoards)
            {
                if (derived is not null)
                    VisitBoard(derived);
            }
        }

        return activeIds.OrderBy(static id => id, StringComparer.Ordinal).ToArray();
    }

    private static BoardDefinition InstantiateBoard(Type boardType, string sourceFile, string boardRoot)
    {
        try
        {
            return (BoardDefinition)(Activator.CreateInstance(boardType)
                ?? throw new InvalidDataException(
                    $"{sourceFile}:{boardType.Name} OSCFG_TOPOLOGY: Could not instantiate board definition {boardType.FullName}."));
        }
        catch (MemberAccessException ex)
        {
            string formatted = HardwareDiagnostics.FormatExceptionDiagnostic(
                new InvalidDataException(
                    $"Board definition '{boardType.FullName}' must declare a public parameterless constructor."),
                new SourceRef(sourceFile, boardType.Name),
                boardRoot);
            throw new InvalidDataException(formatted, ex);
        }
        catch (Exception ex) when (ex is TargetInvocationException or TypeInitializationException or InvalidDataException or KeyNotFoundException or ArgumentException)
        {
            string formatted = HardwareDiagnostics.FormatExceptionDiagnostic(
                ex,
                new SourceRef(sourceFile, boardType.Name),
                boardRoot);
            throw new InvalidDataException(formatted, ex);
        }
    }

    private static LoadedSocAssembly GetOrLoadSocAssembly(
        string socModId, string socRoot, string socManifest, string socTreeDir, string socHostDir)
    {
        string socAsmName = SdkAssemblyNaming.SocAssemblyName(socModId);
        string socSdkFileName = SdkAssemblyNaming.SocDllFileName(socModId);

        if (TryHitSocStat(socRoot, socManifest, socTreeDir, socHostDir, out string fastSocHash, out string fastSocDll))
        {
            string fastIlDll = CSConfigCache.GetDllPath(SocCacheCategory, fastSocHash, enableReadyToRun: false);
            return GetOrMaterialize(
                LoadedSocAssemblies,
                fastSocHash,
                existing => IsMaterializedPath(existing.LoadDllPath, fastSocDll) &&
                            IsMaterializedPath(existing.PureIlDllPath, fastIlDll),
                hash =>
                {
                    var asm = SdkAssemblyLoadContext.GetOrLoadSocFromPath(HostAlc, fastSocDll, hash);
                    return new LoadedSocAssembly(asm, fastSocDll, fastIlDll, hash, socSdkFileName);
                });
        }

        var cmp = OperatingSystem.IsWindows() ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal;
        bool ignoreCase = OperatingSystem.IsWindows();
        var absentDirs = new List<string>();
        var visitedDirs = new List<DirStat>();
        var seenDirs = new HashSet<string>(cmp);
        var seenAbsent = new HashSet<string>(cmp);
        var csPaths = new List<string>();
        var resPaths = new List<string>();

        WalkDirectoryTree(
            socTreeDir,
            excludeTopLevelSubdir: null,
            file =>
            {
                string name = Path.GetFileName(file);
                if (FileSystemName.MatchesSimpleExpression("*.cs", name, ignoreCase))
                    csPaths.Add(file);
                else if (FileSystemName.MatchesSimpleExpression("*.xml", name, ignoreCase))
                    resPaths.Add(file);
            },
            visitedDirs,
            absentDirs,
            seenDirs,
            seenAbsent);

        WalkDirectoryTree(
            socHostDir,
            excludeTopLevelSubdir: "tools",
            file =>
            {
                string name = Path.GetFileName(file);
                if (FileSystemName.MatchesSimpleExpression("*.cs", name, ignoreCase))
                    csPaths.Add(file);
                else if (FileSystemName.MatchesSimpleExpression("*.in", name, ignoreCase))
                    resPaths.Add(file);
            },
            visitedDirs,
            absentDirs,
            seenDirs,
            seenAbsent);

        string[] socCsFiles = csPaths
            .Distinct(cmp)
            .OrderBy(p => Path.GetRelativePath(socRoot, p).Replace('\\', '/'), StringComparer.Ordinal)
            .ToArray();

        string[] socResourceFiles = resPaths
            .Distinct(cmp)
            .OrderBy(p => Path.GetFileName(p), StringComparer.Ordinal)
            .ToArray();

        var manifestSnap = ReadFileOnce(socManifest);
        var socCsSnapshots = new ReadFileSnapshot[socCsFiles.Length];
        for (int i = 0; i < socCsFiles.Length; i++)
            socCsSnapshots[i] = ReadFileOnce(socCsFiles[i]);
        var socResSnapshots = new ReadFileSnapshot[socResourceFiles.Length];
        for (int i = 0; i < socResourceFiles.Length; i++)
            socResSnapshots[i] = ReadFileOnce(socResourceFiles[i]);

        using var sha = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
        AppendText(sha, "CSConfig.SocHost.v8");
        AppendText(sha, socAsmName);
        AppendText(sha, typeof(IChip).Assembly.ManifestModule.ModuleVersionId.ToString("N"));
        AppendText(sha, typeof(NuttXFamilyRegistry).Assembly.ManifestModule.ModuleVersionId.ToString("N"));
        AppendFileSnapshot(sha, "module.json", manifestSnap);
        foreach (var snap in socCsSnapshots)
            AppendFileSnapshot(sha, Path.GetRelativePath(socRoot, snap.FullPath).Replace('\\', '/'), snap);
        foreach (var snap in socResSnapshots)
            AppendFileSnapshot(sha, "res:" + Path.GetFileName(snap.FullPath), snap);
        string socHash = Convert.ToHexStringLower(sha.GetHashAndReset());

        string expectedSocLoadPath = CSConfigCache.GetDllPath(SocCacheCategory, socHash, SocEnableReadyToRun);
        string expectedSocIlPath = CSConfigCache.GetDllPath(SocCacheCategory, socHash, enableReadyToRun: false);
        var result = GetOrMaterialize(
            LoadedSocAssemblies,
            socHash,
            existing => IsMaterializedPath(existing.LoadDllPath, expectedSocLoadPath) &&
                        IsMaterializedPath(existing.PureIlDllPath, expectedSocIlPath),
            hash =>
            {
                var bridgeRefs = HostBridgeReferences();
                var pair = CSConfigCache.GetOrBuildDllPair(SocCacheCategory, hash, peStream =>
                {
                    var trees = new SyntaxTree[socCsSnapshots.Length];
                    Parallel.For(0, socCsSnapshots.Length, i =>
                    {
                        var snap = socCsSnapshots[i];
                        string relPath = Path.GetRelativePath(socRoot, snap.FullPath).Replace('\\', '/');
                        trees[i] = ParseUtf8SyntaxTree(snap.Bytes, relPath);
                    });

                    var resources = socResSnapshots.Select(snap =>
                    {
                        byte[] bytes = snap.Bytes;
                        return new ResourceDescription(
                            Path.GetFileName(snap.FullPath),
                            () => new MemoryStream(bytes, writable: false),
                            isPublic: true);
                    }).ToArray();

                    RoslynCompiler.EmitAssembly(socAsmName, trees, bridgeRefs, resources, peStream, systemReferencesOnly: true);
                }, enableReadyToRun: SocEnableReadyToRun, extraR2RReferences: [typeof(IChip).Assembly.Location, typeof(NuttXFamilyRegistry).Assembly.Location]);

                var asm = SdkAssemblyLoadContext.GetOrLoadSocFromPath(HostAlc, pair.LoadPath, hash);
                return new LoadedSocAssembly(asm, pair.LoadPath, pair.PureIlPath, hash, socSdkFileName);
            });

        var fileStats = new List<FileStat>(1 + socCsSnapshots.Length + socResSnapshots.Length)
        {
            new(manifestSnap.FullPath, manifestSnap.PreReadLength, manifestSnap.PreReadLastWriteTimeUtcTicks)
        };
        foreach (var snap in socCsSnapshots)
            fileStats.Add(new(snap.FullPath, snap.PreReadLength, snap.PreReadLastWriteTimeUtcTicks));
        foreach (var snap in socResSnapshots)
            fileStats.Add(new(snap.FullPath, snap.PreReadLength, snap.PreReadLastWriteTimeUtcTicks));

        var statSnapshot = new SocStatSnapshot(absentDirs, visitedDirs, fileStats);
        WriteSocStat(socRoot, socManifest, socTreeDir, socHostDir, statSnapshot, socHash);
        return result;
    }

    private static string ComputeSocStatPath(string socRoot, string socManifest, string socTreeDir, string socHostDir)
    {
        using var sha = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
        AppendText(sha, "CSConfig.SocStat.v10");
        AppendText(sha, typeof(IChip).Assembly.ManifestModule.ModuleVersionId.ToString("N"));
        AppendText(sha, typeof(NuttXFamilyRegistry).Assembly.ManifestModule.ModuleVersionId.ToString("N"));
        AppendText(sha, CSConfigCache.GetReadyToRunHostIdentity());
        AppendText(sha, Path.GetFullPath(socRoot));
        AppendText(sha, Path.GetFullPath(socManifest));
        AppendText(sha, Path.GetFullPath(socTreeDir));
        AppendText(sha, Path.GetFullPath(socHostDir));
        string key = Convert.ToHexStringLower(sha.GetHashAndReset());
        return Path.Combine(CSConfigCache.Root, SocCacheCategory, "stat-" + key + ".txt");
    }

    internal static bool IsSocStatSnapshotCurrent(SocStatSnapshot snapshot)
    {
        foreach (string absentDir in snapshot.AbsentDirs)
        {
            if (Directory.Exists(absentDir))
                return false;
        }
        foreach (var dir in snapshot.VisitedDirs)
        {
            if (!Directory.Exists(dir.FullPath) ||
                Directory.GetLastWriteTimeUtc(dir.FullPath).Ticks != dir.LastWriteTimeUtcTicks)
                return false;
        }
        foreach (var file in snapshot.Files)
        {
            var fi = new FileInfo(file.FullPath);
            if (!fi.Exists ||
                fi.Length != file.Length ||
                fi.LastWriteTimeUtc.Ticks != file.LastWriteTimeUtcTicks)
                return false;
        }
        return true;
    }

    private static bool TryHitSocStat(
        string socRoot, string socManifest, string socTreeDir, string socHostDir, out string socHash, out string dllPath)
    {
        socHash = "";
        dllPath = "";
        try
        {
            string statPath = ComputeSocStatPath(socRoot, socManifest, socTreeDir, socHostDir);
            if (!File.Exists(statPath)) return false;
            string[] lines = File.ReadAllLines(statPath, Encoding.UTF8);
            if (lines.Length < 2 || lines[0].Length == 0) return false;
            socHash = lines[0];
            dllPath = CSConfigCache.GetDllPath(SocCacheCategory, socHash, SocEnableReadyToRun);
            string ilPath = CSConfigCache.GetDllPath(SocCacheCategory, socHash, enableReadyToRun: false);
            if (!File.Exists(dllPath) || !File.Exists(ilPath)) return false;
            var absentDirs = new List<string>();
            var visitedDirs = new List<DirStat>();
            var files = new List<FileStat>();
            for (int i = 1; i < lines.Length; i++)
            {
                string[] parts = lines[i].Split('|');
                if (parts[0] == "ABSENT" && parts.Length == 2)
                    absentDirs.Add(parts[1]);
                else if (parts[0] == "DIR" && parts.Length == 3)
                    visitedDirs.Add(new DirStat(parts[1], long.Parse(parts[2], CultureInfo.InvariantCulture)));
                else if (parts[0] == "FILE" && parts.Length == 4)
                    files.Add(new FileStat(parts[1], long.Parse(parts[2], CultureInfo.InvariantCulture), long.Parse(parts[3], CultureInfo.InvariantCulture)));
                else
                    return false;
            }
            return IsSocStatSnapshotCurrent(new SocStatSnapshot(absentDirs, visitedDirs, files));
        }
        catch { return false; }
    }

    private static void WriteSocStat(
        string socRoot, string socManifest, string socTreeDir, string socHostDir, SocStatSnapshot snapshot, string socHash)
    {
        try
        {
            if (!IsSocStatSnapshotCurrent(snapshot))
                return;

            string statPath = ComputeSocStatPath(socRoot, socManifest, socTreeDir, socHostDir);
            Directory.CreateDirectory(Path.GetDirectoryName(statPath)!);
            var sb = new StringBuilder();
            sb.Append(socHash).Append('\n');
            foreach (string absentDir in snapshot.AbsentDirs)
                sb.Append("ABSENT|").Append(absentDir).Append('\n');
            foreach (var dir in snapshot.VisitedDirs)
                sb.Append("DIR|").Append(dir.FullPath).Append('|').Append(dir.LastWriteTimeUtcTicks).Append('\n');
            foreach (var file in snapshot.Files)
                sb.Append("FILE|").Append(file.FullPath).Append('|').Append(file.Length).Append('|').Append(file.LastWriteTimeUtcTicks).Append('\n');
            string tmp = statPath + "." + Guid.NewGuid().ToString("N") + ".tmp";
            try
            {
                File.WriteAllText(tmp, sb.ToString(), new UTF8Encoding(false));
                File.Move(tmp, statPath, overwrite: true);
            }
            finally
            {
                TryDeleteTemp(tmp);
            }
        }
        catch { }
    }

    private static void TryDeleteTemp(string path)
    {
        try
        {
            if (File.Exists(path))
                File.Delete(path);
        }
        catch (IOException) { }
        catch (UnauthorizedAccessException) { }
    }

    private static IReadOnlyList<LoadedDeviceAssembly> LoadDependentDeviceAssemblies(
        string boardManifest,
        string socManifest,
        IReadOnlyList<string>? extraModuleManifests,
        List<(string LogicalPrefix, string DirectoryPath)> selectedModuleRoots)
    {
        var cmp = OperatingSystem.IsWindows() ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal;
        var candidateManifests = new List<string>();
        if (extraModuleManifests != null)
        {
            foreach (string m in extraModuleManifests)
            {
                if (!string.IsNullOrWhiteSpace(m) && File.Exists(m))
                    candidateManifests.Add(Path.GetFullPath(m));
            }
        }

        var loaded = new List<LoadedDeviceAssembly>();
        foreach (string mf in candidateManifests
            .Where(m => !cmp.Equals(m, boardManifest) && !cmp.Equals(m, socManifest))
            .Distinct(cmp)
            .OrderBy(m => m, StringComparer.Ordinal))
        {
            using var doc = JsonDocument.Parse(File.ReadAllBytes(mf));
            var root = doc.RootElement;
            string? kind = TryGetNonEmptyString(root, "kind");
            if (kind is "board" or "soc")
                continue;
            string modRoot = Path.GetDirectoryName(mf)!;
            string modId = TryGetNonEmptyString(root, "id") ?? Path.GetFileName(modRoot);
            selectedModuleRoots.Add(("modules/" + modId, modRoot));
            string? hostDir = ResolveOptionalDir(modRoot, root, "hostDir", "host");
            if (hostDir == null || !CollectFiles(hostDir, "*.cs", excludeSubdir: "tools").Any())
                continue;
            loaded.Add(GetOrLoadDeviceAssembly(modId, modRoot, mf, hostDir));
        }
        return loaded;
    }

    private static LoadedDeviceAssembly GetOrLoadDeviceAssembly(
        string devModId, string modRoot, string manifestPath, string hostDir)
    {
        string devAsmName = SdkAssemblyNaming.DeviceAssemblyName(devModId);
        string devSdkFileName = SdkAssemblyNaming.DeviceDllFileName(devModId);

        var cmp = OperatingSystem.IsWindows() ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal;
        string[] csFiles = CollectFiles(hostDir, "*.cs", excludeSubdir: "tools")
            .Distinct(cmp)
            .OrderBy(p => Path.GetRelativePath(modRoot, p).Replace('\\', '/'), StringComparer.Ordinal)
            .ToArray();

        var manifestSnap = ReadFileOnce(manifestPath);
        var csSnapshots = new ReadFileSnapshot[csFiles.Length];
        for (int i = 0; i < csFiles.Length; i++)
            csSnapshots[i] = ReadFileOnce(csFiles[i]);

        using var sha = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
        AppendText(sha, "CSConfig.DeviceHost.v4");
        AppendText(sha, devAsmName);
        AppendText(sha, typeof(IChip).Assembly.ManifestModule.ModuleVersionId.ToString("N"));
        AppendText(sha, typeof(NuttXFamilyRegistry).Assembly.ManifestModule.ModuleVersionId.ToString("N"));
        AppendFileSnapshot(sha, "module.json", manifestSnap);
        foreach (var snap in csSnapshots)
            AppendFileSnapshot(sha, Path.GetRelativePath(modRoot, snap.FullPath).Replace('\\', '/'), snap);
        string devHash = Convert.ToHexStringLower(sha.GetHashAndReset());

        string expectedDevIlPath = CSConfigCache.GetDllPath("device", devHash, enableReadyToRun: false);
        return GetOrMaterialize(
            LoadedDeviceAssemblies,
            devHash,
            existing => IsMaterializedPath(existing.PureIlDllPath, expectedDevIlPath),
            hash =>
            {
                // Device packages MUST compile strictly against HostBridgeReferences (Hardware + NuttX families) — ZERO SoC reference!
                var bridgeRefs = HostBridgeReferences();
                var pair = CSConfigCache.GetOrBuildDllPair("device", hash, peStream =>
                {
                    var trees = csSnapshots.Select(snap =>
                    {
                        string relPath = Path.GetRelativePath(modRoot, snap.FullPath).Replace('\\', '/');
                        return ParseUtf8SyntaxTree(snap.Bytes, relPath);
                    }).ToArray();
                    RoslynCompiler.EmitAssembly(devAsmName, trees, bridgeRefs, null, peStream, systemReferencesOnly: true);
                }, enableReadyToRun: false);
                var asm = SdkAssemblyLoadContext.GetOrLoadDeviceFromPath(HostAlc, pair.PureIlPath, hash);
                return new LoadedDeviceAssembly(asm, pair.PureIlPath, hash, devSdkFileName);
            });
    }

    private static LoadedBoardManifestTypes GetOrLoadBoardTypes(
        string boardModId,
        string boardRoot,
        string boardManifest,
        string authorFile,
        string[] mainCsFiles,
        string[] derivedCsFiles,
        LoadedSocAssembly socInfo,
        IReadOnlyList<LoadedDeviceAssembly> deviceAssemblies)
    {
        string boardAsmName = SdkAssemblyNaming.BoardAssemblyName(boardModId);
        string derivedAsmName = SdkAssemblyNaming.DerivedAssemblyName(boardModId);
        string boardSdkFileName = SdkAssemblyNaming.BoardDllFileName(boardModId);

        var manifestSnap = ReadFileOnce(boardManifest);
        var mainCsSnapshots = new ReadFileSnapshot[mainCsFiles.Length];
        for (int i = 0; i < mainCsFiles.Length; i++)
            mainCsSnapshots[i] = ReadFileOnce(mainCsFiles[i]);
        var derivedCsSnapshots = new ReadFileSnapshot[derivedCsFiles.Length];
        for (int i = 0; i < derivedCsFiles.Length; i++)
            derivedCsSnapshots[i] = ReadFileOnce(derivedCsFiles[i]);

        using var sha = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
        AppendText(sha, "CSConfig.BoardAuthor.v7");
        AppendText(sha, boardAsmName);
        AppendText(sha, derivedAsmName);
        AppendText(sha, typeof(IChip).Assembly.ManifestModule.ModuleVersionId.ToString("N"));
        AppendText(sha, typeof(NuttXFamilyRegistry).Assembly.ManifestModule.ModuleVersionId.ToString("N"));
        AppendText(sha, socInfo.SocHash);
        foreach (var dev in deviceAssemblies)
            AppendText(sha, dev.DevHash);
        AppendFileSnapshot(sha, "module.json", manifestSnap);
        foreach (var snap in mainCsSnapshots)
            AppendFileSnapshot(sha, Path.GetRelativePath(boardRoot, snap.FullPath).Replace('\\', '/'), snap);
        string boardHash = Convert.ToHexStringLower(sha.GetHashAndReset());

        string derivedHash = string.Empty;
        if (derivedCsSnapshots.Length > 0)
        {
            using var dSha = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
            AppendText(dSha, "CSConfig.BoardDerived.v1");
            AppendText(dSha, boardHash);
            AppendText(dSha, derivedAsmName);
            foreach (var snap in derivedCsSnapshots)
                AppendFileSnapshot(dSha, Path.GetRelativePath(boardRoot, snap.FullPath).Replace('\\', '/'), snap);
            derivedHash = Convert.ToHexStringLower(dSha.GetHashAndReset());
        }

        string cacheKey = derivedHash.Length > 0 ? $"{boardHash}:{derivedHash}" : boardHash;
        string expectedBoardIlPath = CSConfigCache.GetDllPath("board", boardHash, enableReadyToRun: false);
        return GetOrMaterialize(
            LoadedBoardTypes,
            cacheKey,
            existing => IsMaterializedPath(existing.BoardPureIlDllPath, expectedBoardIlPath),
            _ =>
        {
            var mainTrees = mainCsSnapshots.Select(snap =>
            {
                string relPath = Path.GetRelativePath(boardRoot, snap.FullPath).Replace('\\', '/');
                return ParseUtf8SyntaxTree(snap.Bytes, relPath);
            }).ToArray();

            var derivedTrees = derivedCsSnapshots.Select(snap =>
            {
                string relPath = Path.GetRelativePath(boardRoot, snap.FullPath).Replace('\\', '/');
                return ParseUtf8SyntaxTree(snap.Bytes, relPath);
            }).ToArray();

            foreach (var tree in mainTrees)
                ValidateNoConfigNameUsage(boardRoot, tree);
            foreach (var tree in derivedTrees)
                ValidateNoConfigNameUsage(boardRoot, tree);

            var allTrees = derivedTrees.Length > 0 ? [.. mainTrees, .. derivedTrees] : mainTrees;
            var typeToSource = BuildClassSourceMap(boardRoot, allTrees);
            string authorRelDisplay = Path.GetRelativePath(boardRoot, authorFile).Replace('\\', '/');

            var boardPair = CSConfigCache.GetOrBuildDllPair("board", boardHash, peStream =>
            {
                var ivtTree = CSharpSyntaxTree.ParseText(
                    $"[assembly: global::System.Runtime.CompilerServices.InternalsVisibleTo(\"{derivedAsmName}\")]\n",
                    RoslynCompiler.ParseOptions,
                    path: "__InternalsVisibleTo.g.cs");
                var socRef = MetadataReference.CreateFromFile(socInfo.PureIlDllPath);
                var devRefs = deviceAssemblies.Select(d => MetadataReference.CreateFromFile(d.PureIlDllPath));
                MetadataReference[] extraRefs = [socRef, .. devRefs, .. HostBridgeReferences()];
                RoslynCompiler.EmitAssembly(boardAsmName, [.. mainTrees, ivtTree], extraRefs, null, peStream, systemReferencesOnly: true);
            }, enableReadyToRun: false);

            var devRuntimeAssemblies = deviceAssemblies.Select(d => d.Assembly).ToArray();
            var (boardAssembly, boardAlc) = SdkAssemblyLoadContext.GetOrLoadBoardFromPath(
                HostAlc,
                boardPair.PureIlPath,
                boardHash,
                socInfo.Assembly,
                devRuntimeAssemblies);

            var boardCandidates = boardAssembly.GetTypes()
                .Where(t => !t.IsAbstract && !t.IsInterface && !t.ContainsGenericParameters && typeof(BoardDefinition).IsAssignableFrom(t))
                .ToArray();

            var mainTypes = boardCandidates.Where(t => !BoardDefinition.IsDerivedBoardType(t)).ToArray();
            if (mainTypes.Length != 1)
            {
                throw new InvalidDataException(
                    $"{authorRelDisplay}:BoardDefinition OSCFG_TOPOLOGY: Expected exactly one main BoardDefinition in board DeviceTree assembly, found {mainTypes.Length}.");
            }

            string mainSourceFile = ResolveTypeSource(typeToSource, mainTypes[0], authorRelDisplay);
            CheckNoConfigNameReflection(mainTypes[0], mainSourceFile);

            var derivedCandidates = new List<Type>(boardCandidates.Where(BoardDefinition.IsDerivedBoardType));
            if (derivedTrees.Length > 0)
            {
                var derivedPair = CSConfigCache.GetOrBuildDllPair("board-derived", derivedHash, peStream =>
                {
                    var boardRef = MetadataReference.CreateFromFile(boardPair.PureIlPath);
                    var socRef = MetadataReference.CreateFromFile(socInfo.PureIlDllPath);
                    var devRefs = deviceAssemblies.Select(d => MetadataReference.CreateFromFile(d.PureIlDllPath));
                    MetadataReference[] extraRefs = [boardRef, socRef, .. devRefs, .. HostBridgeReferences()];
                    RoslynCompiler.EmitAssembly(derivedAsmName, derivedTrees, extraRefs, null, peStream, systemReferencesOnly: true);
                }, enableReadyToRun: false);

                var derivedAssembly = SdkAssemblyLoadContext.LoadDerivedIntoBoardAlc(
                    boardAlc,
                    derivedPair.PureIlPath,
                    derivedHash);

                var derivedAssemblyBoards = derivedAssembly.GetTypes()
                    .Where(t => !t.IsAbstract && !t.IsInterface && !t.ContainsGenericParameters && typeof(BoardDefinition).IsAssignableFrom(t))
                    .ToArray();
                foreach (var nonDerived in derivedAssemblyBoards.Where(t => !BoardDefinition.IsDerivedBoardType(t)))
                {
                    string nonDerivedSrc = ResolveTypeSource(typeToSource, nonDerived, $"devicetree/derived/{nonDerived.Name}.cs");
                    throw new InvalidDataException(
                        $"{nonDerivedSrc}:BoardDefinition OSCFG_TOPOLOGY: Expected only DerivedBoard<> definitions under devicetree/derived/, found main BoardDefinition '{nonDerived.Name}'.");
                }

                derivedCandidates.AddRange(derivedAssemblyBoards.Where(BoardDefinition.IsDerivedBoardType));
            }

            var derivedList = new List<(Type DerivedType, string SourceFile)>();
            foreach (var derivedType in derivedCandidates.OrderBy(t => t.FullName, StringComparer.Ordinal))
            {
                string sourceFile = ResolveTypeSource(typeToSource, derivedType, $"devicetree/derived/{derivedType.Name}.cs");
                CheckNoConfigNameReflection(derivedType, sourceFile);
                BoardDefinition.ValidateDerivedContract(derivedType, null, new SourceRef(sourceFile, nameof(BoardDefinition)));
                derivedList.Add((derivedType, sourceFile));
            }

            return new LoadedBoardManifestTypes(
                mainTypes[0],
                mainSourceFile,
                derivedList.OrderBy(d => d.SourceFile, StringComparer.Ordinal)
                    .ThenBy(d => d.DerivedType.FullName, StringComparer.Ordinal)
                    .ToArray(),
                boardPair.PureIlPath,
                boardSdkFileName);
        });
    }

    private static void ValidateNoConfigNameUsage(string boardRoot, SyntaxTree tree)
    {
        foreach (var node in tree.GetRoot().DescendantNodes())
        {
            string? id = node switch
            {
                IdentifierNameSyntax ins => ins.Identifier.ValueText,
                GenericNameSyntax gns => gns.Identifier.ValueText,
                PropertyDeclarationSyntax pds => pds.Identifier.ValueText,
                VariableDeclaratorSyntax vds => vds.Identifier.ValueText,
                ParameterSyntax ps => ps.Identifier.ValueText,
                MethodDeclarationSyntax mds => mds.Identifier.ValueText,
                BaseTypeDeclarationSyntax btd => btd.Identifier.ValueText,
                DelegateDeclarationSyntax dds => dds.Identifier.ValueText,
                LocalFunctionStatementSyntax lfs => lfs.Identifier.ValueText,
                _ => null
            };
            if (string.Equals(id, "ConfigName", StringComparison.Ordinal))
            {
                var span = node.GetLocation().GetLineSpan();
                string rel = Path.IsPathRooted(span.Path)
                    ? Path.GetRelativePath(boardRoot, span.Path).Replace('\\', '/')
                    : span.Path.Replace('\\', '/');
                int line = span.StartLinePosition.Line + 1;
                string member = ResolveEnclosingMemberName(node);
                throw new InvalidDataException(
                    $"{rel}:{member} OSCFG_TOPOLOGY: ConfigName branching is forbidden in board definitions (line {line}).");
            }
        }
    }

    private static string ResolveEnclosingMemberName(SyntaxNode node)
    {
        for (SyntaxNode? cur = node; cur != null; cur = cur.Parent)
        {
            switch (cur)
            {
                case PropertyDeclarationSyntax pds:
                    return pds.Identifier.ValueText;
                case MethodDeclarationSyntax mds:
                    return mds.Identifier.ValueText;
                case FieldDeclarationSyntax fds when fds.Declaration.Variables.Count > 0:
                    return fds.Declaration.Variables[0].Identifier.ValueText;
                case BaseTypeDeclarationSyntax btd:
                    return btd.Identifier.ValueText;
            }
        }
        return "ConfigName";
    }

    private static void CheckNoConfigNameReflection(Type boardType, string sourceFile)
    {
        const BindingFlags flags = BindingFlags.Instance | BindingFlags.Static | BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.DeclaredOnly;
        for (Type? cur = boardType; cur != null && cur != typeof(BoardDefinition) && cur != typeof(object); cur = cur.BaseType)
        {
            if (cur.IsGenericType && cur.GetGenericTypeDefinition() == typeof(DerivedBoard<>))
                break;
            if (cur.GetMember("ConfigName", flags).Length > 0)
            {
                throw new InvalidDataException(
                    $"{sourceFile}:ConfigName OSCFG_TOPOLOGY: ConfigName member is forbidden in board definitions on '{cur.Name}'.");
            }
        }
    }

    private static Dictionary<string, string> BuildClassSourceMap(string boardRoot, SyntaxTree[] trees)
    {
        var map = new Dictionary<string, string>(StringComparer.Ordinal);
        foreach (var tree in trees)
        {
            string rel = Path.IsPathRooted(tree.FilePath)
                ? Path.GetRelativePath(boardRoot, tree.FilePath).Replace('\\', '/')
                : tree.FilePath.Replace('\\', '/');
            foreach (var cls in tree.GetRoot().DescendantNodes().OfType<ClassDeclarationSyntax>())
            {
                string clrName = GetClrTypeName(cls);
                map.TryAdd(clrName, rel);
                map.TryAdd(cls.Identifier.ValueText, rel);
            }
        }
        return map;
    }

    private static string ResolveTypeSource(Dictionary<string, string> map, Type type, string fallback)
    {
        if (type.FullName is { } fullName && map.TryGetValue(fullName, out string? byFull))
            return byFull;
        if (map.TryGetValue(type.Name, out string? bySimple))
            return bySimple;
        return fallback;
    }

    private static string GetClrTypeName(ClassDeclarationSyntax cls)
    {
        var nested = new Stack<string>();
        for (SyntaxNode? cur = cls; cur != null; cur = cur.Parent)
        {
            if (cur is TypeDeclarationSyntax td)
                nested.Push(td.Identifier.ValueText);
            else
                break;
        }

        var nsParts = new Stack<string>();
        for (SyntaxNode? cur = cls.Parent; cur != null; cur = cur.Parent)
        {
            if (cur is BaseNamespaceDeclarationSyntax ns)
                nsParts.Push(ns.Name.ToString());
        }

        string typePart = string.Join("+", nested);
        return nsParts.Count > 0 ? $"{string.Join(".", nsParts)}.{typePart}" : typePart;
    }

    private static bool IsAlwaysPrunedDirName(string name) =>
        name.Equals("bin", StringComparison.OrdinalIgnoreCase) ||
        name.Equals("obj", StringComparison.OrdinalIgnoreCase) ||
        name.Equals(".git", StringComparison.OrdinalIgnoreCase);

    private static bool ShouldPruneSubdir(string subFullPath, string? excludedTopLevelFullPath, StringComparer pathComparer)
    {
        string name = Path.GetFileName(subFullPath);
        if (IsAlwaysPrunedDirName(name))
            return true;
        if (excludedTopLevelFullPath != null && pathComparer.Equals(subFullPath, excludedTopLevelFullPath))
            return true;
        return false;
    }

    private static void WalkDirectoryTree(
        string directory,
        string? excludeTopLevelSubdir,
        Action<string> onFile,
        List<DirStat>? visitedDirs = null,
        List<string>? absentDirs = null,
        HashSet<string>? seenDirs = null,
        HashSet<string>? seenAbsent = null)
    {
        var cmp = OperatingSystem.IsWindows() ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal;
        string fullRoot = Path.GetFullPath(directory);
        if (!Directory.Exists(fullRoot))
        {
            if (absentDirs != null && (seenAbsent == null || seenAbsent.Add(fullRoot)))
                absentDirs.Add(fullRoot);
            return;
        }

        string? excludedTopLevelFullPath = string.IsNullOrEmpty(excludeTopLevelSubdir)
            ? null
            : Path.GetFullPath(Path.Combine(fullRoot, excludeTopLevelSubdir));

        var stack = new Stack<string>();
        stack.Push(fullRoot);
        while (stack.Count > 0)
        {
            string dir = stack.Pop();
            if (visitedDirs != null && (seenDirs == null || seenDirs.Add(dir)))
                visitedDirs.Add(new DirStat(dir, Directory.GetLastWriteTimeUtc(dir).Ticks));

            string[] subdirs = Directory.GetDirectories(dir);
            Array.Sort(subdirs, (a, b) => string.CompareOrdinal(Path.GetFileName(a), Path.GetFileName(b)));
            for (int i = subdirs.Length - 1; i >= 0; i--)
            {
                string sub = Path.GetFullPath(subdirs[i]);
                if (ShouldPruneSubdir(sub, excludedTopLevelFullPath, cmp))
                    continue;
                stack.Push(sub);
            }

            string[] dirFiles = Directory.GetFiles(dir);
            Array.Sort(dirFiles, (a, b) => string.CompareOrdinal(Path.GetFileName(a), Path.GetFileName(b)));
            foreach (string file in dirFiles)
                onFile(Path.GetFullPath(file));
        }
    }

    private static IEnumerable<string> CollectFiles(string directory, string pattern, string? excludeSubdir = null)
    {
        var matched = new List<string>();
        bool ignoreCase = OperatingSystem.IsWindows();
        WalkDirectoryTree(
            directory,
            excludeSubdir,
            file =>
            {
                if (FileSystemName.MatchesSimpleExpression(pattern, Path.GetFileName(file), ignoreCase))
                    matched.Add(file);
            });
        return matched;
    }

    private static ReadFileSnapshot ReadFileOnce(string filePath)
    {
        string full = Path.GetFullPath(filePath);
        var fi = new FileInfo(full);
        long preLen = fi.Length;
        long preTicks = fi.LastWriteTimeUtc.Ticks;
        byte[] bytes = File.ReadAllBytes(full);
        return new ReadFileSnapshot(full, bytes, preLen, preTicks);
    }

    private static SyntaxTree ParseUtf8SyntaxTree(byte[] bytes, string path)
    {
        using var reader = new StreamReader(
            new MemoryStream(bytes, writable: false),
            Encoding.UTF8,
            detectEncodingFromByteOrderMarks: true);
        string text = reader.ReadToEnd();
        return CSharpSyntaxTree.ParseText(
            SourceText.From(text, Encoding.UTF8),
            RoslynCompiler.ParseOptions,
            path: path);
    }

    private static void AppendText(IncrementalHash sha, string text)
    {
        sha.AppendData(Encoding.UTF8.GetBytes(text));
        sha.AppendData([0]);
    }

    private static void AppendFileSnapshot(IncrementalHash sha, string label, ReadFileSnapshot snapshot)
    {
        AppendText(sha, label);
        sha.AppendData(SHA256.HashData(snapshot.Bytes));
    }
}
