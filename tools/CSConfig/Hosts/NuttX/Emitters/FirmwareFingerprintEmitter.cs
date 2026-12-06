using System.Buffers.Binary;
using System.Security.Cryptography;
using System.Text;
using CSConfig.Hardware;
using CSConfig.NuttX.Families;

namespace CSConfig.NuttX;

public static class FirmwareFingerprintEmitter
{
    private const string DomainTag = "CSConfig.NuttX.FirmwareFingerprint.v1";
    private static readonly IReadOnlyDictionary<string, uint> EmptyCapacity =
        new Dictionary<string, uint>(StringComparer.Ordinal);

    public static byte[] ComputeBytes(HardwareProfile profile)
    {
        ArgumentNullException.ThrowIfNull(profile);
        return ComputeBytes(
            profile.MainPlatform,
            profile.FamilyCapacities,
            profile.DriverCapacities,
            profile.RequiresDma,
            profile.ExtraFirmwareSymbols);
    }

    internal static byte[] ComputeBytes(
        IPlatform mainPlatform,
        IReadOnlyDictionary<string, IReadOnlyDictionary<string, uint>> familyCapacities,
        IReadOnlyDictionary<string, uint> driverCapacities,
        bool requiresDma,
        IReadOnlyList<string>? extraFirmwareSymbols = null)
    {
        ArgumentNullException.ThrowIfNull(mainPlatform);
        ArgumentNullException.ThrowIfNull(familyCapacities);
        ArgumentNullException.ThrowIfNull(driverCapacities);

        using var sha = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);

        void AppendStr(string value)
        {
            byte[] utf8 = Encoding.UTF8.GetBytes(value);
            AppendU32(checked((uint)utf8.Length));
            sha.AppendData(utf8);
        }

        void AppendU32(uint value)
        {
            Span<byte> buf = stackalloc byte[4];
            BinaryPrimitives.WriteUInt32LittleEndian(buf, value);
            sha.AppendData(buf);
        }

        void AppendU64(ulong value)
        {
            Span<byte> buf = stackalloc byte[8];
            BinaryPrimitives.WriteUInt64LittleEndian(buf, value);
            sha.AppendData(buf);
        }

        void AppendBool(bool value) => sha.AppendData([value ? (byte)1 : (byte)0]);

        void AppendSchema(StructSchema? schema)
        {
            if (schema is null)
            {
                AppendBool(false);
                return;
            }

            AppendBool(true);
            AppendStr(schema.CTypeName);
            AppendU32(checked((uint)schema.Fields.Count));
            foreach (var field in schema.Fields)
            {
                AppendStr(field.Name);
                AppendU32((uint)field.Kind);
                AppendU32((uint)field.IntKind);
                AppendStr(field.ElementCType ?? string.Empty);
                AppendBool(field.ArrayElementIsBool);
                AppendU32(field.MaxCount);
                AppendSchema(field.NestedStruct);
                AppendSchema(field.ArrayElementStruct);
            }
        }

        void AppendCValue(CValue? val)
        {
            if (val is null)
            {
                AppendU32(0u);
                return;
            }
            switch (val)
            {
                case CInt i:
                    AppendU32(1u);
                    AppendU32((uint)i.Kind);
                    AppendU64(i.Value);
                    break;
                case CBool b:
                    AppendU32(2u);
                    AppendBool(b.Value);
                    break;
                case CStr s:
                    AppendU32(3u);
                    AppendStr(s.Value);
                    break;
                case CIdent id:
                    AppendU32(4u);
                    AppendStr(id.Name);
                    AppendStr(id.Header ?? string.Empty);
                    AppendBool(id.NumericValue.HasValue);
                    if (id.NumericValue is ulong nv)
                    {
                        AppendU32((uint)id.NumericKind);
                        AppendU64(nv);
                    }
                    break;
                case CNull:
                    AppendU32(5u);
                    break;
                case CStruct st:
                    AppendU32(6u);
                    AppendStr(st.Type.Name);
                    AppendStr(st.Type.Header);
                    AppendU32(checked((uint)st.Fields.Count));
                    foreach (var f in st.Fields)
                    {
                        AppendStr(f.Name);
                        AppendCValue(f.Value);
                    }
                    break;
                case CArray arr:
                    AppendU32(7u);
                    AppendStr(arr.Element.Name);
                    AppendStr(arr.Element.Header);
                    AppendU32(checked((uint)arr.Items.Count));
                    foreach (var item in arr.Items)
                        AppendCValue(item);
                    break;
                case CBytes bytes:
                    AppendU32(8u);
                    AppendU32(bytes.ResolvedMaxBytes);
                    AppendU32(checked((uint)bytes.Data.Length));
                    sha.AppendData(bytes.Data);
                    break;
                default:
                    AppendU32(99u);
                    AppendStr(val.GetType().Name);
                    break;
            }
        }

        // 1. Domain & DTB format version (zero board-name / derived-board coupling per I39).
        AppendStr(DomainTag);
        AppendU32(PlatformDtbWriter.FormatVersion);

        // 2. Chip identity, firmware clock tree, & memory topology.
        var chip = mainPlatform.Chip;
        AppendStr(chip.Name);
        AppendStr(chip.Architecture);
        AppendU64(mainPlatform.Clock.SystemClockHz);
        AppendCValue(mainPlatform.Clock.BuildFirmwareObject(mainPlatform.Devices)?.Value ?? mainPlatform.Clock.Config);

        var sortedIdentity = chip.Identity.OrderBy(kv => kv.Key, StringComparer.Ordinal).ToArray();
        AppendU32(checked((uint)sortedIdentity.Length));
        foreach (var (k, v) in sortedIdentity)
        {
            AppendStr(k);
            AppendStr(v);
        }

        // [EXP-06] Hash mainPlatform.MemoryWindows (including MainBoard.ExternalMemoryWindows)
        // rather than chip.MemoryWindows alone; remains 100% invariant to DerivedBoards (I39).
        var sortedWindows = mainPlatform.MemoryWindows
            .OrderBy(w => w.CpuBase)
            .ThenBy(w => w.DmaBase)
            .ThenBy(w => w.Size)
            .ThenBy(w => w.Name, StringComparer.Ordinal)
            .ToArray();
        AppendU32(checked((uint)sortedWindows.Length));
        foreach (var w in sortedWindows)
        {
            AppendStr(w.Name);
            AppendU64(w.CpuBase);
            AppendU64(w.DmaBase);
            AppendU64(w.Size);
            AppendU64(w.MasterMask);
            AppendU32((uint)w.Access);
            AppendU32((uint)w.CachePolicy);
            AppendU32(w.CacheLineBytes);
        }

        var sortedManualHeapWindows = mainPlatform.Firmware.ManualHeapWindows
            .Select(w => w.Trim())
            .OrderBy(w => w, StringComparer.Ordinal)
            .ToArray();
        AppendStr("manual_heap_windows_v1");
        AppendU32(checked((uint)sortedManualHeapWindows.Length));
        foreach (var wName in sortedManualHeapWindows)
            AppendStr(wName);

        // 3. Providers & extracted config schema.
        var providerSchemas = EmitterHelpers.BuildFirmwareProviderSchemas(mainPlatform);
        var sortedProviders = mainPlatform.Providers
            .OrderBy(p => p.Symbol, StringComparer.Ordinal)
            .ToArray();
        AppendU32(checked((uint)sortedProviders.Length));
        foreach (var p in sortedProviders)
        {
            AppendStr(p.Symbol);
            AppendU32((uint)p.Kind);
            AppendStr(p.ConfigType.Name);
            AppendStr(p.ConfigType.Header);
            AppendSchema(providerSchemas[p.Symbol]);
        }

        // 4. Included drivers & extracted HW/family schemas.
        var driverSchemas = EmitterHelpers.BuildFirmwareDriverSchemas(mainPlatform);
        var sortedDrivers = mainPlatform.IncludedDrivers
            .OrderBy(d => d.Compatible, StringComparer.Ordinal)
            .ThenBy(d => d.Symbol, StringComparer.Ordinal)
            .ToArray();
        AppendU32(checked((uint)sortedDrivers.Length));
        foreach (var drv in sortedDrivers)
        {
            AppendStr(drv.Compatible);
            AppendStr(drv.Symbol);
            AppendStr(drv.Header);
            AppendStr(drv.ConfigSymbol);
            AppendStr(drv.Family.Name);
            AppendStr(drv.Family.ConfigSymbol);
            AppendStr(drv.Family.DeviceType.Name);
            AppendStr(drv.Family.FamilyConfigType.Name);
            AppendBool(drv.SupportsPoll);
            AppendBool(drv.SupportsIrq);
            AppendBool(drv.SupportsDma);
            if (drv.PrivStateType is { } privType)
            {
                AppendStr("priv_state_v1");
                AppendStr(privType.Name);
                AppendStr(privType.Header);
            }
            AppendSchema(driverSchemas[drv]);
        }

        var familySchemas = EmitterHelpers.BuildFirmwareFamilySchemas(mainPlatform);
        var sortedFamilies = mainPlatform.IncludedFamilies
            .OrderBy(f => f.Name, StringComparer.Ordinal)
            .ToArray();
        AppendU32(checked((uint)sortedFamilies.Length));
        foreach (var fam in sortedFamilies)
        {
            AppendStr(fam.Name);
            AppendStr(fam.ConfigSymbol);
            AppendStr(fam.DeviceType.Name);
            AppendStr(fam.FamilyConfigType.Name);
            AppendSchema(familySchemas[fam]);
        }

        // 5. Effective firmware capacities & DMA requirement.
        AppendBool(requiresDma);
        foreach (var pkg in NuttXFamilyRegistry.All)
        {
            var cap = familyCapacities.TryGetValue(pkg.Family.Name, out var foundCap)
                ? foundCap
                : EmptyCapacity;

            if (pkg.FingerprintCapTag is null)
            {
                var sortedCap = cap.OrderBy(kv => kv.Key, StringComparer.Ordinal).ToArray();
                AppendU32(checked((uint)sortedCap.Length));
                foreach (var (k, v) in sortedCap)
                {
                    AppendStr(k);
                    AppendU32(v);
                }
            }
            else if (cap.Values.Any(v => v > 0u))
            {
                AppendStr(pkg.FingerprintCapTag);
                foreach (var (k, v) in cap.OrderBy(kv => kv.Key, StringComparer.Ordinal))
                {
                    AppendStr(k);
                    AppendU32(v);
                }
            }
        }

        if (extraFirmwareSymbols is { Count: > 0 })
        {
            AppendStr("extra_cfg_syms");
            AppendU32(checked((uint)extraFirmwareSymbols.Count));
            foreach (var sym in extraFirmwareSymbols)
                AppendStr(sym);
        }

        // [EXP-06] Hash compiled firmware static pool budgets & GlobalStoragePools
        // (computed strictly from MainPlatform + MainBoard.Firmware capacities per I39).
        IReadOnlyDictionary<string, uint> GetCap(FamilyRef fam) =>
            familyCapacities.TryGetValue(fam.Name, out var c) ? c : EmptyCapacity;

        uint deviceCapacity = EmitterHelpers.ComputeFirmwareDeviceCapacity(mainPlatform, GetCap);
        uint resourceCapacity = EmitterHelpers.ComputeFirmwareResourceCapacity(mainPlatform, deviceCapacity);
        uint configArenaBytes = EmitterHelpers.ComputeFirmwareConfigArenaBytes(
            mainPlatform, deviceCapacity, resourceCapacity, GetCap);
        AppendStr("fw_pools_v1");
        AppendU32(deviceCapacity);
        AppendU32(resourceCapacity);
        AppendU32(configArenaBytes);

        var storageLayout = EmitterHelpers.BuildFirmwareStorageLayout(mainPlatform, GetCap);
        AppendU32(checked((uint)storageLayout.GlobalStoragePools.Count));
        foreach (var pool in storageLayout.GlobalStoragePools)
        {
            ulong masterMask = EmitterHelpers.ResolvePoolMasterMask(chip, mainPlatform.MemoryWindows, pool.MemoryDomain);
            AppendStr(pool.Symbol);
            AppendStr(pool.MemoryDomain?.Trim() ?? string.Empty);
            AppendU32(pool.Count);
            AppendU32(pool.Align);
            AppendU64(masterMask);
            AppendStr(string.IsNullOrWhiteSpace(pool.CFamilyEnumMacro) ? "OS_FAMILY_NONE" : pool.CFamilyEnumMacro);
        }

        var sortedSupport = mainPlatform.Firmware.AlsoSupport
            .OrderBy(s => s.Driver.Compatible, StringComparer.Ordinal)
            .ThenBy(s => s.Driver.Symbol, StringComparer.Ordinal)
            .ToArray();
        AppendU32(checked((uint)sortedSupport.Length));
        foreach (var sup in sortedSupport)
        {
            AppendStr(sup.Driver.Compatible);
            AppendStr(sup.Driver.Symbol);
            AppendU32(sup.MaxDevices);
            var budgets = (sup.Budgets ?? new Dictionary<string, uint>())
                .OrderBy(kv => kv.Key, StringComparer.Ordinal)
                .ToArray();
            AppendU32(checked((uint)budgets.Length));
            foreach (var (bk, bv) in budgets)
            {
                AppendStr(bk);
                AppendU32(bv);
            }
            var extras = (sup.ExtraConfigSymbols ?? [])
                .OrderBy(x => x, StringComparer.Ordinal)
                .ToArray();
            AppendU32(checked((uint)extras.Length));
            foreach (var ex in extras)
                AppendStr(ex);
            var reqModes = (sup.RequestedTransports ?? [])
                .OrderBy(m => (int)m)
                .ToArray();
            AppendU32(checked((uint)reqModes.Length));
            foreach (var m in reqModes)
                AppendU32((uint)m);
        }

        if (mainPlatform.Firmware.DriverCapacity.Count > 0)
        {
            var sortedDriverCaps = mainPlatform.Firmware.DriverCapacity
                .OrderBy(dc => dc.Driver.Symbol, StringComparer.Ordinal)
                .ThenBy(dc => dc.Driver.Compatible, StringComparer.Ordinal)
                .ToArray();
            AppendStr("driver_capacity_v1");
            AppendU32(checked((uint)sortedDriverCaps.Length));
            foreach (var dc in sortedDriverCaps)
            {
                AppendStr(dc.Driver.Symbol);
                AppendStr(dc.Driver.Compatible);
                AppendU32(checked((uint)Math.Max(0, dc.MaxDevices)));
            }
        }

        // Effective priv_pool_cap for every included driver with PrivStateType != null
        // (derived strictly from MainPlatform + MainBoard.Firmware per Gate 1 / I39).
        var privDrivers = mainPlatform.IncludedDrivers
            .Where(d => d.PrivStateType is not null)
            .OrderBy(d => d.Symbol, StringComparer.Ordinal)
            .ThenBy(d => d.Compatible, StringComparer.Ordinal)
            .ToArray();
        if (privDrivers.Length > 0)
        {
            AppendStr("driver_priv_caps_v1");
            AppendU32(checked((uint)privDrivers.Length));
            foreach (var drv in privDrivers)
            {
                uint privCap = driverCapacities.TryGetValue(drv.Symbol, out uint cap) ? cap : 0u;
                AppendStr(drv.Symbol);
                AppendU32(privCap);
            }
        }

        // 6. Firmware alias contract (alias name, family name, optional flag; zero target device name coupling).
        var aliases = EmitterHelpers.CollectFirmwareAliases(mainPlatform);
        AppendU32(checked((uint)aliases.Count));
        foreach (var a in aliases)
        {
            AppendStr(a.AliasName);
            AppendStr(a.Family.Name);
            AppendBool(a.Optional);
            if (!string.IsNullOrEmpty(a.Compatible))
            {
                AppendStr("alias_compat_v1");
                AppendStr(a.Compatible);
            }
        }

        // 7. DTB partition contract.
        AppendU64(mainPlatform.Firmware.Dtb.Address);
        AppendU64(mainPlatform.Firmware.Dtb.Size);

        return sha.GetHashAndReset();
    }

    public static string ComputeHex(HardwareProfile profile) =>
        Convert.ToHexStringLower(ComputeBytes(profile));

    public static string EmitHeader(HardwareProfile profile)
    {
        ArgumentNullException.ThrowIfNull(profile);
        byte[] bytes = ComputeBytes(profile);
        string hex = Convert.ToHexStringLower(bytes);

        var sb = new StringBuilder();
        sb.Append("/* Generated by CSConfig. Do not edit. */\n");
        sb.Append("#ifndef __GENERATED_TYPED_FIRMWARE_FINGERPRINT_H\n");
        sb.Append("#define __GENERATED_TYPED_FIRMWARE_FINGERPRINT_H\n\n");
        sb.Append("#include <stdint.h>\n\n");
        sb.Append("#ifndef OS_DTB_FORMAT_VERSION\n");
        sb.Append($"#  define OS_DTB_FORMAT_VERSION {PlatformDtbWriter.FormatVersion}u\n");
        sb.Append("#endif\n");
        sb.Append($"#define OS_FIRMWARE_FINGERPRINT_BYTES {PlatformDtbWriter.FingerprintSize}u\n");
        sb.Append($"#define OS_FIRMWARE_FINGERPRINT_HEX \"{hex}\"\n");
        sb.Append("#define OS_FIRMWARE_FINGERPRINT_INIT \\\n");
        sb.Append("  { \\\n");
        for (int i = 0; i < bytes.Length; i += 8)
        {
            sb.Append("    ");
            int end = Math.Min(bytes.Length, i + 8);
            for (int j = i; j < end; j++)
            {
                sb.Append($"0x{bytes[j]:x2}u");
                if (j + 1 < bytes.Length)
                    sb.Append(", ");
            }
            sb.Append(" \\\n");
        }
        sb.Append("  }\n\n");
        sb.Append("#endif /* __GENERATED_TYPED_FIRMWARE_FINGERPRINT_H */\n");
        return sb.ToString();
    }
}
