using Nuttx.PlatformConfig.Schema;

if (args.Length is not (2 or 3) || args[0] != "--root" ||
    args.Length == 3 && args[2] is not ("--check" or "--source-check"))
{
    Console.Error.WriteLine("OSCFG_ARGUMENT: usage: generator --root <nuttx-root> [--check|--source-check]");
    return 5;
}

var root = Path.GetFullPath(args[1]);
var schemaPath = Path.Combine(root, "tools", "PlatformConfigSchema", "schema", "abi.schema.json");
if (!File.Exists(schemaPath))
{
    Console.Error.WriteLine($"OSCFG_SDK_INCOMPATIBLE: missing schema {schemaPath}");
    return 5;
}
try
{
    var schema = SchemaReader.Read(schemaPath);
    Dictionary<string, string> GenerateOutputs()
    {
        var generated = new Dictionary<string, string>
        {
            [Path.Combine(root, "include", "nuttx", "typed", "types.h")] =
            ProjectionGenerator.GenerateTypes(schema),
            [Path.Combine(root, "include", "nuttx", "typed", "request.h")] =
            ProjectionGenerator.GenerateRequest(schema),
            [Path.Combine(root, "tools", "PlatformConfigSdk", "GeneratedRecords.g.cs")] =
            ProjectionGenerator.GenerateHostRecords(schema),
            [Path.Combine(root, "tools", "PlatformConfigSdk", "GeneratedSourceValues.g.cs")] =
            TargetCatalogGenerator.GenerateSourceValues(schema),
            [Path.Combine(root, "tools", "PlatformConfigSdk", "GeneratedTargetCatalog.g.cs")] =
            TargetCatalogGenerator.GenerateTargetCatalogTypes(schema),
            [Path.Combine(root, "tools", "PlatformConfigSdk", "GeneratedProfileCapacityCatalog.g.cs")] =
            ProfileCapacityGenerator.GenerateHost(schema),
            [Path.Combine(root, "tools", "PlatformConfigSdk", "GeneratedFamilyCapacities.schema.json")] =
            ProfileCapacityGenerator.GenerateInputSchema(schema),
            [Path.Combine(root, "generated", "typed", "profile_capacity.h")] =
            ProfileCapacityGenerator.GeneratePrivateHeader(schema),
            [Path.Combine(root, "generated", "typed", "typed_source_projection.h")] =
            CanonicalCodecGenerator.GenerateHeader(),
            [Path.Combine(root, "generated", "typed", "typed_source_projection.c")] =
            CanonicalCodecGenerator.GenerateSource(schema),
            [Path.Combine(root, "generated", "typed", "core_interface_templates.json")] =
            CoreInterfaceTemplateGenerator.Generate(schema)
        };
        foreach (var header in schema.Headers)
            generated.Add(Path.Combine(root, header.Path.Replace('/', Path.DirectorySeparatorChar)),
                ProjectionGenerator.GenerateHeader(schema, header));
        return generated;
    }
    var outputs = GenerateOutputs();
    if (args.Length == 3 && args[2] == "--source-check")
    {
        var second = GenerateOutputs();
        if (outputs.Count != second.Count || outputs.Any(item =>
            !second.TryGetValue(item.Key, out var content) || content != item.Value))
            throw new InvalidDataException("OSCFG_SCHEMA_VERSION: nondeterministic source generation");
        foreach (var (path, content) in outputs.OrderBy(item => item.Key, StringComparer.Ordinal))
        {
            var bytes = System.Text.Encoding.UTF8.GetBytes(content);
            var hash = Convert.ToHexString(System.Security.Cryptography.SHA256.HashData(bytes));
            Console.WriteLine($"{hash}  {Path.GetRelativePath(root, path).Replace('\\', '/')}");
        }
        return 0;
    }
    foreach (var (path, content) in outputs)
    {
        if (args.Length == 3)
        {
            if (!File.Exists(path) || File.ReadAllText(path) != content)
                throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: stale generated file {path}");
        }
        else
        {
            Directory.CreateDirectory(Path.GetDirectoryName(path)!);
            File.WriteAllText(path, content, new System.Text.UTF8Encoding(false));
        }
    }
    return 0;
}
catch (InvalidDataException error)
{
    Console.Error.WriteLine(error.Message);
    return 3;
}
catch (Exception error) when (error is IOException or UnauthorizedAccessException)
{
    Console.Error.WriteLine($"OSCFG_OUTPUT_COMMIT: {error.Message}");
    return 4;
}
