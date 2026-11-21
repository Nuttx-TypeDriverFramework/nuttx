using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Bch;

internal sealed class BchMenu : Menu
{
    public Config<bool> Bch { get; private set; } = null!;
    public Config<bool> BchEncryption { get; private set; } = null!;
    public Config<int> BchEncryptionKeySize { get; private set; } = null!;
    public Config<int> BchBufferAlignment { get; private set; } = null!;
    public Config<bool> BchDeviceReadonly { get; private set; } = null!;
    public Config<bool> BchForceIndirect { get; private set; } = null!;

    internal BchMenu()
    {
        Bch = this.Config<bool>("BCH", isMenu: true)
            .Prompt("Block-to-Character (BCH) Support")
            .Default(false)
            .Help("Contains logic that may be used to convert a block driver into\na character driver.  This is the complementary conversion as that\nperformed by loop.c.  See include/nuttx/drivers/drivers.h for\nregistration information.");

        if (Bch.Value)
        {
            if (Symbols.CryptoAes.Value)
            {
                BchEncryption = this.Config<bool>("BCH_ENCRYPTION")
                    .Prompt("Enable BCH encryption")
                    .Default(false);
            }

            if (BchEncryption.Value)
            {
                BchEncryptionKeySize = this.Config<int>("BCH_ENCRYPTION_KEY_SIZE")
                    .Prompt("AES key size")
                    .Default(16);
            }

            BchBufferAlignment = this.Config<int>("BCH_BUFFER_ALIGNMENT")
                .Prompt("Buffer aligned bytes")
                .Default(0);

            BchDeviceReadonly = this.Config<bool>("BCH_DEVICE_READONLY")
                .Prompt("Set BCH device readonly")
                .Default(false)
                .Help("Set bch devices read-only");

            BchForceIndirect = this.Config<bool>("BCH_FORCE_INDIRECT")
                .Prompt("Force indirect transfers in BCH")
                .Default(false)
                .Help("Force all data transfers in BCH to be indirect,\nusing an intermediate buffer.\nThis is needed because in some use cases (e.g. when CONFIG_BUILD_KERNEL)\nit is not possible to write directly from user buffer.");
        }
    }
}
