using System.Buffers.Binary;
using System.Globalization;
using System.Text;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families.Usb;

public static class UsbCompositeCompiler
{
    private const byte DescTypeDevice = 0x01;
    private const byte DescTypeConfiguration = 0x02;
    private const byte DescTypeString = 0x03;
    private const byte DescTypeInterface = 0x04;
    private const byte DescTypeEndpoint = 0x05;
    private const byte DescTypeDeviceQualifier = 0x06;
    private const byte DescTypeInterfaceAssociation = 0x0B;
    private const byte DescTypeBos = 0x0F;
    private const byte DescTypeDeviceCapability = 0x10;
    private const byte DescTypeCsInterface = 0x24;

    private const byte CapTypeUsb20Extension = 0x02;
    private const byte CapTypePlatform = 0x05;

    private const ushort MsOs20SetHeader = 0x0000;
    private const ushort MsOs20SubsetHeaderConfig = 0x0001;
    private const ushort MsOs20SubsetHeaderFunction = 0x0002;
    private const ushort MsOs20FeatureCompatibleId = 0x0003;
    private const ushort MsOs20FeatureRegProperty = 0x0004;
    private const ushort MsOs20RegMultiSz = 0x0007;
    private const uint WindowsBlueVersion = 0x06030000u;

    // Microsoft OS 2.0 Platform Capability UUID: {D8DD60DF-4589-4CC7-9CD2-659D9E648A9F}
    private static readonly byte[] MsOs20PlatformUuid =
    [
        0xDF, 0x60, 0xDD, 0xD8,
        0x89, 0x45,
        0xC7, 0x4C,
        0x9C, 0xD2,
        0x65, 0x9D, 0x9E, 0x64, 0x8A, 0x9F
    ];

    public static IReadOnlyList<IDeviceNode> CompilePlatform(
        IReadOnlyList<IDeviceNode> rawDevices,
        ValidationContext ctx,
        string fallbackSourceFile = "board.cs",
        string? sourceRootDirectory = null,
        PlatformCompileContext? compileCtx = null)
    {
        ArgumentNullException.ThrowIfNull(rawDevices);
        ArgumentNullException.ThrowIfNull(ctx);

        bool hasAnyUsbNode = false;
        for (int i = 0; i < rawDevices.Count; i++)
        {
            if (rawDevices[i] is IUsbDeviceNode or IUsbFunctionNode)
            {
                hasAnyUsbNode = true;
                break;
            }
        }

        if (!hasAnyUsbNode)
            return rawDevices;

        var usbControllers = new List<IUsbDeviceNode>();
        var controllerSet = new HashSet<IUsbDeviceNode>(ReferenceEqualityComparer.Instance);
        var functionsByController = new Dictionary<IUsbDeviceNode, List<IUsbFunctionNode>>(ReferenceEqualityComparer.Instance);

        foreach (var dev in rawDevices)
        {
            if (dev is IUsbDeviceNode usbDev)
            {
                if (!controllerSet.Add(usbDev))
                {
                    SourceRef dupSrc = NormalizeSrc(usbDev.Source, fallbackSourceFile, usbDev.Name, sourceRootDirectory);
                    ctx.Error(dupSrc, "OSCFG_TOPOLOGY",
                        $"Duplicate USB controller instance '{usbDev.Name}' detected in board Devices.");
                    continue;
                }

                usbControllers.Add(usbDev);
                functionsByController[usbDev] = [];
            }
        }

        foreach (var dev in rawDevices)
        {
            if (dev is not IUsbFunctionNode fn)
                continue;

            SourceRef fnSrc = NormalizeSrc(fn.Source, fallbackSourceFile, fn.Name, sourceRootDirectory);
            if (fn.Parent is not IUsbDeviceNode parentUsb || !controllerSet.Contains(parentUsb))
            {
                ctx.Error(fnSrc, "OSCFG_TOPOLOGY",
                    $"USB function '{fn.Name}' must reference an IUsbDeviceNode parent present on the same board.");
                continue;
            }

            functionsByController[parentUsb].Add(fn);
        }

        var replacements = new Dictionary<IDeviceNode, IDeviceNode>(ReferenceEqualityComparer.Instance);
        var epClaimCtx = new ValidationContext();

        foreach (var usbDev in usbControllers)
        {
            SourceRef devSrc = NormalizeSrc(usbDev.Source, fallbackSourceFile, usbDev.Name, sourceRootDirectory);
            var rawFunctions = functionsByController[usbDev];

            var compiled = CompileSingleController(
                usbDev,
                rawFunctions,
                devSrc,
                epClaimCtx,
                ctx,
                fallbackSourceFile,
                sourceRootDirectory,
                out var compiledFunctions);

            if (compiled is null)
                continue;

            var clonedDev = usbDev.WithCompiledTopology(compiled);
            if (ReferenceEquals(clonedDev, usbDev))
            {
                ctx.Error(devSrc, "OSCFG_TOPOLOGY",
                    $"USB controller '{usbDev.Name}' WithCompiledTopology() must return a new immutable node instance.");
                continue;
            }

            replacements[usbDev] = clonedDev;
            compileCtx?.RecordReplacement(usbDev, clonedDev);
            foreach (var (origFn, alloc) in compiledFunctions)
            {
                var clonedFn = origFn.WithCompiledAllocation(clonedDev, alloc);
                if (ReferenceEquals(clonedFn, origFn))
                {
                    SourceRef fnSrc = NormalizeSrc(origFn.Source, fallbackSourceFile, origFn.Name, sourceRootDirectory);
                    ctx.Error(fnSrc, "OSCFG_TOPOLOGY",
                        $"USB function '{origFn.Name}' WithCompiledAllocation() must return a new immutable node instance.");
                    continue;
                }
                replacements[origFn] = clonedFn;
                compileCtx?.RecordReplacement(origFn, clonedFn);
            }
        }

        foreach (var diag in epClaimCtx.Diagnostics)
        {
            if (diag.Severity == DiagnosticSeverity.Error)
                ctx.Error(diag.Source, diag.Category, diag.Description);
            else
                ctx.Warning(diag.Source, diag.Category, diag.Description);
        }

        if (replacements.Count == 0)
            return rawDevices;

        var result = new IDeviceNode[rawDevices.Count];
        for (int i = 0; i < rawDevices.Count; i++)
        {
            result[i] = replacements.TryGetValue(rawDevices[i], out var rep) ? rep : rawDevices[i];
        }
        return result;
    }

    private sealed class MutableFunctionSlot
    {
        public required IUsbFunctionNode Node { get; init; }
        public required SourceRef Source { get; init; }
        public required bool NeedsIntIn { get; init; }
        public byte FirstInterface { get; set; }
        public byte InterfaceCount { get; set; }
        public byte EpIntIn { get; set; }
        public byte EpBulkIn { get; set; }
        public byte EpBulkOut { get; set; }
        public byte InterfaceStringIndex { get; set; }
        public byte MacStringIndex { get; set; }
        public string? FormattedMacHex { get; set; }
        public byte[]? MacBytes { get; set; }
        public string? NormalizedWinUsbGuid { get; set; }
    }

    private static CompiledUsbTopology? CompileSingleController(
        IUsbDeviceNode usbDev,
        List<IUsbFunctionNode> rawFunctions,
        SourceRef devSrc,
        ValidationContext epClaimCtx,
        ValidationContext ctx,
        string fallbackSourceFile,
        string? sourceRootDirectory,
        out List<(IUsbFunctionNode OrigFn, CompiledUsbFunctionAllocation Allocation)> outAllocations)
    {
        outAllocations = [];
        bool failed = false;

        if (usbDev.Identity is null)
        {
            ctx.Error(devSrc, "OSCFG_CONFIG_MISSING", $"USB controller '{usbDev.Name}' Identity must not be null.");
            return null;
        }

        if (usbDev.MaxDeviceEndpoints < 2)
        {
            ctx.Error(devSrc, "OSCFG_VALUE_RANGE",
                $"USB controller '{usbDev.Name}' MaxDeviceEndpoints ({usbDev.MaxDeviceEndpoints}) must be at least 2 (EP0 + >=1 data EP).");
            failed = true;
        }

        if (usbDev.TotalFifoWords < 64)
        {
            ctx.Error(devSrc, "OSCFG_VALUE_RANGE",
                $"USB controller '{usbDev.Name}' TotalFifoWords ({usbDev.TotalFifoWords}) must be at least 64 words.");
            failed = true;
        }

        if (usbDev.MsOs20VendorCode == 0)
        {
            ctx.Error(devSrc, "OSCFG_VALUE_RANGE",
                $"USB controller '{usbDev.Name}' MsOs20VendorCode must be non-zero.");
            failed = true;
        }

        ValidateIdentity(usbDev.Identity, usbDev.Name, devSrc, ctx, ref failed);

        if (rawFunctions.Count == 0)
        {
            ctx.Error(devSrc, "OSCFG_USB_EMPTY_CONFIG",
                $"USB controller '{usbDev.Name}' has no attached USB function nodes; at least one function is required.");
            return null;
        }

        // Deterministic topological sort by function Name (Ordinal) and duplicate name guard.
        var sortedFunctions = rawFunctions.OrderBy(f => f.Name, StringComparer.Ordinal).ToList();
        var seenNames = new HashSet<string>(StringComparer.Ordinal);
        foreach (var fn in sortedFunctions)
        {
            SourceRef fnSrc = NormalizeSrc(fn.Source, fallbackSourceFile, fn.Name, sourceRootDirectory);
            if (string.IsNullOrWhiteSpace(fn.Name))
            {
                ctx.Error(fnSrc, "OSCFG_TOPOLOGY",
                    $"USB function under '{usbDev.Name}' must have a non-empty Name.");
                failed = true;
                continue;
            }

            if (!seenNames.Add(fn.Name))
            {
                ctx.Error(fnSrc, "OSCFG_TOPOLOGY",
                    $"Duplicate USB function name '{fn.Name}' attached to controller '{usbDev.Name}'.");
                failed = true;
            }
        }

        if (failed)
            return null;

        int maxEp = usbDev.MaxDeviceEndpoints;
        var usedIn = new bool[maxEp];
        var usedOut = new bool[maxEp];
        usedIn[0] = true;
        usedOut[0] = true;

        var slots = new List<MutableFunctionSlot>(sortedFunctions.Count);
        foreach (var fn in sortedFunctions)
        {
            SourceRef fnSrc = NormalizeSrc(fn.Source, fallbackSourceFile, fn.Name, sourceRootDirectory);
            bool needsInt = fn.FunctionKind is UsbFunctionKind.CdcAcm or UsbFunctionKind.CdcNcm;
            var slot = new MutableFunctionSlot
            {
                Node = fn,
                Source = fnSrc,
                NeedsIntIn = needsInt,
                InterfaceCount = needsInt ? (byte)2 : (byte)1
            };

            if (fn.FunctionKind == UsbFunctionKind.CdcNcm)
            {
                if (fn is not IUsbNetFunctionNode netFn)
                {
                    ctx.Error(fnSrc, "OSCFG_CONFIG_MISSING",
                        $"USB CDC-NCM function '{fn.Name}' must implement IUsbNetFunctionNode.");
                    failed = true;
                }
                else
                {
                    if (!TryParseUnicastLocalMac(netFn.MacAddress, out byte[] macBytes, out string macHex, out string macErr))
                    {
                        ctx.Error(fnSrc, "OSCFG_VALUE_RANGE",
                            $"USB CDC-NCM function '{fn.Name}' has invalid MAC '{netFn.MacAddress}': {macErr}");
                        failed = true;
                    }
                    else
                    {
                        slot.MacBytes = macBytes;
                        slot.FormattedMacHex = macHex;
                    }
                }
            }

            if (fn is IUsbBulkFunctionNode bulkFn && !string.IsNullOrWhiteSpace(bulkFn.WinUsbInterfaceGuid))
            {
                string trimmedGuid = bulkFn.WinUsbInterfaceGuid.Trim();
                if (!Guid.TryParseExact(trimmedGuid, "B", out Guid parsedGuid))
                {
                    ctx.Error(fnSrc, "OSCFG_VALUE_RANGE",
                        $"USB Bulk function '{fn.Name}' WinUsbInterfaceGuid '{bulkFn.WinUsbInterfaceGuid}' must be a braced GUID '{{xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx}}'.");
                    failed = true;
                }
                else
                {
                    slot.NormalizedWinUsbGuid = parsedGuid.ToString("B").ToUpperInvariant();
                }
            }

            slots.Add(slot);
        }

        // Pass 1: Manual endpoint reservations & range/conflict validation.
        foreach (var slot in slots)
        {
            var fn = slot.Node;

            if (fn.ManualIntInEp is byte manualInt)
            {
                if (!slot.NeedsIntIn)
                {
                    ctx.Error(slot.Source, "OSCFG_VALUE_RANGE",
                        $"USB function '{fn.Name}' ({fn.FunctionKind}) does not use an Interrupt IN endpoint, but ManualIntInEp={manualInt} was specified.");
                    failed = true;
                }
                else if (manualInt == 0 || manualInt >= maxEp)
                {
                    ctx.Error(slot.Source, "OSCFG_VALUE_RANGE",
                        $"USB function '{fn.Name}' ManualIntInEp ({manualInt}) must be within [1, {maxEp - 1}] (EP0 is reserved for control).");
                    failed = true;
                }
                else
                {
                    var key = new ResourceKey("usb-ep-in", $"{usbDev.Name}:EP{manualInt}");
                    if (!epClaimCtx.Claim(key, slot.Source, $"{fn.Name}.IntIn", "OSCFG_RESOURCE_CONFLICT"))
                        failed = true;
                    usedIn[manualInt] = true;
                    slot.EpIntIn = manualInt;
                }
            }

            if (fn.ManualBulkInEp is byte manualIn)
            {
                if (manualIn == 0 || manualIn >= maxEp)
                {
                    ctx.Error(slot.Source, "OSCFG_VALUE_RANGE",
                        $"USB function '{fn.Name}' ManualBulkInEp ({manualIn}) must be within [1, {maxEp - 1}] (EP0 is reserved for control).");
                    failed = true;
                }
                else
                {
                    var key = new ResourceKey("usb-ep-in", $"{usbDev.Name}:EP{manualIn}");
                    if (!epClaimCtx.Claim(key, slot.Source, $"{fn.Name}.BulkIn", "OSCFG_RESOURCE_CONFLICT"))
                        failed = true;
                    usedIn[manualIn] = true;
                    slot.EpBulkIn = manualIn;
                }
            }

            if (fn.ManualBulkOutEp is byte manualOut)
            {
                if (manualOut == 0 || manualOut >= maxEp)
                {
                    ctx.Error(slot.Source, "OSCFG_VALUE_RANGE",
                        $"USB function '{fn.Name}' ManualBulkOutEp ({manualOut}) must be within [1, {maxEp - 1}] (EP0 is reserved for control).");
                    failed = true;
                }
                else
                {
                    var key = new ResourceKey("usb-ep-out", $"{usbDev.Name}:EP{manualOut}");
                    if (!epClaimCtx.Claim(key, slot.Source, $"{fn.Name}.BulkOut", "OSCFG_RESOURCE_CONFLICT"))
                        failed = true;
                    usedOut[manualOut] = true;
                    slot.EpBulkOut = manualOut;
                }
            }
        }

        if (failed)
            return null;

        // Pass 2: Deterministic auto-allocation for unspecified endpoints.
        foreach (var slot in slots)
        {
            if (slot.NeedsIntIn && slot.EpIntIn == 0)
            {
                byte ep = FindLowestFreeEndpoint(usedIn);
                if (ep == 0)
                {
                    ctx.Error(slot.Source, "OSCFG_RESOURCE_CONFLICT",
                        $"USB controller '{usbDev.Name}' ran out of IN endpoints (max {maxEp - 1}) while allocating Interrupt IN for '{slot.Node.Name}'.");
                    failed = true;
                    continue;
                }
                usedIn[ep] = true;
                slot.EpIntIn = ep;
                epClaimCtx.Claim(new ResourceKey("usb-ep-in", $"{usbDev.Name}:EP{ep}"), slot.Source, $"{slot.Node.Name}.IntIn", "OSCFG_RESOURCE_CONFLICT");
            }

            if (slot.EpBulkIn == 0)
            {
                byte ep = FindLowestFreeEndpoint(usedIn);
                if (ep == 0)
                {
                    ctx.Error(slot.Source, "OSCFG_RESOURCE_CONFLICT",
                        $"USB controller '{usbDev.Name}' ran out of IN endpoints (max {maxEp - 1}) while allocating Bulk IN for '{slot.Node.Name}'.");
                    failed = true;
                    continue;
                }
                usedIn[ep] = true;
                slot.EpBulkIn = ep;
                epClaimCtx.Claim(new ResourceKey("usb-ep-in", $"{usbDev.Name}:EP{ep}"), slot.Source, $"{slot.Node.Name}.BulkIn", "OSCFG_RESOURCE_CONFLICT");
            }

            if (slot.EpBulkOut == 0)
            {
                byte ep = (slot.EpBulkIn > 0 && slot.EpBulkIn < maxEp && !usedOut[slot.EpBulkIn])
                    ? slot.EpBulkIn
                    : FindLowestFreeEndpoint(usedOut);
                if (ep == 0)
                {
                    ctx.Error(slot.Source, "OSCFG_RESOURCE_CONFLICT",
                        $"USB controller '{usbDev.Name}' ran out of OUT endpoints (max {maxEp - 1}) while allocating Bulk OUT for '{slot.Node.Name}'.");
                    failed = true;
                    continue;
                }
                usedOut[ep] = true;
                slot.EpBulkOut = ep;
                epClaimCtx.Claim(new ResourceKey("usb-ep-out", $"{usbDev.Name}:EP{ep}"), slot.Source, $"{slot.Node.Name}.BulkOut", "OSCFG_RESOURCE_CONFLICT");
            }
        }

        if (failed)
            return null;

        // Interface numbering.
        int nextInterface = 0;
        foreach (var slot in slots)
        {
            if (nextInterface + slot.InterfaceCount > byte.MaxValue)
            {
                ctx.Error(slot.Source, "OSCFG_VALUE_RANGE",
                    $"USB controller '{usbDev.Name}' total interface count exceeds 255.");
                return null;
            }
            slot.FirstInterface = (byte)nextInterface;
            nextInterface += slot.InterfaceCount;
        }
        byte totalInterfaces = (byte)nextInterface;

        // DWC2 4 KB FIFO budgeting (with manual gap-slot 16w padding).
        bool hsCapable = usbDev.Phy == UsbPhyKind.ExternalUlpiHs;
        if (!ComputeFifoLayout(usbDev, slots, hsCapable, devSrc, ctx,
                out ushort rxFifoWords, out ushort[] txFifoWords, out ushort totalFifoUsed, out ushort dmaOverhead))
        {
            return null;
        }

        // String table construction (Index 0: LangID 0x0409, 1: Manufacturer, 2: Product, 3: DefaultSerial, 4+: Interfaces/MAC).
        var stringTable = new List<byte>(256);
        AppendLangIdFrame(stringTable);
        byte nextStringIdx = 1;

        byte iManufacturer = AppendStringFrame(stringTable, usbDev.Identity.Manufacturer, ref nextStringIdx, devSrc, "Manufacturer", ctx, ref failed);
        byte iProduct = AppendStringFrame(stringTable, usbDev.Identity.Product, ref nextStringIdx, devSrc, "Product", ctx, ref failed);
        byte iSerial = AppendStringFrame(stringTable, usbDev.Identity.DefaultSerial, ref nextStringIdx, devSrc, "DefaultSerial", ctx, ref failed);

        foreach (var slot in slots)
        {
            if (!string.IsNullOrEmpty(slot.Node.InterfaceName))
            {
                slot.InterfaceStringIndex = AppendStringFrame(
                    stringTable, slot.Node.InterfaceName, ref nextStringIdx, slot.Source, $"{slot.Node.Name}.InterfaceName", ctx, ref failed);
            }
            if (slot.FormattedMacHex is not null)
            {
                slot.MacStringIndex = AppendStringFrame(
                    stringTable, slot.FormattedMacHex, ref nextStringIdx, slot.Source, $"{slot.Node.Name}.MacAddress", ctx, ref failed);
            }
        }

        if (stringTable.Count > UsbDescriptorLimits.StringTableMaxBytes)
        {
            ctx.Error(devSrc, "OSCFG_VALUE_RANGE",
                $"USB controller '{usbDev.Name}' compiled string_table ({stringTable.Count} B) exceeds limit ({UsbDescriptorLimits.StringTableMaxBytes} B).");
            failed = true;
        }

        if (failed)
            return null;

        // MS OS 2.0 + BOS descriptors:
        // - VendorBulk with WinUSB GUID emits CompatibleID="WINUSB" + DeviceInterfaceGUIDs.
        // - CDC-NCM emits CompatibleID="WINNCM" so Windows 10 (1903-22H2, whose inbox usbncm.inf
        //   only binds USB\MS_COMP_WINNCM) auto-installs usbncm.sys driverless alongside Win11/Linux!
        var msOs20Slots = slots.Where(s =>
            s.NormalizedWinUsbGuid is not null || s.Node.FunctionKind == UsbFunctionKind.CdcNcm).ToList();
        bool hasMsOs20 = msOs20Slots.Count > 0;
        bool isComposite = slots.Count > 1;
        byte[] msos20Desc = hasMsOs20 ? BuildMsOs20DescriptorSet(msOs20Slots, isComposite) : [];
        byte[] bosDesc = hasMsOs20 ? BuildBosDescriptor(msos20Desc.Length, usbDev.MsOs20VendorCode) : [];

        if (msos20Desc.Length > UsbDescriptorLimits.MsOs20DescMaxBytes)
        {
            ctx.Error(devSrc, "OSCFG_VALUE_RANGE",
                $"USB controller '{usbDev.Name}' compiled msos20_desc ({msos20Desc.Length} B) exceeds limit ({UsbDescriptorLimits.MsOs20DescMaxBytes} B).");
            return null;
        }

        if (bosDesc.Length > UsbDescriptorLimits.BosDescMaxBytes)
        {
            ctx.Error(devSrc, "OSCFG_VALUE_RANGE",
                $"USB controller '{usbDev.Name}' compiled bos_desc ({bosDesc.Length} B) exceeds limit ({UsbDescriptorLimits.BosDescMaxBytes} B).");
            return null;
        }

        // Device & Device Qualifier descriptors.
        bool hasIad = slots.Any(s => s.Node.FunctionKind is UsbFunctionKind.CdcAcm or UsbFunctionKind.CdcNcm);
        ushort bcdUsb = hasMsOs20 ? (ushort)0x0201 : (ushort)0x0200;
        byte devClass = hasIad ? (byte)0xEF : (byte)0x00;
        byte devSubClass = hasIad ? (byte)0x02 : (byte)0x00;
        byte devProtocol = hasIad ? (byte)0x01 : (byte)0x00;

        byte[] deviceDesc = BuildDeviceDescriptor(
            bcdUsb, devClass, devSubClass, devProtocol,
            usbDev.Identity, iManufacturer, iProduct, iSerial);

        byte[] deviceQualifierDesc = hsCapable
            ? BuildDeviceQualifierDescriptor(bcdUsb, devClass, devSubClass, devProtocol)
            : [];

        // Dual-speed configuration descriptors.
        byte[] fsConfigDesc = BuildConfigDescriptor(usbDev.Identity, slots, totalInterfaces, highSpeed: false);
        byte[] hsConfigDesc = hsCapable
            ? BuildConfigDescriptor(usbDev.Identity, slots, totalInterfaces, highSpeed: true)
            : [];

        if (fsConfigDesc.Length > UsbDescriptorLimits.FsConfigDescMaxBytes)
        {
            ctx.Error(devSrc, "OSCFG_VALUE_RANGE",
                $"USB controller '{usbDev.Name}' compiled fs_config_desc ({fsConfigDesc.Length} B) exceeds limit ({UsbDescriptorLimits.FsConfigDescMaxBytes} B).");
            return null;
        }

        if (hsConfigDesc.Length > UsbDescriptorLimits.HsConfigDescMaxBytes)
        {
            ctx.Error(devSrc, "OSCFG_VALUE_RANGE",
                $"USB controller '{usbDev.Name}' compiled hs_config_desc ({hsConfigDesc.Length} B) exceeds limit ({UsbDescriptorLimits.HsConfigDescMaxBytes} B).");
            return null;
        }

        var allocDict = new Dictionary<string, CompiledUsbFunctionAllocation>(StringComparer.Ordinal);
        ushort bulkHsMps = hsCapable ? UsbDescriptorLimits.HsMaxPacketSize : UsbDescriptorLimits.FsMaxPacketSize;
        foreach (var slot in slots)
        {
            var alloc = new CompiledUsbFunctionAllocation(
                FunctionName: slot.Node.Name,
                Kind: slot.Node.FunctionKind,
                FirstInterface: slot.FirstInterface,
                InterfaceCount: slot.InterfaceCount,
                EpIntIn: slot.EpIntIn,
                EpBulkIn: slot.EpBulkIn,
                EpBulkOut: slot.EpBulkOut,
                FsMps: UsbDescriptorLimits.FsMaxPacketSize,
                HsMps: bulkHsMps,
                InterfaceStringIndex: slot.InterfaceStringIndex,
                MacStringIndex: slot.MacStringIndex,
                MacBytes: slot.MacBytes);
            allocDict.Add(slot.Node.Name, alloc);
            outAllocations.Add((slot.Node, alloc));
        }

        return new CompiledUsbTopology(
            Phy: usbDev.Phy,
            Transport: usbDev.Transport,
            HsCapable: hsCapable,
            MsOs20VendorCode: usbDev.MsOs20VendorCode,
            DeviceDesc: deviceDesc,
            DeviceQualifierDesc: deviceQualifierDesc,
            FsConfigDesc: fsConfigDesc,
            HsConfigDesc: hsConfigDesc,
            BosDesc: bosDesc,
            MsOs20Desc: msos20Desc,
            StringTable: stringTable.ToArray(),
            RxFifoWords: rxFifoWords,
            TxFifoWords: txFifoWords,
            TotalAllocatedFifoWords: totalFifoUsed,
            DmaOverheadWords: dmaOverhead,
            Allocations: allocDict);
    }

    private static bool ComputeFifoLayout(
        IUsbDeviceNode usbDev,
        List<MutableFunctionSlot> slots,
        bool isHs,
        SourceRef devSrc,
        ValidationContext ctx,
        out ushort rxFifoWords,
        out ushort[] txFifoWords,
        out ushort totalUsedWords,
        out ushort dmaOverheadWords)
    {
        rxFifoWords = 0;
        txFifoWords = [];
        totalUsedWords = 0;
        dmaOverheadWords = usbDev.Transport == TransportMode.Dma
            ? UsbDescriptorLimits.Dwc2DmaOverheadWords
            : (ushort)0;

        byte maxInEp = 0;
        var outEpNumbers = new HashSet<byte> { 0 };
        var inEpMeta = new Dictionary<byte, (ushort Mps, UsbFunctionKind Kind, bool IsInt)>();

        ushort bulkMps = isHs ? UsbDescriptorLimits.HsMaxPacketSize : UsbDescriptorLimits.FsMaxPacketSize;
        foreach (var slot in slots)
        {
            if (slot.EpIntIn > 0)
            {
                if (slot.EpIntIn > maxInEp) maxInEp = slot.EpIntIn;
                inEpMeta[slot.EpIntIn] = (UsbDescriptorLimits.IntMaxPacketSize, slot.Node.FunctionKind, true);
            }
            if (slot.EpBulkIn > 0)
            {
                if (slot.EpBulkIn > maxInEp) maxInEp = slot.EpBulkIn;
                inEpMeta[slot.EpBulkIn] = (bulkMps, slot.Node.FunctionKind, false);
            }
            if (slot.EpBulkOut > 0)
            {
                outEpNumbers.Add(slot.EpBulkOut);
            }
        }

        int txCount = maxInEp + 1;
        ushort maxOutMps = outEpNumbers.Count > 1 ? bulkMps : UsbDescriptorLimits.FsMaxPacketSize;
        int maxOutMpsWords = (maxOutMps + 3) / 4;
        int rxMin = 10 + 1 + 2 * (maxOutMpsWords + 1) + 2 * outEpNumbers.Count;

        // Preferred vs minimum-legal FIFO depths per design §3.3.
        int rxPref = isHs
            ? AlignUp(rxMin, 8)
            : Math.Max(AlignUp(rxMin, 8), 224);

        var txPref = new ushort[txCount];
        var txMin = new ushort[txCount];

        // EP0 IN
        txPref[0] = isHs ? (ushort)32 : (ushort)64;
        txMin[0] = UsbDescriptorLimits.Dwc2MinTxFifoWords;

        for (int ep = 1; ep < txCount; ep++)
        {
            if (inEpMeta.TryGetValue((byte)ep, out var info))
            {
                int mpsWords = (info.Mps + 3) / 4;
                int minW = Math.Max(UsbDescriptorLimits.Dwc2MinTxFifoWords, mpsWords);
                int prefW;
                if (info.IsInt)
                {
                    prefW = UsbDescriptorLimits.Dwc2MinTxFifoWords;
                }
                else if (isHs)
                {
                    prefW = Math.Max(UsbDescriptorLimits.Dwc2MinTxFifoWords, mpsWords); // 128w for 512B
                }
                else
                {
                    // FS preferred buffering: CDC-ACM 64w, Bulk/NCM/MSC 128w (double/multi-packet buffered).
                    prefW = info.Kind == UsbFunctionKind.CdcAcm ? 64 : 128;
                }

                txMin[ep] = checked((ushort)minW);
                txPref[ep] = checked((ushort)Math.Max(minW, prefW));
            }
            else
            {
                // Manual gap slot: MUST receive minimum valid DWC2 TxFIFO depth of 16 words and count toward budget.
                txMin[ep] = UsbDescriptorLimits.Dwc2MinTxFifoWords;
                txPref[ep] = UsbDescriptorLimits.Dwc2MinTxFifoWords;
            }
        }

        int availableWords = usbDev.TotalFifoWords - dmaOverheadWords;
        int prefSum = rxPref;
        int minSum = rxMin;
        for (int i = 0; i < txCount; i++)
        {
            prefSum += txPref[i];
            minSum += txMin[i];
        }

        if (minSum > availableWords)
        {
            ctx.Error(devSrc, "OSCFG_USB_FIFO_OVERFLOW",
                $"USB controller '{usbDev.Name}' ({usbDev.Phy}, {usbDev.Transport}) minimum FIFO requirement ({minSum} words + {dmaOverheadWords} DMA overhead = {minSum + dmaOverheadWords} words) exceeds chip FIFO budget ({usbDev.TotalFifoWords} words; tx_fifo_count={txCount}).");
            return false;
        }

        if (prefSum <= availableWords)
        {
            rxFifoWords = checked((ushort)rxPref);
            txFifoWords = txPref;
            totalUsedWords = checked((ushort)prefSum);
            return true;
        }

        // Preferred exceeds budget, but minimum fits: use minimum legal depths.
        rxFifoWords = checked((ushort)rxMin);
        txFifoWords = txMin;
        totalUsedWords = checked((ushort)minSum);
        return true;
    }

    private static byte[] BuildDeviceDescriptor(
        ushort bcdUsb,
        byte devClass,
        byte devSubClass,
        byte devProtocol,
        UsbDeviceIdentity id,
        byte iManufacturer,
        byte iProduct,
        byte iSerial)
    {
        var buf = new byte[18];
        buf[0] = 18;
        buf[1] = DescTypeDevice;
        BinaryPrimitives.WriteUInt16LittleEndian(buf.AsSpan(2, 2), bcdUsb);
        buf[4] = devClass;
        buf[5] = devSubClass;
        buf[6] = devProtocol;
        buf[7] = (byte)UsbDescriptorLimits.FsMaxPacketSize;
        BinaryPrimitives.WriteUInt16LittleEndian(buf.AsSpan(8, 2), id.VendorId);
        BinaryPrimitives.WriteUInt16LittleEndian(buf.AsSpan(10, 2), id.ProductId);
        BinaryPrimitives.WriteUInt16LittleEndian(buf.AsSpan(12, 2), id.BcdDevice);
        buf[14] = iManufacturer;
        buf[15] = iProduct;
        buf[16] = iSerial;
        buf[17] = 1; // bNumConfigurations
        return buf;
    }

    private static byte[] BuildDeviceQualifierDescriptor(
        ushort bcdUsb,
        byte devClass,
        byte devSubClass,
        byte devProtocol)
    {
        var buf = new byte[10];
        buf[0] = 10;
        buf[1] = DescTypeDeviceQualifier;
        BinaryPrimitives.WriteUInt16LittleEndian(buf.AsSpan(2, 2), bcdUsb);
        buf[4] = devClass;
        buf[5] = devSubClass;
        buf[6] = devProtocol;
        buf[7] = (byte)UsbDescriptorLimits.FsMaxPacketSize;
        buf[8] = 1; // bNumConfigurations
        buf[9] = 0; // bReserved
        return buf;
    }

    private static byte[] BuildConfigDescriptor(
        UsbDeviceIdentity id,
        List<MutableFunctionSlot> slots,
        byte totalInterfaces,
        bool highSpeed)
    {
        var buf = new List<byte>(256);
        ushort bulkMps = highSpeed ? UsbDescriptorLimits.HsMaxPacketSize : UsbDescriptorLimits.FsMaxPacketSize;
        byte bulkMpsLo = (byte)(bulkMps & 0xFF);
        byte bulkMpsHi = (byte)((bulkMps >> 8) & 0xFF);
        // FS: 16 ms (bInterval=16 frames); HS: 2^(8-1) * 125 us = 16 ms (bInterval=8 microframes).
        byte intInterval = highSpeed ? (byte)8 : (byte)16;

        byte bmAttributes = (byte)(0x80 | (id.SelfPowered ? 0x40 : 0x00));
        byte bMaxPower = (byte)Math.Min(250, (id.MaxPowerMa + 1) / 2);

        // Configuration Descriptor Header (9 B)
        buf.Add(9);
        buf.Add(DescTypeConfiguration);
        buf.Add(0); // wTotalLength Lo (backpatched)
        buf.Add(0); // wTotalLength Hi (backpatched)
        buf.Add(totalInterfaces);
        buf.Add(1); // bConfigurationValue = 1
        buf.Add(0); // iConfiguration
        buf.Add(bmAttributes);
        buf.Add(bMaxPower);

        foreach (var slot in slots)
        {
            switch (slot.Node.FunctionKind)
            {
                case UsbFunctionKind.CdcAcm:
                {
                    byte commIf = slot.FirstInterface;
                    byte dataIf = (byte)(commIf + 1);
                    // IAD (8 B)
                    buf.AddRange([8, DescTypeInterfaceAssociation, commIf, 2, 0x02, 0x02, 0x01, slot.InterfaceStringIndex]);
                    // Comm Interface (9 B)
                    buf.AddRange([9, DescTypeInterface, commIf, 0, 1, 0x02, 0x02, 0x01, slot.InterfaceStringIndex]);
                    // CDC Header Functional Descriptor (5 B)
                    buf.AddRange([5, DescTypeCsInterface, 0x00, 0x10, 0x01]);
                    // CDC Call Management Functional Descriptor (5 B)
                    buf.AddRange([5, DescTypeCsInterface, 0x01, 0x00, dataIf]);
                    // CDC ACM Functional Descriptor (4 B)
                    buf.AddRange([4, DescTypeCsInterface, 0x02, 0x02]);
                    // CDC Union Functional Descriptor (5 B)
                    buf.AddRange([5, DescTypeCsInterface, 0x06, commIf, dataIf]);
                    // Interrupt IN Endpoint (7 B)
                    buf.AddRange([7, DescTypeEndpoint, (byte)(0x80 | slot.EpIntIn), 0x03, (byte)UsbDescriptorLimits.IntMaxPacketSize, 0x00, intInterval]);
                    // Data Interface (9 B)
                    buf.AddRange([9, DescTypeInterface, dataIf, 0, 2, 0x0A, 0x00, 0x00, 0]);
                    // Bulk OUT Endpoint (7 B)
                    buf.AddRange([7, DescTypeEndpoint, slot.EpBulkOut, 0x02, bulkMpsLo, bulkMpsHi, 0]);
                    // Bulk IN Endpoint (7 B)
                    buf.AddRange([7, DescTypeEndpoint, (byte)(0x80 | slot.EpBulkIn), 0x02, bulkMpsLo, bulkMpsHi, 0]);
                    break;
                }

                case UsbFunctionKind.VendorBulk:
                {
                    // Vendor Interface (9 B)
                    buf.AddRange([9, DescTypeInterface, slot.FirstInterface, 0, 2, 0xFF, 0x00, 0x00, slot.InterfaceStringIndex]);
                    // Bulk OUT Endpoint (7 B)
                    buf.AddRange([7, DescTypeEndpoint, slot.EpBulkOut, 0x02, bulkMpsLo, bulkMpsHi, 0]);
                    // Bulk IN Endpoint (7 B)
                    buf.AddRange([7, DescTypeEndpoint, (byte)(0x80 | slot.EpBulkIn), 0x02, bulkMpsLo, bulkMpsHi, 0]);
                    break;
                }

                case UsbFunctionKind.CdcNcm:
                {
                    var netFn = (IUsbNetFunctionNode)slot.Node;
                    byte commIf = slot.FirstInterface;
                    byte dataIf = (byte)(commIf + 1);
                    ushort maxSeg = netFn.MaxSegmentSize > 0 ? netFn.MaxSegmentSize : (ushort)1514;
                    byte maxSegLo = (byte)(maxSeg & 0xFF);
                    byte maxSegHi = (byte)((maxSeg >> 8) & 0xFF);

                    // IAD (8 B)
                    buf.AddRange([8, DescTypeInterfaceAssociation, commIf, 2, 0x02, 0x0D, 0x00, slot.InterfaceStringIndex]);
                    // Comm Interface (9 B)
                    buf.AddRange([9, DescTypeInterface, commIf, 0, 1, 0x02, 0x0D, 0x00, slot.InterfaceStringIndex]);
                    // CDC Header Functional Descriptor (5 B)
                    buf.AddRange([5, DescTypeCsInterface, 0x00, 0x10, 0x01]);
                    // CDC Union Functional Descriptor (5 B)
                    buf.AddRange([5, DescTypeCsInterface, 0x06, commIf, dataIf]);
                    // Ethernet Networking Functional Descriptor (13 B, subtype 0x0F)
                    buf.AddRange([13, DescTypeCsInterface, 0x0F, slot.MacStringIndex, 0, 0, 0, 0, maxSegLo, maxSegHi, 0, 0, 0]);
                    // NCM Functional Descriptor (6 B, subtype 0x1A, bcdNcmVersion=0x0100)
                    buf.AddRange([6, DescTypeCsInterface, 0x1A, 0x00, 0x01, 0x00]);
                    // Interrupt IN Endpoint (7 B)
                    buf.AddRange([7, DescTypeEndpoint, (byte)(0x80 | slot.EpIntIn), 0x03, (byte)UsbDescriptorLimits.IntMaxPacketSize, 0x00, intInterval]);
                    // Data Interface Alt 0 (0 endpoints, protocol=0x01 NTB) (9 B)
                    buf.AddRange([9, DescTypeInterface, dataIf, 0, 0, 0x0A, 0x00, 0x01, 0]);
                    // Data Interface Alt 1 (2 endpoints, protocol=0x01 NTB) (9 B)
                    buf.AddRange([9, DescTypeInterface, dataIf, 1, 2, 0x0A, 0x00, 0x01, 0]);
                    // Bulk OUT Endpoint (7 B)
                    buf.AddRange([7, DescTypeEndpoint, slot.EpBulkOut, 0x02, bulkMpsLo, bulkMpsHi, 0]);
                    // Bulk IN Endpoint (7 B)
                    buf.AddRange([7, DescTypeEndpoint, (byte)(0x80 | slot.EpBulkIn), 0x02, bulkMpsLo, bulkMpsHi, 0]);
                    break;
                }

                case UsbFunctionKind.MscBot:
                {
                    // Mass Storage Interface (9 B, class=0x08, subclass=0x06 SCSI, protocol=0x50 BOT)
                    buf.AddRange([9, DescTypeInterface, slot.FirstInterface, 0, 2, 0x08, 0x06, 0x50, slot.InterfaceStringIndex]);
                    // Bulk IN Endpoint (7 B)
                    buf.AddRange([7, DescTypeEndpoint, (byte)(0x80 | slot.EpBulkIn), 0x02, bulkMpsLo, bulkMpsHi, 0]);
                    // Bulk OUT Endpoint (7 B)
                    buf.AddRange([7, DescTypeEndpoint, slot.EpBulkOut, 0x02, bulkMpsLo, bulkMpsHi, 0]);
                    break;
                }
            }
        }

        ushort totalLen = checked((ushort)buf.Count);
        buf[2] = (byte)(totalLen & 0xFF);
        buf[3] = (byte)((totalLen >> 8) & 0xFF);
        return buf.ToArray();
    }

    private static byte[] BuildBosDescriptor(int msos20TotalLength, byte vendorCode)
    {
        var buf = new byte[40];
        // BOS Header (5 B)
        buf[0] = 5;
        buf[1] = DescTypeBos;
        BinaryPrimitives.WriteUInt16LittleEndian(buf.AsSpan(2, 2), 40);
        buf[4] = 2; // bNumDeviceCaps

        // Cap 1: USB 2.0 Extension (7 B)
        buf[5] = 7;
        buf[6] = DescTypeDeviceCapability;
        buf[7] = CapTypeUsb20Extension;
        BinaryPrimitives.WriteUInt32LittleEndian(buf.AsSpan(8, 4), 0x00000002u);

        // Cap 2: MS OS 2.0 Platform Capability (28 B)
        buf[12] = 28;
        buf[13] = DescTypeDeviceCapability;
        buf[14] = CapTypePlatform;
        buf[15] = 0; // bReserved
        MsOs20PlatformUuid.CopyTo(buf, 16);
        BinaryPrimitives.WriteUInt32LittleEndian(buf.AsSpan(32, 4), WindowsBlueVersion);
        BinaryPrimitives.WriteUInt16LittleEndian(buf.AsSpan(36, 2), checked((ushort)msos20TotalLength));
        buf[38] = vendorCode;
        buf[39] = 0; // bAltEnumCode

        return buf;
    }

    private static byte[] BuildMsOs20DescriptorSet(List<MutableFunctionSlot> msOs20Slots, bool isComposite)
    {
        var buf = new List<byte>(256);

        // 1. MS OS 2.0 Descriptor Set Header (10 B)
        AppendU16Le(buf, 10);
        AppendU16Le(buf, MsOs20SetHeader);
        AppendU32Le(buf, WindowsBlueVersion);
        int setTotalLenOffset = buf.Count;
        AppendU16Le(buf, 0); // wTotalLength (backpatched)

        byte[] propNameBytes = Encoding.Unicode.GetBytes("DeviceInterfaceGUIDs\0");
        byte[] winUsbCompatId = [(byte)'W', (byte)'I', (byte)'N', (byte)'U', (byte)'S', (byte)'B', 0, 0];
        byte[] winNcmCompatId = [(byte)'W', (byte)'I', (byte)'N', (byte)'N', (byte)'C', (byte)'M', 0, 0];

        static void AppendFunctionFeatures(
            List<byte> target,
            MutableFunctionSlot slot,
            byte[] winUsbId,
            byte[] winNcmId,
            byte[] propName)
        {
            byte[] compatId = slot.Node.FunctionKind == UsbFunctionKind.CdcNcm ? winNcmId : winUsbId;

            // Compatible ID Descriptor (20 B)
            AppendU16Le(target, 20);
            AppendU16Le(target, MsOs20FeatureCompatibleId);
            target.AddRange(compatId);
            target.AddRange([0, 0, 0, 0, 0, 0, 0, 0]); // SubCompatibleID[8]

            if (slot.NormalizedWinUsbGuid is not null)
            {
                // Registry Property Descriptor: DeviceInterfaceGUIDs (REG_MULTI_SZ, double NUL UTF-16LE)
                byte[] propDataBytes = Encoding.Unicode.GetBytes(slot.NormalizedWinUsbGuid + "\0\0");
                ushort regPropLen = checked((ushort)(10 + propName.Length + propDataBytes.Length));
                AppendU16Le(target, regPropLen);
                AppendU16Le(target, MsOs20FeatureRegProperty);
                AppendU16Le(target, MsOs20RegMultiSz);
                AppendU16Le(target, checked((ushort)propName.Length));
                target.AddRange(propName);
                AppendU16Le(target, checked((ushort)propDataBytes.Length));
                target.AddRange(propDataBytes);
            }
        }

        if (!isComposite)
        {
            // Single-function non-composite device (including single-function IAD such as pure CDC-NCM):
            // Windows usbhub3.sys requires Compatible ID & optional RegProperty directly under
            // Set Header (0x0000), WITHOUT Configuration Subset (0x0001) or Function Subset (0x0002).
            AppendFunctionFeatures(buf, msOs20Slots[0], winUsbCompatId, winNcmCompatId, propNameBytes);
        }
        else
        {
            // Composite device: Set Header -> Configuration Subset (bConfigurationValue == 0) -> Function Subset(s).
            int cfgSubsetStart = buf.Count;
            AppendU16Le(buf, 8);
            AppendU16Le(buf, MsOs20SubsetHeaderConfig);
            buf.Add(0); // bConfigurationValue == 0 (Windows usbccgp.sys 0-based quirk)
            buf.Add(0); // bReserved
            int cfgTotalLenOffset = buf.Count;
            AppendU16Le(buf, 0); // wTotalLength (backpatched)

            foreach (var slot in msOs20Slots)
            {
                int fnSubsetStart = buf.Count;
                AppendU16Le(buf, 8);
                AppendU16Le(buf, MsOs20SubsetHeaderFunction);
                buf.Add(slot.FirstInterface);
                buf.Add(0); // bReserved
                int fnSubsetLenOffset = buf.Count;
                AppendU16Le(buf, 0); // wSubsetLength (backpatched)

                AppendFunctionFeatures(buf, slot, winUsbCompatId, winNcmCompatId, propNameBytes);

                WriteU16Le(buf, fnSubsetLenOffset, checked((ushort)(buf.Count - fnSubsetStart)));
            }

            WriteU16Le(buf, cfgTotalLenOffset, checked((ushort)(buf.Count - cfgSubsetStart)));
        }

        WriteU16Le(buf, setTotalLenOffset, checked((ushort)buf.Count));
        return buf.ToArray();
    }

    private static void AppendLangIdFrame(List<byte> table)
    {
        table.Add(4);
        table.Add(DescTypeString);
        table.Add(0x09); // US English 0x0409 (LE)
        table.Add(0x04);
    }

    private static byte AppendStringFrame(
        List<byte> table,
        string text,
        ref byte nextIndex,
        SourceRef src,
        string fieldLabel,
        ValidationContext ctx,
        ref bool failed)
    {
        if (nextIndex == byte.MaxValue)
        {
            ctx.Error(src, "OSCFG_VALUE_RANGE", $"{fieldLabel}: USB string descriptor index exceeded 254.");
            failed = true;
            return 0;
        }

        byte[] utf16 = Encoding.Unicode.GetBytes(text);
        if (utf16.Length + 2 > 254)
        {
            ctx.Error(src, "OSCFG_VALUE_RANGE",
                $"{fieldLabel}: USB string descriptor length ({utf16.Length + 2} B) exceeds 254 B.");
            failed = true;
            return 0;
        }

        byte idx = nextIndex++;
        table.Add((byte)(utf16.Length + 2));
        table.Add(DescTypeString);
        table.AddRange(utf16);
        return idx;
    }

    private static void ValidateIdentity(
        UsbDeviceIdentity id,
        string devName,
        SourceRef src,
        ValidationContext ctx,
        ref bool failed)
    {
        if (id.VendorId == 0 || id.ProductId == 0)
        {
            ctx.Error(src, "OSCFG_VALUE_RANGE",
                $"USB controller '{devName}' VendorId (0x{id.VendorId:X4}) and ProductId (0x{id.ProductId:X4}) must be non-zero.");
            failed = true;
        }
        if (string.IsNullOrWhiteSpace(id.Manufacturer))
        {
            ctx.Error(src, "OSCFG_CONFIG_MISSING", $"USB controller '{devName}' Identity.Manufacturer must not be empty.");
            failed = true;
        }
        if (string.IsNullOrWhiteSpace(id.Product))
        {
            ctx.Error(src, "OSCFG_CONFIG_MISSING", $"USB controller '{devName}' Identity.Product must not be empty.");
            failed = true;
        }
        if (string.IsNullOrWhiteSpace(id.DefaultSerial) || id.DefaultSerial.Length > 32 ||
            id.DefaultSerial.Any(static c => c is < ' ' or > '~'))
        {
            ctx.Error(src, "OSCFG_VALUE_RANGE",
                $"USB controller '{devName}' Identity.DefaultSerial must be 1..32 printable ASCII characters.");
            failed = true;
        }
        if (id.MaxPowerMa > 500)
        {
            ctx.Error(src, "OSCFG_VALUE_RANGE",
                $"USB controller '{devName}' Identity.MaxPowerMa ({id.MaxPowerMa}) exceeds USB 2.0 maximum (500 mA).");
            failed = true;
        }
    }

    private static bool TryParseUnicastLocalMac(string? raw, out byte[] macBytes, out string macHex12, out string error)
    {
        macBytes = [];
        macHex12 = string.Empty;
        error = string.Empty;

        if (string.IsNullOrWhiteSpace(raw))
        {
            error = "MAC address must not be empty.";
            return false;
        }

        string trimmed = raw.Trim();
        byte[] bytes = new byte[6];
        if (trimmed.Contains(':') || trimmed.Contains('-'))
        {
            char sep = trimmed.Contains(':') ? ':' : '-';
            string[] parts = trimmed.Split(sep);
            if (parts.Length != 6)
            {
                error = "MAC address must contain 6 octets.";
                return false;
            }
            for (int i = 0; i < 6; i++)
            {
                if (parts[i].Length != 2 || !byte.TryParse(parts[i], NumberStyles.HexNumber, CultureInfo.InvariantCulture, out bytes[i]))
                {
                    error = $"Invalid hex octet '{parts[i]}'.";
                    return false;
                }
            }
        }
        else if (trimmed.Length == 12)
        {
            for (int i = 0; i < 6; i++)
            {
                if (!byte.TryParse(trimmed.AsSpan(i * 2, 2), NumberStyles.HexNumber, CultureInfo.InvariantCulture, out bytes[i]))
                {
                    error = "Invalid 12-digit hex MAC address.";
                    return false;
                }
            }
        }
        else
        {
            error = "Expected format 'xx:xx:xx:xx:xx:xx', 'xx-xx-xx-xx-xx-xx', or 12 hex digits.";
            return false;
        }

        if ((bytes[0] & 0x03) != 0x02)
        {
            error = $"First octet 0x{bytes[0]:X2} must be locally administered unicast ((b0 & 0x03) == 0x02).";
            return false;
        }

        macBytes = bytes;
        macHex12 = Convert.ToHexString(bytes); // Uppercase 12-char hex per CDC-NCM spec.
        return true;
    }

    private static byte FindLowestFreeEndpoint(bool[] used)
    {
        for (int ep = 1; ep < used.Length; ep++)
        {
            if (!used[ep])
                return (byte)ep;
        }
        return 0;
    }

    private static int AlignUp(int value, int align) => ((value + align - 1) / align) * align;

    private static void AppendU16Le(List<byte> buf, ushort val)
    {
        buf.Add((byte)(val & 0xFF));
        buf.Add((byte)((val >> 8) & 0xFF));
    }

    private static void AppendU32Le(List<byte> buf, uint val)
    {
        buf.Add((byte)(val & 0xFF));
        buf.Add((byte)((val >> 8) & 0xFF));
        buf.Add((byte)((val >> 16) & 0xFF));
        buf.Add((byte)((val >> 24) & 0xFF));
    }

    private static void WriteU16Le(List<byte> buf, int offset, ushort val)
    {
        buf[offset] = (byte)(val & 0xFF);
        buf[offset + 1] = (byte)((val >> 8) & 0xFF);
    }

    private static SourceRef NormalizeSrc(SourceRef? src, string fallbackFile, string? fallbackMember, string? sourceRootDirectory)
    {
        SourceRef raw = src ?? new SourceRef(fallbackFile, string.IsNullOrWhiteSpace(fallbackMember) ? "Devices" : fallbackMember);
        return DiagnosticFormatter.NormalizeSourceRef(raw, sourceRootDirectory);
    }
}
