using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libnx.Nxfonts;

internal sealed class NxfontsMenu : Menu
{
    public Config<bool> Nxfonts { get; private set; } = null!;
    public NxfontsFontSelectionsMenu FontSelections { get; private set; } = null!;
    public NxfontsFontCachePixelDepthsMenu FontCachePixelDepths { get; private set; } = null!;

    internal NxfontsMenu()
    {
        Nxfonts = this.Config<bool>("NXFONTS")
            .Prompt("Bitmap Font Support")
            .Default(false)
            .Help("Enable support for bitmap fonts, the fonter rendering library, and a\nfont cache.");
        if (Symbols.Nxfonts.Value)
        {
            Symbols.Nxglib.Value = true;
        }

        if (Nxfonts.Value)
        {
            FontSelections = this.Add(new NxfontsFontSelectionsMenu());
        }

        FontCachePixelDepths = this.Add(new NxfontsFontCachePixelDepthsMenu());
    }
}

internal sealed class NxfontsFontSelectionsMenu : Menu
{
    public Config<int> NxfontsCharbits { get; private set; } = null!;
    public Config<bool> NxfontMono5x8 { get; private set; } = null!;
    public Config<bool> NxfontSans17x22 { get; private set; } = null!;
    public Config<bool> NxfontSans20x26 { get; private set; } = null!;
    public Config<bool> NxfontSans23x27 { get; private set; } = null!;
    public Config<bool> NxfontSans22x29 { get; private set; } = null!;
    public Config<bool> NxfontSans28x37 { get; private set; } = null!;
    public Config<bool> NxfontSans39x48 { get; private set; } = null!;
    public Config<bool> NxfontSans17x23b { get; private set; } = null!;
    public Config<bool> NxfontSans20x27b { get; private set; } = null!;
    public Config<bool> NxfontSans22x29b { get; private set; } = null!;
    public Config<bool> NxfontSans28x37b { get; private set; } = null!;
    public Config<bool> NxfontSans40x49b { get; private set; } = null!;
    public Config<bool> NxfontSerif22x29 { get; private set; } = null!;
    public Config<bool> NxfontSerif29x37 { get; private set; } = null!;
    public Config<bool> NxfontSerif38x48 { get; private set; } = null!;
    public Config<bool> NxfontSerif22x28b { get; private set; } = null!;
    public Config<bool> NxfontSerif27x38b { get; private set; } = null!;
    public Config<bool> NxfontSerif38x49b { get; private set; } = null!;
    public Config<bool> NxfontPixelUnicode { get; private set; } = null!;
    public Config<bool> NxfontPixelLcdMachine { get; private set; } = null!;
    public Config<bool> NxfontX11MiscFixed4x6 { get; private set; } = null!;
    public Config<bool> NxfontX11MiscFixed5x7 { get; private set; } = null!;
    public Config<bool> NxfontX11MiscFixed5x8 { get; private set; } = null!;
    public Config<bool> NxfontX11MiscFixed6x9 { get; private set; } = null!;
    public Config<bool> NxfontX11MiscFixed6x10 { get; private set; } = null!;
    public Config<bool> NxfontX11MiscFixed6x12 { get; private set; } = null!;
    public Config<bool> NxfontX11MiscFixed6x13 { get; private set; } = null!;
    public Config<bool> NxfontX11MiscFixed6x13b { get; private set; } = null!;
    public Config<bool> NxfontX11MiscFixed6x13o { get; private set; } = null!;
    public Config<bool> NxfontX11MiscFixed7x13 { get; private set; } = null!;
    public Config<bool> NxfontX11MiscFixed7x13b { get; private set; } = null!;
    public Config<bool> NxfontX11MiscFixed7x13o { get; private set; } = null!;
    public Config<bool> NxfontX11MiscFixed7x14 { get; private set; } = null!;
    public Config<bool> NxfontX11MiscFixed7x14b { get; private set; } = null!;
    public Config<bool> NxfontX11MiscFixed8x13 { get; private set; } = null!;
    public Config<bool> NxfontX11MiscFixed8x13b { get; private set; } = null!;
    public Config<bool> NxfontX11MiscFixed8x13o { get; private set; } = null!;
    public Config<bool> NxfontX11MiscFixed9x15 { get; private set; } = null!;
    public Config<bool> NxfontX11MiscFixed9x15b { get; private set; } = null!;
    public Config<bool> NxfontX11MiscFixed9x18 { get; private set; } = null!;
    public Config<bool> NxfontX11MiscFixed9x18b { get; private set; } = null!;
    public Config<bool> NxfontX11MiscFixed10x20 { get; private set; } = null!;
    public Config<bool> NxfontTomThumb4x6 { get; private set; } = null!;

    internal NxfontsFontSelectionsMenu() : base("Font Selections")
    {
        NxfontsCharbits = this.Config<int>("NXFONTS_CHARBITS")
            .Prompt("Bits in Character Set")
            .Default(7)
            .Range(static () => RuleValue.From("7"), static () => RuleValue.From("8"))
            .Help("The number of bits in the character set.  Current options are only 7 and 8.\nThe default is 7.");

        NxfontMono5x8 = this.Config<bool>("NXFONT_MONO5X8")
            .Prompt("Mono 5x8")
            .Default(false)
            .Help("Tiny mono-spaced 5x8 font (font ID FONTID_MONO5X8 = 18)");

        NxfontSans17x22 = this.Config<bool>("NXFONT_SANS17X22")
            .Prompt("Sans 17x22")
            .Default(false)
            .Help("This option enables support for a tiny, 17x22 san serif font\n(font ID FONTID_SANS17X22 == 14).");

        NxfontSans20x26 = this.Config<bool>("NXFONT_SANS20X26")
            .Prompt("Sans 20x26")
            .Default(false)
            .Help("This option enables support for a tiny, 20x26 san serif font\n(font ID FONTID_SANS20X26 == 15).");

        NxfontSans23x27 = this.Config<bool>("NXFONT_SANS23X27")
            .Prompt("Sans 23x27")
            .Default(false)
            .Help("This option enables support for a tiny, 23x27 san serif font\n(font ID FONTID_SANS23X27 == 1).");

        NxfontSans22x29 = this.Config<bool>("NXFONT_SANS22X29")
            .Prompt("Sans 22x29")
            .Default(false)
            .Help("This option enables support for a small, 22x29 san serif font\n(font ID FONTID_SANS22X29 == 2).");

        NxfontSans28x37 = this.Config<bool>("NXFONT_SANS28X37")
            .Prompt("Sans 28x37")
            .Default(false)
            .Help("This option enables support for a medium, 28x37 san serif font\n(font ID FONTID_SANS28X37 == 3).");

        NxfontSans39x48 = this.Config<bool>("NXFONT_SANS39X48")
            .Prompt("Sans 39x48")
            .Default(false)
            .Help("This option enables support for a large, 39x48 san serif font\n(font ID FONTID_SANS39X48 == 4).");

        NxfontSans17x23b = this.Config<bool>("NXFONT_SANS17X23B")
            .Prompt("Sans 17x23 Bold")
            .Default(false)
            .Help("This option enables support for a tiny, 17x23 san serif bold font\n(font ID FONTID_SANS17X23B == 16).");

        NxfontSans20x27b = this.Config<bool>("NXFONT_SANS20X27B")
            .Prompt("Sans 20x27 Bold")
            .Default(false)
            .Help("This option enables support for a tiny, 20x27 san serif bold font\n(font ID FONTID_SANS20X27B == 17).");

        NxfontSans22x29b = this.Config<bool>("NXFONT_SANS22X29B")
            .Prompt("Sans 22x29 Bold")
            .Default(false)
            .Help("This option enables support for a small, 22x29 san serif bold font\n(font ID FONTID_SANS22X29B == 5).");

        NxfontSans28x37b = this.Config<bool>("NXFONT_SANS28X37B")
            .Prompt("Sans 28x37 Bold")
            .Default(false)
            .Help("This option enables support for a medium, 28x37 san serif bold font\n(font ID FONTID_SANS28X37B == 6).");

        NxfontSans40x49b = this.Config<bool>("NXFONT_SANS40X49B")
            .Prompt("Sans 40x49 Bold")
            .Default(false)
            .Help("This option enables support for a large, 40x49 san serif bold font\n(font ID FONTID_SANS40X49B == 7).");

        NxfontSerif22x29 = this.Config<bool>("NXFONT_SERIF22X29")
            .Prompt("Serif 22x29")
            .Default(false)
            .Help("This option enables support for a small, 22x29 font (with serifs)\n(font ID FONTID_SERIF22X29 == 8).");

        NxfontSerif29x37 = this.Config<bool>("NXFONT_SERIF29X37")
            .Prompt("Serif 29x37")
            .Default(false)
            .Help("This option enables support for a medium, 29x37 font (with serifs)\n(font ID FONTID_SERIF29X37 == 9).");

        NxfontSerif38x48 = this.Config<bool>("NXFONT_SERIF38X48")
            .Prompt("Serif 38x48")
            .Default(false)
            .Help("This option enables support for a large, 38x48 font (with serifs)\n(font ID FONTID_SERIF38X48 == 10).");

        NxfontSerif22x28b = this.Config<bool>("NXFONT_SERIF22X28B")
            .Prompt("Serif 22x28 Bold")
            .Default(false)
            .Help("This option enables support for a small, 27x38 bold font (with serifs)\n(font ID FONTID_SERIF22X28B == 11).");

        NxfontSerif27x38b = this.Config<bool>("NXFONT_SERIF27X38B")
            .Prompt("Serif 27x38 Bold")
            .Default(false)
            .Help("This option enables support for a medium, 27x38 bold font (with serifs)\n(font ID FONTID_SERIF27X38B == 12).");

        NxfontSerif38x49b = this.Config<bool>("NXFONT_SERIF38X49B")
            .Prompt("Serif 38x49 Bold")
            .Default(false)
            .Help("This option enables support for a large, 38x49 bold font (with serifs)\n(font ID FONTID_SERIF38X49B == 13).");

        NxfontPixelUnicode = this.Config<bool>("NXFONT_PIXEL_UNICODE")
            .Prompt("Pixel UniCode")
            .Default(false)
            .Help("This option enables support for a small LCD, The \"Pixel UniCode\"\n(font ID FONTID_PIXEL_UNICODE == 19).");

        NxfontPixelLcdMachine = this.Config<bool>("NXFONT_PIXEL_LCD_MACHINE")
            .Prompt("Pixel lcd machine")
            .Default(false)
            .Help("This option enables support for a small LCD, The \"Pixel lcd machine\"\n(font ID FONTID_PIXEL_LCD_MACHINE == 20).");

        NxfontX11MiscFixed4x6 = this.Config<bool>("NXFONT_X11_MISC_FIXED_4X6")
            .Prompt("x11 misc fixed 4x6")
            .Default(false)
            .Help("This option enables support for a \"x11-misc-fixed-4x6\".\n(font ID FONTID_X11_MISC_FIXED_4X6 == 21).");

        NxfontX11MiscFixed5x7 = this.Config<bool>("NXFONT_X11_MISC_FIXED_5X7")
            .Prompt("x11 misc fixed 5x7")
            .Default(false)
            .Help("This option enables support for a \"x11-misc-fixed-5x7\".\n(font ID FONTID_X11_MISC_FIXED_5X7 == 22).");

        NxfontX11MiscFixed5x8 = this.Config<bool>("NXFONT_X11_MISC_FIXED_5X8")
            .Prompt("x11 misc fixed 5x8")
            .Default(false)
            .Help("This option enables support for a \"x11-misc-fixed-5x8\".\n(font ID FONTID_X11_MISC_FIXED_5X8 == 23).");

        NxfontX11MiscFixed6x9 = this.Config<bool>("NXFONT_X11_MISC_FIXED_6X9")
            .Prompt("x11 misc fixed 6x9")
            .Default(false)
            .Help("This option enables support for a \"x11-misc-fixed-6x9\".\n(font ID FONTID_X11_MISC_FIXED_6X9 == 24).");

        NxfontX11MiscFixed6x10 = this.Config<bool>("NXFONT_X11_MISC_FIXED_6X10")
            .Prompt("x11 misc fixed 6x10")
            .Default(false)
            .Help("This option enables support for a \"x11-misc-fixed-6x10\".\n(font ID FONTID_X11_MISC_FIXED_6X10 == 25).");

        NxfontX11MiscFixed6x12 = this.Config<bool>("NXFONT_X11_MISC_FIXED_6X12")
            .Prompt("x11 misc fixed 6x12")
            .Default(false)
            .Help("This option enables support for a \"x11-misc-fixed-6x12\".\n(font ID FONTID_X11_MISC_FIXED_6X12 == 26).");

        NxfontX11MiscFixed6x13 = this.Config<bool>("NXFONT_X11_MISC_FIXED_6X13")
            .Prompt("x11 misc fixed 6x13")
            .Default(false)
            .Help("This option enables support for a \"x11-misc-fixed-6x13\".\n(font ID FONTID_X11_MISC_FIXED_6X13 == 27).");

        NxfontX11MiscFixed6x13b = this.Config<bool>("NXFONT_X11_MISC_FIXED_6X13B")
            .Prompt("x11 misc fixed 6x13B")
            .Default(false)
            .Help("This option enables support for a \"x11-misc-fixed-6x13B\".\n(font ID FONTID_X11_MISC_FIXED_6X13B == 28).");

        NxfontX11MiscFixed6x13o = this.Config<bool>("NXFONT_X11_MISC_FIXED_6X13O")
            .Prompt("x11 misc fixed 6x13O")
            .Default(false)
            .Help("This option enables support for a \"x11-misc-fixed-6x13O\".\n(font ID FONTID_X11_MISC_FIXED_6X13O == 29).");

        NxfontX11MiscFixed7x13 = this.Config<bool>("NXFONT_X11_MISC_FIXED_7X13")
            .Prompt("x11 misc fixed 7x13")
            .Default(false)
            .Help("This option enables support for a \"x11-misc-fixed-7x13\".\n(font ID FONTID_X11_MISC_FIXED_7X13 == 30).");

        NxfontX11MiscFixed7x13b = this.Config<bool>("NXFONT_X11_MISC_FIXED_7X13B")
            .Prompt("x11 misc fixed 7x13B")
            .Default(false)
            .Help("This option enables support for a \"x11-misc-fixed-7x13B\".\n(font ID FONTID_X11_MISC_FIXED_7X13B == 31).");

        NxfontX11MiscFixed7x13o = this.Config<bool>("NXFONT_X11_MISC_FIXED_7X13O")
            .Prompt("x11 misc fixed 7x13O")
            .Default(false)
            .Help("This option enables support for a \"x11-misc-fixed-7x13O\".\n(font ID FONTID_X11_MISC_FIXED_7X13O == 32).");

        NxfontX11MiscFixed7x14 = this.Config<bool>("NXFONT_X11_MISC_FIXED_7X14")
            .Prompt("x11 misc fixed 7x14")
            .Default(false)
            .Help("This option enables support for a \"x11-misc-fixed-7x14\".\n(font ID FONTID_X11_MISC_FIXED_7X14 == 33).");

        NxfontX11MiscFixed7x14b = this.Config<bool>("NXFONT_X11_MISC_FIXED_7X14B")
            .Prompt("x11 misc fixed 7x14B")
            .Default(false)
            .Help("This option enables support for a \"x11-misc-fixed-7x14B\".\n(font ID FONTID_X11_MISC_FIXED_7X14B == 34).");

        NxfontX11MiscFixed8x13 = this.Config<bool>("NXFONT_X11_MISC_FIXED_8X13")
            .Prompt("x11 misc fixed 8x13")
            .Default(false)
            .Help("This option enables support for a \"x11-misc-fixed-8x13\".\n(font ID FONTID_X11_MISC_FIXED_8X13 == 35).");

        NxfontX11MiscFixed8x13b = this.Config<bool>("NXFONT_X11_MISC_FIXED_8X13B")
            .Prompt("x11 misc fixed 8x13B")
            .Default(false)
            .Help("This option enables support for a \"x11-misc-fixed-8x13B\".\n(font ID FONTID_X11_MISC_FIXED_8X13B == 36).");

        NxfontX11MiscFixed8x13o = this.Config<bool>("NXFONT_X11_MISC_FIXED_8X13O")
            .Prompt("x11 misc fixed 8x13O")
            .Default(false)
            .Help("This option enables support for a \"x11-misc-fixed-8x13O\".\n(font ID FONTID_X11_MISC_FIXED_8X13O == 37).");

        NxfontX11MiscFixed9x15 = this.Config<bool>("NXFONT_X11_MISC_FIXED_9X15")
            .Prompt("x11 misc fixed 9x15")
            .Default(false)
            .Help("This option enables support for a \"x11-misc-fixed-9x15\".\n(font ID FONTID_X11_MISC_FIXED_9X15 == 38).");

        NxfontX11MiscFixed9x15b = this.Config<bool>("NXFONT_X11_MISC_FIXED_9X15B")
            .Prompt("x11 misc fixed 9x15B")
            .Default(false)
            .Help("This option enables support for a \"x11-misc-fixed-9x15B\".\n(font ID FONTID_X11_MISC_FIXED_9X15B == 39).");

        NxfontX11MiscFixed9x18 = this.Config<bool>("NXFONT_X11_MISC_FIXED_9X18")
            .Prompt("x11 misc fixed 9x18")
            .Default(false)
            .Help("This option enables support for a \"x11-misc-fixed-9x18\".\n(font ID FONTID_X11_MISC_FIXED_9X18 == 40).");

        NxfontX11MiscFixed9x18b = this.Config<bool>("NXFONT_X11_MISC_FIXED_9X18B")
            .Prompt("x11 misc fixed 9x18B")
            .Default(false)
            .Help("This option enables support for a \"x11-misc-fixed-9x18B\".\n(font ID FONTID_X11_MISC_FIXED_9X18B == 41).");

        NxfontX11MiscFixed10x20 = this.Config<bool>("NXFONT_X11_MISC_FIXED_10X20")
            .Prompt("x11 misc fixed 10x20")
            .Default(false)
            .Help("This option enables support for a \"x11-misc-fixed-10x20\".\n(font ID FONTID_X11_MISC_FIXED_10X20 == 42).");

        NxfontTomThumb4x6 = this.Config<bool>("NXFONT_TOM_THUMB_4X6")
            .Prompt("Tom Thumb Monospace 4x6")
            .Default(false)
            .Help("This option enables support for a small, 3x5 font (with blank space\npadding to 4x6) (font ID FONTID_TOM_THUMB_4X6 == 43).");
    }
}

internal sealed class NxfontsFontCachePixelDepthsMenu : Menu
{
    public Config<bool> NxfontsDisable1bpp { get; private set; } = null!;
    public Config<bool> NxfontsDisable2bpp { get; private set; } = null!;
    public Config<bool> NxfontsDisable4bpp { get; private set; } = null!;
    public Config<bool> NxfontsDisable8bpp { get; private set; } = null!;
    public Config<bool> NxfontsDisable16bpp { get; private set; } = null!;
    public Config<bool> NxfontsDisable24bpp { get; private set; } = null!;
    public Config<bool> NxfontsDisable32bpp { get; private set; } = null!;
    public Config<bool> NxfontsPackedmsfirst { get; private set; } = null!;

    internal NxfontsFontCachePixelDepthsMenu() : base("Font Cache Pixel Depths")
    {
        NxfontsDisable1bpp = this.Config<bool>("NXFONTS_DISABLE_1BPP")
            .Prompt("Disable 1 BPP")
            .Default(static () => Symbols.NxDisable1Bpp.Value)
            .Help("NX supports a variety of pixel depths.  You can save some memory by disabling\nsupport for unused color depths.  The selection disables support for 1BPP\npixel depth.");

        NxfontsDisable2bpp = this.Config<bool>("NXFONTS_DISABLE_2BPP")
            .Prompt("Disable 2 BPP")
            .Default(static () => Symbols.NxDisable2Bpp.Value)
            .Help("NX supports a variety of pixel depths.  You can save some memory by disabling\nsupport for unused color depths.  The selection disables support for 2BPP\npixel depth.");

        NxfontsDisable4bpp = this.Config<bool>("NXFONTS_DISABLE_4BPP")
            .Prompt("Disable 4 BPP")
            .Default(static () => Symbols.NxDisable4Bpp.Value)
            .Help("NX supports a variety of pixel depths.  You can save some memory by disabling\nsupport for unused color depths.  The selection disables support for 4BPP\npixel depth.");

        NxfontsDisable8bpp = this.Config<bool>("NXFONTS_DISABLE_8BPP")
            .Prompt("Disable 8 BPP")
            .Default(static () => Symbols.NxDisable8Bpp.Value)
            .Help("NX supports a variety of pixel depths.  You can save some memory by disabling\nsupport for unused color depths.  The selection disables support for 8BPP\npixel depth.");

        NxfontsDisable16bpp = this.Config<bool>("NXFONTS_DISABLE_16BPP")
            .Prompt("Disable 16 BPP")
            .Default(static () => Symbols.NxDisable8Bpp.Value)
            .Help("NX supports a variety of pixel depths.  You can save some memory by disabling\nsupport for unused color depths.  The selection disables support for 16BPP\npixel depth.");

        NxfontsDisable24bpp = this.Config<bool>("NXFONTS_DISABLE_24BPP")
            .Prompt("Disable 24 BPP")
            .Default(static () => Symbols.NxDisable24Bpp.Value)
            .Help("NX supports a variety of pixel depths.  You can save some memory by disabling\nsupport for unused color depths.  The selection disables support for 24BPP\npixel depth.");

        NxfontsDisable32bpp = this.Config<bool>("NXFONTS_DISABLE_32BPP")
            .Prompt("Disable 32 BPP")
            .Default(static () => Symbols.NxDisable32Bpp.Value)
            .Help("NX supports a variety of pixel depths.  You can save some memory by disabling\nsupport for unused color depths.  The selection disables support for 32BPP\npixel depth.");

        NxfontsPackedmsfirst = this.Config<bool>("NXFONTS_PACKEDMSFIRST")
            .Prompt("Packed MS First")
            .Default(static () => !Symbols.Nx.Value || Symbols.NxPackedmsfirst.Value)
            .Help("If a pixel depth of less than 8-bits is used, then NX needs to know if the\npixels pack from the MS to LS or from LS to MS");
        if (Symbols.NxfontsPackedmsfirst.Value)
        {
            if (Symbols.Lcd.Value)
            {
                Symbols.LcdPackedmsfirst.Value = true;
            }
        }
    }
}
