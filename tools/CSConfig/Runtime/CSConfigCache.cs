using System.Diagnostics;
using System.Runtime.InteropServices;

namespace CSConfig.Runtime;

internal static class CSConfigCache
{
    public static string? ActiveWorkspaceCacheDir { get; set; }
    public static string Root => ResolveRoot();

    private static readonly Lazy<(string? Crossgen2Exe, string SharedNetCoreDir)> LocalR2R = new(DiscoverLocalCrossgen2);

    public static string ResolveRoot()
    {
        string? env = Environment.GetEnvironmentVariable("CSCONFIG_CACHE_DIR");
        if (!string.IsNullOrWhiteSpace(env))
            return Path.GetFullPath(env);

        string baseDir = AppContext.BaseDirectory;
        if (!string.IsNullOrWhiteSpace(baseDir))
        {
            string hostRoot = Path.GetFullPath(Path.Combine(baseDir, "..", "..", ".."));
            if (File.Exists(Path.Combine(hostRoot, "stamp.ok")))
                return Path.GetFullPath(Path.Combine(hostRoot, "..", "cache"));
        }

        if (!string.IsNullOrWhiteSpace(ActiveWorkspaceCacheDir))
            return Path.GetFullPath(ActiveWorkspaceCacheDir);

        if (!string.IsNullOrWhiteSpace(baseDir))
        {
            string hostRoot = Path.GetFullPath(Path.Combine(baseDir, "..", "..", ".."));
            bool isSourceProjectDir = Directory.Exists(hostRoot) &&
                Directory.EnumerateFiles(hostRoot, "*.csproj").Any();
            if (!isSourceProjectDir && Directory.Exists(Path.Combine(hostRoot, "obj")))
                return Path.Combine(hostRoot, "cache");
            if (!isSourceProjectDir)
                return Path.Combine(baseDir, ".csconfig-cache");
        }

        return Path.Combine(Path.GetTempPath(), "csconfig-standalone-cache");
    }

    public static string GetOrBuildDll(
        string category,
        string sha256,
        Action<Stream> emitPeStream,
        bool enableReadyToRun = false,
        IEnumerable<string>? extraR2RReferences = null)
    {
        string dir = Path.Combine(Root, category);
        string dllPath = Path.Combine(dir, sha256 + ".dll");
        if (File.Exists(dllPath))
            return dllPath;

        Directory.CreateDirectory(dir);
        string lockPath = Path.Combine(dir, "." + sha256 + ".lock");
        using var lockStream = AcquireFileLock(lockPath);

        if (File.Exists(dllPath))
            return dllPath;

        using var ms = new MemoryStream();
        emitPeStream(ms);

        string tmpIlPath = dllPath + "." + Guid.NewGuid().ToString("N") + ".il.dll";
        string tmpR2RPath = dllPath + "." + Guid.NewGuid().ToString("N") + ".r2r.dll";
        try
        {
            using (var file = new FileStream(tmpIlPath, FileMode.CreateNew, FileAccess.Write, FileShare.None))
            {
                ms.Position = 0;
                ms.CopyTo(file);
                file.Flush();
            }

            string publishSource = tmpIlPath;
            if (enableReadyToRun && TryCompileReadyToRun(tmpIlPath, tmpR2RPath, extraR2RReferences))
                publishSource = tmpR2RPath;

            File.Move(publishSource, dllPath, overwrite: true);
        }
        finally
        {
            TryDelete(tmpIlPath);
            TryDelete(tmpR2RPath);
        }

        return dllPath;
    }

    private static bool TryCompileReadyToRun(string ilPath, string outPath, IEnumerable<string>? extraReferences)
    {
        var (crossgen2, sharedFxDir) = LocalR2R.Value;
        if (crossgen2 == null || !Directory.Exists(sharedFxDir))
            return false;

        string runtimeDll = typeof(IMenu).Assembly.Location;
        if (string.IsNullOrWhiteSpace(runtimeDll) || !File.Exists(runtimeDll))
            return false;

        try
        {
            var psi = new ProcessStartInfo(crossgen2)
            {
                UseShellExecute = false,
                CreateNoWindow = true,
                RedirectStandardOutput = true,
                RedirectStandardError = true
            };
            psi.ArgumentList.Add(ilPath);
            psi.ArgumentList.Add("-O");
            psi.ArgumentList.Add("--compilebubblegenerics");
            psi.ArgumentList.Add("-o");
            psi.ArgumentList.Add(outPath);
            psi.ArgumentList.Add("-r");
            psi.ArgumentList.Add(runtimeDll);
            psi.ArgumentList.Add("-r");
            psi.ArgumentList.Add(Path.Combine(sharedFxDir, "*.dll"));
            if (extraReferences != null)
            {
                foreach (string extra in extraReferences)
                {
                    if (!string.IsNullOrWhiteSpace(extra) && File.Exists(extra))
                    {
                        psi.ArgumentList.Add("-r");
                        psi.ArgumentList.Add(extra);
                    }
                }
            }

            using var proc = Process.Start(psi);
            if (proc == null) return false;
            _ = proc.StandardOutput.ReadToEndAsync();
            _ = proc.StandardError.ReadToEndAsync();
            proc.WaitForExit();
            return proc.ExitCode == 0 && File.Exists(outPath);
        }
        catch
        {
            return false;
        }
    }

    private static (string? Crossgen2Exe, string SharedNetCoreDir) DiscoverLocalCrossgen2()
    {
        try
        {
            string sharedFxDir = Path.GetDirectoryName(typeof(object).Assembly.Location) ?? "";
            string fxVersion = Path.GetFileName(sharedFxDir);
            string rid = RuntimeInformation.ProcessArchitecture switch
            {
                Architecture.X64 when OperatingSystem.IsWindows() => "win-x64",
                Architecture.Arm64 when OperatingSystem.IsWindows() => "win-arm64",
                Architecture.X64 when OperatingSystem.IsLinux() => "linux-x64",
                Architecture.Arm64 when OperatingSystem.IsLinux() => "linux-arm64",
                Architecture.X64 when OperatingSystem.IsMacOS() => "osx-x64",
                Architecture.Arm64 when OperatingSystem.IsMacOS() => "osx-arm64",
                _ => ""
            };
            if (rid.Length == 0 || fxVersion.Length == 0)
                return (null, sharedFxDir);

            string exeName = OperatingSystem.IsWindows() ? "crossgen2.exe" : "crossgen2";
            string nugetRoot = Environment.GetEnvironmentVariable("NUGET_PACKAGES")
                ?? Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), ".nuget", "packages");
            string pkgDir = Path.Combine(nugetRoot, "microsoft.netcore.app.crossgen2." + rid);
            if (!Directory.Exists(pkgDir))
                return (null, sharedFxDir);

            string exact = Path.Combine(pkgDir, fxVersion, "tools", exeName);
            if (File.Exists(exact))
                return (exact, sharedFxDir);

            string majorPrefix = fxVersion.Split('.')[0] + ".";
            string? fallback = Directory.GetDirectories(pkgDir)
                .Where(d => Path.GetFileName(d).StartsWith(majorPrefix, StringComparison.Ordinal))
                .OrderByDescending(Path.GetFileName, StringComparer.Ordinal)
                .Select(d => Path.Combine(d, "tools", exeName))
                .FirstOrDefault(File.Exists);
            return (fallback, sharedFxDir);
        }
        catch
        {
            return (null, "");
        }
    }

    private static void TryDelete(string path)
    {
        try { if (File.Exists(path)) File.Delete(path); }
        catch (IOException) { }
        catch (UnauthorizedAccessException) { }
    }

    private static FileStream AcquireFileLock(string lockPath)
    {
        var sw = Stopwatch.StartNew();
        while (true)
        {
            try
            {
                return new FileStream(lockPath, FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.None);
            }
            catch (IOException) when (sw.Elapsed < TimeSpan.FromMinutes(2))
            {
                Thread.Sleep(15);
            }
        }
    }
}
