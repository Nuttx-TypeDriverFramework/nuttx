using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Audio;

internal sealed class AudioMenu : Menu
{
    public enum MclkSource { Mclk, Bclk }
    public enum Es8388OutputChannel2 { Line1, Line2, All }
    public enum Es8388InputChannel2 { Line1, Line2, Differential }
    public Config<bool> DriversAudio { get; private set; } = null!;
    public Config<bool> AudioTone { get; private set; } = null!;
    public Config<bool> AudioVs1053 { get; private set; } = null!;
    public Config<int> Vs1053DeviceCount { get; private set; } = null!;
    public Config<int> Vs1053WorkerStacksize { get; private set; } = null!;
    public Config<int> Vs1053NumBuffers { get; private set; } = null!;
    public Config<int> Vs1053BufferSize { get; private set; } = null!;
    public Config<bool> AudioCs43l22 { get; private set; } = null!;
    public Config<int> Cs43l22Initvolume { get; private set; } = null!;
    public Config<int> Cs43l22Inflight { get; private set; } = null!;
    public Config<int> Cs43l22MsgPrio { get; private set; } = null!;
    public Config<int> Cs43l22BufferSize { get; private set; } = null!;
    public Config<int> Cs43l22NumBuffers { get; private set; } = null!;
    public Config<int> Cs43l22WorkerStacksize { get; private set; } = null!;
    public Config<bool> Cs43l22Regdump { get; private set; } = null!;
    public Config<bool> Cs43l22Clkdebug { get; private set; } = null!;
    public Config<bool> AudioCs4344 { get; private set; } = null!;
    public Config<int> Cs4344Inflight { get; private set; } = null!;
    public Config<int> Cs4344MsgPrio { get; private set; } = null!;
    public Config<int> Cs4344BufferSize { get; private set; } = null!;
    public Config<int> Cs4344NumBuffers { get; private set; } = null!;
    public Config<int> Cs4344WorkerStacksize { get; private set; } = null!;
    public Config<bool> AudioEs7210 { get; private set; } = null!;
    public Config<int> Es7210Inflight { get; private set; } = null!;
    public Config<int> Es7210BufferSize { get; private set; } = null!;
    public Config<int> Es7210NumBuffers { get; private set; } = null!;
    public Config<bool> AudioEs8311 { get; private set; } = null!;
    public Config<int> Es8311InputInitvolume { get; private set; } = null!;
    public Config<int> Es8311OutputInitvolume { get; private set; } = null!;
    public Choice<MclkSource> SelectedMclkSource { get; private set; } = null!;
    public Config<int> Es8311Inflight { get; private set; } = null!;
    public Config<int> Es8311MsgPrio { get; private set; } = null!;
    public Config<int> Es8311BufferSize { get; private set; } = null!;
    public Config<int> Es8311NumBuffers { get; private set; } = null!;
    public Config<int> Es8311WorkerStacksize { get; private set; } = null!;
    public Config<bool> AudioEs8388 { get; private set; } = null!;
    public Config<int> Es8388InputInitvolume { get; private set; } = null!;
    public Config<int> Es8388OutputChannel { get; private set; } = null!;
    public Choice<Es8388OutputChannel2> SelectedEs8388OutputChannel { get; private set; } = null!;
    public Config<int> Es8388OutputInitvolume { get; private set; } = null!;
    public Config<int> Es8388InputChannel { get; private set; } = null!;
    public Choice<Es8388InputChannel2> SelectedEs8388InputChannel { get; private set; } = null!;
    public Config<int> Es8388Inflight { get; private set; } = null!;
    public Config<int> Es8388MsgPrio { get; private set; } = null!;
    public Config<int> Es8388BufferSize { get; private set; } = null!;
    public Config<int> Es8388NumBuffers { get; private set; } = null!;
    public Config<int> Es8388WorkerStacksize { get; private set; } = null!;
    public Config<bool> Es8388Regdump { get; private set; } = null!;
    public Config<bool> AudioWm8776 { get; private set; } = null!;
    public Config<int> Wm8776Inflight { get; private set; } = null!;
    public Config<int> Wm8776MsgPrio { get; private set; } = null!;
    public Config<int> Wm8776WorkerStacksize { get; private set; } = null!;
    public Config<bool> Wm8776SwapHpout { get; private set; } = null!;
    public Config<bool> AudioWm8994 { get; private set; } = null!;
    public Config<int> Wm8994Initvolume { get; private set; } = null!;
    public Config<int> Wm8994Inflight { get; private set; } = null!;
    public Config<int> Wm8994MsgPrio { get; private set; } = null!;
    public Config<int> Wm8994BufferSize { get; private set; } = null!;
    public Config<int> Wm8994NumBuffers { get; private set; } = null!;
    public Config<int> Wm8994WorkerStacksize { get; private set; } = null!;
    public Config<bool> Wm8994Regdump { get; private set; } = null!;
    public Config<bool> Wm8994Clkdebug { get; private set; } = null!;
    public Config<bool> AudioWm8904 { get; private set; } = null!;
    public Config<int> Wm8904Initvolume { get; private set; } = null!;
    public Config<int> Wm8904Inflight { get; private set; } = null!;
    public Config<int> Wm8904MsgPrio { get; private set; } = null!;
    public Config<int> Wm8904BufferSize { get; private set; } = null!;
    public Config<int> Wm8904NumBuffers { get; private set; } = null!;
    public Config<int> Wm8904WorkerStacksize { get; private set; } = null!;
    public Config<bool> Wm8904Regdump { get; private set; } = null!;
    public Config<bool> Wm8904Clkdebug { get; private set; } = null!;
    public Config<bool> AudioNull { get; private set; } = null!;
    public Config<int> AudioNullMsgPrio { get; private set; } = null!;
    public Config<int> AudioNullBufferSize { get; private set; } = null!;
    public Config<int> AudioNullNumBuffers { get; private set; } = null!;
    public Config<int> AudioNullWorkerStacksize { get; private set; } = null!;
    public Config<bool> AudioI2s { get; private set; } = null!;
    public Config<bool> AudioDma { get; private set; } = null!;
    public Config<bool> AudioFake { get; private set; } = null!;
    public Config<string> FakeAudioDeviceParams { get; private set; } = null!;
    public Config<string> FakeAudioDataPath { get; private set; } = null!;
    public Config<int> AudioFakeMsgPrio { get; private set; } = null!;
    public Config<int> AudioFakeWorkerStacksize { get; private set; } = null!;

    internal AudioMenu()
    {
        DriversAudio = this.Config<bool>("DRIVERS_AUDIO", isMenu: true)
            .Prompt("Audio Device Support")
            .Default(false)
            .Help("Enable support for audio device drivers.  This includes drivers for\nMP3, WMA and Ogg Vorbis encoding, decoding, as well as drivers for\ninterfacing with external DSP chips to perform custom audio functions.\n\nNOTE: All of these drivers depend on support from the audio subsystem\nenabled with the AUDIO selection.");

        if (DriversAudio.Value)
        {
            if (Symbols.Pwm.Value && DriversAudio.Value)
            {
                AudioTone = this.Config<bool>("AUDIO_TONE")
                    .Prompt("Audio Tone Generator using PWM")
                    .Default(false)
                    .Help("This driver enables the Audio Tone Generator for NuttX.");
            }

            if (AudioTone.Value)
            {
            }

            if (Symbols.Audio.Value)
            {
                AudioVs1053 = this.Config<bool>("AUDIO_VS1053")
                    .Prompt("VS1053 codec chip")
                    .Default(false)
                    .Help("Select to enable support for the VS1053 Audio codec by VLSI Solutions.\nThis chip provides encoding and decoding of MP3, WMA, AAC and Ogg\nVorbis format audio.  It also has a general DSP which is user\nprogrammable to perform special audio (or any DSP) functions.");
            }

            if (AudioVs1053.Value)
            {
                Vs1053DeviceCount = this.Config<int>("VS1053_DEVICE_COUNT")
                    .Prompt("Number of VS1053 devices attached")
                    .Default(1)
                    .Help("Sets the number of VS1053 type devices available to the system.\nThis is required to reserve global, static lower-half driver\ncontext pointers for the DREQ ISR to use for lookup when it needs\nto signal that additional data is being requested.");

                Vs1053WorkerStacksize = this.Config<int>("VS1053_WORKER_STACKSIZE")
                    .Prompt("VS1053 worker thread stack size")
                    .Default(768)
                    .Help("Stack size to use with the VS1053 worker thread.");

                if (Symbols.AudioDriverSpecificBuffers.Value)
                {
                    Vs1053NumBuffers = this.Config<int>("VS1053_NUM_BUFFERS")
                        .Prompt("Number of Audio Pipeline Buffers to use")
                        .Default(2)
                        .Help("Sets the number of the Audio Pipeline Buffers used to deliver audio\ndata to the VS1053 driver.  The minimum you should set this is\n2 buffers, which should be adequate for most media types.");

                    Vs1053BufferSize = this.Config<int>("VS1053_BUFFER_SIZE")
                        .Prompt("Size of Audio Pipeline Buffers to use")
                        .Default(8192)
                        .Help("Sets the size of the Audio Pipeline Buffers used to deliver audio\ndata to the VS1053 driver.  The minimum you should set this is\n2048 bytes.  The larger the buffer, the better CPU performance.");
                }
            }

            if (Symbols.Audio.Value)
            {
                AudioCs43l22 = this.Config<bool>("AUDIO_CS43L22")
                    .Prompt("CS43L22 audio chip")
                    .Default(false)
                    .Help("Select to enable support for the CS43L22 Audio codec by Cirrus Logic.\nThis chip is a lower level audio chip.. basically\nan exotic D-to-A.  It includes no built-in support for audio CODECS\nThe CS43L22 provides:\n\n        - Low power consumption\n        - High SNR\n        - Stereo digital microphone input\n        - Digital Dynamic Range Controller (compressor / limiter)\n        - Digital sidetone mixing\n        - Ground-referenced headphone driver\n        - Ground-referenced line outputs\n\nNOTE: This driver also depends on both I2C and I2S support although\nthat dependency is not explicit here.");
            }

            if (AudioCs43l22.Value)
            {
                Cs43l22Initvolume = this.Config<int>("CS43L22_INITVOLUME")
                    .Prompt("CS43L22 initial volume setting")
                    .Default(250);

                Cs43l22Inflight = this.Config<int>("CS43L22_INFLIGHT")
                    .Prompt("CS43L22 maximum in-flight audio buffers")
                    .Default(2);

                Cs43l22MsgPrio = this.Config<int>("CS43L22_MSG_PRIO")
                    .Prompt("CS43L22 message priority")
                    .Default(1);

                Cs43l22BufferSize = this.Config<int>("CS43L22_BUFFER_SIZE")
                    .Prompt("CS43L22 preferred buffer size")
                    .Default(8192);

                Cs43l22NumBuffers = this.Config<int>("CS43L22_NUM_BUFFERS")
                    .Prompt("CS43L22 preferred number of buffers")
                    .Default(4);

                Cs43l22WorkerStacksize = this.Config<int>("CS43L22_WORKER_STACKSIZE")
                    .Prompt("CS43L22 worker thread stack size")
                    .Default(768);

                Cs43l22Regdump = this.Config<bool>("CS43L22_REGDUMP")
                    .Prompt("CS43L22 register dump")
                    .Default(false)
                    .Help("Enable logic to dump the contents of all CS43L22 registers.");

                Cs43l22Clkdebug = this.Config<bool>("CS43L22_CLKDEBUG")
                    .Prompt("CS43L22 clock analysis")
                    .Default(false)
                    .Help("Enable logic to analyze CS43L22 clock configuration.");
            }

            if (Symbols.Audio.Value)
            {
                AudioCs4344 = this.Config<bool>("AUDIO_CS4344")
                    .Prompt("CS4344 audio chip")
                    .Default(false)
                    .Help("Select to enable support for the CS4344 Audio codec by Cirrus Logic.\nThis chip is a lower level audio chip.. basically\nan exotic D-to-A.  It includes no built-in support for audio CODECS.");
            }

            if (AudioCs4344.Value)
            {
                Cs4344Inflight = this.Config<int>("CS4344_INFLIGHT")
                    .Prompt("CS4344 maximum in-flight audio buffers")
                    .Default(2);

                Cs4344MsgPrio = this.Config<int>("CS4344_MSG_PRIO")
                    .Prompt("CS4344 message priority")
                    .Default(1);

                Cs4344BufferSize = this.Config<int>("CS4344_BUFFER_SIZE")
                    .Prompt("CS4344 preferred buffer size")
                    .Default(8192);

                Cs4344NumBuffers = this.Config<int>("CS4344_NUM_BUFFERS")
                    .Prompt("CS4344 preferred number of buffers")
                    .Default(4);

                Cs4344WorkerStacksize = this.Config<int>("CS4344_WORKER_STACKSIZE")
                    .Prompt("CS4344 worker thread stack size")
                    .Default(768);
            }

            if (Symbols.Audio.Value)
            {
                AudioEs7210 = this.Config<bool>("AUDIO_ES7210")
                    .Prompt("ES7210 ADC codec chip")
                    .Default(false)
                    .Help("Select to enable support for the ES7210 4-channel ADC codec by\nEverest Semiconductor.\n\nNOTE: This driver also depends on both I2C and I2S support although\nthat dependency is not explicit here.");
            }

            if (AudioEs7210.Value)
            {
                Es7210Inflight = this.Config<int>("ES7210_INFLIGHT")
                    .Prompt("ES7210 maximum in-flight audio buffers")
                    .Default(2);

                Es7210BufferSize = this.Config<int>("ES7210_BUFFER_SIZE")
                    .Prompt("ES7210 preferred buffer size")
                    .Default(8192);

                Es7210NumBuffers = this.Config<int>("ES7210_NUM_BUFFERS")
                    .Prompt("ES7210 preferred number of buffers")
                    .Default(4);
            }

            if (Symbols.Audio.Value)
            {
                AudioEs8311 = this.Config<bool>("AUDIO_ES8311")
                    .Prompt("ES8311 codec chip")
                    .Default(false)
                    .Help("Select to enable support for the ES8311 Audio codec by Everest\nSemiconductor.\n\nNOTE: This driver also depends on both I2C and I2S support although\nthat dependency is not explicit here.");
            }

            if (AudioEs8311.Value)
            {
                Es8311InputInitvolume = this.Config<int>("ES8311_INPUT_INITVOLUME")
                    .Prompt("ES8311 initial input volume setting")
                    .Default(1000);

                Es8311OutputInitvolume = this.Config<int>("ES8311_OUTPUT_INITVOLUME")
                    .Prompt("ES8311 initial output volume setting")
                    .Default(400);

                SelectedMclkSource = this.Choice<MclkSource>(choice =>
                {
                    choice.Prompt("MCLK source");
                    choice.Default(MclkSource.Mclk);
                    choice.Help("Select the source of the MCLK signal.");

                    choice.Option(MclkSource.Mclk, "ES8311_SRC_MCLK", "From MCLK Pin");

                    choice.Option(MclkSource.Bclk, "ES8311_SRC_BCLK", "From BCLK Pin");
                });

                Es8311Inflight = this.Config<int>("ES8311_INFLIGHT")
                    .Prompt("ES8311 maximum in-flight audio buffers")
                    .Default(2);

                Es8311MsgPrio = this.Config<int>("ES8311_MSG_PRIO")
                    .Prompt("ES8311 message priority")
                    .Default(1);

                Es8311BufferSize = this.Config<int>("ES8311_BUFFER_SIZE")
                    .Prompt("ES8311 preferred buffer size")
                    .Default(8192);

                Es8311NumBuffers = this.Config<int>("ES8311_NUM_BUFFERS")
                    .Prompt("ES8311 preferred number of buffers")
                    .Default(4);

                Es8311WorkerStacksize = this.Config<int>("ES8311_WORKER_STACKSIZE")
                    .Prompt("ES8311 worker thread stack size")
                    .Default(2048);
            }

            if (Symbols.Audio.Value)
            {
                AudioEs8388 = this.Config<bool>("AUDIO_ES8388")
                    .Prompt("ES8388 codec chip")
                    .Default(false)
                    .Help("Select to enable support for the ES8388 Audio codec by Everest\nSemiconductor.\n\nNOTE: This driver also depends on both I2C and I2S support although\nthat dependency is not explicit here.");
                if (Symbols.AudioEs8388.Value)
                {
                    Symbols.AudioDriverSpecificBuffers.Value = true;
                }
            }

            if (AudioEs8388.Value)
            {
                Es8388InputInitvolume = this.Config<int>("ES8388_INPUT_INITVOLUME")
                    .Prompt("ES8388 initial input volume setting")
                    .Default(1000);

                Es8388OutputChannel = this.Config<int>("ES8388_OUTPUT_CHANNEL")
                    .Default(0, when: static () => Symbols.Es8388OutputChannelLine1.Value)
                    .Default(1, when: static () => Symbols.Es8388OutputChannelLine2.Value)
                    .Default(2, when: static () => Symbols.Es8388OutputChannelAll.Value);

                SelectedEs8388OutputChannel = this.Choice<Es8388OutputChannel2>(choice =>
                {
                    choice.Prompt("ES8388 output channel");
                    choice.Default(Es8388OutputChannel2.All);
                    choice.Help("Select the codec channel that will output audio.\nThe actual device that will reproduce the audio signal depends\non the board implementation.");

                    choice.Option(Es8388OutputChannel2.Line1, "ES8388_OUTPUT_CHANNEL_LINE1", "Line 1");

                    choice.Option(Es8388OutputChannel2.Line2, "ES8388_OUTPUT_CHANNEL_LINE2", "Line 2");

                    choice.Option(Es8388OutputChannel2.All, "ES8388_OUTPUT_CHANNEL_ALL", "Both");
                });

                Es8388OutputInitvolume = this.Config<int>("ES8388_OUTPUT_INITVOLUME")
                    .Prompt("ES8388 initial output volume setting")
                    .Default(400);

                Es8388InputChannel = this.Config<int>("ES8388_INPUT_CHANNEL")
                    .Default(0, when: static () => Symbols.Es8388InputChannelLine1.Value)
                    .Default(1, when: static () => Symbols.Es8388InputChannelLine2.Value)
                    .Default(3, when: static () => Symbols.Es8388InputChannelDifferential.Value);

                SelectedEs8388InputChannel = this.Choice<Es8388InputChannel2>(choice =>
                {
                    choice.Prompt("ES8388 input channel");
                    choice.Default(Es8388InputChannel2.Line1);
                    choice.Help("Select the codec channel that will input audio.\nThe actual device that will reproduce the audio signal depends\non the board implementation.\nThe \"Differential\" option will take the difference between the Line 1\nleft and right channels.");

                    choice.Option(Es8388InputChannel2.Line1, "ES8388_INPUT_CHANNEL_LINE1", "Line 1");

                    choice.Option(Es8388InputChannel2.Line2, "ES8388_INPUT_CHANNEL_LINE2", "Line 2");

                    choice.Option(Es8388InputChannel2.Differential, "ES8388_INPUT_CHANNEL_DIFFERENTIAL", "Differential");
                });

                Es8388Inflight = this.Config<int>("ES8388_INFLIGHT")
                    .Prompt("ES8388 maximum in-flight audio buffers")
                    .Default(2);

                Es8388MsgPrio = this.Config<int>("ES8388_MSG_PRIO")
                    .Prompt("ES8388 message priority")
                    .Default(1);

                Es8388BufferSize = this.Config<int>("ES8388_BUFFER_SIZE")
                    .Prompt("ES8388 preferred buffer size")
                    .Default(8192);

                Es8388NumBuffers = this.Config<int>("ES8388_NUM_BUFFERS")
                    .Prompt("ES8388 preferred number of buffers")
                    .Default(4);

                Es8388WorkerStacksize = this.Config<int>("ES8388_WORKER_STACKSIZE")
                    .Prompt("ES8388 worker thread stack size")
                    .Default(2048);

                if (Symbols.DebugFeatures.Value)
                {
                    Es8388Regdump = this.Config<bool>("ES8388_REGDUMP")
                        .Prompt("ES8388 register dump")
                        .Default(false)
                        .Help("Enable logic to dump the contents of all ES8388 registers.");
                }
            }

            if (Symbols.Audio.Value)
            {
                AudioWm8776 = this.Config<bool>("AUDIO_WM8776")
                    .Prompt("WM8776 audio chip")
                    .Default(false)
                    .Help("Select to enable support for the WM8776 Audio codec by Wolfson\nMicroelectonics.");
            }

            if (AudioWm8776.Value)
            {
                Wm8776Inflight = this.Config<int>("WM8776_INFLIGHT")
                    .Prompt("WM8776 maximum in-flight audio buffers")
                    .Default(2);

                Wm8776MsgPrio = this.Config<int>("WM8776_MSG_PRIO")
                    .Prompt("WM8776 message priority")
                    .Default(1);

                Wm8776WorkerStacksize = this.Config<int>("WM8776_WORKER_STACKSIZE")
                    .Prompt("WM8776 worker thread stack size")
                    .Default(768);

                Wm8776SwapHpout = this.Config<bool>("WM8776_SWAP_HPOUT")
                    .Prompt("Swap WM8776 HP out signals")
                    .Default(false);
            }

            if (Symbols.Audio.Value)
            {
                AudioWm8994 = this.Config<bool>("AUDIO_WM8994")
                    .Prompt("WM8994 audio chip")
                    .Default(false)
                    .Help("Select to enable support for the WM8994 Audio codec by Wolfson\nMicroelectonics.  This chip is a lower level audio chip.. basically\nan exotic D-to-A.  It includes no built-in support for audio CODECS\nThe WM8994 provides:\n\n        - Low power consumption\n        - High SNR\n        - Stereo digital microphone input\n        - Digital Dynamic Range Controller (compressor / limiter)\n        - Digital sidetone mixing\n        - Ground-referenced headphone driver\n        - Ground-referenced line outputs\n\nNOTE: This driver also depends on both I2C and I2S support although\nthat dependency is not explicit here.");
            }

            if (AudioWm8994.Value)
            {
                Wm8994Initvolume = this.Config<int>("WM8994_INITVOLUME")
                    .Prompt("WM8994 initial volume setting")
                    .Default(250);

                Wm8994Inflight = this.Config<int>("WM8994_INFLIGHT")
                    .Prompt("WM8994 maximum in-flight audio buffers")
                    .Default(2);

                Wm8994MsgPrio = this.Config<int>("WM8994_MSG_PRIO")
                    .Prompt("WM8994 message priority")
                    .Default(1);

                Wm8994BufferSize = this.Config<int>("WM8994_BUFFER_SIZE")
                    .Prompt("WM8994 preferred buffer size")
                    .Default(8192);

                Wm8994NumBuffers = this.Config<int>("WM8994_NUM_BUFFERS")
                    .Prompt("WM8994 preferred number of buffers")
                    .Default(4);

                Wm8994WorkerStacksize = this.Config<int>("WM8994_WORKER_STACKSIZE")
                    .Prompt("WM8994 worker thread stack size")
                    .Default(768);

                Wm8994Regdump = this.Config<bool>("WM8994_REGDUMP")
                    .Prompt("WM8994 register dump")
                    .Default(false)
                    .Help("Enable logic to dump the contents of all WM8994 registers.");

                Wm8994Clkdebug = this.Config<bool>("WM8994_CLKDEBUG")
                    .Prompt("WM8994 clock analysis")
                    .Default(false)
                    .Help("Enable logic to analyze WM8994 clock configuration.");
            }

            if (Symbols.Audio.Value)
            {
                AudioWm8904 = this.Config<bool>("AUDIO_WM8904")
                    .Prompt("WM8904 audio chip")
                    .Default(false)
                    .Help("Select to enable support for the WM8904 Audio codec by Wolfson\nMicroelectonics.  This chip is a lower level audio chip.. basically\nan exotic D-to-A.  It includes no built-in support for audio CODECS\nThe WM8904 provides:\n\n        - Low power consumption\n        - High SNR\n        - Stereo digital microphone input\n        - Digital Dynamic Range Controller (compressor / limiter)\n        - Digital sidetone mixing\n        - Ground-referenced headphone driver\n        - Ground-referenced line outputs\n\nNOTE: This driver also depends on both I2C and I2S support although\nthat dependency is not explicit here.");
            }

            if (AudioWm8904.Value)
            {
                Wm8904Initvolume = this.Config<int>("WM8904_INITVOLUME")
                    .Prompt("WM8904 initial volume setting")
                    .Default(250);

                Wm8904Inflight = this.Config<int>("WM8904_INFLIGHT")
                    .Prompt("WM8904 maximum in-flight audio buffers")
                    .Default(2);

                Wm8904MsgPrio = this.Config<int>("WM8904_MSG_PRIO")
                    .Prompt("WM8904 message priority")
                    .Default(1);

                Wm8904BufferSize = this.Config<int>("WM8904_BUFFER_SIZE")
                    .Prompt("WM8904 preferred buffer size")
                    .Default(8192);

                Wm8904NumBuffers = this.Config<int>("WM8904_NUM_BUFFERS")
                    .Prompt("WM8904 preferred number of buffers")
                    .Default(4);

                Wm8904WorkerStacksize = this.Config<int>("WM8904_WORKER_STACKSIZE")
                    .Prompt("WM8904 worker thread stack size")
                    .Default(768);

                Wm8904Regdump = this.Config<bool>("WM8904_REGDUMP")
                    .Prompt("WM8904 register dump")
                    .Default(false)
                    .Help("Enable logic to dump the contents of all WM8904 registers.");

                Wm8904Clkdebug = this.Config<bool>("WM8904_CLKDEBUG")
                    .Prompt("WM8904 clock analysis")
                    .Default(false)
                    .Help("Enable logic to analyze WM8904 clock configuration.");
            }

            if (Symbols.Audio.Value)
            {
                AudioNull = this.Config<bool>("AUDIO_NULL")
                    .Prompt("NULL audio device")
                    .Default(false)
                    .Help("A do-nothing audio device driver to simplify testing of audio\ndecoders.");
            }

            if (AudioNull.Value)
            {
                AudioNullMsgPrio = this.Config<int>("AUDIO_NULL_MSG_PRIO")
                    .Prompt("Null audio device message priority")
                    .Default(1);

                AudioNullBufferSize = this.Config<int>("AUDIO_NULL_BUFFER_SIZE")
                    .Prompt("Null audio device preferred buffer size")
                    .Default(8192);

                AudioNullNumBuffers = this.Config<int>("AUDIO_NULL_NUM_BUFFERS")
                    .Prompt("Null audio device preferred number of buffers")
                    .Default(4);

                AudioNullWorkerStacksize = this.Config<int>("AUDIO_NULL_WORKER_STACKSIZE")
                    .Prompt("Null audio device worker thread stack size")
                    .Default(768);
            }

            if (Symbols.Audio.Value)
            {
                if (Symbols.I2s.Value)
                {
                    AudioI2s = this.Config<bool>("AUDIO_I2S")
                        .Prompt("Audio I2S");
                }
            }

            if (Symbols.Audio.Value)
            {
                if (Symbols.Dma.Value)
                {
                    AudioDma = this.Config<bool>("AUDIO_DMA")
                        .Prompt("Audio DMA");
                    if (Symbols.AudioDma.Value)
                    {
                        Symbols.AudioDriverSpecificBuffers.Value = true;
                    }
                }
            }

            if (Symbols.Audio.Value)
            {
                AudioFake = this.Config<bool>("AUDIO_FAKE")
                    .Prompt("Fake audio device")
                    .Default(false)
                    .Help("A fake audio device driver to simplify testing of audio\ncapture and playback.");
            }

            if (AudioFake.Value)
            {
                FakeAudioDeviceParams = this.Config<string>("FAKE_AUDIO_DEVICE_PARAMS")
                    .Prompt("fake audio device params")
                    .Default("")
                    .Help("This is a params for fake audio device. The format like:\n{dev_name, playback, sample_rates[4], channels, format[4], period_time, periods}.\n\n- dev_name (string): pcm2c or pcm2p or others.\n- playback (bool): true or false.\n- sample_rates(uint32 array): {16000, 32000}.\n- channels  (uint8, {min_chan, max_chan}): {1, 2}.\n- format(uint8 array): {8,16,32}.\n- period_time(uint32): 100, unit ms.\n- periods    (uint32): 4, buffer cnt.\ne.g:\n        {\"pcm2c\", false, {8000, 16000, 44100}, {1, 2}, {16}, 100, 4},\n        {\"pcm2p\", true, {8000, 16000, 44100}, {1, 2}, {16}, 100, 4},");

                FakeAudioDataPath = this.Config<string>("FAKE_AUDIO_DATA_PATH")
                    .Prompt("fake audio device data path")
                    .Default("/data/")
                    .Help("This dir is used to store the audio file for virtual capture or playback device.\nThe filename for capture device should comply with the format \"devname_samplerate_channels_format.pcm\".\ne.g: pcm2c_16000_2_16.pcm.\nThe filename format of playback device is the same as capture device.\ne.g: pcm2p_16000_2_16.pcm.");

                AudioFakeMsgPrio = this.Config<int>("AUDIO_FAKE_MSG_PRIO")
                    .Prompt("Fake audio device message priority")
                    .Default(1);

                AudioFakeWorkerStacksize = this.Config<int>("AUDIO_FAKE_WORKER_STACKSIZE")
                    .Prompt("Fake audio device worker thread stack size")
                    .Default(768);
            }
        }
    }
}
