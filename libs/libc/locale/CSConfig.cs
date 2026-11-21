using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Locale;

internal sealed class LocaleMenu : Menu
{
    public LocaleSupportMenu Support { get; private set; } = null!;

    internal LocaleMenu()
    {
        Support = this.Add(new LocaleSupportMenu());
    }
}

internal sealed class LocaleSupportMenu : Menu
{
    public Config<bool> LibcLocale { get; private set; } = null!;
    public Config<bool> LibcLocaleCatalog { get; private set; } = null!;
    public Config<bool> LibcLocaleGettext { get; private set; } = null!;
    public Config<string> LibcLocalePath { get; private set; } = null!;
    public Config<bool> LibcLocaleChinese { get; private set; } = null!;
    public Config<bool> LibcLocaleCodepages { get; private set; } = null!;
    public Config<bool> LibcLocaleJapanese { get; private set; } = null!;
    public Config<bool> LibcLocaleKorean { get; private set; } = null!;

    internal LocaleSupportMenu() : base("Locale Support")
    {
        LibcLocale = this.Config<bool>("LIBC_LOCALE")
            .Prompt("Enable I18N (LOCALE) support")
            .Default(false)
            .Help("By default, i18n (locale) support is disabled.");

        if (LibcLocale.Value)
        {
            if (!Symbols.DisableEnviron.Value)
            {
                LibcLocaleCatalog = this.Config<bool>("LIBC_LOCALE_CATALOG")
                    .Prompt("Enable X/Open Message Catalog")
                    .Default(false)
                    .Help("Enable catopen, catgets and catclose support.");
            }

            if (!Symbols.DisableEnviron.Value)
            {
                LibcLocaleGettext = this.Config<bool>("LIBC_LOCALE_GETTEXT")
                    .Prompt("Enable GNU gettext(libintl)")
                    .Default(false)
                    .Help("Enable gettext, textdomain and bindtextdomain support.");
            }

            if (LibcLocaleCatalog.Value || LibcLocaleGettext.Value)
            {
                LibcLocalePath = this.Config<string>("LIBC_LOCALE_PATH")
                    .Prompt("The default search path for message catalog file")
                    .Default("/etc/locale")
                    .Help("This is the default search path to the location where\nthe message catalog file is expected to be found.");
            }

            LibcLocaleChinese = this.Config<bool>("LIBC_LOCALE_CHINESE")
                .Prompt("Enable chinese encoding")
                .Default(false);

            LibcLocaleCodepages = this.Config<bool>("LIBC_LOCALE_CODEPAGES")
                .Prompt("Enable codepages encoding")
                .Default(false);

            LibcLocaleJapanese = this.Config<bool>("LIBC_LOCALE_JAPANESE")
                .Prompt("Enable japanese encoding")
                .Default(false);

            LibcLocaleKorean = this.Config<bool>("LIBC_LOCALE_KOREAN")
                .Prompt("Enable korean encoding")
                .Default(false);
        }
    }
}
