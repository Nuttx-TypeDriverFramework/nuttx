using Nuttx.PlatformConfig;

namespace Nuttx.PlatformConfig.Compiler;

internal static class ConfigIdentityCompiler
{
    internal static IdentityHistory Assign(ConfigContext context,
        PlatformDescription root, IdentityHistory? baseline)
    {
        ArgumentNullException.ThrowIfNull(context);
        ArgumentNullException.ThrowIfNull(root);
        if (root.Devices.Count != context.DeviceFacts.Count)
            throw new InvalidDataException("OSCFG_IDENTITY_CONFLICT: device graph is not attached");
        var nodes = new List<IdentityNode>(root.Devices.Count);
        foreach (var device in root.Devices)
        {
            if (!context.DeviceFacts.TryGetValue(device, out var facts) ||
                facts.Identity.Target != context.Target.Target ||
                !context.Roles.TryMatch(facts.Identity, out var role))
                throw new InvalidDataException("OSCFG_IDENTITY_CONFLICT: selected role identity differs");
            nodes.Add(new IdentityNode(facts.Identity.StableName,
                facts.Identity.FamilyId, facts.Identity.BindingRole,
                role.StableRoleKey));
        }
        var target = context.Target.Target;
        return IdentityAllocator.Assign(root.ProductId, root.Revision,
            new IdentityTarget(target.Soc, target.SiliconProfile,
                target.Board, target.BoardRevision), nodes, baseline);
    }
}
