using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Serial;

internal sealed class SerialMenu : Menu
{
    public enum TtyLaunchMethod { Entry, File }
    public enum SerialConsole2 { UartSerialConsole, Uart0SerialConsole, Usart0SerialConsole, Uart1SerialConsole, Usart1SerialConsole, Uart2SerialConsole, Usart2SerialConsole, Uart3SerialConsole, Usart3SerialConsole, Uart4SerialConsole, Usart4SerialConsole, Uart5SerialConsole, Usart5SerialConsole, Uart6SerialConsole, Usart6SerialConsole, Uart7SerialConsole, Usart7SerialConsole, Uart8SerialConsole, Usart8SerialConsole, Usart9SerialConsole, Lpuart0SerialConsole, Lpuart1SerialConsole, Lpuart2SerialConsole, Lpuart3SerialConsole, Lpuart4SerialConsole, Lpuart5SerialConsole, Lpuart6SerialConsole, Lpuart7SerialConsole, Lpuart8SerialConsole, Lpuart9SerialConsole, Lpuart10SerialConsole, Lpuart11SerialConsole, Lpuart12SerialConsole, Lpuart13SerialConsole, Lpuart14SerialConsole, Lpuart15SerialConsole, Sci0SerialConsole, Sci1SerialConsole, Sci2SerialConsole, Sci3SerialConsole, Sci4SerialConsole, Sci5SerialConsole, Sci6SerialConsole, Sci7SerialConsole, Sci8SerialConsole, Sci9SerialConsole, Sci10SerialConsole, Sci11SerialConsole, Sci12SerialConsole, OtherSerialConsole, NoSerialConsole }
    public Config<bool> ArchHaveSerialTermios { get; private set; } = null!;
    public Config<bool> ArchHave8bitSerialBufsize { get; private set; } = null!;
    public Config<bool> Serial { get; private set; } = null!;
    public Config<int> SerialPmActivityDomain { get; private set; } = null!;
    public Config<int> SerialPmActivityPriority { get; private set; } = null!;
    public Config<bool> SerialRemovable { get; private set; } = null!;
    public Config<bool> SerialConsole { get; private set; } = null!;
    public Config<bool> SerialGdbstub { get; private set; } = null!;
    public Config<string> SerialGdbstubPath { get; private set; } = null!;
    public Config<bool> SerialGdbstubAutoAttach { get; private set; } = null!;
    public Config<int> SerialGdbstubPanicTimeout { get; private set; } = null!;
    public Config<bool> UartHostfs { get; private set; } = null!;
    public Config<string> UartHostfsDevpath { get; private set; } = null!;
    public Config<int> UartHostfsRxbufsize { get; private set; } = null!;
    public Config<int> UartHostfsTxbufsize { get; private set; } = null!;
    public Config<int> UartHostfsDelayUsec { get; private set; } = null!;
    public Config<bool> UartPl011 { get; private set; } = null!;
    public Config<bool> UartXlnxps { get; private set; } = null!;
    public Config<bool> CmsdkUart { get; private set; } = null!;
    public Config<bool> Value16550Uart { get; private set; } = null!;
    public Config<bool> OtherUartSerialdriver { get; private set; } = null!;
    public Config<bool> McuSerial { get; private set; } = null!;
    public Config<bool> RpmsgUart { get; private set; } = null!;
    public Config<bool> RpmsgUartConsole { get; private set; } = null!;
    public Config<bool> RpmsgUartRaw { get; private set; } = null!;
    public Config<bool> RpmsgUartRawConsole { get; private set; } = null!;
    public Config<bool> StandardSerial { get; private set; } = null!;
    public Config<int> SerialNpollwaiters { get; private set; } = null!;
    public Config<bool> SerialIflowcontrol { get; private set; } = null!;
    public Config<bool> SerialRs485control { get; private set; } = null!;
    public Config<bool> SerialOflowcontrol { get; private set; } = null!;
    public Config<bool> SerialTxdma { get; private set; } = null!;
    public Config<bool> SerialRxdma { get; private set; } = null!;
    public Config<bool> SerialIflowcontrolWatermarks { get; private set; } = null!;
    public Config<int> SerialIflowcontrolLowerWatermark { get; private set; } = null!;
    public Config<int> SerialIflowcontrolUpperWatermark { get; private set; } = null!;
    public Config<bool> SerialTiocgicount { get; private set; } = null!;
    public Config<bool> SerialTiocsergstruct { get; private set; } = null!;
    public Config<bool> SerialTermios { get; private set; } = null!;
    public Config<bool> TtyLaunch { get; private set; } = null!;
    public Config<Hex> TtyLaunchChar { get; private set; } = null!;
    public Config<string> TtyLaunchArgs { get; private set; } = null!;
    public Config<int> TtyLaunchPriority { get; private set; } = null!;
    public Config<int> TtyLaunchStacksize { get; private set; } = null!;
    public Choice<TtyLaunchMethod> SelectedTtyLaunchMethod { get; private set; } = null!;
    public Config<string> TtyLaunchEntrypoint { get; private set; } = null!;
    public Config<string> TtyLaunchEntryname { get; private set; } = null!;
    public Config<string> TtyLaunchFilepath { get; private set; } = null!;
    public Config<bool> TtyForcePanic { get; private set; } = null!;
    public Config<Hex> TtyForcePanicChar { get; private set; } = null!;
    public Config<int> TtyForcePanicRepeatCount { get; private set; } = null!;
    public Config<bool> TtySigint { get; private set; } = null!;
    public Config<Hex> TtySigintChar { get; private set; } = null!;
    public Config<bool> TtySigtstp { get; private set; } = null!;
    public Config<Hex> TtySigtstpChar { get; private set; } = null!;
    public Choice<SerialConsole2> SelectedSerialConsole { get; private set; } = null!;
    public SerialUartConfigurationMenu UartConfiguration { get; private set; } = null!;
    public Config<bool> RamUart { get; private set; } = null!;
    public Config<int> RamUartPollingInterval { get; private set; } = null!;
    public Config<int> RamUartBufsize { get; private set; } = null!;
    public Config<bool> RamUart0 { get; private set; } = null!;
    public Config<bool> RamUart0Slave { get; private set; } = null!;
    public Config<bool> RamUart1 { get; private set; } = null!;
    public Config<bool> RamUart1Slave { get; private set; } = null!;
    public Config<bool> RamUart2 { get; private set; } = null!;
    public Config<bool> RamUart2Slave { get; private set; } = null!;
    public Config<string> RamUartBufferSection { get; private set; } = null!;
    public Config<bool> Pseudoterm { get; private set; } = null!;
    public Config<bool> PseudotermSusv1 { get; private set; } = null!;
    public Config<int> PseudotermRxbufsize { get; private set; } = null!;
    public Config<int> PseudotermTxbufsize { get; private set; } = null!;
    public Config<bool> UartBth4 { get; private set; } = null!;
    public Config<int> UartBth4Txbufsize { get; private set; } = null!;
    public Config<int> UartBth4Rxbufsize { get; private set; } = null!;
    public Config<int> UartBth4Npollwaiters { get; private set; } = null!;
    public Config<bool> UartBth5 { get; private set; } = null!;
    public Config<int> UartBth5Txbufsize { get; private set; } = null!;
    public Config<int> UartBth5Txwin { get; private set; } = null!;
    public Config<int> UartBth5Rxbufsize { get; private set; } = null!;
    public Config<int> UartBth5Npollwaiters { get; private set; } = null!;

    internal SerialMenu()
    {
        ArchHaveSerialTermios = this.Config<bool>("ARCH_HAVE_SERIAL_TERMIOS")
            .Default(false);

        ArchHave8bitSerialBufsize = this.Config<bool>("ARCH_HAVE_8BIT_SERIAL_BUFSIZE")
            .Default(false)
            .Help("This is set by ARCH_LDST_16BIT_NOT_ATOMIC if the architecture does\nnot support atomic 16-bit load/store instructions. Receive and transmit\nbuffer sizes are stored in uint8_t (instead of int16_t) variable\nin such case.");

        Serial = this.Config<bool>("SERIAL", isMenu: true)
            .Prompt("Serial Driver Support")
            .Default(true)
            .Help("Front-end character drivers for chip-specific UARTs.  This provide\nsome TTY-like functionality and are commonly used (but not required\nfor) the NuttX system console.  See also include/nuttx/serial/serial.h");

        if (Serial.Value)
        {
            if (Symbols.Pm.Value)
            {
                SerialPmActivityDomain = this.Config<int>("SERIAL_PM_ACTIVITY_DOMAIN")
                    .Prompt("PM activity domain")
                    .Default(0)
                    .Help("When characters are received on a console device, pm_activity()\nwill be called with this PM domain.");
            }

            if (Symbols.Pm.Value)
            {
                SerialPmActivityPriority = this.Config<int>("SERIAL_PM_ACTIVITY_PRIORITY")
                    .Prompt("PM activity priority when receive character")
                    .Default(6)
                    .Help("When characters are received on a console device, pm_activity()\nwill be called with this PM priority.");
            }

            SerialRemovable = this.Config<bool>("SERIAL_REMOVABLE")
                .Default(false);

            SerialConsole = this.Config<bool>("SERIAL_CONSOLE")
                .Default(false);

            if (Symbols.LibGdbstub.Raw)
            {
                SerialGdbstub = this.Config<bool>("SERIAL_GDBSTUB")
                    .Prompt("GDBSTUB Serial support")
                    .Default(false);
            }

            if (SerialGdbstub.Value)
            {
                SerialGdbstubPath = this.Config<string>("SERIAL_GDBSTUB_PATH")
                    .Prompt("GDBSTUB Serial path")
                    .Default("/dev/ttyS1")
                    .Help("The path to the serial device that will be used for GDB stub.");
            }

            if (SerialGdbstub.Value)
            {
                SerialGdbstubAutoAttach = this.Config<bool>("SERIAL_GDBSTUB_AUTO_ATTACH")
                    .Prompt("GDBSTUB Serial Auto attach")
                    .Default(false)
                    .Help("Attach the serial port to gdbstub by default.\nWill cover the GDBSTUB_SERIAL_PATH, that port will only\nbe used for GDB stub.");
            }

            if (SerialGdbstub.Value)
            {
                SerialGdbstubPanicTimeout = this.Config<int>("SERIAL_GDBSTUB_PANIC_TIMEOUT")
                    .Prompt("GDBSTUB Serial panic timeout")
                    .Default(10)
                    .Help("Delay the panic timeout for gdbstub to connect.\n0 will disable the timeout.");
            }

            if (Symbols.FsHostfs.Value)
            {
                UartHostfs = this.Config<bool>("UART_HOSTFS")
                    .Prompt("Use hostfs read/write on UART_HOSTFS_DEVPATH as uart console")
                    .Default(false);
                if (Symbols.UartHostfs.Value)
                {
                    Symbols.SerialRxdma.Value = true;
                    Symbols.SerialTxdma.Value = true;
                }
            }

            if (UartHostfs.Value)
            {
                UartHostfsDevpath = this.Config<string>("UART_HOSTFS_DEVPATH")
                    .Prompt("The host device node that will be used by")
                    .Default("/dev/tty");
            }

            if (UartHostfs.Value)
            {
                UartHostfsRxbufsize = this.Config<int>("UART_HOSTFS_RXBUFSIZE")
                    .Prompt("Uart hostfs receive buffer size")
                    .Default(256);
            }

            if (UartHostfs.Value)
            {
                UartHostfsTxbufsize = this.Config<int>("UART_HOSTFS_TXBUFSIZE")
                    .Prompt("Uart hostfs transmit buffer size")
                    .Default(256);
            }

            if (UartHostfs.Value)
            {
                UartHostfsDelayUsec = this.Config<int>("UART_HOSTFS_DELAY_USEC")
                    .Prompt("Uart hostfs polling interval in microseconds")
                    .Default(1000);
            }

            UartPl011 = this.Config<bool>("UART_PL011", isMenu: true)
                .Prompt("PL011 Chip support")
                .Default(false);

            if (UartPl011.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Serial.SerialPl011Menu>();
            }

            UartXlnxps = this.Config<bool>("UART_XLNXPS", isMenu: true)
                .Prompt("Xilinx UART Peripheral System (XUARTPS) Chip support")
                .Default(false)
                .Help("This option enables support for the Xilinx UART Peripheral System\n(XUARTPS) controller, which is commonly found in Xilinx Zynq-7000\nand Zynq UltraScale+ MPSoC platforms.\n\nThe XUARTPS controller provides full-duplex UART functionality with\nfeatures such as baud rate generation, FIFO buffers, interrupt\nsupport, and hardware flow control (RTS/CTS).\n\nIf you are building a kernel for Xilinx Zynq/Zynq MPSoC platforms\nand need serial communication via the XUARTPS peripheral, say Y here.");

            if (UartXlnxps.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Serial.SerialXlnxpsMenu>();
            }

            CmsdkUart = this.Config<bool>("CMSDK_UART", isMenu: true)
                .Prompt("CMSDK UART Chip support")
                .Default(false);
            if (Symbols.CmsdkUart.Value)
            {
                Symbols.ArchHaveSerialTermios.Value = true;
            }

            if (CmsdkUart.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Serial.SerialCmsdkMenu>();
            }

            Value16550Uart = this.Config<bool>("16550_UART", isMenu: true)
                .Prompt("16550 UART Chip support")
                .Default(false);
            if (Symbols.Value16550Uart.Value)
            {
                Symbols.ArchHaveSerialTermios.Value = true;
            }

            if (Value16550Uart.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Serial.Serial16550Menu>();
            }

            if (Symbols.Pci.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Serial.SerialPciMenu>();
            }

            OtherUartSerialdriver = this.Config<bool>("OTHER_UART_SERIALDRIVER")
                .Default(false);
            if (Symbols.OtherUartSerialdriver.Value)
            {
                Symbols.McuSerial.Value = true;
            }

            McuSerial = this.Config<bool>("MCU_SERIAL")
                .Default(false);

            if (Symbols.Rpmsg.Value)
            {
                RpmsgUart = this.Config<bool>("RPMSG_UART")
                    .Prompt("UART RPMSG support")
                    .Default(false);
                if (Symbols.RpmsgUart.Value)
                {
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.SerialRxdma.Value = true;
                    Symbols.SerialTxdma.Value = true;
                    Symbols.SerialRemovable.Value = true;
                    Symbols.SerialIflowcontrol.Value = true;
                }
            }

            if (RpmsgUart.Value)
            {
                RpmsgUartConsole = this.Config<bool>("RPMSG_UART_CONSOLE")
                    .Prompt("UART RPMSG console support")
                    .Default(false)
                    .Help("Register the UART RPMSG device as /dev/console so that is will be used\nas the console device.\nNOTE: support for this option must be implemented in the board logic by\nsetting the \\\"isconsole\\\" argument in the uart_rpmsg_init() function to true.");
            }

            if (Symbols.Rpmsg.Value)
            {
                RpmsgUartRaw = this.Config<bool>("RPMSG_UART_RAW")
                    .Prompt("UART RPMSG RAW support")
                    .Default(false)
                    .Help("Similar to RPMSG_UART but using data transfer without encapsulation or\nflow control. This implementation is compatible with the upstream linux\nimplementation of tty_rpmsg. This connects to a static service name\n(rpmsg-tty), independent from the local name.");
                if (Symbols.RpmsgUartRaw.Value)
                {
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.SerialRxdma.Value = true;
                    Symbols.SerialTxdma.Value = true;
                    Symbols.SerialRemovable.Value = true;
                }
            }

            if (RpmsgUartRaw.Value)
            {
                RpmsgUartRawConsole = this.Config<bool>("RPMSG_UART_RAW_CONSOLE")
                    .Prompt("UART RPMSG RAW console support")
                    .Default(false)
                    .Help("Register the RAW UART RPMSG device as /dev/console so that is will be used\nas the console device.\nNOTE: support for this option must be implemented in the board logic by\nsetting the \\\"isconsole\\\" argument in the uart_rpmsg_raw_init() function to true.");
            }

            StandardSerial = this.Config<bool>("STANDARD_SERIAL")
                .Prompt("Enable standard \"upper-half\" serial driver")
                .Default(() => McuSerial.Value)
                .Help("Enable the standard, upper-half serial driver used by most MCU serial peripherals.");

            SerialNpollwaiters = this.Config<int>("SERIAL_NPOLLWAITERS")
                .Prompt("Number of poll threads")
                .Default(4)
                .Help("Maximum number of threads than can be waiting for POLL events.\nDefault: 4");

            SerialIflowcontrol = this.Config<bool>("SERIAL_IFLOWCONTROL")
                .Default(false);

            SerialRs485control = this.Config<bool>("SERIAL_RS485CONTROL")
                .Default(false)
                .Help("Use RTS pin to control RS485 direction (Asserted while transmitting).");

            SerialOflowcontrol = this.Config<bool>("SERIAL_OFLOWCONTROL")
                .Default(false);

            SerialTxdma = this.Config<bool>("SERIAL_TXDMA")
                .Default(false);

            SerialRxdma = this.Config<bool>("SERIAL_RXDMA")
                .Default(false);

            if (SerialIflowcontrol.Value)
            {
                SerialIflowcontrolWatermarks = this.Config<bool>("SERIAL_IFLOWCONTROL_WATERMARKS")
                    .Prompt("RX flow control watermarks")
                    .Default(false)
                    .Help("Call the \"lower half\" rxflowcontrol method whenever the number of\ncharacters in the serial RX buffer falls above an upper water mark\nlevel or below a lower watermark level.  The default behavior is to\ncall the rxflowcontrol method only when the RX buffer is empty or\nfull.");
            }

            if (SerialIflowcontrolWatermarks.Value)
            {
                SerialIflowcontrolLowerWatermark = this.Config<int>("SERIAL_IFLOWCONTROL_LOWER_WATERMARK")
                    .Prompt("RX lower Watermark (percent)")
                    .Default(10)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("99"))
                    .Help("Call the rxflowcontrol method then there are this amount (or or less)\ndata buffered in the serial drivers RX buffer.  This is expressed\nas a percentage of the total size of the RX buffer which may vary\nfrom instance-to-instance.");

                SerialIflowcontrolUpperWatermark = this.Config<int>("SERIAL_IFLOWCONTROL_UPPER_WATERMARK")
                    .Prompt("RX upper Watermark (percent)")
                    .Default(90)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("99"))
                    .Help("Call the rxflowcontrol method then there are this amount (or more)\ndata buffered in the serial drivers RX buffer.  This is expressed\nas a percentage of the total size of the RX buffer which may vary\nfrom instance-to-instance.");
            }

            SerialTiocgicount = this.Config<bool>("SERIAL_TIOCGICOUNT")
                .Prompt("Support TIOCGICOUNT (U[S]ART Error Report)")
                .Default(false)
                .Help("The ioctl TIOCGICOUNT is used to collect errors from serial ports\nsuch as frame error, overrun, parity, etc.");

            if (Symbols.DebugFeatures.Value && (McuSerial.Value || Value16550Uart.Value))
            {
                SerialTiocsergstruct = this.Config<bool>("SERIAL_TIOCSERGSTRUCT")
                    .Prompt("Support TIOCSERGSTRUCT")
                    .Default(false)
                    .Help("As a debug option, many serial bottom half drivers support the TIOCSERGSTRUCT\nthat allows you to get the internal driver data structure.  By default, this\nIOCTL is not supported in order to reduce footprint.  But if (1) the driver\nsupports the TIOCSERGSTRUCT ioctl, and (2) this option is selected, then\nsupport for the TIOCSERGSTRUCT will be enabled.");
            }

            if (ArchHaveSerialTermios.Value)
            {
                SerialTermios = this.Config<bool>("SERIAL_TERMIOS")
                    .Prompt("Serial TERMIOS support")
                    .Default(false)
                    .Help("If this is not defined, then the terminal hardware settings\n(baud, parity, flow control) are not configurable at runtime.\nNote: other software settings (echo, \\r\\n<->\\n, break, tcflush)\nare always supported.");
            }

            if (Symbols.SchedHpwork.Value)
            {
                TtyLaunch = this.Config<bool>("TTY_LAUNCH")
                    .Prompt("Enable feature TTY launch program")
                    .Default(false)
                    .Help("If select this, then user can launch a program with a special input.");
            }

            if (TtyLaunch.Value)
            {
                TtyLaunchChar = this.Config<Hex>("TTY_LAUNCH_CHAR")
                    .Prompt("TTY launch program characters")
                    .Default(static () => RuleValue.From("0x12"))
                    .Help("Use Ctrl-R 0x12 inputs to determine whether launch a program");

                TtyLaunchArgs = this.Config<string>("TTY_LAUNCH_ARGS")
                    .Prompt("TTY launch argument list")
                    .Default(static () => Symbols.InitArgs.Raw)
                    .Help("The argument list for user applications. e.g.:\n  \"\\\"arg1\\\",\\\"arg2\\\",\\\"arg3\\\"\"");

                TtyLaunchPriority = this.Config<int>("TTY_LAUNCH_PRIORITY")
                    .Prompt("TTY launch program priority")
                    .Default(static () => Symbols.InitPriority.Raw);

                TtyLaunchStacksize = this.Config<int>("TTY_LAUNCH_STACKSIZE")
                    .Prompt("TTY launch program stack size")
                    .Default(static () => Symbols.InitStacksize.Raw);

                SelectedTtyLaunchMethod = this.Choice<TtyLaunchMethod>(choice =>
                {
                    choice.Prompt("TTY launch method");
                    choice.Default(TtyLaunchMethod.Entry);

                    choice.Option(TtyLaunchMethod.Entry, "TTY_LAUNCH_ENTRY", "TTY launch program");

                    if (!Symbols.BinfmtDisable.Value)
                    {
                        choice.Option(TtyLaunchMethod.File, "TTY_LAUNCH_FILE", "TTY launch file");
                    }
                });

                if (SelectedTtyLaunchMethod.Is(TtyLaunchMethod.Entry))
                {
                    TtyLaunchEntrypoint = this.Config<string>("TTY_LAUNCH_ENTRYPOINT")
                        .Prompt("TTY launch program entry")
                        .Default(static () => Symbols.InitEntrypoint.Raw);
                }

                if (SelectedTtyLaunchMethod.Is(TtyLaunchMethod.Entry))
                {
                    TtyLaunchEntryname = this.Config<string>("TTY_LAUNCH_ENTRYNAME")
                        .Prompt("TTY launch program name")
                        .Default(static () => Symbols.TtyLaunchEntrypoint.Raw);
                }

                if (SelectedTtyLaunchMethod.Is(TtyLaunchMethod.File))
                {
                    TtyLaunchFilepath = this.Config<string>("TTY_LAUNCH_FILEPATH")
                        .Prompt("TTY launch file path")
                        .Default(static () => Symbols.InitFilepath.Raw)
                        .Help("The name of the entry point for user applications.  For the example\napplications this is of the form 'app_main' where 'app' is the application\nname. If not defined, INIT_ENTRYPOINT defaults to \"main\".");
                }
            }

            if (Symbols.DebugFeatures.Value)
            {
                TtyForcePanic = this.Config<bool>("TTY_FORCE_PANIC")
                    .Prompt("Enable TTY force crash")
                    .Default(false)
                    .Help("This is for debugging system busyloop or deadlock, when the shell can't run,\nthen use this force crash the system to see the dumplog.");
            }

            if (TtyForcePanic.Value)
            {
                TtyForcePanicChar = this.Config<Hex>("TTY_FORCE_PANIC_CHAR")
                    .Prompt("TTY force crash characters")
                    .Default(static () => RuleValue.From("0x1F"))
                    .Help("Use Ctrl-? 0x1F inputs to determine whether panic system");
            }

            if (TtyForcePanic.Value)
            {
                TtyForcePanicRepeatCount = this.Config<int>("TTY_FORCE_PANIC_REPEAT_COUNT")
                    .Prompt("TTY force crash repeat count")
                    .Default(1)
                    .Help("Repeat how many times the panic char to determine whether panic system");
            }

            TtySigint = this.Config<bool>("TTY_SIGINT")
                .Prompt("Support SIGINT")
                .Default(false)
                .Help("Whether support Ctrl-c/x event.  Enabled automatically for console\ndevices.  May be enabled for other serial devices using the ISIG bit\nin the Termios c_lflag.\n\nREVISIT:  This implementation is compliant but incomplete.  The\nc_lflag ISIG bit normally enables/disables INTR, QUIT, SUSP, and\nDSUSP character processing.  The relationship between these names,\nstandard signals, and typical key presses are as follows:\n\n  INTR   SIGINT   Ctrl-C  ETX(0x03) Interrupt\n  KILL   SIGKILL  Ctrl-U  NAK(0x15) Kill\n  QUIT   SIGQUIT  Ctrl-\\  FS (0x1c) Quit\n  SUSP   SIGTSTP  Ctrl-Z  SUB(0x1a) Suspend\n  DSUSP  SIGTSTP  Ctrl-Y  EM (0x19) Delayed suspend\n\nAdditional requirements:\n  - SIGKILL cannot be caught or ignored.  Compared to SIGTERM which\n    is like SIGKILL but can be caught or ignored.\n  - SIGQUIT is like SIGINT but causes generation of a core dump\n  - SIGSTOP cannot be caught or ignored.  SIGTSTP is like SIGSTOP but\n    can be caught or ignored.\n  - The delayed suspend (DSUSD) is like suspend (SUPD), except that\n    the suspension is delayed until the next read operation\n\nCtrl-D (EOT 0x04) normally should not generate a signal but, instead,\nshould cause an immediate End-of-File result.");

            if (TtySigint.Value)
            {
                TtySigintChar = this.Config<Hex>("TTY_SIGINT_CHAR")
                    .Prompt("Serial parse SIGINT characters")
                    .Default(static () => RuleValue.From("0x03"), when: () => SerialConsole.Value)
                    .Default(static () => RuleValue.From("0x04"), when: () => !SerialConsole.Value)
                    .Help("Use ASCII 0x03 (Ctrl-c) or 0x04 (ctrl-d) inputs to determine whether\nto send a SIGINT event.  Other characters may also be selected.\n\nREVISIT:  Traditionally Ctrl-C would generate SIGINT.  Ctrl-D is the\nEnd-of-File character that should close the stream.");
            }

            TtySigtstp = this.Config<bool>("TTY_SIGTSTP")
                .Prompt("Support SIGTSTP")
                .Default(false)
                .Help("Whether support Ctrl-z event.  Enabled automatically for console\ndevices.  May be enabled for other serial devices using the ISIG bit\nin the Termios c_lflag.\n\nREVISIT:  This implementation is compliant but incomplete.  The\nc_lflag ISIG bit normally enables/disables INTR, QUIT, SUSP, and\nDSUSP character processing.  The relationship between these names,\nstandard signals, and typical key presses are as follows:\n\n  INTR   SIGINT   Ctrl-C  ETX(0x03) Interrupt\n  KILL   SIGKILL  Ctrl-U  NAK(0x15) Kill\n  QUIT   SIGQUIT  Ctrl-\\  FS (0x1c) Quit\n  SUSP   SIGTSTP  Ctrl-Z  SUB(0x1a) Suspend\n  DSUSP  SIGTSTP  Ctrl-Y  EM (0x19) Delayed suspend\n\nAdditional requirements:\n  - SIGKILL cannot be caught or ignored.  Compared to SIGTERM which\n    is like SIGKILL but can be caught or ignored.\n  - SIGQUIT is like SIGINT but causes generation of a core dump\n  - SIGSTOP cannot be caught or ignored.  SIGTSTP is like SIGSTOP but\n    can be caught or ignored.\n  - The delayed suspend (DSUSD) is like suspend (SUPD), except that\n    the suspension is delayed until the next read operation");

            if (TtySigtstp.Value)
            {
                TtySigtstpChar = this.Config<Hex>("TTY_SIGTSTP_CHAR")
                    .Prompt("Serial parse SIGTSTP characters")
                    .Default(static () => RuleValue.From("0x1a"))
                    .Help("Use ASCII 0x1a (Ctrl-z) input to determine whether to send a SIGTSTP\nevent.  Other characters may also be selected.");
            }

            if (McuSerial.Value)
            {
                SelectedSerialConsole = this.Choice<SerialConsole2>(choice =>
                {
                    choice.Prompt("Serial console");
                    choice.Default(SerialConsole2.NoSerialConsole, when: () => !OtherUartSerialdriver.Value);
                    choice.Default(SerialConsole2.OtherSerialConsole, when: () => OtherUartSerialdriver.Value);

                    if (Symbols.UartSerialdriver.Value)
                    {
                        choice.Option(SerialConsole2.UartSerialConsole, "UART_SERIAL_CONSOLE", "UART");
                        if (choice.Is(SerialConsole2.UartSerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Uart0Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Uart0SerialConsole, "UART0_SERIAL_CONSOLE", "UART0");
                        if (choice.Is(SerialConsole2.Uart0SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Usart0Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Usart0SerialConsole, "USART0_SERIAL_CONSOLE", "USART0");
                        if (choice.Is(SerialConsole2.Usart0SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Uart1Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Uart1SerialConsole, "UART1_SERIAL_CONSOLE", "UART1");
                        if (choice.Is(SerialConsole2.Uart1SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Usart1Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Usart1SerialConsole, "USART1_SERIAL_CONSOLE", "USART1");
                        if (choice.Is(SerialConsole2.Usart1SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Uart2Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Uart2SerialConsole, "UART2_SERIAL_CONSOLE", "UART2");
                        if (choice.Is(SerialConsole2.Uart2SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Usart2Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Usart2SerialConsole, "USART2_SERIAL_CONSOLE", "USART2");
                        if (choice.Is(SerialConsole2.Usart2SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Uart3Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Uart3SerialConsole, "UART3_SERIAL_CONSOLE", "UART3");
                        if (choice.Is(SerialConsole2.Uart3SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Usart3Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Usart3SerialConsole, "USART3_SERIAL_CONSOLE", "USART3");
                        if (choice.Is(SerialConsole2.Usart3SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Uart4Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Uart4SerialConsole, "UART4_SERIAL_CONSOLE", "UART4");
                        if (choice.Is(SerialConsole2.Uart4SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Usart4Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Usart4SerialConsole, "USART4_SERIAL_CONSOLE", "USART4");
                        if (choice.Is(SerialConsole2.Usart4SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Uart5Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Uart5SerialConsole, "UART5_SERIAL_CONSOLE", "UART5");
                        if (choice.Is(SerialConsole2.Uart5SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Usart5Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Usart5SerialConsole, "USART5_SERIAL_CONSOLE", "USART5");
                        if (choice.Is(SerialConsole2.Usart5SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Uart6Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Uart6SerialConsole, "UART6_SERIAL_CONSOLE", "UART6");
                        if (choice.Is(SerialConsole2.Uart6SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Usart6Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Usart6SerialConsole, "USART6_SERIAL_CONSOLE", "USART6");
                        if (choice.Is(SerialConsole2.Usart6SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Uart7Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Uart7SerialConsole, "UART7_SERIAL_CONSOLE", "UART7");
                        if (choice.Is(SerialConsole2.Uart7SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Usart7Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Usart7SerialConsole, "USART7_SERIAL_CONSOLE", "USART7");
                        if (choice.Is(SerialConsole2.Usart7SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Uart8Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Uart8SerialConsole, "UART8_SERIAL_CONSOLE", "UART8");
                        if (choice.Is(SerialConsole2.Uart8SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Usart8Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Usart8SerialConsole, "USART8_SERIAL_CONSOLE", "USART8");
                        if (choice.Is(SerialConsole2.Usart8SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Usart9Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Usart9SerialConsole, "USART9_SERIAL_CONSOLE", "USART8");
                        if (choice.Is(SerialConsole2.Usart9SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Lpuart0Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Lpuart0SerialConsole, "LPUART0_SERIAL_CONSOLE", "LPUART0");
                        if (choice.Is(SerialConsole2.Lpuart0SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Lpuart1Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Lpuart1SerialConsole, "LPUART1_SERIAL_CONSOLE", "LPUART1");
                        if (choice.Is(SerialConsole2.Lpuart1SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Lpuart2Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Lpuart2SerialConsole, "LPUART2_SERIAL_CONSOLE", "LPUART2");
                        if (choice.Is(SerialConsole2.Lpuart2SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Lpuart3Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Lpuart3SerialConsole, "LPUART3_SERIAL_CONSOLE", "LPUART3");
                        if (choice.Is(SerialConsole2.Lpuart3SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Lpuart4Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Lpuart4SerialConsole, "LPUART4_SERIAL_CONSOLE", "LPUART4");
                        if (choice.Is(SerialConsole2.Lpuart4SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Lpuart5Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Lpuart5SerialConsole, "LPUART5_SERIAL_CONSOLE", "LPUART5");
                        if (choice.Is(SerialConsole2.Lpuart5SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Lpuart6Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Lpuart6SerialConsole, "LPUART6_SERIAL_CONSOLE", "LPUART6");
                        if (choice.Is(SerialConsole2.Lpuart6SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Lpuart7Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Lpuart7SerialConsole, "LPUART7_SERIAL_CONSOLE", "LPUART7");
                        if (choice.Is(SerialConsole2.Lpuart7SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Lpuart8Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Lpuart8SerialConsole, "LPUART8_SERIAL_CONSOLE", "LPUART8");
                        if (choice.Is(SerialConsole2.Lpuart8SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Lpuart9Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Lpuart9SerialConsole, "LPUART9_SERIAL_CONSOLE", "LPUART9");
                        if (choice.Is(SerialConsole2.Lpuart9SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Lpuart10Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Lpuart10SerialConsole, "LPUART10_SERIAL_CONSOLE", "LPUART10");
                        if (choice.Is(SerialConsole2.Lpuart10SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Lpuart11Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Lpuart11SerialConsole, "LPUART11_SERIAL_CONSOLE", "LPUART11");
                        if (choice.Is(SerialConsole2.Lpuart11SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Lpuart12Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Lpuart12SerialConsole, "LPUART12_SERIAL_CONSOLE", "LPUART12");
                        if (choice.Is(SerialConsole2.Lpuart12SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Lpuart13Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Lpuart13SerialConsole, "LPUART13_SERIAL_CONSOLE", "LPUART13");
                        if (choice.Is(SerialConsole2.Lpuart13SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Lpuart14Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Lpuart14SerialConsole, "LPUART14_SERIAL_CONSOLE", "LPUART14");
                        if (choice.Is(SerialConsole2.Lpuart14SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Lpuart15Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Lpuart15SerialConsole, "LPUART15_SERIAL_CONSOLE", "LPUART15");
                        if (choice.Is(SerialConsole2.Lpuart15SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Sci0Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Sci0SerialConsole, "SCI0_SERIAL_CONSOLE", "SCI0");
                        if (choice.Is(SerialConsole2.Sci0SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Sci1Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Sci1SerialConsole, "SCI1_SERIAL_CONSOLE", "SCI1");
                        if (choice.Is(SerialConsole2.Sci1SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Sci2Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Sci2SerialConsole, "SCI2_SERIAL_CONSOLE", "SCI2");
                        if (choice.Is(SerialConsole2.Sci2SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Sci3Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Sci3SerialConsole, "SCI3_SERIAL_CONSOLE", "SCI3");
                        if (choice.Is(SerialConsole2.Sci3SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Sci4Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Sci4SerialConsole, "SCI4_SERIAL_CONSOLE", "SCI4");
                        if (choice.Is(SerialConsole2.Sci4SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Sci5Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Sci5SerialConsole, "SCI5_SERIAL_CONSOLE", "SCI5");
                        if (choice.Is(SerialConsole2.Sci5SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Sci6Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Sci6SerialConsole, "SCI6_SERIAL_CONSOLE", "SCI6");
                        if (choice.Is(SerialConsole2.Sci6SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Sci7Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Sci7SerialConsole, "SCI7_SERIAL_CONSOLE", "SCI7");
                        if (choice.Is(SerialConsole2.Sci7SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Sci8Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Sci8SerialConsole, "SCI8_SERIAL_CONSOLE", "SCI8");
                        if (choice.Is(SerialConsole2.Sci8SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Sci9Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Sci9SerialConsole, "SCI9_SERIAL_CONSOLE", "SCI9");
                        if (choice.Is(SerialConsole2.Sci9SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Sci10Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Sci10SerialConsole, "SCI10_SERIAL_CONSOLE", "SCI10");
                        if (choice.Is(SerialConsole2.Sci10SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Sci11Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Sci11SerialConsole, "SCI11_SERIAL_CONSOLE", "SCI11");
                        if (choice.Is(SerialConsole2.Sci11SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    if (Symbols.Sci12Serialdriver.Value)
                    {
                        choice.Option(SerialConsole2.Sci12SerialConsole, "SCI12_SERIAL_CONSOLE", "SCI12");
                        if (choice.Is(SerialConsole2.Sci12SerialConsole))
                        {
                            Symbols.SerialConsole.Value = true;
                        }
                    }

                    choice.Option(SerialConsole2.OtherSerialConsole, "OTHER_SERIAL_CONSOLE", "Other serial console");
                    if (choice.Is(SerialConsole2.OtherSerialConsole))
                    {
                        Symbols.SerialConsole.Value = true;
                    }

                    choice.Option(SerialConsole2.NoSerialConsole, "NO_SERIAL_CONSOLE", "No serial console");
                });
            }

            if (Symbols.UartSerialdriver.Value)
            {
                UartConfiguration = this.Add(new SerialUartConfigurationMenu());
            }

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Serial.SerialUartMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Serial.SerialLpuartMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Serial.SerialUsartMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Serial.SerialSciMenu>();

            RamUart = this.Config<bool>("RAM_UART")
                .Prompt("RAM uart driver")
                .Default(false)
                .Help("It uses the memory block in the kernel as a communication medium,\nwhich can communicate between different processes or different CPUs");
            if (Symbols.RamUart.Value)
            {
                Symbols.SerialRxdma.Value = true;
                Symbols.SerialTxdma.Value = true;
            }

            if (RamUart.Value)
            {
                RamUartPollingInterval = this.Config<int>("RAM_UART_POLLING_INTERVAL")
                    .Prompt("RAM uart buffer check interval")
                    .Default(static () => Symbols.UsecPerTick.Raw)
                    .Help("Interval in milliseconds to check for new data on uart ram buffer");

                RamUartBufsize = this.Config<int>("RAM_UART_BUFSIZE")
                    .Prompt("RAM_UART buffer size")
                    .Default(1024)
                    .Help("The size of the RAM_UART buffer in bytes");

                RamUart0 = this.Config<bool>("RAM_UART0")
                    .Prompt("RAM uart driver 0")
                    .Default(false)
                    .Help("RAM_UART device 0");

                if (RamUart0.Value)
                {
                    RamUart0Slave = this.Config<bool>("RAM_UART0_SLAVE")
                        .Prompt("RAM_UART0 is slave")
                        .Default(false)
                        .Help("The RAM uart0 is slave");
                }

                RamUart1 = this.Config<bool>("RAM_UART1")
                    .Prompt("RAM uart driver 1")
                    .Default(false)
                    .Help("RAM uart device 1");

                if (RamUart1.Value)
                {
                    RamUart1Slave = this.Config<bool>("RAM_UART1_SLAVE")
                        .Prompt("RAM uart1 is slave")
                        .Default(false)
                        .Help("The RAM uart1 is slave");
                }

                RamUart2 = this.Config<bool>("RAM_UART2")
                    .Prompt("RAM uart driver 2")
                    .Default(false)
                    .Help("RAM uart device 2");

                if (RamUart2.Value)
                {
                    RamUart2Slave = this.Config<bool>("RAM_UART2_SLAVE")
                        .Prompt("RAM uart2 is slave")
                        .Default(false)
                        .Help("The RAM uart2 is slave");
                }

                if (RamUart0.Value || RamUart1.Value || RamUart2.Value)
                {
                    RamUartBufferSection = this.Config<string>("RAM_UART_BUFFER_SECTION")
                        .Prompt("RAM uart buffer section name")
                        .Help("The name of the section in the kernel memory block");
                }
            }

            Pseudoterm = this.Config<bool>("PSEUDOTERM", isMenu: true)
                .Prompt("Pseudo-Terminal (PTY) support")
                .Default(false)
                .Help("Enable support support for master and slave pseudo-terminal devices.");
            if (Symbols.Pseudoterm.Value)
            {
                Symbols.Pipes.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }

            if (Pseudoterm.Value)
            {
                PseudotermSusv1 = this.Config<bool>("PSEUDOTERM_SUSV1")
                    .Prompt("SUSv1 style")
                    .Default(true)
                    .Help("PTYs as specified in the Single Unix Specification (SUSv1).\n\nMaster: /dev/ptmx (multiplexor)\nSlave: /dev/pts/N\n\nWhere N is the minor number");

                PseudotermRxbufsize = this.Config<int>("PSEUDOTERM_RXBUFSIZE")
                    .Prompt("Pseudo-Terminal Rx buffer size")
                    .Default(256)
                    .Help("Master-to-slave pipe buffer size.  Default: 256");

                PseudotermTxbufsize = this.Config<int>("PSEUDOTERM_TXBUFSIZE")
                    .Prompt("Pseudo-Terminal Tx buffer size")
                    .Default(256)
                    .Help("Slave-to-master pipe buffer size.  Default: 256");
            }

            if (Symbols.DriversBluetooth.Value)
            {
                UartBth4 = this.Config<bool>("UART_BTH4", isMenu: true)
                    .Prompt("BT H4 UART Pseudo Device")
                    .Default(false)
                    .Help("Enable support for Bluetooth H4 UART Pseudo Device(eg. /dev/ttyHCI).\nThis instantiates a serial-like interface over an existing bluetooth\ncontroller via HCI interface. Useful for external Bluetooth\nstacks working this way instead of the socket based interface.");
            }

            if (UartBth4.Value)
            {
                UartBth4Txbufsize = this.Config<int>("UART_BTH4_TXBUFSIZE")
                    .Prompt("BT H4 UART TX Buffer Size")
                    .Default(2048)
                    .Help("H4 UART TX Buffer Size.  Default: 2048");

                UartBth4Rxbufsize = this.Config<int>("UART_BTH4_RXBUFSIZE")
                    .Prompt("BT H4 UART RX Buffer Size")
                    .Default(8096)
                    .Help("H4 UART RX Buffer Size.  Default: 8096");

                UartBth4Npollwaiters = this.Config<int>("UART_BTH4_NPOLLWAITERS")
                    .Prompt("Number Of Poll Threads")
                    .Default(2)
                    .Help("Maximum number of threads than can be waiting for POLL events.\nDefault: 2");
            }

            if (Symbols.DriversBluetooth.Value)
            {
                UartBth5 = this.Config<bool>("UART_BTH5", isMenu: true)
                    .Prompt("BT H5 UART Pseudo Device")
                    .Default(false)
                    .Help("Enable support for Bluetooth H5 UART Pseudo Device(eg. /dev/ttyHCI).\nThis instantiates a serial-like interface over an existing bluetooth\ncontroller via HCI interface. Useful for external Bluetooth\nstacks working this way instead of the socket based interface.");
            }

            if (UartBth5.Value)
            {
                UartBth5Txbufsize = this.Config<int>("UART_BTH5_TXBUFSIZE")
                    .Prompt("BT H5 UART TX Buffer Size")
                    .Default(2048)
                    .Help("H5 UART TX Buffer Size.  Default: 2048");

                UartBth5Txwin = this.Config<int>("UART_BTH5_TXWIN")
                    .Prompt("BT H5 Uart TX Window Size")
                    .Default(4)
                    .Help("H5 UART TX Window Size.  Default: 4");

                UartBth5Rxbufsize = this.Config<int>("UART_BTH5_RXBUFSIZE")
                    .Prompt("BT H5 Uart RX Buffer Size")
                    .Default(8096)
                    .Help("H5 UART RX Buffer Size.  Default: 8096");

                UartBth5Npollwaiters = this.Config<int>("UART_BTH5_NPOLLWAITERS")
                    .Prompt("Number Of Poll Threads")
                    .Default(2)
                    .Help("Maximum number of threads than can be waiting for POLL events.\nDefault: 2");
            }
        }
    }
}

internal sealed class SerialUartConfigurationMenu : Menu
{
    public Config<int> UartRxbufsize { get; private set; } = null!;
    public Config<int> UartTxbufsize { get; private set; } = null!;
    public Config<int> UartBaud { get; private set; } = null!;
    public Config<int> UartBits { get; private set; } = null!;
    public Config<int> UartParity { get; private set; } = null!;
    public Config<int> Uart2stop { get; private set; } = null!;
    public Config<bool> UartIflowcontrol { get; private set; } = null!;
    public Config<bool> UartOflowcontrol { get; private set; } = null!;
    public Config<bool> UartTxdma { get; private set; } = null!;
    public Config<bool> UartRxdma { get; private set; } = null!;

    internal SerialUartConfigurationMenu() : base("UART Configuration")
    {
        UartRxbufsize = this.Config<int>("UART_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        UartTxbufsize = this.Config<int>("UART_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        UartBaud = this.Config<int>("UART_BAUD")
            .Prompt("BAUD rate")
            .Default(115200)
            .Help("The configured BAUD of the UART.");

        UartBits = this.Config<int>("UART_BITS")
            .Prompt("Character size")
            .Default(8)
            .Help("The number of bits.  Must be either 7 or 8.");

        UartParity = this.Config<int>("UART_PARITY")
            .Prompt("Parity setting")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Uart2stop = this.Config<int>("UART_2STOP")
            .Prompt("use 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");

        UartIflowcontrol = this.Config<bool>("UART_IFLOWCONTROL")
            .Prompt("UART RTS flow control")
            .Default(false)
            .Help("Enable UART RTS flow control");
        if (Symbols.UartIflowcontrol.Value)
        {
            Symbols.SerialIflowcontrol.Value = true;
        }

        UartOflowcontrol = this.Config<bool>("UART_OFLOWCONTROL")
            .Prompt("UART CTS flow control")
            .Default(false)
            .Help("Enable UART CTS flow control");
        if (Symbols.UartOflowcontrol.Value)
        {
            Symbols.SerialOflowcontrol.Value = true;
        }

        UartTxdma = this.Config<bool>("UART_TXDMA")
            .Prompt("UART Tx DMA support")
            .Default(false)
            .Help("Enable Tx DMA transfers on UART");
        if (Symbols.UartTxdma.Value)
        {
            Symbols.SerialTxdma.Value = true;
        }

        UartRxdma = this.Config<bool>("UART_RXDMA")
            .Prompt("UART Rx DMA support")
            .Default(false)
            .Help("Enable Rx DMA transfers on UART");
        if (Symbols.UartRxdma.Value)
        {
            Symbols.SerialRxdma.Value = true;
        }
    }
}
