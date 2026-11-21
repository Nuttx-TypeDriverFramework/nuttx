using System.Globalization;
using System.Text;
using System.Text.Json;
using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig.Compiler;

internal sealed class ProductProfileCompiler
{
    internal sealed record MemoryReportLimits(uint Regions, uint Masters,
        uint Views, uint Edges, uint CpuSnapshots, uint Reservations,
        uint Paths);
    internal sealed record SelectedMemoryFacts(bool Compiled,
        bool HasSelectedDmaRoute, IReadOnlyList<uint> HookIds,
        MemoryReportLimits BootOnly, MemoryReportLimits Ready,
        MemoryReportLimits DynamicMax,
        IReadOnlyList<BackingWindow> Backings,
        IReadOnlyList<BackingReservation> Reservations,
        IReadOnlyList<PathConstraint> Paths);
    private static readonly IReadOnlyDictionary<string, string[]> ScalarSections = new Dictionary<string, string[]>
    {
        ["Core"] = ["StaticDevices", "DynamicDevices", "PublishedPaths", "Sessions", "SessionsPerDevice", "SessionsPerProcess", "Views", "BindingRefs", "NamespaceCursors", "EntriesPerCursor", "InterfacesPerCursor", "OwnerWaiters", "Requests", "Subscriptions", "ReliableRecipientsPerRequest", "ReliableDeliveries", "LossyEvents", "ControlGuards", "DispatchEventsPerRound", "DispatchTimeNs", "AllowedPriorityMax"],
        ["Resources"] = ["Nodes", "Edges", "Leases", "Groups", "ClaimsPerGroup", "FaultRecords", "Waiters"],
        ["Services"] = ["Registrations", "ConsumerRefs", "CookieBytesPerService", "Transitions", "DiagnosticRecords"],
        ["Storage"] = ["Mounts", "FsBytesPerMount"],
        ["Platform"] = ["SnapshotCount", "SnapshotBytes", "ParserBytes", "Reports", "ReportBytes", "PublicationFrames", "PreparedPlans", "PlanBytes", "SwitchTokens", "InternalWorkspaceBytes", "CpuCount", "ClockSteps"]
    };
    private static readonly string[] ScalarOrder = ["Core", "Resources", "Services",
        "Storage", "Platform"];

    private static readonly IReadOnlyDictionary<string, string[]> ArraySections = new Dictionary<string, string[]>
    {
        ["Devices"] = ["Sessions", "Requests", "RxEvents", "ResultBytesPerRequest", "DescriptorBytesPerRequest", "CopyTxBytes"],
        ["Consoles"] = ["QueueCount", "PacketBytes", "PacketLeases", "ReadDescriptions", "WriteDescriptions", "ShellWorkers", "ShellCommands", "ShellArgv", "ShellLineBytes", "PollWaiters", "ShellInstances", "ShellWorkerStackBytes", "ShellWorkerPriority"],
        ["UsbHosts"] = ["Devices", "Interfaces", "Endpoints", "DescriptorBytes", "DescriptorBytesPerDevice", "QueuePerEndpoint", "Requests", "IsoRequests", "IsoPacketsPerRequest", "Ports", "EnumerationTimeoutNs", "AttachDelayNs", "PeriodicBudgetNs"],
        ["UsbDevices"] = ["DescriptorBytes", "Endpoints", "Requests", "QueuePerEndpoint", "ControlTokens", "SetupReports"],
        ["Cameras"] = ["Frames", "MaxStrideBytes", "MaxHeight", "HardwareCaptures", "Consumers", "CaptureRequests"],
        ["Adcs"] = ["BatchRequests", "BatchFrames", "PeriodFrames", "Periods", "Channels", "NativeStorageBytes", "CaptureRawStrideBytes", "RawAlignment", "NormalizeRequired", "PublicCodeBuffers"]
    };
    private static readonly string[] ArrayOrder = ["Devices", "Consoles", "UsbHosts",
        "UsbDevices", "Cameras", "Adcs"];

    internal sealed record Pool(string Id, ulong? Count, ulong Stride,
        ulong Alignment, string Placement, ulong? PhysicalBytes,
        ulong? ChargedBytes, string ChargeMode, string BudgetGroupId,
        bool UnresolvedFinalGate);
    internal sealed record Compiled(string Header, string Source, IReadOnlyList<Pool> Pools,
        ulong PeakInternalBytes, bool AllRecipientsGuaranteed,
        PoolLayout? MemoryPoolLayout, bool HasUnresolvedFinalGate,
        uint CompiledModules);

    internal static Compiled Compile(AbiSchema schema, JsonElement profile, TargetAbiCatalog targetAbi, IReadOnlyDictionary<string, ulong> deviceIds,
        IReadOnlyDictionary<string, uint> deviceFamilies,
        IReadOnlyDictionary<string, string> deviceRoles,
        IReadOnlyDictionary<string, bool> deviceEnabled,
        IReadOnlyDictionary<string, uint> familyConstants,
        uint providerMetadataCount,
        bool selectedExternalHeapAdmit,
        bool retainsBootFoundation,
        uint privateClockDefaults, uint compiledClockBindings,
        ResourceBudgets targetBudgets, uint canonicalBytes, uint reportRecords,
        uint publishedPathCount, uint selectedPlacementCount,
        SelectedMemoryFacts memoryFacts, EffectiveRoleCatalog roles,
        uint compiledModules)
    {
        if (U64(profile, "SchemaVersion") != 1) throw Error("OSCFG_SCHEMA_VERSION", "profile schema version must be 1");
        var header = new StringBuilder("#ifndef OS_GENERATED_PRODUCT_PROFILE_H\n#define OS_GENERATED_PRODUCT_PROFILE_H\n#include <stdint.h>\n");
        Macro(header, "ExternalHeapAdmit", selectedExternalHeapAdmit ? 1u : 0u);
        Macro(header, "InternalCriticalBudgetBytes",
            targetBudgets.InternalCriticalBytes);
        var source = new StringBuilder("#include \"product_profile.h\"\n");
        var fields = new Dictionary<string, ulong>(StringComparer.Ordinal);
        Macro(header, "CompiledModules", compiledModules);
        fields.Add("OS_CFG_COMPILED_MODULES", compiledModules);
        foreach (var section in ScalarOrder)
        {
            var names = ScalarSections[section];
            if (!profile.TryGetProperty(section, out var obj) || obj.ValueKind != JsonValueKind.Object)
                throw Error("OSCFG_BUDGET", $"missing {section}");
            foreach (var name in names)
            {
                var value = U64(obj, name);
                if (!name.EndsWith("Ns", StringComparison.Ordinal) && name != "PoolBytes" && value > uint.MaxValue)
                    throw Error("OSCFG_BUDGET", $"{section}.{name} exceeds uint32");
                var key = section + "." + name;
                fields.Add(key, value);
                Macro(header, key, value);
            }
        }
        header.Append("#define OS_CFG_MEMORY_RETAINED_REPORTS OS_CFG_PLATFORM_REPORTS\n");
        foreach (var field in HostProjection.CoreProfileFields(schema))
        {
            if (!field.Path.StartsWith("Core.", StringComparison.Ordinal) ||
                !field.Constant.StartsWith("OS_CFG_CORE_", StringComparison.Ordinal))
                throw Error("OSCFG_SCHEMA_VERSION", "invalid generated Core profile field");
            var core = profile.GetProperty("Core");
            if (!core.TryGetProperty(field.Name, out var raw))
                throw Error("OSCFG_BUDGET", $"missing {field.Path}");
            var value = U64(core, field.Name);
            if ((field.JsonType == "u64_decimal_string" && raw.ValueKind != JsonValueKind.String) ||
                (field.JsonType == "u32" && (raw.ValueKind != JsonValueKind.Number || value > uint.MaxValue)))
                throw Error("OSCFG_BUDGET", $"invalid {field.Path} JSON type");
            if ((field.Validation is "finite_positive" or "positive" or "target_stack_min_align") &&
                (value == 0 || value == ulong.MaxValue))
                throw Error("OSCFG_BUDGET", $"invalid {field.Path} value");
            if (field.Validation == "target_stack_min_align")
            {
                var minimum = Constant(targetAbi, "StackPolicyFloorBytes");
                var alignment = Constant(targetAbi, "StackAlignmentBytes");
                if (alignment == 0 || (alignment & (alignment - 1)) != 0 ||
                    value < minimum || value % alignment != 0)
                    throw Error("OSCFG_BUDGET", $"{field.Path} violates target stack bounds");
            }
            if (field.Validation == "target_sched_range" &&
                (value < Constant(targetAbi, "SchedulerPriorityMinimum") ||
                 value > Constant(targetAbi, "SchedulerPriorityMaximum")))
                throw Error("OSCFG_BUDGET", $"{field.Path} violates target scheduler range");
            fields.Add(field.Path, value);
            header.Append($"#define {field.Constant} {(field.JsonType == "u64_decimal_string" ? $"UINT64_C({value})" : $"{value}u")}\n");
        }
        fields.Add("DeviceManagementTimeoutNs", U64(profile, "DeviceManagementTimeoutNs"));
        Macro(header, "DeviceManagementTimeoutNs", fields["DeviceManagementTimeoutNs"]);
        var cpuPoolAlignment = Constant(targetAbi, "CpuPoolAlignmentBytes");
        if (cpuPoolAlignment == 0 || cpuPoolAlignment > uint.MaxValue ||
            (cpuPoolAlignment & (cpuPoolAlignment - 1)) != 0)
            throw Error("OSCFG_BUDGET", "TargetAbi CpuPoolAlignmentBytes is invalid");
        fields.Add("Consoles.PayloadAlignment", cpuPoolAlignment);
        Macro(header, "Consoles.PayloadAlignment", cpuPoolAlignment);
        var privateClockConfigs = checked((ulong)privateClockDefaults *
            fields["Platform.SnapshotCount"]);
        if (privateClockConfigs > uint.MaxValue)
            throw Error("OSCFG_BUDGET", "private clock config slots overflow");
        fields.Add("Platform.PrivateClockDefaults", privateClockDefaults);
        Macro(header, "Platform.PrivateClockDefaults", privateClockDefaults);
        Macro(header, "Platform.PrivateClockConfigs", privateClockConfigs);
        Macro(header, "Platform.ClockBindings", compiledClockBindings);
        foreach (var section in ArrayOrder)
        {
            var names = ArraySections[section];
            var entries = RequiredArray(profile, section);
            var seen = new HashSet<string>(StringComparer.Ordinal);
            foreach (var entry in entries.EnumerateArray())
            {
                var stableName = String(entry, "StableName");
                if (!deviceIds.ContainsKey(stableName) || !seen.Add(stableName))
                    throw Error("OSCFG_BUDGET", $"{section}: unknown or duplicate device {stableName}");
                foreach (var name in names)
                {
                    var value = U64(entry, name);
                    if (!name.EndsWith("Ns", StringComparison.Ordinal) && value > uint.MaxValue)
                        throw Error("OSCFG_BUDGET", $"{section}.{stableName}.{name} exceeds uint32");
                }
            }
            EmitTable(header, source, section, names, entries, deviceIds);
        }
        RequiredArray(profile, "FamilyCapacities");
        var memoryPool = ProductMemoryProfile.Read(profile,
            memoryFacts.Compiled, memoryFacts.HasSelectedDmaRoute);
        if (deviceIds.Keys.Except(deviceFamilies.Keys, StringComparer.Ordinal).Any() ||
            deviceFamilies.Keys.Except(deviceIds.Keys, StringComparer.Ordinal).Any() ||
            deviceIds.Keys.Except(deviceRoles.Keys, StringComparer.Ordinal).Any() ||
            deviceIds.Keys.Except(deviceEnabled.Keys, StringComparer.Ordinal).Any())
            throw Error("OSCFG_BUDGET", "device/family graph mismatch");
        foreach (var (name, familyId) in familyConstants.OrderBy(e => e.Key, StringComparer.Ordinal))
        {
            if (!name.StartsWith("OS_FAMILY_", StringComparison.Ordinal)) continue;
            var count = deviceFamilies.Values.Count(id => id == familyId);
            header.Append($"#define OS_CFG_{name[10..]}_INSTANCES {count}u\n");
        }
        EmitFmcCapacities(header, profile, deviceRoles, deviceEnabled,
            fields, roles);
        EmitSpiDerivations(header, profile, deviceFamilies, deviceRoles,
            familyConstants, roles);
        ValidateFields(fields, retainsBootFoundation);
        ValidateArrays(profile, targetAbi, fields, deviceIds,
            providerMetadataCount);
        if (publishedPathCount > fields["Core.PublishedPaths"])
            throw Error("OSCFG_BUDGET", "published path count exceeds per-frame capacity");
        if (!familyConstants.TryGetValue("OS_FAMILY_UART", out var uartFamily) &&
            RequiredArray(profile, "Consoles").GetArrayLength() != 0)
            throw Error("OSCFG_SCHEMA_VERSION", "UART family identity missing");
        foreach (var console in RequiredArray(profile, "Consoles").EnumerateArray())
        {
            var name = String(console, "StableName");
            if (deviceFamilies[name] != uartFamily || !deviceEnabled[name])
                throw Error("OSCFG_REFERENCE", $"console {name} is not an enabled UART");
        }
        DeriveCounts(profile, targetAbi, fields);
        foreach (var name in new[] { "PayloadBytesTotal", "PollWaitersTotal", "PacketSlotsTotal",
                     "ReadDescriptionsTotal", "WriteDescriptionsTotal", "ShellInstancesTotal",
                     "ShellWorkersTotal", "ShellCommandSlotsTotal", "ShellArgvSlotsTotal",
                     "ShellLineBytesTotal", "ShellWorkerStackBytesTotal" })
        {
            var value = fields["Consoles." + name];
            if (value > uint.MaxValue)
                throw Error("OSCFG_BUDGET", $"Consoles.{name} exceeds target size_t");
            Macro(header, "Consoles." + name, value);
        }
        EmitUartCapacities(header, source, schema, profile, deviceIds, deviceFamilies,
            deviceEnabled, familyConstants, cpuPoolAlignment, fields);
        if (memoryPool is not null && targetAbi.Layout.PointerBits == 32 &&
            memoryPool.PoolBytes > uint.MaxValue)
            throw Error("OSCFG_BUDGET", "Pools[0].PoolBytes exceeds selected target SIZE_MAX");
        var memoryLayout = EmitMemory(header, source, memoryPool,
            memoryFacts, selectedPlacementCount, fields);
        if (canonicalBytes > fields["Platform.SnapshotBytes"])
            throw Error("OSCFG_BUDGET", "canonical image exceeds the owned snapshot extent");
        if (memoryFacts.Compiled)
        {
            var reportRows = new[] { "Regions", "Masters", "Views",
                "Edges", "CpuSnapshots", "Reservations", "Paths" }
                .Aggregate(0UL, (sum, name) =>
                    checked(sum + fields["Memory." + name]));
            if (reportRecords > reportRows)
                throw Error("OSCFG_BUDGET", "report rows exceed selected per-report envelope");
        }
        else if (reportRecords != 0)
            throw Error("OSCFG_BUDGET", "unselected report has records");
        fields.Add("PointerBits", Constant(targetAbi, "PointerBits"));
        fields.Add("Consoles.Count", (ulong)RequiredArray(profile, "Consoles").GetArrayLength());
        var pools = ComputePools(targetAbi, fields);
        var peak = pools.Where(p => p.Placement == "internal" &&
            p.ChargedBytes.HasValue).Aggregate(0UL, (sum, p) =>
                checked(sum + p.ChargedBytes!.Value));
        var unresolved = pools.Any(pool => pool.UnresolvedFinalGate);
        if (peak > targetBudgets.InternalCriticalBytes)
            throw Error("OSCFG_BUDGET", $"internal peak {peak} exceeds {targetBudgets.InternalCriticalBytes}");
        var recipients = checked(fields["Core.Requests"] * fields["Core.ReliableRecipientsPerRequest"]);
        var guaranteed = fields["Core.ReliableDeliveries"] >= recipients;
        header.Append("#endif\n");
        return new(header.ToString(), source.ToString(), pools, peak,
            guaranteed, memoryLayout, unresolved, compiledModules);
    }

    private static void EmitFmcCapacities(StringBuilder header,
        JsonElement profile, IReadOnlyDictionary<string, string> deviceRoles,
        IReadOnlyDictionary<string, bool> deviceEnabled,
        Dictionary<string, ulong> fields, EffectiveRoleCatalog roles)
    {
        if (!roles.TryGet(typeof(FmcController),
                out var controllerRole) ||
            !roles.TryGet(typeof(FmcTarget),
                out var targetRole))
            throw Error("OSCFG_BINDING_VERSION",
                "selected FMC role catalog is absent");
        var controllers = checked((ulong)deviceRoles.Count(item =>
            item.Value == controllerRole.StableRoleKey &&
            deviceEnabled[item.Key]));
        var banks = checked((ulong)deviceRoles.Count(item =>
            item.Value == targetRole.StableRoleKey &&
            deviceEnabled[item.Key]));
        ulong observers = 0;
        foreach (var entry in RequiredArray(profile, "Devices").EnumerateArray())
        {
            var name = String(entry, "StableName");
            if (deviceRoles.TryGetValue(name, out var role) &&
                role == targetRole.StableRoleKey && deviceEnabled[name])
                observers = checked(observers + U64(entry, "Sessions"));
        }
        foreach (var (name, count) in new[] {
                     ("Fmc.Controllers", controllers),
                     ("Fmc.Banks", banks),
                     ("Fmc.ObserverSessions", observers) })
        {
            if (count > uint.MaxValue)
                throw Error("OSCFG_BUDGET", $"{name} exceeds target pool bound");
            fields.Add(name, count);
            Macro(header, name, count);
        }
    }

    private static void ValidateFields(Dictionary<string, ulong> f,
        bool retainsBootFoundation)
    {
        static void Need(bool ok, string message) { if (!ok) throw Error("OSCFG_BUDGET", message); }
        Need(f["Core.StaticDevices"] + f["Core.DynamicDevices"] >= 1, "at least one device slot is required");
        Need(f["Core.SessionsPerDevice"] <= f["Core.Sessions"] && f["Core.SessionsPerProcess"] <= f["Core.Sessions"], "session quota exceeds pool");
        Need(f["Core.ReliableRecipientsPerRequest"] >= 1 && f["Core.DispatchEventsPerRound"] >= 1, "completion/dispatcher capacity is zero");
        Need(f["Core.DispatchTimeNs"] is > 0 and < ulong.MaxValue && f["DeviceManagementTimeoutNs"] is > 0 and < ulong.MaxValue, "timeout must be finite");
        Need(f["Core.AllowedPriorityMax"] <= 3, "priority must be 0..3");
        Need(f["Services.Transitions"] == 1, "v1 requires one service transition");
        Need(f["Storage.Mounts"] != 0 || f["Storage.FsBytesPerMount"] == 0, "disabled storage has nonzero FS bytes");
        Need(f["Platform.SnapshotCount"] >= 2 && f["Platform.Reports"] >= 2 && f["Platform.SwitchTokens"] >= 1, "switch needs old/new snapshot and report capacity");
        Need(f["Platform.PublicationFrames"] >= 2 &&
             f["Platform.Reports"] >= f["Platform.PublicationFrames"],
             "publication frame/report retention capacity invalid");
        if (retainsBootFoundation)
            Need(f["Platform.SnapshotCount"] >= 3 &&
                 f["Platform.PublicationFrames"] >= 3 &&
                 f["Platform.Reports"] >= 3,
                 "BootOnly provider lease plus Ready and next candidate require three retained snapshots/frames/reports");
        Need(f["Platform.Reports"] >= 2, "memory normalization needs two retained reports");
    }

    private static void ValidateArrays(JsonElement profile, TargetAbiCatalog targetAbi, Dictionary<string, ulong> f,
        IReadOnlyDictionary<string, ulong> deviceIds,
        uint providerMetadataCount)
    {
        static void Need(bool ok, string message) { if (!ok) throw Error("OSCFG_BUDGET", message); }
        Need(f["Core.StaticDevices"] >= checked((ulong)deviceIds.Count +
            providerMetadataCount),
            "static device slots are below selected app/provider graph");
        ulong requests = 0;
        ulong sessions = 0;
        foreach (var entry in RequiredArray(profile, "Devices").EnumerateArray())
        {
            requests = checked(requests + U64(entry, "Requests"));
            sessions = checked(sessions + U64(entry, "Sessions"));
        }
        Need(requests <= f["Core.Requests"] && sessions <= f["Core.Sessions"], "device quotas exceed shared pools");
        foreach (var entry in RequiredArray(profile, "Consoles").EnumerateArray())
        {
            Need(U64(entry, "ShellWorkers") <= 1, "console shell workers must be 0 or 1");
            var instances = U64(entry, "ShellInstances");
            var workers = U64(entry, "ShellWorkers");
            if (instances == 0)
                Need(workers == 0 && U64(entry, "ShellCommands") == 0 &&
                     U64(entry, "ShellArgv") == 0 && U64(entry, "ShellLineBytes") == 0 &&
                     U64(entry, "ShellWorkerStackBytes") == 0 && U64(entry, "ShellWorkerPriority") == 0,
                    "disabled shell retains capacity");
            else
            {
                var stack = U64(entry, "ShellWorkerStackBytes");
                var priority = U64(entry, "ShellWorkerPriority");
                var alignment = Constant(targetAbi, "StackAlignmentBytes");
                Need(workers == 1 && instances >= workers && U64(entry, "ShellCommands") >= 1 &&
                     U64(entry, "ShellArgv") >= 1 && U64(entry, "ShellLineBytes") >= 1,
                    "enabled shell capacity is incomplete");
                Need(alignment != 0 && (alignment & (alignment - 1)) == 0 &&
                     stack >= Constant(targetAbi, "StackPolicyFloorBytes") && stack <= uint.MaxValue &&
                     stack % alignment == 0 &&
                     priority >= Constant(targetAbi, "SchedulerPriorityMinimum") &&
                     priority <= Constant(targetAbi, "SchedulerPriorityMaximum"),
                    "shell worker stack or priority violates target bounds");
            }
        }
        foreach (var entry in RequiredArray(profile, "UsbHosts").EnumerateArray())
        {
            var q = U64(entry, "Requests");
            Need(U64(entry, "Endpoints") >= U64(entry, "Ports") && q >= 1 &&
                 U64(entry, "IsoRequests") < q &&
                 U64(entry, "DescriptorBytes") >= U64(entry, "DescriptorBytesPerDevice") &&
                 U64(entry, "DescriptorBytesPerDevice") >= 18 &&
                 U64(entry, "QueuePerEndpoint") >= 1, "USB Host EP0/descriptor/request reserve invalid");
            Need(U64(entry, "EnumerationTimeoutNs") is > 0 and < ulong.MaxValue &&
                 U64(entry, "PeriodicBudgetNs") is > 0 and < ulong.MaxValue,
                 "USB Host timeout/budget must be finite");
        }
        foreach (var entry in RequiredArray(profile, "UsbDevices").EnumerateArray())
        {
            Need(U64(entry, "Endpoints") >= 1 && U64(entry, "Requests") >= 1 &&
                 U64(entry, "SetupReports") >= U64(entry, "ControlTokens"),
                 "USB Device EP0/setup reserve invalid");
        }
        foreach (var entry in RequiredArray(profile, "Cameras").EnumerateArray())
        {
            Need(U64(entry, "Frames") >= U64(entry, "HardwareCaptures") &&
                 U64(entry, "HardwareCaptures") >= 1 &&
                 U64(entry, "Consumers") >= U64(entry, "CaptureRequests"),
                 "camera capture reserve invalid");
        }
        foreach (var entry in RequiredArray(profile, "Adcs").EnumerateArray())
        {
            var alignment = U64(entry, "RawAlignment");
            Need(alignment != 0 && (alignment & (alignment - 1)) == 0 &&
                 U64(entry, "Channels") > 0 && U64(entry, "NativeStorageBytes") > 0 &&
                 U64(entry, "CaptureRawStrideBytes") > 0 &&
                 U64(entry, "NormalizeRequired") <= 1, "ADC raw layout invalid");
            Need((U64(entry, "BatchRequests") == 0) == (U64(entry, "BatchFrames") == 0) &&
                 (U64(entry, "Periods") == 0) == (U64(entry, "PeriodFrames") == 0) &&
                 (U64(entry, "BatchRequests") > 0 || U64(entry, "Periods") > 0),
                 "ADC finite/stream capacity invalid");
        }
        Need(f["Storage.Mounts"] == 0 ||
             (f["Storage.FsBytesPerMount"] > 0 && f["Services.Registrations"] >= 1),
             "enabled storage needs FS bytes and service registration");
    }

    private static void EmitSpiDerivations(StringBuilder header, JsonElement profile,
        IReadOnlyDictionary<string, uint> families,
        IReadOnlyDictionary<string, string> roles,
        IReadOnlyDictionary<string, uint> familyConstants,
        EffectiveRoleCatalog selectedRoles)
    {
        if (!familyConstants.TryGetValue("OS_FAMILY_SPI", out var spiFamily)) return;
        if (!selectedRoles.TryGet(typeof(SpiTarget), out var targetRole))
            throw Error("OSCFG_BINDING_VERSION", "selected SPI target role is absent");
        var targets = families.Keys.Where(name => families[name] == spiFamily &&
            roles.GetValueOrDefault(name) == targetRole.StableRoleKey)
            .ToHashSet(StringComparer.Ordinal);
        ulong requests = 0, copyBytes = 0, maxSegments = 0;
        foreach (var entry in RequiredArray(profile, "Devices").EnumerateArray())
        {
            if (!targets.Contains(String(entry, "StableName"))) continue;
            requests = checked(requests + U64(entry, "Requests"));
            copyBytes = checked(copyBytes + U64(entry, "CopyTxBytes"));
        }
        var capacityNames = new HashSet<string>(StringComparer.Ordinal);
        foreach (var entry in RequiredArray(profile, "FamilyCapacities").EnumerateArray())
        {
            var name = String(entry, "StableName");
            if (!targets.Contains(name)) continue;
            if (!capacityNames.Add(name) || !entry.TryGetProperty("Values", out var values) ||
                values.ValueKind != JsonValueKind.Object)
                throw Error("OSCFG_BUDGET", "SPI capacity record missing or duplicate");
            var segments = U64(values, "MaxSegments");
            if (segments == 0 || U64(values, "MaxWordsPerSegment") == 0)
                throw Error("OSCFG_BUDGET", "SPI segment capacity must be positive");
            maxSegments = Math.Max(maxSegments, segments);
        }
        if (capacityNames.Count != targets.Count)
            throw Error("OSCFG_BUDGET", "selected SPI target lacks capacity record");
        Macro(header, "Spi.Targets", (ulong)targets.Count);
        Macro(header, "Spi.Requests", requests);
        Macro(header, "Spi.MaxSegments", maxSegments);
        Macro(header, "Spi.CopyBytes", copyBytes);
    }

    private static void EmitUartCapacities(StringBuilder header, StringBuilder source,
        AbiSchema schema, JsonElement profile, IReadOnlyDictionary<string, ulong> deviceIds,
        IReadOnlyDictionary<string, uint> families,
        IReadOnlyDictionary<string, bool> enabled,
        IReadOnlyDictionary<string, uint> familyConstants,
        ulong cpuPoolAlignment, Dictionary<string, ulong> fields)
    {
        HashSet<string> selected = familyConstants.TryGetValue("OS_FAMILY_UART", out var family) ?
            families.Keys.Where(name => families[name] == family && enabled[name])
                .ToHashSet(StringComparer.Ordinal) : new(StringComparer.Ordinal);
        var rows = new List<(ulong DeviceId, ulong[] Values)>();
        var seen = new HashSet<string>(StringComparer.Ordinal);
        var names = new[] { "RxRingBytes", "RxChunkSlots", "RxChunkBytes",
            "PacketPoolCount", "MaxPacketBytes", "MetadataReceiversMax" };
        foreach (var item in RequiredArray(profile, "FamilyCapacities").EnumerateArray())
        {
            if (!item.TryGetProperty("Uart", out var capacity)) continue;
            var stableName = String(item, "StableName");
            if (!selected.Contains(stableName) || !seen.Add(stableName) ||
                capacity.ValueKind != JsonValueKind.Object ||
                U64(item, "SelectorBindingId") !=
                    checked(schema.BindingCatalog.FamilyBase + family))
                throw Error("OSCFG_BUDGET", $"UART capacity has unknown or duplicate device {stableName}");
            var values = names.Select(name => U64(capacity, name)).ToArray();
            if (values.Any(value => value > uint.MaxValue) ||
                values[0] == 0 || values[1] < 2 || values[2] == 0 ||
                (values[3] == 0 && (values[4] != 0 || values[5] != 0)) ||
                (values[3] != 0 && (values[3] < 2 || values[4] == 0)))
                throw Error("OSCFG_BUDGET", $"UART RX/packet capacity invalid {stableName}");
            rows.Add((deviceIds[stableName], values));
        }
        if (seen.Count != selected.Count)
            throw Error("OSCFG_BUDGET", "selected UART lacks Uart capacity variant");
        rows.Sort((a, b) => a.DeviceId.CompareTo(b.DeviceId));
        var uartCount = checked((uint)rows.Count);
        fields.Add("Uart.Count", uartCount);
        header.Append("typedef struct os_cfg_uart_capacity { uint64_t device_id; uint32_t rx_ring_bytes, rx_chunk_slots, rx_chunk_bytes, packet_pool_count, max_packet_bytes, metadata_receivers_max; } os_cfg_uart_capacity;\n");
        header.Append($"#define OS_CFG_UARTS_COUNT {uartCount}u\n");
        if (rows.Count != 0)
        {
            header.Append("extern const os_cfg_uart_capacity os_cfg_uart_capacities[OS_CFG_UARTS_COUNT];\n");
            source.Append("const os_cfg_uart_capacity os_cfg_uart_capacities[OS_CFG_UARTS_COUNT] = {\n");
            foreach (var row in rows)
                source.Append($"  {{ UINT64_C({row.DeviceId}), {string.Join(", ", row.Values.Select(value => value + "u"))} }},\n");
            source.Append("};\n");
        }
        ulong ring = 0, chunks = 0, chunkBytes = 0, packets = 0;
        ulong packetBytes = 0, assemblers = 0, receipts = 0;
        ulong metadataReceivers = 0;
        ulong sessionSlots = 0, requestSlots = 0, copyTxBytes = 0;
        var deviceQuotas = RequiredArray(profile, "Devices").EnumerateArray()
            .ToDictionary(item => String(item, "StableName"), StringComparer.Ordinal);
        foreach (var row in rows)
        {
            ring = checked(ring + row.Values[0]);
            chunks = checked(chunks + row.Values[1]);
            chunkBytes = checked(chunkBytes + checked(row.Values[1] * row.Values[2]));
            packets = checked(packets + row.Values[3]);
            packetBytes = checked(packetBytes + checked(row.Values[3] *
                Align(row.Values[4], cpuPoolAlignment)));
            if (row.Values[3] != 0) assemblers++;
            receipts = checked(receipts + checked(row.Values[3] * row.Values[5]));
            metadataReceivers = checked(metadataReceivers + row.Values[5]);
            var stableName = deviceIds.Single(pair => pair.Value == row.DeviceId).Key;
            if (!deviceQuotas.TryGetValue(stableName, out var quota))
                throw Error("OSCFG_BUDGET", $"UART device quota missing {stableName}");
            sessionSlots = checked(sessionSlots + U64(quota, "Sessions"));
            requestSlots = checked(requestSlots + U64(quota, "Requests"));
            copyTxBytes = checked(copyTxBytes + U64(quota, "CopyTxBytes"));
        }
        foreach (var (name, value) in new[] {
            ("RxRingBytesTotal", ring), ("RxChunkSlotsTotal", chunks),
            ("RxChunkBytesTotal", chunkBytes), ("PacketSlotsTotal", packets),
            ("PacketPayloadBytesTotal", packetBytes), ("AssemblersTotal", assemblers),
            ("MetadataReceiptsTotal", receipts),
            ("MetadataReceiversTotal", metadataReceivers),
            ("SessionSlotsTotal", sessionSlots),
            ("RequestSlotsTotal", requestSlots),
            ("CopyTxBytesTotal", copyTxBytes),
            ("SubscribersTotal", rows.Count == 0 ? 0 : fields["Core.Subscriptions"]),
            ("DiagReceiptsTotal", rows.Count == 0 ? 0 : fields["Core.LossyEvents"]) })
        {
            if (value > uint.MaxValue)
                throw Error("OSCFG_BUDGET", $"Uart.{name} exceeds target size_t");
            fields.Add("Uart." + name, value);
            Macro(header, "Uart." + name, value);
        }
    }

    private static PoolLayout? EmitMemory(StringBuilder header,
        StringBuilder source, ProductMemoryProfile? profile,
        SelectedMemoryFacts facts, uint selectedPlacementCount,
        Dictionary<string, ulong> fields)
    {
        if (!facts.Compiled)
        {
            if (profile is not null || facts.HookIds.Count != 0)
                throw Error("OSCFG_BUDGET", "unselected memory service has pool facts");
            return null;
        }
        if (profile is null || facts.HookIds.Any(id => id == 0) ||
            facts.HookIds.Distinct().Count() != facts.HookIds.Count ||
            facts.HookIds.Count > 64 || profile.MaxMappings > 1024 ||
            profile.Classes.Count > 32)
            throw Error("OSCFG_BUDGET", "selected memory service exceeds fixed limits");
        static uint Peak(uint boot, uint ready, uint dynamicMax)
        {
            var maximum = (ulong)Math.Max(boot, ready) + dynamicMax;
            if (maximum > uint.MaxValue)
                throw Error("OSCFG_BUDGET", "report metadata capacity exceeds uint32");
            return (uint)maximum;
        }
        var limits = new MemoryReportLimits(
            Peak(facts.BootOnly.Regions, facts.Ready.Regions,
                 facts.DynamicMax.Regions),
            Peak(facts.BootOnly.Masters, facts.Ready.Masters,
                 facts.DynamicMax.Masters),
            Peak(facts.BootOnly.Views, facts.Ready.Views,
                 facts.DynamicMax.Views),
            Peak(facts.BootOnly.Edges, facts.Ready.Edges,
                 facts.DynamicMax.Edges),
            Peak(facts.BootOnly.CpuSnapshots, facts.Ready.CpuSnapshots,
                 facts.DynamicMax.CpuSnapshots),
            ReservationCapacity(facts.BootOnly.Reservations,
                facts.Ready.Reservations, facts.DynamicMax.Reservations,
                selectedPlacementCount),
            Peak(facts.BootOnly.Paths, facts.Ready.Paths,
                 facts.DynamicMax.Paths));
        var report = new[] {
            ("Regions", limits.Regions, 256u),
            ("Masters", limits.Masters, 64u),
            ("Views", limits.Views, 512u),
            ("Edges", limits.Edges, 2048u),
            ("CpuSnapshots", limits.CpuSnapshots, 1024u),
            ("Reservations", limits.Reservations, 512u),
            ("Paths", limits.Paths, 512u) };
        foreach (var (name, value, maximum) in report)
        {
            if (value > maximum || (value == 0 && name is "Regions" or "Masters"))
                throw Error("OSCFG_BUDGET", $"selected report envelope {name} invalid");
            fields.Add("Memory." + name, value);
            Macro(header, "Memory." + name, value);
        }
        var blocks = checked((ulong)profile.Classes.Sum(item =>
            (long)item.BlockCount));
        var classPaths = checked((ulong)profile.Classes.Sum(item =>
            (long)item.PermittedPathIds.Count));
        var payload = profile.Classes.Aggregate(0UL, (sum, item) =>
            checked(sum + checked((ulong)item.BlockBytes * item.BlockCount)));
        if (blocks > int.MaxValue || classPaths > int.MaxValue ||
            payload > profile.PoolBytes)
            throw Error("OSCFG_BUDGET", "pool block/path count overflow");
        var layout = PoolLayoutCompiler.Place(profile.Classes, facts.Backings,
            facts.Reservations, facts.Paths, profile.PoolBytes);
        if (layout.Blocks.Count != (int)blocks)
            throw Error("OSCFG_BUDGET", "pool layout omitted an authorized block");
        foreach (var (name, value) in new[] {
            ("PoolBytes", profile.PoolBytes),
            ("Mappings", (ulong)profile.MaxMappings),
            ("Hooks", (ulong)facts.HookIds.Count),
            ("PoolClassCount", (ulong)profile.Classes.Count),
            ("PoolBlocks", blocks),
            ("PoolClassPathIds", classPaths) })
        {
            fields.Add("Memory." + name, value);
            Macro(header, "Memory." + name, value);
        }
        if (fields["Platform.Reports"] > 8)
            throw Error("OSCFG_BUDGET", "retained reports exceed platform01 hard cap");
        source.Append("#include \"memory_internal.h\"\n");
        var classSize = Math.Max(1, profile.Classes.Count);
        source.Append($"const os_typed_pool_class_config os_generated_pool_classes[{classSize}] = {{\n");
        foreach (var item in profile.Classes)
            source.Append($"  {{ {item.BlockBytes}u, {item.BlockCount}u, {item.BackingId}u }},\n");
        if (profile.Classes.Count == 0) source.Append("  { 0u, 0u, 0u },\n");
        source.Append("};\n");
        source.Append($"const os_typed_pool_block_config os_generated_pool_blocks[{Math.Max(1, layout.Blocks.Count)}] = {{\n");
        foreach (var item in layout.Blocks)
            source.Append($"  {{ {item.BackingId}u, UINT64_C({item.BackingOffset}), {item.BlockBytes}u, {item.ClassIndex}u }},\n");
        if (layout.Blocks.Count == 0) source.Append("  { 0u, UINT64_C(0), 0u, 0u },\n");
        source.Append("};\n");
        source.Append($"const os_typed_pool_class_path_span os_generated_pool_class_paths[{classSize}] = {{\n");
        uint first = 0;
        foreach (var item in profile.Classes)
        {
            source.Append($"  {{ {first}u, {item.PermittedPathIds.Count}u }},\n");
            first = checked(first + (uint)item.PermittedPathIds.Count);
        }
        if (profile.Classes.Count == 0) source.Append("  { 0u, 0u },\n");
        source.Append("};\n");
        source.Append($"const os_transport_path_id os_generated_pool_permitted_path_ids[{Math.Max(1, (int)classPaths)}] = {{\n");
        foreach (var item in profile.Classes)
            foreach (var path in item.PermittedPathIds)
                source.Append($"  {path}u,\n");
        if (classPaths == 0) source.Append("  0u,\n");
        source.Append("};\n");
        return layout;
    }

    // Each desired placement can split around at most A existing actual
    // reservations into A+1 new claims. This sizes metadata only; the report
    // still contains the observed claims rather than this conservative count.
    internal static uint ReservationCapacity(uint bootOnlyBase,
        uint readyBase, uint dynamicMax, uint placementCount)
    {
        try
        {
            var actualRows = checked((ulong)Math.Max(bootOnlyBase, readyBase) +
                dynamicMax);
            var capacity = checked(actualRows +
                checked((ulong)placementCount * checked(actualRows + 1)));
            if (capacity > uint.MaxValue)
                throw Error("OSCFG_BUDGET", "reservation metadata capacity exceeds uint32");
            return (uint)capacity;
        }
        catch (OverflowException)
        {
            throw Error("OSCFG_BUDGET", "reservation metadata capacity overflows uint64");
        }
    }

    private static IReadOnlyList<Pool> ComputePools(TargetAbiCatalog catalog, Dictionary<string, ulong> fields)
    {
        var list = new List<Pool>();
        foreach (var definition in catalog.Definitions.Values
                     .Where(row => row.Kind == 3).OrderBy(row => row.Id))
        {
            if (definition.CountFormula is null || definition.BudgetGroupId is null ||
                !catalog.Layout.Rows.TryGetValue(definition.Id, out var row))
                throw Error("OSCFG_BUDGET", $"incomplete target physical pool {definition.Name}");
            var placement = definition.Placement switch
            {
                "INTERNAL_CRITICAL" when row.Offset == 1 => "internal",
                "INTERNAL_OTHER" when row.Offset == 2 => "internal_other",
                "EXTERNAL_READY" when row.Offset == 3 => "external",
                "ROM" when row.Offset == 4 => "rom",
                _ => throw Error("OSCFG_BUDGET", $"pool placement differs {definition.Name}")
            };
            var linkSymbol = LinkFormula(definition.CountFormula, "LinkMap", 1,
                null);
            var linkRemainder = LinkFormula(definition.CountFormula,
                "LinkMapRemaining", 3, definition.BudgetGroupId);
            var unresolved = definition.ChargeMode == "detail" && linkSymbol ||
                definition.ChargeMode == "upperBound" && linkRemainder;
            if (definition.ChargeMode is not ("detail" or "reference" or "upperBound") ||
                (linkSymbol || linkRemainder) && !unresolved)
                throw Error("OSCFG_BUDGET", $"invalid target charge mode/formula {definition.Name}");
            ulong? count = unresolved ? null :
                new CountFormulaEvaluator(definition.CountFormula,
                    fields).Evaluate();
            ulong? physical = count.HasValue ? checked(count.Value * row.Size) : null;
            if (definition.ChargeMode == "reference")
            {
                var detailIds = definition.DetailIds.Split(',',
                    StringSplitOptions.RemoveEmptyEntries);
                if (detailIds.Length == 0 || detailIds.Any(id =>
                    !uint.TryParse(id, out var number) ||
                    !catalog.Definitions.TryGetValue(number, out var detail) ||
                    detail.Kind != 3 || detail.ChargeMode != "detail"))
                    throw Error("OSCFG_BUDGET", $"reference pool lacks charged detail {definition.Name}");
            }
            list.Add(new(definition.Name, count, row.Size, row.Alignment,
                placement, physical,
                definition.ChargeMode == "reference" ? 0UL : physical,
                definition.ChargeMode, definition.BudgetGroupId, unresolved));
        }
        foreach (var group in list.GroupBy(item => item.BudgetGroupId,
                     StringComparer.Ordinal))
        {
            var bound = group.Where(item => item.ChargeMode == "upperBound")
                .ToArray();
            if (bound.Length > 1)
                throw Error("OSCFG_BUDGET", $"multiple physical upper bounds for {group.Key}");
            // A resolved upperBound row represents the selected link-map
            // remainder after the known detail sites in this group. Keep the
            // details charged; the final map verifier must prove the split.
        }
        if (list.Count == 0) throw Error("OSCFG_BUDGET", "private layout catalog is empty");
        return list;
    }

    private static bool LinkFormula(string formula, string function,
        int argumentCount, string? budgetGroup)
    {
        var prefix = function + "(";
        if (!formula.StartsWith(prefix, StringComparison.Ordinal)) return false;
        if (!formula.EndsWith(')'))
            throw Error("OSCFG_BUDGET", $"malformed {function} target formula");
        var arguments = formula[prefix.Length..^1].Split(',');
        if (arguments.Length != argumentCount ||
            arguments.Any(argument => argument.Length == 0 ||
                argument != argument.Trim()) ||
            budgetGroup is not null && arguments[^1] != budgetGroup)
            throw Error("OSCFG_BUDGET", $"{function} target formula owner differs");
        return true;
    }

    private static void DeriveCounts(JsonElement profile, TargetAbiCatalog targetAbi, Dictionary<string, ulong> f)
    {
        f.Add("Core.DevicesTotal", checked(f["Core.StaticDevices"] + f["Core.DynamicDevices"]));
        f.Add("Core.ReceiverSlots", checked(f["Core.Requests"] * f["Core.ReliableRecipientsPerRequest"]));
        f.Add("Platform.FrameDeviceRows", checked(f["Platform.PublicationFrames"] * f["Core.DevicesTotal"]));
        f.Add("Platform.FramePathRows", checked(f["Platform.PublicationFrames"] * f["Core.PublishedPaths"]));
        f.Add("Platform.FrameGraphNodeViews", checked(f["Platform.PublicationFrames"] * f["Resources.Nodes"]));
        f.Add("Platform.FrameGraphEdgeViews", checked(f["Platform.PublicationFrames"] * f["Resources.Edges"]));
        f.Add("Core.CursorEntriesTotal", checked(f["Core.NamespaceCursors"] * f["Core.EntriesPerCursor"]));
        f.Add("Core.CursorInterfacesTotal", checked(f["Core.NamespaceCursors"] * f["Core.InterfacesPerCursor"]));
        f.Add("Resources.ClaimsTotal", checked(checked(f["Resources.Groups"] + f["Resources.FaultRecords"]) *
            f["Resources.ClaimsPerGroup"]));
        f.Add("Resources.ClosureVisitedSlots", checked(2 * f["Resources.Nodes"]));
        f.Add("Services.CookieBytesTotal", checked(f["Services.Registrations"] * f["Services.CookieBytesPerService"]));
        f.Add("Platform.SnapshotBytesTotal", checked(f["Platform.SnapshotCount"] * f["Platform.SnapshotBytes"]));
        f.Add("Platform.ReportBytesTotal", checked(f["Platform.Reports"] * f["Platform.ReportBytes"]));
        f.Add("Platform.PlanBytesTotal", checked(f["Platform.PreparedPlans"] * f["Platform.PlanBytes"]));

        ulong result = 0, descriptor = 0, copyTx = 0, rx = 0;
        foreach (var device in RequiredArray(profile, "Devices").EnumerateArray())
        {
            var requests = U64(device, "Requests");
            result = checked(result + checked(requests * U64(device, "ResultBytesPerRequest")));
            descriptor = checked(descriptor + checked(requests * U64(device, "DescriptorBytesPerRequest")));
            copyTx = checked(copyTx + U64(device, "CopyTxBytes"));
            rx = checked(rx + U64(device, "RxEvents"));
        }
        f.Add("Devices.ResultBytesTotal", result);
        f.Add("Devices.DescriptorBytesTotal", descriptor);
        f.Add("Devices.CopyTxBytesTotal", copyTx);
        f.Add("Devices.RxEventsTotal", rx);

        ulong consolePayload = 0, pollWaiters = 0, packetSlots = 0;
        ulong readDescriptions = 0, writeDescriptions = 0;
        ulong shellInstances = 0, shellWorkers = 0, shellCommands = 0;
        ulong shellArgv = 0, shellLines = 0, shellStack = 0;
        foreach (var console in RequiredArray(profile, "Consoles").EnumerateArray())
        {
            var slots = checked(U64(console, "QueueCount") + U64(console, "PacketLeases") +
                                U64(console, "ReadDescriptions") + U64(console, "ShellWorkers"));
            consolePayload = checked(consolePayload + checked(slots *
                Align(U64(console, "PacketBytes"), f["Consoles.PayloadAlignment"])));
            packetSlots = checked(packetSlots + slots);
            pollWaiters = checked(pollWaiters + U64(console, "PollWaiters"));
            readDescriptions = checked(readDescriptions + U64(console, "ReadDescriptions"));
            writeDescriptions = checked(writeDescriptions + U64(console, "WriteDescriptions"));
            var instances = U64(console, "ShellInstances");
            var workers = U64(console, "ShellWorkers");
            shellInstances = checked(shellInstances + instances);
            shellWorkers = checked(shellWorkers + workers);
            shellCommands = checked(shellCommands + checked(instances * U64(console, "ShellCommands")));
            shellArgv = checked(shellArgv + checked(workers * U64(console, "ShellArgv")));
            shellLines = checked(shellLines + checked(workers * U64(console, "ShellLineBytes")));
            shellStack = checked(shellStack + checked(workers *
                Align(U64(console, "ShellWorkerStackBytes"), Constant(targetAbi, "StackAlignmentBytes"))));
        }
        f.Add("Consoles.PayloadBytesTotal", consolePayload);
        f.Add("Consoles.PollWaitersTotal", pollWaiters);
        f.Add("Consoles.PacketSlotsTotal", packetSlots);
        f.Add("Consoles.ReadDescriptionsTotal", readDescriptions);
        f.Add("Consoles.WriteDescriptionsTotal", writeDescriptions);
        f.Add("Consoles.ShellInstancesTotal", shellInstances);
        f.Add("Consoles.ShellWorkersTotal", shellWorkers);
        f.Add("Consoles.ShellCommandSlotsTotal", shellCommands);
        f.Add("Consoles.ShellArgvSlotsTotal", shellArgv);
        f.Add("Consoles.ShellLineBytesTotal", shellLines);
        f.Add("Consoles.ShellWorkerStackBytesTotal", shellStack);

        ulong cameraPayload = 0;
        foreach (var camera in RequiredArray(profile, "Cameras").EnumerateArray())
        {
            var frame = checked(U64(camera, "MaxStrideBytes") * U64(camera, "MaxHeight"));
            cameraPayload = checked(cameraPayload + checked(U64(camera, "Frames") * frame));
        }
        f.Add("Cameras.PayloadBytesTotal", cameraPayload);
    }

    private static ulong Align(ulong value, ulong alignment) => checked((value + alignment - 1) & ~(alignment - 1));

    internal static uint Constant(TargetAbiCatalog catalog, string name)
    {
        var matches = catalog.Definitions.Values.Where(row =>
            row.Kind == 4 && row.Name == name).ToArray();
        if (matches.Length != 1)
            throw Error("OSCFG_BUDGET", $"TargetAbi constant {name} is missing or duplicated");
        return catalog.Layout.Constant(matches[0].Id);
    }

    private static void EmitTable(StringBuilder header, StringBuilder source, string section, string[] names,
        JsonElement entries, IReadOnlyDictionary<string, ulong> ids)
    {
        var stem = section switch
        {
            "Devices" => "device",
            "Consoles" => "console",
            _ => Snake(section).ToLowerInvariant()
        };
        header.Append($"typedef struct os_cfg_{stem}_capacity {{ uint64_t device_id;");
        foreach (var name in names)
            header.Append($" {(name.EndsWith("Ns", StringComparison.Ordinal) ? "uint64_t" : "uint32_t")} {Snake(name).ToLowerInvariant()};");
        header.Append($" }} os_cfg_{stem}_capacity;\n#define OS_CFG_{Snake(section)}_COUNT {entries.GetArrayLength()}u\n");
        if (entries.GetArrayLength() == 0) return;
        header.Append($"extern const os_cfg_{stem}_capacity os_cfg_{stem}_capacities[OS_CFG_{Snake(section)}_COUNT];\n");
        source.Append($"const os_cfg_{stem}_capacity os_cfg_{stem}_capacities[OS_CFG_{Snake(section)}_COUNT] = {{\n");
        foreach (var entry in entries.EnumerateArray().OrderBy(e => ids[String(e, "StableName")]))
        {
            source.Append($"  {{ UINT64_C({ids[String(entry, "StableName")]}),");
            foreach (var name in names)
            {
                var value = U64(entry, name);
                source.Append(name.EndsWith("Ns", StringComparison.Ordinal) ?
                    $" UINT64_C({value})," : $" {value}u,");
            }
            source.Append(" },\n");
        }
        source.Append("};\n");
    }

    private static void Macro(StringBuilder header, string path, ulong value) =>
        header.Append($"#define OS_CFG_{Snake(path.Replace('.', '_'))} {(path.EndsWith("Ns", StringComparison.Ordinal) ? $"UINT64_C({value})" : $"{value}u")}\n");

    private static string Snake(string value)
    {
        var result = new StringBuilder();
        for (var i = 0; i < value.Length; i++)
        {
            var c = value[i];
            if (c == '_') { result.Append('_'); continue; }
            if (char.IsUpper(c) && i > 0 && result.Length > 0 && result[^1] != '_' &&
                (char.IsLower(value[i - 1]) || char.IsDigit(value[i - 1]) ||
                 (char.IsUpper(value[i - 1]) && i + 1 < value.Length && char.IsLower(value[i + 1])))) result.Append('_');
            result.Append(char.ToUpperInvariant(c));
        }
        return result.ToString();
    }

    private static JsonElement RequiredArray(JsonElement obj, string name) =>
        obj.TryGetProperty(name, out var value) && value.ValueKind == JsonValueKind.Array
            ? value : throw Error("OSCFG_BUDGET", $"missing {name} array");

    private static ulong U64(JsonElement obj, string name)
    {
        if (!obj.TryGetProperty(name, out var value)) throw Error("OSCFG_BUDGET", $"missing {name}");
        if (value.ValueKind == JsonValueKind.Number && value.TryGetUInt64(out var number)) return number;
        if (value.ValueKind == JsonValueKind.String && ulong.TryParse(value.GetString(), NumberStyles.None, CultureInfo.InvariantCulture, out number)) return number;
        throw Error("OSCFG_BUDGET", $"invalid {name}");
    }

    private static string String(JsonElement obj, string name) =>
        obj.TryGetProperty(name, out var value) && value.ValueKind == JsonValueKind.String && !string.IsNullOrEmpty(value.GetString())
            ? value.GetString()! : throw Error("OSCFG_BUDGET", $"missing {name}");

    private static InvalidDataException Error(string code, string detail) => new($"{code}: {detail}");
}
