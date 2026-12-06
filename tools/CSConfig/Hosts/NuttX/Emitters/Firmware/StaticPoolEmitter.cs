using CSConfig.Codegen;
using CSConfig.Hardware;

namespace CSConfig.NuttX;

internal static class StaticPoolEmitter
{
    public static void Emit(CSourceWriter w, FirmwareEmitContext ctx)
    {
        w.SectionBanner(4, "Static RAM & Family Storage Pools");

        bool emittedStaticCorePool = false;
        if (ctx.DeviceCapacity > 0u)
        {
            w.Line($"static os_device_desc g_os_device_descs[{ctx.DeviceCapacity}u];");
            emittedStaticCorePool = true;
        }
        if (ctx.ResourceCapacity > 0u)
        {
            w.Line($"static os_resource g_os_resource_pool[{ctx.ResourceCapacity}u];");
            emittedStaticCorePool = true;
        }
        if (ctx.ConfigArenaBytes > 0u)
        {
            w.Line($"_Alignas(8u) static uint8_t g_os_config_arena[{ctx.ConfigArenaBytes}u];");
            emittedStaticCorePool = true;
        }
        if (emittedStaticCorePool)
            w.Line();

        foreach (var (_, pools) in ctx.StorageLayout.FamilyPools)
        {
            foreach (var pool in pools)
            {
                if (pool.Count == 0u)
                {
                    throw new InvalidDataException(
                        $"OSCFG_CONFIG_MISSING: Family storage pool '{pool.Symbol}' must not have zero count.");
                }
                string alignAttr = pool.Align > 0u ? $"_Alignas({pool.Align}u) " : string.Empty;
                w.Line($"{alignAttr}static {pool.ElementType.Name} {pool.Symbol}[{pool.Count}u];");
            }
            if (pools.Count > 0)
                w.Line();
        }

        var storagePools = ctx.StorageLayout.GlobalStoragePools;
        if (storagePools.Count > 0)
        {
            w.Line("static const os_storage_pool_desc g_os_storage_pools[] =");
            w.Line("{");
            for (int i = 0; i < storagePools.Count; i++)
            {
                var pool = storagePools[i];
                ulong masterMask = StorageLayoutBuilder.ResolvePoolMasterMask(
                    ctx.Main.Chip, ctx.Main.MemoryWindows, pool.MemoryDomain);
                string domainExpr = string.IsNullOrWhiteSpace(pool.MemoryDomain)
                    ? "NULL"
                    : CValueEmitter.EscapeStringLiteral(pool.MemoryDomain);
                string familyExpr = string.IsNullOrWhiteSpace(pool.CFamilyEnumMacro)
                    ? "OS_FAMILY_NONE"
                    : pool.CFamilyEnumMacro;

                w.Line("  {");
                w.Line($"    .name = {CValueEmitter.EscapeStringLiteral(pool.Symbol)},");
                w.Line($"    .memory_domain = {domainExpr},");
                w.Line($"    .buffer = {pool.Symbol},");
                w.Line($"    .bytes = {pool.Count}u,");
                w.Line($"    .align = {pool.Align}u,");
                w.Line($"    .master_mask = 0x{masterMask:x16}ULL,");
                w.Line($"    .family = {familyExpr}");
                w.Line(i + 1 < storagePools.Count ? "  }," : "  }");
            }
            w.Line("};");
            w.Line();
        }
    }

    public static Dictionary<DriverRef, (string PoolSymbol, uint Cap, CType PrivType)> EmitDriverPrivatePools(
        CSourceWriter w,
        FirmwareEmitContext ctx)
    {
        var emittedPrivPools = new Dictionary<DriverRef, (string PoolSymbol, uint Cap, CType PrivType)>();
        foreach (var drv in ctx.SortedDrivers)
        {
            if (drv.PrivStateType is { } privType)
            {
                uint cap = ctx.Profile.DriverCapacities.TryGetValue(drv.Symbol, out uint drvCap)
                    ? drvCap
                    : 0u;
                if (cap > 0u)
                {
                    string poolSym = $"g_os_drv_priv_{AliasCollector.SanitizeSymbolFragment(drv.Symbol)}";
                    w.Line($"static {privType.Name} {poolSym}[{cap}u];");
                    emittedPrivPools[drv] = (poolSym, cap, privType);
                }
            }
        }
        if (emittedPrivPools.Count > 0)
            w.Line();
        return emittedPrivPools;
    }
}
