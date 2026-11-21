using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Esp32p4;

internal sealed class Esp32p4Menu : Menu
{
    public enum Esp32p4RevMin { Value0, Value1, Value100, Value300, Value301 }
    public Config<bool> Esp32p4SelectsRevLessV3 { get; private set; } = null!;
    public Choice<Esp32p4RevMin> SelectedEsp32p4RevMin { get; private set; } = null!;
    public Config<int> Esp32p4RevMinFull { get; private set; } = null!;
    public Config<int> EspRevMinFull { get; private set; } = null!;
    public Config<int> Esp32p4RevMaxFull { get; private set; } = null!;
    public Config<int> EspRevMaxFull { get; private set; } = null!;
    public Config<int> EspEfuseBlockRevMinFull { get; private set; } = null!;
    public Config<int> EspEfuseBlockRevMaxFull { get; private set; } = null!;
    public Esp32p4CacheConfigMenu CacheConfig { get; private set; } = null!;
    public Config<bool> P4Rev3MspiCrashAfterPowerUpWorkaround { get; private set; } = null!;
    public Config<Hex> P4Rev3MspiWorkaroundSize { get; private set; } = null!;

    internal Esp32p4Menu()
    {
        if (Symbols.ArchChipEsp32p4.Value)
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Common.Espressif.EspressifMenu>();

            Esp32p4SelectsRevLessV3 = this.Config<bool>("ESP32P4_SELECTS_REV_LESS_V3")
                .Prompt("Select ESP32-P4 revisions <3.0 (No >=3.x Support)")
                .Default(false)
                .Help("Select this option to support ESP32-P4 revisions 0.x and 1.x.\nRevisions higher than 3.0 (included) and revisions less than 3.0\nhave huge hardware difference.\nRevisions higher than 3.0 (included) is not compatible with 0.x and 1.x.");

            SelectedEsp32p4RevMin = this.Choice<Esp32p4RevMin>("ESP32P4_REV_MIN", choice =>
            {
                choice.Prompt("Minimum Supported ESP32-P4 Revision");
                choice.Default(Esp32p4RevMin.Value301);
                choice.Help("Required minimum chip revision. ESP-IDF will check for it and\nreject to boot if the chip revision fails the check.\nThis ensures the chip used will have some modifications (features, or bugfixes).\n\nThe complied binary will only support chips above this revision,\nthis will also help to reduce binary size.");

                if (Esp32p4SelectsRevLessV3.Value)
                {
                    choice.Option(Esp32p4RevMin.Value0, "ESP32P4_REV_MIN_0", "Rev v0.0");
                }

                if (Esp32p4SelectsRevLessV3.Value)
                {
                    choice.Option(Esp32p4RevMin.Value1, "ESP32P4_REV_MIN_1", "Rev v0.1");
                }

                if (Esp32p4SelectsRevLessV3.Value)
                {
                    choice.Option(Esp32p4RevMin.Value100, "ESP32P4_REV_MIN_100", "Rev v1.0");
                }

                if (!Esp32p4SelectsRevLessV3.Value)
                {
                    choice.Option(Esp32p4RevMin.Value300, "ESP32P4_REV_MIN_300", "Rev v3.0");
                }

                if (!Esp32p4SelectsRevLessV3.Value)
                {
                    choice.Option(Esp32p4RevMin.Value301, "ESP32P4_REV_MIN_301", "Rev v3.1");
                }
            });

            Esp32p4RevMinFull = this.Config<int>("ESP32P4_REV_MIN_FULL")
                .Default(0, when: () => SelectedEsp32p4RevMin.Is(Esp32p4RevMin.Value0))
                .Default(1, when: () => SelectedEsp32p4RevMin.Is(Esp32p4RevMin.Value1))
                .Default(100, when: () => SelectedEsp32p4RevMin.Is(Esp32p4RevMin.Value100))
                .Default(300, when: () => SelectedEsp32p4RevMin.Is(Esp32p4RevMin.Value300))
                .Default(301, when: () => SelectedEsp32p4RevMin.Is(Esp32p4RevMin.Value301));

            EspRevMinFull = this.Config<int>("ESP_REV_MIN_FULL")
                .Default(static () => Symbols.Esp32p4RevMinFull.Raw);

            Esp32p4RevMaxFull = this.Config<int>("ESP32P4_REV_MAX_FULL")
                .Default(399, when: () => !Esp32p4SelectsRevLessV3.Value)
                .Default(199, when: () => Esp32p4SelectsRevLessV3.Value);

            EspRevMaxFull = this.Config<int>("ESP_REV_MAX_FULL")
                .Default(static () => Symbols.Esp32p4RevMaxFull.Raw);

            EspEfuseBlockRevMinFull = this.Config<int>("ESP_EFUSE_BLOCK_REV_MIN_FULL")
                .Prompt("Minimum Supported ESP32-P4 eFuse Block Revision")
                .Default(0)
                .Help("Required minimum eFuse Block revision. ESP-IDF will check it at the 2nd bootloader stage\nwhether the current image can work correctly for this eFuse Block revision.\nSo that to avoid running an incompatible image on a SoC that contains breaking change in the eFuse Block.\nIf you want to update this value to run the image that not compatible with the current eFuse Block revision,\nplease contact to Espressif's business team for details:\nhttps://www.espressif.com.cn/en/contact-us/sales-questions");

            EspEfuseBlockRevMaxFull = this.Config<int>("ESP_EFUSE_BLOCK_REV_MAX_FULL")
                .Default(199);

            this.Comment("Maximum Supported ESP32-P4 eFuse Block Revision (eFuse Block Rev v0.99)");

            CacheConfig = this.Add(new Esp32p4CacheConfigMenu());
        }

        P4Rev3MspiCrashAfterPowerUpWorkaround = this.Config<bool>("P4_REV3_MSPI_CRASH_AFTER_POWER_UP_WORKAROUND")
            .Default(true, when: () => SelectedEsp32p4RevMin.Is(Esp32p4RevMin.Value300));

        P4Rev3MspiWorkaroundSize = this.Config<Hex>("P4_REV3_MSPI_WORKAROUND_SIZE")
            .Default(static () => RuleValue.From("0x100"), when: () => SelectedEsp32p4RevMin.Is(Esp32p4RevMin.Value300))
            .Default(static () => RuleValue.From("0"));
    }
}

internal sealed class Esp32p4CacheConfigMenu : Menu
{
    public enum EspressifCacheL2CacheSizeSelect { Value128kb, Value256kb, Value512kb }
    public enum EspressifCacheL2CacheLineSizeSelect { Value64b, Value128b }
    public Choice<EspressifCacheL2CacheSizeSelect> SelectedEspressifCacheL2CacheSizeSelect { get; private set; } = null!;
    public Config<Hex> EspressifCacheL2CacheSize { get; private set; } = null!;
    public Choice<EspressifCacheL2CacheLineSizeSelect> SelectedEspressifCacheL2CacheLineSizeSelect { get; private set; } = null!;
    public Config<int> EspressifCacheL2CacheLineSize { get; private set; } = null!;
    public Config<int> EspressifCacheL1CacheLineSize { get; private set; } = null!;

    internal Esp32p4CacheConfigMenu() : base("Cache config")
    {
        SelectedEspressifCacheL2CacheSizeSelect = this.Choice<EspressifCacheL2CacheSizeSelect>("ESPRESSIF_CACHE_L2_CACHE_SIZE_SELECT", choice =>
        {
            choice.Prompt("L2 cache size");
            choice.Default(EspressifCacheL2CacheSizeSelect.Value256kb);
            choice.Help("L2 cache size to be set on application startup.");

            choice.Option(EspressifCacheL2CacheSizeSelect.Value128kb, "ESPRESSIF_CACHE_L2_CACHE_128KB", "128KB");

            choice.Option(EspressifCacheL2CacheSizeSelect.Value256kb, "ESPRESSIF_CACHE_L2_CACHE_256KB", "256KB");

            choice.Option(EspressifCacheL2CacheSizeSelect.Value512kb, "ESPRESSIF_CACHE_L2_CACHE_512KB", "512KB");
        });

        EspressifCacheL2CacheSize = this.Config<Hex>("ESPRESSIF_CACHE_L2_CACHE_SIZE")
            .Default(static () => RuleValue.From("0x20000"), when: () => SelectedEspressifCacheL2CacheSizeSelect.Is(EspressifCacheL2CacheSizeSelect.Value128kb))
            .Default(static () => RuleValue.From("0x40000"), when: () => SelectedEspressifCacheL2CacheSizeSelect.Is(EspressifCacheL2CacheSizeSelect.Value256kb))
            .Default(static () => RuleValue.From("0x80000"), when: () => SelectedEspressifCacheL2CacheSizeSelect.Is(EspressifCacheL2CacheSizeSelect.Value512kb));

        SelectedEspressifCacheL2CacheLineSizeSelect = this.Choice<EspressifCacheL2CacheLineSizeSelect>("ESPRESSIF_CACHE_L2_CACHE_LINE_SIZE_SELECT", choice =>
        {
            choice.Prompt("L2 cache line size");
            choice.Default(EspressifCacheL2CacheLineSizeSelect.Value64b, when: () => SelectedEspressifCacheL2CacheSizeSelect.Is(EspressifCacheL2CacheSizeSelect.Value128kb));
            choice.Default(EspressifCacheL2CacheLineSizeSelect.Value64b, when: () => SelectedEspressifCacheL2CacheSizeSelect.Is(EspressifCacheL2CacheSizeSelect.Value256kb));
            choice.Default(EspressifCacheL2CacheLineSizeSelect.Value128b, when: () => SelectedEspressifCacheL2CacheSizeSelect.Is(EspressifCacheL2CacheSizeSelect.Value512kb));
            choice.Help("L2 cache line size to be set on application startup.");

            if (SelectedEspressifCacheL2CacheSizeSelect.Is(EspressifCacheL2CacheSizeSelect.Value128kb) || SelectedEspressifCacheL2CacheSizeSelect.Is(EspressifCacheL2CacheSizeSelect.Value256kb))
            {
                choice.Option(EspressifCacheL2CacheLineSizeSelect.Value64b, "ESPRESSIF_CACHE_L2_CACHE_LINE_64B", "64 Bytes");
            }

            choice.Option(EspressifCacheL2CacheLineSizeSelect.Value128b, "ESPRESSIF_CACHE_L2_CACHE_LINE_128B", "128 Bytes");
        });

        EspressifCacheL2CacheLineSize = this.Config<int>("ESPRESSIF_CACHE_L2_CACHE_LINE_SIZE")
            .Default(64, when: () => SelectedEspressifCacheL2CacheLineSizeSelect.Is(EspressifCacheL2CacheLineSizeSelect.Value64b))
            .Default(128, when: () => SelectedEspressifCacheL2CacheLineSizeSelect.Is(EspressifCacheL2CacheLineSizeSelect.Value128b));

        EspressifCacheL1CacheLineSize = this.Config<int>("ESPRESSIF_CACHE_L1_CACHE_LINE_SIZE")
            .Default(64);
    }
}
