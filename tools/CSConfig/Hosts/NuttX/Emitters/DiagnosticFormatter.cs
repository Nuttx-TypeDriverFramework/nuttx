using System.Reflection;
using System.Text.RegularExpressions;
using CSConfig.Hardware;

namespace CSConfig.NuttX;

internal static class DiagnosticFormatter
{
    private static readonly Regex FormattedDiagRegex = new(
        @"^(?<file>(?:[A-Za-z]:)?[^:\r\n]+):(?<member>[^:\s]+)\s+(?<cat>OSCFG_[A-Z0-9_]+):\s*(?<desc>.+)$",
        RegexOptions.CultureInvariant);
    private static readonly Regex LeadingOscfgRegex = new(
        @"^(?<cat>OSCFG_[A-Z0-9_]+):\s*(?<desc>.*)$",
        RegexOptions.CultureInvariant);
    private static readonly Regex CanonicalCategoryRegex = new(
        @"^OSCFG_[A-Z0-9_]+$",
        RegexOptions.CultureInvariant);

    public static SourceRef NormalizeSourceRef(SourceRef src, string? sourceRootDirectory)
    {
        ArgumentNullException.ThrowIfNull(src);
        string file = string.IsNullOrWhiteSpace(src.File) ? "board.cs" : src.File;
        string member = string.IsNullOrWhiteSpace(src.Member) ? nameof(BoardDefinition) : src.Member;

        if (!string.IsNullOrWhiteSpace(sourceRootDirectory) && Path.IsPathRooted(file))
        {
            try
            {
                string rootFull = Path.GetFullPath(sourceRootDirectory)
                    .TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
                string fileFull = Path.GetFullPath(file);
                var cmp = OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal;
                if (fileFull.Equals(rootFull, cmp) ||
                    fileFull.StartsWith(rootFull + Path.DirectorySeparatorChar, cmp) ||
                    fileFull.StartsWith(rootFull + Path.AltDirectorySeparatorChar, cmp))
                {
                    file = Path.GetRelativePath(rootFull, fileFull).Replace('\\', '/');
                }
            }
            catch
            {
                // Keep original path if not a valid filesystem path.
            }
        }
        else if (file.Contains('\\'))
        {
            file = file.Replace('\\', '/');
        }

        return new SourceRef(file, member);
    }

    public static string StripOscfgPrefix(string message)
    {
        string current = message.TrimStart();
        while (true)
        {
            var m = LeadingOscfgRegex.Match(current);
            if (!m.Success)
                break;
            current = m.Groups["desc"].Value.TrimStart();
        }
        return current;
    }

    public static string NormalizeDiagnosticCategory(string? rawCategory, string defaultCategory = "OSCFG_TOPOLOGY")
    {
        if (!string.IsNullOrWhiteSpace(rawCategory))
        {
            string trimmed = rawCategory.Trim();
            if (CanonicalCategoryRegex.IsMatch(trimmed))
                return trimmed;
        }

        return defaultCategory;
    }

    public static void NormalizeDiagnosticException(
        Exception ex,
        SourceRef fallbackSource,
        string? sourceRootDirectory,
        ValidationContext ctx,
        string defaultCategory = "OSCFG_TOPOLOGY")
    {
        ArgumentNullException.ThrowIfNull(ex);
        ArgumentNullException.ThrowIfNull(fallbackSource);
        ArgumentNullException.ThrowIfNull(ctx);

        Exception unwrapped = ex;
        while (unwrapped is TargetInvocationException or TypeInitializationException && unwrapped.InnerException is not null)
            unwrapped = unwrapped.InnerException;

        string fallbackCat = unwrapped is KeyNotFoundException ? "OSCFG_TOPOLOGY" : defaultCategory;
        SourceRef normFallback = NormalizeSourceRef(fallbackSource, sourceRootDirectory);
        string raw = unwrapped.Message ?? unwrapped.GetType().Name;
        string[] lines = raw.Split(["\r\n", "\n"], StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries);
        if (lines.Length == 0)
        {
            ctx.Error(normFallback, fallbackCat, unwrapped.GetType().Name);
            return;
        }

        foreach (string line in lines)
        {
            var formatted = FormattedDiagRegex.Match(line);
            if (formatted.Success)
            {
                var src = NormalizeSourceRef(
                    new SourceRef(formatted.Groups["file"].Value, formatted.Groups["member"].Value),
                    sourceRootDirectory);
                string cleanDesc = StripOscfgPrefix(formatted.Groups["desc"].Value);
                string cat = NormalizeDiagnosticCategory(formatted.Groups["cat"].Value, fallbackCat);
                ctx.Error(src, cat, string.IsNullOrWhiteSpace(cleanDesc) ? line : cleanDesc);
                continue;
            }

            var oscfgOnly = LeadingOscfgRegex.Match(line);
            if (oscfgOnly.Success)
            {
                string cleanDesc = StripOscfgPrefix(oscfgOnly.Groups["desc"].Value);
                string cat = NormalizeDiagnosticCategory(oscfgOnly.Groups["cat"].Value, fallbackCat);
                ctx.Error(normFallback, cat, string.IsNullOrWhiteSpace(cleanDesc) ? line : cleanDesc);
                continue;
            }

            ctx.Error(normFallback, fallbackCat, line);
        }
    }

    public static string FormatExceptionDiagnostic(
        Exception ex,
        SourceRef fallbackSource,
        string? sourceRootDirectory,
        string defaultCategory = "OSCFG_TOPOLOGY")
    {
        var ctx = new ValidationContext();
        NormalizeDiagnosticException(ex, fallbackSource, sourceRootDirectory, ctx, defaultCategory);
        return string.Join(Environment.NewLine, ctx.Errors.Select(e => e.Format()));
    }
}
