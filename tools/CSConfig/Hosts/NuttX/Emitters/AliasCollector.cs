using System.Text;
using CSConfig.Hardware;
using CSConfig.NuttX.Families;

namespace CSConfig.NuttX;

internal sealed record FirmwareAliasSpec(
    string AliasName,
    FamilyRef Family,
    bool Optional,
    string SnakeName,
    string UpperSnakeName,
    string? Compatible = null);

internal static class AliasCollector
{
    public static bool IsSupportedFamilyName(string? familyName) =>
        NuttXFamilyRegistry.IsSupported(familyName);

    public static IReadOnlyList<FirmwareAliasSpec> CollectFirmwareAliases(
        IPlatform mainPlatform,
        SourceRef? aliasSource = null,
        SourceRef? optionalAliasSource = null)
    {
        ArgumentNullException.ThrowIfNull(mainPlatform);
        SourceRef reqSrc = aliasSource ?? new SourceRef(
            mainPlatform.Source?.File ?? mainPlatform.BoardName,
            nameof(BoardDefinition.Aliases));
        SourceRef optSrc = optionalAliasSource ?? new SourceRef(
            mainPlatform.Source?.File ?? mainPlatform.BoardName,
            nameof(FirmwareDecl.OptionalAliases));

        var devicesByName = new Dictionary<string, IDeviceNode>(StringComparer.Ordinal);
        foreach (var d in mainPlatform.Devices)
            devicesByName.TryAdd(d.Name, d);

        var specs = new List<FirmwareAliasSpec>();
        var seenRaw = new HashSet<string>(StringComparer.Ordinal);
        var seenSnake = new HashSet<string>(StringComparer.Ordinal);

        void AddAlias(string rawAlias, FamilyRef family, bool optional, SourceRef src, string? compatible = null)
        {
            if (string.IsNullOrWhiteSpace(rawAlias))
                throw new InvalidDataException($"{src.File}:{src.Member} OSCFG_TOPOLOGY: Alias name must not be empty.");
            if (!HardwareDiagnostics.IsValidAliasName(rawAlias))
            {
                throw new InvalidDataException(
                    $"{src.File}:{src.Member} OSCFG_TOPOLOGY: Alias name '{rawAlias}' must be non-empty printable ASCII without whitespace or '/'.");
            }
            if (NoneFamily.IsNoneFamily(family) && string.IsNullOrWhiteSpace(compatible))
            {
                throw new InvalidDataException(
                    $"{src.File}:{src.Member} OSCFG_ALIAS: Alias '{rawAlias}' cannot bind to family '{NoneFamily.Ref.Name}' (OS_FAMILY_NONE, SupportsAlias=false).");
            }
            if (!seenRaw.Add(rawAlias))
                throw new InvalidDataException($"{src.File}:{src.Member} OSCFG_TOPOLOGY: Duplicate firmware alias '{rawAlias}'.");

            string snake = ToSnakeIdentifier(rawAlias);
            if (!CValueValidation.IsValidIdentifier(snake))
            {
                throw new InvalidDataException(
                    $"{src.File}:{src.Member} OSCFG_TOPOLOGY: Alias '{rawAlias}' produces invalid C identifier '{snake}'.");
            }
            if (!seenSnake.Add(snake))
            {
                throw new InvalidDataException(
                    $"{src.File}:{src.Member} OSCFG_TOPOLOGY: Alias '{rawAlias}' collides with another alias C identifier 'g_os_alias_{snake}'.");
            }

            specs.Add(new FirmwareAliasSpec(rawAlias, family, optional, snake, snake.ToUpperInvariant(), compatible));
        }

        var optionalFamilyByAlias = new Dictionary<string, FamilyRef>(StringComparer.Ordinal);
        foreach (var (optAlias, optFamily) in mainPlatform.Firmware.OptionalAliases)
        {
            if (string.IsNullOrWhiteSpace(optAlias))
                throw new InvalidDataException($"{optSrc.File}:{optSrc.Member} OSCFG_TOPOLOGY: Alias name must not be empty.");
            if (optFamily is null)
                throw new InvalidDataException($"{optSrc.File}:{optSrc.Member} OSCFG_TOPOLOGY: Optional alias '{optAlias}' must specify a FamilyRef.");
            if (!optionalFamilyByAlias.TryAdd(optAlias, optFamily))
                throw new InvalidDataException($"{optSrc.File}:{optSrc.Member} OSCFG_TOPOLOGY: Duplicate firmware alias '{optAlias}'.");
            if (!mainPlatform.Aliases.ContainsKey(optAlias) && devicesByName.ContainsKey(optAlias))
            {
                throw new InvalidDataException(
                    $"{optSrc.File}:{optSrc.Member} OSCFG_CONFLICT: Optional alias '{optAlias}' collides with base board device '{optAlias}'; use Alias.Optional(\"{optAlias}\", \"{optAlias}\") in Aliases or rename the device/alias.");
            }
        }

        foreach (var entry in mainPlatform.Aliases)
        {
            if (entry is null)
            {
                throw new InvalidDataException(
                    $"{reqSrc.File}:{reqSrc.Member} OSCFG_TOPOLOGY: Alias entry on main board '{mainPlatform.BoardName}' must not be null.");
            }

            string alias = entry.Name;
            string target = entry.Target;

            if (string.IsNullOrWhiteSpace(alias))
                throw new InvalidDataException($"{reqSrc.File}:{reqSrc.Member} OSCFG_TOPOLOGY: Alias name must not be empty.");

            if (entry.Optionality is not (AliasOptionality.Required or AliasOptionality.Optional))
            {
                throw new InvalidDataException(
                    $"{reqSrc.File}:{reqSrc.Member} OSCFG_TOPOLOGY: Main board alias '{alias}' must use Alias.Required or Alias.Optional.");
            }

            if (string.IsNullOrWhiteSpace(target) || !devicesByName.TryGetValue(target, out var dev))
            {
                throw new InvalidDataException(
                    $"{reqSrc.File}:{reqSrc.Member} OSCFG_TOPOLOGY: Main board alias '{alias}' points to missing device '{target}'.");
            }
            if (!dev.SupportsAlias)
            {
                string famNote = NoneFamily.IsNoneFamily(dev.Family)
                    ? $"family '{NoneFamily.Ref.Name}' (OS_FAMILY_NONE, SupportsAlias=false)"
                    : $"family '{dev.Family.Name}' (SupportsAlias=false)";
                throw new InvalidDataException(
                    $"{reqSrc.File}:{reqSrc.Member} OSCFG_ALIAS: Alias '{alias}' cannot bind to device '{target}' with {famNote}.");
            }
            if (optionalFamilyByAlias.ContainsKey(alias))
            {
                throw new InvalidDataException(
                    $"{optSrc.File}:{optSrc.Member} OSCFG_TOPOLOGY: Alias '{alias}' is already bound on main board; use Alias.Optional(\"{alias}\", \"{target}\") in Aliases instead of repeating it in Firmware.OptionalAliases.");
            }
            bool isOptional = entry.Optionality == AliasOptionality.Optional;
            string? aliasCompat = NoneFamily.IsNoneFamily(dev.Family) ? dev.Driver.Compatible : null;
            AddAlias(alias, dev.Family, optional: isOptional, reqSrc, aliasCompat);
        }

        foreach (var (optAlias, optFamily) in mainPlatform.Firmware.OptionalAliases)
        {
            AddAlias(optAlias, optFamily, optional: true, optSrc);
        }

        specs.Sort((a, b) => StringComparer.Ordinal.Compare(a.AliasName, b.AliasName));
        return specs;
    }

    public static string ToSnakeIdentifier(string raw)
    {
        if (string.IsNullOrEmpty(raw))
            return string.Empty;

        var sb = new StringBuilder(raw.Length);
        foreach (char c in raw)
        {
            if (char.IsAsciiLetterOrDigit(c) || c == '_')
                sb.Append(char.ToLowerInvariant(c));
            else
                sb.Append('_');
        }
        return sb.ToString();
    }

    public static string SanitizeSymbolFragment(string raw)
    {
        if (string.IsNullOrEmpty(raw))
            return "item";

        var sb = new StringBuilder(raw.Length);
        foreach (char c in raw)
        {
            if (char.IsAsciiLetterOrDigit(c) || c == '_')
                sb.Append(char.ToLowerInvariant(c));
            else
                sb.Append('_');
        }

        string s = sb.ToString();
        if (!char.IsAsciiLetter(s[0]) && s[0] != '_')
            s = "_" + s;
        return s;
    }
}
