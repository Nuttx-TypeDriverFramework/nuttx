using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Stream;

internal sealed class StreamMenu : Menu
{
    public StreamCIOMenu CIO { get; private set; } = null!;

    internal StreamMenu()
    {
        CIO = this.Add(new StreamCIOMenu());
    }
}

internal sealed class StreamCIOMenu : Menu
{
    public Config<int> StreamLzfBlog { get; private set; } = null!;
    public Config<int> StreamOutBufferSize { get; private set; } = null!;
    public Config<int> StreamHexdumpBufferSize { get; private set; } = null!;
    public Config<int> StreamBase64BufferSize { get; private set; } = null!;

    internal StreamCIOMenu() : base("Stream C I/O")
    {
        if (Symbols.LibcLzf.Value)
        {
            StreamLzfBlog = this.Config<int>("STREAM_LZF_BLOG")
                .Prompt("Log2 of block size")
                .Default(10)
                .Range(static () => RuleValue.From("9"), static () => RuleValue.From("12"))
                .Help("This stream uses two buffers of size a little more than\n(1 << CONFIG_STREAM_LZF_BLOG) to compress and decompress data in\nchunks. Slightly better compression should be obtainable with larger\n\nNOTE:  This is a pairing option for using the decompression tool,\n       chunks must match with compression");
        }

        StreamOutBufferSize = this.Config<int>("STREAM_OUT_BUFFER_SIZE")
            .Prompt("Output stream buffer size")
            .Default(64);

        StreamHexdumpBufferSize = this.Config<int>("STREAM_HEXDUMP_BUFFER_SIZE")
            .Prompt("Output hexdump stream buffer size")
            .Default(128);

        StreamBase64BufferSize = this.Config<int>("STREAM_BASE64_BUFFER_SIZE")
            .Prompt("Output base64 stream buffer size")
            .Default(128);
    }
}
