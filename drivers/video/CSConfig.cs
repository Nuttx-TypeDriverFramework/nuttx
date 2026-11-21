using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Video;

internal sealed class VideoMenu : Menu
{
    public enum SelectGoldfishGpuFramebufferFormat { Rgb565, Bgra8888 }
    public enum HdrModeSelection { Dol3, Dol2 }
    public enum ColorFormat { Rgb565Colorfmt, Yuv422Colorfmt }
    public enum JpegResolution { QcifResolution, QvgaResolution, CifResolution, VgaResolution, SvgaResolution, XvgaResolution, SxvgaResolution, UxgaResolution }
    public enum OutputResolution { QcifResolution, QvgaResolution, CifResolution, VgaResolution, SvgaResolution, XvgaResolution, SxgaResolution, UxgaResolution }
    public Config<bool> FbCmap { get; private set; } = null!;
    public Config<bool> FbTransparency { get; private set; } = null!;
    public Config<bool> FbUpdate { get; private set; } = null!;
    public Config<bool> FbSync { get; private set; } = null!;
    public Config<bool> FbOverlay { get; private set; } = null!;
    public Config<bool> FbModuleinfo { get; private set; } = null!;
    public Config<bool> FbOverlayBlit { get; private set; } = null!;
    public Config<bool> FbHwcursor { get; private set; } = null!;
    public Config<bool> FbHwcursorimage { get; private set; } = null!;
    public Config<bool> FbHwcursorsize { get; private set; } = null!;
    public Config<bool> DriversVideo { get; private set; } = null!;
    public Config<bool> VideoFb { get; private set; } = null!;
    public Config<int> VideoFbNpollwaiters { get; private set; } = null!;
    public Config<bool> VideoFbSplashscreen { get; private set; } = null!;
    public VideoSplashscreenImageSelectionAndConfigurationMenu SplashscreenImageSelectionAndConfiguration { get; private set; } = null!;
    public Config<bool> VideoStream { get; private set; } = null!;
    public Config<bool> GoldfishFb { get; private set; } = null!;
    public Config<bool> GoldfishGpuFb { get; private set; } = null!;
    public Choice<SelectGoldfishGpuFramebufferFormat> SelectedSelectGoldfishGpuFramebufferFormat { get; private set; } = null!;
    public Config<int> GoldfishGpuFbPriority { get; private set; } = null!;
    public Config<bool> GoldfishFbVideoMode { get; private set; } = null!;
    public Config<int> GoldfishFbFrameNbuffer { get; private set; } = null!;
    public Config<int> VideoReqbufsCountMax { get; private set; } = null!;
    public Config<bool> VideoSceneBacklight { get; private set; } = null!;
    public Config<bool> VideoSceneBeachsnow { get; private set; } = null!;
    public Config<bool> VideoSceneCandlelight { get; private set; } = null!;
    public Config<bool> VideoSceneDawndusk { get; private set; } = null!;
    public Config<bool> VideoSceneFallcolors { get; private set; } = null!;
    public Config<bool> VideoSceneFireworks { get; private set; } = null!;
    public Config<bool> VideoSceneLandscape { get; private set; } = null!;
    public Config<bool> VideoSceneNight { get; private set; } = null!;
    public Config<bool> VideoScenePartyindoor { get; private set; } = null!;
    public Config<bool> VideoScenePortrait { get; private set; } = null!;
    public Config<bool> VideoSceneSports { get; private set; } = null!;
    public Config<bool> VideoSceneSunset { get; private set; } = null!;
    public Config<bool> VideoSceneText { get; private set; } = null!;
    public Config<bool> VideoMax7456 { get; private set; } = null!;
    public Config<bool> VideoIsx012 { get; private set; } = null!;
    public Config<bool> VideoIsx012Regdebug { get; private set; } = null!;
    public Config<bool> VideoIsx019 { get; private set; } = null!;
    public Choice<HdrModeSelection> SelectedHdrModeSelection { get; private set; } = null!;
    public Config<int> VideoIsx019InitialJpegQuality { get; private set; } = null!;
    public Config<bool> VideoIsx019NameWithVersion { get; private set; } = null!;
    public Config<bool> VideoIsx019Regdebug { get; private set; } = null!;
    public Config<bool> VideoOv2640 { get; private set; } = null!;
    public Config<Hex> Ov2640I2caddr { get; private set; } = null!;
    public Config<int> Ov2640Frequency { get; private set; } = null!;
    public Choice<ColorFormat> SelectedColorFormat { get; private set; } = null!;
    public Config<bool> Ov2640Jpeg { get; private set; } = null!;
    public Choice<JpegResolution> SelectedJpegResolution { get; private set; } = null!;
    public Choice<OutputResolution> SelectedOutputResolution { get; private set; } = null!;
    public Config<bool> Ov2640Regdebug { get; private set; } = null!;
    public Config<bool> VideoGc0308 { get; private set; } = null!;
    public Config<bool> GoldfishCamera { get; private set; } = null!;
    public Config<string> GoldfishCameraPipePath { get; private set; } = null!;

    internal VideoMenu()
    {
        FbCmap = this.Config<bool>("FB_CMAP")
            .Default(false)
            .Help("Set by driver-specific configuration to indicate support for color\nmapping.  Not directly user selectable.");

        FbTransparency = this.Config<bool>("FB_TRANSPARENCY")
            .Default(false)
            .Help("Set by driver-specific configuration to indicate support for color\ntransparency.  Not directly user selectable.");

        FbUpdate = this.Config<bool>("FB_UPDATE")
            .Default(false);

        FbSync = this.Config<bool>("FB_SYNC")
            .Prompt("Hardware signals vertical sync")
            .Default(false);

        FbOverlay = this.Config<bool>("FB_OVERLAY")
            .Prompt("Framebuffer overlay support")
            .Default(false);

        FbModuleinfo = this.Config<bool>("FB_MODULEINFO")
            .Prompt("Framebuffer module information support")
            .Default(false);

        if (FbOverlay.Value)
        {
            FbOverlayBlit = this.Config<bool>("FB_OVERLAY_BLIT")
                .Prompt("Framebuffer overlay blit support")
                .Default(false);
        }

        FbHwcursor = this.Config<bool>("FB_HWCURSOR")
            .Prompt("Hardware cursor support")
            .Default(false)
            .Help("Enable hardware cursor support for framebuffer devices.\nSet this if the video controller hardware supports a\nhardware cursor.");

        if (FbHwcursor.Value)
        {
            FbHwcursorimage = this.Config<bool>("FB_HWCURSORIMAGE")
                .Prompt("Hardware cursor image support")
                .Default(false)
                .Help("Enable support for user-provided hardware cursor images.\nIf set, the cursor image can be set via FBIOPUT_CURSOR\nioctl command.");
        }

        if (FbHwcursor.Value)
        {
            FbHwcursorsize = this.Config<bool>("FB_HWCURSORSIZE")
                .Prompt("Hardware cursor size support")
                .Default(false)
                .Help("Enable support for changing hardware cursor size.\nIf set, the cursor size can be changed via FBIOPUT_CURSOR\nioctl command.");
        }

        DriversVideo = this.Config<bool>("DRIVERS_VIDEO", isMenu: true)
            .Prompt("Video Device Support")
            .Default(false)
            .Help("Enable support for video device drivers.");

        if (DriversVideo.Value)
        {
            VideoFb = this.Config<bool>("VIDEO_FB")
                .Prompt("Framebuffer character driver")
                .Default(false);
            if (Symbols.VideoFb.Value)
            {
                if (Symbols.BuildKernel.Value)
                {
                    Symbols.ArchVmaMapping.Value = true;
                }
            }

            if (VideoFb.Value)
            {
                VideoFbNpollwaiters = this.Config<int>("VIDEO_FB_NPOLLWAITERS")
                    .Prompt("Video fb poll count of each open structure")
                    .Default(2);
            }

            if (VideoFb.Value)
            {
                VideoFbSplashscreen = this.Config<bool>("VIDEO_FB_SPLASHSCREEN")
                    .Prompt("Enable Splashscreen when Framebuffer Driver is registered")
                    .Default(false)
                    .Help("This feature allows a splashscreen image to be displayed during the\nFramebuffer     device driver register function. It provides the following\nfunctionality:\n- Choice of 80x80, 160x160 or 320x320 default \"NX\" logos\n- Alternative \"out-of-tree\" image as splashscreen\n- Configurable background colour (default black)\n- Bit-per-pixel choice (32/24/16/8/Greyscale/Mono) to suit the LCD used\n- Splashscreen can be set to remain displayed for 'n' seconds ('n' can be 0)\n- Splashscreen can be cleared (to black) once framebuffer device register is\n  complete\n- Python \"splashscreen_converter.py\" tool (in NuttX tools directory) can be used\n  to create custom splashscreens - note the tool restricts the number of colours\n  to 256.");
            }

            if (VideoFbSplashscreen.Value)
            {
                SplashscreenImageSelectionAndConfiguration = this.Add(new VideoSplashscreenImageSelectionAndConfigurationMenu());
            }

            VideoStream = this.Config<bool>("VIDEO_STREAM")
                .Prompt("Video Stream Support")
                .Default(false)
                .Help("Enable video Stream support");

            if (VideoFb.Value)
            {
                GoldfishFb = this.Config<bool>("GOLDFISH_FB")
                    .Prompt("Goldfish Framebuffer character driver")
                    .Default(false);
            }

            if (VideoFb.Value)
            {
                GoldfishGpuFb = this.Config<bool>("GOLDFISH_GPU_FB")
                    .Prompt("Goldfish GPU Framebuffer character driver")
                    .Default(false);
            }

            if (GoldfishGpuFb.Value)
            {
                SelectedSelectGoldfishGpuFramebufferFormat = this.Choice<SelectGoldfishGpuFramebufferFormat>(choice =>
                {
                    choice.Prompt("Select Goldfish GPU Framebuffer format");
                    choice.Default(SelectGoldfishGpuFramebufferFormat.Rgb565);

                    choice.Option(SelectGoldfishGpuFramebufferFormat.Rgb565, "GOLDFISH_GPU_FB_RGB565", "RGB565");

                    choice.Option(SelectGoldfishGpuFramebufferFormat.Bgra8888, "GOLDFISH_GPU_FB_BGRA8888", "BGRA8888");
                });
            }

            if (GoldfishGpuFb.Value)
            {
                GoldfishGpuFbPriority = this.Config<int>("GOLDFISH_GPU_FB_PRIORITY")
                    .Prompt("Goldfish GPU Framebuffer vsync task priority")
                    .Default(100);
            }

            if (GoldfishFb.Value)
            {
                GoldfishFbVideoMode = this.Config<bool>("GOLDFISH_FB_VIDEO_MODE")
                    .Prompt("Goldfish Framebuffer display mode")
                    .Default(false)
                    .Help("GOLDFISH_FB_VIDEO_MODE = y  enable video mode\nGOLDFISH_FB_VIDEO_MODE = n  enable command mode");
            }

            if (GoldfishFb.Value)
            {
                GoldfishFbFrameNbuffer = this.Config<int>("GOLDFISH_FB_FRAME_NBUFFER")
                    .Prompt("Goldfish fb vsync size")
                    .Default(2);
            }

            if (VideoStream.Value)
            {
                VideoReqbufsCountMax = this.Config<int>("VIDEO_REQBUFS_COUNT_MAX")
                    .Prompt("Maximum Video reqbuf buffers count")
                    .Default(3);

                VideoSceneBacklight = this.Config<bool>("VIDEO_SCENE_BACKLIGHT")
                    .Prompt("Enable backlight scene")
                    .Default(true)
                    .Help("Enable backlight scene");

                VideoSceneBeachsnow = this.Config<bool>("VIDEO_SCENE_BEACHSNOW")
                    .Prompt("Enable beach snow scene")
                    .Default(true)
                    .Help("Enable beach snow scene");

                VideoSceneCandlelight = this.Config<bool>("VIDEO_SCENE_CANDLELIGHT")
                    .Prompt("Enable candle light scene")
                    .Default(true)
                    .Help("Enable candle light scene");

                VideoSceneDawndusk = this.Config<bool>("VIDEO_SCENE_DAWNDUSK")
                    .Prompt("Enable dawn dusk scene")
                    .Default(true)
                    .Help("Enable dawn dusk scene");

                VideoSceneFallcolors = this.Config<bool>("VIDEO_SCENE_FALLCOLORS")
                    .Prompt("Enable fall colors scene")
                    .Default(true)
                    .Help("Enable fall colors scene");

                VideoSceneFireworks = this.Config<bool>("VIDEO_SCENE_FIREWORKS")
                    .Prompt("Enable fireworks scene")
                    .Default(true)
                    .Help("Enable fireworks scene");

                VideoSceneLandscape = this.Config<bool>("VIDEO_SCENE_LANDSCAPE")
                    .Prompt("Enable landscape scene")
                    .Default(true)
                    .Help("Enable landscape scene");

                VideoSceneNight = this.Config<bool>("VIDEO_SCENE_NIGHT")
                    .Prompt("Enable night scene")
                    .Default(true)
                    .Help("Enable night scene");

                VideoScenePartyindoor = this.Config<bool>("VIDEO_SCENE_PARTYINDOOR")
                    .Prompt("Enable party and indoor scene")
                    .Default(true)
                    .Help("Enable party and indoor scene");

                VideoScenePortrait = this.Config<bool>("VIDEO_SCENE_PORTRAIT")
                    .Prompt("Enable portrait scene")
                    .Default(true)
                    .Help("Enable portrait scene");

                VideoSceneSports = this.Config<bool>("VIDEO_SCENE_SPORTS")
                    .Prompt("Enable sports scene")
                    .Default(true)
                    .Help("Enable sports scene");

                VideoSceneSunset = this.Config<bool>("VIDEO_SCENE_SUNSET")
                    .Prompt("Enable sunset scene")
                    .Default(true)
                    .Help("Enable sunset scene");

                VideoSceneText = this.Config<bool>("VIDEO_SCENE_TEXT")
                    .Prompt("Enable text scene")
                    .Default(true)
                    .Help("Enable text scene");
            }

            VideoMax7456 = this.Config<bool>("VIDEO_MAX7456")
                .Prompt("Maxim 7456 Monochrome OSD")
                .Default(false)
                .Help("Support for the Maxim 7456 monochrome on-screen display\nmultiplexer.");
            if (Symbols.VideoMax7456.Value)
            {
                Symbols.Spi.Value = true;
            }

            VideoIsx012 = this.Config<bool>("VIDEO_ISX012")
                .Prompt("ISX012 Image sensor")
                .Default(false);
            if (Symbols.VideoIsx012.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (VideoIsx012.Value)
            {
                VideoIsx012Regdebug = this.Config<bool>("VIDEO_ISX012_REGDEBUG")
                    .Prompt("Enable to read registers of ISX012 for test")
                    .Default(false)
                    .Help("Enable to read registers of ISX012 for test.");
            }

            VideoIsx019 = this.Config<bool>("VIDEO_ISX019")
                .Prompt("ISX019 Image sensor")
                .Default(false);
            if (Symbols.VideoIsx019.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (VideoIsx019.Value)
            {
                SelectedHdrModeSelection = this.Choice<HdrModeSelection>(choice =>
                {
                    choice.Prompt("HDR mode selection");
                    choice.Default(HdrModeSelection.Dol3);
                    choice.Help("ISX019 has the DOL-HDR feature, which combines images with different exposure so that\nboth bright and dark data of high-contrast subject can be viewed at the same time.\nSelect DOLX(X = 2 or 3), in which X represents the number of combined images.");

                    choice.Option(HdrModeSelection.Dol3, "VIDEO_ISX019_DOL3", "DOL3")
                        .Help("DOL3 is the mode that combines 3 images with different exposure.");

                    choice.Option(HdrModeSelection.Dol2, "VIDEO_ISX019_DOL2", "DOL2")
                        .Help("DOL2 is the mode that combines 2 images with different exposure.");
                });

                VideoIsx019InitialJpegQuality = this.Config<int>("VIDEO_ISX019_INITIAL_JPEG_QUALITY")
                    .Prompt("Initial JPEG quality")
                    .Default(70)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("100"))
                    .Help("The initial JPEG quality.");

                VideoIsx019NameWithVersion = this.Config<bool>("VIDEO_ISX019_NAME_WITH_VERSION")
                    .Prompt("ISX019 Image sensor name with version number")
                    .Default(false)
                    .Help("ISX019 Camera board has FPGA for encoding JPEG image.\nThis FPGA has a version number for the circuit.\nThis option enables to report FPGA version with driver name.");

                VideoIsx019Regdebug = this.Config<bool>("VIDEO_ISX019_REGDEBUG")
                    .Prompt("Enable to read registers of ISX019 for test")
                    .Default(false)
                    .Help("Enable to read registers of ISX019 for test.");
            }

            if (Symbols.AllowGplComponents.Value)
            {
                VideoOv2640 = this.Config<bool>("VIDEO_OV2640")
                    .Prompt("OV2640 camera chip")
                    .Default(false);
                if (Symbols.VideoOv2640.Value)
                {
                    Symbols.I2c.Value = true;
                }
            }

            if (VideoOv2640.Value)
            {
                Ov2640I2caddr = this.Config<Hex>("OV2640_I2CADDR")
                    .Prompt("I2C address (7-bit)")
                    .Default(static () => RuleValue.From("0x21"))
                    .Help("OV2640 I2C address in 7-bit format");

                Ov2640Frequency = this.Config<int>("OV2640_FREQUENCY")
                    .Prompt("I2C frequency")
                    .Default(400000)
                    .Help("OV2640 I2C frequency");

                SelectedColorFormat = this.Choice<ColorFormat>(choice =>
                {
                    choice.Prompt("Color format");
                    choice.Default(ColorFormat.Rgb565Colorfmt);

                    choice.Option(ColorFormat.Rgb565Colorfmt, "OV2640_RGB565_COLORFMT", "RGB565");

                    choice.Option(ColorFormat.Yuv422Colorfmt, "OV2640_YUV422_COLORFMT", "YUV422");
                });

                Ov2640Jpeg = this.Config<bool>("OV2640_JPEG")
                    .Prompt("JPEG output format")
                    .Default(false)
                    .Help("Select JPEG output format");

                if (Ov2640Jpeg.Value)
                {
                    SelectedJpegResolution = this.Choice<JpegResolution>(choice =>
                    {
                        choice.Prompt("JPEG resolution");
                        choice.Default(JpegResolution.SvgaResolution);

                        choice.Option(JpegResolution.QcifResolution, "OV2640_JPEG_QCIF_RESOLUTION", "QCIF (176x144)");

                        choice.Option(JpegResolution.QvgaResolution, "OV2640_JPEG_QVGA_RESOLUTION", "QVGA (320x240)");

                        choice.Option(JpegResolution.CifResolution, "OV2640_JPEG_CIF_RESOLUTION", "CIF (352x288)");

                        choice.Option(JpegResolution.VgaResolution, "OV2640_JPEG_VGA_RESOLUTION", "VGA (640x480)");

                        choice.Option(JpegResolution.SvgaResolution, "OV2640_JPEG_SVGA_RESOLUTION", "SVGA (800x600)");

                        choice.Option(JpegResolution.XvgaResolution, "OV2640_JPEG_XVGA_RESOLUTION", "XVGA (1024x768)");

                        choice.Option(JpegResolution.SxvgaResolution, "OV2640_JPEG_SXVGA_RESOLUTION", "SXVGA (1280x1024)");

                        choice.Option(JpegResolution.UxgaResolution, "OV2640_JPEG_UXGA_RESOLUTION", "UXVGA (1600x1200)");
                    });
                }

                if (!Ov2640Jpeg.Value)
                {
                    SelectedOutputResolution = this.Choice<OutputResolution>(choice =>
                    {
                        choice.Prompt("Output resolution");
                        choice.Default(OutputResolution.SvgaResolution);

                        choice.Option(OutputResolution.QcifResolution, "OV2640_QCIF_RESOLUTION", "QCIF (176x144)");

                        choice.Option(OutputResolution.QvgaResolution, "OV2640_QVGA_RESOLUTION", "QVGA (320x240)");

                        choice.Option(OutputResolution.CifResolution, "OV2640_CIF_RESOLUTION", "CIF (352x288)");

                        choice.Option(OutputResolution.VgaResolution, "OV2640_VGA_RESOLUTION", "VGA (640x480)");

                        choice.Option(OutputResolution.SvgaResolution, "OV2640_SVGA_RESOLUTION", "SVGA (800x600)");

                        choice.Option(OutputResolution.XvgaResolution, "OV2640_XVGA_RESOLUTION", "XVGA (1024x768)");

                        choice.Option(OutputResolution.SxgaResolution, "OV2640_SXGA_RESOLUTION", "SXVGA (1280x1024)");

                        choice.Option(OutputResolution.UxgaResolution, "OV2640_UXGA_RESOLUTION", "UXVGA (1600x1200)");
                    });
                }

                if (Symbols.DebugFeatures.Value)
                {
                    Ov2640Regdebug = this.Config<bool>("OV2640_REGDEBUG")
                        .Prompt("Register level debug output")
                        .Default(false)
                        .Help("Enable details, register level debug output.");
                }
            }

            VideoGc0308 = this.Config<bool>("VIDEO_GC0308")
                .Prompt("GC0308 camera chip")
                .Default(false)
                .Help("GC0308 VGA CMOS image sensor with DVP interface.");
            if (Symbols.VideoGc0308.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (Symbols.Video.Value)
            {
                GoldfishCamera = this.Config<bool>("GOLDFISH_CAMERA")
                    .Prompt("Goldfish camera support")
                    .Default(false);
            }

            if (GoldfishCamera.Value)
            {
                GoldfishCameraPipePath = this.Config<string>("GOLDFISH_CAMERA_PIPE_PATH")
                    .Prompt("Goldfish camera pipe path")
                    .Default("/dev/goldfish_pipe");
            }

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Video.Vnc.VncMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Video.Mipidsi.MipidsiMenu>();
        }
    }
}

internal sealed class VideoSplashscreenImageSelectionAndConfigurationMenu : Menu
{
    public enum SelectSplashscreenImageSource { Nxlogo, Custom }
    public enum SelectNXlogoBitmapSizeToUse { Value320, Value160, Value80 }
    public enum SelectSplashscreenBitsPerPixelBpp { Bpp32, Bpp24, Bpp16, Mono, Grey }
    public Choice<SelectSplashscreenImageSource> SelectedSelectSplashscreenImageSource { get; private set; } = null!;
    public Choice<SelectNXlogoBitmapSizeToUse> SelectedSelectNXlogoBitmapSizeToUse { get; private set; } = null!;
    public Choice<SelectSplashscreenBitsPerPixelBpp> SelectedSelectSplashscreenBitsPerPixelBpp { get; private set; } = null!;
    public Config<Hex> VideoFbSplashscreenBgColour { get; private set; } = null!;
    public Config<int> VideoFbSplashscreenDispTime { get; private set; } = null!;
    public Config<bool> VideoFbSplashscreenClrOnExit { get; private set; } = null!;

    internal VideoSplashscreenImageSelectionAndConfigurationMenu() : base("Splashscreen Image Selection and Configuration")
    {
        SelectedSelectSplashscreenImageSource = this.Choice<SelectSplashscreenImageSource>(choice =>
        {
            choice.Prompt("Select Splashscreen Image Source");
            choice.Default(SelectSplashscreenImageSource.Nxlogo);

            choice.Option(SelectSplashscreenImageSource.Nxlogo, "VIDEO_FB_SPLASHSCREEN_NXLOGO", "Use default NuttX NX Logo");

            choice.Option(SelectSplashscreenImageSource.Custom, "VIDEO_FB_SPLASHSCREEN_CUSTOM", "Use Custom file as splashscreen")
                .Help("This must be a compiled C source file, such as fb_splash.o, created\nas a c src file using the splashscreen_converter.py Python script,\navailable in the nuttx/tools directory, and compiled as part of the\nbuild.\nTypically this would be a source file of an out-of-tree custom board.");
        });

        if (SelectedSelectSplashscreenImageSource.Is(SelectSplashscreenImageSource.Nxlogo))
        {
            SelectedSelectNXlogoBitmapSizeToUse = this.Choice<SelectNXlogoBitmapSizeToUse>(choice =>
            {
                choice.Prompt("Select NXlogo bitmap size to use");
                choice.Default(SelectNXlogoBitmapSizeToUse.Value160);

                choice.Option(SelectNXlogoBitmapSizeToUse.Value320, "VIDEO_FB_SPLASHSCREEN_NXLOGO_320", "320x320 pixels");

                choice.Option(SelectNXlogoBitmapSizeToUse.Value160, "VIDEO_FB_SPLASHSCREEN_NXLOGO_160", "160x160 pixels");

                choice.Option(SelectNXlogoBitmapSizeToUse.Value80, "VIDEO_FB_SPLASHSCREEN_NXLOGO_80", "80x80 pixels");
            });
        }

        SelectedSelectSplashscreenBitsPerPixelBpp = this.Choice<SelectSplashscreenBitsPerPixelBpp>(choice =>
        {
            choice.Prompt("Select Splashscreen Bits-per-pixel (BPP)");
            choice.Default(SelectSplashscreenBitsPerPixelBpp.Bpp32);

            choice.Option(SelectSplashscreenBitsPerPixelBpp.Bpp32, "VIDEO_FB_SPLASHSCREEN_BPP32", "32BPP (ARGB)");

            choice.Option(SelectSplashscreenBitsPerPixelBpp.Bpp24, "VIDEO_FB_SPLASHSCREEN_BPP24", "24BPP (RGB)");

            choice.Option(SelectSplashscreenBitsPerPixelBpp.Bpp16, "VIDEO_FB_SPLASHSCREEN_BPP16", "16BPP (RGB565)");

            choice.Option(SelectSplashscreenBitsPerPixelBpp.Mono, "VIDEO_FB_SPLASHSCREEN_MONO", "Monochrome");

            choice.Option(SelectSplashscreenBitsPerPixelBpp.Grey, "VIDEO_FB_SPLASHSCREEN_GREY", "Greyscale (8BPP)");
        });

        VideoFbSplashscreenBgColour = this.Config<Hex>("VIDEO_FB_SPLASHSCREEN_BG_COLOUR")
            .Prompt("Hex (A)RGB background colour for splashscreen")
            .Default(static () => RuleValue.From("0"))
            .Help("default is black");

        VideoFbSplashscreenDispTime = this.Config<int>("VIDEO_FB_SPLASHSCREEN_DISP_TIME")
            .Prompt("Time to sleep once Splashscreen displayed")
            .Default(1);

        VideoFbSplashscreenClrOnExit = this.Config<bool>("VIDEO_FB_SPLASHSCREEN_CLR_ON_EXIT")
            .Prompt("Clear Framebuffer memory when driver registration is complete")
            .Default(true);
    }
}
