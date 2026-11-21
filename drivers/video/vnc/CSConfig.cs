using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Video.Vnc;

internal sealed class VncMenu : Menu
{
    public enum VncServerProtocol { PROTO3p3, PROTO3p8 }
    public enum VncColorFormat { Rgb8, Rgb16, Rgb32 }
    public Config<bool> Vncserver { get; private set; } = null!;
    public Choice<VncServerProtocol> SelectedVncServerProtocol { get; private set; } = null!;
    public Config<int> VncserverNdisplays { get; private set; } = null!;
    public Config<string> VncserverName { get; private set; } = null!;
    public Config<int> VncserverPrio { get; private set; } = null!;
    public Config<int> VncserverStacksize { get; private set; } = null!;
    public Config<int> VncserverUpdaterPrio { get; private set; } = null!;
    public Config<int> VncserverUpdaterStacksize { get; private set; } = null!;
    public Choice<VncColorFormat> SelectedVncColorFormat { get; private set; } = null!;
    public Config<int> VncserverScreenwidth { get; private set; } = null!;
    public Config<int> VncserverScreenheight { get; private set; } = null!;
    public Config<int> VncserverNupdates { get; private set; } = null!;
    public Config<int> VncserverUpdateBufsize { get; private set; } = null!;
    public Config<bool> VncserverKbdencode { get; private set; } = null!;
    public Config<bool> VncserverTouch { get; private set; } = null!;
    public Config<string> VncserverTouchDevname { get; private set; } = null!;
    public Config<bool> VncserverKbd { get; private set; } = null!;
    public Config<string> VncserverKbdDevname { get; private set; } = null!;
    public Config<int> VncserverInbufferSize { get; private set; } = null!;
    public Config<bool> VncserverDebug { get; private set; } = null!;
    public Config<bool> VncserverUpdateDebug { get; private set; } = null!;

    internal VncMenu()
    {
        if (Symbols.NetTcp.Value)
        {
            Vncserver = this.Config<bool>("VNCSERVER", isMenu: true)
                .Prompt("VNC server")
                .Default(false)
                .Help("Enable support for a VNC Remote Frame Buffer (RFB) server.");
            if (Symbols.Vncserver.Value)
            {
                Symbols.FbUpdate.Value = true;
            }
        }

        if (Vncserver.Value)
        {
            SelectedVncServerProtocol = this.Choice<VncServerProtocol>(choice =>
            {
                choice.Prompt("VNC server protocol");
                choice.Default(VncServerProtocol.PROTO3p8);

                if (Symbols.Experimental.Value)
                {
                    choice.Option(VncServerProtocol.PROTO3p3, "VNCSERVER_PROTO3p3", "Version 3.3");
                }

                choice.Option(VncServerProtocol.PROTO3p8, "VNCSERVER_PROTO3p8", "Version 3.8");
            });

            VncserverNdisplays = this.Config<int>("VNCSERVER_NDISPLAYS")
                .Prompt("Number of displays")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("99"))
                .Help("Specifies the number of RFB displays supported by the server.\nNormally this should be one.");

            VncserverName = this.Config<string>("VNCSERVER_NAME")
                .Prompt("VNC display name")
                .Default("NuttX");

            VncserverPrio = this.Config<int>("VNCSERVER_PRIO")
                .Prompt("VNC server task priority")
                .Default(100);

            VncserverStacksize = this.Config<int>("VNCSERVER_STACKSIZE")
                .Prompt("VNC server stack size")
                .Default(static () => Symbols.DefaultTaskStacksize.Raw);

            VncserverUpdaterPrio = this.Config<int>("VNCSERVER_UPDATER_PRIO")
                .Prompt("VNC updater thread priority")
                .Default(100);

            VncserverUpdaterStacksize = this.Config<int>("VNCSERVER_UPDATER_STACKSIZE")
                .Prompt("VNC updater thread stack size")
                .Default(static () => Symbols.DefaultTaskStacksize.Raw);

            SelectedVncColorFormat = this.Choice<VncColorFormat>(choice =>
            {
                choice.Prompt("VNC color format");
                choice.Default(VncColorFormat.Rgb16);

                choice.Option(VncColorFormat.Rgb8, "VNCSERVER_COLORFMT_RGB8", "RGB8 3:3:2");

                choice.Option(VncColorFormat.Rgb16, "VNCSERVER_COLORFMT_RGB16", "RGB16 5:6:5");

                choice.Option(VncColorFormat.Rgb32, "VNCSERVER_COLORFMT_RGB32", "RGB32 8:8:8");
            });

            VncserverScreenwidth = this.Config<int>("VNCSERVER_SCREENWIDTH")
                .Prompt("Framebuffer width (pixels)")
                .Default(320)
                .Help("This setting defines the width in pixels of the local framebuffer.\n\n        Memory usage: PixelWidth * ScreenWidth * ScreenHeight\n\nSo, for example, a 320x240 screen with RGB16 pixels would require\n2x320x240 = 150 KB of RAM.");

            VncserverScreenheight = this.Config<int>("VNCSERVER_SCREENHEIGHT")
                .Prompt("Framebuffer height (rows)")
                .Default(240)
                .Help("This setting defines the height in rows of the local framebuffer.\n\n        Memory usage: PixelWidth * ScreenWidth * ScreenHeight\n\nSo, for example, a 320x240 screen with RGB16 pixels would require\n2x320x240 = 150 KB of RAM.");

            VncserverNupdates = this.Config<int>("VNCSERVER_NUPDATES")
                .Prompt("Number of pre-allocate update structures")
                .Default(48)
                .Help("This setting provides the number of pre-allocated update structures\nthat will be used.  Dynamic memory allocations are never made.  In\nthe likely event that we run out of update structures, the graphics\nsubsystem will pause and wait for the next structures to be released.\n\nOverhead is 12-bytes per update structure.");

            VncserverUpdateBufsize = this.Config<int>("VNCSERVER_UPDATE_BUFSIZE")
                .Prompt("Max update buffer size (bytes)")
                .Default(1024)
                .Help("A single buffer is pre-allocated for rendering updates.  This\nsetting specifies the maximum in bytes of that update buffer.  For\nexample, an update buffers of 32 pixels at 8-bits per pixel and\n32-rows would yield a buffer size of 1024!\n\nThere is a very strong interaction with this setting and the network MTU.\nIdeally, this buffer should fit in one network packet to avoid accessive\nre-assembly of partial TCP packets.\n\nREVISIT:  In fact, if the buffer does not fit in one network packet,\nthen there appears to be reliability issues in the connection.  I am\nnot sure why that is; TCP is a stream so it should not matter how\nmany packets are in a transfer.\n\nExample:  Negotiated pixel depth = 8 BPP, window width = 800 pixels.\nCONFIG_VNCSERVER_UPDATE_BUFSIZE needs to be the payload size (MSS)\nof the transfer or 800 bytes.  The MTU is then:\n\n  MSS = MTU - sizeof(IP Header) - sizeof(VNC FramebufferUpdate Header)\n\nFor IPv4, the IP Header is 20 bytes; 40 bytes for IPv6.  The\nFramebufferUpdate header is 16 bytes so.  The desired MSS is 800 bytes\nso MTU = 836 or 856.  For Ethernet, this is a total packet size of 870\nbytes.");

            if (Symbols.LibcKbdcodec.Value)
            {
                VncserverKbdencode = this.Config<bool>("VNCSERVER_KBDENCODE")
                    .Prompt("Encode keyboard input")
                    .Default(false)
                    .Help("Use a special encoding of keyboard characters as defined in\ninclude/nuttx/input/kbd_codec.h.");
            }

            VncserverTouch = this.Config<bool>("VNCSERVER_TOUCH")
                .Prompt("Enable touch input")
                .Default(false)
                .Help("Use touchscreen based input driver");
            if (Symbols.VncserverTouch.Value)
            {
                Symbols.Input.Value = true;
                Symbols.InputTouchscreen.Value = true;
            }

            if (VncserverTouch.Value)
            {
                VncserverTouchDevname = this.Config<string>("VNCSERVER_TOUCH_DEVNAME")
                    .Prompt("Touch input device name prefix")
                    .Default("/dev/input")
                    .Help("Touch device name prefix, final devi name is /dev/inputX by default,\nX is display number");
            }

            VncserverKbd = this.Config<bool>("VNCSERVER_KBD")
                .Prompt("Enable keyboard input")
                .Default(false)
                .Help("Use keyboard based input driver");
            if (Symbols.VncserverKbd.Value)
            {
                Symbols.Input.Value = true;
                Symbols.InputKeyboard.Value = true;
            }

            if (VncserverKbd.Value)
            {
                VncserverKbdDevname = this.Config<string>("VNCSERVER_KBD_DEVNAME")
                    .Prompt("Keyboard input device name prefix")
                    .Default("/dev/kbd")
                    .Help("Keyboard device name prefix, final devi name is /dev/kbdX by default,\nX is display number");
            }

            VncserverInbufferSize = this.Config<int>("VNCSERVER_INBUFFER_SIZE")
                .Prompt("Input buffer size")
                .Default(80);

            if (Symbols.DebugFeatures.Value && !Symbols.DebugGraphics.Value)
            {
                VncserverDebug = this.Config<bool>("VNCSERVER_DEBUG")
                    .Prompt("VNC Server debug")
                    .Default(false)
                    .Help("Normally VNC debug output is selected with DEBUG_GRAPHICS.  The\nVNC server support this special option to enable GRAPHICS debug\noutput for the VNC server while GRAPHICS debug is disabled.  This\nprovides an cleaner, less cluttered output when you only wish to\ndebug the VNC server versus enabling DEBUG_GRAPHICS globally.");
            }

            if (Symbols.DebugGraphics.Value || VncserverDebug.Value)
            {
                VncserverUpdateDebug = this.Config<bool>("VNCSERVER_UPDATE_DEBUG")
                    .Prompt("Detailed updater debug")
                    .Default(false);
            }
        }
    }
}
