using System.Text.RegularExpressions;
using System.Text;

namespace Nuttx.PlatformConfig.Schema;

internal static class CDeclarationSyntax
{
    private static readonly Regex Comments = new(@"/\*.*?\*/", RegexOptions.Singleline | RegexOptions.Compiled);
    private static readonly Regex Identifiers = new(@"\bos_[A-Za-z0-9_]+\b", RegexOptions.Compiled);

    internal static string StripComments(string c) => Comments.Replace(c, string.Empty);

    internal static bool Declares(string symbol, string c)
    {
        var clean = StripComments(c).Trim();
        var escaped = Regex.Escape(symbol);
        return clean.StartsWith("typedef ", StringComparison.Ordinal)
            ? Regex.IsMatch(clean, $@"\(\s*\*\s*{escaped}\s*\)\s*\(") ||
                Regex.IsMatch(clean, $@"\b{escaped}\s*;\s*$")
            : Regex.IsMatch(clean, $@"^(?:os_result|void\s*\*)\s*{escaped}\s*\(");
    }

    internal static bool IsType(CDeclaration declaration) =>
        declaration.Kind != "function";

    internal static bool IsAggregate(CDeclaration declaration) =>
        declaration.Kind is "record" or "opaque";

    internal static bool MatchesKind(string kind, string c)
    {
        var clean = StripComments(c).Trim();
        return kind switch
        {
            "record" => Regex.IsMatch(clean, @"^typedef\s+struct\s*(?:os_[A-Za-z0-9_]+\s*)?\{"),
            "opaque" => Regex.IsMatch(clean, @"^typedef\s+struct\s+(os_[A-Za-z0-9_]+)\s+\1\s*;$"),
            "callback" => Regex.IsMatch(clean, @"^typedef\s+(?:void|os_result)\s*\(\s*\*\s*os_[A-Za-z0-9_]+\s*\)\s*\("),
            "alias" => Regex.IsMatch(clean, @"^typedef\s+(?:u?int(?:8|16|32|64)_t|size_t)\s+os_[A-Za-z0-9_]+\s*;$"),
            "function" => Regex.IsMatch(clean, @"^(?:os_result|void\s*\*)\s*(?:os_|bsp_)[A-Za-z0-9_]+\s*\("),
            _ => false
        };
    }

    internal static IEnumerable<string> References(CDeclaration declaration)
    {
        var clean = StripComments(declaration.C);
        foreach (Match match in Identifiers.Matches(clean))
            if (match.Value != declaration.Symbol)
                yield return match.Value;
    }

    internal static IEnumerable<string> ValueReferences(CDeclaration declaration)
    {
        var clean = StripComments(declaration.C);
        foreach (Match match in Identifiers.Matches(clean))
        {
            if (match.Value == declaration.Symbol) continue;
            var after = clean.AsSpan(match.Index + match.Length).TrimStart();
            if (after.Length == 0 || after[0] != '*') yield return match.Value;
        }
    }

    internal static string TaggedAggregate(CDeclaration declaration)
    {
        var clean = StripComments(declaration.C).Trim();
        if (declaration.Kind != "record") return clean;
        if (declaration.SourceFields.Count != 0 &&
            (declaration.RecordClass == "input_default" &&
             declaration.CanonicalType.Length == 0 || declaration.DeclaredSize != 0) &&
            declaration.SourceFields.All(field => field.PointerClass == "none"))
        {
            var result = new StringBuilder("typedef struct ").Append(declaration.Symbol).Append(" { ");
            for (var i = 0; i < declaration.SourceFields.Count; i++)
            {
                var field = declaration.SourceFields[i];
                var alignment = i == 0 ? Math.Max(declaration.Alignment, field.FieldAlignment) :
                    field.FieldAlignment;
                if (alignment != 0)
                    result.Append("OS_TYPED_HEADER_ALIGNAS(").Append(alignment).Append(") ");
                result.Append(field.CType).Append(' ').Append(field.Name);
                if (field.ArrayLength != 0) result.Append('[').Append(field.ArrayLength).Append(']');
                result.Append("; ");
            }
            return result.Append("} ").Append(declaration.Symbol).Append(';').ToString();
        }
        clean = new Regex(@"^typedef\s+(struct|union)\s*\{").Replace(clean,
            match => $"typedef {match.Groups[1].Value} {declaration.Symbol} {{", 1);
        if (declaration.Alignment != 0 &&
            !Regex.IsMatch(clean, @"^typedef\s+struct\s+os_[A-Za-z0-9_]+\s*\{\s*_Alignas\("))
            clean = new Regex(@"^typedef\s+struct\s+os_[A-Za-z0-9_]+\s*\{\s*").Replace(clean,
                match => match.Value + $"_Alignas({declaration.Alignment}) ", 1);
        return clean.Replace("_Alignas(", "OS_TYPED_HEADER_ALIGNAS(", StringComparison.Ordinal);
    }

    internal static IReadOnlyList<string> RecordFieldNames(string c)
    {
        var clean = StripComments(c);
        var start = clean.IndexOf('{');
        var end = clean.LastIndexOf('}');
        if (start < 0 || end <= start) throw new InvalidDataException("OSCFG_SCHEMA_VERSION: invalid record body");
        var names = new List<string>();
        foreach (var statement in SplitTop(clean[(start + 1)..end], ';'))
            foreach (var declarator in SplitTop(statement, ','))
            {
                var callback = Regex.Match(declarator, @"\(\s*\*\s*([A-Za-z_][A-Za-z0-9_]*)\s*\)");
                var trailing = Regex.Match(declarator, @"([A-Za-z_][A-Za-z0-9_]*)\s*(?:\[[0-9]+\])?\s*$");
                var match = callback.Success ? callback : trailing;
                if (!match.Success)
                    throw new InvalidDataException("OSCFG_SCHEMA_VERSION: invalid record field");
                names.Add(match.Groups[1].Value);
            }
        return names;
    }

    private static IEnumerable<string> SplitTop(string text, char separator)
    {
        var start = 0;
        var braces = 0;
        var parens = 0;
        var brackets = 0;
        for (var i = 0; i < text.Length; i++)
        {
            switch (text[i])
            {
                case '{': braces++; break;
                case '}': braces--; break;
                case '(': parens++; break;
                case ')': parens--; break;
                case '[': brackets++; break;
                case ']': brackets--; break;
            }
            if (text[i] == separator && braces == 0 && parens == 0 && brackets == 0)
            {
                var part = text[start..i].Trim();
                if (part.Length != 0) yield return part;
                start = i + 1;
            }
        }
        var tail = text[start..].Trim();
        if (tail.Length != 0) yield return tail;
    }
}
