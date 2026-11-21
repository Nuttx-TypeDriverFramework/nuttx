using CSConfig.ObjectMenus;

namespace NetworkTopologyDemo;

public sealed class NetworkMenu() : Menu("Network")
{
    public Config<bool> Statistics { get; } = new("Network statistics", false);
    public NetworkTopologiesMenu Topologies { get; } = new();
}

public enum NodeRole { Point, Hub }

public sealed class NetworkTopologiesMenu : Menu
{
    public Config<bool> EnableStar { get; } = new("Enable star topology", false);
    public Choice<NodeRole> Role { get; } = new("Node role", NodeRole.Point);

    public NetworkTopologiesMenu() : base("Network Topologies")
    {
        UpdateRole();
        EnableStar.Changed += (_, _) => UpdateRole();
    }

    private void UpdateRole()
    {
        Role.IsVisible = EnableStar.Value;
        Role.IsActive = EnableStar.Value;
    }
}
