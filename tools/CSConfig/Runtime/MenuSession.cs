using System.Globalization;
using System.Text.Json;

namespace CSConfig.AuthoringDemo;

public sealed partial class MenuSession
{
    private Dictionary<string, string> selections = new(StringComparer.Ordinal);
    public string Feedback { get; private set; } = "";

    public MenuSession(Action<IMenu> define)
    {
        declaring = true;
        try { Transaction(() => define(new MenuScope(this, null, "", "", []))); }
        finally { declaring = false; }
    }

    internal Dictionary<string,string> Baseline { get; } = new(StringComparer.Ordinal);
    internal string? Desired(string key) => Requested(key) ?? Baseline.GetValueOrDefault(key);
    internal string? Requested(string key) => selections.GetValueOrDefault(key);
    internal void Warn(string warning) => batch.Warnings.Add(warning);
    internal void Forget(string key)
    {
        if (selections.Remove(key, out var old)) batch.Undo.Push(() => selections[key] = old);
    }

    public void Edit(string key, string raw)
    {
        if (HostedEdit != null) { HostedEdit(key, raw); return; }
        Transaction(() => EditField(key, raw));
    }

    internal void EditField(string key, string raw)
    {
        if (!nodes.TryGetValue(key, out var node) || node.Field is not { } field)
            throw new ArgumentException($"Unknown active field '{key}'.");
        if (field.IsReadOnly) throw new InvalidOperationException($"'{key}' is read-only.");
        switch (field.Kind)
        {
            case FieldKind.Computed:
                throw new InvalidOperationException($"'{key}' is read-only.");
            case FieldKind.Choice:
                if (!field.Options.Any(option => option.Key == raw))
                    throw new ArgumentException($"Unknown option '{raw}' in '{key}'.");
                break;
            case FieldKind.Boolean:
                raw = bool.Parse(raw).ToString();
                break;
            case FieldKind.Integer:
                raw = int.Parse(raw, CultureInfo.InvariantCulture).ToString(CultureInfo.InvariantCulture);
                break;
        }
        if (node.Assigned is { } assigned)
        {
            batch.Undo.Push(() => node.Assigned = assigned);
            node.Assigned = null;
        }
        Forget(key);
        selections.Add(key, raw);
        batch.Undo.Push(() => selections.Remove(key));
        Invalidate(node);
    }

    public void Save(string path) { if (HostedSave != null) HostedSave(path); else WriteJson(path, selections, userFile: true); }

    private void WriteJson(string path, IReadOnlyDictionary<string, string> values, bool userFile = false)
    {
        if (batch != null) throw new InvalidOperationException("Configuration is still changing.");
        string temp = Path.GetFullPath(path) + "." + Guid.NewGuid().ToString("N") + ".tmp";
        try
        {
            using (var stream = File.Create(temp))
            using (var writer = new Utf8JsonWriter(stream, new JsonWriterOptions { Indented = true }))
            {
                writer.WriteStartObject();
                if (userFile)
                {
                    writer.WriteNumber("formatVersion", 1);
                    writer.WriteStartObject("selections");
                }
                foreach (var (key, value) in values) writer.WriteString(key, value);
                if (userFile) writer.WriteEndObject();
                writer.WriteEndObject();
                writer.Flush();
                stream.WriteByte((byte)'\n');
            }
            File.Move(temp, path, true);
        }
        finally { File.Delete(temp); }
    }

    public void Load(string path)
    {
        if (HostedLoad != null) { HostedLoad(path); return; }
        using var document = JsonDocument.Parse(File.ReadAllBytes(path));
        var root = document.RootElement;
        if (root.ValueKind != JsonValueKind.Object || !root.TryGetProperty("formatVersion", out var version) ||
            version.ValueKind != JsonValueKind.Number || !version.TryGetInt32(out var number) || number != 1 ||
            !root.TryGetProperty("selections", out var entries) || entries.ValueKind != JsonValueKind.Object)
            throw new InvalidDataException("Expected a version 1 selections file.");
        var next = new Dictionary<string, string>(StringComparer.Ordinal);
        foreach (var entry in entries.EnumerateObject())
            if (entry.Value.ValueKind != JsonValueKind.String || !next.TryAdd(entry.Name, entry.Value.GetString()!))
                throw new InvalidDataException($"Invalid selection '{entry.Name}'.");
        Transaction(() => RestoreSelections(next), loading: true);
    }

    internal void RestoreSelections(Dictionary<string,string> next)
    {
        var old = selections;
        selections = next;
        batch.Undo.Push(() => selections = old);
        foreach (string key in old.Keys.Concat(next.Keys).Distinct(StringComparer.Ordinal))
            if (old.GetValueOrDefault(key) != next.GetValueOrDefault(key) && nodes.TryGetValue(key, out var node) && node.Kind != null)
                Invalidate(node);
        // Restoring a file also resets implicit fallback choices that have no saved selection.
        foreach (var choice in choices)
            if (!selections.ContainsKey(choice.Key) && choice.Inputs.Count > 0) Invalidate(choice);
    }
}
