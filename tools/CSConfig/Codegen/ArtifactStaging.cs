using System.Diagnostics;
using System.Text;
using CSConfig.Hardware;

namespace CSConfig.Codegen;

public static class ArtifactStaging
{
    private static readonly UTF8Encoding Utf8NoBom = new(encoderShouldEmitUTF8Identifier: false);
    private static readonly TimeSpan LockTimeout = TimeSpan.FromMinutes(2);

    [ThreadStatic]
    private static Dictionary<string, ReentrantLockEntry>? t_heldLocks;

    private sealed class ReentrantLockEntry(FileStream stream)
    {
        public FileStream Stream { get; } = stream;
        public int Depth = 1;
    }

    private sealed class ReentrantLockHandle(string canonicalKey, ReentrantLockEntry entry) : IDisposable
    {
        private int disposed;

        public void Dispose()
        {
            if (Interlocked.Exchange(ref disposed, 1) != 0)
                return;

            int remaining = Interlocked.Decrement(ref entry.Depth);
            if (remaining <= 0)
            {
                var map = t_heldLocks;
                if (map != null && map.TryGetValue(canonicalKey, out var current) && ReferenceEquals(current, entry))
                    map.Remove(canonicalKey);
                entry.Stream.Dispose();
            }
        }
    }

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
            TryDeleteFile(temporary);
        }
    }

    public static bool WriteIfChanged(string filePath, string utf8Content)
    {
        ArgumentNullException.ThrowIfNull(utf8Content);
        return WriteIfChanged(filePath, Utf8NoBom.GetBytes(utf8Content));
    }

    public static string ResolveLockFilePath(string targetDirectory, string? lockFilePath = null)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(targetDirectory);

        string published = Path.GetFullPath(targetDirectory)
            .TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
        string dirName = Path.GetFileName(published);
        if (string.IsNullOrEmpty(dirName))
            throw new ArgumentException("Target directory must have a directory name.", nameof(targetDirectory));

        string parent = Path.GetDirectoryName(published)
            ?? throw new ArgumentException("Target directory must have a parent directory.", nameof(targetDirectory));

        return string.IsNullOrWhiteSpace(lockFilePath)
            ? Path.Combine(parent, $".{dirName}-publish.lock")
            : Path.GetFullPath(lockFilePath);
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

        string resolvedLock = ResolveLockFilePath(published, lockFilePath);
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
                TryRetire(published);
            throw;
        }
        finally
        {
            TryDeleteDirectory(staging);
        }
    }

    public static void InvalidateDirectory(string targetDirectory, string? lockFilePath = null)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(targetDirectory);

        string published = Path.GetFullPath(targetDirectory)
            .TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
        string dirName = Path.GetFileName(published);
        string? parent = Path.GetDirectoryName(published);
        if (string.IsNullOrEmpty(parent) || string.IsNullOrEmpty(dirName))
            return;

        string resolvedLock = ResolveLockFilePath(published, lockFilePath);

        if (!Directory.Exists(published) && !File.Exists(resolvedLock))
            return;

        if (Path.GetDirectoryName(resolvedLock) is { Length: > 0 } lockDir && !Directory.Exists(lockDir))
            Directory.CreateDirectory(lockDir);

        using var publishLock = Lock(resolvedLock);
        try
        {
            Retire(published);
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            CleanupUnlockedEntries(published);
            if (Directory.Exists(published))
                throw;
        }
    }

    public static IDisposable AcquireLock(string lockPath)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(lockPath);
        return Lock(lockPath);
    }

    private static IDisposable Lock(string lockPath)
    {
        string canonicalPath = Path.GetFullPath(lockPath);
        var map = t_heldLocks ??= new Dictionary<string, ReentrantLockEntry>(
            OperatingSystem.IsWindows() ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal);
        if (map.TryGetValue(canonicalPath, out var existing))
        {
            if (Volatile.Read(ref existing.Depth) > 0)
            {
                Interlocked.Increment(ref existing.Depth);
                return new ReentrantLockHandle(canonicalPath, existing);
            }
            map.Remove(canonicalPath);
        }

        var sw = Stopwatch.StartNew();
        while (true)
        {
            try
            {
                var stream = new FileStream(canonicalPath, FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.None);
                var entry = new ReentrantLockEntry(stream);
                map[canonicalPath] = entry;
                return new ReentrantLockHandle(canonicalPath, entry);
            }
            catch (IOException ex) when (FileLockPolicy.IsLockContention(ex) && sw.Elapsed < LockTimeout)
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
        TryDeleteDirectory(retired);
    }

    private static void TryRetire(string published)
    {
        try
        {
            Retire(published);
            return;
        }
        catch (IOException)
        {
        }
        catch (UnauthorizedAccessException)
        {
        }

        // Best-effort cleanup when a file inside published is held exclusively open:
        // remove unlocked sibling files without ever masking the primary exception.
        CleanupUnlockedEntries(published);
    }

    private static void CleanupUnlockedEntries(string directory)
    {
        try
        {
            if (!Directory.Exists(directory))
                return;
            foreach (string subDir in Directory.GetDirectories(directory))
                CleanupUnlockedEntries(subDir);
            foreach (string file in Directory.GetFiles(directory))
                TryDeleteFile(file);
            TryDeleteDirectory(directory);
        }
        catch (IOException)
        {
        }
        catch (UnauthorizedAccessException)
        {
        }
    }

    private static void TryDeleteFile(string path)
    {
        try
        {
            if (File.Exists(path))
                File.Delete(path);
        }
        catch (IOException)
        {
        }
        catch (UnauthorizedAccessException)
        {
        }
    }

    private static void TryDeleteDirectory(string path)
    {
        try
        {
            if (Directory.Exists(path))
                Directory.Delete(path, recursive: true);
        }
        catch (IOException)
        {
        }
        catch (UnauthorizedAccessException)
        {
        }
    }
}
