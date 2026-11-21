using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Nrf53.Common;

internal sealed class CommonMenu : Menu
{
    public Config<bool> Nrf53HaveOtaPartition { get; private set; } = null!;
    public CommonApplicationImageConfigurationMenu ApplicationImageConfiguration { get; private set; } = null!;

    internal CommonMenu()
    {
        Nrf53HaveOtaPartition = this.Config<bool>("NRF53_HAVE_OTA_PARTITION")
            .Default(false);

        ApplicationImageConfiguration = this.Add(new CommonApplicationImageConfigurationMenu());
    }
}

internal sealed class CommonApplicationImageConfigurationMenu : Menu
{
    public enum ApplicationImageFormat { Legacy, Mcuboot }
    public Choice<ApplicationImageFormat> SelectedApplicationImageFormat { get; private set; } = null!;
    public Config<bool> Nrf53ProgmemOtaPartition { get; private set; } = null!;
    public Config<bool> Nrf53McubootHaveScrach { get; private set; } = null!;
    public Config<Hex> Nrf53McubootHeaderSize { get; private set; } = null!;
    public Config<string> Nrf53OtaPrimarySlotDevpath { get; private set; } = null!;
    public Config<string> Nrf53OtaSecondarySlotDevpath { get; private set; } = null!;
    public Config<Hex> Nrf53OtaPrimarySlotOffset { get; private set; } = null!;
    public Config<Hex> Nrf53OtaSecondarySlotOffset { get; private set; } = null!;
    public Config<Hex> Nrf53OtaSlotSize { get; private set; } = null!;
    public Config<string> Nrf53OtaScratchDevpath { get; private set; } = null!;
    public Config<Hex> Nrf53OtaScratchOffset { get; private set; } = null!;
    public Config<Hex> Nrf53OtaScratchSize { get; private set; } = null!;

    internal CommonApplicationImageConfigurationMenu() : base("Application Image Configuration")
    {
        SelectedApplicationImageFormat = this.Choice<ApplicationImageFormat>(choice =>
        {
            choice.Prompt("Application Image Format");
            choice.Default(ApplicationImageFormat.Legacy);

            choice.Option(ApplicationImageFormat.Legacy, "NRF53_APP_FORMAT_LEGACY", "Legacy format")
                .Help("This is the legacy application image format.");

            choice.Option(ApplicationImageFormat.Mcuboot, "NRF53_APP_FORMAT_MCUBOOT", "MCUboot-bootable format")
                .Help("The MCUboot support of loading the firmware images.");
            if (choice.Is(ApplicationImageFormat.Mcuboot))
            {
                Symbols.Nrf53HaveOtaPartition.Value = true;
            }
        });

        if (Symbols.Nrf53HaveOtaPartition.Value)
        {
            Nrf53ProgmemOtaPartition = this.Config<bool>("NRF53_PROGMEM_OTA_PARTITION")
                .Prompt("MTD driver")
                .Default(false)
                .Help("Initialize an MTD driver for the Flash, which will\nadd an entry at /dev for application access from userspace.");
            if (Symbols.Nrf53ProgmemOtaPartition.Value)
            {
                Symbols.Bch.Value = true;
                Symbols.Mtd.Value = true;
                Symbols.MtdByteWrite.Value = true;
                Symbols.MtdPartition.Value = true;
                Symbols.MtdProgmem.Value = true;
                Symbols.Nrf53Progmem.Value = true;
            }
        }

        if (Nrf53ProgmemOtaPartition.Value)
        {
            Nrf53McubootHaveScrach = this.Config<bool>("NRF53_MCUBOOT_HAVE_SCRACH")
                .Prompt("Scratch partition support")
                .Default(false);

            if (SelectedApplicationImageFormat.Is(ApplicationImageFormat.Mcuboot))
            {
                Nrf53McubootHeaderSize = this.Config<Hex>("NRF53_MCUBOOT_HEADER_SIZE")
                    .Default(static () => RuleValue.From("0x200"));
            }

            Nrf53OtaPrimarySlotDevpath = this.Config<string>("NRF53_OTA_PRIMARY_SLOT_DEVPATH")
                .Prompt("Application image primary slot device path")
                .Default("/dev/ota0");

            Nrf53OtaSecondarySlotDevpath = this.Config<string>("NRF53_OTA_SECONDARY_SLOT_DEVPATH")
                .Prompt("Application image secondary slot device path")
                .Default("/dev/ota1");

            Nrf53OtaPrimarySlotOffset = this.Config<Hex>("NRF53_OTA_PRIMARY_SLOT_OFFSET")
                .Prompt("MCUboot application image primary slot offset")
                .Default(static () => RuleValue.From("0x10000"));

            Nrf53OtaSecondarySlotOffset = this.Config<Hex>("NRF53_OTA_SECONDARY_SLOT_OFFSET")
                .Prompt("MCUboot application image secondary slot offset")
                .Default(static () => RuleValue.From("0x80000"));

            Nrf53OtaSlotSize = this.Config<Hex>("NRF53_OTA_SLOT_SIZE")
                .Prompt("MCUboot application image slot size (in bytes)")
                .Default(static () => RuleValue.From("0x70000"));

            if (Nrf53McubootHaveScrach.Value)
            {
                Nrf53OtaScratchDevpath = this.Config<string>("NRF53_OTA_SCRATCH_DEVPATH")
                    .Prompt("Scratch partition device path")
                    .Default("/dev/otascratch");

                Nrf53OtaScratchOffset = this.Config<Hex>("NRF53_OTA_SCRATCH_OFFSET")
                    .Prompt("MCUboot scratch partition offset")
                    .Default(static () => RuleValue.From("0xf0000"));

                Nrf53OtaScratchSize = this.Config<Hex>("NRF53_OTA_SCRATCH_SIZE")
                    .Prompt("MCUboot scratch partition size (in bytes)")
                    .Default(static () => RuleValue.From("0x10000"));
            }
        }
    }
}
