using System.Text.Json;

namespace Nuttx.CSConfig.Staging;

// Adapter for the version 1 H723 board author. Its JSON lists capabilities;
// the two chosen transports are published only in its companion header.
public sealed partial class StagingProfile
{
    public static StagingProfile Load(string directory)
    {
        using var json = JsonDocument.Parse(File.ReadAllBytes(Path.Combine(directory, "hardware-facts.json")));
        var root = json.RootElement;
        if (root.GetProperty("formatVersion").GetInt32() != 1 ||
            root.GetProperty("board").GetString() != "ics-stm32h723zg")
            throw new InvalidDataException("Expected version 1 hardware facts from the ICS H723 board author.");
        var peripherals = root.GetProperty("peripherals").EnumerateArray().Select(p => p.GetString()).ToHashSet();
        string header = Path.Combine(directory, "generated", "typed", "ics_h723_uart_selected.h");
        var definitions = new Dictionary<string, string>(StringComparer.Ordinal);
        foreach (string line in File.ReadLines(header))
        {
            var fields = line.Split((char[]?)null, 3, StringSplitOptions.RemoveEmptyEntries);
            if (fields.Length == 3 && fields[0] == "#define")
                definitions.Add(fields[1], fields[2]);
        }
        string RequiredMacro(string macro) => definitions.TryGetValue(macro, out var value)
            ? value : throw new InvalidDataException($"Missing device-tree macro {macro} in {header}.");
        Transport SelectedTransport(string direction)
        {
            string value = RequiredMacro($"DT_ICS_H723_UART_{direction}_TRANSPORT_MODE");
            return value switch
            {
                "OS_TRANSPORT_MODE_IRQ" => Transport.Irq,
                "OS_TRANSPORT_MODE_DMA" => Transport.Dma,
                "OS_TRANSPORT_MODE_PIO" => Transport.Pio,
                _ => throw new InvalidDataException($"Unknown UART {direction} transport '{value}' in {header}.")
            };
        }
        string instance = RequiredMacro("DT_ICS_H723_UART_INSTANCE");
        if (!peripherals.Contains(instance.ToLowerInvariant()))
            throw new InvalidDataException($"Selected UART {instance} is absent from hardware-facts.json.");
        return new StagingProfile(new TypedFacts(root.GetProperty("board").GetString()!,
            root.GetProperty("part").GetString() ?? throw new InvalidDataException("Missing chip part."),
            root.GetProperty("cpu").GetString() ?? throw new InvalidDataException("Missing CPU."),
            root.GetProperty("flashBytes").GetInt64(), peripherals.Contains("dma1") || peripherals.Contains("dma2"),
            true, SelectedTransport("RX"), SelectedTransport("TX")));
    }
}
