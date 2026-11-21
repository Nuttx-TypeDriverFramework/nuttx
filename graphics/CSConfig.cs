using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Graphics;

internal sealed class GraphicsMenu : Menu
{
    public enum CursorSupport { Nocursor, Swcursor, Hwcursor }
    public Config<bool> Nx { get; private set; } = null!;
    public Config<bool> NxLcddriver { get; private set; } = null!;
    public Config<int> NxNdisplays { get; private set; } = null!;
    public Config<int> NxNplanes { get; private set; } = null!;
    public Config<bool> NxRambacked { get; private set; } = null!;
    public Choice<CursorSupport> SelectedCursorSupport { get; private set; } = null!;
    public Config<bool> NxHwcursorimage { get; private set; } = null!;
    public Config<Hex> NxBgcolor { get; private set; } = null!;
    public Config<bool> NxAntialiasing { get; private set; } = null!;
    public Config<bool> NxWriteonly { get; private set; } = null!;
    public Config<bool> NxUpdate { get; private set; } = null!;
    public GraphicsSupportedPixelDepthsMenu SupportedPixelDepths { get; private set; } = null!;
    public Config<bool> NxPackedmsfirst { get; private set; } = null!;
    public GraphicsInputDevicesMenu InputDevices { get; private set; } = null!;
    public GraphicsFramedWindowBordersMenu FramedWindowBorders { get; private set; } = null!;
    public Config<bool> NxtkAutoraise { get; private set; } = null!;
    public Config<bool> Nxterm { get; private set; } = null!;
    public Config<int> NxtermBpp { get; private set; } = null!;
    public Config<int> NxtermCursorchar { get; private set; } = null!;
    public Config<int> NxtermMxchars { get; private set; } = null!;
    public Config<int> NxtermCachesize { get; private set; } = null!;
    public Config<int> NxtermLineseparation { get; private set; } = null!;
    public Config<bool> NxtermNowrap { get; private set; } = null!;
    public Config<bool> NxtermNxkbdin { get; private set; } = null!;
    public Config<int> NxtermKbdbufsize { get; private set; } = null!;
    public Config<int> NxtermNpollwaiters { get; private set; } = null!;
    public Config<bool> NxBlocking { get; private set; } = null!;
    public Config<int> NxMxservermsgs { get; private set; } = null!;
    public Config<int> NxMxclientmsgs { get; private set; } = null!;
    public Config<bool> NxstartExterninit { get; private set; } = null!;
    public Config<int> NxstartServerprio { get; private set; } = null!;
    public Config<int> NxstartServerstack { get; private set; } = null!;
    public Config<int> NxstartDevno { get; private set; } = null!;

    internal GraphicsMenu()
    {
        Nx = this.Config<bool>("NX")
            .Prompt("NX Graphics")
            .Default(false)
            .Help("Enables overall support for graphics library and NX");
        if (Symbols.Nx.Value)
        {
            Symbols.Nxglib.Value = true;
            Symbols.Nxfonts.Value = true;
        }

        if (Nx.Value)
        {
            if (Symbols.Lcd.Value)
            {
                NxLcddriver = this.Config<bool>("NX_LCDDRIVER")
                    .Prompt("LCD driver")
                    .Default(true)
                    .Help("By default, the NX graphics system uses the frame buffer driver interface\ndefined in include/nuttx/video/fb.h.  However, if LCD is support is enabled,\nthis option is provided to select, instead, the LCD driver interface\ndefined in include/nuttx/lcd/lcd.h.");
            }

            NxNdisplays = this.Config<int>("NX_NDISPLAYS")
                .Prompt("Maximum number of displays supported")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("9"))
                .Help("The maximum number of displays that can be supported by the NX server.\nNormally this takes the value one but may be increased to support systems\nwith multiple displays.");

            NxNplanes = this.Config<int>("NX_NPLANES")
                .Prompt("Number of Color Planes")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8"))
                .Help("Some YUV color formats requires support for multiple planes, one for\neach color component.  Unless you have such special hardware (and\nare willing to debug a lot of untested logic), this value should be\nset to 1.");

            NxRambacked = this.Config<bool>("NX_RAMBACKED")
                .Prompt("RAM backed windows")
                .Default(false)
                .Help("If this option is selected, then windows may be optionally created\nwith a RAM framebuffer backing up the window content.  Rending into\nthe window will result in rending into the backup framebuffer, then\nupdating the physical display from the framebuffer.\n\nThe advantage of this option is that the application that manages\nwindow will no longer receive redraw() callbacks.  Those calls\nnormally occur when a window \"above\" moves exposing a portion of the\nwindow below.  If this option is selected, then the system will\nredraw the exposed portion of the window from the backup framebuffer\nwithout intervention of the window applications.  This greatly\nreduces the complexity of the application and performance of the\nwindow at the expense of increased memory usage.\n\nRedraw requests in other cases are also suppressed:  Changes to window\nposition, size, etc.  As a consequence, some manual updates will be\nrequired when certain events occur (like removing a toolbar from a\nwindow).\n\nAn exception is the case when the window is resized to a wider and/or\ntaller size.  In that case, the redraw callback will till occur.\nIt is necessary in that case to provide new graphic content for the\nextended window area.\n\nNOTE:  A significant amount of RAM, usually external SDRAM, may be\nrequired to use per-window framebuffers.");

            SelectedCursorSupport = this.Choice<CursorSupport>(choice =>
            {
                choice.Prompt("Cursor support");
                choice.Default(CursorSupport.Nocursor);

                choice.Option(CursorSupport.Nocursor, "NX_NOCURSOR", "No cursor support");

                if (!NxLcddriver.Value && Symbols.NxDisable1Bpp.Value && Symbols.NxDisable2Bpp.Value && Symbols.NxDisable4Bpp.Value && !Symbols.BuildKernel.Value)
                {
                    choice.Option(CursorSupport.Swcursor, "NX_SWCURSOR", "Software cursor support")
                        .Help("Software cursor support has several dependencies are due to un-\nimplemented cursor capabilities.  This assumes the following:\n\n  1. You are using a framebuffer hardware interface.  This is\n     because the logic to implement this feature on top of the LCD\n     interface has not been implemented.\n  2. The pixel depth is greater then or equal to 8-bits (8-bpp,\n     16-bpp, 24/32/-bpp).  This is because the logic to handle\n     pixels smaller than 1-byte has not been implemented,\n  3. For FLAT and PROTECTED builds only.  In those builds, the\n     cursor image resides in the common application space and is\n     assumed to pesist as long as needed.  But with the KERNEL\n     build, the image will lie in a process space and will not be\n     generally available.  In that case, we could keep the image in\n     a shared memory region or perhaps copy the image into a kernel\n     internal buffer.  Neither of  those are implemented.");
                }

                if (Symbols.FbHwcursor.Value && Symbols.Experimental.Value)
                {
                    choice.Option(CursorSupport.Hwcursor, "NX_HWCURSOR", "Hardware cursor support")
                        .Help("Hardware cursor support has not been implemented, hence the\nEXPERIMENTAL dependency.");
                }
            });

            if (SelectedCursorSupport.Is(CursorSupport.Hwcursor))
            {
                NxHwcursorimage = this.Config<bool>("NX_HWCURSORIMAGE")
                    .Prompt("Support hardware cursor images")
                    .Default(false);
            }

            NxBgcolor = this.Config<Hex>("NX_BGCOLOR")
                .Prompt("Initial background color")
                .Default(static () => RuleValue.From("0x0"))
                .Help("NX will clear the background plane initially.  This is the default\ncolor that will be used when the background is cleared.  Note: This\nlogic would have to be extended if you want to support multiple\ncolor planes.");

            if ((!Symbols.NxDisable16Bpp.Value || !Symbols.NxDisable24Bpp.Value || !Symbols.NxDisable32Bpp.Value) && !NxLcddriver.Value)
            {
                NxAntialiasing = this.Config<bool>("NX_ANTIALIASING")
                    .Prompt("Anti-aliasing support")
                    .Default(false)
                    .Help("Enable support for anti-aliasing when rendering lines as various\norientations.");
            }

            NxWriteonly = this.Config<bool>("NX_WRITEONLY")
                .Prompt("Write-only Graphics Device")
                .Default(() => NxLcddriver.Value && Symbols.LcdNogetrun.Value)
                .Help("Define if the underlying graphics device does not support read operations.\nAutomatically defined if NX_LCDDRIVER and LCD_NOGETRUN are\ndefined.");

            NxUpdate = this.Config<bool>("NX_UPDATE")
                .Prompt("Display update hooks")
                .Default(() => Symbols.FbUpdate.Value && !NxLcddriver.Value)
                .Help("Enable a callout to inform some external module that the display has\nbeen updated.  This would be useful in a couple for cases.\n\n- When a serial LCD is used, but a framebuffer is used to access the\n  LCD.  In this case, the update callout can be used to refresh the\n  affected region of the display.\n\n- When VNC is enabled.  This is case, this callout is necessary to\n  update the remote frame buffer to match the local framebuffer.\n\nWhen this feature is enabled, some external logic must provide this\ninterface:\n\n  fb_vtable_s\n  {\n    int (*updatearea)(FAR struct fb_vtable_s *vtable,\n                      FAR const struct fb_area_s *area);\n  };\n\nThat is the function that will handle the notification.  It\nreceives the rectangular region that was updated in the provided\nplane.");

            SupportedPixelDepths = this.Add(new GraphicsSupportedPixelDepthsMenu());

            NxPackedmsfirst = this.Config<bool>("NX_PACKEDMSFIRST")
                .Prompt("Packed MS First")
                .Default(true)
                .Help("If a pixel depth of less than 8-bits is used, then NX needs to know if the\npixels pack from the MS to LS or from LS to MS");
            if (Symbols.NxPackedmsfirst.Value)
            {
                if (Symbols.Nxfonts.Value)
                {
                    Symbols.NxfontsPackedmsfirst.Value = true;
                }
                if (Symbols.Lcd.Value)
                {
                    Symbols.LcdPackedmsfirst.Value = true;
                }
            }

            InputDevices = this.Add(new GraphicsInputDevicesMenu());

            FramedWindowBorders = this.Add(new GraphicsFramedWindowBordersMenu());

            NxtkAutoraise = this.Config<bool>("NXTK_AUTORAISE")
                .Prompt("Autoraise")
                .Default(false)
                .Help("If set, a window will be raised to the top if the mouse position is over a\nvisible portion of the window.  Default: A mouse button must be clicked over\na visible portion of the window.");

            Nxterm = this.Config<bool>("NXTERM", isMenu: true)
                .Prompt("NxTerm")
                .Default(false)
                .Help("Enables building of the NxTerm driver.");

            if (Nxterm.Value)
            {
                this.Comment("NxTerm Output Text/Graphics Options");

                NxtermBpp = this.Config<int>("NXTERM_BPP")
                    .Prompt("NxTerm BPP")
                    .Default(1, when: static () => !Symbols.NxDisable1Bpp.Value)
                    .Default(2, when: static () => !Symbols.NxDisable2Bpp.Value)
                    .Default(4, when: static () => !Symbols.NxDisable4Bpp.Value)
                    .Default(8, when: static () => !Symbols.NxDisable8Bpp.Value)
                    .Default(16, when: static () => !Symbols.NxDisable16Bpp.Value)
                    .Default(24, when: static () => !Symbols.NxDisable24Bpp.Value)
                    .Default(32, when: static () => !Symbols.NxDisable32Bpp.Value)
                    .Help("Currently, NxTerm supports only a single pixel depth. This\nconfiguration setting must be provided to support that single pixel depth.\nDefault: The smallest enabled pixel depth. (see NX_DISABLE_*BPP)");

                NxtermCursorchar = this.Config<int>("NXTERM_CURSORCHAR")
                    .Prompt("Character code to use as the cursor")
                    .Default(137)
                    .Help("The bitmap code to use as the cursor.  Default '_' (137)");

                NxtermMxchars = this.Config<int>("NXTERM_MXCHARS")
                    .Prompt("Max Characters on Display")
                    .Default(128)
                    .Help("NxTerm needs to remember every character written to the console so\nthat it can redraw the window. This setting determines the size of some\ninternal memory allocations used to hold the character data. Default: 128.");

                NxtermCachesize = this.Config<int>("NXTERM_CACHESIZE")
                    .Prompt("Font Cache Size")
                    .Default(16)
                    .Help("NxTerm supports caching of rendered fonts. This font caching is required\nfor two reasons: (1) First, it improves text performance, but more\nimportantly (2) it preserves the font memory. Since the NX server runs on\na separate server thread, it requires that the rendered font memory persist\nuntil the server has a chance to render the font. Unfortunately, the font\ncache would be quite large if all fonts were saved. The NXTERM_CACHESIZE\nsetting will control the size of the font cache (in number of glyphs). Only that\nnumber of the most recently used glyphs will be retained. Default: 16.\nNOTE: There can still be a race condition between the NxTerm driver and the\nNX task.  If you every see character corruption (especially when printing\na lot of data or scrolling), then increasing the value of NXTERM_CACHESIZE\nis something that you should try.  Alternatively, you can reduce the size of\nMQ_MAXMSGSIZE which will force NxTerm task to pace the server task.\nNXTERM_CACHESIZE should be larger than MQ_MAXMSGSIZE in any event.");

                NxtermLineseparation = this.Config<int>("NXTERM_LINESEPARATION")
                    .Prompt("Line Separation")
                    .Default(0)
                    .Help("This the space (in rows) between each row of test.  Default: 0");

                NxtermNowrap = this.Config<bool>("NXTERM_NOWRAP")
                    .Prompt("No wrap")
                    .Default(false)
                    .Help("By default, lines will wrap when the test reaches the right hand side\nof the window. This setting can be defining to change this behavior so\nthat the text is simply truncated until a new line is  encountered.");

                this.Comment("NxTerm Input options");

                NxtermNxkbdin = this.Config<bool>("NXTERM_NXKBDIN")
                    .Prompt("NX KBD input")
                    .Default(false)
                    .Help("Take input from the NX keyboard input callback.  By default, keyboard\ninput is taken from stdin (/dev/console).  If this option is set, then\nthe interface nxterm_kdbin() is enabled.  That interface may be driven\nby window callback functions so that keyboard input *only* goes to the\ntop window.\n\nNOTE: nxterm_kdbin() is an internal OS API.  It can be accessed by\napplications via the boardctl(BOARDIOC_NXTERM) interface.\n\nThe logic path is complex in this case:  (1) The keyboard input is\nreceived by an application listener thread and injected into NX via\nnx_kbdin().  NX sends (2) the keyboard input to single the NX window\nthat has focus.  That window then (3) gives the keyboard input to the\nsingle NxTerm associated with the window via boardctl(BOARDIOC_NXTERM).\n\nNOTE:  If CONFIG_NXTERM_NXKBDIN not defined, then NxTerm input coming\ndirectly from /dev/console.  That works well if there is only a single\nNxTerm window.  But if there are multiple NxTerm windows, then it is\nanyone's guess which will receive the keyboard input.  That does not\nwork well in such cases.");

                NxtermKbdbufsize = this.Config<int>("NXTERM_KBDBUFSIZE")
                    .Prompt("Keyboard Input Buffer Size")
                    .Default(16)
                    .Help("If NXTERM_NXKBDIN is enabled, then this value may be used to\ndefine the size of the per-window keyboard input buffer.  Default: 16");

                NxtermNpollwaiters = this.Config<int>("NXTERM_NPOLLWAITERS")
                    .Prompt("Number of Poll Waiters")
                    .Default(4)
                    .Help("The number of threads that can be waiting for read data available.\nDefault: 4");
            }

            this.Comment("NX server options");

            NxBlocking = this.Config<bool>("NX_BLOCKING")
                .Prompt("Blocking")
                .Default(false)
                .Help("Open the client message queues in blocking mode.  In this case,\nnx_eventhandler() will not return until a message is received and processed.");

            NxMxservermsgs = this.Config<int>("NX_MXSERVERMSGS")
                .Prompt("Max Server Messages")
                .Default(32)
                .Help("Specifies the maximum number of messages that can fit in the message queues.\nNo additional resources are allocated, but this can be set to prevent\nflooding of the client or server with too many messages (PREALLOC_MQ_MSGS\ncontrols how many messages are pre-allocated).");

            NxMxclientmsgs = this.Config<int>("NX_MXCLIENTMSGS")
                .Prompt("Max Client Messages")
                .Default(16)
                .Help("Specifies the maximum number of messages that can fit in the message queues.\nNo additional resources are allocated, but this can be set to prevent\nflooding of the client or server with too many messages (PREALLOC_MQ_MSGS\ncontrols how many messages are pre-allocated).");

            NxstartExterninit = this.Config<bool>("NXSTART_EXTERNINIT")
                .Prompt("External Display Initialization")
                .Default(false)
                .Help("Define to support external display initialization by platform-\nspecific code.  If this option is defined, then nxmu_start()\nwill call board_graphics_setup(CONFIG_NXSTART_DEVNO) to\ninitialize the graphics device.  This option is necessary if\ndisplay is used that cannot be initialized using the standard\nLCD or framebuffer interfaces.");
            if (Symbols.NxstartExterninit.Value)
            {
                if (Symbols.Lcd.Value && Symbols.LcdFramebuffer.Value && NxLcddriver.Value)
                {
                    Symbols.LcdExterninit.Value = true;
                }
            }

            NxstartServerprio = this.Config<int>("NXSTART_SERVERPRIO")
                .Prompt("NX Server priority")
                .Default(110)
                .Help("Priority of the NX server.  Default: 110.\n\nNOTE:  NXSTART_SERVERPRIO should have a relatively high priority to\navoid data overrun race conditions.");

            NxstartServerstack = this.Config<int>("NXSTART_SERVERSTACK")
                .Prompt("NX Server Stack Size")
                .Default(static () => Symbols.DefaultTaskStacksize.Raw)
                .Help("NX server thread stack size (in multi-user mode).  Default 2048");

            if (NxLcddriver.Value || NxstartExterninit.Value)
            {
                NxstartDevno = this.Config<int>("NXSTART_DEVNO")
                    .Prompt("LCD Device Number")
                    .Default(0)
                    .Help("LCD device number (in case there are more than one LCDs connected).\nDefault: 0");
            }
        }
    }
}

internal sealed class GraphicsSupportedPixelDepthsMenu : Menu
{
    public Config<bool> NxDisable1bpp { get; private set; } = null!;
    public Config<bool> NxDisable2bpp { get; private set; } = null!;
    public Config<bool> NxDisable4bpp { get; private set; } = null!;
    public Config<bool> NxDisable8bpp { get; private set; } = null!;
    public Config<bool> NxDisable16bpp { get; private set; } = null!;
    public Config<bool> NxDisable24bpp { get; private set; } = null!;
    public Config<bool> NxDisable32bpp { get; private set; } = null!;

    internal GraphicsSupportedPixelDepthsMenu() : base("Supported Pixel Depths")
    {
        NxDisable1bpp = this.Config<bool>("NX_DISABLE_1BPP")
            .Prompt("Disable 1 BPP")
            .Default(true)
            .Help("NX supports a variety of pixel depths.  You can save some memory by disabling\nsupport for unused color depths.  The selection disables support for 1BPP\npixel depth.");
        if (Symbols.NxDisable1Bpp.Value)
        {
            if (Symbols.Nxfonts.Value)
            {
                Symbols.NxfontsDisable1Bpp.Value = true;
            }
        }

        NxDisable2bpp = this.Config<bool>("NX_DISABLE_2BPP")
            .Prompt("Disable 2 BPP")
            .Default(true)
            .Help("NX supports a variety of pixel depths.  You can save some memory by disabling\nsupport for unused color depths.  The selection disables support for 2BPP\npixel depth.");
        if (Symbols.NxDisable2Bpp.Value)
        {
            Symbols.NxfontsDisable2Bpp.Value = true;
        }

        NxDisable4bpp = this.Config<bool>("NX_DISABLE_4BPP")
            .Prompt("Disable 4 BPP")
            .Default(true)
            .Help("NX supports a variety of pixel depths.  You can save some memory by disabling\nsupport for unused color depths.  The selection disables support for 4BPP\npixel depth.");
        if (Symbols.NxDisable4Bpp.Value)
        {
            if (Symbols.Nxfonts.Value)
            {
                Symbols.NxfontsDisable4Bpp.Value = true;
            }
        }

        NxDisable8bpp = this.Config<bool>("NX_DISABLE_8BPP")
            .Prompt("Disable 8 BPP")
            .Default(true)
            .Help("NX supports a variety of pixel depths.  You can save some memory by disabling\nsupport for unused color depths.  The selection disables support for 8BPP\npixel depth.");
        if (Symbols.NxDisable8Bpp.Value)
        {
            if (Symbols.Nxfonts.Value)
            {
                Symbols.NxfontsDisable8Bpp.Value = true;
            }
        }

        NxDisable16bpp = this.Config<bool>("NX_DISABLE_16BPP")
            .Prompt("Disable 16 BPP")
            .Default(true)
            .Help("NX supports a variety of pixel depths.  You can save some memory by disabling\nsupport for unused color depths.  The selection disables support for 16BPP\npixel depth.");
        if (Symbols.NxDisable16Bpp.Value)
        {
            if (Symbols.Nxfonts.Value)
            {
                Symbols.NxfontsDisable16Bpp.Value = true;
            }
        }

        NxDisable24bpp = this.Config<bool>("NX_DISABLE_24BPP")
            .Prompt("Disable 24 BPP")
            .Default(true)
            .Help("NX supports a variety of pixel depths.  You can save some memory by disabling\nsupport for unused color depths.  The selection disables support for 24BPP\npixel depth.");
        if (Symbols.NxDisable24Bpp.Value)
        {
            if (Symbols.Nxfonts.Value)
            {
                Symbols.NxfontsDisable24Bpp.Value = true;
            }
        }

        NxDisable32bpp = this.Config<bool>("NX_DISABLE_32BPP")
            .Prompt("Disable 32 BPP")
            .Default(true)
            .Help("NX supports a variety of pixel depths.  You can save some memory by disabling\nsupport for unused color depths.  The selection disables support for 32BPP\npixel depth.");
        if (Symbols.NxDisable32Bpp.Value)
        {
            if (Symbols.Nxfonts.Value)
            {
                Symbols.NxfontsDisable32Bpp.Value = true;
            }
        }
    }
}

internal sealed class GraphicsInputDevicesMenu : Menu
{
    public enum MouseTouchscreenSupport { None, Mouse, Touchscreen }
    public Config<bool> NxXyinput { get; private set; } = null!;
    public Choice<MouseTouchscreenSupport> SelectedMouseTouchscreenSupport { get; private set; } = null!;
    public Config<bool> NxKbd { get; private set; } = null!;

    internal GraphicsInputDevicesMenu() : base("Input Devices")
    {
        NxXyinput = this.Config<bool>("NX_XYINPUT")
            .Default(false);

        SelectedMouseTouchscreenSupport = this.Choice<MouseTouchscreenSupport>(choice =>
        {
            choice.Prompt("Mouse/Touchscreen Support");
            choice.Default(MouseTouchscreenSupport.None);

            choice.Option(MouseTouchscreenSupport.None, "NX_XYINPUT_NONE", "No X/Y input device")
                .Help("There is no X/Y positional input device connected");

            choice.Option(MouseTouchscreenSupport.Mouse, "NX_XYINPUT_MOUSE", "Mouse device support")
                .Help("X/Y positional input is provided by a mouse.  The only difference\nbetween the mouse and touchscreen selection is in the presence or\nabsence of the mouse buttons.  This difference is not used within\nNuttX itself, however, graphics applications may need this\ninformation, for example, to handle the different ways that graphic\nelements are selected and dragged.");
            if (choice.Is(MouseTouchscreenSupport.Mouse))
            {
                Symbols.NxXyinput.Value = true;
            }

            choice.Option(MouseTouchscreenSupport.Touchscreen, "NX_XYINPUT_TOUCHSCREEN", "Touchscreen device support")
                .Help("X/Y positional input is provided by a touchscreen.  The only difference\nbetween the mouse and touchscreen selection is in the presence or\nabsence of the mouse buttons.  This difference is not used within\nNuttX itself, however, graphics applications may need this\ninformation, for example, to handle the different ways that graphic\nelements are selected and dragged.");
            if (choice.Is(MouseTouchscreenSupport.Touchscreen))
            {
                Symbols.NxXyinput.Value = true;
            }
        });

        NxKbd = this.Config<bool>("NX_KBD")
            .Prompt("Keyboard Support")
            .Default(false)
            .Help("Build in support of keypad/keyboard input.");
    }
}

internal sealed class GraphicsFramedWindowBordersMenu : Menu
{
    public Config<int> NxtkBorderwidth { get; private set; } = null!;
    public Config<bool> NxtkDefaultBordercolors { get; private set; } = null!;
    public Config<Hex> NxtkBordercolor1 { get; private set; } = null!;
    public Config<Hex> NxtkBordercolor2 { get; private set; } = null!;
    public Config<Hex> NxtkBordercolor3 { get; private set; } = null!;

    internal GraphicsFramedWindowBordersMenu() : base("Framed Window Borders")
    {
        NxtkBorderwidth = this.Config<int>("NXTK_BORDERWIDTH")
            .Prompt("Border Width")
            .Default(4)
            .Help("Specifies the width of the border (in pixels) used with framed windows.\nThe default is 4.");

        NxtkDefaultBordercolors = this.Config<bool>("NXTK_DEFAULT_BORDERCOLORS")
            .Prompt("Use Default Border Colors")
            .Default(true)
            .Help("If this option is defined, the default system border colors will be\nused on framed windows.  Otherwise, additional options will be\npresent so that you can define custom board colors.");

        if (!NxtkDefaultBordercolors.Value)
        {
            NxtkBordercolor1 = this.Config<Hex>("NXTK_BORDERCOLOR1")
                .Prompt("Border Color")
                .Default(static () => RuleValue.From("0x0"))
                .Help("Specify the colors of the border used with framed windows.\nNXTL_BORDERCOLOR1 is the \"normal\" color of the border.\nNXTK_BORDERCOLOR2 is the shadow side color and so is normally darker.\nNXTK_BORDERCOLOR3 is the shiny side color and so is normally brighter.");

            NxtkBordercolor2 = this.Config<Hex>("NXTK_BORDERCOLOR2")
                .Prompt("Darker Border Color")
                .Default(static () => RuleValue.From("0x0"))
                .Help("Specify the colors of the border used with framed windows.\nNXTL_BORDERCOLOR1 is the \"normal\" color of the border.\nNXTK_BORDERCOLOR2 is the shadow side color and so is normally darker.\nNXTK_BORDERCOLOR3 is the shiny side color and so is normally brighter.");

            NxtkBordercolor3 = this.Config<Hex>("NXTK_BORDERCOLOR3")
                .Prompt("Brighter Border Color")
                .Default(static () => RuleValue.From("0x0"))
                .Help("Specify the colors of the border used with framed windows.\nNXTL_BORDERCOLOR1 is the \"normal\" color of the border.\nNXTK_BORDERCOLOR2 is the shadow side color and so is normally darker.\nNXTK_BORDERCOLOR3 is the shiny side color and so is normally brighter.");
        }
    }
}
