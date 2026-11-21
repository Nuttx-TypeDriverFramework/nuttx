using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.X86.Src.Qemu;

internal sealed class QemuMenu : Menu
{
    public Config<bool> QemuKeypad { get; private set; } = null!;
    public Config<bool> QemuVga { get; private set; } = null!;
    public Config<bool> QemuGpioirq { get; private set; } = null!;

    internal QemuMenu()
    {
        if (Symbols.ArchChipQemuI486.Value)
        {
            this.Comment("QEMU Configuration Options");

            QemuKeypad = this.Config<bool>("QEMU_KEYPAD")
                .Prompt("QEMU Keypad")
                .Default(false)
                .Help("Enable support for the QEMU keypad.  See qemu_keypad.h for\ninterfaces.");

            QemuVga = this.Config<bool>("QEMU_VGA")
                .Prompt("QEMU VGA")
                .Default(false)
                .Help("Enable support for the QEMU VGA.  See qemu_vga.h for interfaces.\n\nNOTE:  This VGA driver exports a character driver that can be used\nto write into the VGA framebuffer. It does *NOT* support a NuttX\nframebuffer interfaces and, hence, cannot be used with the NuttX\ngraphics subsystem.  Such a conversion to the standard NuttX\nframebuffer interface would, however, not be a big job.");

            if (Symbols.Experimental.Value)
            {
                QemuGpioirq = this.Config<bool>("QEMU_GPIOIRQ")
                    .Prompt("GPIO interrupt support")
                    .Default(false)
                    .Help("Enable support for GPIO interrupts (not implemented)");
            }
        }
    }
}
