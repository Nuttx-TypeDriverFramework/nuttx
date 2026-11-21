using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Crypto;

internal sealed class CryptoMenu : Menu
{
    public enum DevUrandomAlgorithm { Xorshift128, Congruential, RandomPool, Arch }
    public enum ChannelCommunicationInterface { Scp03, Plain }
    public enum Se05xLogLevel { None, Error, Warning, Info, Debug }
    public Config<bool> ArchHaveRng { get; private set; } = null!;
    public Config<bool> DevRandom { get; private set; } = null!;
    public Config<bool> DevUrandom { get; private set; } = null!;
    public Choice<DevUrandomAlgorithm> SelectedDevUrandomAlgorithm { get; private set; } = null!;
    public Config<bool> DevSe05x { get; private set; } = null!;
    public Choice<ChannelCommunicationInterface> SelectedChannelCommunicationInterface { get; private set; } = null!;
    public Config<string> DevSe05xScp03KeyFile { get; private set; } = null!;
    public Choice<Se05xLogLevel> SelectedSe05xLogLevel { get; private set; } = null!;
    public Config<bool> DevRng90 { get; private set; } = null!;

    internal CryptoMenu()
    {
        ArchHaveRng = this.Config<bool>("ARCH_HAVE_RNG");

        if (ArchHaveRng.Value)
        {
            DevRandom = this.Config<bool>("DEV_RANDOM")
                .Prompt("Enable /dev/random")
                .Default(true)
                .Help("Enable support for /dev/random provided by a hardware TRNG.");
        }

        DevUrandom = this.Config<bool>("DEV_URANDOM")
            .Prompt("Enable /dev/urandom")
            .Default(false)
            .Help("Enable support for /dev/urandom provided by either a hardware TRNG or\nby a software PRNG implementation.\n\nNOTE:  This option may not be cryptographially secure and should not\nbe enabled if you are concerned about cyptographically secure\npseudo-random numbers (CPRNG) and do not know the characteristics\nof the software PRNG implementation!");

        if (DevUrandom.Value)
        {
            SelectedDevUrandomAlgorithm = this.Choice<DevUrandomAlgorithm>(choice =>
            {
                choice.Prompt("/dev/urandom algorithm");
                choice.Default(DevUrandomAlgorithm.Arch, when: () => ArchHaveRng.Value);
                choice.Default(DevUrandomAlgorithm.Xorshift128, when: () => !ArchHaveRng.Value);

                choice.Option(DevUrandomAlgorithm.Xorshift128, "DEV_URANDOM_XORSHIFT128", "xorshift128")
                    .Help("xorshift128 is a pseudorandom number generator that is simple,\nportable, and can also be used on 8-bit and 16-bit MCUs.\n\nNOTE: Not cyptographically secure");

                choice.Option(DevUrandomAlgorithm.Congruential, "DEV_URANDOM_CONGRUENTIAL", "Congruential")
                    .Help("Use the same congruential general used with srand().  This algorithm\nis computationally more intense and uses double precision floating\npoint.  NOTE: Good randomness from the congruential generator also\nrequires that you also select CONFIG_LIBC_RAND_ORDER > 2\n\nNOTE: Not cyptographically secure");

                if (Symbols.CryptoRandomPool.Value)
                {
                    choice.Option(DevUrandomAlgorithm.RandomPool, "DEV_URANDOM_RANDOM_POOL", "Entropy pool")
                        .Help("Use the entropy pool CPRNG output for urandom algorithm.\n\nNOTE: May or may not be cyptographically secure, depending upon the\nquality entropy available to entropy pool.");
                }

                if (ArchHaveRng.Value)
                {
                    choice.Option(DevUrandomAlgorithm.Arch, "DEV_URANDOM_ARCH", "Architecture-specific")
                        .Help("The implementation of /dev/urandom is provided in archtecture-\nspecific logic using hardware TRNG logic.  architecture-specific\nlogic must provide the whole implementation in this case, including\nthe function devurandom_register().  In this case, /dev/urandom may\nrefer to the same driver as /dev/random.\n\nNOTE: May or may not be cyptographically secure, depending upon the\nimplementation.");
                }
            });
        }

        if (Symbols.I2c.Value)
        {
            if (Symbols.Crypto.Value)
            {
                DevSe05x = this.Config<bool>("DEV_SE05X", isMenu: true)
                    .Prompt("Enable secure element (SE05X)")
                    .Default(false)
                    .Help("Enable support for /dev/se05x secure element provided by NXP SE050\nor SE051");
            }
        }

        if (DevSe05x.Value)
        {
            SelectedChannelCommunicationInterface = this.Choice<ChannelCommunicationInterface>(choice =>
            {
                choice.Prompt("Channel communication interface");
                choice.Default(ChannelCommunicationInterface.Plain);
                choice.Help("Select authentication method");

                choice.Option(ChannelCommunicationInterface.Scp03, "DEV_SE05X_SCP03", "SCP03 secure channel (TBI)");
                if (choice.Is(ChannelCommunicationInterface.Scp03))
                {
                    Symbols.CryptoRandomPool.Value = true;
                    Symbols.CryptoAes.Value = true;
                }

                choice.Option(ChannelCommunicationInterface.Plain, "DEV_SE05X_PLAIN", "plain communication");
            });

            if (SelectedChannelCommunicationInterface.Is(ChannelCommunicationInterface.Scp03))
            {
                DevSe05xScp03KeyFile = this.Config<string>("DEV_SE05X_SCP03_KEY_FILE")
                    .Prompt("SCP03 keys")
                    .Default("/host/path/to/key_file")
                    .Help("Specify file containing the keys needed with SCP03 channel authentication.\nLocation may be relative to the NuttX root folder. File should contain\nthe definitions for SCP03_ENC_KEY, SCP03_MAC_KEY and SCP03_DEK_KEY as\nbyte array initializers.");
            }

            SelectedSe05xLogLevel = this.Choice<Se05xLogLevel>("SE05X_LOG_LEVEL", choice =>
            {
                choice.Prompt("SE05x debug log level");
                choice.Default(Se05xLogLevel.None);
                choice.Help("The SE05x log is divided into the following levels: ERROR,WARNING,INFO,DEBUG.");

                choice.Option(Se05xLogLevel.None, "SE05X_LOG_NONE", "No output");

                choice.Option(Se05xLogLevel.Error, "SE05X_LOG_ERROR", "Error");

                choice.Option(Se05xLogLevel.Warning, "SE05X_LOG_WARNING", "Warning");

                choice.Option(Se05xLogLevel.Info, "SE05X_LOG_INFO", "Info");

                choice.Option(Se05xLogLevel.Debug, "SE05X_LOG_DEBUG", "Debug");
            });
        }

        if (Symbols.I2c.Value)
        {
            if (Symbols.Crypto.Value)
            {
                DevRng90 = this.Config<bool>("DEV_RNG90")
                    .Prompt("Enable Microchip RNG90 TRNG")
                    .Default(false)
                    .Help("Enable support for /dev/rng90 random number generator provided by\nMicrochip RNG90 TRNG.");
            }
        }
    }
}
