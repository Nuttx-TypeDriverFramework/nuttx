using System.Reflection;
using Nuttx.CSConfig;
using Nuttx.CSConfig.Descriptions;
using Nuttx.CSConfig.Staging;

bool generate = args.Length is 4 or 5 && args[0] == "generate";
bool merge = args.Length == 7 && args[0] == "merge";
bool stage = args.Length == 4 && args[0] == "stage";
if (!generate && !merge && !stage)
{
    Console.Error.WriteLine("Usage: CSConfig generate <libdsp|description.dll> <selections.json> <new-directory> [resolved-.config]");
    Console.Error.WriteLine("       CSConfig merge <libdsp|description.dll> <selections.json> <new-directory> <resolved-.config> <nuttx-dir> <Kconfig-root>");
    Console.Error.WriteLine("       CSConfig stage <board-output-directory> <selections.json> <new-directory>");
    return 2;
}
try
{
    IConfigDescription description = stage ? StagingProfile.Load(args[1]) :
        args[1] == "libdsp" ? new LibDsp() : LoadDescription(args[1]);
    ConfigPublication.Generate(description, ConfigPublication.ReadSelections(args[2]), args[3],
        args.ElementAtOrDefault(4), args.ElementAtOrDefault(5), args.ElementAtOrDefault(6));
    Console.WriteLine(Path.GetFullPath(args[3]));
    return 0;
}
catch (Exception error)
{
    Console.Error.WriteLine(error.GetBaseException().Message);
    return 1;
}

static IConfigDescription LoadDescription(string path)
{
    var implementations = Assembly.LoadFrom(Path.GetFullPath(path)).GetExportedTypes()
        .Where(t => typeof(IConfigDescription).IsAssignableFrom(t) && !t.IsAbstract && !t.IsInterface).ToArray();
    if (implementations.Length != 1)
        throw new ArgumentException("The description assembly must export exactly one concrete IConfigDescription.");
    return (IConfigDescription)Activator.CreateInstance(implementations[0])!;
}
