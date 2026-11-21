namespace CSConfig.AuthoringDemo;

public static class ScaleSettings
{
    public static void Define(IMenu menu)
    {
        RegionSettings.Define(menu);
        for (int group = 0; group < 64; group++)
            menu.Menu($"bulk{group}", $"规模样本 {group + 1}", section =>
            {
                var input = section.Config<int>("value0", "输入值", 0);
                for (int i = 1; i < 128; i++)
                {
                    int offset = i;
                    section.Computed($"value{i}", $"输入值 + {i}", () => (long)input.Value + offset);
                }
            });
    }
}
