using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Xtensa.Src.Esp32s2;

internal sealed class Esp32s2SecurityMenu : Menu
{
    public enum Esp32s2SecureSignedAppsScheme { Rsa2048, Rsa3072, EcdsaP256, Ed25519 }
    public enum Esp32s2SecureFlashEncryptionMode { Development, Release }
    public enum Esp32s2SecureUartRomDlMode { DisableRomDlMode, EnableSecureRomDlMode, InsecureAllowDlMode }
    public Config<bool> Esp32s2SecureBoot { get; private set; } = null!;
    public Config<bool> Esp32s2SecureBootBuildSignedBinaries { get; private set; } = null!;
    public Config<string> Esp32s2SecureBootBootloaderSigningKey { get; private set; } = null!;
    public Choice<Esp32s2SecureSignedAppsScheme> SelectedEsp32s2SecureSignedAppsScheme { get; private set; } = null!;
    public Config<string> Esp32s2SecureBootAppSigningKey { get; private set; } = null!;
    public Config<bool> Esp32s2SecureBootInsecure { get; private set; } = null!;
    public Config<bool> Esp32s2SecureFlashEncEnabled { get; private set; } = null!;
    public Choice<Esp32s2SecureFlashEncryptionMode> SelectedEsp32s2SecureFlashEncryptionMode { get; private set; } = null!;
    public Config<bool> Esp32s2SecureFlashEncUseHostKey { get; private set; } = null!;
    public Config<string> Esp32s2SecureFlashEncHostKeyName { get; private set; } = null!;
    public Config<bool> Esp32s2SecureFlashEncFlashDeviceEncrypted { get; private set; } = null!;
    public Esp32s2SecurityPotentiallyInsecureOptionsMenu PotentiallyInsecureOptions { get; private set; } = null!;
    public Config<bool> Esp32s2SecureRomDlModeEnabled { get; private set; } = null!;
    public Choice<Esp32s2SecureUartRomDlMode> SelectedEsp32s2SecureUartRomDlMode { get; private set; } = null!;

    internal Esp32s2SecurityMenu()
    {
        this.Comment("Secure Boot");

        if (Symbols.Esp32s2AppFormatMcuboot.Value)
        {
            Esp32s2SecureBoot = this.Config<bool>("ESP32S2_SECURE_BOOT")
                .Prompt("Enable hardware Secure Boot in bootloader (READ HELP FIRST)")
                .Default(false)
                .Help("Build a bootloader which enables Secure Boot on first boot.\n\nOnce enabled, Secure Boot will not boot a modified bootloader. The bootloader will only boot an\napplication firmware image if it has a verified digital signature. There are implications for reflashing\nupdated images once Secure Boot is enabled.\n\nWhen enabling Secure Boot, JTAG and ROM BASIC Interpreter are permanently disabled by default.");
        }

        if (Esp32s2SecureBoot.Value)
        {
            if (!Symbols.Esp32s2BootloaderBuildFromSource.Raw)
            {
                this.Comment("Secure Boot support requires building the bootloader from source (ESP32S2_BOOTLOADER_BUILD_FROM_SOURCE)");
            }

            Esp32s2SecureBootBuildSignedBinaries = this.Config<bool>("ESP32S2_SECURE_BOOT_BUILD_SIGNED_BINARIES")
                .Prompt("Sign binaries during build")
                .Default(true)
                .Help("Once Secure Boot is enabled, bootloader and application images are required to be signed.\n\nIf enabled (default), these binary files are signed as part of the build process.\nThe files named in \"Bootloader private signing key\" and \"Application private signing key\" will\nbe used to sign the bootloader and application images, respectively.\n\nIf disabled, unsigned firmware images will be built.\nThey must be then signed manually using imgtool (e.g., on a remote signing server).");

            Esp32s2SecureBootBootloaderSigningKey = this.Config<string>("ESP32S2_SECURE_BOOT_BOOTLOADER_SIGNING_KEY")
                .Prompt("Bootloader private signing key")
                .Default("bootloader_signing_key.pem")
                .Help("Path to the key file used to sign the bootloader image.\n\nKey file is an RSA private key in PEM format.\n\nPath is evaluated relative to the directory indicated by the ESPSEC_KEYDIR environment\nvariable.\n\nYou can generate a new signing key by running the following command:\n$ espsecure.py generate_signing_key --version 2 bootloader_signing_key.pem\n\nSee the Secure Boot section of the ESP-IDF Programmer's Guide for this version for details.");

            SelectedEsp32s2SecureSignedAppsScheme = this.Choice<Esp32s2SecureSignedAppsScheme>("ESP32S2_SECURE_SIGNED_APPS_SCHEME", choice =>
            {
                choice.Prompt("Application image signing scheme");
                choice.Default(Esp32s2SecureSignedAppsScheme.EcdsaP256);
                choice.Help("Select the secure application signing scheme.");

                choice.Option(Esp32s2SecureSignedAppsScheme.Rsa2048, "ESP32S2_SECURE_SIGNED_APPS_SCHEME_RSA_2048", "RSA-2048");

                choice.Option(Esp32s2SecureSignedAppsScheme.Rsa3072, "ESP32S2_SECURE_SIGNED_APPS_SCHEME_RSA_3072", "RSA-3072");

                choice.Option(Esp32s2SecureSignedAppsScheme.EcdsaP256, "ESP32S2_SECURE_SIGNED_APPS_SCHEME_ECDSA_P256", "ECDSA-P256");

                choice.Option(Esp32s2SecureSignedAppsScheme.Ed25519, "ESP32S2_SECURE_SIGNED_APPS_SCHEME_ED25519", "ED25519");
            });

            Esp32s2SecureBootAppSigningKey = this.Config<string>("ESP32S2_SECURE_BOOT_APP_SIGNING_KEY")
                .Prompt("Application private signing key")
                .Default("app_signing_key.pem")
                .Help("Path to the key file used to sign NuttX application images.\n\nKey file is in PEM format and its type shall be specified by the configuration defined in\n\"Application image signing scheme\".\n\nPath is evaluated relative to the directory indicated by the ESPSEC_KEYDIR environment\nvariable.\n\nYou can generate a new signing key by running the following command:\n$ imgtool keygen --key app_signing_key.pem --type <ESP32S2_SECURE_SIGNED_APPS_SCHEME>");

            Esp32s2SecureBootInsecure = this.Config<bool>("ESP32S2_SECURE_BOOT_INSECURE")
                .Prompt("Allow potentially insecure options")
                .Default(false)
                .Help("You can disable some of the default protections offered by Secure Boot, in order to enable testing or a\ncustom combination of security features.\n\nOnly enable these options if you are very sure.\n\nRefer to the Secure Boot section of the ESP-IDF Programmer's Guide for this version before enabling.");
        }

        this.Comment("Flash Encryption");

        if (Symbols.Esp32s2AppFormatMcuboot.Value)
        {
            Esp32s2SecureFlashEncEnabled = this.Config<bool>("ESP32S2_SECURE_FLASH_ENC_ENABLED")
                .Prompt("Enable Flash Encryption on boot (READ HELP FIRST)")
                .Default(false)
                .Help("If this option is set, flash contents will be encrypted by the bootloader on first boot.\n\nNote: After first boot, the system will be permanently encrypted. Re-flashing an encrypted\nsystem is complicated and not always possible.\n\nRead https://docs.espressif.com/projects/esp-idf/en/latest/esp32s2/security/flash-encryption.html\nbefore enabling.");
            if (Symbols.Esp32s2SecureFlashEncEnabled.Value)
            {
                Symbols.EspressifEfuse.Value = true;
            }
        }

        if (Esp32s2SecureFlashEncEnabled.Value)
        {
            if (!Symbols.Esp32s2BootloaderBuildFromSource.Raw)
            {
                this.Comment("Flash Encryption support requires building the bootloader from source (ESP32S2_BOOTLOADER_BUILD_FROM_SOURCE)");
            }

            SelectedEsp32s2SecureFlashEncryptionMode = this.Choice<Esp32s2SecureFlashEncryptionMode>("ESP32S2_SECURE_FLASH_ENCRYPTION_MODE", choice =>
            {
                choice.Prompt("Enable usage mode");
                choice.Default(Esp32s2SecureFlashEncryptionMode.Development);
                choice.Help("By default, Development mode is enabled which allows ROM download mode to perform Flash Encryption\noperations (plaintext is sent to the device, and it encrypts it internally and writes ciphertext\nto flash). This mode is not secure, it's possible for an attacker to write their own chosen plaintext\nto flash.\n\nRelease mode should always be selected for production or manufacturing. Once enabled it's no longer\npossible for the device in ROM Download Mode to use the Flash Encryption hardware.\n\nRefer to the Flash Encryption section of the ESP-IDF Programmer's Guide for details:\nhttps://docs.espressif.com/projects/esp-idf/en/latest/esp32s2/security/flash-encryption.html#flash-encryption-configuration");

                choice.Option(Esp32s2SecureFlashEncryptionMode.Development, "ESP32S2_SECURE_FLASH_ENCRYPTION_MODE_DEVELOPMENT", "Development (NOT SECURE)");
                if (choice.Is(Esp32s2SecureFlashEncryptionMode.Development))
                {
                    Symbols.Esp32s2SecureFlashUartBootloaderAllowEnc.Value = true;
                }

                choice.Option(Esp32s2SecureFlashEncryptionMode.Release, "ESP32S2_SECURE_FLASH_ENCRYPTION_MODE_RELEASE", "Release");
            });

            Esp32s2SecureFlashEncUseHostKey = this.Config<bool>("ESP32S2_SECURE_FLASH_ENC_USE_HOST_KEY")
                .Prompt("Require user provided encryption key for flash encryption")
                .Default(true)
                .Help("This option enables the requirement of a host generated flash encryption key.\n\nIf not selected, a random key will be generated by the bootloader on first boot.\nIn this case, the user will not have access to the key and will be unable to reuse it.");

            if (Esp32s2SecureFlashEncUseHostKey.Value)
            {
                Esp32s2SecureFlashEncHostKeyName = this.Config<string>("ESP32S2_SECURE_FLASH_ENC_HOST_KEY_NAME")
                    .Prompt("Path to flash encryption key")
                    .Default("flash_enc_key.bin")
                    .Help("Path to the key file used to encrypt the flash.\n\nThis key is in a binary format and is generated by espsecure application.\n\nPath is evaluated relative to the NuttX root directory.\n\nYou can generate a new signing key by running the following command:\n$ espsecure.py generate_flash_encryption_key <key_name>");
            }

            if (SelectedEsp32s2SecureFlashEncryptionMode.Is(Esp32s2SecureFlashEncryptionMode.Development))
            {
                if (!Symbols.EspressifEfuseVirtual.Value)
                {
                    Esp32s2SecureFlashEncFlashDeviceEncrypted = this.Config<bool>("ESP32S2_SECURE_FLASH_ENC_FLASH_DEVICE_ENCRYPTED")
                        .Prompt("Device is already encrypted")
                        .Default(false)
                        .Help("Append --encrypt to esptool.py write_flash command.\n\nThis option is useful when the device already has a flash encryption key,\nand the user wants to simply flash a new firmware to it, using the key already present.\nIf requires that the DEVELOPMENT mode is set, it is not possible to reflash\nin RELEASE mode.");
                }
            }
        }

        PotentiallyInsecureOptions = this.Add(new Esp32s2SecurityPotentiallyInsecureOptionsMenu());

        Esp32s2SecureRomDlModeEnabled = this.Config<bool>("ESP32S2_SECURE_ROM_DL_MODE_ENABLED")
            .Default(() => !SelectedEsp32s2SecureFlashEncryptionMode.Is(Esp32s2SecureFlashEncryptionMode.Development));

        if (Esp32s2SecureBoot.Value || Esp32s2SecureFlashEncEnabled.Value)
        {
            SelectedEsp32s2SecureUartRomDlMode = this.Choice<Esp32s2SecureUartRomDlMode>("ESP32S2_SECURE_UART_ROM_DL_MODE", choice =>
            {
                choice.Prompt("UART ROM download mode");
                choice.Default(Esp32s2SecureUartRomDlMode.EnableSecureRomDlMode, when: () => Esp32s2SecureRomDlModeEnabled.Value);
                choice.Default(Esp32s2SecureUartRomDlMode.InsecureAllowDlMode);

                choice.Option(Esp32s2SecureUartRomDlMode.DisableRomDlMode, "ESP32S2_SECURE_DISABLE_ROM_DL_MODE", "Permanently disabled (recommended)")
                    .Help("If set, during startup the app will burn an eFuse bit to permanently disable the UART ROM\nDownload Mode. This prevents any future use of esptool.py, espefuse.py and similar tools.\n\nOnce disabled, if the SoC is booted with strapping pins set for ROM Download Mode\nthen an error is printed instead.\n\nIt is recommended to enable this option in any production application where Flash\nEncryption and/or Secure Boot is enabled and access to Download Mode is not required.\n\nIt is also possible to permanently disable Download Mode by calling\nesp_efuse_disable_rom_download_mode() at runtime.");

                choice.Option(Esp32s2SecureUartRomDlMode.EnableSecureRomDlMode, "ESP32S2_SECURE_ENABLE_SECURE_ROM_DL_MODE", "Permanently switch to Secure mode (recommended)")
                    .Help("If set, during startup the app will burn an eFuse bit to permanently switch the UART ROM\nDownload Mode into a separate Secure Download mode. This option can only work if\nDownload Mode is not already disabled by eFuse.\n\nSecure Download mode limits the use of Download Mode functions to simple flash read,\nwrite and erase operations, plus a command to return a summary of currently enabled\nsecurity features.\n\nSecure Download mode is not compatible with the esptool.py flasher stub feature,\nespefuse.py, read/writing memory or registers, encrypted download, or any other\nfeatures that interact with unsupported Download Mode commands.\n\nSecure Download mode should be enabled in any application where Flash Encryption\nand/or Secure Boot is enabled. Disabling this option does not immediately cancel\nthe benefits of the security features, but it increases the potential \"attack\nsurface\" for an attacker to try and bypass them with a successful physical attack.\n\nIt is also possible to enable secure download mode at runtime by calling\nesp_efuse_enable_rom_secure_download_mode()");
                if (choice.Is(Esp32s2SecureUartRomDlMode.EnableSecureRomDlMode))
                {
                    Symbols.Esp32s2EsptoolpyNoStub.Value = true;
                }

                choice.Option(Esp32s2SecureUartRomDlMode.InsecureAllowDlMode, "ESP32S2_SECURE_INSECURE_ALLOW_DL_MODE", "Enabled (not recommended)")
                    .Help("This is a potentially insecure option.\nEnabling this option will allow the full UART download mode to stay enabled.\nThis option SHOULD NOT BE ENABLED for production use cases.");
            });
        }
    }
}

internal sealed class Esp32s2SecurityPotentiallyInsecureOptionsMenu : Menu
{
    public Config<bool> Esp32s2SecureBootAllowJtag { get; private set; } = null!;
    public Config<bool> Esp32s2SecureBootAllowEfuseRdDis { get; private set; } = null!;
    public Config<bool> Esp32s2SecureFlashUartBootloaderAllowEnc { get; private set; } = null!;
    public Config<bool> Esp32s2SecureFlashUartBootloaderAllowCache { get; private set; } = null!;
    public Config<bool> Esp32s2SecureFlashRequireAlreadyEnabled { get; private set; } = null!;

    internal Esp32s2SecurityPotentiallyInsecureOptionsMenu() : base("Potentially insecure options")
    {
        this.VisibleWhen(static () => Symbols.Esp32s2SecureBootInsecure.Value || Symbols.Esp32s2SecureFlashEncryptionModeDevelopment.Value);
        if (Symbols.Esp32s2SecureBootInsecure.Value || Symbols.Esp32s2SecureFlashEncryptionModeDevelopment.Value)
        {
            Esp32s2SecureBootAllowJtag = this.Config<bool>("ESP32S2_SECURE_BOOT_ALLOW_JTAG")
                .Prompt("Allow JTAG Debugging")
                .Default(false)
                .Help("If not set (default), the bootloader will permanently disable JTAG (across entire chip) on first boot\nwhen either Secure Boot or Flash Encryption is enabled.\n\nSetting this option leaves JTAG on for debugging, which negates all protections of Flash Encryption\nand some of the protections of Secure Boot.\n\nOnly set this option in testing environments.");
        }

        if (Symbols.Esp32s2SecureBootInsecure.Value)
        {
            Esp32s2SecureBootAllowEfuseRdDis = this.Config<bool>("ESP32S2_SECURE_BOOT_ALLOW_EFUSE_RD_DIS")
                .Prompt("Allow additional read protecting of efuses")
                .Default(false)
                .Help("If not set (default, recommended), on first boot the bootloader will burn the WR_DIS_RD_DIS\nefuse when Secure Boot is enabled. This prevents any more efuses from being read protected.\n\nIf this option is set, it will remain possible to write the EFUSE_RD_DIS efuse field after Secure\nBoot is enabled. This may allow an attacker to read-protect the BLK2 efuse (for ESP32) and\nBLOCK4-BLOCK10 (i.e. BLOCK_KEY0-BLOCK_KEY5)(for other chips) holding the public key digest, causing an\nimmediate denial of service and possibly allowing an additional fault injection attack to\nbypass the signature protection.\n\nNOTE: Once a BLOCK is read-protected, the application will read all zeros from that block\n\nNOTE: If UART ROM download mode \"Permanently disabled (recommended)\" is set,\nthen it is __NOT__ possible to read/write efuses using espefuse.py utility.\nHowever, efuse can be read/written from the application.");
        }

        if (Symbols.Esp32s2SecureFlashEncryptionModeDevelopment.Value)
        {
            Esp32s2SecureFlashUartBootloaderAllowEnc = this.Config<bool>("ESP32S2_SECURE_FLASH_UART_BOOTLOADER_ALLOW_ENC")
                .Prompt("Leave UART bootloader encryption enabled")
                .Default(false)
                .Help("If not set (default), the bootloader will permanently disable UART bootloader encryption access on\nfirst boot. If set, the UART bootloader will still be able to access hardware encryption.\n\nIt is recommended to only set this option in testing environments.");
        }

        if (Symbols.Esp32s2SecureFlashEncryptionModeDevelopment.Value)
        {
            Esp32s2SecureFlashUartBootloaderAllowCache = this.Config<bool>("ESP32S2_SECURE_FLASH_UART_BOOTLOADER_ALLOW_CACHE")
                .Prompt("Leave UART bootloader flash cache enabled")
                .Default(false)
                .Help("If not set (default), the bootloader will permanently disable UART bootloader flash cache access on\nfirst boot. If set, the UART bootloader will still be able to access the flash cache.\n\nOnly set this option in testing environments.");
        }

        if (Symbols.Esp32s2SecureFlashEncryptionModeDevelopment.Value)
        {
            Esp32s2SecureFlashRequireAlreadyEnabled = this.Config<bool>("ESP32S2_SECURE_FLASH_REQUIRE_ALREADY_ENABLED")
                .Prompt("Require Flash Encryption to be already enabled")
                .Default(false)
                .Help("If not set (default), and Flash Encryption is not yet enabled in eFuses, the 2nd stage bootloader\nwill enable Flash Encryption: generate the Flash Encryption key and program eFuses.\nIf this option is set, and Flash Encryption is not yet enabled, the bootloader will error out and\nreboot.\nIf Flash Encryption is enabled in eFuses, this option does not change the bootloader behavior.\n\nOnly use this option in testing environments, to avoid accidentally enabling Flash Encryption on\nthe wrong device. The device needs to have Flash Encryption already enabled using espefuse.py.");
        }
    }
}
