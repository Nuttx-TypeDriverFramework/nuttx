using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Lzf;

internal sealed class LzfMenu : Menu
{
    public enum CompressionOptions { Small, Fast, Fastest }
    public Config<bool> LibcLzf { get; private set; } = null!;
    public Choice<CompressionOptions> SelectedCompressionOptions { get; private set; } = null!;
    public Config<int> LibcLzfHlog { get; private set; } = null!;
    public Config<bool> LibcLzfAlign { get; private set; } = null!;

    internal LzfMenu()
    {
        LibcLzf = this.Config<bool>("LIBC_LZF")
            .Prompt("LZF compression")
            .Default(false)
            .Help("Enable the LZF compression library from Marc Alexander Lehmann");

        if (LibcLzf.Value)
        {
            SelectedCompressionOptions = this.Choice<CompressionOptions>(choice =>
            {
                choice.Prompt("Compression options");
                choice.Default(CompressionOptions.Small);
                choice.Help("Trade-offs between faster and smaller compression.  These sections\nhave no effect on decompression.");

                choice.Option(CompressionOptions.Small, "LIBC_LZF_SMALL", "Better compression");

                choice.Option(CompressionOptions.Fast, "LIBC_LZF_FAST", "Faster compression");

                choice.Option(CompressionOptions.Fastest, "LIBC_LZF_FASTEST", "Fastest compression");
            });

            LibcLzfHlog = this.Config<int>("LIBC_LZF_HLOG")
                .Prompt("Log2 Hash table size")
                .Default(13)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("22"))
                .Help("Size of hashtable is (1 << HLOG) * sizeof (char *).  Decompression is\nindependent of the hash table size the difference between 15 and 14 is\nvery small for small blocks (and 14 is usually a bit faster).  For a\nlow-memory/faster configuration, use HLOG == 13;  For best compression,\nuse 15 or 16 (or more, up to 22).\n\nMemory usage for the hash table will be approximately:\n\n        4 * (1 << CONFIG_LIBC_LZF_HLOG)\n\nFor the default setting of 13, this is 32Kb.  A setting of 12 would\nbe half that or about 16Kb.\n\nThe application calling lzf_compress() must provide the hash table to\nthe compressor and may allocate that memory in the most efficient way\nfor the application.  The hash table is not necessary if your application\nonly decompresses.");

            LibcLzfAlign = this.Config<bool>("LIBC_LZF_ALIGN")
                .Prompt("Strict alignment")
                .Default(true)
                .Help("Unconditionally aligning does not cost very much, so do it if unsure.");
        }
    }
}
