using System.Text;
using CSConfig.Hardware;
using CSConfig.NuttX.Families;

namespace CSConfig.NuttX;

internal static class ArenaBudgetEstimator
{
    public static uint ComputeFirmwareDeviceCapacity(
        IPlatform mainPlatform,
        Func<FamilyRef, IReadOnlyDictionary<string, uint>> getCapacity)
    {
        ArgumentNullException.ThrowIfNull(mainPlatform);
        ArgumentNullException.ThrowIfNull(getCapacity);

        ulong total = 0UL;
        foreach (var pkg in NuttXFamilyRegistry.All)
        {
            if (mainPlatform.IncludedFamilies.Any(
                f => NuttXFamilyRegistry.TryGetPackage(f, out var p) && ReferenceEquals(p, pkg)))
            {
                total += getCapacity(pkg.Family).GetValueOrDefault("devices", 0u);
            }
        }

        var unpackagedCounts = new Dictionary<string, ulong>(StringComparer.Ordinal);
        foreach (var dev in mainPlatform.Devices)
        {
            if (!NuttXFamilyRegistry.TryGetPackage(dev.Family, out _))
                unpackagedCounts[dev.Driver.Symbol] = unpackagedCounts.GetValueOrDefault(dev.Driver.Symbol) + 1UL;
        }
        foreach (var sup in mainPlatform.Firmware.AlsoSupport)
        {
            if (!NuttXFamilyRegistry.TryGetPackage(sup.Driver.Family, out _))
                unpackagedCounts[sup.Driver.Symbol] = unpackagedCounts.GetValueOrDefault(sup.Driver.Symbol) + sup.MaxDevices;
        }
        foreach (var dc in mainPlatform.Firmware.DriverCapacity)
        {
            if (dc?.Driver is not null && dc.MaxDevices > 0 && !NuttXFamilyRegistry.TryGetPackage(dc.Driver.Family, out _))
            {
                ulong cur = unpackagedCounts.GetValueOrDefault(dc.Driver.Symbol);
                if ((ulong)dc.MaxDevices > cur)
                    unpackagedCounts[dc.Driver.Symbol] = (ulong)dc.MaxDevices;
            }
        }

        foreach (var count in unpackagedCounts.Values)
            total += count;

        ulong effective = Math.Max(total, (ulong)mainPlatform.Devices.Count);
        return (uint)Math.Min(effective, uint.MaxValue);
    }

    public static uint ComputeFirmwareResourceCapacity(IPlatform mainPlatform, uint deviceCapacity)
    {
        ArgumentNullException.ThrowIfNull(mainPlatform);
        if (deviceCapacity == 0u)
            return 0u;

        ulong mainResources = 0UL;
        ulong maxMainResPerDev = 0UL;
        bool firmwareSupportsDma = false;
        foreach (var dev in mainPlatform.Devices)
        {
            ulong count = 0UL;
            if (dev.Resources is not null)
            {
                foreach (var res in dev.Resources)
                {
                    count++;
                    if (res?.Provider?.Kind == ResourceKind.Dma)
                        firmwareSupportsDma = true;
                }
            }
            if (!firmwareSupportsDma &&
                (dev is IDmaTransportNode { UsesDmaTransport: true } ||
                 (dev is IExtraConfigNode extra && extra.ExtraConfigSymbols?.Contains("OS_DMA", StringComparer.Ordinal) == true)))
            {
                firmwareSupportsDma = true;
            }
            mainResources += count;
            if (count > maxMainResPerDev)
                maxMainResPerDev = count;
        }

        if (!firmwareSupportsDma)
        {
            firmwareSupportsDma = mainPlatform.Firmware.AlsoSupport.Any(sup =>
                sup.ExtraConfigSymbols?.Contains("OS_DMA", StringComparer.Ordinal) == true ||
                sup.RequestedTransports?.Contains(TransportMode.Dma) == true);
        }

        ulong extraSlots = deviceCapacity > (uint)mainPlatform.Devices.Count
            ? (ulong)(deviceCapacity - (uint)mainPlatform.Devices.Count)
            : 0UL;
        ulong perExtraSlot = Math.Max(firmwareSupportsDma ? 5UL : 4UL, Math.Min(maxMainResPerDev, 6UL));
        ulong target = mainResources + extraSlots * perExtraSlot + 8UL;
        return (uint)Math.Min(target, uint.MaxValue);
    }

    public static uint ComputeFirmwareConfigArenaBytes(
        IPlatform mainPlatform,
        uint deviceCapacity,
        uint resourceCapacity,
        Func<FamilyRef, IReadOnlyDictionary<string, uint>>? getCapacity = null,
        IReadOnlyDictionary<DriverRef, StructSchema?>? precomputedDriverSchemas = null,
        IReadOnlyDictionary<FamilyRef, StructSchema?>? precomputedFamilySchemas = null,
        IReadOnlyDictionary<string, StructSchema?>? precomputedProviderSchemas = null)
    {
        ArgumentNullException.ThrowIfNull(mainPlatform);
        if (deviceCapacity == 0u && mainPlatform.MemoryWindows.Count == 0)
            return 0u;

        ulong ptrSize = ResolvePointerSize(mainPlatform.Chip);
        ulong boardNameBudget = Math.Max(64UL, (ulong)Encoding.UTF8.GetByteCount(mainPlatform.BoardName ?? string.Empty) + 1UL);
        ulong mainEst = EstimatePlatformConfigArenaBytes(mainPlatform, fixedBoardNameBudgetBytes: boardNameBudget);
        ulong mainResources = 0UL;
        foreach (var dev in mainPlatform.Devices)
            mainResources += (ulong)(dev.Resources?.Count() ?? 0);

        IReadOnlyDictionary<DriverRef, StructSchema?>? driverSchemas = precomputedDriverSchemas;
        IReadOnlyDictionary<FamilyRef, StructSchema?>? familySchemas = precomputedFamilySchemas;
        IReadOnlyDictionary<string, StructSchema?>? providerSchemas = precomputedProviderSchemas;
        if (driverSchemas is null || familySchemas is null || providerSchemas is null)
        {
            try
            {
                driverSchemas ??= SchemaExtractor.BuildFirmwareDriverSchemas(mainPlatform);
                familySchemas ??= SchemaExtractor.BuildFirmwareFamilySchemas(mainPlatform);
                providerSchemas ??= SchemaExtractor.BuildFirmwareProviderSchemas(mainPlatform);
            }
            catch (InvalidDataException)
            {
                // Schema diagnostics are already reported by HardwareProfile.From.
            }
        }

        ulong extraBudget = driverSchemas is not null && familySchemas is not null && providerSchemas is not null
            ? EstimateExtraSchemaBudget(
                mainPlatform, deviceCapacity, resourceCapacity, mainResources, ptrSize,
                getCapacity, driverSchemas, familySchemas, providerSchemas)
            : 0UL;

        ulong target = ((mainEst + extraBudget + 512UL) + 7UL) & ~7UL;
        return (uint)Math.Min(target, uint.MaxValue);
    }

    private static ulong EstimateExtraSchemaBudget(
        IPlatform mainPlatform, uint deviceCapacity, uint resourceCapacity, ulong mainResources, ulong ptrSize,
        Func<FamilyRef, IReadOnlyDictionary<string, uint>>? getCapacity,
        IReadOnlyDictionary<DriverRef, StructSchema?> driverSchemas,
        IReadOnlyDictionary<FamilyRef, StructSchema?> familySchemas,
        IReadOnlyDictionary<string, StructSchema?> providerSchemas)
    {
        ulong extraBudget = 0UL;
        var accountedSlotsByFamily = new Dictionary<FamilyRef, ulong>();
        var accountedSlotsByDriver = new Dictionary<string, ulong>(StringComparer.Ordinal);
        var providerArrayDeltas = new Dictionary<string, List<ulong>>(StringComparer.Ordinal);

        foreach (var dev in mainPlatform.Devices)
        {
            if (driverSchemas.TryGetValue(dev.Driver, out var drvSchema))
            {
                ulong schemaEst = EstimateTopStructSchemaArenaBytes(drvSchema, ptrSize);
                ulong actualEst = EstimateSingleStructArenaBytes(dev.HwConfig, ptrSize);
                if (schemaEst > actualEst) extraBudget += schemaEst - actualEst;
            }
            if (familySchemas.TryGetValue(dev.Family, out var famSchema))
            {
                ulong schemaEst = EstimateTopStructSchemaArenaBytes(famSchema, ptrSize);
                ulong actualEst = EstimateSingleStructArenaBytes(dev.FamilyConfig, ptrSize);
                if (schemaEst > actualEst) extraBudget += schemaEst - actualEst;
            }
            if (dev.Resources is not null)
            {
                foreach (var res in dev.Resources)
                {
                    if (res?.Provider is null || !providerSchemas.TryGetValue(res.Provider.Symbol, out var provSchema))
                        continue;
                    ulong fullSchemaEst = EstimateTopStructSchemaArenaBytes(provSchema, ptrSize, includeArrays: true);
                    ulong nonArraySchemaEst = EstimateTopStructSchemaArenaBytes(provSchema, ptrSize, includeArrays: false);
                    ulong actualEst = EstimateSingleStructArenaBytes(res.Config, ptrSize);
                    if (nonArraySchemaEst > actualEst) extraBudget += nonArraySchemaEst - actualEst;
                    ulong arrayBaseline = Math.Max(actualEst, nonArraySchemaEst);
                    if (fullSchemaEst > arrayBaseline)
                    {
                        if (!providerArrayDeltas.TryGetValue(res.Provider.Symbol, out var deltas))
                            providerArrayDeltas[res.Provider.Symbol] = deltas = [];
                        deltas.Add(fullSchemaEst - arrayBaseline);
                    }
                }
            }

            accountedSlotsByFamily[dev.Family] = accountedSlotsByFamily.GetValueOrDefault(dev.Family, 0UL) + 1UL;
            accountedSlotsByDriver[dev.Driver.Symbol] = accountedSlotsByDriver.GetValueOrDefault(dev.Driver.Symbol, 0UL) + 1UL;
        }

        const int MaxProviderArrayExpansionResources = 2;
        foreach (var deltas in providerArrayDeltas.Values)
        {
            if (deltas.Count > MaxProviderArrayExpansionResources)
                deltas.Sort(static (a, b) => b.CompareTo(a));
            int take = Math.Min(deltas.Count, MaxProviderArrayExpansionResources);
            for (int i = 0; i < take; i++)
                extraBudget += deltas[i];
        }

        foreach (var sup in mainPlatform.Firmware.AlsoSupport)
        {
            ulong perSlot = 64UL;
            if (driverSchemas.TryGetValue(sup.Driver, out var drvSchema))
                perSlot += EstimateTopStructSchemaArenaBytes(drvSchema, ptrSize);
            if (familySchemas.TryGetValue(sup.Driver.Family, out var famSchema))
                perSlot += EstimateTopStructSchemaArenaBytes(famSchema, ptrSize);
            extraBudget += (ulong)sup.MaxDevices * perSlot;

            accountedSlotsByFamily[sup.Driver.Family] = accountedSlotsByFamily.GetValueOrDefault(sup.Driver.Family, 0UL) + sup.MaxDevices;
            accountedSlotsByDriver[sup.Driver.Symbol] = accountedSlotsByDriver.GetValueOrDefault(sup.Driver.Symbol, 0UL) + sup.MaxDevices;
        }

        if (getCapacity is not null)
        {
            foreach (var fam in mainPlatform.IncludedFamilies)
            {
                ulong capSlots = getCapacity(fam).GetValueOrDefault("devices", 0u);
                ulong accounted = accountedSlotsByFamily.GetValueOrDefault(fam, 0UL);
                if (capSlots <= accounted)
                    continue;

                ulong maxDrvArena = 0UL;
                foreach (var drv in mainPlatform.IncludedDrivers)
                {
                    if (drv.Family == fam && driverSchemas.TryGetValue(drv, out var dSchema))
                        maxDrvArena = Math.Max(maxDrvArena, EstimateTopStructSchemaArenaBytes(dSchema, ptrSize));
                }
                ulong famArena = familySchemas.TryGetValue(fam, out var fSchema)
                    ? EstimateTopStructSchemaArenaBytes(fSchema, ptrSize)
                    : 0UL;
                extraBudget += (capSlots - accounted) * (maxDrvArena + famArena + 64UL);
            }
        }

        foreach (var dc in mainPlatform.Firmware.DriverCapacity)
        {
            if (dc?.Driver is null || dc.MaxDevices <= 0 || NuttXFamilyRegistry.TryGetPackage(dc.Driver.Family, out _))
                continue;

            ulong capSlots = (ulong)dc.MaxDevices;
            ulong accounted = accountedSlotsByDriver.GetValueOrDefault(dc.Driver.Symbol, 0UL);
            if (capSlots <= accounted)
                continue;

            ulong drvArena = driverSchemas.TryGetValue(dc.Driver, out var dSchema)
                ? EstimateTopStructSchemaArenaBytes(dSchema, ptrSize)
                : 0UL;
            extraBudget += (capSlots - accounted) * (drvArena + 64UL);
        }

        ulong extraResources = resourceCapacity > mainResources ? (ulong)resourceCapacity - mainResources : 0UL;
        if (extraResources > 0UL)
        {
            ulong maxProvArena = 0UL, sumProvArena = 0UL, provCount = 0UL;
            foreach (var provSchema in providerSchemas.Values)
            {
                ulong b = EstimateTopStructSchemaArenaBytes(provSchema, ptrSize);
                if (b > maxProvArena) maxProvArena = b;
                if (b > 0UL) { sumProvArena += b; provCount++; }
            }
            if (maxProvArena == 0UL)
                maxProvArena = 64UL;
            ulong avgProvArena = provCount > 0UL ? (sumProvArena + provCount - 1UL) / provCount : maxProvArena;
            ulong extraDeviceSlots = deviceCapacity > (uint)mainPlatform.Devices.Count
                ? (ulong)(deviceCapacity - (uint)mainPlatform.Devices.Count)
                : 0UL;
            ulong maxTierSlots = Math.Min(extraResources, Math.Max(1UL, extraDeviceSlots));
            extraBudget += maxTierSlots * maxProvArena + (extraResources - maxTierSlots) * avgProvArena;
        }

        return extraBudget;
    }

    public static ulong EstimatePlatformConfigArenaBytes(
        IPlatform platform,
        ulong? fixedBoardNameBudgetBytes = null)
    {
        ArgumentNullException.ThrowIfNull(platform);
        if (platform.Devices.Count == 0 && platform.MemoryWindows.Count == 0)
            return 0UL;

        ulong ptrSize = ResolvePointerSize(platform.Chip);
        ulong memWinSize = ptrSize == 4UL ? 32UL : 48UL;
        ulong used = 0UL;

        void Alloc(ulong size, ulong align)
        {
            if (size != 0UL)
                used = AlignUpArena(used, align) + size;
        }

        void AllocStr(string? s) =>
            Alloc(string.IsNullOrEmpty(s) ? 1UL : (ulong)Encoding.UTF8.GetByteCount(s) + 1UL, 1UL);

        void AllocTopStruct(CStruct st)
        {
            var (sz, align) = CalcValueStructLayout(st, ptrSize);
            Alloc(sz, align);
            if (st.Fields is not null)
            {
                foreach (var f in st.Fields)
                {
                    if (f is not null)
                        AllocValueDynamicInArena(ref used, f.Value, isNestedStructField: true, ptrSize);
                }
            }
        }

        if (fixedBoardNameBudgetBytes is ulong fixedBoardName)
            Alloc(fixedBoardName, 1UL);
        else
            AllocStr(platform.BoardName);
        AllocStr(platform.Chip?.Name);
        AllocStr(platform.Chip?.Architecture);

        if (platform.MemoryWindows.Count > 0)
        {
            Alloc((ulong)platform.MemoryWindows.Count * memWinSize, 8UL);
            foreach (var w in platform.MemoryWindows)
                AllocStr(w.Name);
        }

        var orderedDevs = StorageLayoutBuilder.OrderDevicesForDtb(platform.Devices, out _);
        foreach (var dev in orderedDevs)
        {
            AllocStr(dev.Name);
            AllocStr(dev.Driver?.Compatible ?? string.Empty);
        }

        foreach (var dev in orderedDevs)
        {
            try
            {
                if (dev.Resources is not null)
                {
                    foreach (var res in dev.Resources)
                        if (res?.Config is CStruct resSt) AllocTopStruct(resSt);
                }
                if (!string.IsNullOrEmpty(dev.Family?.Name) && dev.FamilyConfig is CStruct famSt)
                    AllocTopStruct(famSt);
                if (dev.HwConfig is CStruct hwSt)
                    AllocTopStruct(hwSt);
            }
            catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException or ArgumentException)
            {
                // Reported by ValidateBoardCValues.
            }
        }

        return used;
    }

    private static ulong ResolvePointerSize(IChip? chip) =>
        chip is null ? 8UL : (chip.AddressBits <= 32 ? 4UL : 8UL);

    private static ulong AlignUpArena(ulong off, ulong align) =>
        align <= 1UL ? off : ((off + align - 1UL) / align) * align;

    private static (ulong Size, ulong Align) CalcWorstCaseStructLayout(
        IReadOnlyList<(ulong Size, ulong Align)> fields)
    {
        if (fields.Count == 0)
            return (1UL, 1UL);

        ulong maxAlign = 1UL, rawSum = 0UL;
        ulong k8 = 0UL, k4 = 0UL, k2 = 0UL;
        ulong m4 = 0UL, m2 = 0UL, m1 = 0UL;
        for (int i = 0; i < fields.Count; i++)
        {
            var (s, a) = fields[i];
            if (a > maxAlign) maxAlign = a;
            rawSum += s;
            if (a >= 8UL) k8++;
            else if (a == 4UL) k4++;
            else if (a == 2UL) k2++;
            if (s % 8UL != 0UL) m4++;
            if (s % 4UL != 0UL) m2++;
            if (s % 2UL != 0UL) m1++;
        }

        ulong pad8 = Math.Min(k8, m4) * (m1 > 0UL ? 7UL : m2 > 0UL ? 6UL : 4UL);
        ulong pad4 = Math.Min(k4, m2) * (m1 > 0UL ? 3UL : 2UL);
        ulong pad2 = Math.Min(k2, m1);
        return (AlignUpArena(Math.Max(1UL, rawSum + pad8 + pad4 + pad2), maxAlign), maxAlign);
    }

    private static (ulong Size, ulong Align) CalcIntSlot(CIntKind kind, ulong ptrSize) => kind switch
    {
        CIntKind.U8 or CIntKind.I8 => (1UL, 1UL),
        CIntKind.U16 or CIntKind.I16 => (2UL, 2UL),
        CIntKind.U32 or CIntKind.I32 or CIntKind.Hex32 => (4UL, 4UL),
        CIntKind.Size or CIntKind.UIntPtr => (ptrSize, ptrSize),
        _ => (8UL, 8UL)
    };

    private static ulong ResolveScalarElementSize(FieldSchemaEntry f, ulong ptrSize) =>
        f.ArrayElementIsBool ? 1UL : CalcIntSlot(f.IntKind, ptrSize).Size;

    private static (ulong Size, ulong Align) CalcSchemaFieldSlot(FieldSchemaEntry f, ulong ptrSize) => f.Kind switch
    {
        FieldSchemaKind.Bool => (1UL, 1UL),
        FieldSchemaKind.Int => CalcIntSlot(f.IntKind, ptrSize),
        FieldSchemaKind.Bytes => (ptrSize == 4UL ? 8UL : 16UL, ptrSize),
        FieldSchemaKind.Struct when f.NestedStruct is not null =>
            CalcSchemaStructLayout(f.NestedStruct, ptrSize) is var (ns, na)
                ? (Math.Max(ns, ptrSize), Math.Max(na, ptrSize))
                : (ptrSize, ptrSize),
        _ => (ptrSize, ptrSize)
    };

    private static (ulong Size, ulong Align) CalcSchemaStructLayout(StructSchema? schema, ulong ptrSize)
    {
        if (schema is null)
            return (0UL, 1UL);
        var slots = new (ulong Size, ulong Align)[schema.Fields.Count];
        for (int i = 0; i < schema.Fields.Count; i++)
            slots[i] = CalcSchemaFieldSlot(schema.Fields[i], ptrSize);
        return CalcWorstCaseStructLayout(slots);
    }

    private static ulong EstimateSchemaDynamicBytes(StructSchema? schema, ulong ptrSize, bool includeArrays = true)
    {
        if (schema is null)
            return 0UL;

        static ulong AlignUp4(ulong n) => (n + 3UL) & ~3UL;
        ulong dyn = 0UL;
        foreach (var f in schema.Fields)
        {
            switch (f.Kind)
            {
                case FieldSchemaKind.Bytes:
                    dyn += AlignUp4(f.MaxCount) + 4UL;
                    break;
                case FieldSchemaKind.Str:
                    dyn += 64UL;
                    break;
                case FieldSchemaKind.Struct when f.NestedStruct is not null:
                    dyn += ptrSize + 11UL + EstimateSchemaDynamicBytes(f.NestedStruct, ptrSize, includeArrays);
                    break;
                case FieldSchemaKind.Array when includeArrays:
                    dyn += f.ArrayElementStruct is not null
                        ? 7UL + (ulong)f.MaxCount * (CalcSchemaStructLayout(f.ArrayElementStruct, ptrSize).Size + EstimateSchemaDynamicBytes(f.ArrayElementStruct, ptrSize, includeArrays))
                        : 7UL + (ulong)f.MaxCount * ResolveScalarElementSize(f, ptrSize);
                    break;
            }
        }
        return dyn;
    }

    private static ulong EstimateTopStructSchemaArenaBytes(StructSchema? schema, ulong ptrSize, bool includeArrays = true)
    {
        if (schema is null)
            return 0UL;
        var (sz, _) = CalcSchemaStructLayout(schema, ptrSize);
        return AlignUpArena(sz, 8UL) + EstimateSchemaDynamicBytes(schema, ptrSize, includeArrays);
    }

    private static (ulong Size, ulong Align) CalcValueStructLayout(CStruct st, ulong ptrSize)
    {
        if (st.Fields is null)
            return (1UL, 1UL);
        var slots = new (ulong Size, ulong Align)[st.Fields.Count];
        for (int i = 0; i < st.Fields.Count; i++)
            slots[i] = CalcValueFieldSlot(st.Fields[i]?.Value, ptrSize);
        return CalcWorstCaseStructLayout(slots);
    }

    private static (ulong Size, ulong Align) CalcValueFieldSlot(CValue? v, ulong ptrSize) => v switch
    {
        CBool => (1UL, 1UL),
        CInt ci => CalcIntSlot(ci.Kind, ptrSize),
        CIdent id => id.NumericValue.HasValue ? CalcIntSlot(id.NumericKind, ptrSize) : (ptrSize, ptrSize),
        CBytes => (ptrSize == 4UL ? 8UL : 16UL, ptrSize),
        CStruct nested => CalcValueStructLayout(nested, ptrSize) is var (ns, na)
            ? (Math.Max(ns, ptrSize), Math.Max(na, ptrSize))
            : (ptrSize, ptrSize),
        _ => (ptrSize, ptrSize)
    };

    private static void AllocValueDynamicInArena(ref ulong used, CValue? val, bool isNestedStructField, ulong ptrSize)
    {
        static void Alloc(ref ulong u, ulong size, ulong align)
        {
            if (size != 0UL)
                u = AlignUpArena(u, align) + size;
        }

        static void AllocStr(ref ulong u, string? s) =>
            Alloc(ref u, string.IsNullOrEmpty(s) ? 1UL : (ulong)Encoding.UTF8.GetByteCount(s) + 1UL, 1UL);

        switch (val)
        {
            case CStr cs:
                AllocStr(ref used, cs.Value);
                break;
            case CBytes cb:
                if (cb.Data.Length > 0)
                    Alloc(ref used, AlignUpArena((ulong)cb.Data.Length, 4UL), 4UL);
                break;
            case CIdent id when !id.NumericValue.HasValue:
                AllocStr(ref used, id.Name);
                break;
            case CStruct sub:
                if (isNestedStructField)
                    Alloc(ref used, ptrSize + 4UL, 8UL);
                if (sub.Fields is not null)
                {
                    foreach (var sf in sub.Fields)
                    {
                        if (sf is not null)
                            AllocValueDynamicInArena(ref used, sf.Value, isNestedStructField: true, ptrSize);
                    }
                }
                break;
            case CArray arr when arr.Items is { Count: > 0 }:
            {
                ulong maxElemSz = 0UL;
                foreach (var it in arr.Items)
                {
                    ulong eSz = it is CStruct elemSt
                        ? CalcValueStructLayout(elemSt, ptrSize).Size
                        : CalcValueFieldSlot(it, ptrSize).Size;
                    if (eSz > maxElemSz)
                        maxElemSz = eSz;
                }
                Alloc(ref used, (ulong)arr.Items.Count * Math.Max(1UL, maxElemSz), 8UL);
                foreach (var it in arr.Items)
                    AllocValueDynamicInArena(ref used, it, isNestedStructField: false, ptrSize);
                break;
            }
        }
    }

    private static ulong EstimateSingleStructArenaBytes(CValue? value, ulong ptrSize)
    {
        if (value is not CStruct root)
            return 0UL;
        var (sz, align) = CalcValueStructLayout(root, ptrSize);
        ulong used = AlignUpArena(0UL, align) + sz;
        if (root.Fields is not null)
        {
            foreach (var f in root.Fields)
            {
                if (f is not null)
                    AllocValueDynamicInArena(ref used, f.Value, isNestedStructField: true, ptrSize);
            }
        }
        return used;
    }
}
