namespace CSConfig.Runtime;

public sealed partial class ConvertedConfig
{
    readonly Dictionary<string, Action<IMenu>> files = new(StringComparer.Ordinal);
    readonly Dictionary<Action<IMenu>, string> moduleSources = [];
    readonly Dictionary<ConfigMount, ConfigModule> mounted = [];
    readonly Dictionary<string, string> appMenus = new(StringComparer.Ordinal);
    readonly HashSet<string> reached = new(StringComparer.Ordinal), loading = new(StringComparer.Ordinal);
    readonly List<ConfigNode> all = [], roots = [], choices = [];
    readonly Dictionary<string, List<ConfigNode>> symbols = new(StringComparer.Ordinal);
    readonly List<string> diagnostics = [];
    readonly RuleContext context = new();
    public IEnumerable<string> Sources => files.Keys;
    public IReadOnlyList<ConfigNode> Roots => roots;
    public IReadOnlyList<string> Diagnostics => diagnostics;
    public IReadOnlyList<string> UnreachableSources { get; private set; } = [];
    string? moduleSymbol;
    string? customerRoot;
    readonly Dictionary<string, bool> matchingSources = new(StringComparer.Ordinal);

    public static ConvertedConfig Load(string? customerRoot = null, string? baselinePath = null,
        bool includeMigrationLocations = false, IReadOnlyDictionary<ConfigMount, ConfigModule>? mounts = null)
    {
        var model = new ConvertedConfig { userProfile = "compiled" };
        if (includeMigrationLocations && customerRoot != null) model.customerRoot = Path.GetFullPath(customerRoot);
        SidecarCatalogLoader.RegisterRepo(customerRoot, model.Register);
        SidecarIndex.RegisterMenus(model.appMenus.Add);
        model.Bind(mounts);
        model.ReadFile("nuttx/CSConfig.cs", null);
        model.Finish(baselinePath);
        return model;
    }

    public static ConvertedConfig FromModule(ConfigModule entry, IReadOnlyDictionary<ConfigMount, ConfigModule>? mounts = null)
    {
        var model = new ConvertedConfig();
        model.Register(entry.Source, entry.Define);
        model.Bind(mounts);
        model.ReadFile(entry.Source, null);
        model.Finish(null);
        return model;
    }

    public static ConvertedConfig FromMenu(string source, Menu root) =>
        FromModule(new(source, scope => ((MenuScope)scope).Definition.Children.Add(root.Attach() ??
            throw new InvalidOperationException("A menu instance already belongs to another session."))));

    public static ConvertedConfig LoadAuthoringExample()
    {
        var example = FromModule(SidecarCatalogLoader.LoadAuthoringExampleModule());
        example.userProfile = "authoring-example";
        return example;
    }

    void Register(string source, Action<IMenu> define)
    {
        files.Add(source, define);
        moduleSources.Add(define, source);
    }

    void Bind(IReadOnlyDictionary<ConfigMount, ConfigModule>? mounts)
    {
        if (mounts == null) return;
        foreach (var (slot, module) in mounts)
        {
            if (!moduleSources.ContainsKey(module.Define)) Register(module.Source, module.Define);
            mounted.Add(slot, module);
        }
    }

    void Finish(string? baselinePath)
    {
        foreach (var n in all)
            if (n.Type is "int" or "hex" or "string") n.Choice = null;
        UnreachableSources = files.Keys.Except(reached).Order(StringComparer.Ordinal).ToArray();
        ReadUnreachable();
        AttachChoiceContent();
        CreateSession();
        if (baselinePath != null) ReadBaseline(baselinePath);
        foreach (var n in all) if (n.GraphItem != null) n.BindAuthor?.Invoke(n.GraphItem);
        Session.InitializeGraph(InitializeRules);
        if (baselinePath != null)
        {
            CheckBaseline();
            if (boardIdentity != null) CaptureBoardDefaults();
        }
        foreach (var (name, value) in requested) initialRequested.Add(name, value);
        foreach (var (choice, member) in picked) initialPicked.Add(choice, member);
    }

    ConfigNode Add(string kind, string? name, string? prompt, string source, int line, ConfigNode? parent, int csLine = 0)
    {
        var node = new ConfigNode(kind, name, prompt ?? "", source, line, parent) { CsLine = csLine };
        all.Add(node);
        var display = parent;
        while (display?.Kind == "if") display = display.Parent;
        if (kind is not ("if" or "candidate")) (display?.Items ?? roots).Add(node);
        if (kind is "config" or "menuconfig" or "candidate")
        {
            if (!symbols.TryGetValue(name!, out var definitions)) symbols.Add(name!, definitions = []);
            definitions.Add(node);
            for (var p = parent; p != null; p = p.Parent)
                if (p.Kind == "choice")
                {
                    if (!p.IsValueChoice || kind == "candidate") { node.Choice = p; p.Candidates.Add(node); }
                    break;
                }
        }
        if (kind == "choice") choices.Add(node);
        return node;
    }

    void AttachChoiceContent()
    {
        static ConfigNode? DisplayParent(ConfigNode? parent)
        {
            while (parent?.Kind == "if") parent = parent.Parent;
            return parent;
        }

        static ConfigNode? LocalChoice(ConfigNode[] groups, ConfigNode? scope)
        {
            for (var container = scope; container != null; container = container.Parent)
            {
                if (groups.Contains(container)) return container;
                var local = groups.Where(group => group.Parent == container).Take(2).ToArray();
                if (local.Length == 1) return local[0];
            }
            return null;
        }
        foreach (var duplicates in choices.Where(c => c.IsValueChoice).GroupBy(c => c.ChoiceKey).Where(g => g.Count() > 1))
            foreach (var group in duplicates)
                group.ChoiceKey += "/" + (group.Candidates.Select(c => c.Name).Order(StringComparer.Ordinal).FirstOrDefault() ?? group.Source);
        foreach (var duplicates in choices.Where(c => c.IsValueChoice).GroupBy(c => c.ChoiceKey)
            .Where(g => g.Select(c => c.Source).Distinct(StringComparer.Ordinal).Skip(1).Any()))
            foreach (var group in duplicates) group.ChoiceKey += "/" + group.Source;
        foreach (var duplicates in choices.Where(c => c.IsValueChoice).GroupBy(c => c.ChoiceKey)
            .Where(g => g.Select(c => c.CsLine).Distinct().Skip(1).Any()))
            foreach (var group in duplicates) group.ChoiceKey += "/" + group.CsLine;
        foreach (var node in all)
        {
            if (node.Kind is "if" or "candidate") continue;
            for (var scope = node.Parent; scope?.Kind == "if"; scope = scope.Parent)
            {
                if (scope.OptionOwner is not { } symbol || !symbols.TryGetValue(symbol, out var aliases)) continue;
                var owners = aliases.Where(a => a.Kind == "candidate").Select(a => a.Choice!).Distinct().ToArray();
                var group = owners.Length == 1 ? owners[0] : LocalChoice(owners, scope.Parent);
                if (group == null) continue;
                node.OptionOwner = symbol;
                node.OwnerChoice = group;
                var oldParent = DisplayParent(scope.Parent);
                if (oldParent == group || oldParent != DisplayParent(group.Parent) || node == group) break;
                (oldParent?.Items ?? roots).Remove(node);
                group.Items.Add(node);
                break;
            }
        }
    }

    IEnumerable<Statement> ReadDeclarations(string path)
    {
        var builder = new SidecarBuilder();
        files[path](builder);
        if (!matchingSources.TryGetValue(path, out bool matches))
        {
            matches = customerRoot != null && SidecarIndex.MatchesSource(path, customerRoot);
            matchingSources[path] = matches;
        }
        foreach (var row in builder.Statements)
            yield return row with { CsLine = row.Line, Line = matches ? SidecarIndex.OriginalLine(path, row.Line) : 0 };
    }

    static string Location(string source, Statement s)
    {
        return s.Line > 0 ? $"{SidecarIndex.OriginalSource(source)}:{s.Line} ({source}:{s.CsLine})" : $"{source}:{s.CsLine}";
    }

    void ReadFile(string path, ConfigNode? container)
    {
        if (!loading.Add(path)) throw new InvalidDataException($"Recursive C# source {path}");
        reached.Add(path);
        var parent = container;
        ConfigNode? current = null;
        foreach (var s in ReadDeclarations(path))
        {
            switch (s.Keyword)
            {
                case "config": case "menuconfig": case "candidate":
                    current = Add(s.Keyword, s.Text, null, path, s.Line, parent, s.CsLine);
                    current.BindAuthor = s.BindItem;
                    current.AuthorState = s.AuthorState;
                    break;
                case "menu": case "choice": case "if":
                    parent = current = Add(s.Keyword, s.Keyword == "choice" ? s.Text : null, s.Keyword == "menu" ? s.Text : null, path, s.Line, parent, s.CsLine);
                    current.BindAuthor = s.BindItem;
                    current.AuthorState = s.AuthorState;
                    current.ChoiceKey = s.ChoiceKey;
                    if (s.Keyword == "if") { current.Dependencies.Add(s); current.OptionOwner = s.OptionOwner?.Invoke(); }
                    break;
                case "endmenu": case "endif": case "endchoice":
                    if (parent?.Kind != s.Keyword[3..] || parent == container)
                        throw new InvalidDataException($"Unbalanced {s.Keyword} at {Location(path, s)}");
                    parent = parent.Parent;
                    current = null;
                    break;
                case "include":
                    Include(s.Module!, parent);
                    current = null;
                    break;
                case "mount":
                    Mount(path, s, parent);
                    current = null;
                    break;
                case "comment":
                    current = Add(s.Keyword, null, s.Text, path, s.Line, parent, s.CsLine);
                    break;
                case "effect": effects.Add((parent, path, s)); break;
                case "require": constraints.Add((parent, path, s)); break;
                case "mainmenu": break;
                case "prompt": SetPrompt(current!, s); break;
                case "bool": case "boolean": case "int": case "hex": case "tristate": case "string":
                    current!.Type = s.Keyword == "boolean" ? "bool" : s.Keyword;
                    if (s.Text != null) SetPrompt(current, s);
                    break;
                case "def_bool": case "def_tristate":
                    current!.Type = s.Keyword[4..];
                    current.Defaults.Add(s);
                    break;
                case "computed": current!.Computed = true; current.Defaults.Add(s); break;
                case "default": current!.Defaults.Add(s); break;
                case "help": current!.Help = s.Text!; break;
                case "depends": current!.Dependencies.Add(s); break;
                case "visible": current!.Visibility.Add(s); break;
                case "range": current!.Ranges.Add(s); break;
                case "imply": current!.Implies.Add(s); break;
                case "optional": current!.Optional = true; break;
                case "option" when s.Text!.StartsWith("env="): current!.Environment = true; break;
                case "option" when s.Text == "modules": case "modules": moduleSymbol = current!.Name; break;
                default: throw new InvalidDataException($"Unknown {s.Keyword} at {Location(path, s)}");
            }
        }
        if (parent != container) throw new InvalidDataException($"Unclosed block in {path}");
        loading.Remove(path);
    }

    static void SetPrompt(ConfigNode node, Statement s)
    {
        node.Prompt = s.Text!;
        if (s.Condition != null) node.Visibility.Add(s);
    }

    void Include(Action<IMenu> module, ConfigNode? parent)
    {
        if (!moduleSources.TryGetValue(module, out var source))
        {
            // A standalone host can also compose delegates from assemblies outside the built-in catalog.
            source = $"{module.Method.DeclaringType?.FullName}.{module.Method.Name}";
            Register(source, module);
        }
        // The selected board and SoC hardware declaration resolves architecture, SoC and board choices
        // while keeping the matching architecture and family OS menus active.
        if (HardwareProfile != null)
        {
            string arch = HardwareProfile.Hardware.Architecture;
            if (source.StartsWith("nuttx/arch/", StringComparison.Ordinal) &&
                source != "nuttx/arch/CSConfig.cs" &&
                source != $"nuttx/arch/{arch}/CSConfig.cs" &&
                (HardwareProfile.ArchFamily is not { Length: > 0 } family ||
                 !source.StartsWith($"nuttx/arch/{arch}/src/{family}/", StringComparison.Ordinal)))
                return;
            if (source.StartsWith("nuttx/boards/", StringComparison.Ordinal) &&
                source != "nuttx/boards/CSConfig.cs")
                return;
        }
        ReadFile(source, parent);
    }

    void Mount(string path, Statement s, ConfigNode? parent)
    {
        var slot = s.Slot!.Value;
        if (mounted.TryGetValue(slot, out var supplied)) { Include(supplied.Define, parent); return; }
        if (slot == ConfigMount.Applications && selectedWorkspace) { ReadSelectedRoots("apps/", parent); return; }
        if (slot == ConfigMount.Applications && appMenus.ContainsKey("apps")) { ReadApps("apps", parent); return; }
        if (s.Required)
            throw new InvalidDataException($"Required C# module mount {slot} is missing at {Location(path, s)}");
        if (slot is ConfigMount.ExternalKernel or ConfigMount.ExternalApplications &&
            files.ContainsKey("nuttx/dummy/CSConfig.cs"))
            ReadFile("nuttx/dummy/CSConfig.cs", parent);
        diagnostics.Add($"{Location(path, s)} — optional C# module mount {slot} is empty.");
    }

    void ReadApps(string directory, ConfigNode? parent)
    {
        // A directory can supply both a grouping menu and its own configuration module.
        var dirs = files.Keys.Where(k => k.StartsWith(directory + "/") && k.EndsWith("/CSConfig.cs"))
            .Select(k => k[..^"/CSConfig.cs".Length]).Concat(appMenus.Keys)
            .Where(d => d.StartsWith(directory + "/") && d.LastIndexOf('/') == directory.Length)
            .Distinct().Order(StringComparer.Ordinal);
        foreach (var dir in dirs)
        {
            if (appMenus.TryGetValue(dir, out var title))
                ReadApps(dir, Add("menu", null, title, "nuttx/tools/CSConfig/Convert/ApplicationMenus.cs", 0, parent));
            if (files.ContainsKey(dir + "/CSConfig.cs")) ReadFile(dir + "/CSConfig.cs", parent);
        }
    }
}
