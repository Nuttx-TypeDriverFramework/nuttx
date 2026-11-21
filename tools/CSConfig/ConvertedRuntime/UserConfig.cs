using System.Text.Json;
using System.Text.Json.Serialization;

namespace CSConfig.Runtime;

public sealed partial class ConvertedConfig
{
    private const string ChoicePrefix = "@choice/";
    private sealed record SavedValue(string Value, string? Type = null, string? Choice = null, string[]? ChoiceMembers = null);
    private sealed record UserFile(int FormatVersion, SortedDictionary<string, SavedValue> Selections, Dictionary<string,string>? LiveSelections = null);
    [JsonSerializable(typeof(UserFile))]
    [JsonSerializable(typeof(SavedValue))]
    [JsonSourceGenerationOptions(PropertyNamingPolicy = JsonKnownNamingPolicy.CamelCase, WriteIndented = true,
        DefaultIgnoreCondition = JsonIgnoreCondition.WhenWritingNull)]
    private partial class UserJson : JsonSerializerContext { }

    public void SaveUserConfig(string path)
    {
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
        var live = SavedNativeSelections(selections);
        WriteAtomically(path, JsonSerializer.Serialize(new UserFile(1, selections, live.Count > 0 ? live : null), UserJson.Default.UserFile) + "\n");
    }

    static void WriteAtomically(string path, string contents)
    {
        string temporary = Path.GetFullPath(path) + "." + Guid.NewGuid().ToString("N") + ".tmp";
        try
        {
            File.WriteAllText(temporary, contents);
            File.Move(temporary, path, true);
        }
        finally { File.Delete(temporary); }
    }

    private static Dictionary<string, SavedValue> ReadUserFile(string path, out Dictionary<string,string>? live)
    {
        using var document = JsonDocument.Parse(File.ReadAllBytes(path));
        var data = document.RootElement;
        if (data.ValueKind != JsonValueKind.Object) throw new InvalidDataException("Expected a JSON object.");
        live = null;
        bool versioned = data.TryGetProperty("formatVersion", out var version) && version.ValueKind != JsonValueKind.String;
        if (versioned)
        {
            if (!version.TryGetInt32(out var number) || number != 1)
                throw new InvalidDataException($"Unsupported user configuration formatVersion {version}.");
            if (data.TryGetProperty("liveSelections", out var native))
            {
                live = new(StringComparer.Ordinal);
                foreach (var p in native.EnumerateObject())
                    if (p.Value.ValueKind != JsonValueKind.String || !live.TryAdd(p.Name,p.Value.GetString()!))
                        throw new InvalidDataException($"Invalid live selection {p.Name}.");
            }
            if (!data.TryGetProperty("selections", out data) || data.ValueKind != JsonValueKind.Object)
                throw new InvalidDataException("Expected a selections object.");
        }
        var entries = new Dictionary<string,SavedValue>(StringComparer.Ordinal);
        foreach (var p in data.EnumerateObject())
        {
            var item = versioned ? p.Value.Deserialize(UserJson.Default.SavedValue) : new SavedValue(p.Value.GetString()!);
            string name = p.Name.StartsWith("CONFIG_",StringComparison.Ordinal) ? p.Name[7..] : p.Name;
            if (item?.Value == null || !entries.TryAdd(name,item))
                throw new InvalidDataException($"Missing value or duplicate selection {name}.");
        }
        return entries;
    }

    bool restoring;

    public IReadOnlyList<string> LoadUserConfig(string path)
    {
        var file = ReadUserFile(path, out var live);
        var beforeNative = new Dictionary<string,string>(Session.Selections);
        restoring = true;
        var before = new Dictionary<string,string>(requested);
        var beforeAssigned = new Dictionary<string,string>(assigned);
        var beforePicked = new Dictionary<ConfigNode,string>(picked);
        var beforeExplicit = new Dictionary<string,string>(explicitUserSelections);
        try
        {
            var warnings = new List<string>();
            var paths = NativePaths(live, warnings);
            foreach (var (name, item) in file.ToArray())
            {
                if (item.Choice != null || item.ChoiceMembers != null || !symbols.ContainsKey(name) ||
                    Find(name) is not { LiveField: not null } native) continue;
                file.Remove(name);
                if (item.Type != null && native.Type != item.Type)
                {
                    warnings.Add($"CONFIG_{name} changed type from {item.Type} to {native.Type}; skipped.");
                    continue;
                }
                try
                {
                    string raw = Normalize(native, item.Value);
                    if (native.Type == "int") _ = int.Parse(raw, System.Globalization.CultureInfo.InvariantCulture);
                    paths.Add(native.SessionKey, EditorRaw(native, raw));
                }
                catch (Exception ex) when (IsRejectedInput(ex)) { warnings.Add($"CONFIG_{name}: {ex.Message}"); }
            }
            RunGraphEdit(() =>
            {
                ResetUserSelections();
                Session.RestoreSelections(paths);
            }, loading: true);
            if (Session.Feedback.Length > 0) warnings.Add(Session.Feedback);

            var pending = new Dictionary<string,string>(StringComparer.Ordinal);
            var restoredChoices = new Dictionary<ConfigNode,(ConfigNode[] Mounts, string Option)>();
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
                        warnings.Add($"Choice {groupKey} for CONFIG_{option} is no longer declared; skipped.");
                        continue;
                    }
                    var group = mounts[0];
                    if (!restoredChoices.TryAdd(group,(mounts,option)))
                        throw new InvalidDataException($"Duplicate selection for choice {groupKey ?? option}.");
                    if (symbols.TryGetValue(option, out var defs) && defs.Any(n => n.Choice == group))
                        pending.Add(option, "y");
                    continue;
                }
                if (!symbols.ContainsKey(name))
                {
                    warnings.Add($"CONFIG_{name} is no longer declared; skipped.");
                    continue;
                }
                var node = Find(name);
                if (item.Type != null && node.Type != item.Type)
                {
                    warnings.Add($"CONFIG_{name} changed type from {item.Type} to {node.Type}; skipped.");
                    continue;
                }
                try { pending.Add(name, Normalize(node, item.Value)); }
                catch (ArgumentException ex) { warnings.Add($"CONFIG_{name}: {ex.Message}"); }
            }
            RestoreApplicable(pending, warnings);
            foreach (var (mounts,option) in restoredChoices.Values)
            {
                var group = mounts.FirstOrDefault(m => m.Visible) ?? mounts[0];
                var replacement = ReadChoice(group);
                if (replacement == option) continue;
                if (!group.Visible)
                {
                    if (InDormantOption(group) && picked.GetValueOrDefault(group) == option) continue;
                    warnings.Add($"Choice {group.ChoiceKey ?? group.Name} is inactive; its default will apply when enabled in place of CONFIG_{option}.");
                    continue;
                }
                if (replacement == null)
                {
                    var available = group.IsValueChoice ? group.Options : all.Where(n => n.Choice == group);
                    replacement = available.FirstOrDefault(n => n.Visible)?.Name;
                    if (replacement == null)
                        throw new InvalidDataException($"Choice {group.Name ?? option} has no available member to replace CONFIG_{option}.");
                    SetValues(new Dictionary<string,string> { [replacement] = "y" });
                    explicitUserSelections.Remove(replacement);
                }
                warnings.Add($"Choice member CONFIG_{option} is unavailable; selected CONFIG_{replacement}.");
            }
            restoring = false;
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
                Session.RestoreSelections(beforeNative);
                DirtySelections(names, groups);
            }, loading: true);
            throw;
        }
        finally { restoring = false; }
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
                throw new InvalidDataException($"CONFIG_{option} maps to multiple choices. Select a member explicitly.");
        }
        return matches;
    }

    private static IEnumerable<TKey> DifferentKeys<TKey>(Dictionary<TKey,string> current, Dictionary<TKey,string> previous)
        where TKey : notnull => current.Keys.Union(previous.Keys).Where(key =>
            current.GetValueOrDefault(key) != previous.GetValueOrDefault(key));

    private void RestoreApplicable(Dictionary<string,string> pending, List<string> warnings)
    {
        void Apply(Dictionary<string,string> additions)
        {
            var combined = new Dictionary<string,string>(explicitUserSelections);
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
            foreach (var (name,value) in pending.ToArray())
            {
                try
                {
                    Apply(new Dictionary<string,string> { [name] = value });
                    pending.Remove(name);
                }
                catch (Exception ex) when (IsRejectedInput(ex)) { rejected.Add($"CONFIG_{name}={value} skipped: {ex.Message}"); }
            }
            if (previous == pending.Count)
            {
                // Two mutually constrained edits may only succeed together while a third is obsolete.
                foreach (var excluded in pending.Keys.ToArray())
                {
                    if (pending.Count < 3) break;
                    var rest = new Dictionary<string,string>(pending);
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
