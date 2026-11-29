using System.Globalization;
using System.Text;
using CSConfig.Codegen;
using CSConfig.Hardware;
using CSConfig.NuttX.Families;

namespace CSConfig.NuttX;

public static class TypedFirmwareEmitter
{
    public static string Emit(
        HardwareProfile profile,
        ReadOnlySpan<byte> mainDtb,
        ReadOnlySpan<byte> expectedFingerprint)
    {
        ArgumentNullException.ThrowIfNull(profile);
        if (mainDtb.IsEmpty)
        {
            string srcFile = (profile.MainPlatform as NuttXPlatform)?.SourceFile ?? profile.MainPlatform.Source?.File ?? "board.cs";
            throw new InvalidDataException($"{srcFile}:Dtb OSCFG_CONFIG_MISSING: Default DTB must not be empty.");
        }
        if (expectedFingerprint.Length != PlatformDtbWriter.FingerprintSize)
            throw new ArgumentException($"Fingerprint must be {PlatformDtbWriter.FingerprintSize} bytes.", nameof(expectedFingerprint));

        var main = profile.MainPlatform;
        var allFirmwareDevices = main.Devices
            .Concat(profile.DerivedBoards.SelectMany(d => d.Platform.Devices))
            .ToArray();
        var firmwareObjects = main.Chip.BuildFirmwareObjects(main, allFirmwareDevices);

        var includes = new IncludeCollector();
        includes.Add("<generated/typed/devices.h>");
        includes.Add("<generated/typed/firmware_fingerprint.h>");
        includes.Add("<nuttx/typed/types.h>");
        includes.Add("<nuttx/typed/driver.h>");
        includes.Add("<nuttx/typed/provider.h>");
        includes.Add("<nuttx/typed/platform.h>");
        includes.Add("<nuttx/typed/dma.h>");
        includes.Add("<stddef.h>");
        includes.Add("<stdint.h>");
        includes.Add("<stdbool.h>");

        foreach (var fam in main.IncludedFamilies)
        {
            includes.Add(fam, includeStorageHeader: true);
            if (fam.ConfigSchema is { } famProto)
                includes.Add(famProto);
        }
        foreach (var drv in main.IncludedDrivers)
        {
            includes.Add(drv, includeStorageHeader: true);
            if (drv.ConfigSchema is { } drvProto)
                includes.Add(drvProto);
        }
        foreach (var prov in main.Providers)
        {
            includes.Add(prov);
            if (prov.ConfigSchema is { } provProto)
                includes.Add(provProto);
        }
        foreach (var dev in main.Devices)
            includes.Add(dev, includeStorageHeader: true);
        if (main.Clock.Config is { } clkCfg)
            includes.Add(clkCfg);
        var seenObjSymbols = new HashSet<string>(StringComparer.Ordinal);
        foreach (var obj in firmwareObjects)
        {
            if (obj is null || obj.Value is null || !CValueEmitter.IsValidIdentifier(obj.Symbol))
                throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Invalid firmware C object symbol '{obj?.Symbol ?? "<null>"}'.");
            if (!seenObjSymbols.Add(obj.Symbol))
                throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Duplicate firmware C object symbol '{obj.Symbol}'.");
            includes.Add(obj.Value);
        }

        var numericIdents = new Dictionary<string, (ulong Value, CIntKind Kind)>(StringComparer.Ordinal);
        foreach (var fam in main.IncludedFamilies)
        {
            if (fam.ConfigSchema is { } famSchemaProto)
                CollectNumericCIdents(famSchemaProto, numericIdents, includes);
        }
        foreach (var drv in main.IncludedDrivers)
        {
            if (drv.ConfigSchema is { } drvSchemaProto)
                CollectNumericCIdents(drvSchemaProto, numericIdents, includes);
        }
        foreach (var prov in main.Providers)
        {
            if (prov.ConfigSchema is { } provSchemaProto)
                CollectNumericCIdents(provSchemaProto, numericIdents, includes);
        }
        if (main.Clock.Config is { } clkConfig)
            CollectNumericCIdents(clkConfig, numericIdents, includes);
        foreach (var obj in firmwareObjects)
            CollectNumericCIdents(obj.Value, numericIdents, includes);
        foreach (var dev in main.Devices)
        {
            CollectNumericCIdents(dev.HwConfig, numericIdents, includes);
            CollectNumericCIdents(dev.FamilyConfig, numericIdents, includes);
            foreach (var res in dev.Resources)
                CollectNumericCIdents(res.Config, numericIdents, includes);
        }

        foreach (var derived in profile.DerivedBoards)
        {
            if (derived.Platform.Clock.Config is { } dClk)
                CollectNumericCIdents(dClk, numericIdents, includes);
            foreach (var dDev in derived.Platform.Devices)
            {
                CollectNumericCIdents(dDev.HwConfig, numericIdents, includes);
                CollectNumericCIdents(dDev.FamilyConfig, numericIdents, includes);
                foreach (var dRes in dDev.Resources)
                    CollectNumericCIdents(dRes.Config, numericIdents, includes);
            }
        }

        // Extract schemas for included drivers, families, and providers.
        var driverSchemas = EmitterHelpers.BuildFirmwareDriverSchemas(main);
        var familySchemas = EmitterHelpers.BuildFirmwareFamilySchemas(main);
        var providerSchemas = EmitterHelpers.BuildFirmwareProviderSchemas(main);

        var sb = new StringBuilder();
        sb.Append("/* Generated by CSConfig. Do not edit. */\n");
        sb.Append("#define OS_TYPED_ALLOW_STORAGE_HEADERS 1\n");
        sb.Append(includes.FormatDirectives());
        sb.Append('\n');
        sb.Append($"_Static_assert(OS_DTB_FORMAT_VERSION == {PlatformDtbWriter.FormatVersion}u, \"DTB format version mismatch\");\n\n");

        // 1. HAL constant _Static_asserts.
        if (numericIdents.Count > 0)
        {
            foreach (var (name, (val, kind)) in numericIdents.OrderBy(kv => kv.Key, StringComparer.Ordinal))
            {
                string literal = CValueEmitter.EmitInitializer(new CInt(val, kind));
                if (IsSignedIntKind(kind))
                {
                    sb.Append($"_Static_assert((int64_t)({name}) == (int64_t)({literal}), \"HAL constant mismatch: {name}\");\n");
                }
                else
                {
                    sb.Append($"_Static_assert((uint64_t)({name}) == (uint64_t)({literal}), \"HAL constant mismatch: {name}\");\n");
                }
            }
            sb.Append('\n');
        }

        // 2. DTB decode tables (nested bottom-up, then top-level).
        var emittedTables = new Dictionary<string, string>(StringComparer.Ordinal);
        var usedTableSymbols = new HashSet<string>(StringComparer.Ordinal);

        string EmitSchemaTable(StructSchema schema, string preferredSymbol)
        {
            if (schema.Fields.Count == 0)
                return "NULL";

            string key = BuildSchemaKey(schema);
            if (emittedTables.TryGetValue(key, out string? existingSym))
                return existingSym;

            var childTableByField = new Dictionary<string, string>(StringComparer.Ordinal);
            foreach (var field in schema.Fields)
            {
                if (field.Kind == FieldSchemaKind.Struct && field.NestedStruct is { Fields.Count: > 0 } nested)
                {
                    string nestedSym = $"g_os_fields_type_{EmitterHelpers.SanitizeSymbolFragment(nested.CTypeName)}";
                    childTableByField[field.Name] = EmitSchemaTable(nested, nestedSym);
                }
                else if (field.Kind == FieldSchemaKind.Array && field.ArrayElementStruct is { Fields.Count: > 0 } elemNested)
                {
                    string elemSym = $"g_os_fields_type_{EmitterHelpers.SanitizeSymbolFragment(elemNested.CTypeName)}";
                    childTableByField[field.Name] = EmitSchemaTable(elemNested, elemSym);
                }
            }

            string tableSym = AllocateUniqueSymbol(preferredSymbol, usedTableSymbols);
            emittedTables[key] = tableSym;

            sb.Append($"static const os_dtb_field_desc {tableSym}[] =\n");
            sb.Append("{\n");
            for (int i = 0; i < schema.Fields.Count; i++)
            {
                var field = schema.Fields[i];
                string parentType = schema.CTypeName;
                string fieldName = field.Name;

                string kindExpr;
                string subfieldsExpr = "NULL";
                string subfieldCountExpr = "0u";
                string elemSizeExpr = "0u";
                string maxCountExpr = "0u";

                switch (field.Kind)
                {
                    case FieldSchemaKind.Int:
                        kindExpr = MapFieldIntKind(field.IntKind);
                        break;

                    case FieldSchemaKind.Bool:
                        kindExpr = "OS_DTB_FIELD_BOOL";
                        break;

                    case FieldSchemaKind.Str:
                        kindExpr = "OS_DTB_FIELD_STR";
                        break;

                    case FieldSchemaKind.RefNode:
                        kindExpr = "OS_DTB_FIELD_REF_NODE";
                        break;

                    case FieldSchemaKind.RefProvider:
                        kindExpr = "OS_DTB_FIELD_REF_PROVIDER";
                        break;

                    case FieldSchemaKind.RefStorage:
                        kindExpr = "OS_DTB_FIELD_REF_STORAGE";
                        break;

                    case FieldSchemaKind.PtrOrNull:
                        kindExpr = "OS_DTB_FIELD_PTR_OR_NULL";
                        break;

                    case FieldSchemaKind.Struct:
                    {
                        var nested = field.NestedStruct!;
                        string nestedType = nested.CTypeName;
                        kindExpr =
                            $"_Generic(((({parentType} *)0)->{fieldName}), " +
                            $"{nestedType}: OS_DTB_FIELD_STRUCT, " +
                            $"const {nestedType} *: OS_DTB_FIELD_PTR_OR_NULL, " +
                            $"{nestedType} *: OS_DTB_FIELD_PTR_OR_NULL)";
                        if (childTableByField.TryGetValue(fieldName, out string? subSym))
                        {
                            subfieldsExpr = subSym;
                            subfieldCountExpr = $"(uint16_t)(sizeof({subSym}) / sizeof({subSym}[0]))";
                        }
                        elemSizeExpr = $"(uint16_t)sizeof({nestedType})";
                        break;
                    }

                    case FieldSchemaKind.Array:
                        kindExpr = "OS_DTB_FIELD_ARRAY";
                        if (childTableByField.TryGetValue(fieldName, out string? arrSym))
                        {
                            subfieldsExpr = arrSym;
                            subfieldCountExpr = $"(uint16_t)(sizeof({arrSym}) / sizeof({arrSym}[0]))";
                        }
                        if (!string.IsNullOrWhiteSpace(field.ElementCType))
                            elemSizeExpr = $"(uint16_t)sizeof({field.ElementCType})";
                        maxCountExpr = $"{field.MaxCount}u";
                        break;

                    default:
                        throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Unsupported FieldSchemaKind '{field.Kind}'.");
                }

                sb.Append("  {\n");
                sb.Append($"    .name = {CValueEmitter.EscapeStringLiteral(fieldName)},\n");
                sb.Append($"    .kind = {kindExpr},\n");
                sb.Append($"    .offset = (uint16_t)offsetof({parentType}, {fieldName}),\n");
                sb.Append($"    .size = (uint16_t)sizeof((({parentType} *)0)->{fieldName}),\n");
                sb.Append($"    .subfields = {subfieldsExpr},\n");
                sb.Append($"    .subfield_count = {subfieldCountExpr},\n");
                sb.Append($"    .elem_size = {elemSizeExpr},\n");
                sb.Append($"    .max_count = {maxCountExpr}\n");
                sb.Append(i + 1 < schema.Fields.Count ? "  },\n" : "  }\n");
            }
            sb.Append("};\n\n");
            return tableSym;
        }

        var driverTableRefs = new Dictionary<DriverRef, (string Symbol, string CountExpr)>();
        foreach (var drv in main.IncludedDrivers)
        {
            if (driverSchemas.TryGetValue(drv, out var schema) && schema is { Fields.Count: > 0 })
            {
                string sym = EmitSchemaTable(schema, $"g_os_fields_drv_{EmitterHelpers.SanitizeSymbolFragment(drv.Symbol)}");
                driverTableRefs[drv] = (sym, $"(uint16_t)(sizeof({sym}) / sizeof({sym}[0]))");
            }
            else
            {
                driverTableRefs[drv] = ("NULL", "0u");
            }
        }

        var familyTableRefs = new Dictionary<FamilyRef, (string Symbol, string CountExpr)>();
        foreach (var fam in main.IncludedFamilies)
        {
            if (familySchemas.TryGetValue(fam, out var schema) && schema is { Fields.Count: > 0 })
            {
                string sym = EmitSchemaTable(schema, $"g_os_fields_fam_{EmitterHelpers.SanitizeSymbolFragment(fam.Name)}");
                familyTableRefs[fam] = (sym, $"(uint16_t)(sizeof({sym}) / sizeof({sym}[0]))");
            }
            else
            {
                familyTableRefs[fam] = ("NULL", "0u");
            }
        }

        var providerTableRefs = new Dictionary<string, (string Symbol, string CountExpr)>(StringComparer.Ordinal);
        foreach (var prov in main.Providers)
        {
            if (providerSchemas.TryGetValue(prov.Symbol, out var schema) && schema is { Fields.Count: > 0 })
            {
                string sym = EmitSchemaTable(schema, $"g_os_fields_prov_{EmitterHelpers.SanitizeSymbolFragment(prov.Symbol)}");
                providerTableRefs[prov.Symbol] = (sym, $"(uint16_t)(sizeof({sym}) / sizeof({sym}[0]))");
            }
            else
            {
                providerTableRefs[prov.Symbol] = ("NULL", "0u");
            }
        }

        // 3. Static RAM pools & family storage pools.
        uint deviceCapacity = ComputeDeviceCapacity(profile);
        uint resourceCapacity = ComputeResourceCapacity(profile, deviceCapacity);
        uint memWinArenaBytes = checked((uint)main.MemoryWindows.Count * 128u);
        uint configArenaBytes = (deviceCapacity > 0u || main.MemoryWindows.Count > 0)
            ? Math.Max(4096u, checked(deviceCapacity * 1024u + memWinArenaBytes))
            : 0u;

        if (deviceCapacity > 0u)
        {
            sb.Append($"static os_device_desc g_os_device_descs[{deviceCapacity}u];\n");
            sb.Append($"static os_resource g_os_resource_pool[{resourceCapacity}u];\n");
        }
        if (configArenaBytes > 0u)
        {
            sb.Append($"_Alignas(8) static uint8_t g_os_config_arena[{configArenaBytes}u];\n\n");
        }

        var storagePools = new List<FamilyStoragePool>();
        var devicePoolByFamily = new Dictionary<FamilyRef, FamilyStoragePool>();

        if (main.IncludedFamilies.Contains(UartFamily.Ref))
        {
            var uartPools = UartFamily.Package.BuildStoragePools(
                profile.UartCapacity,
                main.Devices);
            foreach (var pool in uartPools)
            {
                if (pool.ElementType == UartFamily.Ref.DeviceType)
                {
                    devicePoolByFamily[UartFamily.Ref] = pool;
                    sb.Append($"static {pool.ElementType.Name} {pool.Symbol}[{pool.Count}u];\n");
                }
                else
                {
                    storagePools.Add(pool);
                    string alignAttr = pool.Align > 0u ? $"_Alignas({pool.Align}u) " : string.Empty;
                    sb.Append($"{alignAttr}static {pool.ElementType.Name} {pool.Symbol}[{pool.Count}u];\n");
                }
            }
            if (uartPools.Count > 0)
                sb.Append('\n');
        }

        var spiIncludedFam = main.IncludedFamilies.FirstOrDefault(SpiFamily.IsSpiFamily);
        if (spiIncludedFam is not null)
        {
            var spiPools = SpiFamily.Package.BuildStoragePools(profile.SpiCapacity, main.Devices);
            foreach (var pool in spiPools)
            {
                devicePoolByFamily[spiIncludedFam] = pool;
                sb.Append($"static {pool.ElementType.Name} {pool.Symbol}[{pool.Count}u];\n");
            }
            if (spiPools.Count > 0)
                sb.Append('\n');
        }

        var mtdIncludedFam = main.IncludedFamilies.FirstOrDefault(MtdFamily.IsMtdFamily);
        if (mtdIncludedFam is not null)
        {
            var mtdPools = MtdFamily.Package.BuildStoragePools(profile.MtdCapacity, main.Devices);
            foreach (var pool in mtdPools)
            {
                devicePoolByFamily[mtdIncludedFam] = pool;
                sb.Append($"static {pool.ElementType.Name} {pool.Symbol}[{pool.Count}u];\n");
            }
            if (mtdPools.Count > 0)
                sb.Append('\n');
        }

        if (storagePools.Count > 0)
        {
            sb.Append("static const os_storage_pool_desc g_os_storage_pools[] =\n");
            sb.Append("{\n");
            for (int i = 0; i < storagePools.Count; i++)
            {
                var pool = storagePools[i];
                ulong masterMask = ResolveMasterMask(main.MemoryWindows, pool.MemoryDomain);
                string domainExpr = string.IsNullOrWhiteSpace(pool.MemoryDomain)
                    ? "NULL"
                    : CValueEmitter.EscapeStringLiteral(pool.MemoryDomain);
                sb.Append("  {\n");
                sb.Append($"    .name = {CValueEmitter.EscapeStringLiteral(pool.Symbol)},\n");
                sb.Append($"    .memory_domain = {domainExpr},\n");
                sb.Append($"    .buffer = {pool.Symbol},\n");
                sb.Append($"    .bytes = {pool.Count}u,\n");
                sb.Append($"    .align = {pool.Align}u,\n");
                sb.Append($"    .master_mask = 0x{masterMask:x16}ULL\n");
                sb.Append(i + 1 < storagePools.Count ? "  },\n" : "  }\n");
            }
            sb.Append("};\n\n");
        }

        if (main.IncludedFamilies.Count > 0)
        {
            sb.Append("static const os_family_entry g_os_families[] =\n");
            sb.Append("{\n");
            for (int i = 0; i < main.IncludedFamilies.Count; i++)
            {
                var fam = main.IncludedFamilies[i];
                var (famTbl, famCount) = familyTableRefs[fam];
                string devPoolExpr = "NULL";
                string devStrideExpr = $"(uint32_t)sizeof({fam.DeviceType.Name})";
                string devCapExpr = "0u";
                if (devicePoolByFamily.TryGetValue(fam, out var devPool))
                {
                    devPoolExpr = $"(uint8_t *){devPool.Symbol}";
                    devCapExpr = $"{devPool.Count}u";
                }

                sb.Append("  {\n");
                sb.Append($"    .family = {MapFamilyKind(fam.Name)},\n");
                sb.Append($"    .family_config_size = (uint32_t)sizeof({fam.FamilyConfigType.Name}),\n");
                sb.Append($"    .family_config_align = (uint32_t)_Alignof({fam.FamilyConfigType.Name}),\n");
                sb.Append($"    .family_fields = {famTbl},\n");
                sb.Append($"    .family_field_count = {famCount},\n");
                sb.Append($"    .dev_pool = {devPoolExpr},\n");
                sb.Append($"    .dev_stride = {devStrideExpr},\n");
                sb.Append($"    .dev_capacity = {devCapExpr}\n");
                sb.Append(i + 1 < main.IncludedFamilies.Count ? "  },\n" : "  }\n");
            }
            sb.Append("};\n\n");
        }

        // 4. Memory windows.
        if (main.MemoryWindows.Count > 0)
        {
            sb.Append("static const os_memory_window g_os_memory_windows[] =\n");
            sb.Append("{\n");
            for (int i = 0; i < main.MemoryWindows.Count; i++)
            {
                var w = main.MemoryWindows[i];
                sb.Append("  {\n");
                sb.Append($"    .name = {CValueEmitter.EscapeStringLiteral(w.Name)},\n");
                sb.Append($"    .cpu_base = (uintptr_t){CValueEmitter.EmitInitializer(new CInt(w.CpuBase, CIntKind.UIntPtr))},\n");
                sb.Append($"    .dma_base = (uintptr_t){CValueEmitter.EmitInitializer(new CInt(w.DmaBase, CIntKind.UIntPtr))},\n");
                sb.Append($"    .size = (size_t){CValueEmitter.EmitInitializer(new CInt(w.Size, CIntKind.Size))},\n");
                sb.Append($"    .master_mask = {CValueEmitter.EmitInitializer(new CInt(w.MasterMask, CIntKind.Hex64))},\n");
                sb.Append($"    .access = (uint8_t)({FormatMemoryAccess(w.Access)}),\n");
                sb.Append($"    .cache_policy = (uint8_t){FormatCachePolicy(w.CachePolicy)},\n");
                sb.Append($"    .cache_line_bytes = {w.CacheLineBytes}u\n");
                sb.Append(i + 1 < main.MemoryWindows.Count ? "  },\n" : "  }\n");
            }
            sb.Append("};\n\n");
        }

        // 5. Driver table (included drivers only).
        if (main.IncludedDrivers.Count > 0)
        {
            sb.Append("static const os_driver_entry g_os_drivers[] =\n");
            sb.Append("{\n");
            for (int i = 0; i < main.IncludedDrivers.Count; i++)
            {
                var drv = main.IncludedDrivers[i];
                var (hwTbl, hwCount) = driverTableRefs[drv];
                sb.Append("  {\n");
                sb.Append($"    .compatible = {CValueEmitter.EscapeStringLiteral(drv.Compatible)},\n");
                sb.Append($"    .driver = &{drv.Symbol},\n");
                sb.Append($"    .hw_fields = {hwTbl},\n");
                sb.Append($"    .hw_field_count = {hwCount}\n");
                sb.Append(i + 1 < main.IncludedDrivers.Count ? "  },\n" : "  }\n");
            }
            sb.Append("};\n\n");
        }

        // 6. Provider table.
        if (main.Providers.Count > 0)
        {
            sb.Append("static const os_provider_entry g_os_providers[] =\n");
            sb.Append("{\n");
            for (int i = 0; i < main.Providers.Count; i++)
            {
                var prov = main.Providers[i];
                var (cfgTbl, cfgCount) = providerTableRefs[prov.Symbol];
                sb.Append("  {\n");
                sb.Append($"    .symbol = {CValueEmitter.EscapeStringLiteral(prov.Symbol)},\n");
                sb.Append($"    .provider = &{prov.Symbol}.base,\n");
                sb.Append($"    .cfg_fields = {cfgTbl},\n");
                sb.Append($"    .cfg_field_count = {cfgCount}\n");
                sb.Append(i + 1 < main.Providers.Count ? "  },\n" : "  }\n");
            }
            sb.Append("};\n\n");
        }

        // 7. Public alias objects + runtime binding table.
        var aliases = EmitterHelpers.CollectFirmwareAliases(main);
        if (aliases.Count > 0)
        {
            foreach (var alias in aliases)
            {
                string famLower = EmitterHelpers.SanitizeSymbolFragment(alias.Family.Name);
                string optExpr = alias.Optional ? "true" : "false";
                sb.Append($"const os_{famLower}_alias g_os_alias_{alias.SnakeName} = ");
                sb.Append($"{{ .name = {CValueEmitter.EscapeStringLiteral(alias.AliasName)}, .optional = {optExpr} }};\n");
            }
            sb.Append('\n');

            sb.Append("static os_alias_entry g_os_aliases[] =\n");
            sb.Append("{\n");
            for (int i = 0; i < aliases.Count; i++)
            {
                var alias = aliases[i];
                sb.Append("  {\n");
                sb.Append($"    .alias = {CValueEmitter.EscapeStringLiteral(alias.AliasName)},\n");
                sb.Append($"    .family = {MapFamilyKind(alias.Family.Name)},\n");
                sb.Append($"    .optional = {(alias.Optional ? "true" : "false")},\n");
                sb.Append("    .target = NULL\n");
                sb.Append(i + 1 < aliases.Count ? "  },\n" : "  }\n");
            }
            sb.Append("};\n\n");
        }

        // 8. Firmware-compiled typed C constant structs (e.g. PLL/clock tree & Stage-0 early console).
        if (firmwareObjects.Count > 0)
        {
            foreach (var obj in firmwareObjects)
            {
                string initText = CValueEmitter.EmitInitializer(obj.Value);
                sb.Append($"const {obj.Value.Type.Name} {obj.Symbol} =\n");
                sb.Append(initText);
                sb.Append(";\n\n");
            }
        }

        // 9. Embedded default DTB (pure standard 0xd00dfeed FDT).
        sb.Append($"_Alignas(8) static const uint8_t g_os_default_dtb[{mainDtb.Length}u] =\n");
        sb.Append("{\n");
        for (int i = 0; i < mainDtb.Length; i += 12)
        {
            sb.Append("  ");
            int end = Math.Min(mainDtb.Length, i + 12);
            for (int j = i; j < end; j++)
            {
                sb.Append($"0x{mainDtb[j]:x2}u");
                if (j + 1 < mainDtb.Length)
                    sb.Append(", ");
            }
            sb.Append('\n');
        }
        sb.Append("};\n\n");

        // 10. Root platform boot descriptor (references all static pools -> 0 unused warnings).
        sb.Append("const os_platform_boot_desc g_os_platform_boot_desc =\n");
        sb.Append("{\n");
        sb.Append(main.IncludedDrivers.Count > 0
            ? "  .drivers = g_os_drivers,\n  .driver_count = (uint32_t)(sizeof(g_os_drivers) / sizeof(g_os_drivers[0])),\n"
            : "  .drivers = NULL,\n  .driver_count = 0u,\n");
        sb.Append(main.Providers.Count > 0
            ? "  .providers = g_os_providers,\n  .provider_count = (uint32_t)(sizeof(g_os_providers) / sizeof(g_os_providers[0])),\n"
            : "  .providers = NULL,\n  .provider_count = 0u,\n");
        sb.Append(main.IncludedFamilies.Count > 0
            ? "  .families = g_os_families,\n  .family_count = (uint32_t)(sizeof(g_os_families) / sizeof(g_os_families[0])),\n"
            : "  .families = NULL,\n  .family_count = 0u,\n");
        sb.Append(storagePools.Count > 0
            ? "  .storage_pools = g_os_storage_pools,\n  .storage_pool_count = (uint32_t)(sizeof(g_os_storage_pools) / sizeof(g_os_storage_pools[0])),\n"
            : "  .storage_pools = NULL,\n  .storage_pool_count = 0u,\n");
        sb.Append(main.MemoryWindows.Count > 0
            ? "  .memory_windows = g_os_memory_windows,\n  .memory_window_count = (uint32_t)(sizeof(g_os_memory_windows) / sizeof(g_os_memory_windows[0])),\n"
            : "  .memory_windows = NULL,\n  .memory_window_count = 0u,\n");
        sb.Append(deviceCapacity > 0u
            ? $"  .devices = g_os_device_descs,\n  .device_capacity = {deviceCapacity}u,\n"
            : "  .devices = NULL,\n  .device_capacity = 0u,\n");
        sb.Append(resourceCapacity > 0u
            ? $"  .resource_pool = g_os_resource_pool,\n  .resource_capacity = {resourceCapacity}u,\n"
            : "  .resource_pool = NULL,\n  .resource_capacity = 0u,\n");
        sb.Append(configArenaBytes > 0u
            ? $"  .config_arena = g_os_config_arena,\n  .config_arena_bytes = {configArenaBytes}u,\n"
            : "  .config_arena = NULL,\n  .config_arena_bytes = 0u,\n");
        sb.Append(aliases.Count > 0
            ? "  .aliases = g_os_aliases,\n  .alias_count = (uint32_t)(sizeof(g_os_aliases) / sizeof(g_os_aliases[0])),\n"
            : "  .aliases = NULL,\n  .alias_count = 0u,\n");
        sb.Append($"  .system_clock_hz = {CValueEmitter.EmitInitializer(new CInt(main.Clock.SystemClockHz, CIntKind.U64))},\n");
        sb.Append("  .default_dtb = g_os_default_dtb,\n");
        sb.Append($"  .default_dtb_size = (uint32_t)sizeof(g_os_default_dtb),\n");
        sb.Append("  .expected_fingerprint = OS_FIRMWARE_FINGERPRINT_INIT\n");
        sb.Append("};\n");

        return sb.ToString();
    }

    private static uint ComputeDeviceCapacity(HardwareProfile profile)
    {
        uint total = 0u;
        if (profile.MainPlatform.IncludedFamilies.Contains(UartFamily.Ref))
            total = checked(total + profile.UartCapacity.GetValueOrDefault(UartFamily.DevicesBudgetKey, 0u));
        if (profile.MainPlatform.IncludedFamilies.Any(SpiFamily.IsSpiFamily))
            total = checked(total + profile.SpiCapacity.GetValueOrDefault(SpiFamily.DevicesBudgetKey, 0u));
        if (profile.MainPlatform.IncludedFamilies.Any(MtdFamily.IsMtdFamily))
            total = checked(total + profile.MtdCapacity.GetValueOrDefault(MtdFamily.DevicesBudgetKey, 0u));

        foreach (var dev in profile.MainPlatform.Devices)
        {
            if (dev.Family != UartFamily.Ref &&
                !SpiFamily.IsSpiFamily(dev.Family) &&
                !MtdFamily.IsMtdFamily(dev.Family))
            {
                total = checked(total + 1u);
            }
        }

        foreach (var sup in profile.MainBoard.Firmware.AlsoSupport)
        {
            if (sup.Driver.Family != UartFamily.Ref &&
                !SpiFamily.IsSpiFamily(sup.Driver.Family) &&
                !MtdFamily.IsMtdFamily(sup.Driver.Family))
            {
                total = checked(total + sup.MaxDevices);
            }
        }

        uint mainCount = checked((uint)profile.MainPlatform.Devices.Count);
        return Math.Max(total, mainCount);
    }

    private static uint ComputeResourceCapacity(HardwareProfile profile, uint deviceCapacity)
    {
        if (deviceCapacity == 0u)
            return 0u;

        uint maxResources = checked((uint)profile.MainPlatform.Devices.Sum(d => d.Resources.Count()));
        return Math.Max(maxResources, checked(deviceCapacity * 8u));
    }

    private static ulong ResolveMasterMask(IReadOnlyList<MemoryWindow> windows, string? domain)
    {
        if (string.IsNullOrWhiteSpace(domain))
            return 0UL;
        string trimmed = domain.Trim();
        for (int i = 0; i < windows.Count; i++)
        {
            if (string.Equals(windows[i].Name.Trim(), trimmed, StringComparison.OrdinalIgnoreCase))
                return windows[i].MasterMask;
        }
        return 0UL;
    }

    private static void CollectNumericCIdents(
        CValue value,
        Dictionary<string, (ulong Value, CIntKind Kind)> collected,
        IncludeCollector includes)
    {
        switch (value)
        {
            case CIdent id when id.NumericValue is ulong num:
                includes.Add(id.Header);
                if (collected.TryGetValue(id.Name, out var existing))
                {
                    if (existing.Value != num || existing.Kind != id.NumericKind)
                    {
                        throw new InvalidDataException(
                            $"OSCFG_CONFIG_MISSING: Conflicting numeric values for CIdent '{id.Name}' ({existing.Value}:{existing.Kind} vs {num}:{id.NumericKind}).");
                    }
                }
                else
                {
                    collected[id.Name] = (num, id.NumericKind);
                }
                break;

            case CStruct st:
                foreach (var field in st.Fields)
                    CollectNumericCIdents(field.Value, collected, includes);
                break;

            case CArray arr:
                foreach (var item in arr.Items)
                    CollectNumericCIdents(item, collected, includes);
                break;
        }
    }

    private static string BuildSchemaKey(StructSchema schema)
    {
        var sb = new StringBuilder();
        sb.Append(schema.CTypeName);
        sb.Append('{');
        foreach (var f in schema.Fields)
        {
            sb.Append(f.Name);
            sb.Append(':');
            sb.Append((int)f.Kind);
            sb.Append(':');
            sb.Append((int)f.IntKind);
            sb.Append(':');
            sb.Append(f.ElementCType ?? "");
            sb.Append(':');
            sb.Append(f.MaxCount);
            if (f.NestedStruct != null)
            {
                sb.Append('[');
                sb.Append(BuildSchemaKey(f.NestedStruct));
                sb.Append(']');
            }
            if (f.ArrayElementStruct != null)
            {
                sb.Append('<');
                sb.Append(BuildSchemaKey(f.ArrayElementStruct));
                sb.Append('>');
            }
            sb.Append(';');
        }
        sb.Append('}');
        return sb.ToString();
    }

    private static string AllocateUniqueSymbol(string baseName, HashSet<string> used)
    {
        if (used.Add(baseName))
            return baseName;
        for (uint n = 2; ; n++)
        {
            string candidate = string.Create(CultureInfo.InvariantCulture, $"{baseName}_{n}");
            if (used.Add(candidate))
                return candidate;
        }
    }

    private static bool IsSignedIntKind(CIntKind kind) =>
        kind is CIntKind.I8 or CIntKind.I16 or CIntKind.I32 or CIntKind.I64;

    private static string MapFieldIntKind(CIntKind kind) => kind switch
    {
        CIntKind.U8 => "OS_DTB_FIELD_U8",
        CIntKind.I8 => "OS_DTB_FIELD_I8",
        CIntKind.U16 => "OS_DTB_FIELD_U16",
        CIntKind.I16 => "OS_DTB_FIELD_I16",
        CIntKind.U32 or CIntKind.Hex32 => "OS_DTB_FIELD_U32",
        CIntKind.I32 => "OS_DTB_FIELD_I32",
        CIntKind.U64 or CIntKind.Hex64 => "OS_DTB_FIELD_U64",
        CIntKind.I64 => "OS_DTB_FIELD_I64",
        CIntKind.Size => "OS_DTB_FIELD_SIZE",
        CIntKind.UIntPtr => "OS_DTB_FIELD_UINTPTR",
        _ => throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Unsupported CIntKind '{kind}'.")
    };

    private static string MapFamilyKind(string familyName) => familyName.ToLowerInvariant() switch
    {
        "uart" => "OS_FAMILY_UART",
        "spi" => "OS_FAMILY_SPI",
        "i2c" => "OS_FAMILY_I2C",
        "mtd" => "OS_FAMILY_MTD",
        _ => throw new InvalidDataException($"OSCFG_TOPOLOGY: Unsupported family '{familyName}' in TypedFirmwareEmitter.")
    };

    private static string FormatMemoryAccess(MemoryAccess access)
    {
        if (access == MemoryAccess.None)
            return "OS_MEMORY_ACCESS_NONE";
        if (access == MemoryAccess.ReadWrite)
            return "OS_MEMORY_ACCESS_RW";

        var flags = new List<string>();
        if ((access & MemoryAccess.Read) != 0)
            flags.Add("OS_MEMORY_ACCESS_READ");
        if ((access & MemoryAccess.Write) != 0)
            flags.Add("OS_MEMORY_ACCESS_WRITE");
        if ((access & MemoryAccess.Execute) != 0)
            flags.Add("OS_MEMORY_ACCESS_EXECUTE");
        return string.Join(" | ", flags);
    }

    private static string FormatCachePolicy(CachePolicy policy) => policy switch
    {
        CachePolicy.None => "OS_CACHE_POLICY_NONE",
        CachePolicy.WriteThrough => "OS_CACHE_POLICY_WRITE_THROUGH",
        CachePolicy.WriteBack => "OS_CACHE_POLICY_WRITE_BACK",
        _ => throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Unsupported CachePolicy '{policy}'.")
    };
}
