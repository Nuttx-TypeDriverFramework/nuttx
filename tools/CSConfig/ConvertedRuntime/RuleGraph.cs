using Live = CSConfig.AuthoringDemo;

namespace CSConfig.Runtime;

public sealed partial class ConvertedConfig
{
    readonly Dictionary<string,Live.MenuNode> values = new(StringComparer.Ordinal);
    readonly Dictionary<ConfigNode,Live.MenuNode> choiceCells = [], displays = [];
    readonly Dictionary<string, List<(Live.MenuNode Cell,string Source,Statement Rule)>> floors = new(StringComparer.Ordinal);
    readonly Dictionary<string,List<Live.MenuNode>> suggestions = new(StringComparer.Ordinal);
    readonly Dictionary<Live.MenuNode,string> violations = [];
    readonly Dictionary<Live.MenuNode,string> waitingForChoice = [];
    long ruleId;
    Live.MenuNode NewCell(string label, object? initial = null) => Session.NewRule($"@rules/{++ruleId}/{label}", initial);

    void Define(Live.MenuNode cell, Func<object?> calculate, Action<object?,object?>? changed = null,
        Func<object?,object?,bool>? equal = null) => Session.DefineRule(cell, () =>
        {
            var previous = RuleContext.Active;
            RuleContext.Active = context;
            try
            {
                var result = calculate();
                if (waitingForChoice.Remove(cell,out var old)) Session.OnRollback(()=>waitingForChoice[cell]=old);
                return result;
            }
            catch (UnselectedChoiceException ex)
            {
                // A consumer can run before the group has picked its first available option.
                if (waitingForChoice.TryAdd(cell,ex.Message)) Session.OnRollback(()=>waitingForChoice.Remove(cell));
                return cell.State.Value;
            }
            finally { RuleContext.Active = previous; }
        },changed,equal);

    string ReadSymbol(string name)
    {
        if (!values.TryGetValue(name,out var cell))
        {
            string fallback = external.GetValueOrDefault(name,name);
            if (!Session.Editing) return fallback;
            // A choice branch may introduce this symbol after a rule first reads it.
            cell = NewCell(name,new SymbolState(fallback,false));
            values.Add(name,cell);
            Session.OnRollback(() => values.Remove(name));
        }
        return ((SymbolState)Session.ReadRule(cell)!).Value;
    }
    SymbolState EffectiveSymbol(string name) => (SymbolState)Session.ReadRule(values[name])!;
    DeclarationState ReadScope(ConfigNode n) => (DeclarationState)Session.ReadRule(n.ScopeCell!)!;
    string? ReadChoice(ConfigNode n) => (string?)Session.ReadRule(choiceCells[n]);
    int ReadFloor(string name, bool implied)
    {
        int result = 0;
        if (implied)
        {
            if (suggestions.TryGetValue(name, out var rules))
                foreach (var rule in rules) result = Math.Max(result, (int)Session.ReadRule(rule)!);
        }
        else if (floors.TryGetValue(name, out var rules))
            foreach (var rule in rules) result = Math.Max(result,
                ((Dictionary<string,int>)Session.ReadRule(rule.Cell)!).GetValueOrDefault(name));
        return result;
    }

    void DirtySelections(IEnumerable<string> names, IEnumerable<ConfigNode> groups)
    {
        foreach (string name in names.Distinct())
            if (values.TryGetValue(name, out var cell))
            {
                Session.DirtyRule(cell);
                foreach (var n in symbols[name])
                    if (displays.TryGetValue(n,out var display)) Session.DirtyRule(display);
            }
        foreach (var group in groups.Distinct()) Session.DirtyRule(choiceCells[group]);
    }

    void RunGraphEdit(Action action, bool loading = false, Action? validate = null)
    {
        try
        {
            Session.Transaction(action,loading,settle: SyncNativeTopology,validate: () =>
            {
                if (waitingForChoice.Count > 0) throw new InvalidOperationException(waitingForChoice.Values.First());
                if (violations.Count > 0) throw new ArgumentException(violations.Values.First());
                if (boardIdentity?.StartsWith("sim/", StringComparison.Ordinal) == true &&
                    (ReadSymbol("ARCH") != "sim" || ReadSymbol("ARCH_CHIP") != "sim" ||
                     ReadSymbol("ARCH_BOARD") != "sim" || ReadSymbol("BASE_DEFCONFIG") != boardIdentity))
                    throw new ArgumentException($"This workspace is configured for {boardIdentity}.");
                validate?.Invoke();
            });
        }
        catch { RefreshNativeNodes(); throw; }
        if (!restoring) Session.Committed();
    }

    void InitializeRules()
    {
        context.Resolve = ReadSymbol;
        RunGraphEdit(() =>
        {
            foreach (var n in all.Where(n => !n.IsLiveField && n.LiveMenu == null))
                n.ScopeCell = NewCell(n.Kind, new DeclarationState(0,0,""));
            foreach (var group in choices) choiceCells.Add(group,NewCell("choice"));
            foreach (var (name, defs) in symbols) DefineSymbol(name,defs);
            foreach (var n in all.Where(n => n.ScopeCell != null))
            {
                if (n.AuthorState is {} author)
                    author.Change = (apply, undo) =>
                    {
                        void Update()
                        {
                            Session.OnRollback(undo);
                            apply();
                            Session.DirtyRule(n.ScopeCell!);
                        }
                        if (Session.Editing) Update(); else RunGraphEdit(Update);
                    };
                Define(n.ScopeCell!, () => ScopeRule(n));
            }

            var grouped = symbols.Values.SelectMany(defs => defs).Where(n => n.Choice != null).ToLookup(n => n.Choice!);
            foreach (var group in choices)
            {
                var members = grouped[group].ToList();
                Define(choiceCells[group], () => ChoiceRule(group,members));
            }
            foreach (var (scope,source,rule) in effects) DefineEffect(scope,source,rule);
            foreach (var n in all)
                foreach (var rule in n.Implies)
                {
                    if (!suggestions.TryGetValue(rule.Text!,out var list)) suggestions.Add(rule.Text!,list=[]);
                    var cell = NewCell("imply",0);
                    list.Add(cell);
                    Define(cell, () => ImplyRule(n,rule));
                }
            foreach (var (scope,source,rule) in constraints)
            {
                var cell = NewCell("require");
                Define(cell, () =>
                {
                    try { ValidateRule(scope,source,rule); return null; }
                    catch (ArgumentException ex) { return ex.Message; }
                }, (old, next) =>
                {
                    void Store(object? value) { if (value is string message) violations[cell]=message; else violations.Remove(cell); }
                    Session.OnRollback(() => Store(old)); Store(next);
                });
            }
            foreach (var (n,item) in bindings) DefineDisplay(n,item);
            foreach (var (n,item) in importedMenus) DefineMenu(n,item,grouped[n].ToList());
            foreach (var (n,item) in mountedMenus)
                Define(NewCell("mount"), () => ReadScope(n), (_, state) =>
                {
                    var scope = (DeclarationState)state!;
                    item.IsVisible = scope.PromptLimit > 0;
                    item.IsActive = scope.Active > 0;
                });
        });
    }

    void DefineSymbol(string name,List<ConfigNode> defs)
    {
        if (!values.TryGetValue(name,out var cell))
        {
            cell = NewCell(name, new SymbolState(defs.Any(n=>n.Type is "bool" or "tristate") ? "n" : "",false));
            values.Add(name,cell);
            Session.OnRollback(() => values.Remove(name));
        }
        foreach (var alias in defs.Where(n => n.Kind == "candidate")) alias.AliasCell = cell;
        Define(cell, () =>
        {
            if (!symbols.TryGetValue(name,out var current)) return new SymbolState(external.GetValueOrDefault(name,name),false);
            var n = current[0];
            if (!n.IsLiveField) return SymbolRule(name,current);
            var field = Session.Read(n.GraphItem!.Node).Field!;
            var mount = n.Parent!;
            while (mount.ScopeCell == null) mount = mount.Parent!;
            bool active = field.IsActive && ReadScope(mount).Active > 0;
            return new SymbolState(active ? NativeRaw(n,field) : n.Type=="bool" ? "n" : "",
                active && (field.Kind != Live.FieldKind.Choice || field.SelectedKey != null));
        });
    }

    void SyncNativeTopology()
    {
        if (mountedMenus.Count == 0 || !Session.StructureChanged) return;
        var before = nativeNodes.Values.Where(n=>n.Name!=null).ToDictionary(n=>n.Name!,n=>n.GraphItem);
        RefreshNativeNodes();
        foreach (var n in nativeNodes.Values)
            if (n.Name != null && (!before.Remove(n.Name,out var item) || item != n.GraphItem)) DefineSymbol(n.Name,symbols[n.Name]);
        foreach (var name in before.Keys) Session.DirtyRule(values[name]);
    }

    void DefineEffect(ConfigNode? scope,string source,Statement rule)
    {
        var cell = NewCell("effect",new Dictionary<string,int>());
        Define(cell, () => EffectRule(scope,source,rule), (old,next) =>
        {
            var previous = (Dictionary<string,int>)old!;
            var current = (Dictionary<string,int>)next!;
            foreach (var target in previous.Keys.Concat(current.Keys).Distinct())
            {
                if (!floors.TryGetValue(target,out var list)) floors.Add(target,list=[]);
                var provider = (cell,source,rule);
                if (!previous.ContainsKey(target)) { list.Add(provider); Session.OnRollback(()=>list.Remove(provider)); }
                if (!current.ContainsKey(target)) { list.Remove(provider); Session.OnRollback(()=>list.Add(provider)); }
                if (values.TryGetValue(target,out var symbol) && symbols.TryGetValue(target,out var definitions))
                {
                    Session.DirtyRule(symbol);
                    foreach (var n in definitions)
                        if (displays.TryGetValue(n,out var display)) Session.DirtyRule(display);
                }
            }
        }, (a,b) =>
        {
            var old = (Dictionary<string,int>)a!;
            var next = (Dictionary<string,int>)b!;
            return old.Count == next.Count && old.All(x=>next.GetValueOrDefault(x.Key)==x.Value);
        });
    }

    sealed record Display(string Raw,bool Visible,bool Active,bool Locked,string? User,string Reason,IReadOnlyList<string> Required);
    void DefineDisplay(ConfigNode n, Live.BoundItem item)
    {
        string name = n.Name!;
        var cell = displays[n] = NewCell(name+"/field");
        Define(cell, () =>
        {
            var scope = ReadScope(n);
            string value = ReadSymbol(name);
            string reason = scope.Reason;
            IReadOnlyList<string> required = [];
            int floor = ReadFloor(name,false);
            if ((floor == 2 || floor == 1 && (n.Type == "bool" || !Modules)) && n.Type is "bool" or "tristate")
            {
                required = floors[name].Where(r => ((Dictionary<string,int>)Session.ReadRule(r.Cell)!).GetValueOrDefault(name) > 0)
                    .Select(r => Location(r.Source,r.Rule)).Distinct().Order(StringComparer.Ordinal).ToArray();
                reason = "Required by a configuration rule at " + string.Join(", ",required);
            }
            else if (n.Computed && scope.PromptLimit > 0) reason = "Calculated from other settings";
            return new Display(value,scope.PromptLimit>0,scope.Active>0,scope.Locked||scope.PromptLimit==0||n.Computed||required.Count>0,
                explicitUserSelections.GetValueOrDefault(name),reason,required);
        }, (_, next) =>
        {
            var state = (Display)next!;
            var before = n.Reason;
            Session.OnRollback(() => n.Reason = before);
            n.Reason = state.Reason;
            Session.Refresh(item,state.Raw,state.Visible,state.Active,state.Locked,state.User,state.Required);
        });
    }

    void DefineMenu(ConfigNode n, Live.Menu menu,List<ConfigNode> members)
    {
        Define(NewCell("menu"), () =>
        {
            var scope = ReadScope(n);
            var selected = n.Kind=="choice" ? ReadChoice(n) : null;
            menu.IsReadOnly = scope.Locked;
            Session.RefreshMenu(menu,scope.PromptLimit>0,scope.Active>0,selected);
            if (n.Kind=="choice")
            {
                var options = members.Where(m=>ReadScope(m).PromptLimit>0).DistinctBy(m=>m.Name).Select(m=>new Live.Option(m.Name!,m.Prompt)).ToArray();
                Session.RefreshChoice(menu,n.Prompt,options,selected,scope.PromptLimit>0,scope.Active>0);
            }
            return null;
        });
    }
}
