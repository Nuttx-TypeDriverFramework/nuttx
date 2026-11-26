using System.Numerics;
using System.Xml.Linq;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;

namespace CSConfig.Runtime;

internal static class RoslynCompiler
{
    public static readonly CSharpParseOptions ParseOptions =
        new(LanguageVersion.Preview, DocumentationMode.None);

    public static readonly SyntaxTree GlobalUsingsTree = CSharpSyntaxTree.ParseText(
        "global using System;\n" +
        "global using System.Collections.Generic;\n" +
        "global using System.IO;\n" +
        "global using System.Linq;\n" +
        "global using System.Threading;\n" +
        "global using System.Threading.Tasks;\n",
        options: ParseOptions,
        path: "__GlobalUsings.g.cs");

    private static readonly Lazy<PortableExecutableReference[]> CachedBaseReferences = new(() =>
    {
        var cmp = OperatingSystem.IsWindows() ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal;
        string tpa = (string?)AppContext.GetData("TRUSTED_PLATFORM_ASSEMBLIES") ?? "";
        var paths = tpa.Split(Path.PathSeparator, StringSplitOptions.RemoveEmptyEntries)
            .Append(typeof(IMenu).Assembly.Location)
            .Append(typeof(BigInteger).Assembly.Location)
            .Append(typeof(XDocument).Assembly.Location)
            .Where(p => !string.IsNullOrWhiteSpace(p) && File.Exists(p))
            .Select(Path.GetFullPath)
            .Distinct(cmp)
            .OrderBy(p => p, StringComparer.Ordinal)
            .ToArray();
        return paths.Select(p => MetadataReference.CreateFromFile(p)).ToArray();
    });

    public static IReadOnlyList<PortableExecutableReference> BaseReferences => CachedBaseReferences.Value;

    public static CSharpCompilation CreateCompilation(
        string assemblyName,
        IEnumerable<SyntaxTree> syntaxTrees,
        IEnumerable<MetadataReference>? extraReferences = null,
        OptimizationLevel optimizationLevel = OptimizationLevel.Release)
    {
        IEnumerable<MetadataReference> refs = extraReferences == null
            ? BaseReferences
            : BaseReferences.Concat(extraReferences);

        var options = new CSharpCompilationOptions(
            OutputKind.DynamicallyLinkedLibrary,
            optimizationLevel: optimizationLevel,
            nullableContextOptions: NullableContextOptions.Enable,
            deterministic: true,
            concurrentBuild: true);

        return CSharpCompilation.Create(
            assemblyName,
            syntaxTrees.Append(GlobalUsingsTree),
            refs,
            options);
    }

    public static void EmitAssembly(
        string assemblyName,
        IReadOnlyList<SyntaxTree> syntaxTrees,
        IEnumerable<MetadataReference>? extraReferences,
        IEnumerable<ResourceDescription>? manifestResources,
        Stream peStream,
        Func<string, string>? mapDiagnosticPath = null)
    {
        var compilation = CreateCompilation(assemblyName, syntaxTrees, extraReferences, OptimizationLevel.Release);
        var emitResult = compilation.Emit(peStream, manifestResources: manifestResources);
        if (!emitResult.Success)
        {
            var errors = emitResult.Diagnostics
                .Where(d => d.Severity == DiagnosticSeverity.Error)
                .Select(d => FormatDiagnostic(d, mapDiagnosticPath))
                .ToArray();
            throw new InvalidDataException(string.Join(Environment.NewLine, errors));
        }
    }

    private static string FormatDiagnostic(Diagnostic diagnostic, Func<string, string>? mapPath)
    {
        if (diagnostic.Location == Location.None)
            return $"{diagnostic.Id}: {diagnostic.GetMessage()}";

        var span = diagnostic.Location.GetMappedLineSpan();
        string path = mapPath != null ? mapPath(span.Path) : span.Path;
        int line = span.StartLinePosition.Line + 1;
        int col = span.StartLinePosition.Character + 1;
        return $"{path}({line},{col}): error {diagnostic.Id}: {diagnostic.GetMessage()}";
    }
}
