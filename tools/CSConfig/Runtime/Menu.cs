using System.Globalization;
using System.Runtime.CompilerServices;

namespace CSConfig.AuthoringDemo;

public enum FieldKind { Choice, Integer, Boolean, Computed, Text, Hex, Tristate }
public sealed record Option(string Key, string Label);
public sealed record Candidate<T>(string Key, string Label, T Value);
public sealed record Field(string Key, string Label, IReadOnlyList<string> Path, FieldKind Kind,
    string DisplayValue, string? SelectedKey, IReadOnlyList<Option> Options, bool IsVisible = true)
{
    public bool IsActive { get; init; } = true;
    public bool IsReadOnly { get; init; }
    public string? UserValue { get; init; }
    public string? RequestedValue { get; init; }
    public IReadOnlyList<string> RequiredBy { get; init; } = [];
}
public sealed record MenuInfo(string Key, string Label, bool IsVisible = true, bool IsActive = true, bool IsReadOnly = false);
public sealed record UpdateInfo(long Sequence, IReadOnlyList<string> Evaluated, IReadOnlyList<string> Changed,
    IReadOnlyList<string> Removed, IReadOnlyList<string> ChangedMenus, TimeSpan Elapsed)
{
    public IReadOnlyList<string> MenuVisibilityChanged { get; init; } = [];
}

public sealed class Config<T> : Item
{
    internal Config(MenuSession session, MenuNode node) : base(session, node) { }
    public T Value
    {
        get { var state = Session.Read(Node); return state.Field!.IsActive ? (T)state.Value! : default!; }
        set => Session.Assign(Node, value);
    }
}

public sealed class Choice<T> : Item
{
    private readonly Func<Candidate<T>?> selected;
    private readonly Func<int> count;
    internal Choice(MenuSession session, MenuNode node, Func<Candidate<T>?> selected, Func<int> count) : base(session, node) => (this.selected, this.count) = (selected, count);
    public bool HasValue => selected() != null;
    public T Value => selected() is { } option ? option.Value : throw new InvalidOperationException("Choice has no candidates.");
    public int Count => count();
}

public interface IMenuContent
{
    void Define(IMenu menu);
}

public class MenuContent(Action<IMenu> describe) : IMenuContent
{
    public void Define(IMenu menu) => describe(menu);
}

public interface IMenu
{
    Menu Menu(string key, string label, Action<IMenu> define,
        [CallerLineNumber] int line = 0, [CallerFilePath] string source = "");
    T Menu<T>(string key, string label, Func<IMenu, T> define,
        [CallerLineNumber] int line = 0, [CallerFilePath] string source = "")
    {
        T result = default!;
        Menu(key, label, child => { result = define(child); }, line, source);
        return result;
    }
    void Branch(string key, Action<IMenu> define,
        [CallerLineNumber] int line = 0, [CallerFilePath] string source = "");
    Choice<T> Choice<T>(string key, string label, Func<IReadOnlyList<Candidate<T>>> options, string? defaultKey = null,
        [CallerLineNumber] int line = 0, [CallerFilePath] string source = "");
    Choice<T> Choice<T>(string key, string label, IReadOnlyList<Candidate<T>> options, string? defaultKey = null,
        [CallerLineNumber] int line = 0, [CallerFilePath] string source = "")
        => Choice(key, label, () => options, defaultKey, line, source);
    Config<T> Config<T>(string key, string label, T defaultValue,
        [CallerLineNumber] int line = 0, [CallerFilePath] string source = "") where T : struct, IParsable<T>;
    Config<T> Computed<T>(string key, string label, Func<T> calculate,
        [CallerLineNumber] int line = 0, [CallerFilePath] string source = "");
}

internal sealed partial class MenuScope(MenuSession session, MenuNode? owner, string prefix, string top, IReadOnlyList<string> path) : IMenu
{
    private MenuNode Register(string key, string? label, FieldKind? kind, int line = 0, string source = "", bool branch = false)
    {
        if (string.IsNullOrWhiteSpace(key) || key.Contains('/') || key.StartsWith('@'))
            throw new ArgumentException($"Invalid menu key '{key}'.");
        string name = prefix + (branch ? "@" : "") + key;
        var node = new MenuNode(name, prefix.Length == 0 && kind == null && !branch ? key : top, owner, kind)
        {
            SourceFile = source, SourceLine = line
        };
        if (prefix.Length == 0 && !branch && kind == null) node.TopMenu = new(key, label!);
        session.Register(node);
        return node;
    }

    public Menu Menu(string key, string label, Action<IMenu> define,
        [CallerLineNumber] int line = 0, [CallerFilePath] string source = "")
    {
        var node = Register(key, label, null, line, source);
        node.Label = label;
        var handle = new Menu(session, node);
        session.InScope(node, () => define(new MenuScope(session, node, node.Key + "/", node.Top, Array.AsReadOnly<string>([.. path, label]))));
        return handle;
    }

    public void Branch(string key, Action<IMenu> define,
        [CallerLineNumber] int line = 0, [CallerFilePath] string source = "")
    {
        var node = Register(key, null, null, line, source, branch: true);
        session.Initialize(node, () =>
        {
            session.ClearChildren(node);
            session.InScope(node, () => define(new MenuScope(session, node, prefix, top, path)));
            return default;
        });
    }

    public Choice<T> Choice<T>(string key, string label, Func<IReadOnlyList<Candidate<T>>> options, string? defaultKey = null,
        [CallerLineNumber] int line = 0, [CallerFilePath] string source = "")
    {
        var node = Register(key, label, FieldKind.Choice, line, source);
        session.Initialize(node, () =>
        {
            var items = options();
            var byKey = items.ToDictionary(option => option.Key, StringComparer.Ordinal);
            if (byKey.Keys.Any(string.IsNullOrWhiteSpace))
                throw new InvalidOperationException($"Empty candidate key in '{node.Key}'.");
            var fallback = (defaultKey == null ? null : byKey.GetValueOrDefault(defaultKey)) ?? items.FirstOrDefault();
            string? wanted = session.Desired(node.Key) ?? (session.Loading ? null : node.Field?.SelectedKey);
            var selected = wanted == null ? fallback : byKey.GetValueOrDefault(wanted);
            if (wanted != null && selected == null)
            {
                selected = fallback;
                session.Forget(node.Key);
                session.Warn($"{label}：原选择 {wanted} 已失效，{(selected == null ? "当前没有可选项" : $"已选用 {selected.Label}")}。");
            }
            else if (selected == null) session.Warn($"{label}：当前没有可选项。");
            var list = Array.AsReadOnly(items.Select(o => new Option(o.Key, o.Label)).ToArray());
            return new(selected, new(node.Key, label, path, FieldKind.Choice, selected?.Label ?? "", selected?.Key, list),
                items.ToArray());
        });
        Candidate<T>? Selected()
        {
            var state = session.Read(node);
            return state.Field!.IsActive ? (Candidate<T>?)state.Value : null;
        }
        // A non-sealed base or interface may contain menu objects alongside plain values.
        if (!typeof(T).IsSealed || typeof(IMenuContent).IsAssignableFrom(typeof(T)))
            Branch(key, active =>
            {
                if (Selected() is { Value: IMenuContent content } option)
                {
                    var owned = active.Menu(option.Key, option.Label, content.Define, line, source);
                    owned.Node.CandidateOf = node;
                    owned.Node.CandidateKey = option.Key;
                }
            }, line, source);
        return new(session, node, Selected, () => session.Read(node).Field!.Options.Count);
    }

    public Config<T> Config<T>(string key, string label, T defaultValue,
        [CallerLineNumber] int line = 0, [CallerFilePath] string source = "") where T : struct, IParsable<T>
    {
        var kind = typeof(T) == typeof(bool) ? FieldKind.Boolean : typeof(T) == typeof(int) ? FieldKind.Integer : throw new NotSupportedException("The demo editor supports integer and boolean inputs.");
        var node = Register(key, label, kind, line, source);
        session.Initialize(node, () =>
        {
            T value = defaultValue;
            if (session.Desired(node.Key) is { } raw)
            {
                if (!session.Loading && node.Field == null && !T.TryParse(raw, CultureInfo.InvariantCulture, out _))
                {
                    session.Forget(node.Key);
                    session.Warn($"{label}：保存值 {raw} 无效，已恢复默认值。");
                }
                else value = T.Parse(raw, CultureInfo.InvariantCulture);
            }
            string requested = Convert.ToString(value, CultureInfo.InvariantCulture)!;
            var requiredBy = session.ActiveRequirements(node);
            object effective = requiredBy.Count > 0 ? true : node.Assigned ?? (object)value;
            return new(effective, new Field(node.Key, label, path, kind, Convert.ToString(effective, CultureInfo.InvariantCulture)!, null, [])
                { UserValue = session.Requested(node.Key), RequestedValue = requested, RequiredBy = requiredBy });
        });
        return new(session, node);
    }

    public Config<T> Computed<T>(string key, string label, Func<T> calculate,
        [CallerLineNumber] int line = 0, [CallerFilePath] string source = "")
    {
        var node = Register(key, label, FieldKind.Computed, line, source);
        session.Initialize(node, () =>
        {
            T value = calculate();
            return new(value, new(node.Key, label, path, FieldKind.Computed, Convert.ToString(value, CultureInfo.InvariantCulture) ?? "", null, []));
        });
        return new(session, node);
    }
}
