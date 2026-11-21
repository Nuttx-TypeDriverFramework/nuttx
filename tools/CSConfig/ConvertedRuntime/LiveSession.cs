using Live = CSConfig.AuthoringDemo;

namespace CSConfig.Runtime;

public sealed partial class ConvertedConfig
{
    readonly Dictionary<ConfigNode,(string Key, Live.IMenuContent Content)> liveMounts = [];
    readonly Dictionary<ConfigNode,Live.Menu> mountedMenus = [];
    readonly Dictionary<ConfigNode,Live.Menu> importedMenus = [];
    readonly Dictionary<ConfigNode,Live.BoundItem> bindings = [];
    readonly Dictionary<string,ConfigNode> sessionNodes = new(StringComparer.Ordinal);
    readonly Dictionary<string,ConfigNode> nativeNodes = new(StringComparer.Ordinal);
    readonly Dictionary<string,string> mountPrefixes = new(StringComparer.Ordinal);
    public Live.MenuSession Session { get; private set; } = null!;
    public event EventHandler? Changed { add => Session.Changed += value; remove => Session.Changed -= value; }
    public long StructureVersion { get; private set; }

    void CreateSession()
    {
        Session = new Live.MenuSession(root => BindTree(root, roots));
        RefreshNativeNodes();
        Session.HostedEdit = (key, raw) =>
        {
            var node = sessionNodes[key];
            if (node.Kind == "choice")
            {
                if (node.Scope?.Locked == true) throw new ArgumentException("Choice is read-only.");
                var member = node.Options.FirstOrDefault(child => child.Name == raw && child.Visible)
                    ?? throw new ArgumentException($"Unknown choice member {raw}.");
                if (node.IsValueChoice) PickOption(node,member);
                else SetValue(member,"y");
                return;
            }
            var value = node.Type == "bool" && bool.TryParse(raw, out bool bit) ? bit ? "y" : "n" : raw;
            if (Session.Editing) AssignFromEvent(node,value);
            else SetValue(node,value);
        };
        Session.HostedChange = change => RunGraphEdit(change);
        Session.HostedSave = SaveUserConfig;
        Session.HostedLoad = path => Session.RestoreWarnings = LoadUserConfig(path);
        Session.HostedExport = ExportHeader;
    }

    void BindTree(Live.IMenu parent, List<ConfigNode> nodes)
    {
        int ordinal = 0;
        foreach (var node in nodes)
        {
            // Imported declarations may repeat a symbol or have no name. Their JSON identity remains the symbol.
            string key = "d" + ordinal++ + "_" + node.Name;
            Live.Item item;
            if (liveMounts.TryGetValue(node, out var block))
            {
                var mount = parent.Menu(block.Key, node.Prompt, block.Content.Define);
                mountedMenus.Add(node, mount);
                mountPrefixes.Add(node.Source + ":" + block.Key + "/", mount.Node.Key + "/");
                item = mount;
            }
            else if (node.Kind is "config" or "menuconfig")
            {
                var kind = node.Type switch {
                    "bool" => Live.FieldKind.Boolean, "tristate" => Live.FieldKind.Tristate,
                    "int" => Live.FieldKind.Integer, "hex" => Live.FieldKind.Hex, _ => Live.FieldKind.Text
                };
                var field = ((Live.MenuScope)parent).Bind(key, node.Prompt, kind);
                bindings.Add(node, field);
                item = field;
            }
            else
            {
                var menu = parent.Menu(key, node.Prompt, child => BindTree(child, node.Items));
                importedMenus.Add(node, menu);
                item = menu;
            }
            node.GraphItem = item;
            node.SessionKey = item.Node.Key;
            item.Help = node.Help;
            sessionNodes.Add(node.SessionKey, node);
        }
    }

    void RefreshNativeNodes()
    {
        var present = new HashSet<string>(StringComparer.Ordinal);
        foreach (var (mount, menu) in mountedMenus)
            Visit(menu.Node, mount);
        foreach (var (key, old) in nativeNodes.Where(p => !present.Contains(p.Key)).ToArray())
        {
            if (old.Name != null) { symbols[old.Name].Remove(old); if (symbols[old.Name].Count == 0) symbols.Remove(old.Name); }
            old.Parent!.Items.Remove(old);
            all.Remove(old);
            nativeNodes.Remove(key);
            sessionNodes.Remove(key);
            StructureVersion++;
        }

        void Visit(Live.MenuNode owner, ConfigNode parent)
        {
            static IEnumerable<Live.MenuNode> Children(Live.MenuNode parent)
            {
                foreach (var child in parent.Children)
                    if (child.Item != null) yield return child;
                    else foreach (var nested in Children(child)) yield return nested;
            }
            List<ConfigNode>? ordered = null;
            foreach (var child in Children(owner))
            {
                present.Add(child.Key);
                var field = child.Field;
                var choice = child.CandidateOf == null ? null : nativeNodes.GetValueOrDefault(child.CandidateOf.Key);
                var displayParent = choice ?? parent;
                if (!nativeNodes.TryGetValue(child.Key, out var node))
                {
                    string? name = field == null ? null : field.Key[(field.Key.LastIndexOf('/') + 1)..];
                    if (name != null && symbols.TryGetValue(name, out var existing) &&
                        existing.Any(d => d.LiveField == null || Session.Find(d.SessionKey) != null))
                        throw new InvalidDataException($"Duplicate live configuration symbol {name} at {child.Key}.");
                    node = Add(field == null ? "menu" : "config", name, field?.Label ?? child.Label,
                        child.SourceFile, child.SourceLine, displayParent, child.SourceLine);

                    node.SessionKey = child.Key;
                    nativeNodes.Add(child.Key, node);
                    sessionNodes.Add(child.Key, node);
                    StructureVersion++;
                }
                node.Source = child.SourceFile;
                node.Line = node.CsLine = child.SourceLine;
                node.OwnerChoice = choice;
                node.OptionOwner = child.CandidateKey;
                node.GraphItem = child.Item;
                node.LiveField = field;
                node.LiveMenu = child.Item as Live.Menu;
                node.Help = child.Item!.Help;
                if (field != null)
                {
                    node.Type = NativeType(field, child.State.Value);
                    node.Computed = field.Kind == Live.FieldKind.Computed;
                }
                if (choice == null) (ordered ??= []).Add(node);
                Visit(child, node);
            }
            if (ordered != null && !parent.Items.SequenceEqual(ordered))
            {
                parent.Items.Clear();
                parent.Items.AddRange(ordered);
                StructureVersion++;
            }
        }
    }

    static string NativeType(Live.Field field, object? value) => field.Kind switch {
        Live.FieldKind.Boolean => "bool", Live.FieldKind.Integer => "int", Live.FieldKind.Choice => "choice",
        Live.FieldKind.Computed when value is bool => "bool",
        Live.FieldKind.Computed when value is int or long or uint or ulong or short or ushort or byte or sbyte => "int",
        _ => "string"
    };

    internal static string NativeRaw(ConfigNode node, Live.Field field) => node.Type switch {
        "bool" => bool.Parse(field.DisplayValue) ? "y" : "n",
        "choice" => field.SelectedKey ?? "", _ => field.DisplayValue
    };
    static string EditorRaw(ConfigNode node, string raw) => node.Type == "bool" ? (raw == "y").ToString() : raw;

    void ApplyNativeBaseline()
    {
        Session.Transaction(() =>
        {
            foreach (var n in nativeNodes.Values)
                if (n.Name != null && requested.Remove(n.Name, out var raw))
                {
                    Session.Baseline[n.SessionKey] = EditorRaw(n, raw);
                    Session.Recalculate(n.SessionKey);
                }
        });
        RefreshNativeNodes();
    }

    Dictionary<string,string> SavedNativeSelections(SortedDictionary<string,SavedValue> selections)
    {
        var saved = new Dictionary<string,string>(StringComparer.Ordinal);
        foreach (var (prefix, scope) in mountPrefixes)
            foreach (var (key, value) in Session.Selections)
                if (key.StartsWith(scope, StringComparison.Ordinal))
                {
                    string relative = key[scope.Length..];
                    if (!relative.Contains('/') && nativeNodes.TryGetValue(key, out var node) && Session.NodeFor(key).Owner?.Item is Live.Menu)
                        selections.Add(node.Name!, new(node.Type == "bool" ? bool.Parse(value) ? "y" : "n" : value, node.Type));
                    else saved.Add(prefix + relative, value);
                }
        return saved;
    }

    Dictionary<string,string> NativePaths(Dictionary<string,string>? saved, List<string> warnings)
    {
        var restored = new Dictionary<string,string>(StringComparer.Ordinal);
        if (saved == null) return restored;
        foreach (var (key,value) in saved)
        {
            var prefix = mountPrefixes.Keys.FirstOrDefault(prefix => key.StartsWith(prefix, StringComparison.Ordinal));
            if (prefix == null) warnings.Add($"Live menu for {key} is no longer declared; skipped.");
            else restored.Add(mountPrefixes[prefix] + key[prefix.Length..], value);
        }
        return restored;
    }
}
