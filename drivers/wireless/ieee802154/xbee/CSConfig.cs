using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Wireless.Ieee802154.Xbee;

internal sealed class XbeeMenu : Menu
{
    public Config<Hex> XbeeDefaultPrefix0 { get; private set; } = null!;
    public Config<Hex> XbeeDefaultPrefix1 { get; private set; } = null!;
    public Config<Hex> XbeeDefaultPrefix2 { get; private set; } = null!;
    public Config<Hex> XbeeDefaultPrefix3 { get; private set; } = null!;
    public Config<int> Ieee802154XbeeFrequency { get; private set; } = null!;
    public Config<int> XbeeNetdevRecvrprio { get; private set; } = null!;
    public Config<bool> XbeeLockupWorkaround { get; private set; } = null!;

    internal XbeeMenu()
    {
        if (Symbols.Ieee802154Xbee.Value)
        {
            XbeeDefaultPrefix0 = this.Config<Hex>("XBEE_DEFAULT_PREFIX_0")
                .Prompt("IPv6 Prefix 0")
                .Default(static () => RuleValue.From("0xfe80"))
                .Help("First section of IPv6 Prefix");

            XbeeDefaultPrefix1 = this.Config<Hex>("XBEE_DEFAULT_PREFIX_1")
                .Prompt("IPv6 Prefix 1")
                .Default(static () => RuleValue.From("0x0000"))
                .Help("Second section of IPv6 Prefix");

            XbeeDefaultPrefix2 = this.Config<Hex>("XBEE_DEFAULT_PREFIX_2")
                .Prompt("IPv6 Prefix 2")
                .Default(static () => RuleValue.From("0x0000"))
                .Help("Third section of IPv6 Prefix");

            XbeeDefaultPrefix3 = this.Config<Hex>("XBEE_DEFAULT_PREFIX_3")
                .Prompt("IPv6 Prefix 3")
                .Default(static () => RuleValue.From("0x0000"))
                .Help("Fourth section of IPv6 Prefix");

            Ieee802154XbeeFrequency = this.Config<int>("IEEE802154_XBEE_FREQUENCY")
                .Prompt("SPI Frequency for XBee Radio")
                .Default(2000000)
                .Help("SPI SLCK frequency in Hz");

            XbeeNetdevRecvrprio = this.Config<int>("XBEE_NETDEV_RECVRPRIO")
                .Prompt("Priority of frame receiver registered with the MAC layer")
                .Default(1)
                .Help("When the MAC layer receives an incoming data frame, it passes the frame\nto registered receivers, in order of receiver priority, until one of the\nreceivers claim the frame.\n\nAn example case would be when 6LoWPAN and the MAC character driver are\nenabled. Both have receivers registered with the MAC. The 6LoWPAN layer\nshould get assigned a higher priority than the character driver. In this\ncase, the 6LoWPAN receiver will receive the frame first. If the frame is\na 6LoWPAN frame, it will claim the frame and the MAC will not pass the\nframe to any additional receivers. If it does not claim the frame, the\nMAC layer will call the next highest priority receiver, in this case,\nthe MAC character driver (which should always be lowest priority since\nit is a \"catch-all\" type receiver).");

            XbeeLockupWorkaround = this.Config<bool>("XBEE_LOCKUP_WORKAROUND")
                .Prompt("Enable workaround to counteract XBee lockup")
                .Default(true)
                .Help("When receiving large amounts of data over the XBee, there is some probability\nthat the XBee will lockup and stop sending us data over SPI. In most cases,\nquerying the XBee will get it out of this state and communication will resume.\nIn some cases however, the XBee will freeze completely and won't ever respond\nto our queries.\n\nThis workaround periodically queries the XBee if there hasn't been any\nrecent interaction. Additionally, if any query does not get a response\nafter 10 attempts, the XBee is reset.");
        }
    }
}
