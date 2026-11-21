using System.Text;
using Nuttx.PlatformConfig;
using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig.Compiler;

internal static class DtbPlatformEmitter
{
    private static readonly byte[] Compatible =
        Encoding.ASCII.GetBytes("nuttx,typed-platform-v1\0");

    internal static byte[] Emit(AbiSchema schema, PlatformDescription root,
        DtbRecordEmitter records)
    {
        var owners = schema.Headers.Where(header =>
            header.Path.Replace('\\', '/') ==
            "include/nuttx/typed/platform.h").ToArray();
        if (owners.Length != 1 ||
            !owners[0].Constants.TryGetValue("OS_PLATFORM_SCHEMA_V1",
                out var schemaId) || schemaId == 0)
            throw new InvalidDataException(
                "OSCFG_SCHEMA_VERSION: platform schema identity is absent");
        var dtb = new DtbWriter();
        dtb.BeginNode("");
        dtb.Property("compatible", Compatible);
        records.WriteFields(dtb, root,
            new ContractVersion(schema.Major, schema.Minor));
        dtb.EndNode();
        return dtb.Finish();
    }
}
