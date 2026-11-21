using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Rc;

internal sealed class RcMenu : Menu
{
    public Config<bool> DriversRc { get; private set; } = null!;
    public Config<bool> RcDummy { get; private set; } = null!;

    internal RcMenu()
    {
        DriversRc = this.Config<bool>("DRIVERS_RC", isMenu: true)
            .Prompt("Remote Control Device Support")
            .Default(false)
            .Help("Drivers for various remote control");

        if (DriversRc.Value)
        {
            RcDummy = this.Config<bool>("RC_DUMMY")
                .Prompt("Dummy RC Device Support")
                .Default(false)
                .Help("We test RC driver architecture by dummy rc device.\nTest Item: 1. Test all the IOCTL commands; 2. Test all API interface,\nex: tx_ir, tx_scancode; 3. We use the way of workqueue to periodically\nfeed data to the downstream buffer(userspace->kernelspace) to simulate\nreading data from IR device; 4. Write IR data to device by tx_ir/tx_scancode\nto simulate as remote control.");
            if (Symbols.RcDummy.Value)
            {
                Symbols.SchedLpwork.Value = true;
            }
        }
    }
}
