namespace Nuttx.PlatformConfig.Compiler;

internal sealed record HostRunOptions(bool StageOnly, string Configuration,
    string ProfilePath, string OutputRoot, string SelectedManifestPath,
    string ProductInterfaceManifestPath,
    string ResolvedConfigPath, string TargetAbiLayoutPath,
    string TargetAbiProvenancePath, string TargetAbiExpectedPath,
    string TargetAbiRegistryPath, string TargetCompilerPath,
    string TargetObjcopyPath, string? IdentityBasePath,
    string? DiagnosticsPath, bool EmitDtbArray,
    bool EmitCanonicalJson, bool EmitDts)
{
    private static readonly HashSet<string> Values = ["--configuration",
        "--profile", "--output", "--selected-manifest", "--product-interface-manifest",
        "--resolved-config", "--target-abi-layout",
        "--target-abi-provenance", "--target-abi-expected",
        "--target-abi-registry", "--target-compiler",
        "--target-objcopy", "--identity-base", "--diagnostics"];
    private static readonly HashSet<string> Switches = ["--stage",
        "--emit-dtb-array", "--emit-canonical-json", "--emit-dts"];

    internal static HostRunOptions Parse(string[] args)
    {
        var seen = new Dictionary<string, string>(StringComparer.Ordinal);
        for (var i = 0; i < args.Length; i++)
        {
            var key = args[i];
            if (!Values.Contains(key) && !Switches.Contains(key) ||
                seen.ContainsKey(key))
                throw Bad($"unknown or duplicate argument {key}");
            if (Switches.Contains(key)) seen.Add(key, "");
            else
            {
                if (++i == args.Length || args[i].StartsWith("--",
                        StringComparison.Ordinal))
                    throw Bad($"missing value for {key}");
                seen.Add(key, args[i]);
            }
        }
        string Need(string key)
        {
            if (!seen.TryGetValue(key, out var value) || value.Length == 0)
                throw Bad($"missing {key}");
            return value;
        }
        string FilePath(string key)
        {
            var path = Path.GetFullPath(Need(key));
            if (!File.Exists(path)) throw Bad($"missing {key} file {path}");
            return path;
        }
        var configuration = seen.GetValueOrDefault("--configuration", "Release");
        if (configuration is not ("Debug" or "Release"))
            throw Bad("configuration must be Debug or Release");
        var profile = FilePath("--profile");
        var manifest = FilePath("--selected-manifest");
        var interfaceManifest = FilePath("--product-interface-manifest");
        var config = FilePath("--resolved-config");
        var layout = FilePath("--target-abi-layout");
        var provenance = FilePath("--target-abi-provenance");
        var expected = FilePath("--target-abi-expected");
        var registry = FilePath("--target-abi-registry");
        var output = Path.GetFullPath(Need("--output"));
        var identity = seen.TryGetValue("--identity-base", out var source) ?
            Path.GetFullPath(source) : null;
        if (identity is not null && !File.Exists(identity))
            throw Bad("identity-base is missing");
        var diagnostics = seen.TryGetValue("--diagnostics", out var diagnostic) ?
            Path.GetFullPath(diagnostic) : null;
        foreach (var input in new[] { profile, manifest, interfaceManifest, config, layout,
                     provenance, expected, registry, identity })
            if (input is not null && input.Equals(output,
                    StringComparison.OrdinalIgnoreCase))
                throw Bad("output overlaps a read-only input");
        if (diagnostics is not null &&
            (diagnostics.Equals(output, StringComparison.OrdinalIgnoreCase) ||
             diagnostics.StartsWith(output + Path.DirectorySeparatorChar,
                 StringComparison.OrdinalIgnoreCase) ||
             new[] { profile, manifest, interfaceManifest, config, layout, provenance,
                 expected, registry, identity }.Any(input => input is not null &&
                     input.Equals(diagnostics, StringComparison.OrdinalIgnoreCase))))
            throw Bad("diagnostics overlaps input or generation");
        return new(seen.ContainsKey("--stage"), configuration, profile,
            output, manifest, interfaceManifest, config, layout, provenance, expected,
            registry, Need("--target-compiler"), Need("--target-objcopy"),
            identity, diagnostics, seen.ContainsKey("--emit-dtb-array"),
            seen.ContainsKey("--emit-canonical-json"),
            seen.ContainsKey("--emit-dts"));
    }

    private static InvalidDataException Bad(string detail) =>
        new($"OSCFG_ARGUMENT: {detail}");
}
