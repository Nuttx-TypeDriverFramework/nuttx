using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Binfmt;

internal sealed class BinfmtMenu : Menu
{
    public enum FileOutputFormat { Relocatable, Executable }
    public Config<bool> BinfmtDisable { get; private set; } = null!;
    public Config<string> PathInitial { get; private set; } = null!;
    public Config<bool> BinfmtLoadable { get; private set; } = null!;
    public Config<bool> Pic { get; private set; } = null!;
    public Config<bool> Nxflat { get; private set; } = null!;
    public Config<bool> Elf { get; private set; } = null!;
    public Config<int> ElfStacksize { get; private set; } = null!;
    public Config<bool> BinfmtConstructors { get; private set; } = null!;
    public Choice<FileOutputFormat> SelectedFileOutputFormat { get; private set; } = null!;
    public Config<bool> BinfmtStoreFilename { get; private set; } = null!;

    internal BinfmtMenu()
    {
        BinfmtDisable = this.Config<bool>("BINFMT_DISABLE")
            .Prompt("Disable BINFMT support")
            .Default(static () => Symbols.DefaultSmall.Value)
            .Help("By default, support for loadable binary formats is built.  This logic\nmay be suppressed by defining this setting.");

        if (!BinfmtDisable.Value)
        {
            if (Symbols.LibcEnvpath.Value)
            {
                PathInitial = this.Config<string>("PATH_INITIAL")
                    .Prompt("Initial PATH Value")
                    .Default("")
                    .Help("The initial value of the PATH variable.  This is the colon-separated\nlist of absolute paths.  E.g., \"/bin:/usr/bin:/sbin\"");
            }

            BinfmtLoadable = this.Config<bool>("BINFMT_LOADABLE")
                .Default(false)
                .Help("Automatically selected if a loadable binary format is selected.");
            if (Symbols.BinfmtLoadable.Value)
            {
                Symbols.Modules.Value = true;
            }

            Pic = this.Config<bool>("PIC")
                .Prompt("Executable elf position-independent support")
                .Default(false)
                .Help("Automatically selected if the binary format requires position\nindependent operation.");

            Nxflat = this.Config<bool>("NXFLAT")
                .Prompt("Enable the NXFLAT Binary Format")
                .Default(false)
                .Help("Enable support for the NXFLAT binary format.  Default: n");
            if (Symbols.Nxflat.Value)
            {
                Symbols.BinfmtLoadable.Value = true;
                Symbols.Pic.Value = true;
            }

            if (Nxflat.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Binfmt.Libnxflat.LibnxflatMenu>();
            }

            Elf = this.Config<bool>("ELF")
                .Prompt("Enable the ELF Binary Format")
                .Default(false)
                .Help("Enable support for the ELF binary format.  Default: n");
            if (Symbols.Elf.Value)
            {
                Symbols.BinfmtLoadable.Value = true;
                Symbols.LibcElf.Value = true;
            }

            if (Elf.Value)
            {
                ElfStacksize = this.Config<int>("ELF_STACKSIZE")
                    .Prompt("ELF Stack Size")
                    .Default(static () => Symbols.DefaultTaskStacksize.Raw)
                    .Help("This is the default stack size that will be used when starting ELF binaries.");
            }
        }

        if (Symbols.HaveCxx.Value && Elf.Value)
        {
            BinfmtConstructors = this.Config<bool>("BINFMT_CONSTRUCTORS")
                .Prompt("C++ Static Constructor Support")
                .Default(false)
                .Help("Built-in support for C++ constructors in loaded modules.  Currently\nonly support for ELF binary formats.");
        }

        SelectedFileOutputFormat = this.Choice<FileOutputFormat>(choice =>
        {
            choice.Prompt("File output format");
            choice.Default(FileOutputFormat.Relocatable);
            choice.Help("Defines the type of ELF file produced by the NuttX build system.");

            choice.Option(FileOutputFormat.Relocatable, "BINFMT_ELF_RELOCATABLE", "Relocatable ELF")
                .Help("Produce a relocatable object as output. This is also known as partial linking.");

            if (Symbols.ArchHaveElfExecutable.Value)
            {
                choice.Option(FileOutputFormat.Executable, "BINFMT_ELF_EXECUTABLE", "Executable ELF")
                    .Help("Produce a full linked executable object as output.");
            }
        });

        BinfmtStoreFilename = this.Config<bool>("BINFMT_STORE_FILENAME")
            .Prompt("Store the binary filename")
            .Default(false)
            .Help("Store the filename of the loaded binary");
    }
}
