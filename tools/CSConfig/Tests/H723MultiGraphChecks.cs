#:project ../Runtime/CSConfig.Runtime.csproj
#:project ../../../../modules/ST/soc/stm32/h7/host/Stm32H7Host.csproj
using CSConfig.Runtime;
using Nuttx.DeviceTree;
using ST.STM32.STM32H7.Host;

string repoRoot = args.Length >= 1 && Directory.Exists(Path.Combine(args[0], "modules"))
    ? Path.GetFullPath(args[0])
    : Directory.GetCurrentDirectory();
string boardManifest = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "module.json");
string socManifest = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "module.json");

var output = Directory.CreateTempSubdirectory("stm32h7-graph-");
try
{
    var hardware = (PlatformHardware)BoardTreeLoader.Load(boardManifest, socManifest, "typed-dma");
    var enabled = hardware.EnabledNodesOfType<UartDeviceNode>();
    if (enabled.Length != 2) throw new ArgumentException("This fixture requires two enabled UARTs.");
    var first = enabled.Single(u => u.Instance == hardware.Early.ConsoleInstance);
    var second = enabled.Single(u => u != first);

    foreach (var (field, conflict) in new[] {
        ("device path", second with { Path = first.Path }),
        ("device ID", second with { DeviceId = first.DeviceId }),
        ("UART instance", second with { Instance = first.Instance }),
        ("pin", second with { TxPin = first.RxPin }),
        ("NVIC line", second with { Interrupt = first.Interrupt }),
        ("resource", second with { ClockResourceId = first.ClockResourceId }),
        ("DMA stream", second with { TxDma = second.TxDma with {
            Controller = first.RxDma.Controller, Stream = first.RxDma.Stream } }),
        ("DMA channel", second with { RxDma = second.RxDma with { ChannelId = first.TxDma.ChannelId } }),
        ("DMA route", second with { RxDma = second.RxDma with { RouteId = first.TxDma.RouteId } }) })
    {
        try
        {
            Stm32H7PlatformDescriptionEmitter.Write(output.FullName, hardware with { Nodes = [first, conflict] });
        }
        catch (InvalidDataException e) when (e.Message.Contains($"duplicate {field}:", StringComparison.Ordinal) ||
            e.Message.Contains($"STM32H7 {field} ", StringComparison.Ordinal))
        {
            continue;
        }
        throw new Exception($"The graph accepted a conflicting {field}.");
    }

    // Non-DMA directions must not claim DMA streams, allowing other DMA peripherals to reuse them.
    Stm32H7PlatformDescriptionEmitter.Write(output.FullName, hardware with
    {
        Nodes =
        [
            first with
            {
                RxTransport = "irq", TxTransport = "irq",
                RxDma = first.RxDma with { AllowBounce = false },
                TxDma = first.TxDma with { AllowBounce = false }
            },
            second with
            {
                TxDma = second.TxDma with { Controller = first.RxDma.Controller, Stream = first.RxDma.Stream }
            }
        ]
    });

    Stm32H7PlatformDescriptionEmitter.Write(output.FullName, hardware with
    {
        Nodes = [first, second with { Enabled = false }]
    });
    var graph = File.ReadAllText(Path.Combine(output.FullName, "platform_description.c"));
    if (!graph.Contains($"\"{first.Path}\"", StringComparison.Ordinal) ||
        graph.Contains($"\"{second.Path}\"", StringComparison.Ordinal) ||
        graph.Contains("k_uart1_", StringComparison.Ordinal))
        throw new Exception("A disabled UART was published.");
    Console.WriteLine("STM32H7 graph: nine conflicting selections rejected, disabled UART omitted.");
}
finally
{
    output.Delete(recursive: true);
}
