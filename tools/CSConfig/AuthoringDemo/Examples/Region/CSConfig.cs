namespace CSConfig.AuthoringDemo;

public enum Country { China, Japan }
public enum City { Beijing, Shanghai, Tokyo, Osaka }

public static class RegionSettings
{
    private sealed class TransportProfile(Action<IMenu> describe) : MenuContent(describe);
    private sealed class FrameFormat(Action<IMenu> describe) : MenuContent(describe);

    public static void Define(IMenu menu)
    {
        menu.Menu("network", "网络设置", NetworkSettings.Define);
        menu.Menu("debug", "调试", group => new DebugMenu(group));
        var city = menu.Menu("region", "地区", region =>
        {
            var country = region.Choice<Country>("country", "国家", [
                new("cn", "中国", Country.China), new("jp", "日本", Country.Japan)
            ]);
            var city = region.Choice<City>("city", "城市", () => Cities(country.Value));
            var quantity = region.Config<int>("quantity", "每座城市的数量", 1);
            region.Computed("cityCount", "候选城市数量", () => city.Count);
            region.Computed("cityCode", "所选城市", () => city.Value.ToString());
            region.Computed("total", "总数量", () => quantity.Value * (long)city.Count);
            return city;
        });

        menu.Menu("transport", "通信", transport =>
            transport.Choice<TransportProfile>("profile", "通信方式", [
                new("serial", "串口", new(Serial)),
                new("network", "网络", new(network => network.Config<int>("channel", "通道", 2)))
            ]));

        menu.Menu("cycles", "循环验证", NetworkSettings.DefineCycle);

        void Serial(IMenu serial)
        {
            serial.Config<int>("channel", "通道", 1);
            serial.Choice<FrameFormat>("framing", "帧格式", [
                new("fixed", "固定长度", Frame("帧长度", 8)),
                new("delimited", "分隔符", Frame("分隔字节", 10))
            ]);
        }

        FrameFormat Frame(string parameter, int initial) => new(frame =>
        {
            var size = frame.Config<int>("value", parameter, initial);
            frame.Computed("regionalSize", "地区调整后的参数", () =>
                size.Value + (long)(city.Value is City.Tokyo or City.Osaka ? 2 : 1));
        });
    }

    private static Candidate<City>[] Cities(Country country)
    {
        if (country == Country.China)
            return [new("beijing", "北京", City.Beijing), new("shanghai", "上海", City.Shanghai)];
        return [new("tokyo", "东京", City.Tokyo), new("osaka", "大阪", City.Osaka)];
    }
}
