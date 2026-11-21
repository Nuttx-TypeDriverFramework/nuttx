namespace CSConfig.AuthoringDemo;

public static class NestedSettings
{
    public static void Define(IMenu menu, int size)
    {
        if (size is not (100 or 1000))
            throw new ArgumentOutOfRangeException(nameof(size), "Choose 100 or 1000 active fields.");

        menu.Menu("plant", "采集系统", plant =>
        {
            for (int i = 0; i < size / 10; i++)
                plant.Menu($"line{i:D2}", $"采集线 {i + 1}", DefineLine);
        });
    }

    private static void DefineLine(IMenu line)
    {
        line.Choice<IMenuContent>("profile", "通信方式", [
            new("serial", "串口", new MenuContent(serial =>
            {
                var time = serial.Config<int>("byteTime", "每字节耗时（微秒）", 80);
                serial.Choice<IMenuContent>("frame", "帧格式", [
                    new("fixed", "定长", Payload(time, 8, 0)),
                    new("delimited", "分隔符", Payload(time, 12, 1))
                ]);
            })),
            new("network", "网络", new MenuContent(network =>
            {
                var time = network.Config<int>("byteTime", "每字节耗时（微秒）", 1);
                network.Choice<IMenuContent>("frame", "封装方式", [
                    new("packet", "数据包", Payload(time, 64, 28)),
                    new("stream", "字节流", Payload(time, 256, 40))
                ]);
            }))
        ]);
    }

    private static IMenuContent Payload(Config<int> byteTime, int defaultSize, int defaultOverhead) =>
        new MenuContent(frame => frame.Menu("payload", "传输参数", payload =>
        {
            var size = payload.Config<int>("size", "每帧有效字节", defaultSize);
            var count = payload.Config<int>("count", "每批帧数", 4);
            var overhead = payload.Config<int>("overhead", "每帧附加字节", defaultOverhead);
            var gap = payload.Config<int>("gap", "帧间隔（微秒）", 20);
            var bytes = payload.Computed("bytes", "每批有效字节", () => (long)size.Value * count.Value);
            var wireBytes = payload.Computed("wireBytes", "每批传输字节", () =>
                (decimal)bytes.Value + (long)overhead.Value * count.Value);
            payload.Computed("duration", "每批耗时（微秒）", () =>
                wireBytes.Value * byteTime.Value + Math.Max(0L, (long)count.Value - 1) * gap.Value);
        }));
}
