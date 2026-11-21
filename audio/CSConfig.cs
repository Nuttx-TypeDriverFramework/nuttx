using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Audio;

internal sealed class AudioMenu : Menu
{
    public Config<bool> Audio { get; private set; } = null!;
    public Config<bool> AudioComp { get; private set; } = null!;
    public Config<bool> AudioMultiSession { get; private set; } = null!;
    public AudioBufferConfigurationMenu BufferConfiguration { get; private set; } = null!;
    public AudioSupportedAudioFormatsMenu SupportedAudioFormats { get; private set; } = null!;
    public AudioExcludeSpecificAudioFeaturesMenu ExcludeSpecificAudioFeatures { get; private set; } = null!;
    public Config<bool> AudioCustomDevPath { get; private set; } = null!;
    public Config<bool> AudioDevRoot { get; private set; } = null!;
    public Config<string> AudioDevPath { get; private set; } = null!;
    public Config<bool> AudioMixer { get; private set; } = null!;
    public Config<bool> AudioMidiSynth { get; private set; } = null!;
    public Config<bool> AudioOutputJackControl { get; private set; } = null!;
    public Config<bool> AudioFont { get; private set; } = null!;

    internal AudioMenu()
    {
        Audio = this.Config<bool>("AUDIO")
            .Prompt("Audio Support")
            .Default(false)
            .Help("Enables overall support for Audio library.");

        if (Audio.Value)
        {
            AudioComp = this.Config<bool>("AUDIO_COMP")
                .Prompt("Support audio composition")
                .Default(false)
                .Help("Composite several lower level audio devices into big one.");

            AudioMultiSession = this.Config<bool>("AUDIO_MULTI_SESSION")
                .Prompt("Support multiple sessions")
                .Default(false)
                .Help("Some audio devices, such as USB attached sound cards, may support more\nthan one streaming session at a time (each with one or more audio channels).\nSelecting this feature adds support for tracking multiple concurrent\nsessions with the lower-level audio devices.");

            BufferConfiguration = this.Add(new AudioBufferConfigurationMenu());

            SupportedAudioFormats = this.Add(new AudioSupportedAudioFormatsMenu());

            ExcludeSpecificAudioFeatures = this.Add(new AudioExcludeSpecificAudioFeaturesMenu());

            AudioCustomDevPath = this.Config<bool>("AUDIO_CUSTOM_DEV_PATH")
                .Prompt("Use custom device path")
                .Default(false)
                .Help("By default, all audio devices on the target are are registered in the\n/dev/audio directory.  Select this option to change the default location\nfor the device registration.");

            if (AudioCustomDevPath.Value)
            {
                AudioDevRoot = this.Config<bool>("AUDIO_DEV_ROOT")
                    .Prompt("Place audio devices in /dev")
                    .Default(false)
                    .Help("This option causes all device entries to appear in /dev with all the\nother device entries.  This option generates the smallest code and\nRAM footprint.");

                if (!AudioDevRoot.Value)
                {
                    AudioDevPath = this.Config<string>("AUDIO_DEV_PATH")
                        .Prompt("Base path for Audio devices")
                        .Default("/dev/audio")
                        .Help("The path on the target where audio devices are registered.  The default\nis to place all audio devices in the /dev/audio/ directory.");
                }
            }

            if (Symbols.AudioPlanned.Raw)
            {
                AudioMixer = this.Config<bool>("AUDIO_MIXER")
                    .Prompt("Planned - Enable support for the software based Audio Mixer")
                    .Default(false)
                    .Help("The Audio mixer is a software-only based component that can be used\nto perform audio channel or device mixing.");

                AudioMidiSynth = this.Config<bool>("AUDIO_MIDI_SYNTH")
                    .Prompt("Planned - Enable support for the software-based MIDI synthesizer")
                    .Default(false)
                    .Help("Builds a simple MIDI synthesizer.");

                AudioOutputJackControl = this.Config<bool>("AUDIO_OUTPUT_JACK_CONTROL")
                    .Prompt("Planned - Enable support for output jack control")
                    .Default(false)
                    .Help("Builds a simple MIDI synthesizer.");

                AudioFont = this.Config<bool>("AUDIO_FONT")
                    .Prompt("Planned - Enable support for the Audio Font")
                    .Default(false)
                    .Help("The Audio font provides common audio symbols.");
            }
        }
    }
}

internal sealed class AudioBufferConfigurationMenu : Menu
{
    public Config<bool> AudioLargeBuffers { get; private set; } = null!;
    public Config<int> AudioNumBuffers { get; private set; } = null!;
    public Config<int> AudioBufferNumbytes { get; private set; } = null!;
    public Config<bool> AudioDriverSpecificBuffers { get; private set; } = null!;

    internal AudioBufferConfigurationMenu() : base("Audio Buffer Configuration")
    {
        AudioLargeBuffers = this.Config<bool>("AUDIO_LARGE_BUFFERS")
            .Prompt("Support Audio Buffers with greater than 65K samples")
            .Default(false)
            .Help("By default, the Audio Pipeline Buffers use a 16-bit max sample count, limiting\nthe number of samples per buffer to 65K.  Enable this option to specify a\n32-bit max sample count for increased samples / buffer capability.\nchannel capability.");

        AudioNumBuffers = this.Config<int>("AUDIO_NUM_BUFFERS")
            .Prompt("Number of buffers for audio processing")
            .Default(2)
            .Help("Specifies the number of buffers to allocate for audio processing.\nIf Driver Specified buffer sizes is enabled (below), then the\nlow-level drivers will have the opportunity to override this\nvalue.");

        AudioBufferNumbytes = this.Config<int>("AUDIO_BUFFER_NUMBYTES")
            .Prompt("Size of each audio buffer for audio processing")
            .Default(8192)
            .Help("Specifies the allocation size for each audio buffer\nIf Driver Specified buffer sizes is enabled (below), then the\nlow-level drivers will have the opportunity to override this\nvalue.");

        AudioDriverSpecificBuffers = this.Config<bool>("AUDIO_DRIVER_SPECIFIC_BUFFERS")
            .Prompt("Support for Driver specified buffer sizes")
            .Default(false)
            .Help("By default, the Audio system uses the same size and number of buffers\nregardless of the specific audio device in use.  Specifying 'y' here\nadds extra code which allows the lower-level audio device to specify\na particular size and number of buffers.");
    }
}

internal sealed class AudioSupportedAudioFormatsMenu : Menu
{
    public Config<bool> AudioFormatAc3 { get; private set; } = null!;
    public Config<bool> AudioFormatDts { get; private set; } = null!;
    public Config<bool> AudioFormatPcm { get; private set; } = null!;
    public Config<bool> AudioFormatRaw { get; private set; } = null!;
    public Config<bool> AudioFormatMp3 { get; private set; } = null!;
    public Config<bool> AudioFormatSbc { get; private set; } = null!;
    public Config<bool> AudioFormatMidi { get; private set; } = null!;
    public Config<bool> AudioFormatWma { get; private set; } = null!;
    public Config<bool> AudioFormatOggVorbis { get; private set; } = null!;
    public Config<bool> AudioFormatAmr { get; private set; } = null!;
    public Config<bool> AudioFormatOpus { get; private set; } = null!;

    internal AudioSupportedAudioFormatsMenu() : base("Supported Audio Formats")
    {
        AudioFormatAc3 = this.Config<bool>("AUDIO_FORMAT_AC3")
            .Prompt("AC3 Format")
            .Default(false)
            .Help("Build in support for AC3 (Dolby Digital) Audio format.");

        AudioFormatDts = this.Config<bool>("AUDIO_FORMAT_DTS")
            .Prompt("DTS Format")
            .Default(false)
            .Help("Add in support for DTS format.");

        AudioFormatPcm = this.Config<bool>("AUDIO_FORMAT_PCM")
            .Prompt("PCM Audio")
            .Default(true)
            .Help("Build in support for PCM Audio format.");

        if (AudioFormatPcm.Value)
        {
            AudioFormatRaw = this.Config<bool>("AUDIO_FORMAT_RAW")
                .Prompt("Raw mode")
                .Default(false)
                .Help("Raw mode makes the PCM decoder skip trying to parse received\ndata for a PCM header. All data is sent to the audio driver\ndirectly.");
        }

        AudioFormatMp3 = this.Config<bool>("AUDIO_FORMAT_MP3")
            .Prompt("MPEG 3 Layer 1")
            .Default(true)
            .Help("Build in support for MP3 Audio format.");

        AudioFormatSbc = this.Config<bool>("AUDIO_FORMAT_SBC")
            .Prompt("Bluetooth SubBand Coding")
            .Default(true)
            .Help("Build in support for SBC Audio format.");

        AudioFormatMidi = this.Config<bool>("AUDIO_FORMAT_MIDI")
            .Prompt("Midi Format")
            .Default(false)
            .Help("Add in support for MIDI format.");

        AudioFormatWma = this.Config<bool>("AUDIO_FORMAT_WMA")
            .Prompt("WMA Format (see copyright notice)")
            .Default(false)
            .Help("Add in support for Microsoft Windows Media format.");

        AudioFormatOggVorbis = this.Config<bool>("AUDIO_FORMAT_OGG_VORBIS")
            .Prompt("Ogg Vorbis format")
            .Default(false)
            .Help("Build in support for the Open Source Ogg Vorbis format.");

        AudioFormatAmr = this.Config<bool>("AUDIO_FORMAT_AMR")
            .Prompt("AMR Format")
            .Default(true)
            .Help("Build in support for AMR Audio format.");

        AudioFormatOpus = this.Config<bool>("AUDIO_FORMAT_OPUS")
            .Prompt("OPUS Format")
            .Default(true)
            .Help("Build in support for OPUS Audio format.");
    }
}

internal sealed class AudioExcludeSpecificAudioFeaturesMenu : Menu
{
    public Config<bool> AudioExcludeVolume { get; private set; } = null!;
    public Config<bool> AudioExcludeBalance { get; private set; } = null!;
    public Config<bool> AudioExcludeEqualizer { get; private set; } = null!;
    public Config<int> AudioEqualizerNbands { get; private set; } = null!;
    public Config<bool> AudioExcludeTone { get; private set; } = null!;
    public Config<bool> AudioExcludePauseResume { get; private set; } = null!;
    public Config<bool> AudioExcludeStop { get; private set; } = null!;
    public Config<bool> AudioExcludeFforward { get; private set; } = null!;
    public Config<bool> AudioExcludeRewind { get; private set; } = null!;

    internal AudioExcludeSpecificAudioFeaturesMenu() : base("Exclude Specific Audio Features")
    {
        AudioExcludeVolume = this.Config<bool>("AUDIO_EXCLUDE_VOLUME")
            .Prompt("Exclude volume controls")
            .Default(false)
            .Help("Exclude building support for changing the playback volume.");

        AudioExcludeBalance = this.Config<bool>("AUDIO_EXCLUDE_BALANCE")
            .Prompt("Exclude balance controls")
            .Default(false)
            .Help("Exclude building support for changing the balance.");

        AudioExcludeEqualizer = this.Config<bool>("AUDIO_EXCLUDE_EQUALIZER")
            .Prompt("Exclude equalizer controls")
            .Default(true)
            .Help("Exclude building support for setting equalization.");

        if (!AudioExcludeEqualizer.Value)
        {
            AudioEqualizerNbands = this.Config<int>("AUDIO_EQUALIZER_NBANDS")
                .Prompt("Number of equalizer bands")
                .Default(8)
                .Help("If equalizer support is not excluded, then it will be necessary to\nprovide the (maximum) number of equalization bands to be supported.");
        }

        AudioExcludeTone = this.Config<bool>("AUDIO_EXCLUDE_TONE")
            .Prompt("Exclude tone (bass and treble) controls")
            .Default(() => !AudioExcludeEqualizer.Value)
            .Help("Exclude building support for changing the bass and treble.  Normally\nyou would not select both tone controls and equalizer support unless\nyour underlying hardware supports both options.");

        AudioExcludePauseResume = this.Config<bool>("AUDIO_EXCLUDE_PAUSE_RESUME")
            .Prompt("Exclude pause and resume controls")
            .Default(false)
            .Help("Exclude building support for pausing and resuming audio files\nonce they are submitted.  If the sound system is being used to play\nshort system notification or error type sounds that typically only\nlast a second or two, then there is no need (or chance) to pause or\nresume sound playback once it has started.");

        AudioExcludeStop = this.Config<bool>("AUDIO_EXCLUDE_STOP")
            .Prompt("Exclude stop playback controls")
            .Default(false)
            .Help("Exclude building support for stopping audio files once they are\nsubmitted.  If the sound system is being used to play short system\nnotification or error type sounds that typically only last a second\nor two, then there is no need (or chance) to stop the sound\nplayback once it has started.");

        AudioExcludeFforward = this.Config<bool>("AUDIO_EXCLUDE_FFORWARD")
            .Prompt("Exclude fast forward controls")
            .Default(() => AudioExcludeStop.Value)
            .Help("Exclude building support for fast forwarding through audio files\nonce they are submitted.  Selecting this option would only make\nif the underlying audio decoding logic is capable of sub-sampling\nin the stream of audio data.");

        AudioExcludeRewind = this.Config<bool>("AUDIO_EXCLUDE_REWIND")
            .Prompt("Exclude rewind controls")
            .Default(true)
            .Help("Rewind may be supported by some audio devices, but not the typical\ndevice that receives a non-seekable, stream of audio buffers.");
    }
}
