using System.Diagnostics;
using System.Text;

namespace CSConfig.Codegen;

public static class ArtifactStaging
{
    private static readonly UTF8Encoding Utf8NoBom = new(encoderShouldEmitUTF8Identifier: false);
    private static readonly TimeSpan LockTimeout = TimeSpan.FromMinutes(2);

    public static bool WriteIfChanged(string filePath, ReadOnlySpan<byte> bytes)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(filePath);
        string target = Path.GetFullPath(filePath);
        if (File.Exists(target) && File.ReadAllBytes(target).AsSpan().SequenceEqual(bytes))
            return false;

        if (Path.GetDirectoryName(target) is { Length: > 0 } directory)
            Directory.CreateDirectory(directory);

        string temporary = target + "." + Guid.NewGuid().ToString("N") + ".tmp";
        try
        {
            using (var stream = new FileStream(temporary, FileMode.CreateNew, FileAccess.Write, FileShare.None))
                stream.Write(bytes);
            File.Move(temporary, target, overwrite: true);
            return true;
        }
        finally
        {
            if (File.Exists(temporary))
                File.Delete(temporary);
        }
    }

    public static bool WriteIfChanged(string filePath, string utf8Content)
    {
        ArgumentNullException.ThrowIfNull(utf8Content);
        return WriteIfChanged(filePath, Utf8NoBom.GetBytes(utf8Content));
    }

    public static IReadOnlyList<string> PublishDirectory(
        string targetDirectory,
        Action<string> populateStagingDirectory,
        string? lockFilePath = null,
        bool retireOnFailure = true)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(targetDirectory);
        ArgumentNullException.ThrowIfNull(populateStagingDirectory);

        string published = Path.GetFullPath(targetDirectory)
            .TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
        string dirName = Path.GetFileName(published);
        if (string.IsNullOrEmpty(dirName))
            throw new ArgumentException("Target directory must have a directory name.", nameof(targetDirectory));

        string parent = Path.GetDirectoryName(published)
            ?? throw new ArgumentException("Target directory must have a parent directory.", nameof(targetDirectory));
        Directory.CreateDirectory(parent);

        string resolvedLock = string.IsNullOrWhiteSpace(lockFilePath)
            ? Path.Combine(parent, $".{dirName}-publish.lock")
            : Path.GetFullPath(lockFilePath);
        if (Path.GetDirectoryName(resolvedLock) is { Length: > 0 } lockDir)
            Directory.CreateDirectory(lockDir);

        using var publishLock = Lock(resolvedLock);
        string staging = Path.Combine(parent, $".{dirName}-{Guid.NewGuid():N}");
        try
        {
            Directory.CreateDirectory(staging);
            populateStagingDirectory(staging);

            Directory.CreateDirectory(published);
            var comparer = OperatingSystem.IsWindows() ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal;
            var expectedNames = new HashSet<string>(comparer);
            var publishedFiles = new List<string>();

            foreach (string stagedFile in Directory.GetFiles(staging))
            {
                string fileName = Path.GetFileName(stagedFile);
                expectedNames.Add(fileName);
                string destFile = Path.Combine(published, fileName);
                byte[] newBytes = File.ReadAllBytes(stagedFile);
                if (!File.Exists(destFile) || !File.ReadAllBytes(destFile).AsSpan().SequenceEqual(newBytes))
                    File.Move(stagedFile, destFile, overwrite: true);
                publishedFiles.Add(destFile);
            }

            foreach (string existingFile in Directory.GetFiles(published))
            {
                string fileName = Path.GetFileName(existingFile);
                if (!expectedNames.Contains(fileName))
                    File.Delete(existingFile);
            }

            publishedFiles.Sort(StringComparer.Ordinal);
            return publishedFiles;
        }
        catch
        {
            if (retireOnFailure)
                Retire(published);
            throw;
        }
        finally
        {
            if (Directory.Exists(staging))
                Directory.Delete(staging, recursive: true);
        }
    }

    public static void InvalidateDirectory(string targetDirectory, string? lockFilePath = null)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(targetDirectory);

        string published = Path.GetFullPath(targetDirectory)
            .TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
        string dirName = Path.GetFileName(published);
        string? parent = Path.GetDirectoryName(published);
        if (string.IsNullOrEmpty(parent) || string.IsNullOrEmpty(dirName) || !Directory.Exists(parent))
            return;

        string resolvedLock = string.IsNullOrWhiteSpace(lockFilePath)
            ? Path.Combine(parent, $".{dirName}-publish.lock")
            : Path.GetFullPath(lockFilePath);

        if (!Directory.Exists(published) && !File.Exists(resolvedLock))
            return;

        using var publishLock = Lock(resolvedLock);
        Retire(published);
    }

    private static FileStream Lock(string lockPath)
    {
        var sw = Stopwatch.StartNew();
        while (true)
        {
            try
            {
                return new FileStream(lockPath, FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.None);
            }
            catch (IOException ex) when (ex is not (DirectoryNotFoundException or PathTooLongException or DriveNotFoundException) && sw.Elapsed < LockTimeout)
            {
                Thread.Sleep(15);
            }
        }
    }

    private static void Retire(string published)
    {
        if (!Directory.Exists(published))
            return;
        string retired = published + ".retired-" + Guid.NewGuid().ToString("N");
        Directory.Move(published, retired);
        Directory.Delete(retired, recursive: true);
    }
}
