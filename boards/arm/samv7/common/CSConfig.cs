using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Samv7.Common;

internal sealed class CommonMenu : Menu
{
    public Config<bool> Samv7GpioEnc { get; private set; } = null!;
    public Config<bool> Samv7Hsmci0Automount { get; private set; } = null!;
    public Config<string> Samv7Hsmci0AutomountFstype { get; private set; } = null!;
    public Config<string> Samv7Hsmci0AutomountBlkdev { get; private set; } = null!;
    public Config<string> Samv7Hsmci0AutomountMountpoint { get; private set; } = null!;
    public Config<int> Samv7Hsmci0AutomountDdelay { get; private set; } = null!;
    public Config<int> Samv7Hsmci0AutomountUdelay { get; private set; } = null!;
    public Config<bool> Samv7Hsmci0Mount { get; private set; } = null!;
    public Config<string> Samv7Hsmci0MountFstype { get; private set; } = null!;
    public Config<string> Samv7Hsmci0MountBlkdev { get; private set; } = null!;
    public Config<string> Samv7Hsmci0MountMountpoint { get; private set; } = null!;
    public Config<bool> Samv7UartRxdmaPoll { get; private set; } = null!;
    public Config<int> Samv7UartRxdmaPollTimer { get; private set; } = null!;
    public Config<int> Samv7UartRxdmaPollFrequency { get; private set; } = null!;
    public Config<bool> Samv7ProgmemOtaPartition { get; private set; } = null!;
    public Config<Hex> Samv7McubootHeaderSize { get; private set; } = null!;
    public Config<bool> Samv7FormatMcuboot { get; private set; } = null!;
    public Config<Hex> Samv7OtaPrimarySlotOffset { get; private set; } = null!;
    public Config<string> Samv7OtaPrimarySlotDevpath { get; private set; } = null!;
    public Config<Hex> Samv7OtaSecondarySlotOffset { get; private set; } = null!;
    public Config<string> Samv7OtaSecondarySlotDevpath { get; private set; } = null!;
    public Config<Hex> Samv7OtaSlotSize { get; private set; } = null!;
    public Config<Hex> Samv7OtaScratchOffset { get; private set; } = null!;
    public Config<string> Samv7OtaScratchDevpath { get; private set; } = null!;
    public Config<Hex> Samv7OtaScratchSize { get; private set; } = null!;

    internal CommonMenu()
    {
        if (Symbols.SensorsQencoder.Value)
        {
            Samv7GpioEnc = this.Config<bool>("SAMV7_GPIO_ENC")
                .Prompt("GPIO driver based encoder")
                .Default(false)
                .Help("This options allows the usage of an encoder based on a GPIO driver.\nThe encoder is initialized by sam_gpio_enc_init() function call\nfrom board specific bringup code.");
        }

        if (Symbols.FsAutomounter.Value && Symbols.Samv7Hsmci0.Value)
        {
            Samv7Hsmci0Automount = this.Config<bool>("SAMV7_HSMCI0_AUTOMOUNT")
                .Prompt("HSMCI0 automounter")
                .Default(false);
        }

        if (Samv7Hsmci0Automount.Value)
        {
            Samv7Hsmci0AutomountFstype = this.Config<string>("SAMV7_HSMCI0_AUTOMOUNT_FSTYPE")
                .Prompt("HSMCI0 file system type")
                .Default("vfat");

            Samv7Hsmci0AutomountBlkdev = this.Config<string>("SAMV7_HSMCI0_AUTOMOUNT_BLKDEV")
                .Prompt("HSMCI0 block device")
                .Default("/dev/mmcsd0");

            Samv7Hsmci0AutomountMountpoint = this.Config<string>("SAMV7_HSMCI0_AUTOMOUNT_MOUNTPOINT")
                .Prompt("HSMCI0 mount point")
                .Default("/mnt/sdcard0");

            Samv7Hsmci0AutomountDdelay = this.Config<int>("SAMV7_HSMCI0_AUTOMOUNT_DDELAY")
                .Prompt("HSMCI0 debounce delay (milliseconds)")
                .Default(1000);

            Samv7Hsmci0AutomountUdelay = this.Config<int>("SAMV7_HSMCI0_AUTOMOUNT_UDELAY")
                .Prompt("HSMCI0 unmount retry delay (milliseconds)")
                .Default(2000);
        }

        if (!Symbols.DisableMountpoint.Value && Symbols.Samv7Hsmci0.Value && !Samv7Hsmci0Automount.Value)
        {
            Samv7Hsmci0Mount = this.Config<bool>("SAMV7_HSMCI0_MOUNT")
                .Prompt("HSMCI0 boot mount")
                .Default(false);
        }

        if (Samv7Hsmci0Mount.Value)
        {
            Samv7Hsmci0MountFstype = this.Config<string>("SAMV7_HSMCI0_MOUNT_FSTYPE")
                .Prompt("HSMCI0 file system type")
                .Default("vfat");

            Samv7Hsmci0MountBlkdev = this.Config<string>("SAMV7_HSMCI0_MOUNT_BLKDEV")
                .Prompt("HSMCI0 block device")
                .Default("/dev/mmcsd0");

            Samv7Hsmci0MountMountpoint = this.Config<string>("SAMV7_HSMCI0_MOUNT_MOUNTPOINT")
                .Prompt("HSMCI0 mount point")
                .Default("/bin");
        }

        if (Symbols.Uart0Rxdma.Value || Symbols.Uart1Rxdma.Value || Symbols.Uart2Rxdma.Value || Symbols.Uart3Rxdma.Value || Symbols.Uart4Rxdma.Value || Symbols.Usart0Rxdma.Value || Symbols.Usart1Rxdma.Value || Symbols.Usart2Rxdma.Value)
        {
            Samv7UartRxdmaPoll = this.Config<bool>("SAMV7_UART_RXDMA_POLL")
                .Prompt("Enable U(S)ART RX DMA Polling")
                .Default(false)
                .Help("UART peripheral with RX DMA need periodic polling that checks the received\nDMA buffers for received bytes that have not accumulated to the point\nwhere the DMA interrupt has triggered.");
        }

        if (Samv7UartRxdmaPoll.Value)
        {
            Samv7UartRxdmaPollTimer = this.Config<int>("SAMV7_UART_RXDMA_POLL_TIMER")
                .Prompt("Timer channel to trigger polling")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"))
                .Help("The number of timer channel to trigger the polling. Values from 0 to 11\nare available. Be careful not to assign the same channel that is\nalready configured to other peripheral (ADC trigger for example).");

            Samv7UartRxdmaPollFrequency = this.Config<int>("SAMV7_UART_RXDMA_POLL_FREQUENCY")
                .Prompt("Timer frequency")
                .Default(1000)
                .Help("Frequency of the timer to trigger the polling. You might want to keep\nthis reasonably low to avoid unnecessary overhead and negate\nDMA benefit.");
        }

        Samv7ProgmemOtaPartition = this.Config<bool>("SAMV7_PROGMEM_OTA_PARTITION")
            .Default(false);
        if (Symbols.Samv7ProgmemOtaPartition.Value)
        {
            Symbols.ArchRamfuncs.Value = true;
            Symbols.Bch.Value = true;
            Symbols.Mtd.Value = true;
            Symbols.MtdByteWrite.Value = true;
            Symbols.MtdPartition.Value = true;
            Symbols.MtdProgmem.Value = true;
            Symbols.Samv7Progmem.Value = true;
        }

        if (Symbols.Samv7FormatMcuboot.Value)
        {
            Samv7McubootHeaderSize = this.Config<Hex>("SAMV7_MCUBOOT_HEADER_SIZE")
                .Default(static () => RuleValue.From("0x200"));
        }

        Samv7FormatMcuboot = this.Config<bool>("SAMV7_FORMAT_MCUBOOT", isMenu: true)
            .Prompt("MCUboot bootable format")
            .Default(false)
            .Help("The MCUboot support of loading the firmware images.");
        if (Symbols.Samv7FormatMcuboot.Value)
        {
            Symbols.Samv7ProgmemOtaPartition.Value = true;
        }

        if (Samv7FormatMcuboot.Value)
        {
            this.Comment("MCUboot Application Image OTA Update support");

            Samv7OtaPrimarySlotOffset = this.Config<Hex>("SAMV7_OTA_PRIMARY_SLOT_OFFSET")
                .Prompt("MCUboot application image primary slot offset")
                .Default(static () => RuleValue.From("0x20000"));

            Samv7OtaPrimarySlotDevpath = this.Config<string>("SAMV7_OTA_PRIMARY_SLOT_DEVPATH")
                .Prompt("Application image primary slot device path")
                .Default("/dev/ota0");

            Samv7OtaSecondarySlotOffset = this.Config<Hex>("SAMV7_OTA_SECONDARY_SLOT_OFFSET")
                .Prompt("MCUboot application image secondary slot offset")
                .Default(static () => RuleValue.From("0x48000"), when: static () => Symbols.Samv7MemFlash512.Value)
                .Default(static () => RuleValue.From("0x80000"), when: static () => Symbols.Samv7MemFlash1024.Value)
                .Default(static () => RuleValue.From("0x100000"), when: static () => Symbols.Samv7MemFlash2048.Value);

            Samv7OtaSecondarySlotDevpath = this.Config<string>("SAMV7_OTA_SECONDARY_SLOT_DEVPATH")
                .Prompt("Application image secondary slot device path")
                .Default("/dev/ota1");

            Samv7OtaSlotSize = this.Config<Hex>("SAMV7_OTA_SLOT_SIZE")
                .Prompt("MCUboot application image slot size (in bytes)")
                .Default(static () => RuleValue.From("0x28000"), when: static () => Symbols.Samv7MemFlash512.Value)
                .Default(static () => RuleValue.From("0x60000"), when: static () => Symbols.Samv7MemFlash1024.Value)
                .Default(static () => RuleValue.From("0xe0000"), when: static () => Symbols.Samv7MemFlash2048.Value);

            Samv7OtaScratchOffset = this.Config<Hex>("SAMV7_OTA_SCRATCH_OFFSET")
                .Prompt("MCUboot scratch partition offset")
                .Default(static () => RuleValue.From("0x70000"), when: static () => Symbols.Samv7MemFlash512.Value)
                .Default(static () => RuleValue.From("0xe0000"), when: static () => Symbols.Samv7MemFlash1024.Value)
                .Default(static () => RuleValue.From("0x1e0000"), when: static () => Symbols.Samv7MemFlash2048.Value);

            Samv7OtaScratchDevpath = this.Config<string>("SAMV7_OTA_SCRATCH_DEVPATH")
                .Prompt("Scratch partition device path")
                .Default("/dev/otascratch");

            Samv7OtaScratchSize = this.Config<Hex>("SAMV7_OTA_SCRATCH_SIZE")
                .Prompt("MCUboot scratch partition size (in bytes)")
                .Default(static () => RuleValue.From("0x10000"), when: static () => Symbols.Samv7MemFlash512.Value)
                .Default(static () => RuleValue.From("0x20000"));
        }
    }
}
