using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Crypto;

internal sealed class CryptoMenu : Menu
{
    public enum DevUrandomAlgorithm { Xorshift128, Congruential, RandomPool }
    public Config<bool> DevUrandom { get; private set; } = null!;
    public Choice<DevUrandomAlgorithm> SelectedDevUrandomAlgorithm { get; private set; } = null!;

    internal CryptoMenu()
    {
        DevUrandom = this.Config<bool>("DEV_URANDOM")
            .Prompt("Enable /dev/urandom")
            .Default(false)
            .Help("Enable support for /dev/urandom provided by either a hardware TRNG or\nby a software PRNG implementation.\n\nNOTE:  This option may not be cryptographially secure and should not\nbe enabled if you are concerned about cyptographically secure\npseudo-random numbers (CPRNG) and do not know the characteristics\nof the software PRNG implementation!");

        if (DevUrandom.Value)
        {
            SelectedDevUrandomAlgorithm = this.Choice<DevUrandomAlgorithm>(choice =>
            {
                choice.Prompt("/dev/urandom algorithm");
                choice.Default(DevUrandomAlgorithm.Xorshift128);

                choice.Option(DevUrandomAlgorithm.Xorshift128, "DEV_URANDOM_XORSHIFT128", "xorshift128")
                    .Help("xorshift128 is a pseudorandom number generator that is simple,\nportable, and can also be used on 8-bit and 16-bit MCUs.\n\nNOTE: Not cyptographically secure");

                choice.Option(DevUrandomAlgorithm.Congruential, "DEV_URANDOM_CONGRUENTIAL", "Congruential")
                    .Help("Use the same congruential general used with srand().  This algorithm\nis computationally more intense and uses double precision floating\npoint.  NOTE: Good randomness from the congruential generator also\nrequires that you also select CONFIG_LIBC_RAND_ORDER > 2\n\nNOTE: Not cyptographically secure");

                if (Symbols.CryptoRandomPool.Value)
                {
                    choice.Option(DevUrandomAlgorithm.RandomPool, "DEV_URANDOM_RANDOM_POOL", "Entropy pool")
                        .Help("Use the entropy pool CPRNG output for urandom algorithm.\n\nNOTE: May or may not be cyptographically secure, depending upon the\nquality entropy available to entropy pool.");
                }
            });
        }
    }
}
