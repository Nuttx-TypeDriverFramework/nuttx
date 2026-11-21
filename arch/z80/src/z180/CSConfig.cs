using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Z80.Src.Z180;

internal sealed class Z180Menu : Menu
{
    public enum Z180ChipSelection { Z8018006vsg, Z8018010vsg, Z8018008vsg, Z8018010fsg, Z8018008veg, Z8018006veg, Z8018006psg, Z8018008fsg, Z8018010psg, Z8018006peg, Z8018010veg, Z8018010peg, Z8018008psg, Z8018006fsg, Z8018000xso, Z8018010feg, Z8018000wso, Z8018008peg, Z8018110feg, Z8018233fsg, Z8018220aeg, Z8018216fsg, Z8018216asg, Z8018233asg, Z8019520fsg, Z8019533fsg, Z8l18020vsg, Z8l18020fsg, Z8l18020psg, Z8l18220asg, Z8l18220fsg, Z8l18220aeg, Z8s18020vsg, Z8s18020vsg1960, Z8s18033vsg, Z8s18010fsg, Z8s18010veg, Z8s18020veg, Z8s18010vsg, Z8s18020psg, Z8s18033fsg, Z8s18033feg, Z8s18020fsg, Z8s18033veg, Z8s18010psg, Z8s18020feg, Z8s18010peg, Z8s18010feg }
    public enum ToolchainSelection { Sdcc }
    public enum SerialConsole { Z180Uart0SerialConsole, Z180Uart1SerialConsole, Z180SccSerialConsole, Z180EsccaSerialConsole, Z180EsccbSerialConsole, Z810NoSerialConsole }
    public Config<bool> ArchChipZ80180 { get; private set; } = null!;
    public Config<bool> ArchChipZ80181 { get; private set; } = null!;
    public Config<bool> ArchChipZ80182 { get; private set; } = null!;
    public Config<bool> ArchChipZ80195 { get; private set; } = null!;
    public Config<bool> ArchChipZ8l180 { get; private set; } = null!;
    public Config<bool> ArchChipZ8l182 { get; private set; } = null!;
    public Config<bool> ArchChipZ8s180 { get; private set; } = null!;
    public Choice<Z180ChipSelection> SelectedZ180ChipSelection { get; private set; } = null!;
    public Choice<ToolchainSelection> SelectedToolchainSelection { get; private set; } = null!;
    public Config<int> Z180MaxTasks { get; private set; } = null!;
    public Config<Hex> LinkerHomeArea { get; private set; } = null!;
    public Config<Hex> LinkerCodeArea { get; private set; } = null!;
    public Config<Hex> LinkerDataArea { get; private set; } = null!;
    public Config<bool> LinkerRomAt0000 { get; private set; } = null!;
    public Config<Hex> Z180BankareaVirtbase { get; private set; } = null!;
    public Config<Hex> Z180BankareaPhysbase { get; private set; } = null!;
    public Config<Hex> Z180Common1areaVirtbase { get; private set; } = null!;
    public Config<Hex> Z180PhysheapStart { get; private set; } = null!;
    public Config<Hex> Z180PhysheapEnd { get; private set; } = null!;
    public Config<bool> ArchHavehead { get; private set; } = null!;
    public Z180PeripheralSupportMenu PeripheralSupport { get; private set; } = null!;
    public Choice<SerialConsole> SelectedSerialConsole { get; private set; } = null!;
    public Z180Uart0ConfigurationMenu Uart0Configuration { get; private set; } = null!;
    public Z180Uart1ConfigurationMenu Uart1Configuration { get; private set; } = null!;
    public Z180SccConfigurationMenu SccConfiguration { get; private set; } = null!;
    public Z180EsccChannelAConfigurationMenu EsccChannelAConfiguration { get; private set; } = null!;
    public Z180EsccChannelBConfigurationMenu EsccChannelBConfiguration { get; private set; } = null!;

    internal Z180Menu()
    {
        if (Symbols.ArchChipZ180.Value)
        {
            ArchChipZ80180 = this.Config<bool>("ARCH_CHIP_Z80180");

            ArchChipZ80181 = this.Config<bool>("ARCH_CHIP_Z80181");

            ArchChipZ80182 = this.Config<bool>("ARCH_CHIP_Z80182");

            ArchChipZ80195 = this.Config<bool>("ARCH_CHIP_Z80195");

            ArchChipZ8l180 = this.Config<bool>("ARCH_CHIP_Z8L180");

            ArchChipZ8l182 = this.Config<bool>("ARCH_CHIP_Z8L182");

            ArchChipZ8s180 = this.Config<bool>("ARCH_CHIP_Z8S180");

            SelectedZ180ChipSelection = this.Choice<Z180ChipSelection>(choice =>
            {
                choice.Prompt("Z180 Chip Selection");
                choice.Default(Z180ChipSelection.Z8018006vsg);

                choice.Option(Z180ChipSelection.Z8018006vsg, "ARCH_CHIP_Z8018006VSG", "Z8018006VSG")
                    .Help("Z180: 68-pin PLCC Z80180");
                if (choice.Is(Z180ChipSelection.Z8018006vsg))
                {
                    Symbols.ArchChipZ80180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8018010vsg, "ARCH_CHIP_Z8018010VSG", "Z8018010VSG")
                    .Help("Z180: 68-pin PLCC Z80180");
                if (choice.Is(Z180ChipSelection.Z8018010vsg))
                {
                    Symbols.ArchChipZ80180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8018008vsg, "ARCH_CHIP_Z8018008VSG", "Z8018008VSG")
                    .Help("Z180: 68-pin PLCC Z80180");
                if (choice.Is(Z180ChipSelection.Z8018008vsg))
                {
                    Symbols.ArchChipZ80180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8018010fsg, "ARCH_CHIP_Z8018010FSG", "Z8018010FSG")
                    .Help("Z180: 80-pin QFP (11 pins N/C) Z80180");
                if (choice.Is(Z180ChipSelection.Z8018010fsg))
                {
                    Symbols.ArchChipZ80180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8018008veg, "ARCH_CHIP_Z8018008VEG", "Z8018008VEG")
                    .Help("Z180: 68-pin PLCC Z80180");
                if (choice.Is(Z180ChipSelection.Z8018008veg))
                {
                    Symbols.ArchChipZ80180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8018006veg, "ARCH_CHIP_Z8018006VEG", "Z8018006VEG")
                    .Help("Z180: 68-pin PLCC Z80180");
                if (choice.Is(Z180ChipSelection.Z8018006veg))
                {
                    Symbols.ArchChipZ80180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8018006psg, "ARCH_CHIP_Z8018006PSG", "Z8018006PSG")
                    .Help("Z180: 64-pin DIP 6 MHz 5V Z80180");
                if (choice.Is(Z180ChipSelection.Z8018006psg))
                {
                    Symbols.ArchChipZ80180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8018008fsg, "ARCH_CHIP_Z8018008FSG", "Z8018008FSG")
                    .Help("Z180: 80-pin QFP (11 pins N/C) 8MHz 5V Z80180");
                if (choice.Is(Z180ChipSelection.Z8018008fsg))
                {
                    Symbols.ArchChipZ80180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8018010psg, "ARCH_CHIP_Z8018010PSG", "Z8018010PSG")
                    .Help("Z180: 64-pin DIP 10MHz 5V Z80180");
                if (choice.Is(Z180ChipSelection.Z8018010psg))
                {
                    Symbols.ArchChipZ80180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8018006peg, "ARCH_CHIP_Z8018006PEG", "Z8018006PEG")
                    .Help("Z180: 64-pin DIP 6MHz 5V Z80180");
                if (choice.Is(Z180ChipSelection.Z8018006peg))
                {
                    Symbols.ArchChipZ80180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8018010veg, "ARCH_CHIP_Z8018010VEG", "Z8018010VEG")
                    .Help("68-pin PLCC 10MHz 5V Z80180");
                if (choice.Is(Z180ChipSelection.Z8018010veg))
                {
                    Symbols.ArchChipZ80180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8018010peg, "ARCH_CHIP_Z8018010PEG", "Z8018010PEG")
                    .Help("Z180: 64-pin DIP 10MHz 5V Z80180");
                if (choice.Is(Z180ChipSelection.Z8018010peg))
                {
                    Symbols.ArchChipZ80180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8018008psg, "ARCH_CHIP_Z8018008PSG", "Z8018008PSG")
                    .Help("Z180: 64-pin DIP 8MHz 5V Z80180");
                if (choice.Is(Z180ChipSelection.Z8018008psg))
                {
                    Symbols.ArchChipZ80180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8018006fsg, "ARCH_CHIP_Z8018006FSG", "Z8018006FSG")
                    .Help("Z180: 80-pin QFP (11 pins N/C) 6MHz 5V Z80180");
                if (choice.Is(Z180ChipSelection.Z8018006fsg))
                {
                    Symbols.ArchChipZ80180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8018000xso, "ARCH_CHIP_Z8018000XSO", "Z8018000XSO");
                if (choice.Is(Z180ChipSelection.Z8018000xso))
                {
                    Symbols.ArchChipZ80180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8018010feg, "ARCH_CHIP_Z8018010FEG", "Z8018010FEG");
                if (choice.Is(Z180ChipSelection.Z8018010feg))
                {
                    Symbols.ArchChipZ80180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8018000wso, "ARCH_CHIP_Z8018000WSO", "Z8018000WSO");
                if (choice.Is(Z180ChipSelection.Z8018000wso))
                {
                    Symbols.ArchChipZ80180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8018008peg, "ARCH_CHIP_Z8018008PEG", "Z8018008PEG");
                if (choice.Is(Z180ChipSelection.Z8018008peg))
                {
                    Symbols.ArchChipZ80180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8018110feg, "ARCH_CHIP_Z8018110FEG", "Z8018110FEG")
                    .Help("Z180: 100-pin QFP Z80181");
                if (choice.Is(Z180ChipSelection.Z8018110feg))
                {
                    Symbols.ArchChipZ80181.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8018233fsg, "ARCH_CHIP_Z8018233FSG", "Z8018233FSG")
                    .Help("100-pin QFP Z80182");
                if (choice.Is(Z180ChipSelection.Z8018233fsg))
                {
                    Symbols.ArchChipZ80182.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8018220aeg, "ARCH_CHIP_Z8018220AEG", "Z8018220AEG")
                    .Help("Z180: 100-pin LQFP 20MHz 5V Z80182");
                if (choice.Is(Z180ChipSelection.Z8018220aeg))
                {
                    Symbols.ArchChipZ80182.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8018216fsg, "ARCH_CHIP_Z8018216FSG", "Z8018216FSG")
                    .Help("Z180: 100-pin QFP 16MHz 5V Z80182");
                if (choice.Is(Z180ChipSelection.Z8018216fsg))
                {
                    Symbols.ArchChipZ80182.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8018216asg, "ARCH_CHIP_Z8018216ASG", "Z8018216ASG")
                    .Help("Z180: 100-pin LQFP Z80182");
                if (choice.Is(Z180ChipSelection.Z8018216asg))
                {
                    Symbols.ArchChipZ80182.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8018233asg, "ARCH_CHIP_Z8018233ASG", "Z8018233ASG")
                    .Help("Z180: 100-pin LQFP 33MHz 5V Z80182");
                if (choice.Is(Z180ChipSelection.Z8018233asg))
                {
                    Symbols.ArchChipZ80182.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8019520fsg, "ARCH_CHIP_Z8019520FSG", "Z8019520FSG")
                    .Help("Z180: 100-pin QFP 20MHz 5V Z80195");
                if (choice.Is(Z180ChipSelection.Z8019520fsg))
                {
                    Symbols.ArchChipZ80195.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8019533fsg, "ARCH_CHIP_Z8019533FSG", "Z8019533FSG")
                    .Help("Z180: 100-pin QFP 33MHz 5V Z80195");
                if (choice.Is(Z180ChipSelection.Z8019533fsg))
                {
                    Symbols.ArchChipZ80195.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8l18020vsg, "ARCH_CHIP_Z8L18020VSG", "Z8L18020VSG")
                    .Help("Z180: 68-pinn PLCC Z8L180");
                if (choice.Is(Z180ChipSelection.Z8l18020vsg))
                {
                    Symbols.ArchChipZ8l180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8l18020fsg, "ARCH_CHIP_Z8L18020FSG", "Z8L18020FSG")
                    .Help("Z180: 80-pin GFP 20MHz 3.3V Z8L180");
                if (choice.Is(Z180ChipSelection.Z8l18020fsg))
                {
                    Symbols.ArchChipZ8l180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8l18020psg, "ARCH_CHIP_Z8L18020PSG", "Z8L18020PSG");
                if (choice.Is(Z180ChipSelection.Z8l18020psg))
                {
                    Symbols.ArchChipZ8l180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8l18220asg, "ARCH_CHIP_Z8L18220ASG", "Z8L18220ASG")
                    .Help("Z180: 100-pin LQFP Z8L182");
                if (choice.Is(Z180ChipSelection.Z8l18220asg))
                {
                    Symbols.ArchChipZ8l182.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8l18220fsg, "ARCH_CHIP_Z8L18220FSG", "Z8L18220FSG")
                    .Help("100-pin QFP 20MHz 3.3V Z8L182");
                if (choice.Is(Z180ChipSelection.Z8l18220fsg))
                {
                    Symbols.ArchChipZ8l182.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8l18220aeg, "ARCH_CHIP_Z8L18220AEG", "Z8L18220AEG");
                if (choice.Is(Z180ChipSelection.Z8l18220aeg))
                {
                    Symbols.ArchChipZ8l182.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8s18020vsg, "ARCH_CHIP_Z8S18020VSG", "Z8S18020VSG")
                    .Help("Z180: 68-pin PLCC Z8S180");
                if (choice.Is(Z180ChipSelection.Z8s18020vsg))
                {
                    Symbols.ArchChipZ8s180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8s18020vsg1960, "ARCH_CHIP_Z8S18020VSG1960", "Z8S18020VSG1960")
                    .Help("Z180: 68-pin PLCC Z8S180");
                if (choice.Is(Z180ChipSelection.Z8s18020vsg1960))
                {
                    Symbols.ArchChipZ8s180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8s18033vsg, "ARCH_CHIP_Z8S18033VSG", "Z8S18033VSG")
                    .Help("Z180: 68-pin PLCC Z8S180");
                if (choice.Is(Z180ChipSelection.Z8s18033vsg))
                {
                    Symbols.ArchChipZ8s180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8s18010fsg, "ARCH_CHIP_Z8S18010FSG", "Z8S18010FSG")
                    .Help("80-pin QFP Z8S180");
                if (choice.Is(Z180ChipSelection.Z8s18010fsg))
                {
                    Symbols.ArchChipZ8s180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8s18010veg, "ARCH_CHIP_Z8S18010VEG", "Z8S18010VEG")
                    .Help("Z180: 68-pin PLCC Z8S180");
                if (choice.Is(Z180ChipSelection.Z8s18010veg))
                {
                    Symbols.ArchChipZ8s180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8s18020veg, "ARCH_CHIP_Z8S18020VEG", "Z8S18020VEG")
                    .Help("Z180: 68-pin PLCC Z8S180");
                if (choice.Is(Z180ChipSelection.Z8s18020veg))
                {
                    Symbols.ArchChipZ8s180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8s18010vsg, "ARCH_CHIP_Z8S18010VSG", "Z8S18010VSG")
                    .Help("Z180: 68-pin PLCC Z8S180");
                if (choice.Is(Z180ChipSelection.Z8s18010vsg))
                {
                    Symbols.ArchChipZ8s180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8s18020psg, "ARCH_CHIP_Z8S18020PSG", "Z8S18020PSG")
                    .Help("64-pin DIP 10Mhz 5V Z8S180");
                if (choice.Is(Z180ChipSelection.Z8s18020psg))
                {
                    Symbols.ArchChipZ8s180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8s18033fsg, "ARCH_CHIP_Z8S18033FSG", "Z8S18033FSG")
                    .Help("Z180: 80-pin QFP 33MHz 5V Z8S180");
                if (choice.Is(Z180ChipSelection.Z8s18033fsg))
                {
                    Symbols.ArchChipZ8s180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8s18033feg, "ARCH_CHIP_Z8S18033FEG", "Z8S18033FEG")
                    .Help("Z180: 80-pin QFP 33MHz 5V Z8S180");
                if (choice.Is(Z180ChipSelection.Z8s18033feg))
                {
                    Symbols.ArchChipZ8s180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8s18020fsg, "ARCH_CHIP_Z8S18020FSG", "Z8S18020FSG")
                    .Help("Z180: 80-pin QFP 20MHz 5V Z8S180");
                if (choice.Is(Z180ChipSelection.Z8s18020fsg))
                {
                    Symbols.ArchChipZ8s180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8s18033veg, "ARCH_CHIP_Z8S18033VEG", "Z8S18033VEG")
                    .Help("Z180: 68-pin PLCC 33MHz 5V Z8S180");
                if (choice.Is(Z180ChipSelection.Z8s18033veg))
                {
                    Symbols.ArchChipZ8s180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8s18010psg, "ARCH_CHIP_Z8S18010PSG", "Z8S18010PSG")
                    .Help("Z180: 64-pin DIP 10MHz 5V Z8S180");
                if (choice.Is(Z180ChipSelection.Z8s18010psg))
                {
                    Symbols.ArchChipZ8s180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8s18020feg, "ARCH_CHIP_Z8S18020FEG", "Z8S18020FEG");
                if (choice.Is(Z180ChipSelection.Z8s18020feg))
                {
                    Symbols.ArchChipZ8s180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8s18010peg, "ARCH_CHIP_Z8S18010PEG", "Z8S18010PEG");
                if (choice.Is(Z180ChipSelection.Z8s18010peg))
                {
                    Symbols.ArchChipZ8s180.Value = true;
                }

                choice.Option(Z180ChipSelection.Z8s18010feg, "ARCH_CHIP_Z8S18010FEG", "Z8S18010FEG");
                if (choice.Is(Z180ChipSelection.Z8s18010feg))
                {
                    Symbols.ArchChipZ8s180.Value = true;
                }
            });

            SelectedToolchainSelection = this.Choice<ToolchainSelection>(choice =>
            {
                choice.Prompt("Toolchain Selection");
                choice.Default(ToolchainSelection.Sdcc);

                choice.Option(ToolchainSelection.Sdcc, "Z180_TOOLCHAIN_SDCC", "Win32, SDCC for Linux, macOS, or Cygwin");
            });

            Z180MaxTasks = this.Config<int>("Z180_MAX_TASKS")
                .Prompt("Max number of tasks for arch chip z180")
                .Default(8)
                .Help("The maximum number of simultaneously active tasks. This value must be\na power of two.");

            LinkerHomeArea = this.Config<Hex>("LINKER_HOME_AREA")
                .Prompt("Physical start of _HOME area")
                .Default(static () => RuleValue.From("0x0000"))
                .Help("Physical address of the start of the linker HOME area.  Default: 0x0000");

            LinkerCodeArea = this.Config<Hex>("LINKER_CODE_AREA")
                .Prompt("Physical start of _CODE area")
                .Default(static () => RuleValue.From("0x0200"))
                .Help("Physical address of the start of the linker _CODE area.  Default: 0x0200");

            LinkerDataArea = this.Config<Hex>("LINKER_DATA_AREA")
                .Prompt("Physical start of _DATA area")
                .Default(static () => RuleValue.From("0x8000"))
                .Help("Physical address of the start of the linker _DATA area.  Default: 0x8000");

            LinkerRomAt0000 = this.Config<bool>("LINKER_ROM_AT_0000")
                .Prompt("ROM at Physical 0x0000")
                .Default(false)
                .Help("Some architectures may have ROM located at physical address zero.  In this\ncase, a special version of the \"head\" file must be used.");

            Z180BankareaVirtbase = this.Config<Hex>("Z180_BANKAREA_VIRTBASE")
                .Prompt("Virtual Start of Bank Area")
                .Default(static () => RuleValue.From("0x8000"))
                .Help("This setting provides the virtual address of the start of the Bank Area.\nNOTE that 0x0000 <= Z180_BANKAREA_BASE <= Z180_COMMONAREA_BASE is required!\nDefault: 0x8000\n\nNuttX Memory Organization:\n\nCommon Area 0:  This area holds the common NuttX code that is\ndirectly call-able from all application threads.  Common Area\nalways starts at virtual address 0x0000 and extends to the\nBank Area\n\nBase Area: This area holds the common NuttX data (including the\nshare-able heap) that is accessible from all applications and\nextends to Common Area 1.\n\nNOTE:  That is execution from RAM, the common NuttX code and\ndata may be contiguous and lie in the same region (either\nCommon Area 0 or the Bank Area).  The two regions above would\napply in a ROM'ed system, where Common Area 1 is ROM and the\nBase Area is RAM.\n\nCommon Area 1:  This area holds the code and data that is unique\nto a particular task.  his area extends to the end of the virtual\naddress space.  All tasks share the same virtual Common Area 2\nvirtual address (but each has a unique mapping to different,\nunderlying physical addresses).");

            Z180BankareaPhysbase = this.Config<Hex>("Z180_BANKAREA_PHYSBASE")
                .Prompt("Physical Start of Bank Area")
                .Default(static () => RuleValue.From("0x08000"))
                .Help("This setting provides the physical address of the start of the Bank Area.\nDefault: 0x08000");

            Z180Common1areaVirtbase = this.Config<Hex>("Z180_COMMON1AREA_VIRTBASE")
                .Prompt("Virtual Start of Common Area 1")
                .Default(static () => RuleValue.From("0xc000"))
                .Help("This setting provides the virtual address of the start of the Common\nArea 1. NOTE that 0x0000 <= Z180_BANKAREA_BASE <= Z180_COMMONAREA_BASE\nis required! Default: 0xc000\n\nNuttX Memory Organization:\n\nCommon Area 0:  This area holds the common NuttX code that is\ndirectly call-able from all application threads.  Common Area\nalways starts at virtual address 0x0000 and extends to the\nBank Area\n\nBase Area: This area holds the common NuttX data (including the\nshare-able heap) that is accessible from all applications and\nextends to Common Area 1.\n\nNOTE:  That is execution from RAM, the common NuttX code and\ndata may be contiguous and lie in the same region (either\nCommon Area 0 or the Bank Area).  The two regions above would\napply in a ROM'ed system, where Common Area 1 is ROM and the\nBase Area is RAM.\n\nCommon Area 1:  This area holds the code and data that is unique\nto a particular task.  his area extends to the end of the virtual\naddress space.  All tasks share the same virtual Common Area 2\nvirtual address (but each has a unique mapping to different,\nunderlying physical addresses).");

            Z180PhysheapStart = this.Config<Hex>("Z180_PHYSHEAP_START")
                .Prompt("Physical Start of Free Memory")
                .Default(static () => RuleValue.From("0x0c000"))
                .Help("This setting provides the physical address of the start of free physical\nmemory that will be used to allocate memory for tasks (Common Area 1).\nDefault: 0x0c000");

            Z180PhysheapEnd = this.Config<Hex>("Z180_PHYSHEAP_END")
                .Prompt("Physical End(+1) of Free Memory")
                .Default(static () => RuleValue.From("0x100000"))
                .Help("This setting provides the physical address of the end(+1) of free physical\nmemory that will be used to allocate memory for tasks (Common Area 1).\nDefault: 0x100000");

            ArchHavehead = this.Config<bool>("ARCH_HAVEHEAD")
                .Prompt("Board-specific Head File")
                .Default(false)
                .Help("Use a board-specific version of the \"head\" file in the\nboards/z80/z180/<board>/src directory");

            PeripheralSupport = this.Add(new Z180PeripheralSupportMenu());

            if (Symbols.DevConsole.Value)
            {
                SelectedSerialConsole = this.Choice<SerialConsole>(choice =>
                {
                    choice.Prompt("Serial console");
                    choice.Default(SerialConsole.Z180Uart0SerialConsole);

                    if (Symbols.Z180Uart0.Value)
                    {
                        choice.Option(SerialConsole.Z180Uart0SerialConsole, "Z180_UART0_SERIAL_CONSOLE", "UART0");
                    }

                    if (Symbols.Z180Uart1.Value)
                    {
                        choice.Option(SerialConsole.Z180Uart1SerialConsole, "Z180_UART1_SERIAL_CONSOLE", "UART1");
                    }

                    if (Symbols.Z180Scc.Value)
                    {
                        choice.Option(SerialConsole.Z180SccSerialConsole, "Z180_SCC_SERIAL_CONSOLE", "SCC");
                    }

                    if (Symbols.Z180Escca.Value)
                    {
                        choice.Option(SerialConsole.Z180EsccaSerialConsole, "Z180_ESCCA_SERIAL_CONSOLE", "ESCC Channel A");
                    }

                    if (Symbols.Z180Esccb.Value)
                    {
                        choice.Option(SerialConsole.Z180EsccbSerialConsole, "Z180_ESCCB_SERIAL_CONSOLE", "ESCC Channel B");
                    }

                    choice.Option(SerialConsole.Z810NoSerialConsole, "Z810_NO_SERIAL_CONSOLE", "No serial console");
                });
            }

            if (Symbols.Z180Uart0.Value)
            {
                Uart0Configuration = this.Add(new Z180Uart0ConfigurationMenu());
            }

            if (Symbols.Z180Uart1.Value)
            {
                Uart1Configuration = this.Add(new Z180Uart1ConfigurationMenu());
            }

            if (Symbols.Z180Scc.Value)
            {
                SccConfiguration = this.Add(new Z180SccConfigurationMenu());
            }

            if (Symbols.Z180Escca.Value)
            {
                EsccChannelAConfiguration = this.Add(new Z180EsccChannelAConfigurationMenu());
            }

            if (Symbols.Z180Esccb.Value)
            {
                EsccChannelBConfiguration = this.Add(new Z180EsccChannelBConfigurationMenu());
            }
        }
    }
}

internal sealed class Z180PeripheralSupportMenu : Menu
{
    public Config<bool> Z180Uart0 { get; private set; } = null!;
    public Config<bool> Z180Uart1 { get; private set; } = null!;
    public Config<bool> Z180Scc { get; private set; } = null!;
    public Config<bool> Z180Escca { get; private set; } = null!;
    public Config<bool> Z180Esccb { get; private set; } = null!;
    public Config<bool> Z180Prt1 { get; private set; } = null!;
    public Config<bool> Z180Porta { get; private set; } = null!;
    public Config<bool> Z180Portb { get; private set; } = null!;
    public Config<bool> Z180Portc { get; private set; } = null!;
    public Config<bool> Z180Ctc { get; private set; } = null!;
    public Config<bool> Z180Mimic { get; private set; } = null!;

    internal Z180PeripheralSupportMenu() : base("Z180 Peripheral Support")
    {
        Z180Uart0 = this.Config<bool>("Z180_UART0")
            .Prompt("UART0")
            .Default(false)
            .Help("Select to enable a serial port on UART0.  On the Z8x182, bits 0-4 of\nport B will not be available if ASCI channel 0 is selected.");

        Z180Uart1 = this.Config<bool>("Z180_UART1")
            .Prompt("UART1")
            .Default(false)
            .Help("Select to enable a serial port on UART1.  On the Z8x182, bits 5-7 of\nport B will not be available if ASCI channel 0 is selected.");

        if (Symbols.ArchChipZ80181.Raw | Symbols.ArchChipZ8l181.Raw)
        {
            Z180Scc = this.Config<bool>("Z180_SCC")
                .Prompt("SCC")
                .Default(false)
                .Help("Select to enable a serial port on the SCC");
        }

        if (Symbols.ArchChipZ80182.Value || Symbols.ArchChipZ8l182.Value)
        {
            Z180Escca = this.Config<bool>("Z180_ESCCA")
                .Prompt("ESCC Channel A")
                .Default(false)
                .Help("Select to enable a serial port on ESCC Channel A.  Not available\nif port C is selected.");
        }

        if ((Symbols.ArchChipZ80182.Value || Symbols.ArchChipZ8l182.Value) && !Symbols.Z180Mimic.Value)
        {
            Z180Esccb = this.Config<bool>("Z180_ESCCB")
                .Prompt("ESCC Channel B")
                .Default(false)
                .Help("Select to enable a serial port on ESCC Channel B");
        }

        Z180Prt1 = this.Config<bool>("Z180_PRT1")
            .Prompt("Timer 1")
            .Default(false)
            .Help("Select to enable a Programmable Reload Timer 1 (PRT1, PRT0 is used\nby NuttX as the system timer)");

        if ((Symbols.ArchChipZ80181.Raw | Symbols.ArchChipZ8l181.Raw | Symbols.ArchChipZ80182.Raw | Symbols.ArchChipZ8l182.Raw) & (RuleValue)(!Symbols.Z180Ctc.Value))
        {
            Z180Porta = this.Config<bool>("Z180_PORTA")
                .Prompt("PORT A")
                .Default(false)
                .Help("Select to enable a Port A (called PIA1 on the Z8x181)");
        }

        if (Symbols.ArchChipZ80181.Raw | Symbols.ArchChipZ8l181.Raw | Symbols.ArchChipZ80182.Raw | Symbols.ArchChipZ8l182.Raw)
        {
            Z180Portb = this.Config<bool>("Z180_PORTB")
                .Prompt("PORT B")
                .Default(false)
                .Help("Select to enable a Port B (called PIA2 on the Z8x181).  On the Z8x182,\nBits 5-7 will not be available if ASCI channel 1 is used; Bits 0-4 will\nnot be available if ASCI channel 0 is used.");
        }

        if ((Symbols.ArchChipZ80182.Value || Symbols.ArchChipZ8l182.Value) && !Z180Escca.Value)
        {
            Z180Portc = this.Config<bool>("Z180_PORTC")
                .Prompt("PORT C")
                .Default(false)
                .Help("Select to enable a Port C.  Not available if ESCC channel A is selected.");
        }

        if (Symbols.ArchChipZ80181.Raw | Symbols.ArchChipZ8l181.Raw)
        {
            Z180Ctc = this.Config<bool>("Z180_CTC")
                .Prompt("CTC")
                .Default(false)
                .Help("Select to enable the Counter/Timer (CTC)");
        }

        if (Symbols.ArchChipZ80182.Value || Symbols.ArchChipZ8l182.Value)
        {
            Z180Mimic = this.Config<bool>("Z180_MIMIC")
                .Prompt("16550 MIMIC")
                .Default(false)
                .Help("Select to enable the 16550 MIMIC");
        }
    }
}

internal sealed class Z180Uart0ConfigurationMenu : Menu
{
    public Config<int> Z180Uart0Rxbufsize { get; private set; } = null!;
    public Config<int> Z180Uart0Txbufsize { get; private set; } = null!;
    public Config<int> Z180Uart0Baud { get; private set; } = null!;
    public Config<int> Z180Uart0Bits { get; private set; } = null!;
    public Config<int> Z180Uart0Parity { get; private set; } = null!;
    public Config<int> Z180Uart02stop { get; private set; } = null!;

    internal Z180Uart0ConfigurationMenu() : base("UART0 Configuration")
    {
        Z180Uart0Rxbufsize = this.Config<int>("Z180_UART0_RXBUFSIZE")
            .Prompt("Receive Buffer Size")
            .Default(64)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Z180Uart0Txbufsize = this.Config<int>("Z180_UART0_TXBUFSIZE")
            .Prompt("Transmit Buffer Size")
            .Default(64)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Z180Uart0Baud = this.Config<int>("Z180_UART0_BAUD")
            .Prompt("Baud Rate")
            .Default(9600)
            .Help("The configured BAUD of the SCC.");

        Z180Uart0Bits = this.Config<int>("Z180_UART0_BITS")
            .Prompt("Character Size")
            .Default(8)
            .Help("The number of bits in one character.  Must be either 5, 6, 7, or 8.");

        Z180Uart0Parity = this.Config<int>("Z180_UART0_PARITY")
            .Prompt("Parity Setting")
            .Default(0)
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Z180Uart02stop = this.Config<int>("Z180_UART0_2STOP")
            .Prompt("use 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");
    }
}

internal sealed class Z180Uart1ConfigurationMenu : Menu
{
    public Config<int> Z180Uart1Rxbufsize { get; private set; } = null!;
    public Config<int> Z180Uart1Txbufsize { get; private set; } = null!;
    public Config<int> Z180Uart1Baud { get; private set; } = null!;
    public Config<int> Z180Uart1Bits { get; private set; } = null!;
    public Config<int> Z180Uart1Parity { get; private set; } = null!;
    public Config<int> Z180Uart12stop { get; private set; } = null!;

    internal Z180Uart1ConfigurationMenu() : base("UART1 Configuration")
    {
        Z180Uart1Rxbufsize = this.Config<int>("Z180_UART1_RXBUFSIZE")
            .Prompt("Receive Buffer Size")
            .Default(64)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Z180Uart1Txbufsize = this.Config<int>("Z180_UART1_TXBUFSIZE")
            .Prompt("Transmit Buffer Size")
            .Default(64)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Z180Uart1Baud = this.Config<int>("Z180_UART1_BAUD")
            .Prompt("Baud Rate")
            .Default(9600)
            .Help("The configured BAUD of the SCC.");

        Z180Uart1Bits = this.Config<int>("Z180_UART1_BITS")
            .Prompt("Character Size")
            .Default(8)
            .Help("The number of bits in one character.  Must be either 5, 6, 7, or 8.");

        Z180Uart1Parity = this.Config<int>("Z180_UART1_PARITY")
            .Prompt("Parity Setting")
            .Default(0)
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Z180Uart12stop = this.Config<int>("Z180_UART1_2STOP")
            .Prompt("use 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");
    }
}

internal sealed class Z180SccConfigurationMenu : Menu
{
    public Config<int> Z180SccRxbufsize { get; private set; } = null!;
    public Config<int> Z180SccTxbufsize { get; private set; } = null!;
    public Config<int> Z180SccBaud { get; private set; } = null!;
    public Config<int> Z180SccBits { get; private set; } = null!;
    public Config<int> Z180SccParity { get; private set; } = null!;
    public Config<int> Z180Scc2stop { get; private set; } = null!;

    internal Z180SccConfigurationMenu() : base("SCC Configuration")
    {
        Z180SccRxbufsize = this.Config<int>("Z180_SCC_RXBUFSIZE")
            .Prompt("Receive Buffer Size")
            .Default(64)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Z180SccTxbufsize = this.Config<int>("Z180_SCC_TXBUFSIZE")
            .Prompt("Transmit Buffer Size")
            .Default(64)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Z180SccBaud = this.Config<int>("Z180_SCC_BAUD")
            .Prompt("Baud Rate")
            .Default(9600)
            .Help("The configured BAUD of the SCC.");

        Z180SccBits = this.Config<int>("Z180_SCC_BITS")
            .Prompt("Character Size")
            .Default(8)
            .Help("The number of bits in one character.  Must be either 5, 6, 7, or 8.");

        Z180SccParity = this.Config<int>("Z180_SCC_PARITY")
            .Prompt("Parity Setting")
            .Default(0)
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Z180Scc2stop = this.Config<int>("Z180_SCC_2STOP")
            .Prompt("use 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");
    }
}

internal sealed class Z180EsccChannelAConfigurationMenu : Menu
{
    public Config<int> Z180EsccaRxbufsize { get; private set; } = null!;
    public Config<int> Z180EsccaTxbufsize { get; private set; } = null!;
    public Config<int> Z180EsccaBaud { get; private set; } = null!;
    public Config<int> Z180EsccaBits { get; private set; } = null!;
    public Config<int> Z180EsccaParity { get; private set; } = null!;
    public Config<int> Z180Escca2stop { get; private set; } = null!;

    internal Z180EsccChannelAConfigurationMenu() : base("ESCC Channel A Configuration")
    {
        Z180EsccaRxbufsize = this.Config<int>("Z180_ESCCA_RXBUFSIZE")
            .Prompt("Receive Buffer Size")
            .Default(64)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Z180EsccaTxbufsize = this.Config<int>("Z180_ESCCA_TXBUFSIZE")
            .Prompt("Transmit Buffer Size")
            .Default(64)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Z180EsccaBaud = this.Config<int>("Z180_ESCCA_BAUD")
            .Prompt("Baud Rate")
            .Default(9600)
            .Help("The configured BAUD of the SCC.");

        Z180EsccaBits = this.Config<int>("Z180_ESCCA_BITS")
            .Prompt("Character Size")
            .Default(8)
            .Help("The number of bits in one character.  Must be either 5, 6, 7, or 8.");

        Z180EsccaParity = this.Config<int>("Z180_ESCCA_PARITY")
            .Prompt("Parity Setting")
            .Default(0)
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Z180Escca2stop = this.Config<int>("Z180_ESCCA_2STOP")
            .Prompt("use 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");
    }
}

internal sealed class Z180EsccChannelBConfigurationMenu : Menu
{
    public Config<int> Z180EsccbRxbufsize { get; private set; } = null!;
    public Config<int> Z180EsccbTxbufsize { get; private set; } = null!;
    public Config<int> Z180EsccbBaud { get; private set; } = null!;
    public Config<int> Z180EsccbBits { get; private set; } = null!;
    public Config<int> Z180EsccbParity { get; private set; } = null!;
    public Config<int> Z180Esccb2stop { get; private set; } = null!;

    internal Z180EsccChannelBConfigurationMenu() : base("ESCC Channel B Configuration")
    {
        Z180EsccbRxbufsize = this.Config<int>("Z180_ESCCB_RXBUFSIZE")
            .Prompt("Receive Buffer Size")
            .Default(64)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Z180EsccbTxbufsize = this.Config<int>("Z180_ESCCB_TXBUFSIZE")
            .Prompt("Transmit Buffer Size")
            .Default(64)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Z180EsccbBaud = this.Config<int>("Z180_ESCCB_BAUD")
            .Prompt("Baud Rate")
            .Default(9600)
            .Help("The configured BAUD of the SCC.");

        Z180EsccbBits = this.Config<int>("Z180_ESCCB_BITS")
            .Prompt("Character Size")
            .Default(8)
            .Help("The number of bits in one character.  Must be either 5, 6, 7, or 8.");

        Z180EsccbParity = this.Config<int>("Z180_ESCCB_PARITY")
            .Prompt("Parity Setting")
            .Default(0)
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Z180Esccb2stop = this.Config<int>("Z180_ESCCB_2STOP")
            .Prompt("use 2 stop bits")
            .Default(0)
            .Help("1=Two stop bits");
    }
}
