using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Net.Nat;

internal sealed class NatMenu : Menu
{
    public enum Nat44Type { FullCone, Symmetric }
    public enum Nat66Type { FullCone, Symmetric }
    public Config<bool> NetNat { get; private set; } = null!;
    public Config<bool> NetNat44 { get; private set; } = null!;
    public Choice<Nat44Type> SelectedNat44Type { get; private set; } = null!;
    public Config<bool> NetNat66 { get; private set; } = null!;
    public Choice<Nat66Type> SelectedNat66Type { get; private set; } = null!;
    public Config<int> NetNatHashBits { get; private set; } = null!;
    public Config<int> NetNatTcpExpireSec { get; private set; } = null!;
    public Config<int> NetNatUdpExpireSec { get; private set; } = null!;
    public Config<int> NetNatIcmpExpireSec { get; private set; } = null!;
    public Config<int> NetNatICMPv6ExpireSec { get; private set; } = null!;
    public Config<int> NetNatEntryReclaimSec { get; private set; } = null!;

    internal NatMenu()
    {
        if (Symbols.NetIpforward.Value)
        {
            NetNat = this.Config<bool>("NET_NAT")
                .Prompt("Network Address Translation (NAT)")
                .Default(false)
                .Help("Enable or disable Network Address Translation (NAT) function.\n\nNote: When forwarding IPv4 packet and applying NAT, NAT may be\napplied directly on a single I/O buffer containing L3 packet header,\nand NAT may need a continuous buffer of at least 68 Bytes\n(IPv4 20B + ICMP 8B + IPv4 20B + TCP 20B). And 108 Bytes for IPv6.");
        }

        if (Symbols.NetIpv4.Value && NetNat.Value)
        {
            if (Symbols.IobBufsize.Raw >= RuleValue.From("68"))
            {
                NetNat44 = this.Config<bool>("NET_NAT44")
                    .Prompt("IPv4-to-IPv4 NAT (NAT44)")
                    .Default(true);
            }
        }

        if (NetNat44.Value)
        {
            SelectedNat44Type = this.Choice<Nat44Type>(choice =>
            {
                choice.Prompt("NAT44 Type");
                choice.Default(Nat44Type.FullCone);

                choice.Option(Nat44Type.FullCone, "NET_NAT44_FULL_CONE", "Full Cone NAT")
                    .Help("Full Cone NAT is easier to traverse than Symmetric NAT, and uses\nless resources than Symmetric NAT.");

                choice.Option(Nat44Type.Symmetric, "NET_NAT44_SYMMETRIC", "Symmetric NAT")
                    .Help("Symmetric NAT will be safer than Full Cone NAT, be more difficult\nto traverse, and has more entries which may lead to heavier load.");
            });
        }

        if (Symbols.NetIpv6.Value && NetNat.Value)
        {
            if (Symbols.IobBufsize.Raw >= RuleValue.From("108"))
            {
                NetNat66 = this.Config<bool>("NET_NAT66")
                    .Prompt("IPv6-to-IPv6 NAT (NAT66)")
                    .Default(true);
            }
        }

        if (NetNat66.Value)
        {
            SelectedNat66Type = this.Choice<Nat66Type>(choice =>
            {
                choice.Prompt("NAT66 Type");
                choice.Default(Nat66Type.FullCone);

                choice.Option(Nat66Type.FullCone, "NET_NAT66_FULL_CONE", "Full Cone NAT")
                    .Help("Full Cone NAT is easier to traverse than Symmetric NAT, and uses\nless resources than Symmetric NAT.");

                choice.Option(Nat66Type.Symmetric, "NET_NAT66_SYMMETRIC", "Symmetric NAT")
                    .Help("Symmetric NAT will be safer than Full Cone NAT, be more difficult\nto traverse, and has more entries which may lead to heavier load.");
            });
        }

        if (NetNat.Value)
        {
            NetNatHashBits = this.Config<int>("NET_NAT_HASH_BITS")
                .Prompt("The bits of NAT entry hashtable")
                .Default(5)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("10"))
                .Help("The hashtable of NAT entries will have (1 << bits) buckets.");
        }

        if (NetNat.Value)
        {
            NetNatTcpExpireSec = this.Config<int>("NET_NAT_TCP_EXPIRE_SEC")
                .Prompt("TCP NAT entry expiration seconds")
                .Default(86400)
                .Help("The expiration time for idle TCP entry in NAT.\n\nNote: The default value 86400 is suggested by RFC2663, Section 2.6,\nPage 5.");
        }

        if (NetNat.Value)
        {
            NetNatUdpExpireSec = this.Config<int>("NET_NAT_UDP_EXPIRE_SEC")
                .Prompt("UDP NAT entry expiration seconds")
                .Default(240)
                .Help("The expiration time for idle UDP entry in NAT.\n\nNote: RFC2663 (Section 2.6, Page 5) suggests that non-TCP sessions\nthat have not been used for a couple of minutes can be assumed to be\nterminated.");
        }

        if (NetNat.Value)
        {
            NetNatIcmpExpireSec = this.Config<int>("NET_NAT_ICMP_EXPIRE_SEC")
                .Prompt("ICMP NAT entry expiration seconds")
                .Default(60)
                .Help("The expiration time for idle ICMP entry in NAT.\n\nNote: The default value 60 is suggested by RFC5508, Section 3.2,\nPage 8.");
        }

        if (NetNat.Value)
        {
            NetNatICMPv6ExpireSec = this.Config<int>("NET_NAT_ICMPv6_EXPIRE_SEC")
                .Prompt("ICMPv6 NAT entry expiration seconds")
                .Default(60)
                .Help("The expiration time for idle ICMPv6 entry in NAT.");
        }

        if (NetNat.Value)
        {
            NetNatEntryReclaimSec = this.Config<int>("NET_NAT_ENTRY_RECLAIM_SEC")
                .Prompt("The time to auto reclaim all expired entries")
                .Default(3600)
                .Help("The time to auto reclaim all expired entries. A value of zero will\ndisable auto reclaiming.\n\nNote: Expired entries will be automatically reclaimed when matching\ninbound/outbound entries, so this config does not have significant\nimpact when NAT is normally used, but very useful when the hashtable\nis big and there are only a few connections using NAT (which will\nonly trigger reclaiming on a few chains in hashtable).");
        }
    }
}
