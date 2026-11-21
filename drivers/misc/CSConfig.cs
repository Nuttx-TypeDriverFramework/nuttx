using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Misc;

internal sealed class MiscMenu : Menu
{
    public enum SelectOpTeeDevImplementation { Local, Rpmsg, Smc, None }
    public enum SelectOpTeeConduitMethod { Smc, Hvc }
    public Config<bool> DevSimpleAddrenv { get; private set; } = null!;
    public Config<bool> DevNull { get; private set; } = null!;
    public Config<bool> DevZero { get; private set; } = null!;
    public Config<bool> DevMem { get; private set; } = null!;
    public Config<bool> DevAscii { get; private set; } = null!;
    public Config<bool> DevRpmsg { get; private set; } = null!;
    public Config<bool> DevRpmsgServer { get; private set; } = null!;
    public Config<int> DevRpmsgServerWorkPriority { get; private set; } = null!;
    public Config<int> DevRpmsgServerWorkStacksize { get; private set; } = null!;
    public Choice<SelectOpTeeDevImplementation> SelectedSelectOpTeeDevImplementation { get; private set; } = null!;
    public Config<bool> DevOpteeSupplicant { get; private set; } = null!;
    public Config<string> OpteeRemoteCpuName { get; private set; } = null!;
    public Choice<SelectOpTeeConduitMethod> SelectedSelectOpTeeConduitMethod { get; private set; } = null!;
    public Config<bool> DrvrMkrd { get; private set; } = null!;
    public Config<bool> BlkRpmsg { get; private set; } = null!;
    public Config<bool> BlkRpmsgServer { get; private set; } = null!;
    public Config<bool> GoldfishPipe { get; private set; } = null!;
    public Config<bool> ArchHaveRdwrMemCpuRun { get; private set; } = null!;
    public Config<bool> LwlConsole { get; private set; } = null!;
    public MiscBufferingMenu Buffering { get; private set; } = null!;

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

        DevMem = this.Config<bool>("DEV_MEM")
            .Prompt("Enable /dev/mem")
            .Default(false)
            .Help("It is a full image of physical memory and can be used to\naccess physical memory.");

        DevAscii = this.Config<bool>("DEV_ASCII")
            .Prompt("Enable /dev/ascii")
            .Default(false)
            .Help("Enable the /dev/ascii device driver.  This is a character driver\nthat will return all characters from 0x21-0x7f.");

        if (Symbols.Rpmsg.Value)
        {
            DevRpmsg = this.Config<bool>("DEV_RPMSG")
                .Prompt("RPMSG Device Client Support")
                .Default(false);
        }

        if (Symbols.Rpmsg.Value)
        {
            DevRpmsgServer = this.Config<bool>("DEV_RPMSG_SERVER")
                .Prompt("RPMSG Device Server Support")
                .Default(false);
        }

        if (DevRpmsgServer.Value)
        {
            DevRpmsgServerWorkPriority = this.Config<int>("DEV_RPMSG_SERVER_WORK_PRIORITY")
                .Prompt("Rpmsg Device Server Work Priority")
                .Default(224);

            DevRpmsgServerWorkStacksize = this.Config<int>("DEV_RPMSG_SERVER_WORK_STACKSIZE")
                .Prompt("Rpmsg Device Server Work Stack Size")
                .Default(static () => Symbols.DefaultTaskStacksize.Raw);
        }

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

            if (Symbols.NetRpmsg.Value)
            {
                if (Symbols.FsAnonmap.Value)
                {
                    if (Symbols.AllowBsdComponents.Value)
                    {
                        choice.Option(SelectOpTeeDevImplementation.Rpmsg, "DEV_OPTEE_RPMSG", "OP-TEE RPMSG Socket Support");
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

        if (SelectedSelectOpTeeDevImplementation.Is(SelectOpTeeDevImplementation.Rpmsg))
        {
            OpteeRemoteCpuName = this.Config<string>("OPTEE_REMOTE_CPU_NAME")
                .Prompt("The cpuname on which the OP-TEE server runs")
                .Default("tee");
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

        if (Symbols.Rpmsg.Value)
        {
            BlkRpmsg = this.Config<bool>("BLK_RPMSG")
                .Prompt("RPMSG Block Client Support")
                .Default(false);
        }

        if (Symbols.Rpmsg.Value)
        {
            BlkRpmsgServer = this.Config<bool>("BLK_RPMSG_SERVER")
                .Prompt("RPMSG Block Server Support")
                .Default(false);
        }

        GoldfishPipe = this.Config<bool>("GOLDFISH_PIPE")
            .Prompt("Goldfish Pipe Support")
            .Default(false);

        ArchHaveRdwrMemCpuRun = this.Config<bool>("ARCH_HAVE_RDWR_MEM_CPU_RUN")
            .Default(false);

        if (Symbols.DevConsole.Value && ArchHaveRdwrMemCpuRun.Value)
        {
            LwlConsole = this.Config<bool>("LWL_CONSOLE")
                .Prompt("Lightweight Link Console Support")
                .Default(false)
                .Help("Use the lightweight link console which provides console over a\ndebug channel by means of shared memory.  A terminal application\nfor openocd as the debugger is available in tools/ocdconsole.py.");
        }

        Buffering = this.Add(new MiscBufferingMenu());
    }
}

internal sealed class MiscBufferingMenu : Menu
{
    public Config<bool> DrvrWritebuffer { get; private set; } = null!;
    public Config<int> DrvrWrdelay { get; private set; } = null!;
    public Config<bool> DrvrReadahead { get; private set; } = null!;
    public Config<bool> DrvrReadbytes { get; private set; } = null!;
    public Config<bool> DrvrRemovable { get; private set; } = null!;
    public Config<bool> DrvrInvalidate { get; private set; } = null!;

    internal MiscBufferingMenu() : base("Buffering")
    {
        DrvrWritebuffer = this.Config<bool>("DRVR_WRITEBUFFER")
            .Prompt("Enable write buffer support")
            .Default(false)
            .Help("Enable generic write buffering support that can be used by a variety\nof drivers.");

        if (DrvrWritebuffer.Value)
        {
            DrvrWrdelay = this.Config<int>("DRVR_WRDELAY")
                .Prompt("Write flush delay")
                .Default(350)
                .Help("If there is no write activity for this configured amount of time,\nthen the contents will be automatically flushed to the media.  This\nreduces the likelihood that data will be stuck in the write buffer\nat the time of power down.");
        }

        DrvrReadahead = this.Config<bool>("DRVR_READAHEAD")
            .Prompt("Enable read-ahead buffer support")
            .Default(false)
            .Help("Enable generic read-ahead buffering support that can be used by a\nvariety of drivers.");

        if (DrvrWritebuffer.Value || DrvrReadahead.Value)
        {
            DrvrReadbytes = this.Config<bool>("DRVR_READBYTES")
                .Prompt("Support byte read method")
                .Default(static () => Symbols.MtdByteWrite.Value);

            DrvrRemovable = this.Config<bool>("DRVR_REMOVABLE")
                .Prompt("Support removable media")
                .Default(false);

            DrvrInvalidate = this.Config<bool>("DRVR_INVALIDATE")
                .Prompt("Support cache invalidation")
                .Default(false);
        }
    }
}
