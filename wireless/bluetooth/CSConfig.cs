using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Wireless.Bluetooth;

internal sealed class BluetoothMenu : Menu
{
    public Config<bool> WirelessBluetooth { get; private set; } = null!;
    public Config<bool> WirelessBluetoothHost { get; private set; } = null!;
    public Config<int> DeviceAppearance { get; private set; } = null!;
    public Config<string> DeviceName { get; private set; } = null!;
    public Config<string> DeviceLocalName { get; private set; } = null!;
    public Config<int> BluetoothMaxConn { get; private set; } = null!;
    public Config<int> BluetoothMaxPaired { get; private set; } = null!;
    public Config<int> BluetoothMaxscandata { get; private set; } = null!;
    public Config<int> BluetoothMaxscanresult { get; private set; } = null!;
    public Config<int> BluetoothMaxdiscover { get; private set; } = null!;
    public Config<int> BluetoothBufferPrealloc { get; private set; } = null!;
    public Config<int> BluetoothBufferIrqreserve { get; private set; } = null!;
    public Config<bool> BluetoothCntrlHostFlowDisable { get; private set; } = null!;
    public Config<int> BluetoothSmpIoCapability { get; private set; } = null!;
    public BluetoothKernelThreadConfigurationMenu KernelThreadConfiguration { get; private set; } = null!;
    public Config<bool> BluetoothSmpSelftest { get; private set; } = null!;

    internal BluetoothMenu()
    {
        if (Symbols.AllowBsdComponents.Value)
        {
            WirelessBluetooth = this.Config<bool>("WIRELESS_BLUETOOTH", isMenu: true)
                .Prompt("Bluetooth LE support")
                .Default(false)
                .Help("This option enables Bluetooth Low Energy support.");
            if (Symbols.WirelessBluetooth.Value)
            {
                Symbols.MmIob.Value = true;
                Symbols.SchedHpwork.Value = true;
                Symbols.SchedLpwork.Value = true;
            }
        }

        if (WirelessBluetooth.Value)
        {
            WirelessBluetoothHost = this.Config<bool>("WIRELESS_BLUETOOTH_HOST", isMenu: true)
                .Prompt("BLE Host Layer")
                .Default(true)
                .Help("This enables support for BLE host layer implementation. This can be\nused to interface to a BLE controller via HCI protocol (either to a local\nBLE link-layer or to an external device over HCI UART).");

            if (WirelessBluetoothHost.Value)
            {
                DeviceAppearance = this.Config<int>("DEVICE_APPEARANCE")
                    .Prompt("Appearance sub-category value")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5188"))
                    .Help("This value comes from the \"Appearance sub-category\"\nsection (2.6.3) in the Bluetooth Assigned Numbers document.");

                DeviceName = this.Config<string>("DEVICE_NAME")
                    .Prompt("Device name")
                    .Default("Apache NuttX")
                    .Help("The device name.");

                DeviceLocalName = this.Config<string>("DEVICE_LOCAL_NAME")
                    .Prompt("Device local name")
                    .Default("NuttX")
                    .Help("The device name used for advertising.");
            }

            BluetoothMaxConn = this.Config<int>("BLUETOOTH_MAX_CONN")
                .Prompt("Maximum number of simultaneous connections")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("16"))
                .Help("Maximum number of simultaneous Bluetooth connections\nsupported. The minimum (and default) number is 1.");

            BluetoothMaxPaired = this.Config<int>("BLUETOOTH_MAX_PAIRED")
                .Prompt("Maximum number of paired devices")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("32"))
                .Help("Maximum number of paired Bluetooth devices. The minimum (and\ndefault) number is 1.");

            BluetoothMaxscandata = this.Config<int>("BLUETOOTH_MAXSCANDATA")
                .Prompt("Max scan data size")
                .Default(64)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("255"))
                .Help("Scan results will be buffered in memory until the user requests the\nscan results.  This parameter specifies the maximum size of the\nadvertiser data that accompanies the scan result.\n\nThis contributes to a static memory allocation that will be greater\nthan CONFIG_BLUETOOTH_MAXSCANDATA * CONFIG_BLUETOOTH_MAXSCANRESULT");

            BluetoothMaxscanresult = this.Config<int>("BLUETOOTH_MAXSCANRESULT")
                .Prompt("Max scan results")
                .Default(8)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("255"))
                .Help("Scan results will be buffered in memory until the user requests the\nscan results.  This parameter specifies the maximum number of\nresults that can be buffered before scan results are lost.\n\nThis contributes to a static memory allocation that will be greater\nthan CONFIG_BLUETOOTH_MAXSCANDATA * CONFIG_BLUETOOTH_MAXSCANRESULT");

            BluetoothMaxdiscover = this.Config<int>("BLUETOOTH_MAXDISCOVER")
                .Prompt("Max GATT discovery results")
                .Default(8)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("255"))
                .Help("GATT discovery results will be buffered in memory until the user\nrequests the results.  This parameter specifies the maximum results\nthat can be buffered before discovery results are lost.");

            BluetoothBufferPrealloc = this.Config<int>("BLUETOOTH_BUFFER_PREALLOC")
                .Prompt("Number of pre-allocated buffer structures")
                .Default(20)
                .Help("This specifies the total number of preallocated buffer structures.\nThis is for performance optimization.  If additional buffer structures\nare needed, they will be allocated dynamically at some loss of\nperformance.");

            BluetoothBufferIrqreserve = this.Config<int>("BLUETOOTH_BUFFER_IRQRESERVE")
                .Prompt("Reserved pre-allocated primitive structures")
                .Default(0)
                .Help("If buffer structures can be allocated from interrupt handlers, then\nthis specifies the number of pre-allocated structures that are\nreserved for for use only by interrupt handlers.  This may be set\nzero to reserve no buffers for interrupt handlers. In that case,\nthe allocation will fail if tasking logic has allocated them all.\n\nInterrupt logic will first attempt to allocate from the general,\npre-allocated buffer pool that will contain up to (size\nCONFIG_BLUETOOTH_BUFFER_PREALLOC - BLUETOOTH_BUFFER_IRQRESERVE)\nentries.  If that fails, then it will try to take a buffer from\nthe reserve (size CONFIG_BLUETOOTH_BUFFER_IRQRESERVE).\n\nNon-interrupt logic will also first attempt to allocate from the\ngeneral, pre-allocated buffer pool.  If that fails, it will\ndynamically allocate the buffer with an additional cost in\nperformance.\n\nNOTE:  The Bluetooth stack never allocates buffers from the\ninterrupt level.  This setting only needs to be non-zero if your\nlow-level Bluetooth driver needs to do such allocations.");

            BluetoothCntrlHostFlowDisable = this.Config<bool>("BLUETOOTH_CNTRL_HOST_FLOW_DISABLE")
                .Prompt("Disable Controller to Host Flow Control")
                .Default(false)
                .Help("Controller to Host Flow Control prevents buffer overflow\nbetween the Controller and the Host layers. When enabled, the Controller can\nindicate to the Host when its buffers are nearly full, allowing the Host to\nstop sending data until buffer space becomes available.");

            BluetoothSmpIoCapability = this.Config<int>("BLUETOOTH_SMP_IO_CAPABILITY")
                .Prompt("Bluetooth SMP I/O Capability")
                .Default(3)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Defines the Input/Output capabilities of this device\nfor SMP pairing purposes.\nValues based on Bluetooth Core Spec v4.2, Vol 3, Part H, Section 2.3.2:\n  0: DisplayOnly       (Can display a 6-digit code)\n  1: DisplayYesNo    (Can display a 6-digit code and has Yes/No input)\n  2: KeyboardOnly    (Has numeric keyboard input, no display)\n  3: NoInputNoOutput (Cannot display or input codes, e.g., headset)\n  4: KeyboardDisplay (Has both display and keyboard)\n\nNOTE: Current implementation supports NoInputNoOutput and DisplayOnly.");

            KernelThreadConfiguration = this.Add(new BluetoothKernelThreadConfigurationMenu());

            BluetoothSmpSelftest = this.Config<bool>("BLUETOOTH_SMP_SELFTEST")
                .Prompt("Bluetooth SMP self tests executed on init")
                .Default(false)
                .Help("This option enables SMP self-tests executed on startup\nto verify security and crypto functions.");
        }
    }
}

internal sealed class BluetoothKernelThreadConfigurationMenu : Menu
{
    public Config<int> BluetoothTxcmdStacksize { get; private set; } = null!;
    public Config<int> BluetoothTxcmdPriority { get; private set; } = null!;
    public Config<int> BluetoothTxcmdNmsgs { get; private set; } = null!;
    public Config<int> BluetoothTxconnStacksize { get; private set; } = null!;
    public Config<int> BluetoothTxconnPriority { get; private set; } = null!;
    public Config<int> BluetoothTxconnNmsgs { get; private set; } = null!;
    public Config<bool> BluetoothTxcmdPinnedToCore { get; private set; } = null!;
    public Config<int> BluetoothTxcmdCore { get; private set; } = null!;

    internal BluetoothKernelThreadConfigurationMenu() : base("Kernel Thread Configuration")
    {
        BluetoothTxcmdStacksize = this.Config<int>("BLUETOOTH_TXCMD_STACKSIZE")
            .Prompt("Tx command thread stack size")
            .Default(static () => Symbols.DefaultTaskStacksize.Raw);

        BluetoothTxcmdPriority = this.Config<int>("BLUETOOTH_TXCMD_PRIORITY")
            .Prompt("Tx command thread priority")
            .Default(100)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("255"));

        BluetoothTxcmdNmsgs = this.Config<int>("BLUETOOTH_TXCMD_NMSGS")
            .Prompt("Tx command thread mqueue size")
            .Default(16);

        BluetoothTxconnStacksize = this.Config<int>("BLUETOOTH_TXCONN_STACKSIZE")
            .Prompt("Tx connection thread stack size")
            .Default(static () => Symbols.DefaultTaskStacksize.Raw);

        BluetoothTxconnPriority = this.Config<int>("BLUETOOTH_TXCONN_PRIORITY")
            .Prompt("Tx connection thread priority")
            .Default(100)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("255"));

        BluetoothTxconnNmsgs = this.Config<int>("BLUETOOTH_TXCONN_NMSGS")
            .Prompt("Tx connection thread mqueue size")
            .Default(16);

        if (Symbols.Smp.Value)
        {
            BluetoothTxcmdPinnedToCore = this.Config<bool>("BLUETOOTH_TXCMD_PINNED_TO_CORE")
                .Prompt("Pin Tx command thread to specific core")
                .Default(false)
                .Help("This option enables us to set the affinity of the Tx command thread\nto make it run on a specific core.");
        }

        if (BluetoothTxcmdPinnedToCore.Value)
        {
            BluetoothTxcmdCore = this.Config<int>("BLUETOOTH_TXCMD_CORE")
                .Prompt("Tx command thread CPU core")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => Symbols.SmpNcpus.Raw)
                .Help("Select the core to pin the Tx command thread.");
        }
    }
}
