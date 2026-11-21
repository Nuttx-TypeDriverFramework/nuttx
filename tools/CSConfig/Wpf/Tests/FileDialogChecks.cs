using System.Windows.Automation;
using System.Windows.Controls;

internal static class FileDialogChecks
{
    public static void Choose(Control control, string title, string file)
    {
        var owner = new System.Windows.Interop.WindowInteropHelper(System.Windows.Window.GetWindow(control)).Handle;
        var driver = Task.Run(() =>
        {
            var identity = new AndCondition(
                new PropertyCondition(AutomationElement.ProcessIdProperty, Environment.ProcessId),
                new PropertyCondition(AutomationElement.NameProperty, title));
            AutomationElement? dialog = null;
            var deadline = DateTime.UtcNow.AddSeconds(15);
            while (dialog == null && DateTime.UtcNow < deadline)
            {
                dialog = AutomationElement.FromHandle(owner).FindFirst(TreeScope.Descendants, identity);
                if (dialog == null) Thread.Sleep(50);
            }
            if (dialog == null) throw new TimeoutException(title);
            try
            {
                AutomationElement? field = null;
                while (field == null && DateTime.UtcNow < deadline)
                {
                    field = dialog.FindFirst(TreeScope.Descendants, new AndCondition(
                        new PropertyCondition(AutomationElement.ControlTypeProperty, ControlType.Edit),
                        new OrCondition(new PropertyCondition(AutomationElement.AutomationIdProperty, "1152"),
                            new PropertyCondition(AutomationElement.AutomationIdProperty, "1001"),
                            new PropertyCondition(AutomationElement.AutomationIdProperty, "1148"))));
                    if (field == null) Thread.Sleep(50);
                }
                if (field == null) throw new TimeoutException(title + " filename field");
                ((ValuePattern)field.GetCurrentPattern(ValuePattern.Pattern)).SetValue(file);
                var ok = dialog.FindFirst(TreeScope.Descendants, new AndCondition(
                    new PropertyCondition(AutomationElement.ControlTypeProperty, ControlType.Button),
                    new PropertyCondition(AutomationElement.AutomationIdProperty, "1")));
                ((InvokePattern)ok.GetCurrentPattern(InvokePattern.Pattern)).Invoke();
            }
            catch
            {
                ((WindowPattern)dialog.GetCurrentPattern(WindowPattern.Pattern)).Close();
                throw;
            }
        });
        control.RaiseEvent(new System.Windows.RoutedEventArgs(control is MenuItem ? MenuItem.ClickEvent : Button.ClickEvent));
        driver.GetAwaiter().GetResult();
    }
}
