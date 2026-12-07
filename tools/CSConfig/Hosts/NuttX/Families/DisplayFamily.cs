using System.Globalization;
using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public enum DisplayPixelFormat : uint
{
    Rgb565 = 1,
    Rgb888 = 2,
    Xrgb8888 = 3,
    Argb8888 = 4
}

public enum DisplaySignalPolarity : uint
{
    ActiveLow = 0,
    ActiveHigh = 1
}

public enum DisplayPixelClockEdge : uint
{
    SampleFalling = 0,
    SampleRising = 1
}

public enum DisplayBacklightKind : uint
{
    None = 0,
    Pwm = 1,
    Gpio = 2
}

public sealed class DisplayBacklight
{
    private DisplayBacklight(DisplayBacklightKind kind, IPwmChannelNode? pwmChannel, IGpioNode? gpioPin)
    {
        Kind = kind;
        PwmChannel = pwmChannel;
        GpioPin = gpioPin;
    }

    public static DisplayBacklight None { get; } = new(DisplayBacklightKind.None, null, null);

    public static DisplayBacklight Pwm(IPwmChannelNode channel)
    {
        ArgumentNullException.ThrowIfNull(channel);
        return new(DisplayBacklightKind.Pwm, channel, null);
    }

    public static DisplayBacklight Gpio(IGpioNode gpio)
    {
        ArgumentNullException.ThrowIfNull(gpio);
        return new(DisplayBacklightKind.Gpio, null, gpio);
    }

    public DisplayBacklightKind Kind { get; }
    public IPwmChannelNode? PwmChannel { get; }
    public IGpioNode? GpioPin { get; }
    public IDeviceNode? Device => (IDeviceNode?)PwmChannel ?? GpioPin;
}

public sealed record RgbPanel(
    string Name,
    ushort Width,
    ushort Height,
    ushort Hsw,
    ushort Hbp,
    ushort Hfp,
    ushort Vsh,
    ushort Vbp,
    ushort Vfp,
    uint PclkMinHz,
    uint PclkTypHz,
    uint PclkMaxHz,
    DisplayPixelFormat DefaultFormat = DisplayPixelFormat.Rgb888,
    DisplaySignalPolarity HsyncPolarity = DisplaySignalPolarity.ActiveLow,
    DisplaySignalPolarity VsyncPolarity = DisplaySignalPolarity.ActiveLow,
    DisplaySignalPolarity DePolarity = DisplaySignalPolarity.ActiveLow,
    DisplayPixelClockEdge PixelClockEdge = DisplayPixelClockEdge.SampleRising,
    ushort ResetPulseMs = 10,
    ushort ResetSettleMs = 120,
    byte PowerOnBlankFrames = 2)
{
    public uint TotalWidth => (uint)Hsw + Hbp + Width + Hfp;
    public uint TotalHeight => (uint)Vsh + Vbp + Height + Vfp;
    public uint BytesPerPixel => DisplayFamily.BytesPerPixel(DefaultFormat);

    public ulong ActiveLineBandwidthBytesPerSec(uint actualPclkHz = 0u) =>
        (ulong)(actualPclkHz > 0u ? actualPclkHz : PclkTypHz) * BytesPerPixel;

    public uint RefreshMillihertz(uint actualPclkHz = 0u)
    {
        ulong pixelsPerFrame = (ulong)TotalWidth * TotalHeight;
        if (pixelsPerFrame == 0UL)
            return 0u;
        ulong pclk = actualPclkHz > 0u ? actualPclkHz : PclkTypHz;
        return checked((uint)((pclk * 1000UL) / pixelsPerFrame));
    }

    public void Validate(ValidationContext ctx, SourceRef source, string ownerName)
    {
        ArgumentNullException.ThrowIfNull(ctx);
        ArgumentNullException.ThrowIfNull(source);

        if (Width == 0 || Height == 0)
        {
            ctx.Error(source, "OSCFG_VALUE_RANGE",
                $"Display '{ownerName}' panel '{Name}' dimensions ({Width}x{Height}) must both be > 0.");
        }

        if (Hsw == 0 || Vsh == 0)
        {
            ctx.Error(source, "OSCFG_VALUE_RANGE",
                $"Display '{ownerName}' panel '{Name}' sync widths (HSW={Hsw}, VSH={Vsh}) must be >= 1.");
        }

        if (Vfp == 0)
        {
            ctx.Error(source, "OSCFG_VALUE_RANGE",
                $"Display '{ownerName}' panel '{Name}' vertical front porch VFP must be >= 1 so line interrupt falls inside active blanking.");
        }

        if (PclkMinHz == 0u || PclkTypHz < PclkMinHz || PclkMaxHz < PclkTypHz)
        {
            ctx.Error(source, "OSCFG_CLOCK_CONFLICT",
                $"Display '{ownerName}' panel '{Name}' pixel clock bounds [{PclkMinHz}..{PclkTypHz}..{PclkMaxHz}] Hz are invalid.");
        }

        if (DisplayFamily.BytesPerPixel(DefaultFormat) == 0u)
        {
            ctx.Error(source, "OSCFG_VALUE_RANGE",
                $"Display '{ownerName}' panel '{Name}' has unsupported pixel format '{DefaultFormat}'.");
        }
    }
}

public interface IDisplayNode : IDeviceNode
{
    ushort Width { get; }
    ushort Height { get; }
    uint PixelClockHz { get; }
    DisplayPixelFormat DefaultFormat { get; }
    bool UsesHardwareScanout { get; }
    DisplayBacklight Backlight { get; }
    IGpioNode? ResetPin { get; }
    uint DefaultBrightnessPpm { get; }
    uint DefaultBackgroundRgb888 { get; }
    ushort ResetPulseMs { get; }
    ushort ResetSettleMs { get; }
    byte PowerOnBlankFrames { get; }
    byte MaxLayers { get; }
}

public sealed class DisplayFamily : IFamilyPackage
{
    public const string DevicesBudgetKey = "devices";
    public const byte MaxLayersAbi = 32;
    public const uint BrightnessPpmMax = 1_000_000u;
    public const uint DefaultBrightnessPpm = 800_000u;

    public const double SdramEffectiveEfficiency = 0.65;
    public const double BandwidthWarningThreshold = 0.75;
    public const double BandwidthErrorThreshold = 0.90;

    private const string SurfacePublicHeader = "<nuttx/typed/surface.h>";
    private const string DisplayPublicHeader = "<nuttx/typed/display.h>";
    private const string DisplayBackendHeader = "<nuttx/typed/backend/display.h>";
    private const string DisplayStorageHeader = "<nuttx/typed/backend/display_storage.h>";

    private static readonly CType FamilyConfigStructType =
        new("os_display_family_config_t", DisplayBackendHeader);

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("reset_gpio_dev", new CRefNode(null!)),
            new CField("backlight_dev", new CRefNode(null!)),
            new CField("default_brightness_ppm", new CInt(DefaultBrightnessPpm, CIntKind.U32)),
            new CField("default_bg_rgb888", new CInt(0UL, CIntKind.Hex32)),
            new CField("reset_pulse_ms", new CInt(10UL, CIntKind.U16)),
            new CField("reset_settle_ms", new CInt(120UL, CIntKind.U16)),
            new CField("power_on_blank_frames", new CInt(2UL, CIntKind.U8))
        ]);

    public static FamilyRef Ref { get; } = new(
        Name: "display",
        ConfigSymbol: "OS_DISPLAY",
        DeviceType: new CType("os_display_dev", DisplayStorageHeader),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: DisplayPublicHeader,
        StorageHeader: DisplayStorageHeader,
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static DisplayFamily Package { get; } = new();

    private DisplayFamily() { }

    public FamilyRef Family => Ref;

    public string CFamilyEnumMacro => "OS_FAMILY_DISPLAY";

    public bool IsSessionParked => true;

    public string? ResetFunction => "os_display_family_reset";

    public int TeardownOrder => 40;

    public static uint BytesPerPixel(DisplayPixelFormat format) => format switch
    {
        DisplayPixelFormat.Rgb565 => 2u,
        DisplayPixelFormat.Rgb888 => 3u,
        DisplayPixelFormat.Xrgb8888 => 4u,
        DisplayPixelFormat.Argb8888 => 4u,
        _ => 0u
    };

    public static CIdent MapPixelFormat(DisplayPixelFormat format) => format switch
    {
        DisplayPixelFormat.Rgb565 => new CIdent("OS_PIXEL_FMT_RGB565", SurfacePublicHeader, 1UL, CIntKind.U32),
        DisplayPixelFormat.Rgb888 => new CIdent("OS_PIXEL_FMT_RGB888", SurfacePublicHeader, 2UL, CIntKind.U32),
        DisplayPixelFormat.Xrgb8888 => new CIdent("OS_PIXEL_FMT_XRGB8888", SurfacePublicHeader, 3UL, CIntKind.U32),
        DisplayPixelFormat.Argb8888 => new CIdent("OS_PIXEL_FMT_ARGB8888", SurfacePublicHeader, 4UL, CIntKind.U32),
        _ => throw new ArgumentOutOfRangeException(nameof(format), format, "Unsupported DisplayPixelFormat.")
    };

    public string? DescribeDevice(IDeviceNode node)
    {
        if (node is not IDisplayNode disp)
            return null;

        string bl = disp.Backlight?.Kind switch
        {
            DisplayBacklightKind.Pwm when disp.Backlight.PwmChannel is not null => $"PWM:{disp.Backlight.PwmChannel.Name}",
            DisplayBacklightKind.Gpio when disp.Backlight.GpioPin is not null => $"GPIO:{disp.Backlight.GpioPin.Name}",
            _ => "no-bl"
        };
        string pclk = disp.PixelClockHz > 0u
            ? string.Create(CultureInfo.InvariantCulture, $" @ {disp.PixelClockHz / 1_000_000.0:F2} MHz")
            : string.Empty;
        string rst = disp.ResetPin is not null ? $", rst:{disp.ResetPin.Name}" : string.Empty;
        string layers = disp.MaxLayers > 1
            ? string.Create(CultureInfo.InvariantCulture, $", {disp.MaxLayers} layers")
            : string.Empty;
        return string.Create(
            CultureInfo.InvariantCulture,
            $"{disp.Width}x{disp.Height} {disp.DefaultFormat}{pclk}, {bl}{rst}{layers}");
    }

    public static DriverSupport Support(
        DriverRef driver,
        uint maxDevices = 1,
        IReadOnlyList<string>? extraConfigSymbols = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        ArgumentNullException.ThrowIfNull(driver);
        if (!IsDisplayFamily(driver.Family))
        {
            throw new ArgumentException(
                $"Driver '{driver.Symbol}' belongs to family '{driver.Family.Name}', expected '{Ref.Name}'.",
                nameof(driver));
        }

        if (maxDevices == 0u)
        {
            throw new ArgumentOutOfRangeException(
                nameof(maxDevices),
                maxDevices,
                "OSCFG_CONFIG_MISSING: Display DriverSupport maxDevices must be greater than 0.");
        }

        return new DriverSupport(
            driver,
            maxDevices,
            new Dictionary<string, uint>(StringComparer.Ordinal) { [DevicesBudgetKey] = maxDevices },
            extraConfigSymbols ?? (driver.SupportsDma ? ["OS_DMA"] : null),
            new SourceRef(file, member),
            driver.SupportsDma ? [TransportMode.Dma] : null);
    }

    public static FamilyCapacity Max(
        uint devices,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "") =>
        new(
            Ref,
            new Dictionary<string, uint>(StringComparer.Ordinal) { [DevicesBudgetKey] = devices },
            new SourceRef(file, member));

    public IReadOnlyDictionary<string, uint> AggregateUsage(IEnumerable<IDeviceNode> devices)
    {
        ArgumentNullException.ThrowIfNull(devices);
        uint count = 0u;
        foreach (var d in devices)
        {
            if (IsDisplayFamily(d.Family))
                checked { count++; }
        }

        return new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = count
        };
    }

    public IReadOnlyDictionary<string, uint> MergeCapacity(
        IEnumerable<IDeviceNode> mainDevices,
        IEnumerable<DriverSupport> alsoSupport,
        IEnumerable<FamilyCapacity> explicitCapacities,
        ValidationContext ctx,
        SourceRef? defaultCapacitySource = null)
    {
        ArgumentNullException.ThrowIfNull(mainDevices);
        ArgumentNullException.ThrowIfNull(alsoSupport);
        ArgumentNullException.ThrowIfNull(explicitCapacities);
        ArgumentNullException.ThrowIfNull(ctx);

        uint minDevices = AggregateUsage(mainDevices)[DevicesBudgetKey];
        foreach (var sup in alsoSupport)
        {
            if (!IsDisplayFamily(sup.Driver.Family))
                continue;

            var supSrc = sup.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.AlsoSupport");
            if (sup.MaxDevices == 0u)
            {
                ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                    $"Display Firmware.AlsoSupport MaxDevices for driver '{sup.Driver.Symbol}' must be greater than 0.");
            }
            checked { minDevices += sup.MaxDevices; }
        }

        uint finalDevices = minDevices;
        foreach (var cap in explicitCapacities)
        {
            if (!IsDisplayFamily(cap.Family) || cap.Limits is null)
                continue;

            var src = cap.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
            foreach (var (key, value) in cap.Limits)
            {
                if (key == DevicesBudgetKey)
                {
                    if (value < minDevices)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"Display Firmware.Capacity devices ({value}) cannot be less than main board + AlsoSupport requirement ({minDevices}).");
                    }
                    else
                    {
                        finalDevices = Math.Max(finalDevices, value);
                    }
                }
                else
                {
                    ctx.Error(src, "OSCFG_CONFIG_MISSING",
                        $"Unknown Display capacity budget key '{key}'. Expected '{DevicesBudgetKey}'.");
                }
            }
        }

        return new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = finalDevices
        };
    }

    public bool CheckSubset(
        IEnumerable<IDeviceNode> boardDevices,
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        ValidationContext ctx,
        SourceRef boardSource)
    {
        ArgumentNullException.ThrowIfNull(boardDevices);
        ArgumentNullException.ThrowIfNull(firmwareCapacity);
        ArgumentNullException.ThrowIfNull(ctx);
        ArgumentNullException.ThrowIfNull(boardSource);

        uint used = AggregateUsage(boardDevices)[DevicesBudgetKey];
        uint max = firmwareCapacity.GetValueOrDefault(DevicesBudgetKey, 0u);
        if (used > max)
        {
            ctx.Error(boardSource, "OSCFG_CONFIG_MISSING",
                $"Board uses {used} Display device(s), exceeding firmware capacity ({max}).");
            return false;
        }

        return true;
    }

    public IReadOnlyList<FamilyStoragePool> BuildStoragePools(
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        IEnumerable<IDeviceNode> devices)
    {
        ArgumentNullException.ThrowIfNull(firmwareCapacity);
        ArgumentNullException.ThrowIfNull(devices);

        uint maxDevices = firmwareCapacity.GetValueOrDefault(DevicesBudgetKey, 0u);
        if (maxDevices == 0u)
            return [];

        var devType = devices.FirstOrDefault(d => IsDisplayFamily(d.Family))?.Family.DeviceType ?? Ref.DeviceType;
        return
        [
            new FamilyStoragePool(
                Symbol: "g_os_display_devs",
                ElementType: devType,
                Count: maxDevices,
                IsDevicePool: true,
                FamilyName: Ref.Name,
                CFamilyEnumMacro: CFamilyEnumMacro)
        ];
    }

    public void ValidateBoard(IPlatform platform, ValidationContext ctx)
    {
        ValidateDisplayBandwidth(platform, ctx);
    }

    /// <summary>
    /// Auto-discovers external SDRAM bandwidth providers on the same board and checks every
    /// hardware-scanout display node against conservative effective read bandwidth
    /// (SdclkHz * (BusWidthBits / 8) * 0.65). Invoked once via <see cref="ValidateBoard"/>.
    /// </summary>
    public static void ValidateDisplayBandwidth(IPlatform platform, ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(platform);
        ArgumentNullException.ThrowIfNull(ctx);

        IExternalRamBandwidthProvider? bestRam = null;
        double bestBusReadBps = 0.0;
        foreach (var dev in platform.Devices)
        {
            if (dev is IExternalRamBandwidthProvider ram &&
                ram.RamBusWidthBits >= 8u &&
                ram.RamClockHz > 0UL)
            {
                double bps = (double)ram.RamClockHz * (ram.RamBusWidthBits / 8.0) * SdramEffectiveEfficiency;
                if (bps > bestBusReadBps)
                {
                    bestBusReadBps = bps;
                    bestRam = ram;
                }
            }
        }

        if (bestRam is null)
            return;

        foreach (var dev in platform.Devices)
        {
            if (dev is IDisplayNode disp && disp.UsesHardwareScanout)
            {
                ValidateDisplayBandwidth(disp, bestRam.RamBusWidthBits, bestRam.RamClockHz, ctx);
            }
        }
    }

    public static void ValidateDisplayBandwidth(
        IDisplayNode disp,
        uint ramBusWidthBits,
        ulong ramClockHz,
        ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(disp);
        ArgumentNullException.ThrowIfNull(ctx);

        if (!disp.UsesHardwareScanout || ramBusWidthBits < 8u || ramClockHz == 0UL || disp.PixelClockHz == 0u)
            return;

        uint bpp = BytesPerPixel(disp.DefaultFormat);
        if (bpp == 0u)
            return;

        double busReadBps = (double)ramClockHz * (ramBusWidthBits / 8.0) * SdramEffectiveEfficiency;
        double activeBps = (double)disp.PixelClockHz * bpp;
        double ratio = activeBps / busReadBps;

        if (ratio > BandwidthErrorThreshold)
        {
            ctx.Error(
                disp.Source,
                "OSCFG_DISPLAY_BANDWIDTH",
                string.Create(
                    CultureInfo.InvariantCulture,
                    $"Display '{disp.Name}' active-line scanout bandwidth ({activeBps / 1_000_000.0:F1} MB/s @ {disp.PixelClockHz / 1_000_000.0:F1} MHz {disp.DefaultFormat}) exceeds 90% of conservative external SDRAM read bandwidth ({busReadBps / 1_000_000.0:F1} MB/s, {ramBusWidthBits}-bit @ {ramClockHz / 1_000_000.0:F1} MHz, ratio {ratio * 100.0:F1}%)."));
        }
        else if (ratio > BandwidthWarningThreshold)
        {
            ctx.Warning(
                disp.Source,
                "OSCFG_DISPLAY_BANDWIDTH",
                string.Create(
                    CultureInfo.InvariantCulture,
                    $"Display '{disp.Name}' active-line scanout bandwidth ({activeBps / 1_000_000.0:F1} MB/s) consumes {ratio * 100.0:F1}% of conservative external SDRAM read bandwidth ({busReadBps / 1_000_000.0:F1} MB/s, {ramBusWidthBits}-bit @ {ramClockHz / 1_000_000.0:F1} MHz); consider RGB565/RGB888, lower refresh rate, or 32-bit SDRAM."));
        }
    }

    public static bool IsDisplayFamily(FamilyRef? f) =>
        f is not null && string.Equals(f.Name, "display", StringComparison.OrdinalIgnoreCase);
}

public abstract record DisplayNodeBase : DeviceNode, IDisplayNode, IBindableDeviceNode, IDmaTransportNode
{
    protected DisplayNodeBase(
        string name,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, callerFile, callerMember, source)
    {
    }

    public IDeviceNode? Parent { get; init; }
    protected override IDeviceNode? ParentNode => Parent;
    public override FamilyRef Family => DisplayFamily.Ref;

    public virtual ushort Width { get; init; }
    public virtual ushort Height { get; init; }
    public virtual uint PixelClockHz { get; init; }
    public virtual DisplayPixelFormat DefaultFormat { get; init; } = DisplayPixelFormat.Rgb888;
    public virtual bool UsesHardwareScanout { get; init; } = true;
    public DisplayBacklight Backlight { get; init; } = DisplayBacklight.None;
    public IGpioNode? ResetPin { get; init; }
    public uint DefaultBrightnessPpm { get; init; } = DisplayFamily.DefaultBrightnessPpm;
    public uint DefaultBackgroundRgb888 { get; init; } = 0x000000u;
    public virtual ushort ResetPulseMs { get; init; } = 10;
    public virtual ushort ResetSettleMs { get; init; } = 120;
    public virtual byte PowerOnBlankFrames { get; init; } = 2;
    public virtual byte MaxLayers { get; init; } = 1;

    public virtual bool UsesDmaTransport => UsesHardwareScanout;

    public virtual IEnumerable<IDeviceNode> DeclaredReferences
    {
        get
        {
            if (ResetPin is not null)
                yield return ResetPin;
            if (Backlight?.Device is { } blDev)
                yield return blDev;
        }
    }

    protected static DisplayBacklight RemapBacklight(DisplayBacklight? backlight, NodeBindContext ctx)
    {
        if (backlight is null)
            return DisplayBacklight.None;

        return backlight.Kind switch
        {
            DisplayBacklightKind.Pwm when backlight.PwmChannel is { } pwm => DisplayBacklight.Pwm(ctx.Resolve(pwm)),
            DisplayBacklightKind.Gpio when backlight.GpioPin is { } gpio => DisplayBacklight.Gpio(ctx.Resolve(gpio)),
            _ => backlight
        };
    }

    public virtual IDeviceNode Bind(NodeBindContext ctx)
    {
        var effectiveParent = ctx.AssignedParent ?? ctx.ResolveOrNull(Parent);
        return this with
        {
            Parent = effectiveParent,
            ResetPin = ctx.ResolveOrNull(ResetPin),
            Backlight = RemapBacklight(Backlight, ctx)
        };
    }

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public override CValue FamilyConfig => new CStruct(
        DisplayFamily.Ref.FamilyConfigType,
        [
            new CField("reset_gpio_dev", ResetPin is not null ? new CRefNode(ResetPin) : CNull.Value),
            new CField("backlight_dev", Backlight?.Device is { } blDev ? new CRefNode(blDev) : CNull.Value),
            new CField("default_brightness_ppm", new CInt(DefaultBrightnessPpm, CIntKind.U32)),
            new CField("default_bg_rgb888", new CInt(DefaultBackgroundRgb888 & 0x00FFFFFFu, CIntKind.Hex32)),
            new CField("reset_pulse_ms", new CInt(ResetPulseMs, CIntKind.U16)),
            new CField("reset_settle_ms", new CInt(ResetSettleMs, CIntKind.U16)),
            new CField("power_on_blank_frames", new CInt(PowerOnBlankFrames, CIntKind.U8))
        ]);

    public override void Validate(ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(ctx);

        if (Width == 0 || Height == 0)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"Display '{Name}' dimensions ({Width}x{Height}) must both be > 0.");
        }

        if (DisplayFamily.BytesPerPixel(DefaultFormat) == 0u)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"Display '{Name}' has unsupported pixel format '{DefaultFormat}'.");
        }

        if (DefaultBrightnessPpm > DisplayFamily.BrightnessPpmMax)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"Display '{Name}' defaultBrightnessPpm ({DefaultBrightnessPpm}) exceeds maximum ({DisplayFamily.BrightnessPpmMax}).");
        }

        if (DefaultBackgroundRgb888 > 0x00FFFFFFu)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"Display '{Name}' defaultBackgroundRgb888 (0x{DefaultBackgroundRgb888:X}) must be a 24-bit RGB888 value (<= 0xFFFFFF).");
        }

        if (MaxLayers is < 1 or > DisplayFamily.MaxLayersAbi)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"Display '{Name}' MaxLayers ({MaxLayers}) must be within [1..{DisplayFamily.MaxLayersAbi}].");
        }
        else if (!UsesHardwareScanout && MaxLayers > 1)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"Non-scanout display '{Name}' does not support MaxLayers > 1 (got {MaxLayers}).");
        }
    }
}
