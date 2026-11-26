using System.Collections.Concurrent;
using System.Reflection;
using System.Runtime.Loader;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;
using Microsoft.CodeAnalysis.Text;
using Nuttx.DeviceTree;

namespace CSConfig.Runtime;

public static class BoardTreeLoader
{
    private static readonly ConcurrentDictionary<string, (Assembly Assembly, string DllPath)> LoadedSocAssemblies =
        new(StringComparer.Ordinal);
    private static readonly ConcurrentDictionary<string, Type> LoadedBoardTypes =
        new(StringComparer.Ordinal);

    private static readonly ConcurrentDictionary<string, Assembly> SocByAssemblySimpleName =
        new(StringComparer.Ordinal);

    static BoardTreeLoader()
    {
        AssemblyLoadContext.Default.Resolving += static (_, name) =>
            name.Name != null && SocByAssemblySimpleName.TryGetValue(name.Name, out var asm) ? asm : null;
    }

    public static IPlatformHardware Load(string boardManifestPath, string socManifestPath, string configName,
        SelectedProject? project = null)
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

        string authorRel = (boardJson.TryGetProperty("deviceTreeAuthor", out var authorProp) ? authorProp.GetString() : null)
            ?? throw new InvalidDataException($"Board manifest {boardManifest} has no deviceTreeAuthor.");
        string? boardHeader = (boardJson.TryGetProperty("boardHeader", out var boardHeaderProp) ? boardHeaderProp.GetString() : null)
            ?? (socJson.TryGetProperty("boardHeader", out var socHeaderProp) ? socHeaderProp.GetString() : null);
        string? linkerScript = boardJson.TryGetProperty("linkerScript", out var linkerProp) ? linkerProp.GetString() : null;
        string? boardHostRel = boardJson.TryGetProperty("hostProject", out var boardHostProp) ? boardHostProp.GetString() : null;

        string socTreeRel = (socJson.TryGetProperty("deviceTreeRoot", out var treeProp) ? treeProp.GetString() : null)
            ?? throw new InvalidDataException($"SoC manifest {socManifest} has no deviceTreeRoot.");
        string socHostProjectRel = (socJson.TryGetProperty("hostProject", out var hostProp) ? hostProp.GetString() : null)
            ?? throw new InvalidDataException($"SoC manifest {socManifest} has no hostProject.");

        string authorFile = Path.GetFullPath(Path.Combine(boardRoot, authorRel));
        if (!File.Exists(authorFile))
            throw new FileNotFoundException($"Missing board DeviceTree author {authorFile}.", authorFile);
        string authorDir = Path.GetDirectoryName(authorFile)!;
        string? boardHostDir = string.IsNullOrWhiteSpace(boardHostRel)
            ? null
            : Path.GetDirectoryName(Path.GetFullPath(Path.Combine(boardRoot, boardHostRel)));
        string socTreeDir = Path.GetFullPath(Path.Combine(socRoot, socTreeRel));
        string socHostDir = Path.GetDirectoryName(Path.GetFullPath(Path.Combine(socRoot, socHostProjectRel)))!;

        string socAssemblyName = Path.GetFileNameWithoutExtension(socHostProjectRel);
        string preloadedSocDll = Path.Combine(AppContext.BaseDirectory, socAssemblyName + ".dll");
        var (socAssembly, socDllPath) = File.Exists(preloadedSocDll)
            ? (AssemblyLoadContext.Default.LoadFromAssemblyName(new AssemblyName(socAssemblyName)), preloadedSocDll)
            : GetOrLoadSocAssembly(socRoot, socManifest, socTreeDir, socHostDir);

        IEnumerable<string> boardCsSources = CollectFiles(authorDir, "*.cs").Append(authorFile);
        if (boardHostDir != null)
            boardCsSources = boardCsSources.Concat(CollectFiles(boardHostDir, "*.cs"));

        string[] boardCsFiles = boardCsSources
            .Distinct(OperatingSystem.IsWindows() ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal)
            .OrderBy(p => Path.GetRelativePath(boardRoot, p).Replace('\\', '/'), StringComparer.Ordinal)
            .ToArray();

        var boardType = GetOrLoadBoardType(boardRoot, boardManifest, boardCsFiles, socAssembly, socDllPath);

        var definition = (IBoardDefinition)(Activator.CreateInstance(boardType)
            ?? throw new InvalidDataException($"Could not instantiate board definition {boardType.FullName}."));
        var context = new BoardBuildContext(
            ConfigName: configName,
            AuthorFile: authorRel.Replace('\\', '/'),
            BoardHeader: boardHeader,
            LinkerScript: linkerScript,
            Project: project);
        var hardware = definition.BuildHardware(context);
        hardware.Validate();
        return hardware;
    }

    private static (Assembly Assembly, string DllPath) GetOrLoadSocAssembly(
        string socRoot, string socManifest, string socTreeDir, string socHostDir)
    {
        if (TryHitSocStat(socRoot, socManifest, out string fastSocHash, out string fastSocDll))
        {
            return LoadedSocAssemblies.GetOrAdd(fastSocHash, _ =>
            {
                var asm = AssemblyLoadContext.Default.LoadFromAssemblyPath(Path.GetFullPath(fastSocDll));
                SocByAssemblySimpleName[asm.GetName().Name!] = asm;
                return (asm, fastSocDll);
            });
        }

        var cmp = OperatingSystem.IsWindows() ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal;
        string[] socCsFiles = CollectFiles(socTreeDir, "*.cs")
            .Concat(CollectFiles(socHostDir, "*.cs", excludeSubdir: "tools"))
            .Distinct(cmp)
            .OrderBy(p => Path.GetRelativePath(socRoot, p).Replace('\\', '/'), StringComparer.Ordinal)
            .ToArray();

        string[] socResourceFiles = CollectFiles(socTreeDir, "*.xml")
            .Concat(CollectFiles(socHostDir, "*.in", excludeSubdir: "tools"))
            .Distinct(cmp)
            .OrderBy(p => Path.GetFileName(p), StringComparer.Ordinal)
            .ToArray();

        using var sha = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
        AppendText(sha, "CSConfig.SocHost.v3");
        AppendText(sha, typeof(IPlatformHardware).Assembly.ManifestModule.ModuleVersionId.ToString("N"));
        AppendFile(sha, "module.json", socManifest);
        foreach (string f in socCsFiles)
            AppendFile(sha, Path.GetRelativePath(socRoot, f).Replace('\\', '/'), f);
        foreach (string r in socResourceFiles)
            AppendFile(sha, "res:" + Path.GetFileName(r), r);
        string socHash = Convert.ToHexStringLower(sha.GetHashAndReset());

        var result = LoadedSocAssemblies.GetOrAdd(socHash, hash =>
        {
            string dllPath = CSConfigCache.GetOrBuildDll("soc", hash, peStream =>
            {
                var trees = new SyntaxTree[socCsFiles.Length];
                Parallel.For(0, socCsFiles.Length, i =>
                {
                    string file = socCsFiles[i];
                    string text = File.ReadAllText(file, Encoding.UTF8);
                    trees[i] = CSharpSyntaxTree.ParseText(
                        SourceText.From(text, Encoding.UTF8),
                        RoslynCompiler.ParseOptions,
                        path: file);
                });

                var resources = socResourceFiles.Select(r =>
                {
                    byte[] bytes = File.ReadAllBytes(r);
                    return new ResourceDescription(
                        Path.GetFileName(r),
                        () => new MemoryStream(bytes, writable: false),
                        isPublic: true);
                }).ToArray();

                RoslynCompiler.EmitAssembly($"SocHost_{hash[..12]}", trees, null, resources, peStream);
            }, enableReadyToRun: true);

            var asm = AssemblyLoadContext.Default.LoadFromAssemblyPath(Path.GetFullPath(dllPath));
            SocByAssemblySimpleName[asm.GetName().Name!] = asm;
            return (asm, dllPath);
        });

        WriteSocStat(socRoot, socManifest, [socTreeDir, socHostDir], socCsFiles, socResourceFiles, socHash);
        return result;
    }

    private static string ComputeSocStatPath(string socRoot, string socManifest)
    {
        using var sha = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
        AppendText(sha, "CSConfig.SocStat.v2");
        AppendText(sha, typeof(IPlatformHardware).Assembly.ManifestModule.ModuleVersionId.ToString("N"));
        AppendText(sha, Path.GetFullPath(socRoot));
        AppendText(sha, Path.GetFullPath(socManifest));
        string key = Convert.ToHexStringLower(sha.GetHashAndReset());
        return Path.Combine(CSConfigCache.Root, "soc", "stat-" + key + ".txt");
    }

    private static bool TryHitSocStat(string socRoot, string socManifest, out string socHash, out string dllPath)
    {
        socHash = "";
        dllPath = "";
        try
        {
            string statPath = ComputeSocStatPath(socRoot, socManifest);
            if (!File.Exists(statPath)) return false;
            string[] lines = File.ReadAllLines(statPath, Encoding.UTF8);
            if (lines.Length < 2 || lines[0].Length == 0) return false;
            socHash = lines[0];
            dllPath = Path.Combine(CSConfigCache.Root, "soc", socHash + ".dll");
            if (!File.Exists(dllPath)) return false;
            for (int i = 1; i < lines.Length; i++)
            {
                string[] parts = lines[i].Split('|');
                if (parts[0] == "DIR" && parts.Length == 3)
                {
                    if (!Directory.Exists(parts[1]) ||
                        Directory.GetLastWriteTimeUtc(parts[1]).Ticks != long.Parse(parts[2], System.Globalization.CultureInfo.InvariantCulture))
                        return false;
                }
                else if (parts[0] == "FILE" && parts.Length == 4)
                {
                    var fi = new FileInfo(parts[1]);
                    if (!fi.Exists ||
                        fi.Length != long.Parse(parts[2], System.Globalization.CultureInfo.InvariantCulture) ||
                        fi.LastWriteTimeUtc.Ticks != long.Parse(parts[3], System.Globalization.CultureInfo.InvariantCulture))
                        return false;
                }
                else return false;
            }
            return true;
        }
        catch { return false; }
    }

    private static void WriteSocStat(
        string socRoot, string socManifest, string[] rootDirs, string[] csFiles, string[] resFiles, string socHash)
    {
        try
        {
            string statPath = ComputeSocStatPath(socRoot, socManifest);
            Directory.CreateDirectory(Path.GetDirectoryName(statPath)!);
            var sb = new StringBuilder();
            sb.Append(socHash).Append('\n');
            foreach (string rootDir in rootDirs.Where(Directory.Exists))
            {
                sb.Append("DIR|").Append(rootDir).Append('|').Append(Directory.GetLastWriteTimeUtc(rootDir).Ticks).Append('\n');
                foreach (string sub in Directory.EnumerateDirectories(rootDir, "*", SearchOption.AllDirectories))
                {
                    string name = Path.GetFileName(sub);
                    if (name.Equals("bin", StringComparison.OrdinalIgnoreCase) ||
                        name.Equals("obj", StringComparison.OrdinalIgnoreCase) ||
                        name.Equals("tools", StringComparison.OrdinalIgnoreCase))
                        continue;
                    sb.Append("DIR|").Append(sub).Append('|').Append(Directory.GetLastWriteTimeUtc(sub).Ticks).Append('\n');
                }
            }
            foreach (string f in new[] { socManifest }.Concat(csFiles).Concat(resFiles))
            {
                var fi = new FileInfo(f);
                sb.Append("FILE|").Append(fi.FullName).Append('|').Append(fi.Length).Append('|').Append(fi.LastWriteTimeUtc.Ticks).Append('\n');
            }
            string tmp = statPath + "." + Guid.NewGuid().ToString("N") + ".tmp";
            File.WriteAllText(tmp, sb.ToString(), new UTF8Encoding(false));
            File.Move(tmp, statPath, overwrite: true);
        }
        catch { }
    }

    private static Type GetOrLoadBoardType(
        string boardRoot, string boardManifest, string[] boardCsFiles, Assembly socAssembly, string socDllPath)
    {
        using var sha = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
        AppendText(sha, "CSConfig.BoardAuthor.v1");
        AppendText(sha, typeof(IPlatformHardware).Assembly.ManifestModule.ModuleVersionId.ToString("N"));
        AppendText(sha, socAssembly.ManifestModule.ModuleVersionId.ToString("N"));
        AppendFile(sha, "module.json", boardManifest);
        foreach (string f in boardCsFiles)
            AppendFile(sha, Path.GetRelativePath(boardRoot, f).Replace('\\', '/'), f);
        string boardHash = Convert.ToHexStringLower(sha.GetHashAndReset());

        return LoadedBoardTypes.GetOrAdd(boardHash, hash =>
        {
            string dllPath = CSConfigCache.GetOrBuildDll("board", hash, peStream =>
            {
                var trees = boardCsFiles.Select(file =>
                {
                    string text = File.ReadAllText(file, Encoding.UTF8);
                    return CSharpSyntaxTree.ParseText(
                        SourceText.From(text, Encoding.UTF8),
                        RoslynCompiler.ParseOptions,
                        path: file);
                }).ToArray();

                var socRef = MetadataReference.CreateFromFile(socDllPath);
                RoslynCompiler.EmitAssembly($"BoardAuthor_{hash[..12]}", trees, [socRef], null, peStream);
            });

            SocByAssemblySimpleName[socAssembly.GetName().Name!] = socAssembly;
            var assembly = AssemblyLoadContext.Default.LoadFromAssemblyPath(Path.GetFullPath(dllPath));
            var candidates = assembly.GetTypes()
                .Where(t => !t.IsAbstract && !t.IsInterface && typeof(IBoardDefinition).IsAssignableFrom(t))
                .ToArray();
            if (candidates.Length != 1)
                throw new InvalidDataException(
                    $"Expected exactly one IBoardDefinition in board DeviceTree assembly, found {candidates.Length}.");
            return candidates[0];
        });
    }

    private static IEnumerable<string> CollectFiles(string directory, string pattern, string? excludeSubdir = null)
    {
        if (!Directory.Exists(directory)) yield break;
        string? excludedPrefix = excludeSubdir == null
            ? null
            : Path.GetFullPath(Path.Combine(directory, excludeSubdir)) + Path.DirectorySeparatorChar;
        var cmp = OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal;
        foreach (string file in Directory.EnumerateFiles(directory, pattern, SearchOption.AllDirectories))
        {
            string full = Path.GetFullPath(file);
            if (excludedPrefix != null && full.StartsWith(excludedPrefix, cmp)) continue;
            string rel = Path.GetRelativePath(directory, full);
            var segments = rel.Split(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
            if (segments.Any(s => s.Equals("bin", StringComparison.OrdinalIgnoreCase) ||
                                  s.Equals("obj", StringComparison.OrdinalIgnoreCase)))
                continue;
            yield return full;
        }
    }

    private static void AppendText(IncrementalHash sha, string text)
    {
        sha.AppendData(Encoding.UTF8.GetBytes(text));
        sha.AppendData([0]);
    }

    private static void AppendFile(IncrementalHash sha, string label, string file)
    {
        AppendText(sha, label);
        sha.AppendData(SHA256.HashData(File.ReadAllBytes(file)));
    }
}
