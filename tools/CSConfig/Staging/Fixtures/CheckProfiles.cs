#:project ../CSConfig.Staging.csproj
using Nuttx.CSConfig;
using Nuttx.CSConfig.Staging;

if (args.Length != 2)
    throw new ArgumentException("Usage: CheckProfiles.cs <irq-output> <dma-output>");
var irq = StagingProfile.Load(args[0]);
var dma = StagingProfile.Load(args[1]);
if (!irq.Facts.HasDma || !dma.Facts.HasDma || irq.Facts.RequiresDma || !dma.Facts.RequiresDma ||
    irq.Facts.UartTx != Transport.Irq || dma.Facts.UartTx != Transport.Dma)
    throw new InvalidDataException("The two samples must change TX transport on the same DMA-capable hardware.");

string? DmaValue(StagingProfile profile, string? request)
{
    var selections = new Dictionary<string, string>();
    if (request != null) selections.Add("CONFIG_OS_DMA", request);
    return ConfigEvaluator.Evaluate(profile, selections).Single(v => v.Name == "CONFIG_OS_DMA").Value;
}

if (DmaValue(irq, null) != "n" || DmaValue(irq, "n") != "n" || DmaValue(irq, "y") != "y" ||
    DmaValue(dma, null) != "y" || DmaValue(dma, "y") != "y")
    throw new InvalidOperationException("Unexpected DMA selection.");
try { DmaValue(dma, "n"); }
catch (ArgumentException ex) when (ex.Message.Contains("CONFIG_OS_DMA") && ex.Message.Contains("TX=Dma"))
{
    Console.WriteLine("PASS: IRQ leaves DMA optional; DMA selects it and rejects an explicit disable.");
    return;
}
throw new InvalidOperationException("The DMA profile accepted disabling its required capability.");
