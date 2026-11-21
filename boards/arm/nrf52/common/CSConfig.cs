using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Nrf52.Common;

internal sealed class CommonMenu : Menu
{
    public Config<bool> Nrf52HaveOtaPartition { get; private set; } = null!;
    public CommonApplicationImageConfigurationMenu ApplicationImageConfiguration { get; private set; } = null!;

    internal CommonMenu()
    {
        Nrf52HaveOtaPartition = this.Config<bool>("NRF52_HAVE_OTA_PARTITION")
            .Default(false);

        ApplicationImageConfiguration = this.Add(new CommonApplicationImageConfigurationMenu());
    }
}

internal sealed class CommonApplicationImageConfigurationMenu : Menu
{
    public enum ApplicationImageFormat { Legacy, Mcuboot }
    public Choice<ApplicationImageFormat> SelectedApplicationImageFormat { get; private set; } = null!;
    public Config<bool> Nrf52ProgmemOtaPartition { get; private set; } = null!;
    public Config<bool> Nrf52McubootHaveScrach { get; private set; } = null!;
    public Config<Hex> Nrf52McubootHeaderSize { get; private set; } = null!;
    public Config<string> Nrf52OtaPrimarySlotDevpath { get; private set; } = null!;
    public Config<string> Nrf52OtaSecondarySlotDevpath { get; private set; } = null!;
    public Config<Hex> Nrf52OtaPrimarySlotOffset { get; private set; } = null!;
    public Config<Hex> Nrf52OtaSecondarySlotOffset { get; private set; } = null!;
    public Config<Hex> Nrf52OtaSlotSize { get; private set; } = null!;
    public Config<string> Nrf52OtaScratchDevpath { get; private set; } = null!;
    public Config<Hex> Nrf52OtaScratchOffset { get; private set; } = null!;
    public Config<Hex> Nrf52OtaScratchSize { get; private set; } = null!;

    internal CommonApplicationImageConfigurationMenu() : base("Application Image Configuration")
    {
        SelectedApplicationImageFormat = this.Choice<ApplicationImageFormat>(choice =>
        {
            choice.Prompt("Application Image Format");
            choice.Default(ApplicationImageFormat.Legacy);

            choice.Option(ApplicationImageFormat.Legacy, "NRF52_APP_FORMAT_LEGACY", "Legacy format")
                .Help("This is the legacy application image format.");

            choice.Option(ApplicationImageFormat.Mcuboot, "NRF52_APP_FORMAT_MCUBOOT", "MCUboot-bootable format")
                .Help("The MCUboot support of loading the firmware images.");
            if (choice.Is(ApplicationImageFormat.Mcuboot))
            {
                Symbols.Nrf52HaveOtaPartition.Value = true;
            }
        });

        if (Symbols.Nrf52HaveOtaPartition.Value)
        {
            Nrf52ProgmemOtaPartition = this.Config<bool>("NRF52_PROGMEM_OTA_PARTITION")
                .Prompt("MTD driver")
                .Default(false)
                .Help("Initialize an MTD driver for the Flash, which will\nadd an entry at /dev for application access from userspace.");
            if (Symbols.Nrf52ProgmemOtaPartition.Value)
            {
                Symbols.Bch.Value = true;
                Symbols.Mtd.Value = true;
                Symbols.MtdByteWrite.Value = true;
                Symbols.MtdPartition.Value = true;
                Symbols.MtdProgmem.Value = true;
                Symbols.Nrf52Progmem.Value = true;
            }
        }

        if (Nrf52ProgmemOtaPartition.Value)
        {
            Nrf52McubootHaveScrach = this.Config<bool>("NRF52_MCUBOOT_HAVE_SCRACH")
                .Prompt("Scratch partition support")
                .Default(false);

            if (SelectedApplicationImageFormat.Is(ApplicationImageFormat.Mcuboot))
            {
                Nrf52McubootHeaderSize = this.Config<Hex>("NRF52_MCUBOOT_HEADER_SIZE")
                    .Default(static () => RuleValue.From("0x200"));
            }

            Nrf52OtaPrimarySlotDevpath = this.Config<string>("NRF52_OTA_PRIMARY_SLOT_DEVPATH")
                .Prompt("Application image primary slot device path")
                .Default("/dev/ota0");

            Nrf52OtaSecondarySlotDevpath = this.Config<string>("NRF52_OTA_SECONDARY_SLOT_DEVPATH")
                .Prompt("Application image secondary slot device path")
                .Default("/dev/ota1");

            Nrf52OtaPrimarySlotOffset = this.Config<Hex>("NRF52_OTA_PRIMARY_SLOT_OFFSET")
                .Prompt("MCUboot application image primary slot offset")
                .Default(static () => RuleValue.From("0x10000"));

            Nrf52OtaSecondarySlotOffset = this.Config<Hex>("NRF52_OTA_SECONDARY_SLOT_OFFSET")
                .Prompt("MCUboot application image secondary slot offset")
                .Default(static () => RuleValue.From("0x40000"));

            Nrf52OtaSlotSize = this.Config<Hex>("NRF52_OTA_SLOT_SIZE")
                .Prompt("MCUboot application image slot size (in bytes)")
                .Default(static () => RuleValue.From("0x30000"));

            if (Nrf52McubootHaveScrach.Value)
            {
                Nrf52OtaScratchDevpath = this.Config<string>("NRF52_OTA_SCRATCH_DEVPATH")
                    .Prompt("Scratch partition device path")
                    .Default("/dev/otascratch");

                Nrf52OtaScratchOffset = this.Config<Hex>("NRF52_OTA_SCRATCH_OFFSET")
                    .Prompt("MCUboot scratch partition offset")
                    .Default(static () => RuleValue.From("0x70000"));

                Nrf52OtaScratchSize = this.Config<Hex>("NRF52_OTA_SCRATCH_SIZE")
                    .Prompt("MCUboot scratch partition size (in bytes)")
                    .Default(static () => RuleValue.From("0x10000"));
            }
        }
    }
}
