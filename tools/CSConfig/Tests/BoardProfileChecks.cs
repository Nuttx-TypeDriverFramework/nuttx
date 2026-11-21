#:project ../ConvertedRuntime/CSConfig.ConvertedRuntime.csproj
using CSConfig.Runtime;

if (args.Length != 3) throw new ArgumentException("Supply the NuttX source root and the IRQ and DMA H723 board-author output directories.");
var sim = ConvertedConfig.LoadBoard(args[0], "sim:nsh");
Check(sim.Find("ARCH_BOARD").Value == "sim" && sim.Find("BASE_DEFCONFIG").Value == "sim/nsh" &&
    sim.Find("IDLETHREAD_STACKSIZE").Value == "4096", "sim:nsh defconfig was not applied");
Reject(() => sim.SetValues(new Dictionary<string, string> { ["ARCH_ARM"] = "y" }));
Check(sim.Find("ARCH_SIM").Value == "y", "rejected edit changed the board");

var irq = ConvertedConfig.LoadBoard(args[0], "ics-stm32h723zg:typed-base", args[1]);
var dma = ConvertedConfig.LoadBoard(args[0], "ics-stm32h723zg:typed-base", args[2]);
Check(irq.Find("OS_UART").Value == "y" && irq.Find("OS_DMA").Value == "n", "IRQ defaults");
string uartHeader = Path.GetTempFileName();
try
{
    irq.ExportHeader(uartHeader);
    string[] expected = ["#ifndef ICS_H723_UART_CONFIG_H", "#define ICS_H723_UART_CONFIG_H", "#define CONFIG_OS_UART 1", "#endif"];
    Check(File.ReadAllLines(uartHeader).SequenceEqual(expected), "UART header must contain only the enabled UART software options");
}
finally { File.Delete(uartHeader); }
irq.SetValue(irq.Find("OS_DMA"), "y");
Check(dma.Find("OS_DMA").Value == "y", "DMA author policy was lost");
Reject(() => dma.SetValue(dma.Find("OS_DMA"), "n"));
Check(dma.Find("OS_DMA").Value == "y", "rejected edit changed required DMA");
Console.WriteLine("sim board identity and H723 IRQ/DMA profiles passed.");

static void Check(bool result, string message)
{
    if (!result) throw new InvalidDataException(message);
}

static void Reject(Action action)
{
    try { action(); }
    catch (ArgumentException) { return; }
    throw new InvalidDataException("Expected an invalid board edit to be rejected.");
}
