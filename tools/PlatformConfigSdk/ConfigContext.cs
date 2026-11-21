using System.Runtime.CompilerServices;
using Nuttx.PlatformConfig.Compiler;
using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig;

public sealed class ConfigContext
{
    private readonly SourceCatalog sourceCatalog;
    private readonly ConfigRecordGraph records = new();
    private readonly ConfigOrigins origins = new();
    private readonly Dictionary<IConfigRecord, string> paths =
        new(ReferenceEqualityComparer.Instance);
    private readonly Dictionary<ResourceDescription, ResourceCapabilities> resourceFacts =
        new(ReferenceEqualityComparer.Instance);
    private readonly Dictionary<ResourceDescription, IConfigRecord> resourceRoots =
        new(ReferenceEqualityComparer.Instance);
    private readonly Dictionary<DeviceDescription, DeviceCapabilities> deviceFacts =
        new(ReferenceEqualityComparer.Instance);
    private readonly Dictionary<string, DeviceCapabilities> effectiveDevices;
    private readonly HashSet<string> usedSpiChipSelects = new(StringComparer.Ordinal);
    private readonly Dictionary<PlatformDefault, IConfigRecord> defaultRoots =
        new(ReferenceEqualityComparer.Instance);
    private readonly Dictionary<PlatformBootAction, PlatformDefault> bootDefaults =
        new(ReferenceEqualityComparer.Instance);
    private readonly Dictionary<PlatformBootAction, ClockSwitchPlan> bootClockGoals =
        new(ReferenceEqualityComparer.Instance);
    private readonly Dictionary<PlatformPlacement, DeviceDescription?> placementOwners =
        new(ReferenceEqualityComparer.Instance);
    private readonly IReadOnlyDictionary<string, SelectedClockTemplate> clockTemplates;
    private readonly SelectedPackageHost? selectedPackageHost;
    private readonly IReadOnlyDictionary<(uint FamilyId, uint BindingId, uint Role),
        ProductInterfaceTemplate> interfaceTemplates;
    private readonly List<ConfigDiagnostic> diagnostics = [];
    private readonly string sourcePath;
    private PlatformDescription? platform;

    internal ConfigContext(TargetCapabilities target, SourceCatalog sourceCatalog,
        IReadOnlyList<SelectedClockTemplate> selectedClockTemplates,
        EffectiveRoleCatalog roles, SelectedPackageHost? selectedPackageHost,
        IReadOnlyDictionary<(uint FamilyId, uint BindingId, uint Role),
            ProductInterfaceTemplate> interfaceTemplates,
        ulong configuredDmaPoolBytes, string sourcePath)
    {
        Target = target;
        this.sourceCatalog = sourceCatalog;
        this.selectedPackageHost = selectedPackageHost;
        this.interfaceTemplates = interfaceTemplates;
        Roles = roles;
        effectiveDevices = target.Devices.ToDictionary(item => item.Key,
            item => item.Value, StringComparer.Ordinal);
        this.sourcePath = sourcePath;
        ConfiguredDmaPoolBytes = configuredDmaPoolBytes;
        clockTemplates = selectedClockTemplates.ToDictionary(item => item.StableName,
            StringComparer.Ordinal);
    }

    public TargetCapabilities Target { get; }
    public ulong ConfiguredDmaPoolBytes { get; }
    internal IReadOnlyList<ConfigDiagnostic> Diagnostics => diagnostics;
    internal ConfigOrigins Origins => origins;
    internal IReadOnlyDictionary<DeviceDescription, DeviceCapabilities> DeviceFacts => deviceFacts;
    internal IReadOnlyDictionary<string, DeviceCapabilities> EffectiveDevices => effectiveDevices;
    internal EffectiveRoleCatalog Roles { get; }
    internal IReadOnlyDictionary<ResourceDescription, ResourceCapabilities> ResourceFacts => resourceFacts;
    internal IReadOnlyDictionary<ResourceDescription, IConfigRecord> ResourceRoots => resourceRoots;
    internal IReadOnlyDictionary<PlatformDefault, IConfigRecord> DefaultRoots => defaultRoots;
    internal IReadOnlyDictionary<PlatformBootAction, PlatformDefault> BootDefaults => bootDefaults;
    internal IReadOnlyDictionary<PlatformBootAction, ClockSwitchPlan> BootClockGoals => bootClockGoals;
    internal IReadOnlyDictionary<PlatformPlacement, DeviceDescription?> PlacementOwners => placementOwners;

    public PlatformDescription CreatePlatform(ulong productId, ulong revision,
        string? displayName = null,
        [CallerFilePath] string file = "", [CallerLineNumber] int line = 0)
    {
        if (platform is not null || productId == 0 || revision == 0 ||
            string.IsNullOrEmpty(file) || line <= 0)
            throw Reject("OSCFG_REFERENCE", "one nonzero product/revision root is required");
        var root = new PlatformDescription { ProductId = productId, Revision = revision };
        platform = root;
        records.BindRoot(root);
        paths.Add(root, "/");
        origins.AddNode(root, file, line, "/");
        DisplayName = displayName;
        return root;
    }

    internal string? DisplayName { get; private set; }
    internal string SourcePath => sourcePath;
    internal SourceCatalog SourceCatalog => sourceCatalog;

    public T ClockTemplate<T>(string stableName) where T : class, IConfigRecord
    {
        if (platform is null || string.IsNullOrWhiteSpace(stableName) ||
            !clockTemplates.TryGetValue(stableName, out var selected) ||
            selected.Root is not T ||
            !GeneratedRecordCatalog.TryGet(typeof(T), out var key) ||
            selected.SourceKey != key)
            throw Reject("OSCFG_REFERENCE", "clock template is not selected for this product");
        return (T)GeneratedRecordCatalog.CloneTree(selected.Root);
    }

    public T CreateRecord<T>(PlatformDescription owner) where T : class, IConfigRecord, new()
    {
        CheckOwner(owner);
        if (typeof(T) == typeof(PlatformDescription) ||
            !GeneratedRecordCatalog.TryGet(typeof(T), out var key) ||
            LookupRecord(key).RecordClass != "input_default")
            throw Reject("OSCFG_SCHEMA_VERSION", "unregistered input record type");
        var record = new T();
        if (record is not IConfigRecordIdentity identity || identity.SourceKey != key)
            throw Reject("OSCFG_SCHEMA_VERSION", "generated record identity mismatch");
        records.Register(owner, record);
        paths.Add(record, $"/records/{key.NamespaceBindingId}/{key.RecordId}");
        return record;
    }

    public T CreateOptions<T>(PlatformDescription owner, uint bindingId)
        where T : class, IBindingOptions, new()
    {
        CheckOwner(owner);
        if (bindingId == 0 || !GeneratedRecordCatalog.TryGet(typeof(T), out var key))
            throw Reject("OSCFG_BINDING_VERSION", "unregistered binding options");
        var compiled = Target.CompiledBindings.SingleOrDefault(item => item.BindingId == bindingId);
        var source = LookupRecord(key);
        if (compiled is null || source.RecordClass != "input_default" ||
            source.Binding?.BindingId != bindingId ||
            !compiled.InputRoots.Contains(key) ||
            compiled.SchemaMajor != Target.Schema.Major)
            throw Reject("OSCFG_BINDING_VERSION", "binding options absent or incompatible with selected target");
        var options = new T();
        if (options.BindingId != bindingId ||
            options.Schema.Major != compiled.SchemaMajor ||
            options.Schema.Minor > compiled.SchemaMinor ||
            options is not IConfigRecordIdentity identity || identity.SourceKey != key)
            throw Reject("OSCFG_BINDING_VERSION", "binding options type/version mismatch");
        records.Register(owner, options);
        paths.Add(options, $"/options/{bindingId}/{key.RecordId}");
        return options;
    }

    public ResourceDescription CreateResource(PlatformDescription owner, ResourceKey key)
    {
        CheckOwner(owner);
        if (key.Kind == 0 || key.Id.Value == 0 ||
            !Target.Resources.TryGetValue(key, out var facts) || facts.Key != key ||
            facts.Provider.Target != Target.Target)
            throw Reject("OSCFG_REFERENCE", "resource absent from selected target catalog");
        var resource = new ResourceDescription
        {
            Id = key.Id.Value,
            Kind = key.Kind,
            Flags = facts.Flags
        };
        records.Register(owner, resource);
        resourceFacts.Add(resource, facts);
        paths.Add(resource, $"/resources/{key.Kind}/{key.Id.Value}");
        if (facts.OptionTemplate is IConfigRecord template)
        {
            if (facts.OptionBinding is null ||
                template is not IConfigRecordIdentity identity ||
                !facts.OptionBinding.InputRoots.Contains(identity.SourceKey))
                throw Reject("OSCFG_BINDING_VERSION",
                    "selected resource option template differs from its binding");
            var options = GeneratedRecordCatalog.CloneTree(template);
            resourceRoots.Add(resource, options);
            RegisterOptionsTree(owner, options, paths[resource] + "/options");
        }
        return resource;
    }

    public void AttachResourceOptions<T>(PlatformDescription owner,
        ResourceDescription resource, T options) where T : class, IConfigRecord
    {
        CheckOwner(owner);
        var optionBinding = resource is not null &&
            resourceFacts.TryGetValue(resource, out var resourceCapability) ?
            resourceCapability.OptionBinding : null;
        if (resource is null || options is null ||
            optionBinding is null ||
            !records.IsRegistered(owner, resource) ||
            !records.IsRegistered(owner, options) ||
            resourceRoots.ContainsKey(resource) ||
            options is not IConfigRecordIdentity identity ||
            !GeneratedRecordCatalog.TryGet(options.GetType(), out var key) ||
            identity.SourceKey != key ||
            optionBinding.OptionKind !=
                sourceCatalog.Schema.OptionKinds["RESOURCE"] ||
            !optionBinding.InputRoots.Contains(key) ||
            LookupRecord(key).InputKind != "ROOT" ||
            !Target.CompiledBindings.Any(binding =>
                binding.BindingId == optionBinding.BindingId &&
                binding.SchemaMajor == optionBinding.SchemaMajor &&
                binding.SchemaMinor >= optionBinding.SchemaMinor &&
                binding.InputRoots.Contains(key)))
            throw Reject("OSCFG_BINDING_VERSION",
                "resource options do not match selected binding");
        resourceRoots.Add(resource, options);
        paths[options] = paths[resource] + "/options";
    }

    public T ResourceOptions<T>(ResourceDescription resource)
        where T : class, IConfigRecord
    {
        if (resource is null ||
            !resourceRoots.TryGetValue(resource, out var options) ||
            options is not T typed)
            throw Reject("OSCFG_TYPE_MISMATCH",
                "resource option type or identity mismatch");
        return typed;
    }

    public DeviceRef<TRole> Reference<TRole>(DeviceIdentity identity)
        where TRole : IDeviceRole
    {
        var facts = ValidateDeviceRole<TRole>(identity);
        return new DeviceRef<TRole>(facts.Identity.StableName, this);
    }

    public SpiChipSelectRef SelectSpiChipSelect(
        IDeviceRef<SpiController> controller,
        GeneratedSpiChipSelectMember member)
    {
        if (controller is not IControlledDeviceRef controlled ||
            !ReferenceEquals(controlled.Authority, this) || member is null ||
            !effectiveDevices.TryGetValue(controller.StableName,
                out var controllerFacts) ||
            !Roles.TryMatch(controllerFacts.Identity, out var role) ||
            role.RoleType != typeof(SpiController) ||
            string.IsNullOrWhiteSpace(member.StableName) ||
            string.IsNullOrWhiteSpace(member.ModuleTarget) ||
            string.IsNullOrWhiteSpace(member.ModuleVersion) ||
            string.IsNullOrWhiteSpace(member.ControllerStableName) ||
            !Target.SpiChipSelects.TryGetValue(member.StableName,
                out var selected) ||
            selected.ModuleTarget != member.ModuleTarget ||
            selected.ModuleVersion != member.ModuleVersion ||
            selected.ControllerStableName != member.ControllerStableName ||
            selected.ControllerStableName != controller.StableName ||
            selected.Selector == 0 || usedSpiChipSelects.Contains(selected.StableName))
            throw Reject("OSCFG_REFERENCE",
                "SPI chip-select member differs from selected controller/catalog");
        return new SpiChipSelectRef(selected.StableName, this);
    }

    internal uint ResolveSpiChipSelect(SpiChipSelectRef chipSelect)
    {
        if (chipSelect is null || !ReferenceEquals(chipSelect.Authority, this) ||
            !Target.SpiChipSelects.TryGetValue(chipSelect.StableName,
                out var selected) || selected.Selector == 0)
            throw Reject("OSCFG_REFERENCE", "SPI chip-select ref is absent or foreign");
        return selected.Selector;
    }

    public DeviceRef<SpiTarget> CreateSpiTarget(PlatformDescription platform,
        string stableName, IDeviceRef<SpiController> controller,
        SpiChipSelectRef chipSelect, string path, SpiTargetOptions options,
        [CallerFilePath] string file = "", [CallerLineNumber] int line = 0)
    {
        CheckOwner(platform);
        if (controller is not IControlledDeviceRef controlled ||
            !ReferenceEquals(controlled.Authority, this) ||
            chipSelect is null || !ReferenceEquals(chipSelect.Authority, this) ||
            options is null ||
            !effectiveDevices.TryGetValue(controller.StableName,
                out var controllerFacts) ||
            !Roles.TryMatch(controllerFacts.Identity, out var controllerRole) ||
            controllerRole.RoleType != typeof(SpiController) ||
            !platform.Devices.Any(item => deviceFacts.TryGetValue(item,
                out var facts) && facts == controllerFacts && item.Enabled) ||
            !Target.SpiChipSelects.TryGetValue(chipSelect.StableName,
                out var cs) || cs.ControllerStableName != controller.StableName ||
            cs.Selector == 0 || (cs.ExecutionMask & 1u) == 0 ||
            usedSpiChipSelects.Contains(cs.StableName) ||
            !Roles.TryGet(typeof(SpiTarget), out var role) ||
            role.ParentRoleType != typeof(SpiController) ||
            !Enum.IsDefined(options.Mode) ||
            (cs.ModeMask & (1u << (int)options.Mode)) == 0 ||
            options.WordBits != cs.WordBits ||
            options.BitOrder != SpiBitOrder.MsbFirst ||
            options.Frequency.Kind != RateGoalKind.Ceiling ||
            options.Frequency.Value.Value is 0 or > uint.MaxValue ||
            options.Frequency.Value.Value > cs.MaxRateHz ||
            options.Setup.Value is 0 or > uint.MaxValue ||
            options.Hold.Value is 0 or > uint.MaxValue ||
            options.Inactive.Value is 0 or > uint.MaxValue ||
            string.IsNullOrWhiteSpace(stableName) ||
            effectiveDevices.ContainsKey(stableName) ||
            string.IsNullOrEmpty(path) || path[0] != '/' ||
            path.Contains('\0') || path.Contains("//", StringComparison.Ordinal) ||
            path.Length > 1 && path.EndsWith("/", StringComparison.Ordinal) ||
            platform.Devices.Any(item => item.Path == path) ||
            !platform.Resources.Any(item => item.Kind ==
                (uint)PlatformResourceKind.PinState &&
                item.Id == cs.PinProviderResourceId) ||
            string.IsNullOrEmpty(file) || line <= 0)
            throw Reject("OSCFG_REFERENCE",
                "SPI target controller, CS, capability or path differs");
        var configRoot = GeneratedRecordCatalog.TryGet(typeof(SpiConfig),
            out var configKey) ? configKey : throw Reject("OSCFG_SCHEMA_VERSION",
                "SPI config source is absent");
        var connectionRoot = GeneratedRecordCatalog.TryGet(typeof(SpiTargetConnection),
            out var connectionKey) ? connectionKey : throw Reject("OSCFG_SCHEMA_VERSION",
                "SPI connection source is absent");
        var transportRoot = GeneratedRecordCatalog.TryGet(typeof(TransportPolicyOptions),
            out var transportKey) ? transportKey : throw Reject("OSCFG_SCHEMA_VERSION",
                "SPI transport source is absent");
        BindingIdentity Binding(SourceKey root) => Target.CompiledBindings.Single(item =>
            item.InputRoots.Contains(root));
        var configBinding = Binding(configRoot);
        var connectionBinding = Binding(connectionRoot);
        var transportBinding = Binding(transportRoot);
        if (connectionBinding.BindingId != role.PrimaryBindingId ||
            role.ConnectionBindingId != connectionBinding.BindingId ||
            role.ConnectionRecord != connectionRoot ||
            configBinding.FamilyId != role.FamilyId ||
            transportBinding.FamilyId != role.FamilyId ||
            !interfaceTemplates.TryGetValue((role.FamilyId,
                role.PrimaryBindingId, role.BindingRole), out var template) ||
            template.Entries.Count == 0)
            throw Reject("OSCFG_BINDING_VERSION",
                "SPI target binding/interface template is incomplete");
        var claim = GeneratedClaimRoleCatalog.Find(role.PrimaryBindingId,
            "SPI_TARGET_CS") ?? throw Reject("OSCFG_BINDING_VERSION",
                "SPI target CS claim role is absent");
        if (claim.ResourceKind != (uint)PlatformResourceKind.PinState ||
            claim.WireRole == 0 ||
            GeneratedClaimRoleCatalog.ForBinding(role.PrimaryBindingId).Count != 1)
            throw Reject("OSCFG_BINDING_VERSION",
                "SPI target CS claim contract differs");
        var config = new SpiConfig
        {
            FrequencyHz = options.Frequency.Value,
            RateGoalKind = options.Frequency.Kind,
            Mode = options.Mode,
            WordBits = options.WordBits,
            BitOrder = options.BitOrder,
            CsSetupNs = options.Setup,
            CsHoldNs = options.Hold,
            CsInactiveNs = options.Inactive
        };
        var connection = new SpiTargetConnection
        {
            ControllerDeviceId = controller,
            ChipSelectId = chipSelect
        };
        var transport = new TransportPolicyOptions
        {
            Entries = [new TransportPolicyEntry
            {
                OperationClass = 0,
                Direction = TransportDirection.Both,
                Mode = TransportMode.Pio,
                PathId = 0,
                AllowBounce = false
            }]
        };
        var identity = new DeviceIdentity(Target.Target, stableName,
            role.FamilyId, role.PrimaryBindingId, role.BindingRole, role.Token);
        var interfaces = template.Entries.Select(row =>
        {
            ValidatorOwner? validator = null;
            if (row.ProfileRoot is SourceKey key)
                validator = new ValidatorOwner(CompiledBindingCatalog.CoreModuleTarget,
                    sourceCatalog.Record(key).RootInput?.ValidatorSymbol ??
                    throw Reject("OSCFG_BINDING_VERSION",
                        "SPI target profile validator is absent"));
            return new CompiledInterface(row.InterfaceId, row.InterfaceMajor,
                row.InterfaceMinor, row.FamilyId, row.BindingId,
                row.BindingRole, identity.ConnectionRole, row.ProfileRoot,
                row.ProfileBindingId, row.ProfileRole, validator, [],
                connectionBinding.AdapterSymbol);
        }).ToArray();
        var resourceRef = new PlatformResourceRef
        {
            Kind = claim.ResourceKind,
            ResourceId = cs.PinProviderResourceId,
            Role = claim.WireRole,
            Parameter = 0
        };
        var selectedFacts = new DeviceCapabilities(identity,
            controllerFacts.Identity, [resourceRef],
            [new DefaultTemplate(role.BindingRole, configBinding, config),
             new DefaultTemplate(role.BindingRole, connectionBinding, connection),
             new DefaultTemplate(role.BindingRole, transportBinding, transport)],
            [], interfaces, role.StableRoleKey, 0, 0);
        effectiveDevices.Add(stableName, selectedFacts);
        try
        {
            var device = CreateDevice(platform, identity, path);
            AddDevice(platform, device, file, line);
            usedSpiChipSelects.Add(cs.StableName);
            return new DeviceRef<SpiTarget>(stableName, this);
        }
        catch
        {
            effectiveDevices.Remove(stableName);
            throw;
        }
    }

    public DeviceDescription CreateDevice<TRole>(PlatformDescription owner,
        IDeviceRef<TRole> reference, string path) where TRole : IDeviceRole
    {
        CheckOwner(owner);
        if (reference is null ||
            !effectiveDevices.TryGetValue(reference.StableName, out var facts))
            throw Reject("OSCFG_REFERENCE", "device is absent from selected target");
        ValidateDeviceRole<TRole>(facts.Identity);
        return CreateDevice(owner, facts.Identity, path);
    }

    public DeviceDescription CreateDevice(PlatformDescription owner,
        DeviceIdentity identity, string path)
    {
        CheckOwner(owner);
        if (identity is null || !effectiveDevices.TryGetValue(identity.StableName,
                out var facts) || facts.Identity != identity ||
            facts.Identity.Target != Target.Target ||
            string.IsNullOrEmpty(path) || path[0] != '/' ||
            path.Contains('\0') || path.Contains("//", StringComparison.Ordinal) ||
            path.Length > 1 && path.EndsWith("/", StringComparison.Ordinal) ||
            deviceFacts.Values.Any(existing => existing.Identity == identity))
            throw Reject("OSCFG_REFERENCE", "foreign, duplicate or invalid selected device");
        if (!Roles.TryMatch(identity, out var selectedRole))
            throw Reject("OSCFG_BINDING_VERSION",
                "device role is not in the compiled Host role catalog");
        var selectedBinding = Target.CompiledBindings.SingleOrDefault(binding =>
            binding.BindingId == identity.BindingId);
        var providerOnly = identity.FamilyId == 0 && identity.BindingId == 0 &&
            identity.BindingRole == 0 &&
            selectedRole.RoleType == typeof(PlatformProvider);
        if (!providerOnly && (selectedBinding is null ||
                selectedBinding.FamilyId != identity.FamilyId ||
                selectedBinding.BindingRole != identity.BindingRole ||
                selectedBinding.SchemaMajor != Target.Schema.Major))
            throw Reject("OSCFG_BINDING_VERSION", "device binding is not compiled for selected target");
        if (selectedRole.ConnectionBindingId is uint connectionBinding &&
            (selectedRole.ConnectionRecord is not SourceKey connectionRecord ||
             !Target.CompiledBindings.Any(binding =>
                binding.BindingId == connectionBinding &&
                binding.InputRoots.Contains(connectionRecord)) ||
             facts.Defaults.Count(entry =>
                entry.Binding.BindingId == connectionBinding &&
                entry.Role == identity.BindingRole &&
                entry.Root is IConfigRecordIdentity source &&
                source.SourceKey == connectionRecord) != 1))
            throw Reject("OSCFG_BINDING_VERSION", "selected connection default is absent");
        if (selectedRole.ParentRoleType is not null &&
            (facts.Parent is null ||
             !Roles.TryGet(selectedRole.ParentRoleType,
                 out var parentRole) ||
             facts.Parent.FamilyId != parentRole.FamilyId ||
             facts.Parent.BindingId != parentRole.PrimaryBindingId ||
             facts.Parent.BindingRole != parentRole.BindingRole ||
             !effectiveDevices.Values.Any(item => item.Identity == facts.Parent)))
            throw Reject("OSCFG_REFERENCE", "selected typed parent is absent");

        var device = new DeviceDescription
        {
            Path = path,
            Compatible = facts.Compatible,
            FamilyId = identity.FamilyId,
            Enabled = true,
            RegisterBase = facts.RegisterBase,
            RegisterLength = facts.RegisterLength,
            ResourceRefs = facts.RequiredResources.OrderBy(item => item.Kind)
                .ThenBy(item => item.ResourceId)
                .ThenBy(item => item.Role)
                .ThenBy(item => item.Parameter)
                .Select(item => (PlatformResourceRef)
                    GeneratedRecordCatalog.CloneTree(item)).ToArray()
        };
        var defaults = new List<PlatformDefault>();
        foreach (var template in facts.Defaults)
        {
            if (!Target.CompiledBindings.Any(binding =>
                    binding.BindingId == template.Binding.BindingId &&
                    binding.SchemaMajor == template.Binding.SchemaMajor &&
                    binding.SchemaMinor >= template.Binding.SchemaMinor) ||
                template.Root is not IConfigRecordIdentity source ||
                !template.Binding.InputRoots.Contains(source.SourceKey) ||
                defaults.Any(item => item.Role == template.Role &&
                    item.OptionBindingId == template.Binding.BindingId))
                throw Reject("OSCFG_BINDING_VERSION", "invalid selected device default template");
            var entry = new PlatformDefault
            {
                Role = template.Role,
                OptionBindingId = template.Binding.BindingId,
                OptionMajor = template.Binding.SchemaMajor,
                OptionMinor = template.Binding.SchemaMinor
            };
            var root = template.Root is SelectedPackageOptionRecord ?
                template.Root : GeneratedRecordCatalog.CloneTree(template.Root);
            defaults.Add(entry);
            defaultRoots.Add(entry, root);
            RegisterOptionsTree(owner, root,
                $"/devices/{identity.StableName}/defaults/{template.Binding.BindingId}/{template.Role}");
        }
        device.Defaults = defaults.OrderBy(item => item.OptionBindingId)
            .ThenBy(item => item.Role).ToArray();
        deviceFacts.Add(device, facts);
        records.Register(owner, device);
        paths.Add(device, $"/devices/{identity.StableName}");
        return device;
    }

    public DeviceRef<TChild> AddSelectedPackageChild<TParent, TChild>(
        PlatformDescription platform, IDeviceRef<TParent> parent,
        GeneratedPackageBinding selectedBinding, string stableName,
        string path, ISelectedPackageOptionValues options,
        [CallerFilePath] string file = "", [CallerLineNumber] int line = 0)
        where TParent : IDeviceRole where TChild : IDeviceRole
    {
        CheckOwner(platform);
        var selected = selectedPackageHost;
        if (selected is null || selectedBinding is null || options is null ||
            parent is not IControlledDeviceRef controlled ||
            !ReferenceEquals(controlled.Authority, this) ||
            typeof(TParent) != selected.Role.ParentRoleType ||
            typeof(TChild) != selected.Role.RoleType ||
            selectedBinding.ModuleTarget != selected.Binding.ModuleTarget ||
            selectedBinding.ModuleVersion != selected.Binding.ModuleVersion ||
            selectedBinding.BindingId != selected.Binding.BindingId ||
            selectedBinding.FamilyId != selected.Binding.FamilyId ||
            selectedBinding.BindingRole != selected.Binding.BindingRole ||
            selectedBinding.InputRoot != selected.Root ||
            selectedBinding.ChildRoleType != typeof(TChild) ||
            selectedBinding.ParentRoleType != typeof(TParent) ||
            !effectiveDevices.TryGetValue(parent.StableName, out var parentFacts) ||
            !platform.Devices.Any(item => deviceFacts.TryGetValue(item,
                out var facts) && facts == parentFacts && item.Enabled) ||
            string.IsNullOrWhiteSpace(stableName) ||
            effectiveDevices.ContainsKey(stableName) ||
            string.IsNullOrEmpty(path) || path[0] != '/' ||
            path.Contains('\0') || path.Contains("//", StringComparison.Ordinal) ||
            path.Length > 1 && path.EndsWith("/", StringComparison.Ordinal) ||
            platform.Devices.Any(item => item.Path == path) ||
            string.IsNullOrEmpty(file) || line <= 0)
            throw Reject("OSCFG_BINDING_VERSION",
                "selected package child identity, parent or path differs");
        var record = selected.CreateRecord(options);
        var binding = selected.Binding;
        var identity = new DeviceIdentity(Target.Target, stableName,
            binding.FamilyId, binding.BindingId, binding.BindingRole,
            selected.Role.Token);
        var interfaces = selected.InterfaceTemplate.Entries.Select(row =>
            new CompiledInterface(row.InterfaceId, row.InterfaceMajor,
                row.InterfaceMinor, row.FamilyId, row.BindingId,
                row.BindingRole, identity.ConnectionRole, row.ProfileRoot,
                row.ProfileBindingId, row.ProfileRole,
                new ValidatorOwner(binding.ModuleTarget,
                    row.ProfileValidatorSymbol ?? throw Reject(
                        "OSCFG_BINDING_VERSION", "selected package validator is absent")),
                [], binding.AdapterSymbol)).ToArray();
        var selectedFacts = new DeviceCapabilities(identity, parentFacts.Identity,
            [], [new DefaultTemplate(binding.BindingRole, binding, record)],
            [], interfaces, binding.ModuleTarget, 0, 0);
        effectiveDevices.Add(stableName, selectedFacts);
        try
        {
            var device = CreateDevice(platform, identity, path);
            AddDevice(platform, device, file, line);
            return new DeviceRef<TChild>(stableName, this);
        }
        catch
        {
            effectiveDevices.Remove(stableName);
            throw;
        }
    }

    public T DefaultOptions<T>(DeviceDescription device, uint bindingId,
        uint role) where T : class, IConfigRecord
    {
        if (platform is null || device is null ||
            !deviceFacts.ContainsKey(device) ||
            !records.IsRegistered(platform, device))
            throw Reject("OSCFG_REFERENCE", "foreign device default request");
        var selected = device.Defaults.Where(item =>
            item.OptionBindingId == bindingId && item.Role == role).ToArray();
        if (selected.Length != 1 || !defaultRoots.TryGetValue(selected[0], out var root) ||
            root is not T typed)
            throw Reject("OSCFG_TYPE_MISMATCH", "device default type or identity mismatch");
        return typed;
    }

    public ConfigDefaultRef DefaultReference(DeviceDescription device,
        uint bindingId, uint role)
    {
        if (device is null || !deviceFacts.ContainsKey(device) ||
            platform is null || !records.IsRegistered(platform, device))
            throw Reject("OSCFG_REFERENCE", "foreign device default reference");
        var matching = device.Defaults.Where(item =>
            item.OptionBindingId == bindingId && item.Role == role).ToArray();
        if (matching.Length != 1 || !defaultRoots.ContainsKey(matching[0]))
            throw Reject("OSCFG_REFERENCE", "selected default reference is absent");
        return new ConfigDefaultRef(matching[0], this);
    }

    public void AddDevice(PlatformDescription owner, DeviceDescription device,
        [CallerFilePath] string file = "", [CallerLineNumber] int line = 0)
    {
        CheckOwner(owner);
        if (device is null || string.IsNullOrEmpty(file) || line <= 0 ||
            !deviceFacts.TryGetValue(device, out var facts) ||
            !records.IsRegistered(owner, device) ||
            device.FamilyId != facts.Identity.FamilyId ||
            device.Compatible != facts.Compatible ||
            owner.Devices.Any(item => item.Path == device.Path ||
                deviceFacts[item].Identity.StableName == facts.Identity.StableName))
            throw Reject("OSCFG_REFERENCE", "foreign or duplicate device",
                new SourceOrigin(file, line, 0, "/devices", ""));
        try
        {
            records.AttachTree(owner, device);
            foreach (var entry in device.Defaults)
                records.AttachTree(owner, defaultRoots[entry]);
        }
        catch (InvalidOperationException error)
        {
            throw Reject("OSCFG_REFERENCE", error.Message,
                new SourceOrigin(file, line, 0, "/devices", ""));
        }
        origins.AddNode(device, file, line, paths[device]);
        for (var i = 0; i < device.ResourceRefs.Count; i++)
        {
            var reference = device.ResourceRefs[i];
            var path = $"{paths[device]}/resource-refs/{i}";
            paths[reference] = path;
            origins.AddNode(reference, file, line, path);
        }
        for (var i = 0; i < device.Defaults.Count; i++)
        {
            var entry = device.Defaults[i];
            var path = $"{paths[device]}/defaults/{i}";
            paths[entry] = path;
            origins.AddNode(entry, file, line, path);
        }
        foreach (var entry in device.Defaults)
            origins.AddNode(defaultRoots[entry], file, line,
                paths[defaultRoots[entry]]);
        owner.Devices = owner.Devices.Append(device).ToArray();
        owner.ResourceRefs = owner.Devices.SelectMany(item =>
            item.ResourceRefs).ToArray();
        owner.Defaults = owner.Devices.SelectMany(item =>
            item.Defaults).ToArray();
    }

    public void AddResource(PlatformDescription owner, ResourceDescription resource,
        [CallerFilePath] string file = "", [CallerLineNumber] int line = 0)
    {
        CheckOwner(owner);
        if (resource is null || string.IsNullOrEmpty(file) || line <= 0 ||
            !resourceFacts.TryGetValue(resource, out var facts) ||
            !records.IsRegistered(owner, resource) ||
            resource.Kind != facts.Key.Kind || resource.Id != facts.Key.Id.Value ||
            resource.Kind != (uint)PlatformResourceKind.Clock &&
                !resourceRoots.ContainsKey(resource) ||
            owner.Resources.Any(existing => existing.Kind == resource.Kind &&
                existing.Id == resource.Id))
            throw Reject("OSCFG_RESOURCE_CONFLICT", "foreign or duplicate resource",
                new SourceOrigin(file, line, 0, "/resources", ""));
        if (resourceRoots.TryGetValue(resource, out var options))
        {
            try { records.AttachTree(owner, options); }
            catch (InvalidOperationException error)
            {
                throw Reject("OSCFG_REFERENCE", error.Message,
                    new SourceOrigin(file, line, 0, paths[resource], ""));
            }
            origins.AddNode(options, file, line,
                paths[options]);
        }
        try { records.AttachTree(owner, resource); }
        catch (InvalidOperationException error)
        {
            throw Reject("OSCFG_REFERENCE", error.Message,
                new SourceOrigin(file, line, 0, "/resources", ""));
        }
        origins.AddNode(resource, file, line, paths[resource]);
        owner.Resources = owner.Resources.Append(resource).ToArray();
    }

    public ConfigField<TValue> Field<TRecord, TValue>(TRecord record,
        ConfigMember<TRecord, TValue> member) where TRecord : class, IConfigRecord
    {
        if (record is null || member is null || platform is null ||
            !records.IsRegistered(platform, record) ||
            record is not IConfigRecordIdentity identity || identity.SourceKey != member.SourceKey ||
            !paths.TryGetValue(record, out var recordPath))
            throw Reject("OSCFG_REFERENCE", "field record is not owned by this platform");
        SourceFieldProjection metadata;
        try { metadata = sourceCatalog.Field(member.Key); }
        catch (InvalidDataException error) { throw Reject("OSCFG_SCHEMA_VERSION", error.Message); }
        if (!metadata.HostWritable)
            throw Reject("OSCFG_SCHEMA_VERSION", "field is not a writable Host input");
        var fieldPath = recordPath.TrimEnd('/') + "/" + metadata.SourceName.Replace('_', '-');
        return new ConfigField<TValue>(platform, record, member.Key, fieldPath,
            Target.Schema, value => member.Set(record, value));
    }

    public void Set<T>(ConfigField<T> field, T value,
        [CallerFilePath] string file = "", [CallerLineNumber] int line = 0,
        [CallerArgumentExpression("value")] string expression = "")
    {
        if (field is null) throw Reject("OSCFG_REFERENCE", "null config field");
        Set(field, value, new SourceOrigin(file, line, 0, field.FieldPath, expression));
    }

    public void Set<T>(ConfigField<T> field, T value, SourceOrigin origin)
    {
        if (field is null || origin is null || platform is null ||
            !ReferenceEquals(field.Owner, platform) ||
            field.Schema != Target.Schema || !records.IsRegistered(platform, field.Record) ||
            !field.SourceFieldKey.IsValid || origin.FieldPath != field.FieldPath ||
            string.IsNullOrEmpty(origin.File) || origin.Line <= 0 || origin.Column < 0)
            throw Reject("OSCFG_REFERENCE", "stale, foreign or invalid field origin", origin);
        try
        {
            field.Set(value);
            origins.SetField(field.Record, field.SourceFieldKey, origin, field.FieldPath);
        }
        catch (Exception error) when (error is InvalidOperationException or InvalidDataException or ArgumentException)
        {
            throw Reject("OSCFG_REFERENCE", error.Message, origin);
        }
    }

    public void AddClock(PlatformDescription owner, ClockSwitchPlan goal,
        [CallerFilePath] string file = "", [CallerLineNumber] int line = 0)
    {
        CheckOwner(owner);
        if (string.IsNullOrEmpty(file) || line <= 0)
            throw Reject("OSCFG_REFERENCE", "invalid clock caller origin");
        if (goal is null || goal.ResourceId.Value == 0 ||
            owner.Clocks.Any(clock => clock.ResourceId == goal.ResourceId) ||
            !Target.Resources.ContainsKey(new ResourceKey((uint)PlatformResourceKind.Clock,
                goal.ResourceId)))
            throw Reject("OSCFG_REFERENCE", "unknown or duplicate clock goal",
                new SourceOrigin(file, line, 0, "/clocks", ""));
        var seenOutputs = owner.ClockOutputs.Select(output => output.OutputId)
            .ToHashSet();
        foreach (var output in goal.Outputs)
            if (output is null || output.OutputId.Value == 0 ||
                output.ClockId != goal.ResourceId ||
                !seenOutputs.Add(output.OutputId))
                throw Reject("OSCFG_REFERENCE", "clock output does not belong to the selected goal",
                    new SourceOrigin(file, line, 0, "/clocks", ""));
        try { records.AttachTree(owner, goal); }
        catch (InvalidOperationException error)
        {
            throw Reject("OSCFG_REFERENCE", error.Message,
                new SourceOrigin(file, line, 0, "/clocks", ""));
        }
        var path = $"/clocks/{goal.ResourceId.Value}";
        paths[goal] = path;
        for (var i = 0; i < goal.Outputs.Count; i++)
            paths[goal.Outputs[i]] = $"{path}/outputs/{i}";
        origins.AddNode(goal, file, line, path);
        owner.Clocks = owner.Clocks.Append(goal).ToArray();
        owner.ClockOutputs = owner.ClockOutputs.Concat(goal.Outputs).ToArray();
    }

    public void AddExternalMemory(PlatformDescription owner,
        PlatformExternalMemory memory,
        [CallerFilePath] string file = "", [CallerLineNumber] int line = 0)
    {
        CheckOwner(owner);
        if (memory is null || !records.IsRegistered(owner, memory) ||
            memory.ControllerDeviceId is not IControlledDeviceRef reference ||
            !ReferenceEquals(reference.Authority, this) ||
            !effectiveDevices.TryGetValue(memory.ControllerDeviceId.StableName,
                out var controller) ||
            controller.Identity.BindingId != memory.ProviderBindingId ||
            memory.DefaultIndex is null ||
            !ReferenceEquals(memory.DefaultIndex.Authority, this) ||
            !defaultRoots.ContainsKey(memory.DefaultIndex.Entry) ||
            !owner.Devices.Any(device =>
                deviceFacts.TryGetValue(device, out var facts) &&
                facts.Identity == controller.Identity &&
                device.Defaults.Contains(memory.DefaultIndex.Entry)) ||
            !Target.Memory.Regions.Any(region =>
                region.Id == memory.RegionId.Value &&
                memory.Length.Value > 0 && memory.Length.Value <= region.Length) ||
            !owner.Resources.Any(resource =>
                resource.Kind == (uint)PlatformResourceKind.Clock &&
                resource.Id == memory.ClockId.Value) ||
            owner.ExternalMemories.Any(existing =>
                existing.RegionId == memory.RegionId &&
                existing.Bank == memory.Bank) ||
            string.IsNullOrEmpty(file) || line <= 0)
            throw Reject("OSCFG_REFERENCE",
                "external memory lacks selected controller/default/region/clock");
        records.AttachTree(owner, memory);
        var path = $"/external-memories/{memory.RegionId.Value}/{memory.Bank}";
        paths[memory] = path;
        origins.AddNode(memory, file, line, path);
        owner.ExternalMemories = owner.ExternalMemories.Append(memory).ToArray();
    }

    public void AddMemoryIntent(PlatformDescription owner,
        PlatformMemoryIntent intent,
        [CallerFilePath] string file = "", [CallerLineNumber] int line = 0)
    {
        CheckOwner(owner);
        if (intent is null || !records.IsRegistered(owner, intent) ||
            intent.DesiredLength == 0 ||
            !Enum.IsDefined((PlatformCachePolicy)intent.CachePolicy) ||
            (intent.CpuPermissions & ~Enum.GetValues<PlatformCpuPermissions>()
                .Aggregate(0u, (mask, item) => mask | (uint)item)) != 0 ||
            (intent.UsageFlags & ~Enum.GetValues<PlatformMemoryUsageFlags>()
                .Aggregate(0u, (mask, item) => mask | (uint)item)) != 0 ||
            intent.DesiredBase > ulong.MaxValue - intent.DesiredLength ||
            !Target.Memory.Regions.Any(region =>
                region.Id == intent.RegionId &&
                region.DomainId == intent.DomainId &&
                intent.DesiredLength <= region.Length) ||
            owner.MemoryIntents.Any(existing =>
                existing.RegionId == intent.RegionId) ||
            string.IsNullOrEmpty(file) || line <= 0)
            throw Reject("OSCFG_REFERENCE", "memory intent differs from selected region");
        records.AttachTree(owner, intent);
        var path = $"/memory-intents/{intent.RegionId}";
        paths[intent] = path;
        origins.AddNode(intent, file, line, path);
        owner.MemoryIntents = owner.MemoryIntents.Append(intent).ToArray();
    }

    public void AddPlacement(PlatformDescription owner,
        PlatformPlacement placement, DeviceDescription? deviceOwner = null,
        [CallerFilePath] string file = "", [CallerLineNumber] int line = 0)
    {
        CheckOwner(owner);
        if (placement is null || !records.IsRegistered(owner, placement) ||
            placement.OwnerId != 0 || placement.Length == 0 ||
            !Enum.IsDefined((PlatformPlacementPurpose)placement.Purpose) ||
            placement.Offset > ulong.MaxValue - placement.Length ||
            placement.Alignment == 0 ||
            (placement.Alignment & (placement.Alignment - 1)) != 0 ||
            !Target.Memory.Regions.Any(region =>
                region.Id == placement.RegionId &&
                placement.Offset + placement.Length <= region.Length) ||
            deviceOwner is not null &&
                (!deviceFacts.ContainsKey(deviceOwner) ||
                 !owner.Devices.Contains(deviceOwner)) ||
            owner.Placements.Any(existing =>
                existing.RegionId == placement.RegionId &&
                placement.Offset < existing.Offset + existing.Length &&
                existing.Offset < placement.Offset + placement.Length) ||
            string.IsNullOrEmpty(file) || line <= 0)
            throw Reject("OSCFG_REFERENCE", "placement is outside selected backing or overlaps");
        records.AttachTree(owner, placement);
        placementOwners.Add(placement, deviceOwner);
        var path = $"/placements/{placement.RegionId}/{placement.Offset}";
        paths[placement] = path;
        origins.AddNode(placement, file, line, path);
        owner.Placements = owner.Placements.Append(placement).ToArray();
    }

    public PlatformCpu AddCpu(PlatformDescription owner,
        BusMasterDesc selectedMaster, ResourceDescription rootClock,
        ResourceDescription power, string compatible,
        [CallerFilePath] string file = "", [CallerLineNumber] int line = 0)
    {
        CheckOwner(owner);
        var memoryHeader = sourceCatalog.Schema.Headers.Single(header =>
            header.Path.Replace('\\', '/') == "include/nuttx/typed/memory.h");
        if (selectedMaster is null || rootClock is null || power is null ||
            !memoryHeader.Constants.TryGetValue("OS_MASTER_CPU", out var cpuKind) ||
            selectedMaster.Kind != cpuKind ||
            !Target.Memory.Masters.Any(item => ReferenceEquals(item, selectedMaster)) ||
            !resourceFacts.ContainsKey(rootClock) ||
            !resourceFacts.ContainsKey(power) ||
            rootClock.Kind != (uint)PlatformResourceKind.Clock ||
            power.Kind != (uint)PlatformResourceKind.Power ||
            !owner.Resources.Contains(rootClock) || !owner.Resources.Contains(power) ||
            owner.Cpus.Any(item => item.Id == selectedMaster.Id) ||
            string.IsNullOrWhiteSpace(compatible) ||
            string.IsNullOrEmpty(file) || line <= 0)
            throw Reject("OSCFG_REFERENCE", "selected CPU/master resource facts differ");
        var cpu = new PlatformCpu
        {
            Id = selectedMaster.Id,
            CpuIndex = selectedMaster.Instance,
            MasterId = selectedMaster.Id,
            RootClockId = rootClock.Id,
            PowerId = power.Id,
            Enabled = true,
            Compatible = compatible
        };
        records.Register(owner, cpu);
        records.AttachTree(owner, cpu);
        paths.Add(cpu, $"/cpus/{cpu.Id}");
        origins.AddNode(cpu, file, line, paths[cpu]);
        owner.Cpus = owner.Cpus.Append(cpu).ToArray();
        return cpu;
    }

    public PlatformDependency AddResourceDependency(PlatformDescription owner,
        ResourceDescription consumer, ResourceDescription provider,
        PlatformBootStage stage,
        [CallerFilePath] string file = "", [CallerLineNumber] int line = 0)
    {
        CheckOwner(owner);
        if (consumer is null || provider is null ||
            !owner.Resources.Contains(consumer) ||
            !owner.Resources.Contains(provider) ||
            !resourceFacts.ContainsKey(consumer) ||
            !resourceFacts.ContainsKey(provider) ||
            ReferenceEquals(consumer, provider) ||
            !Enum.IsDefined(stage) || string.IsNullOrEmpty(file) || line <= 0)
            throw Reject("OSCFG_REFERENCE", "dependency lacks selected resources");
        var dependency = new PlatformDependency
        {
            ConsumerKind = consumer.Kind,
            ConsumerResourceId = consumer.Id,
            ProviderKind = provider.Kind,
            ProviderResourceId = provider.Id,
            BootStage = (uint)stage
        };
        records.Register(owner, dependency);
        records.AttachTree(owner, dependency);
        paths.Add(dependency, $"/dependencies/{owner.Dependencies.Count}");
        origins.AddNode(dependency, file, line, paths[dependency]);
        owner.Dependencies = owner.Dependencies.Append(dependency).ToArray();
        return dependency;
    }

    public PlatformBootAction AddBootProviderAction(
        PlatformDescription owner, PlatformBootStage stage,
        PlatformBootOperation operation, ResourceDescription provider,
        PlatformDefault selectedDefault, Nanoseconds timeout,
        [CallerFilePath] string file = "", [CallerLineNumber] int line = 0)
    {
        CheckOwner(owner);
        if (provider is null || selectedDefault is null ||
            !Enum.IsDefined(stage) ||
            operation is not (PlatformBootOperation.PrepareProvider or
                PlatformBootOperation.ActivateProvider or
                PlatformBootOperation.VerifyReady) ||
            !owner.Resources.Contains(provider) ||
            provider.Kind == (uint)PlatformResourceKind.Clock ||
            !owner.Defaults.Contains(selectedDefault) ||
            !resourceFacts.ContainsKey(provider) ||
            !defaultRoots.ContainsKey(selectedDefault) ||
            timeout.Value == 0 || string.IsNullOrEmpty(file) || line <= 0)
            throw Reject("OSCFG_REFERENCE", "boot provider/default is not selected");
        var action = new PlatformBootAction
        {
            Stage = (uint)stage,
            Operation = (uint)operation,
            Provider = new ResourceKey(provider.Kind,
                new ResourceId(provider.Id)),
            TimeoutNs = timeout
        };
        records.Register(owner, action);
        records.AttachTree(owner, action);
        bootDefaults.Add(action, selectedDefault);
        paths.Add(action, $"/boot-actions/{owner.BootActions.Count}");
        origins.AddNode(action, file, line, paths[action]);
        owner.BootActions = owner.BootActions.Append(action).ToArray();
        return action;
    }

    public PlatformBootAction AddBootProviderAction(
        PlatformDescription owner, PlatformBootStage stage,
        PlatformBootOperation operation, ResourceDescription provider,
        ClockSwitchPlan goal, Nanoseconds timeout,
        [CallerFilePath] string file = "", [CallerLineNumber] int line = 0)
    {
        CheckOwner(owner);
        if (provider is null || goal is null ||
            !Enum.IsDefined(stage) ||
            operation is not (PlatformBootOperation.PrepareProvider or
                PlatformBootOperation.ActivateProvider or
                PlatformBootOperation.VerifyReady) ||
            provider.Kind != (uint)PlatformResourceKind.Clock ||
            provider.Id != goal.ResourceId.Value ||
            !owner.Resources.Contains(provider) || !owner.Clocks.Contains(goal) ||
            !resourceFacts.ContainsKey(provider) ||
            timeout.Value == 0 || string.IsNullOrEmpty(file) || line <= 0)
            throw Reject("OSCFG_REFERENCE", "boot clock goal is not selected");
        var action = new PlatformBootAction
        {
            Stage = (uint)stage,
            Operation = (uint)operation,
            Provider = new ResourceKey(provider.Kind, new ResourceId(provider.Id)),
            TimeoutNs = timeout
        };
        records.Register(owner, action);
        records.AttachTree(owner, action);
        bootClockGoals.Add(action, goal);
        paths.Add(action, $"/boot-actions/{owner.BootActions.Count}");
        origins.AddNode(action, file, line, paths[action]);
        owner.BootActions = owner.BootActions.Append(action).ToArray();
        return action;
    }

    internal void Freeze(PlatformDescription candidate)
    {
        CheckOwner(candidate);
        try { records.FreezeAll(candidate); }
        catch (InvalidOperationException error) { throw Reject("OSCFG_REFERENCE", error.Message); }
    }

    private SourceRecordProjection LookupRecord(SourceKey key)
    {
        try { return sourceCatalog.Record(key); }
        catch (InvalidDataException error) { throw Reject("OSCFG_SCHEMA_VERSION", error.Message); }
    }

    private void RegisterOptionsTree(PlatformDescription owner, IConfigRecord root,
        string path)
    {
        records.Register(owner, root);
        paths.Add(root, path);
        var index = 0;
        if (root is IConfigRecordChildren children)
            children.VisitChildren(child => RegisterOptionsTree(owner, child,
                $"{path}/children/{index++}"));
    }

    private DeviceCapabilities ValidateDeviceRole<TRole>(DeviceIdentity identity)
        where TRole : IDeviceRole
    {
        if (identity is null ||
            !Roles.TryGet(typeof(TRole), out var role) ||
            !effectiveDevices.TryGetValue(identity.StableName, out var facts) ||
            facts.Identity != identity || identity.Target != Target.Target ||
            identity.FamilyId != role.FamilyId ||
            identity.BindingRole != role.BindingRole ||
            identity.BindingId != role.PrimaryBindingId ||
            identity.ConnectionRole != role.Token ||
            role.PrimaryBindingId != 0 && !Target.CompiledBindings.Any(binding =>
                binding.BindingId == role.PrimaryBindingId &&
                binding.FamilyId == role.FamilyId &&
                binding.BindingRole == role.BindingRole &&
                binding.SchemaMajor == Target.Schema.Major))
            throw Reject("OSCFG_BINDING_VERSION", "role is not selected and compiled");
        if (role.ConnectionBindingId is uint connection)
        {
            if (!Target.CompiledBindings.Any(binding =>
                    binding.BindingId == connection &&
                    binding.FamilyId == role.FamilyId &&
                    binding.BindingRole == role.BindingRole &&
                    role.ConnectionRecord is SourceKey source &&
                    binding.InputRoots.Contains(source)) ||
                facts.Defaults.Count(item => item.Binding.BindingId == connection &&
                    item.Role == role.BindingRole &&
                    item.Root is IConfigRecordIdentity record &&
                    record.SourceKey == role.ConnectionRecord) != 1)
                throw Reject("OSCFG_BINDING_VERSION", "typed connection default is absent");
        }
        if (role.ParentRoleType is not null)
        {
            if (facts.Parent is null ||
                !Roles.TryGet(role.ParentRoleType,
                    out var parentRole) ||
                facts.Parent.FamilyId != parentRole.FamilyId ||
                facts.Parent.BindingId != parentRole.PrimaryBindingId ||
                facts.Parent.BindingRole != parentRole.BindingRole ||
                !effectiveDevices.Values.Any(item => item.Identity == facts.Parent))
                throw Reject("OSCFG_REFERENCE", "typed parent is absent or mismatched");
        }
        return facts;
    }

    private void CheckOwner(PlatformDescription owner)
    {
        if (platform is null || !ReferenceEquals(platform, owner))
            throw Reject("OSCFG_REFERENCE", "platform belongs to another configuration context");
    }

    private InvalidOperationException Reject(string code, string message,
        SourceOrigin? origin = null)
    {
        diagnostics.Add(new(code, message,
            origin ?? new SourceOrigin(sourcePath, 0, 0, "/", ""), "", "", DiagnosticSeverity.Error));
        return new InvalidOperationException($"{code}: {message}");
    }
}
