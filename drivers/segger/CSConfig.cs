using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Segger;

internal sealed class SeggerMenu : Menu
{
    public SeggerRttDriversMenu RttDrivers { get; private set; } = null!;

    internal SeggerMenu()
    {
        RttDrivers = this.Add(new SeggerRttDriversMenu());
    }
}

internal sealed class SeggerRttDriversMenu : Menu
{
    public enum SeggerRttMode { NoBlockSkip, NoBlockTrim, BlockIfFifoFull }
    public Config<bool> SeggerRtt { get; private set; } = null!;
    public Config<string> SeggerSysviewTargetSource { get; private set; } = null!;
    public Config<string> SeggerRttSection { get; private set; } = null!;
    public Config<string> SeggerRttBufferSection { get; private set; } = null!;
    public Config<int> SeggerRttCpuCacheLineSize { get; private set; } = null!;
    public Config<bool> SeggerRttUncachedOffVariable { get; private set; } = null!;
    public Config<int> SeggerRttUncachedOff { get; private set; } = null!;
    public Config<int> SeggerRttMaxNumUpBuffers { get; private set; } = null!;
    public Config<int> SeggerRttMaxNumDownBuffers { get; private set; } = null!;
    public Config<int> SeggerRttBufferSizeUp { get; private set; } = null!;
    public Config<int> SeggerRttBufferSizeDown { get; private set; } = null!;
    public Config<int> SeggerRtt1BufferSizeUp { get; private set; } = null!;
    public Config<int> SeggerRtt1BufferSizeDown { get; private set; } = null!;
    public Config<int> SeggerRtt2BufferSizeUp { get; private set; } = null!;
    public Config<int> SeggerRtt2BufferSizeDown { get; private set; } = null!;
    public Choice<SeggerRttMode> SelectedSeggerRttMode { get; private set; } = null!;
    public Config<bool> StreamRtt { get; private set; } = null!;
    public Config<bool> SyslogRtt { get; private set; } = null!;
    public Config<int> SyslogRttChannel { get; private set; } = null!;
    public Config<bool> SerialRtt { get; private set; } = null!;
    public Config<int> SerialRttPollingInterval { get; private set; } = null!;
    public Config<bool> SerialRtt0 { get; private set; } = null!;
    public Config<bool> SerialRtt1 { get; private set; } = null!;
    public Config<bool> SerialRtt2 { get; private set; } = null!;
    public Config<bool> SerialRttConsole { get; private set; } = null!;
    public Config<int> SerialRttConsoleChannel { get; private set; } = null!;
    public Config<bool> NoteRtt { get; private set; } = null!;
    public Config<int> NoteRttChannel { get; private set; } = null!;
    public Config<int> NoteRttBufferSizeUp { get; private set; } = null!;
    public Config<bool> SeggerSysview { get; private set; } = null!;
    public Config<int> SeggerSysviewRttChannel { get; private set; } = null!;
    public Config<int> SeggerSysviewRttBufferSize { get; private set; } = null!;
    public Config<int> SeggerSysviewRamBase { get; private set; } = null!;
    public Config<bool> SeggerSysviewPostMortem { get; private set; } = null!;

    internal SeggerRttDriversMenu() : base("Segger RTT drivers")
    {
        SeggerRtt = this.Config<bool>("SEGGER_RTT")
            .Help("Enable Segger J-Link RTT libraries for platforms that support it.\nSelection of this option enables use of RTT for various subsystems.\nNote that by enabling this option, RTT buffers consume more RAM.");

        if (SeggerRtt.Value)
        {
            SeggerSysviewTargetSource = this.Config<string>("SEGGER_SYSVIEW_TARGET_SOURCE")
                .Prompt("Segger SystemView target sources version")
                .Default("356")
                .Help("The Segger SystemView target sources version to use.");

            SeggerRttSection = this.Config<string>("SEGGER_RTT_SECTION")
                .Prompt("Segger RTT Control Block Section")
                .Default("")
                .Help("Declare _SEGGER_RTT global variable in the specific data section.");

            SeggerRttBufferSection = this.Config<string>("SEGGER_RTT_BUFFER_SECTION")
                .Prompt("Segger RTT Buffer Block Section")
                .Default(static () => Symbols.SeggerRttSection.Raw)
                .Help("Declare _acUpBuffer/_acDownBuffer global variables in the specific\ndata section.");

            SeggerRttCpuCacheLineSize = this.Config<int>("SEGGER_RTT_CPU_CACHE_LINE_SIZE")
                .Prompt("Segger RTT Cache Line Size")
                .Default(0)
                .Help("Largest cache line size (in bytes) in the target system.");

            SeggerRttUncachedOffVariable = this.Config<bool>("SEGGER_RTT_UNCACHED_OFF_VARIABLE")
                .Default(false)
                .Help("Converting the macro for Segger RTT uncached offset to variable representation");

            if (!SeggerRttUncachedOffVariable.Value)
            {
                SeggerRttUncachedOff = this.Config<int>("SEGGER_RTT_UNCACHED_OFF")
                    .Prompt("Segger RTT uncached offset")
                    .Default(0)
                    .Help("Address alias where RTT CB and buffers can be accessed uncached");
            }

            SeggerRttMaxNumUpBuffers = this.Config<int>("SEGGER_RTT_MAX_NUM_UP_BUFFERS")
                .Prompt("Segger RTT Maximum Number of UP Buffers")
                .Default(3)
                .Help("Number of up-buffers (T->H) available on this target");

            SeggerRttMaxNumDownBuffers = this.Config<int>("SEGGER_RTT_MAX_NUM_DOWN_BUFFERS")
                .Prompt("Segger RTT Maximum Number of Down Buffers")
                .Default(static () => Symbols.SeggerRttMaxNumUpBuffers.Raw)
                .Help("Number of down-buffers (H->T) available on this target");

            SeggerRttBufferSizeUp = this.Config<int>("SEGGER_RTT_BUFFER_SIZE_UP")
                .Prompt("Segger RTT UP Buffer Size")
                .Default(1024)
                .Help("Size of the buffer for terminal output of target, up to host");

            SeggerRttBufferSizeDown = this.Config<int>("SEGGER_RTT_BUFFER_SIZE_DOWN")
                .Prompt("Segger RTT Down Buffer Size")
                .Default(16)
                .Help("Size of the buffer for terminal input to target from host (Usually keyboard input)");

            if (Symbols.SeggerRttMaxNumUpBuffers.Raw >= RuleValue.From("2"))
            {
                SeggerRtt1BufferSizeUp = this.Config<int>("SEGGER_RTT1_BUFFER_SIZE_UP")
                    .Prompt("Segger RTT Channel 1 UP Buffer Size")
                    .Default(static () => Symbols.SeggerRttBufferSizeUp.Raw)
                    .Help("Size of the buffer for channel 1 output of target, up to host");
            }

            if (Symbols.SeggerRttMaxNumDownBuffers.Raw >= RuleValue.From("2"))
            {
                SeggerRtt1BufferSizeDown = this.Config<int>("SEGGER_RTT1_BUFFER_SIZE_DOWN")
                    .Prompt("Segger RTT Channel 1 DOWN Buffer Size")
                    .Default(static () => Symbols.SeggerRttBufferSizeDown.Raw)
                    .Help("Size of the buffer for channel 1 input to target from host");
            }

            if (Symbols.SeggerRttMaxNumUpBuffers.Raw >= RuleValue.From("3"))
            {
                SeggerRtt2BufferSizeUp = this.Config<int>("SEGGER_RTT2_BUFFER_SIZE_UP")
                    .Prompt("Segger RTT Channel 2 UP Buffer Size")
                    .Default(static () => Symbols.SeggerRttBufferSizeUp.Raw)
                    .Help("Size of the buffer for channel 2 output of target, up to host");
            }

            if (Symbols.SeggerRttMaxNumDownBuffers.Raw >= RuleValue.From("3"))
            {
                SeggerRtt2BufferSizeDown = this.Config<int>("SEGGER_RTT2_BUFFER_SIZE_DOWN")
                    .Prompt("Segger RTT Channel 2 Down Buffer Size")
                    .Default(static () => Symbols.SeggerRttBufferSizeDown.Raw)
                    .Help("Size of the buffer for channel 2 input to target from host");
            }

            SelectedSeggerRttMode = this.Choice<SeggerRttMode>(choice =>
            {
                choice.Prompt("SEGGER_RTT_MODE");
                choice.Default(SeggerRttMode.NoBlockSkip);

                choice.Option(SeggerRttMode.NoBlockSkip, "SEGGER_RTT_MODE_NO_BLOCK_SKIP", "Skip. Do not block, output nothing. (Default)");

                choice.Option(SeggerRttMode.NoBlockTrim, "SEGGER_RTT_MODE_NO_BLOCK_TRIM", "Trim: Do not block, output as much as fits.");

                choice.Option(SeggerRttMode.BlockIfFifoFull, "SEGGER_RTT_MODE_BLOCK_IF_FIFO_FULL", "Block: Wait until there is space in the buffer.");
            });
        }

        StreamRtt = this.Config<bool>("STREAM_RTT")
            .Prompt("Stream to/from Segger J-Link RTT")
            .Default(false)
            .Help("Use Segger J-Link RTT as a stream input and output.");
        if (Symbols.StreamRtt.Value)
        {
            Symbols.SeggerRtt.Value = true;
        }

        SyslogRtt = this.Config<bool>("SYSLOG_RTT")
            .Prompt("Log to Segger J-Link RTT")
            .Default(false)
            .Help("Use Segger J-Link RTT as a SYSLOG output device.");
        if (Symbols.SyslogRtt.Value)
        {
            Symbols.SeggerRtt.Value = true;
        }

        if (SyslogRtt.Value)
        {
            SyslogRttChannel = this.Config<int>("SYSLOG_RTT_CHANNEL")
                .Prompt("SYSLOG RTT channel")
                .Default(0)
                .Help("SYSLOG RTT channel number");
        }

        SerialRtt = this.Config<bool>("SERIAL_RTT")
            .Default(false)
            .Help("This option is used to enable RTT serial device\nIn Segger RTT serial driver, RTT channel buffer and serial DMA buffer are shared,\nSo you cannot use RTT stream to operate it");
        if (Symbols.SerialRtt.Value)
        {
            Symbols.SeggerRtt.Value = true;
            Symbols.SerialRxdma.Value = true;
            Symbols.SerialTxdma.Value = true;
        }

        if (SerialRtt.Value)
        {
            SerialRttPollingInterval = this.Config<int>("SERIAL_RTT_POLLING_INTERVAL")
                .Prompt("Segger RTT serial pilling interval (us)")
                .Default(static () => Symbols.UsecPerTick.Raw)
                .Help("This option is used to configure the RTT serial polling interval");
        }

        if (Symbols.Serial.Value)
        {
            SerialRtt0 = this.Config<bool>("SERIAL_RTT0")
                .Prompt("Segger RTT serial for channel 0")
                .Default(false)
                .Help("This option is used to enable the serial driver of channel 0");
            if (Symbols.SerialRtt0.Value)
            {
                Symbols.SerialRtt.Value = true;
            }
        }

        if (Symbols.Serial.Value)
        {
            SerialRtt1 = this.Config<bool>("SERIAL_RTT1")
                .Prompt("Segger RTT serial for channel 1")
                .Default(false)
                .Help("This option is used to enable the serial driver of channel 1");
            if (Symbols.SerialRtt1.Value)
            {
                Symbols.SerialRtt.Value = true;
            }
        }

        if (Symbols.Serial.Value)
        {
            SerialRtt2 = this.Config<bool>("SERIAL_RTT2")
                .Prompt("Segger RTT serial for channel 2")
                .Default(false)
                .Help("This option is used to enable the serial driver of channel 2");
            if (Symbols.SerialRtt2.Value)
            {
                Symbols.SerialRtt.Value = true;
            }
        }

        if (SerialRtt.Value)
        {
            SerialRttConsole = this.Config<bool>("SERIAL_RTT_CONSOLE")
                .Prompt("Segger RTT console support")
                .Default(true)
                .Help("If this opsion is selected, then RTT channel can be used as console");
        }

        if (SerialRtt.Value && SerialRttConsole.Value)
        {
            SerialRttConsoleChannel = this.Config<int>("SERIAL_RTT_CONSOLE_CHANNEL")
                .Prompt("Segger RTT console channel")
                .Default(0, when: () => SerialRtt0.Value)
                .Default(1, when: () => SerialRtt1.Value)
                .Default(2, when: () => SerialRtt2.Value)
                .Default(-1)
                .Help("Select RTT console channel, using RTT channel 0 by default.\nThe buffer size of RTT channel 0 is configured by SEGGER_RTT_BUFFER_SIZE_UP/DOWN\nYou need to turn off other console devices before using Segger RTT console");
        }

        if (Symbols.DriversNote.Value)
        {
            NoteRtt = this.Config<bool>("NOTE_RTT")
                .Prompt("Note RTT driver, write note into Segger J-Link RTTLog")
                .Default(false)
                .Help("If this option is selected, then jlink rtt is enabled to capture\nscheduler instrumentation data.");

            if (NoteRtt.Value)
            {
                NoteRttChannel = this.Config<int>("NOTE_RTT_CHANNEL")
                    .Prompt("Note RTT driver, Segger J-Link stream channel")
                    .Default(0)
                    .Help("Channel of notertt jlink stream channel");

                NoteRttBufferSizeUp = this.Config<int>("NOTE_RTT_BUFFER_SIZE_UP")
                    .Prompt("Note RTT driver, Segger J-Link buffer size")
                    .Default(1024)
                    .Help("Buffer size config for notertt jlink config buffer");
            }

            SeggerSysview = this.Config<bool>("SEGGER_SYSVIEW")
                .Prompt("Note SEGGER SystemView driver")
                .Help("SystemView is a real-time recording and visualization tool for embedded\nsystems that reveals the true runtime behavior of an application,\ngoing far deeper than the system insights provided by debuggers. This is\nparticularly effective when developing and working with complex embedded\nsystems comprising multiple threads and interrupts. SystemView can ensure\nunintended interactions and resource conflicts.");
            if (Symbols.SeggerSysview.Value)
            {
                Symbols.SeggerRtt.Value = true;
            }

            if (SeggerSysview.Value)
            {
                SeggerSysviewRttChannel = this.Config<int>("SEGGER_SYSVIEW_RTT_CHANNEL")
                    .Prompt("Segger System View RTT channel")
                    .Default(0)
                    .Help("The RTT channel number for SystemView, zero find the unused one.");

                SeggerSysviewRttBufferSize = this.Config<int>("SEGGER_SYSVIEW_RTT_BUFFER_SIZE")
                    .Prompt("Segger System View buffer size")
                    .Default(static () => Symbols.SeggerRttBufferSizeUp.Raw)
                    .Help("Number of bytes that SystemView uses for the RTT buffer.");

                SeggerSysviewRamBase = this.Config<int>("SEGGER_SYSVIEW_RAM_BASE")
                    .Prompt("Segger System View Ram Base")
                    .Default(0)
                    .Help("The lowest RAM address used for IDs");

                SeggerSysviewPostMortem = this.Config<bool>("SEGGER_SYSVIEW_POST_MORTEM")
                    .Prompt("Segger System View post-mortem mode")
                    .Default(false)
                    .Help("Configures the System View to record continuously in circular buffer");
            }
        }
    }
}
