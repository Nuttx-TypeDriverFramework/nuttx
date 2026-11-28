using System.Buffers.Binary;
using System.Globalization;
using System.Text;

namespace CSConfig.Hardware;

internal static class Crc32Ieee
{
    private const uint Polynomial = 0xEDB88320u;
    private static readonly uint[] Table = BuildTable();

    private static uint[] BuildTable()
    {
        var table = new uint[256];
        for (uint i = 0; i < 256; i++)
        {
            uint crc = i;
            for (int bit = 0; bit < 8; bit++)
                crc = (crc & 1u) != 0 ? (crc >> 1) ^ Polynomial : (crc >> 1);
            table[i] = crc;
        }
        return table;
    }

    public static uint Update(uint crc, ReadOnlySpan<byte> data)
    {
        uint c = crc;
        foreach (byte b in data)
            c = (c >> 8) ^ Table[(c ^ b) & 0xFFu];
        return c;
    }

    public static uint ComputeWithZeroedCrcSlot(ReadOnlySpan<byte> twoStageImage, int crcOffset = 16)
    {
        ReadOnlySpan<byte> zeros = [0, 0, 0, 0];
        uint crc = 0xFFFFFFFFu;
        crc = Update(crc, twoStageImage[..crcOffset]);
        crc = Update(crc, zeros);
        crc = Update(crc, twoStageImage[(crcOffset + 4)..]);
        return crc ^ 0xFFFFFFFFu;
    }
}

public static class TwoStageDtbWriter
{
    public const uint EarlyHeaderMagic = 0x5444534Fu;
    public const uint FormatVersion = 1u;
    public const uint EarlyHeaderSize = 224u;
    public const uint EarlyClockMaxBytes = 96u;
    public const uint EarlyConsoleMaxBytes = 64u;
    public const uint FlagEarlyClock = 1u << 0;
    public const uint FlagEarlyConsole = 1u << 1;
    public const int FingerprintSize = 32;

    private const uint FdtMagic = 0xd00dfeed;

    public static byte[] Write(IPlatform platform, ReadOnlySpan<byte> firmwareFingerprint)
    {
        ArgumentNullException.ThrowIfNull(platform);
        if (firmwareFingerprint.Length != FingerprintSize)
            throw new ArgumentException($"Firmware fingerprint must be exactly {FingerprintSize} bytes.", nameof(firmwareFingerprint));

        SourceRef boardSrc = platform.Source ?? new SourceRef(platform.BoardName, "BoardDefinition");
        SourceRef aliasSrc = new(boardSrc.File, nameof(BoardDefinition.Aliases));
        SourceRef chosenSrc = platform.Chosen.Source ?? new SourceRef(boardSrc.File, nameof(BoardDefinition.Chosen));
        SourceRef clockSrc = platform.Clock.Source ?? new SourceRef(boardSrc.File, nameof(BoardDefinition.Clock));

        IReadOnlyList<IProviderNode> sortedProviders = SortAndValidateProviders(platform.Providers, boardSrc);
        IReadOnlyList<IDeviceNode> sortedDevices = SortAndValidateDevices(platform.Devices, platform.BoardName, boardSrc);

        var devicesByName = new Dictionary<string, IDeviceNode>(StringComparer.Ordinal);
        foreach (var d in sortedDevices)
            devicesByName.Add(d.Name, d);

        var seenAliasProps = new HashSet<string>(StringComparer.Ordinal);
        foreach (var (alias, target) in platform.Aliases.OrderBy(kv => kv.Key, StringComparer.Ordinal))
        {
            if (string.IsNullOrEmpty(alias) ||
                alias.Contains('/') ||
                alias.Contains('\0') ||
                alias.Any(c => c is < '!' or > '~'))
            {
                throw new InvalidDataException(
                    $"{aliasSrc.File}:{aliasSrc.Member} OSCFG_TOPOLOGY: Alias name '{alias}' on board '{platform.BoardName}' must be non-empty printable ASCII without whitespace or '/'.");
            }

            string sanitizedAlias = SanitizePropertyName(alias);
            if (!seenAliasProps.Add(sanitizedAlias))
            {
                throw new InvalidDataException(
                    $"{aliasSrc.File}:{aliasSrc.Member} OSCFG_TOPOLOGY: Duplicate sanitized alias name '{sanitizedAlias}' on board '{platform.BoardName}'.");
            }

            if (string.IsNullOrWhiteSpace(target))
                throw new InvalidDataException($"{aliasSrc.File}:{aliasSrc.Member} OSCFG_TOPOLOGY: Alias '{alias}' on board '{platform.BoardName}' must target a non-empty device name.");

            if (!devicesByName.ContainsKey(target))
                throw new InvalidDataException($"{aliasSrc.File}:{aliasSrc.Member} OSCFG_TOPOLOGY: Alias '{alias}' points to missing device '{target}' on board '{platform.BoardName}'.");
        }

        IDeviceNode? consoleDevice = null;
        if (!string.IsNullOrWhiteSpace(platform.Chosen.Console))
        {
            if (!devicesByName.TryGetValue(platform.Chosen.Console, out consoleDevice))
                throw new InvalidDataException($"{chosenSrc.File}:{chosenSrc.Member} OSCFG_TOPOLOGY: Chosen console device '{platform.Chosen.Console}' was not found on board '{platform.BoardName}'.");
        }

        var providerPhandles = new Dictionary<string, uint>(StringComparer.Ordinal);
        uint nextPhandle = 1u;
        foreach (var provider in sortedProviders)
            providerPhandles.Add(provider.Symbol, nextPhandle++);

        var devicePhandles = new Dictionary<IDeviceNode, uint>(ReferenceEqualityComparer.Instance);
        foreach (var device in sortedDevices)
            devicePhandles.Add(device, nextPhandle++);

        byte[]? earlyClockBlob = platform.Clock.EncodeEarlyClockBlob(sortedDevices);
        if (earlyClockBlob is not null && earlyClockBlob.Length > EarlyClockMaxBytes)
        {
            throw new InvalidDataException(
                $"{clockSrc.File}:{clockSrc.Member} OSCFG_CONFIG_MISSING: Early clock blob ({earlyClockBlob.Length} bytes) exceeds {EarlyClockMaxBytes}-byte limit.");
        }

        byte[]? earlyConsoleBlob = consoleDevice?.EarlyConsoleBlob;
        if (earlyConsoleBlob is not null && earlyConsoleBlob.Length > EarlyConsoleMaxBytes)
        {
            SourceRef consoleSrc = consoleDevice?.Source ?? chosenSrc;
            throw new InvalidDataException(
                $"{consoleSrc.File}:{consoleSrc.Member} OSCFG_CONFIG_MISSING: Early console blob ({earlyConsoleBlob.Length} bytes) exceeds {EarlyConsoleMaxBytes}-byte limit.");
        }

        var dtb = new DtbWriter();
        dtb.BeginNode("");
        dtb.PropertyString("compatible", $"{platform.Chip.Architecture},{platform.Chip.Name}");
        dtb.PropertyString("board", platform.BoardName);
        dtb.PropertyString("part", platform.Chip.Name);
        dtb.PropertyString("architecture", platform.Chip.Architecture);
        dtb.PropertyU32("is-derived", platform.IsDerived ? 1u : 0u);
        dtb.PropertyU64("system-clock-hz", platform.Clock.SystemClockHz);
        if (platform.Clock.Config is { } clkCfg)
            EmitNamedCValue(dtb, "clock-config", clkCfg, devicePhandles, providerPhandles, clockSrc);

        if (platform.MemoryWindows.Count > 0)
        {
            dtb.BeginNode("memory-windows");
            dtb.PropertyU32("count", checked((uint)platform.MemoryWindows.Count));
            for (int i = 0; i < platform.MemoryWindows.Count; i++)
            {
                var w = platform.MemoryWindows[i];
                dtb.BeginNode("item-" + i.ToString(CultureInfo.InvariantCulture));
                dtb.PropertyString("name", w.Name);
                dtb.PropertyU64("cpu-base", w.CpuBase);
                dtb.PropertyU64("dma-base", w.DmaBase);
                dtb.PropertyU64("size", w.Size);
                dtb.PropertyU64("master-mask", w.MasterMask);
                dtb.PropertyU32("access", (uint)w.Access);
                dtb.PropertyU32("cache-policy", (uint)w.CachePolicy);
                dtb.PropertyU32("cache-line-bytes", w.CacheLineBytes);
                dtb.EndNode();
            }
            dtb.EndNode();
        }

        dtb.BeginNode("chosen");
        if (consoleDevice != null)
        {
            dtb.PropertyString("console", consoleDevice.Name);
            dtb.PropertyU32("console-phandle", devicePhandles[consoleDevice]);
        }
        dtb.EndNode();

        dtb.BeginNode("aliases");
        foreach (var (alias, target) in platform.Aliases.OrderBy(kv => kv.Key, StringComparer.Ordinal))
            dtb.PropertyString(alias, target);
        dtb.EndNode();

        dtb.BeginNode("providers");
        dtb.PropertyU32("count", checked((uint)sortedProviders.Count));
        foreach (var provider in sortedProviders)
        {
            dtb.BeginNode(provider.Symbol);
            dtb.PropertyU32("phandle", providerPhandles[provider.Symbol]);
            dtb.PropertyString("symbol", provider.Symbol);
            dtb.PropertyString("resource-kind", FormatResourceKind(provider.Kind, boardSrc));
            dtb.PropertyU32("kind", (uint)provider.Kind);
            dtb.EndNode();
        }
        dtb.EndNode();

        dtb.BeginNode("devices");
        dtb.PropertyU32("count", checked((uint)sortedDevices.Count));
        foreach (var device in sortedDevices)
        {
            dtb.BeginNode(device.Name);
            dtb.PropertyU32("phandle", devicePhandles[device]);
            dtb.PropertyString("compatible", device.Driver.Compatible);
            dtb.PropertyString("family", device.Family.Name);
            dtb.PropertyString("driver-symbol", device.Driver.Symbol);
            dtb.PropertyU32("init-level", (uint)device.Level);
            if (device.Parent is { } parent)
                dtb.PropertyU32("parent", devicePhandles[parent]);

            var resources = device.Resources?.ToArray() ?? [];
            dtb.BeginNode("resources");
            dtb.PropertyU32("count", checked((uint)resources.Length));
            for (int i = 0; i < resources.Length; i++)
            {
                var res = resources[i];
                if (res.Provider is null || !providerPhandles.TryGetValue(res.Provider.Symbol, out uint provPhandle))
                {
                    throw new InvalidDataException(
                        $"{device.Source.File}:{device.Source.Member} OSCFG_TOPOLOGY: Device '{device.Name}' resource[{i}] references unknown provider '{res.Provider?.Symbol ?? "<null>"}'.");
                }

                dtb.BeginNode("item-" + i.ToString(CultureInfo.InvariantCulture));
                dtb.PropertyU32("provider", provPhandle);
                dtb.PropertyU32("kind", (uint)res.Provider.Kind);
                EmitNamedCValue(dtb, "config", res.Config, devicePhandles, providerPhandles, device.Source);
                dtb.EndNode();
            }
            dtb.EndNode();

            EmitNamedCValue(dtb, "family-config", device.FamilyConfig, devicePhandles, providerPhandles, device.Source);
            EmitNamedCValue(dtb, "hw-config", device.HwConfig, devicePhandles, providerPhandles, device.Source);
            dtb.EndNode();
        }
        dtb.EndNode();

        dtb.EndNode();

        byte[] fdtBytes = dtb.Finish();
        return WrapRawFdt(
            fdtBytes,
            firmwareFingerprint,
            earlyClockBlob is null ? ReadOnlySpan<byte>.Empty : earlyClockBlob,
            earlyConsoleBlob is null ? ReadOnlySpan<byte>.Empty : earlyConsoleBlob);
    }

    public static byte[] WrapRawFdt(
        ReadOnlySpan<byte> fdtBytes,
        ReadOnlySpan<byte> firmwareFingerprint,
        ReadOnlySpan<byte> earlyClockBlob = default,
        ReadOnlySpan<byte> earlyConsoleBlob = default)
    {
        if (firmwareFingerprint.Length != FingerprintSize)
            throw new ArgumentException($"Firmware fingerprint must be exactly {FingerprintSize} bytes.", nameof(firmwareFingerprint));
        if (fdtBytes.Length < 40 || BinaryPrimitives.ReadUInt32BigEndian(fdtBytes[..4]) != FdtMagic)
            throw new InvalidDataException("dtb:WrapRawFdt OSCFG_CONFIG_MISSING: Inner FDT must begin with valid 0xd00dfeed big-endian magic.");
        if (BinaryPrimitives.ReadUInt32BigEndian(fdtBytes[4..8]) != (uint)fdtBytes.Length)
            throw new InvalidDataException("dtb:WrapRawFdt OSCFG_CONFIG_MISSING: Inner FDT totalSize must match payload length.");
        if (earlyClockBlob.Length > EarlyClockMaxBytes)
            throw new InvalidDataException($"dtb:WrapRawFdt OSCFG_CONFIG_MISSING: Early clock blob ({earlyClockBlob.Length} bytes) exceeds {EarlyClockMaxBytes}-byte limit.");
        if (earlyConsoleBlob.Length > EarlyConsoleMaxBytes)
            throw new InvalidDataException($"dtb:WrapRawFdt OSCFG_CONFIG_MISSING: Early console blob ({earlyConsoleBlob.Length} bytes) exceeds {EarlyConsoleMaxBytes}-byte limit.");

        uint fdtSize = checked((uint)fdtBytes.Length);
        uint totalSize = checked(EarlyHeaderSize + fdtSize);
        uint flags = 0u;
        if (!earlyClockBlob.IsEmpty)
            flags |= FlagEarlyClock;
        if (!earlyConsoleBlob.IsEmpty)
            flags |= FlagEarlyConsole;

        byte[] output = new byte[checked((int)totalSize)];
        Span<byte> hdr = output.AsSpan(0, (int)EarlyHeaderSize);

        BinaryPrimitives.WriteUInt32LittleEndian(hdr[0x00..0x04], EarlyHeaderMagic);
        BinaryPrimitives.WriteUInt32LittleEndian(hdr[0x04..0x08], FormatVersion);
        BinaryPrimitives.WriteUInt32LittleEndian(hdr[0x08..0x0C], EarlyHeaderSize);
        BinaryPrimitives.WriteUInt32LittleEndian(hdr[0x0C..0x10], totalSize);
        BinaryPrimitives.WriteUInt32LittleEndian(hdr[0x10..0x14], 0u);
        BinaryPrimitives.WriteUInt32LittleEndian(hdr[0x14..0x18], EarlyHeaderSize);
        BinaryPrimitives.WriteUInt32LittleEndian(hdr[0x18..0x1C], fdtSize);
        BinaryPrimitives.WriteUInt32LittleEndian(hdr[0x1C..0x20], flags);
        firmwareFingerprint.CopyTo(hdr[0x20..0x40]);
        if (!earlyClockBlob.IsEmpty)
            earlyClockBlob.CopyTo(hdr[0x40..0xA0]);
        if (!earlyConsoleBlob.IsEmpty)
            earlyConsoleBlob.CopyTo(hdr[0xA0..0xE0]);

        fdtBytes.CopyTo(output.AsSpan((int)EarlyHeaderSize));

        uint crc = Crc32Ieee.ComputeWithZeroedCrcSlot(output);
        BinaryPrimitives.WriteUInt32LittleEndian(output.AsSpan(0x10, 4), crc);
        return output;
    }

    private static IReadOnlyList<IProviderNode> SortAndValidateProviders(IReadOnlyList<IProviderNode> providers, SourceRef boardSrc)
    {
        var seen = new HashSet<string>(StringComparer.Ordinal);
        var list = new List<IProviderNode>(providers.Count);
        foreach (var provider in providers)
        {
            if (string.IsNullOrEmpty(provider.Symbol) ||
                provider.Symbol.Contains('/') ||
                provider.Symbol.Contains('\0'))
            {
                throw new InvalidDataException($"{boardSrc.File}:{nameof(IChip.Providers)} OSCFG_TOPOLOGY: Provider symbol '{provider.Symbol}' is invalid for FDT node naming.");
            }
            if (!seen.Add(provider.Symbol))
                throw new InvalidDataException($"{boardSrc.File}:{nameof(IChip.Providers)} OSCFG_TOPOLOGY: Duplicate provider symbol '{provider.Symbol}'.");
            list.Add(provider);
        }

        list.Sort((a, b) => StringComparer.Ordinal.Compare(a.Symbol, b.Symbol));
        return list;
    }

    private static IReadOnlyList<IDeviceNode> SortAndValidateDevices(IReadOnlyList<IDeviceNode> devices, string boardName, SourceRef boardSrc)
    {
        var seenNames = new HashSet<string>(StringComparer.Ordinal);
        var nodeSet = new HashSet<IDeviceNode>(ReferenceEqualityComparer.Instance);

        foreach (var d in devices)
        {
            if (!IsValidCIdentifier(d.Name))
                throw new InvalidDataException($"{d.Source.File}:{d.Source.Member} OSCFG_TOPOLOGY: Device name '{d.Name}' on board '{boardName}' must be a valid C identifier.");
            if (!seenNames.Add(d.Name))
                throw new InvalidDataException($"{d.Source.File}:{d.Source.Member} OSCFG_TOPOLOGY: Duplicate device name '{d.Name}' on board '{boardName}'.");
            if (!nodeSet.Add(d))
                throw new InvalidDataException($"{d.Source.File}:{d.Source.Member} OSCFG_TOPOLOGY: Duplicate device node reference '{d.Name}' on board '{boardName}'.");
        }

        var children = new Dictionary<IDeviceNode, List<IDeviceNode>>(ReferenceEqualityComparer.Instance);
        var inDegree = new Dictionary<IDeviceNode, int>(ReferenceEqualityComparer.Instance);
        var indexOf = new Dictionary<IDeviceNode, int>(ReferenceEqualityComparer.Instance);

        for (int i = 0; i < devices.Count; i++)
        {
            var d = devices[i];
            children[d] = [];
            inDegree[d] = 0;
            indexOf[d] = i;
        }

        foreach (var d in devices)
        {
            if (d.Parent is null)
                continue;
            if (ReferenceEquals(d.Parent, d))
                throw new InvalidDataException($"{d.Source.File}:{d.Source.Member} OSCFG_TOPOLOGY: Device '{d.Name}' cannot be its own parent.");
            if (!nodeSet.Contains(d.Parent))
                throw new InvalidDataException($"{d.Source.File}:{d.Source.Member} OSCFG_TOPOLOGY: Device '{d.Name}' references missing parent '{d.Parent.Name}' on board '{boardName}'.");

            children[d.Parent].Add(d);
            inDegree[d] = inDegree[d] + 1;
        }

        var ready = new SortedSet<(int Level, string Name, int Index)>(DeviceOrderComparer.Instance);
        for (int i = 0; i < devices.Count; i++)
        {
            if (inDegree[devices[i]] == 0)
                ready.Add(((int)devices[i].Level, devices[i].Name, i));
        }

        var ordered = new List<IDeviceNode>(devices.Count);
        while (ready.Count > 0)
        {
            var min = ready.Min;
            ready.Remove(min);
            var node = devices[min.Index];
            ordered.Add(node);

            foreach (var child in children[node])
            {
                int next = inDegree[child] - 1;
                inDegree[child] = next;
                if (next == 0)
                    ready.Add(((int)child.Level, child.Name, indexOf[child]));
            }
        }

        if (ordered.Count < devices.Count)
        {
            var orderedSet = new HashSet<IDeviceNode>(ordered, ReferenceEqualityComparer.Instance);
            var cycleDevices = devices.Where(d => !orderedSet.Contains(d)).ToArray();
            var cycleSrc = cycleDevices.Length > 0 ? cycleDevices[0].Source : boardSrc;
            var cycleNames = cycleDevices
                .Select(d => d.Name)
                .OrderBy(n => n, StringComparer.Ordinal);
            throw new InvalidDataException(
                $"{cycleSrc.File}:{cycleSrc.Member} OSCFG_TOPOLOGY: Cycle detected in device parent hierarchy involving: {string.Join(", ", cycleNames)}.");
        }

        return ordered;
    }

    private sealed class DeviceOrderComparer : IComparer<(int Level, string Name, int Index)>
    {
        public static DeviceOrderComparer Instance { get; } = new();

        public int Compare((int Level, string Name, int Index) x, (int Level, string Name, int Index) y)
        {
            int cmp = x.Level.CompareTo(y.Level);
            if (cmp != 0)
                return cmp;
            cmp = StringComparer.Ordinal.Compare(x.Name, y.Name);
            if (cmp != 0)
                return cmp;
            return x.Index.CompareTo(y.Index);
        }
    }

    private static void EmitNamedCValue(
        DtbWriter dtb,
        string name,
        CValue value,
        IReadOnlyDictionary<IDeviceNode, uint> devicePhandles,
        IReadOnlyDictionary<string, uint> providerPhandles,
        SourceRef ownerSource)
    {
        string propName = SanitizePropertyName(name);
        switch (value)
        {
            case CInt i:
                ValidateCIntRange(i.Value, i.Kind, ownerSource);
                if (Is64Bit(i.Kind))
                    dtb.PropertyU64(propName, i.Value);
                else
                    dtb.PropertyU32(propName, unchecked((uint)i.Value));
                break;

            case CBool b:
                dtb.PropertyU32(propName, b.Value ? 1u : 0u);
                break;

            case CStr s:
                dtb.PropertyString(propName, s.Value);
                break;

            case CIdent id:
                if (!IsValidCIdentifier(id.Name))
                    throw new InvalidDataException($"{ownerSource.File}:{ownerSource.Member} OSCFG_CONFIG_MISSING: Invalid C identifier '{id.Name}' for property '{name}'.");
                if (id.NumericValue is ulong num)
                {
                    ValidateCIntRange(num, id.NumericKind, ownerSource);
                    if (Is64Bit(id.NumericKind))
                        dtb.PropertyU64(propName, num);
                    else
                        dtb.PropertyU32(propName, unchecked((uint)num));
                }
                else
                {
                    dtb.PropertyString(propName, id.Name);
                }
                break;

            case CNull:
                dtb.PropertyEmpty(propName);
                break;

            case CRefNode rn:
                if (!devicePhandles.TryGetValue(rn.Node, out uint nodePhandle))
                {
                    throw new InvalidDataException(
                        $"{ownerSource.File}:{ownerSource.Member} OSCFG_TOPOLOGY: CRefNode references unknown device '{rn.Node.Name}'.");
                }
                dtb.PropertyU32(propName, nodePhandle);
                break;

            case CRefProvider rp:
                if (!providerPhandles.TryGetValue(rp.Provider.Symbol, out uint provPhandle))
                {
                    throw new InvalidDataException(
                        $"{ownerSource.File}:{ownerSource.Member} OSCFG_TOPOLOGY: CRefProvider references unknown provider '{rp.Provider.Symbol}'.");
                }
                dtb.PropertyU32(propName, provPhandle);
                break;

            case CRefStorage rs:
                dtb.BeginNode(propName);
                dtb.PropertyString("storage-name", rs.Storage.Name);
                dtb.PropertyU32("bytes", rs.Storage.Bytes);
                dtb.PropertyU32("align", rs.Storage.Align);
                if (!string.IsNullOrWhiteSpace(rs.Storage.MemoryDomain))
                    dtb.PropertyString("memory-domain", rs.Storage.MemoryDomain.Trim());
                dtb.EndNode();
                break;

            case CStruct st:
                dtb.BeginNode(propName);
                var seenFields = new HashSet<string>(StringComparer.Ordinal);
                foreach (var field in st.Fields)
                {
                    if (!IsValidCIdentifier(field.Name))
                        throw new InvalidDataException($"{ownerSource.File}:{ownerSource.Member} OSCFG_CONFIG_MISSING: Invalid C field identifier '{field.Name}' in struct '{st.Type.Name}'.");
                    string fieldProp = SanitizePropertyName(field.Name);
                    if (!seenFields.Add(fieldProp))
                        throw new InvalidDataException($"{ownerSource.File}:{ownerSource.Member} OSCFG_CONFIG_MISSING: Duplicate field '{fieldProp}' in struct '{st.Type.Name}'.");
                    EmitNamedCValue(dtb, field.Name, field.Value, devicePhandles, providerPhandles, ownerSource);
                }
                dtb.EndNode();
                break;

            case CArray arr:
                if (arr.Items.Count == 0)
                    throw new InvalidDataException($"{ownerSource.File}:{ownerSource.Member} OSCFG_CONFIG_MISSING: Empty CArray for property '{name}' is forbidden in ISO C11.");
                dtb.BeginNode(propName);
                dtb.PropertyU32("count", checked((uint)arr.Items.Count));
                for (int i = 0; i < arr.Items.Count; i++)
                {
                    string itemName = "item-" + i.ToString(CultureInfo.InvariantCulture);
                    var item = arr.Items[i];
                    if (item is CStruct or CArray or CRefStorage)
                    {
                        EmitNamedCValue(dtb, itemName, item, devicePhandles, providerPhandles, ownerSource);
                    }
                    else
                    {
                        dtb.BeginNode(itemName);
                        EmitNamedCValue(dtb, "value", item, devicePhandles, providerPhandles, ownerSource);
                        dtb.EndNode();
                    }
                }
                dtb.EndNode();
                break;

            default:
                throw new InvalidDataException($"{ownerSource.File}:{ownerSource.Member} OSCFG_CONFIG_MISSING: Unsupported CValue subtype '{value.GetType().Name}'.");
        }
    }

    private static string FormatResourceKind(ResourceKind kind, SourceRef ownerSource) => kind switch
    {
        ResourceKind.Clock => "clock",
        ResourceKind.Pin => "pin",
        ResourceKind.Irq => "irq",
        ResourceKind.Dma => "dma",
        _ => throw new InvalidDataException($"{ownerSource.File}:{ownerSource.Member} OSCFG_TOPOLOGY: Unsupported ResourceKind '{kind}'.")
    };

    private static bool Is64Bit(CIntKind kind) =>
        kind is CIntKind.U64 or CIntKind.I64 or CIntKind.Hex64 or CIntKind.Size or CIntKind.UIntPtr;

    private static void ValidateCIntRange(ulong val, CIntKind kind, SourceRef ownerSource)
    {
        switch (kind)
        {
            case CIntKind.U8:
                if (val > byte.MaxValue)
                    throw new InvalidDataException($"{ownerSource.File}:{ownerSource.Member} OSCFG_CONFIG_MISSING: CInt value {val} exceeds U8 range [0, {byte.MaxValue}].");
                break;
            case CIntKind.U16:
                if (val > ushort.MaxValue)
                    throw new InvalidDataException($"{ownerSource.File}:{ownerSource.Member} OSCFG_CONFIG_MISSING: CInt value {val} exceeds U16 range [0, {ushort.MaxValue}].");
                break;
            case CIntKind.U32:
                if (val > uint.MaxValue)
                    throw new InvalidDataException($"{ownerSource.File}:{ownerSource.Member} OSCFG_CONFIG_MISSING: CInt value {val} exceeds U32 range [0, {uint.MaxValue}].");
                break;
            case CIntKind.Hex32:
                if (val > uint.MaxValue)
                    throw new InvalidDataException($"{ownerSource.File}:{ownerSource.Member} OSCFG_CONFIG_MISSING: CInt value 0x{val:x} exceeds Hex32 range.");
                break;
            case CIntKind.I8:
            {
                long s = unchecked((long)val);
                if (s < sbyte.MinValue || s > sbyte.MaxValue)
                    throw new InvalidDataException($"{ownerSource.File}:{ownerSource.Member} OSCFG_CONFIG_MISSING: CInt value {s} exceeds I8 range [{sbyte.MinValue}, {sbyte.MaxValue}].");
                break;
            }
            case CIntKind.I16:
            {
                long s = unchecked((long)val);
                if (s < short.MinValue || s > short.MaxValue)
                    throw new InvalidDataException($"{ownerSource.File}:{ownerSource.Member} OSCFG_CONFIG_MISSING: CInt value {s} exceeds I16 range [{short.MinValue}, {short.MaxValue}].");
                break;
            }
            case CIntKind.I32:
            {
                long s = unchecked((long)val);
                if (s < int.MinValue || s > int.MaxValue)
                    throw new InvalidDataException($"{ownerSource.File}:{ownerSource.Member} OSCFG_CONFIG_MISSING: CInt value {s} exceeds I32 range [{int.MinValue}, {int.MaxValue}].");
                break;
            }
            case CIntKind.U64:
            case CIntKind.I64:
            case CIntKind.Size:
            case CIntKind.UIntPtr:
            case CIntKind.Hex64:
                break;
            default:
                throw new InvalidDataException($"{ownerSource.File}:{ownerSource.Member} OSCFG_CONFIG_MISSING: Unsupported CIntKind '{kind}'.");
        }
    }

    private static string SanitizePropertyName(string raw)
    {
        var sb = new StringBuilder(raw.Length);
        foreach (char c in raw)
        {
            if (c is >= '!' and <= '~' && c != '/')
                sb.Append(c);
            else
                sb.Append('-');
        }
        return sb.Length > 0 ? sb.ToString() : "prop";
    }

    private static bool IsValidCIdentifier(string? name)
    {
        if (string.IsNullOrEmpty(name))
            return false;
        if (!(char.IsAsciiLetter(name[0]) || name[0] == '_'))
            return false;
        for (int i = 1; i < name.Length; i++)
        {
            if (!(char.IsAsciiLetterOrDigit(name[i]) || name[i] == '_'))
                return false;
        }
        return true;
    }
}
