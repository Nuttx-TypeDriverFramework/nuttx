using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Mm.Iob;

internal sealed class IobMenu : Menu
{
    public IobCommonIOBufferSupportMenu CommonIOBufferSupport { get; private set; } = null!;

    internal IobMenu()
    {
        CommonIOBufferSupport = this.Add(new IobCommonIOBufferSupportMenu());
    }
}

internal sealed class IobCommonIOBufferSupportMenu : Menu
{
    public Config<bool> MmIob { get; private set; } = null!;
    public Config<int> IobNbuffers { get; private set; } = null!;
    public Config<int> IobBufsize { get; private set; } = null!;
    public Config<int> IobAlignment { get; private set; } = null!;
    public Config<string> IobSection { get; private set; } = null!;
    public Config<int> IobNchains { get; private set; } = null!;
    public Config<int> IobThrottle { get; private set; } = null!;
    public Config<bool> IobNotifier { get; private set; } = null!;
    public Config<int> IobNotifierDiv { get; private set; } = null!;
    public Config<bool> IobAlloc { get; private set; } = null!;
    public Config<bool> IobDebug { get; private set; } = null!;

    internal IobCommonIOBufferSupportMenu() : base("Common I/O Buffer Support")
    {
        MmIob = this.Config<bool>("MM_IOB")
            .Prompt("Enable generic I/O buffer support")
            .Default(false)
            .Help("This setting will build the common I/O buffer (IOB) support\nlibrary.");

        if (MmIob.Value)
        {
            IobNbuffers = this.Config<int>("IOB_NBUFFERS")
                .Prompt("Number of pre-allocated I/O buffers")
                .Default(36, when: static () => Symbols.NetWriteBuffers.Value)
                .Default(24, when: static () => !Symbols.NetWriteBuffers.Value && Symbols.NetReadahead.Value)
                .Default(8, when: static () => !Symbols.NetWriteBuffers.Value && !Symbols.NetReadahead.Value)
                .Help("Each packet is represented by a series of small I/O buffers in a\nchain.  This setting determines the number of preallocated I/O\nbuffers available for packet data.");

            IobBufsize = this.Config<int>("IOB_BUFSIZE")
                .Prompt("Payload size of one I/O buffer")
                .Range(static () => RuleValue.From("196"), static () => RuleValue.From("65535"), when: static () => (RuleValue)(Symbols.NetTcpSelectiveAck.Value && Symbols.NetIpv6.Value) & Symbols.Rndis.Raw)
                .Range(static () => RuleValue.From("128"), static () => RuleValue.From("65535"), when: static () => Symbols.NetTcpSelectiveAck.Value && (Symbols.NetIpv4.Value || Symbols.NetIpv6.Value))
                .Default(196)
                .Help("Each packet is represented by a series of small I/O buffers in a\nchain.  This setting determines the data payload each preallocated\nI/O buffer.");

            IobAlignment = this.Config<int>("IOB_ALIGNMENT")
                .Prompt("Alignment size of each I/O buffer")
                .Default(4)
                .Help("The member io_data of all I/O buffers is aligned to the value\nspecified by this configuration.");

            IobSection = this.Config<string>("IOB_SECTION")
                .Prompt("The section where iob buffer is located")
                .Help("The section where iob buffer is located.\nThe section must be zero-initialized on system boot.");

            IobNchains = this.Config<int>("IOB_NCHAINS")
                .Prompt("Number of pre-allocated I/O buffer chain heads")
                .Default(0, when: static () => !Symbols.NetReadahead.Value)
                .Default(static () => Symbols.IobNbuffers.Raw, when: static () => Symbols.NetReadahead.Value)
                .Help("These tiny nodes are used as \"containers\" to support queueing of\nI/O buffer chains.  This will limit the number of I/O transactions\nthat can be \"in-flight\" at any give time.  The default value of\nzero disables this features.\n\nThese generic I/O buffer chain containers are not currently used\nby any logic in NuttX.  That is because their other specialized\nI/O buffer chain containers that also carry a payload of usage\nspecific information.\n\nNote: TCP and UDP don't use this.\nNote: ICMP/ICMPv6 and CAN use this.");

            IobThrottle = this.Config<int>("IOB_THROTTLE")
                .Prompt("I/O buffer throttle value")
                .Default(0, when: static () => !Symbols.NetWriteBuffers.Value || !Symbols.NetReadahead.Value)
                .Default(8, when: static () => Symbols.NetWriteBuffers.Value && Symbols.NetReadahead.Value)
                .Help("TCP write buffering and read-ahead buffer use the same pool of free\nI/O buffers.  In order to prevent uncontrolled incoming TCP packets\nfrom hogging all of the available, pre-allocated I/O buffers, a\nthrottling value is required.  This throttle value assures that\nI/O buffers will be denied to the read-ahead logic before TCP writes\nare halted.");

            if (Symbols.SchedWorkqueue.Value)
            {
                IobNotifier = this.Config<bool>("IOB_NOTIFIER")
                    .Prompt("Support IOB notifications")
                    .Default(false)
                    .Help("Enable building of IOB notifier logic that will execute a worker\nfunction on the high priority work queue when an IOB is available.\nThis is is a general purpose notifier, but was developed specifically to\nsupport poll() logic where the poll must wait for an IOB to become\navailable.");
                if (Symbols.IobNotifier.Value)
                {
                    Symbols.WqueueNotifier.Value = true;
                }
            }

            if (IobNotifier.Value)
            {
                IobNotifierDiv = this.Config<int>("IOB_NOTIFIER_DIV")
                    .Prompt("Notification divider")
                    .Default(4)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("64"))
                    .Help("IOBs may become available at very high rates and the resulting\nnotification processing can be substantial even if there is nothing\nwaiting for a free IOB.  This divider will reduce that rate of\nnotification.  This must be an even power of two.  Supported values\ninclude:  1, 2, 4, 8, 16, 32, 64.  The default value of 4 means that\na notification will be sent only when there are a multiple of 4 IOBs\navailable.");
            }

            IobAlloc = this.Config<bool>("IOB_ALLOC")
                .Prompt("Dynamic I/O buffer allocation")
                .Default(false)
                .Help("This option will enable dynamic I/O buffer allocation");

            if (Symbols.DebugFeatures.Value && !Symbols.SyslogBuffer.Value)
            {
                IobDebug = this.Config<bool>("IOB_DEBUG")
                    .Prompt("Force I/O buffer debug")
                    .Default(false)
                    .Help("This option will force debug output from I/O buffer logic.  This\nis not normally something that would want to do but is convenient\nif you are debugging the I/O buffer logic and do not want to get\noverloaded with other un-related debug output.\n\nNOTE that this selection is not available if IOBs are being used\nto syslog buffering logic (CONFIG_SYSLOG_BUFFER=y)!");
            }
        }
    }
}
