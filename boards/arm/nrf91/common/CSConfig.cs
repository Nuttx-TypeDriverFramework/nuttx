using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Nrf91.Common;

internal sealed class CommonMenu : Menu
{
    public Config<bool> Nrf91HaveOtaPartition { get; private set; } = null!;
    public CommonApplicationImageConfigurationMenu ApplicationImageConfiguration { get; private set; } = null!;

    internal CommonMenu()
    {
        Nrf91HaveOtaPartition = this.Config<bool>("NRF91_HAVE_OTA_PARTITION")
            .Default(false);

        ApplicationImageConfiguration = this.Add(new CommonApplicationImageConfigurationMenu());
    }
}

internal sealed class CommonApplicationImageConfigurationMenu : Menu
{
    public enum ApplicationImageFormat { Legacy, Mcuboot }
    public Choice<ApplicationImageFormat> SelectedApplicationImageFormat { get; private set; } = null!;
    public Config<bool> Nrf91NonsecureBoot { get; private set; } = null!;
    public Config<bool> Nrf91ProgmemOtaPartition { get; private set; } = null!;
    public Config<bool> Nrf91McubootHaveScrach { get; private set; } = null!;
    public Config<Hex> Nrf91McubootHeaderSize { get; private set; } = null!;
    public Config<string> Nrf91OtaPrimarySlotDevpath { get; private set; } = null!;
    public Config<string> Nrf91OtaSecondarySlotDevpath { get; private set; } = null!;
    public Config<Hex> Nrf91OtaPrimarySlotOffset { get; private set; } = null!;
    public Config<Hex> Nrf91OtaSecondarySlotOffset { get; private set; } = null!;
    public Config<Hex> Nrf91OtaSlotSize { get; private set; } = null!;
    public Config<string> Nrf91OtaScratchDevpath { get; private set; } = null!;
    public Config<Hex> Nrf91OtaScratchOffset { get; private set; } = null!;
    public Config<Hex> Nrf91OtaScratchSize { get; private set; } = null!;

    internal CommonApplicationImageConfigurationMenu() : base("Application Image Configuration")
    {
        SelectedApplicationImageFormat = this.Choice<ApplicationImageFormat>(choice =>
        {
            choice.Prompt("Application Image Format");
            choice.Default(ApplicationImageFormat.Legacy);

            choice.Option(ApplicationImageFormat.Legacy, "NRF91_APP_FORMAT_LEGACY", "Legacy format")
                .Help("This is the legacy application image format.");

            choice.Option(ApplicationImageFormat.Mcuboot, "NRF91_APP_FORMAT_MCUBOOT", "MCUboot-bootable format")
                .Help("The MCUboot support of loading the firmware images.");
            if (choice.Is(ApplicationImageFormat.Mcuboot))
            {
                Symbols.Nrf91HaveOtaPartition.Value = true;
            }
        });

        Nrf91NonsecureBoot = this.Config<bool>("NRF91_NONSECURE_BOOT")
            .Prompt("Non-secure image boot")
            .Default(false)
            .Help("Boot the application as non-secure code.");

        if (Symbols.Nrf91HaveOtaPartition.Value)
        {
            Nrf91ProgmemOtaPartition = this.Config<bool>("NRF91_PROGMEM_OTA_PARTITION")
                .Prompt("MTD driver")
                .Default(false)
                .Help("Initialize an MTD driver for the Flash, which will\nadd an entry at /dev for application access from userspace.");
            if (Symbols.Nrf91ProgmemOtaPartition.Value)
            {
                Symbols.Bch.Value = true;
                Symbols.Mtd.Value = true;
                Symbols.MtdByteWrite.Value = true;
                Symbols.MtdPartition.Value = true;
                Symbols.MtdProgmem.Value = true;
                Symbols.Nrf91Progmem.Value = true;
            }
        }

        if (Nrf91ProgmemOtaPartition.Value)
        {
            Nrf91McubootHaveScrach = this.Config<bool>("NRF91_MCUBOOT_HAVE_SCRACH")
                .Prompt("Scratch partition support")
                .Default(false);

            if (SelectedApplicationImageFormat.Is(ApplicationImageFormat.Mcuboot))
            {
                Nrf91McubootHeaderSize = this.Config<Hex>("NRF91_MCUBOOT_HEADER_SIZE")
                    .Default(static () => RuleValue.From("0x200"));
            }

            Nrf91OtaPrimarySlotDevpath = this.Config<string>("NRF91_OTA_PRIMARY_SLOT_DEVPATH")
                .Prompt("Application image primary slot device path")
                .Default("/dev/ota0");

            Nrf91OtaSecondarySlotDevpath = this.Config<string>("NRF91_OTA_SECONDARY_SLOT_DEVPATH")
                .Prompt("Application image secondary slot device path")
                .Default("/dev/ota1");

            Nrf91OtaPrimarySlotOffset = this.Config<Hex>("NRF91_OTA_PRIMARY_SLOT_OFFSET")
                .Prompt("MCUboot application image primary slot offset")
                .Default(static () => RuleValue.From("0x10000"));

            Nrf91OtaSecondarySlotOffset = this.Config<Hex>("NRF91_OTA_SECONDARY_SLOT_OFFSET")
                .Prompt("MCUboot application image secondary slot offset")
                .Default(static () => RuleValue.From("0x80000"));

            Nrf91OtaSlotSize = this.Config<Hex>("NRF91_OTA_SLOT_SIZE")
                .Prompt("MCUboot application image slot size (in bytes)")
                .Default(static () => RuleValue.From("0x70000"));

            if (Nrf91McubootHaveScrach.Value)
            {
                Nrf91OtaScratchDevpath = this.Config<string>("NRF91_OTA_SCRATCH_DEVPATH")
                    .Prompt("Scratch partition device path")
                    .Default("/dev/otascratch");

                Nrf91OtaScratchOffset = this.Config<Hex>("NRF91_OTA_SCRATCH_OFFSET")
                    .Prompt("MCUboot scratch partition offset")
                    .Default(static () => RuleValue.From("0xf0000"));

                Nrf91OtaScratchSize = this.Config<Hex>("NRF91_OTA_SCRATCH_SIZE")
                    .Prompt("MCUboot scratch partition size (in bytes)")
                    .Default(static () => RuleValue.From("0x10000"));
            }
        }
    }
}
