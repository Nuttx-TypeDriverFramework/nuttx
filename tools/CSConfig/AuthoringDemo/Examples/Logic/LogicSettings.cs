namespace CSConfig.AuthoringDemo;

public sealed class LogicSettings
{
    public Config<int> Item1 { get; }
    public Config<int> Item2 { get; }
    public Config<long> Item3 { get; }

    public static void Define(IMenu menu) =>
        menu.Menu("logic", "逻辑与平台示例", group => new LogicSettings(group));

    private LogicSettings(IMenu menu)
    {
        Item1 = menu.Config<int>("item1", "Item1", 1);
        Item2 = menu.Config<int>("item2", "Item2", 2);
        Item3 = menu.Computed("item3", "Item3 = Item1 + Item2", () => checked((long)Item1.Value + Item2.Value));
        menu.Choice<IMenuContent>("platform", "平台（虚构参数示例）", [
            new("stm32", "STM32", new Stm32Example(Item3)),
            new("powerpc", "PowerPC", new PowerPcExample(Item3))
        ]);
    }

    private sealed class Stm32Example(Config<long> sum) : IMenuContent
    {
        public void Define(IMenu menu)
        {
            var lanes = menu.Config<int>("lanes", "模拟通道数", 2);
            menu.Computed("total", "Item3 × 通道数", () => (decimal)sum.Value * lanes.Value);
        }
    }

    private sealed class PowerPcExample(Config<long> sum) : IMenuContent
    {
        public void Define(IMenu menu)
        {
            var cores = menu.Config<int>("cores", "模拟核数", 4);
            menu.Computed("total", "Item3 × 核数", () => (decimal)sum.Value * cores.Value);
        }
    }
}
