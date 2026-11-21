using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Rpmsg;

internal sealed class RpmsgMenu : Menu
{
    public Config<bool> Rpmsg { get; private set; } = null!;
    public Config<string> RpmsgLocalCpuname { get; private set; } = null!;
    public Config<bool> RpmsgPing { get; private set; } = null!;
    public Config<bool> RpmsgTest { get; private set; } = null!;
    public Config<bool> RpmsgRouter { get; private set; } = null!;
    public Config<bool> RpmsgPort { get; private set; } = null!;
    public Config<bool> RpmsgPortSpi { get; private set; } = null!;
    public Config<bool> RpmsgPortSpiSlave { get; private set; } = null!;
    public Config<int> RpmsgPortSpiThreadPriority { get; private set; } = null!;
    public Config<int> RpmsgPortSpiThreadStacksize { get; private set; } = null!;
    public Config<bool> RpmsgPortSpiCrc { get; private set; } = null!;
    public Config<int> RpmsgPortSpiRxThreshold { get; private set; } = null!;
    public Config<int> RpmsgPortSpiPmTimeout { get; private set; } = null!;
    public Config<bool> RpmsgPortUart { get; private set; } = null!;
    public Config<int> RpmsgPortUartRxThreadPriority { get; private set; } = null!;
    public Config<int> RpmsgPortUartRxThreadStacksize { get; private set; } = null!;
    public Config<int> RpmsgPortUartTxThreadPriority { get; private set; } = null!;
    public Config<int> RpmsgPortUartTxThreadStacksize { get; private set; } = null!;
    public Config<bool> RpmsgPortUartCrc { get; private set; } = null!;
    public Config<bool> RpmsgPortUartDebug { get; private set; } = null!;
    public Config<bool> RpmsgVirtio { get; private set; } = null!;
    public Config<int> RpmsgVirtioPriority { get; private set; } = null!;
    public Config<int> RpmsgVirtioStacksize { get; private set; } = null!;
    public Config<bool> RpmsgVirtioPm { get; private set; } = null!;
    public Config<bool> RpmsgVirtioPmAutorelax { get; private set; } = null!;
    public Config<bool> RpmsgVirtioLite { get; private set; } = null!;
    public Config<int> RpmsgVirtioLitePriority { get; private set; } = null!;
    public Config<int> RpmsgVirtioLiteStacksize { get; private set; } = null!;
    public Config<bool> RpmsgVirtioIvshmem { get; private set; } = null!;
    public Config<bool> RpmsgVirtioLitePm { get; private set; } = null!;
    public Config<bool> RpmsgVirtioLitePmAutorelax { get; private set; } = null!;
    public Config<string> RpmsgVirtioIvshmemName { get; private set; } = null!;
    public Config<int> RpmsgVirtioIvshmemBuffsize { get; private set; } = null!;
    public Config<int> RpmsgVirtioIvshmemBuffnum { get; private set; } = null!;

    internal RpmsgMenu()
    {
        Rpmsg = this.Config<bool>("RPMSG")
            .Default(false);
        if (Symbols.Rpmsg.Value)
        {
            Symbols.Openamp.Value = true;
        }

        if (Rpmsg.Value)
        {
            RpmsgLocalCpuname = this.Config<string>("RPMSG_LOCAL_CPUNAME")
                .Prompt("Rpmsg Local Cpuname")
                .Default(static () => Symbols.LibcHostname.Raw);

            RpmsgPing = this.Config<bool>("RPMSG_PING")
                .Prompt("rpmsg ping support")
                .Default(false)
                .Help("This is for debugging & profiling, create ping rpmsg\nchannel, user can use it to get send/recv speed & latency.");

            RpmsgTest = this.Config<bool>("RPMSG_TEST")
                .Prompt("rpmsg test support")
                .Default(false);
        }

        RpmsgRouter = this.Config<bool>("RPMSG_ROUTER")
            .Prompt("rpmsg router support")
            .Default(false)
            .Help("Rpmsg router driver for enabling communication\nwithout physical channels.");

        RpmsgPort = this.Config<bool>("RPMSG_PORT")
            .Default(false)
            .Help("Rpmsg port transport layer used for cross chip communication.");
        if (Symbols.RpmsgPort.Value)
        {
            Symbols.Rpmsg.Value = true;
        }

        if (Symbols.Spi.Value)
        {
            RpmsgPortSpi = this.Config<bool>("RPMSG_PORT_SPI")
                .Prompt("Rpmsg SPI Port Driver Support")
                .Default(false)
                .Help("Rpmsg SPI Port driver used for cross chip communication.");
            if (Symbols.RpmsgPortSpi.Value)
            {
                Symbols.RpmsgPort.Value = true;
            }
        }

        RpmsgPortSpiSlave = this.Config<bool>("RPMSG_PORT_SPI_SLAVE")
            .Prompt("Rpmsg SPI Slave Port Driver Support")
            .Default(false)
            .Help("Rpmsg SPI Slave Port driver used for cross chip communication.");
        if (Symbols.RpmsgPortSpiSlave.Value)
        {
            Symbols.RpmsgPort.Value = true;
        }

        if (RpmsgPortSpi.Value || RpmsgPortSpiSlave.Value)
        {
            RpmsgPortSpiThreadPriority = this.Config<int>("RPMSG_PORT_SPI_THREAD_PRIORITY")
                .Prompt("Rpmsg SPI Port Thread Priority")
                .Default(224);

            RpmsgPortSpiThreadStacksize = this.Config<int>("RPMSG_PORT_SPI_THREAD_STACKSIZE")
                .Prompt("Rpmsg SPI Port Stack Size")
                .Default(4096);

            RpmsgPortSpiCrc = this.Config<bool>("RPMSG_PORT_SPI_CRC")
                .Prompt("Rpmsg SPI Port Use CRC Check")
                .Default(false);

            RpmsgPortSpiRxThreshold = this.Config<int>("RPMSG_PORT_SPI_RX_THRESHOLD")
                .Prompt("Rpmsg SPI Port Rx Buffer Threshold")
                .Default(50)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("100"));

            if (Symbols.Pm.Value)
            {
                RpmsgPortSpiPmTimeout = this.Config<int>("RPMSG_PORT_SPI_PM_TIMEOUT")
                    .Prompt("Rpmsg SPI Port PM Stay Timeout in Milliseconds")
                    .Default(1);
            }
        }

        if (Symbols.SchedEvents.Value)
        {
            RpmsgPortUart = this.Config<bool>("RPMSG_PORT_UART")
                .Prompt("Rpmsg Uart Port Driver Support")
                .Default(false)
                .Help("Rpmsg Uart Port driver used for cross chip communication.");
            if (Symbols.RpmsgPortUart.Value)
            {
                Symbols.RpmsgPort.Value = true;
            }
        }

        if (RpmsgPortUart.Value)
        {
            RpmsgPortUartRxThreadPriority = this.Config<int>("RPMSG_PORT_UART_RX_THREAD_PRIORITY")
                .Prompt("Rpmsg UART Port RX Thread Priority")
                .Default(224);

            RpmsgPortUartRxThreadStacksize = this.Config<int>("RPMSG_PORT_UART_RX_THREAD_STACKSIZE")
                .Prompt("Rpmsg UART Port RX Stack Size")
                .Default(static () => Symbols.DefaultTaskStacksize.Raw);

            RpmsgPortUartTxThreadPriority = this.Config<int>("RPMSG_PORT_UART_TX_THREAD_PRIORITY")
                .Prompt("Rpmsg UART Port TX Thread Priority")
                .Default(224);

            RpmsgPortUartTxThreadStacksize = this.Config<int>("RPMSG_PORT_UART_TX_THREAD_STACKSIZE")
                .Prompt("Rpmsg UART Port TX Stack Size")
                .Default(static () => Symbols.DefaultTaskStacksize.Raw);

            RpmsgPortUartCrc = this.Config<bool>("RPMSG_PORT_UART_CRC")
                .Prompt("Rpmsg UART Port CRC Enable")
                .Default(false);

            RpmsgPortUartDebug = this.Config<bool>("RPMSG_PORT_UART_DEBUG")
                .Prompt("Rpmsg UART DEBUG Enable")
                .Default(false);
        }

        RpmsgVirtio = this.Config<bool>("RPMSG_VIRTIO")
            .Default(false)
            .Help("The Rpmsg VirtIO Lite, VirtIO-Rpmsg and VHost-Rpmsg common\npart.");
        if (Symbols.RpmsgVirtio.Value)
        {
            Symbols.Rpmsg.Value = true;
        }

        if (RpmsgVirtio.Value)
        {
            RpmsgVirtioPriority = this.Config<int>("RPMSG_VIRTIO_PRIORITY")
                .Prompt("rpmsg virtio priority")
                .Default(224);

            RpmsgVirtioStacksize = this.Config<int>("RPMSG_VIRTIO_STACKSIZE")
                .Prompt("rpmsg virtio stack size")
                .Default(static () => Symbols.DefaultTaskStacksize.Raw);

            if (Symbols.Pm.Value)
            {
                RpmsgVirtioPm = this.Config<bool>("RPMSG_VIRTIO_PM")
                    .Prompt("RPMsg VirtIO power management")
                    .Default(false)
                    .Help("If TX/RX buffer is supplied and powered by each CPU.\nAnd when one CPU in DEEP sleep, then it's buffer will\ngoto RAM-retention mode, can't access from another CPU.\nSo, we provide this method to resolve this.");
            }

            if (RpmsgVirtioPm.Value)
            {
                RpmsgVirtioPmAutorelax = this.Config<bool>("RPMSG_VIRTIO_PM_AUTORELAX")
                    .Prompt("RPMsg VirtIO pm autorelax")
                    .Default(true)
                    .Help("Enable automatic power management wakelock relaxation using watchdog timer.\n\nWhen enabled, this option uses a watchdog timer to periodically check if\nthere are any tx buffers is not returned by remote core. If the tx buffers\nare returned by remote core, the power management wakelock is automatically\nreleased, allowing the system to enter low-power states. If the tx buffers\nare still not returned by remote core, the wakelock is maintained and the\ntimer is restarted.\n\nAutorelax feature can improve power efficiency in multi-core systems because\nit prevents unnecessary power consumption by reducing the times that system\nenter and leave low-power states.");
            }
        }

        RpmsgVirtioLite = this.Config<bool>("RPMSG_VIRTIO_LITE")
            .Prompt("rpmsg virtio transport support")
            .Default(false);
        if (Symbols.RpmsgVirtioLite.Value)
        {
            Symbols.Rpmsg.Value = true;
        }

        if (RpmsgVirtioLite.Value)
        {
            RpmsgVirtioLitePriority = this.Config<int>("RPMSG_VIRTIO_LITE_PRIORITY")
                .Prompt("rpmsg virtio lite rx thread priority")
                .Default(224);

            RpmsgVirtioLiteStacksize = this.Config<int>("RPMSG_VIRTIO_LITE_STACKSIZE")
                .Prompt("rpmsg virtio lite rx thread stack size")
                .Default(static () => Symbols.DefaultTaskStacksize.Raw);

            if (Symbols.PciIvshmem.Value)
            {
                RpmsgVirtioIvshmem = this.Config<bool>("RPMSG_VIRTIO_IVSHMEM")
                    .Prompt("rpmsg virtio lite ivshmem support")
                    .Default(false)
                    .Help("This is rpmsg virtio driver based on pci ivshmem.");
            }

            if (Symbols.Pm.Value)
            {
                RpmsgVirtioLitePm = this.Config<bool>("RPMSG_VIRTIO_LITE_PM")
                    .Prompt("rpmsg virtio lite power management")
                    .Default(false)
                    .Help("If TX/RX buffer is supplied and powered by each CPU.\nAnd when one CPU in DEEP sleep, then it's buffer will\ngoto RAM-retention mode, can't access from another CPU.\nSo, we provide this method to resolve this.");
            }

            if (RpmsgVirtioLitePm.Value)
            {
                RpmsgVirtioLitePmAutorelax = this.Config<bool>("RPMSG_VIRTIO_LITE_PM_AUTORELAX")
                    .Prompt("rpmsg virtio lite pm autorelax")
                    .Default(true)
                    .Help("use wd_timer to auto relax pm");
            }

            if (RpmsgVirtioIvshmem.Value)
            {
                RpmsgVirtioIvshmemName = this.Config<string>("RPMSG_VIRTIO_IVSHMEM_NAME")
                    .Prompt("rpmsg virtio lite ivshmem name")
                    .Help("Using this config to custom the rpmsg virtio ivshmem id, cpuname and role,\nusing \";\" to split the names.\nFor example, if RPMSG_VIRTIO_IVSHMEM_CPUNAME = \"0:cpu1:m;1:cpu2:s\" and pass\ntwo ivshmem devices to the qemu, we will get two rpmsg virtio ivshmem drivers\nwith remote cpu ids: \"0\",\"1\", names: \"cpu1\", \"cpu2\", and roles: \"master\", \"slave\"");

                RpmsgVirtioIvshmemBuffsize = this.Config<int>("RPMSG_VIRTIO_IVSHMEM_BUFFSIZE")
                    .Prompt("rpmsg virtio lite ivshmem rpmsg buffer size")
                    .Default(2048)
                    .Help("The rpmsg buffer size in share memory, the RX and TX buffer size\nare same for now.");

                RpmsgVirtioIvshmemBuffnum = this.Config<int>("RPMSG_VIRTIO_IVSHMEM_BUFFNUM")
                    .Prompt("rpmsg virtio lite ivshmem rpmsg buffer number")
                    .Default(8)
                    .Help("The rpmsg virtio buffer number in share memory, the RX and TX buffer number\nare same for now.");
            }
        }
    }
}
