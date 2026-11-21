using System.Globalization;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Data;
using System.Windows.Media;
using CSConfig.Runtime;
using CSConfig.AuthoringDemo;

namespace Nuttx.CSConfig.Wpf;

public sealed class CatalogVisibility : IMultiValueConverter
{
    public object Convert(object[] values, Type targetType, object parameter, CultureInfo culture)
        => values.Length >= 2 && values[0] is CatalogEntry item && item.InSelectedBranch && (values[1] is true || Visible(item))
            ? Visibility.Visible : Visibility.Collapsed;
    internal static bool Visible(CatalogEntry item) => item.Node?.Visible ?? item.Children.Any(Visible);
    public object[] ConvertBack(object value, Type[] types, object parameter, CultureInfo culture) => throw new NotSupportedException();
}

public sealed class CatalogChildren : IMultiValueConverter
{
    public object Convert(object[] values, Type targetType, object parameter, CultureInfo culture)
    {
        if (values[0] is not CatalogEntry entry) return Array.Empty<CatalogEntry>();
        return entry.VisibleChildren();
    }

    public object[] ConvertBack(object value, Type[] types, object parameter, CultureInfo culture) => throw new NotSupportedException();
}

public sealed class ConfigFields : StackPanel
{
    private sealed class Row(ConfigNode node, FieldKind kind, StackPanel panel, TextBlock readout, Control editor)
    {
        internal readonly ConfigNode Node = node;
        internal readonly FieldKind Kind = kind;
        internal readonly StackPanel Panel = panel;
        internal readonly TextBlock Readout = readout;
        internal readonly Control Editor = editor;
        internal readonly TextBlock Error = new() { Foreground = Brushes.Firebrick, TextWrapping = TextWrapping.Wrap };
        internal bool Invalid => Error.Text.Length != 0;
    }

    private Row? row;
    private MenuSession? session;
    private bool rendering;
    public string? ValidationMessage => row is { Invalid: true } && session?.Find(row.Node.SessionKey) is { IsVisible: true, IsReadOnly: false } ? row.Error.Text : null;
    public bool Valid => ValidationMessage is null;

    public void Bind(ConfigNode? selected, Func<ConfigNode,string,string?> change, Action changed, MenuSession? session)
    {
        this.session = session;
        var field = selected == null ? null : session?.Find(selected.SessionKey);
        if (row != null && ReferenceEquals(row.Node, selected) && row.Kind == field?.Kind) return;
        row = null;
        Children.Clear();
        if (selected == null || field == null || selected.Kind == "menu") return;
        var node = selected;
        rendering = true;
        var panel = new StackPanel { Margin = new Thickness(0, 4, 0, 8) };
        panel.Children.Add(new TextBlock { Text = "配置值",
            FontWeight = FontWeights.SemiBold, TextWrapping = TextWrapping.Wrap });
        Control editor;
        if (field.Kind is FieldKind.Choice or FieldKind.Boolean or FieldKind.Tristate)
            editor = new ComboBox { MinWidth = 100, HorizontalAlignment = HorizontalAlignment.Left, Padding = new Thickness(5) };
        else editor = new TextBox { Padding = new Thickness(6) };
        AutomationProperties.SetAutomationId(editor, "editor-" + (node.Name ?? node.Prompt));
        AutomationProperties.SetName(editor, node.Prompt);
        panel.Children.Add(editor);
        var readout = new TextBlock { FontSize = 17, FontWeight = FontWeights.SemiBold };
        AutomationProperties.SetAutomationId(readout, "value-" + node.Name);
        panel.Children.Add(readout);
        var bound = new Row(node, field.Kind, panel, readout, editor);
        panel.Children.Add(bound.Error);
        void update(ConfigNode target, string value)
        {
            bound.Error.Text = change(target, value) ?? "";
            bound.Error.Visibility = bound.Invalid ? Visibility.Visible : Visibility.Collapsed;
            changed();
        }
        bound.Error.Visibility = Visibility.Collapsed;
        if (editor is ComboBox combo)
        {
            if (field.Kind != FieldKind.Choice)
                foreach (string v in field.Kind == FieldKind.Tristate ? new[] { "n", "m", "y" } : new[] { "n", "y" })
                    combo.Items.Add(new ComboBoxItem { Tag = v, Content = v });
            combo.SelectionChanged += (_, _) =>
            {
                if (rendering || combo.SelectedItem is not ComboBoxItem option) return;
                update(node, (string)option.Tag);
            };
        }
        else if (editor is TextBox input)
            input.TextChanged += (_, _) =>
            {
                if (rendering) return;
                update(node, input.Text);
                input.BorderBrush = bound.Invalid ? Brushes.Firebrick : SystemColors.ControlDarkBrush;
            };
        row = bound;
        Children.Add(panel);
        rendering = false;
    }

    public void Refresh(bool all, bool modules)
    {
        rendering = true;
        try
        {
            if (row == null || session?.Find(row.Node.SessionKey) is not { } state) return;
            var n = row.Node;
            string value = state.SelectedKey ?? state.DisplayValue;
            if (state.Kind == FieldKind.Boolean && bool.TryParse(value, out bool bit)) value = bit ? "y" : "n";
            row.Panel.Visibility = all || state.IsVisible ? Visibility.Visible : Visibility.Collapsed;
            row.Readout.Visibility = state.IsReadOnly ? Visibility.Visible : Visibility.Collapsed;
            row.Readout.Text = value.Length == 0 ? n.Reason : value;
            row.Readout.ToolTip = n.Reason;
            row.Editor.Visibility = state.IsReadOnly ? Visibility.Collapsed : Visibility.Visible;
            if (row.Editor is ComboBox combo)
            {
                if (state.Kind == FieldKind.Choice)
                {
                    var candidates = state.Options;
                    var existing = combo.Items.Cast<ComboBoxItem>();
                    if (!existing.Select(o => ((string)o.Tag, (string)o.Content)).SequenceEqual(candidates.Select(o => (o.Key, o.Label))))
                    {
                        combo.Items.Clear();
                        foreach (var option in candidates)
                            combo.Items.Add(new ComboBoxItem { Tag = option.Key, Content = option.Label });
                    }
                }
                ComboBoxItem? selected = null;
                foreach (ComboBoxItem option in combo.Items)
                {
                    bool allowed = state.Kind != FieldKind.Tristate || modules || (string)option.Tag != "m";
                    option.IsEnabled = allowed;
                    option.Visibility = allowed ? Visibility.Visible : Visibility.Collapsed;
                    if ((string)option.Tag == value) selected = option;
                }
                combo.SelectedItem = selected;
                combo.IsEnabled = !state.IsReadOnly && combo.Items.Count > 0;
            }
            else if (row.Editor is TextBox field && !field.IsKeyboardFocused && !row.Invalid && field.Text != value)
                field.Text = value;
        }
        finally { rendering = false; }
    }
}
