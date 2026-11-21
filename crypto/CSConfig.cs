using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Crypto;

internal sealed class CryptoMenu : Menu
{
    public Config<bool> Crypto { get; private set; } = null!;
    public Config<bool> CryptoAes { get; private set; } = null!;
    public Config<bool> CryptoAlgtest { get; private set; } = null!;
    public Config<bool> CryptoAes128Disable { get; private set; } = null!;
    public Config<bool> CryptoAes192Disable { get; private set; } = null!;
    public Config<bool> CryptoAes256Disable { get; private set; } = null!;
    public Config<bool> CryptoCryptodev { get; private set; } = null!;
    public Config<bool> CryptoCryptodevSoftwareCrypto { get; private set; } = null!;
    public Config<bool> CryptoCryptodevSoftwareKeymgmt { get; private set; } = null!;
    public Config<string> CryptoCryptodevSoftwareKeymgmtDevice { get; private set; } = null!;
    public Config<int> CryptoCryptodevSoftwareKeymgmtNslots { get; private set; } = null!;
    public Config<int> CryptoCryptodevSoftwareKeymgmtBufsize { get; private set; } = null!;
    public Config<int> CryptoCryptodevSoftwareKeymgmtNkeys { get; private set; } = null!;
    public Config<bool> CryptoCryptodevHardware { get; private set; } = null!;
    public Config<bool> CryptoSwAes { get; private set; } = null!;
    public Config<bool> CryptoRandomPool { get; private set; } = null!;
    public Config<bool> CryptoCurve25519 { get; private set; } = null!;
    public Config<bool> CryptoIdgen { get; private set; } = null!;
    public Config<bool> CryptoRandomPoolCollectIrqRandomness { get; private set; } = null!;

    internal CryptoMenu()
    {
        Crypto = this.Config<bool>("CRYPTO")
            .Prompt("Crypto API support")
            .Default(false)
            .Help("Enable or disable Crypto API features");

        if (Crypto.Value)
        {
            CryptoAes = this.Config<bool>("CRYPTO_AES")
                .Prompt("AES cypher support")
                .Default(false);

            CryptoAlgtest = this.Config<bool>("CRYPTO_ALGTEST")
                .Prompt("Perform automatic crypto algorithms test on startup")
                .Default(false);

            if (CryptoAlgtest.Value)
            {
                CryptoAes128Disable = this.Config<bool>("CRYPTO_AES128_DISABLE")
                    .Prompt("Omit 128-bit AES tests")
                    .Default(false);

                CryptoAes192Disable = this.Config<bool>("CRYPTO_AES192_DISABLE")
                    .Prompt("Omit 192-bit AES tests")
                    .Default(false);

                CryptoAes256Disable = this.Config<bool>("CRYPTO_AES256_DISABLE")
                    .Prompt("Omit 256-bit AES tests")
                    .Default(false);
            }

            if (Symbols.AllowBsdComponents.Value)
            {
                CryptoCryptodev = this.Config<bool>("CRYPTO_CRYPTODEV")
                    .Prompt("cryptodev support")
                    .Default(false);
            }

            if (CryptoCryptodev.Value && Symbols.CryptoSwAes.Value)
            {
                CryptoCryptodevSoftwareCrypto = this.Config<bool>("CRYPTO_CRYPTODEV_SOFTWARE_CRYPTO")
                    .Prompt("cryptodev software cipher support")
                    .Default(false);
                if (Symbols.CryptoCryptodevSoftwareCrypto.Value)
                {
                    Symbols.CryptoCurve25519.Value = true;
                }
            }

            if (CryptoCryptodev.Value && !Symbols.MtdConfigNone.Value)
            {
                CryptoCryptodevSoftwareKeymgmt = this.Config<bool>("CRYPTO_CRYPTODEV_SOFTWARE_KEYMGMT")
                    .Prompt("cryptodev software key management support")
                    .Default(false);
                if (Symbols.CryptoCryptodevSoftwareKeymgmt.Value)
                {
                    Symbols.CryptoCurve25519.Value = true;
                }
            }

            if (CryptoCryptodevSoftwareKeymgmt.Value)
            {
                CryptoCryptodevSoftwareKeymgmtDevice = this.Config<string>("CRYPTO_CRYPTODEV_SOFTWARE_KEYMGMT_DEVICE")
                    .Prompt("device of trusted storage")
                    .Default("/dev/nvs");

                CryptoCryptodevSoftwareKeymgmtNslots = this.Config<int>("CRYPTO_CRYPTODEV_SOFTWARE_KEYMGMT_NSLOTS")
                    .Prompt("Maximum number of key in cache")
                    .Default(4);

                CryptoCryptodevSoftwareKeymgmtBufsize = this.Config<int>("CRYPTO_CRYPTODEV_SOFTWARE_KEYMGMT_BUFSIZE")
                    .Prompt("Maximum size of key buffer in cache (bytes)")
                    .Default(64);

                CryptoCryptodevSoftwareKeymgmtNkeys = this.Config<int>("CRYPTO_CRYPTODEV_SOFTWARE_KEYMGMT_NKEYS")
                    .Prompt("Maximum number of key in flash")
                    .Default(32);
            }

            if (CryptoCryptodev.Value)
            {
                CryptoCryptodevHardware = this.Config<bool>("CRYPTO_CRYPTODEV_HARDWARE")
                    .Prompt("cryptodev hardware support")
                    .Default(false);
            }

            if (Symbols.AllowBsdComponents.Value)
            {
                CryptoSwAes = this.Config<bool>("CRYPTO_SW_AES")
                    .Prompt("Software AES library")
                    .Default(false)
                    .Help("Enable the software AES library as described in\ninclude/nuttx/crypto/aes.h\n\nTODO: Adapt interfaces so that they are consistent with H/W AES\nimplementations.  This needs to support up_aesinitialize() and\naes_cypher() per include/nuttx/crypto/crypto.h.");
            }

            CryptoRandomPool = this.Config<bool>("CRYPTO_RANDOM_POOL")
                .Prompt("Entropy pool and strong random number generator")
                .Default(false)
                .Help("Entropy pool gathers environmental noise from device drivers,\nuser-space, etc., and returns good random numbers, suitable\nfor cryptographic use. Based on entropy pool design from\n*BSDs and uses BLAKE2Xs algorithm for CSPRNG output.\n\nNOTE: May not actually be cyptographically secure, if\nnot enough entropy is made available to the entropy pool.");
            if (Symbols.CryptoRandomPool.Value)
            {
                Symbols.CryptoIdgen.Value = true;
                Symbols.CryptoCurve25519.Value = true;
            }

            CryptoCurve25519 = this.Config<bool>("CRYPTO_CURVE25519")
                .Default(false);

            CryptoIdgen = this.Config<bool>("CRYPTO_IDGEN")
                .Default(false);

            if (CryptoRandomPool.Value)
            {
                CryptoRandomPoolCollectIrqRandomness = this.Config<bool>("CRYPTO_RANDOM_POOL_COLLECT_IRQ_RANDOMNESS")
                    .Prompt("Use interrupts to feed timing randomness to entropy pool")
                    .Default(true)
                    .Help("Feed entropy pool with interrupt randomness from interrupt\ndispatch function 'irq_dispatch'. This adds some overhead\nfor every interrupt handled.");
            }
        }
    }
}
