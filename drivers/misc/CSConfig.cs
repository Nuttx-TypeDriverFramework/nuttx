using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Misc;

internal sealed class MiscMenu : Menu
{
    public enum SelectOpTeeDevImplementation { Local, Smc, None }
    public enum SelectOpTeeConduitMethod { Smc, Hvc }
    public Config<bool> DevSimpleAddrenv { get; private set; } = null!;
    public Config<bool> DevNull { get; private set; } = null!;
    public Config<bool> DevZero { get; private set; } = null!;
    public Config<bool> DevAscii { get; private set; } = null!;
    public Choice<SelectOpTeeDevImplementation> SelectedSelectOpTeeDevImplementation { get; private set; } = null!;
    public Config<bool> DevOpteeSupplicant { get; private set; } = null!;
    public Choice<SelectOpTeeConduitMethod> SelectedSelectOpTeeConduitMethod { get; private set; } = null!;
    public Config<bool> DrvrMkrd { get; private set; } = null!;

    internal MiscMenu()
    {
        DevSimpleAddrenv = this.Config<bool>("DEV_SIMPLE_ADDRENV")
            .Prompt("Simple AddrEnv")
            .Default(false);

        DevNull = this.Config<bool>("DEV_NULL")
            .Prompt("Enable /dev/null")
            .Default(static () => !Symbols.DefaultSmall.Value);

        DevZero = this.Config<bool>("DEV_ZERO")
            .Prompt("Enable /dev/zero")
            .Default(static () => !Symbols.DefaultSmall.Value);

        DevAscii = this.Config<bool>("DEV_ASCII")
            .Prompt("Enable /dev/ascii")
            .Default(false)
            .Help("Enable the /dev/ascii device driver.  This is a character driver\nthat will return all characters from 0x21-0x7f.");

        SelectedSelectOpTeeDevImplementation = this.Choice<SelectOpTeeDevImplementation>(choice =>
        {
            choice.Prompt("Select OP-TEE dev implementation");
            choice.Default(SelectOpTeeDevImplementation.None);
            choice.Help("There are three implementations of optee server,\none is soft tee server which does not distinguish\nbetween secure and non-secure states and uses socket communication,\nand the other two is teeos which runs in the secure state of\nthe cpu and uses either RPMsg cross-core communication or arm SMCs.\nWarning: SMC implementation has only been tested on arm64.");

            if (Symbols.NetLocal.Value)
            {
                if (Symbols.FsAnonmap.Value)
                {
                    if (Symbols.AllowBsdComponents.Value)
                    {
                        choice.Option(SelectOpTeeDevImplementation.Local, "DEV_OPTEE_LOCAL", "OPTEE Local Socket Support");
                    }
                }
            }

            if (Symbols.ArchArm.Value || Symbols.ArchArm64.Value)
            {
                if (Symbols.FsAnonmap.Value)
                {
                    if (Symbols.AllowBsdComponents.Value)
                    {
                        choice.Option(SelectOpTeeDevImplementation.Smc, "DEV_OPTEE_SMC", "OP-TEE SMC CC Support");
                    }
                }
            }

            choice.Option(SelectOpTeeDevImplementation.None, "DEV_OPTEE_NONE", "Disable OP-TEE driver");
        });

        if (SelectedSelectOpTeeDevImplementation.Is(SelectOpTeeDevImplementation.Smc))
        {
            DevOpteeSupplicant = this.Config<bool>("DEV_OPTEE_SUPPLICANT")
                .Prompt("Enables kernel driver for TEE supplicant")
                .Default(false);
        }

        if (SelectedSelectOpTeeDevImplementation.Is(SelectOpTeeDevImplementation.Smc))
        {
            SelectedSelectOpTeeConduitMethod = this.Choice<SelectOpTeeConduitMethod>(choice =>
            {
                choice.Prompt("Select OP-TEE conduit method");
                choice.Default(SelectOpTeeConduitMethod.Smc);
                choice.Help("Select between the 2 supported conduit methods for invoking the secure\nworld: SMC (when running at EL1) and HVC (when running at EL2, which is\nnot supported by NuttX yet).");

                choice.Option(SelectOpTeeConduitMethod.Smc, "DEV_OPTEE_SMC_CONDUIT_SMC", "Use SMC calls to invoke OP-TEE");

                choice.Option(SelectOpTeeConduitMethod.Hvc, "DEV_OPTEE_SMC_CONDUIT_HVC", "Use HVC calls to invoke OP-TEE");
            });
        }

        DrvrMkrd = this.Config<bool>("DRVR_MKRD")
            .Prompt("RAM disk wrapper (mkrd)")
            .Default(false)
            .Help("Build the mkrd() function which serves as a wrapper to simplify\ncreation of RAM disks.  If the boardctrl() interface is enabled,\nthe selecting this option will also enable the BOARDIOC_MKRD\ncommand that will support creation of RAM disks from applications.");
    }
}
