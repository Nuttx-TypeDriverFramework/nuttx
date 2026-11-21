// Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit.
#nullable enable
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using Nuttx.PlatformConfig.Schema;
namespace Nuttx.PlatformConfig;

public abstract class SourceValue
{
    private protected SourceValue() { }
    public abstract SourceKey Key { get; }
}

public sealed class AdcCapabilitiesValue : SourceValue
{
    public override SourceKey Key => new(0u, 1000u);
    public uint MaximumChannels { get; }
    public uint ResolutionMask { get; }
    public uint DifferentialSupported { get; }
    public uint StreamSupported { get; }
    public ulong MaximumFrameRateHz { get; }
    public uint TimestampKind { get; }
    public uint Reserved { get; }
    public uint NativeStorageBytes { get; }
    public uint NativeSignedEncoding { get; }
    public AdcCapabilitiesValue(uint maximumChannels, uint resolutionMask, uint differentialSupported, uint streamSupported, ulong maximumFrameRateHz, uint timestampKind, uint reserved, uint nativeStorageBytes, uint nativeSignedEncoding)
    {
        MaximumChannels = maximumChannels;
        ResolutionMask = resolutionMask;
        DifferentialSupported = differentialSupported;
        StreamSupported = streamSupported;
        MaximumFrameRateHz = maximumFrameRateHz;
        TimestampKind = timestampKind;
        Reserved = reserved;
        NativeStorageBytes = nativeStorageBytes;
        NativeSignedEncoding = nativeSignedEncoding;
    }
}

public sealed class AudioCapsValue : SourceValue
{
    public override SourceKey Key => new(0u, 1009u);
    public uint DirectionMask { get; }
    public uint FormatMask { get; }
    public uint MaxChannels { get; }
    public uint MinSampleRateHz { get; }
    public uint MaxSampleRateHz { get; }
    public uint PeriodPoolCount { get; }
    public uint CapabilityMask { get; }
    public AudioCapsValue(uint directionMask, uint formatMask, uint maxChannels, uint minSampleRateHz, uint maxSampleRateHz, uint periodPoolCount, uint capabilityMask)
    {
        DirectionMask = directionMask;
        FormatMask = formatMask;
        MaxChannels = maxChannels;
        MinSampleRateHz = minSampleRateHz;
        MaxSampleRateHz = maxSampleRateHz;
        PeriodPoolCount = periodPoolCount;
        CapabilityMask = capabilityMask;
    }
}

public sealed class BlockCapsValue : SourceValue
{
    public override SourceKey Key => new(0u, 1087u);
    public uint CapabilityMask { get; }
    public uint MaxBlocksPerRequest { get; }
    public BlockCapsValue(uint capabilityMask, uint maxBlocksPerRequest)
    {
        CapabilityMask = capabilityMask;
        MaxBlocksPerRequest = maxBlocksPerRequest;
    }
}

public sealed class CameraCapsValue : SourceValue
{
    public override SourceKey Key => new(0u, 1094u);
    public uint FormatMask { get; }
    public uint MaxWidthPixels { get; }
    public uint MaxHeightPixels { get; }
    public uint FramePoolCount { get; }
    public CameraCapsValue(uint formatMask, uint maxWidthPixels, uint maxHeightPixels, uint framePoolCount)
    {
        FormatMask = formatMask;
        MaxWidthPixels = maxWidthPixels;
        MaxHeightPixels = maxHeightPixels;
        FramePoolCount = framePoolCount;
    }
}

public sealed class CanCapabilitiesValue : SourceValue
{
    public override SourceKey Key => new(0u, 1099u);
    public uint Flags { get; }
    public uint MaxSessions { get; }
    public uint MaxRequests { get; }
    public uint MaxFilters { get; }
    public uint RxQueueMax { get; }
    public uint NominalBitrateMax { get; }
    public uint DataBitrateMax { get; }
    public uint TxMailboxes { get; }
    public uint TimestampResolutionNs { get; }
    public CanCapabilitiesValue(uint flags, uint maxSessions, uint maxRequests, uint maxFilters, uint rxQueueMax, uint nominalBitrateMax, uint dataBitrateMax, uint txMailboxes, uint timestampResolutionNs)
    {
        Flags = flags;
        MaxSessions = maxSessions;
        MaxRequests = maxRequests;
        MaxFilters = maxFilters;
        RxQueueMax = rxQueueMax;
        NominalBitrateMax = nominalBitrateMax;
        DataBitrateMax = dataBitrateMax;
        TxMailboxes = txMailboxes;
        TimestampResolutionNs = timestampResolutionNs;
    }
}

public sealed class CrcCapabilitiesValue : SourceValue
{
    public override SourceKey Key => new(0u, 1113u);
    public uint WidthMaskLow { get; }
    public uint WidthMaskHigh { get; }
    public uint ArbitraryPolynomial { get; }
    public uint IncrementalSupported { get; }
    public uint SoftwareRouteEnabled { get; }
    public uint Reserved { get; }
    public CrcCapabilitiesValue(uint widthMaskLow, uint widthMaskHigh, uint arbitraryPolynomial, uint incrementalSupported, uint softwareRouteEnabled, uint reserved)
    {
        WidthMaskLow = widthMaskLow;
        WidthMaskHigh = widthMaskHigh;
        ArbitraryPolynomial = arbitraryPolynomial;
        IncrementalSupported = incrementalSupported;
        SoftwareRouteEnabled = softwareRouteEnabled;
        Reserved = reserved;
    }
}

public sealed class DacCapabilitiesValue : SourceValue
{
    public override SourceKey Key => new(0u, 1117u);
    public uint ResolutionBits { get; }
    public uint MaximumChannels { get; }
    public uint StreamSupported { get; }
    public uint AtomicGroupSupported { get; }
    public ulong MaximumFrameRateHz { get; }
    public DacCapabilitiesValue(uint resolutionBits, uint maximumChannels, uint streamSupported, uint atomicGroupSupported, ulong maximumFrameRateHz)
    {
        ResolutionBits = resolutionBits;
        MaximumChannels = maximumChannels;
        StreamSupported = streamSupported;
        AtomicGroupSupported = atomicGroupSupported;
        MaximumFrameRateHz = maximumFrameRateHz;
    }
}

public sealed class DisplayCapsValue : SourceValue
{
    public override SourceKey Key => new(0u, 1130u);
    public uint FormatMask { get; }
    public uint MaxWidthPixels { get; }
    public uint MaxHeightPixels { get; }
    public uint SurfacePoolCount { get; }
    public DisplayCapsValue(uint formatMask, uint maxWidthPixels, uint maxHeightPixels, uint surfacePoolCount)
    {
        FormatMask = formatMask;
        MaxWidthPixels = maxWidthPixels;
        MaxHeightPixels = maxHeightPixels;
        SurfacePoolCount = surfacePoolCount;
    }
}

public sealed class EntropyCapabilitiesValue : SourceValue
{
    public override SourceKey Key => new(0u, 1136u);
    public uint SourceKind { get; }
    public uint HealthReportSupported { get; }
    public uint StartupTestSupported { get; }
    public uint MaximumRequestBytes { get; }
    public ulong EstimatedBytesPerSecond { get; }
    public EntropyCapabilitiesValue(uint sourceKind, uint healthReportSupported, uint startupTestSupported, uint maximumRequestBytes, ulong estimatedBytesPerSecond)
    {
        SourceKind = sourceKind;
        HealthReportSupported = healthReportSupported;
        StartupTestSupported = startupTestSupported;
        MaximumRequestBytes = maximumRequestBytes;
        EstimatedBytesPerSecond = estimatedBytesPerSecond;
    }
}

public sealed class NetCapsValue : SourceValue
{
    public override SourceKey Key => new(0u, 1140u);
    public uint CapabilityMask { get; }
    public uint MaxFrameBytes { get; }
    public uint TxPoolPackets { get; }
    public uint RxPoolPackets { get; }
    public NetCapsValue(uint capabilityMask, uint maxFrameBytes, uint txPoolPackets, uint rxPoolPackets)
    {
        CapabilityMask = capabilityMask;
        MaxFrameBytes = maxFrameBytes;
        TxPoolPackets = txPoolPackets;
        RxPoolPackets = rxPoolPackets;
    }
}

public sealed class FmcCapsValue : SourceValue
{
    public override SourceKey Key => new(0u, 1149u);
    public uint MaximumBanks { get; }
    public uint SupportedKindMask { get; }
    public uint DataWidthMask { get; }
    public uint TimingCycleMax { get; }
    public uint SharedTimingMask { get; }
    public uint SupportsRuntimeRetention { get; }
    public uint RefreshCounterMinCycles { get; }
    public uint RefreshCounterMaxCycles { get; }
    public uint RefreshFixedLatencyCycles { get; }
    public FmcCapsValue(uint maximumBanks, uint supportedKindMask, uint dataWidthMask, uint timingCycleMax, uint sharedTimingMask, uint supportsRuntimeRetention, uint refreshCounterMinCycles, uint refreshCounterMaxCycles, uint refreshFixedLatencyCycles)
    {
        MaximumBanks = maximumBanks;
        SupportedKindMask = supportedKindMask;
        DataWidthMask = dataWidthMask;
        TimingCycleMax = timingCycleMax;
        SharedTimingMask = sharedTimingMask;
        SupportsRuntimeRetention = supportsRuntimeRetention;
        RefreshCounterMinCycles = refreshCounterMinCycles;
        RefreshCounterMaxCycles = refreshCounterMaxCycles;
        RefreshFixedLatencyCycles = refreshFixedLatencyCycles;
    }
}

public sealed class GpioCapabilitiesValue : SourceValue
{
    public override SourceKey Key => new(0u, 1155u);
    public uint DirectionMask { get; }
    public uint DriveMask { get; }
    public uint PullMask { get; }
    public uint EdgeMask { get; }
    public ulong MinimumDebounceNs { get; }
    public uint TimestampKind { get; }
    public uint AtomicInitialValue { get; }
    public GpioCapabilitiesValue(uint directionMask, uint driveMask, uint pullMask, uint edgeMask, ulong minimumDebounceNs, uint timestampKind, uint atomicInitialValue)
    {
        DirectionMask = directionMask;
        DriveMask = driveMask;
        PullMask = pullMask;
        EdgeMask = edgeMask;
        MinimumDebounceNs = minimumDebounceNs;
        TimestampKind = timestampKind;
        AtomicInitialValue = atomicInitialValue;
    }
}

public sealed class I2cCapabilitiesValue : SourceValue
{
    public override SourceKey Key => new(0u, 1159u);
    public uint Flags { get; }
    public uint FrequencyMaxHz { get; }
    public uint MaxMessages { get; }
    public uint MaxBytesPerMessage { get; }
    public uint MaxRequests { get; }
    public uint Reserved { get; }
    public I2cCapabilitiesValue(uint flags, uint frequencyMaxHz, uint maxMessages, uint maxBytesPerMessage, uint maxRequests, uint reserved)
    {
        Flags = flags;
        FrequencyMaxHz = frequencyMaxHz;
        MaxMessages = maxMessages;
        MaxBytesPerMessage = maxBytesPerMessage;
        MaxRequests = maxRequests;
        Reserved = reserved;
    }
}

public sealed class MemoryGeometryValue : SourceValue
{
    public override SourceKey Key => new(0u, 1187u);
    public uint RowBits { get; }
    public uint ColumnBits { get; }
    public uint InternalBankCount { get; }
    public uint DataWidthBits { get; }
    public uint RankCount { get; }
    public ulong CapacityBytes { get; }
    public ulong MappedBase { get; }
    public MemoryGeometryValue(uint rowBits, uint columnBits, uint internalBankCount, uint dataWidthBits, uint rankCount, ulong capacityBytes, ulong mappedBase)
    {
        RowBits = rowBits;
        ColumnBits = columnBits;
        InternalBankCount = internalBankCount;
        DataWidthBits = dataWidthBits;
        RankCount = rankCount;
        CapacityBytes = capacityBytes;
        MappedBase = mappedBase;
    }
}

public sealed class MemoryRetentionCapsValue : SourceValue
{
    public override SourceKey Key => new(0u, 1188u);
    public uint SupportsSelfRefresh { get; }
    public uint SupportsRetention { get; }
    public uint RuntimeTimingChange { get; }
    public uint InternalExecutionHook { get; }
    public MemoryRetentionCapsValue(uint supportsSelfRefresh, uint supportsRetention, uint runtimeTimingChange, uint internalExecutionHook)
    {
        SupportsSelfRefresh = supportsSelfRefresh;
        SupportsRetention = supportsRetention;
        RuntimeTimingChange = runtimeTimingChange;
        InternalExecutionHook = internalExecutionHook;
    }
}

public sealed class MtdCapsValue : SourceValue
{
    public override SourceKey Key => new(0u, 1190u);
    public uint CapabilityMask { get; }
    public uint MaxTransferBytes { get; }
    public MtdCapsValue(uint capabilityMask, uint maxTransferBytes)
    {
        CapabilityMask = capabilityMask;
        MaxTransferBytes = maxTransferBytes;
    }
}

public sealed class ClockCapabilitiesValue : SourceValue
{
    public override SourceKey Key => new(0u, 1221u);
    public uint OutputId { get; }
    public uint Flags { get; }
    public ulong MinimumRateHz { get; }
    public ulong MaximumRateHz { get; }
    public IReadOnlyList<uint> Parents { get; }
    public uint ParentCount { get; }
    public uint ApplyPhaseMask { get; }
    public ClockCapabilitiesValue(uint outputId, uint flags, ulong minimumRateHz, ulong maximumRateHz, IReadOnlyList<uint> parents, uint parentCount, uint applyPhaseMask)
    {
        OutputId = outputId;
        Flags = flags;
        MinimumRateHz = minimumRateHz;
        MaximumRateHz = maximumRateHz;
        Parents = parents is null ? throw new ArgumentNullException(nameof(parents)) : Array.AsReadOnly(parents.ToArray());
        ParentCount = parentCount;
        ApplyPhaseMask = applyPhaseMask;
        if ((ulong)Parents.Count != (ulong)ParentCount) throw new ArgumentException("capability span count mismatch");
    }
}

public sealed class IrqCapabilitiesValue : SourceValue
{
    public override SourceKey Key => new(0u, 1226u);
    public uint PriorityCount { get; }
    public uint CpuCount { get; }
    public uint TriggerMask { get; }
    public uint SupportsShared { get; }
    public IrqCapabilitiesValue(uint priorityCount, uint cpuCount, uint triggerMask, uint supportsShared)
    {
        PriorityCount = priorityCount;
        CpuCount = cpuCount;
        TriggerMask = triggerMask;
        SupportsShared = supportsShared;
    }
}

public sealed class PinCapabilitiesValue : SourceValue
{
    public override SourceKey Key => new(0u, 1230u);
    public uint SupportsReadback { get; }
    public uint SupportsSleep { get; }
    public uint MaximumPinCount { get; }
    public uint Reserved { get; }
    public PinCapabilitiesValue(uint supportsReadback, uint supportsSleep, uint maximumPinCount, uint reserved)
    {
        SupportsReadback = supportsReadback;
        SupportsSleep = supportsSleep;
        MaximumPinCount = maximumPinCount;
        Reserved = reserved;
    }
}

public sealed class PowerDomainCapabilitiesValue : SourceValue
{
    public override SourceKey Key => new(0u, 1236u);
    public uint StateMask { get; }
    public uint PreservesMemory { get; }
    public ulong MinimumTransitionNs { get; }
    public PowerDomainCapabilitiesValue(uint stateMask, uint preservesMemory, ulong minimumTransitionNs)
    {
        StateMask = stateMask;
        PreservesMemory = preservesMemory;
        MinimumTransitionNs = minimumTransitionNs;
    }
}

public sealed class RegulatorCapabilitiesValue : SourceValue
{
    public override SourceKey Key => new(0u, 1240u);
    public uint MinimumUv { get; }
    public uint MaximumUv { get; }
    public uint StepUv { get; }
    public uint CanDisable { get; }
    public uint CanChangeWhileEnabled { get; }
    public uint SupportsReadback { get; }
    public IReadOnlyList<uint> SupportedUv { get; }
    public uint SupportedUvCount { get; }
    public uint Reserved { get; }
    public RegulatorCapabilitiesValue(uint minimumUv, uint maximumUv, uint stepUv, uint canDisable, uint canChangeWhileEnabled, uint supportsReadback, IReadOnlyList<uint> supportedUv, uint supportedUvCount, uint reserved)
    {
        MinimumUv = minimumUv;
        MaximumUv = maximumUv;
        StepUv = stepUv;
        CanDisable = canDisable;
        CanChangeWhileEnabled = canChangeWhileEnabled;
        SupportsReadback = supportsReadback;
        SupportedUv = supportedUv is null ? throw new ArgumentNullException(nameof(supportedUv)) : Array.AsReadOnly(supportedUv.ToArray());
        SupportedUvCount = supportedUvCount;
        Reserved = reserved;
        if ((ulong)SupportedUv.Count != (ulong)SupportedUvCount) throw new ArgumentException("capability span count mismatch");
    }
}

public sealed class ResetCapabilitiesValue : SourceValue
{
    public override SourceKey Key => new(0u, 1244u);
    public uint CanAssert { get; }
    public uint CanPulse { get; }
    public ulong MinimumPulseNs { get; }
    public ulong MaximumPulseNs { get; }
    public ResetCapabilitiesValue(uint canAssert, uint canPulse, ulong minimumPulseNs, ulong maximumPulseNs)
    {
        CanAssert = canAssert;
        CanPulse = canPulse;
        MinimumPulseNs = minimumPulseNs;
        MaximumPulseNs = maximumPulseNs;
    }
}

public sealed class PwmCapabilitiesValue : SourceValue
{
    public override SourceKey Key => new(0u, 1250u);
    public ulong MinimumPeriodNs { get; }
    public ulong MaximumPeriodNs { get; }
    public ulong TickNs { get; }
    public uint ComplementarySupported { get; }
    public uint AtomicGroupUpdate { get; }
    public ulong MaximumDeadtimeNs { get; }
    public ulong TickHzNumerator { get; }
    public ulong TickHzDenominator { get; }
    public PwmCapabilitiesValue(ulong minimumPeriodNs, ulong maximumPeriodNs, ulong tickNs, uint complementarySupported, uint atomicGroupUpdate, ulong maximumDeadtimeNs, ulong tickHzNumerator, ulong tickHzDenominator)
    {
        MinimumPeriodNs = minimumPeriodNs;
        MaximumPeriodNs = maximumPeriodNs;
        TickNs = tickNs;
        ComplementarySupported = complementarySupported;
        AtomicGroupUpdate = atomicGroupUpdate;
        MaximumDeadtimeNs = maximumDeadtimeNs;
        TickHzNumerator = tickHzNumerator;
        TickHzDenominator = tickHzDenominator;
    }
}

public sealed class QspiCapsValue : SourceValue
{
    public override SourceKey Key => new(0u, 1255u);
    public uint WidthMask { get; }
    public uint RateMask { get; }
    public uint InstructionBitsMask { get; }
    public uint AddressBitsMask { get; }
    public uint AlternateBitsMask { get; }
    public uint MaximumDummyCycles { get; }
    public uint MaximumTransferBytes { get; }
    public uint SupportsDqs { get; }
    public uint SupportsMapping { get; }
    public uint SupportsDma { get; }
    public uint ExecutionMask { get; }
    public uint DmaCommandOnlyIrq { get; }
    public ulong MaximumClockHz { get; }
    public QspiCapsValue(uint widthMask, uint rateMask, uint instructionBitsMask, uint addressBitsMask, uint alternateBitsMask, uint maximumDummyCycles, uint maximumTransferBytes, uint supportsDqs, uint supportsMapping, uint supportsDma, uint executionMask, uint dmaCommandOnlyIrq, ulong maximumClockHz)
    {
        WidthMask = widthMask;
        RateMask = rateMask;
        InstructionBitsMask = instructionBitsMask;
        AddressBitsMask = addressBitsMask;
        AlternateBitsMask = alternateBitsMask;
        MaximumDummyCycles = maximumDummyCycles;
        MaximumTransferBytes = maximumTransferBytes;
        SupportsDqs = supportsDqs;
        SupportsMapping = supportsMapping;
        SupportsDma = supportsDma;
        ExecutionMask = executionMask;
        DmaCommandOnlyIrq = dmaCommandOnlyIrq;
        MaximumClockHz = maximumClockHz;
    }
}

public sealed class RtcCapabilitiesValue : SourceValue
{
    public override SourceKey Key => new(0u, 1268u);
    public ushort MinimumYear { get; }
    public ushort MaximumYear { get; }
    public uint AlarmCount { get; }
    public ulong ResolutionNs { get; }
    public int MinimumCorrectionPpb { get; }
    public int MaximumCorrectionPpb { get; }
    public uint RetainedOnReset { get; }
    public uint RetainedWithoutMainPower { get; }
    public RtcCapabilitiesValue(ushort minimumYear, ushort maximumYear, uint alarmCount, ulong resolutionNs, int minimumCorrectionPpb, int maximumCorrectionPpb, uint retainedOnReset, uint retainedWithoutMainPower)
    {
        MinimumYear = minimumYear;
        MaximumYear = maximumYear;
        AlarmCount = alarmCount;
        ResolutionNs = resolutionNs;
        MinimumCorrectionPpb = minimumCorrectionPpb;
        MaximumCorrectionPpb = maximumCorrectionPpb;
        RetainedOnReset = retainedOnReset;
        RetainedWithoutMainPower = retainedWithoutMainPower;
    }
}

public sealed class SdHostCapsValue : SourceValue
{
    public override SourceKey Key => new(0u, 1277u);
    public uint ProtocolMask { get; }
    public uint BusWidthMask { get; }
    public uint TimingMask { get; }
    public uint MaxBusHz { get; }
    public uint MaxBlocksPerRequest { get; }
    public uint MediaEventCapacity { get; }
    public SdHostCapsValue(uint protocolMask, uint busWidthMask, uint timingMask, uint maxBusHz, uint maxBlocksPerRequest, uint mediaEventCapacity)
    {
        ProtocolMask = protocolMask;
        BusWidthMask = busWidthMask;
        TimingMask = timingMask;
        MaxBusHz = maxBusHz;
        MaxBlocksPerRequest = maxBlocksPerRequest;
        MediaEventCapacity = mediaEventCapacity;
    }
}

public sealed class SensorCapabilitiesValue : SourceValue
{
    public override SourceKey Key => new(0u, 1282u);
    public uint ChannelCount { get; }
    public uint BatchSupported { get; }
    public uint TriggerSupported { get; }
    public uint TimestampKind { get; }
    public ulong MinimumIntervalNs { get; }
    public SensorCapabilitiesValue(uint channelCount, uint batchSupported, uint triggerSupported, uint timestampKind, ulong minimumIntervalNs)
    {
        ChannelCount = channelCount;
        BatchSupported = batchSupported;
        TriggerSupported = triggerSupported;
        TimestampKind = timestampKind;
        MinimumIntervalNs = minimumIntervalNs;
    }
}

public sealed class SpiCapabilitiesValue : SourceValue
{
    public override SourceKey Key => new(0u, 1291u);
    public uint Flags { get; }
    public uint Reserved0 { get; }
    public ulong WordBitsMask { get; }
    public uint FrequencyMinHz { get; }
    public uint FrequencyMaxHz { get; }
    public uint MaxSegments { get; }
    public uint MaxWordsPerSegment { get; }
    public uint MaxRequests { get; }
    public uint Reserved1 { get; }
    public SpiCapabilitiesValue(uint flags, uint reserved0, ulong wordBitsMask, uint frequencyMinHz, uint frequencyMaxHz, uint maxSegments, uint maxWordsPerSegment, uint maxRequests, uint reserved1)
    {
        Flags = flags;
        Reserved0 = reserved0;
        WordBitsMask = wordBitsMask;
        FrequencyMinHz = frequencyMinHz;
        FrequencyMaxHz = frequencyMaxHz;
        MaxSegments = maxSegments;
        MaxWordsPerSegment = maxWordsPerSegment;
        MaxRequests = maxRequests;
        Reserved1 = reserved1;
    }
}

public sealed class TimerCapabilitiesValue : SourceValue
{
    public override SourceKey Key => new(0u, 1300u);
    public ulong ResolutionNs { get; }
    public ulong MinimumPeriodNs { get; }
    public ulong MaximumPeriodNs { get; }
    public uint CaptureSupported { get; }
    public uint CounterBits { get; }
    public uint TimestampKind { get; }
    public uint Reserved { get; }
    public TimerCapabilitiesValue(ulong resolutionNs, ulong minimumPeriodNs, ulong maximumPeriodNs, uint captureSupported, uint counterBits, uint timestampKind, uint reserved)
    {
        ResolutionNs = resolutionNs;
        MinimumPeriodNs = minimumPeriodNs;
        MaximumPeriodNs = maximumPeriodNs;
        CaptureSupported = captureSupported;
        CounterBits = counterBits;
        TimestampKind = timestampKind;
        Reserved = reserved;
    }
}

public sealed class UartCapabilitiesValue : SourceValue
{
    public override SourceKey Key => new(0u, 1305u);
    public uint Flags { get; }
    public uint BaudrateMin { get; }
    public uint BaudrateMax { get; }
    public uint DataBitsMask { get; }
    public uint RxRingMaxBytes { get; }
    public uint RxChunkMaxBytes { get; }
    public uint MaxTxBytes { get; }
    public uint MaxRequests { get; }
    public uint MaxPacketBytes { get; }
    public uint PacketPoolMaxCount { get; }
    public UartCapabilitiesValue(uint flags, uint baudrateMin, uint baudrateMax, uint dataBitsMask, uint rxRingMaxBytes, uint rxChunkMaxBytes, uint maxTxBytes, uint maxRequests, uint maxPacketBytes, uint packetPoolMaxCount)
    {
        Flags = flags;
        BaudrateMin = baudrateMin;
        BaudrateMax = baudrateMax;
        DataBitsMask = dataBitsMask;
        RxRingMaxBytes = rxRingMaxBytes;
        RxChunkMaxBytes = rxChunkMaxBytes;
        MaxTxBytes = maxTxBytes;
        MaxRequests = maxRequests;
        MaxPacketBytes = maxPacketBytes;
        PacketPoolMaxCount = packetPoolMaxCount;
    }
}

public sealed class UsbDeviceCapsValue : SourceValue
{
    public override SourceKey Key => new(0u, 1317u);
    public uint SpeedMask { get; }
    public uint CapabilityMask { get; }
    public uint EndpointTypeMask { get; }
    public uint MaxTransferBytes { get; }
    public uint MaxEndpoints { get; }
    public UsbDeviceCapsValue(uint speedMask, uint capabilityMask, uint endpointTypeMask, uint maxTransferBytes, uint maxEndpoints)
    {
        SpeedMask = speedMask;
        CapabilityMask = capabilityMask;
        EndpointTypeMask = endpointTypeMask;
        MaxTransferBytes = maxTransferBytes;
        MaxEndpoints = maxEndpoints;
    }
}

public sealed class UsbHostCapsValue : SourceValue
{
    public override SourceKey Key => new(0u, 1325u);
    public uint SpeedMask { get; }
    public uint CapabilityMask { get; }
    public uint TransferTypeMask { get; }
    public uint MaxTransferBytes { get; }
    public uint MaxIsoPackets { get; }
    public UsbHostCapsValue(uint speedMask, uint capabilityMask, uint transferTypeMask, uint maxTransferBytes, uint maxIsoPackets)
    {
        SpeedMask = speedMask;
        CapabilityMask = capabilityMask;
        TransferTypeMask = transferTypeMask;
        MaxTransferBytes = maxTransferBytes;
        MaxIsoPackets = maxIsoPackets;
    }
}

public sealed class WatchdogCapabilitiesValue : SourceValue
{
    public override SourceKey Key => new(0u, 1333u);
    public ulong MinimumTimeoutNs { get; }
    public ulong MaximumTimeoutNs { get; }
    public ulong ResolutionNs { get; }
    public uint Stoppable { get; }
    public uint WindowSupported { get; }
    public uint ReconfigureWhileRunning { get; }
    public uint ContinuesInSleep { get; }
    public WatchdogCapabilitiesValue(ulong minimumTimeoutNs, ulong maximumTimeoutNs, ulong resolutionNs, uint stoppable, uint windowSupported, uint reconfigureWhileRunning, uint continuesInSleep)
    {
        MinimumTimeoutNs = minimumTimeoutNs;
        MaximumTimeoutNs = maximumTimeoutNs;
        ResolutionNs = resolutionNs;
        Stoppable = stoppable;
        WindowSupported = windowSupported;
        ReconfigureWhileRunning = reconfigureWhileRunning;
        ContinuesInSleep = continuesInSleep;
    }
}

public sealed class SpiChipSelectTargetFactValue : SourceValue
{
    public override SourceKey Key => new(0u, 2130u);
    public uint ChipSelectId { get; }
    public uint Kind { get; }
    public uint PinProviderResourceId { get; }
    public uint PinId { get; }
    public uint ActiveLevel { get; }
    public uint ModeMask { get; }
    public uint WordBits { get; }
    public uint ExecutionMask { get; }
    public uint MaxRateHz { get; }
    public SpiChipSelectTargetFactValue(uint chipSelectId, uint kind, uint pinProviderResourceId, uint pinId, uint activeLevel, uint modeMask, uint wordBits, uint executionMask, uint maxRateHz)
    {
        ChipSelectId = chipSelectId;
        Kind = kind;
        PinProviderResourceId = pinProviderResourceId;
        PinId = pinId;
        ActiveLevel = activeLevel;
        ModeMask = modeMask;
        WordBits = wordBits;
        ExecutionMask = executionMask;
        MaxRateHz = maxRateHz;
    }
}

internal static class GeneratedSourceValueCatalog
{
    private static readonly IReadOnlyDictionary<Type, SourceKey> Keys =
        new Dictionary<Type, SourceKey>
        {
            [typeof(AdcCapabilitiesValue)] = new(0u, 1000u),
            [typeof(AudioCapsValue)] = new(0u, 1009u),
            [typeof(BlockCapsValue)] = new(0u, 1087u),
            [typeof(CameraCapsValue)] = new(0u, 1094u),
            [typeof(CanCapabilitiesValue)] = new(0u, 1099u),
            [typeof(CrcCapabilitiesValue)] = new(0u, 1113u),
            [typeof(DacCapabilitiesValue)] = new(0u, 1117u),
            [typeof(DisplayCapsValue)] = new(0u, 1130u),
            [typeof(EntropyCapabilitiesValue)] = new(0u, 1136u),
            [typeof(NetCapsValue)] = new(0u, 1140u),
            [typeof(FmcCapsValue)] = new(0u, 1149u),
            [typeof(GpioCapabilitiesValue)] = new(0u, 1155u),
            [typeof(I2cCapabilitiesValue)] = new(0u, 1159u),
            [typeof(MemoryGeometryValue)] = new(0u, 1187u),
            [typeof(MemoryRetentionCapsValue)] = new(0u, 1188u),
            [typeof(MtdCapsValue)] = new(0u, 1190u),
            [typeof(ClockCapabilitiesValue)] = new(0u, 1221u),
            [typeof(IrqCapabilitiesValue)] = new(0u, 1226u),
            [typeof(PinCapabilitiesValue)] = new(0u, 1230u),
            [typeof(PowerDomainCapabilitiesValue)] = new(0u, 1236u),
            [typeof(RegulatorCapabilitiesValue)] = new(0u, 1240u),
            [typeof(ResetCapabilitiesValue)] = new(0u, 1244u),
            [typeof(PwmCapabilitiesValue)] = new(0u, 1250u),
            [typeof(QspiCapsValue)] = new(0u, 1255u),
            [typeof(RtcCapabilitiesValue)] = new(0u, 1268u),
            [typeof(SdHostCapsValue)] = new(0u, 1277u),
            [typeof(SensorCapabilitiesValue)] = new(0u, 1282u),
            [typeof(SpiCapabilitiesValue)] = new(0u, 1291u),
            [typeof(TimerCapabilitiesValue)] = new(0u, 1300u),
            [typeof(UartCapabilitiesValue)] = new(0u, 1305u),
            [typeof(UsbDeviceCapsValue)] = new(0u, 1317u),
            [typeof(UsbHostCapsValue)] = new(0u, 1325u),
            [typeof(WatchdogCapabilitiesValue)] = new(0u, 1333u),
            [typeof(SpiChipSelectTargetFactValue)] = new(0u, 2130u),
        };
    internal static bool TryGet(Type type, out SourceKey key) => Keys.TryGetValue(type, out key);
}
internal static class GeneratedScalarSourceValueFactory
{
    internal static SourceValue Create(SourceKey key, IReadOnlyDictionary<uint, ulong> values)
    {
        if (key == new SourceKey(0u, 1000u))
            return new AdcCapabilitiesValue(checked((uint)values[2u]), checked((uint)values[3u]), checked((uint)values[4u]), checked((uint)values[5u]), values[6u], checked((uint)values[7u]), checked((uint)values[8u]), checked((uint)values[9u]), checked((uint)values[10u]));
        if (key == new SourceKey(0u, 1009u))
            return new AudioCapsValue(checked((uint)values[2u]), checked((uint)values[3u]), checked((uint)values[4u]), checked((uint)values[5u]), checked((uint)values[6u]), checked((uint)values[7u]), checked((uint)values[8u]));
        if (key == new SourceKey(0u, 1087u))
            return new BlockCapsValue(checked((uint)values[2u]), checked((uint)values[3u]));
        if (key == new SourceKey(0u, 1094u))
            return new CameraCapsValue(checked((uint)values[2u]), checked((uint)values[3u]), checked((uint)values[4u]), checked((uint)values[5u]));
        if (key == new SourceKey(0u, 1099u))
            return new CanCapabilitiesValue(checked((uint)values[2u]), checked((uint)values[3u]), checked((uint)values[4u]), checked((uint)values[5u]), checked((uint)values[6u]), checked((uint)values[7u]), checked((uint)values[8u]), checked((uint)values[9u]), checked((uint)values[10u]));
        if (key == new SourceKey(0u, 1113u))
            return new CrcCapabilitiesValue(checked((uint)values[2u]), checked((uint)values[3u]), checked((uint)values[4u]), checked((uint)values[5u]), checked((uint)values[6u]), checked((uint)values[7u]));
        if (key == new SourceKey(0u, 1117u))
            return new DacCapabilitiesValue(checked((uint)values[2u]), checked((uint)values[3u]), checked((uint)values[4u]), checked((uint)values[5u]), values[6u]);
        if (key == new SourceKey(0u, 1130u))
            return new DisplayCapsValue(checked((uint)values[2u]), checked((uint)values[3u]), checked((uint)values[4u]), checked((uint)values[5u]));
        if (key == new SourceKey(0u, 1136u))
            return new EntropyCapabilitiesValue(checked((uint)values[2u]), checked((uint)values[3u]), checked((uint)values[4u]), checked((uint)values[5u]), values[6u]);
        if (key == new SourceKey(0u, 1140u))
            return new NetCapsValue(checked((uint)values[2u]), checked((uint)values[3u]), checked((uint)values[4u]), checked((uint)values[5u]));
        if (key == new SourceKey(0u, 1149u))
            return new FmcCapsValue(checked((uint)values[2u]), checked((uint)values[3u]), checked((uint)values[4u]), checked((uint)values[5u]), checked((uint)values[6u]), checked((uint)values[7u]), checked((uint)values[8u]), checked((uint)values[9u]), checked((uint)values[10u]));
        if (key == new SourceKey(0u, 1155u))
            return new GpioCapabilitiesValue(checked((uint)values[2u]), checked((uint)values[3u]), checked((uint)values[4u]), checked((uint)values[5u]), values[6u], checked((uint)values[7u]), checked((uint)values[8u]));
        if (key == new SourceKey(0u, 1159u))
            return new I2cCapabilitiesValue(checked((uint)values[2u]), checked((uint)values[3u]), checked((uint)values[4u]), checked((uint)values[5u]), checked((uint)values[6u]), checked((uint)values[7u]));
        if (key == new SourceKey(0u, 1187u))
            return new MemoryGeometryValue(checked((uint)values[2u]), checked((uint)values[3u]), checked((uint)values[4u]), checked((uint)values[5u]), checked((uint)values[6u]), values[7u], values[8u]);
        if (key == new SourceKey(0u, 1188u))
            return new MemoryRetentionCapsValue(checked((uint)values[2u]), checked((uint)values[3u]), checked((uint)values[4u]), checked((uint)values[5u]));
        if (key == new SourceKey(0u, 1190u))
            return new MtdCapsValue(checked((uint)values[2u]), checked((uint)values[3u]));
        if (key == new SourceKey(0u, 1226u))
            return new IrqCapabilitiesValue(checked((uint)values[2u]), checked((uint)values[3u]), checked((uint)values[4u]), checked((uint)values[5u]));
        if (key == new SourceKey(0u, 1230u))
            return new PinCapabilitiesValue(checked((uint)values[2u]), checked((uint)values[3u]), checked((uint)values[4u]), checked((uint)values[5u]));
        if (key == new SourceKey(0u, 1236u))
            return new PowerDomainCapabilitiesValue(checked((uint)values[2u]), checked((uint)values[3u]), values[4u]);
        if (key == new SourceKey(0u, 1244u))
            return new ResetCapabilitiesValue(checked((uint)values[2u]), checked((uint)values[3u]), values[4u], values[5u]);
        if (key == new SourceKey(0u, 1250u))
            return new PwmCapabilitiesValue(values[2u], values[3u], values[4u], checked((uint)values[5u]), checked((uint)values[6u]), values[7u], values[8u], values[9u]);
        if (key == new SourceKey(0u, 1255u))
            return new QspiCapsValue(checked((uint)values[2u]), checked((uint)values[3u]), checked((uint)values[4u]), checked((uint)values[5u]), checked((uint)values[6u]), checked((uint)values[7u]), checked((uint)values[8u]), checked((uint)values[9u]), checked((uint)values[10u]), checked((uint)values[11u]), checked((uint)values[12u]), checked((uint)values[13u]), values[14u]);
        if (key == new SourceKey(0u, 1268u))
            return new RtcCapabilitiesValue(checked((ushort)values[2u]), checked((ushort)values[3u]), checked((uint)values[4u]), values[5u], checked((int)values[6u]), checked((int)values[7u]), checked((uint)values[8u]), checked((uint)values[9u]));
        if (key == new SourceKey(0u, 1277u))
            return new SdHostCapsValue(checked((uint)values[2u]), checked((uint)values[3u]), checked((uint)values[4u]), checked((uint)values[5u]), checked((uint)values[6u]), checked((uint)values[7u]));
        if (key == new SourceKey(0u, 1282u))
            return new SensorCapabilitiesValue(checked((uint)values[2u]), checked((uint)values[3u]), checked((uint)values[4u]), checked((uint)values[5u]), values[6u]);
        if (key == new SourceKey(0u, 1291u))
            return new SpiCapabilitiesValue(checked((uint)values[2u]), checked((uint)values[3u]), values[4u], checked((uint)values[5u]), checked((uint)values[6u]), checked((uint)values[7u]), checked((uint)values[8u]), checked((uint)values[9u]), checked((uint)values[10u]));
        if (key == new SourceKey(0u, 1300u))
            return new TimerCapabilitiesValue(values[2u], values[3u], values[4u], checked((uint)values[5u]), checked((uint)values[6u]), checked((uint)values[7u]), checked((uint)values[8u]));
        if (key == new SourceKey(0u, 1305u))
            return new UartCapabilitiesValue(checked((uint)values[2u]), checked((uint)values[3u]), checked((uint)values[4u]), checked((uint)values[5u]), checked((uint)values[6u]), checked((uint)values[7u]), checked((uint)values[8u]), checked((uint)values[9u]), checked((uint)values[10u]), checked((uint)values[11u]));
        if (key == new SourceKey(0u, 1317u))
            return new UsbDeviceCapsValue(checked((uint)values[2u]), checked((uint)values[3u]), checked((uint)values[4u]), checked((uint)values[5u]), checked((uint)values[6u]));
        if (key == new SourceKey(0u, 1325u))
            return new UsbHostCapsValue(checked((uint)values[2u]), checked((uint)values[3u]), checked((uint)values[4u]), checked((uint)values[5u]), checked((uint)values[6u]));
        if (key == new SourceKey(0u, 1333u))
            return new WatchdogCapabilitiesValue(values[2u], values[3u], values[4u], checked((uint)values[5u]), checked((uint)values[6u]), checked((uint)values[7u]), checked((uint)values[8u]));
        if (key == new SourceKey(0u, 2130u))
            return new SpiChipSelectTargetFactValue(checked((uint)values[1u]), checked((uint)values[2u]), checked((uint)values[3u]), checked((uint)values[4u]), checked((uint)values[5u]), checked((uint)values[6u]), checked((uint)values[7u]), checked((uint)values[8u]), checked((uint)values[9u]));
        throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: unsupported static fact {key}");
    }
}
