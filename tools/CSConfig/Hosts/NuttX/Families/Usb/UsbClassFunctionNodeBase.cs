using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families.Usb;

public abstract record UsbClassFunctionNodeBase : DeviceNode, IUsbFunctionNode, IBindableDeviceNode
{
    protected UsbClassFunctionNodeBase(
        string name,
        string defaultInterfaceName,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, callerFile, callerMember)
    {
        InterfaceName = defaultInterfaceName;
    }

    public IUsbDeviceNode? Parent { get; init; }
    protected override IDeviceNode? ParentNode => Parent;
    public override InitLevel Level => InitLevel.External;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => CNull.Value;

    public abstract UsbFunctionKind FunctionKind { get; }
    public string InterfaceName { get; init; }
    byte? IUsbFunctionNode.ManualIntInEp => GetManualIntInEp();
    public byte? ManualBulkInEp { get; init; }
    public byte? ManualBulkOutEp { get; init; }
    public CompiledUsbFunctionAllocation? CompiledAllocation { get; init; }

    protected abstract string FunctionLabel { get; }
    protected virtual byte? GetManualIntInEp() => null;

    public IUsbFunctionNode WithCompiledAllocation(IUsbDeviceNode compiledParent, CompiledUsbFunctionAllocation allocation)
    {
        ArgumentNullException.ThrowIfNull(compiledParent);
        ArgumentNullException.ThrowIfNull(allocation);
        return this with { Parent = compiledParent, CompiledAllocation = allocation };
    }

    public virtual IDeviceNode Bind(NodeBindContext ctx)
    {
        IDeviceNode? effectiveParent = ctx.AssignedParent ?? ctx.ResolveOrNull(Parent);
        if (ctx.IsRemapOnly)
            return this with { Parent = effectiveParent as IUsbDeviceNode ?? Parent };

        if (effectiveParent is not IUsbDeviceNode usbParent)
        {
            ctx.Error(Source, "OSCFG_TOPOLOGY",
                $"USB {FunctionLabel} function '{Name}' parent must be an IUsbDeviceNode.");
            return this with { Parent = null, CompiledAllocation = null };
        }

        return this with { Parent = usbParent, CompiledAllocation = null };
    }

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    protected void ValidateBase(ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(ctx);

        FamilyDmaValidation.ValidateStandaloneDeviceName(ctx, Source, Name);

        if (Parent is null)
        {
            ctx.Error(Source, "OSCFG_TOPOLOGY",
                $"USB {FunctionLabel} function '{Name}' parent must be an IUsbDeviceNode.");
        }
    }

    protected void ValidateCompiledAllocation(ValidationContext ctx)
    {
        if (CompiledAllocation is null)
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"USB {FunctionLabel} function '{Name}' has not been compiled by UsbCompositeCompiler.");
        }
    }
}
