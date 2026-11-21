using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32FdcanMenu : Menu
{
    public enum FdcanCharacterDriverOrSocketCANSupport { Chardriver, Socket }
    public enum Fdcan1FrameFormat { Iso118981, NonisoFormat }
    public enum Fdcan1Mode { Classic, Fd, FdBrs }
    public enum Fdcan2FrameFormat { Iso118981, NonisoFormat }
    public enum Fdcan2Mode { Classic, Fd, FdBrs }
    public enum FdcanLoopbackMode { Internal, External }
    public enum FdcanWorkQueueSelection { Lpwork, Hpwork }
    public enum Fdcan3FrameFormat { Iso118981, NonisoFormat }
    public enum Fdcan3Mode { Classic, Fd, FdBrs }
    public Stm32FdcanFdcanDriverConfigurationMenu FdcanDriverConfiguration { get; private set; } = null!;
    public Choice<FdcanCharacterDriverOrSocketCANSupport> SelectedFdcanCharacterDriverOrSocketCANSupport { get; private set; } = null!;
    public Choice<Fdcan1FrameFormat> SelectedFdcan1FrameFormat { get; private set; } = null!;
    public Choice<Fdcan1Mode> SelectedFdcan1Mode { get; private set; } = null!;
    public Choice<Fdcan2FrameFormat> SelectedFdcan2FrameFormat { get; private set; } = null!;
    public Choice<Fdcan2Mode> SelectedFdcan2Mode { get; private set; } = null!;
    public Config<bool> Stm32FdcanRegdebug { get; private set; } = null!;
    public Config<bool> Stm32FdcanQueueMode { get; private set; } = null!;
    public Config<bool> Stm32FdcanLoopback { get; private set; } = null!;
    public Choice<FdcanLoopbackMode> SelectedFdcanLoopbackMode { get; private set; } = null!;
    public Choice<FdcanWorkQueueSelection> SelectedFdcanWorkQueueSelection { get; private set; } = null!;
    public Config<bool> Stm32Fdcan1Loopback { get; private set; } = null!;
    public Config<int> Stm32Fdcan1Bitrate { get; private set; } = null!;
    public Config<bool> Stm32Fdcan1AutoBitTiming { get; private set; } = null!;
    public Config<int> Stm32Fdcan1Ntseg1 { get; private set; } = null!;
    public Config<int> Stm32Fdcan1Ntseg2 { get; private set; } = null!;
    public Config<int> Stm32Fdcan1Nsjw { get; private set; } = null!;
    public Config<int> Stm32Fdcan1Dbitrate { get; private set; } = null!;
    public Config<int> Stm32Fdcan1Dtseg1 { get; private set; } = null!;
    public Config<int> Stm32Fdcan1Dtseg2 { get; private set; } = null!;
    public Config<int> Stm32Fdcan1Dsjw { get; private set; } = null!;
    public Config<bool> Stm32Fdcan2Loopback { get; private set; } = null!;
    public Config<int> Stm32Fdcan2Bitrate { get; private set; } = null!;
    public Config<bool> Stm32Fdcan2AutoBitTiming { get; private set; } = null!;
    public Config<int> Stm32Fdcan2Ntseg1 { get; private set; } = null!;
    public Config<int> Stm32Fdcan2Ntseg2 { get; private set; } = null!;
    public Config<int> Stm32Fdcan2Nsjw { get; private set; } = null!;
    public Config<int> Stm32Fdcan2Dbitrate { get; private set; } = null!;
    public Config<int> Stm32Fdcan2Dtseg1 { get; private set; } = null!;
    public Config<int> Stm32Fdcan2Dtseg2 { get; private set; } = null!;
    public Config<int> Stm32Fdcan2Dsjw { get; private set; } = null!;
    public Choice<Fdcan3FrameFormat> SelectedFdcan3FrameFormat { get; private set; } = null!;
    public Choice<Fdcan3Mode> SelectedFdcan3Mode { get; private set; } = null!;
    public Config<bool> Stm32Fdcan3Loopback { get; private set; } = null!;
    public Config<int> Stm32Fdcan3Bitrate { get; private set; } = null!;
    public Config<int> Stm32Fdcan3Ntseg1 { get; private set; } = null!;
    public Config<int> Stm32Fdcan3Ntseg2 { get; private set; } = null!;
    public Config<int> Stm32Fdcan3Nsjw { get; private set; } = null!;
    public Config<int> Stm32Fdcan3Dbitrate { get; private set; } = null!;
    public Config<int> Stm32Fdcan3Dtseg1 { get; private set; } = null!;
    public Config<int> Stm32Fdcan3Dtseg2 { get; private set; } = null!;
    public Config<int> Stm32Fdcan3Dsjw { get; private set; } = null!;

    internal Stm32FdcanMenu()
    {
        if (Symbols.Stm32HaveFdcanH7.Value && (Symbols.Stm32Fdcan1.Value || Symbols.Stm32Fdcan2.Value || Symbols.Stm32Fdcan3.Value))
        {
            FdcanDriverConfiguration = this.Add(new Stm32FdcanFdcanDriverConfigurationMenu());
        }

        if (Symbols.Stm32Fdcan.Value)
        {
            SelectedFdcanCharacterDriverOrSocketCANSupport = this.Choice<FdcanCharacterDriverOrSocketCANSupport>(choice =>
            {
                choice.Prompt("FDCAN character driver or SocketCAN support");
                choice.Default(FdcanCharacterDriverOrSocketCANSupport.Chardriver);

                choice.Option(FdcanCharacterDriverOrSocketCANSupport.Chardriver, "STM32_FDCAN_CHARDRIVER", "STM32 FDCAN character driver support");
                if (choice.Is(FdcanCharacterDriverOrSocketCANSupport.Chardriver))
                {
                    Symbols.ArchHaveCanErrors.Value = true;
                    Symbols.Can.Value = true;
                }

                choice.Option(FdcanCharacterDriverOrSocketCANSupport.Socket, "STM32_FDCAN_SOCKET", "STM32 FDCAN SocketCAN support");
                if (choice.Is(FdcanCharacterDriverOrSocketCANSupport.Socket))
                {
                    Symbols.NetCanHaveErrors.Value = true;
                    Symbols.NetCanHaveCanfd.Value = true;
                }
            });
        }

        if (Symbols.Stm32Fdcan1.Value)
        {
            SelectedFdcan1FrameFormat = this.Choice<Fdcan1FrameFormat>(choice =>
            {
                choice.Prompt("FDCAN1 frame format");
                choice.Default(Fdcan1FrameFormat.Iso118981);

                choice.Option(Fdcan1FrameFormat.Iso118981, "STM32_FDCAN1_ISO11898_1", "ISO11898-1")
                    .Help("Enable ISO11898-1 frame format");

                choice.Option(Fdcan1FrameFormat.NonisoFormat, "STM32_FDCAN1_NONISO_FORMAT", "Non ISO")
                    .Help("Enable Non ISO, Bosch CAN FD Specification V1.0");
            });

            SelectedFdcan1Mode = this.Choice<Fdcan1Mode>(choice =>
            {
                choice.Prompt("FDCAN1 mode");
                choice.Default(Fdcan1Mode.Classic);

                choice.Option(Fdcan1Mode.Classic, "STM32_FDCAN1_CLASSIC", "Classic CAN")
                    .Help("Enable Classic CAN mode");

                if (Symbols.CanFd.Value || Symbols.NetCanCanfd.Value)
                {
                    choice.Option(Fdcan1Mode.Fd, "STM32_FDCAN1_FD", "CAN FD")
                        .Help("Enable CAN FD mode");
                }

                if (Symbols.CanFd.Value || Symbols.NetCanCanfd.Value)
                {
                    choice.Option(Fdcan1Mode.FdBrs, "STM32_FDCAN1_FD_BRS", "CAN FD with fast bit rate switching")
                        .Help("Enable CAN FD mode with fast bit rate switching mode.");
                }
            });
        }

        if (Symbols.Stm32Fdcan2.Value)
        {
            SelectedFdcan2FrameFormat = this.Choice<Fdcan2FrameFormat>(choice =>
            {
                choice.Prompt("FDCAN2 frame format");
                choice.Default(Fdcan2FrameFormat.Iso118981);

                choice.Option(Fdcan2FrameFormat.Iso118981, "STM32_FDCAN2_ISO11898_1", "ISO11898-1")
                    .Help("Enable ISO11898-1 frame format");

                choice.Option(Fdcan2FrameFormat.NonisoFormat, "STM32_FDCAN2_NONISO_FORMAT", "Non ISO")
                    .Help("Enable Non ISO, Bosch CAN FD Specification V1.0");
            });

            SelectedFdcan2Mode = this.Choice<Fdcan2Mode>(choice =>
            {
                choice.Prompt("FDCAN2 mode");
                choice.Default(Fdcan2Mode.Classic);

                choice.Option(Fdcan2Mode.Classic, "STM32_FDCAN2_CLASSIC", "Classic CAN")
                    .Help("Enable Classic CAN mode");

                if (Symbols.CanFd.Value || Symbols.NetCanCanfd.Value)
                {
                    choice.Option(Fdcan2Mode.Fd, "STM32_FDCAN2_FD", "CAN FD")
                        .Help("Enable CAN FD mode");
                }

                if (Symbols.CanFd.Value || Symbols.NetCanCanfd.Value)
                {
                    choice.Option(Fdcan2Mode.FdBrs, "STM32_FDCAN2_FD_BRS", "CAN FD with fast bit rate switching")
                        .Help("Enable CAN FD mode with fast bit rate switching mode.");
                }
            });
        }

        if (Symbols.Stm32Fdcan.Value && (Symbols.DebugCanInfo.Value || Symbols.DebugNetInfo.Value))
        {
            Stm32FdcanRegdebug = this.Config<bool>("STM32_FDCAN_REGDEBUG")
                .Prompt("FDCAN register-level debug")
                .Help("Output detailed register-level CAN device debug information.\nRequires also CONFIG_DEBUG_CAN_INFO.");
        }

        if (Symbols.Stm32Fdcan.Value)
        {
            Stm32FdcanQueueMode = this.Config<bool>("STM32_FDCAN_QUEUE_MODE")
                .Prompt("FDCAN QUEUE mode (vs FIFO mode)");
        }

        if (Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Fdcan.Raw)
        {
            Stm32FdcanLoopback = this.Config<bool>("STM32_FDCAN_LOOPBACK")
                .Prompt("Enable FDCAN loopback mode")
                .Default(false)
                .Help("Enable the FDCAN local loopback mode for testing purposes.\nRequires a further choice of internal or external loopback mode.");
        }

        if (Stm32FdcanLoopback.Value)
        {
            SelectedFdcanLoopbackMode = this.Choice<FdcanLoopbackMode>(choice =>
            {
                choice.Prompt("FDCAN Loopback Mode");
                choice.Default(FdcanLoopbackMode.Internal);

                choice.Option(FdcanLoopbackMode.Internal, "STM32_FDCAN_LOOPBACK_INTERNAL", "Internal loopback mode")
                    .Help("Enable internal loopback mode, where both Tx and Rx are\ndisconnected from the CAN bus.  This can be used for a \"Hot Selftest\",\nmeaning the FDCAN can be used without affecting a running CAN bus.\n\nAll transmitted frames are treated as received frames and processed\naccordingly.");

                choice.Option(FdcanLoopbackMode.External, "STM32_FDCAN_LOOPBACK_EXTERNAL", "External loopback mode")
                    .Help("Enable external loopback mode, where the Rx pin is disconnected from\nthe CAN bus but the Tx pin remains connected.\n\nAll transmitted frames are treated as received frames and processed\naccordingly.");
            });
        }

        if (Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Fdcan.Raw)
        {
            SelectedFdcanWorkQueueSelection = this.Choice<FdcanWorkQueueSelection>(choice =>
            {
                choice.Prompt("FDCAN WorkQueue Selection");
                choice.Default(FdcanWorkQueueSelection.Lpwork);

                choice.Option(FdcanWorkQueueSelection.Lpwork, "STM32_FDCAN_LPWORK", "Use LP work queue")
                    .Help("Use the low-priority (LP) work queue for reception and transmission\nof new frames and for processing of transmission timeouts.");

                choice.Option(FdcanWorkQueueSelection.Hpwork, "STM32_FDCAN_HPWORK", "Use HP work queue")
                    .Help("Use the high-priority (HP) work queue for reception and transmission\nof new frames and for processing of transmission timeouts.");
            });
        }

        if (Symbols.Stm32Fdcan1.Value)
        {
            Stm32Fdcan1Loopback = this.Config<bool>("STM32_FDCAN1_LOOPBACK")
                .Prompt("Enable FDCAN1 loopback mode")
                .Help("Enable the FDCAN1 local loopback mode for testing purposes.");

            Stm32Fdcan1Bitrate = this.Config<int>("STM32_FDCAN1_BITRATE")
                .Prompt("FDCAN1 bitrate")
                .Default(500000)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1000000"))
                .Help("FDCAN1 bitrate in bits per second.  Required if STM32_FDCAN1 is defined.");

            if (Symbols.ArchChipStm32h5.Value)
            {
                Stm32Fdcan1AutoBitTiming = this.Config<bool>("STM32_FDCAN1_AUTO_BIT_TIMING")
                    .Prompt("FDCAN1 automatic bit timing")
                    .Default(true)
                    .Help("Automatically determine FDCAN1 bit timing (nominal and data)\nbased on bitrate.");
            }

            if (!Stm32Fdcan1AutoBitTiming.Value)
            {
                this.Comment("FDCAN1 nominal bit timing");

                Stm32Fdcan1Ntseg1 = this.Config<int>("STM32_FDCAN1_NTSEG1")
                    .Prompt("FDCAN1 NTSEG1 (PropSeg + PhaseSeg1)")
                    .Default(6)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("256"))
                    .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

                Stm32Fdcan1Ntseg2 = this.Config<int>("STM32_FDCAN1_NTSEG2")
                    .Prompt("FDCAN1 NTSEG2 (PhaseSeg2)")
                    .Default(7)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("128"))
                    .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

                Stm32Fdcan1Nsjw = this.Config<int>("STM32_FDCAN1_NSJW")
                    .Prompt("FDCAN1 synchronization jump width")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("128"))
                    .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");
            }

            if (Symbols.CanFd.Value && SelectedFdcan1Mode.Is(Fdcan1Mode.FdBrs))
            {
                Stm32Fdcan1Dbitrate = this.Config<int>("STM32_FDCAN1_DBITRATE")
                    .Prompt("FDCAN1 data bitrate")
                    .Default(2000000)
                    .Help("FDCAN1 bitrate in bits per second.  Required if operating in FD mode with bit rate switching (BRS).");
            }

            if (Symbols.CanFd.Value && SelectedFdcan1Mode.Is(Fdcan1Mode.FdBrs) && !Stm32Fdcan1AutoBitTiming.Value)
            {
                this.Comment("FDCAN1 data bit timing");

                Stm32Fdcan1Dtseg1 = this.Config<int>("STM32_FDCAN1_DTSEG1")
                    .Prompt("FDCAN1 DTSEG1 (PropSeg + PhaseSeg1 of data phase)")
                    .Default(4)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("31"))
                    .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

                Stm32Fdcan1Dtseg2 = this.Config<int>("STM32_FDCAN1_DTSEG2")
                    .Prompt("FDCAN1 DTSEG2 (PhaseSeg2 of data phase)")
                    .Default(4)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("15"))
                    .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

                Stm32Fdcan1Dsjw = this.Config<int>("STM32_FDCAN1_DSJW")
                    .Prompt("FDCAN1 fast synchronization jump width")
                    .Default(2)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("15"))
                    .Help("The duration of a synchronization jump is Tcan_clk x DSJW.");
            }
        }

        if (Symbols.Stm32Fdcan2.Value)
        {
            Stm32Fdcan2Loopback = this.Config<bool>("STM32_FDCAN2_LOOPBACK")
                .Prompt("Enable FDCAN2 loopback mode")
                .Help("Enable the FDCAN2 local loopback mode for testing purposes.");

            Stm32Fdcan2Bitrate = this.Config<int>("STM32_FDCAN2_BITRATE")
                .Prompt("FDCAN2 bitrate")
                .Default(500000)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1000000"))
                .Help("FDCAN2 bitrate in bits per second.  Required if STM32_FDCAN2 is defined.");

            if (Symbols.ArchChipStm32h5.Value)
            {
                Stm32Fdcan2AutoBitTiming = this.Config<bool>("STM32_FDCAN2_AUTO_BIT_TIMING")
                    .Prompt("FDCAN2 automatic bit timing")
                    .Default(true)
                    .Help("Automatically determine FDCAN2 bit timing (nominal and data)\nbased on bitrate.");
            }

            if (!Stm32Fdcan2AutoBitTiming.Value)
            {
                this.Comment("FDCAN2 nominal bit timing");

                Stm32Fdcan2Ntseg1 = this.Config<int>("STM32_FDCAN2_NTSEG1")
                    .Prompt("FDCAN2 NTSEG1 (PropSeg + PhaseSeg1)")
                    .Default(6)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("256"))
                    .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

                Stm32Fdcan2Ntseg2 = this.Config<int>("STM32_FDCAN2_NTSEG2")
                    .Prompt("FDCAN2 NTSEG2 (PhaseSeg2)")
                    .Default(7)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("128"))
                    .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

                Stm32Fdcan2Nsjw = this.Config<int>("STM32_FDCAN2_NSJW")
                    .Prompt("FDCAN2 synchronization jump width")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("128"))
                    .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");
            }

            if (Symbols.CanFd.Value && SelectedFdcan2Mode.Is(Fdcan2Mode.FdBrs))
            {
                Stm32Fdcan2Dbitrate = this.Config<int>("STM32_FDCAN2_DBITRATE")
                    .Prompt("FDCAN2 data bitrate")
                    .Default(2000000)
                    .Help("FDCAN2 bitrate in bits per second.  Required if operating in FD mode with bit rate switching (BRS).");
            }

            if (Symbols.CanFd.Value && SelectedFdcan2Mode.Is(Fdcan2Mode.FdBrs) && !Stm32Fdcan2AutoBitTiming.Value)
            {
                this.Comment("FDCAN2 data bit timing");

                Stm32Fdcan2Dtseg1 = this.Config<int>("STM32_FDCAN2_DTSEG1")
                    .Prompt("FDCAN2 DTSEG1 (PropSeg + PhaseSeg1 of data phase)")
                    .Default(4)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("31"))
                    .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

                Stm32Fdcan2Dtseg2 = this.Config<int>("STM32_FDCAN2_DTSEG2")
                    .Prompt("FDCAN2 DTSEG2 (PhaseSeg2 of data phase)")
                    .Default(4)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("15"))
                    .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

                Stm32Fdcan2Dsjw = this.Config<int>("STM32_FDCAN2_DSJW")
                    .Prompt("FDCAN2 fast synchronization jump width")
                    .Default(2)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("15"))
                    .Help("The duration of a synchronization jump is Tcan_clk x DSJW.");
            }
        }

        if (Symbols.Stm32Fdcan3.Value)
        {
            SelectedFdcan3FrameFormat = this.Choice<Fdcan3FrameFormat>(choice =>
            {
                choice.Prompt("FDCAN3 frame format");
                choice.Default(Fdcan3FrameFormat.Iso118981);

                choice.Option(Fdcan3FrameFormat.Iso118981, "STM32_FDCAN3_ISO11898_1", "ISO11898-1")
                    .Help("Enable ISO11898-1 frame format");

                choice.Option(Fdcan3FrameFormat.NonisoFormat, "STM32_FDCAN3_NONISO_FORMAT", "Non ISO")
                    .Help("Enable Non ISO, Bosch CAN FD Specification V1.0");
            });

            SelectedFdcan3Mode = this.Choice<Fdcan3Mode>(choice =>
            {
                choice.Prompt("FDCAN3 mode");
                choice.Default(Fdcan3Mode.Classic);

                choice.Option(Fdcan3Mode.Classic, "STM32_FDCAN3_CLASSIC", "Classic CAN")
                    .Help("Enable Classic CAN mode");

                if (Symbols.CanFd.Value || Symbols.NetCanCanfd.Value)
                {
                    choice.Option(Fdcan3Mode.Fd, "STM32_FDCAN3_FD", "CAN FD")
                        .Help("Enable CAN FD mode");
                }

                if (Symbols.CanFd.Value || Symbols.NetCanCanfd.Value)
                {
                    choice.Option(Fdcan3Mode.FdBrs, "STM32_FDCAN3_FD_BRS", "CAN FD with fast bit rate switching")
                        .Help("Enable CAN FD mode with fast bit rate switching mode.");
                }
            });

            Stm32Fdcan3Loopback = this.Config<bool>("STM32_FDCAN3_LOOPBACK")
                .Prompt("Enable FDCAN3 loopback mode")
                .Default(false)
                .Help("Enable the FDCAN3 local loopback mode for testing purposes.");

            Stm32Fdcan3Bitrate = this.Config<int>("STM32_FDCAN3_BITRATE")
                .Prompt("FDCAN3 bitrate")
                .Default(500000)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1000000"))
                .Help("FDCAN3 bitrate in bits per second.  Required if STM32_FDCAN3 is defined.");

            this.Comment("FDCAN3 nominal bit timing");

            Stm32Fdcan3Ntseg1 = this.Config<int>("STM32_FDCAN3_NTSEG1")
                .Prompt("FDCAN3 NTSEG1 (PropSeg + PhaseSeg1)")
                .Default(6)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("256"), when: static () => Symbols.Stm32Stm32g4xxx.Value)
                .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

            Stm32Fdcan3Ntseg2 = this.Config<int>("STM32_FDCAN3_NTSEG2")
                .Prompt("FDCAN3 NTSEG2 (PhaseSeg2)")
                .Default(7)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("128"), when: static () => Symbols.Stm32Stm32g4xxx.Value)
                .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

            Stm32Fdcan3Nsjw = this.Config<int>("STM32_FDCAN3_NSJW")
                .Prompt("FDCAN3 synchronization jump width")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("128"), when: static () => Symbols.Stm32Stm32g4xxx.Value)
                .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

            if (Symbols.CanFd.Value && SelectedFdcan3Mode.Is(Fdcan3Mode.FdBrs))
            {
                Stm32Fdcan3Dbitrate = this.Config<int>("STM32_FDCAN3_DBITRATE")
                    .Prompt("FDCAN3 data bitrate")
                    .Default(2000000)
                    .Help("FDCAN3 bitrate in bits per second.  Required if operating in FD mode with bit rate switching (BRS).");
            }

            if (Symbols.CanFd.Value && SelectedFdcan3Mode.Is(Fdcan3Mode.FdBrs))
            {
                this.Comment("FDCAN3 data bit timing");

                Stm32Fdcan3Dtseg1 = this.Config<int>("STM32_FDCAN3_DTSEG1")
                    .Prompt("FDCAN3 DTSEG1 (PropSeg + PhaseSeg1 of data phase)")
                    .Default(4)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("31"), when: static () => Symbols.Stm32Stm32g4xxx.Value)
                    .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

                Stm32Fdcan3Dtseg2 = this.Config<int>("STM32_FDCAN3_DTSEG2")
                    .Prompt("FDCAN3 DTSEG2 (PhaseSeg2 of data phase)")
                    .Default(4)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("15"), when: static () => Symbols.Stm32Stm32g4xxx.Value)
                    .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

                Stm32Fdcan3Dsjw = this.Config<int>("STM32_FDCAN3_DSJW")
                    .Prompt("FDCAN3 fast synchronization jump width")
                    .Default(2)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("15"), when: static () => Symbols.Stm32Stm32g4xxx.Value)
                    .Help("The duration of a synchronization jump is Tcan_clk x DSJW.");
            }
        }
    }
}

internal sealed class Stm32FdcanFdcanDriverConfigurationMenu : Menu
{
    public Stm32FdcanFdcan1ConfigurationMenu Fdcan1Configuration { get; private set; } = null!;
    public Stm32FdcanFdcan2ConfigurationMenu Fdcan2Configuration { get; private set; } = null!;
    public Stm32FdcanFdcan3ConfigurationMenu Fdcan3Configuration { get; private set; } = null!;

    internal Stm32FdcanFdcanDriverConfigurationMenu() : base("FDCAN Driver Configuration")
    {
        if (Symbols.Stm32Fdcan1.Value)
        {
            Fdcan1Configuration = this.Add(new Stm32FdcanFdcan1ConfigurationMenu());
        }

        if (Symbols.Stm32Fdcan2.Value)
        {
            Fdcan2Configuration = this.Add(new Stm32FdcanFdcan2ConfigurationMenu());
        }

        if (Symbols.Stm32Fdcan3.Value)
        {
            Fdcan3Configuration = this.Add(new Stm32FdcanFdcan3ConfigurationMenu());
        }
    }
}

internal sealed class Stm32FdcanFdcan1ConfigurationMenu : Menu
{
    public Config<int> Fdcan1Bitrate { get; private set; } = null!;
    public Config<int> Fdcan1ArbiBitrate { get; private set; } = null!;
    public Config<int> Fdcan1DataBitrate { get; private set; } = null!;

    internal Stm32FdcanFdcan1ConfigurationMenu() : base("FDCAN1 Configuration")
    {
        if (!Symbols.NetCanCanfd.Value)
        {
            Fdcan1Bitrate = this.Config<int>("FDCAN1_BITRATE")
                .Prompt("FDCAN1 CAN bitrate")
                .Default(100000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Fdcan1ArbiBitrate = this.Config<int>("FDCAN1_ARBI_BITRATE")
                .Prompt("FDCAN1 CAN FD arbitration phase bitrate")
                .Default(100000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Fdcan1DataBitrate = this.Config<int>("FDCAN1_DATA_BITRATE")
                .Prompt("FDCAN1 CAN FD data phase bitrate")
                .Default(4000000);
        }
    }
}

internal sealed class Stm32FdcanFdcan2ConfigurationMenu : Menu
{
    public Config<int> Fdcan2Bitrate { get; private set; } = null!;
    public Config<int> Fdcan2ArbiBitrate { get; private set; } = null!;
    public Config<int> Fdcan2DataBitrate { get; private set; } = null!;

    internal Stm32FdcanFdcan2ConfigurationMenu() : base("FDCAN2 Configuration")
    {
        if (!Symbols.NetCanCanfd.Value)
        {
            Fdcan2Bitrate = this.Config<int>("FDCAN2_BITRATE")
                .Prompt("FDCAN2 CAN bitrate")
                .Default(100000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Fdcan2ArbiBitrate = this.Config<int>("FDCAN2_ARBI_BITRATE")
                .Prompt("FDCAN2 CAN FD arbitration phase bitrate")
                .Default(100000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Fdcan2DataBitrate = this.Config<int>("FDCAN2_DATA_BITRATE")
                .Prompt("FDCAN2 CAN FD data phase bitrate")
                .Default(4000000);
        }
    }
}

internal sealed class Stm32FdcanFdcan3ConfigurationMenu : Menu
{
    public Config<int> Fdcan3Bitrate { get; private set; } = null!;
    public Config<int> Fdcan3ArbiBitrate { get; private set; } = null!;
    public Config<int> Fdcan3DataBitrate { get; private set; } = null!;

    internal Stm32FdcanFdcan3ConfigurationMenu() : base("FDCAN3 Configuration")
    {
        if (!Symbols.NetCanCanfd.Value)
        {
            Fdcan3Bitrate = this.Config<int>("FDCAN3_BITRATE")
                .Prompt("FDCAN3 CAN bitrate")
                .Default(1000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Fdcan3ArbiBitrate = this.Config<int>("FDCAN3_ARBI_BITRATE")
                .Prompt("FDCAN3 CAN FD arbitration phase bitrate")
                .Default(1000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Fdcan3DataBitrate = this.Config<int>("FDCAN3_DATA_BITRATE")
                .Prompt("FDCAN3 CAN FD data phase bitrate")
                .Default(4000000);
        }
    }
}
