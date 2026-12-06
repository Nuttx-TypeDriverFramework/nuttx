using CSConfig.Codegen;
using CSConfig.Hardware;

namespace CSConfig.NuttX;

internal static class ConstantAssertEmitter
{
    public static Dictionary<string, (ulong Value, CIntKind Kind)> CollectMainNumericIdents(
        IPlatform main,
        IReadOnlyList<CObjectDecl> firmwareObjects,
        IncludeCollector? includes)
    {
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
        return numericIdents;
    }

    public static void CollectNumericCIdents(
        CValue value,
        Dictionary<string, (ulong Value, CIntKind Kind)> collected,
        IncludeCollector? includes)
    {
        switch (value)
        {
            case CIdent id when id.NumericValue is ulong num:
                includes?.Add(id.Header);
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

    public static void EmitAbiAssertions(CSourceWriter w)
    {
        w.SectionBanner(1, "Framework ABI Assertions");
        w.Line($"_Static_assert(OS_DTB_FORMAT_VERSION == {PlatformDtbWriter.FormatVersion}u, \"DTB format version mismatch\");");
        w.Line($"_Static_assert((uint32_t)OS_RESOURCE_CLOCK == {(uint)ResourceKind.Clock}u, \"OS_RESOURCE_CLOCK mismatch\");");
        w.Line($"_Static_assert((uint32_t)OS_RESOURCE_PIN == {(uint)ResourceKind.Pin}u, \"OS_RESOURCE_PIN mismatch\");");
        w.Line($"_Static_assert((uint32_t)OS_RESOURCE_IRQ == {(uint)ResourceKind.Irq}u, \"OS_RESOURCE_IRQ mismatch\");");
        w.Line($"_Static_assert((uint32_t)OS_RESOURCE_DMA == {(uint)ResourceKind.Dma}u, \"OS_RESOURCE_DMA mismatch\");");
        w.Line();
    }

    public static void EmitConstantAssertions(
        CSourceWriter w,
        IReadOnlyDictionary<string, (ulong Value, CIntKind Kind)> numericIdents,
        bool emitBanner = true)
    {
        if (emitBanner)
            w.SectionBanner(2, "Constant Value Assertions");

        if (numericIdents.Count == 0)
            return;

        foreach (var (name, (val, kind)) in numericIdents.OrderBy(kv => kv.Key, StringComparer.Ordinal))
        {
            string castType = IsSignedIntKind(kind) ? "int64_t" : "uint64_t";
            string literal = CValueEmitter.EmitInitializer(new CInt(val, kind));
            string lhs = $"({castType})({name}) == ({castType})({literal})";
            string msg = $"\"Constant mismatch: {name}\"";
            string singleLine = $"_Static_assert({lhs}, {msg});";
            if (singleLine.Length <= CSourceWriter.DefaultMaxLineLength)
            {
                w.Line(singleLine);
            }
            else
            {
                w.Line($"_Static_assert({lhs},");
                w.Line($"               {msg});");
            }
        }

        if (emitBanner)
            w.Line();
    }

    private static bool IsSignedIntKind(CIntKind kind) =>
        kind is CIntKind.I8 or CIntKind.I16 or CIntKind.I32 or CIntKind.I64;
}
