using System.Globalization;

namespace CSConfig.AuthoringDemo;

internal enum ItemFlag { Visible, Active, ReadOnly }
internal sealed record EventTrail(string Key, NodeState State, bool Visible, bool Active, bool ReadOnly, EventTrail? Parent);
public sealed class ConfigCycleException(string message) : InvalidOperationException(message);
internal sealed record Requirement(MenuNode Target, MenuNode Source, MenuNode Owner);

public static class BooleanRequirements
{
    public static void RequireTrue(this Config<bool> target, Config<bool> source)
        => target.Session.AddRequirement(target, source);
}

public sealed partial class MenuSession
{
    private EventTrail? currentEvent;

    private EventTrail FollowEvent(MenuNode node, EventTrail? parent)
    {
        var step = new EventTrail(node.Key, node.State, node.Visible, Active(node), ReadOnly(node), parent);
        int visits = 0;
        for (var prior = parent; prior != null; prior = prior.Parent)
        {
            if (prior.Key != step.Key) continue;
            // Repeated states catch oscillation. A non-repeating numeric feedback loop needs a bound.
            if (++visits < 64 && !(prior.State.SameValue(step.State) && Same(prior.State.Field, step.State.Field) &&
                prior.Visible == step.Visible && prior.Active == step.Active && prior.ReadOnly == step.ReadOnly)) continue;
            var path = new Stack<string>();
            for (var hop = step; hop != null; hop = hop.Parent) path.Push(hop.Key);
            throw new ConfigCycleException($"配置事件循环：{string.Join(" → ", path)}");
        }
        return step;
    }

    internal bool Active(MenuNode node)
    {
        for (MenuNode? current = node; current != null; current = current.Owner)
            if (!current.Active) return false;
        return true;
    }

    private static bool Locked(MenuNode node)
    {
        for (MenuNode? current = node; current != null; current = current.Owner)
            if (current.ReadOnly) return true;
        return node.Kind == FieldKind.Computed;
    }

    internal bool ReadOnly(MenuNode node) => Locked(node) || node.Field?.RequiredBy.Count > 0;
    private Field WithFlags(MenuNode node, Field field) => field with
    {
        IsVisible = Visible(node), IsActive = Active(node), IsReadOnly = Locked(node) || field.RequiredBy.Count > 0
    };

    internal void SetFlag(MenuNode node, ItemFlag flag, bool value)
    {
        if (!node.Attached) throw new InvalidOperationException($"Inactive declaration '{node.Key}'.");
        bool old = flag switch { ItemFlag.Visible => node.Visible, ItemFlag.Active => node.Active, _ => node.ReadOnly };
        if (old == value) return;
        if (batch == null) { ChangeItem(() => SetFlag(node, flag, value)); return; }

        void Capture(MenuNode item)
        {
            RememberItem(item);
            foreach (var child in item.Children) Capture(child);
        }
        void Write(bool val)
        {
            switch (flag)
            {
                case ItemFlag.Active: node.Active = val; break;
                case ItemFlag.ReadOnly: node.ReadOnly = val; break;
                default: node.Visible = val; break;
            }
        }
        if (flag == ItemFlag.Visible) RememberItem(node); else Capture(node);
        batch.Undo.Push(() => Write(old));
        Write(value);
        ApplyFlags(node);
    }

    private void ApplyFlags(MenuNode node)
    {
        if (node.Item is Menu) batch.MenuStates.Add(node.Key);
        if (node.Field is { } field)
        {
            var updated = WithFlags(node, field);
            if (!Same(field, updated))
            {
                var before = node.State;
                batch.Before.TryAdd(node.Key, field);
                batch.Undo.Push(() => node.State = before);
                node.State = before with { Field = updated };
                if (field.IsActive != updated.IsActive)
                {
                    batch.ChangedValues.Add(node);
                    Invalidate(node);
                }
            }
        }
        if (node.TopMenu is { } top)
        {
            var updated = top with { IsVisible = Visible(node), IsActive = Active(node), IsReadOnly = ReadOnly(node) };
            if (top != updated)
            {
                batch.TopVisibility.TryAdd(node.Key, top.IsVisible);
                batch.Undo.Push(() => menus[node.Key] = node.TopMenu = top);
                menus[node.Key] = node.TopMenu = updated;
            }
        }
        foreach (var child in node.Children) ApplyFlags(child);
    }

    internal void Assign<T>(MenuNode node, T value)
    {
        if (node.Kind == FieldKind.Computed) throw new InvalidOperationException($"'{node.Key}' is computed.");
        if (!node.Attached) throw new InvalidOperationException($"Inactive declaration '{node.Key}'.");
        if (batch == null) { Edit(node.Key, Convert.ToString(value, CultureInfo.InvariantCulture)!); return; }
        if (Equals(Read(node).Value, value)) return;
        var before = node.Assigned;
        batch.Undo.Push(() => node.Assigned = before);
        node.Assigned = value;
        Invalidate(node);
        Ensure(node);
    }

    internal void AddRequirement(Config<bool> target, Config<bool> source)
    {
        if (target.Session != source.Session || target.Node.Kind != FieldKind.Boolean)
            throw new ArgumentException("A boolean requirement needs an editable target and a source in the same session.");
        if (batch == null) { ChangeItem(() => AddRequirement(target, source)); return; }
        var owner = scope ?? source.Node;
        var rule = new Requirement(target.Node, source.Node, owner);
        if (target.Node.Requirements?.Contains(rule) == true) return;
        Attach(rule);
        batch.Undo.Push(() => Detach(rule));
        Invalidate(target.Node);
    }

    private static void Attach(Requirement rule)
    {
        (rule.Target.Requirements ??= []).Add(rule);
        (rule.Owner.OwnedRequirements ??= []).Add(rule);
        (rule.Source.ProvidedRequirements ??= []).Add(rule);
    }

    private static void Detach(Requirement rule)
    {
        rule.Target.Requirements!.Remove(rule);
        rule.Owner.OwnedRequirements!.Remove(rule);
        rule.Source.ProvidedRequirements!.Remove(rule);
    }

    private void ClearRequirements(MenuNode owner)
    {
        if (owner.OwnedRequirements == null && owner.ProvidedRequirements == null && owner.Requirements == null) return;
        foreach (var rule in (owner.OwnedRequirements ?? []).Concat(owner.ProvidedRequirements ?? []).Concat(owner.Requirements ?? []).Distinct().ToArray())
        {
            Detach(rule);
            batch.Undo.Push(() => Attach(rule));
            if (rule.Target.Attached) Invalidate(rule.Target);
        }
    }

    internal IReadOnlyList<string> ActiveRequirements(MenuNode target)
    {
        if (target.Requirements == null) return [];
        var active = new List<string>();
        foreach (var rule in target.Requirements)
        {
            if (!rule.Source.Attached) continue;
            var source = Read(rule.Source);
            if (source.Field!.IsActive && source.Value is true) active.Add(rule.Source.Key);
        }
        return active.Distinct(StringComparer.Ordinal).Order(StringComparer.Ordinal).ToArray();
    }

    public IReadOnlyDictionary<string, string> EffectiveValues()
    {
        var values = new SortedDictionary<string, string>(StringComparer.Ordinal);
        foreach (var field in Fields)
            if (field.IsActive && (field.Kind != FieldKind.Choice || field.SelectedKey != null))
                values.Add(field.Key, field.SelectedKey ?? field.DisplayValue);
        return values;
    }

    public void ExportEffective(string path) { if (HostedExport != null) HostedExport(path); else WriteJson(path, EffectiveValues()); }
}
