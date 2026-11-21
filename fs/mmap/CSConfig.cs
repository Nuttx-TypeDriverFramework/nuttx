using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Fs.Mmap;

internal sealed class MmapMenu : Menu
{
    public Config<bool> FsRammap { get; private set; } = null!;
    public Config<bool> FsAnonmap { get; private set; } = null!;

    internal MmapMenu()
    {
        FsRammap = this.Config<bool>("FS_RAMMAP")
            .Prompt("File mapping emulation")
            .Default(false)
            .Help("NuttX operates in a flat open address space and is focused on MCUs that do\nsupport Memory Management Units (MMUs).  Therefore, NuttX generally does not\nrequire mmap() functionality and the MCUs generally cannot support true\nmemory-mapped files.\n\nHowever, memory mapping of files is the mechanism used by NXFLAT, the NuttX\ntiny binary format, to get files into memory in order to execute them.\nmmap() support is therefore required to support NXFLAT.\n\nIf FS_RAMMAP is defined in the configuration, then mmap() will\nsupport simulation of memory mapped files by copying files whole\ninto RAM.  These copied files have some of the properties of\nstandard memory mapped files.\n\nSee Documentation/components/filesystem/mmap.rst for additional information.");

        FsAnonmap = this.Config<bool>("FS_ANONMAP")
            .Prompt("Anonymous mapping emulation")
            .Default(static () => !Symbols.DefaultSmall.Value)
            .Help("Simulate private anonymous mappings by plain malloc");
    }
}
