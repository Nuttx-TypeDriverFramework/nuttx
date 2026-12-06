using System.Globalization;
using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public enum SdmmcBusWidth : byte
{
    Width1Bit = 1,
    Width4Bit = 4,
    Width8Bit = 8
}

public enum SdmmcMediaPolicy : byte
{
    Auto = 0,
    SdOnly = 1,
    EmmcOnly = 2
}

public sealed record BlockVfsBridge(
    string Target,
    string? Path = null,
    SourceRef? Source = null) : IChosenPolicy;

public static class PosixVfs
{
    /// <summary>
    /// Exposes a typed block device through the NuttX POSIX VFS bridge.
    /// <paramref name="target"/> accepts either a device name (e.g. "sd0") or board alias (e.g. "sdcard").
    /// When <paramref name="path"/> is null, defaults to <c>"/dev/" + device.Name</c>.
    /// </summary>
    public static BlockVfsBridge Block(
        string target,
        string? path = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "") =>
        new(target, path, new SourceRef(file, member));
}

public sealed class BlockFamily : IFamilyPackage
{
    public const string DevicesBudgetKey = "devices";
    public const string BounceBytesBudgetKey = "bounceBytes";

    public const uint SectorBytes = 512u;
    public const uint BouncePoolAlignBytes = 64u;
    public const uint DefaultBounceSectors = 8u;
    public const uint MinBounceSectors = 2u;
    public const uint MaxBounceSectors = 128u;

    private static readonly CType U8Type = new("uint8_t", "<stdint.h>");
    private static readonly CType FamilyConfigStructType =
        new("os_block_family_config_t", "<nuttx/typed/backend/block.h>");

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("vfs_path", new CStr(string.Empty)),
            new CField(
                "bounce_buf",
                new CRefStorage(new StorageRequest("proto_block_bounce", DefaultBounceSectors * SectorBytes, BouncePoolAlignBytes))),
            new CField("bounce_bytes", new CInt(DefaultBounceSectors * SectorBytes, CIntKind.U32)),
            new CField("max_hz", new CInt(50_000_000u, CIntKind.U32)),
            new CField("dma", FamilyDmaCaps.SchemaPrototype)
        ]);

    public static FamilyRef Ref { get; } = new(
        Name: "block",
        ConfigSymbol: "OS_BLOCK",
        DeviceType: new CType("os_block_dev", "<nuttx/typed/backend/block_storage.h>"),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: "<nuttx/typed/block.h>",
        StorageHeader: "<nuttx/typed/backend/block_storage.h>",
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static BlockFamily Package { get; } = new();

    private BlockFamily() { }

    public FamilyRef Family => Ref;

    public string CFamilyEnumMacro => "OS_FAMILY_BLOCK";

    public bool IsSessionParked => true;

    public string? ResetFunction => "os_block_family_reset";

    public string? PostBootFunction => "os_block_automount_boot";

    public string? PosixBridgePathFunction => "os_block_posix_bridge_path";

    public int TeardownOrder => 31;

    public string? DescribeDevice(IDeviceNode node)
    {
        if (node is SdmmcSlotNodeBase sdmmc)
        {
            string mediaLabel = sdmmc.Media switch
            {
                SdmmcMediaPolicy.SdOnly => "SD",
                SdmmcMediaPolicy.EmmcOnly => "eMMC",
                _ => "SD/eMMC"
            };
            string vfsSuffix = string.IsNullOrEmpty(sdmmc.EffectiveVfsPath) ? string.Empty : $", {sdmmc.EffectiveVfsPath}";
            return string.Create(
                CultureInfo.InvariantCulture,
                $"{sdmmc.MaxHz / 1_000_000.0:0.##} MHz, {(int)sdmmc.BusWidth}-bit {mediaLabel}, {sdmmc.Transport}{vfsSuffix}");
        }

        if (node is BlockNodeBase blk)
        {
            string vfsSuffix = string.IsNullOrEmpty(blk.EffectiveVfsPath) ? string.Empty : $", {blk.EffectiveVfsPath}";
            return string.Create(
                CultureInfo.InvariantCulture,
                $"{blk.MaxHz / 1_000_000.0:0.##} MHz, {blk.Transport}{vfsSuffix}");
        }

        return null;
    }

    public static DriverSupport Support(
        DriverRef driver,
        uint maxDevices = 1,
        TransportMode transport = TransportMode.Dma,
        uint? bounceSectors = null,
        IReadOnlyList<string>? extraConfigSymbols = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        ArgumentNullException.ThrowIfNull(driver);
        if (!IsBlockFamily(driver.Family))
        {
            throw new ArgumentException(
                $"Driver '{driver.Symbol}' belongs to family '{driver.Family.Name}', expected '{Ref.Name}'.",
                nameof(driver));
        }

        if (maxDevices == 0u)
        {
            throw new ArgumentOutOfRangeException(
                nameof(maxDevices),
                maxDevices,
                "OSCFG_CONFIG_MISSING: maxDevices must be greater than 0.");
        }

        ulong effectiveSectors64 = bounceSectors is uint bs
            ? bs
            : (transport == TransportMode.Dma ? (ulong)maxDevices * DefaultBounceSectors : 0UL);
        ulong effectiveBounceBytes64 = effectiveSectors64 * SectorBytes;
        if (effectiveBounceBytes64 > uint.MaxValue)
        {
            throw new ArgumentOutOfRangeException(
                bounceSectors.HasValue ? nameof(bounceSectors) : nameof(maxDevices),
                $"OSCFG_DMA_DOMAIN: Computed bounce buffer size ({effectiveBounceBytes64} bytes) exceeds 32-bit pool limit ({uint.MaxValue} bytes).");
        }

        uint effectiveBounceBytes = (uint)effectiveBounceBytes64;
        var budgets = new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = maxDevices,
            [BounceBytesBudgetKey] = effectiveBounceBytes
        };

        List<string>? resolvedExtras = null;
        if (extraConfigSymbols is { Count: > 0 })
        {
            resolvedExtras = new List<string>(extraConfigSymbols);
        }
        if (transport == TransportMode.Dma)
        {
            resolvedExtras ??= [];
            if (!resolvedExtras.Contains("OS_DMA", StringComparer.Ordinal))
                resolvedExtras.Add("OS_DMA");
        }

        return new DriverSupport(
            driver,
            maxDevices,
            budgets,
            resolvedExtras,
            new SourceRef(file, member),
            [transport]);
    }

    public static FamilyCapacity Max(
        uint? devices = null,
        uint? bounceBytes = null,
        uint? bounceSectors = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        uint? scaledFromSectors = null;
        if (bounceSectors is uint bs)
        {
            ulong scaled64 = (ulong)bs * SectorBytes;
            if (scaled64 > uint.MaxValue)
            {
                throw new ArgumentOutOfRangeException(
                    nameof(bounceSectors),
                    bs,
                    $"OSCFG_DMA_DOMAIN: bounceSectors ({bs} * {SectorBytes} = {scaled64}) exceeds 32-bit pool limit ({uint.MaxValue} bytes).");
            }
            scaledFromSectors = (uint)scaled64;
        }

        if (bounceBytes is uint bb && scaledFromSectors is uint sBytes && bb != sBytes)
        {
            throw new ArgumentException(
                $"Conflicting bounceBytes ({bb}) and bounceSectors ({bounceSectors!.Value} * {SectorBytes} = {sBytes}).",
                nameof(bounceBytes));
        }

        var limits = new Dictionary<string, uint>(StringComparer.Ordinal);
        if (devices is uint d)
            limits[DevicesBudgetKey] = d;
        if (bounceBytes is uint bBytes)
            limits[BounceBytesBudgetKey] = bBytes;
        else if (scaledFromSectors is uint resolvedSectorsBytes)
            limits[BounceBytesBudgetKey] = resolvedSectorsBytes;
        return new FamilyCapacity(Ref, limits, new SourceRef(file, member));
    }

    public IReadOnlyDictionary<string, uint> AggregateUsage(IEnumerable<IDeviceNode> devices)
    {
        ArgumentNullException.ThrowIfNull(devices);
        var (count64, bounceBytes64) = AggregateUsage64(devices);

        return new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = (uint)Math.Min(count64, uint.MaxValue),
            [BounceBytesBudgetKey] = (uint)Math.Min(bounceBytes64, uint.MaxValue)
        };
    }

    private static (ulong Devices, ulong BounceBytes) AggregateUsage64(IEnumerable<IDeviceNode> devices)
    {
        ulong count = 0UL;
        ulong bounceBytes = 0UL;

        foreach (var device in devices)
        {
            if (!IsBlockFamily(device.Family))
                continue;

            count++;
            foreach (var st in device.Storage)
            {
                if (st is not null && string.IsNullOrWhiteSpace(st.MemoryDomain))
                    bounceBytes += st.Bytes;
            }
        }

        return (count, bounceBytes);
    }

    public IReadOnlyDictionary<string, uint> MergeCapacity(
        IEnumerable<IDeviceNode> mainDevices,
        IEnumerable<DriverSupport> alsoSupport,
        IEnumerable<FamilyCapacity> explicitCapacities,
        ValidationContext ctx,
        SourceRef? defaultCapacitySource = null)
    {
        ArgumentNullException.ThrowIfNull(mainDevices);
        ArgumentNullException.ThrowIfNull(alsoSupport);
        ArgumentNullException.ThrowIfNull(explicitCapacities);
        ArgumentNullException.ThrowIfNull(ctx);

        var defaultSrc = defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
        var (minDevices64, minBounceBytes64) = AggregateUsage64(mainDevices);
        bool anyMainBlockUsesDma = mainDevices.Any(
            d => IsBlockFamily(d.Family) && d is IDmaTransportNode { UsesDmaTransport: true });
        bool anyAlsoSupportUsesDma = false;

        foreach (var sup in alsoSupport)
        {
            if (!IsBlockFamily(sup.Driver.Family))
                continue;

            var supSrc = sup.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.AlsoSupport");
            if (sup.MaxDevices == 0u)
            {
                ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                    $"Block Firmware.AlsoSupport MaxDevices for driver '{sup.Driver.Symbol}' must be greater than 0.");
            }

            ulong supDevices64 = sup.MaxDevices;
            if (sup.Budgets is not null && sup.Budgets.TryGetValue(DevicesBudgetKey, out uint explicitSupDevs))
            {
                if (explicitSupDevs != sup.MaxDevices)
                {
                    ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                        $"Block Firmware.AlsoSupport devices budget ({explicitSupDevs}) must match MaxDevices ({sup.MaxDevices}).");
                }
                supDevices64 = Math.Max(supDevices64, explicitSupDevs);
            }
            minDevices64 += supDevices64;

            bool supUsesDma =
                sup.ExtraConfigSymbols?.Contains("OS_DMA", StringComparer.Ordinal) == true ||
                sup.RequestedTransports?.Contains(TransportMode.Dma) == true;
            if (supUsesDma)
                anyAlsoSupportUsesDma = true;

            ulong supBounce64 = sup.Budgets is not null && sup.Budgets.TryGetValue(BounceBytesBudgetKey, out uint b)
                ? b
                : (supUsesDma ? supDevices64 * DefaultBounceSectors * SectorBytes : 0UL);

            ulong maxPerEntryBounce64 = supDevices64 * MaxBounceSectors * SectorBytes;

            if (sup.RequestedTransports is { Count: > 0 } reqModes &&
                !reqModes.Contains(TransportMode.Dma) &&
                supBounce64 > 0UL)
            {
                ctx.Error(supSrc, "OSCFG_DMA_DOMAIN",
                    $"Block Firmware.AlsoSupport bounceBytes ({supBounce64}) must be 0 when DMA transport is not requested.");
            }
            else if (supBounce64 > uint.MaxValue)
            {
                ctx.Error(supSrc, "OSCFG_DMA_DOMAIN",
                    $"Block Firmware.AlsoSupport bounceBytes ({supBounce64}) exceeds 32-bit pool limit ({uint.MaxValue} bytes).");
            }
            else if (supBounce64 > 0UL &&
                     (supBounce64 < (ulong)MinBounceSectors * SectorBytes || (supBounce64 % SectorBytes) != 0UL))
            {
                ctx.Error(supSrc, "OSCFG_DMA_DOMAIN",
                    $"Block Firmware.AlsoSupport bounceBytes ({supBounce64}) must be 0 or an integer multiple of {SectorBytes} bytes (>= {MinBounceSectors * SectorBytes} bytes).");
            }
            else if (supDevices64 > 0UL && supBounce64 > maxPerEntryBounce64)
            {
                ctx.Error(supSrc, "OSCFG_DMA_DOMAIN",
                    $"Block Firmware.AlsoSupport bounceBytes ({supBounce64}) exceeds {MaxBounceSectors} sectors ({MaxBounceSectors * SectorBytes} bytes) per device.");
            }

            minBounceBytes64 += supBounce64;

            if (sup.Budgets is not null)
            {
                foreach (var key in sup.Budgets.Keys)
                {
                    if (key is not (DevicesBudgetKey or BounceBytesBudgetKey))
                    {
                        ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                            $"Unknown Block AlsoSupport budget key '{key}'. Expected '{DevicesBudgetKey}' or '{BounceBytesBudgetKey}'.");
                    }
                }
            }
        }

        if (minDevices64 > uint.MaxValue)
        {
            ctx.Error(defaultSrc, "OSCFG_CONFIG_MISSING",
                $"Total Block devices requirement ({minDevices64}) exceeds 32-bit firmware capacity limit ({uint.MaxValue}).");
            minDevices64 = uint.MaxValue;
        }

        if (minBounceBytes64 > uint.MaxValue)
        {
            ctx.Error(defaultSrc, "OSCFG_DMA_DOMAIN",
                $"Total Block bounceBytes requirement ({minBounceBytes64}) exceeds 32-bit firmware pool limit ({uint.MaxValue} bytes).");
            minBounceBytes64 = uint.MaxValue;
        }

        uint minDevices = (uint)minDevices64;
        uint minBounceBytes = (uint)minBounceBytes64;
        uint finalDevices = minDevices;
        uint finalBounceBytes = minBounceBytes;
        bool hasExplicitBounceBytes = false;

        foreach (var cap in explicitCapacities)
        {
            if (!IsBlockFamily(cap.Family) || cap.Limits is null)
                continue;

            var src = cap.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
            foreach (var (key, value) in cap.Limits)
            {
                if (key == DevicesBudgetKey)
                {
                    if (value < minDevices)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"Block Firmware.Capacity devices ({value}) cannot be less than main board + AlsoSupport requirement ({minDevices}).");
                    }
                    else
                    {
                        finalDevices = Math.Max(finalDevices, value);
                    }
                }
                else if (key == BounceBytesBudgetKey)
                {
                    hasExplicitBounceBytes = true;
                    if (value > 0u && (value < MinBounceSectors * SectorBytes || (value % SectorBytes) != 0u))
                    {
                        ctx.Error(src, "OSCFG_DMA_DOMAIN",
                            $"Block Firmware.Capacity bounceBytes ({value}) must be 0 or an integer multiple of {SectorBytes} bytes (>= {MinBounceSectors * SectorBytes} bytes).");
                    }
                    else if (value < minBounceBytes)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"Block Firmware.Capacity bounceBytes ({value}) cannot be less than main board + AlsoSupport requirement ({minBounceBytes}).");
                    }
                    else
                    {
                        finalBounceBytes = Math.Max(finalBounceBytes, value);
                    }
                }
                else
                {
                    ctx.Error(src, "OSCFG_CONFIG_MISSING",
                        $"Unknown Block capacity budget key '{key}'. Expected '{DevicesBudgetKey}' or '{BounceBytesBudgetKey}'.");
                }
            }
        }

        // [EXP-08] Scale default bounceBytes for extra device slots ONLY when block DMA is used.
        bool blockUsesDma = minBounceBytes > 0u || anyMainBlockUsesDma || anyAlsoSupportUsesDma;
        if (!hasExplicitBounceBytes && finalDevices > minDevices && blockUsesDma)
        {
            ulong scaledBounce64 = (ulong)finalBounceBytes +
                (ulong)(finalDevices - minDevices) * DefaultBounceSectors * SectorBytes;
            if (scaledBounce64 > uint.MaxValue)
            {
                ctx.Error(defaultSrc, "OSCFG_DMA_DOMAIN",
                    $"Total Block bounceBytes requirement ({scaledBounce64}) exceeds 32-bit firmware pool limit ({uint.MaxValue} bytes).");
                finalBounceBytes = uint.MaxValue;
            }
            else
            {
                finalBounceBytes = (uint)scaledBounce64;
            }
        }

        if (finalDevices == 0u && finalBounceBytes > 0u)
        {
            ctx.Error(defaultSrc, "OSCFG_CONFIG_MISSING",
                $"Block Firmware.Capacity allocates bounceBytes ({finalBounceBytes}) with 0 block devices.");
        }

        return new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = finalDevices,
            [BounceBytesBudgetKey] = finalBounceBytes
        };
    }

    public bool CheckSubset(
        IEnumerable<IDeviceNode> boardDevices,
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        ValidationContext ctx,
        SourceRef boardSource)
    {
        ArgumentNullException.ThrowIfNull(boardDevices);
        ArgumentNullException.ThrowIfNull(firmwareCapacity);
        ArgumentNullException.ThrowIfNull(ctx);
        ArgumentNullException.ThrowIfNull(boardSource);

        var (usedDevices64, usedBounceBytes64) = AggregateUsage64(boardDevices);
        uint maxDevices = firmwareCapacity.GetValueOrDefault(DevicesBudgetKey, 0u);
        uint maxBounceBytes = firmwareCapacity.GetValueOrDefault(BounceBytesBudgetKey, 0u);
        bool ok = true;

        if (usedDevices64 > maxDevices)
        {
            ctx.Error(boardSource, "OSCFG_CONFIG_MISSING",
                $"Board uses {usedDevices64} block device(s), exceeding firmware capacity ({maxDevices}).");
            ok = false;
        }

        if (usedBounceBytes64 > maxBounceBytes)
        {
            ctx.Error(boardSource, "OSCFG_CONFIG_MISSING",
                $"Board uses {usedBounceBytes64} block bounce byte(s), exceeding firmware capacity ({maxBounceBytes}).");
            ok = false;
        }

        return ok;
    }

    public IReadOnlyList<FamilyStoragePool> BuildStoragePools(
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        IEnumerable<IDeviceNode> devices)
    {
        ArgumentNullException.ThrowIfNull(firmwareCapacity);
        ArgumentNullException.ThrowIfNull(devices);

        var pools = new List<FamilyStoragePool>();
        uint maxDevices = firmwareCapacity.GetValueOrDefault(DevicesBudgetKey, 0u);
        if (maxDevices == 0u)
            return pools;

        var devType = devices.FirstOrDefault(d => IsBlockFamily(d.Family))?.Family.DeviceType ?? Ref.DeviceType;
        pools.Add(new FamilyStoragePool(
            Symbol: "g_os_block_devs",
            ElementType: devType,
            Count: maxDevices,
            IsDevicePool: true,
            FamilyName: Ref.Name,
            CFamilyEnumMacro: CFamilyEnumMacro));

        uint maxBounceBytes = firmwareCapacity.GetValueOrDefault(BounceBytesBudgetKey, 0u);
        if (maxBounceBytes > 0u)
        {
            pools.Add(new FamilyStoragePool(
                Symbol: "g_os_block_bounce_pool",
                ElementType: U8Type,
                Count: maxBounceBytes,
                Align: BouncePoolAlignBytes,
                MemoryDomain: null,
                IsDevicePool: false,
                FamilyName: Ref.Name,
                CFamilyEnumMacro: CFamilyEnumMacro));
        }

        StorageLayoutBuilder.AppendMergedNamedDomainPools(
            pools,
            devices,
            IsBlockFamily,
            baseSymbol: "g_os_block_storage",
            elementType: U8Type,
            minPoolAlign: BouncePoolAlignBytes,
            familyName: Ref.Name,
            cFamilyEnumMacro: CFamilyEnumMacro);

        return pools;
    }

    public IReadOnlyList<IDeviceNode> CompilePlatformDevices(
        IReadOnlyList<IDeviceNode> devices,
        PlatformCompileContext compileCtx,
        ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(devices);
        ArgumentNullException.ThrowIfNull(compileCtx);
        ArgumentNullException.ThrowIfNull(ctx);

        var policies = compileCtx.Chosen.Policies;
        if (policies is null || policies.Count == 0)
            return devices;

        var bridges = new List<BlockVfsBridge>();
        foreach (var policy in policies)
        {
            if (policy is BlockVfsBridge bridge)
                bridges.Add(bridge);
        }

        if (bridges.Count == 0)
            return devices;

        var indexByName = new Dictionary<string, int>(StringComparer.Ordinal);
        var ambiguousNames = new HashSet<string>(StringComparer.Ordinal);
        for (int i = 0; i < devices.Count; i++)
        {
            if (devices[i]?.Name is { Length: > 0 } devName && !indexByName.TryAdd(devName, i))
                ambiguousNames.Add(devName);
        }

        var aliasToTarget = new Dictionary<string, string>(StringComparer.Ordinal);
        var ambiguousAliases = new HashSet<string>(StringComparer.Ordinal);
        foreach (var e in compileCtx.Aliases)
        {
            if (e is null || string.IsNullOrEmpty(e.Name) || e.Target is null)
                continue;
            if (!aliasToTarget.TryAdd(e.Name, e.Target))
                ambiguousAliases.Add(e.Name);
        }

        var bridgedIndices = new HashSet<int>();
        var boardVfsCtx = new ValidationContext();
        var result = devices.ToArray();
        var fallbackSrc = new SourceRef(compileCtx.BoardSourceFile, nameof(BoardDefinition.Chosen));
        var pathCmp = OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal;

        foreach (var bridge in bridges)
        {
            compileCtx.MarkPolicyHandled(bridge);

            SourceRef diagSrc;
            if (bridge.Source is null || string.IsNullOrWhiteSpace(bridge.Source.File))
            {
                diagSrc = fallbackSrc;
            }
            else
            {
                var normalized = DiagnosticFormatter.NormalizeSourceRef(bridge.Source, compileCtx.SourceRootDirectory);
                if (compileCtx.IsDerived && !string.Equals(normalized.File, compileCtx.BoardSourceFile, pathCmp))
                    diagSrc = fallbackSrc;
                else
                    diagSrc = normalized;
            }

            if (string.IsNullOrWhiteSpace(bridge.Target))
            {
                boardVfsCtx.Error(diagSrc, "OSCFG_TOPOLOGY",
                    $"Block VFS bridge target on board '{compileCtx.BoardName}' must not be empty.");
                continue;
            }

            string target = bridge.Target;
            if (ambiguousNames.Contains(target))
            {
                boardVfsCtx.Error(diagSrc, "OSCFG_TOPOLOGY",
                    $"Block VFS bridge target '{target}' is ambiguous (duplicate device name) on board '{compileCtx.BoardName}'.");
                continue;
            }

            if (ambiguousAliases.Contains(target))
            {
                boardVfsCtx.Error(diagSrc, "OSCFG_TOPOLOGY",
                    $"Block VFS bridge target '{target}' is ambiguous (duplicate alias) on board '{compileCtx.BoardName}'.");
                continue;
            }

            bool hasName = indexByName.TryGetValue(target, out int nameIdx);
            bool hasAlias = aliasToTarget.TryGetValue(target, out string? aliasTarget);
            if (hasName && hasAlias && !string.Equals(aliasTarget, devices[nameIdx].Name, StringComparison.Ordinal))
            {
                boardVfsCtx.Error(diagSrc, "OSCFG_TOPOLOGY",
                    $"Block VFS bridge target '{target}' is ambiguous on board '{compileCtx.BoardName}': matches both device '{devices[nameIdx].Name}' and alias '{target}' -> '{aliasTarget}'.");
                continue;
            }

            int targetIndex;
            if (hasName)
            {
                targetIndex = nameIdx;
            }
            else if (hasAlias)
            {
                if (ambiguousNames.Contains(aliasTarget!))
                {
                    boardVfsCtx.Error(diagSrc, "OSCFG_TOPOLOGY",
                        $"Block VFS bridge alias '{target}' resolves to ambiguous device name '{aliasTarget}' on board '{compileCtx.BoardName}'.");
                    continue;
                }
                if (!indexByName.TryGetValue(aliasTarget!, out targetIndex))
                {
                    string hint = compileCtx.IsDerived
                        ? " If this derived board intentionally removes the device, override Chosen to update Policies."
                        : string.Empty;
                    boardVfsCtx.Error(diagSrc, "OSCFG_TOPOLOGY",
                        $"Block VFS bridge target '{target}' was not found on board '{compileCtx.BoardName}'.{hint}");
                    continue;
                }
            }
            else
            {
                string hint = compileCtx.IsDerived
                    ? " If this derived board intentionally removes the device, override Chosen to update Policies."
                    : string.Empty;
                boardVfsCtx.Error(diagSrc, "OSCFG_TOPOLOGY",
                    $"Block VFS bridge target '{target}' was not found on board '{compileCtx.BoardName}'.{hint}");
                continue;
            }

            if (devices[targetIndex] is not BlockNodeBase blockDev)
            {
                boardVfsCtx.Error(diagSrc, "OSCFG_TOPOLOGY",
                    $"Block VFS bridge target '{target}' (device '{devices[targetIndex].Name}', family '{devices[targetIndex].Family.Name}') is not a block device.");
                continue;
            }

            if (!bridgedIndices.Add(targetIndex))
            {
                boardVfsCtx.Error(diagSrc, "OSCFG_TOPOLOGY",
                    $"Block device '{blockDev.Name}' is bridged to POSIX VFS more than once.");
                continue;
            }

            if (bridge.Path is not null && bridge.Path.Length == 0)
            {
                boardVfsCtx.Error(diagSrc, "OSCFG_TOPOLOGY",
                    $"Block VFS bridge path on '{blockDev.Name}' must not be empty; omit PosixVfs.Block(...) to leave it as raw /dev/typed/{blockDev.Name}.");
                continue;
            }

            string resolvedPath = bridge.Path ?? $"/dev/{blockDev.Name}";
            int errsBefore = boardVfsCtx.Errors.Count;
            BlockNodeBase.ValidateVfsPath(resolvedPath, blockDev.Name, diagSrc, boardVfsCtx);
            if (boardVfsCtx.Errors.Count > errsBefore)
                continue;

            var updated = blockDev.WithCompiledVfsPath(resolvedPath);
            compileCtx.RecordReplacement(blockDev, updated);
            result[targetIndex] = updated;
        }

        foreach (var d in boardVfsCtx.Diagnostics)
        {
            if (d.Severity == DiagnosticSeverity.Error)
                ctx.Error(d.Source, d.Category, d.Description);
            else
                ctx.Warning(d.Source, d.Category, d.Description);
        }

        return result;
    }

    public static bool IsBlockFamily(FamilyRef? f) =>
        f is not null && string.Equals(f.Name, "block", StringComparison.OrdinalIgnoreCase);
}

public abstract record BlockNodeBase : DeviceNode, IBindableDeviceNode, IDmaTransportNode, IValidatedStorageNode
{
    // Per-segment inode name ceiling matching NuttX default CONFIG_NAME_MAX (32 chars).
    private const int MaxVfsSegmentChars = 31;
    private StorageRequest? bounceStorage;
    private (DeviceNode Owner, StorageRequest Request)? lastValidatedStorage;

    protected BlockNodeBase(
        string name,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, callerFile, callerMember, source)
    {
    }

    public override FamilyRef Family => BlockFamily.Ref;
    public override IEnumerable<StorageRequest> Storage =>
        BounceStorage is { } s ? [s] : [];

    public uint MaxHz { get; init; } = 50_000_000u;
    public abstract TransportMode Transport { get; }
    public uint? BounceSectors { get; init; }
    protected virtual uint DefaultBounceSectorsForTransport => 0u;
    public uint EffectiveBounceSectors => BounceSectors ?? DefaultBounceSectorsForTransport;

    internal string? CompiledVfsPath { get; init; }
    public string EffectiveVfsPath => string.IsNullOrEmpty(CompiledVfsPath) ? string.Empty : CompiledVfsPath;

    internal BlockNodeBase WithCompiledVfsPath(string? vfsPath) =>
        this with { CompiledVfsPath = vfsPath };

    public bool UsesDmaTransport => Transport == TransportMode.Dma;

    public uint EffectiveBounceBytes =>
        Transport == TransportMode.Dma &&
        EffectiveBounceSectors >= BlockFamily.MinBounceSectors &&
        EffectiveBounceSectors <= BlockFamily.MaxBounceSectors
            ? checked(EffectiveBounceSectors * BlockFamily.SectorBytes)
            : 0u;

    protected virtual IChip? Chip => null;
    protected virtual IReadOnlyList<MemoryWindow> MemoryWindows => Chip?.MemoryWindows ?? [];
    public virtual string? BounceMemoryDomain { get; init; }
    protected virtual uint? TxDmaMasterId => null;
    protected virtual uint? RxDmaMasterId => null;
    protected virtual ushort TxDmaAlignBytes => 4;
    protected virtual ushort RxDmaAlignBytes => 4;
    protected virtual uint TxDmaMaxStepBytes => 0;
    protected virtual uint RxDmaMaxStepBytes => 0;

    private StorageRequest? BounceStorage
    {
        get
        {
            uint bytes = EffectiveBounceBytes;
            if (bytes == 0u)
                return null;
            return StorageRequest.GetOrRebuild(
                ref bounceStorage,
                $"{Name}_bounce",
                bytes,
                BlockFamily.BouncePoolAlignBytes,
                BounceMemoryDomain);
        }
    }

    public bool IsStorageValidated(StorageRequest request) =>
        lastValidatedStorage is { } s && ReferenceEquals(s.Owner, this) && ReferenceEquals(s.Request, request);

    public virtual IDeviceNode Bind(NodeBindContext ctx)
    {
        var clone = ctx.IsRemapOnly ? this with { } : this with { CompiledVfsPath = null };
        if (!ctx.IsRemapOnly)
            clone.lastValidatedStorage = null;
        return clone;
    }

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public FamilyDmaCaps DmaCaps
    {
        get
        {
            bool useTxDma = Transport == TransportMode.Dma && TxDmaMasterId is < 64u;
            bool useRxDma = Transport == TransportMode.Dma && RxDmaMasterId is < 64u;
            return new FamilyDmaCaps(
                TxMode: Transport,
                TxMasterId: (byte)(useTxDma ? TxDmaMasterId!.Value : 0u),
                TxAlignBytes: TxDmaAlignBytes,
                TxMaxStepBytes: useTxDma ? TxDmaMaxStepBytes : 0u,
                RxMode: Transport,
                RxMasterId: (byte)(useRxDma ? RxDmaMasterId!.Value : 0u),
                RxAlignBytes: RxDmaAlignBytes,
                RxMaxStepBytes: useRxDma ? RxDmaMaxStepBytes : 0u);
        }
    }

    public override CValue FamilyConfig => new CStruct(
        BlockFamily.Ref.FamilyConfigType,
        [
            new CField("vfs_path", new CStr(EffectiveVfsPath)),
            new CField("bounce_buf", BounceStorage is { } s ? new CRefStorage(s) : CNull.Value),
            new CField("bounce_bytes", new CInt(EffectiveBounceBytes, CIntKind.U32)),
            new CField("max_hz", new CInt(MaxHz, CIntKind.U32)),
            new CField("dma", DmaCaps.ToCStruct())
        ]);

    public override void Validate(ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(ctx);
        lastValidatedStorage = null;

        FamilyDmaValidation.ValidateStandaloneDeviceName(ctx, Source, Name);

        if (MaxHz == 0u)
        {
            ctx.Error(Source, "OSCFG_CLOCK_CONFLICT",
                $"Block device '{Name}' MaxHz must be greater than 0.");
        }

        ValidateVfsPath(CompiledVfsPath, Name, Source, ctx);

        if (!Enum.IsDefined(Transport))
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"Block device '{Name}' transport ({Transport}) is not a valid TransportMode value.");
            return;
        }

        if (!Driver.SupportsTransport(Transport))
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"Block device '{Name}' requests TransportMode.{Transport}, which is not supported by driver '{Driver.Symbol}' (Supports{Transport}=false).");
        }

        uint effectiveBounceSectors = EffectiveBounceSectors;
        if (Transport == TransportMode.Dma)
        {
            if (effectiveBounceSectors != 0u &&
                (effectiveBounceSectors < BlockFamily.MinBounceSectors || effectiveBounceSectors > BlockFamily.MaxBounceSectors))
            {
                ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                    $"Block device '{Name}' BounceSectors ({effectiveBounceSectors}) in DMA mode must be 0 or within {BlockFamily.MinBounceSectors}..{BlockFamily.MaxBounceSectors} sectors.");
            }

            if (TxDmaMaxStepBytes > 0u && TxDmaMaxStepBytes < BlockFamily.SectorBytes)
            {
                ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                    $"Block device '{Name}' TX DMA MaxStepBytes ({TxDmaMaxStepBytes}) must be 0 or at least {BlockFamily.SectorBytes} bytes.");
            }

            if (RxDmaMaxStepBytes > 0u && RxDmaMaxStepBytes < BlockFamily.SectorBytes)
            {
                ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                    $"Block device '{Name}' RX DMA MaxStepBytes ({RxDmaMaxStepBytes}) must be 0 or at least {BlockFamily.SectorBytes} bytes.");
            }

            if (TxDmaMasterId is null || RxDmaMasterId is null)
            {
                ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                    $"Block device '{Name}' uses TransportMode.Dma and requires both TX and RX DMA master IDs.");
            }
            else
            {
                string devLabel = $"Block device '{Name}'";
                uint txMid = TxDmaMasterId.Value;
                uint rxMid = RxDmaMasterId.Value;
                FamilyDmaValidation.ValidateDirectionMaster(ctx, Source, devLabel, "TX", Driver, MemoryWindows, txMid, TxDmaAlignBytes);
                FamilyDmaValidation.ValidateDirectionMaster(ctx, Source, devLabel, "RX", Driver, MemoryWindows, rxMid, RxDmaAlignBytes);
                if (EffectiveBounceBytes > 0u && txMid < 64u && rxMid < 64u)
                {
                    ulong mask = (1UL << (int)txMid) | (1UL << (int)rxMid);
                    string masterDesc = txMid == rxMid ? $"DMA master ID {txMid}" : $"DMA master mask 0x{mask:X}";
                    lastValidatedStorage = BounceStorage is { } req ? (this, req) : null;
                    FamilyDmaValidation.ValidateBufferPoolReachability(
                        ctx, Source, devLabel, "bounce", Chip, MemoryWindows, BounceMemoryDomain, mask, masterDesc, EffectiveBounceBytes);
                }
            }
        }
        else
        {
            if (effectiveBounceSectors != 0u)
            {
                ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                    $"Block device '{Name}' uses TransportMode.{Transport} and must have BounceSectors=0 (got {effectiveBounceSectors}).");
            }

            if (TxDmaMasterId is not null || RxDmaMasterId is not null)
            {
                ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                    $"Block device '{Name}' uses TransportMode.{Transport} and must not bind DMA master IDs.");
            }
        }
    }

    /// <summary>
    /// Validates VFS block node path in lockstep with kernel nuttx/drivers/typed/block/block.c:is_valid_vfs_path
    /// ('/dev/' prefix, non-empty relative path, reserved '/dev/typed' exclusion, no empty '//' or trailing '/',
    /// no '.' or '..' traversal segments) plus safe ASCII device-name characters [A-Za-z0-9._-] and NuttX
    /// per-inode component length <= 31 (default CONFIG_NAME_MAX = 32).
    /// </summary>
    internal static void ValidateVfsPath(string? vfsPath, string deviceName, SourceRef source, ValidationContext ctx)
    {
        if (string.IsNullOrEmpty(vfsPath))
            return;

        if (!vfsPath.StartsWith("/dev/", StringComparison.Ordinal))
        {
            ctx.Error(source, "OSCFG_TOPOLOGY",
                $"Block VFS path '{vfsPath}' on '{deviceName}' must start with '/dev/'.");
            return;
        }

        if (vfsPath.Length == "/dev/".Length)
        {
            ctx.Error(source, "OSCFG_TOPOLOGY",
                $"Block VFS path '{vfsPath}' on '{deviceName}' must specify a non-empty path after '/dev/'.");
            return;
        }

        if (string.Equals(vfsPath, "/dev/typed", StringComparison.Ordinal) ||
            vfsPath.StartsWith("/dev/typed/", StringComparison.Ordinal))
        {
            ctx.Error(source, "OSCFG_TOPOLOGY",
                $"Block VFS path '{vfsPath}' on '{deviceName}' must not reside under reserved '/dev/typed' namespace.");
            return;
        }

        if (vfsPath.EndsWith('/'))
        {
            ctx.Error(source, "OSCFG_TOPOLOGY",
                $"Block VFS path '{vfsPath}' on '{deviceName}' must not end with '/'.");
            return;
        }

        string[] segments = vfsPath["/dev/".Length..].Split('/', StringSplitOptions.None);
        foreach (string seg in segments)
        {
            if (seg.Length == 0)
            {
                ctx.Error(source, "OSCFG_TOPOLOGY",
                    $"Block VFS path '{vfsPath}' on '{deviceName}' must not contain empty '//' path segments.");
                return;
            }

            if (seg is "." or "..")
            {
                ctx.Error(source, "OSCFG_TOPOLOGY",
                    $"Block VFS path '{vfsPath}' on '{deviceName}' must not contain '.' or '..' segments.");
                return;
            }

            if (seg.Length > MaxVfsSegmentChars)
            {
                ctx.Error(source, "OSCFG_TOPOLOGY",
                    $"Block VFS path segment '{seg}' on '{deviceName}' ({seg.Length} chars) exceeds NuttX per-inode component limit ({MaxVfsSegmentChars} chars).");
                return;
            }

            if (!seg.All(static c => char.IsAsciiLetterOrDigit(c) || c is '_' or '.' or '-'))
            {
                ctx.Error(source, "OSCFG_TOPOLOGY",
                    $"Block VFS path '{vfsPath}' on '{deviceName}' contains invalid character(s) in segment '{seg}'; only [A-Za-z0-9_.-] are permitted.");
                return;
            }
        }

        ctx.Claim(new ResourceKey("vfs-path", vfsPath), source, deviceName, "OSCFG_TOPOLOGY");
        for (int i = 1; i < segments.Length; i++)
        {
            string prefix = "/dev/" + string.Join('/', segments[..i]);
            ctx.CheckConsistentValue(new ResourceKey("vfs-inode-kind", prefix), "dir", source, deviceName, "OSCFG_TOPOLOGY");
        }
        ctx.CheckConsistentValue(new ResourceKey("vfs-inode-kind", vfsPath), "block", source, deviceName, "OSCFG_TOPOLOGY");
    }
}

public abstract record SdmmcSlotNodeBase : BlockNodeBase, IExtraConfigNode
{
    public const uint MaxSd3v3HighSpeedHz = 50_000_000u;
    public const uint MaxEmmc3v3HighSpeedHz = 52_000_000u;
    public const uint Max25BitSectorAlignedBytes = 0x01FFFE00u; // 65535u * 512u ([ARCH-B2-3])

    private static readonly string[] DmaExtraConfigSymbols = ["OS_SDMMC", "OS_DMA"];
    private static readonly string[] NonDmaExtraConfigSymbols = ["OS_SDMMC"];

    protected SdmmcSlotNodeBase(
        string name,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, source, callerFile, callerMember)
    {
    }

    public abstract SdmmcBusWidth BusWidth { get; }
    public SdmmcMediaPolicy Media { get; init; } = SdmmcMediaPolicy.Auto;
    public bool Removable { get; init; } = true;
    public bool Supports1v8Signaling { get; init; } = false;

    protected override uint DefaultBounceSectorsForTransport =>
        Transport == TransportMode.Dma ? BlockFamily.DefaultBounceSectors : 0u;

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    protected abstract uint? IdmaMasterId { get; }

    protected override uint? TxDmaMasterId => Transport == TransportMode.Dma ? IdmaMasterId : null;
    protected override uint? RxDmaMasterId => Transport == TransportMode.Dma ? IdmaMasterId : null;
    protected override ushort TxDmaAlignBytes => 4;
    protected override ushort RxDmaAlignBytes => 4;
    protected override uint TxDmaMaxStepBytes => Max25BitSectorAlignedBytes;
    protected override uint RxDmaMaxStepBytes => Max25BitSectorAlignedBytes;

    public virtual IReadOnlyList<string> ExtraConfigSymbols =>
        Transport == TransportMode.Dma ? DmaExtraConfigSymbols : NonDmaExtraConfigSymbols;

    public static DriverSupport Support(
        DriverRef driver,
        uint maxDevices = 1,
        TransportMode transport = TransportMode.Dma,
        uint? bounceSectors = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "") =>
        BlockFamily.Support(
            driver,
            maxDevices,
            transport,
            bounceSectors,
            extraConfigSymbols: transport == TransportMode.Dma ? DmaExtraConfigSymbols : NonDmaExtraConfigSymbols,
            file: file,
            member: member);

    public static CIdent MapBusWidth(SdmmcBusWidth width) => width switch
    {
        SdmmcBusWidth.Width1Bit => new CIdent("OS_SDMMC_BUS_WIDTH_1B", "<nuttx/typed/backend/sdmmc.h>", 1UL, CIntKind.U8),
        SdmmcBusWidth.Width8Bit => new CIdent("OS_SDMMC_BUS_WIDTH_8B", "<nuttx/typed/backend/sdmmc.h>", 8UL, CIntKind.U8),
        _ => new CIdent("OS_SDMMC_BUS_WIDTH_4B", "<nuttx/typed/backend/sdmmc.h>", 4UL, CIntKind.U8)
    };

    public static CIdent MapMediaPolicy(SdmmcMediaPolicy policy) => policy switch
    {
        SdmmcMediaPolicy.SdOnly => new CIdent("OS_SDMMC_MEDIA_SD_ONLY", "<nuttx/typed/backend/sdmmc.h>", 1UL, CIntKind.U8),
        SdmmcMediaPolicy.EmmcOnly => new CIdent("OS_SDMMC_MEDIA_EMMC_ONLY", "<nuttx/typed/backend/sdmmc.h>", 2UL, CIntKind.U8),
        _ => new CIdent("OS_SDMMC_MEDIA_AUTO", "<nuttx/typed/backend/sdmmc.h>", 0UL, CIntKind.U8)
    };

    public override void Validate(ValidationContext ctx)
    {
        base.Validate(ctx);

        if (!Enum.IsDefined(BusWidth))
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"SDMMC slot '{Name}' BusWidth ({BusWidth}) is not a valid SdmmcBusWidth value (expected 1, 4, or 8).");
        }

        if (!Enum.IsDefined(Media))
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"SDMMC slot '{Name}' Media ({Media}) is not a valid SdmmcMediaPolicy value.");
        }

        if (Media == SdmmcMediaPolicy.SdOnly && BusWidth == SdmmcBusWidth.Width8Bit)
        {
            ctx.Error(Source, "OSCFG_TOPOLOGY",
                $"SDMMC slot '{Name}' configures SdmmcMediaPolicy.SdOnly with 8-bit bus width; physical SD cards only support 1-bit or 4-bit data buses.");
        }

        if (!Supports1v8Signaling && MaxHz > 0u)
        {
            if (Media == SdmmcMediaPolicy.SdOnly && MaxHz > MaxSd3v3HighSpeedHz)
            {
                ctx.Error(Source, "OSCFG_CLOCK_CONFLICT",
                    $"SDMMC slot '{Name}' MaxHz ({MaxHz} Hz) exceeds 3.3V SD High-Speed ceiling ({MaxSd3v3HighSpeedHz} Hz) without 1.8V signaling support.");
            }
            else if (MaxHz > MaxEmmc3v3HighSpeedHz)
            {
                ctx.Error(Source, "OSCFG_CLOCK_CONFLICT",
                    $"SDMMC slot '{Name}' MaxHz ({MaxHz} Hz) exceeds 3.3V SD/eMMC High-Speed ceiling ({MaxEmmc3v3HighSpeedHz} Hz) without 1.8V signaling support.");
            }
        }
    }
}
