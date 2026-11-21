// Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit.
#nullable enable
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using Nuttx.PlatformConfig.Schema;
namespace Nuttx.PlatformConfig;

public enum PlatformCachePolicy : uint
{
    None = 0u,
    WriteThrough = 1u,
    WriteBack = 2u,
}

[Flags]
public enum PlatformCpuPermissions : uint
{
    Read = 1u,
    Write = 2u,
    Execute = 4u,
}

[Flags]
public enum PlatformMemoryUsageFlags : uint
{
    Heap = 1u,
    DmaPool = 2u,
    Code = 4u,
    Stack = 8u,
    Mapped = 16u,
}

public enum PlatformPlacementPurpose : uint
{
    Heap = 1u,
    DmaPool = 2u,
    FirmwareReserved = 3u,
    EarlyArena = 4u,
    ServiceBuffer = 5u,
}

public enum PlatformBootStage : uint
{
    SafeInternal = 1u,
    CoreClocks = 2u,
    ExternalMemory = 3u,
    ServiceProviders = 4u,
    Devices = 5u,
    Application = 6u,
}

public enum PlatformBootOperation : uint
{
    PrepareProvider = 1u,
    ActivateProvider = 2u,
    VerifyReady = 3u,
    ReleaseBootReservation = 4u,
}

public enum FmcTargetKind : uint
{
    Sdram = 1u,
    Sram = 2u,
    Nor = 3u,
    Nand = 4u,
    Lcd = 5u,
}

public enum FmcBurstType : uint
{
    Sequential = 0u,
    Interleaved = 1u,
}

public enum FmcWriteBurstMode : uint
{
    Programmed = 0u,
    Single = 1u,
}

public enum FmcInitOpcode : uint
{
    ClockEnable = 1u,
    PrechargeAll = 2u,
    AutoRefresh = 3u,
    LoadMode = 4u,
    SetRefresh = 5u,
    Delay = 6u,
    TargetReset = 7u,
    WaitReady = 8u,
}

public enum PlatformExternalMemoryKind : uint
{
    Sdram = 1u,
    Sram = 2u,
    Nor = 3u,
    Nand = 4u,
    QspiRam = 5u,
}

public enum PlatformResourceKind : uint
{
    Clock = 1u,
    Reset = 2u,
    Power = 3u,
    PinState = 4u,
    Irq = 5u,
    DmaRoute = 6u,
    MemoryDomain = 7u,
    Bus = 8u,
    Regulator = 9u,
}

public enum TransportMode : uint
{
    Pio = 1u,
    Irq = 2u,
    Dma = 3u,
}

public enum TransportDirection : uint
{
    None = 0u,
    Tx = 1u,
    Rx = 2u,
    Both = 3u,
}

public enum SpiMode : uint
{
    Mode0 = 0u,
    Mode1 = 1u,
    Mode2 = 2u,
    Mode3 = 3u,
}

public enum SpiBitOrder : uint
{
    MsbFirst = 0u,
    LsbFirst = 1u,
}

public enum RateGoalKind : uint
{
    Exact = 1u,
    Ceiling = 2u,
}

[Flags]
public enum FmcKindMask : uint
{
    Sdram = 2u,
    Sram = 4u,
    Nor = 8u,
    Nand = 16u,
    Lcd = 32u,
}

[Flags]
public enum FmcWidthMask : uint
{
    Width8 = 1u,
    Width16 = 2u,
    Width32 = 4u,
}

[Flags]
public enum FmcSharedTiming : uint
{
    Trcd = 1u,
    Trp = 2u,
    Tras = 4u,
    Trc = 8u,
    Txsr = 16u,
    Tmrd = 32u,
    Twr = 64u,
    Refresh = 128u,
    AddressSetup = 256u,
    AddressHold = 512u,
    DataSetup = 1024u,
    BusTurnaround = 2048u,
    Access = 4096u,
    Recovery = 8192u,
}

public enum UartRxMode : uint
{
    RawChunk = 0u,
    DelimitedPacket = 1u,
}

public enum UartDelimiter : uint
{
    None = 0u,
    Cr = 1u,
    Lf = 2u,
    CrLf = 3u,
}

public enum UartParity : uint
{
    None = 0u,
    Even = 1u,
    Odd = 2u,
}

public enum UartFlow : uint
{
    None = 0u,
    RtsCts = 1u,
}

public enum UartRs485 : uint
{
    Off = 0u,
    HalfDuplex = 1u,
}

public sealed class AdcChannelConfig : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1001u);
    private uint _ChannelId;
    public uint ChannelId { get => _ChannelId; set { ConfigRecordGuard.ThrowIfFrozen(this); _ChannelId = value; } }
    private uint _SampleCyclesX2;
    public uint SampleCyclesX2 { get => _SampleCyclesX2; set { ConfigRecordGuard.ThrowIfFrozen(this); _SampleCyclesX2 = value; } }
    private bool _Differential;
    public bool Differential { get => _Differential; set { ConfigRecordGuard.ThrowIfFrozen(this); _Differential = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(2u, ChannelId);
        visit(3u, SampleCyclesX2);
        visit(4u, Differential);
    }
    public static class Fields
    {
        public static ConfigMember<AdcChannelConfig, uint> ChannelId { get; } = new(new SourceKey(0u, 1001u), 2u, static (record, value) => record.ChannelId = value);
        public static ConfigMember<AdcChannelConfig, uint> SampleCyclesX2 { get; } = new(new SourceKey(0u, 1001u), 3u, static (record, value) => record.SampleCyclesX2 = value);
        public static ConfigMember<AdcChannelConfig, bool> Differential { get; } = new(new SourceKey(0u, 1001u), 4u, static (record, value) => record.Differential = value);
    }
}

public sealed class AdcConfig : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1003u);
    private IReadOnlyList<AdcChannelConfig> _Channels = Array.Empty<AdcChannelConfig>();
    public IReadOnlyList<AdcChannelConfig> Channels { get => _Channels; set { ConfigRecordGuard.ThrowIfFrozen(this); _Channels = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    private uint _ResolutionBits;
    public uint ResolutionBits { get => _ResolutionBits; set { ConfigRecordGuard.ThrowIfFrozen(this); _ResolutionBits = value; } }
    private IDeviceRef<TriggerSource>? _Trigger = default!;
    public IDeviceRef<TriggerSource>? Trigger { get => _Trigger; set { ConfigRecordGuard.ThrowIfFrozen(this); _Trigger = value; } }
    private Hertz _FrameRateHz;
    public Hertz FrameRateHz { get => _FrameRateHz; set { ConfigRecordGuard.ThrowIfFrozen(this); _FrameRateHz = value; } }
    private uint _OversampleRatio;
    public uint OversampleRatio { get => _OversampleRatio; set { ConfigRecordGuard.ThrowIfFrozen(this); _OversampleRatio = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
        foreach (var child in Channels) visit(child ?? throw new InvalidOperationException("OSCFG_REFERENCE: null AdcConfig.Channels child"));
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(2u, Channels);
        visit(4u, ResolutionBits);
        visit(5u, Trigger);
        visit(6u, FrameRateHz);
        visit(7u, OversampleRatio);
    }
    public static class Fields
    {
        public static ConfigMember<AdcConfig, IReadOnlyList<AdcChannelConfig>> Channels { get; } = new(new SourceKey(0u, 1003u), 2u, static (record, value) => record.Channels = value);
        public static ConfigMember<AdcConfig, uint> ResolutionBits { get; } = new(new SourceKey(0u, 1003u), 4u, static (record, value) => record.ResolutionBits = value);
        public static ConfigMember<AdcConfig, IDeviceRef<TriggerSource>?> Trigger { get; } = new(new SourceKey(0u, 1003u), 5u, static (record, value) => record.Trigger = value);
        public static ConfigMember<AdcConfig, Hertz> FrameRateHz { get; } = new(new SourceKey(0u, 1003u), 6u, static (record, value) => record.FrameRateHz = value);
        public static ConfigMember<AdcConfig, uint> OversampleRatio { get; } = new(new SourceKey(0u, 1003u), 7u, static (record, value) => record.OversampleRatio = value);
    }
}

public sealed class FmcInitCommand : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1045u);
    private FmcInitOpcode _Opcode;
    public FmcInitOpcode Opcode { get => _Opcode; set { ConfigRecordGuard.ThrowIfFrozen(this); _Opcode = value; } }
    private uint _BankMask;
    public uint BankMask { get => _BankMask; set { ConfigRecordGuard.ThrowIfFrozen(this); _BankMask = value; } }
    private uint _Count;
    public uint Count { get => _Count; set { ConfigRecordGuard.ThrowIfFrozen(this); _Count = value; } }
    private uint _Mode;
    public uint Mode { get => _Mode; set { ConfigRecordGuard.ThrowIfFrozen(this); _Mode = value; } }
    private Nanoseconds _MinimumDelayNs;
    public Nanoseconds MinimumDelayNs { get => _MinimumDelayNs; set { ConfigRecordGuard.ThrowIfFrozen(this); _MinimumDelayNs = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(1u, Opcode);
        visit(2u, BankMask);
        visit(3u, Count);
        visit(4u, Mode);
        visit(5u, MinimumDelayNs);
    }
    public static class Fields
    {
        public static ConfigMember<FmcInitCommand, FmcInitOpcode> Opcode { get; } = new(new SourceKey(0u, 1045u), 1u, static (record, value) => record.Opcode = value);
        public static ConfigMember<FmcInitCommand, uint> BankMask { get; } = new(new SourceKey(0u, 1045u), 2u, static (record, value) => record.BankMask = value);
        public static ConfigMember<FmcInitCommand, uint> Count { get; } = new(new SourceKey(0u, 1045u), 3u, static (record, value) => record.Count = value);
        public static ConfigMember<FmcInitCommand, uint> Mode { get; } = new(new SourceKey(0u, 1045u), 4u, static (record, value) => record.Mode = value);
        public static ConfigMember<FmcInitCommand, Nanoseconds> MinimumDelayNs { get; } = new(new SourceKey(0u, 1045u), 5u, static (record, value) => record.MinimumDelayNs = value);
    }
}

public sealed class FmcAsyncTiming : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1147u);
    private Nanoseconds _AddressSetupNs;
    public Nanoseconds AddressSetupNs { get => _AddressSetupNs; set { ConfigRecordGuard.ThrowIfFrozen(this); _AddressSetupNs = value; } }
    private Nanoseconds _AddressHoldNs;
    public Nanoseconds AddressHoldNs { get => _AddressHoldNs; set { ConfigRecordGuard.ThrowIfFrozen(this); _AddressHoldNs = value; } }
    private Nanoseconds _DataSetupNs;
    public Nanoseconds DataSetupNs { get => _DataSetupNs; set { ConfigRecordGuard.ThrowIfFrozen(this); _DataSetupNs = value; } }
    private Nanoseconds _BusTurnaroundNs;
    public Nanoseconds BusTurnaroundNs { get => _BusTurnaroundNs; set { ConfigRecordGuard.ThrowIfFrozen(this); _BusTurnaroundNs = value; } }
    private Nanoseconds _AccessNs;
    public Nanoseconds AccessNs { get => _AccessNs; set { ConfigRecordGuard.ThrowIfFrozen(this); _AccessNs = value; } }
    private Nanoseconds _RecoveryNs;
    public Nanoseconds RecoveryNs { get => _RecoveryNs; set { ConfigRecordGuard.ThrowIfFrozen(this); _RecoveryNs = value; } }
    private uint _WaitSignalMode;
    public uint WaitSignalMode { get => _WaitSignalMode; set { ConfigRecordGuard.ThrowIfFrozen(this); _WaitSignalMode = value; } }
    private bool _SynchronousMode;
    public bool SynchronousMode { get => _SynchronousMode; set { ConfigRecordGuard.ThrowIfFrozen(this); _SynchronousMode = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(1u, AddressSetupNs);
        visit(2u, AddressHoldNs);
        visit(3u, DataSetupNs);
        visit(4u, BusTurnaroundNs);
        visit(5u, AccessNs);
        visit(6u, RecoveryNs);
        visit(7u, WaitSignalMode);
        visit(8u, SynchronousMode);
    }
    public static class Fields
    {
        public static ConfigMember<FmcAsyncTiming, Nanoseconds> AddressSetupNs { get; } = new(new SourceKey(0u, 1147u), 1u, static (record, value) => record.AddressSetupNs = value);
        public static ConfigMember<FmcAsyncTiming, Nanoseconds> AddressHoldNs { get; } = new(new SourceKey(0u, 1147u), 2u, static (record, value) => record.AddressHoldNs = value);
        public static ConfigMember<FmcAsyncTiming, Nanoseconds> DataSetupNs { get; } = new(new SourceKey(0u, 1147u), 3u, static (record, value) => record.DataSetupNs = value);
        public static ConfigMember<FmcAsyncTiming, Nanoseconds> BusTurnaroundNs { get; } = new(new SourceKey(0u, 1147u), 4u, static (record, value) => record.BusTurnaroundNs = value);
        public static ConfigMember<FmcAsyncTiming, Nanoseconds> AccessNs { get; } = new(new SourceKey(0u, 1147u), 5u, static (record, value) => record.AccessNs = value);
        public static ConfigMember<FmcAsyncTiming, Nanoseconds> RecoveryNs { get; } = new(new SourceKey(0u, 1147u), 6u, static (record, value) => record.RecoveryNs = value);
        public static ConfigMember<FmcAsyncTiming, uint> WaitSignalMode { get; } = new(new SourceKey(0u, 1147u), 7u, static (record, value) => record.WaitSignalMode = value);
        public static ConfigMember<FmcAsyncTiming, bool> SynchronousMode { get; } = new(new SourceKey(0u, 1147u), 8u, static (record, value) => record.SynchronousMode = value);
    }
}

public sealed class FmcInitSequence : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1150u);
    private uint _FirstCommand;
    public uint FirstCommand { get => _FirstCommand; set { ConfigRecordGuard.ThrowIfFrozen(this); _FirstCommand = value; } }
    private uint _CommandCount;
    public uint CommandCount { get => _CommandCount; set { ConfigRecordGuard.ThrowIfFrozen(this); _CommandCount = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(1u, FirstCommand);
        visit(2u, CommandCount);
    }
    public static class Fields
    {
        public static ConfigMember<FmcInitSequence, uint> FirstCommand { get; } = new(new SourceKey(0u, 1150u), 1u, static (record, value) => record.FirstCommand = value);
        public static ConfigMember<FmcInitSequence, uint> CommandCount { get; } = new(new SourceKey(0u, 1150u), 2u, static (record, value) => record.CommandCount = value);
    }
}

public sealed class FmcOptions : IBindingOptions<FmcController>, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1152u);
    public uint BindingId => 65550u;
    public ContractVersion Schema => new(1, 0);
    private IReadOnlyList<FmcTargetDesc> _Targets = Array.Empty<FmcTargetDesc>();
    public IReadOnlyList<FmcTargetDesc> Targets { get => _Targets; set { ConfigRecordGuard.ThrowIfFrozen(this); _Targets = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    private IReadOnlyList<SdramTiming> _SdramTimings = Array.Empty<SdramTiming>();
    public IReadOnlyList<SdramTiming> SdramTimings { get => _SdramTimings; set { ConfigRecordGuard.ThrowIfFrozen(this); _SdramTimings = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    private IReadOnlyList<FmcAsyncTiming> _AsyncTimings = Array.Empty<FmcAsyncTiming>();
    public IReadOnlyList<FmcAsyncTiming> AsyncTimings { get => _AsyncTimings; set { ConfigRecordGuard.ThrowIfFrozen(this); _AsyncTimings = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    private IReadOnlyList<FmcInitSequence> _Sequences = Array.Empty<FmcInitSequence>();
    public IReadOnlyList<FmcInitSequence> Sequences { get => _Sequences; set { ConfigRecordGuard.ThrowIfFrozen(this); _Sequences = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    private IReadOnlyList<FmcInitCommand> _Commands = Array.Empty<FmcInitCommand>();
    public IReadOnlyList<FmcInitCommand> Commands { get => _Commands; set { ConfigRecordGuard.ThrowIfFrozen(this); _Commands = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
        foreach (var child in Targets) visit(child ?? throw new InvalidOperationException("OSCFG_REFERENCE: null FmcOptions.Targets child"));
        foreach (var child in SdramTimings) visit(child ?? throw new InvalidOperationException("OSCFG_REFERENCE: null FmcOptions.SdramTimings child"));
        foreach (var child in AsyncTimings) visit(child ?? throw new InvalidOperationException("OSCFG_REFERENCE: null FmcOptions.AsyncTimings child"));
        foreach (var child in Sequences) visit(child ?? throw new InvalidOperationException("OSCFG_REFERENCE: null FmcOptions.Sequences child"));
        foreach (var child in Commands) visit(child ?? throw new InvalidOperationException("OSCFG_REFERENCE: null FmcOptions.Commands child"));
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(4u, Targets);
        visit(5u, SdramTimings);
        visit(6u, AsyncTimings);
        visit(7u, Sequences);
        visit(8u, Commands);
    }
    public static class Fields
    {
        public static ConfigMember<FmcOptions, IReadOnlyList<FmcTargetDesc>> Targets { get; } = new(new SourceKey(0u, 1152u), 4u, static (record, value) => record.Targets = value);
        public static ConfigMember<FmcOptions, IReadOnlyList<SdramTiming>> SdramTimings { get; } = new(new SourceKey(0u, 1152u), 5u, static (record, value) => record.SdramTimings = value);
        public static ConfigMember<FmcOptions, IReadOnlyList<FmcAsyncTiming>> AsyncTimings { get; } = new(new SourceKey(0u, 1152u), 6u, static (record, value) => record.AsyncTimings = value);
        public static ConfigMember<FmcOptions, IReadOnlyList<FmcInitSequence>> Sequences { get; } = new(new SourceKey(0u, 1152u), 7u, static (record, value) => record.Sequences = value);
        public static ConfigMember<FmcOptions, IReadOnlyList<FmcInitCommand>> Commands { get; } = new(new SourceKey(0u, 1152u), 8u, static (record, value) => record.Commands = value);
    }
}

public sealed class FmcTargetDesc : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1153u);
    private IDeviceRef<FmcController> _ControllerDeviceId = default!;
    public IDeviceRef<FmcController> ControllerDeviceId { get => _ControllerDeviceId; set { ConfigRecordGuard.ThrowIfFrozen(this); _ControllerDeviceId = value; } }
    private IDeviceRef<FmcTarget> _TargetDeviceId = default!;
    public IDeviceRef<FmcTarget> TargetDeviceId { get => _TargetDeviceId; set { ConfigRecordGuard.ThrowIfFrozen(this); _TargetDeviceId = value; } }
    private BackingId _BackingId;
    public BackingId BackingId { get => _BackingId; set { ConfigRecordGuard.ThrowIfFrozen(this); _BackingId = value; } }
    private FmcTargetKind _Kind;
    public FmcTargetKind Kind { get => _Kind; set { ConfigRecordGuard.ThrowIfFrozen(this); _Kind = value; } }
    private uint _BankId;
    public uint BankId { get => _BankId; set { ConfigRecordGuard.ThrowIfFrozen(this); _BankId = value; } }
    private ResourceId _ClockResourceId;
    public ResourceId ClockResourceId { get => _ClockResourceId; set { ConfigRecordGuard.ThrowIfFrozen(this); _ClockResourceId = value; } }
    private ResourceId _PinGroupId;
    public ResourceId PinGroupId { get => _PinGroupId; set { ConfigRecordGuard.ThrowIfFrozen(this); _PinGroupId = value; } }
    private ResourceId _PowerResourceId;
    public ResourceId PowerResourceId { get => _PowerResourceId; set { ConfigRecordGuard.ThrowIfFrozen(this); _PowerResourceId = value; } }
    private MemoryGeometry _Geometry = default!;
    public MemoryGeometry Geometry { get => _Geometry; set { ConfigRecordGuard.ThrowIfFrozen(this); _Geometry = value; } }
    private uint _TimingIndex;
    public uint TimingIndex { get => _TimingIndex; set { ConfigRecordGuard.ThrowIfFrozen(this); _TimingIndex = value; } }
    private uint _InitializationSequenceIndex;
    public uint InitializationSequenceIndex { get => _InitializationSequenceIndex; set { ConfigRecordGuard.ThrowIfFrozen(this); _InitializationSequenceIndex = value; } }
    private uint _CasLatencyCycles;
    public uint CasLatencyCycles { get => _CasLatencyCycles; set { ConfigRecordGuard.ThrowIfFrozen(this); _CasLatencyCycles = value; } }
    private uint _BurstLength;
    public uint BurstLength { get => _BurstLength; set { ConfigRecordGuard.ThrowIfFrozen(this); _BurstLength = value; } }
    private FmcBurstType _BurstType;
    public FmcBurstType BurstType { get => _BurstType; set { ConfigRecordGuard.ThrowIfFrozen(this); _BurstType = value; } }
    private FmcWriteBurstMode _WriteBurstMode;
    public FmcWriteBurstMode WriteBurstMode { get => _WriteBurstMode; set { ConfigRecordGuard.ThrowIfFrozen(this); _WriteBurstMode = value; } }
    private uint _ReadPipeCycles;
    public uint ReadPipeCycles { get => _ReadPipeCycles; set { ConfigRecordGuard.ThrowIfFrozen(this); _ReadPipeCycles = value; } }
    private bool _ReadBurstEnabled;
    public bool ReadBurstEnabled { get => _ReadBurstEnabled; set { ConfigRecordGuard.ThrowIfFrozen(this); _ReadBurstEnabled = value; } }
    private Nanoseconds _PowerUpDelayNs;
    public Nanoseconds PowerUpDelayNs { get => _PowerUpDelayNs; set { ConfigRecordGuard.ThrowIfFrozen(this); _PowerUpDelayNs = value; } }
    private uint _RefreshRowCount;
    public uint RefreshRowCount { get => _RefreshRowCount; set { ConfigRecordGuard.ThrowIfFrozen(this); _RefreshRowCount = value; } }
    private uint _SdramModeRegister;
    public uint SdramModeRegister { get => _SdramModeRegister; set { ConfigRecordGuard.ThrowIfFrozen(this); _SdramModeRegister = value; } }
    private uint _EccMode;
    public uint EccMode { get => _EccMode; set { ConfigRecordGuard.ThrowIfFrozen(this); _EccMode = value; } }
    private Bytes _NandPageBytes;
    public Bytes NandPageBytes { get => _NandPageBytes; set { ConfigRecordGuard.ThrowIfFrozen(this); _NandPageBytes = value; } }
    private Bytes _NandSpareBytes;
    public Bytes NandSpareBytes { get => _NandSpareBytes; set { ConfigRecordGuard.ThrowIfFrozen(this); _NandSpareBytes = value; } }
    private uint _NandPagesPerBlock;
    public uint NandPagesPerBlock { get => _NandPagesPerBlock; set { ConfigRecordGuard.ThrowIfFrozen(this); _NandPagesPerBlock = value; } }
    private uint _LcdCommandOffset;
    public uint LcdCommandOffset { get => _LcdCommandOffset; set { ConfigRecordGuard.ThrowIfFrozen(this); _LcdCommandOffset = value; } }
    private uint _LcdDataOffset;
    public uint LcdDataOffset { get => _LcdDataOffset; set { ConfigRecordGuard.ThrowIfFrozen(this); _LcdDataOffset = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
        if (Geometry is not null) visit(Geometry);
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(1u, ControllerDeviceId);
        visit(2u, TargetDeviceId);
        visit(3u, BackingId);
        visit(4u, Kind);
        visit(5u, BankId);
        visit(6u, ClockResourceId);
        visit(7u, PinGroupId);
        visit(8u, PowerResourceId);
        visit(9u, Geometry);
        visit(10u, TimingIndex);
        visit(11u, InitializationSequenceIndex);
        visit(12u, CasLatencyCycles);
        visit(13u, BurstLength);
        visit(14u, BurstType);
        visit(15u, WriteBurstMode);
        visit(16u, ReadPipeCycles);
        visit(17u, ReadBurstEnabled);
        visit(18u, PowerUpDelayNs);
        visit(19u, RefreshRowCount);
        visit(20u, SdramModeRegister);
        visit(21u, EccMode);
        visit(22u, NandPageBytes);
        visit(23u, NandSpareBytes);
        visit(24u, NandPagesPerBlock);
        visit(25u, LcdCommandOffset);
        visit(26u, LcdDataOffset);
    }
    public static class Fields
    {
        public static ConfigMember<FmcTargetDesc, IDeviceRef<FmcController>> ControllerDeviceId { get; } = new(new SourceKey(0u, 1153u), 1u, static (record, value) => record.ControllerDeviceId = value);
        public static ConfigMember<FmcTargetDesc, IDeviceRef<FmcTarget>> TargetDeviceId { get; } = new(new SourceKey(0u, 1153u), 2u, static (record, value) => record.TargetDeviceId = value);
        public static ConfigMember<FmcTargetDesc, BackingId> BackingId { get; } = new(new SourceKey(0u, 1153u), 3u, static (record, value) => record.BackingId = value);
        public static ConfigMember<FmcTargetDesc, FmcTargetKind> Kind { get; } = new(new SourceKey(0u, 1153u), 4u, static (record, value) => record.Kind = value);
        public static ConfigMember<FmcTargetDesc, uint> BankId { get; } = new(new SourceKey(0u, 1153u), 5u, static (record, value) => record.BankId = value);
        public static ConfigMember<FmcTargetDesc, ResourceId> ClockResourceId { get; } = new(new SourceKey(0u, 1153u), 6u, static (record, value) => record.ClockResourceId = value);
        public static ConfigMember<FmcTargetDesc, ResourceId> PinGroupId { get; } = new(new SourceKey(0u, 1153u), 7u, static (record, value) => record.PinGroupId = value);
        public static ConfigMember<FmcTargetDesc, ResourceId> PowerResourceId { get; } = new(new SourceKey(0u, 1153u), 8u, static (record, value) => record.PowerResourceId = value);
        public static ConfigMember<FmcTargetDesc, MemoryGeometry> Geometry { get; } = new(new SourceKey(0u, 1153u), 9u, static (record, value) => record.Geometry = value);
        public static ConfigMember<FmcTargetDesc, uint> TimingIndex { get; } = new(new SourceKey(0u, 1153u), 10u, static (record, value) => record.TimingIndex = value);
        public static ConfigMember<FmcTargetDesc, uint> InitializationSequenceIndex { get; } = new(new SourceKey(0u, 1153u), 11u, static (record, value) => record.InitializationSequenceIndex = value);
        public static ConfigMember<FmcTargetDesc, uint> CasLatencyCycles { get; } = new(new SourceKey(0u, 1153u), 12u, static (record, value) => record.CasLatencyCycles = value);
        public static ConfigMember<FmcTargetDesc, uint> BurstLength { get; } = new(new SourceKey(0u, 1153u), 13u, static (record, value) => record.BurstLength = value);
        public static ConfigMember<FmcTargetDesc, FmcBurstType> BurstType { get; } = new(new SourceKey(0u, 1153u), 14u, static (record, value) => record.BurstType = value);
        public static ConfigMember<FmcTargetDesc, FmcWriteBurstMode> WriteBurstMode { get; } = new(new SourceKey(0u, 1153u), 15u, static (record, value) => record.WriteBurstMode = value);
        public static ConfigMember<FmcTargetDesc, uint> ReadPipeCycles { get; } = new(new SourceKey(0u, 1153u), 16u, static (record, value) => record.ReadPipeCycles = value);
        public static ConfigMember<FmcTargetDesc, bool> ReadBurstEnabled { get; } = new(new SourceKey(0u, 1153u), 17u, static (record, value) => record.ReadBurstEnabled = value);
        public static ConfigMember<FmcTargetDesc, Nanoseconds> PowerUpDelayNs { get; } = new(new SourceKey(0u, 1153u), 18u, static (record, value) => record.PowerUpDelayNs = value);
        public static ConfigMember<FmcTargetDesc, uint> RefreshRowCount { get; } = new(new SourceKey(0u, 1153u), 19u, static (record, value) => record.RefreshRowCount = value);
        public static ConfigMember<FmcTargetDesc, uint> SdramModeRegister { get; } = new(new SourceKey(0u, 1153u), 20u, static (record, value) => record.SdramModeRegister = value);
        public static ConfigMember<FmcTargetDesc, uint> EccMode { get; } = new(new SourceKey(0u, 1153u), 21u, static (record, value) => record.EccMode = value);
        public static ConfigMember<FmcTargetDesc, Bytes> NandPageBytes { get; } = new(new SourceKey(0u, 1153u), 22u, static (record, value) => record.NandPageBytes = value);
        public static ConfigMember<FmcTargetDesc, Bytes> NandSpareBytes { get; } = new(new SourceKey(0u, 1153u), 23u, static (record, value) => record.NandSpareBytes = value);
        public static ConfigMember<FmcTargetDesc, uint> NandPagesPerBlock { get; } = new(new SourceKey(0u, 1153u), 24u, static (record, value) => record.NandPagesPerBlock = value);
        public static ConfigMember<FmcTargetDesc, uint> LcdCommandOffset { get; } = new(new SourceKey(0u, 1153u), 25u, static (record, value) => record.LcdCommandOffset = value);
        public static ConfigMember<FmcTargetDesc, uint> LcdDataOffset { get; } = new(new SourceKey(0u, 1153u), 26u, static (record, value) => record.LcdDataOffset = value);
    }
}

public sealed class SdramTiming : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1154u);
    private Nanoseconds _TrcdNs;
    public Nanoseconds TrcdNs { get => _TrcdNs; set { ConfigRecordGuard.ThrowIfFrozen(this); _TrcdNs = value; } }
    private Nanoseconds _TrpNs;
    public Nanoseconds TrpNs { get => _TrpNs; set { ConfigRecordGuard.ThrowIfFrozen(this); _TrpNs = value; } }
    private Nanoseconds _TrasNs;
    public Nanoseconds TrasNs { get => _TrasNs; set { ConfigRecordGuard.ThrowIfFrozen(this); _TrasNs = value; } }
    private Nanoseconds _TrcNs;
    public Nanoseconds TrcNs { get => _TrcNs; set { ConfigRecordGuard.ThrowIfFrozen(this); _TrcNs = value; } }
    private Nanoseconds _TxsrNs;
    public Nanoseconds TxsrNs { get => _TxsrNs; set { ConfigRecordGuard.ThrowIfFrozen(this); _TxsrNs = value; } }
    private Nanoseconds _TmrdNs;
    public Nanoseconds TmrdNs { get => _TmrdNs; set { ConfigRecordGuard.ThrowIfFrozen(this); _TmrdNs = value; } }
    private Nanoseconds _TwrNs;
    public Nanoseconds TwrNs { get => _TwrNs; set { ConfigRecordGuard.ThrowIfFrozen(this); _TwrNs = value; } }
    private Nanoseconds _RefreshMaxIntervalNs;
    public Nanoseconds RefreshMaxIntervalNs { get => _RefreshMaxIntervalNs; set { ConfigRecordGuard.ThrowIfFrozen(this); _RefreshMaxIntervalNs = value; } }
    private uint _MinimumTrcdCycles;
    public uint MinimumTrcdCycles { get => _MinimumTrcdCycles; set { ConfigRecordGuard.ThrowIfFrozen(this); _MinimumTrcdCycles = value; } }
    private uint _MinimumTrpCycles;
    public uint MinimumTrpCycles { get => _MinimumTrpCycles; set { ConfigRecordGuard.ThrowIfFrozen(this); _MinimumTrpCycles = value; } }
    private uint _MinimumTrasCycles;
    public uint MinimumTrasCycles { get => _MinimumTrasCycles; set { ConfigRecordGuard.ThrowIfFrozen(this); _MinimumTrasCycles = value; } }
    private uint _MinimumTrcCycles;
    public uint MinimumTrcCycles { get => _MinimumTrcCycles; set { ConfigRecordGuard.ThrowIfFrozen(this); _MinimumTrcCycles = value; } }
    private uint _MinimumTxsrCycles;
    public uint MinimumTxsrCycles { get => _MinimumTxsrCycles; set { ConfigRecordGuard.ThrowIfFrozen(this); _MinimumTxsrCycles = value; } }
    private uint _MinimumTmrdCycles;
    public uint MinimumTmrdCycles { get => _MinimumTmrdCycles; set { ConfigRecordGuard.ThrowIfFrozen(this); _MinimumTmrdCycles = value; } }
    private uint _MinimumTwrCycles;
    public uint MinimumTwrCycles { get => _MinimumTwrCycles; set { ConfigRecordGuard.ThrowIfFrozen(this); _MinimumTwrCycles = value; } }
    private uint _RefreshSafetyCycles;
    public uint RefreshSafetyCycles { get => _RefreshSafetyCycles; set { ConfigRecordGuard.ThrowIfFrozen(this); _RefreshSafetyCycles = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(1u, TrcdNs);
        visit(2u, TrpNs);
        visit(3u, TrasNs);
        visit(4u, TrcNs);
        visit(5u, TxsrNs);
        visit(6u, TmrdNs);
        visit(7u, TwrNs);
        visit(8u, RefreshMaxIntervalNs);
        visit(9u, MinimumTrcdCycles);
        visit(10u, MinimumTrpCycles);
        visit(11u, MinimumTrasCycles);
        visit(12u, MinimumTrcCycles);
        visit(13u, MinimumTxsrCycles);
        visit(14u, MinimumTmrdCycles);
        visit(15u, MinimumTwrCycles);
        visit(16u, RefreshSafetyCycles);
    }
    public static class Fields
    {
        public static ConfigMember<SdramTiming, Nanoseconds> TrcdNs { get; } = new(new SourceKey(0u, 1154u), 1u, static (record, value) => record.TrcdNs = value);
        public static ConfigMember<SdramTiming, Nanoseconds> TrpNs { get; } = new(new SourceKey(0u, 1154u), 2u, static (record, value) => record.TrpNs = value);
        public static ConfigMember<SdramTiming, Nanoseconds> TrasNs { get; } = new(new SourceKey(0u, 1154u), 3u, static (record, value) => record.TrasNs = value);
        public static ConfigMember<SdramTiming, Nanoseconds> TrcNs { get; } = new(new SourceKey(0u, 1154u), 4u, static (record, value) => record.TrcNs = value);
        public static ConfigMember<SdramTiming, Nanoseconds> TxsrNs { get; } = new(new SourceKey(0u, 1154u), 5u, static (record, value) => record.TxsrNs = value);
        public static ConfigMember<SdramTiming, Nanoseconds> TmrdNs { get; } = new(new SourceKey(0u, 1154u), 6u, static (record, value) => record.TmrdNs = value);
        public static ConfigMember<SdramTiming, Nanoseconds> TwrNs { get; } = new(new SourceKey(0u, 1154u), 7u, static (record, value) => record.TwrNs = value);
        public static ConfigMember<SdramTiming, Nanoseconds> RefreshMaxIntervalNs { get; } = new(new SourceKey(0u, 1154u), 8u, static (record, value) => record.RefreshMaxIntervalNs = value);
        public static ConfigMember<SdramTiming, uint> MinimumTrcdCycles { get; } = new(new SourceKey(0u, 1154u), 9u, static (record, value) => record.MinimumTrcdCycles = value);
        public static ConfigMember<SdramTiming, uint> MinimumTrpCycles { get; } = new(new SourceKey(0u, 1154u), 10u, static (record, value) => record.MinimumTrpCycles = value);
        public static ConfigMember<SdramTiming, uint> MinimumTrasCycles { get; } = new(new SourceKey(0u, 1154u), 11u, static (record, value) => record.MinimumTrasCycles = value);
        public static ConfigMember<SdramTiming, uint> MinimumTrcCycles { get; } = new(new SourceKey(0u, 1154u), 12u, static (record, value) => record.MinimumTrcCycles = value);
        public static ConfigMember<SdramTiming, uint> MinimumTxsrCycles { get; } = new(new SourceKey(0u, 1154u), 13u, static (record, value) => record.MinimumTxsrCycles = value);
        public static ConfigMember<SdramTiming, uint> MinimumTmrdCycles { get; } = new(new SourceKey(0u, 1154u), 14u, static (record, value) => record.MinimumTmrdCycles = value);
        public static ConfigMember<SdramTiming, uint> MinimumTwrCycles { get; } = new(new SourceKey(0u, 1154u), 15u, static (record, value) => record.MinimumTwrCycles = value);
        public static ConfigMember<SdramTiming, uint> RefreshSafetyCycles { get; } = new(new SourceKey(0u, 1154u), 16u, static (record, value) => record.RefreshSafetyCycles = value);
    }
}

public sealed class DmaRouteOptions : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1176u);
    private uint _PathId;
    public uint PathId { get => _PathId; set { ConfigRecordGuard.ThrowIfFrozen(this); _PathId = value; } }
    private ResourceId _ChannelGroup;
    public ResourceId ChannelGroup { get => _ChannelGroup; set { ConfigRecordGuard.ThrowIfFrozen(this); _ChannelGroup = value; } }
    private uint _MasterId;
    public uint MasterId { get => _MasterId; set { ConfigRecordGuard.ThrowIfFrozen(this); _MasterId = value; } }
    private uint _RouteId;
    public uint RouteId { get => _RouteId; set { ConfigRecordGuard.ThrowIfFrozen(this); _RouteId = value; } }
    private uint _DirectionMask;
    public uint DirectionMask { get => _DirectionMask; set { ConfigRecordGuard.ThrowIfFrozen(this); _DirectionMask = value; } }
    private uint _WidthMask;
    public uint WidthMask { get => _WidthMask; set { ConfigRecordGuard.ThrowIfFrozen(this); _WidthMask = value; } }
    private uint _BurstBytes;
    public uint BurstBytes { get => _BurstBytes; set { ConfigRecordGuard.ThrowIfFrozen(this); _BurstBytes = value; } }
    private IReadOnlyList<uint> _ChannelIds = Array.Empty<uint>();
    public IReadOnlyList<uint> ChannelIds { get => _ChannelIds; set { ConfigRecordGuard.ThrowIfFrozen(this); _ChannelIds = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    private uint _ReservationId;
    public uint ReservationId { get => _ReservationId; set { ConfigRecordGuard.ThrowIfFrozen(this); _ReservationId = value; } }
    private uint _MaximumWaiters;
    public uint MaximumWaiters { get => _MaximumWaiters; set { ConfigRecordGuard.ThrowIfFrozen(this); _MaximumWaiters = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(2u, PathId);
        visit(3u, ChannelGroup);
        visit(4u, MasterId);
        visit(5u, RouteId);
        visit(6u, DirectionMask);
        visit(7u, WidthMask);
        visit(8u, BurstBytes);
        visit(9u, ChannelIds);
        visit(11u, ReservationId);
        visit(12u, MaximumWaiters);
    }
    public static class Fields
    {
        public static ConfigMember<DmaRouteOptions, uint> PathId { get; } = new(new SourceKey(0u, 1176u), 2u, static (record, value) => record.PathId = value);
        public static ConfigMember<DmaRouteOptions, ResourceId> ChannelGroup { get; } = new(new SourceKey(0u, 1176u), 3u, static (record, value) => record.ChannelGroup = value);
        public static ConfigMember<DmaRouteOptions, uint> MasterId { get; } = new(new SourceKey(0u, 1176u), 4u, static (record, value) => record.MasterId = value);
        public static ConfigMember<DmaRouteOptions, uint> RouteId { get; } = new(new SourceKey(0u, 1176u), 5u, static (record, value) => record.RouteId = value);
        public static ConfigMember<DmaRouteOptions, uint> DirectionMask { get; } = new(new SourceKey(0u, 1176u), 6u, static (record, value) => record.DirectionMask = value);
        public static ConfigMember<DmaRouteOptions, uint> WidthMask { get; } = new(new SourceKey(0u, 1176u), 7u, static (record, value) => record.WidthMask = value);
        public static ConfigMember<DmaRouteOptions, uint> BurstBytes { get; } = new(new SourceKey(0u, 1176u), 8u, static (record, value) => record.BurstBytes = value);
        public static ConfigMember<DmaRouteOptions, IReadOnlyList<uint>> ChannelIds { get; } = new(new SourceKey(0u, 1176u), 9u, static (record, value) => record.ChannelIds = value);
        public static ConfigMember<DmaRouteOptions, uint> ReservationId { get; } = new(new SourceKey(0u, 1176u), 11u, static (record, value) => record.ReservationId = value);
        public static ConfigMember<DmaRouteOptions, uint> MaximumWaiters { get; } = new(new SourceKey(0u, 1176u), 12u, static (record, value) => record.MaximumWaiters = value);
    }
}

public sealed class MemoryDomainOptions : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1179u);
    private BackingId _BackingId;
    public BackingId BackingId { get => _BackingId; set { ConfigRecordGuard.ThrowIfFrozen(this); _BackingId = value; } }
    private bool _RequireReady;
    public bool RequireReady { get => _RequireReady; set { ConfigRecordGuard.ThrowIfFrozen(this); _RequireReady = value; } }
    private bool _RetentionRequired;
    public bool RetentionRequired { get => _RetentionRequired; set { ConfigRecordGuard.ThrowIfFrozen(this); _RetentionRequired = value; } }
    private uint _RuntimeChangeMask;
    public uint RuntimeChangeMask { get => _RuntimeChangeMask; set { ConfigRecordGuard.ThrowIfFrozen(this); _RuntimeChangeMask = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(2u, BackingId);
        visit(3u, RequireReady);
        visit(4u, RetentionRequired);
        visit(5u, RuntimeChangeMask);
    }
    public static class Fields
    {
        public static ConfigMember<MemoryDomainOptions, BackingId> BackingId { get; } = new(new SourceKey(0u, 1179u), 2u, static (record, value) => record.BackingId = value);
        public static ConfigMember<MemoryDomainOptions, bool> RequireReady { get; } = new(new SourceKey(0u, 1179u), 3u, static (record, value) => record.RequireReady = value);
        public static ConfigMember<MemoryDomainOptions, bool> RetentionRequired { get; } = new(new SourceKey(0u, 1179u), 4u, static (record, value) => record.RetentionRequired = value);
        public static ConfigMember<MemoryDomainOptions, uint> RuntimeChangeMask { get; } = new(new SourceKey(0u, 1179u), 5u, static (record, value) => record.RuntimeChangeMask = value);
    }
}

public sealed class MemoryGeometry : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1187u);
    private uint _RowBits;
    public uint RowBits { get => _RowBits; set { ConfigRecordGuard.ThrowIfFrozen(this); _RowBits = value; } }
    private uint _ColumnBits;
    public uint ColumnBits { get => _ColumnBits; set { ConfigRecordGuard.ThrowIfFrozen(this); _ColumnBits = value; } }
    private uint _InternalBankCount;
    public uint InternalBankCount { get => _InternalBankCount; set { ConfigRecordGuard.ThrowIfFrozen(this); _InternalBankCount = value; } }
    private uint _DataWidthBits;
    public uint DataWidthBits { get => _DataWidthBits; set { ConfigRecordGuard.ThrowIfFrozen(this); _DataWidthBits = value; } }
    private uint _RankCount;
    public uint RankCount { get => _RankCount; set { ConfigRecordGuard.ThrowIfFrozen(this); _RankCount = value; } }
    private Bytes _CapacityBytes;
    public Bytes CapacityBytes { get => _CapacityBytes; set { ConfigRecordGuard.ThrowIfFrozen(this); _CapacityBytes = value; } }
    private ulong _MappedBase;
    public ulong MappedBase { get => _MappedBase; set { ConfigRecordGuard.ThrowIfFrozen(this); _MappedBase = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(2u, RowBits);
        visit(3u, ColumnBits);
        visit(4u, InternalBankCount);
        visit(5u, DataWidthBits);
        visit(6u, RankCount);
        visit(7u, CapacityBytes);
        visit(8u, MappedBase);
    }
    public static class Fields
    {
        public static ConfigMember<MemoryGeometry, uint> RowBits { get; } = new(new SourceKey(0u, 1187u), 2u, static (record, value) => record.RowBits = value);
        public static ConfigMember<MemoryGeometry, uint> ColumnBits { get; } = new(new SourceKey(0u, 1187u), 3u, static (record, value) => record.ColumnBits = value);
        public static ConfigMember<MemoryGeometry, uint> InternalBankCount { get; } = new(new SourceKey(0u, 1187u), 4u, static (record, value) => record.InternalBankCount = value);
        public static ConfigMember<MemoryGeometry, uint> DataWidthBits { get; } = new(new SourceKey(0u, 1187u), 5u, static (record, value) => record.DataWidthBits = value);
        public static ConfigMember<MemoryGeometry, uint> RankCount { get; } = new(new SourceKey(0u, 1187u), 6u, static (record, value) => record.RankCount = value);
        public static ConfigMember<MemoryGeometry, Bytes> CapacityBytes { get; } = new(new SourceKey(0u, 1187u), 7u, static (record, value) => record.CapacityBytes = value);
        public static ConfigMember<MemoryGeometry, ulong> MappedBase { get; } = new(new SourceKey(0u, 1187u), 8u, static (record, value) => record.MappedBase = value);
    }
}

public sealed class PlatformAlias : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1199u);
    private ulong _DeviceId;
    public ulong DeviceId { get => _DeviceId; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _DeviceId = value; } }
    private string _Path = default!;
    public string Path { get => _Path; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Path = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(1u, DeviceId);
        visit(2u, Path);
    }
    public static class Fields
    {
    }
}

public sealed class PlatformBootAction : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1202u);
    private uint _Stage;
    public uint Stage { get => _Stage; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Stage = value; } }
    private uint _Operation;
    public uint Operation { get => _Operation; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Operation = value; } }
    private ResourceKey _Provider;
    public ResourceKey Provider { get => _Provider; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Provider = value; } }
    private uint _ReservationId;
    public uint ReservationId { get => _ReservationId; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _ReservationId = value; } }
    private uint _Parameter;
    public uint Parameter { get => _Parameter; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Parameter = value; } }
    private Nanoseconds _TimeoutNs;
    public Nanoseconds TimeoutNs { get => _TimeoutNs; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _TimeoutNs = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(1u, Stage);
        visit(2u, Operation);
        visit(3u, Provider);
        visit(4u, ReservationId);
        visit(5u, Parameter);
        visit(6u, TimeoutNs);
    }
    public static class Fields
    {
    }
}

public sealed class PlatformBusDescriptor : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1203u);
    private ResourceId _Id;
    public ResourceId Id { get => _Id; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Id = value; } }
    private ResourceId _ParentBusId;
    public ResourceId ParentBusId { get => _ParentBusId; set { ConfigRecordGuard.ThrowIfFrozen(this); _ParentBusId = value; } }
    private ClockOutputId _ClockOutputId;
    public ClockOutputId ClockOutputId { get => _ClockOutputId; set { ConfigRecordGuard.ThrowIfFrozen(this); _ClockOutputId = value; } }
    private uint _AddressCells;
    public uint AddressCells { get => _AddressCells; set { ConfigRecordGuard.ThrowIfFrozen(this); _AddressCells = value; } }
    private uint _SizeCells;
    public uint SizeCells { get => _SizeCells; set { ConfigRecordGuard.ThrowIfFrozen(this); _SizeCells = value; } }
    private uint _MaximumTargets;
    public uint MaximumTargets { get => _MaximumTargets; set { ConfigRecordGuard.ThrowIfFrozen(this); _MaximumTargets = value; } }
    private ulong _AddressBase;
    public ulong AddressBase { get => _AddressBase; set { ConfigRecordGuard.ThrowIfFrozen(this); _AddressBase = value; } }
    private Bytes _AddressLength;
    public Bytes AddressLength { get => _AddressLength; set { ConfigRecordGuard.ThrowIfFrozen(this); _AddressLength = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(2u, Id);
        visit(3u, ParentBusId);
        visit(4u, ClockOutputId);
        visit(5u, AddressCells);
        visit(6u, SizeCells);
        visit(7u, MaximumTargets);
        visit(8u, AddressBase);
        visit(9u, AddressLength);
    }
    public static class Fields
    {
        public static ConfigMember<PlatformBusDescriptor, ResourceId> ParentBusId { get; } = new(new SourceKey(0u, 1203u), 3u, static (record, value) => record.ParentBusId = value);
        public static ConfigMember<PlatformBusDescriptor, ClockOutputId> ClockOutputId { get; } = new(new SourceKey(0u, 1203u), 4u, static (record, value) => record.ClockOutputId = value);
        public static ConfigMember<PlatformBusDescriptor, uint> AddressCells { get; } = new(new SourceKey(0u, 1203u), 5u, static (record, value) => record.AddressCells = value);
        public static ConfigMember<PlatformBusDescriptor, uint> SizeCells { get; } = new(new SourceKey(0u, 1203u), 6u, static (record, value) => record.SizeCells = value);
        public static ConfigMember<PlatformBusDescriptor, uint> MaximumTargets { get; } = new(new SourceKey(0u, 1203u), 7u, static (record, value) => record.MaximumTargets = value);
        public static ConfigMember<PlatformBusDescriptor, ulong> AddressBase { get; } = new(new SourceKey(0u, 1203u), 8u, static (record, value) => record.AddressBase = value);
        public static ConfigMember<PlatformBusDescriptor, Bytes> AddressLength { get; } = new(new SourceKey(0u, 1203u), 9u, static (record, value) => record.AddressLength = value);
    }
}

public sealed class PlatformCpu : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1205u);
    private uint _Id;
    public uint Id { get => _Id; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Id = value; } }
    private uint _CpuIndex;
    public uint CpuIndex { get => _CpuIndex; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _CpuIndex = value; } }
    private uint _MasterId;
    public uint MasterId { get => _MasterId; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _MasterId = value; } }
    private uint _RootClockId;
    public uint RootClockId { get => _RootClockId; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _RootClockId = value; } }
    private uint _PowerId;
    public uint PowerId { get => _PowerId; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _PowerId = value; } }
    private bool _Enabled;
    public bool Enabled { get => _Enabled; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Enabled = value; } }
    private string _Compatible = default!;
    public string Compatible { get => _Compatible; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Compatible = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(1u, Id);
        visit(2u, CpuIndex);
        visit(3u, MasterId);
        visit(4u, RootClockId);
        visit(5u, PowerId);
        visit(6u, Enabled);
        visit(7u, Compatible);
    }
    public static class Fields
    {
    }
}

public sealed class PlatformDefault : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1206u);
    private ulong _DeviceId;
    public ulong DeviceId { get => _DeviceId; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _DeviceId = value; } }
    private uint _Role;
    public uint Role { get => _Role; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Role = value; } }
    private uint _OptionBindingId;
    public uint OptionBindingId { get => _OptionBindingId; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _OptionBindingId = value; } }
    private ushort _OptionMajor;
    public ushort OptionMajor { get => _OptionMajor; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _OptionMajor = value; } }
    private ushort _OptionMinor;
    public ushort OptionMinor { get => _OptionMinor; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _OptionMinor = value; } }
    private uint _OptionOffset;
    public uint OptionOffset { get => _OptionOffset; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _OptionOffset = value; } }
    private uint _OptionSize;
    public uint OptionSize { get => _OptionSize; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _OptionSize = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(1u, DeviceId);
        visit(2u, Role);
        visit(3u, OptionBindingId);
        visit(4u, OptionMajor);
        visit(5u, OptionMinor);
        visit(6u, OptionOffset);
        visit(7u, OptionSize);
    }
    public static class Fields
    {
    }
}

public sealed class PlatformDependency : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1207u);
    private uint _ConsumerKind;
    public uint ConsumerKind { get => _ConsumerKind; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _ConsumerKind = value; } }
    private uint _ConsumerResourceId;
    public uint ConsumerResourceId { get => _ConsumerResourceId; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _ConsumerResourceId = value; } }
    private ulong _ConsumerDeviceId;
    public ulong ConsumerDeviceId { get => _ConsumerDeviceId; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _ConsumerDeviceId = value; } }
    private uint _ProviderKind;
    public uint ProviderKind { get => _ProviderKind; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _ProviderKind = value; } }
    private uint _ProviderResourceId;
    public uint ProviderResourceId { get => _ProviderResourceId; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _ProviderResourceId = value; } }
    private ulong _ProviderDeviceId;
    public ulong ProviderDeviceId { get => _ProviderDeviceId; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _ProviderDeviceId = value; } }
    private uint _BootStage;
    public uint BootStage { get => _BootStage; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _BootStage = value; } }
    private uint _Flags;
    public uint Flags { get => _Flags; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Flags = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(1u, ConsumerKind);
        visit(2u, ConsumerResourceId);
        visit(3u, ConsumerDeviceId);
        visit(4u, ProviderKind);
        visit(5u, ProviderResourceId);
        visit(6u, ProviderDeviceId);
        visit(7u, BootStage);
        visit(8u, Flags);
    }
    public static class Fields
    {
    }
}

public sealed class PlatformDescription : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1208u);
    private ulong _ProductId;
    public ulong ProductId { get => _ProductId; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _ProductId = value; } }
    private ulong _Revision;
    public ulong Revision { get => _Revision; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Revision = value; } }
    private IReadOnlyList<PlatformCpu> _Cpus = Array.Empty<PlatformCpu>();
    public IReadOnlyList<PlatformCpu> Cpus { get => _Cpus; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Cpus = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    private IReadOnlyList<DeviceDescription> _Devices = Array.Empty<DeviceDescription>();
    public IReadOnlyList<DeviceDescription> Devices { get => _Devices; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Devices = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    private IReadOnlyList<ClockSwitchPlan> _Clocks = Array.Empty<ClockSwitchPlan>();
    public IReadOnlyList<ClockSwitchPlan> Clocks { get => _Clocks; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Clocks = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    private IReadOnlyList<ClockOutputDesc> _ClockOutputs = Array.Empty<ClockOutputDesc>();
    public IReadOnlyList<ClockOutputDesc> ClockOutputs { get => _ClockOutputs; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _ClockOutputs = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    private IReadOnlyList<ResourceDescription> _Resources = Array.Empty<ResourceDescription>();
    public IReadOnlyList<ResourceDescription> Resources { get => _Resources; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Resources = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    private IReadOnlyList<PlatformResourceRef> _ResourceRefs = Array.Empty<PlatformResourceRef>();
    public IReadOnlyList<PlatformResourceRef> ResourceRefs { get => _ResourceRefs; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _ResourceRefs = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    private IReadOnlyList<PlatformDependency> _Dependencies = Array.Empty<PlatformDependency>();
    public IReadOnlyList<PlatformDependency> Dependencies { get => _Dependencies; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Dependencies = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    private IReadOnlyList<PlatformAlias> _Aliases = Array.Empty<PlatformAlias>();
    public IReadOnlyList<PlatformAlias> Aliases { get => _Aliases; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Aliases = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    private IReadOnlyList<PlatformDefault> _Defaults = Array.Empty<PlatformDefault>();
    public IReadOnlyList<PlatformDefault> Defaults { get => _Defaults; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Defaults = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    private IReadOnlyList<PlatformMemoryIntent> _MemoryIntents = Array.Empty<PlatformMemoryIntent>();
    public IReadOnlyList<PlatformMemoryIntent> MemoryIntents { get => _MemoryIntents; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _MemoryIntents = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    private IReadOnlyList<PlatformPlacement> _Placements = Array.Empty<PlatformPlacement>();
    public IReadOnlyList<PlatformPlacement> Placements { get => _Placements; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Placements = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    private IReadOnlyList<PlatformExternalMemory> _ExternalMemories = Array.Empty<PlatformExternalMemory>();
    public IReadOnlyList<PlatformExternalMemory> ExternalMemories { get => _ExternalMemories; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _ExternalMemories = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    private IReadOnlyList<PlatformBootAction> _BootActions = Array.Empty<PlatformBootAction>();
    public IReadOnlyList<PlatformBootAction> BootActions { get => _BootActions; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _BootActions = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
        foreach (var child in Cpus) visit(child ?? throw new InvalidOperationException("OSCFG_REFERENCE: null PlatformDescription.Cpus child"));
        foreach (var child in Devices) visit(child ?? throw new InvalidOperationException("OSCFG_REFERENCE: null PlatformDescription.Devices child"));
        foreach (var child in Clocks) visit(child ?? throw new InvalidOperationException("OSCFG_REFERENCE: null PlatformDescription.Clocks child"));
        foreach (var child in Resources) visit(child ?? throw new InvalidOperationException("OSCFG_REFERENCE: null PlatformDescription.Resources child"));
        foreach (var child in Dependencies) visit(child ?? throw new InvalidOperationException("OSCFG_REFERENCE: null PlatformDescription.Dependencies child"));
        foreach (var child in Aliases) visit(child ?? throw new InvalidOperationException("OSCFG_REFERENCE: null PlatformDescription.Aliases child"));
        foreach (var child in MemoryIntents) visit(child ?? throw new InvalidOperationException("OSCFG_REFERENCE: null PlatformDescription.MemoryIntents child"));
        foreach (var child in Placements) visit(child ?? throw new InvalidOperationException("OSCFG_REFERENCE: null PlatformDescription.Placements child"));
        foreach (var child in ExternalMemories) visit(child ?? throw new InvalidOperationException("OSCFG_REFERENCE: null PlatformDescription.ExternalMemories child"));
        foreach (var child in BootActions) visit(child ?? throw new InvalidOperationException("OSCFG_REFERENCE: null PlatformDescription.BootActions child"));
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(4u, ProductId);
        visit(5u, Revision);
        visit(7u, Cpus);
        visit(8u, Devices);
        visit(9u, Clocks);
        visit(10u, ClockOutputs);
        visit(11u, Resources);
        visit(12u, ResourceRefs);
        visit(13u, Dependencies);
        visit(14u, Aliases);
        visit(15u, Defaults);
        visit(17u, MemoryIntents);
        visit(18u, Placements);
        visit(19u, ExternalMemories);
        visit(20u, BootActions);
    }
    public static class Fields
    {
    }
}

public sealed class DeviceDescription : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1209u);
    private ulong _ParentDeviceId;
    public ulong ParentDeviceId { get => _ParentDeviceId; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _ParentDeviceId = value; } }
    private string _Path = default!;
    public string Path { get => _Path; set { ConfigRecordGuard.ThrowIfFrozen(this); _Path = value; } }
    private string _Compatible = default!;
    public string Compatible { get => _Compatible; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Compatible = value; } }
    private uint _FamilyId;
    public uint FamilyId { get => _FamilyId; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _FamilyId = value; } }
    private bool _Enabled;
    public bool Enabled { get => _Enabled; set { ConfigRecordGuard.ThrowIfFrozen(this); _Enabled = value; } }
    private ulong _RegisterBase;
    public ulong RegisterBase { get => _RegisterBase; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _RegisterBase = value; } }
    private ulong _RegisterLength;
    public ulong RegisterLength { get => _RegisterLength; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _RegisterLength = value; } }
    private IReadOnlyList<PlatformResourceRef> _ResourceRefs = Array.Empty<PlatformResourceRef>();
    public IReadOnlyList<PlatformResourceRef> ResourceRefs { get => _ResourceRefs; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _ResourceRefs = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    private IReadOnlyList<PlatformDefault> _Defaults = Array.Empty<PlatformDefault>();
    public IReadOnlyList<PlatformDefault> Defaults { get => _Defaults; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Defaults = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
        foreach (var child in ResourceRefs) visit(child ?? throw new InvalidOperationException("OSCFG_REFERENCE: null DeviceDescription.ResourceRefs child"));
        foreach (var child in Defaults) visit(child ?? throw new InvalidOperationException("OSCFG_REFERENCE: null DeviceDescription.Defaults child"));
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(2u, ParentDeviceId);
        visit(3u, Path);
        visit(4u, Compatible);
        visit(5u, FamilyId);
        visit(9u, Enabled);
        visit(12u, RegisterBase);
        visit(13u, RegisterLength);
        visit(14u, ResourceRefs);
        visit(16u, Defaults);
    }
    public static class Fields
    {
        public static ConfigMember<DeviceDescription, string> Path { get; } = new(new SourceKey(0u, 1209u), 3u, static (record, value) => record.Path = value);
        public static ConfigMember<DeviceDescription, bool> Enabled { get; } = new(new SourceKey(0u, 1209u), 9u, static (record, value) => record.Enabled = value);
    }
}

public sealed class PlatformExternalMemory : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1210u);
    private IDeviceRef<MemoryController> _ControllerDeviceId = default!;
    public IDeviceRef<MemoryController> ControllerDeviceId { get => _ControllerDeviceId; set { ConfigRecordGuard.ThrowIfFrozen(this); _ControllerDeviceId = value; } }
    private BackingId _RegionId;
    public BackingId RegionId { get => _RegionId; set { ConfigRecordGuard.ThrowIfFrozen(this); _RegionId = value; } }
    private ResourceId _ClockId;
    public ResourceId ClockId { get => _ClockId; set { ConfigRecordGuard.ThrowIfFrozen(this); _ClockId = value; } }
    private ulong _Base;
    public ulong Base { get => _Base; set { ConfigRecordGuard.ThrowIfFrozen(this); _Base = value; } }
    private Bytes _Length;
    public Bytes Length { get => _Length; set { ConfigRecordGuard.ThrowIfFrozen(this); _Length = value; } }
    private uint _Bank;
    public uint Bank { get => _Bank; set { ConfigRecordGuard.ThrowIfFrozen(this); _Bank = value; } }
    private PlatformExternalMemoryKind _Kind;
    public PlatformExternalMemoryKind Kind { get => _Kind; set { ConfigRecordGuard.ThrowIfFrozen(this); _Kind = value; } }
    private bool _Enabled;
    public bool Enabled { get => _Enabled; set { ConfigRecordGuard.ThrowIfFrozen(this); _Enabled = value; } }
    private ConfigDefaultRef _DefaultIndex = default!;
    public ConfigDefaultRef DefaultIndex { get => _DefaultIndex; set { ConfigRecordGuard.ThrowIfFrozen(this); _DefaultIndex = value; } }
    private uint _ProviderBindingId;
    public uint ProviderBindingId { get => _ProviderBindingId; set { ConfigRecordGuard.ThrowIfFrozen(this); _ProviderBindingId = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(1u, ControllerDeviceId);
        visit(2u, RegionId);
        visit(3u, ClockId);
        visit(4u, Base);
        visit(5u, Length);
        visit(6u, Bank);
        visit(7u, Kind);
        visit(8u, Enabled);
        visit(9u, DefaultIndex);
        visit(10u, ProviderBindingId);
    }
    public static class Fields
    {
        public static ConfigMember<PlatformExternalMemory, IDeviceRef<MemoryController>> ControllerDeviceId { get; } = new(new SourceKey(0u, 1210u), 1u, static (record, value) => record.ControllerDeviceId = value);
        public static ConfigMember<PlatformExternalMemory, BackingId> RegionId { get; } = new(new SourceKey(0u, 1210u), 2u, static (record, value) => record.RegionId = value);
        public static ConfigMember<PlatformExternalMemory, ResourceId> ClockId { get; } = new(new SourceKey(0u, 1210u), 3u, static (record, value) => record.ClockId = value);
        public static ConfigMember<PlatformExternalMemory, ulong> Base { get; } = new(new SourceKey(0u, 1210u), 4u, static (record, value) => record.Base = value);
        public static ConfigMember<PlatformExternalMemory, Bytes> Length { get; } = new(new SourceKey(0u, 1210u), 5u, static (record, value) => record.Length = value);
        public static ConfigMember<PlatformExternalMemory, uint> Bank { get; } = new(new SourceKey(0u, 1210u), 6u, static (record, value) => record.Bank = value);
        public static ConfigMember<PlatformExternalMemory, PlatformExternalMemoryKind> Kind { get; } = new(new SourceKey(0u, 1210u), 7u, static (record, value) => record.Kind = value);
        public static ConfigMember<PlatformExternalMemory, bool> Enabled { get; } = new(new SourceKey(0u, 1210u), 8u, static (record, value) => record.Enabled = value);
        public static ConfigMember<PlatformExternalMemory, ConfigDefaultRef> DefaultIndex { get; } = new(new SourceKey(0u, 1210u), 9u, static (record, value) => record.DefaultIndex = value);
        public static ConfigMember<PlatformExternalMemory, uint> ProviderBindingId { get; } = new(new SourceKey(0u, 1210u), 10u, static (record, value) => record.ProviderBindingId = value);
    }
}

public sealed class PlatformMemoryIntent : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1212u);
    private uint _RegionId;
    public uint RegionId { get => _RegionId; set { ConfigRecordGuard.ThrowIfFrozen(this); _RegionId = value; } }
    private uint _DomainId;
    public uint DomainId { get => _DomainId; set { ConfigRecordGuard.ThrowIfFrozen(this); _DomainId = value; } }
    private ulong _DesiredBase;
    public ulong DesiredBase { get => _DesiredBase; set { ConfigRecordGuard.ThrowIfFrozen(this); _DesiredBase = value; } }
    private ulong _DesiredLength;
    public ulong DesiredLength { get => _DesiredLength; set { ConfigRecordGuard.ThrowIfFrozen(this); _DesiredLength = value; } }
    private uint _CachePolicy;
    public uint CachePolicy { get => _CachePolicy; set { ConfigRecordGuard.ThrowIfFrozen(this); _CachePolicy = value; } }
    private uint _CpuPermissions;
    public uint CpuPermissions { get => _CpuPermissions; set { ConfigRecordGuard.ThrowIfFrozen(this); _CpuPermissions = value; } }
    private uint _UsageFlags;
    public uint UsageFlags { get => _UsageFlags; set { ConfigRecordGuard.ThrowIfFrozen(this); _UsageFlags = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(1u, RegionId);
        visit(2u, DomainId);
        visit(3u, DesiredBase);
        visit(4u, DesiredLength);
        visit(5u, CachePolicy);
        visit(6u, CpuPermissions);
        visit(7u, UsageFlags);
    }
    public static class Fields
    {
        public static ConfigMember<PlatformMemoryIntent, uint> RegionId { get; } = new(new SourceKey(0u, 1212u), 1u, static (record, value) => record.RegionId = value);
        public static ConfigMember<PlatformMemoryIntent, uint> DomainId { get; } = new(new SourceKey(0u, 1212u), 2u, static (record, value) => record.DomainId = value);
        public static ConfigMember<PlatformMemoryIntent, ulong> DesiredBase { get; } = new(new SourceKey(0u, 1212u), 3u, static (record, value) => record.DesiredBase = value);
        public static ConfigMember<PlatformMemoryIntent, ulong> DesiredLength { get; } = new(new SourceKey(0u, 1212u), 4u, static (record, value) => record.DesiredLength = value);
        public static ConfigMember<PlatformMemoryIntent, uint> CachePolicy { get; } = new(new SourceKey(0u, 1212u), 5u, static (record, value) => record.CachePolicy = value);
        public static ConfigMember<PlatformMemoryIntent, uint> CpuPermissions { get; } = new(new SourceKey(0u, 1212u), 6u, static (record, value) => record.CpuPermissions = value);
        public static ConfigMember<PlatformMemoryIntent, uint> UsageFlags { get; } = new(new SourceKey(0u, 1212u), 7u, static (record, value) => record.UsageFlags = value);
    }
}

public sealed class PlatformPlacement : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1213u);
    private uint _RegionId;
    public uint RegionId { get => _RegionId; set { ConfigRecordGuard.ThrowIfFrozen(this); _RegionId = value; } }
    private uint _Purpose;
    public uint Purpose { get => _Purpose; set { ConfigRecordGuard.ThrowIfFrozen(this); _Purpose = value; } }
    private ulong _Offset;
    public ulong Offset { get => _Offset; set { ConfigRecordGuard.ThrowIfFrozen(this); _Offset = value; } }
    private ulong _Length;
    public ulong Length { get => _Length; set { ConfigRecordGuard.ThrowIfFrozen(this); _Length = value; } }
    private uint _Alignment;
    public uint Alignment { get => _Alignment; set { ConfigRecordGuard.ThrowIfFrozen(this); _Alignment = value; } }
    private uint _OwnerId;
    public uint OwnerId { get => _OwnerId; set { ConfigRecordGuard.ThrowIfFrozen(this); _OwnerId = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(1u, RegionId);
        visit(2u, Purpose);
        visit(3u, Offset);
        visit(4u, Length);
        visit(5u, Alignment);
        visit(6u, OwnerId);
    }
    public static class Fields
    {
        public static ConfigMember<PlatformPlacement, uint> RegionId { get; } = new(new SourceKey(0u, 1213u), 1u, static (record, value) => record.RegionId = value);
        public static ConfigMember<PlatformPlacement, uint> Purpose { get; } = new(new SourceKey(0u, 1213u), 2u, static (record, value) => record.Purpose = value);
        public static ConfigMember<PlatformPlacement, ulong> Offset { get; } = new(new SourceKey(0u, 1213u), 3u, static (record, value) => record.Offset = value);
        public static ConfigMember<PlatformPlacement, ulong> Length { get; } = new(new SourceKey(0u, 1213u), 4u, static (record, value) => record.Length = value);
        public static ConfigMember<PlatformPlacement, uint> Alignment { get; } = new(new SourceKey(0u, 1213u), 5u, static (record, value) => record.Alignment = value);
        public static ConfigMember<PlatformPlacement, uint> OwnerId { get; } = new(new SourceKey(0u, 1213u), 6u, static (record, value) => record.OwnerId = value);
    }
}

public sealed class ResourceDescription : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1215u);
    private uint _Id;
    public uint Id { get => _Id; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Id = value; } }
    private uint _Kind;
    public uint Kind { get => _Kind; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Kind = value; } }
    private ulong _ProviderDeviceId;
    public ulong ProviderDeviceId { get => _ProviderDeviceId; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _ProviderDeviceId = value; } }
    private uint _Flags;
    public uint Flags { get => _Flags; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Flags = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(1u, Id);
        visit(2u, Kind);
        visit(3u, ProviderDeviceId);
        visit(5u, Flags);
    }
    public static class Fields
    {
    }
}

public sealed class PlatformResourceRef : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1216u);
    private ulong _DeviceId;
    public ulong DeviceId { get => _DeviceId; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _DeviceId = value; } }
    private uint _Kind;
    public uint Kind { get => _Kind; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Kind = value; } }
    private uint _ResourceId;
    public uint ResourceId { get => _ResourceId; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _ResourceId = value; } }
    private uint _Role;
    public uint Role { get => _Role; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Role = value; } }
    private uint _Parameter;
    public uint Parameter { get => _Parameter; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _Parameter = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(1u, DeviceId);
        visit(2u, Kind);
        visit(3u, ResourceId);
        visit(4u, Role);
        visit(5u, Parameter);
    }
    public static class Fields
    {
    }
}

public sealed class ClockOutputDesc : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1223u);
    private ClockOutputId _OutputId;
    public ClockOutputId OutputId { get => _OutputId; set { ConfigRecordGuard.ThrowIfFrozen(this); _OutputId = value; } }
    private ResourceId _ClockId;
    public ResourceId ClockId { get => _ClockId; set { ConfigRecordGuard.ThrowIfFrozen(this); _ClockId = value; } }
    private Hertz _DesiredHz;
    public Hertz DesiredHz { get => _DesiredHz; set { ConfigRecordGuard.ThrowIfFrozen(this); _DesiredHz = value; } }
    private uint _TolerancePpm;
    public uint TolerancePpm { get => _TolerancePpm; set { ConfigRecordGuard.ThrowIfFrozen(this); _TolerancePpm = value; } }
    private bool _Enabled;
    public bool Enabled { get => _Enabled; set { ConfigRecordGuard.ThrowIfFrozen(this); _Enabled = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(2u, OutputId);
        visit(3u, ClockId);
        visit(4u, DesiredHz);
        visit(5u, TolerancePpm);
        visit(6u, Enabled);
    }
    public static class Fields
    {
        public static ConfigMember<ClockOutputDesc, ClockOutputId> OutputId { get; } = new(new SourceKey(0u, 1223u), 2u, static (record, value) => record.OutputId = value);
        public static ConfigMember<ClockOutputDesc, ResourceId> ClockId { get; } = new(new SourceKey(0u, 1223u), 3u, static (record, value) => record.ClockId = value);
        public static ConfigMember<ClockOutputDesc, Hertz> DesiredHz { get; } = new(new SourceKey(0u, 1223u), 4u, static (record, value) => record.DesiredHz = value);
        public static ConfigMember<ClockOutputDesc, uint> TolerancePpm { get; } = new(new SourceKey(0u, 1223u), 5u, static (record, value) => record.TolerancePpm = value);
        public static ConfigMember<ClockOutputDesc, bool> Enabled { get; } = new(new SourceKey(0u, 1223u), 6u, static (record, value) => record.Enabled = value);
    }
}

public sealed class ClockSwitchPlan : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1225u);
    private ResourceId _ResourceId;
    public ResourceId ResourceId { get => _ResourceId; set { ConfigRecordGuard.ThrowIfFrozen(this); _ResourceId = value; } }
    private ClockOutputId _SourceOutputId;
    public ClockOutputId SourceOutputId { get => _SourceOutputId; set { ConfigRecordGuard.ThrowIfFrozen(this); _SourceOutputId = value; } }
    private ResourceId _PowerId;
    public ResourceId PowerId { get => _PowerId; set { ConfigRecordGuard.ThrowIfFrozen(this); _PowerId = value; } }
    private bool _Enabled;
    public bool Enabled { get => _Enabled; set { ConfigRecordGuard.ThrowIfFrozen(this); _Enabled = value; } }
    private Nanoseconds _ReadyTimeoutNs;
    public Nanoseconds ReadyTimeoutNs { get => _ReadyTimeoutNs; set { ConfigRecordGuard.ThrowIfFrozen(this); _ReadyTimeoutNs = value; } }
    private IReadOnlyList<ClockOutputDesc> _Outputs = Array.Empty<ClockOutputDesc>();
    public IReadOnlyList<ClockOutputDesc> Outputs { get => _Outputs; set { ConfigRecordGuard.ThrowIfFrozen(this); _Outputs = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    private uint _ApplyFlags;
    public uint ApplyFlags { get => _ApplyFlags; set { ConfigRecordGuard.ThrowIfFrozen(this); _ApplyFlags = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
        foreach (var child in Outputs) visit(child ?? throw new InvalidOperationException("OSCFG_REFERENCE: null ClockSwitchPlan.Outputs child"));
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(2u, ResourceId);
        visit(3u, SourceOutputId);
        visit(4u, PowerId);
        visit(5u, Enabled);
        visit(6u, ReadyTimeoutNs);
        visit(7u, Outputs);
        visit(9u, ApplyFlags);
    }
    public static class Fields
    {
        public static ConfigMember<ClockSwitchPlan, ResourceId> ResourceId { get; } = new(new SourceKey(0u, 1225u), 2u, static (record, value) => record.ResourceId = value);
        public static ConfigMember<ClockSwitchPlan, ClockOutputId> SourceOutputId { get; } = new(new SourceKey(0u, 1225u), 3u, static (record, value) => record.SourceOutputId = value);
        public static ConfigMember<ClockSwitchPlan, ResourceId> PowerId { get; } = new(new SourceKey(0u, 1225u), 4u, static (record, value) => record.PowerId = value);
        public static ConfigMember<ClockSwitchPlan, bool> Enabled { get; } = new(new SourceKey(0u, 1225u), 5u, static (record, value) => record.Enabled = value);
        public static ConfigMember<ClockSwitchPlan, Nanoseconds> ReadyTimeoutNs { get; } = new(new SourceKey(0u, 1225u), 6u, static (record, value) => record.ReadyTimeoutNs = value);
        public static ConfigMember<ClockSwitchPlan, IReadOnlyList<ClockOutputDesc>> Outputs { get; } = new(new SourceKey(0u, 1225u), 7u, static (record, value) => record.Outputs = value);
        public static ConfigMember<ClockSwitchPlan, uint> ApplyFlags { get; } = new(new SourceKey(0u, 1225u), 9u, static (record, value) => record.ApplyFlags = value);
    }
}

public sealed class IrqDescriptor : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1227u);
    private ResourceId _ResourceId;
    public ResourceId ResourceId { get => _ResourceId; set { ConfigRecordGuard.ThrowIfFrozen(this); _ResourceId = value; } }
    private uint _InterruptId;
    public uint InterruptId { get => _InterruptId; set { ConfigRecordGuard.ThrowIfFrozen(this); _InterruptId = value; } }
    private uint _Trigger;
    public uint Trigger { get => _Trigger; set { ConfigRecordGuard.ThrowIfFrozen(this); _Trigger = value; } }
    private uint _Priority;
    public uint Priority { get => _Priority; set { ConfigRecordGuard.ThrowIfFrozen(this); _Priority = value; } }
    private uint _CpuIndex;
    public uint CpuIndex { get => _CpuIndex; set { ConfigRecordGuard.ThrowIfFrozen(this); _CpuIndex = value; } }
    private uint _Shared;
    public uint Shared { get => _Shared; set { ConfigRecordGuard.ThrowIfFrozen(this); _Shared = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(2u, ResourceId);
        visit(3u, InterruptId);
        visit(4u, Trigger);
        visit(5u, Priority);
        visit(6u, CpuIndex);
        visit(7u, Shared);
    }
    public static class Fields
    {
        public static ConfigMember<IrqDescriptor, ResourceId> ResourceId { get; } = new(new SourceKey(0u, 1227u), 2u, static (record, value) => record.ResourceId = value);
        public static ConfigMember<IrqDescriptor, uint> InterruptId { get; } = new(new SourceKey(0u, 1227u), 3u, static (record, value) => record.InterruptId = value);
        public static ConfigMember<IrqDescriptor, uint> Trigger { get; } = new(new SourceKey(0u, 1227u), 4u, static (record, value) => record.Trigger = value);
        public static ConfigMember<IrqDescriptor, uint> Priority { get; } = new(new SourceKey(0u, 1227u), 5u, static (record, value) => record.Priority = value);
        public static ConfigMember<IrqDescriptor, uint> CpuIndex { get; } = new(new SourceKey(0u, 1227u), 6u, static (record, value) => record.CpuIndex = value);
        public static ConfigMember<IrqDescriptor, uint> Shared { get; } = new(new SourceKey(0u, 1227u), 7u, static (record, value) => record.Shared = value);
    }
}

public sealed class PinSetting : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1233u);
    private uint _PinId;
    public uint PinId { get => _PinId; set { ConfigRecordGuard.ThrowIfFrozen(this); _PinId = value; } }
    private uint _FunctionId;
    public uint FunctionId { get => _FunctionId; set { ConfigRecordGuard.ThrowIfFrozen(this); _FunctionId = value; } }
    private uint _Pull;
    public uint Pull { get => _Pull; set { ConfigRecordGuard.ThrowIfFrozen(this); _Pull = value; } }
    private uint _Drive;
    public uint Drive { get => _Drive; set { ConfigRecordGuard.ThrowIfFrozen(this); _Drive = value; } }
    private uint _SlewId;
    public uint SlewId { get => _SlewId; set { ConfigRecordGuard.ThrowIfFrozen(this); _SlewId = value; } }
    private uint _OutputInitial;
    public uint OutputInitial { get => _OutputInitial; set { ConfigRecordGuard.ThrowIfFrozen(this); _OutputInitial = value; } }
    private uint _Flags;
    public uint Flags { get => _Flags; set { ConfigRecordGuard.ThrowIfFrozen(this); _Flags = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(1u, PinId);
        visit(2u, FunctionId);
        visit(3u, Pull);
        visit(4u, Drive);
        visit(5u, SlewId);
        visit(6u, OutputInitial);
        visit(7u, Flags);
    }
    public static class Fields
    {
        public static ConfigMember<PinSetting, uint> PinId { get; } = new(new SourceKey(0u, 1233u), 1u, static (record, value) => record.PinId = value);
        public static ConfigMember<PinSetting, uint> FunctionId { get; } = new(new SourceKey(0u, 1233u), 2u, static (record, value) => record.FunctionId = value);
        public static ConfigMember<PinSetting, uint> Pull { get; } = new(new SourceKey(0u, 1233u), 3u, static (record, value) => record.Pull = value);
        public static ConfigMember<PinSetting, uint> Drive { get; } = new(new SourceKey(0u, 1233u), 4u, static (record, value) => record.Drive = value);
        public static ConfigMember<PinSetting, uint> SlewId { get; } = new(new SourceKey(0u, 1233u), 5u, static (record, value) => record.SlewId = value);
        public static ConfigMember<PinSetting, uint> OutputInitial { get; } = new(new SourceKey(0u, 1233u), 6u, static (record, value) => record.OutputInitial = value);
        public static ConfigMember<PinSetting, uint> Flags { get; } = new(new SourceKey(0u, 1233u), 7u, static (record, value) => record.Flags = value);
    }
}

public sealed class PinStateOptions : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1235u);
    private ResourceId _ResourceId;
    public ResourceId ResourceId { get => _ResourceId; set { ConfigRecordGuard.ThrowIfFrozen(this); _ResourceId = value; } }
    private uint _State;
    public uint State { get => _State; set { ConfigRecordGuard.ThrowIfFrozen(this); _State = value; } }
    private bool _SharedIdentical;
    public bool SharedIdentical { get => _SharedIdentical; set { ConfigRecordGuard.ThrowIfFrozen(this); _SharedIdentical = value; } }
    private IReadOnlyList<PinSetting> _Settings = Array.Empty<PinSetting>();
    public IReadOnlyList<PinSetting> Settings { get => _Settings; set { ConfigRecordGuard.ThrowIfFrozen(this); _Settings = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
        foreach (var child in Settings) visit(child ?? throw new InvalidOperationException("OSCFG_REFERENCE: null PinStateOptions.Settings child"));
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(2u, ResourceId);
        visit(3u, State);
        visit(4u, SharedIdentical);
        visit(5u, Settings);
    }
    public static class Fields
    {
        public static ConfigMember<PinStateOptions, ResourceId> ResourceId { get; } = new(new SourceKey(0u, 1235u), 2u, static (record, value) => record.ResourceId = value);
        public static ConfigMember<PinStateOptions, uint> State { get; } = new(new SourceKey(0u, 1235u), 3u, static (record, value) => record.State = value);
        public static ConfigMember<PinStateOptions, bool> SharedIdentical { get; } = new(new SourceKey(0u, 1235u), 4u, static (record, value) => record.SharedIdentical = value);
        public static ConfigMember<PinStateOptions, IReadOnlyList<PinSetting>> Settings { get; } = new(new SourceKey(0u, 1235u), 5u, static (record, value) => record.Settings = value);
    }
}

public sealed class PowerDomainDescriptor : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1237u);
    private ResourceId _ResourceId;
    public ResourceId ResourceId { get => _ResourceId; set { ConfigRecordGuard.ThrowIfFrozen(this); _ResourceId = value; } }
    private ResourceId _ParentId;
    public ResourceId ParentId { get => _ParentId; set { ConfigRecordGuard.ThrowIfFrozen(this); _ParentId = value; } }
    private ResourceId _RegulatorId;
    public ResourceId RegulatorId { get => _RegulatorId; set { ConfigRecordGuard.ThrowIfFrozen(this); _RegulatorId = value; } }
    private uint _InitialState;
    public uint InitialState { get => _InitialState; set { ConfigRecordGuard.ThrowIfFrozen(this); _InitialState = value; } }
    private bool _RetentionRequired;
    public bool RetentionRequired { get => _RetentionRequired; set { ConfigRecordGuard.ThrowIfFrozen(this); _RetentionRequired = value; } }
    private Nanoseconds _ReadyTimeoutNs;
    public Nanoseconds ReadyTimeoutNs { get => _ReadyTimeoutNs; set { ConfigRecordGuard.ThrowIfFrozen(this); _ReadyTimeoutNs = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(2u, ResourceId);
        visit(3u, ParentId);
        visit(4u, RegulatorId);
        visit(5u, InitialState);
        visit(6u, RetentionRequired);
        visit(8u, ReadyTimeoutNs);
    }
    public static class Fields
    {
        public static ConfigMember<PowerDomainDescriptor, ResourceId> ResourceId { get; } = new(new SourceKey(0u, 1237u), 2u, static (record, value) => record.ResourceId = value);
        public static ConfigMember<PowerDomainDescriptor, ResourceId> ParentId { get; } = new(new SourceKey(0u, 1237u), 3u, static (record, value) => record.ParentId = value);
        public static ConfigMember<PowerDomainDescriptor, ResourceId> RegulatorId { get; } = new(new SourceKey(0u, 1237u), 4u, static (record, value) => record.RegulatorId = value);
        public static ConfigMember<PowerDomainDescriptor, uint> InitialState { get; } = new(new SourceKey(0u, 1237u), 5u, static (record, value) => record.InitialState = value);
        public static ConfigMember<PowerDomainDescriptor, bool> RetentionRequired { get; } = new(new SourceKey(0u, 1237u), 6u, static (record, value) => record.RetentionRequired = value);
        public static ConfigMember<PowerDomainDescriptor, Nanoseconds> ReadyTimeoutNs { get; } = new(new SourceKey(0u, 1237u), 8u, static (record, value) => record.ReadyTimeoutNs = value);
    }
}

public sealed class RegulatorDescriptor : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1241u);
    private ResourceId _ResourceId;
    public ResourceId ResourceId { get => _ResourceId; set { ConfigRecordGuard.ThrowIfFrozen(this); _ResourceId = value; } }
    private ResourceId _ParentId;
    public ResourceId ParentId { get => _ParentId; set { ConfigRecordGuard.ThrowIfFrozen(this); _ParentId = value; } }
    private uint _MinimumUv;
    public uint MinimumUv { get => _MinimumUv; set { ConfigRecordGuard.ThrowIfFrozen(this); _MinimumUv = value; } }
    private uint _MaximumUv;
    public uint MaximumUv { get => _MaximumUv; set { ConfigRecordGuard.ThrowIfFrozen(this); _MaximumUv = value; } }
    private uint _InitialUv;
    public uint InitialUv { get => _InitialUv; set { ConfigRecordGuard.ThrowIfFrozen(this); _InitialUv = value; } }
    private bool _InitiallyEnabled;
    public bool InitiallyEnabled { get => _InitiallyEnabled; set { ConfigRecordGuard.ThrowIfFrozen(this); _InitiallyEnabled = value; } }
    private Nanoseconds _StartupDelayNs;
    public Nanoseconds StartupDelayNs { get => _StartupDelayNs; set { ConfigRecordGuard.ThrowIfFrozen(this); _StartupDelayNs = value; } }
    private Nanoseconds _ReadyTimeoutNs;
    public Nanoseconds ReadyTimeoutNs { get => _ReadyTimeoutNs; set { ConfigRecordGuard.ThrowIfFrozen(this); _ReadyTimeoutNs = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(2u, ResourceId);
        visit(3u, ParentId);
        visit(4u, MinimumUv);
        visit(5u, MaximumUv);
        visit(6u, InitialUv);
        visit(7u, InitiallyEnabled);
        visit(8u, StartupDelayNs);
        visit(9u, ReadyTimeoutNs);
    }
    public static class Fields
    {
        public static ConfigMember<RegulatorDescriptor, ResourceId> ResourceId { get; } = new(new SourceKey(0u, 1241u), 2u, static (record, value) => record.ResourceId = value);
        public static ConfigMember<RegulatorDescriptor, ResourceId> ParentId { get; } = new(new SourceKey(0u, 1241u), 3u, static (record, value) => record.ParentId = value);
        public static ConfigMember<RegulatorDescriptor, uint> MinimumUv { get; } = new(new SourceKey(0u, 1241u), 4u, static (record, value) => record.MinimumUv = value);
        public static ConfigMember<RegulatorDescriptor, uint> MaximumUv { get; } = new(new SourceKey(0u, 1241u), 5u, static (record, value) => record.MaximumUv = value);
        public static ConfigMember<RegulatorDescriptor, uint> InitialUv { get; } = new(new SourceKey(0u, 1241u), 6u, static (record, value) => record.InitialUv = value);
        public static ConfigMember<RegulatorDescriptor, bool> InitiallyEnabled { get; } = new(new SourceKey(0u, 1241u), 7u, static (record, value) => record.InitiallyEnabled = value);
        public static ConfigMember<RegulatorDescriptor, Nanoseconds> StartupDelayNs { get; } = new(new SourceKey(0u, 1241u), 8u, static (record, value) => record.StartupDelayNs = value);
        public static ConfigMember<RegulatorDescriptor, Nanoseconds> ReadyTimeoutNs { get; } = new(new SourceKey(0u, 1241u), 9u, static (record, value) => record.ReadyTimeoutNs = value);
    }
}

public sealed class ResetDescriptor : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1245u);
    private ResourceId _ResourceId;
    public ResourceId ResourceId { get => _ResourceId; set { ConfigRecordGuard.ThrowIfFrozen(this); _ResourceId = value; } }
    private ResourceId _ClockOutputId;
    public ResourceId ClockOutputId { get => _ClockOutputId; set { ConfigRecordGuard.ThrowIfFrozen(this); _ClockOutputId = value; } }
    private uint _Flags;
    public uint Flags { get => _Flags; set { ConfigRecordGuard.ThrowIfFrozen(this); _Flags = value; } }
    private Nanoseconds _MinimumPulseNs;
    public Nanoseconds MinimumPulseNs { get => _MinimumPulseNs; set { ConfigRecordGuard.ThrowIfFrozen(this); _MinimumPulseNs = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(2u, ResourceId);
        visit(3u, ClockOutputId);
        visit(5u, Flags);
        visit(6u, MinimumPulseNs);
    }
    public static class Fields
    {
        public static ConfigMember<ResetDescriptor, ResourceId> ResourceId { get; } = new(new SourceKey(0u, 1245u), 2u, static (record, value) => record.ResourceId = value);
        public static ConfigMember<ResetDescriptor, ResourceId> ClockOutputId { get; } = new(new SourceKey(0u, 1245u), 3u, static (record, value) => record.ClockOutputId = value);
        public static ConfigMember<ResetDescriptor, uint> Flags { get; } = new(new SourceKey(0u, 1245u), 5u, static (record, value) => record.Flags = value);
        public static ConfigMember<ResetDescriptor, Nanoseconds> MinimumPulseNs { get; } = new(new SourceKey(0u, 1245u), 6u, static (record, value) => record.MinimumPulseNs = value);
    }
}

public sealed class QspiCommandTemplate : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1257u);
    private QspiValuePhase _Instruction = default!;
    public QspiValuePhase Instruction { get => _Instruction; set { ConfigRecordGuard.ThrowIfFrozen(this); _Instruction = value; } }
    private QspiValuePhase _Address = default!;
    public QspiValuePhase Address { get => _Address; set { ConfigRecordGuard.ThrowIfFrozen(this); _Address = value; } }
    private QspiValuePhase _Alternate = default!;
    public QspiValuePhase Alternate { get => _Alternate; set { ConfigRecordGuard.ThrowIfFrozen(this); _Alternate = value; } }
    private uint _DummyCycles;
    public uint DummyCycles { get => _DummyCycles; set { ConfigRecordGuard.ThrowIfFrozen(this); _DummyCycles = value; } }
    private uint _DataWidth;
    public uint DataWidth { get => _DataWidth; set { ConfigRecordGuard.ThrowIfFrozen(this); _DataWidth = value; } }
    private uint _DataRate;
    public uint DataRate { get => _DataRate; set { ConfigRecordGuard.ThrowIfFrozen(this); _DataRate = value; } }
    private uint _Direction;
    public uint Direction { get => _Direction; set { ConfigRecordGuard.ThrowIfFrozen(this); _Direction = value; } }
    private bool _DqsEnabled;
    public bool DqsEnabled { get => _DqsEnabled; set { ConfigRecordGuard.ThrowIfFrozen(this); _DqsEnabled = value; } }
    private uint _ChipSelect;
    public uint ChipSelect { get => _ChipSelect; set { ConfigRecordGuard.ThrowIfFrozen(this); _ChipSelect = value; } }
    private uint _CsHighNs;
    public uint CsHighNs { get => _CsHighNs; set { ConfigRecordGuard.ThrowIfFrozen(this); _CsHighNs = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
        if (Instruction is not null) visit(Instruction);
        if (Address is not null) visit(Address);
        if (Alternate is not null) visit(Alternate);
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(1u, Instruction);
        visit(2u, Address);
        visit(3u, Alternate);
        visit(4u, DummyCycles);
        visit(5u, DataWidth);
        visit(6u, DataRate);
        visit(7u, Direction);
        visit(8u, DqsEnabled);
        visit(9u, ChipSelect);
        visit(10u, CsHighNs);
    }
    public static class Fields
    {
        public static ConfigMember<QspiCommandTemplate, QspiValuePhase> Instruction { get; } = new(new SourceKey(0u, 1257u), 1u, static (record, value) => record.Instruction = value);
        public static ConfigMember<QspiCommandTemplate, QspiValuePhase> Address { get; } = new(new SourceKey(0u, 1257u), 2u, static (record, value) => record.Address = value);
        public static ConfigMember<QspiCommandTemplate, QspiValuePhase> Alternate { get; } = new(new SourceKey(0u, 1257u), 3u, static (record, value) => record.Alternate = value);
        public static ConfigMember<QspiCommandTemplate, uint> DummyCycles { get; } = new(new SourceKey(0u, 1257u), 4u, static (record, value) => record.DummyCycles = value);
        public static ConfigMember<QspiCommandTemplate, uint> DataWidth { get; } = new(new SourceKey(0u, 1257u), 5u, static (record, value) => record.DataWidth = value);
        public static ConfigMember<QspiCommandTemplate, uint> DataRate { get; } = new(new SourceKey(0u, 1257u), 6u, static (record, value) => record.DataRate = value);
        public static ConfigMember<QspiCommandTemplate, uint> Direction { get; } = new(new SourceKey(0u, 1257u), 7u, static (record, value) => record.Direction = value);
        public static ConfigMember<QspiCommandTemplate, bool> DqsEnabled { get; } = new(new SourceKey(0u, 1257u), 8u, static (record, value) => record.DqsEnabled = value);
        public static ConfigMember<QspiCommandTemplate, uint> ChipSelect { get; } = new(new SourceKey(0u, 1257u), 9u, static (record, value) => record.ChipSelect = value);
        public static ConfigMember<QspiCommandTemplate, uint> CsHighNs { get; } = new(new SourceKey(0u, 1257u), 10u, static (record, value) => record.CsHighNs = value);
    }
}

public sealed class QspiOptions : IBindingOptions<QspiController>, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1258u);
    public uint BindingId => 65549u;
    public ContractVersion Schema => new(1, 0);
    private Hertz _DesiredClockHz;
    public Hertz DesiredClockHz { get => _DesiredClockHz; set { ConfigRecordGuard.ThrowIfFrozen(this); _DesiredClockHz = value; } }
    private Bytes _TargetCapacityBytes;
    public Bytes TargetCapacityBytes { get => _TargetCapacityBytes; set { ConfigRecordGuard.ThrowIfFrozen(this); _TargetCapacityBytes = value; } }
    private uint _ChipSelect;
    public uint ChipSelect { get => _ChipSelect; set { ConfigRecordGuard.ThrowIfFrozen(this); _ChipSelect = value; } }
    private uint _AddressBits;
    public uint AddressBits { get => _AddressBits; set { ConfigRecordGuard.ThrowIfFrozen(this); _AddressBits = value; } }
    private Bytes _PageBytes;
    public Bytes PageBytes { get => _PageBytes; set { ConfigRecordGuard.ThrowIfFrozen(this); _PageBytes = value; } }
    private Bytes _EraseBytes;
    public Bytes EraseBytes { get => _EraseBytes; set { ConfigRecordGuard.ThrowIfFrozen(this); _EraseBytes = value; } }
    private IReadOnlyList<QspiCommandTemplate> _Templates = Array.Empty<QspiCommandTemplate>();
    public IReadOnlyList<QspiCommandTemplate> Templates { get => _Templates; set { ConfigRecordGuard.ThrowIfFrozen(this); _Templates = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    private IReadOnlyList<QspiWindowDesc> _Windows = Array.Empty<QspiWindowDesc>();
    public IReadOnlyList<QspiWindowDesc> Windows { get => _Windows; set { ConfigRecordGuard.ThrowIfFrozen(this); _Windows = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    private IReadOnlyList<uint> _InitTemplates = Array.Empty<uint>();
    public IReadOnlyList<uint> InitTemplates { get => _InitTemplates; set { ConfigRecordGuard.ThrowIfFrozen(this); _InitTemplates = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
        foreach (var child in Templates) visit(child ?? throw new InvalidOperationException("OSCFG_REFERENCE: null QspiOptions.Templates child"));
        foreach (var child in Windows) visit(child ?? throw new InvalidOperationException("OSCFG_REFERENCE: null QspiOptions.Windows child"));
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(4u, DesiredClockHz);
        visit(5u, TargetCapacityBytes);
        visit(6u, ChipSelect);
        visit(7u, AddressBits);
        visit(8u, PageBytes);
        visit(9u, EraseBytes);
        visit(10u, Templates);
        visit(12u, Windows);
        visit(14u, InitTemplates);
    }
    public static class Fields
    {
        public static ConfigMember<QspiOptions, Hertz> DesiredClockHz { get; } = new(new SourceKey(0u, 1258u), 4u, static (record, value) => record.DesiredClockHz = value);
        public static ConfigMember<QspiOptions, Bytes> TargetCapacityBytes { get; } = new(new SourceKey(0u, 1258u), 5u, static (record, value) => record.TargetCapacityBytes = value);
        public static ConfigMember<QspiOptions, uint> ChipSelect { get; } = new(new SourceKey(0u, 1258u), 6u, static (record, value) => record.ChipSelect = value);
        public static ConfigMember<QspiOptions, uint> AddressBits { get; } = new(new SourceKey(0u, 1258u), 7u, static (record, value) => record.AddressBits = value);
        public static ConfigMember<QspiOptions, Bytes> PageBytes { get; } = new(new SourceKey(0u, 1258u), 8u, static (record, value) => record.PageBytes = value);
        public static ConfigMember<QspiOptions, Bytes> EraseBytes { get; } = new(new SourceKey(0u, 1258u), 9u, static (record, value) => record.EraseBytes = value);
        public static ConfigMember<QspiOptions, IReadOnlyList<QspiCommandTemplate>> Templates { get; } = new(new SourceKey(0u, 1258u), 10u, static (record, value) => record.Templates = value);
        public static ConfigMember<QspiOptions, IReadOnlyList<QspiWindowDesc>> Windows { get; } = new(new SourceKey(0u, 1258u), 12u, static (record, value) => record.Windows = value);
        public static ConfigMember<QspiOptions, IReadOnlyList<uint>> InitTemplates { get; } = new(new SourceKey(0u, 1258u), 14u, static (record, value) => record.InitTemplates = value);
    }
}

public sealed class QspiValuePhase : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1260u);
    private uint _Width;
    public uint Width { get => _Width; set { ConfigRecordGuard.ThrowIfFrozen(this); _Width = value; } }
    private uint _Rate;
    public uint Rate { get => _Rate; set { ConfigRecordGuard.ThrowIfFrozen(this); _Rate = value; } }
    private uint _BitCount;
    public uint BitCount { get => _BitCount; set { ConfigRecordGuard.ThrowIfFrozen(this); _BitCount = value; } }
    private ulong _Value;
    public ulong Value { get => _Value; set { ConfigRecordGuard.ThrowIfFrozen(this); _Value = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(1u, Width);
        visit(2u, Rate);
        visit(3u, BitCount);
        visit(4u, Value);
    }
    public static class Fields
    {
        public static ConfigMember<QspiValuePhase, uint> Width { get; } = new(new SourceKey(0u, 1260u), 1u, static (record, value) => record.Width = value);
        public static ConfigMember<QspiValuePhase, uint> Rate { get; } = new(new SourceKey(0u, 1260u), 2u, static (record, value) => record.Rate = value);
        public static ConfigMember<QspiValuePhase, uint> BitCount { get; } = new(new SourceKey(0u, 1260u), 3u, static (record, value) => record.BitCount = value);
        public static ConfigMember<QspiValuePhase, ulong> Value { get; } = new(new SourceKey(0u, 1260u), 4u, static (record, value) => record.Value = value);
    }
}

public sealed class QspiWindowDesc : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1261u);
    private uint _WindowId;
    public uint WindowId { get => _WindowId; set { ConfigRecordGuard.ThrowIfFrozen(this); _WindowId = value; } }
    private uint _ReadTemplateIndex;
    public uint ReadTemplateIndex { get => _ReadTemplateIndex; set { ConfigRecordGuard.ThrowIfFrozen(this); _ReadTemplateIndex = value; } }
    private uint _WriteTemplateIndex;
    public uint WriteTemplateIndex { get => _WriteTemplateIndex; set { ConfigRecordGuard.ThrowIfFrozen(this); _WriteTemplateIndex = value; } }
    private bool _WriteTemplatePresent;
    public bool WriteTemplatePresent { get => _WriteTemplatePresent; set { ConfigRecordGuard.ThrowIfFrozen(this); _WriteTemplatePresent = value; } }
    private BackingId _BackingId;
    public BackingId BackingId { get => _BackingId; set { ConfigRecordGuard.ThrowIfFrozen(this); _BackingId = value; } }
    private uint _Access;
    public uint Access { get => _Access; set { ConfigRecordGuard.ThrowIfFrozen(this); _Access = value; } }
    private uint _TimeoutCounterCycles;
    public uint TimeoutCounterCycles { get => _TimeoutCounterCycles; set { ConfigRecordGuard.ThrowIfFrozen(this); _TimeoutCounterCycles = value; } }
    private Bytes _Length;
    public Bytes Length { get => _Length; set { ConfigRecordGuard.ThrowIfFrozen(this); _Length = value; } }
    private ulong _CpuWindowBase;
    public ulong CpuWindowBase { get => _CpuWindowBase; set { ConfigRecordGuard.ThrowIfFrozen(this); _CpuWindowBase = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(1u, WindowId);
        visit(2u, ReadTemplateIndex);
        visit(3u, WriteTemplateIndex);
        visit(4u, WriteTemplatePresent);
        visit(5u, BackingId);
        visit(6u, Access);
        visit(7u, TimeoutCounterCycles);
        visit(9u, Length);
        visit(10u, CpuWindowBase);
    }
    public static class Fields
    {
        public static ConfigMember<QspiWindowDesc, uint> WindowId { get; } = new(new SourceKey(0u, 1261u), 1u, static (record, value) => record.WindowId = value);
        public static ConfigMember<QspiWindowDesc, uint> ReadTemplateIndex { get; } = new(new SourceKey(0u, 1261u), 2u, static (record, value) => record.ReadTemplateIndex = value);
        public static ConfigMember<QspiWindowDesc, uint> WriteTemplateIndex { get; } = new(new SourceKey(0u, 1261u), 3u, static (record, value) => record.WriteTemplateIndex = value);
        public static ConfigMember<QspiWindowDesc, bool> WriteTemplatePresent { get; } = new(new SourceKey(0u, 1261u), 4u, static (record, value) => record.WriteTemplatePresent = value);
        public static ConfigMember<QspiWindowDesc, BackingId> BackingId { get; } = new(new SourceKey(0u, 1261u), 5u, static (record, value) => record.BackingId = value);
        public static ConfigMember<QspiWindowDesc, uint> Access { get; } = new(new SourceKey(0u, 1261u), 6u, static (record, value) => record.Access = value);
        public static ConfigMember<QspiWindowDesc, uint> TimeoutCounterCycles { get; } = new(new SourceKey(0u, 1261u), 7u, static (record, value) => record.TimeoutCounterCycles = value);
        public static ConfigMember<QspiWindowDesc, Bytes> Length { get; } = new(new SourceKey(0u, 1261u), 9u, static (record, value) => record.Length = value);
        public static ConfigMember<QspiWindowDesc, ulong> CpuWindowBase { get; } = new(new SourceKey(0u, 1261u), 10u, static (record, value) => record.CpuWindowBase = value);
    }
}

public sealed class SpiConfig : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1292u);
    private Hertz _FrequencyHz;
    public Hertz FrequencyHz { get => _FrequencyHz; set { ConfigRecordGuard.ThrowIfFrozen(this); _FrequencyHz = value; } }
    private RateGoalKind _RateGoalKind;
    public RateGoalKind RateGoalKind { get => _RateGoalKind; set { ConfigRecordGuard.ThrowIfFrozen(this); _RateGoalKind = value; } }
    private SpiMode _Mode;
    public SpiMode Mode { get => _Mode; set { ConfigRecordGuard.ThrowIfFrozen(this); _Mode = value; } }
    private uint _WordBits;
    public uint WordBits { get => _WordBits; set { ConfigRecordGuard.ThrowIfFrozen(this); _WordBits = value; } }
    private SpiBitOrder _BitOrder;
    public SpiBitOrder BitOrder { get => _BitOrder; set { ConfigRecordGuard.ThrowIfFrozen(this); _BitOrder = value; } }
    private Nanoseconds _CsSetupNs;
    public Nanoseconds CsSetupNs { get => _CsSetupNs; set { ConfigRecordGuard.ThrowIfFrozen(this); _CsSetupNs = value; } }
    private Nanoseconds _CsHoldNs;
    public Nanoseconds CsHoldNs { get => _CsHoldNs; set { ConfigRecordGuard.ThrowIfFrozen(this); _CsHoldNs = value; } }
    private Nanoseconds _CsInactiveNs;
    public Nanoseconds CsInactiveNs { get => _CsInactiveNs; set { ConfigRecordGuard.ThrowIfFrozen(this); _CsInactiveNs = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(2u, FrequencyHz);
        visit(3u, RateGoalKind);
        visit(4u, Mode);
        visit(5u, WordBits);
        visit(6u, BitOrder);
        visit(7u, CsSetupNs);
        visit(8u, CsHoldNs);
        visit(9u, CsInactiveNs);
    }
    public static class Fields
    {
        public static ConfigMember<SpiConfig, Hertz> FrequencyHz { get; } = new(new SourceKey(0u, 1292u), 2u, static (record, value) => record.FrequencyHz = value);
        public static ConfigMember<SpiConfig, RateGoalKind> RateGoalKind { get; } = new(new SourceKey(0u, 1292u), 3u, static (record, value) => record.RateGoalKind = value);
        public static ConfigMember<SpiConfig, SpiMode> Mode { get; } = new(new SourceKey(0u, 1292u), 4u, static (record, value) => record.Mode = value);
        public static ConfigMember<SpiConfig, uint> WordBits { get; } = new(new SourceKey(0u, 1292u), 5u, static (record, value) => record.WordBits = value);
        public static ConfigMember<SpiConfig, SpiBitOrder> BitOrder { get; } = new(new SourceKey(0u, 1292u), 6u, static (record, value) => record.BitOrder = value);
        public static ConfigMember<SpiConfig, Nanoseconds> CsSetupNs { get; } = new(new SourceKey(0u, 1292u), 7u, static (record, value) => record.CsSetupNs = value);
        public static ConfigMember<SpiConfig, Nanoseconds> CsHoldNs { get; } = new(new SourceKey(0u, 1292u), 8u, static (record, value) => record.CsHoldNs = value);
        public static ConfigMember<SpiConfig, Nanoseconds> CsInactiveNs { get; } = new(new SourceKey(0u, 1292u), 9u, static (record, value) => record.CsInactiveNs = value);
    }
}

public sealed class SpiTargetConnection : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1298u);
    private IDeviceRef<SpiController> _ControllerDeviceId = default!;
    public IDeviceRef<SpiController> ControllerDeviceId { get => _ControllerDeviceId; set { ConfigRecordGuard.ThrowIfFrozen(this); _ControllerDeviceId = value; } }
    private SpiChipSelectRef _ChipSelectId = default!;
    public SpiChipSelectRef ChipSelectId { get => _ChipSelectId; set { ConfigRecordGuard.ThrowIfFrozen(this); _ChipSelectId = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(2u, ControllerDeviceId);
        visit(3u, ChipSelectId);
    }
    public static class Fields
    {
        public static ConfigMember<SpiTargetConnection, IDeviceRef<SpiController>> ControllerDeviceId { get; } = new(new SourceKey(0u, 1298u), 2u, static (record, value) => record.ControllerDeviceId = value);
        public static ConfigMember<SpiTargetConnection, SpiChipSelectRef> ChipSelectId { get; } = new(new SourceKey(0u, 1298u), 3u, static (record, value) => record.ChipSelectId = value);
    }
}

public sealed class UartConfig : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1306u);
    private uint _Baudrate;
    public uint Baudrate { get => _Baudrate; set { ConfigRecordGuard.ThrowIfFrozen(this); _Baudrate = value; } }
    private uint _DataBits;
    public uint DataBits { get => _DataBits; set { ConfigRecordGuard.ThrowIfFrozen(this); _DataBits = value; } }
    private UartParity _Parity;
    public UartParity Parity { get => _Parity; set { ConfigRecordGuard.ThrowIfFrozen(this); _Parity = value; } }
    private uint _StopHalfBits;
    public uint StopHalfBits { get => _StopHalfBits; set { ConfigRecordGuard.ThrowIfFrozen(this); _StopHalfBits = value; } }
    private UartFlow _FlowControl;
    public UartFlow FlowControl { get => _FlowControl; set { ConfigRecordGuard.ThrowIfFrozen(this); _FlowControl = value; } }
    private UartRs485 _Rs485Mode;
    public UartRs485 Rs485Mode { get => _Rs485Mode; set { ConfigRecordGuard.ThrowIfFrozen(this); _Rs485Mode = value; } }
    private Nanoseconds _DeAssertNs;
    public Nanoseconds DeAssertNs { get => _DeAssertNs; set { ConfigRecordGuard.ThrowIfFrozen(this); _DeAssertNs = value; } }
    private Nanoseconds _DeReleaseNs;
    public Nanoseconds DeReleaseNs { get => _DeReleaseNs; set { ConfigRecordGuard.ThrowIfFrozen(this); _DeReleaseNs = value; } }
    private uint _RxIdleUs;
    public uint RxIdleUs { get => _RxIdleUs; set { ConfigRecordGuard.ThrowIfFrozen(this); _RxIdleUs = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(2u, Baudrate);
        visit(3u, DataBits);
        visit(4u, Parity);
        visit(5u, StopHalfBits);
        visit(6u, FlowControl);
        visit(7u, Rs485Mode);
        visit(8u, DeAssertNs);
        visit(9u, DeReleaseNs);
        visit(10u, RxIdleUs);
    }
    public static class Fields
    {
        public static ConfigMember<UartConfig, uint> Baudrate { get; } = new(new SourceKey(0u, 1306u), 2u, static (record, value) => record.Baudrate = value);
        public static ConfigMember<UartConfig, uint> DataBits { get; } = new(new SourceKey(0u, 1306u), 3u, static (record, value) => record.DataBits = value);
        public static ConfigMember<UartConfig, UartParity> Parity { get; } = new(new SourceKey(0u, 1306u), 4u, static (record, value) => record.Parity = value);
        public static ConfigMember<UartConfig, uint> StopHalfBits { get; } = new(new SourceKey(0u, 1306u), 5u, static (record, value) => record.StopHalfBits = value);
        public static ConfigMember<UartConfig, UartFlow> FlowControl { get; } = new(new SourceKey(0u, 1306u), 6u, static (record, value) => record.FlowControl = value);
        public static ConfigMember<UartConfig, UartRs485> Rs485Mode { get; } = new(new SourceKey(0u, 1306u), 7u, static (record, value) => record.Rs485Mode = value);
        public static ConfigMember<UartConfig, Nanoseconds> DeAssertNs { get; } = new(new SourceKey(0u, 1306u), 8u, static (record, value) => record.DeAssertNs = value);
        public static ConfigMember<UartConfig, Nanoseconds> DeReleaseNs { get; } = new(new SourceKey(0u, 1306u), 9u, static (record, value) => record.DeReleaseNs = value);
        public static ConfigMember<UartConfig, uint> RxIdleUs { get; } = new(new SourceKey(0u, 1306u), 10u, static (record, value) => record.RxIdleUs = value);
    }
}

public sealed class UartOpenOptions : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1308u);
    private Bytes _RxRingBytes;
    public Bytes RxRingBytes { get => _RxRingBytes; set { ConfigRecordGuard.ThrowIfFrozen(this); _RxRingBytes = value; } }
    private Bytes _RxChunkBytes;
    public Bytes RxChunkBytes { get => _RxChunkBytes; set { ConfigRecordGuard.ThrowIfFrozen(this); _RxChunkBytes = value; } }
    private UartRxProfile _RxProfile = default!;
    public UartRxProfile RxProfile { get => _RxProfile; set { ConfigRecordGuard.ThrowIfFrozen(this); _RxProfile = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
        if (RxProfile is not null) visit(RxProfile);
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(3u, RxRingBytes);
        visit(4u, RxChunkBytes);
        visit(6u, RxProfile);
    }
    public static class Fields
    {
        public static ConfigMember<UartOpenOptions, Bytes> RxRingBytes { get; } = new(new SourceKey(0u, 1308u), 3u, static (record, value) => record.RxRingBytes = value);
        public static ConfigMember<UartOpenOptions, Bytes> RxChunkBytes { get; } = new(new SourceKey(0u, 1308u), 4u, static (record, value) => record.RxChunkBytes = value);
        public static ConfigMember<UartOpenOptions, UartRxProfile> RxProfile { get; } = new(new SourceKey(0u, 1308u), 6u, static (record, value) => record.RxProfile = value);
    }
}

public sealed class UartRxProfile : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 1313u);
    private UartRxMode _Mode;
    public UartRxMode Mode { get => _Mode; set { ConfigRecordGuard.ThrowIfFrozen(this); _Mode = value; } }
    private UartDelimiter _Delimiter;
    public UartDelimiter Delimiter { get => _Delimiter; set { ConfigRecordGuard.ThrowIfFrozen(this); _Delimiter = value; } }
    private Bytes _MaxPacketBytes;
    public Bytes MaxPacketBytes { get => _MaxPacketBytes; set { ConfigRecordGuard.ThrowIfFrozen(this); _MaxPacketBytes = value; } }
    private uint _PacketPoolCount;
    public uint PacketPoolCount { get => _PacketPoolCount; set { ConfigRecordGuard.ThrowIfFrozen(this); _PacketPoolCount = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(2u, Mode);
        visit(3u, Delimiter);
        visit(4u, MaxPacketBytes);
        visit(5u, PacketPoolCount);
    }
    public static class Fields
    {
        public static ConfigMember<UartRxProfile, UartRxMode> Mode { get; } = new(new SourceKey(0u, 1313u), 2u, static (record, value) => record.Mode = value);
        public static ConfigMember<UartRxProfile, UartDelimiter> Delimiter { get; } = new(new SourceKey(0u, 1313u), 3u, static (record, value) => record.Delimiter = value);
        public static ConfigMember<UartRxProfile, Bytes> MaxPacketBytes { get; } = new(new SourceKey(0u, 1313u), 4u, static (record, value) => record.MaxPacketBytes = value);
        public static ConfigMember<UartRxProfile, uint> PacketPoolCount { get; } = new(new SourceKey(0u, 1313u), 5u, static (record, value) => record.PacketPoolCount = value);
    }
}

public sealed class TransportPolicyOptions : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 2000u);
    private IReadOnlyList<TransportPolicyEntry> _Entries = Array.Empty<TransportPolicyEntry>();
    public IReadOnlyList<TransportPolicyEntry> Entries { get => _Entries; set { ConfigRecordGuard.ThrowIfFrozen(this); _Entries = value is null ? throw new ArgumentNullException(nameof(value)) : Array.AsReadOnly(value.ToArray()); } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
        foreach (var child in Entries) visit(child ?? throw new InvalidOperationException("OSCFG_REFERENCE: null TransportPolicyOptions.Entries child"));
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(2u, Entries);
    }
    public static class Fields
    {
        public static ConfigMember<TransportPolicyOptions, IReadOnlyList<TransportPolicyEntry>> Entries { get; } = new(new SourceKey(0u, 2000u), 2u, static (record, value) => record.Entries = value);
    }
}

public sealed class TransportPolicyEntry : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 2001u);
    private uint _OperationClass;
    public uint OperationClass { get => _OperationClass; set { ConfigRecordGuard.ThrowIfFrozen(this); _OperationClass = value; } }
    private TransportDirection _Direction;
    public TransportDirection Direction { get => _Direction; set { ConfigRecordGuard.ThrowIfFrozen(this); _Direction = value; } }
    private TransportMode _Mode;
    public TransportMode Mode { get => _Mode; set { ConfigRecordGuard.ThrowIfFrozen(this); _Mode = value; } }
    private uint _PathId;
    public uint PathId { get => _PathId; set { ConfigRecordGuard.ThrowIfFrozen(this); _PathId = value; } }
    private bool _AllowBounce;
    public bool AllowBounce { get => _AllowBounce; set { ConfigRecordGuard.ThrowIfFrozen(this); _AllowBounce = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(1u, OperationClass);
        visit(2u, Direction);
        visit(3u, Mode);
        visit(4u, PathId);
        visit(5u, AllowBounce);
    }
    public static class Fields
    {
        public static ConfigMember<TransportPolicyEntry, uint> OperationClass { get; } = new(new SourceKey(0u, 2001u), 1u, static (record, value) => record.OperationClass = value);
        public static ConfigMember<TransportPolicyEntry, TransportDirection> Direction { get; } = new(new SourceKey(0u, 2001u), 2u, static (record, value) => record.Direction = value);
        public static ConfigMember<TransportPolicyEntry, TransportMode> Mode { get; } = new(new SourceKey(0u, 2001u), 3u, static (record, value) => record.Mode = value);
        public static ConfigMember<TransportPolicyEntry, uint> PathId { get; } = new(new SourceKey(0u, 2001u), 4u, static (record, value) => record.PathId = value);
        public static ConfigMember<TransportPolicyEntry, bool> AllowBounce { get; } = new(new SourceKey(0u, 2001u), 5u, static (record, value) => record.AllowBounce = value);
    }
}

public sealed class UartDefaultOptions : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 2003u);
    private UartOpenOptions _Open = default!;
    public UartOpenOptions Open { get => _Open; set { ConfigRecordGuard.ThrowIfFrozen(this); _Open = value; } }
    private UartConfig _InitialLine = default!;
    public UartConfig InitialLine { get => _InitialLine; set { ConfigRecordGuard.ThrowIfFrozen(this); _InitialLine = value; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
        if (Open is not null) visit(Open);
        if (InitialLine is not null) visit(InitialLine);
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(2u, Open);
        visit(3u, InitialLine);
    }
    public static class Fields
    {
        public static ConfigMember<UartDefaultOptions, UartOpenOptions> Open { get; } = new(new SourceKey(0u, 2003u), 2u, static (record, value) => record.Open = value);
        public static ConfigMember<UartDefaultOptions, UartConfig> InitialLine { get; } = new(new SourceKey(0u, 2003u), 3u, static (record, value) => record.InitialLine = value);
    }
}

public sealed class PinStatePairOptions : IConfigRecord, IConfigRecordChildren, IConfigRecordIdentity, IConfigRecordValues
{
    SourceKey IConfigRecordIdentity.SourceKey => new(0u, 2004u);
    private PinStateOptions _Active = default!;
    public PinStateOptions Active { get => _Active; set { ConfigRecordGuard.ThrowIfFrozen(this); _Active = value; } }
    private bool _HasSleep;
    public bool HasSleep { get => _HasSleep; internal set { ConfigRecordGuard.ThrowIfFrozen(this); _HasSleep = value; } }
    private PinStateOptions? _Sleep = default!;
    public PinStateOptions? Sleep { get => _Sleep; set { ConfigRecordGuard.ThrowIfFrozen(this); _Sleep = value; _HasSleep = value is not null; } }
    void IConfigRecordChildren.VisitChildren(Action<IConfigRecord> visit)
    {
        if (Active is not null) visit(Active);
        if (Sleep is not null) visit(Sleep);
    }
    void IConfigRecordValues.VisitValues(Action<uint, object?> visit)
    {
        visit(2u, Active);
        visit(3u, HasSleep);
        visit(4u, Sleep);
    }
    public static class Fields
    {
        public static ConfigMember<PinStatePairOptions, PinStateOptions> Active { get; } = new(new SourceKey(0u, 2004u), 2u, static (record, value) => record.Active = value);
        public static ConfigMember<PinStatePairOptions, PinStateOptions?> Sleep { get; } = new(new SourceKey(0u, 2004u), 4u, static (record, value) => record.Sleep = value);
    }
}

internal static class GeneratedRecordCatalog
{
    private static readonly IReadOnlyDictionary<Type, SourceKey> Records = new Dictionary<Type, SourceKey>
    {
        [typeof(AdcChannelConfig)] = new(0u, 1001u),
        [typeof(AdcConfig)] = new(0u, 1003u),
        [typeof(FmcInitCommand)] = new(0u, 1045u),
        [typeof(FmcAsyncTiming)] = new(0u, 1147u),
        [typeof(FmcInitSequence)] = new(0u, 1150u),
        [typeof(FmcOptions)] = new(0u, 1152u),
        [typeof(FmcTargetDesc)] = new(0u, 1153u),
        [typeof(SdramTiming)] = new(0u, 1154u),
        [typeof(DmaRouteOptions)] = new(0u, 1176u),
        [typeof(MemoryDomainOptions)] = new(0u, 1179u),
        [typeof(MemoryGeometry)] = new(0u, 1187u),
        [typeof(PlatformAlias)] = new(0u, 1199u),
        [typeof(PlatformBootAction)] = new(0u, 1202u),
        [typeof(PlatformBusDescriptor)] = new(0u, 1203u),
        [typeof(PlatformCpu)] = new(0u, 1205u),
        [typeof(PlatformDefault)] = new(0u, 1206u),
        [typeof(PlatformDependency)] = new(0u, 1207u),
        [typeof(PlatformDescription)] = new(0u, 1208u),
        [typeof(DeviceDescription)] = new(0u, 1209u),
        [typeof(PlatformExternalMemory)] = new(0u, 1210u),
        [typeof(PlatformMemoryIntent)] = new(0u, 1212u),
        [typeof(PlatformPlacement)] = new(0u, 1213u),
        [typeof(ResourceDescription)] = new(0u, 1215u),
        [typeof(PlatformResourceRef)] = new(0u, 1216u),
        [typeof(ClockOutputDesc)] = new(0u, 1223u),
        [typeof(ClockSwitchPlan)] = new(0u, 1225u),
        [typeof(IrqDescriptor)] = new(0u, 1227u),
        [typeof(PinSetting)] = new(0u, 1233u),
        [typeof(PinStateOptions)] = new(0u, 1235u),
        [typeof(PowerDomainDescriptor)] = new(0u, 1237u),
        [typeof(RegulatorDescriptor)] = new(0u, 1241u),
        [typeof(ResetDescriptor)] = new(0u, 1245u),
        [typeof(QspiCommandTemplate)] = new(0u, 1257u),
        [typeof(QspiOptions)] = new(0u, 1258u),
        [typeof(QspiValuePhase)] = new(0u, 1260u),
        [typeof(QspiWindowDesc)] = new(0u, 1261u),
        [typeof(SpiConfig)] = new(0u, 1292u),
        [typeof(SpiTargetConnection)] = new(0u, 1298u),
        [typeof(UartConfig)] = new(0u, 1306u),
        [typeof(UartOpenOptions)] = new(0u, 1308u),
        [typeof(UartRxProfile)] = new(0u, 1313u),
        [typeof(TransportPolicyOptions)] = new(0u, 2000u),
        [typeof(TransportPolicyEntry)] = new(0u, 2001u),
        [typeof(UartDefaultOptions)] = new(0u, 2003u),
        [typeof(PinStatePairOptions)] = new(0u, 2004u),
    };
    internal static bool TryGet(Type type, out SourceKey sourceKey) =>
        Records.TryGetValue(type, out sourceKey);
    internal static IConfigRecord CreateRoot(SourceKey key) => key switch
    {
        { NamespaceBindingId: 0u, RecordId: 1003u } => new AdcConfig(),
        { NamespaceBindingId: 0u, RecordId: 1152u } => new FmcOptions(),
        { NamespaceBindingId: 0u, RecordId: 1176u } => new DmaRouteOptions(),
        { NamespaceBindingId: 0u, RecordId: 1179u } => new MemoryDomainOptions(),
        { NamespaceBindingId: 0u, RecordId: 1203u } => new PlatformBusDescriptor(),
        { NamespaceBindingId: 0u, RecordId: 1223u } => new ClockOutputDesc(),
        { NamespaceBindingId: 0u, RecordId: 1225u } => new ClockSwitchPlan(),
        { NamespaceBindingId: 0u, RecordId: 1227u } => new IrqDescriptor(),
        { NamespaceBindingId: 0u, RecordId: 1237u } => new PowerDomainDescriptor(),
        { NamespaceBindingId: 0u, RecordId: 1241u } => new RegulatorDescriptor(),
        { NamespaceBindingId: 0u, RecordId: 1245u } => new ResetDescriptor(),
        { NamespaceBindingId: 0u, RecordId: 1258u } => new QspiOptions(),
        { NamespaceBindingId: 0u, RecordId: 1292u } => new SpiConfig(),
        { NamespaceBindingId: 0u, RecordId: 1298u } => new SpiTargetConnection(),
        { NamespaceBindingId: 0u, RecordId: 2000u } => new TransportPolicyOptions(),
        { NamespaceBindingId: 0u, RecordId: 2003u } => new UartDefaultOptions(),
        { NamespaceBindingId: 0u, RecordId: 2004u } => new PinStatePairOptions(),
        _ => throw new InvalidDataException("OSCFG_SCHEMA_VERSION: unregistered default root")
    };
    internal static IConfigRecord CreateRecord(SourceKey key) => key switch
    {
        { NamespaceBindingId: 0u, RecordId: 1001u } => new AdcChannelConfig(),
        { NamespaceBindingId: 0u, RecordId: 1003u } => new AdcConfig(),
        { NamespaceBindingId: 0u, RecordId: 1045u } => new FmcInitCommand(),
        { NamespaceBindingId: 0u, RecordId: 1147u } => new FmcAsyncTiming(),
        { NamespaceBindingId: 0u, RecordId: 1150u } => new FmcInitSequence(),
        { NamespaceBindingId: 0u, RecordId: 1152u } => new FmcOptions(),
        { NamespaceBindingId: 0u, RecordId: 1153u } => new FmcTargetDesc(),
        { NamespaceBindingId: 0u, RecordId: 1154u } => new SdramTiming(),
        { NamespaceBindingId: 0u, RecordId: 1176u } => new DmaRouteOptions(),
        { NamespaceBindingId: 0u, RecordId: 1179u } => new MemoryDomainOptions(),
        { NamespaceBindingId: 0u, RecordId: 1187u } => new MemoryGeometry(),
        { NamespaceBindingId: 0u, RecordId: 1199u } => new PlatformAlias(),
        { NamespaceBindingId: 0u, RecordId: 1202u } => new PlatformBootAction(),
        { NamespaceBindingId: 0u, RecordId: 1203u } => new PlatformBusDescriptor(),
        { NamespaceBindingId: 0u, RecordId: 1205u } => new PlatformCpu(),
        { NamespaceBindingId: 0u, RecordId: 1206u } => new PlatformDefault(),
        { NamespaceBindingId: 0u, RecordId: 1207u } => new PlatformDependency(),
        { NamespaceBindingId: 0u, RecordId: 1208u } => new PlatformDescription(),
        { NamespaceBindingId: 0u, RecordId: 1209u } => new DeviceDescription(),
        { NamespaceBindingId: 0u, RecordId: 1210u } => new PlatformExternalMemory(),
        { NamespaceBindingId: 0u, RecordId: 1212u } => new PlatformMemoryIntent(),
        { NamespaceBindingId: 0u, RecordId: 1213u } => new PlatformPlacement(),
        { NamespaceBindingId: 0u, RecordId: 1215u } => new ResourceDescription(),
        { NamespaceBindingId: 0u, RecordId: 1216u } => new PlatformResourceRef(),
        { NamespaceBindingId: 0u, RecordId: 2001u } => new TransportPolicyEntry(),
        { NamespaceBindingId: 0u, RecordId: 2000u } => new TransportPolicyOptions(),
        { NamespaceBindingId: 0u, RecordId: 1223u } => new ClockOutputDesc(),
        { NamespaceBindingId: 0u, RecordId: 1225u } => new ClockSwitchPlan(),
        { NamespaceBindingId: 0u, RecordId: 1227u } => new IrqDescriptor(),
        { NamespaceBindingId: 0u, RecordId: 1233u } => new PinSetting(),
        { NamespaceBindingId: 0u, RecordId: 1235u } => new PinStateOptions(),
        { NamespaceBindingId: 0u, RecordId: 2004u } => new PinStatePairOptions(),
        { NamespaceBindingId: 0u, RecordId: 1237u } => new PowerDomainDescriptor(),
        { NamespaceBindingId: 0u, RecordId: 1241u } => new RegulatorDescriptor(),
        { NamespaceBindingId: 0u, RecordId: 1245u } => new ResetDescriptor(),
        { NamespaceBindingId: 0u, RecordId: 1257u } => new QspiCommandTemplate(),
        { NamespaceBindingId: 0u, RecordId: 1258u } => new QspiOptions(),
        { NamespaceBindingId: 0u, RecordId: 1260u } => new QspiValuePhase(),
        { NamespaceBindingId: 0u, RecordId: 1261u } => new QspiWindowDesc(),
        { NamespaceBindingId: 0u, RecordId: 1292u } => new SpiConfig(),
        { NamespaceBindingId: 0u, RecordId: 1298u } => new SpiTargetConnection(),
        { NamespaceBindingId: 0u, RecordId: 1306u } => new UartConfig(),
        { NamespaceBindingId: 0u, RecordId: 1308u } => new UartOpenOptions(),
        { NamespaceBindingId: 0u, RecordId: 1313u } => new UartRxProfile(),
        { NamespaceBindingId: 0u, RecordId: 2003u } => new UartDefaultOptions(),
        _ => throw new InvalidDataException("OSCFG_SCHEMA_VERSION: unregistered input record")
    };
    internal static void SetScalar(IConfigRecord record, uint fieldId, ulong value)
    {
        switch (record)
        {
            case AdcChannelConfig typed:
                switch (fieldId)
                {
                    case 2u: typed.ChannelId = checked((uint)value); return;
                    case 3u: typed.SampleCyclesX2 = checked((uint)value); return;
                    case 4u: typed.Differential = value != 0; return;
                }
                break;
            case AdcConfig typed:
                switch (fieldId)
                {
                    case 4u: typed.ResolutionBits = checked((uint)value); return;
                    case 6u: typed.FrameRateHz = new(value); return;
                    case 7u: typed.OversampleRatio = checked((uint)value); return;
                }
                break;
            case FmcInitCommand typed:
                switch (fieldId)
                {
                    case 1u: typed.Opcode = (FmcInitOpcode)checked((uint)value); return;
                    case 2u: typed.BankMask = checked((uint)value); return;
                    case 3u: typed.Count = checked((uint)value); return;
                    case 4u: typed.Mode = checked((uint)value); return;
                    case 5u: typed.MinimumDelayNs = new(value); return;
                }
                break;
            case FmcAsyncTiming typed:
                switch (fieldId)
                {
                    case 1u: typed.AddressSetupNs = new(value); return;
                    case 2u: typed.AddressHoldNs = new(value); return;
                    case 3u: typed.DataSetupNs = new(value); return;
                    case 4u: typed.BusTurnaroundNs = new(value); return;
                    case 5u: typed.AccessNs = new(value); return;
                    case 6u: typed.RecoveryNs = new(value); return;
                    case 7u: typed.WaitSignalMode = checked((uint)value); return;
                    case 8u: typed.SynchronousMode = value != 0; return;
                }
                break;
            case FmcInitSequence typed:
                switch (fieldId)
                {
                    case 1u: typed.FirstCommand = checked((uint)value); return;
                    case 2u: typed.CommandCount = checked((uint)value); return;
                }
                break;
            case FmcTargetDesc typed:
                switch (fieldId)
                {
                    case 3u: typed.BackingId = new(checked((uint)value)); return;
                    case 4u: typed.Kind = (FmcTargetKind)checked((uint)value); return;
                    case 5u: typed.BankId = checked((uint)value); return;
                    case 6u: typed.ClockResourceId = new(checked((uint)value)); return;
                    case 7u: typed.PinGroupId = new(checked((uint)value)); return;
                    case 8u: typed.PowerResourceId = new(checked((uint)value)); return;
                    case 10u: typed.TimingIndex = checked((uint)value); return;
                    case 11u: typed.InitializationSequenceIndex = checked((uint)value); return;
                    case 12u: typed.CasLatencyCycles = checked((uint)value); return;
                    case 13u: typed.BurstLength = checked((uint)value); return;
                    case 14u: typed.BurstType = (FmcBurstType)checked((uint)value); return;
                    case 15u: typed.WriteBurstMode = (FmcWriteBurstMode)checked((uint)value); return;
                    case 16u: typed.ReadPipeCycles = checked((uint)value); return;
                    case 17u: typed.ReadBurstEnabled = value != 0; return;
                    case 18u: typed.PowerUpDelayNs = new(value); return;
                    case 19u: typed.RefreshRowCount = checked((uint)value); return;
                    case 20u: typed.SdramModeRegister = checked((uint)value); return;
                    case 21u: typed.EccMode = checked((uint)value); return;
                    case 22u: typed.NandPageBytes = new(value); return;
                    case 23u: typed.NandSpareBytes = new(value); return;
                    case 24u: typed.NandPagesPerBlock = checked((uint)value); return;
                    case 25u: typed.LcdCommandOffset = checked((uint)value); return;
                    case 26u: typed.LcdDataOffset = checked((uint)value); return;
                }
                break;
            case SdramTiming typed:
                switch (fieldId)
                {
                    case 1u: typed.TrcdNs = new(value); return;
                    case 2u: typed.TrpNs = new(value); return;
                    case 3u: typed.TrasNs = new(value); return;
                    case 4u: typed.TrcNs = new(value); return;
                    case 5u: typed.TxsrNs = new(value); return;
                    case 6u: typed.TmrdNs = new(value); return;
                    case 7u: typed.TwrNs = new(value); return;
                    case 8u: typed.RefreshMaxIntervalNs = new(value); return;
                    case 9u: typed.MinimumTrcdCycles = checked((uint)value); return;
                    case 10u: typed.MinimumTrpCycles = checked((uint)value); return;
                    case 11u: typed.MinimumTrasCycles = checked((uint)value); return;
                    case 12u: typed.MinimumTrcCycles = checked((uint)value); return;
                    case 13u: typed.MinimumTxsrCycles = checked((uint)value); return;
                    case 14u: typed.MinimumTmrdCycles = checked((uint)value); return;
                    case 15u: typed.MinimumTwrCycles = checked((uint)value); return;
                    case 16u: typed.RefreshSafetyCycles = checked((uint)value); return;
                }
                break;
            case DmaRouteOptions typed:
                switch (fieldId)
                {
                    case 2u: typed.PathId = checked((uint)value); return;
                    case 3u: typed.ChannelGroup = new(checked((uint)value)); return;
                    case 4u: typed.MasterId = checked((uint)value); return;
                    case 5u: typed.RouteId = checked((uint)value); return;
                    case 6u: typed.DirectionMask = checked((uint)value); return;
                    case 7u: typed.WidthMask = checked((uint)value); return;
                    case 8u: typed.BurstBytes = checked((uint)value); return;
                    case 11u: typed.ReservationId = checked((uint)value); return;
                    case 12u: typed.MaximumWaiters = checked((uint)value); return;
                }
                break;
            case MemoryDomainOptions typed:
                switch (fieldId)
                {
                    case 2u: typed.BackingId = new(checked((uint)value)); return;
                    case 3u: typed.RequireReady = value != 0; return;
                    case 4u: typed.RetentionRequired = value != 0; return;
                    case 5u: typed.RuntimeChangeMask = checked((uint)value); return;
                }
                break;
            case MemoryGeometry typed:
                switch (fieldId)
                {
                    case 2u: typed.RowBits = checked((uint)value); return;
                    case 3u: typed.ColumnBits = checked((uint)value); return;
                    case 4u: typed.InternalBankCount = checked((uint)value); return;
                    case 5u: typed.DataWidthBits = checked((uint)value); return;
                    case 6u: typed.RankCount = checked((uint)value); return;
                    case 7u: typed.CapacityBytes = new(value); return;
                    case 8u: typed.MappedBase = value; return;
                }
                break;
            case PlatformAlias typed:
                switch (fieldId)
                {
                    case 1u: typed.DeviceId = value; return;
                }
                break;
            case PlatformBootAction typed:
                switch (fieldId)
                {
                    case 1u: typed.Stage = checked((uint)value); return;
                    case 2u: typed.Operation = checked((uint)value); return;
                    case 4u: typed.ReservationId = checked((uint)value); return;
                    case 5u: typed.Parameter = checked((uint)value); return;
                    case 6u: typed.TimeoutNs = new(value); return;
                }
                break;
            case PlatformBusDescriptor typed:
                switch (fieldId)
                {
                    case 2u: typed.Id = new(checked((uint)value)); return;
                    case 3u: typed.ParentBusId = new(checked((uint)value)); return;
                    case 4u: typed.ClockOutputId = new(checked((uint)value)); return;
                    case 5u: typed.AddressCells = checked((uint)value); return;
                    case 6u: typed.SizeCells = checked((uint)value); return;
                    case 7u: typed.MaximumTargets = checked((uint)value); return;
                    case 8u: typed.AddressBase = value; return;
                    case 9u: typed.AddressLength = new(value); return;
                }
                break;
            case PlatformCpu typed:
                switch (fieldId)
                {
                    case 1u: typed.Id = checked((uint)value); return;
                    case 2u: typed.CpuIndex = checked((uint)value); return;
                    case 3u: typed.MasterId = checked((uint)value); return;
                    case 4u: typed.RootClockId = checked((uint)value); return;
                    case 5u: typed.PowerId = checked((uint)value); return;
                    case 6u: typed.Enabled = value != 0; return;
                }
                break;
            case PlatformDefault typed:
                switch (fieldId)
                {
                    case 1u: typed.DeviceId = value; return;
                    case 2u: typed.Role = checked((uint)value); return;
                    case 3u: typed.OptionBindingId = checked((uint)value); return;
                    case 4u: typed.OptionMajor = checked((ushort)value); return;
                    case 5u: typed.OptionMinor = checked((ushort)value); return;
                    case 6u: typed.OptionOffset = checked((uint)value); return;
                    case 7u: typed.OptionSize = checked((uint)value); return;
                }
                break;
            case PlatformDependency typed:
                switch (fieldId)
                {
                    case 1u: typed.ConsumerKind = checked((uint)value); return;
                    case 2u: typed.ConsumerResourceId = checked((uint)value); return;
                    case 3u: typed.ConsumerDeviceId = value; return;
                    case 4u: typed.ProviderKind = checked((uint)value); return;
                    case 5u: typed.ProviderResourceId = checked((uint)value); return;
                    case 6u: typed.ProviderDeviceId = value; return;
                    case 7u: typed.BootStage = checked((uint)value); return;
                    case 8u: typed.Flags = checked((uint)value); return;
                }
                break;
            case PlatformDescription typed:
                switch (fieldId)
                {
                    case 4u: typed.ProductId = value; return;
                    case 5u: typed.Revision = value; return;
                }
                break;
            case DeviceDescription typed:
                switch (fieldId)
                {
                    case 2u: typed.ParentDeviceId = value; return;
                    case 5u: typed.FamilyId = checked((uint)value); return;
                    case 9u: typed.Enabled = value != 0; return;
                    case 12u: typed.RegisterBase = value; return;
                    case 13u: typed.RegisterLength = value; return;
                }
                break;
            case PlatformExternalMemory typed:
                switch (fieldId)
                {
                    case 2u: typed.RegionId = new(checked((uint)value)); return;
                    case 3u: typed.ClockId = new(checked((uint)value)); return;
                    case 4u: typed.Base = value; return;
                    case 5u: typed.Length = new(value); return;
                    case 6u: typed.Bank = checked((uint)value); return;
                    case 7u: typed.Kind = (PlatformExternalMemoryKind)checked((uint)value); return;
                    case 8u: typed.Enabled = value != 0; return;
                    case 10u: typed.ProviderBindingId = checked((uint)value); return;
                }
                break;
            case PlatformMemoryIntent typed:
                switch (fieldId)
                {
                    case 1u: typed.RegionId = checked((uint)value); return;
                    case 2u: typed.DomainId = checked((uint)value); return;
                    case 3u: typed.DesiredBase = value; return;
                    case 4u: typed.DesiredLength = value; return;
                    case 5u: typed.CachePolicy = checked((uint)value); return;
                    case 6u: typed.CpuPermissions = checked((uint)value); return;
                    case 7u: typed.UsageFlags = checked((uint)value); return;
                }
                break;
            case PlatformPlacement typed:
                switch (fieldId)
                {
                    case 1u: typed.RegionId = checked((uint)value); return;
                    case 2u: typed.Purpose = checked((uint)value); return;
                    case 3u: typed.Offset = value; return;
                    case 4u: typed.Length = value; return;
                    case 5u: typed.Alignment = checked((uint)value); return;
                    case 6u: typed.OwnerId = checked((uint)value); return;
                }
                break;
            case ResourceDescription typed:
                switch (fieldId)
                {
                    case 1u: typed.Id = checked((uint)value); return;
                    case 2u: typed.Kind = checked((uint)value); return;
                    case 3u: typed.ProviderDeviceId = value; return;
                    case 5u: typed.Flags = checked((uint)value); return;
                }
                break;
            case PlatformResourceRef typed:
                switch (fieldId)
                {
                    case 1u: typed.DeviceId = value; return;
                    case 2u: typed.Kind = checked((uint)value); return;
                    case 3u: typed.ResourceId = checked((uint)value); return;
                    case 4u: typed.Role = checked((uint)value); return;
                    case 5u: typed.Parameter = checked((uint)value); return;
                }
                break;
            case TransportPolicyEntry typed:
                switch (fieldId)
                {
                    case 1u: typed.OperationClass = checked((uint)value); return;
                    case 2u: typed.Direction = (TransportDirection)checked((uint)value); return;
                    case 3u: typed.Mode = (TransportMode)checked((uint)value); return;
                    case 4u: typed.PathId = checked((uint)value); return;
                    case 5u: typed.AllowBounce = value != 0; return;
                }
                break;
            case ClockOutputDesc typed:
                switch (fieldId)
                {
                    case 2u: typed.OutputId = new(checked((uint)value)); return;
                    case 3u: typed.ClockId = new(checked((uint)value)); return;
                    case 4u: typed.DesiredHz = new(value); return;
                    case 5u: typed.TolerancePpm = checked((uint)value); return;
                    case 6u: typed.Enabled = value != 0; return;
                }
                break;
            case ClockSwitchPlan typed:
                switch (fieldId)
                {
                    case 2u: typed.ResourceId = new(checked((uint)value)); return;
                    case 3u: typed.SourceOutputId = new(checked((uint)value)); return;
                    case 4u: typed.PowerId = new(checked((uint)value)); return;
                    case 5u: typed.Enabled = value != 0; return;
                    case 6u: typed.ReadyTimeoutNs = new(value); return;
                    case 9u: typed.ApplyFlags = checked((uint)value); return;
                }
                break;
            case IrqDescriptor typed:
                switch (fieldId)
                {
                    case 2u: typed.ResourceId = new(checked((uint)value)); return;
                    case 3u: typed.InterruptId = checked((uint)value); return;
                    case 4u: typed.Trigger = checked((uint)value); return;
                    case 5u: typed.Priority = checked((uint)value); return;
                    case 6u: typed.CpuIndex = checked((uint)value); return;
                    case 7u: typed.Shared = checked((uint)value); return;
                }
                break;
            case PinSetting typed:
                switch (fieldId)
                {
                    case 1u: typed.PinId = checked((uint)value); return;
                    case 2u: typed.FunctionId = checked((uint)value); return;
                    case 3u: typed.Pull = checked((uint)value); return;
                    case 4u: typed.Drive = checked((uint)value); return;
                    case 5u: typed.SlewId = checked((uint)value); return;
                    case 6u: typed.OutputInitial = checked((uint)value); return;
                    case 7u: typed.Flags = checked((uint)value); return;
                }
                break;
            case PinStateOptions typed:
                switch (fieldId)
                {
                    case 2u: typed.ResourceId = new(checked((uint)value)); return;
                    case 3u: typed.State = checked((uint)value); return;
                    case 4u: typed.SharedIdentical = value != 0; return;
                }
                break;
            case PinStatePairOptions typed:
                switch (fieldId)
                {
                    case 3u: typed.HasSleep = value != 0; return;
                }
                break;
            case PowerDomainDescriptor typed:
                switch (fieldId)
                {
                    case 2u: typed.ResourceId = new(checked((uint)value)); return;
                    case 3u: typed.ParentId = new(checked((uint)value)); return;
                    case 4u: typed.RegulatorId = new(checked((uint)value)); return;
                    case 5u: typed.InitialState = checked((uint)value); return;
                    case 6u: typed.RetentionRequired = value != 0; return;
                    case 8u: typed.ReadyTimeoutNs = new(value); return;
                }
                break;
            case RegulatorDescriptor typed:
                switch (fieldId)
                {
                    case 2u: typed.ResourceId = new(checked((uint)value)); return;
                    case 3u: typed.ParentId = new(checked((uint)value)); return;
                    case 4u: typed.MinimumUv = checked((uint)value); return;
                    case 5u: typed.MaximumUv = checked((uint)value); return;
                    case 6u: typed.InitialUv = checked((uint)value); return;
                    case 7u: typed.InitiallyEnabled = value != 0; return;
                    case 8u: typed.StartupDelayNs = new(value); return;
                    case 9u: typed.ReadyTimeoutNs = new(value); return;
                }
                break;
            case ResetDescriptor typed:
                switch (fieldId)
                {
                    case 2u: typed.ResourceId = new(checked((uint)value)); return;
                    case 3u: typed.ClockOutputId = new(checked((uint)value)); return;
                    case 5u: typed.Flags = checked((uint)value); return;
                    case 6u: typed.MinimumPulseNs = new(value); return;
                }
                break;
            case QspiCommandTemplate typed:
                switch (fieldId)
                {
                    case 4u: typed.DummyCycles = checked((uint)value); return;
                    case 5u: typed.DataWidth = checked((uint)value); return;
                    case 6u: typed.DataRate = checked((uint)value); return;
                    case 7u: typed.Direction = checked((uint)value); return;
                    case 8u: typed.DqsEnabled = value != 0; return;
                    case 9u: typed.ChipSelect = checked((uint)value); return;
                    case 10u: typed.CsHighNs = checked((uint)value); return;
                }
                break;
            case QspiOptions typed:
                switch (fieldId)
                {
                    case 4u: typed.DesiredClockHz = new(value); return;
                    case 5u: typed.TargetCapacityBytes = new(value); return;
                    case 6u: typed.ChipSelect = checked((uint)value); return;
                    case 7u: typed.AddressBits = checked((uint)value); return;
                    case 8u: typed.PageBytes = new(value); return;
                    case 9u: typed.EraseBytes = new(value); return;
                }
                break;
            case QspiValuePhase typed:
                switch (fieldId)
                {
                    case 1u: typed.Width = checked((uint)value); return;
                    case 2u: typed.Rate = checked((uint)value); return;
                    case 3u: typed.BitCount = checked((uint)value); return;
                    case 4u: typed.Value = value; return;
                }
                break;
            case QspiWindowDesc typed:
                switch (fieldId)
                {
                    case 1u: typed.WindowId = checked((uint)value); return;
                    case 2u: typed.ReadTemplateIndex = checked((uint)value); return;
                    case 3u: typed.WriteTemplateIndex = checked((uint)value); return;
                    case 4u: typed.WriteTemplatePresent = value != 0; return;
                    case 5u: typed.BackingId = new(checked((uint)value)); return;
                    case 6u: typed.Access = checked((uint)value); return;
                    case 7u: typed.TimeoutCounterCycles = checked((uint)value); return;
                    case 9u: typed.Length = new(value); return;
                    case 10u: typed.CpuWindowBase = value; return;
                }
                break;
            case SpiConfig typed:
                switch (fieldId)
                {
                    case 2u: typed.FrequencyHz = new(value); return;
                    case 3u: typed.RateGoalKind = (RateGoalKind)checked((uint)value); return;
                    case 4u: typed.Mode = (SpiMode)checked((uint)value); return;
                    case 5u: typed.WordBits = checked((uint)value); return;
                    case 6u: typed.BitOrder = (SpiBitOrder)checked((uint)value); return;
                    case 7u: typed.CsSetupNs = new(value); return;
                    case 8u: typed.CsHoldNs = new(value); return;
                    case 9u: typed.CsInactiveNs = new(value); return;
                }
                break;
            case UartConfig typed:
                switch (fieldId)
                {
                    case 2u: typed.Baudrate = checked((uint)value); return;
                    case 3u: typed.DataBits = checked((uint)value); return;
                    case 4u: typed.Parity = (UartParity)checked((uint)value); return;
                    case 5u: typed.StopHalfBits = checked((uint)value); return;
                    case 6u: typed.FlowControl = (UartFlow)checked((uint)value); return;
                    case 7u: typed.Rs485Mode = (UartRs485)checked((uint)value); return;
                    case 8u: typed.DeAssertNs = new(value); return;
                    case 9u: typed.DeReleaseNs = new(value); return;
                    case 10u: typed.RxIdleUs = checked((uint)value); return;
                }
                break;
            case UartOpenOptions typed:
                switch (fieldId)
                {
                    case 3u: typed.RxRingBytes = new(value); return;
                    case 4u: typed.RxChunkBytes = new(value); return;
                }
                break;
            case UartRxProfile typed:
                switch (fieldId)
                {
                    case 2u: typed.Mode = (UartRxMode)checked((uint)value); return;
                    case 3u: typed.Delimiter = (UartDelimiter)checked((uint)value); return;
                    case 4u: typed.MaxPacketBytes = new(value); return;
                    case 5u: typed.PacketPoolCount = checked((uint)value); return;
                }
                break;
        }
        throw new InvalidDataException("OSCFG_SCHEMA_VERSION: unregistered scalar input field");
    }
    internal static void SetChild(IConfigRecord record, uint fieldId, IConfigRecord? child)
    {
        switch (record)
        {
            case FmcTargetDesc typed:
                switch (fieldId)
                {
                    case 9u: typed.Geometry = (MemoryGeometry)child!; return;
                }
                break;
            case PinStatePairOptions typed:
                switch (fieldId)
                {
                    case 2u: typed.Active = (PinStateOptions)child!; return;
                    case 4u: typed.Sleep = (PinStateOptions?)child!; return;
                }
                break;
            case QspiCommandTemplate typed:
                switch (fieldId)
                {
                    case 1u: typed.Instruction = (QspiValuePhase)child!; return;
                    case 2u: typed.Address = (QspiValuePhase)child!; return;
                    case 3u: typed.Alternate = (QspiValuePhase)child!; return;
                }
                break;
            case UartOpenOptions typed:
                switch (fieldId)
                {
                    case 6u: typed.RxProfile = (UartRxProfile)child!; return;
                }
                break;
            case UartDefaultOptions typed:
                switch (fieldId)
                {
                    case 2u: typed.Open = (UartOpenOptions)child!; return;
                    case 3u: typed.InitialLine = (UartConfig)child!; return;
                }
                break;
        }
        throw new InvalidDataException("OSCFG_SCHEMA_VERSION: unregistered nested input field");
    }
    internal static void SetChildren(IConfigRecord record, uint fieldId,
        IReadOnlyList<IConfigRecord> children)
    {
        switch (record)
        {
            case AdcConfig typed:
                switch (fieldId)
                {
                    case 2u: typed.Channels = children.Cast<AdcChannelConfig>().ToArray(); return;
                }
                break;
            case FmcOptions typed:
                switch (fieldId)
                {
                    case 4u: typed.Targets = children.Cast<FmcTargetDesc>().ToArray(); return;
                    case 5u: typed.SdramTimings = children.Cast<SdramTiming>().ToArray(); return;
                    case 6u: typed.AsyncTimings = children.Cast<FmcAsyncTiming>().ToArray(); return;
                    case 7u: typed.Sequences = children.Cast<FmcInitSequence>().ToArray(); return;
                    case 8u: typed.Commands = children.Cast<FmcInitCommand>().ToArray(); return;
                }
                break;
            case PlatformDescription typed:
                switch (fieldId)
                {
                    case 7u: typed.Cpus = children.Cast<PlatformCpu>().ToArray(); return;
                    case 8u: typed.Devices = children.Cast<DeviceDescription>().ToArray(); return;
                    case 9u: typed.Clocks = children.Cast<ClockSwitchPlan>().ToArray(); return;
                    case 10u: typed.ClockOutputs = children.Cast<ClockOutputDesc>().ToArray(); return;
                    case 11u: typed.Resources = children.Cast<ResourceDescription>().ToArray(); return;
                    case 12u: typed.ResourceRefs = children.Cast<PlatformResourceRef>().ToArray(); return;
                    case 13u: typed.Dependencies = children.Cast<PlatformDependency>().ToArray(); return;
                    case 14u: typed.Aliases = children.Cast<PlatformAlias>().ToArray(); return;
                    case 15u: typed.Defaults = children.Cast<PlatformDefault>().ToArray(); return;
                    case 17u: typed.MemoryIntents = children.Cast<PlatformMemoryIntent>().ToArray(); return;
                    case 18u: typed.Placements = children.Cast<PlatformPlacement>().ToArray(); return;
                    case 19u: typed.ExternalMemories = children.Cast<PlatformExternalMemory>().ToArray(); return;
                    case 20u: typed.BootActions = children.Cast<PlatformBootAction>().ToArray(); return;
                }
                break;
            case DeviceDescription typed:
                switch (fieldId)
                {
                    case 14u: typed.ResourceRefs = children.Cast<PlatformResourceRef>().ToArray(); return;
                    case 16u: typed.Defaults = children.Cast<PlatformDefault>().ToArray(); return;
                }
                break;
            case TransportPolicyOptions typed:
                switch (fieldId)
                {
                    case 2u: typed.Entries = children.Cast<TransportPolicyEntry>().ToArray(); return;
                }
                break;
            case ClockSwitchPlan typed:
                switch (fieldId)
                {
                    case 7u: typed.Outputs = children.Cast<ClockOutputDesc>().ToArray(); return;
                }
                break;
            case PinStateOptions typed:
                switch (fieldId)
                {
                    case 5u: typed.Settings = children.Cast<PinSetting>().ToArray(); return;
                }
                break;
            case QspiOptions typed:
                switch (fieldId)
                {
                    case 10u: typed.Templates = children.Cast<QspiCommandTemplate>().ToArray(); return;
                    case 12u: typed.Windows = children.Cast<QspiWindowDesc>().ToArray(); return;
                }
                break;
        }
        throw new InvalidDataException("OSCFG_SCHEMA_VERSION: unregistered child list field");
    }
    internal static IConfigRecord CloneTree(IConfigRecord source)
    {
        ArgumentNullException.ThrowIfNull(source);
        return CloneTree(source, new HashSet<IConfigRecord>(ReferenceEqualityComparer.Instance));
    }
    private static IConfigRecord CloneTree(IConfigRecord source, HashSet<IConfigRecord> active)
    {
        if (!active.Add(source)) throw new InvalidDataException("OSCFG_REFERENCE: cyclic target template");
        try
        {
            switch (source)
            {
                case AdcChannelConfig typed:
                {
                    var clone = new AdcChannelConfig();
                    clone.ChannelId = typed.ChannelId;
                    clone.SampleCyclesX2 = typed.SampleCyclesX2;
                    clone.Differential = typed.Differential;
                    return clone;
                }
                case AdcConfig typed:
                {
                    var clone = new AdcConfig();
                    clone.Channels = typed.Channels.Select(child => (AdcChannelConfig)CloneTree(child, active)).ToArray();
                    clone.ResolutionBits = typed.ResolutionBits;
                    clone.Trigger = typed.Trigger;
                    clone.FrameRateHz = typed.FrameRateHz;
                    clone.OversampleRatio = typed.OversampleRatio;
                    return clone;
                }
                case FmcInitCommand typed:
                {
                    var clone = new FmcInitCommand();
                    clone.Opcode = typed.Opcode;
                    clone.BankMask = typed.BankMask;
                    clone.Count = typed.Count;
                    clone.Mode = typed.Mode;
                    clone.MinimumDelayNs = typed.MinimumDelayNs;
                    return clone;
                }
                case FmcAsyncTiming typed:
                {
                    var clone = new FmcAsyncTiming();
                    clone.AddressSetupNs = typed.AddressSetupNs;
                    clone.AddressHoldNs = typed.AddressHoldNs;
                    clone.DataSetupNs = typed.DataSetupNs;
                    clone.BusTurnaroundNs = typed.BusTurnaroundNs;
                    clone.AccessNs = typed.AccessNs;
                    clone.RecoveryNs = typed.RecoveryNs;
                    clone.WaitSignalMode = typed.WaitSignalMode;
                    clone.SynchronousMode = typed.SynchronousMode;
                    return clone;
                }
                case FmcInitSequence typed:
                {
                    var clone = new FmcInitSequence();
                    clone.FirstCommand = typed.FirstCommand;
                    clone.CommandCount = typed.CommandCount;
                    return clone;
                }
                case FmcOptions typed:
                {
                    var clone = new FmcOptions();
                    clone.Targets = typed.Targets.Select(child => (FmcTargetDesc)CloneTree(child, active)).ToArray();
                    clone.SdramTimings = typed.SdramTimings.Select(child => (SdramTiming)CloneTree(child, active)).ToArray();
                    clone.AsyncTimings = typed.AsyncTimings.Select(child => (FmcAsyncTiming)CloneTree(child, active)).ToArray();
                    clone.Sequences = typed.Sequences.Select(child => (FmcInitSequence)CloneTree(child, active)).ToArray();
                    clone.Commands = typed.Commands.Select(child => (FmcInitCommand)CloneTree(child, active)).ToArray();
                    return clone;
                }
                case FmcTargetDesc typed:
                {
                    var clone = new FmcTargetDesc();
                    clone.ControllerDeviceId = typed.ControllerDeviceId;
                    clone.TargetDeviceId = typed.TargetDeviceId;
                    clone.BackingId = typed.BackingId;
                    clone.Kind = typed.Kind;
                    clone.BankId = typed.BankId;
                    clone.ClockResourceId = typed.ClockResourceId;
                    clone.PinGroupId = typed.PinGroupId;
                    clone.PowerResourceId = typed.PowerResourceId;
                    clone.Geometry = typed.Geometry is null ? default! : (MemoryGeometry)CloneTree(typed.Geometry, active);
                    clone.TimingIndex = typed.TimingIndex;
                    clone.InitializationSequenceIndex = typed.InitializationSequenceIndex;
                    clone.CasLatencyCycles = typed.CasLatencyCycles;
                    clone.BurstLength = typed.BurstLength;
                    clone.BurstType = typed.BurstType;
                    clone.WriteBurstMode = typed.WriteBurstMode;
                    clone.ReadPipeCycles = typed.ReadPipeCycles;
                    clone.ReadBurstEnabled = typed.ReadBurstEnabled;
                    clone.PowerUpDelayNs = typed.PowerUpDelayNs;
                    clone.RefreshRowCount = typed.RefreshRowCount;
                    clone.SdramModeRegister = typed.SdramModeRegister;
                    clone.EccMode = typed.EccMode;
                    clone.NandPageBytes = typed.NandPageBytes;
                    clone.NandSpareBytes = typed.NandSpareBytes;
                    clone.NandPagesPerBlock = typed.NandPagesPerBlock;
                    clone.LcdCommandOffset = typed.LcdCommandOffset;
                    clone.LcdDataOffset = typed.LcdDataOffset;
                    return clone;
                }
                case SdramTiming typed:
                {
                    var clone = new SdramTiming();
                    clone.TrcdNs = typed.TrcdNs;
                    clone.TrpNs = typed.TrpNs;
                    clone.TrasNs = typed.TrasNs;
                    clone.TrcNs = typed.TrcNs;
                    clone.TxsrNs = typed.TxsrNs;
                    clone.TmrdNs = typed.TmrdNs;
                    clone.TwrNs = typed.TwrNs;
                    clone.RefreshMaxIntervalNs = typed.RefreshMaxIntervalNs;
                    clone.MinimumTrcdCycles = typed.MinimumTrcdCycles;
                    clone.MinimumTrpCycles = typed.MinimumTrpCycles;
                    clone.MinimumTrasCycles = typed.MinimumTrasCycles;
                    clone.MinimumTrcCycles = typed.MinimumTrcCycles;
                    clone.MinimumTxsrCycles = typed.MinimumTxsrCycles;
                    clone.MinimumTmrdCycles = typed.MinimumTmrdCycles;
                    clone.MinimumTwrCycles = typed.MinimumTwrCycles;
                    clone.RefreshSafetyCycles = typed.RefreshSafetyCycles;
                    return clone;
                }
                case DmaRouteOptions typed:
                {
                    var clone = new DmaRouteOptions();
                    clone.PathId = typed.PathId;
                    clone.ChannelGroup = typed.ChannelGroup;
                    clone.MasterId = typed.MasterId;
                    clone.RouteId = typed.RouteId;
                    clone.DirectionMask = typed.DirectionMask;
                    clone.WidthMask = typed.WidthMask;
                    clone.BurstBytes = typed.BurstBytes;
                    clone.ChannelIds = typed.ChannelIds.ToArray();
                    clone.ReservationId = typed.ReservationId;
                    clone.MaximumWaiters = typed.MaximumWaiters;
                    return clone;
                }
                case MemoryDomainOptions typed:
                {
                    var clone = new MemoryDomainOptions();
                    clone.BackingId = typed.BackingId;
                    clone.RequireReady = typed.RequireReady;
                    clone.RetentionRequired = typed.RetentionRequired;
                    clone.RuntimeChangeMask = typed.RuntimeChangeMask;
                    return clone;
                }
                case MemoryGeometry typed:
                {
                    var clone = new MemoryGeometry();
                    clone.RowBits = typed.RowBits;
                    clone.ColumnBits = typed.ColumnBits;
                    clone.InternalBankCount = typed.InternalBankCount;
                    clone.DataWidthBits = typed.DataWidthBits;
                    clone.RankCount = typed.RankCount;
                    clone.CapacityBytes = typed.CapacityBytes;
                    clone.MappedBase = typed.MappedBase;
                    return clone;
                }
                case PlatformAlias typed:
                {
                    var clone = new PlatformAlias();
                    clone.DeviceId = typed.DeviceId;
                    clone.Path = typed.Path;
                    return clone;
                }
                case PlatformBootAction typed:
                {
                    var clone = new PlatformBootAction();
                    clone.Stage = typed.Stage;
                    clone.Operation = typed.Operation;
                    clone.Provider = typed.Provider;
                    clone.ReservationId = typed.ReservationId;
                    clone.Parameter = typed.Parameter;
                    clone.TimeoutNs = typed.TimeoutNs;
                    return clone;
                }
                case PlatformBusDescriptor typed:
                {
                    var clone = new PlatformBusDescriptor();
                    clone.Id = typed.Id;
                    clone.ParentBusId = typed.ParentBusId;
                    clone.ClockOutputId = typed.ClockOutputId;
                    clone.AddressCells = typed.AddressCells;
                    clone.SizeCells = typed.SizeCells;
                    clone.MaximumTargets = typed.MaximumTargets;
                    clone.AddressBase = typed.AddressBase;
                    clone.AddressLength = typed.AddressLength;
                    return clone;
                }
                case PlatformCpu typed:
                {
                    var clone = new PlatformCpu();
                    clone.Id = typed.Id;
                    clone.CpuIndex = typed.CpuIndex;
                    clone.MasterId = typed.MasterId;
                    clone.RootClockId = typed.RootClockId;
                    clone.PowerId = typed.PowerId;
                    clone.Enabled = typed.Enabled;
                    clone.Compatible = typed.Compatible;
                    return clone;
                }
                case PlatformDefault typed:
                {
                    var clone = new PlatformDefault();
                    clone.DeviceId = typed.DeviceId;
                    clone.Role = typed.Role;
                    clone.OptionBindingId = typed.OptionBindingId;
                    clone.OptionMajor = typed.OptionMajor;
                    clone.OptionMinor = typed.OptionMinor;
                    clone.OptionOffset = typed.OptionOffset;
                    clone.OptionSize = typed.OptionSize;
                    return clone;
                }
                case PlatformDependency typed:
                {
                    var clone = new PlatformDependency();
                    clone.ConsumerKind = typed.ConsumerKind;
                    clone.ConsumerResourceId = typed.ConsumerResourceId;
                    clone.ConsumerDeviceId = typed.ConsumerDeviceId;
                    clone.ProviderKind = typed.ProviderKind;
                    clone.ProviderResourceId = typed.ProviderResourceId;
                    clone.ProviderDeviceId = typed.ProviderDeviceId;
                    clone.BootStage = typed.BootStage;
                    clone.Flags = typed.Flags;
                    return clone;
                }
                case PlatformDescription typed:
                {
                    var clone = new PlatformDescription();
                    clone.ProductId = typed.ProductId;
                    clone.Revision = typed.Revision;
                    clone.Cpus = typed.Cpus.Select(child => (PlatformCpu)CloneTree(child, active)).ToArray();
                    clone.Devices = typed.Devices.Select(child => (DeviceDescription)CloneTree(child, active)).ToArray();
                    clone.Clocks = typed.Clocks.Select(child => (ClockSwitchPlan)CloneTree(child, active)).ToArray();
                    clone.ClockOutputs = typed.ClockOutputs.Select(child => (ClockOutputDesc)CloneTree(child, active)).ToArray();
                    clone.Resources = typed.Resources.Select(child => (ResourceDescription)CloneTree(child, active)).ToArray();
                    clone.ResourceRefs = typed.ResourceRefs.Select(child => (PlatformResourceRef)CloneTree(child, active)).ToArray();
                    clone.Dependencies = typed.Dependencies.Select(child => (PlatformDependency)CloneTree(child, active)).ToArray();
                    clone.Aliases = typed.Aliases.Select(child => (PlatformAlias)CloneTree(child, active)).ToArray();
                    clone.Defaults = typed.Defaults.Select(child => (PlatformDefault)CloneTree(child, active)).ToArray();
                    clone.MemoryIntents = typed.MemoryIntents.Select(child => (PlatformMemoryIntent)CloneTree(child, active)).ToArray();
                    clone.Placements = typed.Placements.Select(child => (PlatformPlacement)CloneTree(child, active)).ToArray();
                    clone.ExternalMemories = typed.ExternalMemories.Select(child => (PlatformExternalMemory)CloneTree(child, active)).ToArray();
                    clone.BootActions = typed.BootActions.Select(child => (PlatformBootAction)CloneTree(child, active)).ToArray();
                    return clone;
                }
                case DeviceDescription typed:
                {
                    var clone = new DeviceDescription();
                    clone.ParentDeviceId = typed.ParentDeviceId;
                    clone.Path = typed.Path;
                    clone.Compatible = typed.Compatible;
                    clone.FamilyId = typed.FamilyId;
                    clone.Enabled = typed.Enabled;
                    clone.RegisterBase = typed.RegisterBase;
                    clone.RegisterLength = typed.RegisterLength;
                    clone.ResourceRefs = typed.ResourceRefs.Select(child => (PlatformResourceRef)CloneTree(child, active)).ToArray();
                    clone.Defaults = typed.Defaults.Select(child => (PlatformDefault)CloneTree(child, active)).ToArray();
                    return clone;
                }
                case PlatformExternalMemory typed:
                {
                    var clone = new PlatformExternalMemory();
                    clone.ControllerDeviceId = typed.ControllerDeviceId;
                    clone.RegionId = typed.RegionId;
                    clone.ClockId = typed.ClockId;
                    clone.Base = typed.Base;
                    clone.Length = typed.Length;
                    clone.Bank = typed.Bank;
                    clone.Kind = typed.Kind;
                    clone.Enabled = typed.Enabled;
                    clone.DefaultIndex = typed.DefaultIndex;
                    clone.ProviderBindingId = typed.ProviderBindingId;
                    return clone;
                }
                case PlatformMemoryIntent typed:
                {
                    var clone = new PlatformMemoryIntent();
                    clone.RegionId = typed.RegionId;
                    clone.DomainId = typed.DomainId;
                    clone.DesiredBase = typed.DesiredBase;
                    clone.DesiredLength = typed.DesiredLength;
                    clone.CachePolicy = typed.CachePolicy;
                    clone.CpuPermissions = typed.CpuPermissions;
                    clone.UsageFlags = typed.UsageFlags;
                    return clone;
                }
                case PlatformPlacement typed:
                {
                    var clone = new PlatformPlacement();
                    clone.RegionId = typed.RegionId;
                    clone.Purpose = typed.Purpose;
                    clone.Offset = typed.Offset;
                    clone.Length = typed.Length;
                    clone.Alignment = typed.Alignment;
                    clone.OwnerId = typed.OwnerId;
                    return clone;
                }
                case ResourceDescription typed:
                {
                    var clone = new ResourceDescription();
                    clone.Id = typed.Id;
                    clone.Kind = typed.Kind;
                    clone.ProviderDeviceId = typed.ProviderDeviceId;
                    clone.Flags = typed.Flags;
                    return clone;
                }
                case PlatformResourceRef typed:
                {
                    var clone = new PlatformResourceRef();
                    clone.DeviceId = typed.DeviceId;
                    clone.Kind = typed.Kind;
                    clone.ResourceId = typed.ResourceId;
                    clone.Role = typed.Role;
                    clone.Parameter = typed.Parameter;
                    return clone;
                }
                case ClockOutputDesc typed:
                {
                    var clone = new ClockOutputDesc();
                    clone.OutputId = typed.OutputId;
                    clone.ClockId = typed.ClockId;
                    clone.DesiredHz = typed.DesiredHz;
                    clone.TolerancePpm = typed.TolerancePpm;
                    clone.Enabled = typed.Enabled;
                    return clone;
                }
                case ClockSwitchPlan typed:
                {
                    var clone = new ClockSwitchPlan();
                    clone.ResourceId = typed.ResourceId;
                    clone.SourceOutputId = typed.SourceOutputId;
                    clone.PowerId = typed.PowerId;
                    clone.Enabled = typed.Enabled;
                    clone.ReadyTimeoutNs = typed.ReadyTimeoutNs;
                    clone.Outputs = typed.Outputs.Select(child => (ClockOutputDesc)CloneTree(child, active)).ToArray();
                    clone.ApplyFlags = typed.ApplyFlags;
                    return clone;
                }
                case IrqDescriptor typed:
                {
                    var clone = new IrqDescriptor();
                    clone.ResourceId = typed.ResourceId;
                    clone.InterruptId = typed.InterruptId;
                    clone.Trigger = typed.Trigger;
                    clone.Priority = typed.Priority;
                    clone.CpuIndex = typed.CpuIndex;
                    clone.Shared = typed.Shared;
                    return clone;
                }
                case PinSetting typed:
                {
                    var clone = new PinSetting();
                    clone.PinId = typed.PinId;
                    clone.FunctionId = typed.FunctionId;
                    clone.Pull = typed.Pull;
                    clone.Drive = typed.Drive;
                    clone.SlewId = typed.SlewId;
                    clone.OutputInitial = typed.OutputInitial;
                    clone.Flags = typed.Flags;
                    return clone;
                }
                case PinStateOptions typed:
                {
                    var clone = new PinStateOptions();
                    clone.ResourceId = typed.ResourceId;
                    clone.State = typed.State;
                    clone.SharedIdentical = typed.SharedIdentical;
                    clone.Settings = typed.Settings.Select(child => (PinSetting)CloneTree(child, active)).ToArray();
                    return clone;
                }
                case PowerDomainDescriptor typed:
                {
                    var clone = new PowerDomainDescriptor();
                    clone.ResourceId = typed.ResourceId;
                    clone.ParentId = typed.ParentId;
                    clone.RegulatorId = typed.RegulatorId;
                    clone.InitialState = typed.InitialState;
                    clone.RetentionRequired = typed.RetentionRequired;
                    clone.ReadyTimeoutNs = typed.ReadyTimeoutNs;
                    return clone;
                }
                case RegulatorDescriptor typed:
                {
                    var clone = new RegulatorDescriptor();
                    clone.ResourceId = typed.ResourceId;
                    clone.ParentId = typed.ParentId;
                    clone.MinimumUv = typed.MinimumUv;
                    clone.MaximumUv = typed.MaximumUv;
                    clone.InitialUv = typed.InitialUv;
                    clone.InitiallyEnabled = typed.InitiallyEnabled;
                    clone.StartupDelayNs = typed.StartupDelayNs;
                    clone.ReadyTimeoutNs = typed.ReadyTimeoutNs;
                    return clone;
                }
                case ResetDescriptor typed:
                {
                    var clone = new ResetDescriptor();
                    clone.ResourceId = typed.ResourceId;
                    clone.ClockOutputId = typed.ClockOutputId;
                    clone.Flags = typed.Flags;
                    clone.MinimumPulseNs = typed.MinimumPulseNs;
                    return clone;
                }
                case QspiCommandTemplate typed:
                {
                    var clone = new QspiCommandTemplate();
                    clone.Instruction = typed.Instruction is null ? default! : (QspiValuePhase)CloneTree(typed.Instruction, active);
                    clone.Address = typed.Address is null ? default! : (QspiValuePhase)CloneTree(typed.Address, active);
                    clone.Alternate = typed.Alternate is null ? default! : (QspiValuePhase)CloneTree(typed.Alternate, active);
                    clone.DummyCycles = typed.DummyCycles;
                    clone.DataWidth = typed.DataWidth;
                    clone.DataRate = typed.DataRate;
                    clone.Direction = typed.Direction;
                    clone.DqsEnabled = typed.DqsEnabled;
                    clone.ChipSelect = typed.ChipSelect;
                    clone.CsHighNs = typed.CsHighNs;
                    return clone;
                }
                case QspiOptions typed:
                {
                    var clone = new QspiOptions();
                    clone.DesiredClockHz = typed.DesiredClockHz;
                    clone.TargetCapacityBytes = typed.TargetCapacityBytes;
                    clone.ChipSelect = typed.ChipSelect;
                    clone.AddressBits = typed.AddressBits;
                    clone.PageBytes = typed.PageBytes;
                    clone.EraseBytes = typed.EraseBytes;
                    clone.Templates = typed.Templates.Select(child => (QspiCommandTemplate)CloneTree(child, active)).ToArray();
                    clone.Windows = typed.Windows.Select(child => (QspiWindowDesc)CloneTree(child, active)).ToArray();
                    clone.InitTemplates = typed.InitTemplates.ToArray();
                    return clone;
                }
                case QspiValuePhase typed:
                {
                    var clone = new QspiValuePhase();
                    clone.Width = typed.Width;
                    clone.Rate = typed.Rate;
                    clone.BitCount = typed.BitCount;
                    clone.Value = typed.Value;
                    return clone;
                }
                case QspiWindowDesc typed:
                {
                    var clone = new QspiWindowDesc();
                    clone.WindowId = typed.WindowId;
                    clone.ReadTemplateIndex = typed.ReadTemplateIndex;
                    clone.WriteTemplateIndex = typed.WriteTemplateIndex;
                    clone.WriteTemplatePresent = typed.WriteTemplatePresent;
                    clone.BackingId = typed.BackingId;
                    clone.Access = typed.Access;
                    clone.TimeoutCounterCycles = typed.TimeoutCounterCycles;
                    clone.Length = typed.Length;
                    clone.CpuWindowBase = typed.CpuWindowBase;
                    return clone;
                }
                case SpiConfig typed:
                {
                    var clone = new SpiConfig();
                    clone.FrequencyHz = typed.FrequencyHz;
                    clone.RateGoalKind = typed.RateGoalKind;
                    clone.Mode = typed.Mode;
                    clone.WordBits = typed.WordBits;
                    clone.BitOrder = typed.BitOrder;
                    clone.CsSetupNs = typed.CsSetupNs;
                    clone.CsHoldNs = typed.CsHoldNs;
                    clone.CsInactiveNs = typed.CsInactiveNs;
                    return clone;
                }
                case SpiTargetConnection typed:
                {
                    var clone = new SpiTargetConnection();
                    clone.ControllerDeviceId = typed.ControllerDeviceId;
                    clone.ChipSelectId = typed.ChipSelectId;
                    return clone;
                }
                case UartConfig typed:
                {
                    var clone = new UartConfig();
                    clone.Baudrate = typed.Baudrate;
                    clone.DataBits = typed.DataBits;
                    clone.Parity = typed.Parity;
                    clone.StopHalfBits = typed.StopHalfBits;
                    clone.FlowControl = typed.FlowControl;
                    clone.Rs485Mode = typed.Rs485Mode;
                    clone.DeAssertNs = typed.DeAssertNs;
                    clone.DeReleaseNs = typed.DeReleaseNs;
                    clone.RxIdleUs = typed.RxIdleUs;
                    return clone;
                }
                case UartOpenOptions typed:
                {
                    var clone = new UartOpenOptions();
                    clone.RxRingBytes = typed.RxRingBytes;
                    clone.RxChunkBytes = typed.RxChunkBytes;
                    clone.RxProfile = typed.RxProfile is null ? default! : (UartRxProfile)CloneTree(typed.RxProfile, active);
                    return clone;
                }
                case UartRxProfile typed:
                {
                    var clone = new UartRxProfile();
                    clone.Mode = typed.Mode;
                    clone.Delimiter = typed.Delimiter;
                    clone.MaxPacketBytes = typed.MaxPacketBytes;
                    clone.PacketPoolCount = typed.PacketPoolCount;
                    return clone;
                }
                case TransportPolicyOptions typed:
                {
                    var clone = new TransportPolicyOptions();
                    clone.Entries = typed.Entries.Select(child => (TransportPolicyEntry)CloneTree(child, active)).ToArray();
                    return clone;
                }
                case TransportPolicyEntry typed:
                {
                    var clone = new TransportPolicyEntry();
                    clone.OperationClass = typed.OperationClass;
                    clone.Direction = typed.Direction;
                    clone.Mode = typed.Mode;
                    clone.PathId = typed.PathId;
                    clone.AllowBounce = typed.AllowBounce;
                    return clone;
                }
                case UartDefaultOptions typed:
                {
                    var clone = new UartDefaultOptions();
                    clone.Open = typed.Open is null ? default! : (UartOpenOptions)CloneTree(typed.Open, active);
                    clone.InitialLine = typed.InitialLine is null ? default! : (UartConfig)CloneTree(typed.InitialLine, active);
                    return clone;
                }
                case PinStatePairOptions typed:
                {
                    var clone = new PinStatePairOptions();
                    clone.Active = typed.Active is null ? default! : (PinStateOptions)CloneTree(typed.Active, active);
                    clone.HasSleep = typed.HasSleep;
                    clone.Sleep = typed.Sleep is null ? default! : (PinStateOptions?)CloneTree(typed.Sleep, active);
                    return clone;
                }
                default: throw new InvalidDataException("OSCFG_SCHEMA_VERSION: unregistered target template");
            }
        }
        finally { active.Remove(source); }
    }
}
