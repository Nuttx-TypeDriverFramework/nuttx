using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Shenzhou;

internal sealed class ShenzhouMenu : Menu
{
    public ShenzhouLcdControllerSelectionMenu LcdControllerSelection { get; private set; } = null!;

    internal ShenzhouMenu()
    {
        if (Symbols.ArchBoardShenzhou.Value)
        {
            if (Symbols.Lcd.Value)
            {
                LcdControllerSelection = this.Add(new ShenzhouLcdControllerSelectionMenu());
            }
        }
    }
}

internal sealed class ShenzhouLcdControllerSelectionMenu : Menu
{
    public Config<bool> Stm32Ili1505Disable { get; private set; } = null!;
    public Config<bool> Stm32Ili9300Disable { get; private set; } = null!;
    public Config<bool> Stm32Ili9320Disable { get; private set; } = null!;
    public Config<bool> Stm32Ili9321Disable { get; private set; } = null!;
    public Config<bool> Stm32Ili9325Disable { get; private set; } = null!;
    public Config<bool> Stm32Ili9328Disable { get; private set; } = null!;
    public Config<bool> Stm32Ili9331Disable { get; private set; } = null!;
    public Config<bool> Stm32Ili9919Disable { get; private set; } = null!;

    internal ShenzhouLcdControllerSelectionMenu() : base("LCD Controller Selection")
    {
        this.Comment("Disable Unused LCD Controllers");

        Stm32Ili1505Disable = this.Config<bool>("STM32_ILI1505_DISABLE")
            .Prompt("Disable ILI1505")
            .Default(false)
            .Help("This may be defined to disable support for the ILI1505 LCD controller\nYou might want to eliminate unused LCD controller support in order to\nreduce the FLASH footprint.");

        Stm32Ili9300Disable = this.Config<bool>("STM32_ILI9300_DISABLE")
            .Prompt("Disable ILI9300")
            .Default(false)
            .Help("This may be defined to disable support for the ILI9300 LCD controller\nYou might want to eliminate unused LCD controller support in order to\nreduce the FLASH footprint.");

        Stm32Ili9320Disable = this.Config<bool>("STM32_ILI9320_DISABLE")
            .Prompt("Disable ILI9320")
            .Default(false)
            .Help("This may be defined to disable support for the ILI9320 LCD controller\nYou might want to eliminate unused LCD controller support in order to\nreduce the FLASH footprint.");

        Stm32Ili9321Disable = this.Config<bool>("STM32_ILI9321_DISABLE")
            .Prompt("Disable ILI9321")
            .Default(false)
            .Help("This may be defined to disable support for the ILI9321 LCD controller\nYou might want to eliminate unused LCD controller support in order to\nreduce the FLASH footprint.");

        Stm32Ili9325Disable = this.Config<bool>("STM32_ILI9325_DISABLE")
            .Prompt("Disable ILI9325")
            .Default(false)
            .Help("This may be defined to disable support for the ILI9325 LCD controller\nYou might want to eliminate unused LCD controller support in order to\nreduce the FLASH footprint.");

        Stm32Ili9328Disable = this.Config<bool>("STM32_ILI9328_DISABLE")
            .Prompt("Disable ILI9328")
            .Default(false)
            .Help("This may be defined to disable support for the ILI9328 LCD controller\nYou might want to eliminate unused LCD controller support in order to\nreduce the FLASH footprint.");

        Stm32Ili9331Disable = this.Config<bool>("STM32_ILI9331_DISABLE")
            .Prompt("Disable ILI9331")
            .Default(false)
            .Help("This may be defined to disable support for the ILI9331 LCD controller\nYou might want to eliminate unused LCD controller support in order to\nreduce the FLASH footprint.");

        Stm32Ili9919Disable = this.Config<bool>("STM32_ILI9919_DISABLE")
            .Prompt("Disable ILI9919")
            .Default(false)
            .Help("This may be defined to disable support for the ILI9919 LCD controller\nYou might want to eliminate unused LCD controller support in order to\nreduce the FLASH footprint.");
    }
}
