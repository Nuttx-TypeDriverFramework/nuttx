#:property PublishAot=false
#:project ../Core/CSConfig.AuthoringDemo.Core.csproj
using System.Text.Json;
using NetworkTopologyDemo;
using CSConfig.AuthoringDemo;

const string star = "Network/Topologies/EnableStar", role = "Network/Topologies/Role";
var directory = Directory.CreateTempSubdirectory("csconfig-topology-");
string saved = Path.Combine(directory.FullName, "saved.json");
string effective = Path.Combine(directory.FullName, "effective.json");

static void Check(bool condition, string message)
{
    if (!condition) throw new InvalidOperationException(message);
    Console.WriteLine("PASS " + message);
}

try
{
    var network = new NetworkMenu();
    var session = new MenuSession(menu => network.Mount(menu, "Network"));
    var topology = network.Topologies;
    Check(session.Find(role) is { IsVisible: false, IsActive: false }, "Role starts hidden and inactive");
    session.Edit(star, "true");
    Check(topology.Role.Value == NodeRole.Point && session.Find(role) is { IsVisible: true, IsActive: true },
        "EnableStar reveals active, typed Point");
    session.Edit(role, "Hub");
    session.Edit(star, "false");
    session.Save(saved);
    session.ExportEffective(effective);
    using var output = JsonDocument.Parse(File.ReadAllBytes(effective));
    Check(!output.RootElement.TryGetProperty(role, out _), "Inactive role omitted from effective export");

    network = new NetworkMenu();
    session = new MenuSession(menu => network.Mount(menu, "Network"));
    session.Load(saved);
    Check(session.Find(role) is { IsVisible: false, IsActive: false }, "Fresh session loads disabled topology");
    session.Edit(star, "true");
    Check(network.Topologies.Role.Value == NodeRole.Hub, "Enabling after load restores typed Hub");
    object? sender = null;
    network.Topologies.Changed += (source, _) => sender = source;
    network.Topologies.IsReadOnly = true;
    Check(sender == network.Topologies && session.Find(role) is { IsReadOnly: true },
        "Menu event supplies original menu object and read-only flag reaches child");
}
finally
{
    directory.Delete(recursive: true);
}
