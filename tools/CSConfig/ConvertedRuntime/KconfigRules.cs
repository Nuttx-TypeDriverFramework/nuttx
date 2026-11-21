namespace CSConfig.Runtime;

internal sealed record DeclarationState(int Active, int PromptLimit, string Reason, bool Locked = false);
internal sealed record SymbolState(string Value, bool Emitted);

public sealed partial class ConvertedConfig
{
    DeclarationState ScopeRule(ConfigNode node)
    {
        var parent = node.Parent == null ? null : ReadScope(node.Parent);
        int active = parent?.Active ?? 2;
        string reason = active == 0 ? parent!.Reason : "";
        if (node.AuthorState is { Active:false }) { active = 0; reason = "Disabled by menu"; }
        foreach (var dependency in node.Dependencies)
        {
            if (active == 0) break;
            active = Math.Min(active, Condition(dependency));
            if (active == 0) reason = $"{dependency.Text} ({Location(node.Source, dependency)})";
        }

        int prompt = Math.Min(active, parent?.PromptLimit ?? 2);
        if (node.AuthorState is { Visible:false }) prompt = 0;
        foreach (var visibility in node.Visibility)
        {
            if (prompt == 0) break;
            prompt = Math.Min(prompt, Condition(visibility));
            if (prompt == 0) reason = $"Prompt condition at {Location(node.Source, visibility)}";
        }
        if (node.Prompt.Length == 0 && node.Kind != "if") prompt = 0;
        if (prompt == 0 && reason.Length == 0)
            reason = node.Prompt.Length == 0 ? "No user prompt" :
                parent?.Reason is { Length: > 0 } parentReason ? parentReason : "Hidden";
        return new(active, prompt, reason, parent?.Locked == true || node.AuthorState?.Locked == true);
    }

    SymbolState SymbolRule(string name, List<ConfigNode> definitions)
    {
        string type = definitions.FirstOrDefault(node => node.Type.Length != 0)?.Type ?? "";
        bool flag = type is "bool" or "tristate";
        int visible = 0, active = 0;
        ConfigNode? group = null;
        foreach (var node in definitions)
        {
            var scope = ReadScope(node);
            visible = Math.Max(visible, scope.PromptLimit);
            active = Math.Max(active, scope.Active);
            if (scope.PromptLimit > 0 && node.Choice != null) group = node.Choice;
        }

        bool emitted = !definitions.Any(node => node.Environment);
        if (group != null) return new(ReadChoice(group) == name ? "y" : "n", emitted);

        string value = flag ? "n" : "";
        int limit = 0;
        bool userValue = false;
        if (visible > 0 && !definitions.Any(node => node.Computed) &&
            (assigned.TryGetValue(name, out var input) || requested.TryGetValue(name, out input)))
        {
            value = input;
            limit = visible;
            userValue = true;
        }
        else
        {
            foreach (var node in definitions)
            {
                int scope = ReadScope(node).Active;
                if (scope == 0) continue;
                foreach (var rule in node.Defaults)
                {
                    limit = Math.Min(scope, Condition(rule));
                    if (limit == 0) continue;
                    value = rule.Value!(context);
                    break;
                }
                if (limit > 0) break;
            }
        }

        if (flag)
        {
            int rank = Math.Min(RuleContext.Rank(value), limit);
            if (!userValue && active > 0) rank = Math.Max(rank, Math.Min(active, ReadFloor(name, implied: true)));
            rank = Math.Max(rank, ReadFloor(name, implied: false));
            value = RuleContext.Tri(rank == 1 && (type == "bool" || !Modules) ? 2 : rank);
        }
        else if (type is "int" or "hex")
        {
            foreach (var node in definitions)
            {
                if (ReadScope(node).Active == 0) continue;
                var range = node.Ranges.FirstOrDefault(rule => Condition(rule) > 0);
                if (range == null) continue;
                string lower = range.Value!(context), upper = range.Upper!(context);
                if (RuleContext.Compare(value, lower) < 0) value = lower;
                if (RuleContext.Compare(value, upper) > 0) value = upper;
                break;
            }
        }
        return new(value, emitted && (visible > 0 || limit > 0 || flag && value != "n"));
    }

    string? ChoiceRule(ConfigNode choice, List<ConfigNode> members)
    {
        if (ReadScope(choice).PromptLimit == 0) return null;
        bool Available(string? name) =>
            name != null && members.Any(member => member.Name == name && ReadScope(member).PromptLimit > 0);

        if (picked.TryGetValue(choice, out var selected) && Available(selected)) return selected;
        if (choice.Optional) return null;
        foreach (var rule in choice.Defaults)
            if (Condition(rule) > 0 && (rule.CandidateSymbol?.Invoke() ?? rule.Text) is { } key && Available(key)) return key;
        return members.FirstOrDefault(member => ReadScope(member).PromptLimit > 0)?.Name;
    }

    int ImplyRule(ConfigNode source, Statement rule)
    {
        int active = ReadScope(source).Active;
        if (active == 0) return 0;
        int rank = Math.Min(active, RuleContext.Rank(ReadSymbol(source.Name!)));
        return rank == 0 ? 0 : Math.Min(rank, Condition(rule));
    }

    Dictionary<string, int> EffectRule(ConfigNode? scope, string source, Statement rule)
    {
        var writes = new Dictionary<string, int>(StringComparer.Ordinal);
        int active = scope == null ? 2 : ReadScope(scope).Active;
        if (active == 0) return writes;
        var previousWrites = context.Writes;
        int previousLimit = context.WriteLimit;
        try
        {
            context.Writes = writes;
            context.WriteLimit = active;
            rule.Effect!();
        }
        finally
        {
            context.Writes = previousWrites;
            context.WriteLimit = previousLimit;
        }
        return writes;
    }

    void ValidateRule(ConfigNode? scope, string source, Statement rule)
    {
        if ((scope == null || ReadScope(scope).Active > 0) && Condition(rule) == 0)
            throw new ArgumentException($"{rule.Text} ({Location(source, rule)})");
    }
}
