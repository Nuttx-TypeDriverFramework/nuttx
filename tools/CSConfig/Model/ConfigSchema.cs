using System.Globalization;

namespace Nuttx.CSConfig;

public interface IConfigDescription
{
    void Define(ConfigSchema schema);
}

public enum ConfigKind { Bool, Tristate, Int, Hex, String }

public sealed record ConfigValue(string Name, ConfigKind Kind, string? Value);

public sealed record ConfigItem(string Name, ConfigKind? Kind, string Default,
    IReadOnlyList<string> DependsOn, string? Owner, IReadOnlyList<string> Options, string? RequiredReason = null);

public static class ConfigEvaluator
{
    public static IReadOnlyList<ConfigValue> Evaluate(
        IConfigDescription description, IReadOnlyDictionary<string, string> selections)
    {
        var schema = new ConfigSchema();
        description.Define(schema);
        return schema.Evaluate(selections);
    }
}

public sealed class ConfigSchema
{
    // A choice group is an input. Its member symbols are the emitted boolean values.
    private sealed record Definition(string Name, ConfigKind? Kind, string Default,
        string[] DependsOn, string? Owner = null, string[]? Options = null);

    private readonly Dictionary<string, Definition> symbols = new(StringComparer.Ordinal);
    private readonly List<Definition> declarations = [];
    private readonly Dictionary<string, string> requirements = new(StringComparer.Ordinal);

    public IReadOnlyList<ConfigItem> Describe() =>
        declarations.Select(d => new ConfigItem(d.Name, d.Kind, d.Default,
            Array.AsReadOnly(d.DependsOn), d.Owner, Array.AsReadOnly(d.Options ?? []),
            requirements.GetValueOrDefault(d.Name))).ToArray();

    public void RequireEnabled(string name, string reason)
    {
        if (!symbols.TryGetValue(name, out var symbol) || symbol.Kind != ConfigKind.Bool)
            throw new ArgumentException($"Requirement '{name}' must name a declared boolean.");
        ArgumentException.ThrowIfNullOrWhiteSpace(reason);
        requirements.Add(name, reason);
    }

    public void Bool(string name, bool defaultValue = false, params string[] dependsOn) =>
        Add(new(name, ConfigKind.Bool, defaultValue ? "y" : "n", dependsOn));

    public void Tristate(string name, string defaultValue = "n", params string[] dependsOn) =>
        Add(new(name, ConfigKind.Tristate, defaultValue, dependsOn));

    public void Int(string name, long defaultValue = 0, params string[] dependsOn) =>
        Add(new(name, ConfigKind.Int, defaultValue.ToString(CultureInfo.InvariantCulture), dependsOn));

    public void Hex(string name, ulong defaultValue = 0, params string[] dependsOn) =>
        Add(new(name, ConfigKind.Hex, $"0x{defaultValue:X}", dependsOn));

    public void String(string name, string defaultValue = "", params string[] dependsOn) =>
        Add(new(name, ConfigKind.String, defaultValue, dependsOn));

    public void Choice(string name, string defaultOption, string[] options, params string[] dependsOn)
    {
        if (options.Length == 0 || !options.Contains(defaultOption, StringComparer.Ordinal))
            throw new ArgumentException($"Choice {name} requires a default from its declared options.");
        Add(new(name, null, defaultOption, dependsOn, Options: options.ToArray()));
        foreach (string option in options)
            Add(new(option, ConfigKind.Bool, "n", [], Owner: name));
    }

    private void Add(Definition definition)
    {
        string name = definition.Name;
        if (string.IsNullOrEmpty(name) || char.IsAsciiDigit(name[0]) ||
            name.Any(c => c != '_' && !char.IsAsciiLetterOrDigit(c)))
            throw new ArgumentException($"Invalid configuration identifier '{name}'.");
        if (definition.Kind.HasValue && (!name.StartsWith("CONFIG_", StringComparison.Ordinal) || name.Length == 7))
            throw new ArgumentException($"Symbol '{name}' requires a CONFIG_ prefix and a name.");
        definition = definition with
        {
            Default = Normalize(definition, definition.Default),
            DependsOn = definition.DependsOn.ToArray()
        };
        if (!symbols.TryAdd(name, definition))
            throw new ArgumentException($"Duplicate configuration identifier '{name}'.");
        declarations.Add(definition);
    }

    public IReadOnlyList<ConfigValue> Evaluate(IReadOnlyDictionary<string, string> selections)
    {
        var requested = new Dictionary<string, string>(StringComparer.Ordinal);
        foreach (var (name, value) in selections)
        {
            if (!symbols.TryGetValue(name, out var symbol))
                throw new ArgumentException($"Unknown configuration selection '{name}'.");
            if (symbol.Owner is not null)
                throw new ArgumentException($"Select '{name}' through choice '{symbol.Owner}'.");
            requested.Add(name, Normalize(symbol, value));
        }

        var resolved = new Dictionary<string, string?>(StringComparer.Ordinal);
        var visiting = new HashSet<string>(StringComparer.Ordinal);
        var result = new List<ConfigValue>();
        foreach (var definition in declarations)
        {
            string? value = Resolve(definition);
            if (requirements.TryGetValue(definition.Name, out var reason) && value != "y")
                throw new ArgumentException($"{definition.Name}=y is required: {reason}.");
            if (definition.Kind is ConfigKind kind)
                result.Add(new(definition.Name, kind, value));
        }
        return result;

        string? Resolve(Definition symbol)
        {
            if (resolved.TryGetValue(symbol.Name, out var value))
                return value;
            if (!visiting.Add(symbol.Name))
                throw new ArgumentException($"Dependency cycle involving '{symbol.Name}'.");
            if (symbol.Owner is not null)
            {
                var selected = Resolve(symbols[symbol.Owner]);
                value = selected is null ? null : selected == symbol.Name ? "y" : "n";
            }
            else
            {
                bool enabled = true;
                bool moduleOnly = false;
                foreach (string dependency in symbol.DependsOn)
                {
                    if (!symbols.TryGetValue(dependency, out var prerequisite))
                        throw new ArgumentException($"{symbol.Name} depends on unknown symbol '{dependency}'.");
                    if (prerequisite.Kind is not (ConfigKind.Bool or ConfigKind.Tristate))
                        throw new ArgumentException($"{symbol.Name} requires a boolean or tristate dependency: '{dependency}'.");
                    string? state = Resolve(prerequisite);
                    enabled &= state is "y" or "m";
                    moduleOnly |= state == "m";
                }
                bool explicitValue = requested.TryGetValue(symbol.Name, out value);
                if (!explicitValue)
                    value = requirements.ContainsKey(symbol.Name) ? "y" : symbol.Default;
                if (!enabled)
                {
                    if (explicitValue && !(symbol.Kind is (ConfigKind.Bool or ConfigKind.Tristate) && value == "n"))
                        throw new ArgumentException($"{symbol.Name} cannot be selected while its dependencies are disabled.");
                    value = null;
                }
                else if (moduleOnly && symbol.Kind == ConfigKind.Tristate && value == "y")
                {
                    if (explicitValue)
                        throw new ArgumentException($"{symbol.Name}=y exceeds a module-only dependency.");
                    value = "m";
                }
            }
            visiting.Remove(symbol.Name);
            resolved.Add(symbol.Name, value);
            return value;
        }
    }

    private static string Normalize(Definition symbol, string value)
    {
        if (value is null)
            throw new ArgumentException($"{symbol.Name} requires a value.");
        var invariant = CultureInfo.InvariantCulture;
        switch (symbol.Kind)
        {
            case null when symbol.Options!.Contains(value, StringComparer.Ordinal):
            case ConfigKind.Bool when value is "y" or "n":
            case ConfigKind.Tristate when value is "y" or "m" or "n":
            case ConfigKind.String when !value.Any(char.IsControl):
                return value;
            case ConfigKind.Int when long.TryParse(value, NumberStyles.AllowLeadingSign, invariant, out long integer):
                return integer.ToString(invariant);
            case ConfigKind.Hex:
                var digits = value.StartsWith("0x", StringComparison.OrdinalIgnoreCase) ? value.AsSpan(2) : value.AsSpan();
                if (ulong.TryParse(digits, NumberStyles.AllowHexSpecifier, invariant, out ulong number))
                    return $"0x{number:X}";
                break;
        }
        string expected = symbol.Kind?.ToString() ?? $"one of [{string.Join(", ", symbol.Options!)}]";
        throw new ArgumentException($"{symbol.Name} expects {expected}, received '{value}'.");
    }
}
