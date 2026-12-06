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

    public static uint ComputeWithZeroedSlot(ReadOnlySpan<byte> image, int slotOffset)
    {
        ReadOnlySpan<byte> zeros = [0, 0, 0, 0];
        uint crc = 0xFFFFFFFFu;
        crc = Update(crc, image[..slotOffset]);
        crc = Update(crc, zeros);
        crc = Update(crc, image[(slotOffset + 4)..]);
        return crc ^ 0xFFFFFFFFu;
    }
}

public static class PlatformDtbWriter
{
    public const uint FdtMagic = 0xd00dfeed;
    public const uint FormatVersion = 2u;
    public const int FingerprintSize = 32;

    private const uint FdtBeginNode = 1u;
    private const uint FdtEndNode = 2u;
    private const uint FdtProp = 3u;
    private const uint FdtNop = 4u;
    private const uint FdtEnd = 9u;

    public static byte[] Write(IPlatform platform, ReadOnlySpan<byte> firmwareFingerprint)
    {
        ArgumentNullException.ThrowIfNull(platform);
        if (firmwareFingerprint.Length != FingerprintSize)
            throw new ArgumentException($"Firmware fingerprint must be exactly {FingerprintSize} bytes.", nameof(firmwareFingerprint));

        var compileCtx = new ValidationContext();
        platform.Chip.CompileBoardDevices(platform, compileCtx);
        compileCtx.ThrowIfErrors();

        SourceRef boardSrc = platform.Source ?? new SourceRef(platform.BoardName, "BoardDefinition");
        SourceRef aliasSrc = new(boardSrc.File, nameof(BoardDefinition.Aliases));
        SourceRef chosenSrc = platform.Chosen.Source ?? new SourceRef(boardSrc.File, nameof(BoardDefinition.Chosen));

        IReadOnlyList<IProviderNode> sortedProviders = SortAndValidateProviders(platform.Providers, boardSrc);
        IReadOnlyList<IDeviceNode> sortedDevices = SortAndValidateDevices(platform.Devices, platform.BoardName, boardSrc);

        var devicesByName = new Dictionary<string, IDeviceNode>(StringComparer.Ordinal);
        foreach (var d in sortedDevices)
            devicesByName.Add(d.Name, d);

        var seenRawAliases = new HashSet<string>(StringComparer.Ordinal);
        var seenAliasProps = new HashSet<string>(StringComparer.Ordinal);
        var validatedAliases = new List<AliasEntry>(platform.Aliases.Count);
        foreach (var entry in platform.Aliases)
        {
            if (entry is null)
            {
                throw new InvalidDataException(
                    $"{aliasSrc.File}:{aliasSrc.Member} OSCFG_TOPOLOGY: Alias entry on board '{platform.BoardName}' must not be null.");
            }

            string alias = entry.Name;
            string target = entry.Target;

            if (string.IsNullOrEmpty(alias) ||
                alias.Contains('/') ||
                alias.Contains('\0') ||
                alias.Any(c => c is < '!' or > '~'))
            {
                throw new InvalidDataException(
                    $"{aliasSrc.File}:{aliasSrc.Member} OSCFG_TOPOLOGY: Alias name '{alias}' on board '{platform.BoardName}' must be non-empty printable ASCII without whitespace or '/'.");
            }

            if (!seenRawAliases.Add(alias))
            {
                throw new InvalidDataException(
                    $"{aliasSrc.File}:{aliasSrc.Member} OSCFG_TOPOLOGY: Duplicate alias '{alias}' on board '{platform.BoardName}'.");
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

            validatedAliases.Add(entry);
        }

        validatedAliases.Sort((a, b) => StringComparer.Ordinal.Compare(a.Name, b.Name));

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

        var dtb = new DtbWriter();
        dtb.BeginNode("");
        dtb.PropertyU32("format-version", FormatVersion);
        dtb.PropertyU32("crc32", 0u);
        dtb.Property("firmware-fingerprint", firmwareFingerprint);
        dtb.PropertyString("compatible", $"{platform.Chip.Architecture},{platform.Chip.Name}");
        dtb.PropertyString("board", platform.BoardName);
        dtb.PropertyString("part", platform.Chip.Name);
        dtb.PropertyString("architecture", platform.Chip.Architecture);
        dtb.PropertyU32("is-derived", platform.IsDerived ? 1u : 0u);

        if (platform.MemoryWindows.Count > 0)
        {
            const uint validAccessMask = (uint)MemoryAccess.ReadWriteExecute;
            dtb.BeginNode("memory-windows");
            dtb.PropertyU32("count", checked((uint)platform.MemoryWindows.Count));
            for (int i = 0; i < platform.MemoryWindows.Count; i++)
            {
                var w = platform.MemoryWindows[i];
                uint accessBits = (uint)w.Access;
                if (w.Access == MemoryAccess.None || (accessBits & ~validAccessMask) != 0u)
                {
                    throw new InvalidDataException(
                        $"{boardSrc.File}:{nameof(IPlatform.MemoryWindows)} OSCFG_DMA_DOMAIN: Memory window '{w.Name}' has invalid MemoryAccess flags (0x{accessBits:X}).");
                }
                dtb.BeginNode("item-" + i.ToString(CultureInfo.InvariantCulture));
                dtb.PropertyString("name", w.Name);
                dtb.PropertyU64("cpu-base", w.CpuBase);
                dtb.PropertyU64("dma-base", w.DmaBase);
                dtb.PropertyU64("size", w.Size);
                dtb.PropertyU64("master-mask", w.MasterMask);
                dtb.PropertyU32("access", accessBits);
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
        foreach (var entry in validatedAliases)
            dtb.PropertyString(entry.Name, entry.Target);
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
        StampRootCrc32(fdtBytes);
        return fdtBytes;
    }

    public static void StampRootCrc32(Span<byte> fdtBytes)
    {
        if (!TryFindRootPropertyValueOffset(fdtBytes, "crc32", out int crcOffset, out int crcLen) || crcLen != 4)
            throw new InvalidDataException("dtb:StampRootCrc32 OSCFG_CONFIG_MISSING: Standard FDT root node is missing 4-byte 'crc32' property.");

        uint crc = Crc32Ieee.ComputeWithZeroedSlot(fdtBytes, crcOffset);
        BinaryPrimitives.WriteUInt32BigEndian(fdtBytes.Slice(crcOffset, 4), crc);
    }

    public static uint ComputeFdtCrc32(ReadOnlySpan<byte> fdtBytes, int crcValueOffset) =>
        Crc32Ieee.ComputeWithZeroedSlot(fdtBytes, crcValueOffset);

    internal static bool TryFindRootPropertyValueOffset(
        ReadOnlySpan<byte> fdtBytes,
        string propertyName,
        out int valueOffset,
        out int valueLength)
    {
        valueOffset = -1;
        valueLength = 0;

        if (fdtBytes.Length < 40 || BinaryPrimitives.ReadUInt32BigEndian(fdtBytes[0..4]) != FdtMagic)
            return false;

        uint totalSize = BinaryPrimitives.ReadUInt32BigEndian(fdtBytes[4..8]);
        uint offDtStruct = BinaryPrimitives.ReadUInt32BigEndian(fdtBytes[8..12]);
        uint offDtStrings = BinaryPrimitives.ReadUInt32BigEndian(fdtBytes[12..16]);
        uint sizeDtStrings = BinaryPrimitives.ReadUInt32BigEndian(fdtBytes[32..36]);
        uint sizeDtStruct = BinaryPrimitives.ReadUInt32BigEndian(fdtBytes[36..40]);

        if (totalSize < 40 || totalSize > (uint)fdtBytes.Length ||
            offDtStruct < 40 || (offDtStruct & 3u) != 0u || (sizeDtStruct & 3u) != 0u ||
            (ulong)offDtStruct + sizeDtStruct > totalSize ||
            offDtStrings < 40 || (ulong)offDtStrings + sizeDtStrings > totalSize)
        {
            return false;
        }

        ReadOnlySpan<byte> structBlk = fdtBytes.Slice((int)offDtStruct, (int)sizeDtStruct);
        ReadOnlySpan<byte> stringsBlk = fdtBytes.Slice((int)offDtStrings, (int)sizeDtStrings);
        byte[] targetAscii = Encoding.ASCII.GetBytes(propertyName);

        int pos = 0;
        int depth = 0;
        while (pos + 4 <= structBlk.Length)
        {
            uint token = BinaryPrimitives.ReadUInt32BigEndian(structBlk.Slice(pos, 4));
            pos += 4;
            switch (token)
            {
                case FdtBeginNode:
                {
                    int nul = structBlk[pos..].IndexOf((byte)0);
                    if (nul < 0)
                        return false;
                    long next = ((long)pos + nul + 1L + 3L) & ~3L;
                    if (next > structBlk.Length)
                        return false;
                    pos = (int)next;
                    depth++;
                    break;
                }

                case FdtEndNode:
                    if (depth <= 0)
                        return false;
                    depth--;
                    if (depth == 0)
                        return false;
                    break;

                case FdtProp:
                {
                    if (depth <= 0 || pos + 8 > structBlk.Length)
                        return false;
                    uint len = BinaryPrimitives.ReadUInt32BigEndian(structBlk.Slice(pos, 4));
                    uint nameOff = BinaryPrimitives.ReadUInt32BigEndian(structBlk.Slice(pos + 4, 4));
                    pos += 8;
                    if ((ulong)pos + len > (ulong)structBlk.Length || nameOff >= (uint)stringsBlk.Length)
                        return false;

                    if (depth == 1)
                    {
                        ReadOnlySpan<byte> s = stringsBlk[(int)nameOff..];
                        int sNul = s.IndexOf((byte)0);
                        if (sNul == targetAscii.Length && s[..sNul].SequenceEqual(targetAscii))
                        {
                            valueOffset = (int)offDtStruct + pos;
                            valueLength = (int)len;
                            return true;
                        }
                    }

                    long next = ((long)pos + len + 3L) & ~3L;
                    if (next > structBlk.Length)
                        return false;
                    pos = (int)next;
                    break;
                }

                case FdtNop:
                    break;

                case FdtEnd:
                    return false;

                default:
                    return false;
            }
        }

        return false;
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

    public static IReadOnlyList<IDeviceNode> CollectReferencedDevices(IDeviceNode device)
    {
        ArgumentNullException.ThrowIfNull(device);
        var refs = new List<IDeviceNode>();
        var seen = new HashSet<IDeviceNode>(ReferenceEqualityComparer.Instance);

        void Walk(CValue? value)
        {
            switch (value)
            {
                case null:
                    return;
                case CRefNode rn:
                    if (rn.Node is not null && seen.Add(rn.Node))
                        refs.Add(rn.Node);
                    return;
                case CStruct st:
                    foreach (var field in st.Fields)
                        Walk(field.Value);
                    return;
                case CArray arr:
                    foreach (var item in arr.Items)
                        Walk(item);
                    return;
            }
        }

        if (device.Resources is not null)
        {
            foreach (var res in device.Resources)
            {
                if (res is not null)
                    Walk(res.Config);
            }
        }

        Walk(device.FamilyConfig);
        Walk(device.HwConfig);
        return refs;
    }

    public static IReadOnlyList<IDeviceNode> OrderDevices(
        IEnumerable<IDeviceNode> rawDevices,
        out IReadOnlyList<IDeviceNode> cyclicDevices)
    {
        ArgumentNullException.ThrowIfNull(rawDevices);
        IReadOnlyList<IDeviceNode> devices = rawDevices as IReadOnlyList<IDeviceNode> ?? rawDevices.ToArray();
        int count = devices.Count;
        if (count == 0)
        {
            cyclicDevices = [];
            return devices;
        }

        var firstIndexByNode = new Dictionary<IDeviceNode, int>(ReferenceEqualityComparer.Instance);
        for (int i = 0; i < count; i++)
            firstIndexByNode.TryAdd(devices[i], i);

        var dependents = new List<int>[count];
        var inDegree = new int[count];
        for (int i = 0; i < count; i++)
            dependents[i] = [];

        var addedPrereqs = new HashSet<int>();
        for (int i = 0; i < count; i++)
        {
            addedPrereqs.Clear();
            var d = devices[i];

            void AddPrereq(IDeviceNode? dep)
            {
                if (dep is null)
                    return;
                if (firstIndexByNode.TryGetValue(dep, out int depIdx) && addedPrereqs.Add(depIdx))
                {
                    dependents[depIdx].Add(i);
                    inDegree[i]++;
                }
            }

            AddPrereq(d.Parent);
            foreach (var refDev in CollectReferencedDevices(d))
                AddPrereq(refDev);
        }

        var ready = new SortedSet<(int Level, string Name, int Index)>(DeviceOrderComparer.Instance);
        var visited = new bool[count];
        for (int i = 0; i < count; i++)
        {
            if (inDegree[i] == 0)
                ready.Add(((int)devices[i].Level, devices[i].Name ?? string.Empty, i));
        }

        var ordered = new List<IDeviceNode>(count);
        while (ready.Count > 0)
        {
            var min = ready.Min;
            ready.Remove(min);
            visited[min.Index] = true;
            ordered.Add(devices[min.Index]);

            foreach (int depConsumer in dependents[min.Index])
            {
                int next = --inDegree[depConsumer];
                if (next == 0)
                    ready.Add(((int)devices[depConsumer].Level, devices[depConsumer].Name ?? string.Empty, depConsumer));
            }
        }

        if (ordered.Count < count)
        {
            var rem = new List<(int Level, string Name, int Index)>(count - ordered.Count);
            for (int i = 0; i < count; i++)
            {
                if (!visited[i])
                    rem.Add(((int)devices[i].Level, devices[i].Name ?? string.Empty, i));
            }
            rem.Sort(DeviceOrderComparer.Instance);
            var cycles = new List<IDeviceNode>(rem.Count);
            foreach (var item in rem)
            {
                var node = devices[item.Index];
                cycles.Add(node);
                ordered.Add(node);
            }
            cyclicDevices = cycles;
            return ordered;
        }

        cyclicDevices = [];
        return ordered;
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

        foreach (var d in devices)
        {
            if (d.Parent is { } parent)
            {
                if (ReferenceEquals(parent, d))
                    throw new InvalidDataException($"{d.Source.File}:{d.Source.Member} OSCFG_TOPOLOGY: Device '{d.Name}' cannot be its own parent.");
                if (!nodeSet.Contains(parent))
                    throw new InvalidDataException($"{d.Source.File}:{d.Source.Member} OSCFG_TOPOLOGY: Device '{d.Name}' references missing parent '{parent.Name}' on board '{boardName}'.");
            }

            foreach (var refDev in CollectReferencedDevices(d))
            {
                if (ReferenceEquals(refDev, d))
                    throw new InvalidDataException($"{d.Source.File}:{d.Source.Member} OSCFG_TOPOLOGY: Device '{d.Name}' cannot reference itself via CRefNode.");
                if (!nodeSet.Contains(refDev))
                    throw new InvalidDataException($"{d.Source.File}:{d.Source.Member} OSCFG_TOPOLOGY: Device '{d.Name}' CRefNode references unknown device '{refDev.Name}' on board '{boardName}'.");
            }
        }

        IReadOnlyList<IDeviceNode> ordered = OrderDevices(devices, out IReadOnlyList<IDeviceNode> cycleDevices);
        if (cycleDevices.Count > 0)
        {
            var cycleSrc = cycleDevices[0].Source ?? boardSrc;
            var cycleNames = cycleDevices
                .Select(d => d.Name)
                .OrderBy(n => n, StringComparer.Ordinal);
            throw new InvalidDataException(
                $"{cycleSrc.File}:{cycleSrc.Member} OSCFG_TOPOLOGY: Cyclic device dependency detected involving: {string.Join(", ", cycleNames)}.");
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

            case CBytes bytes:
                if (!bytes.TryValidateBounds(out string? bytesErr))
                {
                    throw new InvalidDataException(
                        $"{ownerSource.File}:{ownerSource.Member} OSCFG_VALUE_RANGE: Property '{name}' {bytesErr}");
                }
                dtb.Property(propName, bytes.Data);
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
                {
                    if (IsScalarArrayElementTypeName(arr.Element.Name))
                    {
                        dtb.PropertyEmpty(propName);
                        break;
                    }
                    throw new InvalidDataException($"{ownerSource.File}:{ownerSource.Member} OSCFG_CONFIG_MISSING: Empty CArray for property '{name}' is forbidden in ISO C11.");
                }
                if (TryEmitScalarCellArray(dtb, propName, name, arr, ownerSource))
                {
                    break;
                }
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

    private static bool IsScalarArrayElementTypeName(string? cTypeName) => cTypeName?.Trim() switch
    {
        "uint8_t" or "int8_t" or "uint16_t" or "int16_t"
            or "uint32_t" or "int32_t" or "uint64_t" or "int64_t"
            or "bool" or "size_t" or "uintptr_t" => true,
        _ => false
    };

    private static bool TryExtractScalarItem(
        CValue item,
        string propName,
        SourceRef ownerSource,
        out ulong value,
        out bool is64Bit)
    {
        switch (item)
        {
            case CInt ci:
                ValidateCIntRange(ci.Value, ci.Kind, ownerSource);
                value = ci.Value;
                is64Bit = Is64Bit(ci.Kind);
                return true;

            case CBool cb:
                value = cb.Value ? 1UL : 0UL;
                is64Bit = false;
                return true;

            case CIdent id when id.NumericValue is ulong num:
                if (!IsValidCIdentifier(id.Name))
                    throw new InvalidDataException($"{ownerSource.File}:{ownerSource.Member} OSCFG_CONFIG_MISSING: Invalid C identifier '{id.Name}' for property '{propName}'.");
                ValidateCIntRange(num, id.NumericKind, ownerSource);
                value = num;
                is64Bit = Is64Bit(id.NumericKind);
                return true;

            default:
                value = 0UL;
                is64Bit = false;
                return false;
        }
    }

    private static bool TryEmitScalarCellArray(
        DtbWriter dtb,
        string propName,
        string originalName,
        CArray arr,
        SourceRef ownerSource)
    {
        if (!TryExtractScalarItem(arr.Items[0], originalName, ownerSource, out ulong firstVal, out bool firstIs64))
            return false;

        int count = arr.Items.Count;
        if (firstIs64)
        {
            byte[] buf = new byte[checked(count * 8)];
            BinaryPrimitives.WriteUInt64BigEndian(buf.AsSpan(0, 8), firstVal);
            for (int i = 1; i < count; i++)
            {
                if (!TryExtractScalarItem(arr.Items[i], originalName, ownerSource, out ulong val, out bool is64))
                {
                    throw new InvalidDataException(
                        $"{ownerSource.File}:{ownerSource.Member} OSCFG_CONFIG_MISSING: CArray '{originalName}' mixes scalar and non-scalar elements.");
                }
                if (!is64)
                {
                    throw new InvalidDataException(
                        $"{ownerSource.File}:{ownerSource.Member} OSCFG_CONFIG_MISSING: CArray '{originalName}' mixes 64-bit and 32-bit scalar elements.");
                }
                BinaryPrimitives.WriteUInt64BigEndian(buf.AsSpan(i * 8, 8), val);
            }
            dtb.Property(propName, buf);
            return true;
        }
        else
        {
            uint[] cells = new uint[count];
            cells[0] = unchecked((uint)firstVal);
            for (int i = 1; i < count; i++)
            {
                if (!TryExtractScalarItem(arr.Items[i], originalName, ownerSource, out ulong val, out bool is64))
                {
                    throw new InvalidDataException(
                        $"{ownerSource.File}:{ownerSource.Member} OSCFG_CONFIG_MISSING: CArray '{originalName}' mixes scalar and non-scalar elements.");
                }
                if (is64)
                {
                    throw new InvalidDataException(
                        $"{ownerSource.File}:{ownerSource.Member} OSCFG_CONFIG_MISSING: CArray '{originalName}' mixes 32-bit and 64-bit scalar elements.");
                }
                cells[i] = unchecked((uint)val);
            }
            dtb.PropertyCells(propName, cells);
            return true;
        }
    }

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
