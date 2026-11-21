namespace CSConfig.AuthoringDemo;

internal sealed record RuleCell(Func<object?>? Evaluate = null, Action<object?, object?>? Changed = null,
    Func<object?, object?, bool>? Equal = null);

public sealed partial class MenuSession
{
    private readonly Dictionary<string, MenuNode> rules = new(StringComparer.Ordinal);

    internal MenuNode NewRule(string key, object? initial)
    {
        var node = new MenuNode(key, "", null, null) { Rule = new(), State = new(initial, null), Attached = true };
        rules.Add(key, node);
        OnRollback(() => { rules.Remove(key); node.Attached = false; });
        return node;
    }

    internal void DefineRule(MenuNode cell, Func<object?> evaluate, Action<object?, object?>? changed = null,
        Func<object?, object?, bool>? equal = null)
    {
        var previous = cell.Rule;
        OnRollback(() => cell.Rule = previous);
        cell.Rule = new(evaluate, changed, equal);
        DirtyRule(cell);
    }

    internal object? ReadRule(MenuNode cell)
    {
        if (!cell.Attached) throw new InvalidOperationException($"Inactive declaration '{cell.Key}'.");
        reads?.Add(cell);
        return cell.State.Value;
    }

    internal void DirtyRule(MenuNode cell)
    {
        if (batch.Pending.Add(cell)) batch.Work.Enqueue(cell);
    }

    internal void OnRollback(Action undo) => batch.Undo.Push(undo);

    private void WakeRuleConsumers(MenuNode source)
    {
        foreach (var consumer in source.Consumers)
            if (consumer.Rule != null) DirtyRule(consumer);
    }

    private void RunRule(MenuNode cell)
    {
        var rule = cell.Rule!;
        if (rule.Evaluate == null) return;
        int runs = batch.RuleRuns.GetValueOrDefault(cell) + 1;
        if (runs > 1024) throw new ConfigCycleException($"Configuration rule '{cell.Key}' did not settle.");
        batch.RuleRuns[cell] = runs;
        batch.Evaluated.Add(cell.Key);

        var parentReads = reads;
        var inputs = new HashSet<MenuNode>();
        object? value;
        reads = inputs;
        try { value = rule.Evaluate(); }
        finally { reads = parentReads; }

        var old = cell.State;
        var oldInputs = cell.Inputs;
        Subscribe(cell, inputs);
        OnRollback(() => { cell.State = old; Subscribe(cell, oldInputs); });
        if (rule.Equal?.Invoke(old.Value, value) ?? Equals(old.Value, value)) return;
        cell.State = new(value, null);
        foreach (var consumer in cell.Consumers) Invalidate(consumer);
        rule.Changed?.Invoke(old.Value, value);
    }
}
