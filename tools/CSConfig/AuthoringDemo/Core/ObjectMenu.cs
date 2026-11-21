using System.Reflection;
using Runtime = CSConfig.AuthoringDemo;

namespace CSConfig.ObjectMenus;

// Until mounting, keep constructor-supplied flags and handlers. Afterwards the session owns all state.
public abstract class Item(string label) : Runtime.IItem
{
    protected string Label { get; } = label;
    protected Runtime.Item? Handle { get; private set; }
    private bool visible = true, active = true, readOnly;
    public bool IsVisible
    {
        get => Handle?.IsVisible ?? visible;
        set { if (Handle is { } item) item.IsVisible = value; else visible = value; }
    }
    public bool IsActive
    {
        get => Handle?.IsActive ?? active;
        set { if (Handle is { } item) item.IsActive = value; else active = value; }
    }
    public bool IsReadOnly
    {
        get => Handle?.IsReadOnly ?? readOnly;
        set { if (Handle is { } item) item.IsReadOnly = value; else readOnly = value; }
    }

    private event EventHandler? changed;
    private void Notify(object? sender, EventArgs args) => changed?.Invoke(this, args);
    public event EventHandler? Changed
    {
        add
        {
            if (value == null) return;
            if (changed == null && Handle != null) Handle.Changed += Notify;
            changed += value;
        }
        remove
        {
            changed -= value;
            if (changed == null && Handle != null) Handle.Changed -= Notify;
        }
    }

    internal void Bind(Runtime.IMenu parent, string key)
    {
        if (Handle != null) throw new InvalidOperationException($"Item '{key}' is already mounted.");
        Handle = Register(parent, key);
        Handle.IsVisible = visible;
        Handle.IsActive = active;
        Handle.IsReadOnly = readOnly;
        if (changed != null) Handle.Changed += Notify;
    }

    internal abstract Runtime.Item Register(Runtime.IMenu parent, string key);
}

public abstract class Menu(string label) : Item(label)
{
    public void Mount(Runtime.IMenu parent, string key) => Bind(parent, key);

    internal override Runtime.Item Register(Runtime.IMenu parent, string key) =>
        parent.Menu(key, Label, children =>
        {
            foreach (var property in GetType().GetProperties(BindingFlags.Public | BindingFlags.Instance))
            {
                if (!typeof(Item).IsAssignableFrom(property.PropertyType)) continue;
                var child = (Item?)property.GetValue(this)
                    ?? throw new InvalidOperationException($"Menu property '{property.Name}' is null.");
                child.Bind(children, property.Name);
            }
        });
}

public sealed class Config<T>(string label, T defaultValue) : Item(label) where T : struct, IParsable<T>
{
    public T Value
    {
        get => Handle is Runtime.Config<T> item ? item.Value : defaultValue;
        set { if (Handle is Runtime.Config<T> item) item.Value = value; else defaultValue = value; }
    }
    internal override Runtime.Item Register(Runtime.IMenu parent, string key) =>
        parent.Config(key, Label, defaultValue);
}

public sealed class Choice<T>(string label, T defaultValue) : Item(label) where T : struct, Enum
{
    public T Value => Handle is Runtime.Choice<T> item ? item.Value : defaultValue;
    internal override Runtime.Item Register(Runtime.IMenu parent, string key) =>
        parent.Choice(key, Label, Enum.GetValues<T>().Select(value =>
            new Runtime.Candidate<T>(value.ToString(), value.ToString(), value)).ToArray(), defaultValue.ToString());
}
