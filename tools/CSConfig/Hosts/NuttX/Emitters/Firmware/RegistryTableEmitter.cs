using CSConfig.Codegen;
using CSConfig.Hardware;
using CSConfig.NuttX.Families;

namespace CSConfig.NuttX;

internal static class RegistryTableEmitter
{
    public static void EmitFamilies(CSourceWriter w, FirmwareEmitContext ctx, DecodeTableRefs tableRefs)
    {
        w.SectionBanner(5, "Peripheral Family Registry");
        if (ctx.OrderedFamilies.Count == 0)
            return;

        var devicePoolByFamily = ctx.StorageLayout.DevicePoolsByFamily;
        w.Line("static const os_family_entry g_os_families[] =");
        w.Line("{");
        for (int i = 0; i < ctx.OrderedFamilies.Count; i++)
        {
            var fam = ctx.OrderedFamilies[i];
            var (famTbl, famCount) = tableRefs.FamilyTableRefs[fam];
            string devPoolExpr = "NULL";
            string devStrideExpr = $"(uint32_t)sizeof({fam.DeviceType.Name})";
            string devCapExpr = "0u";
            if (devicePoolByFamily.TryGetValue(fam, out var devPool))
            {
                devPoolExpr = $"(uint8_t *){devPool.Symbol}";
                devCapExpr = $"{devPool.Count}u";
            }

            var flagList = new List<string>(2);
            if (NuttXFamilyRegistry.IsSessionParked(fam.Name))
                flagList.Add("OS_FAMILY_FLAG_SESSION_PARKED");
            if (NuttXFamilyRegistry.SupportsConsole(fam.Name))
                flagList.Add("OS_FAMILY_FLAG_CONSOLE_CAPABLE");
            string flagsExpr = flagList.Count > 0 ? string.Join(" | ", flagList) : "0u";

            w.Line("  {");
            w.Line($"    .name = {CValueEmitter.EscapeStringLiteral(fam.Name)},");
            w.Line($"    .family = {NuttXFamilyRegistry.MapCFamilyEnumMacro(fam.Name)},");
            w.Line($"    .family_config_size = (uint32_t)sizeof({fam.FamilyConfigType.Name}),");
            w.Line($"    .family_config_align = (uint32_t)_Alignof({fam.FamilyConfigType.Name}),");
            w.Line($"    .family_fields = {famTbl},");
            w.Line($"    .family_field_count = {famCount},");
            w.Line($"    .flags = {flagsExpr},");
            w.Line($"    .dev_align = (uint32_t)_Alignof({fam.DeviceType.Name}),");
            w.Line($"    .dev_pool = {devPoolExpr},");
            w.Line($"    .dev_stride = {devStrideExpr},");
            w.Line($"    .dev_capacity = {devCapExpr},");
            w.Line($"    .reset = {NuttXFamilyRegistry.MapResetFunction(fam.Name)},");
            w.Line($"    .post_boot = {NuttXFamilyRegistry.MapPostBootFunction(fam.Name)},");
            w.Line($"    .console_ops = {NuttXFamilyRegistry.MapConsoleOps(fam.Name)},");
            w.Line($"    .posix_bridge_path = {NuttXFamilyRegistry.MapPosixBridgePathFunction(fam.Name)}");
            w.Line(i + 1 < ctx.OrderedFamilies.Count ? "  }," : "  }");
        }
        w.Line("};");
        w.Line();
    }

    public static void EmitMemoryWindowsAndOnChipHeaps(CSourceWriter w, FirmwareEmitContext ctx)
    {
        w.SectionBanner(6, "Memory Windows & Post-Link On-Chip Heap Table");

        if (ctx.OrderedMemoryWindows.Count > 0)
        {
            w.Line("static const os_memory_window g_os_memory_windows[] =");
            w.Line("{");
            for (int i = 0; i < ctx.OrderedMemoryWindows.Count; i++)
            {
                var win = ctx.OrderedMemoryWindows[i];
                w.Line("  {");
                w.Line($"    .name = {CValueEmitter.EscapeStringLiteral(win.Name)},");
                w.Line($"    .cpu_base = (uintptr_t){CValueEmitter.EmitInitializer(new CInt(win.CpuBase, CIntKind.UIntPtr))},");
                w.Line($"    .dma_base = (uintptr_t){CValueEmitter.EmitInitializer(new CInt(win.DmaBase, CIntKind.UIntPtr))},");
                w.Line($"    .size = (size_t){CValueEmitter.EmitInitializer(new CInt(win.Size, CIntKind.Size))},");
                w.Line($"    .master_mask = {CValueEmitter.EmitInitializer(new CInt(win.MasterMask, CIntKind.Hex64))},");
                w.Line($"    .access = (uint8_t)({FormatMemoryAccess(win.Access)}),");
                w.Line($"    .cache_policy = (uint8_t){FormatCachePolicy(win.CachePolicy)},");
                w.Line($"    .cache_line_bytes = {win.CacheLineBytes}u");
                w.Line(i + 1 < ctx.OrderedMemoryWindows.Count ? "  }," : "  }");
            }
            w.Line("};");
            w.Line();
        }

        int onchipRwCount = ctx.Main.Chip.MemoryWindows.Count(
            win => (win.Access & MemoryAccess.ReadWrite) == MemoryAccess.ReadWrite && win.MasterMask != 0UL);
        int onchipHeapCapacity = Math.Max(8, onchipRwCount * 2);

        w.Line("typedef struct os_generated_onchip_heap_table");
        w.Line("{");
        w.Line("  os_onchip_heap_table_header hdr;");
        w.Line($"  os_onchip_heap_entry        entries[{onchipHeapCapacity}u];");
        w.Line("} os_generated_onchip_heap_table;");
        w.Line();
        w.Line("_Static_assert(sizeof(os_generated_onchip_heap_table) ==");
        w.Line("               sizeof(os_onchip_heap_table_header) +");
        w.Line($"               ({onchipHeapCapacity}u * sizeof(os_onchip_heap_entry)),");
        w.Line("               \"generated onchip heap table layout mismatch\");");
        w.Line();
        w.Line("extern const os_generated_onchip_heap_table g_os_onchip_heaps;");
        w.Line("const os_generated_onchip_heap_table g_os_onchip_heaps OS_ONCHIP_HEAPS_ATTR =");
        w.Line("{");
        w.Line("  .hdr =");
        w.Line("  {");
        w.Line("    .magic = OS_ONCHIP_HEAP_TABLE_MAGIC,");
        w.Line("    .version = OS_ONCHIP_HEAP_TABLE_VERSION,");
        w.Line("    .crc32 = 0u,");
        w.Line($"    .capacity = {onchipHeapCapacity}u,");
        w.Line("    .count = 0u,");
        w.Line("    .reserved = 0u");
        w.Line("  },");
        w.Line("  .entries = { [0] = { .cpu_base = 0u } }");
        w.Line("};");
        w.Line();
    }

    public static void EmitDriversAndProviders(CSourceWriter w, FirmwareEmitContext ctx, DecodeTableRefs tableRefs)
    {
        w.SectionBanner(7, "Driver Private Pools, Driver & Provider Registries");

        if (ctx.SortedDrivers.Count > 0)
        {
            var emittedPrivPools = StaticPoolEmitter.EmitDriverPrivatePools(w, ctx);
            w.Line("static const os_driver_entry g_os_drivers[] =");
            w.Line("{");
            for (int i = 0; i < ctx.SortedDrivers.Count; i++)
            {
                var drv = ctx.SortedDrivers[i];
                var (hwTbl, hwCount) = tableRefs.DriverTableRefs[drv];
                string famMacro = NuttXFamilyRegistry.MapCFamilyEnumMacro(drv.Family.Name);
                w.Line("  {");
                w.Line($"    .compatible = {CValueEmitter.EscapeStringLiteral(drv.Compatible)},");
                w.Line($"    .driver = &{drv.Symbol},");
                w.Line($"    .hw_fields = {hwTbl},");
                w.Line($"    .hw_field_count = {hwCount},");
                if (emittedPrivPools.TryGetValue(drv, out var privPool))
                {
                    w.Line($"    .priv_pool = (uint8_t *){privPool.PoolSymbol},");
                    w.Line($"    .priv_pool_cap = {privPool.Cap}u,");
                    w.Line($"    .priv_stride = (uint32_t)sizeof({privPool.PrivType.Name}),");
                }
                else
                {
                    w.Line("    .priv_pool = NULL,");
                    w.Line("    .priv_pool_cap = 0u,");
                    w.Line("    .priv_stride = 0u,");
                }
                w.Line($"    .family = {famMacro}");
                w.Line(i + 1 < ctx.SortedDrivers.Count ? "  }," : "  }");
            }
            w.Line("};");
            w.Line();
        }

        if (ctx.SortedProviders.Count > 0)
        {
            w.Line("static const os_provider_entry g_os_providers[] =");
            w.Line("{");
            for (int i = 0; i < ctx.SortedProviders.Count; i++)
            {
                var prov = ctx.SortedProviders[i];
                var (cfgTbl, cfgCount) = tableRefs.ProviderTableRefs[prov.Symbol];
                w.Line("  {");
                w.Line($"    .symbol = {CValueEmitter.EscapeStringLiteral(prov.Symbol)},");
                w.Line($"    .provider = &{prov.Symbol}.base,");
                w.Line($"    .cfg_fields = {cfgTbl},");
                w.Line($"    .cfg_field_count = {cfgCount}");
                w.Line(i + 1 < ctx.SortedProviders.Count ? "  }," : "  }");
            }
            w.Line("};");
            w.Line();
        }
    }

    public static void EmitAliases(CSourceWriter w, FirmwareEmitContext ctx)
    {
        w.SectionBanner(8, "Public Alias Objects & Binding Table");
        if (ctx.Aliases.Count == 0)
            return;

        foreach (var alias in ctx.Aliases)
        {
            string optExpr = alias.Optional ? "true" : "false";
            string nameLit = CValueEmitter.EscapeStringLiteral(alias.AliasName);
            if (NoneFamily.IsNoneFamily(alias.Family))
            {
                string compatLit = CValueEmitter.EscapeStringLiteral(alias.Compatible!);
                string singleLine = $"const os_device_alias g_os_alias_{alias.SnakeName} = {{ .name = {nameLit}, .compatible = {compatLit}, .optional = {optExpr} }};";
                if (singleLine.Length <= CSourceWriter.DefaultMaxLineLength)
                {
                    w.Line(singleLine);
                }
                else
                {
                    w.Line($"const os_device_alias g_os_alias_{alias.SnakeName} =");
                    w.Line($"  {{ .name = {nameLit}, .compatible = {compatLit}, .optional = {optExpr} }};");
                }
            }
            else
            {
                string famLower = AliasCollector.SanitizeSymbolFragment(alias.Family.Name);
                string singleLine = $"const os_{famLower}_alias g_os_alias_{alias.SnakeName} = {{ .name = {nameLit}, .optional = {optExpr} }};";
                if (singleLine.Length <= CSourceWriter.DefaultMaxLineLength)
                {
                    w.Line(singleLine);
                }
                else
                {
                    w.Line($"const os_{famLower}_alias g_os_alias_{alias.SnakeName} =");
                    w.Line($"  {{ .name = {nameLit}, .optional = {optExpr} }};");
                }
            }
        }
        w.Line();

        w.Line("static os_alias_entry g_os_aliases[] =");
        w.Line("{");
        for (int i = 0; i < ctx.Aliases.Count; i++)
        {
            var alias = ctx.Aliases[i];
            string comma = i + 1 < ctx.Aliases.Count ? "," : string.Empty;
            string nameLit = CValueEmitter.EscapeStringLiteral(alias.AliasName);
            string famMacro = NuttXFamilyRegistry.MapCFamilyEnumMacro(alias.Family.Name);
            string optExpr = alias.Optional ? "true" : "false";
            string compatExpr = NoneFamily.IsNoneFamily(alias.Family) && !string.IsNullOrEmpty(alias.Compatible)
                ? CValueEmitter.EscapeStringLiteral(alias.Compatible)
                : "NULL";
            string singleLine = $"  {{ .alias = {nameLit}, .family = {famMacro}, .optional = {optExpr}, .target = NULL, .compatible = {compatExpr} }}{comma}";
            if (singleLine.Length <= CSourceWriter.DefaultMaxLineLength)
            {
                w.Line(singleLine);
            }
            else
            {
                w.Line("  {");
                w.Line($"    .alias = {nameLit},");
                w.Line($"    .family = {famMacro},");
                w.Line($"    .optional = {optExpr},");
                w.Line("    .target = NULL,");
                w.Line($"    .compatible = {compatExpr}");
                w.Line(i + 1 < ctx.Aliases.Count ? "  }," : "  }");
            }
        }
        w.Line("};");
        w.Line();
    }

    public static void EmitFirmwareObjects(CSourceWriter w, FirmwareEmitContext ctx)
    {
        w.SectionBanner(9, "Compiled SoC Firmware Objects");
        foreach (var obj in ctx.FirmwareObjects)
        {
            w.Line($"const {obj.Value.Type.Name} {obj.Symbol} =");
            w.Raw(CValueEmitter.EmitInitializer(obj.Value));
            w.Line(";");
            w.Line();
        }
    }

    public static void EmitBootDescriptor(CSourceWriter w, FirmwareEmitContext ctx, uint mainDtbSize)
    {
        w.SectionBanner(10, "Root Platform Boot Descriptor");
        w.Line($"extern const uint8_t g_os_default_dtb[{mainDtbSize}u];");
        w.Line();
        w.Line("const os_platform_boot_desc g_os_platform_boot_desc =");
        w.Line("{");
        EmitTablePtrAndCount(w, "drivers", "driver_count", "g_os_drivers", ctx.SortedDrivers.Count > 0);
        EmitTablePtrAndCount(w, "providers", "provider_count", "g_os_providers", ctx.SortedProviders.Count > 0);
        EmitTablePtrAndCount(w, "families", "family_count", "g_os_families", ctx.OrderedFamilies.Count > 0);
        EmitTablePtrAndCount(w, "storage_pools", "storage_pool_count", "g_os_storage_pools", ctx.StorageLayout.GlobalStoragePools.Count > 0);
        EmitTablePtrAndCount(w, "memory_windows", "memory_window_count", "g_os_memory_windows", ctx.OrderedMemoryWindows.Count > 0);
        w.Line("  .onchip_heaps = &g_os_onchip_heaps.hdr,");
        EmitCapacityPool(w, "devices", "device_capacity", "g_os_device_descs", ctx.DeviceCapacity);
        EmitCapacityPool(w, "resource_pool", "resource_capacity", "g_os_resource_pool", ctx.ResourceCapacity);
        EmitCapacityPool(w, "config_arena", "config_arena_bytes", "g_os_config_arena", ctx.ConfigArenaBytes);
        EmitTablePtrAndCount(w, "aliases", "alias_count", "g_os_aliases", ctx.Aliases.Count > 0);
        w.Line($"  .system_clock_hz = {CValueEmitter.EmitInitializer(new CInt(ctx.Main.Clock.SystemClockHz, CIntKind.U64))},");
        w.Line("  .default_dtb = g_os_default_dtb,");
        w.Line("  .default_dtb_size = (uint32_t)sizeof(g_os_default_dtb),");
        w.Line("  .expected_fingerprint = OS_FIRMWARE_FINGERPRINT_INIT");
        w.Line("};");
        w.Line();
        w.Line("#undef OS_ARRAY_LEN");
    }

    private static void EmitTablePtrAndCount(CSourceWriter w, string ptrField, string countField, string sym, bool present)
    {
        if (present)
        {
            w.Line($"  .{ptrField} = {sym},");
            w.Line($"  .{countField} = (uint32_t)OS_ARRAY_LEN({sym}),");
        }
        else
        {
            w.Line($"  .{ptrField} = NULL,");
            w.Line($"  .{countField} = 0u,");
        }
    }

    private static void EmitCapacityPool(CSourceWriter w, string ptrField, string capField, string sym, uint cap)
    {
        if (cap > 0u)
        {
            w.Line($"  .{ptrField} = {sym},");
            w.Line($"  .{capField} = {cap}u,");
        }
        else
        {
            w.Line($"  .{ptrField} = NULL,");
            w.Line($"  .{capField} = 0u,");
        }
    }

    private static string FormatMemoryAccess(MemoryAccess access)
    {
        if (access == MemoryAccess.None)
            return "OS_MEMORY_ACCESS_NONE";
        if (access == MemoryAccess.ReadWrite)
            return "OS_MEMORY_ACCESS_RW";

        var flags = new List<string>(3);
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
