using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Pci;

internal sealed class PciMenu : Menu
{
    public Config<bool> Pci { get; private set; } = null!;
    public Config<bool> PciLateDriversRegister { get; private set; } = null!;
    public Config<bool> PciMsix { get; private set; } = null!;
    public Config<bool> PciAssignAllBuses { get; private set; } = null!;
    public Config<bool> PciQemuTest { get; private set; } = null!;
    public Config<bool> PciQemuEdu { get; private set; } = null!;
    public Config<bool> PciIvshmem { get; private set; } = null!;
    public Config<bool> PciUioIvshmem { get; private set; } = null!;
    public Config<string> PciUioIvshmemIdtable { get; private set; } = null!;
    public Config<int> PciUioIvshmemNpollwaiters { get; private set; } = null!;
    public Config<bool> PciEpTest { get; private set; } = null!;
    public Config<bool> PciEndpoint { get; private set; } = null!;
    public Config<bool> PciQemuEpc { get; private set; } = null!;
    public Config<bool> PciEpfTest { get; private set; } = null!;
    public Config<int> PciEpfTestFuncCount { get; private set; } = null!;

    internal PciMenu()
    {
        Pci = this.Config<bool>("PCI", isMenu: true)
            .Prompt("Support for PCI Bus")
            .Default(false)
            .Help("Enables support for the PCI bus.\nBackend must be provided by per-arch or per-board implementation.");

        if (Pci.Value)
        {
            PciLateDriversRegister = this.Config<bool>("PCI_LATE_DRIVERS_REGISTER")
                .Default(false)
                .Help("This option disables PCI driver registration in drivers_initialize().\nCare must be taken to call pci_register_drivers() in later code, most likely\nas board specific code.");

            PciMsix = this.Config<bool>("PCI_MSIX")
                .Prompt("PCI MSI-X support")
                .Default(false)
                .Help("Enables support for PCI MSI-X. When enabled, MSI-X takse priority\nover MSI when a device supports it.");

            PciAssignAllBuses = this.Config<bool>("PCI_ASSIGN_ALL_BUSES")
                .Prompt("Assign resource to all buses")
                .Default(static () => !Symbols.ArchX86.Value && !Symbols.ArchX8664.Value)
                .Help("Assign resources to all buses. This is required for some\nplatforms that have multiple PCI buses.");

            PciQemuTest = this.Config<bool>("PCI_QEMU_TEST")
                .Prompt("Driver for QEMU PCI test device")
                .Default(false)
                .Help("Driver for QEMU PCI test device");

            PciQemuEdu = this.Config<bool>("PCI_QEMU_EDU")
                .Prompt("Driver for QEMU EDU test device")
                .Default(false)
                .Help("Driver for QEMU EDU test device");

            PciIvshmem = this.Config<bool>("PCI_IVSHMEM")
                .Prompt("PCI ivshmem driver")
                .Default(false)
                .Help("Enable Inter-VM share memory device driver.");

            if (PciIvshmem.Value)
            {
                PciUioIvshmem = this.Config<bool>("PCI_UIO_IVSHMEM")
                    .Prompt("Enable uio ivshmem driver support")
                    .Default(false)
                    .Help("When this option is enabled, char ivshmem driver will register\nchar device with name: \"/dev/uioX\" to the VFS, then\napplication can open this device and use `mmap()` to get the\nshare memory provided by ivshmem device.");
            }

            if (PciUioIvshmem.Value)
            {
                PciUioIvshmemIdtable = this.Config<string>("PCI_UIO_IVSHMEM_IDTABLE")
                    .Prompt("The id table of uio ivshmem device")
                    .Help("\"id0;id1;id2\", e.g.: \"0;1;2\"");
            }

            if (PciUioIvshmem.Value)
            {
                PciUioIvshmemNpollwaiters = this.Config<int>("PCI_UIO_IVSHMEM_NPOLLWAITERS")
                    .Prompt("PCI uio ivshmem poll waiter number")
                    .Default(2);
            }

            PciEpTest = this.Config<bool>("PCI_EP_TEST")
                .Prompt("PCI endpoint test")
                .Help("pci endpoint test driver");
        }

        PciEndpoint = this.Config<bool>("PCI_ENDPOINT", isMenu: true)
            .Prompt("PCI Endpoint Support")
            .Default(false)
            .Help("Enable this configuration option to support configurable PCI\nendpoint. This should be enabled if the platform has a PCI\ncontroller that can operate in endpoint mode.");

        if (PciEndpoint.Value)
        {
            PciQemuEpc = this.Config<bool>("PCI_QEMU_EPC")
                .Prompt("QEMU Ep Controller Support")
                .Help("Enable qemu ep controller");

            PciEpfTest = this.Config<bool>("PCI_EPF_TEST")
                .Prompt("PCI epf test")
                .Help("pci epf test driver");

            PciEpfTestFuncCount = this.Config<int>("PCI_EPF_TEST_FUNC_COUNT")
                .Prompt("EPC Function Number")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8"))
                .Help("This option set the epc's function number");
        }
    }
}
