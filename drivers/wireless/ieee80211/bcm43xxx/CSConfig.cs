using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Wireless.Ieee80211.Bcm43xxx;

internal sealed class Bcm43xxxMenu : Menu
{
    public Config<bool> Ieee80211BroadcomFullmac { get; private set; } = null!;
    public Config<bool> Ieee80211BroadcomHaveClm { get; private set; } = null!;
    public Config<bool> Ieee80211BroadcomBcm4301x { get; private set; } = null!;
    public Config<bool> Ieee80211BroadcomBcm43362 { get; private set; } = null!;
    public Config<bool> Ieee80211BroadcomBcm43438 { get; private set; } = null!;
    public Config<bool> Ieee80211BroadcomBcm43455 { get; private set; } = null!;
    public Config<bool> Ieee80211InfineonCyw43439 { get; private set; } = null!;
    public Config<bool> Ieee80211BroadcomFwfiles { get; private set; } = null!;
    public Config<string> Ieee80211BroadcomFwfilename { get; private set; } = null!;
    public Config<string> Ieee80211BroadcomNvfilename { get; private set; } = null!;
    public Config<string> Ieee80211BroadcomFwclmname { get; private set; } = null!;
    public Config<bool> Ieee80211BroadcomFullmacSdio { get; private set; } = null!;
    public Config<bool> Ieee80211BroadcomFullmacGspi { get; private set; } = null!;
    public Config<int> Ieee80211BroadcomFullmacGspiMaxFrame { get; private set; } = null!;
    public Config<int> Ieee80211BroadcomSchedPriority { get; private set; } = null!;
    public Config<int> Ieee80211BroadcomScanResultEntries { get; private set; } = null!;
    public Config<bool> Ieee80211BroadcomPtaPriority { get; private set; } = null!;
    public Config<bool> Ieee80211BroadcomLowpower { get; private set; } = null!;
    public Config<string> Ieee80211BroadcomDefaultCountry { get; private set; } = null!;
    public Config<int> Ieee80211BroadcomLpDtimTimeout { get; private set; } = null!;
    public Config<int> Ieee80211BroadcomLpDtimInterval { get; private set; } = null!;
    public Config<int> Ieee80211BroadcomLpIfdownTimeout { get; private set; } = null!;
    public Config<int> Ieee80211BroadcomNinterfaces { get; private set; } = null!;
    public Config<int> Ieee80211BroadcomDmabufAlignment { get; private set; } = null!;
    public Config<int> Ieee80211BroadcomFramePoolSize { get; private set; } = null!;
    public Config<bool> Ieee80211BroadcomSdioEhsMode { get; private set; } = null!;

    internal Bcm43xxxMenu()
    {
        Ieee80211BroadcomFullmac = this.Config<bool>("IEEE80211_BROADCOM_FULLMAC")
            .Default(false);

        Ieee80211BroadcomHaveClm = this.Config<bool>("IEEE80211_BROADCOM_HAVE_CLM")
            .Default(false);

        if (Ieee80211BroadcomFullmac.Value)
        {
            Ieee80211BroadcomBcm4301x = this.Config<bool>("IEEE80211_BROADCOM_BCM4301X")
                .Prompt("Broadcom 4301x chip support")
                .Default(false);
            if (Symbols.Ieee80211BroadcomBcm4301x.Value)
            {
                Symbols.Ieee80211BroadcomHaveClm.Value = true;
            }
        }

        if (Ieee80211BroadcomFullmac.Value)
        {
            Ieee80211BroadcomBcm43362 = this.Config<bool>("IEEE80211_BROADCOM_BCM43362")
                .Prompt("Broadcom 43362 chip support")
                .Default(false);
        }

        if (Ieee80211BroadcomFullmac.Value)
        {
            Ieee80211BroadcomBcm43438 = this.Config<bool>("IEEE80211_BROADCOM_BCM43438")
                .Prompt("Broadcom 43438 chip support")
                .Default(false);
            if (Symbols.Ieee80211BroadcomBcm43438.Value)
            {
                Symbols.Ieee80211BroadcomHaveClm.Value = true;
            }
        }

        if (Ieee80211BroadcomFullmac.Value)
        {
            Ieee80211BroadcomBcm43455 = this.Config<bool>("IEEE80211_BROADCOM_BCM43455")
                .Prompt("Broadcom 43455 chip support")
                .Default(false);
            if (Symbols.Ieee80211BroadcomBcm43455.Value)
            {
                Symbols.Ieee80211BroadcomHaveClm.Value = true;
            }
        }

        if (Ieee80211BroadcomFullmac.Value)
        {
            Ieee80211InfineonCyw43439 = this.Config<bool>("IEEE80211_INFINEON_CYW43439")
                .Prompt("Infineon 43439 chip support")
                .Default(false);
            if (Symbols.Ieee80211InfineonCyw43439.Value)
            {
                Symbols.Ieee80211BroadcomHaveClm.Value = true;
            }
        }

        if (Ieee80211BroadcomBcm4301x.Value || Ieee80211BroadcomBcm43362.Value || Ieee80211BroadcomBcm43438.Value || Ieee80211BroadcomBcm43455.Value)
        {
            Ieee80211BroadcomFwfiles = this.Config<bool>("IEEE80211_BROADCOM_FWFILES")
                .Prompt("Firmware files")
                .Default(true)
                .Help("By default, firmware and CLM files are provided in memory.\nThis selection enables an option to load the firmware and CLM\nfiles from a mounted file system.\n\nA snapshot of file for the BCM43362 are available in the tools\nrepository:  https://bitbucket.org/nuttx/tools/src/master/bcm43438/\n\nThe latest files from Cypress are available in the Linux kernel:\nhttps://git.kernel.org/pub/scm/linux/kernel/git/firmware/linux-firmware.git/tree/brcm\nThe 43438 is a variant of the 43430 and will even identify itself as\nsuch.  The calibration file used in the past is called:\nbrcmfmac43430-sdio.AP6212.txt. The firmware is brcmfmac43430-sdio.bin\n\nIf not defined, then your board support logic will have to\nto provide the firmware files (and CLM files for the CBM43438)\nin board/src directory.  For the BCM43362, the following would\nneed to be provided:\n\n  const uint8_t bcm43362_firmware_image[];\n  const unsigned int bcm43362_firmware_image_len;\n\nFor the BCM43438, the following would need to be provided.\n\n  const uint8_t ap6212_firmware_image[];\n  const unsigned int ap6212_firmware_len;\n\n  const uint8_t ap6212_clm_blob[];\n  const unsigned int ap6212_clm_blob_len;\n\nNVRAM files are currently only supported from memory.  The following\nmust be provided all configurations.  For the BCM43362:\n\n  const char bcm43362_nvram_image[];\n  const unsigned int bcm43362_nvram_image_len;\n\nAnd for the BCM43438:\n\n  const char ap6212_nvram_image[];\n  const unsigned int ap6212_nvram_image_len;");
        }

        if (Ieee80211BroadcomFwfiles.Value)
        {
            Ieee80211BroadcomFwfilename = this.Config<string>("IEEE80211_BROADCOM_FWFILENAME")
                .Prompt("Firmware file")
                .Default("/mnt/sdcard/firmware.bin")
                .Help("If firmware files are provided on a file system, then this option\nprovides the full path to the file on a mounted file system where\nthe firmware can be found.");
        }

        if (Ieee80211BroadcomFwfiles.Value)
        {
            Ieee80211BroadcomNvfilename = this.Config<string>("IEEE80211_BROADCOM_NVFILENAME")
                .Prompt("Firmware file")
                .Default("/mnt/sdcard/nvram.bin")
                .Help("If firmware files are provided on a file system, then this option\nprovides the full path to the file on a mounted file system where\nthe firmware can be found.");
        }

        if (Ieee80211BroadcomFwfiles.Value && Ieee80211BroadcomHaveClm.Value)
        {
            Ieee80211BroadcomFwclmname = this.Config<string>("IEEE80211_BROADCOM_FWCLMNAME")
                .Prompt("CLM file")
                .Default("/mnt/sdcard/blob.bin")
                .Help("If firmware files are provided on a file system, then this option\nprovides the full path to the file on a mounted file system where\nthe CLM blob can be found.");
        }

        if (Symbols.ArchHaveSdio.Value)
        {
            Ieee80211BroadcomFullmacSdio = this.Config<bool>("IEEE80211_BROADCOM_FULLMAC_SDIO")
                .Prompt("Broadcom FullMAC driver on SDIO bus")
                .Default(false)
                .Help("This selection enables support for broadcom\nFullMAC-compliant devices using SDIO bus.");
            if (Symbols.Ieee80211BroadcomFullmacSdio.Value)
            {
                Symbols.Ieee80211BroadcomFullmac.Value = true;
            }
        }

        Ieee80211BroadcomFullmacGspi = this.Config<bool>("IEEE80211_BROADCOM_FULLMAC_GSPI")
            .Prompt("Broadcom FullMAC driver on gSPI bus")
            .Default(false)
            .Help("This selection enables support for broadcom\nFullMAC-compliant devices using gSPI bus.");
        if (Symbols.Ieee80211BroadcomFullmacGspi.Value)
        {
            Symbols.Ieee80211BroadcomFullmac.Value = true;
        }

        if (Ieee80211BroadcomFullmacGspi.Value)
        {
            Ieee80211BroadcomFullmacGspiMaxFrame = this.Config<int>("IEEE80211_BROADCOM_FULLMAC_GSPI_MAX_FRAME")
                .Prompt("Broadcom FullMAC driver on gSPI bus")
                .Default(2048)
                .Help("This is the maximum frame size for data transfers\nwith the chip.");
        }

        if (Ieee80211BroadcomFullmac.Value)
        {
            Ieee80211BroadcomSchedPriority = this.Config<int>("IEEE80211_BROADCOM_SCHED_PRIORITY")
                .Prompt("Broadcom BCMF daemon thread schedule priority")
                .Default(static () => Symbols.SchedHpworkpriority.Raw, when: static () => Symbols.SchedHpwork.Value)
                .Default(255)
                .Help("This parameter should be set the bcmf daemon thread\nschedule priority");
        }

        if (Ieee80211BroadcomFullmac.Value)
        {
            Ieee80211BroadcomScanResultEntries = this.Config<int>("IEEE80211_BROADCOM_SCAN_RESULT_ENTRIES")
                .Prompt("Broadcom BCMF escan result entries")
                .Default(10)
                .Help("This parameter should be set the bcmf escan result buffer entries");
        }

        Ieee80211BroadcomPtaPriority = this.Config<bool>("IEEE80211_BROADCOM_PTA_PRIORITY")
            .Prompt("Broadcom BCMF Packet Traffic Arbitration priority")
            .Default(false)
            .Help("This parameter should be enable the bcmf PTA priority feature");

        if (Ieee80211BroadcomFullmac.Value)
        {
            Ieee80211BroadcomLowpower = this.Config<bool>("IEEE80211_BROADCOM_LOWPOWER")
                .Prompt("Broadcom BCMF lower power")
                .Default(false)
                .Help("This parameter should be enable the bcmf lower power mode");
        }

        if (Ieee80211BroadcomFullmac.Value)
        {
            Ieee80211BroadcomDefaultCountry = this.Config<string>("IEEE80211_BROADCOM_DEFAULT_COUNTRY")
                .Prompt("Broadcom BCMF default country code")
                .Default("")
                .Help("This parameter should be set the default country code");
        }

        if (Ieee80211BroadcomLowpower.Value)
        {
            Ieee80211BroadcomLpDtimTimeout = this.Config<int>("IEEE80211_BROADCOM_LP_DTIM_TIMEOUT")
                .Prompt("Broadcom BCMF lower power timeout(second)")
                .Default(10)
                .Help("This parameter should be enable the bcmf lower power timeout");

            Ieee80211BroadcomLpDtimInterval = this.Config<int>("IEEE80211_BROADCOM_LP_DTIM_INTERVAL")
                .Prompt("Broadcom BCMF listen interval dtim(millisecond)")
                .Default(500)
                .Help("This parameter should be set the listen interval dtim in milliseconds");

            Ieee80211BroadcomLpIfdownTimeout = this.Config<int>("IEEE80211_BROADCOM_LP_IFDOWN_TIMEOUT")
                .Prompt("Broadcom BCMF lower power if down timeout(second)")
                .Default(600)
                .Help("This parameter should be enable the bcmf lower power if down timeout");
        }

        if (Ieee80211BroadcomFullmac.Value)
        {
            if (Symbols.Experimental.Value)
            {
                Ieee80211BroadcomNinterfaces = this.Config<int>("IEEE80211_BROADCOM_NINTERFACES")
                    .Prompt("Number of Broadcom FullMAC interfaces")
                    .Default(1);
            }

            Ieee80211BroadcomDmabufAlignment = this.Config<int>("IEEE80211_BROADCOM_DMABUF_ALIGNMENT")
                .Prompt("DMA buffer address alignment boundary")
                .Default(4)
                .Range(static () => RuleValue.From("4"), static () => RuleValue.From("64"))
                .Help("This parameter should be set depending on\nthe used SOC DMA configuration.");

            Ieee80211BroadcomFramePoolSize = this.Config<int>("IEEE80211_BROADCOM_FRAME_POOL_SIZE")
                .Prompt("SDPCM frame pool size")
                .Default(8)
                .Help("This parameter sets the size of the shared SDPCM frame pool\nused for both RX and TX transfers.");

            Ieee80211BroadcomSdioEhsMode = this.Config<bool>("IEEE80211_BROADCOM_SDIO_EHS_MODE")
                .Prompt("High-Speed Mode over SDIO")
                .Default(false)
                .Help("This selection enables High-Speed timing mode\nwith a clock rate up to 50MHz.");
        }
    }
}
