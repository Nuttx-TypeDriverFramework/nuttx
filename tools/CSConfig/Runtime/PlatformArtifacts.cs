using Nuttx.DeviceTree;

namespace CSConfig.Runtime;

public static class PlatformArtifacts
{
    public static string OutputDirectory(string workspaceDirectory) =>
        Path.Combine(Path.GetFullPath(workspaceDirectory), "generated", "typed");

    public static void Write(string outputDirectory, IPlatformHardware hardware, bool externalDtb,
        bool exportDtb = false, string? externalLocation = null)
    {
        _ = externalLocation;
        string generatedParent = Directory.CreateDirectory(
            Path.Combine(Path.GetFullPath(outputDirectory), "generated")).FullName;
        using var publishLock = Lock(generatedParent);
        string published = Path.Combine(generatedParent, "typed");
        string staging = Path.Combine(generatedParent, ".typed-" + Guid.NewGuid().ToString("N"));
        try
        {
            hardware.Validate();
            _ = hardware.EarlyConsole;
            Directory.CreateDirectory(staging);
            hardware.EmitGeneratedFiles(staging, externalDtb);
            if (externalDtb || exportDtb)
                File.WriteAllBytes(Path.Combine(staging, "board.dtb"), BootRecordEmitter.Dtb(hardware));

            Directory.CreateDirectory(published);
            var expectedNames = new HashSet<string>(OperatingSystem.IsWindows()
                ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal);
            foreach (string stagedFile in Directory.GetFiles(staging))
            {
                string fileName = Path.GetFileName(stagedFile);
                expectedNames.Add(fileName);
                string destFile = Path.Combine(published, fileName);
                byte[] newBytes = File.ReadAllBytes(stagedFile);
                if (File.Exists(destFile) && File.ReadAllBytes(destFile).AsSpan().SequenceEqual(newBytes))
                    continue;
                File.Move(stagedFile, destFile, overwrite: true);
            }

            foreach (string existingFile in Directory.GetFiles(published))
            {
                string fileName = Path.GetFileName(existingFile);
                if (!expectedNames.Contains(fileName))
                    File.Delete(existingFile);
            }
        }
        catch
        {
            Retire(published);
            throw;
        }
        finally
        {
            if (Directory.Exists(staging)) Directory.Delete(staging, true);
        }
    }

    public static void Invalidate(string outputDirectory)
    {
        string generatedParent = Path.Combine(Path.GetFullPath(outputDirectory), "generated");
        if (!Directory.Exists(generatedParent)) return;
        using var publishLock = Lock(generatedParent);
        Retire(Path.Combine(generatedParent, "typed"));
    }

    private static FileStream Lock(string parent) =>
        new(Path.Combine(parent, ".typed-publish.lock"), FileMode.OpenOrCreate,
            FileAccess.ReadWrite, FileShare.None);

    private static void Retire(string published)
    {
        if (!Directory.Exists(published)) return;
        string retired = published + ".retired-" + Guid.NewGuid().ToString("N");
        Directory.Move(published, retired);
        Directory.Delete(retired, true);
    }
}
