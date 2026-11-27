using System.Text.Json;
using System.Text.Json.Serialization;
using CSConfig.Config;

namespace CSConfig.Runtime;

public sealed partial class ConvertedConfig
{
    private const string ChoicePrefix = "@choice/";
    private sealed record SavedValue(string Value, string? Type = null, string? Choice = null, string[]? ChoiceMembers = null);
    public sealed record RuleReason(string Location, string[] Inputs);
    public sealed record SnapshotSymbol(string Type, string EffectiveValue, string Origin,
        string? UserValue = null, bool Emitted = true, RuleReason[]? Reasons = null,
        string? Choice = null, string? ChoiceGroup = null, string[]? ChoiceMembers = null);
    public sealed record SnapshotFile([property: JsonPropertyOrder(-2)] int FormatVersion, string? Profile,
        SortedDictionary<string, SnapshotSymbol> Symbols,
        [property: JsonPropertyOrder(-1)] ProjectIdentity? Project = null);

    [JsonSerializable(typeof(SnapshotFile))]
    [JsonSourceGenerationOptions(PropertyNamingPolicy = JsonKnownNamingPolicy.CamelCase, WriteIndented = true,
        DefaultIgnoreCondition = JsonIgnoreCondition.WhenWritingNull, RespectNullableAnnotations = true, AllowDuplicateProperties = false)]
    private partial class UserJson : JsonSerializerContext { }

    public static void ValidateUserFilePath(string path)
    {
        if (!string.Equals(Path.GetExtension(path), ".csconfig", StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException("User configuration files must use the .csconfig extension.");
    }

    private string? userProfile;

    public void SaveUserConfig(string path)
    {
        ValidateUserFilePath(path);
        var selections = new SortedDictionary<string, SavedValue>(StringComparer.Ordinal);
        foreach (var (name, value) in explicitUserSelections)
        {
            var node = Find(name);
            if (node.Choice is { IsValueChoice: true } group)
            {
                if (value == "y")
                {
                    var members = group.ChoiceKey != group.Name
                        ? group.Options.Select(option => option.Name!).Order(StringComparer.Ordinal).ToArray() : null;
                    selections.Add(ChoicePrefix + group.ChoiceKey, new(name, "choice", ChoiceMembers: members));
                }
                continue;
            }
            var choice = value == "y" ? node.Choice : null;
            var siblings = choice is { Name: null } ? all.Where(n => n.Choice == choice && n.Name != null)
                .Select(n => n.Name!).Distinct().Order(StringComparer.Ordinal).ToArray() : null;
            selections.Add(name, new(value, node.Type, choice?.Name, siblings));
        }
        var groups = new Dictionary<string, string>();
        foreach (var (key, item) in selections.Where(pair => pair.Key.StartsWith(ChoicePrefix, StringComparison.Ordinal)).ToArray())
        {
            selections.Remove(key);
            groups.Add(item.Value, key[ChoicePrefix.Length..]);
            selections.Add(item.Value, item with { Value = "y" });
        }
        var rows = new SortedDictionary<string, SnapshotSymbol>(StringComparer.Ordinal);
        var namesByCell = values.ToDictionary(pair => pair.Value, pair => pair.Key);
        var published = ResolvedSettings(Settings());
        foreach (string name in symbols.Keys.Union(published.Keys))
        {
            selections.TryGetValue(name, out var edit);
            bool emitted = published.TryGetValue(name, out var literal) && literal.Length > 0;
            var state = symbols.ContainsKey(name) ? EffectiveSymbol(name) : null;
            string effective = emitted ? DecodeValue(literal!) : state!.Value;
            var node = state == null ? null : Find(name);
            bool isIdentity = SymbolFormat.IdentitySymbol != null && name == SymbolFormat.IdentitySymbol;
            string type = isIdentity ? "string" : node?.Type is { Length: > 0 } declared ? declared : "external";
            string origin = isIdentity ? "identity" : state?.Origin ?? "baseline";
            if (origin == "choice" && edit != null && edit.Value == effective) origin = "user";
            var reasons = SnapshotReasons(name, namesByCell);
            if (HardwareFacts?.GetRequirementSources(name) is { Count: > 0 } sources)
            {
                origin = "rule";
                reasons = [.. reasons ?? [], .. sources.Select(source => new RuleReason(source, []))];
            }
            rows.Add(SymbolFormat.FormatSymbol(name), new(type, effective, origin, edit?.Value, emitted, reasons,
                edit?.Choice, groups.GetValueOrDefault(name), edit?.ChoiceMembers));
        }
        var file = new SnapshotFile(4, userProfile, rows, ProjectIdentity);
        WriteIfChangedAtomically(path, JsonSerializer.Serialize(file, UserJson.Default.SnapshotFile) + "\n");
    }

    RuleReason[]? SnapshotReasons(string target, Dictionary<MenuNode, string> namesByCell)
    {
        var reasons = new List<RuleReason>();
        if (floors.TryGetValue(target, out var rules))
            foreach (var (cell, source, rule) in rules)
            {
                if (((Dictionary<string, int>)cell.State.Value!).GetValueOrDefault(target) <= 0) continue;
                var inputs = new SortedSet<string>(StringComparer.Ordinal);
                var visited = new HashSet<MenuNode>();
                void ReadInputs(MenuNode node)
                {
                    if (!visited.Add(node)) return;
                    foreach (var input in node.Inputs)
                        if (namesByCell.TryGetValue(input, out string? name)) inputs.Add(SymbolFormat.FormatSymbol(name));
                        else if (input.State.Value is DeclarationState) ReadInputs(input);
                }
                ReadInputs(cell);
                reasons.Add(new(Location(source, rule), inputs.ToArray()));
            }
        return reasons.Count == 0 ? null : reasons.OrderBy(reason => reason.Location, StringComparer.Ordinal)
            .ThenBy(reason => string.Join(",", reason.Inputs), StringComparer.Ordinal).ToArray();
    }

    public static bool WriteIfChangedAtomically(string path, string contents)
    {
        string target = Path.GetFullPath(path);
        byte[] bytes = new System.Text.UTF8Encoding(false).GetBytes(contents);
        if (File.Exists(target) && File.ReadAllBytes(target).AsSpan().SequenceEqual(bytes))
            return false;
        if (Path.GetDirectoryName(target) is { Length: > 0 } directory) Directory.CreateDirectory(directory);
        string temporary = target + "." + Guid.NewGuid().ToString("N") + ".tmp";
        try
        {
            File.WriteAllBytes(temporary, bytes);
            File.Move(temporary, target, true);
            return true;
        }
        finally { File.Delete(temporary); }
    }

    public static SnapshotFile ReadSnapshot(string path, ISymbolFormat? format = null)
    {
        format ??= DefaultSymbolFormat.Instance;
        ValidateUserFilePath(path);
        const string expected = "Expected a complete version 4 JSON .csconfig snapshot.";
        SnapshotFile file;
        try
        {
            using var stream = File.OpenRead(path);
            file = JsonSerializer.Deserialize(stream, UserJson.Default.SnapshotFile) ?? throw new InvalidDataException(expected);
        }
        catch (JsonException ex) { throw new InvalidDataException(expected, ex); }
        if (file.FormatVersion != 4 || file.Symbols == null ||
            (format.IdentitySymbol != null && !file.Symbols.ContainsKey(format.FormatSymbol(format.IdentitySymbol))))
            throw new InvalidDataException(expected);
        file.Project?.Validate();
        foreach (var (key, row) in file.Symbols)
        {
            if (!format.HasPrefix(key) || format.StripPrefix(key).Length == 0 || row == null ||
                string.IsNullOrEmpty(row.Type) || string.IsNullOrEmpty(row.Origin) || row.EffectiveValue == null ||
                row.Reasons?.Any(reason => reason == null || string.IsNullOrWhiteSpace(reason.Location) ||
                    reason.Inputs == null || reason.Inputs.Any(string.IsNullOrEmpty)) == true)
                throw new InvalidDataException($"Incomplete .csconfig symbol {key}.");
        }
        return file;
    }

    private Dictionary<string, SavedValue> ReadUserFile(string path,
        out Dictionary<string, string> settings, out Dictionary<string, string?> masked)
    {
        var file = ReadSnapshot(path, SymbolFormat);
        ValidateProjectIdentity(file.Project);
        if (file.Profile != userProfile)
            throw new InvalidDataException($"Configuration profile '{file.Profile}' does not match the selected profile '{userProfile}'.");
        var entries = new Dictionary<string, SavedValue>(StringComparer.Ordinal);
        settings = new(StringComparer.Ordinal);
        masked = new(StringComparer.Ordinal);
        foreach (var (key, row) in file.Symbols)
        {
            string name = SymbolFormat.StripPrefix(key);
            settings.Add(name, row.EffectiveValue);
            if (row.UserValue == null) continue;
            if (row.ChoiceGroup != null)
            {
                if (row.UserValue != "y" || !entries.TryAdd(ChoicePrefix + row.ChoiceGroup,
                    new(name, "choice", ChoiceMembers: row.ChoiceMembers)))
                    throw new InvalidDataException($"Invalid or duplicate selection for choice {row.ChoiceGroup}.");
            }
            else
            {
                entries.Add(name, new(row.UserValue, row.Type, row.Choice, row.ChoiceMembers));
                if (row.UserValue != row.EffectiveValue || !row.Emitted)
                    masked.Add(name, row.Emitted ? row.EffectiveValue : null);
            }
        }
        return entries;
    }

    Dictionary<string, string?>? maskedDuringRestore;
    bool restoring => maskedDuringRestore != null;

    public IReadOnlyList<string> LoadUserConfig(string path)
    {
        var file = ReadUserFile(path, out var snapshot, out var masked);
        maskedDuringRestore = masked;
        var before = new Dictionary<string, string>(requested);
        var beforeAssigned = new Dictionary<string, string>(assigned);
        var beforePicked = new Dictionary<ConfigNode, string>(picked);
        var beforeExplicit = new Dictionary<string, string>(explicitUserSelections);
        try
        {
            var warnings = new List<string>();
            RunGraphEdit(ResetUserSelections, loading: true);
            if (Session.Feedback.Length > 0) warnings.Add(Session.Feedback);

            var pending = new Dictionary<string, string>(StringComparer.Ordinal);
            var restoredChoices = new Dictionary<ConfigNode, (ConfigNode[] Mounts, string Option)>();
            foreach (var (name, item) in file)
            {
                bool groupEntry = name.StartsWith(ChoicePrefix, StringComparison.Ordinal);
                if (groupEntry || item.Value == "y" && (item.Choice != null || item.ChoiceMembers != null))
                {
                    string option = groupEntry ? item.Value : name;
                    string? groupKey = groupEntry ? name[ChoicePrefix.Length..] : item.Choice;
                    var mounts = FindSavedChoices(groupKey, option, item.ChoiceMembers, groupEntry);
                    if (mounts.Length == 0)
                    {
                        warnings.Add($"Choice {groupKey} for {SymbolFormat.FormatSymbol(option)} is no longer declared; skipped.");
                        continue;
                    }
                    var group = mounts[0];
                    if (!restoredChoices.TryAdd(group, (mounts, option)))
                        throw new InvalidDataException($"Duplicate selection for choice {groupKey ?? option}.");
                    if (symbols.TryGetValue(option, out var defs) && defs.Any(n => n.Choice == group))
                        pending.Add(option, "y");
                    continue;
                }
                if (!symbols.ContainsKey(name))
                {
                    warnings.Add($"{SymbolFormat.FormatSymbol(name)} is no longer declared; skipped.");
                    continue;
                }
                var node = Find(name);
                if (item.Type != null && node.Type != item.Type)
                {
                    warnings.Add($"{SymbolFormat.FormatSymbol(name)} changed type from {item.Type} to {node.Type}; skipped.");
                    continue;
                }
                try { pending.Add(name, Normalize(node, item.Value)); }
                catch (ArgumentException ex) { warnings.Add($"{SymbolFormat.FormatSymbol(name)}: {ex.Message}"); }
            }
            RestoreApplicable(pending, warnings);
            foreach (var (mounts, option) in restoredChoices.Values)
            {
                var group = mounts.FirstOrDefault(m => m.Visible) ?? mounts[0];
                var replacement = ReadChoice(group);
                if (replacement == option) continue;
                if (!group.Visible)
                {
                    if (InDormantOption(group) && picked.GetValueOrDefault(group) == option) continue;
                    warnings.Add($"Choice {group.ChoiceKey ?? group.Name} is inactive; its default will apply when enabled in place of {SymbolFormat.FormatSymbol(option)}.");
                    continue;
                }
                if (replacement == null)
                {
                    var available = group.IsValueChoice ? group.Options : all.Where(n => n.Choice == group);
                    replacement = available.FirstOrDefault(n => n.Visible)?.Name;
                    if (replacement == null)
                        throw new InvalidDataException($"Choice {group.Name ?? option} has no available member to replace {SymbolFormat.FormatSymbol(option)}.");
                    SetValues(new Dictionary<string, string> { [replacement] = "y" });
                    explicitUserSelections.Remove(replacement);
                }
                warnings.Add($"Choice member {SymbolFormat.FormatSymbol(option)} is unavailable; selected {SymbolFormat.FormatSymbol(replacement)}.");
            }
            var published = ResolvedSettings(Settings());
            var resolved = symbols.Keys.Union(published.Keys).ToDictionary(name => name, name =>
                published.TryGetValue(name, out var raw) && raw.Length != 0 ? DecodeValue(raw) : EffectiveSymbol(name).Value);
            var differences = snapshot.Keys.Union(resolved.Keys).Where(key =>
                !Equivalent(key, snapshot.GetValueOrDefault(key, ""), resolved.GetValueOrDefault(key, ""))).ToArray();
            if (differences.Length > 0)
            {
                var examples = differences.Take(5).Select(key =>
                    $"{SymbolFormat.FormatSymbol(key)}: {snapshot.GetValueOrDefault(key, "<absent>")} -> {resolved.GetValueOrDefault(key, "<absent>")}");
                warnings.Add($"Re-evaluating the saved inputs changed {differences.Length} snapshot settings. " + string.Join(", ", examples));
            }
            maskedDuringRestore = null;
            Session.Committed();
            return warnings;
        }
        catch
        {
            RunGraphEdit(() =>
            {
                var names = DifferentKeys(requested, before).Union(DifferentKeys(explicitUserSelections, beforeExplicit))
                    .Union(DifferentKeys(assigned, beforeAssigned)).ToArray();
                var groups = DifferentKeys(picked, beforePicked).ToArray();
                assigned.Clear();
                foreach (var pair in beforeAssigned) assigned.Add(pair.Key, pair.Value);
                requested.Clear();
                foreach (var pair in before) requested.Add(pair.Key, pair.Value);
                picked.Clear();
                foreach (var pair in beforePicked) picked.Add(pair.Key, pair.Value);
                explicitUserSelections.Clear();
                foreach (var pair in beforeExplicit) explicitUserSelections.Add(pair.Key, pair.Value);
                DirtySelections(names, groups);
            }, loading: true);
            throw;
        }
        finally { maskedDuringRestore = null; }
    }

    private ConfigNode[] FindSavedChoices(string? key, string option, string[]? previousMembers, bool groupEntry)
    {
        var matches = key == null ? [] : choices.Where(c => groupEntry ? c.IsValueChoice && c.ChoiceKey == key : c.Name == key).ToArray();
        if (matches.Length == 0 && groupEntry && key != null)
            matches = choices.Where(c => c.IsValueChoice && c.Name == key).ToArray();
        if (matches.Length == 0 && previousMembers != null)
            matches = previousMembers.Where(symbols.ContainsKey).SelectMany(name => symbols[name])
                .Select(n => n.Choice).OfType<ConfigNode>().Where(c => !groupEntry || c.IsValueChoice).Distinct().ToArray();
        if (matches.Length > 1 && symbols.TryGetValue(option, out var declarations))
        {
            var exact = matches.Where(c => declarations.Any(n => n.Choice == c)).ToArray();
            if (exact.Length != 0) matches = exact;
        }
        if (matches.Length > 1)
        {
            var first = matches[0];
            var members = first.Options.Select(n => n.Name).ToHashSet(StringComparer.Ordinal);
            if (matches.Skip(1).Any(c => c.Source != first.Source || c.CsLine != first.CsLine || c.ChoiceKey != first.ChoiceKey ||
                !members.SetEquals(c.Options.Select(n => n.Name))))
                throw new InvalidDataException($"{SymbolFormat.FormatSymbol(option)} maps to multiple choices. Select a member explicitly.");
        }
        return matches;
    }

    private static IEnumerable<TKey> DifferentKeys<TKey>(Dictionary<TKey, string> current, Dictionary<TKey, string> previous)
        where TKey : notnull => current.Keys.Union(previous.Keys).Where(key =>
            current.GetValueOrDefault(key) != previous.GetValueOrDefault(key));

    private void RestoreApplicable(Dictionary<string, string> pending, List<string> warnings)
    {
        void Apply(Dictionary<string, string> additions)
        {
            var combined = new Dictionary<string, string>(explicitUserSelections);
            foreach (var pair in additions) combined[pair.Key] = pair.Value;
            SetValues(combined);
        }
        while (pending.Count > 0)
        {
            // Related edits can require one another, so try the complete set before isolating conflicts.
            try { Apply(pending); return; }
            catch (Exception ex) when (IsRejectedInput(ex)) { }
            int previous = pending.Count;
            var rejected = new List<string>();
            foreach (var (name, value) in pending.ToArray())
            {
                try
                {
                    Apply(new Dictionary<string, string> { [name] = value });
                    pending.Remove(name);
                }
                catch (Exception ex) when (IsRejectedInput(ex)) { rejected.Add($"{SymbolFormat.FormatSymbol(name)}={value} skipped: {ex.Message}"); }
            }
            if (previous == pending.Count)
            {
                // Two mutually constrained edits may only succeed together while a third is obsolete.
                foreach (var excluded in pending.Keys.ToArray())
                {
                    if (pending.Count < 3) break;
                    var rest = new Dictionary<string, string>(pending);
                    rest.Remove(excluded);
                    try { Apply(rest); }
                    catch (Exception ex) when (IsRejectedInput(ex)) { continue; }
                    foreach (var accepted in rest.Keys) pending.Remove(accepted);
                    break;
                }
                if (previous == pending.Count) { warnings.AddRange(rejected); return; }
            }
        }
    }

    private static bool IsRejectedInput(Exception error) => error is ArgumentException or FormatException or OverflowException;
}
