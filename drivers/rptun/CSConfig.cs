using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Rptun;

internal sealed class RptunMenu : Menu
{
    public Config<bool> Rptun { get; private set; } = null!;
    public Config<bool> RptunBmp { get; private set; } = null!;
    public Config<bool> RptunIvshmem { get; private set; } = null!;
    public Config<string> RptunIvshmemName { get; private set; } = null!;
    public Config<int> RptunIvshmemBuffsize { get; private set; } = null!;
    public Config<int> RptunIvshmemBuffnum { get; private set; } = null!;
    public Config<int> RptunPriority { get; private set; } = null!;
    public Config<int> RptunStacksize { get; private set; } = null!;
    public Config<int> RptunCmdTimeoutMs { get; private set; } = null!;
    public Config<bool> RptunLoader { get; private set; } = null!;

    internal RptunMenu()
    {
        Rptun = this.Config<bool>("RPTUN", isMenu: true)
            .Prompt("Remote Proc Tunnel Driver Support")
            .Default(false)
            .Help("RPTUN driver is used for multi-cores' communication.");
        if (Symbols.Rptun.Value)
        {
            Symbols.RpmsgVirtio.Value = true;
        }

        if (Rptun.Value)
        {
            RptunBmp = this.Config<bool>("RPTUN_BMP")
                .Prompt("rptun bmp support")
                .Default(false)
                .Help("This is a rptun driver for communications in bmp\nenvironments. With this driver, Each ends communicate with each\nother by using the native rpmsg\nor various Rpmsg services have been implemented in NuttX.");

            if (Symbols.PciIvshmem.Value && Symbols.DevSimpleAddrenv.Value)
            {
                RptunIvshmem = this.Config<bool>("RPTUN_IVSHMEM")
                    .Prompt("rptun ivshmem support")
                    .Default(false)
                    .Help("This is rptun driver based on pci ivshmem.");
            }

            if (RptunIvshmem.Value)
            {
                RptunIvshmemName = this.Config<string>("RPTUN_IVSHMEM_NAME")
                    .Prompt("rptun ivshmem name")
                    .Help("Using this config to custom the rptun ivshmem cpuname and role,\nusing \";\" to split the names.\nFor example, if RPTUN_IVSHMEM_CPUNAME = \"0:cpu1:m;1:cpu2:s\" and pass\ntwo ivshmem devices to the qemu, we will get two rptun ivshmem\ndrivers with ivshmem device match id: [0, 1],\nremote cpu names: [\"cpu1\", \"cpu2\"] and roles: [\"master\", \"slave\"']");

                RptunIvshmemBuffsize = this.Config<int>("RPTUN_IVSHMEM_BUFFSIZE")
                    .Prompt("rptun ivshmem rpmsg buffer size")
                    .Default(2048)
                    .Help("The rpmsg buffer size in resource table, the RX and TX buffer size\nare same for now.");

                RptunIvshmemBuffnum = this.Config<int>("RPTUN_IVSHMEM_BUFFNUM")
                    .Prompt("rptun ivshmem rpmsg buffer number")
                    .Default(8)
                    .Help("The rpmsg buffer number in resource table, the RX and TX buffer number\nare same for now.");
            }

            RptunPriority = this.Config<int>("RPTUN_PRIORITY")
                .Prompt("rptun thread priority")
                .Default(224);

            RptunStacksize = this.Config<int>("RPTUN_STACKSIZE")
                .Prompt("rptun stack size")
                .Default(4096);

            RptunCmdTimeoutMs = this.Config<int>("RPTUN_CMD_TIMEOUT_MS")
                .Prompt("rptun cmd timeout ms")
                .Default(5000);

            RptunLoader = this.Config<bool>("RPTUN_LOADER")
                .Prompt("rptun loader support")
                .Default(false);
        }
    }
}
