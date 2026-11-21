using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Virtio;

internal sealed class VirtioMenu : Menu
{
    public Config<bool> DriversVirtio { get; private set; } = null!;
    public Config<bool> DriversVirtioMmio { get; private set; } = null!;
    public Config<int> DriversVirtioMmioQueueLen { get; private set; } = null!;
    public Config<bool> DriversVirtioPci { get; private set; } = null!;
    public Config<int> DriversVirtioPciPollingPeriod { get; private set; } = null!;
    public Config<bool> DriversVirtioBlk { get; private set; } = null!;
    public Config<bool> DriversVirtioGpu { get; private set; } = null!;
    public Config<bool> DriversVirtioInput { get; private set; } = null!;
    public Config<bool> DriversVirtioNet { get; private set; } = null!;
    public Config<int> DriversVirtioNetBufnum { get; private set; } = null!;
    public Config<bool> DriversVirtioRng { get; private set; } = null!;
    public Config<bool> DriversVirtioRpmb { get; private set; } = null!;
    public Config<bool> DriversVirtioRpmsg { get; private set; } = null!;
    public Config<bool> DriversVirtioSerial { get; private set; } = null!;
    public Config<int> DriversVirtioSerialBufsize { get; private set; } = null!;
    public Config<bool> DriversVirtioSerialConsole { get; private set; } = null!;
    public Config<string> DriversVirtioSerialName { get; private set; } = null!;
    public Config<bool> DriversVirtioSound { get; private set; } = null!;
    public Config<int> DriversVirtioSoundPeriodTime { get; private set; } = null!;
    public Config<int> DriversVirtioSndBufferCount { get; private set; } = null!;

    internal VirtioMenu()
    {
        DriversVirtio = this.Config<bool>("DRIVERS_VIRTIO")
            .Default(false);
        if (Symbols.DriversVirtio.Value)
        {
            Symbols.Openamp.Value = true;
        }

        DriversVirtioMmio = this.Config<bool>("DRIVERS_VIRTIO_MMIO")
            .Prompt("Virtio MMIO Device Support")
            .Default(false);
        if (Symbols.DriversVirtioMmio.Value)
        {
            Symbols.DriversVirtio.Value = true;
        }

        if (DriversVirtioMmio.Value)
        {
            DriversVirtioMmioQueueLen = this.Config<int>("DRIVERS_VIRTIO_MMIO_QUEUE_LEN")
                .Prompt("Virtio MMIO Virtio Queue Length")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1024"))
                .Help("If this value equals to 0, use the max queue length get from\nmmio register.");
        }

        DriversVirtioPci = this.Config<bool>("DRIVERS_VIRTIO_PCI")
            .Prompt("Virtio PCI Device Support")
            .Default(false);
        if (Symbols.DriversVirtioPci.Value)
        {
            Symbols.DriversVirtio.Value = true;
        }

        if (DriversVirtioPci.Value)
        {
            DriversVirtioPciPollingPeriod = this.Config<int>("DRIVERS_VIRTIO_PCI_POLLING_PERIOD")
                .Prompt("Virtio PCI Polling Period (us)")
                .Default(0)
                .Help("if Polling Period <= 0, not support polling mode.\nif Polling Period > 0, support polling mode, and it represent\npolling period (us).");
        }

        if (!Symbols.DisableMountpoint.Value)
        {
            DriversVirtioBlk = this.Config<bool>("DRIVERS_VIRTIO_BLK")
                .Prompt("Virtio block support")
                .Default(false);
            if (Symbols.DriversVirtioBlk.Value)
            {
                Symbols.DriversVirtio.Value = true;
            }
        }

        if (Symbols.VideoFb.Value)
        {
            DriversVirtioGpu = this.Config<bool>("DRIVERS_VIRTIO_GPU")
                .Prompt("Virtio gpu support")
                .Default(false);
            if (Symbols.DriversVirtioGpu.Value)
            {
                Symbols.FbUpdate.Value = true;
                Symbols.DriversVirtio.Value = true;
            }
        }

        if (Symbols.Input.Value)
        {
            DriversVirtioInput = this.Config<bool>("DRIVERS_VIRTIO_INPUT")
                .Prompt("Virtio input support")
                .Default(false);
            if (Symbols.DriversVirtioInput.Value)
            {
                Symbols.InputTouchscreen.Value = true;
                Symbols.InputKeyboard.Value = true;
                Symbols.InputMouse.Value = true;
                Symbols.DriversVirtio.Value = true;
            }
        }

        if (Symbols.Netdevices.Value)
        {
            DriversVirtioNet = this.Config<bool>("DRIVERS_VIRTIO_NET")
                .Prompt("Virtio network support")
                .Default(false);
            if (Symbols.DriversVirtioNet.Value)
            {
                Symbols.ArchHaveNetdevStatistics.Value = true;
                Symbols.NetdevLateinit.Value = true;
                Symbols.DriversVirtio.Value = true;
            }
        }

        if (DriversVirtioNet.Value)
        {
            DriversVirtioNetBufnum = this.Config<int>("DRIVERS_VIRTIO_NET_BUFNUM")
                .Prompt("Virtio network driver buffer number")
                .Default(0)
                .Help("The buffer number in each virtqueue. (We have 2 virtqueues.)\nIf this value equals to 0, use CONFIG_IOB_NBUFFERS / 4 for each.\nNormally we get just a little improvement for >8 buffers, and very little for >32.");
        }

        DriversVirtioRng = this.Config<bool>("DRIVERS_VIRTIO_RNG")
            .Prompt("Virtio rng support")
            .Default(false);
        if (Symbols.DriversVirtioRng.Value)
        {
            Symbols.ArchHaveRng.Value = true;
            Symbols.DriversVirtio.Value = true;
        }

        DriversVirtioRpmb = this.Config<bool>("DRIVERS_VIRTIO_RPMB")
            .Prompt("Virtio RPMB support")
            .Default(false);
        if (Symbols.DriversVirtioRpmb.Value)
        {
            Symbols.DriversVirtio.Value = true;
        }

        DriversVirtioRpmsg = this.Config<bool>("DRIVERS_VIRTIO_RPMSG")
            .Prompt("Virtio Rpmsg support")
            .Default(false);
        if (Symbols.DriversVirtioRpmsg.Value)
        {
            Symbols.RpmsgVirtio.Value = true;
            Symbols.DriversVirtio.Value = true;
        }

        if (Symbols.Serial.Value)
        {
            DriversVirtioSerial = this.Config<bool>("DRIVERS_VIRTIO_SERIAL")
                .Prompt("Virtio serial support")
                .Default(false);
            if (Symbols.DriversVirtioSerial.Value)
            {
                Symbols.SerialRxdma.Value = true;
                Symbols.SerialTxdma.Value = true;
                Symbols.DriversVirtio.Value = true;
            }
        }

        if (DriversVirtioSerial.Value)
        {
            DriversVirtioSerialBufsize = this.Config<int>("DRIVERS_VIRTIO_SERIAL_BUFSIZE")
                .Prompt("Virtio serial driver buffer size")
                .Default(256);

            DriversVirtioSerialConsole = this.Config<bool>("DRIVERS_VIRTIO_SERIAL_CONSOLE")
                .Prompt("Virtio serial console")
                .Default(false)
                .Help("This enables using first virtio serial device as console.");
            if (Symbols.DriversVirtioSerialConsole.Value)
            {
                Symbols.SerialConsole.Value = true;
            }

            DriversVirtioSerialName = this.Config<string>("DRIVERS_VIRTIO_SERIAL_NAME")
                .Prompt("Virtio serial driver name")
                .Default("")
                .Help("Using this config to custom the virtio serial registered device name,\nusing \";\" to split the names.\nFor example, if DRIVERS_VIRTIO_SERIAL_NAME = \"ttyBT;ttyTEL\" and pass\nthree virtio-serial devices to the qemu, we will get three uart devices\nwith names: \"/dev/ttyBT\", \"/dev/ttyTEL\", \"/dev/ttyV2\"");
        }

        if (Symbols.DriversAudio.Value)
        {
            DriversVirtioSound = this.Config<bool>("DRIVERS_VIRTIO_SOUND")
                .Prompt("Virtio sound support")
                .Default(false);
            if (Symbols.DriversVirtioSound.Value)
            {
                Symbols.DriversVirtio.Value = true;
            }
        }

        if (DriversVirtioSound.Value)
        {
            DriversVirtioSoundPeriodTime = this.Config<int>("DRIVERS_VIRTIO_SOUND_PERIOD_TIME")
                .Prompt("Virtio snd driver period time")
                .Default(40);

            DriversVirtioSndBufferCount = this.Config<int>("DRIVERS_VIRTIO_SND_BUFFER_COUNT")
                .Prompt("Virtio snd driver buffer count")
                .Default(6);
        }
    }
}
