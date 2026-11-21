using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Imxrt.Teensy4X;

internal sealed class Teensy4XMenu : Menu
{
    public enum BootFlash { Flash }
    public enum BoardConfiguration { Value40, Value41 }
    public Choice<BootFlash> SelectedBootFlash { get; private set; } = null!;
    public Choice<BoardConfiguration> SelectedBoardConfiguration { get; private set; } = null!;
    public Config<bool> ImxrtFlexcan3AsCan0 { get; private set; } = null!;
    public Config<bool> NetUseOtpEthernetMac { get; private set; } = null!;
    public Config<bool> Teensy41PikronBb { get; private set; } = null!;

    internal Teensy4XMenu()
    {
        if (Symbols.ArchBoardTeensy4X.Value)
        {
            SelectedBootFlash = this.Choice<BootFlash>(choice =>
            {
                choice.Prompt("Boot Flash");
                choice.Default(BootFlash.Flash);

                choice.Option(BootFlash.Flash, "TEENSY4_QSPI_FLASH", "QSPI Flash");
            });

            SelectedBoardConfiguration = this.Choice<BoardConfiguration>(choice =>
            {
                choice.Prompt("Board configuration");

                choice.Option(BoardConfiguration.Value40, "TEENSY_40", "Teensy 4.0");

                choice.Option(BoardConfiguration.Value41, "TEENSY_41", "Teensy 4.1");
            });

            ImxrtFlexcan3AsCan0 = this.Config<bool>("IMXRT_FLEXCAN3_AS_CAN0")
                .Prompt("Initialize CAN3 bus as can0")
                .Help("This configuration option ensures that if more that one CAN bus is set on\nthat CAN 3 (with FD capability) will be initialized as can0.");

            NetUseOtpEthernetMac = this.Config<bool>("NET_USE_OTP_ETHERNET_MAC")
                .Prompt("Use Ethernet MAC address stored in OCOTP_MAC0 and OCOTP_MAC1")
                .Help("The teensy 4.1 board has an \"official\" unique MAC address stored in OCOTP (One-Time-Programmable) memory.\nWhen enabling this option, it is read and used when the ethernet peripheral is initialized.\nIf so, the 'ifconfig eth0' HWaddr should start with 04:e9:e5:...\n(the vendor ID of 'PJRC.COM, LLC') when this feature is enabled.\nIt may also be used with other boards that have the OCOTP programmed with a valid MAC.");

            if (SelectedBoardConfiguration.Is(BoardConfiguration.Value41))
            {
                Teensy41PikronBb = this.Config<bool>("TEENSY_41_PIKRON_BB")
                    .Prompt("Base board for Teensy 4.1 configuration")
                    .Help("Configuration pikron-bb contains setup for open hardware based board for Teensy 4.1. This option\nsets up HW pinout as ADC channels for example.");
            }
        }
    }
}
