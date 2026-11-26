using System.Globalization;
using System.Text;
using Nuttx.DeviceTree;

namespace CSConfig.Runtime;

public static class ProductProfileEmitter
{
    public const string FileName = "product_profile.h";

    public static void Write(string directory, IPlatformHardware hardware)
    {
        File.WriteAllText(Path.Combine(directory, FileName), Emit(hardware), new UTF8Encoding(false));
    }

    public static string Emit(IPlatformHardware hardware)
    {
        ArgumentNullException.ThrowIfNull(hardware);
        var enabled = hardware.EnabledNodes;

        static string U(uint value) => value.ToString(CultureInfo.InvariantCulture) + "u";

        uint totalSessions = 0u;
        uint totalRequests = 0u;
        uint totalSubscriptions = 0u;
        uint maxEventRing = 0u;
        uint totalDmaMappings = 0u;
        var sumMacros = new List<(string Name, uint Value)>();
        var sumIndex = new Dictionary<string, int>(StringComparer.Ordinal);
        var maxMacros = new List<(string Name, uint Value)>();
        var maxIndex = new Dictionary<string, int>(StringComparer.Ordinal);

        foreach (var node in enabled)
        {
            var cap = node.CapacityProfile;
            totalSessions = checked(totalSessions + cap.Sessions);
            totalRequests = checked(totalRequests + cap.Requests);
            totalSubscriptions = checked(totalSubscriptions + cap.Subscriptions);
            if (cap.EventRingDepth > maxEventRing) maxEventRing = cap.EventRingDepth;
            totalDmaMappings = checked(totalDmaMappings + cap.DmaMappings);

            if (cap.SumMacros != null)
            {
                foreach (var (name, val) in cap.SumMacros)
                {
                    if (sumIndex.TryGetValue(name, out int idx))
                        sumMacros[idx] = (name, checked(sumMacros[idx].Value + val));
                    else
                    {
                        sumIndex[name] = sumMacros.Count;
                        sumMacros.Add((name, val));
                    }
                }
            }

            if (cap.MaxMacros != null)
            {
                foreach (var (name, val) in cap.MaxMacros)
                {
                    if (maxIndex.TryGetValue(name, out int idx))
                    {
                        if (val > maxMacros[idx].Value)
                            maxMacros[idx] = (name, val);
                    }
                    else
                    {
                        maxIndex[name] = maxMacros.Count;
                        maxMacros.Add((name, val));
                    }
                }
            }
        }

        uint deviceCount = Math.Max(1u, (uint)enabled.Count);
        uint maxSessions = checked(totalSessions + 2u);
        uint maxComHandles = checked(maxSessions * 3u);
        uint maxRequests = Math.Max(1u, totalRequests);
        uint maxSubscriptions = Math.Max(1u, totalSubscriptions);
        uint subEventRingDepth = Math.Max(4u, maxEventRing);
        uint maxDmaMappings = Math.Max(4u, checked(totalDmaMappings + 2u));

        var h = new StringBuilder();
        h.AppendLine("#ifndef __GENERATED_TYPED_PRODUCT_PROFILE_H");
        h.AppendLine("#define __GENERATED_TYPED_PRODUCT_PROFILE_H");
        h.AppendLine();
        h.AppendLine("/* Generated from IPlatformHardware by CSConfig.Runtime; do not edit. */");
        h.AppendLine();
        void Define(string name, string value) => h.Append("#define ").Append(name).Append(' ').AppendLine(value);

        Define("OS_CFG_MAX_DEVICES", U(deviceCount));
        Define("OS_CFG_MAX_PROVIDERS", "8u");
        Define("OS_CFG_MAX_DMA_MAPPINGS", U(maxDmaMappings));
        Define("OS_CFG_MAX_SESSIONS", U(maxSessions));
        Define("OS_CFG_MAX_COM_HANDLES", U(maxComHandles));
        Define("OS_CFG_MAX_REQUESTS", U(maxRequests));
        Define("OS_CFG_MAX_SUBSCRIPTIONS", U(maxSubscriptions));
        Define("OS_CFG_SUB_EVENT_RING_DEPTH", U(subEventRingDepth));
        Define("OS_CFG_NAMESPACE_CURSORS", "2u");

        if (sumMacros.Count > 0 || maxMacros.Count > 0)
            h.AppendLine();

        foreach (var (name, val) in sumMacros)
            Define(name, U(Math.Max(1u, val)));
        foreach (var (name, val) in maxMacros)
            Define(name, U(Math.Max(1u, val)));

        h.AppendLine();
        h.AppendLine("#endif /* __GENERATED_TYPED_PRODUCT_PROFILE_H */");
        return h.ToString();
    }
}
