namespace Nuttx.PlatformConfig.Compiler;

internal sealed record IdentityBaseline(IdentityHistory? History,
    string? SourcePath, CurrentBaseline Current);

internal static class IdentityBaselineResolver
{
    internal static IdentityBaseline Read(HostRunOptions options,
        GenerationPublisher publisher)
    {
        // Read CURRENT and its expected token at one publication-lock point,
        // even when an explicit identity source takes precedence for IDs.
        var current = publisher.ReadBaseline();
        var source = options.IdentityBasePath ?? current.ManifestPath;
        return new(source is null ? null : IdentityAllocator.Read(source),
            source, current);
    }
}
