using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libm.Libm;

internal sealed class LibmMenu : Menu
{
    public Config<bool> LibmArchCeil { get; private set; } = null!;
    public Config<bool> LibmArchFloor { get; private set; } = null!;
    public Config<bool> LibmArchNearbyint { get; private set; } = null!;
    public Config<bool> LibmArchRint { get; private set; } = null!;
    public Config<bool> LibmArchRound { get; private set; } = null!;
    public Config<bool> LibmArchTrunc { get; private set; } = null!;
    public Config<bool> LibmArchCeilf { get; private set; } = null!;
    public Config<bool> LibmArchFloorf { get; private set; } = null!;
    public Config<bool> LibmArchNearbyintf { get; private set; } = null!;
    public Config<bool> LibmArchRintf { get; private set; } = null!;
    public Config<bool> LibmArchRoundf { get; private set; } = null!;
    public Config<bool> LibmArchTruncf { get; private set; } = null!;
    public Config<bool> LibmArchFabsf { get; private set; } = null!;
    public Config<bool> LibmArchSqrtf { get; private set; } = null!;

    internal LibmMenu()
    {
        if (Symbols.Libm.Value)
        {
            LibmArchCeil = this.Config<bool>("LIBM_ARCH_CEIL")
                .Default(false);
        }

        if (Symbols.Libm.Value)
        {
            LibmArchFloor = this.Config<bool>("LIBM_ARCH_FLOOR")
                .Default(false);
        }

        if (Symbols.Libm.Value)
        {
            LibmArchNearbyint = this.Config<bool>("LIBM_ARCH_NEARBYINT")
                .Default(false);
        }

        if (Symbols.Libm.Value)
        {
            LibmArchRint = this.Config<bool>("LIBM_ARCH_RINT")
                .Default(false);
        }

        if (Symbols.Libm.Value)
        {
            LibmArchRound = this.Config<bool>("LIBM_ARCH_ROUND")
                .Default(false);
        }

        if (Symbols.Libm.Value)
        {
            LibmArchTrunc = this.Config<bool>("LIBM_ARCH_TRUNC")
                .Default(false);
        }

        if (Symbols.Libm.Value)
        {
            LibmArchCeilf = this.Config<bool>("LIBM_ARCH_CEILF")
                .Default(false);
        }

        if (Symbols.Libm.Value)
        {
            LibmArchFloorf = this.Config<bool>("LIBM_ARCH_FLOORF")
                .Default(false);
        }

        if (Symbols.Libm.Value)
        {
            LibmArchNearbyintf = this.Config<bool>("LIBM_ARCH_NEARBYINTF")
                .Default(false);
        }

        if (Symbols.Libm.Value)
        {
            LibmArchRintf = this.Config<bool>("LIBM_ARCH_RINTF")
                .Default(false);
        }

        if (Symbols.Libm.Value)
        {
            LibmArchRoundf = this.Config<bool>("LIBM_ARCH_ROUNDF")
                .Default(false);
        }

        if (Symbols.Libm.Value)
        {
            LibmArchTruncf = this.Config<bool>("LIBM_ARCH_TRUNCF")
                .Default(false);
        }

        LibmArchFabsf = this.Config<bool>("LIBM_ARCH_FABSF")
            .Default(false);

        LibmArchSqrtf = this.Config<bool>("LIBM_ARCH_SQRTF")
            .Default(false);

        if (Symbols.ArchArm.Value)
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libm.Libm.Arm.ArmMenu>();
        }
    }
}
