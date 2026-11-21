using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.NucleoF446re;

internal sealed class NucleoF446reMenu : Menu
{
    public Config<int> NucleoF446reQetimer { get; private set; } = null!;
    public Config<bool> NucleoF446reQetimerTim2Ihm08m1Map { get; private set; } = null!;
    public Config<bool> NucleoF446reAjoyMinbuttons { get; private set; } = null!;
    public Config<bool> Stm32Romfs { get; private set; } = null!;
    public Config<int> Stm32RomfsDevMinor { get; private set; } = null!;
    public Config<string> Stm32RomfsMountpoint { get; private set; } = null!;
    public Config<string> Stm32RomfsImagefile { get; private set; } = null!;

    internal NucleoF446reMenu()
    {
        if (Symbols.ArchBoardNucleoF446re.Value)
        {
            if (Symbols.SensorsQencoder.Value)
            {
                NucleoF446reQetimer = this.Config<int>("NUCLEO_F446RE_QETIMER")
                    .Prompt("Timer to use with QE encoder")
                    .Default(3);

                if (Symbols.Stm32Tim2Qe.Value)
                {
                    NucleoF446reQetimerTim2Ihm08m1Map = this.Config<bool>("NUCLEO_F446RE_QETIMER_TIM2_IHM08M1_MAP")
                        .Prompt("Use TIM2 QE pins to match IHM08M1 board pins")
                        .Default(false);
                }
            }

            if (Symbols.InputAjoystick.Value)
            {
                NucleoF446reAjoyMinbuttons = this.Config<bool>("NUCLEO_F446RE_AJOY_MINBUTTONS")
                    .Prompt("Minimal Joystick Buttons")
                    .Default(static () => Symbols.Stm32Usart1.Value)
                    .Help("The Itead Joystick shield supports analog X/Y position and up to 5\nbuttons.  Some of these buttons may conflict with other resources\n(Button F, for example, conflicts with the default USART1 pin usage).\nSelecting this option will return the number of buttons to the\nminimal set:  SELECT (joystick down), FIRE (BUTTON B), and JUMP\n(BUTTON A).");
            }

            if (Symbols.FsRomfs.Value)
            {
                Stm32Romfs = this.Config<bool>("STM32_ROMFS")
                    .Prompt("Automount baked-in ROMFS image")
                    .Default(false)
                    .Help("Select STM32_ROMFS_IMAGEFILE, STM32_ROMFS_DEV_MINOR, STM32_ROMFS_MOUNTPOINT");
            }

            if (Stm32Romfs.Value)
            {
                Stm32RomfsDevMinor = this.Config<int>("STM32_ROMFS_DEV_MINOR")
                    .Prompt("Minor for the block device backing the data")
                    .Default(64);
            }

            if (Stm32Romfs.Value)
            {
                Stm32RomfsMountpoint = this.Config<string>("STM32_ROMFS_MOUNTPOINT")
                    .Prompt("Mountpoint of the custom romfs image")
                    .Default("/rom");
            }

            if (Stm32Romfs.Value)
            {
                Stm32RomfsImagefile = this.Config<string>("STM32_ROMFS_IMAGEFILE")
                    .Prompt("ROMFS image file to include into build")
                    .Default("../../../rom.img");
            }
        }
    }
}
