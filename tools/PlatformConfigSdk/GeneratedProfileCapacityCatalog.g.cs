// Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit.
#nullable enable
using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.Linq;
using Nuttx.PlatformConfig.Schema;
namespace Nuttx.PlatformConfig;

public sealed record CrcCapacity(uint ContextSlots, uint RequestSlots);
public sealed record GpioCapacity(uint SubscriptionSlots, uint EdgeQueueDepth);
public sealed record QspiCapacity(uint MappedLeaseSlots, uint MaxCommandBytes);
public sealed record SpiTargetCapacity(uint MaxSegments, uint MaxWordsPerSegment);
public sealed record DacCapacity(uint MaxFiniteFrames, uint PeriodSlots, uint FramesPerPeriod);
public sealed record UartCapacity(uint RxRingBytes, uint RxChunkSlots, uint RxChunkBytes, uint PacketPoolCount, uint MaxPacketBytes, uint MetadataReceiversMax);
public sealed record CanCapacity(uint RxFramesPerSession, uint FilterSlots, uint TxReceiptSlots);
public sealed record I2cCapacity(uint MaxMessages, uint MaxBytesPerMessage);
public sealed record MtdCapacity(uint PageWorkSlots, uint MaxPageBytes);
public sealed record BlockCapacity(uint MaxBlocksPerRequest, uint MappingSlots);
public sealed record DisplayCapacity(uint SurfaceSlots, uint MaxSurfaceBytes);
public sealed record AudioCapacity(uint PeriodSlots, uint FramesPerPeriod);
public sealed record EntropyCapacity(uint MaxRequestBytes);
public sealed record EthernetCapacity(uint TxPackets, uint RxPackets, uint MaxFrameBytes);
public sealed record SdmmcCapacity(uint MetadataBytes, uint MediaEvents);
public sealed record SensorCapacity(uint BatchFrames, uint EventSlots);
public sealed record TimerCapacity(uint EventSlots, uint CaptureSlots);
public sealed record RtcCapacity(uint AlarmSlots);
public sealed record AdcCapacity(uint BatchRequests, uint BatchFrames, uint PeriodFrames, uint Periods, uint Channels, uint NativeStorageBytes, uint CaptureRawStrideBytes, uint RawAlignment, uint NormalizeRequired, uint PublicCodeBuffers);
public sealed record UsbHostCapacity(uint Devices, uint Interfaces, uint Endpoints, uint DescriptorBytes, uint DescriptorBytesPerDevice, uint QueuePerEndpoint, uint Requests, uint IsoRequests, uint IsoPacketsPerRequest, uint Ports, ulong EnumerationTimeoutNs, ulong AttachDelayNs, ulong PeriodicBudgetNs);
public sealed record UsbDeviceCapacity(uint DescriptorBytes, uint Endpoints, uint Requests, uint QueuePerEndpoint, uint ControlTokens, uint SetupReports);
public sealed record CameraCapacity(uint Frames, uint MaxStrideBytes, uint MaxHeight, uint HardwareCaptures, uint Consumers, uint CaptureRequests);
public sealed record ConsoleCapacity(uint QueueCount, uint PacketBytes, uint PacketLeases, uint ReadDescriptions, uint WriteDescriptions, uint ShellWorkers, uint ShellCommands, uint ShellArgv, uint ShellLineBytes, uint PollWaiters, uint ShellInstances, uint ShellWorkerStackBytes, uint ShellWorkerPriority);

internal sealed record ProfileCapacityFieldProjection(
    SourceFieldKey Key, string CName, string? CType, string HostType,
    string Unit, string? ProfilePath, string ZeroRule,
    IReadOnlyList<string> PoolIds, string? EmissionConstant,
    string ValueKind, SourceKey? ElementRecordRef);
internal sealed record ProfileCapacityRecordProjection(
    SourceKey Key, string CType, uint? FamilyId,
    uint? SelectorBindingId, uint? SelectorWireRole,
    string? HostConnectionRole, string? ProfileVariant,
    IReadOnlyList<ProfileCapacityFieldProjection> Fields)
{
    internal bool IsPlatformMetadata => Key.NamespaceBindingId == 0 && Key.RecordId is 2118 or 2119;
}
internal static class GeneratedProfileCapacityCatalog
{
    internal static IReadOnlyList<ProfileCapacityRecordProjection> Records { get; } =
        Array.AsReadOnly(new ProfileCapacityRecordProjection[]
        {
            new(new SourceKey(0u, 2100u), "os_crc_capacity", 27u, 65563u, 1u, "NONE", "Crc",
                Array.AsReadOnly(new ProfileCapacityFieldProjection[]
                {
                    new(new SourceFieldKey(new SourceKey(0u, 2100u), 1u), "abi", "os_abi_header", "OsAbiHeader", "none", null, "derived", Array.AsReadOnly(new string[] {  }), null, "RECORD", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2100u), 2u), "context_slots", "uint32_t", "uint", "count", "FamilyCapacities[].Crc.Contexts", "optional_zero", Array.AsReadOnly(new string[] { "crc.context", "crc.state_scratch" }), "OS_CFG_CRC_CONTEXT_SLOTS", "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2100u), 3u), "request_slots", "uint32_t", "uint", "count", "Devices[].Requests", "derived_alias", Array.AsReadOnly(new string[] { "crc.state_scratch", "crc.request_ext" }), null, "UNSIGNED", null),
                })),
            new(new SourceKey(0u, 2101u), "os_gpio_capacity", 5u, 65541u, 1u, "NONE", "Gpio",
                Array.AsReadOnly(new ProfileCapacityFieldProjection[]
                {
                    new(new SourceFieldKey(new SourceKey(0u, 2101u), 1u), "abi", "os_abi_header", "OsAbiHeader", "none", null, "derived", Array.AsReadOnly(new string[] {  }), null, "RECORD", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2101u), 2u), "subscription_slots", "uint32_t", "uint", "count", "FamilyCapacities[].Gpio.Subscriptions", "optional_zero", Array.AsReadOnly(new string[] { "gpio.filter" }), "OS_CFG_GPIO_SUBSCRIPTION_STATES", "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2101u), 3u), "edge_queue_depth", "uint32_t", "uint", "count", "FamilyCapacities[].Gpio.EdgeQueueDepth", "optional_zero", Array.AsReadOnly(new string[] { "gpio.edge_capture" }), "OS_CFG_GPIO_EDGE_QUEUE_SLOTS", "UNSIGNED", null),
                })),
            new(new SourceKey(0u, 2102u), "os_qspi_capacity", 13u, 65549u, 1u, "NONE", "Qspi",
                Array.AsReadOnly(new ProfileCapacityFieldProjection[]
                {
                    new(new SourceFieldKey(new SourceKey(0u, 2102u), 1u), "abi", "os_abi_header", "OsAbiHeader", "none", null, "derived", Array.AsReadOnly(new string[] {  }), null, "RECORD", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2102u), 2u), "mapped_lease_slots", "uint32_t", "uint", "count", "FamilyCapacities[].Qspi.MappedLeases", "optional_zero", Array.AsReadOnly(new string[] { "qspi.mapped_observer" }), "OS_CFG_QSPI_MAPPED_LEASE_SLOTS", "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2102u), 3u), "max_command_bytes", "uint32_t", "uint", "bytes", "FamilyCapacities[].Qspi.MaxCommandBytes", "positive_when_data", Array.AsReadOnly(new string[] { "qspi.request_plan" }), null, "UNSIGNED", null),
                })),
            new(new SourceKey(0u, 2103u), "os_spi_capacity", 2u, 268435969u, 1u, "SpiTarget", "SpiTarget",
                Array.AsReadOnly(new ProfileCapacityFieldProjection[]
                {
                    new(new SourceFieldKey(new SourceKey(0u, 2103u), 1u), "abi", "os_abi_header", "OsAbiHeader", "none", null, "derived", Array.AsReadOnly(new string[] {  }), null, "RECORD", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2103u), 2u), "max_segments", "uint32_t", "uint", "count", "FamilyCapacities[].SpiTarget.MaxSegments", "positive_when_selected", Array.AsReadOnly(new string[] { "spi.segment_plan" }), "OS_CFG_SPI_MAX_SEGMENTS", "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2103u), 3u), "max_words_per_segment", "uint32_t", "uint", "count", "FamilyCapacities[].SpiTarget.MaxWordsPerSegment", "positive_when_selected", Array.AsReadOnly(new string[] {  }), "OS_CFG_SPI_MAX_WORDS_PER_SEGMENT", "UNSIGNED", null),
                })),
            new(new SourceKey(0u, 2104u), "os_dac_capacity", 9u, 65545u, 1u, "NONE", "Dac",
                Array.AsReadOnly(new ProfileCapacityFieldProjection[]
                {
                    new(new SourceFieldKey(new SourceKey(0u, 2104u), 1u), "abi", "os_abi_header", "OsAbiHeader", "none", null, "derived", Array.AsReadOnly(new string[] {  }), null, "RECORD", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2104u), 2u), "max_finite_frames", "uint32_t", "uint", "count", "FamilyCapacities[].Dac.MaxFiniteFrames", "optional_zero", Array.AsReadOnly(new string[] { "dac.public_codes", "dac.native_stage" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2104u), 3u), "period_slots", "uint32_t", "uint", "count", "FamilyCapacities[].Dac.PeriodSlots", "optional_zero", Array.AsReadOnly(new string[] { "dac.period", "dac.public_codes", "dac.native_stage" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2104u), 4u), "frames_per_period", "uint32_t", "uint", "count", "FamilyCapacities[].Dac.FramesPerPeriod", "optional_zero", Array.AsReadOnly(new string[] { "dac.public_codes", "dac.native_stage" }), null, "UNSIGNED", null),
                })),
            new(new SourceKey(0u, 2105u), "os_uart_capacity", 4u, 65540u, 1u, "NONE", "Uart",
                Array.AsReadOnly(new ProfileCapacityFieldProjection[]
                {
                    new(new SourceFieldKey(new SourceKey(0u, 2105u), 1u), "abi", "os_abi_header", "OsAbiHeader", "none", null, "derived", Array.AsReadOnly(new string[] {  }), null, "RECORD", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2105u), 2u), "rx_ring_bytes", "uint32_t", "uint", "bytes", "FamilyCapacities[].Uart.RxRingBytes", "positive_when_rx", Array.AsReadOnly(new string[] { "uart.transport_ring" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2105u), 3u), "rx_chunk_slots", "uint32_t", "uint", "count", "FamilyCapacities[].Uart.RxChunkSlots", "positive_when_rx", Array.AsReadOnly(new string[] { "uart.rx_chunk" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2105u), 4u), "rx_chunk_bytes", "uint32_t", "uint", "bytes", "FamilyCapacities[].Uart.RxChunkBytes", "positive_when_rx", Array.AsReadOnly(new string[] { "uart.rx_chunk" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2105u), 5u), "packet_pool_count", "uint32_t", "uint", "count", "FamilyCapacities[].Uart.PacketPoolCount", "optional_zero", Array.AsReadOnly(new string[] { "uart.packet_slot", "uart.packet_payload", "uart.metadata_receipt" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2105u), 6u), "max_packet_bytes", "uint32_t", "uint", "bytes", "FamilyCapacities[].Uart.MaxPacketBytes", "optional_zero", Array.AsReadOnly(new string[] { "uart.packet_payload" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2105u), 7u), "metadata_receivers_max", "uint32_t", "uint", "count", "FamilyCapacities[].Uart.MetadataReceiversMax", "optional_zero", Array.AsReadOnly(new string[] { "uart.metadata_receipt" }), null, "UNSIGNED", null),
                })),
            new(new SourceKey(0u, 2106u), "os_can_capacity", 1u, 65537u, 1u, "NONE", "Can",
                Array.AsReadOnly(new ProfileCapacityFieldProjection[]
                {
                    new(new SourceFieldKey(new SourceKey(0u, 2106u), 1u), "abi", "os_abi_header", "OsAbiHeader", "none", null, "derived", Array.AsReadOnly(new string[] {  }), null, "RECORD", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2106u), 2u), "rx_frames_per_session", "uint32_t", "uint", "count", "FamilyCapacities[].Can.RxFramesPerSession", "positive_when_rx", Array.AsReadOnly(new string[] { "can.rx_frame" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2106u), 3u), "filter_slots", "uint32_t", "uint", "count", "FamilyCapacities[].Can.FilterSlots", "optional_zero", Array.AsReadOnly(new string[] { "can.filter" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2106u), 4u), "tx_receipt_slots", "uint32_t", "uint", "count", "FamilyCapacities[].Can.TxReceiptSlots", "positive_when_tx", Array.AsReadOnly(new string[] { "can.tx_receipt" }), null, "UNSIGNED", null),
                })),
            new(new SourceKey(0u, 2107u), "os_i2c_capacity", 3u, 65539u, 1u, "NONE", "I2c",
                Array.AsReadOnly(new ProfileCapacityFieldProjection[]
                {
                    new(new SourceFieldKey(new SourceKey(0u, 2107u), 1u), "abi", "os_abi_header", "OsAbiHeader", "none", null, "derived", Array.AsReadOnly(new string[] {  }), null, "RECORD", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2107u), 2u), "max_messages", "uint32_t", "uint", "count", "FamilyCapacities[].I2c.MaxMessages", "positive_when_selected", Array.AsReadOnly(new string[] { "i2c.message_desc" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2107u), 3u), "max_bytes_per_message", "uint32_t", "uint", "count", "FamilyCapacities[].I2c.MaxBytesPerMessage", "positive_when_selected", Array.AsReadOnly(new string[] {  }), null, "UNSIGNED", null),
                })),
            new(new SourceKey(0u, 2108u), "os_mtd_capacity", 12u, 65548u, 1u, "NONE", "Mtd",
                Array.AsReadOnly(new ProfileCapacityFieldProjection[]
                {
                    new(new SourceFieldKey(new SourceKey(0u, 2108u), 1u), "abi", "os_abi_header", "OsAbiHeader", "none", null, "derived", Array.AsReadOnly(new string[] {  }), null, "RECORD", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2108u), 2u), "page_work_slots", "uint32_t", "uint", "count", "FamilyCapacities[].Mtd.PageWorkSlots", "optional_zero", Array.AsReadOnly(new string[] { "mtd.page_work", "mtd.stage" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2108u), 3u), "max_page_bytes", "uint32_t", "uint", "bytes", "FamilyCapacities[].Mtd.MaxPageBytes", "optional_zero", Array.AsReadOnly(new string[] { "mtd.page_work" }), null, "UNSIGNED", null),
                })),
            new(new SourceKey(0u, 2109u), "os_block_capacity", 11u, 65547u, 1u, "NONE", "Block",
                Array.AsReadOnly(new ProfileCapacityFieldProjection[]
                {
                    new(new SourceFieldKey(new SourceKey(0u, 2109u), 1u), "abi", "os_abi_header", "OsAbiHeader", "none", null, "derived", Array.AsReadOnly(new string[] {  }), null, "RECORD", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2109u), 2u), "max_blocks_per_request", "uint32_t", "uint", "count", "FamilyCapacities[].Block.MaxBlocksPerRequest", "positive_when_rw", Array.AsReadOnly(new string[] { "block.scheduler_ref" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2109u), 3u), "mapping_slots", "uint32_t", "uint", "count", "FamilyCapacities[].Block.MappingSlots", "positive_when_rw", Array.AsReadOnly(new string[] { "block.mapping" }), null, "UNSIGNED", null),
                })),
            new(new SourceKey(0u, 2110u), "os_display_capacity", 20u, 65556u, 1u, "NONE", "Display",
                Array.AsReadOnly(new ProfileCapacityFieldProjection[]
                {
                    new(new SourceFieldKey(new SourceKey(0u, 2110u), 1u), "abi", "os_abi_header", "OsAbiHeader", "none", null, "derived", Array.AsReadOnly(new string[] {  }), null, "RECORD", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2110u), 2u), "surface_slots", "uint32_t", "uint", "count", "FamilyCapacities[].Display.SurfaceSlots", "positive_when_present", Array.AsReadOnly(new string[] { "display.surface", "display.queue_ref", "display.surface_payload" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2110u), 3u), "max_surface_bytes", "uint32_t", "uint", "bytes", "FamilyCapacities[].Display.MaxSurfaceBytes", "positive_when_present", Array.AsReadOnly(new string[] { "display.surface_payload" }), null, "UNSIGNED", null),
                })),
            new(new SourceKey(0u, 2111u), "os_audio_capacity", 22u, 65558u, 1u, "NONE", "Audio",
                Array.AsReadOnly(new ProfileCapacityFieldProjection[]
                {
                    new(new SourceFieldKey(new SourceKey(0u, 2111u), 1u), "abi", "os_abi_header", "OsAbiHeader", "none", null, "derived", Array.AsReadOnly(new string[] {  }), null, "RECORD", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2111u), 2u), "period_slots", "uint32_t", "uint", "count", "FamilyCapacities[].Audio.PeriodSlots", "positive_when_stream", Array.AsReadOnly(new string[] { "audio.period", "audio.period_queue", "audio.period_payload" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2111u), 3u), "frames_per_period", "uint32_t", "uint", "count", "FamilyCapacities[].Audio.FramesPerPeriod", "positive_when_stream", Array.AsReadOnly(new string[] { "audio.period_payload" }), null, "UNSIGNED", null),
                })),
            new(new SourceKey(0u, 2112u), "os_entropy_capacity", 26u, 65562u, 1u, "NONE", "Entropy",
                Array.AsReadOnly(new ProfileCapacityFieldProjection[]
                {
                    new(new SourceFieldKey(new SourceKey(0u, 2112u), 1u), "abi", "os_abi_header", "OsAbiHeader", "none", null, "derived", Array.AsReadOnly(new string[] {  }), null, "RECORD", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2112u), 2u), "max_request_bytes", "uint32_t", "uint", "bytes", "FamilyCapacities[].Entropy.MaxRequestBytes", "positive_when_selected", Array.AsReadOnly(new string[] { "entropy.output_backing" }), null, "UNSIGNED", null),
                })),
            new(new SourceKey(0u, 2113u), "os_ethernet_capacity", 15u, 65551u, 1u, "NONE", "Ethernet",
                Array.AsReadOnly(new ProfileCapacityFieldProjection[]
                {
                    new(new SourceFieldKey(new SourceKey(0u, 2113u), 1u), "abi", "os_abi_header", "OsAbiHeader", "none", null, "derived", Array.AsReadOnly(new string[] {  }), null, "RECORD", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2113u), 2u), "tx_packets", "uint32_t", "uint", "count", "FamilyCapacities[].Ethernet.TxPackets", "positive_when_netdev", Array.AsReadOnly(new string[] { "ethernet.packet_slot", "ethernet.packet_payload" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2113u), 3u), "rx_packets", "uint32_t", "uint", "count", "FamilyCapacities[].Ethernet.RxPackets", "positive_when_netdev", Array.AsReadOnly(new string[] { "ethernet.packet_slot", "ethernet.ready_ref", "ethernet.packet_payload" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2113u), 4u), "max_frame_bytes", "uint32_t", "uint", "bytes", "FamilyCapacities[].Ethernet.MaxFrameBytes", "positive_when_netdev", Array.AsReadOnly(new string[] { "ethernet.packet_payload" }), null, "UNSIGNED", null),
                })),
            new(new SourceKey(0u, 2114u), "os_sdmmc_capacity", 10u, 65546u, 1u, "NONE", "Sdmmc",
                Array.AsReadOnly(new ProfileCapacityFieldProjection[]
                {
                    new(new SourceFieldKey(new SourceKey(0u, 2114u), 1u), "abi", "os_abi_header", "OsAbiHeader", "none", null, "derived", Array.AsReadOnly(new string[] {  }), null, "RECORD", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2114u), 2u), "metadata_bytes", "uint32_t", "uint", "bytes", "FamilyCapacities[].Sdmmc.MetadataBytes", "positive_when_selected", Array.AsReadOnly(new string[] { "sdmmc.metadata" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2114u), 3u), "media_events", "uint32_t", "uint", "count", "FamilyCapacities[].Sdmmc.MediaEvents", "positive_when_selected", Array.AsReadOnly(new string[] { "sdmmc.media_event" }), null, "UNSIGNED", null),
                })),
            new(new SourceKey(0u, 2115u), "os_sensor_capacity", 23u, 65559u, 1u, "NONE", "Sensor",
                Array.AsReadOnly(new ProfileCapacityFieldProjection[]
                {
                    new(new SourceFieldKey(new SourceKey(0u, 2115u), 1u), "abi", "os_abi_header", "OsAbiHeader", "none", null, "derived", Array.AsReadOnly(new string[] {  }), null, "RECORD", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2115u), 2u), "batch_frames", "uint32_t", "uint", "count", "FamilyCapacities[].Sensor.BatchFrames", "optional_zero", Array.AsReadOnly(new string[] { "sensor.batch" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2115u), 3u), "event_slots", "uint32_t", "uint", "count", "FamilyCapacities[].Sensor.EventSlots", "optional_zero", Array.AsReadOnly(new string[] { "sensor.event" }), null, "UNSIGNED", null),
                })),
            new(new SourceKey(0u, 2116u), "os_timer_capacity", 6u, 65542u, 1u, "NONE", "Timer",
                Array.AsReadOnly(new ProfileCapacityFieldProjection[]
                {
                    new(new SourceFieldKey(new SourceKey(0u, 2116u), 1u), "abi", "os_abi_header", "OsAbiHeader", "none", null, "derived", Array.AsReadOnly(new string[] {  }), null, "RECORD", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2116u), 2u), "event_slots", "uint32_t", "uint", "count", "FamilyCapacities[].Timer.EventSlots", "optional_zero", Array.AsReadOnly(new string[] { "timer.event" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2116u), 3u), "capture_slots", "uint32_t", "uint", "count", "FamilyCapacities[].Timer.CaptureSlots", "optional_zero", Array.AsReadOnly(new string[] { "timer.capture" }), null, "UNSIGNED", null),
                })),
            new(new SourceKey(0u, 2117u), "os_rtc_capacity", 24u, 65560u, 1u, "NONE", "Rtc",
                Array.AsReadOnly(new ProfileCapacityFieldProjection[]
                {
                    new(new SourceFieldKey(new SourceKey(0u, 2117u), 1u), "abi", "os_abi_header", "OsAbiHeader", "none", null, "derived", Array.AsReadOnly(new string[] {  }), null, "RECORD", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2117u), 2u), "alarm_slots", "uint32_t", "uint", "count", "FamilyCapacities[].Rtc.AlarmSlots", "optional_zero", Array.AsReadOnly(new string[] { "rtc.alarm" }), null, "UNSIGNED", null),
                })),
            new(new SourceKey(0u, 2118u), "os_pool_capacity", null, null, null, null, null,
                Array.AsReadOnly(new ProfileCapacityFieldProjection[]
                {
                    new(new SourceFieldKey(new SourceKey(0u, 2118u), 1u), "abi", "os_abi_header", "OsAbiHeader", "none", null, "derived", Array.AsReadOnly(new string[] {  }), null, "RECORD", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2118u), 2u), "pool_bytes", "uint64_t", "ulong", "bytes", "Pools[0].PoolBytes", "nonnegative", Array.AsReadOnly(new string[] {  }), "OS_CFG_MEMORY_POOL_BYTES", "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2118u), 3u), "max_mappings", "uint32_t", "uint", "count", "Pools[0].MaxMappings", "nonnegative", Array.AsReadOnly(new string[] { "memory.dma_mapping" }), "OS_CFG_MEMORY_MAPPINGS", "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2118u), 4u), "pool_classes", null, "IReadOnlyList<PoolClassInput>", "count", "Pools[0].PoolClasses", "nonnegative", Array.AsReadOnly(new string[] {  }), null, "LIST", new SourceKey(0u, 2119u)),
                })),
            new(new SourceKey(0u, 2119u), "os_pool_class_capacity", null, null, null, null, null,
                Array.AsReadOnly(new ProfileCapacityFieldProjection[]
                {
                    new(new SourceFieldKey(new SourceKey(0u, 2119u), 1u), "abi", "os_abi_header", "OsAbiHeader", "none", null, "derived", Array.AsReadOnly(new string[] {  }), null, "RECORD", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2119u), 2u), "block_bytes", "uint32_t", "uint", "bytes", "Pools[0].PoolClasses[j].BlockBytes", "positive_when_present", Array.AsReadOnly(new string[] {  }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2119u), 3u), "block_count", "uint32_t", "uint", "count", "Pools[0].PoolClasses[j].BlockCount", "positive_when_present", Array.AsReadOnly(new string[] { "platform.dma.blocks", "platform.dma.physical_owners" }), "OS_CFG_MEMORY_POOL_BLOCKS", "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2119u), 4u), "placement_backing_id", "uint32_t", "uint", "none", "Pools[0].PoolClasses[j].PlacementBackingId", "nonnegative", Array.AsReadOnly(new string[] {  }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2119u), 5u), "permitted_path_ids", null, "IReadOnlyList<uint>", "count", "Pools[0].PoolClasses[j].PermittedPathIds", "nonnegative", Array.AsReadOnly(new string[] {  }), null, "LIST", new SourceKey(0u, 10u)),
                })),
            new(new SourceKey(0u, 2120u), "os_adc_capacity", 8u, 65544u, 1u, "NONE", "Adc",
                Array.AsReadOnly(new ProfileCapacityFieldProjection[]
                {
                    new(new SourceFieldKey(new SourceKey(0u, 2120u), 1u), "abi", "os_abi_header", "OsAbiHeader", "none", null, "derived", Array.AsReadOnly(new string[] {  }), null, "RECORD", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2120u), 2u), "batch_requests", "uint32_t", "uint", "count", "Adcs[].BatchRequests", "optional_zero", Array.AsReadOnly(new string[] { "adc.batch_plan", "adc.batch_raw", "adc.batch_canonical" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2120u), 3u), "batch_frames", "uint32_t", "uint", "count", "Adcs[].BatchFrames", "optional_zero", Array.AsReadOnly(new string[] { "adc.batch_raw", "adc.batch_canonical", "adc.public_codes" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2120u), 4u), "period_frames", "uint32_t", "uint", "count", "Adcs[].PeriodFrames", "optional_zero", Array.AsReadOnly(new string[] { "adc.period_raw", "adc.period_canonical", "adc.public_codes" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2120u), 5u), "periods", "uint32_t", "uint", "count", "Adcs[].Periods", "optional_zero", Array.AsReadOnly(new string[] { "adc.period", "adc.period_raw", "adc.period_canonical" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2120u), 6u), "channels", "uint32_t", "uint", "count", "Adcs[].Channels", "derived", Array.AsReadOnly(new string[] { "adc.batch_canonical", "adc.period_canonical", "adc.public_codes" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2120u), 7u), "native_storage_bytes", "uint32_t", "uint", "bytes", "Adcs[].NativeStorageBytes", "derived", Array.AsReadOnly(new string[] { "adc.batch_canonical", "adc.period_canonical" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2120u), 8u), "capture_raw_stride_bytes", "uint32_t", "uint", "bytes", "Adcs[].CaptureRawStrideBytes", "positive_when_selected", Array.AsReadOnly(new string[] { "adc.batch_raw", "adc.period_raw" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2120u), 9u), "raw_alignment", "uint32_t", "uint", "count", "Adcs[].RawAlignment", "derived", Array.AsReadOnly(new string[] { "adc.batch_raw", "adc.period_raw", "adc.batch_canonical", "adc.period_canonical" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2120u), 10u), "normalize_required", "uint32_t", "uint", "bool", "Adcs[].NormalizeRequired", "derived", Array.AsReadOnly(new string[] { "adc.batch_canonical", "adc.period_canonical" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2120u), 11u), "public_code_buffers", "uint32_t", "uint", "count", "Adcs[].PublicCodeBuffers", "optional_zero", Array.AsReadOnly(new string[] { "adc.public_codes" }), null, "UNSIGNED", null),
                })),
            new(new SourceKey(0u, 2121u), "os_usb_host_capacity", 16u, 65552u, 1u, "NONE", "UsbHost",
                Array.AsReadOnly(new ProfileCapacityFieldProjection[]
                {
                    new(new SourceFieldKey(new SourceKey(0u, 2121u), 1u), "abi", "os_abi_header", "OsAbiHeader", "none", null, "derived", Array.AsReadOnly(new string[] {  }), null, "RECORD", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2121u), 2u), "devices", "uint32_t", "uint", "count", "UsbHosts[].Devices", "positive_when_selected", Array.AsReadOnly(new string[] { "usb_host.device" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2121u), 3u), "interfaces", "uint32_t", "uint", "count", "UsbHosts[].Interfaces", "positive_when_selected", Array.AsReadOnly(new string[] { "usb_host.interface" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2121u), 4u), "endpoints", "uint32_t", "uint", "count", "UsbHosts[].Endpoints", "positive_when_selected", Array.AsReadOnly(new string[] { "usb_host.endpoint", "usb_host.endpoint_queue" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2121u), 5u), "descriptor_bytes", "uint32_t", "uint", "bytes", "UsbHosts[].DescriptorBytes", "positive_when_selected", Array.AsReadOnly(new string[] { "usb_host.descriptor" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2121u), 6u), "descriptor_bytes_per_device", "uint32_t", "uint", "count", "UsbHosts[].DescriptorBytesPerDevice", "positive_when_selected", Array.AsReadOnly(new string[] { "usb_host.descriptor" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2121u), 7u), "queue_per_endpoint", "uint32_t", "uint", "count", "UsbHosts[].QueuePerEndpoint", "positive_when_selected", Array.AsReadOnly(new string[] { "usb_host.endpoint_queue" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2121u), 8u), "requests", "uint32_t", "uint", "count", "Devices[].Requests", "derived_alias", Array.AsReadOnly(new string[] { "usb_host.request_plan" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2121u), 9u), "iso_requests", "uint32_t", "uint", "count", "UsbHosts[].IsoRequests", "optional_zero", Array.AsReadOnly(new string[] { "usb_host.iso_result" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2121u), 10u), "iso_packets_per_request", "uint32_t", "uint", "count", "UsbHosts[].IsoPacketsPerRequest", "optional_zero", Array.AsReadOnly(new string[] { "usb_host.iso_result" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2121u), 11u), "ports", "uint32_t", "uint", "count", "UsbHosts[].Ports", "positive_when_selected", Array.AsReadOnly(new string[] { "usb_host.port" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2121u), 12u), "enumeration_timeout_ns", "uint64_t", "ulong", "ns", "UsbHosts[].EnumerationTimeoutNs", "positive_when_selected", Array.AsReadOnly(new string[] {  }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2121u), 13u), "attach_delay_ns", "uint64_t", "ulong", "ns", "UsbHosts[].AttachDelayNs", "nonnegative", Array.AsReadOnly(new string[] {  }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2121u), 14u), "periodic_budget_ns", "uint64_t", "ulong", "ns", "UsbHosts[].PeriodicBudgetNs", "positive_when_selected", Array.AsReadOnly(new string[] {  }), null, "UNSIGNED", null),
                })),
            new(new SourceKey(0u, 2122u), "os_usb_device_capacity", 19u, 65555u, 1u, "NONE", "UsbDevice",
                Array.AsReadOnly(new ProfileCapacityFieldProjection[]
                {
                    new(new SourceFieldKey(new SourceKey(0u, 2122u), 1u), "abi", "os_abi_header", "OsAbiHeader", "none", null, "derived", Array.AsReadOnly(new string[] {  }), null, "RECORD", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2122u), 2u), "descriptor_bytes", "uint32_t", "uint", "bytes", "UsbDevices[].DescriptorBytes", "positive_when_selected", Array.AsReadOnly(new string[] { "usb_device.descriptor" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2122u), 3u), "endpoints", "uint32_t", "uint", "count", "UsbDevices[].Endpoints", "positive_when_selected", Array.AsReadOnly(new string[] { "usb_device.endpoint", "usb_device.queue" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2122u), 4u), "requests", "uint32_t", "uint", "count", "Devices[].Requests", "derived_alias", Array.AsReadOnly(new string[] { "usb_device.request_plan" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2122u), 5u), "queue_per_endpoint", "uint32_t", "uint", "count", "UsbDevices[].QueuePerEndpoint", "positive_when_selected", Array.AsReadOnly(new string[] { "usb_device.queue" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2122u), 6u), "control_tokens", "uint32_t", "uint", "count", "UsbDevices[].ControlTokens", "optional_zero", Array.AsReadOnly(new string[] { "usb_device.control_token" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2122u), 7u), "setup_reports", "uint32_t", "uint", "count", "UsbDevices[].SetupReports", "optional_zero", Array.AsReadOnly(new string[] { "usb_device.setup_report" }), null, "UNSIGNED", null),
                })),
            new(new SourceKey(0u, 2123u), "os_camera_capacity", 21u, 65557u, 1u, "NONE", "Camera",
                Array.AsReadOnly(new ProfileCapacityFieldProjection[]
                {
                    new(new SourceFieldKey(new SourceKey(0u, 2123u), 1u), "abi", "os_abi_header", "OsAbiHeader", "none", null, "derived", Array.AsReadOnly(new string[] {  }), null, "RECORD", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2123u), 2u), "frames", "uint32_t", "uint", "count", "Cameras[].Frames", "positive_when_selected", Array.AsReadOnly(new string[] { "camera.frame", "camera.frame_payload", "camera.ready_fifo" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2123u), 3u), "max_stride_bytes", "uint32_t", "uint", "bytes", "Cameras[].MaxStrideBytes", "positive_when_selected", Array.AsReadOnly(new string[] { "camera.frame_payload" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2123u), 4u), "max_height", "uint32_t", "uint", "count", "Cameras[].MaxHeight", "positive_when_selected", Array.AsReadOnly(new string[] { "camera.frame_payload" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2123u), 5u), "hardware_captures", "uint32_t", "uint", "count", "Cameras[].HardwareCaptures", "positive_when_selected", Array.AsReadOnly(new string[] { "camera.capture_plan" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2123u), 6u), "consumers", "uint32_t", "uint", "count", "Cameras[].Consumers", "positive_when_selected", Array.AsReadOnly(new string[] { "camera.consumer_wait" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2123u), 7u), "capture_requests", "uint32_t", "uint", "count", "Cameras[].CaptureRequests", "optional_zero", Array.AsReadOnly(new string[] { "camera.capture_plan" }), null, "UNSIGNED", null),
                })),
            new(new SourceKey(0u, 2124u), "os_console_capacity", 4u, 65540u, 1u, "NONE", "Console",
                Array.AsReadOnly(new ProfileCapacityFieldProjection[]
                {
                    new(new SourceFieldKey(new SourceKey(0u, 2124u), 1u), "abi", "os_abi_header", "OsAbiHeader", "none", null, "derived", Array.AsReadOnly(new string[] {  }), null, "RECORD", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2124u), 2u), "queue_count", "uint32_t", "uint", "count", "Consoles[].QueueCount", "nonnegative", Array.AsReadOnly(new string[] { "console.packet_slots", "console.payload" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2124u), 3u), "packet_bytes", "uint32_t", "uint", "bytes", "Consoles[].PacketBytes", "positive_when_selected", Array.AsReadOnly(new string[] { "console.payload" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2124u), 4u), "packet_leases", "uint32_t", "uint", "count", "Consoles[].PacketLeases", "nonnegative", Array.AsReadOnly(new string[] { "console.packet_slots", "console.payload" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2124u), 5u), "read_descriptions", "uint32_t", "uint", "count", "Consoles[].ReadDescriptions", "nonnegative", Array.AsReadOnly(new string[] { "console.packet_slots", "console.payload", "console.fd_desc" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2124u), 6u), "write_descriptions", "uint32_t", "uint", "count", "Consoles[].WriteDescriptions", "nonnegative", Array.AsReadOnly(new string[] { "console.fd_desc" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2124u), 7u), "shell_workers", "uint32_t", "uint", "count", "Consoles[].ShellWorkers", "optional_zero", Array.AsReadOnly(new string[] { "console.packet_slots", "console.payload", "shell.worker_control", "shell.argv", "shell.line", "shell.ls_scratch", "shell.worker_stack", "shell.worker_kernel" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2124u), 8u), "shell_commands", "uint32_t", "uint", "count", "Consoles[].ShellCommands", "optional_zero", Array.AsReadOnly(new string[] { "shell.command_slots" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2124u), 9u), "shell_argv", "uint32_t", "uint", "count", "Consoles[].ShellArgv", "optional_zero", Array.AsReadOnly(new string[] { "shell.argv" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2124u), 10u), "shell_line_bytes", "uint32_t", "uint", "bytes", "Consoles[].ShellLineBytes", "optional_zero", Array.AsReadOnly(new string[] { "shell.line" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2124u), 11u), "poll_waiters", "uint32_t", "uint", "count", "Consoles[].PollWaiters", "optional_zero", Array.AsReadOnly(new string[] { "console.poll_waiter" }), "OS_CFG_CONSOLES_POLL_WAITERS_TOTAL", "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2124u), 12u), "shell_instances", "uint32_t", "uint", "count", "Consoles[].ShellInstances", "optional_zero", Array.AsReadOnly(new string[] { "shell.instance", "shell.command_slots" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2124u), 13u), "shell_worker_stack_bytes", "uint32_t", "uint", "bytes", "Consoles[].ShellWorkerStackBytes", "optional_zero", Array.AsReadOnly(new string[] { "shell.worker_stack" }), null, "UNSIGNED", null),
                    new(new SourceFieldKey(new SourceKey(0u, 2124u), 14u), "shell_worker_priority", "uint32_t", "uint", "scheduler_priority", "Consoles[].ShellWorkerPriority", "optional_zero", Array.AsReadOnly(new string[] {  }), null, "UNSIGNED", null),
                })),
        });
    internal static ProfileCapacityRecordProjection Resolve(
        uint familyId, uint selectorBindingId, uint selectorWireRole,
        string hostConnectionRole, string profileVariant) =>
        Records.Single(record => !record.IsPlatformMetadata && record.FamilyId == familyId &&
            record.SelectorBindingId == selectorBindingId &&
            record.SelectorWireRole == selectorWireRole &&
            record.HostConnectionRole == hostConnectionRole &&
            record.ProfileVariant == profileVariant);
}
