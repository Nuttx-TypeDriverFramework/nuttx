using System.Text.Json;

namespace Nuttx.PlatformConfig.Schema;

public static class CoreInterfaceTemplateGenerator
{
    public static string Generate(AbiSchema schema)
    {
        uint first = 0;
        var indices = schema.CompiledInterfaceTemplates.Select(template =>
        {
            var index = new
            {
                moduleId = template.ModuleId,
                primaryBindingId = template.PrimaryBindingId,
                primaryFamilyId = template.PrimaryFamilyId,
                primaryRole = template.PrimaryRole,
                first,
                count = checked((uint)template.Entries.Count)
            };
            first = checked(first + index.count);
            return index;
        }).ToArray();
        var entries = schema.CompiledInterfaceTemplates.SelectMany(template =>
            template.Entries.Select(entry => new
            {
                interfaceIdHex = Convert.ToHexString(entry.InterfaceId).ToLowerInvariant(),
                interfaceMajor = entry.InterfaceMajor,
                interfaceMinor = entry.InterfaceMinor,
                familyId = entry.FamilyId,
                bindingId = entry.BindingId,
                bindingRole = entry.BindingRole,
                profileBindingId = entry.ProfileBindingId,
                profileRole = entry.ProfileRole,
                profileNamespaceBindingId = entry.ProfileRoot?.NamespaceBindingId ?? 0,
                profileRecordId = entry.ProfileRoot?.RecordId ?? 0,
                adapterModuleId = entry.AdapterModuleId,
                adapterBindingId = entry.AdapterBindingId
            })).ToArray();
        return JsonSerializer.Serialize(new { formatVersion = 1, indices, entries },
            new JsonSerializerOptions { WriteIndented = true }) + "\n";
    }
}
