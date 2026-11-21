using System.Diagnostics.CodeAnalysis;

namespace Nuttx.PlatformConfig;

internal sealed class EffectiveRoleCatalog
{
    private readonly IReadOnlyDictionary<Type, RoleDescriptor> roles;

    internal EffectiveRoleCatalog(RoleDescriptor? selectedDriver = null)
    {
        var entries = GeneratedRoleCatalog.Concrete.ToDictionary(item => item.RoleType);
        if (selectedDriver is not null && !entries.TryAdd(selectedDriver.RoleType,
                selectedDriver))
            throw new InvalidDataException("OSCFG_BINDING_VERSION: duplicate selected Host role");
        roles = entries;
    }

    internal bool TryGet(Type roleType,
        [MaybeNullWhen(false)] out RoleDescriptor descriptor) =>
        roles.TryGetValue(roleType, out descriptor);

    internal bool TryMatchBinding(uint familyId, uint bindingId, uint bindingRole,
        bool hasParent, [MaybeNullWhen(false)] out RoleDescriptor descriptor)
    {
        var matches = roles.Values.Where(item => item.FamilyId == familyId &&
            item.PrimaryBindingId == bindingId && item.BindingRole == bindingRole &&
            (item.ParentRoleType is not null) == hasParent).ToArray();
        if (matches.Length > 1)
            throw new InvalidDataException("OSCFG_BINDING_VERSION: ambiguous selected Host role");
        descriptor = matches.SingleOrDefault()!;
        return matches.Length == 1;
    }

    internal bool TryMatch(DeviceIdentity identity,
        [MaybeNullWhen(false)] out RoleDescriptor descriptor)
    {
        var matches = roles.Values.Where(item => item.FamilyId == identity.FamilyId &&
            item.PrimaryBindingId == identity.BindingId &&
            item.BindingRole == identity.BindingRole &&
            item.Token == identity.ConnectionRole).ToArray();
        if (matches.Length > 1)
            throw new InvalidDataException("OSCFG_BINDING_VERSION: ambiguous selected Host role");
        descriptor = matches.SingleOrDefault()!;
        return matches.Length == 1;
    }
}
