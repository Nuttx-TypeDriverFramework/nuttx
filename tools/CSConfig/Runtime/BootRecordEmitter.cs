using System.Buffers.Binary;
using System.Globalization;
using System.Reflection;
using System.Text;
using Nuttx.DeviceTree;

namespace CSConfig.Runtime;

// Emits the canonical binary Flattened Device Tree (board.dtb) from IPlatformHardware.
internal static class BootRecordEmitter
{
    internal const string Compatible = "nuttx,platform-hardware-v1";

    private static readonly HashSet<string> BuildOnlyPlatformFields = new(StringComparer.Ordinal)
    {
        nameof(PlatformHardware.Clocks),
        nameof(PlatformHardware.VendorHal),
        nameof(PlatformHardware.ArchFamily),
        nameof(PlatformHardware.ChipId),
        nameof(PlatformHardware.CpuFlags),
        nameof(PlatformHardware.CmsisPartDefine),
        nameof(PlatformHardware.LinkerScript),
        nameof(PlatformHardware.BoardHeaderFile),
        nameof(PlatformHardware.ConfigSymbols),
        nameof(PlatformHardware.ConfigRequirements),
        nameof(PlatformHardware.Exporter)
    };

    private static readonly string[] BaseNodeFieldNames =
    [
        nameof(IDeviceNode.Instance),
        nameof(IDeviceNode.Path),
        nameof(IDeviceNode.Compatible),
        nameof(IDeviceNode.DeviceId),
        nameof(IDeviceNode.Source),
        nameof(IDeviceNode.Enabled)
    ];

    private static PropertyInfo[] Fields(Type type) =>
        type == typeof(IDeviceNode)
            ? BaseNodeFieldNames.Select(n => typeof(IDeviceNode).GetProperty(n)!).ToArray()
            : type.GetProperties(BindingFlags.Instance | BindingFlags.Public).Where(p => p.CanWrite).ToArray();

    // Startup clock programming and build-time CMake/CSConfig metadata are compiled into the image rather than FDT records.
    private static PropertyInfo[] RuntimeFields(Type type) => type == typeof(PlatformHardware)
        ? Fields(type).Where(p => !BuildOnlyPlatformFields.Contains(p.Name)).ToArray()
        : Fields(type);

    private static string SeparatedLower(string name, char separator)
    {
        var sb = new StringBuilder(name.Length + 4);
        for (int i = 0; i < name.Length; i++)
        {
            char c = name[i];
            if (char.IsUpper(c))
            {
                if (i > 0 && (!char.IsUpper(name[i - 1]) || (i + 1 < name.Length && char.IsLower(name[i + 1]))))
                    sb.Append(separator);
                sb.Append(char.ToLowerInvariant(c));
            }
            else sb.Append(c);
        }
        return sb.ToString();
    }

    private static string NodeName(string name) => SeparatedLower(name, '-');
    private static bool Scalar(Type type) => type.IsPrimitive || type.IsEnum || type == typeof(string);

    internal static byte[] Dtb(IPlatformHardware hardware)
    {
        var dtb = new DtbWriter();
        dtb.BeginNode("");
        dtb.Property("compatible", Encoding.ASCII.GetBytes(Compatible + "\0"));
        Record(hardware);
        dtb.EndNode();
        return dtb.Finish();

        void Property(string name, object value)
        {
            if (value is string str)
            {
                if (str.Contains('\0')) throw new InvalidDataException("Embedded NUL in hardware string.");
                dtb.Property(name, Encoding.UTF8.GetBytes(str + "\0"));
                return;
            }
            Span<byte> bytes = stackalloc byte[8];
            if (value is long or ulong)
            {
                var n = value is long signed ? unchecked((ulong)signed) : (ulong)value;
                BinaryPrimitives.WriteUInt64BigEndian(bytes, n);
                dtb.Property(name, bytes);
            }
            else
            {
                var n = unchecked((uint)Convert.ToInt64(value, CultureInfo.InvariantCulture));
                BinaryPrimitives.WriteUInt32BigEndian(bytes, n);
                dtb.Property(name, bytes[..4]);
            }
        }

        void Record(object record)
        {
            var fields = RuntimeFields(record.GetType());
            if (record is IDeviceNode node)
            {
                var excluded = node.ExcludedDtbFields;
                fields = fields.Where(p => !excluded.Contains(p.Name)).ToArray();
                node.WriteDtbBinding(hardware, (propName, propBytes) => dtb.Property(propName, propBytes));
            }
            if (record is DmaSelection)
                fields = fields.Where(p => p.Name is not (nameof(DmaSelection.Controller) or nameof(DmaSelection.Stream)
                    or nameof(DmaSelection.Request) or nameof(DmaSelection.RequestNumber) or nameof(DmaSelection.Interrupt))).ToArray();
            foreach (var p in fields.Where(p => Scalar(p.PropertyType)))
                if (p.GetValue(record) is { } value) Property(NodeName(p.Name), value);
            foreach (var p in fields.Where(p => !Scalar(p.PropertyType)))
            {
                if (p.GetValue(record) is not { } value) continue;
                dtb.BeginNode(NodeName(p.Name));
                if (value is Array entries)
                {
                    Property("count", entries.Length);
                    for (int i = 0; i < entries.Length; ++i)
                    {
                        dtb.BeginNode("item-" + i.ToString(CultureInfo.InvariantCulture));
                        var item = entries.GetValue(i) ?? throw new InvalidDataException("Null hardware array element.");
                        if (Scalar(item.GetType())) Property("value", item);
                        else Record(item);
                        dtb.EndNode();
                    }
                }
                else Record(value);
                dtb.EndNode();
            }
        }
    }
}
