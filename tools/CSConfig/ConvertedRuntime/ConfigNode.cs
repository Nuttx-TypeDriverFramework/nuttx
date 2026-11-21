namespace CSConfig.Runtime;

public sealed class ConfigNode
{
    internal ConfigNode(string kind, string? name, string prompt, string source, int line, ConfigNode? parent)
        => (Kind, Name, Prompt, Source, Line, Parent) = (kind, name, prompt, source, line, parent);
    public string SessionKey { get; internal set; } = "";
    public string? ChoiceKey { get; internal set; }
    public bool IsValueChoice => ChoiceKey != null;
    public ConfigNode? ChoiceGroup => Choice ?? OwnerChoice;
    internal ConfigNode? OwnerChoice;
    public string? OptionOwner { get; internal set; }
    internal List<ConfigNode> Candidates = [];
    public IReadOnlyList<ConfigNode> Options => Candidates.GroupBy(n => n.Name, StringComparer.Ordinal)
        .Select(group => group.FirstOrDefault(n => n.Visible) ?? group.First()).ToArray();
    internal global::CSConfig.AuthoringDemo.MenuNode? AliasCell;
    public string Kind { get; }
    public string? Name { get; }
    public string Prompt { get; internal set; }
    public string Source { get; internal set; }
    public int Line { get; internal set; }
    public int CsLine { get; internal set; }
    public string Type { get; internal set; } = "";
    public string Help { get; internal set; } = "";
    internal DeclarationBinding? AuthorState;
    internal Action<global::CSConfig.AuthoringDemo.IItem>? BindAuthor;
    internal global::CSConfig.AuthoringDemo.Item? GraphItem;
    internal DeclarationState? Scope => ScopeCell?.State.Value as DeclarationState;
    internal global::CSConfig.AuthoringDemo.MenuNode? ScopeCell;
    public string Value => AliasCell?.State.Value is SymbolState alias ? alias.Value : IsValueChoice ? GraphItem?.Node.Field?.SelectedKey ?? "" : LiveField is { } native ?
        (IsActive ? ConvertedConfig.NativeRaw(this, native) : Type == "bool" ? "n" : "") :
        GraphItem?.Node.Field?.DisplayValue ?? "";
    public bool IsActive => Active > 0;
    public bool Visible => LiveField?.IsVisible ?? (LiveMenu != null ? Parent!.Visible && LiveMenu.IsVisible : (Scope?.PromptLimit ?? 0) > 0);
    public bool Editable => Kind is "config" or "menuconfig" && Visible && GraphItem?.Node.Field is { IsReadOnly: false };
    public string Reason { get; internal set; } = "";
    public IReadOnlyList<ConfigNode> Children => Items;
    internal List<ConfigNode> Items { get; } = [];
    internal ConfigNode? Parent { get; }
    internal List<Statement> Dependencies { get; } = [];
    internal List<Statement> Defaults { get; } = [];
    internal List<Statement> Implies { get; } = [];
    internal List<Statement> Ranges { get; } = [];
    internal List<Statement> Visibility { get; } = [];
    internal bool Optional, Environment, Computed;
    internal int Active => LiveField != null ? (LiveField.IsActive ? Parent!.Active : 0) : LiveMenu != null ? (LiveMenu.IsActive ? Parent!.Active : 0) : Scope?.Active ?? 0;
    internal int PromptLimit => Scope?.PromptLimit ?? (Visible ? Parent?.PromptLimit ?? 2 : 0);
    internal ConfigNode? Choice;
    internal global::CSConfig.AuthoringDemo.Field? LiveField { get => IsLiveField ? GraphItem?.Node.Field : null; set => IsLiveField = value != null; }
    internal bool IsLiveField;
    internal global::CSConfig.AuthoringDemo.Menu? LiveMenu;
}
