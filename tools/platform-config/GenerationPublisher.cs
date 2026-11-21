using System.Text;
using System.Text.Json;

namespace Nuttx.PlatformConfig.Compiler;

internal sealed record CurrentBaseline(string? ManifestPath, string? Token);
internal sealed record GenerationReceipt(string AbsoluteGenerationDir,
    string GenerationId, string? ExpectedCurrentToken);
internal sealed class FinalLinkMapProof
{
    // Only the final ELF/map verifier may gain a construction path. Until it
    // exists, Commit cannot be called with a provisional P5 count.
    private FinalLinkMapProof(string absoluteGenerationDir, string elfPath,
        string mapPath, ulong internalCriticalBytes, ulong budgetBytes)
    {
        AbsoluteGenerationDir = absoluteGenerationDir;
        ElfPath = elfPath;
        MapPath = mapPath;
        InternalCriticalBytes = internalCriticalBytes;
        BudgetBytes = budgetBytes;
    }

    internal string AbsoluteGenerationDir { get; }
    internal string ElfPath { get; }
    internal string MapPath { get; }
    internal ulong InternalCriticalBytes { get; }
    internal ulong BudgetBytes { get; }
}

internal sealed class GenerationPublisher
{
    private static readonly string[] Required = ["platform-description.c", "platform.dtb",
        "platform-bsp-bindings.c", "source-map.json",
        "configuration-manifest.json", "capability-reference.json",
        "generated/typed/product_profile.h", "generated/typed/product_profile.c"];
    private readonly string root;

    internal GenerationPublisher(string outputRoot)
    {
        root = Path.GetFullPath(outputRoot);
        Directory.CreateDirectory(root);
    }

    internal CurrentBaseline ReadBaseline()
    {
        using var locked = AcquireLock();
        return ReadBaselineLocked();
    }

    private CurrentBaseline ReadBaselineLocked()
    {
        var currentPath = Path.Combine(root, "CURRENT");
        if (!File.Exists(currentPath)) return new(null, null);
        var generation = File.ReadAllText(currentPath, Encoding.UTF8).Trim();
        if (generation.Length == 0 || generation.IndexOfAny(['/', '\\']) >= 0 ||
            generation is "." or "..") throw new InvalidDataException("OSCFG_OUTPUT_COMMIT: invalid CURRENT");
        var manifest = Path.Combine(root, "generations", generation, "configuration-manifest.json");
        if (!File.Exists(manifest)) throw new InvalidDataException("OSCFG_OUTPUT_COMMIT: incomplete CURRENT");
        return new(manifest, generation);
    }

    internal GenerationReceipt Stage(IReadOnlyDictionary<string, byte[]> files,
        CurrentBaseline baseline)
    {
        ArgumentNullException.ThrowIfNull(baseline);
        foreach (var file in Required)
            if (!files.ContainsKey(file)) throw new InvalidDataException($"OSCFG_OUTPUT_COMMIT: missing {file}");
        foreach (var name in files.Keys)
            if (Path.IsPathRooted(name) || name.Contains('\\') ||
                name.Split('/').Any(part => part.Length == 0 || part is "." or "..") ||
                name.Contains(':'))
                throw new InvalidDataException("OSCFG_OUTPUT_COMMIT: invalid generated filename");

        var generations = Path.Combine(root, "generations");
        Directory.CreateDirectory(generations);
        var generation = Guid.NewGuid().ToString("N");
        var staging = Path.Combine(root, ".staging-" + generation);
        var final = Path.Combine(generations, generation);
        Directory.CreateDirectory(staging);
        foreach (var (name, data) in files)
        {
            var path = Path.Combine(staging, name.Replace('/', Path.DirectorySeparatorChar));
            Directory.CreateDirectory(Path.GetDirectoryName(path)!);
            using var output = new FileStream(path, FileMode.CreateNew,
                FileAccess.Write, FileShare.None);
            output.Write(data);
            output.Flush(true);
        }
        foreach (var name in Required)
            if (!File.Exists(Path.Combine(staging, name.Replace('/', Path.DirectorySeparatorChar))))
                throw new InvalidDataException($"OSCFG_OUTPUT_COMMIT: staged {name} vanished");
        var receipt = new GenerationReceipt(final, generation,
            baseline.Token);
        using (var output = new FileStream(Path.Combine(staging,
                   "generation-receipt.json"), FileMode.CreateNew,
                   FileAccess.Write, FileShare.None))
        {
            JsonSerializer.Serialize(output, new
            {
                formatVersion = 1,
                absoluteGenerationDir = receipt.AbsoluteGenerationDir,
                generationId = receipt.GenerationId,
                expectedCurrentToken = receipt.ExpectedCurrentToken
            });
            output.Flush(true);
        }
        Directory.Move(staging, final);
        return receipt;
    }

    internal string Commit(GenerationReceipt receipt, FinalLinkMapProof proof)
    {
        using var locked = AcquireLock();
        var current = ReadBaselineLocked();
        if (current.Token != receipt.ExpectedCurrentToken)
            throw new InvalidDataException("OSCFG_OUTPUT_COMMIT: CURRENT changed since P3 identity baseline");
        var expectedDir = Path.Combine(root, "generations", receipt.GenerationId);
        if (!Path.GetFullPath(receipt.AbsoluteGenerationDir).Equals(
                Path.GetFullPath(expectedDir), StringComparison.OrdinalIgnoreCase) ||
            !Directory.Exists(expectedDir) ||
            !Path.GetFullPath(proof.AbsoluteGenerationDir).Equals(
                Path.GetFullPath(expectedDir), StringComparison.OrdinalIgnoreCase) ||
            proof.InternalCriticalBytes > proof.BudgetBytes ||
            !File.Exists(proof.ElfPath) || !File.Exists(proof.MapPath))
            throw new InvalidDataException("OSCFG_OUTPUT_COMMIT: final same-generation link gate is incomplete");
        foreach (var name in Required)
            if (!File.Exists(Path.Combine(expectedDir,
                    name.Replace('/', Path.DirectorySeparatorChar))))
                throw new InvalidDataException($"OSCFG_OUTPUT_COMMIT: generation lost {name}");
        using (var receiptFile = JsonDocument.Parse(File.ReadAllBytes(
                   Path.Combine(expectedDir, "generation-receipt.json"))))
        {
            var saved = receiptFile.RootElement;
            if (saved.GetProperty("generationId").GetString() != receipt.GenerationId ||
                saved.GetProperty("absoluteGenerationDir").GetString() !=
                    receipt.AbsoluteGenerationDir ||
                (saved.GetProperty("expectedCurrentToken").ValueKind ==
                    JsonValueKind.Null ? null :
                    saved.GetProperty("expectedCurrentToken").GetString()) !=
                    receipt.ExpectedCurrentToken)
                throw new InvalidDataException("OSCFG_OUTPUT_COMMIT: staged receipt differs");
        }
        var pending = Path.Combine(root, "CURRENT.pending");
        using (var output = new FileStream(pending, FileMode.Create, FileAccess.Write, FileShare.None))
        {
            var data = new UTF8Encoding(false).GetBytes(receipt.GenerationId + "\n");
            output.Write(data);
            output.Flush(true);
        }
        var currentPath = Path.Combine(root, "CURRENT");
        if (File.Exists(currentPath)) File.Replace(pending, currentPath, null);
        else File.Move(pending, currentPath);
        return expectedDir;
    }

    private FileStream AcquireLock() => new(Path.Combine(root, ".publish.lock"),
        FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.None);

}
