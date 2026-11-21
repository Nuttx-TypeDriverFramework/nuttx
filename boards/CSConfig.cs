using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards;

internal sealed class BoardsMenu : Menu
{
    public enum SelectTargetBoard { Amber, ArduinoMega2560, ElegooMega2560r3, ArduinoDue, ArduinoR4Minima, XiaoRa4m1, ArduinoM0, ArtyA7, Avr32dev1, AvrdxBreadxavr, Axoloti, Bl602evb, C5471evm, CircuitExpress, Clicker2Stm32, Cloudctrl, Demos92s12nec64, DkTm4c129x, Ea3131, Ea3152, Eagle100, Efm32g8xxstk, Efm32ggStk3700, Ekklm3s9b96, Emw3162, Quickfeather, Esp32AudioKit, Esp32Devkitc, HeltecWifiLora32, Tlsr8278adk80d, Esp32Ethernetkit, Esp32Lyrat, Esp32PicoKit, Esp32Sparrowkit, Esp32Wroverkit, Esp322432s028, LilygoTbeamLoraGps, TtgoLoraEsp32, TtgoT5v2Esp32, TtgoTDisplayEsp32, Esp32c3LegacyDevkit, Esp32c3LegacyDevkitRust1, Esp32c3Devkit, Esp32c3Xiao, Esp32C3Zero, Esp32s2Kaluga1, Esp32s2Saola1, FranzininhoWifi, Esp32s3Devkit, Esp32s38048s043, Esp32s3Eye, Esp32s3LcdEv, Esp32s3Lhcbit, Esp32s3Xiao, Esp32s3Box, Esp32s3Korvo2, Esp32s3Meadow, Esp32s3LckfbSzpi, Esp32s3WsLcd128, Esp32c6Devkitc, Esp32c6Devkitm, Esp32c6Xiao, Esp32h2Devkit, Esp32p4FunctionEvBoard, Esp32p4PicoWifiWareshare, EtStm32Stamp, Ez80f910200kitg, Ez80f910200zco, FireStm32, ChipkitWifire, FlipnclickPic32mz, FlipnclickSam3x, FreedomK28f, FreedomK64f, FreedomK66f, FreedomKl25z, FreedomKl26z, Gd32f450zkEval, Gd32f450zkAiotbox, Gd32f470zkAiotbox, Gd32f470zkEval, Gd32f470ikEval, Hifive1Revb, HyminiStm32v, Imxrt1020Evk, Imxrt1050Evk, ArcxSocketGrid, Imxrt1060Evk, Imxrt1064Evk, Imxrt1170Evk, Imx93Qsb, Imx95Evk, MrNavq95b, Lc823450Xgevk, Lincoln60, KwikstikK40, LaunchxlCc1310, LaunchxlCc1312r1, LaunchxlTms57004, Lm3s6432s2e, Lm3s6965ek, Lm3s8962ek, Lm4f120Launchpad, Lpcxpresso, LpcxpressoLpc54628, Bambino200e, Lpc1766stk, Lpc4088Devkit, Lpc4088Quickstart, Lpc4330Xplorer, Lpc4337Ws, Lpc4357Evb, Lpc4370Link2, LxCpu, MaixBit, SmartlC906, IcicleMpfs, M100pfsevpMpfs, Max32660Evsys, Makerlisp, Maple, Mbed, Mcb1700, Mcu123Lpc214x, Mega1284pXplained, MetroM4, Mirtoo, Micropendous3, MisocQemu, MisocVerilator, Mizar32a, MoteinoMega, Moxa, Ne64badge, NtosdDm320, Nrf52832Dk, Nrf52Feather, Nrf52832Sparkfun, Nrf52832Mdk, Nrf52840Dk, Nrf52840Dongle, XiaoNrf52840, ArduinoNano33ble, ArduinoNano33bleRev2, Thingy52, Nrf5340Dk, Nrf5340AudioDk, Thingy53, Nrf9160Dk, Thingy91, Thingy91Nrf52, Nrf9160DkNrf52, NutinyNuc120, OlimexEfm32g880f128Stk, Olimexlpc2378, OlimexLpcH3131, OlimexStrp711, Odrive36, OlimexStm32h405, OlimexStm32h407, OlimexStm32e407, OlimexStm32p107, OlimexStm32p207, OlimexStm32p407, OlimexinoStm32, Open1788, Or1k, P112, PcduinoA10, BeagleboneBlack, T3GemO1, Pic32mxStarterkit, Pic32mx7mmb, Pic32mzStarterkit, NucleoF429zi, NucleoF722ze, NucleoF746zg, NucleoF767zi, NucleoL073rz, NucleoL496zg, NucleoF072rb, NucleoF091rc, NucleoF103rb, NucleoF207zg, NucleoF302r8, NucleoF303re, NucleoF303ze, NucleoF334r8, NucleoF401re, Stm32f401rcRs485, NucleoF410rb, NucleoF411re, NucleoF412zg, NucleoF446re, Stm32g071bDisco, NucleoG070rb, NucleoG071rb, NucleoG0b1re, NucleoL152re, NucleoL432kc, NucleoL452re, NucleoL476rg, StevalStlcs01v1, NucleoL552ze, Flipperzero, NucleoWb55rg, NucleoWl55jc, QemuI486, Intel64Qemu, RaspberrypiPico, RaspberrypiPicoW, Raspberrypi4b, PimoroniTiny2040, AdafruitFeatherRp2040, SeeedXiaoRp2040, AdafruitKb2040, AdafruitQtPyRp2040, RaspberrypiPico2, RaspberrypiPico2Rv, XiaoRp2350, PimoroniPico2Plus, WaveshareRp2040Lcd128, W5500EvbPico, WaveshareRp2040Zero, Rx65n, Rx65nRsk1mb, Rx65nRsk2mb, Rx65nGrrose, Rv32m1Vega, QemuRvVirt, Jh7110Star64, K230Canmv, Bl808Ox64, Sg2000MilkvDuos, Eic7700xStarpro64, S32k118evb, S32k144evb, RddroneBms772, S32k146evb, Ucans32k146, S32k148evb, S32k344evb, MrCanhubk3, Mps2An500, Mps2An521, Mps3An547, Sabre6quad, A2gTc3975vTft, TriboardTc4x9Com, QemuArmv7a, QemuArmv8a, QemuArmv7r, Pinephone, Pocketbeagle2, Beagleplay, PinephonePro, NanopiM4, FvpArmv8r, FvpArmv8rAarch32, Imx8qmMek, Imx93Evk, Imx95A55Evk, AvaotaA1, Zcu111, Sama5d2Xult, GiantBoard, JupiterNano, Sama5d3xEk, Sama5d3Xplained, Sama5d4Ek, Samd20Xplained, Samd21Xplained, XiaoSeeeduino, Same54XplainedPro, Saml21Xplained, Sam3uek, Sam4cmpDb, Sam4eek, Sam4lXplained, Sam4sXplained, Sam4sXplainedPro, Same70Qmtech, Same70Xplained, Samv71Xult, Pic32czca70Curiosity, Shenzhou, Skp16c26, Photon, Pnev5180b, Stm32Butterfly2, Stm32Tiny, Stm32f103Minimum, Stm32f411Minimum, Stm3210eEval, Stm3220gEval, Stm3240gEval, Stm32l0538Disco, Stm32f051Discovery, Stm32f072Discovery, NucleoC071rb, NucleoC092rc, Stm32f3Discovery, Stm32f334Disco, Omnibusf4, Stm32f4Discovery, Csk6011aNano, Stm32f411eDisco, Stm32f429iDisco, Stm32f746gDisco, Stm32f769iDisco, StevalEth001v1, Stm32f746Ws, MeadowF7micro, BG474eDpow1, BG431bEsc1, NucleoG431kb, NucleoG431rb, NucleoG474re, BL072zLrwan1, BL475eIot01a, BU585iIot02a, NucleoU5a5zjQ, Stm32l476vgDisco, Stm32l4r9aiDisco, Stm32l476Mdk, NucleoH563zi, NucleoN657x0Q, Stm32l562eDk, Stm32lDiscovery, Stm32vlDiscovery, MikroeStm32f4, Surepic32mx, Teensy20, Teensy3x, Teensy4x, TeensyLc, Tm4c123gLaunchpad, Tm4c1294Launchpad, Tm4c129eLaunchpad, Tms570ls31xUsbKit, TwrK60n512, TwrK64f120m, UBloxC027, Ubw32, Us7032evb1, ViewtoolStm32f107, Xmc4500relax, Xmc4700relax, Xmc4800relax, VerdinMx8mp, Z16f2800100zcog, Z20x, Z80sim, Z8encore000zco, Z8f64200100kit, Zp214xpa, Zkitarm, Spresense, Phy6222, Xx3803, Xx3823, S698pmDkit, Hpm6360evk, Hpm6750evk2, Sim, At32f437Mini, Esk32, FrdmMcxn236, Custom }
    public enum BoardCrashdumpMethod { CoredumpSyslog, CoredumpBlkdev, CoredumpMtddev, CrashdumpCustom, CrashdumpNone }
    public Choice<SelectTargetBoard> SelectedSelectTargetBoard { get; private set; } = null!;
    public BoardsCustomBoardConfigurationMenu CustomBoardConfiguration { get; private set; } = null!;
    public Config<string> ArchBoard { get; private set; } = null!;
    public Config<bool> ArchHaveLeds { get; private set; } = null!;
    public Config<bool> ArchLeds { get; private set; } = null!;
    public Config<bool> ArchLedsCpuActivity { get; private set; } = null!;
    public Config<bool> ArchHaveButtons { get; private set; } = null!;
    public Config<bool> ArchButtons { get; private set; } = null!;
    public Config<bool> ArchHaveIrqbuttons { get; private set; } = null!;
    public Config<bool> ArchIrqbuttons { get; private set; } = null!;
    public Config<bool> ArchBoardCommon { get; private set; } = null!;
    public Choice<BoardCrashdumpMethod> SelectedBoardCrashdumpMethod { get; private set; } = null!;
    public Config<string> BoardCoredumpDevpath { get; private set; } = null!;
    public Config<bool> BoardCoredumpFull { get; private set; } = null!;
    public Config<bool> BoardCoredumpCompression { get; private set; } = null!;
    public Config<bool> BoardCoredumpBase64stream { get; private set; } = null!;
    public Config<bool> BoardEntropyPool { get; private set; } = null!;
    public Config<bool> BoardInitrngseed { get; private set; } = null!;
    public Config<bool> Boardctl { get; private set; } = null!;
    public Config<bool> BoardctlFinalinit { get; private set; } = null!;
    public Config<bool> BoardctlPoweroff { get; private set; } = null!;
    public Config<bool> BoardctlReset { get; private set; } = null!;
    public Config<int> BoardResetOnAssert { get; private set; } = null!;
    public Config<int> BoardAssertResetValue { get; private set; } = null!;
    public Config<bool> BoardctlResetCause { get; private set; } = null!;
    public Config<bool> BoardctlUniqueid { get; private set; } = null!;
    public Config<int> BoardctlUniqueidSize { get; private set; } = null!;
    public Config<bool> BoardctlUniquekey { get; private set; } = null!;
    public Config<int> BoardctlUniquekeySize { get; private set; } = null!;
    public Config<bool> BoardctlSwitchBoot { get; private set; } = null!;
    public Config<bool> BoardctlBootImage { get; private set; } = null!;
    public Config<bool> BoardctlMkrd { get; private set; } = null!;
    public Config<bool> BoardctlRomdisk { get; private set; } = null!;
    public Config<bool> BoardctlAppSymtab { get; private set; } = null!;
    public Config<bool> BoardctlOsSymtab { get; private set; } = null!;
    public Config<bool> BoardctlUsbdevctrl { get; private set; } = null!;
    public Config<bool> BoardctlSpinlock { get; private set; } = null!;
    public Config<bool> BoardctlIrqAffinity { get; private set; } = null!;
    public Config<bool> BoardctlStartCpu { get; private set; } = null!;
    public Config<bool> BoardctlMacaddr { get; private set; } = null!;
    public Config<bool> BoardctlIoctl { get; private set; } = null!;
    public Config<bool> BoardUsbdevSerialstr { get; private set; } = null!;
    public Config<bool> BoardUsbdevPidvid { get; private set; } = null!;
    public Config<string> BoardMemoryRange { get; private set; } = null!;
    public Config<bool> BoardEtcRomfsPasswdEnable { get; private set; } = null!;
    public Config<string> BoardEtcRomfsPasswdUser { get; private set; } = null!;
    public Config<string> BoardEtcRomfsPasswdPassword { get; private set; } = null!;
    public Config<int> BoardEtcRomfsPasswdUid { get; private set; } = null!;
    public Config<int> BoardEtcRomfsPasswdGid { get; private set; } = null!;
    public Config<string> BoardEtcRomfsPasswdHome { get; private set; } = null!;

    internal BoardsMenu()
    {
        SelectedSelectTargetBoard = this.Choice<SelectTargetBoard>(choice =>
        {
            choice.Prompt("Select target board");
            choice.Default(SelectTargetBoard.Custom);
            choice.Help("Select the board hosting the architecture.  You must first select the\nexact MCU part number, then the boards supporting that part will\nbe available for selection.  Use ARCH_BOARD_CUSTOM to create a new\nboard configuration.");

            if (Symbols.ArchChipAtmega128.Value)
            {
                choice.Option(SelectTargetBoard.Amber, "ARCH_BOARD_AMBER", "Amber Web Server")
                    .Help("This is placeholder for the SoC Robotics Amber Web Server that is based\non the Atmel AVR ATMega128 MCU.  There is not much there yet and what is\nthere is untested due to tool-related issues.");
            }

            if (Symbols.ArchChipAtmega2560.Value)
            {
                choice.Option(SelectTargetBoard.ArduinoMega2560, "ARCH_BOARD_ARDUINO_MEGA2560", "Arduino Mega 2560")
                    .Help("This option selects the Arduino Mega 2560 board featuring the Atmel\nAtmega2560 MCU running at 16 MHz.");
            }

            if (Symbols.ArchChipAtmega2560.Value)
            {
                choice.Option(SelectTargetBoard.ElegooMega2560r3, "ARCH_BOARD_ELEGOO_MEGA2560R3", "Elegoo Mega 2560r3")
                    .Help("This option selects the Elegoo Mega 2560 board featuring the Atmel\nAtmega2560 MCU running at 16 MHz.");
                if (choice.Is(SelectTargetBoard.ElegooMega2560r3))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipAtsam3x8e.Value)
            {
                choice.Option(SelectTargetBoard.ArduinoDue, "ARCH_BOARD_ARDUINO_DUE", "Arduino Due")
                    .Help("This options selects the Arduino DUE board featuring the Atmel\nATSAM3X8E MCU running at 84 MHz.");
                if (choice.Is(SelectTargetBoard.ArduinoDue))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipRa4.Value)
            {
                choice.Option(SelectTargetBoard.ArduinoR4Minima, "ARCH_BOARD_ARDUINO_R4_MINIMA", "Arduino R4 Minima")
                    .Help("This options selects the Arduino R4 Minima board featuring the Renesas\nR7FA4M1 MCU running at 48 MHz.");
                if (choice.Is(SelectTargetBoard.ArduinoR4Minima))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipRa4.Value)
            {
                choice.Option(SelectTargetBoard.XiaoRa4m1, "ARCH_BOARD_XIAO_RA4M1", "Seeed Studio XIAO RA4M1")
                    .Help("This options selects the Seeed Studio XIAO RA4M1 board featuring the Renesas\nR7FA4M1 MCU running at 48 MHz.");
                if (choice.Is(SelectTargetBoard.XiaoRa4m1))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipSamd21g18a.Value)
            {
                choice.Option(SelectTargetBoard.ArduinoM0, "ARCH_BOARD_ARDUINO_M0", "Arduino M0")
                    .Help("This options selects the Arduino M0 board featuring the Atmel\nATSAMD21 MCU.");
                if (choice.Is(SelectTargetBoard.ArduinoM0))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipLitex.Value)
            {
                choice.Option(SelectTargetBoard.ArtyA7, "ARCH_BOARD_ARTY_A7", "DIGILENT ARTY_A7 board")
                    .Help("This is the board configuration for the port of NuttX to the Digilent ARTY A7\nboard.  This board features the RISC-V litex vexriscv softcore");
            }

            if (Symbols.ArchChipAt32uc3b0256.Value)
            {
                choice.Option(SelectTargetBoard.Avr32dev1, "ARCH_BOARD_AVR32DEV1", "Atmel AVR32DEV1 board")
                    .Help("This is a port of NuttX to the Atmel AVR32DEV1 board.  That board is\nbased on the Atmel AT32UC3B0256 MCU and uses a specially patched\nversion of the GNU toolchain:  The patches provide support for the\nAVR32 family.  That patched GNU toolchain is available only from the\nAtmel website.  STATUS: This port is functional but very basic.  There\nare configurations for NSH and the OS test.");
                if (choice.Is(SelectTargetBoard.Avr32dev1))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipAvrdx.Value)
            {
                choice.Option(SelectTargetBoard.AvrdxBreadxavr, "ARCH_BOARD_AVRDX_BREADXAVR", "AVR Dx chip on breadboard")
                    .Help("This is a board used to make something use an AVRnDx core\nso it can be developed and tested.");
                if (choice.Is(SelectTargetBoard.AvrdxBreadxavr))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                    Symbols.AvrHaveBoardFlmap.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f427i.Value)
            {
                choice.Option(SelectTargetBoard.Axoloti, "ARCH_BOARD_AXOLOTI", "Axoloti board")
                    .Help("Axoloti synthesizer board based on the STMicro STM32F427IGH6 MCU.\nSee: http://www.axoloti.com/");
                if (choice.Is(SelectTargetBoard.Axoloti))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipBl602.Value)
            {
                choice.Option(SelectTargetBoard.Bl602evb, "ARCH_BOARD_BL602EVB", "BouffaloLab BL602EVB Board")
                    .Help("This is the board configuration for the port of NuttX to the BouffaloLab BL602EVB\nboard.  This board features the RISC-V rv32imfc core");
            }

            if (Symbols.ArchChipC5471.Value)
            {
                choice.Option(SelectTargetBoard.C5471evm, "ARCH_BOARD_C5471EVM", "Spectrum Digital C5471 evaluation board")
                    .Help("This is a port to the Spectrum Digital C5471 evaluation board.  The\nTMS320C5471 is a dual core processor from TI with an ARM7TDMI general\npurpose processor and a c54 DSP.  It is also known as TMS320DA180 or just DA180.\nNuttX runs on the ARM core and is built with a GNU arm-nuttx-elf toolchain*.\nThis port is complete and verified.");
                if (choice.Is(SelectTargetBoard.C5471evm))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipSamd21g18a.Value)
            {
                choice.Option(SelectTargetBoard.CircuitExpress, "ARCH_BOARD_CIRCUIT_EXPRESS", "Adafruit Circuit Express")
                    .Help("This options selects the Adafruit Circuit Express board featuring the Atmel\nATSAMD21 MCU.");
                if (choice.Is(SelectTargetBoard.CircuitExpress))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f407vg.Value)
            {
                choice.Option(SelectTargetBoard.Clicker2Stm32, "ARCH_BOARD_CLICKER2_STM32", "Mikroe Clicker2 STM32")
                    .Help("Mikroe Clicker2 STM32 board based on the STMicro STM32F407VGT6 MCU.");
                if (choice.Is(SelectTargetBoard.Clicker2Stm32))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f107vc.Value)
            {
                choice.Option(SelectTargetBoard.Cloudctrl, "ARCH_BOARD_CLOUDCTRL", "Darcy's CloudController stm32f10x board")
                    .Help("Small network relay development board. Based on the Shenzhou IV development\nboard design.");
                if (choice.Is(SelectTargetBoard.Cloudctrl))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipMcs92s12nec64.Value)
            {
                choice.Option(SelectTargetBoard.Demos92s12nec64, "ARCH_BOARD_DEMOS92S12NEC64", "NXP/FreeScale DMO9S12NE64 board")
                    .Help("NXP/FreeScale DMO9S12NE64 board based on the MC9S12NE64 hcs12 cpu.  This\nport uses the m9s12x GCC toolchain.  STATUS:  (Still) under development; it\nis code complete but has not yet been verified.");
                if (choice.Is(SelectTargetBoard.Demos92s12nec64))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                }
            }

            if (Symbols.ArchChipTm4c129xnczad.Value)
            {
                choice.Option(SelectTargetBoard.DkTm4c129x, "ARCH_BOARD_DK_TM4C129X", "Tiva DK-TM4C129x Connected Development Kit")
                    .Help("Tiva DK-TM4C129x Connected Development Kit featuring the\nTM4C129XNCZAD MCU.");
                if (choice.Is(SelectTargetBoard.DkTm4c129x))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipLpc3131.Value)
            {
                choice.Option(SelectTargetBoard.Ea3131, "ARCH_BOARD_EA3131", "Embedded Artists EA3131 Development board")
                    .Help("Embedded Artists EA3131 Development board.  This board is based on the\nan NXP LPC3131 MCU. This OS is built with the arm-nuttx-elf toolchain*.\nSTATUS:  This port is complete and mature.");
                if (choice.Is(SelectTargetBoard.Ea3131))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                }
            }

            if (Symbols.ArchChipLpc3152.Value)
            {
                choice.Option(SelectTargetBoard.Ea3152, "ARCH_BOARD_EA3152", "Embedded Artists EA3152 Development board")
                    .Help("Embedded Artists EA3152 Development board.  This board is based on the\nan NXP LPC3152 MCU. This OS is built with the arm-nuttx-elf toolchain*.\nSTATUS:  This port is has not be exercised well, but since it is\na simple derivative of the ea3131, it should be fully functional.");
                if (choice.Is(SelectTargetBoard.Ea3152))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                }
            }

            if (Symbols.ArchChipLm3s6918.Value)
            {
                choice.Option(SelectTargetBoard.Eagle100, "ARCH_BOARD_EAGLE100", "Micromint Eagle-100 Development board")
                    .Help("Micromint Eagle-100 Development board.  This board is based on the\nan ARM Cortex-M3 MCU, the Luminary LM3S6918. This OS is built with the\narm-nuttx-elf toolchain*.  STATUS:  This port is complete and mature.");
                if (choice.Is(SelectTargetBoard.Eagle100))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipEfm32g890f128.Value)
            {
                choice.Option(SelectTargetBoard.Efm32g8xxstk, "ARCH_BOARD_EFM32G8XXSTK", "EFM32 Gecko Starter Kit")
                    .Help("This option selects the EFM32 Gecko Starter Kit (EFM32-G8XX-STK).");
                if (choice.Is(SelectTargetBoard.Efm32g8xxstk))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                }
            }

            if (Symbols.ArchChipEfm32gg990f1024.Value)
            {
                choice.Option(SelectTargetBoard.Efm32ggStk3700, "ARCH_BOARD_EFM32GG_STK3700", "EFM32 Giant Gecko Starter Kit")
                    .Help("This option selects the EFM32 Giant Gecko Starter Kit (EFM32GG-STK3700).");
                if (choice.Is(SelectTargetBoard.Efm32ggStk3700))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                }
            }

            if (Symbols.ArchChipLm3s9b96.Value)
            {
                choice.Option(SelectTargetBoard.Ekklm3s9b96, "ARCH_BOARD_EKKLM3S9B96", "TI/Stellaris EKK-LM3S9B96")
                    .Help("TI/Stellaris EKK-LM3S9B96 board.  This board is based on the\nan EKK-LM3S9B96 which is a Cortex-M3.");
                if (choice.Is(SelectTargetBoard.Ekklm3s9b96))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f205rg.Value)
            {
                choice.Option(SelectTargetBoard.Emw3162, "ARCH_BOARD_EMW3162", "EMW3162 Wi-Fi board")
                    .Help("EMW3162 board (https://www.waveshare.com/wiki/EMW3162). This board\nfeatures the STM32F205RGY6 MCU and BCM43362KUBG Wi-Fi chip.");
                if (choice.Is(SelectTargetBoard.Emw3162))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipEoss3.Value)
            {
                choice.Option(SelectTargetBoard.Quickfeather, "ARCH_BOARD_QUICKFEATHER", "EOS S3 QuickFeather")
                    .Help("QuickLogic EOS S3 QuickFeather board. This is the feather form factor\nlow cost development board.  This includes 16-Mbit external flash,\nMC3635 accelerometer, DPS310 pressure sensor, IM69D130 PDM microphone,\ninternal programmable FPGA fabric.");
                if (choice.Is(SelectTargetBoard.Quickfeather))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipEsp32A1s.Value)
            {
                choice.Option(SelectTargetBoard.Esp32AudioKit, "ARCH_BOARD_ESP32_AUDIO_KIT", "Ai-Thinker ESP32 Audio Kit")
                    .Help("The Ai-Thinker ESP32-Audio-Kit is a board with the ESP32-A1S module\npowered by ESP32-D0WD-V3 with 16MB of SPI Flash and 8MB PSRAM, and an\naudio codec on it. There are two versions of ESP32-A1S module: ES8388\ncodec and other with AC101. Currently only ES8388 is supported.");
                if (choice.Is(SelectTargetBoard.Esp32AudioKit))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    if (Symbols.EspressifGpioIrq.Value)
                    {
                        Symbols.ArchHaveIrqbuttons.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipEsp32wroom32.Value || Symbols.ArchChipEsp32wroom328Mb.Value || Symbols.ArchChipEsp32wroom3216Mb.Value || Symbols.ArchChipEsp32wrover.Value || Symbols.ArchChipEsp32solo1.Value)
            {
                choice.Option(SelectTargetBoard.Esp32Devkitc, "ARCH_BOARD_ESP32_DEVKITC", "Espressif ESP32 DevkitC board V4")
                    .Help("The ESP32 is a dual-core system from Espressif with two Harvard\narchitecture Xtensa LX6 CPUs. All embedded memory, external memory\nand peripherals are located on the data bus and/or the instruction\nbus of these CPUs. With some minor exceptions, the address mapping\nof two CPUs is symmetric, meaning they use the same addresses to\naccess the same memory.");
                if (choice.Is(SelectTargetBoard.Esp32Devkitc))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    if (Symbols.EspressifGpioIrq.Value)
                    {
                        Symbols.ArchHaveIrqbuttons.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipEsp32wroom32.Value || Symbols.ArchChipEsp32wroom328Mb.Value || Symbols.ArchChipEsp32wroom3216Mb.Value || Symbols.ArchChipEsp32wrover.Value || Symbols.ArchChipEsp32solo1.Value)
            {
                choice.Option(SelectTargetBoard.HeltecWifiLora32, "ARCH_BOARD_HELTEC_WIFI_LORA32", "Heltec WiFi LoRa32")
                    .Help("This is a Heltec board with ESP32 and a SX1276 LoRa transceiver.");
                if (choice.Is(SelectTargetBoard.HeltecWifiLora32))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    if (Symbols.EspressifGpioIrq.Value)
                    {
                        Symbols.ArchHaveIrqbuttons.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipTlsr82.Value)
            {
                choice.Option(SelectTargetBoard.Tlsr8278adk80d, "ARCH_BOARD_TLSR8278ADK80D", "Telink tlsr8278adk80d board")
                    .Help("Enable support for Telink tlsr8278adk80d board.");
            }

            if (Symbols.ArchChipEsp32wrover.Value)
            {
                choice.Option(SelectTargetBoard.Esp32Ethernetkit, "ARCH_BOARD_ESP32_ETHERNETKIT", "Espressif ESP32 Ethernet Kit")
                    .Help("The ESP32-Ethernet-Kit is an Ethernet-to-Wi-Fi development board that enables\nEthernet devices to be interconnected over Wi-Fi. At the same time, to provide\nmore flexible power supply options, the ESP32-Ethernet-Kit also supports power\nover Ethernet (PoE).");
                if (choice.Is(SelectTargetBoard.Esp32Ethernetkit))
                {
                    Symbols.ArchHaveButtons.Value = true;
                    if (Symbols.EspressifGpioIrq.Value)
                    {
                        Symbols.ArchHaveIrqbuttons.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipEsp32wrover.Value)
            {
                choice.Option(SelectTargetBoard.Esp32Lyrat, "ARCH_BOARD_ESP32_LYRAT", "Espressif ESP32-LyraT")
                    .Help("ESP32-LyraT is an open-source development board for Espressif Systems' Audio\nDevelopment Framework (ADF). It is designed for smart speakers and smart-home\napplications. This port is for board version 4.3.");
                if (choice.Is(SelectTargetBoard.Esp32Lyrat))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    if (Symbols.EspressifGpioIrq.Value)
                    {
                        Symbols.ArchHaveIrqbuttons.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipEsp32picod4.Value)
            {
                choice.Option(SelectTargetBoard.Esp32PicoKit, "ARCH_BOARD_ESP32_PICO_KIT", "Espressif ESP32-PICO-KIT V4")
                    .Help("ESP32-PICO-KIT is an ESP32-based mini development board produced by Espressif.\nThe core of this board is ESP32-PICO-D4, a System-in-Package module with complete\nWi-Fi and Bluetooth functionalities. Compared to other ESP32 modules, ESP32-PICO-D4\nintegrates the following peripheral components in one single package, which otherwise\nwould need to be installed separately: Crystal Oscillator, Flash Memory, Filter Capacitors\nand RF matching links.");
                if (choice.Is(SelectTargetBoard.Esp32PicoKit))
                {
                    Symbols.ArchHaveButtons.Value = true;
                    if (Symbols.EspressifGpioIrq.Value)
                    {
                        Symbols.ArchHaveIrqbuttons.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipEsp32wrover.Value)
            {
                choice.Option(SelectTargetBoard.Esp32Sparrowkit, "ARCH_BOARD_ESP32_SPARROWKIT", "Espressif ESP-SPARROW-KIT")
                    .Help("ESP32-SPARROW-KIT is a custom-made board based on Espressif's ESP32WROVER chip\nand built upon the ESP32-WROVERKIT board. It is designed for a university\ncourse and its purpose is to allow the user to enable support by default for\nvarious peripherals which have been soldered into the board:\n        LTR308 ambient light sensor\n        BME680 sensor\n        MicroSD card slot\n        SSD1306 OLED display\n        I2S microphone");
                if (choice.Is(SelectTargetBoard.Esp32Sparrowkit))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    if (Symbols.EspressifGpioIrq.Value)
                    {
                        Symbols.ArchHaveIrqbuttons.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipEsp32wrover.Value)
            {
                choice.Option(SelectTargetBoard.Esp32Wroverkit, "ARCH_BOARD_ESP32_WROVERKIT", "Espressif ESP-WROVER-KIT")
                    .Help("ESP-WROVER-KIT is an ESP32-based development board produced by Espressif.\nESP-WROVER-KIT features the following integrated components:\n        ESP32-WROVER-B module\n        LCD screen\n        MicroSD card slot");
                if (choice.Is(SelectTargetBoard.Esp32Wroverkit))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    if (Symbols.EspressifGpioIrq.Value)
                    {
                        Symbols.ArchHaveIrqbuttons.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipEsp32wrover.Value)
            {
                choice.Option(SelectTargetBoard.Esp322432s028, "ARCH_BOARD_ESP32_2432S028", "ESP32-2432S028")
                    .Help("ESP32-2432S028 is an ESP32 board with LCD Display, LED RGB and SD Cards.");
            }

            if (Symbols.ArchChipEsp32wroom32.Value)
            {
                choice.Option(SelectTargetBoard.LilygoTbeamLoraGps, "ARCH_BOARD_LILYGO_TBEAM_LORA_GPS", "LilyGO TBeam V1.1 LoRa/GPS")
                    .Help("LilyGO_TBeam_V1.1 LoRa/GPS is an ESP32 board with LoRa and GPS.\nMore info: https://github.com/Xinyuan-LilyGO/LilyGo-LoRa-Series/");
                if (choice.Is(SelectTargetBoard.LilygoTbeamLoraGps))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    if (Symbols.EspressifGpioIrq.Value)
                    {
                        Symbols.ArchHaveIrqbuttons.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipEsp32wroom32.Value)
            {
                choice.Option(SelectTargetBoard.TtgoLoraEsp32, "ARCH_BOARD_TTGO_LORA_ESP32", "TTGO LoRa SX1276 ESP32")
                    .Help("TTGO-LoRa-SX1276-ESP32 is an ESP32 board with LoRa. Usually it\ncomes with an OLED display, but there are options without\ndisplay. This port is for board version 1.0, more info:\nhttps://github.com/Xinyuan-LilyGO/TTGO-LoRa-Series");
                if (choice.Is(SelectTargetBoard.TtgoLoraEsp32))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    if (Symbols.EspressifGpioIrq.Value)
                    {
                        Symbols.ArchHaveIrqbuttons.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipEsp32wroom32.Value || Symbols.ArchChipEsp32wroom328Mb.Value || Symbols.ArchChipEsp32wroom3216Mb.Value || Symbols.ArchChipEsp32wrover.Value || Symbols.ArchChipEsp32solo1.Value)
            {
                choice.Option(SelectTargetBoard.TtgoT5v2Esp32, "ARCH_BOARD_TTGO_T5V2_ESP32", "TTGO e-ink T5v2.2")
                    .Help("TTGO T5v2 is an ESP32 board with e-ink 2.9 inch display.\nDisplay resolution 128/296. More info:\nhttps://github.com/Xinyuan-LilyGO/LilyGo-T5-Epaper-Series");
                if (choice.Is(SelectTargetBoard.TtgoT5v2Esp32))
                {
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.DriversVideo.Value = true;
                    Symbols.VideoFb.Value = true;
                    Symbols.FbModuleinfo.Value = true;
                    Symbols.Lcd.Value = true;
                    Symbols.LcdDev.Value = true;
                    Symbols.LcdFramebuffer.Value = true;
                    Symbols.LcdSsd1680.Value = true;
                }
            }

            if (Symbols.ArchChipEsp32wroom32.Value || Symbols.ArchChipEsp32wroom328Mb.Value || Symbols.ArchChipEsp32wroom3216Mb.Value || Symbols.ArchChipEsp32wrover.Value || Symbols.ArchChipEsp32solo1.Value)
            {
                choice.Option(SelectTargetBoard.TtgoTDisplayEsp32, "ARCH_BOARD_TTGO_T_DISPLAY_ESP32", "TTGO T-Display ESP32 v1.1")
                    .Help("TTGO-T-DISPLAY-ESP32 is an ESP32 with a TFT Display.\nThis port is for board version 1.1, more info:\nhttps://github.com/Xinyuan-LilyGO/TTGO-T-Display");
                if (choice.Is(SelectTargetBoard.TtgoTDisplayEsp32))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    if (Symbols.EspressifGpioIrq.Value)
                    {
                        Symbols.ArchHaveIrqbuttons.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipEsp32c3mini1.Value || Symbols.ArchChipEsp32c3wroom02.Value)
            {
                choice.Option(SelectTargetBoard.Esp32c3LegacyDevkit, "ARCH_BOARD_ESP32C3_LEGACY_DEVKIT", "Espressif ESP32-C3 DevKit (Legacy)")
                    .Help("The ESP32-C3 DevKit features the ESP32-C3 CPU with a RISC-V core.\nIt comes in two flavors, the ESP32-C3-DevKitM-1 and the ESP32-C3-DevKitC-02.\nThe ESP32-C3-DevKitM-1 version contains the ESP32-C3-MINI-1 module and the\nESP32-C3-DevKitC-02 version the ESP32-C3-WROOM-02.");
            }

            if (Symbols.ArchChipEsp32c3mini1.Value)
            {
                choice.Option(SelectTargetBoard.Esp32c3LegacyDevkitRust1, "ARCH_BOARD_ESP32C3_LEGACY_DEVKIT_RUST1", "Espressif ESP32-C3-RUST-1 board (Legacy)")
                    .Help("The ESP32-C3-DevKit-RUST-1 features the ESP32-C3 CPU with a RISC-V core.\nThis board includes the ESP32-C3-MINI-1 module, a 6DoF IMU, a temperature\nand humidity sensor, a Li-Ion battery charger, and a Type-C USB.");
                if (choice.Is(SelectTargetBoard.Esp32c3LegacyDevkitRust1))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                }
            }

            if (Symbols.ArchChipEsp32c3.Value)
            {
                choice.Option(SelectTargetBoard.Esp32c3Devkit, "ARCH_BOARD_ESP32C3_DEVKIT", "Espressif ESP32-C3 DevKit")
                    .Help("The ESP32-C3 DevKit features the ESP32-C3 CPU with a RISC-V core.\nIt comes in two flavors, the ESP32-C3-DevKitM-1 and the ESP32-C3-DevKitC-02.\nThe ESP32-C3-DevKitM-1 version contains the ESP32-C3-MINI-1 module and the\nESP32-C3-DevKitC-02 version the ESP32-C3-WROOM-02.");
                if (choice.Is(SelectTargetBoard.Esp32c3Devkit))
                {
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipEsp32c3.Value)
            {
                choice.Option(SelectTargetBoard.Esp32c3Xiao, "ARCH_BOARD_ESP32C3_XIAO", "Seeed Studio XIAO ESP32-C3")
                    .Help("The XIAO-ESP32C3 from Seeed Studio features the ESP32-C3 CPU with a RISC-V core,\nsupporting IEEE 802.11 b/g/n WiFi, and Bluetooth 5 (BLE) protocols.");
                if (choice.Is(SelectTargetBoard.Esp32c3Xiao))
                {
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipEsp32c3.Value)
            {
                choice.Option(SelectTargetBoard.Esp32C3Zero, "ARCH_BOARD_ESP32_C3_ZERO", "Waveshare ESP32-C3-Zero")
                    .Help("The ESP32-C3-Zero from Waveshare features the ESP32-C3 CPU with a RISC-V core,\nsupporting IEEE 802.11 b/g/n WiFi, and Bluetooth 5 (BLE) protocols.");
                if (choice.Is(SelectTargetBoard.Esp32C3Zero))
                {
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipEsp32s2wrover.Value)
            {
                choice.Option(SelectTargetBoard.Esp32s2Kaluga1, "ARCH_BOARD_ESP32S2_KALUGA_1", "Espressif ESP32-S2-Kaluga-1 V1.3")
                    .Help("This is the ESP32-S2-Kaluga-1 board");
                if (choice.Is(SelectTargetBoard.Esp32s2Kaluga1))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    if (Symbols.EspressifGpioIrq.Value)
                    {
                        Symbols.ArchHaveIrqbuttons.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipEsp32s2wrover.Value)
            {
                choice.Option(SelectTargetBoard.Esp32s2Saola1, "ARCH_BOARD_ESP32S2_SAOLA_1", "Espressif ESP32-S2-Saola-1 V1.2")
                    .Help("This is the ESP32-S2-Saola-1 board");
                if (choice.Is(SelectTargetBoard.Esp32s2Saola1))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    if (Symbols.EspressifGpioIrq.Value)
                    {
                        Symbols.ArchHaveIrqbuttons.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipEsp32s2wrover.Value)
            {
                choice.Option(SelectTargetBoard.FranzininhoWifi, "ARCH_BOARD_FRANZININHO_WIFI", "FRANZININHO WI-FI")
                    .Help("Franzininho Wi-Fi is a development board to evaluate the ESP32-S2 SoC");
                if (choice.Is(SelectTargetBoard.FranzininhoWifi))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    if (Symbols.EspressifGpioIrq.Value)
                    {
                        Symbols.ArchHaveIrqbuttons.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipEsp32s3wroom1n4.Value || Symbols.ArchChipEsp32s3mini1n8.Value || Symbols.ArchChipEsp32s3wroom1n8r2.Value || Symbols.ArchChipEsp32s3wroom1n16r8.Value || Symbols.ArchChipEsp32s3wroom2n16r8v.Value || Symbols.ArchChipEsp32s3wroom2n32r8v.Value || Symbols.ArchChipEsp32s3custom.Value || Symbols.ArchChipEsp32s3wroom1n8r8.Value)
            {
                choice.Option(SelectTargetBoard.Esp32s3Devkit, "ARCH_BOARD_ESP32S3_DEVKIT", "Espressif ESP32-S3 DevKit")
                    .Help("The ESP32-S3 DevKit features the ESP32-S3 CPU with dual Xtensa LX7 cores.\nIt comes in two flavors, the ESP32-S3-DevKitM-1 and the ESP32-S3-DevKitC-1.\nThe ESP32-S3-DevKitM-1 version contains the ESP32-S3-MINI-1/1U module and the\nESP32-S3-DevKitC-1 version may be based either on ESP32-S3-WROOM-1/1U or\nESP32-S3-WROOM-2/2U.");
                if (choice.Is(SelectTargetBoard.Esp32s3Devkit))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    if (Symbols.EspressifGpioIrq.Value)
                    {
                        Symbols.ArchHaveIrqbuttons.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipEsp32s3wroom1n4.Value || Symbols.ArchChipEsp32s3mini1n8.Value || Symbols.ArchChipEsp32s3wroom1n8r2.Value || Symbols.ArchChipEsp32s3wroom1n16r8.Value || Symbols.ArchChipEsp32s3wroom2n16r8v.Value || Symbols.ArchChipEsp32s3wroom2n32r8v.Value || Symbols.ArchChipEsp32s3custom.Value || Symbols.ArchChipEsp32s3wroom1n8r8.Value)
            {
                choice.Option(SelectTargetBoard.Esp32s38048s043, "ARCH_BOARD_ESP32S3_8048S043", "ESP32-S3 8048S043")
                    .Help("The ESP32-S3 8048S043 features the ESP32-S3 CPU with dual Xtensa LX7 cores.");
                if (choice.Is(SelectTargetBoard.Esp32s38048s043))
                {
                    Symbols.ArchHaveButtons.Value = true;
                    if (Symbols.EspressifGpioIrq.Value)
                    {
                        Symbols.ArchHaveIrqbuttons.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipEsp32s3wroom1n4.Value || Symbols.ArchChipEsp32s3custom.Value)
            {
                choice.Option(SelectTargetBoard.Esp32s3Eye, "ARCH_BOARD_ESP32S3_EYE", "Espressif ESP32-S3-EYE Board")
                    .Help("The ESP32-S3-EYE is a small-sized AI development board produced by Espressif\nfeaturing the ESP32-S3 CPU with a 2-Megapixel camera, an LCD display,\na microphone, an 8 MB Octal PSRAM and an 8 MB flash.");
                if (choice.Is(SelectTargetBoard.Esp32s3Eye))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    if (Symbols.EspressifGpioIrq.Value)
                    {
                        Symbols.ArchHaveIrqbuttons.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipEsp32s3wroom2n16r8v.Value || Symbols.ArchChipEsp32s3wroom2n32r8v.Value || Symbols.ArchChipEsp32s3wroom1n16r16v.Value || Symbols.ArchChipEsp32s3custom.Value)
            {
                choice.Option(SelectTargetBoard.Esp32s3LcdEv, "ARCH_BOARD_ESP32S3_LCD_EV", "Espressif ESP32-S3-LCD-EV Board")
                    .Help("ESP32-S3-LCD-EV is an ESP32-S3-based development board with a touchscreen.\nTogether with different subboards, ESP32-S3-LCD-EV-Board can drive LCDs with IIC,\nSPI, 8080, and RGB interfaces.\nIt houses dual array microphones, supports voice recognition and near/far-field\nvoice wake-up, and features screen and voice interaction.\nThe board caters to development needs for touchscreen products with different resolutions\nand interfaces. Currently, we have two boards available:\n\n        1. ESP32-S3-LCD-EV-Board with 480x480 LCD\n        2. ESP32-S3-LCD-EV-Board with 800x480 LCD");
                if (choice.Is(SelectTargetBoard.Esp32s3LcdEv))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    if (Symbols.EspressifGpioIrq.Value)
                    {
                        Symbols.ArchHaveIrqbuttons.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipEsp32s3wroom1n16r8.Value)
            {
                choice.Option(SelectTargetBoard.Esp32s3Lhcbit, "ARCH_BOARD_ESP32S3_LHCBIT", "ESP32-S3 LHCBit")
                    .Help("The ESP32-S3 LHCBit features the ESP32-S3 CPU with dual Xtensa LX7 cores.");
                if (choice.Is(SelectTargetBoard.Esp32s3Lhcbit))
                {
                    Symbols.ArchHaveButtons.Value = true;
                    if (Symbols.EspressifGpioIrq.Value)
                    {
                        Symbols.ArchHaveIrqbuttons.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipEsp32s3wroom1n16r8.Value || Symbols.ArchChipEsp32s3wroom1n8r8.Value)
            {
                choice.Option(SelectTargetBoard.Esp32s3Xiao, "ARCH_BOARD_ESP32S3_XIAO", "Seeed Studio XIAO ESP32-S3")
                    .Help("The XIAO-ESP32S3 from Seeed Studio features the ESP32-S3 CPU with dual Xtensa LX7 cores,\nwith 8MiB Octal SPI PSRAM and 8MiB or 16MiB flash.");
                if (choice.Is(SelectTargetBoard.Esp32s3Xiao))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    if (Symbols.EspressifGpioIrq.Value)
                    {
                        Symbols.ArchHaveIrqbuttons.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipEsp32s3wroom2n16r8v.Value || Symbols.ArchChipEsp32s3wroom2n32r8v.Value || Symbols.ArchChipEsp32s3custom.Value)
            {
                choice.Option(SelectTargetBoard.Esp32s3Box, "ARCH_BOARD_ESP32S3_BOX", "Espressif ESP32-S3-BOX")
                    .Help("The ESP-BOX is an advanced AIoT, Edge AI, and IIoT applications development platform\nreleased by Espressif Systems. The board is built on Espressif\u2019s powerful ESP32-S3\nWi-Fi + Bluetooth 5 (LE) SoC and feature compact and beautiful enclosures.\nLeveraging the multi-functional accessories and reliable examples from the repo\u2019s,\nthese development boards cater to both prototyping new projects and building complex\nIoT systems, providing a perfect balance of form and function.");
                if (choice.Is(SelectTargetBoard.Esp32s3Box))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    if (Symbols.EspressifGpioIrq.Value)
                    {
                        Symbols.ArchHaveIrqbuttons.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipEsp32s3wroom1n16r8.Value || Symbols.ArchChipEsp32s3wroom1n8r8.Value)
            {
                choice.Option(SelectTargetBoard.Esp32s3Korvo2, "ARCH_BOARD_ESP32S3_KORVO_2", "Espressif ESP32-S3-Korvo-2 Board")
                    .Help("The ESP32-S3-Korvo-2 is a multimedia development board based on the ESP32-S3 chip.\nIt is equipped with a two-microphone array which is suitable for voice recognition\nand near/far-field voice wake-up applications. The board integrates multiple\nperipherals such as LCD, camera, and microSD card. It also supports JPEG video\nstream processing. With all of its outstanding features, the board is an ideal\nchoice for the development of low-cost and low-power network-connected audio and\nvideo products.");
                if (choice.Is(SelectTargetBoard.Esp32s3Korvo2))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    if (Symbols.EspressifGpioIrq.Value)
                    {
                        Symbols.ArchHaveIrqbuttons.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipEsp32s3wroom1n4.Value || Symbols.ArchChipEsp32s3custom.Value)
            {
                choice.Option(SelectTargetBoard.Esp32s3Meadow, "ARCH_BOARD_ESP32S3_MEADOW", "WildernessLabs ESP32S3-Meadow Board")
                    .Help("The ESP32-S3-Meadow is a small-sized board produced by WildernessLabs\nfeaturing the ESP32-S3 CPU with 32MiB Octal SPI PSRAM and 64 MiB flash.");
                if (choice.Is(SelectTargetBoard.Esp32s3Meadow))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    if (Symbols.EspressifGpioIrq.Value)
                    {
                        Symbols.ArchHaveIrqbuttons.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipEsp32s3wroom1n16r8.Value)
            {
                choice.Option(SelectTargetBoard.Esp32s3LckfbSzpi, "ARCH_BOARD_ESP32S3_LCKFB_SZPI", "LCKFB SZPI ESP32-S3");
                if (choice.Is(SelectTargetBoard.Esp32s3LckfbSzpi))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    if (Symbols.EspressifGpioIrq.Value)
                    {
                        Symbols.ArchHaveIrqbuttons.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipEsp32s3custom.Value)
            {
                choice.Option(SelectTargetBoard.Esp32s3WsLcd128, "ARCH_BOARD_ESP32S3_WS_LCD128", "WaveShare ESP32-S3-(Touch)-LCD-1.28")
                    .Help("This board comes in two variants:\n 1. Touch screen marked ESP32-S3-Touch-LCD-1.28 [1].\n 2. No-Touch marked ESP32-S3-LCD-1.28 [2].\n\nWaveShare ESP32-S3-(Touch)-LCD-1.28 board uses up to 240MHz dual core LX7\n32-bit ESP32-S3R2 SoC with WiFi (802.11b/g/n) and Bluetooth 5 (LE) using\nonboard antenna, 512KB SRAM, 384KB ROM, onboard 2MB PSRAM, external 16MB\nNOR Flash (W25Q128JVSIQ). Flashing and console over CH434P UART-to-USB-C.\nBoard is equipped with round 240x240 GCA01 65K color SPI LCD, CST819 I2C\ntouch screen (touch variant), QMI8658 6-axis IMU, ETA6096 3.7V lithium\ncharger (MX1.25 connector), reset and boot buttons.\n\nTouch variant provides 6 GPIO over SH-1.0 12 pin connector (goldpin ended\ncable attached). Non-touch variant provides two 2x10 1.27mm female board\nconnectors.\n\n[1] www.waveshare.com/esp32-s3-lcd-1.28.htm\n[2] www.waveshare.com/esp32-s3-touch-lcd-1.28.htm");
                if (choice.Is(SelectTargetBoard.Esp32s3WsLcd128))
                {
                    Symbols.Esp32s3Uart0.Value = true;
                    Symbols.Esp32s3Spi2.Value = true;
                    Symbols.SpiCmddata.Value = true;
                    Symbols.Lcd.Value = true;
                    Symbols.LcdDev.Value = true;
                    Symbols.LcdGc9a01.Value = true;
                }
            }

            if (Symbols.ArchChipEsp32c6wroom1.Value)
            {
                choice.Option(SelectTargetBoard.Esp32c6Devkitc, "ARCH_BOARD_ESP32C6_DEVKITC", "Espressif ESP32-C6-DevKitC-1")
                    .Help("The ESP32-C6 DevKitC-1 features the ESP32-C6 CPU with a RISC-V core.");
                if (choice.Is(SelectTargetBoard.Esp32c6Devkitc))
                {
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipEsp32c6mini1.Value)
            {
                choice.Option(SelectTargetBoard.Esp32c6Devkitm, "ARCH_BOARD_ESP32C6_DEVKITM", "Espressif ESP32-C6 DevKitM-1")
                    .Help("The ESP32-C6 DevKitM-1 features the ESP32-C6 CPU with a RISC-V core.");
                if (choice.Is(SelectTargetBoard.Esp32c6Devkitm))
                {
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipEsp32c6wroom1.Value)
            {
                choice.Option(SelectTargetBoard.Esp32c6Xiao, "ARCH_BOARD_ESP32C6_XIAO", "Seeed Studio XIAO ESP32C6")
                    .Help("The XIAO-ESP32C6 from Seeed Studio features the ESP32-C6 CPU with two RISC-V cores,\nsupporting IEEE 802.11 b/g/n/ax WiFi, and Bluetooth 5 (BLE) protocols.");
            }

            if (Symbols.ArchChipEsp32h2.Value)
            {
                choice.Option(SelectTargetBoard.Esp32h2Devkit, "ARCH_BOARD_ESP32H2_DEVKIT", "Espressif ESP32-H2 Generic DevKit")
                    .Help("The ESP32-H2 DevKit features the ESP32-H2 CPU with a RISC-V core.");
                if (choice.Is(SelectTargetBoard.Esp32h2Devkit))
                {
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipEsp32p4.Value)
            {
                choice.Option(SelectTargetBoard.Esp32p4FunctionEvBoard, "ARCH_BOARD_ESP32P4_FUNCTION_EV_BOARD", "Espressif ESP32-P4 Function EV Board")
                    .Help("The ESP32-P4 Function EV Board features the ESP32-P4 CPU with two RISC-V cores.");
                if (choice.Is(SelectTargetBoard.Esp32p4FunctionEvBoard))
                {
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipEsp32p4.Value)
            {
                choice.Option(SelectTargetBoard.Esp32p4PicoWifiWareshare, "ARCH_BOARD_ESP32P4_PICO_WIFI_WARESHARE", "Waveshare ESP32-P4-PICO-WIFI")
                    .Help("The Waveshare ESP32-P4-PICO-WIFI features the ESP32-P4 CPU with two RISC-V cores.");
                if (choice.Is(SelectTargetBoard.Esp32p4PicoWifiWareshare))
                {
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f103re.Value)
            {
                choice.Option(SelectTargetBoard.EtStm32Stamp, "ARCH_BOARD_ET_STM32_STAMP", "Futurlec: ET-STM32 Stamp")
                    .Help("The ET-STM32 Stamp features the STM32F103RET6 (Cortex M3) microcontroller.\nFor board details, see: https://www.futurlec.com/ET-STM32_Stamp.shtml");
            }

            if (Symbols.ArchChipEz80f91.Value)
            {
                choice.Option(SelectTargetBoard.Ez80f910200kitg, "ARCH_BOARD_EZ80F910200KITG", "ZiLOG ez80f910200kitg development kit")
                    .Help("ez80Acclaim! Microcontroller.  This port use the Zilog ez80f910200kitg\ndevelopment kit, eZ80F091 part, and the Zilog ZDS-II Windows command line\ntools.  The development environment is Cygwin under WinXP.");
                if (choice.Is(SelectTargetBoard.Ez80f910200kitg))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                }
            }

            if (Symbols.ArchChipEz80f91.Value)
            {
                choice.Option(SelectTargetBoard.Ez80f910200zco, "ARCH_BOARD_EZ80F910200ZCO", "ZiLOG ez80f910200zco development kit")
                    .Help("ez80Acclaim! Microcontroller.  This port use the Zilog ez80f910200zco\ndevelopment kit, eZ80F091 part, and the Zilog ZDS-II Windows command line\ntools.  The development environment is Cygwin under WinXP.");
                if (choice.Is(SelectTargetBoard.Ez80f910200zco))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f103ve.Value)
            {
                choice.Option(SelectTargetBoard.FireStm32, "ARCH_BOARD_FIRE_STM32", "M3 Wildfire STM32 board")
                    .Help("Support for the M3 Wildfire STM32 board.  This board is based on the\nSTM32F103VET6 chip.  See http://firestm32.taobao.com .  Version 2\nand 3 of the boards are supported but only version 2 has been\ntested.");
                if (choice.Is(SelectTargetBoard.FireStm32))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipPic32mz2048efg.Value)
            {
                choice.Option(SelectTargetBoard.ChipkitWifire, "ARCH_BOARD_CHIPKIT_WIFIRE", "chipKIT Wi-FIRE")
                    .Help("This options selects the chipKIT Wi-FIRE board. This\nboard is a chipKIT Arduino-compatible board. This board\nfeatures the Microchip PIC32MZ2048EFG100 MCU running at 200 MHz.");
                if (choice.Is(SelectTargetBoard.ChipkitWifire))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipPic32mz2048efh.Value)
            {
                choice.Option(SelectTargetBoard.FlipnclickPic32mz, "ARCH_BOARD_FLIPNCLICK_PIC32MZ", "Mikroe Flip&Click PIC32MZ")
                    .Help("This options selects the Mikroe Flip&Click PIC32MZ board.  This\nboard is an chipKit Arduino-compatible board (but can also be used\nwith the Mikroe bootloader).  It has with four Mikroe Click bus\ninterfaces in addition to standard Arduino connectors.  This board\nfeatures the Microchip PIC32MZ2048EFH100 MCU running at 200 MHz\n(252Mhz capable).");
                if (choice.Is(SelectTargetBoard.FlipnclickPic32mz))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipAtsam3x8e.Value)
            {
                choice.Option(SelectTargetBoard.FlipnclickSam3x, "ARCH_BOARD_FLIPNCLICK_SAM3X", "Mikroe Flip&Click SAM3X")
                    .Help("This options selects the Mikroe Flip&Click STM32X board.  This board\nis an Arduino-Due work-alike with four Mikroe Click bus interfaces.\nLike the Arduino DUE, this board features the Atmel ATSAM3X8E MCU\nrunning at 84 MHz.");
                if (choice.Is(SelectTargetBoard.FlipnclickSam3x))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipMk28fn2m0vmi15.Value)
            {
                choice.Option(SelectTargetBoard.FreedomK28f, "ARCH_BOARD_FREEDOM_K28F", "NXP Freedom-k28f development board")
                    .Help("development board.\nThis port uses the NXP/FreeScale FREEDOM-K28F development board. This\nboard uses the Kinetis K28F MK28FN2M0VMI15 Cortex-M4 MCU.");
                if (choice.Is(SelectTargetBoard.FreedomK28f))
                {
                    if (!Symbols.Rgbled.Value)
                    {
                        Symbols.ArchHaveLeds.Value = true;
                    }
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                    if (Symbols.KinetisSdhc.Value)
                    {
                        Symbols.KinetisSdhcPullup.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipMk64fn1m0vll12.Value)
            {
                choice.Option(SelectTargetBoard.FreedomK64f, "ARCH_BOARD_FREEDOM_K64F", "NXP Freedom-k64f development board")
                    .Help("development board.\nThis port uses the NXP/FreeScale FREEDOM-K64F development board. This\nboard uses the Kinetis K64 MK64FN1M0VLL12 Cortex-M4 MCU.");
                if (choice.Is(SelectTargetBoard.FreedomK64f))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                    if (Symbols.KinetisSdhc.Value)
                    {
                        Symbols.KinetisSdhcPullup.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipMk66fn2m0vmd18.Value)
            {
                choice.Option(SelectTargetBoard.FreedomK66f, "ARCH_BOARD_FREEDOM_K66F", "NXP Freedom-k66f development board")
                    .Help("development board.\nThis port uses the NXP/FreeScale FREEDOM-K66F development board. This\nboard uses the Kinetis K66 MK66FN2M0VMD18 Cortex-M4 MCU.");
                if (choice.Is(SelectTargetBoard.FreedomK66f))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                    if (Symbols.KinetisSdhc.Value)
                    {
                        Symbols.KinetisSdhcPullup.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipMkl25z128.Value)
            {
                choice.Option(SelectTargetBoard.FreedomKl25z, "ARCH_BOARD_FREEDOM_KL25Z", "NXP/FreeScale Freedom KL25Z")
                    .Help("This is the configuration for the NXP/FreeScale Freedom KL25Z board.  This\nboard has the K25Z120LE3AN chip with a built-in SDA debugger.");
                if (choice.Is(SelectTargetBoard.FreedomKl25z))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipMkl26z128.Value)
            {
                choice.Option(SelectTargetBoard.FreedomKl26z, "ARCH_BOARD_FREEDOM_KL26Z", "NXP/FreeScale Freedom KL26Z")
                    .Help("This is the configuration for the NXP/FreeScale Freedom KL26Z board.  This\nboard has the K26Z128VLH4 chip with a built-in SDA debugger.");
                if (choice.Is(SelectTargetBoard.FreedomKl26z))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipGd32f450zk.Value)
            {
                choice.Option(SelectTargetBoard.Gd32f450zkEval, "ARCH_BOARD_GD32F450ZK_EVAL", "GD32 MCU GD32F450ZK")
                    .Help("GD32 MCU GD32F450ZK-EVAL board based on the GD32F4 GD32F450ZKT6 MCU.");
                if (choice.Is(SelectTargetBoard.Gd32f450zkEval))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipGd32f450zk.Value)
            {
                choice.Option(SelectTargetBoard.Gd32f450zkAiotbox, "ARCH_BOARD_GD32F450ZK_AIOTBOX", "GD32 MCU GD32F450ZK-AIOTBOX")
                    .Help("GD32 MCU GD32F450ZK-AIOTBOX board based on the GD32F4 GD32F450ZKT6 MCU.");
                if (choice.Is(SelectTargetBoard.Gd32f450zkAiotbox))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipGd32f470zk.Value)
            {
                choice.Option(SelectTargetBoard.Gd32f470zkAiotbox, "ARCH_BOARD_GD32F470ZK_AIOTBOX", "GD32 MCU GD32F470ZK-AIOTBOX")
                    .Help("GD32 MCU GD32F470ZK-AIOTBOX board based on the GD32F4 GD32F470ZKT6 MCU.");
                if (choice.Is(SelectTargetBoard.Gd32f470zkAiotbox))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipGd32f470zk.Value)
            {
                choice.Option(SelectTargetBoard.Gd32f470zkEval, "ARCH_BOARD_GD32F470ZK_EVAL", "GD32 MCU GD32F470ZK")
                    .Help("GD32 MCU GD32F470ZK-EVAL board based on the GD32F4 GD32F470ZKT6 MCU.");
                if (choice.Is(SelectTargetBoard.Gd32f470zkEval))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipGd32f470ik.Value)
            {
                choice.Option(SelectTargetBoard.Gd32f470ikEval, "ARCH_BOARD_GD32F470IK_EVAL", "GD32 MCU GD32F470IK")
                    .Help("GD32 MCU GD32F470IK-EVAL board based on the GD32F4 GD32F470IKT6 MCU.");
                if (choice.Is(SelectTargetBoard.Gd32f470ikEval))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipFe310.Value)
            {
                choice.Option(SelectTargetBoard.Hifive1Revb, "ARCH_BOARD_HIFIVE1_REVB", "HiFive1 Rev B board")
                    .Help("This is the board configuration for the port of NuttX to the SiFive HiFive1\nRev B board.  This board features the RISC-V FE310-G002");
                if (choice.Is(SelectTargetBoard.Hifive1Revb))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f103vc.Value)
            {
                choice.Option(SelectTargetBoard.HyminiStm32v, "ARCH_BOARD_HYMINI_STM32V", "HY-Mini STM32v board")
                    .Help("A configuration for the HY-Mini STM32v board.  This board is based on the\nSTM32F103VCT6 chip.");
                if (choice.Is(SelectTargetBoard.HyminiStm32v))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipMimxrt1021dag5a.Value)
            {
                choice.Option(SelectTargetBoard.Imxrt1020Evk, "ARCH_BOARD_IMXRT1020_EVK", "NXP i.MX RT 1020 EVK")
                    .Help("This is the board configuration for the port of NuttX to the NXP i.MXRT\nevaluation kit, MIMXRT1020-EVKB.  This board features the MIMXRT1021DAG5A MCU.");
                if (choice.Is(SelectTargetBoard.Imxrt1020Evk))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                    Symbols.ArchPhyInterrupt.Value = true;
                }
            }

            if (Symbols.ArchChipMimxrt1052dvl6a.Value)
            {
                choice.Option(SelectTargetBoard.Imxrt1050Evk, "ARCH_BOARD_IMXRT1050_EVK", "NXP i.MX RT 1050 EVK")
                    .Help("This is the board configuration for the port of NuttX to the NXP i.MXRT\nevaluation kit, MIMXRT1050-EVKB.  This board features the MIMXRT1052DVL6A MCU.");
                if (choice.Is(SelectTargetBoard.Imxrt1050Evk))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                    Symbols.ArchPhyInterrupt.Value = true;
                }
            }

            if (Symbols.ArchChipMimxrt1052dvl6a.Value)
            {
                choice.Option(SelectTargetBoard.ArcxSocketGrid, "ARCH_BOARD_ARCX_SOCKET_GRID", "ARCX Socket Grid board")
                    .Help("This is the board configuration for the port of NuttX for\nARC Socket Grid board.");
                if (choice.Is(SelectTargetBoard.ArcxSocketGrid))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                    Symbols.ArchPhyInterrupt.Value = true;
                }
            }

            if (Symbols.ArchChipMimxrt1062dvl6a.Value)
            {
                choice.Option(SelectTargetBoard.Imxrt1060Evk, "ARCH_BOARD_IMXRT1060_EVK", "NXP i.MX RT 1060 EVK")
                    .Help("This is the board configuration for the port of NuttX to the NXP i.MXRT\nevaluation kit, MIMXRT1060-EVK.  This board features the MIMXRT1062DVL6A MCU.");
                if (choice.Is(SelectTargetBoard.Imxrt1060Evk))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                    Symbols.ArchPhyInterrupt.Value = true;
                }
            }

            if (Symbols.ArchChipMimxrt1064dvl6a.Value)
            {
                choice.Option(SelectTargetBoard.Imxrt1064Evk, "ARCH_BOARD_IMXRT1064_EVK", "NXP i.MX RT 1064 EVK")
                    .Help("This is the board configuration for the port of NuttX to the NXP i.MXRT\nevaluation kit, MIMXRT1064-EVK.  This board features the MIMXRT1064DVL6A MCU.");
                if (choice.Is(SelectTargetBoard.Imxrt1064Evk))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                    Symbols.ArchPhyInterrupt.Value = true;
                }
            }

            if (Symbols.ArchChipMimxrt1176dvmaa.Value)
            {
                choice.Option(SelectTargetBoard.Imxrt1170Evk, "ARCH_BOARD_IMXRT1170_EVK", "NXP i.MX RT 1170 EVK")
                    .Help("This is the board configuration for the port of NuttX to the NXP i.MXRT\nevaluation kit, MIMXRT1170-EVK.  This board features the MIMXRT1176DVMAA MCU.");
                if (choice.Is(SelectTargetBoard.Imxrt1170Evk))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipImx9CortexM.Value)
            {
                choice.Option(SelectTargetBoard.Imx93Qsb, "ARCH_BOARD_IMX93_QSB", "NXP i.MX 93 QSB (Cortex M33)")
                    .Help("This is the board configuration for the port of NuttX to the NXP i.MX93 QSB\n(Quick Start Board), targeting the M33 core of the i.MX93 MCU.");
                if (choice.Is(SelectTargetBoard.Imx93Qsb))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipImx9CortexM.Value)
            {
                choice.Option(SelectTargetBoard.Imx95Evk, "ARCH_BOARD_IMX95_EVK", "NXP i.MX 95 EVK")
                    .Help("This is the board configuration for the port of NuttX to the NXP i.MXRT\nevaluation kit, IMX95-EVK.  This board features the IMX95 MCU.");
                if (choice.Is(SelectTargetBoard.Imx95Evk))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipImx9CortexM.Value)
            {
                choice.Option(SelectTargetBoard.MrNavq95b, "ARCH_BOARD_MR_NAVQ95B", "NXP MR NAVQ95B")
                    .Help("This is the board configuration for the port of NuttX to the NXP Mobile\nRobotics NavQ95 board.  This board features the IMX95 MCU.");
                if (choice.Is(SelectTargetBoard.MrNavq95b))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipLc823450.Value)
            {
                choice.Option(SelectTargetBoard.Lc823450Xgevk, "ARCH_BOARD_LC823450_XGEVK", "ON Semiconductor LC823450-XGEVK development board")
                    .Help("This port uses the ON Semiconductor LC823450-XGEVK development board.");
                if (choice.Is(SelectTargetBoard.Lc823450Xgevk))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipLpc1769.Value)
            {
                choice.Option(SelectTargetBoard.Lincoln60, "ARCH_BOARD_LINCOLN60", "Micromint Lincoln 60 board")
                    .Help("Micromint Lincoln 60 board using the NXP LPC1769 MCU.");
                if (choice.Is(SelectTargetBoard.Lincoln60))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipMk40x256vlq100.Value)
            {
                choice.Option(SelectTargetBoard.KwikstikK40, "ARCH_BOARD_KWIKSTIK_K40", "NXP/FreeScale KwikStik-K40 development board")
                    .Help("Kinetis K40 Cortex-M4 MCU.  This port uses the NXP/FreeScale KwikStik-K40\ndevelopment board.");
                if (choice.Is(SelectTargetBoard.KwikstikK40))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipCc1310.Value)
            {
                choice.Option(SelectTargetBoard.LaunchxlCc1310, "ARCH_BOARD_LAUNCHXL_CC1310", "TI LaunchXL-CC1310")
                    .Help("TI SimpleLink CC1310 LaunchPad Evaluation Kit (LAUNCHXL-CC1310)\nfeaturing the SimpleLinkCC1310 chip.  This board features the\nCC1310F128 part with 128Kb of FLASH and 20Kb of SRAM.");
                if (choice.Is(SelectTargetBoard.LaunchxlCc1310))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipCc1312r1.Value)
            {
                choice.Option(SelectTargetBoard.LaunchxlCc1312r1, "ARCH_BOARD_LAUNCHXL_CC1312R1", "TI LaunchXL-CC1312R1")
                    .Help("TI SimpleLink CC1312R1 LaunchPad Evaluation Kit (LAUNCHXL-CC1312R1)\nfeaturing the SimpleLinkCC1312R1 chip.");
                if (choice.Is(SelectTargetBoard.LaunchxlCc1312r1))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipTms570ls0432pz.Value)
            {
                choice.Option(SelectTargetBoard.LaunchxlTms57004, "ARCH_BOARD_LAUNCHXL_TMS57004", "TI LaunchXL-TMS57004")
                    .Help("TI Hercules TMS570LS04x/03x LaunchPad Evaluation Kit (LAUNCHXL-\nTMS57004) featuring the Hercules TMS570LS0432PZ chip.");
                if (choice.Is(SelectTargetBoard.LaunchxlTms57004))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipLm3s6432.Value)
            {
                choice.Option(SelectTargetBoard.Lm3s6432s2e, "ARCH_BOARD_LM3S6432S2E", "Stellaris RDK-S2E Reference Design Kit")
                    .Help("Stellaris RDK-S2E Reference Design Kit and the MDL-S2E Ethernet to\nSerial module.");
                if (choice.Is(SelectTargetBoard.Lm3s6432s2e))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipLm3s6965.Value)
            {
                choice.Option(SelectTargetBoard.Lm3s6965ek, "ARCH_BOARD_LM3S6965EK", "Stellaris LM3S6965 Evaluation Kit")
                    .Help("Stellaris LM3S6965 Evaluation Kit.  This board is based on the\nan ARM Cortex-M3 MCU, the Luminary/TI LM3S6965. This OS is built with the\narm-nuttx-elf toolchain*.  STATUS:  This port is complete and mature.");
                if (choice.Is(SelectTargetBoard.Lm3s6965ek))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipLm3s8962.Value)
            {
                choice.Option(SelectTargetBoard.Lm3s8962ek, "ARCH_BOARD_LM3S8962EK", "Stellaris LMS38962 Evaluation Kit")
                    .Help("Stellaris LMS38962 Evaluation Kit.");
                if (choice.Is(SelectTargetBoard.Lm3s8962ek))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipLm4f120.Value)
            {
                choice.Option(SelectTargetBoard.Lm4f120Launchpad, "ARCH_BOARD_LM4F120_LAUNCHPAD", "Stellaris LM4F120 LaunchPad")
                    .Help("Stellaris LM4F120 LaunchPad.");
                if (choice.Is(SelectTargetBoard.Lm4f120Launchpad))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipLpc1768.Value)
            {
                choice.Option(SelectTargetBoard.Lpcxpresso, "ARCH_BOARD_LPCXPRESSO", "NXP LPCExpresso LPC1768")
                    .Help("Embedded Artists base board with NXP LPCExpresso LPC1768.  This board\nis based on the NXP LPC1768.  The Code Red toolchain is used by default.");
                if (choice.Is(SelectTargetBoard.Lpcxpresso))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipLpc54628.Value)
            {
                choice.Option(SelectTargetBoard.LpcxpressoLpc54628, "ARCH_BOARD_LPCXPRESSO_LPC54628", "NXP LPCXpresso LPC54628")
                    .Help("LPCXpresso LPC54626 board featuring the NXP LPC54628 MCU.");
                if (choice.Is(SelectTargetBoard.LpcxpressoLpc54628))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipLpc4330fbd144.Value)
            {
                choice.Option(SelectTargetBoard.Bambino200e, "ARCH_BOARD_BAMBINO_200E", "Micromint Bambino 200E")
                    .Help("Micromint Bambino board. This board is based on the LPC4330FBD144.");
                if (choice.Is(SelectTargetBoard.Bambino200e))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipLpc1766.Value)
            {
                choice.Option(SelectTargetBoard.Lpc1766stk, "ARCH_BOARD_LPC1766STK", "Olimex LPC1766-STK board")
                    .Help("This port uses the Olimex LPC1766-STK board and a GNU GCC toolchain* under\nLinux or Cygwin.  STATUS: Complete and mature.");
                if (choice.Is(SelectTargetBoard.Lpc1766stk))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipLpc4088.Value)
            {
                choice.Option(SelectTargetBoard.Lpc4088Devkit, "ARCH_BOARD_LPC4088_DEVKIT", "LPC4088 Developer's Kit")
                    .Help("Embedded Artists LPC4088 Developer's Kit. See\nhttps://www.embeddedartists.com/products/lpc4088-developers-kit/\nfor further information. This board uses the NXP LPC4088FET208 MCU.");
                if (choice.Is(SelectTargetBoard.Lpc4088Devkit))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipLpc4088.Value)
            {
                choice.Option(SelectTargetBoard.Lpc4088Quickstart, "ARCH_BOARD_LPC4088_QUICKSTART", "LPC4088 QuickStart Board")
                    .Help("Embedded Artists LPC4088 QuickStart Board. See\nhttps://www.embeddedartists.com/products/lpc4088-quickstart-board/\nfor further information. This board uses the NXP LPC4088FET208 MCU.");
                if (choice.Is(SelectTargetBoard.Lpc4088Quickstart))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipLpc4330fet100.Value)
            {
                choice.Option(SelectTargetBoard.Lpc4330Xplorer, "ARCH_BOARD_LPC4330_XPLORER", "NXG LPC4330-Xplorer")
                    .Help("NXG Technologies LPC4330 Xplorer board.  This board is based on the\nLPC4330FET100.  The Code Red toolchain is used by default.");
                if (choice.Is(SelectTargetBoard.Lpc4330Xplorer))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipLpc4337jbd144.Value)
            {
                choice.Option(SelectTargetBoard.Lpc4337Ws, "ARCH_BOARD_LPC4337_WS", "WaveShare LPC4337-WS")
                    .Help("The WaveShare LPC4337-ws board featuring the NXP LPC4337JBD144 MCU.");
            }

            if (Symbols.ArchChipLpc4357fet256.Value)
            {
                choice.Option(SelectTargetBoard.Lpc4357Evb, "ARCH_BOARD_LPC4357_EVB", "NXP LPC4357-EVB")
                    .Help("NXP Technologies LPC4357 EVB board.  This board is based on the\nLPC4357FET256.");
                if (choice.Is(SelectTargetBoard.Lpc4357Evb))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipLpc4370fet100.Value)
            {
                choice.Option(SelectTargetBoard.Lpc4370Link2, "ARCH_BOARD_LPC4370_LINK2", "NXP LPC4370-Link2")
                    .Help("NXP LPC4370 Link2 board.  This board is based on the\nLPC4370FET100.  The Code Red toolchain is used by default.");
                if (choice.Is(SelectTargetBoard.Lpc4370Link2))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipLpc1788.Value || Symbols.ArchChipLpc4088.Value)
            {
                choice.Option(SelectTargetBoard.LxCpu, "ARCH_BOARD_LX_CPU", "PiKRON LX_CPU")
                    .Help("This port uses the PiKRON LX_CPU board. See the\nhttp://pikron.com/pages/products/cpu_boards/lx_cpu.html\nfor further information.  This board features the NXP LPC4088\n(compatible with LPC1788) and Xilinx Spartan 6 XC6SLX9");
                if (choice.Is(SelectTargetBoard.LxCpu))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipK210.Value)
            {
                choice.Option(SelectTargetBoard.MaixBit, "ARCH_BOARD_MAIX_BIT", "Sipeed Maix Bit board")
                    .Help("This is the board configuration for the port of NuttX to the\nSipeed Maix Bit board. This board features the RISC-V K210");
                if (choice.Is(SelectTargetBoard.MaixBit))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipC906.Value)
            {
                choice.Option(SelectTargetBoard.SmartlC906, "ARCH_BOARD_SMARTL_C906", "smartl evaluation board for C906")
                    .Help("This is the board configuration for the port of NuttX to the\nTHEAD smartl-c906 board. This board features the RISC-V C906.");
                if (choice.Is(SelectTargetBoard.SmartlC906))
                {
                    if (!Symbols.C906WithQemu.Value)
                    {
                        Symbols.ArchHaveLeds.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipMpfs.Value)
            {
                choice.Option(SelectTargetBoard.IcicleMpfs, "ARCH_BOARD_ICICLE_MPFS", "Polarfire Icicle evaluation board for MPFS")
                    .Help("This is the board configuration for the port of NuttX to the\nMicroChip icicle-mpfs board. This board features the RISC-V MPFS.");
                if (choice.Is(SelectTargetBoard.IcicleMpfs))
                {
                    if (!Symbols.MpfsWithQemu.Raw)
                    {
                        Symbols.ArchHaveLeds.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipMpfs.Value)
            {
                choice.Option(SelectTargetBoard.M100pfsevpMpfs, "ARCH_BOARD_M100PFSEVP_MPFS", "Aries M100PFSEVP evaluation platform for MPFS")
                    .Help("This is the board configuration for the port of NuttX to the\nMicroChip m100pfsevp-mpfs board. This board features the RISC-V MPFS.");
                if (choice.Is(SelectTargetBoard.M100pfsevpMpfs))
                {
                    if (!Symbols.MpfsWithQemu.Raw)
                    {
                        Symbols.MpfsEmmcsdMuxGpio.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipMax32660.Value)
            {
                choice.Option(SelectTargetBoard.Max32660Evsys, "ARCH_BOARD_MAX32660_EVSYS", "Maxim Integrated MAX32660-EVSYS")
                    .Help("This option enables support the Maxim Integrated MAX32660-EVSYS\nboard.");
                if (choice.Is(SelectTargetBoard.Max32660Evsys))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipEz80f91.Value)
            {
                choice.Option(SelectTargetBoard.Makerlisp, "ARCH_BOARD_MAKERLISP", "MakerLisp")
                    .Help("ez80Acclaim! Microcontroller.  This port use the MakerLisp machine\nbased on an eZ80F091 part, and the Zilog ZDS-II Windows command line\ntools.  The development environment is Cygwin under Windows. A\nWindows native development environment is available but has not\nbeen verified.");
                if (choice.Is(SelectTargetBoard.Makerlisp))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f103rb.Value || Symbols.ArchChipStm32f103cb.Value)
            {
                choice.Option(SelectTargetBoard.Maple, "ARCH_BOARD_MAPLE", "maple board")
                    .Help("A configuration for the LeafLab's Maple and Maple Mini boards.\nThese boards are based on the STM32F103RBT6 chip for the standard\nversion and on the STM32F103CBT6 for the mini version\n(See http://leaflabs.com/docs/hardware/maple.html)");
                if (choice.Is(SelectTargetBoard.Maple))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipLpc1768.Value)
            {
                choice.Option(SelectTargetBoard.Mbed, "ARCH_BOARD_MBED", "mbed LCP1768")
                    .Help("This option enables support the mbed board (http://mbed.org)\nthat features the NXP LPC1768 microcontroller. This OS is also\nbuilt with the arm-nuttx-elf toolchain*.  STATUS:  Contributed.");
                if (choice.Is(SelectTargetBoard.Mbed))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipLpc1768.Value)
            {
                choice.Option(SelectTargetBoard.Mcb1700, "ARCH_BOARD_MCB1700", "Keil MCB1700")
                    .Help("The configurations in this directory support the Keil MCB1700.");
                if (choice.Is(SelectTargetBoard.Mcb1700))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipLpc214x.Value)
            {
                choice.Option(SelectTargetBoard.Mcu123Lpc214x, "ARCH_BOARD_MCU123_LPC214X", "mcu123.com LPC2148 Development Board")
                    .Help("This port is for the NXP LPC2148 as provided on the mcu123.com\nlpc214x development board. This OS is also built with the arm-nuttx-elf\ntoolchain*.  The port supports serial, timer0, spi, and usb.");
                if (choice.Is(SelectTargetBoard.Mcu123Lpc214x))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipAtmega1284p.Value)
            {
                choice.Option(SelectTargetBoard.Mega1284pXplained, "ARCH_BOARD_MEGA1284P_XPLAINED", "Atmel MEGA-1284P-XPLAINED")
                    .Help("This is the configuration to support Atmel MEGA-1284P-XPLAINED board.");
                if (choice.Is(SelectTargetBoard.Mega1284pXplained))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipSamd51j19.Value)
            {
                choice.Option(SelectTargetBoard.MetroM4, "ARCH_BOARD_METRO_M4", "Adafruit M4 Metro")
                    .Help("This configuration is the port of NuttX to the Adafruit Metro M4.\nThe Metro M4 uses a Arduino form factor and and pinout.  It's powered\nwith an ATSAMD51J19");
                if (choice.Is(SelectTargetBoard.MetroM4))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipPic32mx250f128d.Value)
            {
                choice.Option(SelectTargetBoard.Mirtoo, "ARCH_BOARD_MIRTOO", "Mirtoo PIC32 Module from Dimitech")
                    .Help("This is the port to the DTX1-4000L \"Mirtoo\" module.  This module uses MicroChip\nPIC32MX250F128D.  See http://www.dimitech.com/ for further information.");
                if (choice.Is(SelectTargetBoard.Mirtoo))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipAt90usb646.Value || Symbols.ArchChipAt90usb647.Value || Symbols.ArchChipAt90usb1286.Value || Symbols.ArchChipAt90usb1287.Value)
            {
                choice.Option(SelectTargetBoard.Micropendous3, "ARCH_BOARD_MICROPENDOUS3", "Opendous Micropendous 3 board")
                    .Help("This is a port to the Opendous Micropendous 3 board. This board may\nbe populated with either an AVR AT90USB646, 647, 1286, or 1287 MCU.\nSupport is configured for the AT90USB647.");
            }

            if (Symbols.ArchChipLm32.Value)
            {
                choice.Option(SelectTargetBoard.MisocQemu, "ARCH_BOARD_MISOC_QEMU", "Qemu LM32 demo")
                    .Help("This configuration is port to NuttX running on a Qemu LM32 system.\nYou can find the Qemu setup at https://bitbucket.org/key2/qemu");
            }

            if (Symbols.ArchChipLm32.Value || Symbols.ArchChipMinerva.Value)
            {
                choice.Option(SelectTargetBoard.MisocVerilator, "ARCH_BOARD_MISOC_VERILATOR", "Verilator Misoc demo")
                    .Help("This configuration is port to NuttX running on Verilator.");
            }

            if (Symbols.ArchChipAt32uc3a0512.Value)
            {
                choice.Option(SelectTargetBoard.Mizar32a, "ARCH_BOARD_MIZAR32A", "Mizar32-A")
                    .Help("This is a port of NuttX for the Mizar32-A board designed by SimpleMachines,\nItaly. The board is based on the AT32UC3A0512 MCU and uses avr32-gcc\nversion 4.4.7 for its build on GNU/Linux.");
                if (choice.Is(SelectTargetBoard.Mizar32a))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipAtmega1284p.Value)
            {
                choice.Option(SelectTargetBoard.MoteinoMega, "ARCH_BOARD_MOTEINO_MEGA", "LowPowerLab MoteinoMEGA")
                    .Help("This is placeholder for the LowPowerLab MoteinoMEGA that is based\non the Atmel AVR ATMega1284P MCU.  There is not much there yet and what is\nthere is untested due to tool-related issues.");
                if (choice.Is(SelectTargetBoard.MoteinoMega))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipMoxart.Value)
            {
                choice.Option(SelectTargetBoard.Moxa, "ARCH_BOARD_MOXA", "Moxa board")
                    .Help("Moxa");
            }

            if (Symbols.ArchChipMcs92s12nec64.Value)
            {
                choice.Option(SelectTargetBoard.Ne64badge, "ARCH_BOARD_NE64BADGE", "FEG NE64 /PoE Badge board")
                    .Help("Future Electronics Group NE64 /PoE Badge board based on the\nMC9S12NE64 hcs12 cpu.  This port uses the m9s12x GCC toolchain.\nSTATUS:  Under development.  The port is code-complete but has\nnot yet been fully tested.");
                if (choice.Is(SelectTargetBoard.Ne64badge))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                }
            }

            if (Symbols.ArchChipDm320.Value)
            {
                choice.Option(SelectTargetBoard.NtosdDm320, "ARCH_BOARD_NTOSD_DM320", "Neuros OSD v1.0 Dev Board")
                    .Help("This port uses the Neuros OSD v1.0 Dev Board with a GNU arm-nuttx-elf\ntoolchain*: see\n\nhttp://wiki.neurostechnology.com/index.php/OSD_1.0_Developer_Home\n\nThere are some differences between the Dev Board and the currently\navailable commercial v1.0 Boards.  See\n\nhttp://wiki.neurostechnology.com/index.php/OSD_Developer_Board_v1\n\nNuttX operates on the ARM9EJS of this dual core processor.\nSTATUS: This port is code complete, verified, and included in the\nNuttX 0.2.1 release.");
                if (choice.Is(SelectTargetBoard.NtosdDm320))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipNrf52.Value)
            {
                choice.Option(SelectTargetBoard.Nrf52832Dk, "ARCH_BOARD_NRF52832_DK", "Nordic nRF52832 Development Kit (PCA10040)")
                    .Help("This option selects the Nordic nRF52832 Development Kit (PCA10040)");
                if (choice.Is(SelectTargetBoard.Nrf52832Dk))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipNrf52.Value)
            {
                choice.Option(SelectTargetBoard.Nrf52Feather, "ARCH_BOARD_NRF52_FEATHER", "Adafruit NRF52 Feather board")
                    .Help("This option selects the Adafruit nRF52832 Feather board");
                if (choice.Is(SelectTargetBoard.Nrf52Feather))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                }
            }

            if (Symbols.ArchChipNrf52.Value)
            {
                choice.Option(SelectTargetBoard.Nrf52832Sparkfun, "ARCH_BOARD_NRF52832_SPARKFUN", "Sparkfun nRF52832 breakout board")
                    .Help("This option selects the Sparkfun nRF52832 breakout board");
                if (choice.Is(SelectTargetBoard.Nrf52832Sparkfun))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                }
            }

            if (Symbols.ArchChipNrf52.Value)
            {
                choice.Option(SelectTargetBoard.Nrf52832Mdk, "ARCH_BOARD_NRF52832_MDK", "MakerDiary nRF52832 MDK")
                    .Help("This option selects MakerDiary's nRF52832 MDKboard");
                if (choice.Is(SelectTargetBoard.Nrf52832Mdk))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                }
            }

            if (Symbols.ArchChipNrf52.Value)
            {
                choice.Option(SelectTargetBoard.Nrf52840Dk, "ARCH_BOARD_NRF52840_DK", "Nordic nRF52840 Development Kit (PCA10056)")
                    .Help("This option selects the Nordic nRF52840 Development Kit (PCA10056)");
                if (choice.Is(SelectTargetBoard.Nrf52840Dk))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipNrf52.Value)
            {
                choice.Option(SelectTargetBoard.Nrf52840Dongle, "ARCH_BOARD_NRF52840_DONGLE", "Nordic nRF52840 Dongle (PCA10059)")
                    .Help("This option selects the Nordic nRF52840 Dongle (PCA10059)");
                if (choice.Is(SelectTargetBoard.Nrf52840Dongle))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                }
            }

            if (Symbols.ArchChipNrf52.Value)
            {
                choice.Option(SelectTargetBoard.XiaoNrf52840, "ARCH_BOARD_XIAO_NRF52840", "Seeed Xiao nRF52840")
                    .Help("This option selects the Seeed Xiao nRF52840 Board");
                if (choice.Is(SelectTargetBoard.XiaoNrf52840))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipNrf52.Value)
            {
                choice.Option(SelectTargetBoard.ArduinoNano33ble, "ARCH_BOARD_ARDUINO_NANO_33BLE", "Arduino Nano 33 BLE Sense based on Nordic nRF52840")
                    .Help("Arduino Nano 33 BLE Sense based on Nordic nRF52840");
                if (choice.Is(SelectTargetBoard.ArduinoNano33ble))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipNrf52.Value)
            {
                choice.Option(SelectTargetBoard.ArduinoNano33bleRev2, "ARCH_BOARD_ARDUINO_NANO_33BLE_REV2", "Arduino Nano 33 BLE Sense Rev2 based on Nordic nRF52840")
                    .Help("Arduino Nano 33 BLE Sense Rev2 based on Nordic nRF52840");
                if (choice.Is(SelectTargetBoard.ArduinoNano33bleRev2))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipNrf52.Value)
            {
                choice.Option(SelectTargetBoard.Thingy52, "ARCH_BOARD_THINGY52", "Nordic Thingy:52 Prototyping platform")
                    .Help("This option selects the Nordic Thingy:52 prototyping platform");
                if (choice.Is(SelectTargetBoard.Thingy52))
                {
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipNrf53.Value)
            {
                choice.Option(SelectTargetBoard.Nrf5340Dk, "ARCH_BOARD_NRF5340_DK", "Nordic nRF5340 Development Kit (PCA10095)")
                    .Help("This option selects the nRF5340 Development Kit (PCA10095)");
                if (choice.Is(SelectTargetBoard.Nrf5340Dk))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipNrf53.Value)
            {
                choice.Option(SelectTargetBoard.Nrf5340AudioDk, "ARCH_BOARD_NRF5340_AUDIO_DK", "Nordic nRF5340 Audio Development Kit (PCA10121)")
                    .Help("This option selects the nRF5340 Audio Development Kit (PCA10121)");
                if (choice.Is(SelectTargetBoard.Nrf5340AudioDk))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                }
            }

            if (Symbols.ArchChipNrf53.Value)
            {
                choice.Option(SelectTargetBoard.Thingy53, "ARCH_BOARD_THINGY53", "Nordic Thingy:53 IoT prototyping platform")
                    .Help("This option selects the Thingy:53 multi-protocol IoT prototyping platform");
                if (choice.Is(SelectTargetBoard.Thingy53))
                {
                    Symbols.ArchHaveButtons.Value = true;
                }
            }

            if (Symbols.ArchChipNrf91.Value)
            {
                choice.Option(SelectTargetBoard.Nrf9160Dk, "ARCH_BOARD_NRF9160_DK", "Nordic nRF9160 Development Kit (PCA10090)")
                    .Help("This option selects the nRF9160 Development Kit (PCA10090)");
                if (choice.Is(SelectTargetBoard.Nrf9160Dk))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipNrf91.Value)
            {
                choice.Option(SelectTargetBoard.Thingy91, "ARCH_BOARD_THINGY91", "Nordic Thingy:91 cellular IoT prototyping platform - nRF9160")
                    .Help("This option selects the Thingy:91 cellular IoT prototyping platform - nRF9160 chip");
                if (choice.Is(SelectTargetBoard.Thingy91))
                {
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipNrf52.Value)
            {
                choice.Option(SelectTargetBoard.Thingy91Nrf52, "ARCH_BOARD_THINGY91_NRF52", "Nordic Thingy:91 cellular IoT prototyping platform - nRF52840")
                    .Help("This option selects the Thingy:91 cellular IoT prototyping platform - nRF52840 chip");
            }

            if (Symbols.ArchChipNrf52.Value)
            {
                choice.Option(SelectTargetBoard.Nrf9160DkNrf52, "ARCH_BOARD_NRF9160_DK_NRF52", "Nordic nRF9160 Development Kit (PCA10090) - nRF52840")
                    .Help("This option selects the nRF9160 Development Kit (PCA10090) - nRF52840 chip");
            }

            if (Symbols.ArchChipNuc120le3an.Value)
            {
                choice.Option(SelectTargetBoard.NutinyNuc120, "ARCH_BOARD_NUTINY_NUC120", "Nuvoton NuTiny NUC120")
                    .Help("This is the port to the Nuvoton NuTiny EVB 120 board.  This board uses a\nNuvoton NUC120 chip, specifically the NUC120LE3AN.  See http://www.nuvoton.com/\nfor further information.");
                if (choice.Is(SelectTargetBoard.NutinyNuc120))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipEfm32g880f128.Value)
            {
                choice.Option(SelectTargetBoard.OlimexEfm32g880f128Stk, "ARCH_BOARD_OLIMEX_EFM32G880F128_STK", "Olimex EFM32G880F128 STK")
                    .Help("This options selects the Olimex EFM32G880F128 STK");
                if (choice.Is(SelectTargetBoard.OlimexEfm32g880f128Stk))
                {
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipLpc2378.Value)
            {
                choice.Option(SelectTargetBoard.Olimexlpc2378, "ARCH_BOARD_OLIMEXLPC2378", "Olimex-lpc2378 board")
                    .Help("This port uses the Olimex-lpc2378 board and a GNU arm-nuttx-elf toolchain* under\nLinux or Cygwin.  STATUS: ostest and NSH configurations available.\nThis port for the NXP LPC2378 was contributed by Rommel Marcelo.");
                if (choice.Is(SelectTargetBoard.Olimexlpc2378))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipLpc3131.Value)
            {
                choice.Option(SelectTargetBoard.OlimexLpcH3131, "ARCH_BOARD_OLIMEX_LPC_H3131", "Olimex LPC-H3131 Development board")
                    .Help("Olimex LPC-H3131 development board.  This board is based on the\nNXP LPC3131 MCU.");
                if (choice.Is(SelectTargetBoard.OlimexLpcH3131))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipStr71x.Value)
            {
                choice.Option(SelectTargetBoard.OlimexStrp711, "ARCH_BOARD_OLIMEX_STRP711", "Olimex STR-P711 board")
                    .Help("This port uses the Olimex STR-P711 board and a GNU arm-nuttx-elf toolchain* under\nLinux or Cygwin. See the http://www.olimex.com/dev/str-p711.html\" for\nfurther information.  STATUS: Configurations for the basic OS test and NSH\nare complete and verified.");
                if (choice.Is(SelectTargetBoard.OlimexStrp711))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f405rg.Value)
            {
                choice.Option(SelectTargetBoard.Odrive36, "ARCH_BOARD_ODRIVE36", "Odrive V3.6 board")
                    .Help("This port uses the ODrive3.6 board. This is an open-source dual-motor\nFOC controller based on the STMicro STM32F405RG and TI DRV8301 gate drivers.\nSee https://odriverobotics.com/shop/odrive-v36 for further information.");
            }

            if (Symbols.ArchChipStm32f405rg.Value)
            {
                choice.Option(SelectTargetBoard.OlimexStm32h405, "ARCH_BOARD_OLIMEX_STM32H405", "Olimex STM32 H405 board")
                    .Help("This port uses the Olimex STM32 H405 board and a GNU arm-nuttx-elf\ntoolchain* under Linux or Cygwin. See the http://www.olimex.com for\nfurther information. This board features the STMicro STM32F405RGT6\nMCU.");
                if (choice.Is(SelectTargetBoard.OlimexStm32h405))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f407zg.Value)
            {
                choice.Option(SelectTargetBoard.OlimexStm32h407, "ARCH_BOARD_OLIMEX_STM32H407", "Olimex STM32 H407 board")
                    .Help("This port uses the Olimex STM32 H407 board and a GNU arm-nuttx-elf\ntoolchain* under Linux or Cygwin. See the http://www.olimex.com for\nfurther information. This board features the STMicro STM32F407ZGT6 (144pins).");
                if (choice.Is(SelectTargetBoard.OlimexStm32h407))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f407zg.Value || Symbols.ArchChipStm32f407ze.Value)
            {
                choice.Option(SelectTargetBoard.OlimexStm32e407, "ARCH_BOARD_OLIMEX_STM32E407", "Olimex STM32 E407 board")
                    .Help("Olimex STM32 E407 board based on the STMicro STM32F407ZGT6 (144pins)\nor STM32F407ZE on newer boards.");
                if (choice.Is(SelectTargetBoard.OlimexStm32e407))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f107vc.Value)
            {
                choice.Option(SelectTargetBoard.OlimexStm32p107, "ARCH_BOARD_OLIMEX_STM32P107", "Olimex STM32 P107 board")
                    .Help("This port uses the Olimex STM32 P107 board and a GNU arm-nuttx-elf toolchain* under\nLinux or Cygwin. See the http://www.olimex.com for further information. This\nboard features the STMicro STM32F107VC MCU");
            }

            if (Symbols.ArchChipStm32f207ze.Value)
            {
                choice.Option(SelectTargetBoard.OlimexStm32p207, "ARCH_BOARD_OLIMEX_STM32P207", "Olimex STM32 P207 board")
                    .Help("This port uses the Olimex STM32 P207 board and a GNU arm-nuttx-elf\ntoolchain under Linux or Cygwin. See the http://www.olimex.com for\nfurther information. This board features the STMicro STM32F207ZE MCU");
                if (choice.Is(SelectTargetBoard.OlimexStm32p207))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f407zg.Value)
            {
                choice.Option(SelectTargetBoard.OlimexStm32p407, "ARCH_BOARD_OLIMEX_STM32P407", "Olimex STM32 P407 board")
                    .Help("This port uses the Olimex STM32 P407 board and a GNU arm-nuttx-elf\ntoolchain under Linux or Cygwin. See the http://www.olimex.com for\nfurther information. This board features the STMicro STM32F407ZG MCU");
                if (choice.Is(SelectTargetBoard.OlimexStm32p407))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f103rb.Value)
            {
                choice.Option(SelectTargetBoard.OlimexinoStm32, "ARCH_BOARD_OLIMEXINO_STM32", "Olimexino STM32 board")
                    .Help("This port uses the Olimexino STM32 board and a GNU arm-nuttx-elf\ntoolchain under Linux or Cygwin. See the http://www.olimex.com for\nfurther information. This board features the STMicro STM32F103RBT6 MCU.\nContributed by David Sidrane.");
                if (choice.Is(SelectTargetBoard.OlimexinoStm32))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipLpc1788.Value)
            {
                choice.Option(SelectTargetBoard.Open1788, "ARCH_BOARD_OPEN1788", "Wave Share Open1788")
                    .Help("This port uses the Wave Share Open1788 board. See the\nhttp://wvshare.com/product/Open1788-Standard.htm for further\ninformation. This board features the NXP LPC1788 MCU");
                if (choice.Is(SelectTargetBoard.Open1788))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipMor1kx.Value)
            {
                choice.Option(SelectTargetBoard.Or1k, "ARCH_BOARD_OR1K", "OpenRISC generic board")
                    .Help("Generic OpenRISC board.");
                if (choice.Is(SelectTargetBoard.Or1k))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipZ8018216fsg.Value)
            {
                choice.Option(SelectTargetBoard.P112, "ARCH_BOARD_P112", "P112 Z180-based platform")
                    .Help("The P112 is notable because it was the first of the hobbyist single board\ncomputers to reach the production stage. The P112 hobbyist computers\nwere relatively widespread and inspired other hobbyist centered home brew\ncomputing projects such as N8VEM home brew computing project. The P112\nproject still maintains many devoted enthusiasts and has an online\nrepository of software and other information.\n\nThe P112 computer originated as a commercial product of \"D-X Designs Pty\nLtd\" of Australia. They describe the computer as \"The P112 is a stand-alone\n8-bit CPU board. Typically running CP/M (tm) or a similar operating system,\nit provides a Z80182 (Z-80 upgrade) CPU with up to 1MB of memory, serial,\nparallel and diskette IO, and realtime clock, in a 3.5-inch drive form factor.\nPowered solely from 5V, it draws 150mA (nominal: not including disk drives)\nwith a 16MHz CPU clock. Clock speeds up to 24.576MHz are possible.\"\n\nThe P112 board was last available new in 1996 by Dave Brooks. In late 2004\non the Usenet Newsgroup comp.os.cpm, talk about making another run of P112\nboards was discussed. David Griffith decided to produce additional P112 kits\nwith Dave Brooks blessing and the assistance of others. In addition Terry\nGulczynski makes additional P112 derivative hobbyist home brew computers.\nHal Bower was very active in the mid 1990's on the P112 project and ported\nthe \"Banked/Portable BIOS\".");
            }

            if (Symbols.ArchChipA10.Value)
            {
                choice.Option(SelectTargetBoard.PcduinoA10, "ARCH_BOARD_PCDUINO_A10", "pcDuino A10")
                    .Help("This is the port of NuttX to the Allwinner A10-based pcDuino v1\nboard.  See http://www.pcduino.com/ for information about pcDuino Lite, v1,\nand v2.  I have not compared these boards in detail, but I believe that\nthe differences are cosmetic.  This port was developed on the v1 board,\nbut the others may be compatible.");
                if (choice.Is(SelectTargetBoard.PcduinoA10))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipAm335x.Value)
            {
                choice.Option(SelectTargetBoard.BeagleboneBlack, "ARCH_BOARD_BEAGLEBONE_BLACK", "beaglebone black")
                    .Help("This is the port of NuttX to the TI Beaglebone Black board.");
                if (choice.Is(SelectTargetBoard.BeagleboneBlack))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipAm67.Value)
            {
                choice.Option(SelectTargetBoard.T3GemO1, "ARCH_BOARD_T3_GEM_O1", "T3 Gemstone O1")
                    .Help("This is the port of NuttX to the T3 Gemstone O1 board.");
            }

            if (Symbols.ArchChipPic32mx795f512l.Value)
            {
                choice.Option(SelectTargetBoard.Pic32mxStarterkit, "ARCH_BOARD_PIC32MX_STARTERKIT", "Microchip PIC32MX Ethernet Starter Kit (DM320004)")
                    .Help("This is the port of NuttX to the Microchip PIC32 Ethernet Starter Kit\n(DM320004) with the Multimedia Expansion Board (MEB, DM320005).\nSee www.microchip.com for further information.");
                if (choice.Is(SelectTargetBoard.Pic32mxStarterkit))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipPic32mx795f512l.Value)
            {
                choice.Option(SelectTargetBoard.Pic32mx7mmb, "ARCH_BOARD_PIC32MX7MMB", "Mikroelektronika PIC32MX7 MMB")
                    .Help("This is the port NuttX to the Mikroelektronika PIC32MX7 Multimedia Board\n(MMB).  See http://www.mikroe.com/ for further information.");
                if (choice.Is(SelectTargetBoard.Pic32mx7mmb))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipPic32mz2048ech.Value || Symbols.ArchChipPic32mz2048ecm.Value)
            {
                choice.Option(SelectTargetBoard.Pic32mzStarterkit, "ARCH_BOARD_PIC32MZ_STARTERKIT", "Microchip PIC32MZ Ethernet Starter Kit ((DM320006)")
                    .Help("This is the port of NuttX to the Microchip PIC32MZ Embedded\nConnectivity (EC) Starter Kit.  There are two configurations of the\nstarter kit:\n\n1) The PIC32MZ Embedded Connectivity Starter Kit based on the\n   PIC32MZ2048ECH144-I/PH chip (DM320006), and\n2) The PIC32MZ Embedded Connectivity Starter Kit based on the\n   PIC32MZ2048ECM144-I/PH w/Crypto Engine (DM320006-C)\n\nSee www.microchip.com for further information.");
                if (choice.Is(SelectTargetBoard.Pic32mzStarterkit))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    if (Symbols.Pic32mzGpioirqPortb.Value)
                    {
                        Symbols.ArchHaveIrqbuttons.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipStm32f429z.Value)
            {
                choice.Option(SelectTargetBoard.NucleoF429zi, "ARCH_BOARD_NUCLEO_F429ZI", "STMicro NUCLEO-F429ZI")
                    .Help("STMicro Nucleo-F429zi board based on the STMicro STM32F429ZIT6 MCU.");
                if (choice.Is(SelectTargetBoard.NucleoF429zi))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f722ze.Value)
            {
                choice.Option(SelectTargetBoard.NucleoF722ze, "ARCH_BOARD_NUCLEO_F722ZE", "STMicro NUCLEO-F722ZE")
                    .Help("STMicro Nucleo F722ZE board based on STM32F722ZET6,\na 216MHz Cortex-M7, w/FPU, 512KiB Flash memory and 256KiB SRAM.");
                if (choice.Is(SelectTargetBoard.NucleoF722ze))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f746zg.Value)
            {
                choice.Option(SelectTargetBoard.NucleoF746zg, "ARCH_BOARD_NUCLEO_F746ZG", "STMicro NUCLEO-F746ZG")
                    .Help("STMicro Nucleo F746ZG board based on STM32F746ZGT6\na 216MHz Cortex-M7, w/FPU, 1024KiB Flash memory and 320KiB SRAM.");
                if (choice.Is(SelectTargetBoard.NucleoF746zg))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f767zi.Value)
            {
                choice.Option(SelectTargetBoard.NucleoF767zi, "ARCH_BOARD_NUCLEO_F767ZI", "STMicro NUCLEO-F767ZI")
                    .Help("STMicro Nucleo F767ZI board based on STM32F767ZIT6,\na 216MHz Cortex-M7, w/DPFPU 2048KiB Flash memory and 512KiB SRAM.");
                if (choice.Is(SelectTargetBoard.NucleoF767zi))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32l073rz.Value)
            {
                choice.Option(SelectTargetBoard.NucleoL073rz, "ARCH_BOARD_NUCLEO_L073RZ", "STM32L073RZU6 Nucleo L073RZ")
                    .Help("STMicro Nucleo L073RZ board based on the STMicro STM32L073RZU6 MCU.");
                if (choice.Is(SelectTargetBoard.NucleoL073rz))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32l496zg.Value)
            {
                choice.Option(SelectTargetBoard.NucleoL496zg, "ARCH_BOARD_NUCLEO_L496ZG", "STM32L496 Nucleo L496ZG")
                    .Help("STMicro Nucleo-144 development board featuring STMicroelectronics\nF2, F3, F4, F7 and L4 MCU families.  The board is a \"Hardware pattern\"\nthat can be populated with the 144 pin package of the following MCUs:\n\n        Target STM32    Order code\n        STM32F207ZGT6   NUCLEO-F207ZG\n        STM32F303ZET6   NUCLEO-F303ZE\n        STM32F429ZIT6   NUCLEO-F429ZI\n        STM32F446ZET6   NUCLEO-F446ZE\n        STM32F746ZGT6   NUCLEO-F746ZG\n        STM32F767ZIT6   NUCLEO-F767ZI\n        STM32L496ZGT6   NUCLEO-L496ZG\n        STM32L496ZGT6P  NUCLEO-L496ZG-P\n\nSupported in this configuration are:\n\n        NUCLEO-L496ZG - STM32L496ZGT6 a 80MHz Cortex-M4, w/FPU -\n                1024KiB Flash memory and 320KiB SRAM.");
                if (choice.Is(SelectTargetBoard.NucleoL496zg))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f072rb.Value)
            {
                choice.Option(SelectTargetBoard.NucleoF072rb, "ARCH_BOARD_NUCLEO_F072RB", "STM32F072 Nucleo F072RB")
                    .Help("STMicro Nucleo F072RB board based on the STMicro STM32F072RBT6 MCU.");
                if (choice.Is(SelectTargetBoard.NucleoF072rb))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f091rc.Value)
            {
                choice.Option(SelectTargetBoard.NucleoF091rc, "ARCH_BOARD_NUCLEO_F091RC", "STM32F091 Nucleo F091RC")
                    .Help("STMicro Nucleo F091RC board based on the STMicro STM32F091RCT6 MCU.");
                if (choice.Is(SelectTargetBoard.NucleoF091rc))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f103rb.Value)
            {
                choice.Option(SelectTargetBoard.NucleoF103rb, "ARCH_BOARD_NUCLEO_F103RB", "STM32F103 Nucleo F103RB")
                    .Help("STMicro Nucleo F103RB board based on the STMicro STM32F103RBT6 MCU.");
                if (choice.Is(SelectTargetBoard.NucleoF103rb))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f207zg.Value)
            {
                choice.Option(SelectTargetBoard.NucleoF207zg, "ARCH_BOARD_NUCLEO_F207ZG", "STM32F207 Nucleo F207ZG")
                    .Help("STMicro Nucleo F207ZG board based on the STMicro STM32F207ZGT6 MCU.");
                if (choice.Is(SelectTargetBoard.NucleoF207zg))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f302r8.Value)
            {
                choice.Option(SelectTargetBoard.NucleoF302r8, "ARCH_BOARD_NUCLEO_F302R8", "STM32F303 Nucleo F302R8")
                    .Help("STMicro Nucleo F302R8 board based on the STMicro STM32F302R8T6 MCU.");
                if (choice.Is(SelectTargetBoard.NucleoF302r8))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f303re.Value)
            {
                choice.Option(SelectTargetBoard.NucleoF303re, "ARCH_BOARD_NUCLEO_F303RE", "STM32F303 Nucleo F303RE")
                    .Help("STMicro Nucleo F303RE board based on the STMicro STM32F303RET6 MCU.");
                if (choice.Is(SelectTargetBoard.NucleoF303re))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f303ze.Value)
            {
                choice.Option(SelectTargetBoard.NucleoF303ze, "ARCH_BOARD_NUCLEO_F303ZE", "STM32F303 Nucleo F303ZE")
                    .Help("STMicro Nucleo F303ZE board based on the STMicro STM32F303ZET6 MCU.");
                if (choice.Is(SelectTargetBoard.NucleoF303ze))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f334r8.Value)
            {
                choice.Option(SelectTargetBoard.NucleoF334r8, "ARCH_BOARD_NUCLEO_F334R8", "STM32F334 Nucleo F334R8")
                    .Help("STMicro Nucleo F334R8 board based on the STMicro STM32F334R8 MCU.");
                if (choice.Is(SelectTargetBoard.NucleoF334r8))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f401re.Value)
            {
                choice.Option(SelectTargetBoard.NucleoF401re, "ARCH_BOARD_NUCLEO_F401RE", "STM32F401 Nucleo F401RE")
                    .Help("This is a minimal configuration that supports low-level test of the\nNucleo F401RE in the NuttX source tree.");
                if (choice.Is(SelectTargetBoard.NucleoF401re))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f401rc.Value)
            {
                choice.Option(SelectTargetBoard.Stm32f401rcRs485, "ARCH_BOARD_STM32F401RC_RS485", "STM32F401RC-RS485 Board")
                    .Help("This is a minimal configuration that supports low-level test of the\nSTM32F401RC-RS485 in the NuttX source tree.");
                if (choice.Is(SelectTargetBoard.Stm32f401rcRs485))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f410rb.Value)
            {
                choice.Option(SelectTargetBoard.NucleoF410rb, "ARCH_BOARD_NUCLEO_F410RB", "STM32F410 Nucleo F410RB")
                    .Help("This is a minimal configuration that supports low-level test of the\nNucleo F410RB in the NuttX source tree.");
                if (choice.Is(SelectTargetBoard.NucleoF410rb))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f411re.Value)
            {
                choice.Option(SelectTargetBoard.NucleoF411re, "ARCH_BOARD_NUCLEO_F411RE", "STM32F411 Nucleo F411RE")
                    .Help("This is a minimal configuration that supports low-level test of the\nNucleo F411RE in the NuttX source tree.");
                if (choice.Is(SelectTargetBoard.NucleoF411re))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f412zg.Value)
            {
                choice.Option(SelectTargetBoard.NucleoF412zg, "ARCH_BOARD_NUCLEO_F412ZG", "STM32F412 Nucleo F412ZG")
                    .Help("This is a minimal configuration that supports low-level test of the\nNucleo F412ZG in the NuttX source tree.");
                if (choice.Is(SelectTargetBoard.NucleoF412zg))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f446r.Value)
            {
                choice.Option(SelectTargetBoard.NucleoF446re, "ARCH_BOARD_NUCLEO_F446RE", "STM32F446 Nucleo F446RE")
                    .Help("This is a minimal configuration that supports low-level test of the\nNucleo F446RE in the NuttX source tree.");
                if (choice.Is(SelectTargetBoard.NucleoF446re))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32g071rb.Value)
            {
                choice.Option(SelectTargetBoard.Stm32g071bDisco, "ARCH_BOARD_STM32G071B_DISCO", "STM32G071 STM32G071B-DISO")
                    .Help("The STM32G071B-DISCO board based on the STM32G071RB MCU");
                if (choice.Is(SelectTargetBoard.Stm32g071bDisco))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipStm32g070rb.Value)
            {
                choice.Option(SelectTargetBoard.NucleoG070rb, "ARCH_BOARD_NUCLEO_G070RB", "STM32G070 Nucleo G070RB")
                    .Help("This is a minimal configuration that supports low-level test of the\nNucleo G070RB in the NuttX source tree.");
                if (choice.Is(SelectTargetBoard.NucleoG070rb))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32g071rb.Value)
            {
                choice.Option(SelectTargetBoard.NucleoG071rb, "ARCH_BOARD_NUCLEO_G071RB", "STM32G071 Nucleo G071RB")
                    .Help("This is a minimal configuration that supports low-level test of the\nNucleo G071RB in the NuttX source tree.");
                if (choice.Is(SelectTargetBoard.NucleoG071rb))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32g0b1re.Value)
            {
                choice.Option(SelectTargetBoard.NucleoG0b1re, "ARCH_BOARD_NUCLEO_G0B1RE", "STM32G0B1 Nucleo G0B1RE")
                    .Help("This is a minimal configuration that supports low-level test of the\nNucleo G0B1RE in the NuttX source tree.");
                if (choice.Is(SelectTargetBoard.NucleoG0b1re))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32l152re.Value)
            {
                choice.Option(SelectTargetBoard.NucleoL152re, "ARCH_BOARD_NUCLEO_L152RE", "STM32L152 Nucleo L152RE")
                    .Help("STMicro Nucleo L152RE board based on the STMicro STM32L152REU6 MCU.");
                if (choice.Is(SelectTargetBoard.NucleoL152re))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32l432kc.Value)
            {
                choice.Option(SelectTargetBoard.NucleoL432kc, "ARCH_BOARD_NUCLEO_L432KC", "STM32L432 Nucleo-32 L432KC")
                    .Help("STMicro Nucleo-32 L432KC board based on the STMicro STM32L432KCU6 MCU.");
                if (choice.Is(SelectTargetBoard.NucleoL432kc))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32l452re.Value)
            {
                choice.Option(SelectTargetBoard.NucleoL452re, "ARCH_BOARD_NUCLEO_L452RE", "STM32L452 Nucleo L452RE")
                    .Help("STMicro Nucleo L452RE board based on the STMicro STM32L452RET6 MCU.");
                if (choice.Is(SelectTargetBoard.NucleoL452re))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32l476rg.Value)
            {
                choice.Option(SelectTargetBoard.NucleoL476rg, "ARCH_BOARD_NUCLEO_L476RG", "STM32L476 Nucleo L476RG")
                    .Help("STMicro Nucleo L476RG board based on the STMicro STM32L476RGT6 MCU.");
                if (choice.Is(SelectTargetBoard.NucleoL476rg))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32l476jg.Value)
            {
                choice.Option(SelectTargetBoard.StevalStlcs01v1, "ARCH_BOARD_STEVAL_STLCS01V1", "STEVAL-STLCS01V1 (SensorTile)")
                    .Help("STMicro STEVAL-STLCS01V1 (SensorTile) based on the STMicro STM32L476JG MCU.");
                if (choice.Is(SelectTargetBoard.StevalStlcs01v1))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipStm32l552ze.Value)
            {
                choice.Option(SelectTargetBoard.NucleoL552ze, "ARCH_BOARD_NUCLEO_L552ZE", "STM32L552 Nucleo L552ZE")
                    .Help("STMicro Nucleo STM32L552 board based on the STMicro STM32L552ZET6 MCU.");
                if (choice.Is(SelectTargetBoard.NucleoL552ze))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32wb55rg.Value)
            {
                choice.Option(SelectTargetBoard.Flipperzero, "ARCH_BOARD_FLIPPERZERO", "Flipper Zero")
                    .Help("Flipper Zero device based on the STMicro STM32WB55RGV6 MCU.");
                if (choice.Is(SelectTargetBoard.Flipperzero))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32wb55rg.Value)
            {
                choice.Option(SelectTargetBoard.NucleoWb55rg, "ARCH_BOARD_NUCLEO_WB55RG", "STM32WB55 Nucleo WB55RG")
                    .Help("STMicro Nucleo WB55RG board based on the STMicro STM32WB55RGV6 MCU.");
                if (choice.Is(SelectTargetBoard.NucleoWb55rg))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32wl55jcCpu1.Value || Symbols.ArchChipStm32wl55jcCpu2.Value)
            {
                choice.Option(SelectTargetBoard.NucleoWl55jc, "ARCH_BOARD_NUCLEO_WL55JC", "STM32WL55 Nucleo WL55JC")
                    .Help("STMicro Nucleo STM32WL55 board based on the STMicro STM32WL55JC MCU.");
                if (choice.Is(SelectTargetBoard.NucleoWl55jc))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipQemuI486.Value)
            {
                choice.Option(SelectTargetBoard.QemuI486, "ARCH_BOARD_QEMU_I486", "Qemu i486 Mode")
                    .Help("Port of NuttX to QEMU in i486 mode.  This port will also run on real i486\nhardware (Google the Bifferboard).");
            }

            if (Symbols.ArchChipIntel64Qemu.Value)
            {
                choice.Option(SelectTargetBoard.Intel64Qemu, "ARCH_BOARD_INTEL64_QEMU", "Intel64 for Qemu simulator")
                    .Help("Port of NuttX to QEMU in intel64 mode.  This port will also run on real\ngeneric Intel64 hardware.");
            }

            if (Symbols.ArchChipRp2040.Value)
            {
                choice.Option(SelectTargetBoard.RaspberrypiPico, "ARCH_BOARD_RASPBERRYPI_PICO", "Raspberry Pi Pico board (not W)")
                    .Help("This is a port to the Raspberry Pi Pico board.");
                if (choice.Is(SelectTargetBoard.RaspberrypiPico))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipRp2040.Value)
            {
                choice.Option(SelectTargetBoard.RaspberrypiPicoW, "ARCH_BOARD_RASPBERRYPI_PICO_W", "Raspberry Pi Pico W board")
                    .Help("This is a port to the Raspberry Pi Pico W board.");
            }

            if (Symbols.ArchChipBcm2711.Value)
            {
                choice.Option(SelectTargetBoard.Raspberrypi4b, "ARCH_BOARD_RASPBERRYPI_4B", "Raspberry Pi Model 4B")
                    .Help("This is a port to the Raspberry Pi Model 4B.");
                if (choice.Is(SelectTargetBoard.Raspberrypi4b))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipRp2040.Value)
            {
                choice.Option(SelectTargetBoard.PimoroniTiny2040, "ARCH_BOARD_PIMORONI_TINY2040", "Pimoroni Tiny2040 board")
                    .Help("This is a port to the Pimoroni Tiny2040 board.\nSupport is derived from Raspberry Pi Pico support.\nSTATUS:  Work has just began on this port.");
            }

            if (Symbols.ArchChipRp2040.Value)
            {
                choice.Option(SelectTargetBoard.AdafruitFeatherRp2040, "ARCH_BOARD_ADAFRUIT_FEATHER_RP2040", "Adafruit Feather RP2040 board")
                    .Help("This is a port to the Adafruit Feather RP2040 board.\nSupport is derived from Raspberry Pi Pico support.");
            }

            if (Symbols.ArchChipRp2040.Value)
            {
                choice.Option(SelectTargetBoard.SeeedXiaoRp2040, "ARCH_BOARD_SEEED_XIAO_RP2040", "Seeed Studio XIAO RP2040 board")
                    .Help("This is a port to the Seeed Studio XIAO RP2040 board.\nSupport is derived from Raspberry Pi Pico support.");
                if (choice.Is(SelectTargetBoard.SeeedXiaoRp2040))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipRp2040.Value)
            {
                choice.Option(SelectTargetBoard.AdafruitKb2040, "ARCH_BOARD_ADAFRUIT_KB2040", "Adafruit KB2040 board")
                    .Help("This is a port to the Adafruit KB2040 board.\nSupport is derived from Raspberry Pi Pico support.");
            }

            if (Symbols.ArchChipRp2040.Value)
            {
                choice.Option(SelectTargetBoard.AdafruitQtPyRp2040, "ARCH_BOARD_ADAFRUIT_QT_PY_RP2040", "Adafruit QT Py RP2040 board")
                    .Help("This is a port to the Adafruit QT Py RP2040 board.\nSupport is derived from Raspberry Pi Pico support.");
            }

            if (Symbols.ArchChipRp23xx.Value)
            {
                choice.Option(SelectTargetBoard.RaspberrypiPico2, "ARCH_BOARD_RASPBERRYPI_PICO_2", "Raspberry Pi Pico 2 board (not Pico, not W)")
                    .Help("This is a port to the Raspberry Pi Pico 2 board.");
                if (choice.Is(SelectTargetBoard.RaspberrypiPico2))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipRp23xxRv.Value)
            {
                choice.Option(SelectTargetBoard.RaspberrypiPico2Rv, "ARCH_BOARD_RASPBERRYPI_PICO_2_RV", "Raspberry Pi Pico 2 board RISC-V (not Pico, not W)")
                    .Help("This is a port to the Raspberry Pi Pico 2 RISC-V board.");
                if (choice.Is(SelectTargetBoard.RaspberrypiPico2Rv))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipRp23xx.Value)
            {
                choice.Option(SelectTargetBoard.XiaoRp2350, "ARCH_BOARD_XIAO_RP2350", "Seeed Xiao RP2350")
                    .Help("This is a port to the Seeed Xiao RP2350 board.");
                if (choice.Is(SelectTargetBoard.XiaoRp2350))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipRp23xx.Value)
            {
                choice.Option(SelectTargetBoard.PimoroniPico2Plus, "ARCH_BOARD_PIMORONI_PICO_2_PLUS", "Pimoroni Pico 2 Plus")
                    .Help("This is a port to the Pimoroni Pico 2 Plus board.");
                if (choice.Is(SelectTargetBoard.PimoroniPico2Plus))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                    Symbols.Rp23xxRp2350b.Value = true;
                }
            }

            if (Symbols.ArchChipRp2040.Value)
            {
                choice.Option(SelectTargetBoard.WaveshareRp2040Lcd128, "ARCH_BOARD_WAVESHARE_RP2040_LCD_1_28", "Waveshare RP2040 LCD 1.28 board")
                    .Help("This is a port to the Waveshare RP2040 LCD 1.28 board.\nSupport is derived from Raspberry Pi Pico support.");
            }

            if (Symbols.ArchChipRp2040.Value)
            {
                choice.Option(SelectTargetBoard.W5500EvbPico, "ARCH_BOARD_W5500_EVB_PICO", "WIZnet W5500-EVB-Pico board")
                    .Help("This is a port to the WIZnet W5500-EVB-Pico board.\nSupport is derived from Raspberry Pi Pico support.");
                if (choice.Is(SelectTargetBoard.W5500EvbPico))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipRp2040.Value)
            {
                choice.Option(SelectTargetBoard.WaveshareRp2040Zero, "ARCH_BOARD_WAVESHARE_RP2040_ZERO", "Waveshare RP2040 Zero board")
                    .Help("This is a port to the Waveshare RP2040 Zero board.\nSupport is derived from Raspberry Pi Pico support.");
            }

            if (Symbols.ArchChipR5f565neddfc.Value)
            {
                choice.Option(SelectTargetBoard.Rx65n, "ARCH_BOARD_RX65N", "RX65N renesas board")
                    .Help("This is a port of the renesas RX65N on the Renesas RX65N board.\nSTATUS:  Work has just began on this port.");
                if (choice.Is(SelectTargetBoard.Rx65n))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                }
            }

            if (Symbols.ArchChipR5f565neddfc.Value)
            {
                choice.Option(SelectTargetBoard.Rx65nRsk1mb, "ARCH_BOARD_RX65N_RSK1MB", "RX65N on RSKRX65N-1MB renesas board")
                    .Help("This is a port of the renesas RX65N on the Renesas RX65N board.\nSTATUS:  Work has just began on this port.");
                if (choice.Is(SelectTargetBoard.Rx65nRsk1mb))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                }
            }

            if (Symbols.ArchChipR5f565nehdfc.Value)
            {
                choice.Option(SelectTargetBoard.Rx65nRsk2mb, "ARCH_BOARD_RX65N_RSK2MB", "RX65N on RSKRX65N-2MB renesas board")
                    .Help("This is a port of the renesas RX65N on the Renesas RX65N board.\nSTATUS:  Work has just began on this port.");
                if (choice.Is(SelectTargetBoard.Rx65nRsk2mb))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                }
            }

            if (Symbols.ArchChipR5f565nehdfp.Value)
            {
                choice.Option(SelectTargetBoard.Rx65nGrrose, "ARCH_BOARD_RX65N_GRROSE", "RX65N on GR-ROSE renesas board")
                    .Help("This is a port of the renesas RX65N on the Renesas RX65N board.\nSTATUS:  Work has just began on this port.");
                if (choice.Is(SelectTargetBoard.Rx65nGrrose))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipRv32m1.Value)
            {
                choice.Option(SelectTargetBoard.Rv32m1Vega, "ARCH_BOARD_RV32M1_VEGA", "RV32M1 VEGA board")
                    .Help("This is the board configuration for the port of NuttX to the\nRV32M1 VEGA board. This board features the RV32M1 RISC-V Core(s).");
                if (choice.Is(SelectTargetBoard.Rv32m1Vega))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipQemuRv.Value)
            {
                choice.Option(SelectTargetBoard.QemuRvVirt, "ARCH_BOARD_QEMU_RV_VIRT", "QEMU RV Virt")
                    .Help("This is the board configuration for the port of NuttX to the\nQEMU RV32 Virt board. This board features the QEMU RV32 CPU.");
                if (choice.Is(SelectTargetBoard.QemuRvVirt))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipJh7110.Value)
            {
                choice.Option(SelectTargetBoard.Jh7110Star64, "ARCH_BOARD_JH7110_STAR64", "PINE64 Star64")
                    .Help("This options selects support for NuttX on PINE64 Star64 based\non StarFive JH7110 SoC.");
            }

            if (Symbols.ArchChipK230.Value)
            {
                choice.Option(SelectTargetBoard.K230Canmv, "ARCH_BOARD_K230_CANMV", "CanMV K230")
                    .Help("This selects NuttX on CanMV-K230 board with Kendryte K230 SoC.");
            }

            if (Symbols.ArchChipBl808.Value)
            {
                choice.Option(SelectTargetBoard.Bl808Ox64, "ARCH_BOARD_BL808_OX64", "PINE64 Ox64")
                    .Help("This options selects support for NuttX on PINE64 Ox64 based\non Bouffalo Lab BL808 SoC.");
                if (choice.Is(SelectTargetBoard.Bl808Ox64))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipSg2000.Value)
            {
                choice.Option(SelectTargetBoard.Sg2000MilkvDuos, "ARCH_BOARD_SG2000_MILKV_DUOS", "Milk-V Duo S")
                    .Help("This options selects support for NuttX on Milk-V Duo S based\non SOPHGO SG2000 SoC.");
            }

            if (Symbols.ArchChipEic7700x.Value)
            {
                choice.Option(SelectTargetBoard.Eic7700xStarpro64, "ARCH_BOARD_EIC7700X_STARPRO64", "PINE64 StarPro64")
                    .Help("This options selects support for NuttX on PINE64 StarPro64 based\non ESWIN EIC7700X SoC.");
            }

            if (Symbols.ArchChipS32k118.Value)
            {
                choice.Option(SelectTargetBoard.S32k118evb, "ARCH_BOARD_S32K118EVB", "NXP S32K118EVB")
                    .Help("This options selects support for NuttX on the NXP S32K118EVB board\nfeaturing the S32K118 Cortex-M0+.");
                if (choice.Is(SelectTargetBoard.S32k118evb))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipS32k144.Value)
            {
                choice.Option(SelectTargetBoard.S32k144evb, "ARCH_BOARD_S32K144EVB", "NXP S32K144EVB")
                    .Help("This options selects support for NuttX on the NXP S32K144EVB board\nfeaturing the S32K144 Cortex-M4F.");
                if (choice.Is(SelectTargetBoard.S32k144evb))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipS32k144.Value)
            {
                choice.Option(SelectTargetBoard.RddroneBms772, "ARCH_BOARD_RDDRONE_BMS772", "NXP RDDRONE-BMS772")
                    .Help("This options selects support for NuttX on the NXP RDDRONE-BMS772\nboard featuring the S32K144 Cortex-M4F.");
                if (choice.Is(SelectTargetBoard.RddroneBms772))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipS32k146.Value)
            {
                choice.Option(SelectTargetBoard.S32k146evb, "ARCH_BOARD_S32K146EVB", "NXP S32K146EVB")
                    .Help("This options selects support for NuttX on the NXP S32K146EVB board\nfeaturing the S32K146 Cortex-M4F.");
                if (choice.Is(SelectTargetBoard.S32k146evb))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipS32k146.Value)
            {
                choice.Option(SelectTargetBoard.Ucans32k146, "ARCH_BOARD_UCANS32K146", "NXP UCANS32K146")
                    .Help("This options selects support for NuttX on the NXP UCANS32K1 board\nfeaturing the S32K146 Cortex-M4F.");
                if (choice.Is(SelectTargetBoard.Ucans32k146))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipS32k148.Value)
            {
                choice.Option(SelectTargetBoard.S32k148evb, "ARCH_BOARD_S32K148EVB", "NXP S32K148EVB")
                    .Help("This options selects support for NuttX on the NXP S32K148EVB board\nfeaturing the S32K148 Cortex-M4F.");
                if (choice.Is(SelectTargetBoard.S32k148evb))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipS32k344.Value)
            {
                choice.Option(SelectTargetBoard.S32k344evb, "ARCH_BOARD_S32K344EVB", "NXP S32K344EVB")
                    .Help("This options selects support for NuttX on the NXP S32K344EVB board\nfeaturing the S32K344 Cortex-M7.");
                if (choice.Is(SelectTargetBoard.S32k344evb))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipS32k344.Value)
            {
                choice.Option(SelectTargetBoard.MrCanhubk3, "ARCH_BOARD_MR_CANHUBK3", "NXP MR-CANHUBK3")
                    .Help("This options selects support for NuttX on the NXP MR-CANHUBK3 board\nfeaturing the S32K344 Cortex-M7.");
                if (choice.Is(SelectTargetBoard.MrCanhubk3))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipMps2An500.Value)
            {
                choice.Option(SelectTargetBoard.Mps2An500, "ARCH_BOARD_MPS2_AN500", "Arm MPS2 AN500")
                    .Help("This options selects support for NuttX on the MPS2 AN500\nboard featuring the Cortex-M7.");
                if (choice.Is(SelectTargetBoard.Mps2An500))
                {
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipMps2An521.Value)
            {
                choice.Option(SelectTargetBoard.Mps2An521, "ARCH_BOARD_MPS2_AN521", "Arm MPS2 AN521")
                    .Help("This options selects support for NuttX on the MPS2 AN521\nboard featuring the Cortex-M33.");
                if (choice.Is(SelectTargetBoard.Mps2An521))
                {
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipMps3An547.Value)
            {
                choice.Option(SelectTargetBoard.Mps3An547, "ARCH_BOARD_MPS3_AN547", "Arm MPS3 AN547")
                    .Help("This options selects support for NuttX on the MPS3 AN547\nboard featuring the Cortex-M55.");
                if (choice.Is(SelectTargetBoard.Mps3An547))
                {
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipImx66Quad.Value)
            {
                choice.Option(SelectTargetBoard.Sabre6quad, "ARCH_BOARD_SABRE_6QUAD", "NXP/Freescale i.MX6 Sabre-6Quad board")
                    .Help("This options selects support for NuttX on the NXP/Freescale Sabre\nboard featuring the iMX 6Quad CPU.");
                if (choice.Is(SelectTargetBoard.Sabre6quad))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipTc397.Value)
            {
                choice.Option(SelectTargetBoard.A2gTc3975vTft, "ARCH_BOARD_A2G_TC397_5V_TFT", "Infineon's AURIX TC397 board: KIT_A2G_TC397_5V_TFT")
                    .Help("This options selects support for NuttX on the Infineon's AURIX board\nboard featuring the TC397 6Quad CPU.");
            }

            if (Symbols.ArchChipTc4da.Value)
            {
                choice.Option(SelectTargetBoard.TriboardTc4x9Com, "ARCH_BOARD_TRIBOARD_TC4X9_COM", "Infineon's AURIX TC4DA board: TRIBOARD_TC4X9_COM")
                    .Help("This options selects support for NuttX on the Infineon's AURIX board\nboard featuring the TC4DA 6Quad CPU.");
            }

            if (Symbols.ArchChipQemuArm.Value)
            {
                choice.Option(SelectTargetBoard.QemuArmv7a, "ARCH_BOARD_QEMU_ARMV7A", "Qemu ARMv7a CPUs board")
                    .Help("This options selects support for NuttX on the QEMU ARMv7a + virt\nboard featuring the qemu ARMv7a CPUs.");
                if (choice.Is(SelectTargetBoard.QemuArmv7a))
                {
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipQemu.Value)
            {
                choice.Option(SelectTargetBoard.QemuArmv8a, "ARCH_BOARD_QEMU_ARMV8A", "Qemu ARMv8a CPUs board")
                    .Help("This options selects support for NuttX on the QEMU ARMv8a + virt\nboard featuring the qemu ARMv8a CPUs.");
                if (choice.Is(SelectTargetBoard.QemuArmv8a))
                {
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipQemuArm.Value)
            {
                choice.Option(SelectTargetBoard.QemuArmv7r, "ARCH_BOARD_QEMU_ARMV7R", "Qemu ARMv7r CPUs board")
                    .Help("This selects support for NuttX on the QEMU ARMv7r + virt\nboard featuring the qemu ARMv7r CPUs.");
                if (choice.Is(SelectTargetBoard.QemuArmv7r))
                {
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipA64.Value)
            {
                choice.Option(SelectTargetBoard.Pinephone, "ARCH_BOARD_PINEPHONE", "PINE64 PinePhone")
                    .Help("This options selects support for NuttX on PINE64 PinePhone based\non Allwinner A64 SoC with ARM Cortex-A53.");
                if (choice.Is(SelectTargetBoard.Pinephone))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipAm62x.Value)
            {
                choice.Option(SelectTargetBoard.Pocketbeagle2, "ARCH_BOARD_POCKETBEAGLE2", "BeagleBoard.org PocketBeagle 2")
                    .Help("BeagleBoard.org PocketBeagle 2 based on TI AM6254 SoC.\nQuad Cortex-A53, 512 MB DDR4, USB-UART console on UART0.\nhttps://docs.beagleboard.org/boards/pocketbeagle-2/");
                if (choice.Is(SelectTargetBoard.Pocketbeagle2))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipAm62x.Value)
            {
                choice.Option(SelectTargetBoard.Beagleplay, "ARCH_BOARD_BEAGLEPLAY", "BeagleBoard.org BeaglePlay")
                    .Help("BeagleBoard.org BeaglePlay based on TI AM6254 SoC.\nQuad Cortex-A53, 2 GB LPDDR4, GbE, WiFi/BT, mikro-BUS.\nhttps://docs.beagleboard.org/boards/beagleplay/");
                if (choice.Is(SelectTargetBoard.Beagleplay))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipRk3399.Value)
            {
                choice.Option(SelectTargetBoard.PinephonePro, "ARCH_BOARD_PINEPHONE_PRO", "PINE64 PinePhonePro")
                    .Help("This options selects support for NuttX on PINE64 PinePhone based\non Rockchip RK3399 SoC with ARM Cortex-A53");
                if (choice.Is(SelectTargetBoard.PinephonePro))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipRk3399.Value)
            {
                choice.Option(SelectTargetBoard.NanopiM4, "ARCH_BOARD_NANOPI_M4", "FriendlyElec NanoPi M4")
                    .Help("This options selects support for NuttX on FriendlyElec NanoPi M4\nbased on Rockchip RK3399 SoC with ARM Cortex-A53");
                if (choice.Is(SelectTargetBoard.NanopiM4))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipFvpArmv8r.Value)
            {
                choice.Option(SelectTargetBoard.FvpArmv8r, "ARCH_BOARD_FVP_ARMV8R", "FVP ARM-v8r CPUs board")
                    .Help("This options selects support for NuttX on the Armv8-R AEM FVP\nconfigure board with ARM Cortex-R82.");
                if (choice.Is(SelectTargetBoard.FvpArmv8r))
                {
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipFvpArmv8rAarch32.Value)
            {
                choice.Option(SelectTargetBoard.FvpArmv8rAarch32, "ARCH_BOARD_FVP_ARMV8R_AARCH32", "FVP ARM-v8r AARCH32 CPUs board")
                    .Help("This options selects support for NuttX on the Armv8-R AEM FVP\nconfigure board with ARM Cortex-R52.");
                if (choice.Is(SelectTargetBoard.FvpArmv8rAarch32))
                {
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipImx8Quadmax.Value)
            {
                choice.Option(SelectTargetBoard.Imx8qmMek, "ARCH_BOARD_IMX8QM_MEK", "NXP i.MX8 QuadMax CPUs MEK board")
                    .Help("This options selects support for NuttX on the NXP i.MX8 QuadMax CPUs MEK\nconfigure board with ARM Cortex-A53.");
                if (choice.Is(SelectTargetBoard.Imx8qmMek))
                {
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipImx93.Value)
            {
                choice.Option(SelectTargetBoard.Imx93Evk, "ARCH_BOARD_IMX93_EVK", "NXP i.MX93 CPUs EVK board")
                    .Help("This options selects support for NuttX on the NXP i.MX93 CPUs EVK\nboard with ARM Cortex-A55.");
                if (choice.Is(SelectTargetBoard.Imx93Evk))
                {
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipImx95.Value)
            {
                choice.Option(SelectTargetBoard.Imx95A55Evk, "ARCH_BOARD_IMX95_A55_EVK", "NXP i.MX95 CPUs EVK board")
                    .Help("This options selects support for NuttX on the NXP i.MX95 CPUs EVK\nboard with ARM Cortex-A55.");
                if (choice.Is(SelectTargetBoard.Imx95A55Evk))
                {
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipSunxiA527.Value)
            {
                choice.Option(SelectTargetBoard.AvaotaA1, "ARCH_BOARD_AVAOTA_A1", "PINE64 Yuzuki Avaota-A1")
                    .Help("This option selects support for NuttX on PINE64 Yuzuki Avaota-A1\nbased on Allwinner A527 SoC with ARM Cortex-A55.");
                if (choice.Is(SelectTargetBoard.AvaotaA1))
                {
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipZynqMpsoc.Value)
            {
                choice.Option(SelectTargetBoard.Zcu111, "ARCH_BOARD_ZCU111", "XilinX ZCU111 development board")
                    .Help("This options selects support for NuttX on XilinX ZCU111 board\nbased on XCZU28DR SoC with ARM Cortex-A53");
                if (choice.Is(SelectTargetBoard.Zcu111))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipAtsama5d27.Value)
            {
                choice.Option(SelectTargetBoard.Sama5d2Xult, "ARCH_BOARD_SAMA5D2_XULT", "Atmel SAMA5D2 Xplained Ultra development board")
                    .Help("The port of NuttX to the Atmel SAMA5D2-XULT development board");
                if (choice.Is(SelectTargetBoard.Sama5d2Xult))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipAtsama5d27.Value)
            {
                choice.Option(SelectTargetBoard.GiantBoard, "ARCH_BOARD_GIANT_BOARD", "Groboards Giant Board (SAMA5D27C-D1G)")
                    .Help("This options selects support for NuttX on the Groboards Giant Board,\nfeaturing the SAMA5D27C-D1G SIP with 128MB DDR2 RAM.");
                if (choice.Is(SelectTargetBoard.GiantBoard))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipAtsama5d27.Value)
            {
                choice.Option(SelectTargetBoard.JupiterNano, "ARCH_BOARD_JUPITER_NANO", "Starcat Jupiter Nano (SAMA5D27C-LD1G)")
                    .Help("This options selects support for NuttX on the Starcat Jupiter Nano\nfeaturing the SAMA5D27C-LD1G SIP with 128MB LPDDR2 RAM.");
                if (choice.Is(SelectTargetBoard.JupiterNano))
                {
                    Symbols.Sama5d27JupiterNano498Mhz.Raw = "y";
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipAtsama5d31.Value || Symbols.ArchChipAtsama5d33.Value || Symbols.ArchChipAtsama5d34.Value || Symbols.ArchChipAtsama5d35.Value)
            {
                choice.Option(SelectTargetBoard.Sama5d3xEk, "ARCH_BOARD_SAMA5D3X_EK", "Atmel SAMA5D3x-EK development board")
                    .Help("The port of NuttX to the Atmel SAMA5D3x-EK development board (where x=1,3,4, or 5).");
                if (choice.Is(SelectTargetBoard.Sama5d3xEk))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                    Symbols.ArchPhyInterrupt.Value = true;
                }
            }

            if (Symbols.ArchChipAtsama5d36.Value)
            {
                choice.Option(SelectTargetBoard.Sama5d3Xplained, "ARCH_BOARD_SAMA5D3_XPLAINED", "Atmel SAMA5D3 Xplained development board")
                    .Help("The port of NuttX to the Atmel SAMA5D3 Xplained development board.");
                if (choice.Is(SelectTargetBoard.Sama5d3Xplained))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                    if (Symbols.Sama5Emaca.Value || Symbols.Sama5Emac0.Value || Symbols.Sama5Emac1.Value || Symbols.Sama5Gmac.Value)
                    {
                        Symbols.ArchPhyInterrupt.Value = true;
                    }
                }
            }

            if (Symbols.ArchChipAtsama5d44.Value)
            {
                choice.Option(SelectTargetBoard.Sama5d4Ek, "ARCH_BOARD_SAMA5D4_EK", "Atmel SAMA5D4-EK development board")
                    .Help("The port of NuttX to the Atmel SAMA5D4-EK development board");
                if (choice.Is(SelectTargetBoard.Sama5d4Ek))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                    Symbols.ArchPhyInterrupt.Value = true;
                }
            }

            if (Symbols.ArchChipSamd20j18.Value)
            {
                choice.Option(SelectTargetBoard.Samd20Xplained, "ARCH_BOARD_SAMD20_XPLAINED", "Atmel SAMD20-Xplained Pro development board")
                    .Help("The port of NuttX to the Atmel SAMD20-Xplained Pro development board.\nThis board features the ATSAMD20J18A MCU (Cortex-M0+ with 256KB of FLASH\nand 32KB of SRAM).");
                if (choice.Is(SelectTargetBoard.Samd20Xplained))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipSamd21j18a.Value)
            {
                choice.Option(SelectTargetBoard.Samd21Xplained, "ARCH_BOARD_SAMD21_XPLAINED", "Atmel SAMD21-Xplained Pro development board")
                    .Help("The port of NuttX to the Atmel SAMD21-Xplained Pro development board.\nThis board features the ATSAMD21J18A MCU (Cortex-M0+ with 256KB of FLASH\nand 32KB of SRAM).");
                if (choice.Is(SelectTargetBoard.Samd21Xplained))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipSamd21j18a.Value)
            {
                choice.Option(SelectTargetBoard.XiaoSeeeduino, "ARCH_BOARD_XIAO_SEEEDUINO", "Seeed Studio XIAO SAMD21")
                    .Help("The port of NuttX to the Seeed Studio XIAO SAMD21 board.\nThis board features the ATSAMD21J18A MCU (Cortex-M0+ with 256KB of FLASH\nand 32KB of SRAM) in a tiny footprint.");
                if (choice.Is(SelectTargetBoard.XiaoSeeeduino))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipSame54p20.Value)
            {
                choice.Option(SelectTargetBoard.Same54XplainedPro, "ARCH_BOARD_SAME54_XPLAINED_PRO", "Atmel SAME54-Xplained Pro development board")
                    .Help("The port of NuttX to the Atmel SAME54-Xplained Pro development board.");
                if (choice.Is(SelectTargetBoard.Same54XplainedPro))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipSaml21j18.Value)
            {
                choice.Option(SelectTargetBoard.Saml21Xplained, "ARCH_BOARD_SAML21_XPLAINED", "Atmel SAML21-Xplained Pro development board")
                    .Help("The port of NuttX to the Atmel SAML21-Xplained Pro development board.\nThis board features the ATSAML21J18A MCU (Cortex-M0+ with 256KB of FLASH\nand 32KB of SRAM).");
                if (choice.Is(SelectTargetBoard.Saml21Xplained))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipAtsam3u4e.Value)
            {
                choice.Option(SelectTargetBoard.Sam3uek, "ARCH_BOARD_SAM3UEK", "Atmel SAM3U-EK development board")
                    .Help("The port of NuttX to the Atmel SAM3U-EK development board.");
                if (choice.Is(SelectTargetBoard.Sam3uek))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipAtsam4cmp16b.Value)
            {
                choice.Option(SelectTargetBoard.Sam4cmpDb, "ARCH_BOARD_SAM4CMP_DB", "Atmel SAM4CMP-DB development board")
                    .Help("The port of NuttX to the Atmel SAM4CMP-DB development board.");
            }

            if (Symbols.ArchChipAtsam4e16e.Value)
            {
                choice.Option(SelectTargetBoard.Sam4eek, "ARCH_BOARD_SAM4EEK", "Atmel SAM4E-EK development board")
                    .Help("The port of NuttX to the Atmel SAM4E-EK development board.  This\nboard features the SAM4E16 MCU running at up to 120MHz.");
                if (choice.Is(SelectTargetBoard.Sam4eek))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                    Symbols.ArchPhyInterrupt.Value = true;
                }
            }

            if (Symbols.ArchChipAtsam4lc4c.Value)
            {
                choice.Option(SelectTargetBoard.Sam4lXplained, "ARCH_BOARD_SAM4L_XPLAINED", "Atmel SAM4L-Xplained Pro development board")
                    .Help("The port of NuttX to the Atmel SAM4L-Xplained Pro development board.");
                if (choice.Is(SelectTargetBoard.Sam4lXplained))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipAtsam4s16c.Value)
            {
                choice.Option(SelectTargetBoard.Sam4sXplained, "ARCH_BOARD_SAM4S_XPLAINED", "Atmel SAM4S-Xplained development board")
                    .Help("The port of NuttX to the Atmel SAM4S-Xplained development board.");
                if (choice.Is(SelectTargetBoard.Sam4sXplained))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipAtsam4sd32c.Value)
            {
                choice.Option(SelectTargetBoard.Sam4sXplainedPro, "ARCH_BOARD_SAM4S_XPLAINED_PRO", "Atmel SAM4S-Xplained Pro development board")
                    .Help("The port of NuttX to the Atmel SAM4S-Xplained Pro development board.");
                if (choice.Is(SelectTargetBoard.Sam4sXplainedPro))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipSame70n19.Value)
            {
                choice.Option(SelectTargetBoard.Same70Qmtech, "ARCH_BOARD_SAME70_QMTECH", "Atmel SAME70 evaluation board from QMTECH")
                    .Help("The port of NuttX to the Atmel SAME70 evaluation board from QMTECH.");
                if (choice.Is(SelectTargetBoard.Same70Qmtech))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipSame70q21.Value)
            {
                choice.Option(SelectTargetBoard.Same70Xplained, "ARCH_BOARD_SAME70_XPLAINED", "Atmel SAME70 Xplained evaluation board")
                    .Help("The port of NuttX to the Atmel SAME70 Xplained evaluation board.");
                if (choice.Is(SelectTargetBoard.Same70Xplained))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                    Symbols.ArchPhyInterrupt.Value = true;
                }
            }

            if (Symbols.ArchChipSamv71q21.Value)
            {
                choice.Option(SelectTargetBoard.Samv71Xult, "ARCH_BOARD_SAMV71_XULT", "Atmel SAMV71 Xplained Ultra evaluation board")
                    .Help("The port of NuttX to the Atmel SAMV71 Xplained Ultra evaluation board.");
                if (choice.Is(SelectTargetBoard.Samv71Xult))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                    Symbols.ArchPhyInterrupt.Value = true;
                }
            }

            if (Symbols.ArchChipPic32czca70144.Value)
            {
                choice.Option(SelectTargetBoard.Pic32czca70Curiosity, "ARCH_BOARD_PIC32CZCA70_CURIOSITY", "Microchip PIC32CZ CA70 Curiosity Ultra Evaluation Board")
                    .Help("The port of NuttX to the PIC32CZ CA70 Curiosity Ultra Evaluation\nBoard. The used microcontroller is pin to pin and binary compatible\nwith SAMV70/SAME70 series, but the evaluation board's pinout differs\nfrom Xplained evaluation kits.");
                if (choice.Is(SelectTargetBoard.Pic32czca70Curiosity))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                    Symbols.ArchPhyInterrupt.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f107vc.Value)
            {
                choice.Option(SelectTargetBoard.Shenzhou, "ARCH_BOARD_SHENZHOU", "Shenzhou STM32F107 board")
                    .Help("This port uses the Shenzhou STM32 F107 board and a GNU arm-nuttx-elf toolchain* under\nLinux or Cygwin. See the http://www.armjishu.com for further information. This\nboard features the STMicro STM32F107VC MCU");
                if (choice.Is(SelectTargetBoard.Shenzhou))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipM30262f8.Value)
            {
                choice.Option(SelectTargetBoard.Skp16c26, "ARCH_BOARD_SKP16C26", "Renesas SKP16C26 StarterKit")
                    .Help("Renesas M16C processor on the Renesas SKP16C26 StarterKit.  This port\nuses the GNU m32c toolchain.  STATUS:  The port is complete but untested\ndue to issues with compiler internal errors.");
                if (choice.Is(SelectTargetBoard.Skp16c26))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f205rg.Value)
            {
                choice.Option(SelectTargetBoard.Photon, "ARCH_BOARD_PHOTON", "Photon wifi board")
                    .Help("A configuration for the Photon from Particle Devices\n(https://www.particle.io). This board features the STM32F205RGY6\nMCU from STMicro.");
                if (choice.Is(SelectTargetBoard.Photon))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipLpc1769.Value)
            {
                choice.Option(SelectTargetBoard.Pnev5180b, "ARCH_BOARD_PNEV5180B", "NXP PNEV5180B NFC Frontend Development Kit")
                    .Help("NXP Semiconductors' PN5180 NFC Frontend Development Kit.  This board is\nbased on the NXP LPC1769 MCU.");
                if (choice.Is(SelectTargetBoard.Pnev5180b))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f107vc.Value)
            {
                choice.Option(SelectTargetBoard.Stm32Butterfly2, "ARCH_BOARD_STM32_BUTTERFLY2", "Kamami STM32Butterfly2 development board")
                    .Help("A configuration for the Kamami STM32Butterfly2 development board\nbased on STM32F107VC micro-controller chip with optional ETH\nboard.  See\nhttps://kamami.pl/zestawy-uruchomieniowe-stm32/178507-stm32butterfly2.html");
                if (choice.Is(SelectTargetBoard.Stm32Butterfly2))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f103c8.Value)
            {
                choice.Option(SelectTargetBoard.Stm32Tiny, "ARCH_BOARD_STM32_TINY", "STM32-Tiny board")
                    .Help("A configuration for the STM32 Tiny board. This board is based on a\nSTM32F103C8T6 micro-controller chip, and is (always ?) bundled with\nan nRF24L01+ wireless module.");
                if (choice.Is(SelectTargetBoard.Stm32Tiny))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f103c8.Value)
            {
                choice.Option(SelectTargetBoard.Stm32f103Minimum, "ARCH_BOARD_STM32F103_MINIMUM", "STM32F103C8T6 Minimum ARM Development Board")
                    .Help("A configuration for the STM32F103 Minimum board.");
                if (choice.Is(SelectTargetBoard.Stm32f103Minimum))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f411ce.Value)
            {
                choice.Option(SelectTargetBoard.Stm32f411Minimum, "ARCH_BOARD_STM32F411_MINIMUM", "STM32F411CEU6 Minimum ARM Development Board")
                    .Help("A configuration for the STM32F411 Minimum board.");
                if (choice.Is(SelectTargetBoard.Stm32f411Minimum))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f103ze.Value)
            {
                choice.Option(SelectTargetBoard.Stm3210eEval, "ARCH_BOARD_STM3210E_EVAL", "STMicro STM3210E-EVAL development board")
                    .Help("STMicro STM3210E-EVAL development board based on the STMicro STM32F103ZET6\nmicrocontroller (ARM Cortex-M3).  This port uses the GNU Cortex-M3\ntoolchain.");
                if (choice.Is(SelectTargetBoard.Stm3210eEval))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f207ig.Value)
            {
                choice.Option(SelectTargetBoard.Stm3220gEval, "ARCH_BOARD_STM3220G_EVAL", "STMicro STM3220G-EVAL development board")
                    .Help("STMicro STM3220G-EVAL development board based on the STMicro STM32F407IG\nmicrocontroller (ARM Cortex-M3).");
                if (choice.Is(SelectTargetBoard.Stm3220gEval))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f407ig.Value)
            {
                choice.Option(SelectTargetBoard.Stm3240gEval, "ARCH_BOARD_STM3240G_EVAL", "STMicro STM3240G-EVAL development board")
                    .Help("STMicro STM3240G-EVAL development board based on the STMicro STM32F103ZET6\nmicrocontroller (ARM Cortex-M4 with FPU).  This port uses a GNU Cortex-M4\ntoolchain (such as CodeSourcery).");
                if (choice.Is(SelectTargetBoard.Stm3240gEval))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32l053c8.Value)
            {
                choice.Option(SelectTargetBoard.Stm32l0538Disco, "ARCH_BOARD_STM32L0538_DISCO", "STMicro STM32L0538-Disco board")
                    .Help("STMicro STM32L0538-Disco board based on the STMicro STM32L053C8 MCU.");
                if (choice.Is(SelectTargetBoard.Stm32l0538Disco))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f051r8.Value)
            {
                choice.Option(SelectTargetBoard.Stm32f051Discovery, "ARCH_BOARD_STM32F051_DISCOVERY", "STMicro STM32F051-Discovery board")
                    .Help("STMicro STM32F051-Discovery board based on the STMicro STM32F051R8 MCU.");
                if (choice.Is(SelectTargetBoard.Stm32f051Discovery))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f072rb.Value)
            {
                choice.Option(SelectTargetBoard.Stm32f072Discovery, "ARCH_BOARD_STM32F072_DISCOVERY", "STMicro STM32F072-Discovery board")
                    .Help("STMicro STM32F072-Discovery board based on the STMicro STM32F072RB MCU.");
                if (choice.Is(SelectTargetBoard.Stm32f072Discovery))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32c071rb.Value)
            {
                choice.Option(SelectTargetBoard.NucleoC071rb, "ARCH_BOARD_NUCLEO_C071RB", "STMicro Nucleo C071RB board")
                    .Help("STMicro NUCLEO C071RB board based on the STMicro STM32C071RB MCU.");
                if (choice.Is(SelectTargetBoard.NucleoC071rb))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32c092rc.Value)
            {
                choice.Option(SelectTargetBoard.NucleoC092rc, "ARCH_BOARD_NUCLEO_C092RC", "STMicro Nucleo C092RC board")
                    .Help("STMicro NUCLEO C092RC board based on the STMicro STM32C092RC MCU.");
                if (choice.Is(SelectTargetBoard.NucleoC092rc))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f303vc.Value)
            {
                choice.Option(SelectTargetBoard.Stm32f3Discovery, "ARCH_BOARD_STM32F3_DISCOVERY", "STMicro STM32F3-Discovery board")
                    .Help("STMicro STM32F3-Discovery board based on the STMicro STM32F303VCT6 MCU.");
                if (choice.Is(SelectTargetBoard.Stm32f3Discovery))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f334c8.Value)
            {
                choice.Option(SelectTargetBoard.Stm32f334Disco, "ARCH_BOARD_STM32F334_DISCO", "STMicro STM32F334-Discovery board")
                    .Help("STMicro STM32F334-Discovery board based on the STMicro STM32F334C8T6 MCU.");
                if (choice.Is(SelectTargetBoard.Stm32f334Disco))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f405rg.Value)
            {
                choice.Option(SelectTargetBoard.Omnibusf4, "ARCH_BOARD_OMNIBUSF4", "OMNIBUSF4 flight controller")
                    .Help("Flight controllers compatible with the OMINBUSF4 Betaflight target");
                if (choice.Is(SelectTargetBoard.Omnibusf4))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f407vg.Value)
            {
                choice.Option(SelectTargetBoard.Stm32f4Discovery, "ARCH_BOARD_STM32F4_DISCOVERY", "STMicro STM32F4-Discovery board")
                    .Help("STMicro STM32F4-Discovery board based on the STMicro STM32F407VGT6 MCU.");
                if (choice.Is(SelectTargetBoard.Stm32f4Discovery))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipCsk6.Value)
            {
                choice.Option(SelectTargetBoard.Csk6011aNano, "ARCH_BOARD_CSK6011A_NANO", "Listenai csk6011a-nano board")
                    .Help("Listenai csk6011a-nano board based on the listenai csk6011a MCU.");
            }

            if (Symbols.ArchChipStm32f411ve.Value)
            {
                choice.Option(SelectTargetBoard.Stm32f411eDisco, "ARCH_BOARD_STM32F411E_DISCO", "STMicro STM32F411E-Discovery board")
                    .Help("This is a minimal configuration that supports low-level test of the\nSTMicro STM32F411E-Discovery Board.");
                if (choice.Is(SelectTargetBoard.Stm32f411eDisco))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f429z.Value)
            {
                choice.Option(SelectTargetBoard.Stm32f429iDisco, "ARCH_BOARD_STM32F429I_DISCO", "STMicro STM32F429I-Discovery board")
                    .Help("STMicro STM32F429I-Discovery board based on the STMicro STM32F429ZIT6 MCU.");
                if (choice.Is(SelectTargetBoard.Stm32f429iDisco))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f746ng.Value)
            {
                choice.Option(SelectTargetBoard.Stm32f746gDisco, "ARCH_BOARD_STM32F746G_DISCO", "STMicro STM32F746G-Discovery board")
                    .Help("STMicro STM32F746G-DISCO development board featuring the STM32F746NGH6\nMCU. The STM32F746NGH6  is a 216MHz Cortex-M7 operation with 1024Kb Flash\nmemory and 320Kb SRAM.");
                if (choice.Is(SelectTargetBoard.Stm32f746gDisco))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f769ni.Value)
            {
                choice.Option(SelectTargetBoard.Stm32f769iDisco, "ARCH_BOARD_STM32F769I_DISCO", "STMicro STM32F769I-Discovery board")
                    .Help("STMicro STM32F769I-DISCO development board featuring the STM32F769NIH6\nMCU. The STM32F769NIH6 is a 216MHz Cortex-M7 with 2048Kb Flash\nmemory and 512Kb SRAM.");
                if (choice.Is(SelectTargetBoard.Stm32f769iDisco))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f767zi.Value)
            {
                choice.Option(SelectTargetBoard.StevalEth001v1, "ARCH_BOARD_STEVAL_ETH001V1", "STMicro STEVAL-ETH001V1 board")
                    .Help("The STMicro STEVAL-ETH001V1 servo drive evaluation board featuring\nthe STM32F767ZI MCU.");
            }

            if (Symbols.ArchChipStm32f746ig.Value)
            {
                choice.Option(SelectTargetBoard.Stm32f746Ws, "ARCH_BOARD_STM32F746_WS", "Waveshare STM32F746 board")
                    .Help("Waveshare STM32F746 development board featuring the STM32F746IG MCU.");
            }

            if (Symbols.ArchChipStm32f777zi.Value)
            {
                choice.Option(SelectTargetBoard.MeadowF7micro, "ARCH_BOARD_MEADOW_F7MICRO", "Meadow F7 Micro board")
                    .Help("Meadow board powered by STM32F777ZI");
                if (choice.Is(SelectTargetBoard.MeadowF7micro))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32g474r.Value)
            {
                choice.Option(SelectTargetBoard.BG474eDpow1, "ARCH_BOARD_B_G474E_DPOW1", "ST Micro B-G474E-DPOW1 Discovery Kit")
                    .Help("ST Micro B-G474E-DPOW1 Discovery Kit, based on the STM32G474RET6\nMCU, a Cortex-M4 with FPU, 170 MHz, 128 KB SRAM, 512 KB code.");
                if (choice.Is(SelectTargetBoard.BG474eDpow1))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32g431c.Value)
            {
                choice.Option(SelectTargetBoard.BG431bEsc1, "ARCH_BOARD_B_G431B_ESC1", "ST Micro B-G431B-ESC1 Discovery Kit")
                    .Help("ST Micro B-G431B-ESC1 Discovery Kit, based on the STM32G431CB\nMCU, a Cortex-M4 with FPU, 170 MHz, 32 KB SRAM, 128 KB code.");
                if (choice.Is(SelectTargetBoard.BG431bEsc1))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32g431k.Value)
            {
                choice.Option(SelectTargetBoard.NucleoG431kb, "ARCH_BOARD_NUCLEO_G431KB", "STM32G431KB Nucleo G431KB")
                    .Help("STMicro Nucleo-G431KB board based on the STMicro STM32G431KB MCU.");
                if (choice.Is(SelectTargetBoard.NucleoG431kb))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipStm32g431r.Value)
            {
                choice.Option(SelectTargetBoard.NucleoG431rb, "ARCH_BOARD_NUCLEO_G431RB", "STM32G431RB Nucleo G431RB")
                    .Help("STMicro Nucleo-G431RB board based on the STMicro STM32G431RB MCU.");
                if (choice.Is(SelectTargetBoard.NucleoG431rb))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32g474r.Value)
            {
                choice.Option(SelectTargetBoard.NucleoG474re, "ARCH_BOARD_NUCLEO_G474RE", "ST Micro Nucleo G474RE")
                    .Help("STMicro Nucleo-G474RE board based on the STMicro STM32G474RET6\nMCU, a Cortex-M4 with FPU, 170 MHz, 128 KB SRAM, 512 KB code.");
                if (choice.Is(SelectTargetBoard.NucleoG474re))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32l072cz.Value)
            {
                choice.Option(SelectTargetBoard.BL072zLrwan1, "ARCH_BOARD_B_L072Z_LRWAN1", "B-L072Z-LRWAN1")
                    .Help("STMicro STM32L0 Discovery kit with LoRa/SigFox based on STM32L072CZ MCU.");
                if (choice.Is(SelectTargetBoard.BL072zLrwan1))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32l475vg.Value)
            {
                choice.Option(SelectTargetBoard.BL475eIot01a, "ARCH_BOARD_B_L475E_IOT01A", "STMicro IoT Discovery kit (B-L475E-IOT01A)")
                    .Help("STMicro IoT development board featuring the STM32L475VG\nMCU. The STM32L475VG is a Cortex-M4 optimised for low-power operation\nat up to 80MHz operation with 1024Kb Flash memory and 96+32Kb SRAM.");
                if (choice.Is(SelectTargetBoard.BL475eIot01a))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipStm32u585ai.Value)
            {
                choice.Option(SelectTargetBoard.BU585iIot02a, "ARCH_BOARD_B_U585I_IOT02A", "STMicro IoT Discovery kit (B-U585-IOT02A)")
                    .Help("STMicro IoT development board featuring the STM32U585AI\nMCU. The STM32U585AI is a Cortex-M33 optimised for low-power operation\nat up to 160MHz operation with 2048Kb Flash memory and 768Kb SRAM.");
            }

            if (Symbols.ArchChipStm32u5a5zjt.Value)
            {
                choice.Option(SelectTargetBoard.NucleoU5a5zjQ, "ARCH_BOARD_NUCLEO_U5A5ZJ_Q", "STMicro NUCLEO-U5A5ZJ-Q board")
                    .Help("STMicro development board featuring the STM32U5A5\nMCU. The STM32U5A5 is a Cortex-M33 optimised for low-power operation\nat up to 160MHz operation with 4MB Flash memory and 2.5MB SRAM.");
            }

            if (Symbols.ArchChipStm32l476rg.Value)
            {
                choice.Option(SelectTargetBoard.Stm32l476vgDisco, "ARCH_BOARD_STM32L476VG_DISCO", "STMicro STM32L476VG -Discovery board")
                    .Help("STMicro STM32L476VG_DISCO development board featuring the STM32L476VG\nMCU. The STM32L476VG  is a Cortex-M4 optimised for low-power operation\nat up to 80MHz operation with 1024Kb Flash memory and 96+32Kb SRAM.");
                if (choice.Is(SelectTargetBoard.Stm32l476vgDisco))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32l4r9ai.Value)
            {
                choice.Option(SelectTargetBoard.Stm32l4r9aiDisco, "ARCH_BOARD_STM32L4R9AI_DISCO", "STMicro STM32L4R9AI -Discovery board")
                    .Help("STMicro STM32L4R9AI_DISCO development board featuring the STM32L4R9AI\nMCU. The STM32L4R9AI is a Cortex-M4 optimised for low-power operation\nat up to 120MHz operation with 2048Kb Flash memory and 192+64+384Kb SRAM.");
                if (choice.Is(SelectTargetBoard.Stm32l4r9aiDisco))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32l476rg.Value)
            {
                choice.Option(SelectTargetBoard.Stm32l476Mdk, "ARCH_BOARD_STM32L476_MDK", "Motorola Mods Development Kit (MDK)")
                    .Help("Motorola Mods Development Board (MDK) features  STM32L476ME MCU.\nThe STM32L476ME is a Cortex-M4 optimised for low-power operation\nat up to 80MHz operation with 1024Kb Flash memory and 96+32Kb SRAM.");
                if (choice.Is(SelectTargetBoard.Stm32l476Mdk))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32h563zi.Value)
            {
                choice.Option(SelectTargetBoard.NucleoH563zi, "ARCH_BOARD_NUCLEO_H563ZI", "NUCLEO_H563ZI")
                    .Help("STMicro Nucleo-H563ZI board based on the STMicro STM32H563ZI MCU.");
                if (choice.Is(SelectTargetBoard.NucleoH563zi))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32n657x0.Value)
            {
                choice.Option(SelectTargetBoard.NucleoN657x0Q, "ARCH_BOARD_NUCLEO_N657X0_Q", "NUCLEO_N657X0_Q")
                    .Help("STMicro Nucleo-N657X0-Q development board based on the STMicro\nSTM32N657X0 MCU (Cortex-M55).  Boots in DEV mode by loading\ncode directly into SRAM via the on-board ST-Link V3EC, with\nthe NSH console on USART1 (ST-Link Virtual COM Port).");
                if (choice.Is(SelectTargetBoard.NucleoN657x0Q))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipStm32l562qe.Value)
            {
                choice.Option(SelectTargetBoard.Stm32l562eDk, "ARCH_BOARD_STM32L562E_DK", "STM32L562E-DK")
                    .Help("STMicro STM32L562E-DK board based on the STMicro STM32L562QEI6 MCU.");
                if (choice.Is(SelectTargetBoard.Stm32l562eDk))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32l152rb.Value || Symbols.ArchChipStm32l152rc.Value)
            {
                choice.Option(SelectTargetBoard.Stm32lDiscovery, "ARCH_BOARD_STM32L_DISCOVERY", "STMicro STM32L-Discovery board")
                    .Help("STMicro STM32L-Discovery board based on the STMicro STM32L152RBT6 or\nSTM32L152RCT6 MCUs.");
                if (choice.Is(SelectTargetBoard.Stm32lDiscovery))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f100rb.Value)
            {
                choice.Option(SelectTargetBoard.Stm32vlDiscovery, "ARCH_BOARD_STM32VL_DISCOVERY", "STMicro STM32VL-Discovery board")
                    .Help("STMicro STM32VL-Discovery board based on the STMicro STM32F100RB MCU.");
                if (choice.Is(SelectTargetBoard.Stm32vlDiscovery))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f407vg.Value)
            {
                choice.Option(SelectTargetBoard.MikroeStm32f4, "ARCH_BOARD_MIKROE_STM32F4", "MikroElektronika Mikromedia for STM32F4 board")
                    .Help("This is the port NuttX to the Mikroelektronika Mikromedia for STM32F4 Multimedia Board\n(MMB).  See http://www.mikroe.com/ for further information.");
            }

            if (Symbols.ArchChipPic32mx440f512h.Value)
            {
                choice.Option(SelectTargetBoard.Surepic32mx, "ARCH_BOARD_SUREPIC32MX", "Sure PIC32MX boards")
                    .Help("The \"Advanced USB Storage Demo Board,\" Model DB-DP11215, from Sure\nElectronics (http://www.sureelectronics.net/).  This board features\nthe MicroChip PIC32MX440F512H.  See also\nhttp://www.sureelectronics.net/goods.php?id=1168 for further\ninformation about the Sure DB-DP11215 board.");
                if (choice.Is(SelectTargetBoard.Surepic32mx))
                {
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipAt90usb1286.Value)
            {
                choice.Option(SelectTargetBoard.Teensy20, "ARCH_BOARD_TEENSY_20", "PJRC Teensy++ 2.0 board")
                    .Help("This is the port of NuttX to the PJRC Teensy++ 2.0 board.  This board is\ndeveloped by http://pjrc.com/teensy/.  The Teensy++ 2.0 is based\non an Atmel AT90USB1286 MCU.");
                if (choice.Is(SelectTargetBoard.Teensy20))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipMk20dx256vlh7.Value || Symbols.ArchChipMk20dx128vlh5.Value)
            {
                choice.Option(SelectTargetBoard.Teensy3x, "ARCH_BOARD_TEENSY_3X", "PJRC Teensy++ 3.1 board")
                    .Help("This is the port of NuttX to the PJRC Teensy++ 2.0 board.  This board is\ndeveloped by http://pjrc.com/teensy/.  The Teensy++ 2.0 is based\non an Atmel AT90USB1286 MCU.\n\nThis is the port of NuttX to the Teensy-3.1 from PJRC\n(https://www.pjrc.com/).  The Teensy-3.1 features the Freescale\nMK30DX256VLH7 chip (now NXP).  The MK30DX256VLH7 is a 64-pin Cortex-M4\nrunning at 72MHz.  It has 256KiB of program FLASH memory and 64KiB of\nSRAM.  For more information about the Teensy 3.1, see\n\n        https://www.pjrc.com/teensy/teensy31.html\n        https://www.pjrc.com/store/teensy31.html\n\nThis board configuration can also be used with the older Teensy-3.0.  The\nTeensy-3.0 has the same schematic (although some pins are not used on the\nTeensy-3.0).  The primary difference is that the Teensy 3.0 has a\nMK20DX128VLH5 with slightly less capability.");
                if (choice.Is(SelectTargetBoard.Teensy3x))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipMimxrt1062dvl6a.Value)
            {
                choice.Option(SelectTargetBoard.Teensy4x, "ARCH_BOARD_TEENSY_4X", "PJRC Teensy++ 4.x board")
                    .Help("This is the port of NuttX to the PJRC Teensy++ 4.x board.  This board is\ndeveloped by http://pjrc.com/teensy/.  The Teensy++ 4.x is based\non an NXP MIMXRT1062DVL6A MCU. The port can support both Teensy 4.0 and\nTeensy 4.1 boards.");
                if (choice.Is(SelectTargetBoard.Teensy4x))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipMkl25z64.Value)
            {
                choice.Option(SelectTargetBoard.TeensyLc, "ARCH_BOARD_TEENSY_LC", "Teensy LC")
                    .Help("This is the configuration for the Teensy LC board.\nSee https://www.pjrc.com/teensy/teensyLC.html.  The\nTeensy LC is based on the Freescale KL25Z.");
                if (choice.Is(SelectTargetBoard.TeensyLc))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipTm4c123gh6pm.Value)
            {
                choice.Option(SelectTargetBoard.Tm4c123gLaunchpad, "ARCH_BOARD_TM4C123G_LAUNCHPAD", "Tiva TM4C123G LaunchPad")
                    .Help("Tiva TM4C123G LaunchPad.");
                if (choice.Is(SelectTargetBoard.Tm4c123gLaunchpad))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipTm4c1294ncpdt.Value)
            {
                choice.Option(SelectTargetBoard.Tm4c1294Launchpad, "ARCH_BOARD_TM4C1294_LAUNCHPAD", "Tiva EK-TM4C1294XL LaunchPad")
                    .Help("Tiva EK-TM4C1294XL LaunchPad.");
                if (choice.Is(SelectTargetBoard.Tm4c1294Launchpad))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipTm4c129encpdt.Value)
            {
                choice.Option(SelectTargetBoard.Tm4c129eLaunchpad, "ARCH_BOARD_TM4C129E_LAUNCHPAD", "Tiva EK-TM4C129EXL Crypto Connected LaunchPad")
                    .Help("Tiva EK-TM4C129EXL Crypto Connected LaunchPad featuring the\nTM4C129ENCPDT chip.");
                if (choice.Is(SelectTargetBoard.Tm4c129eLaunchpad))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipTms570ls3137zwt.Value)
            {
                choice.Option(SelectTargetBoard.Tms570ls31xUsbKit, "ARCH_BOARD_TMS570LS31X_USB_KIT", "TI TMS570LS31X_USB_KIT")
                    .Help("TI Hercules TMS570LS31xx Evaluation Kit (TMDS570ls31xx USB Kit)\nfeaturing the Hercules TMS570LS3137ZWT chip.");
                if (choice.Is(SelectTargetBoard.Tms570ls31xUsbKit))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipMk60n512vmd100.Value)
            {
                choice.Option(SelectTargetBoard.TwrK60n512, "ARCH_BOARD_TWR_K60N512", "FreeScale TWR-K60N512 development board")
                    .Help("Kinetis K60 Cortex-M4 MCU.  This port uses the FreeScale TWR-K60N512\ndevelopment board.");
                if (choice.Is(SelectTargetBoard.TwrK60n512))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipMk64fn1m0vmd12.Value)
            {
                choice.Option(SelectTargetBoard.TwrK64f120m, "ARCH_BOARD_TWR_K64F120M", "Freescale TWR-K64F120M development board")
                    .Help("Kinetis K64 Cortex-M4 MCU. This port uses the Freescale TWR-K64F120M\ndevelopment board.");
                if (choice.Is(SelectTargetBoard.TwrK64f120m))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipLpc1768.Value)
            {
                choice.Option(SelectTargetBoard.UBloxC027, "ARCH_BOARD_U_BLOX_C027", "u-blox C027")
                    .Help("u-blox GSM and GPS module evaluation board with NXP LPCExpresso\nLPC1768.  The GSM module is one of LISA-C200, LISA-U200 or SARA-G350.\nThe GPS module is one of MAX-M7 or MAX-M8.");
                if (choice.Is(SelectTargetBoard.UBloxC027))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipPic32mx460f512l.Value)
            {
                choice.Option(SelectTargetBoard.Ubw32, "ARCH_BOARD_UBW32", "UBW32 v2.4 board from Sparkfun")
                    .Help("This is the port to the Sparkfun UBW32 board.  This port uses the original v2.4\nboard which is based on the MicroChip PIC32MX460F512L.  See\nhttp://www.sparkfun.com/products/8971.  This older version has been replaced\nwith this board http://www.sparkfun.com/products/9713. See also\nhttp://www.schmalzhaus.com/UBW32/.");
                if (choice.Is(SelectTargetBoard.Ubw32))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipSh7032.Value)
            {
                choice.Option(SelectTargetBoard.Us7032evb1, "ARCH_BOARD_US7032EVB1", "Hitachi SH-1/US7032EVB1 board")
                    .Help("This is a port of the Hitachi SH-1 on the Hitachi SH-1/US7032EVB1 board.\nSTATUS:  Work has just began on this port.");
                if (choice.Is(SelectTargetBoard.Us7032evb1))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                }
            }

            if (Symbols.ArchChipStm32f107vc.Value || Symbols.ArchChipStm32f103vc.Value)
            {
                choice.Option(SelectTargetBoard.ViewtoolStm32f107, "ARCH_BOARD_VIEWTOOL_STM32F107", "ViewTool STM32F103/F107")
                    .Help("This port uses the ViewTool STM32F103/F107 V1.2 board.  This\nboard may be fitted with either: (1) STM32F107VCT6 or (2) STM32F103VCT6.\nSee http://www.viewtool.com/ for further information.");
                if (choice.Is(SelectTargetBoard.ViewtoolStm32f107))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                }
            }

            if (Symbols.ArchChipXmc4500.Value)
            {
                choice.Option(SelectTargetBoard.Xmc4500relax, "ARCH_BOARD_XMC4500RELAX", "Infineon XMC4500 Relax")
                    .Help("Infineon XMC4500 Relax Lite v1");
                if (choice.Is(SelectTargetBoard.Xmc4500relax))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipXmc4700.Value)
            {
                choice.Option(SelectTargetBoard.Xmc4700relax, "ARCH_BOARD_XMC4700RELAX", "Infineon XMC4700 Relax")
                    .Help("Infineon XMC4700 Relax");
                if (choice.Is(SelectTargetBoard.Xmc4700relax))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipXmc4800.Value)
            {
                choice.Option(SelectTargetBoard.Xmc4800relax, "ARCH_BOARD_XMC4800RELAX", "Infineon XMC4800 Relax")
                    .Help("Infineon XMC4800 Relax");
                if (choice.Is(SelectTargetBoard.Xmc4800relax))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipMx8mp.Value)
            {
                choice.Option(SelectTargetBoard.VerdinMx8mp, "ARCH_BOARD_VERDIN_MX8MP", "Toradex Verdin i.MX8MP")
                    .Help("Toradex Verdin i.MX8MP");
                if (choice.Is(SelectTargetBoard.VerdinMx8mp))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipZ16f2811.Value)
            {
                choice.Option(SelectTargetBoard.Z16f2800100zcog, "ARCH_BOARD_Z16F2800100ZCOG", "Zilog Z16F2800100ZCOG Development Kit")
                    .Help("z16f Microcontroller.  This port uses the ZiLOG z16f2800100zcog\ndevelopment kit and the Zilog ZDS-II Windows command line tools.  The\ndevelopment environment is Cygwin under WinXP.");
                if (choice.Is(SelectTargetBoard.Z16f2800100zcog))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipEz80f92.Value)
            {
                choice.Option(SelectTargetBoard.Z20x, "ARCH_BOARD_Z20X", "z20x")
                    .Help("ez80Acclaim! Microcontroller.  This port use the z80x board\nbased on an eZ80F092 part, and the Zilog ZDS-II Windows command line\ntools.  The development environment is Cygwin under Windows. A\nWindows native development environment is available but has not\nbeen verified.");
            }

            if (Symbols.ArchChipZ80.Value)
            {
                choice.Option(SelectTargetBoard.Z80sim, "ARCH_BOARD_Z80SIM", "Z80 Instruction Set Simulator")
                    .Help("z80 Microcontroller.  This port uses a Z80 instruction set simulator\ncalled z80sim.  This port also uses the SDCC toolchain\n(http://sdcc.sourceforge.net/\") (verified with version 2.6.0).");
                if (choice.Is(SelectTargetBoard.Z80sim))
                {
                    Symbols.UartSerialdriver.Value = true;
                }
            }

            if (Symbols.ArchChipZ8f6403.Value)
            {
                choice.Option(SelectTargetBoard.Z8encore000zco, "ARCH_BOARD_Z8ENCORE000ZCO", "ZiLOG Z8ENCORE000ZCO Development Kit")
                    .Help("z8Encore! Microcontroller.  This port use the ZiLOG Z8ENCORE000ZCO\ndevelopment kit, Z8F6403 part, and the Zilog ZDS-II Windows command line\ntools.  The development environment is Cygwin under WinXP.");
                if (choice.Is(SelectTargetBoard.Z8encore000zco))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipZ8f6423.Value)
            {
                choice.Option(SelectTargetBoard.Z8f64200100kit, "ARCH_BOARD_Z8F64200100KIT", "ZiLOG Z8F64200100KIT Development Kit")
                    .Help("z8Encore! Microcontroller.  This port use the Zilog Z8F64200100KIT\ndevelopment kit, Z8F6423 part, and the Zilog ZDS-II Windows command line\ntools.  The development environment is Cygwin under WinXP.");
                if (choice.Is(SelectTargetBoard.Z8f64200100kit))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipLpc214x.Value)
            {
                choice.Option(SelectTargetBoard.Zp214xpa, "ARCH_BOARD_ZP214XPA", "The0.net LPC2148 Development Board")
                    .Help("This port is for the NXP LPC2148 as provided on the The0.net\nZPA213X/4XPA development board. Includes support for the\nUG-2864AMBAG01 OLED also from The0.net");
            }

            if (Symbols.ArchChipLpc1768.Value)
            {
                choice.Option(SelectTargetBoard.Zkitarm, "ARCH_BOARD_ZKITARM", "Zilogic ZKit-ARM-1769 Development Kit")
                    .Help("Zilogic System's ARM development Kit, ZKIT-ARM-1769.  This board is based\non the NXP LPC1769.  The NuttX Buildroot toolchain is used by default.");
                if (choice.Is(SelectTargetBoard.Zkitarm))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipCxd56xx.Value)
            {
                choice.Option(SelectTargetBoard.Spresense, "ARCH_BOARD_SPRESENSE", "Sony Spresense Board")
                    .Help("none");
                if (choice.Is(SelectTargetBoard.Spresense))
                {
                    Symbols.ArchHaveLeds.Value = true;
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                    Symbols.ArchHavePoweroff.Value = true;
                }
            }

            if (Symbols.ArchChipPhy62xx.Value)
            {
                choice.Option(SelectTargetBoard.Phy6222, "ARCH_BOARD_PHY6222", "Phyplus PHY6222 EVB Board")
                    .Help("none");
            }

            if (Symbols.ArchChipBm3803.Value)
            {
                choice.Option(SelectTargetBoard.Xx3803, "ARCH_BOARD_XX3803", "Sparc Bm3803 XX3803 Board")
                    .Help("none");
                if (choice.Is(SelectTargetBoard.Xx3803))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipBm3823.Value)
            {
                choice.Option(SelectTargetBoard.Xx3823, "ARCH_BOARD_XX3823", "Sparc Bm3823 XX3823 Board")
                    .Help("none");
                if (choice.Is(SelectTargetBoard.Xx3823))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipS698pm.Value)
            {
                choice.Option(SelectTargetBoard.S698pmDkit, "ARCH_BOARD_S698PM_DKIT", "Sparc S698pm Dkit Board")
                    .Help("none");
                if (choice.Is(SelectTargetBoard.S698pmDkit))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipHpm6360ipa.Value)
            {
                choice.Option(SelectTargetBoard.Hpm6360evk, "ARCH_BOARD_HPM6360EVK", "Hpmicro hpm6360evk")
                    .Help("This is the board configuration for the port of NuttX to the Hpmicro hpm6750evk2\nboard.  This board features the RISC-V hpm6340.");
                if (choice.Is(SelectTargetBoard.Hpm6360evk))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipHpm6750.Value)
            {
                choice.Option(SelectTargetBoard.Hpm6750evk2, "ARCH_BOARD_HPM6750EVK2", "Hpmicro hpm6750evk2")
                    .Help("This is the board configuration for the port of NuttX to the Hpmicro hpm6750evk2\nboard.  This board features the RISC-V hpm6750.");
            }

            if (Symbols.ArchSim.Value)
            {
                choice.Option(SelectTargetBoard.Sim, "ARCH_BOARD_SIM", "User mode simulation")
                    .Help("A user-mode port of NuttX to the x86 Linux/Cygwin platform is available.\nThe purpose of this port is primarily to support OS feature development.\nThis port does not support interrupts or a real timer (and hence no\nround robin scheduler)  Otherwise, it is complete.");
                if (choice.Is(SelectTargetBoard.Sim))
                {
                    Symbols.ArchHaveButtons.Value = true;
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            if (Symbols.ArchChipAt32f437vm.Value)
            {
                choice.Option(SelectTargetBoard.At32f437Mini, "ARCH_BOARD_AT32F437_MINI", "AT32F437-MINI board")
                    .Help("AT32F437-MINI board based on the Artery AT32F437VMT7 MCU.");
                if (choice.Is(SelectTargetBoard.At32f437Mini))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipHt32f49163.Value)
            {
                choice.Option(SelectTargetBoard.Esk32, "ARCH_BOARD_ESK32", "ESK32 board")
                    .Help("ESK32 board based on the Holtek HT32F49163 MCU.");
                if (choice.Is(SelectTargetBoard.Esk32))
                {
                    Symbols.ArchHaveLeds.Value = true;
                }
            }

            if (Symbols.ArchChipN236.Value)
            {
                choice.Option(SelectTargetBoard.FrdmMcxn236, "ARCH_BOARD_FRDM_MCXN236", "NXP MCXN236 CPU EVK board")
                    .Help("This options selects support for NuttX on the NXP MCXN236 CPU EVK\nboard with ARM Cortex-M33.");
                if (choice.Is(SelectTargetBoard.FrdmMcxn236))
                {
                    Symbols.ArchHaveIrqbuttons.Value = true;
                }
            }

            choice.Option(SelectTargetBoard.Custom, "ARCH_BOARD_CUSTOM", "Custom development board")
                .Help("Select this option if there is no directory for the board under boards/.\n\nDon't see the board you want?  You must first select the exact MCU part\nnumber, then the boards supporting that part will be available for selection.");
        });

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Custom))
        {
            CustomBoardConfiguration = this.Add(new BoardsCustomBoardConfigurationMenu());
        }

        ArchBoard = this.Config<string>("ARCH_BOARD")
            .Default("amber", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Amber))
            .Default("arduino-mega2560", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.ArduinoMega2560))
            .Default("arduino-due", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.ArduinoDue))
            .Default("arduino-r4-minima", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.ArduinoR4Minima))
            .Default("arduino-m0", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.ArduinoM0))
            .Default("arduino-nano-33ble", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.ArduinoNano33ble))
            .Default("arduino-nano-33ble-rev2", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.ArduinoNano33bleRev2))
            .Default("arty_a7", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.ArtyA7))
            .Default("avr32dev1", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Avr32dev1))
            .Default("breadxavr", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.AvrdxBreadxavr))
            .Default("axoloti", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Axoloti))
            .Default("bambino-200e", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Bambino200e))
            .Default("bl602evb", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Bl602evb))
            .Default("c5471evm", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.C5471evm))
            .Default("circuit-express", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.CircuitExpress))
            .Default("clicker2-stm32", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Clicker2Stm32))
            .Default("cloudctrl", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Cloudctrl))
            .Default("demo9s12ne64", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Demos92s12nec64))
            .Default("dk-tm4c129x", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.DkTm4c129x))
            .Default("ea3131", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Ea3131))
            .Default("ea3152", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Ea3152))
            .Default("eagle100", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Eagle100))
            .Default("efm32-g8xx-stk", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Efm32g8xxstk))
            .Default("efm32gg-stk3700", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Efm32ggStk3700))
            .Default("ekk-lm3s9b96", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Ekklm3s9b96))
            .Default("elegoo-mega2560r3", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.ElegooMega2560r3))
            .Default("emw3162", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Emw3162))
            .Default("quickfeather", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Quickfeather))
            .Default("esp32-audio-kit", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32AudioKit))
            .Default("esp32-devkitc", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32Devkitc))
            .Default("heltec_wifi_lora32", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.HeltecWifiLora32))
            .Default("ttgo_eink5_v2", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.TtgoT5v2Esp32))
            .Default("esp32-ethernet-kit", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32Ethernetkit))
            .Default("esp32-lyrat", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32Lyrat))
            .Default("esp32-pico-kit", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32PicoKit))
            .Default("esp32-sparrow-kit", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32Sparrowkit))
            .Default("esp32-wrover-kit", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32Wroverkit))
            .Default("esp32-2432S028", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp322432s028))
            .Default("esp32c3-devkit", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32c3Devkit))
            .Default("esp32c3-legacy-devkit-rust-1", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32c3LegacyDevkitRust1))
            .Default("esp32c3-legacy-devkit", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32c3LegacyDevkit))
            .Default("esp32c3-xiao", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32c3Xiao))
            .Default("esp32-c3-zero", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32C3Zero))
            .Default("esp32s2-kaluga-1", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32s2Kaluga1))
            .Default("esp32s2-saola-1", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32s2Saola1))
            .Default("franzininho-wifi", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.FranzininhoWifi))
            .Default("esp32s3-devkit", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32s3Devkit))
            .Default("esp32s3-8048S043", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32s38048s043))
            .Default("esp32s3-eye", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32s3Eye))
            .Default("esp32s3-meadow", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32s3Meadow))
            .Default("esp32s3-lcd-ev", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32s3LcdEv))
            .Default("esp32s3-lhcbit", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32s3Lhcbit))
            .Default("esp32s3-xiao", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32s3Xiao))
            .Default("esp32s3-box", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32s3Box))
            .Default("esp32s3-korvo-2", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32s3Korvo2))
            .Default("lckfb-szpi-esp32s3", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32s3LckfbSzpi))
            .Default("esp32s3-ws-lcd128", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32s3WsLcd128))
            .Default("esp32c6-devkitc", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32c6Devkitc))
            .Default("esp32c6-devkitm", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32c6Devkitm))
            .Default("esp32c6-xiao", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32c6Xiao))
            .Default("esp32h2-devkit", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32h2Devkit))
            .Default("esp32p4-function-ev-board", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32p4FunctionEvBoard))
            .Default("esp32p4-pico-wifi-wareshare", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32p4PicoWifiWareshare))
            .Default("et-stm32-stamp", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.EtStm32Stamp))
            .Default("tlsr8278adk80d", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Tlsr8278adk80d))
            .Default("ez80f910200kitg", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Ez80f910200kitg))
            .Default("ez80f910200zco", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Ez80f910200zco))
            .Default("fire-stm32v2", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.FireStm32))
            .Default("chipkit-wifire", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.ChipkitWifire))
            .Default("flipnclick-pic32mz", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.FlipnclickPic32mz))
            .Default("flipnclick-sam3x", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.FlipnclickSam3x))
            .Default("freedom-k28f", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.FreedomK28f))
            .Default("freedom-k64f", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.FreedomK64f))
            .Default("freedom-k66f", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.FreedomK66f))
            .Default("freedom-kl25z", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.FreedomKl25z))
            .Default("freedom-kl26z", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.FreedomKl26z))
            .Default("gd32f450zk-eval", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Gd32f450zkEval))
            .Default("gd32f450zk-aiotbox", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Gd32f450zkAiotbox))
            .Default("gd32f470zk-eval", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Gd32f470zkEval))
            .Default("gd32f470zk-aiotbox", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Gd32f470zkAiotbox))
            .Default("gd32f470ik-eval", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Gd32f470ikEval))
            .Default("hifive1-revb", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Hifive1Revb))
            .Default("hymini-stm32v", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.HyminiStm32v))
            .Default("imxrt1020-evk", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Imxrt1020Evk))
            .Default("imxrt1050-evk", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Imxrt1050Evk))
            .Default("arcx-socket-grid", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.ArcxSocketGrid))
            .Default("imxrt1060-evk", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Imxrt1060Evk))
            .Default("imxrt1064-evk", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Imxrt1064Evk))
            .Default("imxrt1170-evk", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Imxrt1170Evk))
            .Default("imx93-qsb", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Imx93Qsb))
            .Default("imx95-evk", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Imx95Evk))
            .Default("mr-navq95b", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.MrNavq95b))
            .Default("kwikstik-k40", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.KwikstikK40))
            .Default("launchxl-cc1310", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.LaunchxlCc1310))
            .Default("launchxl-cc1312r1", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.LaunchxlCc1312r1))
            .Default("launchxl-tms57004", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.LaunchxlTms57004))
            .Default("lc823450-xgevk", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Lc823450Xgevk))
            .Default("lincoln60", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Lincoln60))
            .Default("lm3s6432-s2e", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Lm3s6432s2e))
            .Default("lm3s6965-ek", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Lm3s6965ek))
            .Default("lm3s8962-ek", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Lm3s8962ek))
            .Default("lm4f120-launchpad", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Lm4f120Launchpad))
            .Default("lpc4088-devkit", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Lpc4088Devkit))
            .Default("lpc4088-quickstart", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Lpc4088Quickstart))
            .Default("lpc4330-xplorer", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Lpc4330Xplorer))
            .Default("lpc4337-ws", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Lpc4337Ws))
            .Default("lpc4357-evb", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Lpc4357Evb))
            .Default("lpc4370-link2", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Lpc4370Link2))
            .Default("lpcxpresso-lpc1768", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Lpcxpresso))
            .Default("lpcxpresso-lpc54628", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.LpcxpressoLpc54628))
            .Default("lx_cpu", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.LxCpu))
            .Default("maix-bit", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.MaixBit))
            .Default("smartl-c906", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.SmartlC906))
            .Default("icicle", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.IcicleMpfs))
            .Default("m100pfsevp", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.M100pfsevpMpfs))
            .Default("maple", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Maple))
            .Default("makerlisp", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Makerlisp))
            .Default("max32660-evsys", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Max32660Evsys))
            .Default("mbed", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Mbed))
            .Default("mcb1700", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Mcb1700))
            .Default("mcu123-lpc214x", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Mcu123Lpc214x))
            .Default("mega1284p-xplained", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Mega1284pXplained))
            .Default("metro-m4", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.MetroM4))
            .Default("micropendous3", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Micropendous3))
            .Default("mirtoo", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Mirtoo))
            .Default("misoc", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.MisocQemu) || SelectedSelectTargetBoard.Is(SelectTargetBoard.MisocVerilator))
            .Default("mizar32a", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Mizar32a))
            .Default("moteino-mega", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.MoteinoMega))
            .Default("ne64badge", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Ne64badge))
            .Default("nrf52-feather", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Nrf52Feather))
            .Default("nrf52832-sparkfun", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Nrf52832Sparkfun))
            .Default("nrf52832-mdk", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Nrf52832Mdk))
            .Default("nrf52832-dk", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Nrf52832Dk))
            .Default("nrf52840-dk", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Nrf52840Dk))
            .Default("nrf52840-dongle", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Nrf52840Dongle))
            .Default("xiao-nrf52840", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.XiaoNrf52840))
            .Default("thingy52", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Thingy52))
            .Default("nrf5340-dk", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Nrf5340Dk))
            .Default("nrf5340-audio-dk", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Nrf5340AudioDk))
            .Default("thingy53", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Thingy53))
            .Default("nrf9160-dk", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Nrf9160Dk))
            .Default("thingy91", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Thingy91))
            .Default("thingy91-nrf52", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Thingy91Nrf52))
            .Default("nrf9160-dk-nrf52", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Nrf9160DkNrf52))
            .Default("ntosd-dm320", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NtosdDm320))
            .Default("nucleo-f722ze", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF722ze))
            .Default("nucleo-f746zg", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF746zg))
            .Default("nucleo-f767zi", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF767zi))
            .Default("nucleo-f072rb", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF072rb))
            .Default("nucleo-f091rc", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF091rc))
            .Default("nucleo-f103rb", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF103rb))
            .Default("nucleo-f207zg", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF207zg))
            .Default("nucleo-f302r8", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF302r8))
            .Default("nucleo-f303re", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF303re))
            .Default("nucleo-f303ze", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF303ze))
            .Default("nucleo-f334r8", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF334r8))
            .Default("nucleo-f401re", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF401re))
            .Default("nucleo-f411re", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF411re))
            .Default("stm32f401rc-rs485", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32f401rcRs485))
            .Default("nucleo-f429zi", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF429zi))
            .Default("nucleo-f446re", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF446re))
            .Default("nucleo-f410rb", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF410rb))
            .Default("nucleo-f412zg", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF412zg))
            .Default("stm32g071b-disco", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32g071bDisco))
            .Default("nucleo-g070rb", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoG070rb))
            .Default("nucleo-g071rb", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoG071rb))
            .Default("nucleo-g0b1re", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoG0b1re))
            .Default("nucleo-l073rz", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoL073rz))
            .Default("nucleo-l152re", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoL152re))
            .Default("nucleo-l432kc", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoL432kc))
            .Default("nucleo-l452re", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoL452re))
            .Default("nucleo-l476rg", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoL476rg))
            .Default("steval-stlcs01v1", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.StevalStlcs01v1))
            .Default("nucleo-l496zg", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoL496zg))
            .Default("nucleo-l552ze", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoL552ze))
            .Default("flipperzero", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Flipperzero))
            .Default("nucleo-wb55rg", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoWb55rg))
            .Default("nucleo-wl55jc", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoWl55jc))
            .Default("nutiny-nuc120", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NutinyNuc120))
            .Default("olimex-efm32g880f128-stk", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.OlimexEfm32g880f128Stk))
            .Default("olimex-lpc1766stk", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Lpc1766stk))
            .Default("olimex-lpc2378", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Olimexlpc2378))
            .Default("olimex-lpc-h3131", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.OlimexLpcH3131))
            .Default("olimex-stm32-h405", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.OlimexStm32h405))
            .Default("olimex-stm32-h407", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.OlimexStm32h407))
            .Default("olimex-stm32-e407", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.OlimexStm32e407))
            .Default("olimex-stm32-p107", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.OlimexStm32p107))
            .Default("olimex-stm32-p207", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.OlimexStm32p207))
            .Default("olimex-stm32-p407", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.OlimexStm32p407))
            .Default("olimex-strp711", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.OlimexStrp711))
            .Default("odrive36", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Odrive36))
            .Default("olimexino-stm32", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.OlimexinoStm32))
            .Default("omnibusf4", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Omnibusf4))
            .Default("open1788", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Open1788))
            .Default("or1k", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Or1k))
            .Default("p112", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.P112))
            .Default("pcduino-a10", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.PcduinoA10))
            .Default("beaglebone-black", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.BeagleboneBlack))
            .Default("pic32mx-starterkit", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Pic32mxStarterkit))
            .Default("pic32mx7mmb", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Pic32mx7mmb))
            .Default("pic32mz-starterkit", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Pic32mzStarterkit))
            .Default("qemu-i486", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.QemuI486))
            .Default("qemu-intel64", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Intel64Qemu))
            .Default("xiao-ra4m1", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.XiaoRa4m1))
            .Default("raspberrypi-pico", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.RaspberrypiPico))
            .Default("raspberrypi-4b", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Raspberrypi4b))
            .Default("raspberrypi-pico-w", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.RaspberrypiPicoW))
            .Default("pimoroni-tiny2040", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.PimoroniTiny2040))
            .Default("adafruit-feather-rp2040", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.AdafruitFeatherRp2040))
            .Default("seeed-xiao-rp2040", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.SeeedXiaoRp2040))
            .Default("adafruit-kb2040", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.AdafruitKb2040))
            .Default("adafruit-qt-py-rp2040", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.AdafruitQtPyRp2040))
            .Default("waveshare-rp2040-lcd-1.28", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.WaveshareRp2040Lcd128))
            .Default("raspberrypi-pico-2", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.RaspberrypiPico2))
            .Default("raspberrypi-pico-2-rv", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.RaspberrypiPico2Rv))
            .Default("xiao-rp2350", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.XiaoRp2350))
            .Default("pimoroni-pico-2-plus", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.PimoroniPico2Plus))
            .Default("w5500-evb-pico", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.W5500EvbPico))
            .Default("waveshare-rp2040-zero", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.WaveshareRp2040Zero))
            .Default("rx65n", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Rx65n))
            .Default("rx65n-rsk1mb", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Rx65nRsk1mb))
            .Default("rx65n-rsk2mb", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Rx65nRsk2mb))
            .Default("rx65n-grrose", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Rx65nGrrose))
            .Default("s32k118evb", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.S32k118evb))
            .Default("s32k144evb", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.S32k144evb))
            .Default("rddrone-bms772", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.RddroneBms772))
            .Default("s32k146evb", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.S32k146evb))
            .Default("ucans32k146", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Ucans32k146))
            .Default("s32k148evb", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.S32k148evb))
            .Default("s32k344evb", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.S32k344evb))
            .Default("mr-canhubk3", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.MrCanhubk3))
            .Default("mps2-an500", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Mps2An500))
            .Default("mps2-an521", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Mps2An521))
            .Default("mps3-an547", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Mps3An547))
            .Default("rv32m1-vega", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Rv32m1Vega))
            .Default("rv-virt", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.QemuRvVirt))
            .Default("star64", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Jh7110Star64))
            .Default("canmv230", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.K230Canmv))
            .Default("ox64", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Bl808Ox64))
            .Default("milkv_duos", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Sg2000MilkvDuos))
            .Default("starpro64", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Eic7700xStarpro64))
            .Default("sabre-6quad", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Sabre6quad))
            .Default("a2g-tc397-5v-tft", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.A2gTc3975vTft))
            .Default("triboard_tc4x9_com", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.TriboardTc4x9Com))
            .Default("qemu-armv7a", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.QemuArmv7a))
            .Default("qemu-armv7r", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.QemuArmv7r))
            .Default("qemu-armv8a", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.QemuArmv8a))
            .Default("pinephone", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Pinephone))
            .Default("pinephonepro", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.PinephonePro))
            .Default("pocketbeagle2", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Pocketbeagle2))
            .Default("beagleplay", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Beagleplay))
            .Default("nanopi_m4", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NanopiM4))
            .Default("fvp-armv8r", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.FvpArmv8r))
            .Default("fvp-armv8r-aarch32", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.FvpArmv8rAarch32))
            .Default("imx8qm-mek", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Imx8qmMek))
            .Default("imx93-evk", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Imx93Evk))
            .Default("imx95-a55-evk", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Imx95A55Evk))
            .Default("avaota-a1", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.AvaotaA1))
            .Default("zcu111", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Zcu111))
            .Default("sama5d2-xult", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Sama5d2Xult))
            .Default("giant-board", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.GiantBoard))
            .Default("jupiter-nano", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.JupiterNano))
            .Default("sama5d3x-ek", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Sama5d3xEk))
            .Default("sama5d3-xplained", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Sama5d3Xplained))
            .Default("sama5d4-ek", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Sama5d4Ek))
            .Default("samd20-xplained", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Samd20Xplained))
            .Default("samd21-xplained", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Samd21Xplained))
            .Default("xiao-seeeduino", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.XiaoSeeeduino))
            .Default("same54-xplained-pro", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Same54XplainedPro))
            .Default("saml21-xplained", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Saml21Xplained))
            .Default("sam3u-ek", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Sam3uek))
            .Default("sam4cmp-db", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Sam4cmpDb))
            .Default("sam4e-ek", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Sam4eek))
            .Default("sam4l-xplained", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Sam4lXplained))
            .Default("sam4s-xplained", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Sam4sXplained))
            .Default("sam4s-xplained-pro", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Sam4sXplainedPro))
            .Default("same70-qmtech", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Same70Qmtech))
            .Default("same70-xplained", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Same70Xplained))
            .Default("samv71-xult", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Samv71Xult))
            .Default("pic32czca70-curiosity", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Pic32czca70Curiosity))
            .Default("shenzhou", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Shenzhou))
            .Default("skp16c26", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Skp16c26))
            .Default("photon", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Photon))
            .Default("pnev5180b", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Pnev5180b))
            .Default("stm32butterfly2", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32Butterfly2))
            .Default("stm32_tiny", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32Tiny))
            .Default("stm32l0538-disco", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32l0538Disco))
            .Default("stm32f051-discovery", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32f051Discovery))
            .Default("stm32f072-discovery", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32f072Discovery))
            .Default("nucleo-c071rb", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoC071rb))
            .Default("nucleo-c092rc", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoC092rc))
            .Default("stm32f103-minimum", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32f103Minimum))
            .Default("stm32f411-minimum", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32f411Minimum))
            .Default("stm3210e-eval", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm3210eEval))
            .Default("stm3220g-eval", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm3220gEval))
            .Default("stm3240g-eval", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm3240gEval))
            .Default("stm32f3discovery", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32f3Discovery))
            .Default("stm32f334-disco", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32f334Disco))
            .Default("stm32f4discovery", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32f4Discovery))
            .Default("stm32f411e-disco", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32f411eDisco))
            .Default("stm32f429i-disco", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32f429iDisco))
            .Default("stm32f746g-disco", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32f746gDisco))
            .Default("stm32f769i-disco", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32f769iDisco))
            .Default("steval-eth001v1", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.StevalEth001v1))
            .Default("stm32f746-ws", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32f746Ws))
            .Default("stm32f777zit6-meadow", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.MeadowF7micro))
            .Default("b-g474e-dpow1", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.BG474eDpow1))
            .Default("b-g431b-esc1", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.BG431bEsc1))
            .Default("nucleo-g431kb", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoG431kb))
            .Default("nucleo-g431rb", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoG431rb))
            .Default("nucleo-g474re", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoG474re))
            .Default("b-l072z-lrwan1", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.BL072zLrwan1))
            .Default("b-l475e-iot01a", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.BL475eIot01a))
            .Default("b-u585i-iot02a", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.BU585iIot02a))
            .Default("nucleo-h563zi", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoH563zi))
            .Default("nucleo-n657x0-q", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoN657x0Q))
            .Default("nucleo-u5a5zj-q", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoU5a5zjQ))
            .Default("stm32l476vg-disco", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32l476vgDisco))
            .Default("stm32l476-mdk", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32l476Mdk))
            .Default("stm32l4r9ai-disco", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32l4r9aiDisco))
            .Default("stm32l562e-dk", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32l562eDk))
            .Default("stm32ldiscovery", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32lDiscovery))
            .Default("stm32vldiscovery", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32vlDiscovery))
            .Default("mikroe-stm32f4", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.MikroeStm32f4))
            .Default("sure-pic32mx", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Surepic32mx))
            .Default("t3-gem-o1", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.T3GemO1))
            .Default("teensy-2.0", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Teensy20))
            .Default("teensy-3.x", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Teensy3x))
            .Default("teensy-4.x", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Teensy4x))
            .Default("teensy-lc", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.TeensyLc))
            .Default("tm4c123g-launchpad", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Tm4c123gLaunchpad))
            .Default("tm4c1294-launchpad", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Tm4c1294Launchpad))
            .Default("tm4c129e-launchpad", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Tm4c129eLaunchpad))
            .Default("tms570ls31x-usb-kit", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Tms570ls31xUsbKit))
            .Default("lilygo_tbeam_lora_gps", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.LilygoTbeamLoraGps))
            .Default("ttgo_lora_esp32", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.TtgoLoraEsp32))
            .Default("ttgo_t_display_esp32", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.TtgoTDisplayEsp32))
            .Default("twr-k60n512", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.TwrK60n512))
            .Default("twr-k64f120m", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.TwrK64f120m))
            .Default("u-blox-c027", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.UBloxC027))
            .Default("ubw32", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Ubw32))
            .Default("us7032evb1", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Us7032evb1))
            .Default("viewtool-stm32f107", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.ViewtoolStm32f107))
            .Default("xmc4500-relax", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Xmc4500relax))
            .Default("xmc4700-relax", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Xmc4700relax))
            .Default("xmc4800-relax", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Xmc4800relax))
            .Default("verdin-mx8mp", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.VerdinMx8mp))
            .Default("z16f2800100zcog", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Z16f2800100zcog))
            .Default("z20x", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Z20x))
            .Default("z80sim", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Z80sim))
            .Default("z8encore000zco", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Z8encore000zco))
            .Default("z8f64200100kit", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Z8f64200100kit))
            .Default("zp214xpa", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Zp214xpa))
            .Default("zkit-arm-1769", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Zkitarm))
            .Default("phy6222", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Phy6222))
            .Default("sim", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Sim))
            .Default("moxa", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Moxa))
            .Default("spresense", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Spresense))
            .Default("xx3803", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Xx3803))
            .Default("xx3823", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Xx3823))
            .Default("s698pm-dkit", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.S698pmDkit))
            .Default("hpm6360evk", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Hpm6360evk))
            .Default("hpm6750evk2", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Hpm6750evk2))
            .Default("at32f437-mini", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.At32f437Mini))
            .Default("esk32", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Esk32))
            .Default("csk6011a-nano", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.Csk6011aNano))
            .Default("frdm-mcxn236", when: () => SelectedSelectTargetBoard.Is(SelectTargetBoard.FrdmMcxn236));

        this.Comment("Common Board Options");

        ArchHaveLeds = this.Config<bool>("ARCH_HAVE_LEDS");

        if (ArchHaveLeds.Value)
        {
            ArchLeds = this.Config<bool>("ARCH_LEDS")
                .Prompt("Board LED Status support")
                .Default(true)
                .Help("Use board LEDs to show NuttX execution status state. Unique to boards that have LEDs");
        }

        if (ArchLeds.Value)
        {
            if (ArchLeds.Value)
            {
                ArchLedsCpuActivity = this.Config<bool>("ARCH_LEDS_CPU_ACTIVITY")
                    .Prompt("Use LED for CPU activities")
                    .Default(false)
                    .Help("Use board LEDs to show CPU activities");
            }
        }

        ArchHaveButtons = this.Config<bool>("ARCH_HAVE_BUTTONS");

        if (ArchHaveButtons.Value)
        {
            ArchButtons = this.Config<bool>("ARCH_BUTTONS")
                .Prompt("Board button support")
                .Default(false)
                .Help("\"Support interfaces to use buttons provided by the board.\"");
        }

        ArchHaveIrqbuttons = this.Config<bool>("ARCH_HAVE_IRQBUTTONS");

        if (ArchButtons.Value && ArchHaveIrqbuttons.Value)
        {
            ArchIrqbuttons = this.Config<bool>("ARCH_IRQBUTTONS")
                .Prompt("Button interrupt support")
                .Default(false)
                .Help("\"Support interrupts on button presses and releases.\"");
        }

        this.Comment("Board-Specific Options");

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.PcduinoA10))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.A1x.PcduinoA10.PcduinoA10Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.BeagleboneBlack))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Am335x.BeagleboneBlack.BeagleboneBlackMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.T3GemO1))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Am67.T3GemO1.T3GemO1Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.C5471evm))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.C5471.C5471evm.C5471evmMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Spresense))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Cxd56xx.Spresense.SpresenseMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NtosdDm320))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Dm320.NtosdDm320.NtosdDm320Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Efm32g8xxstk))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Efm32.Efm32G8xxStk.Efm32G8xxStkMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Efm32ggStk3700))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Efm32.Efm32ggStk3700.Efm32ggStk3700Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.OlimexEfm32g880f128Stk))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Efm32.OlimexEfm32g880f128Stk.OlimexEfm32g880f128StkMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.S32k118evb))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.S32k1xx.S32k118evb.S32k118evbMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.S32k144evb))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.S32k1xx.S32k144evb.S32k144evbMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.RddroneBms772))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.S32k1xx.RddroneBms772.RddroneBms772Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.S32k146evb))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.S32k1xx.S32k146evb.S32k146evbMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Ucans32k146))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.S32k1xx.Ucans32k146.Ucans32k146Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.S32k148evb))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.S32k1xx.S32k148evb.S32k148evbMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.S32k344evb))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.S32k3xx.S32k344evb.S32k344evbMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.MrCanhubk3))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.S32k3xx.MrCanhubk3.MrCanhubk3Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Sabre6quad))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Imx6.Sabre6quad.Sabre6quadMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.A2gTc3975vTft))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Tricore.Tc397.A2gTc3975vTft.A2gTc3975vTftMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Mps2An500))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Mps.Mps2An500.Mps2An500Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Mps2An521))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Mps.Mps2An521.Mps2An521Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Mps3An547))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Mps.Mps3An547.Mps3An547Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.QemuArmv7a))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Qemu.QemuArmv7a.QemuArmv7aMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.QemuArmv8a))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm64.Qemu.QemuArmv8a.QemuArmv8aMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Pinephone))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm64.A64.Pinephone.PinephoneMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.PinephonePro))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm64.Rk3399.Pinephonepro.PinephoneproMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Pocketbeagle2))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm64.Am62x.Pocketbeagle2.Pocketbeagle2Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Beagleplay))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm64.Am62x.Beagleplay.BeagleplayMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.FvpArmv8r))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm64.FvpV8r.FvpArmv8r.FvpArmv8rMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.FvpArmv8rAarch32))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.FvpV8rAarch32.FvpArmv8rAarch32.FvpArmv8rAarch32Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Imx8qmMek))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm64.Imx8.Imx8qmMek.Imx8qmMekMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Imx93Evk))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm64.Imx9.Imx93Evk.Imx93EvkMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Imx95A55Evk))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm64.Imx9.Imx95A55Evk.Imx95A55EvkMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.AvaotaA1))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm64.A527.AvaotaA1.AvaotaA1Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Zcu111))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm64.ZynqMpsoc.Zcu111.Zcu111Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Imxrt1020Evk))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Imxrt.Imxrt1020Evk.Imxrt1020EvkMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Imxrt1050Evk))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Imxrt.Imxrt1050Evk.Imxrt1050EvkMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.ArcxSocketGrid))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Imxrt.ArcxSocketGrid.ArcxSocketGridMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Imxrt1060Evk))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Imxrt.Imxrt1060Evk.Imxrt1060EvkMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Imxrt1064Evk))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Imxrt.Imxrt1064Evk.Imxrt1064EvkMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Imxrt1170Evk))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Imxrt.Imxrt1170Evk.Imxrt1170EvkMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Imx93Qsb))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Imx9.Imx93Qsb.Imx93QsbMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Imx95Evk))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Imx9.Imx95Evk.Imx95EvkMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.MrNavq95b))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Imx9.MrNavq95b.MrNavq95bMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Teensy4x))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Imxrt.Teensy4X.Teensy4XMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.FreedomK28f))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Kinetis.FreedomK28f.FreedomK28fMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.FreedomK64f))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Kinetis.FreedomK64f.FreedomK64fMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.FreedomK66f))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Kinetis.FreedomK66f.FreedomK66fMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.KwikstikK40))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Kinetis.KwikstikK40.KwikstikK40Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Teensy3x))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Kinetis.Teensy3X.Teensy3XMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.TwrK60n512))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Kinetis.TwrK60n512.TwrK60n512Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.TwrK64f120m))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Kinetis.TwrK64f120m.TwrK64f120mMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.FreedomKl25z))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Kl.FreedomKl25z.FreedomKl25zMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.FreedomKl26z))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Kl.FreedomKl26z.FreedomKl26zMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Gd32f450zkEval))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Gd32f4.Gd32f450zkEval.Gd32f450zkEvalMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Gd32f450zkAiotbox))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Gd32f4.Gd32f450zkAiotbox.Gd32f450zkAiotboxMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Gd32f470zkEval))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Gd32f4.Gd32f470zkEval.Gd32f470zkEvalMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Gd32f470zkAiotbox))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Gd32f4.Gd32f470zkAiotbox.Gd32f470zkAiotboxMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Gd32f470ikEval))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Gd32f4.Gd32f470ikEval.Gd32f470ikEvalMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.TeensyLc))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Kl.TeensyLc.TeensyLcMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Lc823450Xgevk))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lc823450.Lc823450Xgevk.Lc823450XgevkMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Lincoln60))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc17xx40xx.Lincoln60.Lincoln60Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Lpc4088Devkit))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc17xx40xx.Lpc4088Devkit.Lpc4088DevkitMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Lpc4088Quickstart))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc17xx40xx.Lpc4088Quickstart.Lpc4088QuickstartMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Lpcxpresso))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc17xx40xx.LpcxpressoLpc1768.LpcxpressoLpc1768Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Mbed))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc17xx40xx.Mbed.MbedMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Mcb1700))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc17xx40xx.Mcb1700.Mcb1700Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Lpc1766stk))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc17xx40xx.OlimexLpc1766stk.OlimexLpc1766stkMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Open1788))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc17xx40xx.Open1788.Open1788Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Pnev5180b))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc17xx40xx.Pnev5180b.Pnev5180bMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.UBloxC027))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc17xx40xx.UBloxC027.UBloxC027Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Zkitarm))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc17xx40xx.ZkitArm1769.ZkitArm1769Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Mcu123Lpc214x))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc214x.Mcu123Lpc214x.Mcu123Lpc214xMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Zp214xpa))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc214x.Zp214xpa.Zp214xpaMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Olimexlpc2378))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc2378.OlimexLpc2378.OlimexLpc2378Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Ea3131))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc31xx.Ea3131.Ea3131Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Ea3152))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc31xx.Ea3152.Ea3152Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.OlimexLpcH3131))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc31xx.OlimexLpcH3131.OlimexLpcH3131Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Bambino200e))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc43xx.Bambino200e.Bambino200eMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Lpc4330Xplorer))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc43xx.Lpc4330Xplorer.Lpc4330XplorerMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Lpc4337Ws))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc43xx.Lpc4337Ws.Lpc4337WsMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Lpc4357Evb))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc43xx.Lpc4357Evb.Lpc4357EvbMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Lpc4370Link2))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc43xx.Lpc4370Link2.Lpc4370Link2Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.LpcxpressoLpc54628))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc54xx.LpcxpressoLpc54628.LpcxpressoLpc54628Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.LxCpu))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc17xx40xx.LxCpu.LxCpuMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Max32660Evsys))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Max326xx.Max32660Evsys.Max32660EvsysMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Moxa))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Moxart.Moxa.MoxaMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Nrf52Feather))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Nrf52.Nrf52Feather.Nrf52FeatherMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Nrf52832Sparkfun))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Nrf52.Nrf52832Sparkfun.Nrf52832SparkfunMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Nrf52832Mdk))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Nrf52.Nrf52832Mdk.Nrf52832MdkMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Nrf52832Dk))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Nrf52.Nrf52832Dk.Nrf52832DkMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Nrf52840Dk))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Nrf52.Nrf52840Dk.Nrf52840DkMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.XiaoNrf52840))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Nrf52.XiaoNrf52840.XiaoNrf52840Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Thingy52))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Nrf52.Thingy52.Thingy52Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Thingy91Nrf52))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Nrf52.Thingy91Nrf52.Thingy91Nrf52Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Nrf9160DkNrf52))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Nrf52.Nrf9160DkNrf52.Nrf9160DkNrf52Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NutinyNuc120))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Nuc1xx.NutinyNuc120.NutinyNuc120Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.RaspberrypiPico))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Rp2040.RaspberrypiPico.RaspberrypiPicoMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Raspberrypi4b))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm64.Bcm2711.Raspberrypi4b.Raspberrypi4bMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.RaspberrypiPicoW))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Rp2040.RaspberrypiPicoW.RaspberrypiPicoWMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.PimoroniTiny2040))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Rp2040.PimoroniTiny2040.PimoroniTiny2040Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.AdafruitFeatherRp2040))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Rp2040.AdafruitFeatherRp2040.AdafruitFeatherRp2040Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.SeeedXiaoRp2040))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Rp2040.SeeedXiaoRp2040.SeeedXiaoRp2040Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.AdafruitKb2040))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Rp2040.AdafruitKb2040.AdafruitKb2040Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.AdafruitQtPyRp2040))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Rp2040.AdafruitQtPyRp2040.AdafruitQtPyRp2040Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.WaveshareRp2040Zero))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Rp2040.WaveshareRp2040Zero.WaveshareRp2040ZeroMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.RaspberrypiPico2))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Rp23xx.RaspberrypiPico2.RaspberrypiPico2Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.XiaoRp2350))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Rp23xx.XiaoRp2350.XiaoRp2350Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.PimoroniPico2Plus))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Rp23xx.PimoroniPico2Plus.PimoroniPico2PlusMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.ArduinoDue))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Sam34.ArduinoDue.ArduinoDueMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.ArduinoR4Minima))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Ra4.ArduinoR4Minima.ArduinoR4MinimaMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.XiaoRa4m1))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Ra4.XiaoRa4m1.XiaoRa4m1Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.ArduinoM0))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Samd2l2.ArduinoM0.ArduinoM0Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.ArduinoNano33ble))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Nrf52.ArduinoNano33ble.ArduinoNano33bleMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.ArduinoNano33bleRev2))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Nrf52.ArduinoNano33bleRev2.ArduinoNano33bleRev2Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.CircuitExpress))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Samd2l2.CircuitExpress.CircuitExpressMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.FlipnclickSam3x))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Sam34.FlipnclickSam3x.FlipnclickSam3xMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Sam3uek))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Sam34.Sam3uEk.Sam3uEkMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Sam4cmpDb))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Sam34.Sam4cmpDb.Sam4cmpDbMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Sam4eek))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Sam34.Sam4eEk.Sam4eEkMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Sam4lXplained))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Sam34.Sam4lXplained.Sam4lXplainedMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Sam4sXplained))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Sam34.Sam4sXplained.Sam4sXplainedMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Sam4sXplainedPro))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Sam34.Sam4sXplainedPro.Sam4sXplainedProMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Sama5d2Xult))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Sama5.Sama5d2Xult.Sama5d2XultMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.GiantBoard))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Sama5.GiantBoard.GiantBoardMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.JupiterNano))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Sama5.JupiterNano.JupiterNanoMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Sama5d3xEk))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Sama5.Sama5d3xEk.Sama5d3xEkMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Sama5d3Xplained))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Sama5.Sama5d3Xplained.Sama5d3XplainedMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Sama5d4Ek))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Sama5.Sama5d4Ek.Sama5d4EkMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Samd20Xplained))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Samd2l2.Samd20Xplained.Samd20XplainedMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Samd21Xplained))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Samd2l2.Samd21Xplained.Samd21XplainedMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.XiaoSeeeduino))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Samd2l2.XiaoSeeeduino.XiaoSeeeduinoMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Same54XplainedPro))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Samd5e5.Same54XplainedPro.Same54XplainedProMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Saml21Xplained))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Samd2l2.Saml21Xplained.Saml21XplainedMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.MetroM4))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Samd5e5.MetroM4.MetroM4Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Same70Qmtech))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Samv7.Same70Qmtech.Same70QmtechMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Same70Xplained))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Samv7.Same70Xplained.Same70XplainedMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Samv71Xult))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Samv7.Samv71Xult.Samv71XultMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Pic32czca70Curiosity))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Samv7.Pic32czca70Curiosity.Pic32czca70CuriosityMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.BG474eDpow1))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.BG474eDpow1.BG474eDpow1Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.BG431bEsc1))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.BG431bEsc1.BG431bEsc1Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoG431kb))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.NucleoG431kb.NucleoG431kbMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoG431rb))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.NucleoG431rb.NucleoG431rbMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.BL072zLrwan1))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f0l0g0.BL072zLrwan1.BL072zLrwan1Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF072rb))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f0l0g0.NucleoF072rb.NucleoF072rbMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF091rc))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f0l0g0.NucleoF091rc.NucleoF091rcMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoG070rb))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f0l0g0.NucleoG070rb.NucleoG070rbMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoG071rb))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f0l0g0.NucleoG071rb.NucleoG071rbMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoG0b1re))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f0l0g0.NucleoG0b1re.NucleoG0b1reMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoL073rz))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f0l0g0.NucleoL073rz.NucleoL073rzMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32f051Discovery))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f0l0g0.Stm32f051Discovery.Stm32f051DiscoveryMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32l0538Disco))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f0l0g0.Stm32l0538Disco.Stm32l0538DiscoMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32f072Discovery))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f0l0g0.Stm32f072Discovery.Stm32f072DiscoveryMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoC071rb))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f0l0g0.NucleoC071rb.NucleoC071rbMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoC092rc))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f0l0g0.NucleoC092rc.NucleoC092rcMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF722ze))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f7.NucleoF722ze.NucleoF722zeMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF746zg))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f7.NucleoF746zg.NucleoF746zgMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF767zi))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f7.NucleoF767zi.NucleoF767ziMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32f746Ws))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f7.Stm32f746Ws.Stm32f746WsMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.MeadowF7micro))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f7.Stm32f777zit6Meadow.Stm32f777zit6MeadowMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32f746gDisco))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f7.Stm32f746gDisco.Stm32f746gDiscoMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32f769iDisco))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f7.Stm32f769iDisco.Stm32f769iDiscoMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.StevalEth001v1))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f7.StevalEth001v1.StevalEth001v1Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.BL475eIot01a))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32l4.BL475eIot01a.BL475eIot01aMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.BU585iIot02a))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32u5.BU585iIot02a.BU585iIot02aMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoU5a5zjQ))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32u5.NucleoU5a5zjQ.NucleoU5a5zjQMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoL432kc))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32l4.NucleoL432kc.NucleoL432kcMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoL452re))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32l4.NucleoL452re.NucleoL452reMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoL476rg))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32l4.NucleoL476rg.NucleoL476rgMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.StevalStlcs01v1))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32l4.StevalStlcs01v1.StevalStlcs01v1Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoL496zg))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32l4.NucleoL496zg.NucleoL496zgMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoL552ze))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32l5.NucleoL552ze.NucleoL552zeMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoWl55jc))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32wl5.NucleoWl55jc.NucleoWl55jcMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32l476Mdk))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32l4.Stm32l476Mdk.Stm32l476MdkMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32l476vgDisco))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32l4.Stm32l476vgDisco.Stm32l476vgDiscoMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32l4r9aiDisco))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32l4.Stm32l4r9aiDisco.Stm32l4r9aiDiscoMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoH563zi))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32h5.NucleoH563zi.NucleoH563ziMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoN657x0Q))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32n6.NucleoN657x0Q.NucleoN657x0QMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32l562eDk))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32l5.Stm32l562eDk.Stm32l562eDkMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Flipperzero))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32wb.Flipperzero.FlipperzeroMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoWb55rg))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32wb.NucleoWb55rg.NucleoWb55rgMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Axoloti))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Axoloti.AxolotiMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Clicker2Stm32))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Clicker2Stm32.Clicker2Stm32Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Cloudctrl))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Cloudctrl.CloudctrlMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Emw3162))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Emw3162.Emw3162Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.FireStm32))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.FireStm32v2.FireStm32v2Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.HyminiStm32v))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.HyminiStm32v.HyminiStm32vMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Maple))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Maple.MapleMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.EtStm32Stamp))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.EtStm32Stamp.EtStm32StampMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.MikroeStm32f4))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.MikroeStm32f4.MikroeStm32f4Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF103rb))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.NucleoF103rb.NucleoF103rbMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF207zg))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.NucleoF207zg.NucleoF207zgMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF302r8))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.NucleoF302r8.NucleoF302r8Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF303re))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.NucleoF303re.NucleoF303reMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF303ze))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.NucleoF303ze.NucleoF303zeMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF334r8))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.NucleoF334r8.NucleoF334r8Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF410rb))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.NucleoF410rb.NucleoF410rbMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF412zg))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.NucleoF412zg.NucleoF412zgMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF446re))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.NucleoF446re.NucleoF446reMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF401re))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.NucleoF401re.NucleoF401reMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF411re))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.NucleoF411re.NucleoF411reMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32f401rcRs485))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm32f401rcRs485.Stm32f401rcRs485Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoF429zi))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.NucleoF429zi.NucleoF429ziMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.NucleoL152re))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.NucleoL152re.NucleoL152reMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Odrive36))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Odrive36.Odrive36Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.OlimexStm32e407))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.OlimexStm32E407.OlimexStm32E407Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.OlimexStm32h405))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.OlimexStm32H405.OlimexStm32H405Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.OlimexStm32h407))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.OlimexStm32H407.OlimexStm32H407Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.OlimexStm32p107))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.OlimexStm32P107.OlimexStm32P107Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.OlimexStm32p207))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.OlimexStm32P207.OlimexStm32P207Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.OlimexStm32p407))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.OlimexStm32P407.OlimexStm32P407Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.OlimexinoStm32))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.OlimexinoStm32.OlimexinoStm32Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Omnibusf4))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Omnibusf4.Omnibusf4Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Photon))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Photon.PhotonMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Shenzhou))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Shenzhou.ShenzhouMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm3210eEval))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm3210eEval.Stm3210eEvalMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm3220gEval))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm3220gEval.Stm3220gEvalMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm3240gEval))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm3240gEval.Stm3240gEvalMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32Tiny))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm32Tiny.Stm32TinyMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32Butterfly2))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm32butterfly2.Stm32butterfly2Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32f103Minimum))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm32f103Minimum.Stm32f103MinimumMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32f411Minimum))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm32f411Minimum.Stm32f411MinimumMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32f334Disco))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm32f334Disco.Stm32f334DiscoMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32f3Discovery))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm32f3discovery.Stm32f3discoveryMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32f411eDisco))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm32f411eDisco.Stm32f411eDiscoMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32f429iDisco))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm32f429iDisco.Stm32f429iDiscoMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32f4Discovery))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm32f4discovery.Stm32f4discoveryMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32lDiscovery))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm32ldiscovery.Stm32ldiscoveryMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Stm32vlDiscovery))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm32vldiscovery.Stm32vldiscoveryMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.ViewtoolStm32f107))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.ViewtoolStm32f107.ViewtoolStm32f107Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.OlimexStrp711))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Str71x.OlimexStrp711.OlimexStrp711Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.DkTm4c129x))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Tiva.DkTm4c129x.DkTm4c129xMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Eagle100))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Tiva.Eagle100.Eagle100Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Ekklm3s9b96))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Tiva.EkkLm3s9b96.EkkLm3s9b96Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.LaunchxlCc1310))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Tiva.LaunchxlCc1310.LaunchxlCc1310Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.LaunchxlCc1312r1))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Tiva.LaunchxlCc1312r1.LaunchxlCc1312r1Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Lm3s6432s2e))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Tiva.Lm3s6432S2e.Lm3s6432S2eMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Lm3s6965ek))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Tiva.Lm3s6965Ek.Lm3s6965EkMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Lm3s8962ek))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Tiva.Lm3s8962Ek.Lm3s8962EkMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Lm3s8962ek))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Tiva.Lm4f120Launchpad.Lm4f120LaunchpadMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Tm4c123gLaunchpad))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Tiva.Tm4c123gLaunchpad.Tm4c123gLaunchpadMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Tm4c1294Launchpad))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Tiva.Tm4c1294Launchpad.Tm4c1294LaunchpadMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Tm4c129eLaunchpad))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Tiva.Tm4c129eLaunchpad.Tm4c129eLaunchpadMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.LaunchxlTms57004))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Tms570.LaunchxlTms57004.LaunchxlTms57004Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Tms570ls31xUsbKit))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Tms570.Tms570ls31xUsbKit.Tms570ls31xUsbKitMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Xmc4500relax))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Xmc4.Xmc4500Relax.Xmc4500RelaxMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Xmc4700relax))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Xmc4.Xmc4700Relax.Xmc4700RelaxMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Xmc4800relax))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Xmc4.Xmc4800Relax.Xmc4800RelaxMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.VerdinMx8mp))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Mx8mp.VerdinMx8mp.VerdinMx8mpMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Avr32dev1))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Avr.At32uc3.Avr32dev1.Avr32dev1Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.AvrdxBreadxavr))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Avr.Avrdx.Breadxavr.BreadxavrMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Mizar32a))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Avr.At32uc3.Mizar32a.Mizar32aMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Mega1284pXplained))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Avr.Atmega.Mega1284pXplained.Mega1284pXplainedMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Micropendous3))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Avr.At90usb.Micropendous3.Micropendous3Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Teensy20))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Avr.At90usb.Teensy20.Teensy20Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Amber))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Avr.Atmega.Amber.AmberMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.ArduinoMega2560))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Avr.Atmega.ArduinoMega2560.ArduinoMega2560Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.ElegooMega2560r3))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Avr.Atmega.ElegooMega2560r3.ElegooMega2560r3Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.MoteinoMega))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Avr.Atmega.MoteinoMega.MoteinoMegaMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Custom))
        {
            this.Mount(ConfigMount.Board);
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Demos92s12nec64))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Hc.M9s12.Demo9s12ne64.Demo9s12ne64Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Ne64badge))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Hc.M9s12.Ne64badge.Ne64badgeMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Mirtoo))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Mips.Pic32mx.Mirtoo.MirtooMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Pic32mxStarterkit))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Mips.Pic32mx.Pic32mxStarterkit.Pic32mxStarterkitMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Pic32mx7mmb))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Mips.Pic32mx.Pic32mx7mmb.Pic32mx7mmbMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Surepic32mx))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Mips.Pic32mx.SurePic32mx.SurePic32mxMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Ubw32))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Mips.Pic32mx.Ubw32.Ubw32Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.ChipkitWifire))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Mips.Pic32mz.ChipkitWifire.ChipkitWifireMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.FlipnclickPic32mz))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Mips.Pic32mz.FlipnclickPic32mz.FlipnclickPic32mzMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Pic32mzStarterkit))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Mips.Pic32mz.Pic32mzStarterkit.Pic32mzStarterkitMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.MisocQemu) || SelectedSelectTargetBoard.Is(SelectTargetBoard.MisocVerilator))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Misoc.Lm32.Misoc.MisocMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Or1k))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Or1k.Mor1kx.Or1k.Or1kMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Skp16c26))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Renesas.M16c.Skp16c26.Skp16c26Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Us7032evb1))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Renesas.Sh1.Us7032evb1.Us7032evb1Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.ArtyA7))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Litex.ArtyA7.ArtyA7Menu>();
        }

        if (Symbols.ArchBoardHifiveRevb.Raw)
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Fe310.Hifive1Revb.Hifive1RevbMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.MaixBit))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.K210.MaixBit.MaixBitMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.SmartlC906))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.C906.SmartlC906.SmartlC906Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.IcicleMpfs))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Mpfs.Icicle.IcicleMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.M100pfsevpMpfs))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Mpfs.M100pfsevp.M100pfsevpMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Rv32m1Vega))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Rv32m1.Rv32m1Vega.Rv32m1VegaMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.QemuRvVirt))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.QemuRv.RvVirt.RvVirtMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Jh7110Star64))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Jh7110.Star64.Star64Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.K230Canmv))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.K230.Canmv230.Canmv230Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Bl808Ox64))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Bl808.Ox64.Ox64Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Sg2000MilkvDuos))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Sg2000.MilkvDuos.MilkvDuosMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Eic7700xStarpro64))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Eic7700x.Starpro64.Starpro64Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32c3LegacyDevkit))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Esp32c3Legacy.Esp32c3LegacyDevkit.Esp32c3LegacyDevkitMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32c3LegacyDevkitRust1))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Esp32c3Legacy.Esp32c3LegacyDevkitRust1.Esp32c3LegacyDevkitRust1Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32c3Devkit))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Esp32c3.Esp32c3Devkit.Esp32c3DevkitMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32c3Xiao))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Esp32c3.Esp32c3Xiao.Esp32c3XiaoMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32C3Zero))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Esp32c3.Esp32C3Zero.Esp32C3ZeroMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32s2Kaluga1))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32s2.Esp32s2Kaluga1.Esp32s2Kaluga1Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32s2Saola1))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32s2.Esp32s2Saola1.Esp32s2Saola1Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.FranzininhoWifi))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32s2.FranzininhoWifi.FranzininhoWifiMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32s3Devkit))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32s3.Esp32s3Devkit.Esp32s3DevkitMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32s38048s043))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32s3.Esp32s38048S043.Esp32s38048s043Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32s3Eye))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32s3.Esp32s3Eye.Esp32s3EyeMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32s3Meadow))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32s3.Esp32s3Meadow.Esp32s3MeadowMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32s3LcdEv))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32s3.Esp32s3LcdEv.Esp32s3LcdEvMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32s3Lhcbit))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32s3.Esp32s3Lhcbit.Esp32s3LhcbitMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32s3WsLcd128))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32s3.Esp32s3WsLcd128.Esp32s3WsLcd128Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32s3Xiao))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32s3.Esp32s3Xiao.Esp32s3XiaoMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32s3Box))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32s3.Esp32s3Box.Esp32s3BoxMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32s3Korvo2))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32s3.Esp32s3Korvo2.Esp32s3Korvo2Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32s3LckfbSzpi))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32s3.LckfbSzpiEsp32s3.LckfbSzpiEsp32s3Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32h2Devkit))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Esp32h2.Esp32h2Devkit.Esp32h2DevkitMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32p4FunctionEvBoard))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Esp32p4.Esp32p4FunctionEvBoard.Esp32p4FunctionEvBoardMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32p4PicoWifiWareshare))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Esp32p4.Esp32p4PicoWifiWareshare.Esp32p4PicoWifiWareshareMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Sim))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Sim.Sim.Sim.SimMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.QemuI486))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.X86.Qemu.QemuI486.QemuI486Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Intel64Qemu))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.X8664.Qemu.QemuIntel64.QemuIntel64Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Rx65n))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Renesas.Rx65n.Rx65n.Rx65nMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Rx65nRsk1mb))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Renesas.Rx65n.Rx65nRsk1mb.Rx65nRsk1mbMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Rx65nRsk2mb))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Renesas.Rx65n.Rx65nRsk2mb.Rx65nRsk2mbMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Rx65nGrrose))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Renesas.Rx65n.Rx65nGrrose.Rx65nGrroseMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32AudioKit))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32.Esp32AudioKit.Esp32AudioKitMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32Devkitc))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32.Esp32Devkitc.Esp32DevkitcMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.HeltecWifiLora32))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32.HeltecWifiLora32.HeltecWifiLora32Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.TtgoT5v2Esp32))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32.TtgoEink5V2.TtgoEink5V2Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32Ethernetkit))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32.Esp32EthernetKit.Esp32EthernetKitMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32PicoKit))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32.Esp32PicoKit.Esp32PicoKitMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32Lyrat))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32.Esp32Lyrat.Esp32LyratMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32Sparrowkit))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32.Esp32SparrowKit.Esp32SparrowKitMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp32Wroverkit))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32.Esp32WroverKit.Esp32WroverKitMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esp322432s028))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32.Esp322432S028.Esp322432s028Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.LilygoTbeamLoraGps))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32.LilygoTbeamLoraGps.LilygoTbeamLoraGpsMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.TtgoLoraEsp32))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32.TtgoLoraEsp32.TtgoLoraEsp32Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.TtgoTDisplayEsp32))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32.TtgoTDisplayEsp32.TtgoTDisplayEsp32Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Z16f2800100zcog))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Z16.Z16f.Z16f2800100zcog.Z16f2800100zcogMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Ez80f910200kitg))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Z80.Ez80.Ez80f910200kitg.Ez80f910200kitgMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Ez80f910200zco))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Z80.Ez80.Ez80f910200zco.Ez80f910200zcoMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Makerlisp))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Z80.Ez80.Makerlisp.MakerlispMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.P112))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Z80.Z180.P112.P112Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Z8encore000zco))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Z80.Z8.Z8encore000zco.Z8encore000zcoMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Z8f64200100kit))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Z80.Z8.Z8f64200100kit.Z8f64200100kitMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Z20x))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Z80.Ez80.Z20x.Z20xMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Z80sim))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Z80.Z80.Z80sim.Z80simMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Bl602evb))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Bl602.Bl602evb.Bl602evbMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Phy6222))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Phy62xx.Phy6222.Phy6222Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Xx3803))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Sparc.Bm3803.Xx3803.Xx3803Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Xx3823))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Sparc.Bm3823.Xx3823.Xx3823Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.S698pmDkit))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Sparc.S698pm.S698pmDkit.S698pmDkitMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Tlsr8278adk80d))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Tlsr82.Tlsr8278adk80d.Tlsr8278adk80dMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Hpm6360evk))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Hpm6000.Hpm6360evk.Hpm6360evkMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Hpm6750evk2))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Hpm6750.Hpm6750evk2.Hpm6750evk2Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.At32f437Mini))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.At32.At32f437Mini.At32f437MiniMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Esk32))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Ht32f491x3.Esk32.Esk32Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.Csk6011aNano))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Csk6.Csk6011aNano.Csk6011aNanoMenu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.FrdmMcxn236))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.McxNxxx.FrdmMcxn236.FrdmMcxn236Menu>();
        }

        if (SelectedSelectTargetBoard.Is(SelectTargetBoard.RaspberrypiPico2Rv))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Rp23xxRv.RaspberrypiPico2Rv.RaspberrypiPico2RvMenu>();
        }

        this.Comment("Board-Common Options");

        ArchBoardCommon = this.Config<bool>("ARCH_BOARD_COMMON")
            .Prompt("Board common logic")
            .Default(false)
            .Help("Board common logic located in each board/common folder.");

        if (ArchBoardCommon.Value)
        {
            if (Symbols.ArchChipEsp32.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32.Common.CommonMenu>();
            }

            if (Symbols.ArchChipEsp32s2.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32s2.Common.CommonMenu>();
            }

            if (Symbols.ArchChipEsp32s3.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32s3.Common.CommonMenu>();
            }

            if (Symbols.ArchChipEsp32c3Legacy.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Esp32c3Legacy.Common.CommonMenu>();
            }

            if (Symbols.ArchChipEsp32c3.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Esp32c3.Common.CommonMenu>();
            }

            if (Symbols.ArchChipEsp32c6.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Esp32c6.Common.CommonMenu>();
            }

            if (Symbols.ArchChipEsp32h2.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Esp32h2.Common.CommonMenu>();
            }

            if (Symbols.ArchChipEsp32p4.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Esp32p4.Common.CommonMenu>();
            }

            if (Symbols.ArchChipSamv7.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Samv7.Common.CommonMenu>();
            }

            if (Symbols.ArchChipStm32.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Common.CommonMenu>();
            }

            if (Symbols.ArchChipStm32f7.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f7.Common.CommonMenu>();
            }

            if (Symbols.ArchChipStm32f0l0g0.Raw)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f0l0g0.Common.CommonMenu>();
            }

            if (Symbols.ArchChipRp2040.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Rp2040.Common.CommonMenu>();
            }

            if (Symbols.ArchChipRp23xx.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Rp23xx.Common.CommonMenu>();
            }

            if (Symbols.ArchChipNrf52.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Nrf52.Common.CommonMenu>();
            }

            if (Symbols.ArchChipNrf53.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Nrf53.Common.CommonMenu>();
            }

            if (Symbols.ArchChipNrf91.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Nrf91.Common.CommonMenu>();
            }

            if (Symbols.ArchChipRp23xxRv.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Rp23xxRv.Common.CommonMenu>();
            }
        }

        SelectedBoardCrashdumpMethod = this.Choice<BoardCrashdumpMethod>(choice =>
        {
            choice.Prompt("BOARD crashdump method");
            choice.Default(BoardCrashdumpMethod.CrashdumpNone);
            choice.Help("If selected up_assert will call out to board_crashdump, in the case\nof an assertion failure, prior to calling exit. Or in the\ncase of a hardfault prior to looping indefinitely. board_crashdump\nthen has a chance to save the state of the machine.\n\nThe purpose of board_crashdump is to save as much information as it can\nabout the cause of the fault and then most likely reset the system.\n\nN.B. There is limited system resources that can be used, who knows\nwhat memory is trashed? So all we can expect to do is save the\n\"machine state\" in a place where on the next reset can write it\nto more sophisticated storage in a sane operating environment.");

            if (Symbols.Coredump.Value)
            {
                choice.Option(BoardCrashdumpMethod.CoredumpSyslog, "BOARD_COREDUMP_SYSLOG", "Enable Core dump to syslog")
                    .Help("Enable put coredump to syslog when crash.");
            }

            if (Symbols.Coredump.Value)
            {
                choice.Option(BoardCrashdumpMethod.CoredumpBlkdev, "BOARD_COREDUMP_BLKDEV", "Enable Core Dump to block device")
                    .Help("Enable save coredump to block device when crash.");
            }

            if (Symbols.Coredump.Value)
            {
                choice.Option(BoardCrashdumpMethod.CoredumpMtddev, "BOARD_COREDUMP_MTDDEV", "Enable Core Dump to mtd device")
                    .Help("Enable save coredump to mtd device when crash.");
            }

            choice.Option(BoardCrashdumpMethod.CrashdumpCustom, "BOARD_CRASHDUMP_CUSTOM", "Enable Core Dump with custom method")
                .Help("Enable save coredump with custom method. only work with\nboard_crashdump api.");

            choice.Option(BoardCrashdumpMethod.CrashdumpNone, "BOARD_CRASHDUMP_NONE", "No Board level crash dump");
        });

        if (SelectedBoardCrashdumpMethod.Is(BoardCrashdumpMethod.CoredumpBlkdev) || SelectedBoardCrashdumpMethod.Is(BoardCrashdumpMethod.CoredumpMtddev))
        {
            BoardCoredumpDevpath = this.Config<string>("BOARD_COREDUMP_DEVPATH")
                .Prompt("Save Core Dump data with device PATH")
                .Help("Save coredump file into block/mtd device path.");
        }

        if (!SelectedBoardCrashdumpMethod.Is(BoardCrashdumpMethod.CrashdumpNone))
        {
            BoardCoredumpFull = this.Config<bool>("BOARD_COREDUMP_FULL")
                .Prompt("Core Dump all thread registers and stacks")
                .Default(true)
                .Help("Enable to support for the dump all task registers and stacks.");
        }

        if (Symbols.LibcLzf.Value && !SelectedBoardCrashdumpMethod.Is(BoardCrashdumpMethod.CrashdumpNone))
        {
            BoardCoredumpCompression = this.Config<bool>("BOARD_COREDUMP_COMPRESSION")
                .Prompt("Enable Core Dump compression")
                .Default(() => SelectedBoardCrashdumpMethod.Is(BoardCrashdumpMethod.CoredumpSyslog))
                .Help("Enable LZF compression algorithm for core dump content");
        }

        if (SelectedBoardCrashdumpMethod.Is(BoardCrashdumpMethod.CoredumpSyslog))
        {
            BoardCoredumpBase64stream = this.Config<bool>("BOARD_COREDUMP_BASE64STREAM")
                .Prompt("Enable base64 encoding for output stream")
                .Default(false)
                .Help("Enable based64 encoded stream instead of default hexstream.");
        }

        if (Symbols.CryptoRandomPool.Value)
        {
            BoardEntropyPool = this.Config<bool>("BOARD_ENTROPY_POOL")
                .Prompt("Enable Board level storing of entropy pool structure")
                .Default(false)
                .Help("Entropy pool structure can be provided by board source.\nUse for this is, for example, to allocate entropy pool\nfrom special area of RAM which content is kept over\nsystem reset.");
        }

        if (Symbols.CryptoRandomPool.Value)
        {
            BoardInitrngseed = this.Config<bool>("BOARD_INITRNGSEED")
                .Prompt("Enable Board level initial seeding of entropy pool RNG")
                .Default(false)
                .Help("If enabled, entropy pool random number generator will call\nboard_init_rndseed() upon initialization. This function\ncan then provide early entropy seed to the pool through\nentropy injection APIs provided at 'nuttx/random.h'.");
        }

        Boardctl = this.Config<bool>("BOARDCTL")
            .Prompt("Enable boardctl() interface")
            .Default(false)
            .Help("Enables support for the boardctl() interface.");

        if (Boardctl.Value)
        {
            BoardctlFinalinit = this.Config<bool>("BOARDCTL_FINALINIT")
                .Prompt("Enable board app final init")
                .Default(false)
                .Help("Enables support for the BOARDIOC_FINALINIT boardctl() command.\nArchitecture specific logic must provide board_app_finalinitialize()\ninterface.");

            if (Symbols.ArchHavePoweroff.Value)
            {
                BoardctlPoweroff = this.Config<bool>("BOARDCTL_POWEROFF")
                    .Prompt("Enable power off interfaces")
                    .Default(false)
                    .Help("Enables support for the BOARDIOC_POWEROFF boardctl() command.\nArchitecture specific logic must provide the board_power_off()\ninterface.");
            }

            if (Symbols.ArchHaveReset.Value)
            {
                BoardctlReset = this.Config<bool>("BOARDCTL_RESET")
                    .Prompt("Enable reset interfaces")
                    .Default(false)
                    .Help("Enables support for the BOARDIOC_RESET boardctl() command.\nArchitecture specific logic must provide the board_reset()\ninterface.");
            }

            if (BoardctlReset.Value)
            {
                BoardResetOnAssert = this.Config<int>("BOARD_RESET_ON_ASSERT")
                    .Prompt("Enable Board Reset after assert")
                    .Default(0)
                    .Help("== 0 up_assert never reset the machine\n>= 1 up_assert from interrupt handler or kernel thread will reset\n     the machine\n>= 2 up_assert from user or kernel thread will reset the machine.\n     The default behavior just kill the asserting thread.");
            }

            if (BoardctlReset.Value)
            {
                BoardAssertResetValue = this.Config<int>("BOARD_ASSERT_RESET_VALUE")
                    .Prompt("Board reset argument")
                    .Default(1)
                    .Help("Parameter that will be passed to board_reset() by when an\nassertion occurs.  This may be used by board_reset()\nimplementations to handle the reset differently for the\ncase of a crash.");
            }

            if (Symbols.ArchHaveReset.Value)
            {
                BoardctlResetCause = this.Config<bool>("BOARDCTL_RESET_CAUSE")
                    .Prompt("Return reset cause")
                    .Default(false)
                    .Help("Enables support for the BOARDIOC_RESET_CAUSE boardctl() command.\nArchitecture specific logic must provide the board_reset_cause()\ninterface.");
            }

            BoardctlUniqueid = this.Config<bool>("BOARDCTL_UNIQUEID")
                .Prompt("Return board unique ID")
                .Default(false)
                .Help("Enables support for the BOARDIOC_UNIQUEID boardctl() command.\nArchitecture specific logic must provide the board_uniqueid()\ninterface.");

            if (BoardctlUniqueid.Value)
            {
                BoardctlUniqueidSize = this.Config<int>("BOARDCTL_UNIQUEID_SIZE")
                    .Prompt("Size of the board unique ID (bytes)")
                    .Default(16)
                    .Help("Provides the size of the memory buffer that must be provided by the\ncaller of board_uniqueid() in which to receive the board unique ID.");
            }

            BoardctlUniquekey = this.Config<bool>("BOARDCTL_UNIQUEKEY")
                .Prompt("Return board unique KEY")
                .Default(false)
                .Help("Enables support for the BOARDIOC_UNIQUEKEY boardctl() command.\nArchitecture specific logic must provide the board_uniquekey()\ninterface.");

            if (BoardctlUniquekey.Value)
            {
                BoardctlUniquekeySize = this.Config<int>("BOARDCTL_UNIQUEKEY_SIZE")
                    .Prompt("Size of the board unique KEY (bytes)")
                    .Default(16)
                    .Help("Provides the size of the memory buffer that must be provided by the\ncaller of board_uniquekey() in which to receive the board unique KEY.");
            }

            BoardctlSwitchBoot = this.Config<bool>("BOARDCTL_SWITCH_BOOT")
                .Prompt("Enable switch boot system support")
                .Default(false)
                .Help("BOARDIOC_SWITCH_BOOT is required to communicate the boot partition\nfrom userspace (OTA subsystem) to board for A/B boot or single boot\ncase. It can be used to change the system boot behavior. For instance,\nonce a firmware updated successfully, this boardctl can be used to\nmodify FLASH bank selection.");

            BoardctlBootImage = this.Config<bool>("BOARDCTL_BOOT_IMAGE")
                .Prompt("Boot a new application firmware image")
                .Default(false)
                .Help("Boot a new application firmware image.\nArchitecture-specific logic must provide the board_boot_image()\ninterface for executing the required actions for booting a new\napplication firmware image (e.g. deinitialize peripherals, load the\nProgram Counter register with the application firmware image entry\npoint address).");

            if (!Symbols.DisableMountpoint.Value)
            {
                BoardctlMkrd = this.Config<bool>("BOARDCTL_MKRD")
                    .Prompt("Enable application space creation of RAM disks")
                    .Default(false)
                    .Help("Enables support for the BOARDIOC_MKRD boardctl() command.");
                if (Symbols.BoardctlMkrd.Value)
                {
                    Symbols.DrvrMkrd.Value = true;
                }
            }

            if (!Symbols.DisableMountpoint.Value)
            {
                BoardctlRomdisk = this.Config<bool>("BOARDCTL_ROMDISK")
                    .Prompt("Enable application space creation of ROM disks")
                    .Default(false)
                    .Help("Enables support for the BOARDIOC_MKRD boardctl() command.");
            }

            if (Symbols.LibcExecfuncs.Value)
            {
                BoardctlAppSymtab = this.Config<bool>("BOARDCTL_APP_SYMTAB")
                    .Prompt("Enable application symbol table interfaces")
                    .Default(false)
                    .Help("Enables support for the BOARDIOC_APP_SYMTAB boardctl() command.");
            }

            if (Symbols.Module.Value)
            {
                BoardctlOsSymtab = this.Config<bool>("BOARDCTL_OS_SYMTAB")
                    .Prompt("Enable kernel module symbol table interfaces")
                    .Default(false)
                    .Help("Enables support for the BOARDIOC_OS_SYMTAB boardctl() command.");
            }

            if (Symbols.Usbdev.Value)
            {
                BoardctlUsbdevctrl = this.Config<bool>("BOARDCTL_USBDEVCTRL")
                    .Prompt("Enable USB device controls")
                    .Default(false)
                    .Help("Enables support for the BOARDIOC_USBDEV_CONTROL boardctl() command.");
            }

            BoardctlSpinlock = this.Config<bool>("BOARDCTL_SPINLOCK")
                .Prompt("spinlock specific operation")
                .Default(false)
                .Help("Enables support for the BOARDIOC_SPINLOCK boardctl() command.");

            if (Symbols.Smp.Value)
            {
                BoardctlIrqAffinity = this.Config<bool>("BOARDCTL_IRQ_AFFINITY")
                    .Prompt("Set an IRQ affinity to CPUs by software")
                    .Default(false)
                    .Help("Enables support for Set an IRQ affinity to CPUs by software.");
            }

            BoardctlStartCpu = this.Config<bool>("BOARDCTL_START_CPU")
                .Prompt("Start slave cpu")
                .Default(false)
                .Help("Enables support for the BOARDIOC_START_CPU boardctl() command.\nArchitecture specific logic must provide the board_start_cpu()\ninterface.");

            BoardctlMacaddr = this.Config<bool>("BOARDCTL_MACADDR")
                .Prompt("Get network MAC address")
                .Default(false)
                .Help("Enables support for the BOARDIOC_MACADDR boardctl() command.\nArchitecture specific logic must provide the board_macaddr()\ninterface.");

            BoardctlIoctl = this.Config<bool>("BOARDCTL_IOCTL")
                .Prompt("Board-specific boardctl() commands")
                .Default(false)
                .Help("Enables support for board-specific boardctl() commands.\nArchitecture specific logic must provide board_ioctl() interface.");
        }

        BoardUsbdevSerialstr = this.Config<bool>("BOARD_USBDEV_SERIALSTR")
            .Prompt("Board-specific usbdev serial string")
            .Default(false)
            .Help("Use board unique serial number to iSerialNumber in the device descriptor.");

        BoardUsbdevPidvid = this.Config<bool>("BOARD_USBDEV_PIDVID")
            .Prompt("Board-specific usbdev pid/vid")
            .Default(false)
            .Help("Use board unique pid/vid.");

        BoardMemoryRange = this.Config<string>("BOARD_MEMORY_RANGE")
            .Prompt("Board memory range")
            .Default("")
            .Help("Memory range of board. format: <start>,<end>,<flags>,....\nstart: start address of memory range\nend: end address of memory range\nflags: Executable 0x1, Writable 0x2, Readable 0x4\nexample:{0x1000,0x2000,0x4},{0x2000,0x3000,0x6},{0x3000,0x4000,0x7} ... {0x0,0x0,0x0}");

        if (Symbols.EtcRomfs.Value)
        {
            BoardEtcRomfsPasswdEnable = this.Config<bool>("BOARD_ETC_ROMFS_PASSWD_ENABLE")
                .Prompt("Auto-generate /etc/passwd at build time")
                .Default(false)
                .Help("Generate the /etc/passwd file at build time from a user-supplied\npassword.  This avoids shipping a hard-coded default password\n(CWE-798).  When enabled, the build will fail if no password\nis configured, forcing each build to set its own credentials.\n\nThe password is hashed at build time by the host tool\ntools/mkpasswd (compiled from tools/mkpasswd.c) using the Tiny\nEncryption Algorithm (TEA) \u2014 the same algorithm used at runtime\nin libs/libc/misc/lib_tea_encrypt.c.  The plaintext password is\nnever stored in the firmware image.\n\nSee Documentation/components/passwd_autogen.rst for details.");
        }

        if (BoardEtcRomfsPasswdEnable.Value)
        {
            BoardEtcRomfsPasswdUser = this.Config<string>("BOARD_ETC_ROMFS_PASSWD_USER")
                .Prompt("Admin username")
                .Default("root")
                .Help("The username for the auto-generated /etc/passwd entry.");

            BoardEtcRomfsPasswdPassword = this.Config<string>("BOARD_ETC_ROMFS_PASSWD_PASSWORD")
                .Prompt("Admin password (required)")
                .Default("Administrator")
                .Help("The plaintext password for the auto-generated /etc/passwd entry.\nThis value is hashed with TEA at build time; the plaintext is NOT\nstored in the firmware image.  The build will fail if this is left\nempty or shorter than 8 characters.  Set this via\n'make menuconfig'.");

            BoardEtcRomfsPasswdUid = this.Config<int>("BOARD_ETC_ROMFS_PASSWD_UID")
                .Prompt("Admin user ID")
                .Default(0);

            BoardEtcRomfsPasswdGid = this.Config<int>("BOARD_ETC_ROMFS_PASSWD_GID")
                .Prompt("Admin group ID")
                .Default(0);

            BoardEtcRomfsPasswdHome = this.Config<string>("BOARD_ETC_ROMFS_PASSWD_HOME")
                .Prompt("Admin home directory")
                .Default("/");
        }
    }
}

internal sealed class BoardsCustomBoardConfigurationMenu : Menu
{
    public Config<string> ArchBoardCustomName { get; private set; } = null!;
    public Config<bool> BoardCustomLeds { get; private set; } = null!;
    public Config<bool> BoardCustomButtons { get; private set; } = null!;
    public Config<bool> BoardCustomIrqbuttons { get; private set; } = null!;
    public Config<bool> BoardCustomInterrupt { get; private set; } = null!;

    internal BoardsCustomBoardConfigurationMenu() : base("Custom Board Configuration")
    {
        ArchBoardCustomName = this.Config<string>("ARCH_BOARD_CUSTOM_NAME")
            .Prompt("Custom board name")
            .Default("")
            .Help("This is a name for the board.  It is not used except to return the\ninformation via the NSH uname command.");

        BoardCustomLeds = this.Config<bool>("BOARD_CUSTOM_LEDS")
            .Prompt("Custom board LEDs")
            .Default(false);
        if (Symbols.BoardCustomLeds.Value)
        {
            Symbols.ArchHaveLeds.Value = true;
        }

        BoardCustomButtons = this.Config<bool>("BOARD_CUSTOM_BUTTONS")
            .Prompt("Custom board buttons")
            .Default(false);
        if (Symbols.BoardCustomButtons.Value)
        {
            Symbols.ArchHaveButtons.Value = true;
            Symbols.ArchButtons.Value = true;
        }

        if (BoardCustomButtons.Value)
        {
            BoardCustomIrqbuttons = this.Config<bool>("BOARD_CUSTOM_IRQBUTTONS")
                .Prompt("Custom Board IRQ buttons")
                .Default(false);
            if (Symbols.BoardCustomIrqbuttons.Value)
            {
                Symbols.ArchHaveIrqbuttons.Value = true;
                Symbols.ArchIrqbuttons.Value = true;
            }
        }

        if (Symbols.Netdevices.Value)
        {
            BoardCustomInterrupt = this.Config<bool>("BOARD_CUSTOM_INTERRUPT")
                .Prompt("Custom board PHY interrupts")
                .Default(false);
            if (Symbols.BoardCustomInterrupt.Value)
            {
                Symbols.ArchPhyInterrupt.Value = true;
            }
        }
    }
}
