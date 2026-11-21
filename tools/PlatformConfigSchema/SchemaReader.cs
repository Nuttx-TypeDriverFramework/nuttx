using System.Text.Json;
using System.Text.RegularExpressions;

namespace Nuttx.PlatformConfig.Schema;

public sealed record FieldDefinition(
    uint Id, string Name, string HostName, string CType, uint Offset,
    uint Width, uint Alignment, bool ExplicitAlignment,
    string Direction, string PointerClass, string Unit,
    SourceKey? ElementRecordRef);

public sealed record RecordDefinition(
    uint Id, string Name, string HostName, uint Size, uint Alignment,
    IReadOnlyList<FieldDefinition> Fields)
{
    public SourceKey Key => new(0, Id);
}

public sealed record InterfaceDefinition(uint Id, string Name, byte[] Bytes);

public sealed record FunctionParameter(string Type, string Name, string Direction, string PointerClass);

public sealed record FunctionDefinition(string Name, string ReturnType,
    IReadOnlyList<FunctionParameter> Parameters);

public sealed record UnionMemberDefinition(uint Id, string Name, string CType);
public sealed record ProjectionPrimitiveField(uint Id, string Name,
    uint Width, uint Offset, string ValueKind, string DtbProperty);
public sealed record ProjectionPrimitiveDefinition(SourceKey Key, string CType,
    uint Size, uint Alignment, IReadOnlyList<ProjectionPrimitiveField> Fields);

public sealed record SourceFieldDefinition(
    uint Id, string Name, string CType, string Width, ushort IntroducedMajor,
    ushort IntroducedMinor, string PointerClass, string Classification, string Span,
    string HostName, string HostType, bool HostWritable, bool HostInternalSet,
    string Unit, string ReferenceRole, string HostChildRecord, bool HostChildOwner,
    string CatalogHostType,
    string DtbMode, string DtbProperty,
    string ListStorage,
    string ValueKind, bool MustZero, bool Required, string CanonicalField,
    uint PairedCountFieldId, SourceKey? ElementRecordRef, string MaximumCountSource,
    uint MaximumCountValue,
    uint ArrayLength, uint FieldAlignment, uint? DeclaredOffset,
    IReadOnlyList<UnionMemberDefinition> UnionMembers,
    uint PresenceFieldId, uint PresentValue, string AbsentEncoding,
    string SpanBase);

public sealed record SourceBindingDefinition(uint BindingId, string Role,
    ushort Major, ushort Minor);
public sealed record ViewScalarProjection(string SourceField, string ViewField);
public sealed record ViewListProjection(string SourceOffset, string SourceCount,
    string ViewPointer, string ViewCount, SourceKey ElementRecordRef);
public sealed record ViewProjectionDefinition(
    IReadOnlyList<ViewScalarProjection> ScalarFields,
    IReadOnlyList<ViewListProjection> ListFields);
public sealed record RootInputDefinition(string BindingSelectorKind, uint BindingId, uint LocalId,
    uint OptionKind, string AccessorName, string AccessorScope,
    string SelectorKind, string ValidatorOwner, string ValidatorSymbol,
    string ViewCType, ushort SchemaMajor, ushort SchemaMinor,
    string MaterializeKind,
    ViewProjectionDefinition? ViewProjection);

public sealed record HostEnumValue(string Name, uint Value, string SourceConstant);
public sealed record HostEnumDefinition(string Name, bool Flags,
    IReadOnlyList<HostEnumValue> Values);
public sealed record CoreBindingDefinition(string Name, uint Id, uint OptionKind,
    string OptionsType);
public sealed record SpecializedBindingDefinition(string Name, string Kind,
    uint FamilyId, uint LocalId, uint OptionKind, string OptionsType, uint BindingId);
public sealed record BindingCatalogDefinition(
    IReadOnlyList<CoreBindingDefinition> Core, uint FamilyBase,
    uint SubbindingBase, uint FamilyStride, uint TransportPolicyLocalId,
    string TransportPolicyOptionsType,
    IReadOnlyList<SpecializedBindingDefinition> Specialized);
public sealed record ResourceKindBindingDefinition(string ResourceConstant,
    uint ResourceKind, string? BindingName, uint? BindingId);
public sealed record ClaimRoleDefinition(uint BindingId, ushort SchemaMajor,
    ushort SchemaMinor, uint WireRole, string RoleToken,
    string ResourceConstant, uint ResourceKind, string Phase,
    string ClaimUse, string ConstraintSource);
public sealed record HostRoleDefinition(string RoleType, string StableRoleKey,
    uint FamilyId,
    uint BindingRole, string PrimaryBindingSelector, uint? PrimaryBindingId,
    uint? ConnectionBindingId,
    SourceKey? ConnectionRecord, string? ParentRoleType);
public sealed record CompiledInterfaceEntryDefinition(byte[] InterfaceId,
    ushort InterfaceMajor, ushort InterfaceMinor, uint FamilyId,
    uint BindingId, uint BindingRole, uint ProfileBindingId, uint ProfileRole,
    SourceKey? ProfileRoot, uint AdapterModuleId, uint AdapterBindingId);
public sealed record CompiledInterfaceTemplateDefinition(uint ModuleId,
    uint PrimaryBindingId, uint PrimaryFamilyId, uint PrimaryRole,
    IReadOnlyList<CompiledInterfaceEntryDefinition> Entries);
public sealed record CoreSliceLocalIdDefinition(uint BindingId,
    SourceKey SourceKey, uint SliceRecordId);
public sealed record TargetFactRoleDefinition(string Role,
    SourceFieldKey Field, bool Required, uint Maximum,
    uint MaximumCount);
public sealed record ProfileCapacityFieldDefinition(SourceFieldKey Key,
    string CName, string? CType, string HostType, string Unit,
    string? ProfilePath, string ZeroRule,
    IReadOnlyList<string> PoolIds, string? EmissionConstant,
    string ValueKind, SourceKey? ElementRecordRef);
public sealed record ProfileCapacityDefinition(SourceKey Key,
    string CType, uint? FamilyId, uint? SelectorBindingId,
    uint? SelectorWireRole, string? HostConnectionRole,
    string? ProfileVariant,
    IReadOnlyList<ProfileCapacityFieldDefinition> Fields)
{
    public bool IsPlatformMetadata => Key.NamespaceBindingId == 0 &&
        Key.RecordId is 2118 or 2119;
}
public sealed record ProductProfileCoreFieldDefinition(
    string Path, string Name, string JsonType, string Unit,
    string Constant, bool Required, string Placement,
    string Validation, string Consumer, string Owner);

public sealed record CDeclaration(string Symbol, string Kind, string C,
    uint Alignment, uint DeclaredSize,
    uint NamespaceBindingId, uint? RecordId,
    string RecordClass, string HostName, string CanonicalType,
    SourceKey? TargetRecordRef, SourceBindingDefinition? Binding,
    string CatalogClass,
    string InputKind, RootInputDefinition? RootInput,
    IReadOnlyList<SourceKey> ParentRoots, string WireTable,
    IReadOnlyList<SourceFieldDefinition> SourceFields)
{
    public SourceKey? Key => RecordId is uint id ? new(NamespaceBindingId, id) : null;
}

public sealed record HeaderDefinition(string Path, IReadOnlyList<CDeclaration> Declarations,
    IReadOnlyDictionary<string, uint> Constants);

public sealed record AbiSchema(
    ushort Major, ushort Minor, string Owner,
    IReadOnlyList<string> OpaqueTypes,
    IReadOnlyList<KeyValuePair<string, string>> Aliases,
    IReadOnlyList<RecordDefinition> Records,
    IReadOnlyDictionary<string, uint> Constants,
    IReadOnlyList<InterfaceDefinition> Interfaces,
    IReadOnlyList<FunctionDefinition> Functions,
    IReadOnlyList<ProjectionPrimitiveDefinition> ProjectionPrimitives,
    IReadOnlyList<HeaderDefinition> Headers,
    IReadOnlyList<HostEnumDefinition> HostEnums,
    BindingCatalogDefinition BindingCatalog,
    IReadOnlyDictionary<string, uint> OptionKinds,
    IReadOnlyList<ResourceKindBindingDefinition> ResourceKindBindings,
    IReadOnlyList<ClaimRoleDefinition> ClaimRoles,
    IReadOnlyList<HostRoleDefinition> HostRoles,
    IReadOnlyList<CompiledInterfaceTemplateDefinition> CompiledInterfaceTemplates,
    IReadOnlyList<CoreSliceLocalIdDefinition> CoreSliceLocalIds,
    IReadOnlyList<TargetFactRoleDefinition> TargetFactRoles,
    IReadOnlyList<ProfileCapacityDefinition> ProfileCapacityCatalog,
    IReadOnlyList<ProductProfileCoreFieldDefinition> ProductProfileCoreFields);

public static class SchemaReader
{
    private static readonly Dictionary<string, (uint Width, uint Align)> Primitives = new()
    {
        ["u8"] = (1, 1), ["u16"] = (2, 2), ["u32"] = (4, 4), ["u64"] = (8, 8)
    };
    private static readonly HashSet<string> Keywords = new((
        "auto break case char const continue default do double else enum extern float for goto if inline int long " +
        "register restrict return short signed sizeof static struct switch typedef union unsigned void volatile while " +
        "_Alignas _Alignof _Atomic _Bool _Complex _Generic _Imaginary _Noreturn _Static_assert _Thread_local " +
        "alignas alignof and and_eq asm bitand bitor bool catch char8_t char16_t char32_t class compl concept " +
        "consteval constexpr constinit const_cast co_await co_return co_yield decltype delete dynamic_cast explicit " +
        "export false friend mutable namespace new noexcept not not_eq nullptr operator or or_eq private protected " +
        "public reflexpr reinterpret_cast requires static_assert static_cast template this thread_local throw true try " +
        "typeid typename using virtual wchar_t xor xor_eq import module defined").Split(' '), StringComparer.Ordinal);

    public static AbiSchema Read(string path)
    {
        try { return ReadCore(path); }
        catch (Exception error) when (error is JsonException or KeyNotFoundException or
            ArgumentException or InvalidOperationException or FormatException or OverflowException)
        {
            throw Bad(error.Message);
        }
    }

    private static AbiSchema ReadCore(string path)
    {
        using var stream = File.OpenRead(path);
        using var document = JsonDocument.Parse(stream);
        var root = document.RootElement;
        var major = checked((ushort)root.GetProperty("schemaMajor").GetUInt32());
        var minor = checked((ushort)root.GetProperty("schemaMinor").GetUInt32());
        if ((major, minor) != (1, 0)) throw Bad("unsupported schema version");
        var emittedNames = new HashSet<string>(StringComparer.Ordinal);
        var opaqueTypes = new List<string>();
        foreach (var item in root.GetProperty("opaqueTypes").EnumerateArray())
        {
            var name = CIdentifier(item.GetString() ?? string.Empty);
            if (!name.StartsWith("os_", StringComparison.Ordinal) || !emittedNames.Add(name))
                throw Bad($"invalid opaque type {name}");
            opaqueTypes.Add(name);
        }
        if (opaqueTypes.Count != 4) throw Bad("incomplete core01 opaque type catalog");
        var aliases = new Dictionary<string, string>(StringComparer.Ordinal);
        foreach (var item in root.GetProperty("aliases").EnumerateArray())
        {
            var name = Text(item, "name");
            var type = Text(item, "type");
            if (!name.StartsWith("os_", StringComparison.Ordinal) || !Primitives.ContainsKey(type) ||
                !emittedNames.Add(CIdentifier(name)) ||
                !aliases.TryAdd(name, type)) throw Bad($"invalid alias {name}");
        }

        var records = new List<RecordDefinition>();
        var byName = new Dictionary<string, RecordDefinition>(StringComparer.Ordinal);
        var recordIds = new HashSet<uint>();
        var hostNames = new HashSet<string>(StringComparer.Ordinal);
        foreach (var item in root.GetProperty("records").EnumerateArray())
        {
            var id = item.GetProperty("id").GetUInt32();
            var namespaceBindingId = item.TryGetProperty("namespaceBindingId", out var fixedNamespace) ?
                fixedNamespace.GetUInt32() : 0;
            var name = Text(item, "name");
            var hostName = Text(item, "hostName");
            var size = item.GetProperty("size").GetUInt32();
            var align = item.GetProperty("align").GetUInt32();
            if (namespaceBindingId != 0 || id is 0 or > 0x7fffffff ||
                !recordIds.Add(id) || !emittedNames.Add(CIdentifier(name)) ||
                byName.ContainsKey(name) || !hostNames.Add(hostName) ||
                !ValidAlign(align) || size == 0 || size % align != 0) throw Bad($"invalid record {name}");
            var fields = new List<FieldDefinition>();
            var fieldIds = new HashSet<uint>();
            var fieldNames = new HashSet<string>(StringComparer.Ordinal);
            uint end = 0;
            foreach (var source in item.GetProperty("fields").EnumerateArray())
            {
                var fieldId = source.GetProperty("id").GetUInt32();
                var fieldName = Text(source, "name");
                var fieldHostName = Text(source, "hostName");
                var type = Text(source, "type");
                var offset = source.GetProperty("offset").GetUInt32();
                var direction = Text(source, "direction");
                var pointerClass = Text(source, "pointerClass");
                var unit = Text(source, "unit");
                if (fieldId == 0 || !fieldIds.Add(fieldId) || !fieldNames.Add(CIdentifier(fieldName)) ||
                    direction is not ("in" or "out" or "inout" or "internal") ||
                    pointerClass is not ("none" or "opaque_handle" or "borrowed" or "owned") ||
                    pointerClass != "none") throw Bad($"invalid field classification {name}.{fieldName}");
                var (width, naturalAlign) = Extent(type, aliases, byName);
                var fieldAlign = source.TryGetProperty("align", out var specified) ? specified.GetUInt32() : naturalAlign;
                if (!ValidAlign(fieldAlign) || fieldAlign < naturalAlign || fieldAlign > align || offset < end ||
                    offset % fieldAlign != 0 || checked(offset + width) > size)
                    throw Bad($"invalid field extent {name}.{fieldName}");
                end = offset + width;
                fields.Add(new(fieldId, fieldName, fieldHostName, type, offset, width,
                    fieldAlign, source.TryGetProperty("align", out _), direction,
                    pointerClass, unit,
                    source.TryGetProperty("elementRecordRef", out var fixedRef) ?
                        ReadSourceKey(fixedRef, 0) : null));
            }
            var record = new RecordDefinition(id, name, hostName, size, align, fields);
            records.Add(record);
            byName.Add(name, record);
        }

        var constants = new Dictionary<string, uint>(StringComparer.Ordinal);
        foreach (var property in root.GetProperty("constants").EnumerateObject())
        {
            if (!emittedNames.Add(CIdentifier(property.Name))) throw Bad($"duplicate C declaration {property.Name}");
            constants.Add(property.Name, property.Value.GetUInt32());
        }

        var interfaces = new List<InterfaceDefinition>();
        var interfaceIds = new HashSet<uint>();
        var interfaceNames = new HashSet<string>(StringComparer.Ordinal);
        foreach (var item in root.GetProperty("interfaces").EnumerateArray())
        {
            var id = item.GetProperty("id").GetUInt32();
            var name = CIdentifier(Text(item, "name"));
            var bytes = Convert.FromHexString(Text(item, "hex"));
            if (id is 0 or > 255 || !interfaceIds.Add(id) || !interfaceNames.Add(name) ||
                !emittedNames.Add("OS_INTERFACE_" + name) ||
                bytes.Length != 16 || !bytes.AsSpan(0, 15).SequenceEqual(
                    new byte[] {0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79,
                                0x70, 0x65, 0x64, 0, 0, 0, 0}) || bytes[15] != id)
                throw Bad($"invalid interface identity {name}");
            interfaces.Add(new(id, name, bytes));
        }
        if (interfaces.Count != 27) throw Bad("incomplete core01 interface catalog");

        var functions = new List<FunctionDefinition>();
        var functionNames = new HashSet<string>(StringComparer.Ordinal);
        foreach (var item in root.GetProperty("functions").EnumerateArray())
        {
            var name = CIdentifier(Text(item, "name"));
            var returnType = Text(item, "return");
            if (!name.StartsWith("os_request_", StringComparison.Ordinal) &&
                !name.StartsWith("os_subscription_", StringComparison.Ordinal) ||
                returnType != "os_result" || !functionNames.Add(name) || !emittedNames.Add(name))
                throw Bad($"invalid function {name}");
            var parameters = new List<FunctionParameter>();
            var parameterNames = new HashSet<string>(StringComparer.Ordinal);
            foreach (var parameter in item.GetProperty("parameters").EnumerateArray())
            {
                var type = Text(parameter, "type");
                var parameterName = CIdentifier(Text(parameter, "name"));
                var direction = Text(parameter, "direction");
                var pointerClass = Text(parameter, "pointerClass");
                var opaquePointer = type.EndsWith(" *", StringComparison.Ordinal) &&
                    opaqueTypes.Contains(type[..^2], StringComparer.Ordinal);
                if (!parameterNames.Add(parameterName) || direction is not ("in" or "out") ||
                    pointerClass is not ("none" or "opaque_handle" or "borrowed") ||
                    !opaquePointer && type is not ("os_deadline" or "os_request_result *"))
                    throw Bad($"invalid parameter in {name}");
                if (type == "os_deadline" && pointerClass != "none" ||
                    type != "os_deadline" && pointerClass == "none" ||
                    opaquePointer && pointerClass != "opaque_handle" ||
                    type == "os_request_result *" && pointerClass != "borrowed" ||
                    type == "os_request_result *" && direction != "out" ||
                    type != "os_request_result *" && direction != "in")
                    throw Bad($"invalid pointer direction {name}.{parameterName}");
                parameters.Add(new(type, parameterName, direction, pointerClass));
            }
            functions.Add(new(name, returnType, parameters));
        }
        if (functions.Count != 7) throw Bad("incomplete core01 request API");
        var primitives = new List<ProjectionPrimitiveDefinition>();
        var primitiveKeys = new HashSet<SourceKey>();
        foreach (var item in root.GetProperty("projectionPrimitives").EnumerateArray())
        {
            var key = ReadSourceKey(item, 0);
            var cType = Text(item, "cType");
            var size = item.GetProperty("size").GetUInt32();
            var alignment = item.GetProperty("align").GetUInt32();
            if (key.NamespaceBindingId != 0 || recordIds.Contains(key.RecordId) ||
                !primitiveKeys.Add(key) || alignment is not (1 or 2 or 4 or 8) ||
                size == 0 || size % alignment != 0 || !Primitives.ContainsKey(
                    cType switch { "uint32_t" => "u32", _ => cType }))
                throw Bad($"invalid projection primitive {key}");
            var fields = new List<ProjectionPrimitiveField>();
            foreach (var field in item.GetProperty("fields").EnumerateArray())
            {
                var fieldId = field.GetProperty("id").GetUInt32();
                var name = CIdentifier(Text(field, "name"));
                var width = field.GetProperty("width").GetUInt32();
                var offset = field.GetProperty("offset").GetUInt32();
                var valueKind = Text(field, "valueKind");
                var dtbProperty = Text(field, "dtbProperty");
                if (fieldId == 0 || width == 0 || checked(offset + width) > size ||
                    valueKind is not ("UNSIGNED" or "SIGNED" or "BOOL") ||
                    !Regex.IsMatch(dtbProperty, "^[a-z][a-z0-9]*(?:-[a-z0-9]+)*$"))
                    throw Bad($"invalid projection primitive field {key}.{name}");
                fields.Add(new(fieldId, name, width, offset, valueKind, dtbProperty));
            }
            if (fields.Count != 1) throw Bad($"invalid projection primitive shape {key}");
            primitives.Add(new(key, cType, size, alignment, fields));
        }
        var headers = new List<HeaderDefinition>();
        var headerPaths = new HashSet<string>(StringComparer.Ordinal);
        var sourceRecordIds = recordIds.Select(id => new SourceKey(0, id))
            .Concat(primitiveKeys).ToHashSet();
        foreach (var source in root.GetProperty("headers").EnumerateArray())
        {
            var headerPath = Text(source, "path");
            if (!headerPath.StartsWith("include/nuttx/typed/", StringComparison.Ordinal) ||
                !headerPath.EndsWith(".h", StringComparison.Ordinal) ||
                headerPath.Split('/').Any(part => part is "." or ".." or "") ||
                !headerPaths.Add(headerPath))
                throw Bad($"invalid header path {headerPath}");
            var declarations = new List<CDeclaration>();
            foreach (var entry in source.GetProperty("declarations").EnumerateArray())
            {
                var symbol = CIdentifier(Text(entry, "symbol"));
                var kind = Text(entry, "kind");
                var c = Text(entry, "c");
                var declarationAlignment = entry.TryGetProperty("alignment", out var alignmentEntry) ?
                    alignmentEntry.GetUInt32() : 0;
                var declaredSize = entry.TryGetProperty("declaredSize", out var sizeEntry) ?
                    sizeEntry.GetUInt32() : 0;
                if (!symbol.StartsWith("os_", StringComparison.Ordinal) &&
                    symbol != "bsp_collect_platform_report" ||
                    !emittedNames.Add(symbol) || !c.EndsWith(';') ||
                    c.Contains('#') || c.Contains('`') || c.Contains('\n') ||
                    !CDeclarationSyntax.Declares(symbol, c) ||
                    !CDeclarationSyntax.MatchesKind(kind, c) ||
                    declarationAlignment is not (0 or 4 or 8) ||
                    declarationAlignment != 0 && kind != "record" ||
                    declaredSize != 0 && (kind != "record" ||
                        declarationAlignment != 0 && declaredSize % declarationAlignment != 0))
                    throw Bad($"invalid C declaration {headerPath}:{symbol}");
                uint? sourceRecordId = null;
                uint namespaceBindingId = 0;
                var recordClass = "none";
                var hostName = "";
                var canonicalType = "";
                SourceKey? targetRecordRef = null;
                SourceBindingDefinition? binding = null;
                var catalogClass = "none";
                var inputKind = "none";
                RootInputDefinition? rootInput = null;
                var parentRoots = new List<SourceKey>();
                var wireTable = "";
                var sourceFields = new List<SourceFieldDefinition>();
                if (entry.TryGetProperty("recordId", out var recordIdValue))
                {
                    sourceRecordId = recordIdValue.GetUInt32();
                    namespaceBindingId = entry.TryGetProperty("namespaceBindingId", out var sourceNamespace) ?
                        sourceNamespace.GetUInt32() : 0;
                    recordClass = Text(entry, "recordClass");
                    if (entry.TryGetProperty("catalogClass", out var catalogValue))
                        catalogClass = catalogValue.GetString() ?? "";
                    if (namespaceBindingId != 0 ||
                        !new SourceKey(namespaceBindingId, sourceRecordId.Value).IsValid ||
                        !sourceRecordIds.Add(new(namespaceBindingId, sourceRecordId.Value)) ||
                        recordClass is not ("runtime" or "runtime_config" or "input_default") ||
                        !c.StartsWith("typedef struct", StringComparison.Ordinal))
                        throw Bad($"invalid source record {symbol}");
                    if (catalogClass is not ("none" or "CAPABILITY" or "RESOURCE" or
                        "DEVICE" or "BINDING" or "MEMORY_REGION" or "MEMORY_MASTER" or
                        "MEMORY_VIEW" or "MEMORY_EDGE" or "MEMORY_RESERVATION" or
                        "MEMORY_TRANSPORT_PATH"))
                        throw Bad($"invalid catalog class {symbol}");
                    if (recordClass == "input_default")
                    {
                        inputKind = Text(entry, "inputKind");
                        if (inputKind == "ROOT")
                        {
                            if (entry.TryGetProperty("wireTable", out _))
                                wireTable = Text(entry, "wireTable");
                            var meta = entry.GetProperty("root");
                            var selector = meta.GetProperty("bindingSelector");
                            var selectorKind = Text(selector, "kind");
                            var bindingId = selector.TryGetProperty("bindingId", out var selectedBinding) ?
                                selectedBinding.GetUInt32() : 0;
                            var localId = selector.TryGetProperty("localId", out var selectedLocal) ?
                                selectedLocal.GetUInt32() : 0;
                            ViewProjectionDefinition? viewProjection = null;
                            if (meta.TryGetProperty("viewProjection", out var viewValue))
                            {
                                var scalarFields = viewValue.GetProperty("scalarFields").EnumerateArray()
                                    .Select(item => new ViewScalarProjection(
                                        CIdentifier(Text(item, "source")),
                                        CIdentifier(Text(item, "target")))).ToArray();
                                var listFields = viewValue.GetProperty("listFields").EnumerateArray()
                                    .Select(item => new ViewListProjection(
                                        CIdentifier(Text(item, "sourceOffset")),
                                        CIdentifier(Text(item, "sourceCount")),
                                        CIdentifier(Text(item, "targetPointer")),
                                        CIdentifier(Text(item, "targetCount")),
                                        ReadSourceKey(item.GetProperty("elementRecordRef"), namespaceBindingId)))
                                    .ToArray();
                                if (scalarFields.Length == 0 && listFields.Length == 0)
                                    throw Bad($"empty root view projection {symbol}");
                                viewProjection = new(scalarFields, listFields);
                            }
                            rootInput = new(selectorKind, bindingId, localId,
                                meta.GetProperty("optionKind").GetUInt32(),
                                CIdentifier(Text(meta, "accessorName")), Text(meta, "accessorScope"),
                                Text(meta, "selectorKind"), CIdentifier(Text(meta, "validatorOwner")),
                                CIdentifier(Text(meta, "validatorSymbol")), CIdentifier(Text(meta, "viewCType")),
                                checked((ushort)meta.GetProperty("schemaMajor").GetUInt32()),
                                checked((ushort)meta.GetProperty("schemaMinor").GetUInt32()),
                                meta.TryGetProperty("materializeKind", out var materializeValue) ?
                                    materializeValue.GetString() ?? "" : "generic",
                                viewProjection);
                            if (rootInput.SchemaMajor != major || rootInput.SchemaMinor > minor ||
                                rootInput.BindingSelectorKind is not ("fixed" or "transport_family_local") ||
                                rootInput.BindingSelectorKind == "fixed" && rootInput.BindingId == 0 ||
                                rootInput.BindingSelectorKind == "fixed" && rootInput.LocalId != 0 ||
                                rootInput.BindingSelectorKind == "transport_family_local" && rootInput.BindingId != 0 ||
                                rootInput.AccessorScope is not ("public" or "private") ||
                                rootInput.MaterializeKind is not ("generic" or "PIN_PAIR") ||
                                rootInput.MaterializeKind == "PIN_PAIR" &&
                                    (viewProjection is not null || rootInput.ViewCType != "os_typed_pin_pair_view") ||
                                rootInput.OptionKind == 0)
                                throw Bad($"invalid root input {symbol}");
                        }
                        else if (inputKind == "NESTED")
                            parentRoots.AddRange(entry.GetProperty("parentRoots").EnumerateArray()
                                .Select(value => ReadSourceKey(value, namespaceBindingId)));
                        else if (inputKind == "PLATFORM_WIRE")
                            wireTable = Text(entry, "wireTable");
                        else throw Bad($"invalid input kind {symbol}");
                        hostName = CIdentifier(Text(entry, "hostName"));
                        if (entry.TryGetProperty("canonicalType", out var canonicalValue))
                            canonicalType = CIdentifier(canonicalValue.GetString() ?? "");
                        if (entry.TryGetProperty("targetRecordRef", out var targetValue))
                            targetRecordRef = ReadSourceKey(targetValue, namespaceBindingId);
                        if (entry.TryGetProperty("binding", out var bindingEntry))
                        {
                            var bindingId = bindingEntry.GetProperty("bindingId").GetUInt32();
                            var role = CIdentifier(Text(bindingEntry, "role"));
                            var bindingMajor = checked((ushort)bindingEntry.GetProperty("major").GetUInt32());
                            var bindingMinor = checked((ushort)bindingEntry.GetProperty("minor").GetUInt32());
                            if (bindingId == 0 || bindingMajor != major || bindingMinor > minor)
                                throw Bad($"invalid source binding {symbol}");
                            binding = new(bindingId, role, bindingMajor, bindingMinor);
                        }
                    }
                    var fieldIds = new HashSet<uint>();
                    var fieldNames = new HashSet<string>(StringComparer.Ordinal);
                    foreach (var field in entry.GetProperty("sourceFields").EnumerateArray())
                    {
                        var fieldId = field.GetProperty("id").GetUInt32();
                        var fieldName = CIdentifier(Text(field, "name"));
                        var cType = Text(field, "cType");
                        var width = field.GetProperty("width").ToString();
                        var versionMajor = checked((ushort)field.GetProperty("introducedMajor").GetUInt32());
                        var versionMinor = checked((ushort)field.GetProperty("introducedMinor").GetUInt32());
                        var pointerClass = Text(field, "pointerClass");
                        var classification = Text(field, "classification");
                        var span = Text(field, "span");
                        var fieldHostName = recordClass == "input_default" ?
                            CIdentifier(Text(field, "hostName")) : "";
                        var hostType = recordClass == "input_default" ? Text(field, "hostType") : "";
                        var hostWritable = recordClass == "input_default" &&
                            field.GetProperty("hostWritable").GetBoolean();
                        var hostInternalSet = recordClass == "input_default" &&
                            field.TryGetProperty("hostInternalSet", out var hostInternal) &&
                            hostInternal.GetBoolean();
                        var unit = field.TryGetProperty("unit", out var unitValue) ?
                            unitValue.GetString() ?? "none" : "none";
                        var referenceRole = field.TryGetProperty("referenceRole", out var roleValue) ?
                            roleValue.GetString() ?? "" : "";
                        var hostChildRecord = field.TryGetProperty("hostChildRecord", out var childValue) ?
                            CIdentifier(childValue.GetString() ?? "") : "";
                        var hostChildOwner = field.TryGetProperty("hostChildOwner", out var ownerValue) &&
                            ownerValue.GetBoolean();
                        var catalogHostType = field.TryGetProperty("catalogHostType", out var catalogTypeValue) ?
                            catalogTypeValue.GetString() ?? "" : "";
                        if (catalogHostType.Length != 0 && catalogClass is not ("MEMORY_MASTER" or
                            "MEMORY_TRANSPORT_PATH") || catalogHostType.Length != 0 &&
                            catalogHostType is not ("DeviceIdentity" or "DeviceIdentity?"))
                            throw Bad($"invalid catalog Host type {symbol}.{fieldName}");
                        var valueKind = recordClass == "input_default" ? Text(field, "valueKind") : "RUNTIME_ONLY";
                        var mustZero = field.TryGetProperty("mustZero", out var zeroValue) &&
                            zeroValue.GetBoolean();
                        var listStorage = field.TryGetProperty("listStorage", out _) ?
                            Text(field, "listStorage") : valueKind == "LIST" ? "option_payload" : "none";
                        if (valueKind == "LIST" && listStorage is not ("option_payload" or "snapshot_table") ||
                            valueKind != "LIST" && listStorage != "none")
                            throw Bad($"invalid list storage {symbol}.{fieldName}");
                        var dtbMode = recordClass == "input_default" ? Text(field, "dtbMode") : "none";
                        var dtbProperty = recordClass == "input_default" &&
                            field.TryGetProperty("dtbProperty", out var dtbValue) &&
                            dtbValue.ValueKind != JsonValueKind.Null ? dtbValue.GetString() ?? "" : "";
                        if (recordClass == "input_default" &&
                            (dtbMode is not ("ABI" or "DERIVED" or "NODE" or "PROPERTY") ||
                             (dtbMode is "ABI" or "DERIVED") && dtbProperty.Length != 0 ||
                             (dtbMode is "NODE" or "PROPERTY") &&
                             !Regex.IsMatch(dtbProperty, "^[a-z][a-z0-9]*(?:-[a-z0-9]+)*$") ||
                             dtbMode == "NODE" && valueKind is not ("LIST" or "RECORD") ||
                             dtbMode == "ABI" && valueKind != "RECORD"))
                            throw Bad($"invalid DTB projection {symbol}.{fieldName}");
                        var required = recordClass == "input_default" &&
                            field.GetProperty("required").GetBoolean();
                        var canonicalField = recordClass == "input_default" ?
                            Text(field, "canonicalField") : fieldName;
                        var pairedCountFieldId = field.TryGetProperty("pairedCountFieldId", out var pairedValue) ?
                            pairedValue.GetUInt32() : 0;
                        SourceKey? elementRecordRef = field.TryGetProperty("elementRecordRef", out var elementValue) ?
                            ReadSourceKey(elementValue, namespaceBindingId) : null;
                        var maximumCountSource = recordClass == "input_default" ?
                            Text(field, "maximumCountSource") : "none";
                        var maximumCountValue = field.TryGetProperty("maximumCountValue", out var limitValue) ?
                            limitValue.GetUInt32() : 0;
                        var arrayLength = field.TryGetProperty("arrayLength", out var arrayValue) ?
                            arrayValue.GetUInt32() : 0;
                        var fieldAlignment = field.TryGetProperty("fieldAlignment", out var fieldAlignValue) ?
                            fieldAlignValue.GetUInt32() : 0;
                        uint? declaredOffset = field.TryGetProperty("declaredOffset", out var offsetValue) ?
                            offsetValue.GetUInt32() : null;
                        var presenceFieldId = field.TryGetProperty("presenceFieldId", out var presenceValue) ?
                            presenceValue.GetUInt32() : 0;
                        var presentValue = field.TryGetProperty("presentValue", out var presentValueEntry) ?
                            presentValueEntry.GetUInt32() : 0;
                        var absentEncoding = field.TryGetProperty("absentEncoding", out var absentValue) ?
                            absentValue.GetString() ?? "" : "none";
                        var spanBase = field.TryGetProperty("spanBase", out var spanBaseValue) ?
                            spanBaseValue.GetString() ?? "" : "RECORD";
                        var unionMembers = new List<UnionMemberDefinition>();
                        if (field.TryGetProperty("unionMembers", out var members))
                        {
                            var memberIds = new HashSet<uint>();
                            var memberNames = new HashSet<string>(StringComparer.Ordinal);
                            foreach (var member in members.EnumerateArray())
                            {
                                var memberId = member.GetProperty("id").GetUInt32();
                                var memberName = CIdentifier(Text(member, "name"));
                                var memberType = CIdentifier(Text(member, "cType"));
                                if (memberId == 0 || !memberIds.Add(memberId) ||
                                    !memberNames.Add(memberName) ||
                                    !Regex.IsMatch(c, $@"\b{Regex.Escape(memberType)}\s+{Regex.Escape(memberName)}\s*;"))
                                    throw Bad($"invalid union member {symbol}.{fieldName}.{memberName}");
                                unionMembers.Add(new(memberId, memberName, memberType));
                            }
                        }
                        if (fieldId == 0 || !fieldIds.Add(fieldId) || !fieldNames.Add(fieldName) ||
                            !Regex.IsMatch(CDeclarationSyntax.StripComments(c), $@"\b{Regex.Escape(fieldName)}\b") ||
                            versionMajor > major || versionMajor == major && versionMinor > minor ||
                            pointerClass is not ("none" or "borrowed" or "owned" or
                                "opaque_handle" or "context" or "function_pointer" or "nested") ||
                            classification != recordClass ||
                            pointerClass == "borrowed" && span == "none" ||
                            (pointerClass is "owned" or "opaque_handle" or "context" or "function_pointer") && span != "none" ||
                            !Regex.IsMatch(span, @"^(?:none|[a-z_][a-z0-9_]*(?:\*[a-z_][a-z0-9_]*)?|os_[a-z0-9_]+\.offset,count)$") ||
                            cType.Contains('#') || cType.Contains('`') ||
                            hostType.Contains('#') || hostType.Contains('`') ||
                            hostWritable && recordClass != "input_default" ||
                            hostWritable && hostInternalSet ||
                            hostChildOwner && hostChildRecord.Length == 0 ||
                            valueKind is not ("UNSIGNED" or "SIGNED" or "BOOL" or "ENUM" or
                                "RECORD" or "FIXED_ARRAY" or "LIST" or "UTF8" or
                                "COUNT_ALIAS" or "RUNTIME_ONLY") ||
                            mustZero && (valueKind != "RUNTIME_ONLY" ||
                                pointerClass != "none" || hostWritable ||
                                hostInternalSet || dtbMode != "DERIVED") ||
                            required && (valueKind is "COUNT_ALIAS" or "RUNTIME_ONLY") ||
                            valueKind != "LIST" && pairedCountFieldId != 0 ||
                            (valueKind is "RECORD" or "FIXED_ARRAY" or "LIST") && elementRecordRef is null ||
                            (valueKind is not ("RECORD" or "FIXED_ARRAY" or "LIST")) && elementRecordRef is not null ||
                            valueKind != "LIST" && maximumCountValue != 0 ||
                            !Regex.IsMatch(canonicalField, @"^[a-z_][a-z0-9_]*(?:\.count)?$") ||
                            !Regex.IsMatch(maximumCountSource,
                                @"^(?:none|[a-z_][a-z0-9_]*(?:\.[a-z_][a-z0-9_]*)?)$") ||
                            arrayLength != 0 && !Regex.IsMatch(c, $@"\b{Regex.Escape(fieldName)}\s*\[{arrayLength}\]") ||
                            fieldAlignment is not (0 or 8) ||
                            declaredSize != 0 && declaredOffset is null ||
                            declaredSize == 0 && declaredOffset is not null ||
                            declaredOffset is not null && declaredOffset.Value >= declaredSize ||
                            (presenceFieldId == 0 && (presentValue != 0 || absentEncoding != "none") ||
                             presenceFieldId != 0 && (valueKind != "RECORD" ||
                                 presentValue != 1 || absentEncoding != "ALL_ZERO")) ||
                            spanBase is not ("RECORD" or "WHOLE_OPTION_BLOCK") ||
                            spanBase == "WHOLE_OPTION_BLOCK" && valueKind != "RECORD" ||
                            pointerClass == "nested" && unionMembers.Count == 0 ||
                            pointerClass != "nested" && unionMembers.Count != 0 ||
                            !Regex.IsMatch(width, @"^(?:[1-9][0-9]*|pointer|union|sizeof\(os_[A-Za-z0-9_]+\)(?:\*[1-9][0-9]*)?)$"))
                            throw Bad($"invalid source field {symbol}.{fieldName}");
                        sourceFields.Add(new(fieldId, fieldName, cType, width, versionMajor,
                            versionMinor, pointerClass, classification, span,
                            fieldHostName, hostType, hostWritable, hostInternalSet,
                            unit, referenceRole, hostChildRecord, hostChildOwner,
                            catalogHostType,
                            dtbMode, dtbProperty,
                            listStorage,
                            valueKind, mustZero, required, canonicalField, pairedCountFieldId,
                            elementRecordRef, maximumCountSource, maximumCountValue,
                            arrayLength, fieldAlignment, declaredOffset, unionMembers,
                            presenceFieldId, presentValue, absentEncoding, spanBase));
                    }
                    if (sourceFields.Count == 0) throw Bad($"empty source record {symbol}");
                    if (recordClass == "input_default" && sourceFields
                        .Where(field => field.DtbProperty.Length != 0)
                        .GroupBy(field => field.DtbProperty, StringComparer.Ordinal)
                        .Any(group => group.Count() != 1))
                        throw Bad($"duplicate DTB property {symbol}");
                    if (!CDeclarationSyntax.RecordFieldNames(c)
                        .SequenceEqual(sourceFields.Select(field => field.Name), StringComparer.Ordinal))
                        throw Bad($"source field order mismatch {symbol}");
                    foreach (var field in sourceFields)
                        if (field.PairedCountFieldId != 0 &&
                            sourceFields.All(other => other.Id != field.PairedCountFieldId))
                            throw Bad($"paired count missing {symbol}.{field.Name}");
                    foreach (var field in sourceFields.Where(item => item.PresenceFieldId != 0))
                    {
                        var controlling = sourceFields.SingleOrDefault(item =>
                            item.Id == field.PresenceFieldId);
                        if (controlling is null || controlling.ValueKind != "BOOL" ||
                            controlling.Id >= field.Id)
                            throw Bad($"presence field missing {symbol}.{field.Name}");
                    }
                    foreach (var field in sourceFields)
                    {
                        if (field.Span == "none") continue;
                        if (field.Span.EndsWith(".offset,count", StringComparison.Ordinal))
                        {
                            var spanType = field.Span[..^".offset,count".Length];
                            if (field.CType != spanType)
                                throw Bad($"span type mismatch {symbol}.{field.Name}");
                        }
                        else if (field.Span.Split('*').Any(name => !fieldNames.Contains(name)))
                            throw Bad($"span field missing {symbol}.{field.Name}");
                    }
                }
                declarations.Add(new(symbol, kind, c, declarationAlignment,
                    declaredSize, namespaceBindingId,
                    sourceRecordId, recordClass, hostName, canonicalType,
                    targetRecordRef, binding, catalogClass,
                    inputKind, rootInput, parentRoots,
                    wireTable, sourceFields));
            }
            if (declarations.Count == 0) throw Bad($"empty header {headerPath}");
            var headerConstants = new Dictionary<string, uint>(StringComparer.Ordinal);
            if (source.TryGetProperty("constants", out var constantEntries))
                foreach (var entry in constantEntries.EnumerateArray())
                {
                    var name = CIdentifier(Text(entry, "name"));
                    var value = entry.GetProperty("value").GetUInt32();
                    if (!name.StartsWith("OS_", StringComparison.Ordinal) ||
                        !emittedNames.Add(name) || !headerConstants.TryAdd(name, value))
                        throw Bad($"invalid header constant {headerPath}:{name}");
                }
            headers.Add(new(headerPath, declarations, headerConstants));
        }
        var inputNames = headers.SelectMany(header => header.Declarations)
            .Where(item => item.RecordClass == "input_default")
            .Select(item => item.HostName).ToHashSet(StringComparer.Ordinal);
        var recordNames = headers.SelectMany(header => header.Declarations)
            .Where(item => item.Kind == "record")
            .Select(item => item.Symbol).ToHashSet(StringComparer.Ordinal);
        foreach (var fixedRecord in records)
            foreach (var field in fixedRecord.Fields)
                if (field.ElementRecordRef is SourceKey elementKey &&
                    !sourceRecordIds.Contains(elementKey))
                    throw Bad($"unknown fixed element record {fixedRecord.Name}.{field.Name}");
        foreach (var declaration in headers.SelectMany(header => header.Declarations))
        {
            if (declaration.CanonicalType.Length != 0 &&
                !recordNames.Contains(declaration.CanonicalType))
                throw Bad($"unknown canonical type {declaration.Symbol}");
            if (declaration.TargetRecordRef is SourceKey targetKey &&
                !sourceRecordIds.Contains(targetKey))
                throw Bad($"unknown target record {declaration.Symbol}");
            foreach (var field in declaration.SourceFields)
            {
                if (field.ElementRecordRef is SourceKey elementKey &&
                    !sourceRecordIds.Contains(elementKey))
                    throw Bad($"unknown element record {declaration.Symbol}.{field.Name}");
                if (field.HostChildRecord.Length != 0 &&
                    (!inputNames.Contains(field.HostChildRecord) ||
                     field.HostType != field.HostChildRecord &&
                     field.HostType != $"IReadOnlyList<{field.HostChildRecord}>" &&
                     !(field.ValueKind == "RECORD" && !field.Required &&
                       field.PresenceFieldId != 0 && field.PresentValue == 1 &&
                       field.AbsentEncoding == "ALL_ZERO" &&
                       field.HostType == $"{field.HostChildRecord}?")))
                    throw Bad($"invalid Host child {declaration.Symbol}.{field.Name}");
            }
        }
        var inputRecords = headers.SelectMany(header => header.Declarations)
            .Where(item => item.RecordClass == "input_default").ToArray();
        var allSourceRecords = headers.SelectMany(header => header.Declarations)
            .Where(item => item.Key.HasValue).ToDictionary(item => item.Key!.Value);
        var targetFactRoles = new List<TargetFactRoleDefinition>();
        var factRoleNames = new HashSet<string>(StringComparer.Ordinal);
        foreach (var item in root.GetProperty("targetFactRoles").EnumerateArray())
        {
            var role = CIdentifier(Text(item, "role"));
            var fieldValue = item.GetProperty("sourceFieldKey");
            var key = ReadSourceKey(fieldValue.GetProperty("sourceKey"), 0);
            var fieldId = fieldValue.GetProperty("fieldId").GetUInt32();
            var required = item.GetProperty("required").GetBoolean();
            var maximum = item.TryGetProperty("maximum", out var maximumValue) ?
                maximumValue.GetUInt32() : 0;
            var maximumCount = item.TryGetProperty("maximumCount", out var countValue) ?
                countValue.GetUInt32() : 0;
            if (!factRoleNames.Add(role) || fieldId == 0 ||
                !allSourceRecords.TryGetValue(key, out var source) ||
                source.SourceFields.All(field => field.Id != fieldId) ||
                role.StartsWith("Report", StringComparison.Ordinal) &&
                (maximum == 0 || maximumCount != 0) ||
                role == "MemoryHookId" && maximumCount == 0)
                throw Bad($"invalid target fact role {role}");
            targetFactRoles.Add(new(role, new(key, fieldId), required,
                maximum, maximumCount));
        }
        if (targetFactRoles.Count(item => item.Role == "SiliconPlatformId" &&
            item.Required) != 1)
            throw Bad("missing silicon platform fact role");
        if (inputRecords.Count(item => item.InputKind == "NESTED") != 16 ||
            inputRecords.Count(item => item.InputKind == "PLATFORM_WIRE") != 12)
            throw Bad("input catalog must have 16 NESTED and 12 PLATFORM_WIRE records");
        var rootKeys = inputRecords.Where(item => item.InputKind == "ROOT")
            .Select(item => item.Key!.Value).ToHashSet();
        var wireTables = inputRecords.Where(item => item.WireTable.Length != 0)
            .Select(item => item.WireTable).ToArray();
        if (wireTables.Distinct(StringComparer.Ordinal).Count() != wireTables.Length ||
            wireTables.Any(name => !Regex.IsMatch(name, "^[a-z][a-z0-9_]*$")))
            throw Bad("invalid wire table catalog");
        var exportedSymbols = headers.SelectMany(header => header.Declarations)
            .Select(item => item.Symbol).ToHashSet(StringComparer.Ordinal);
        var accessorNames = new HashSet<string>(StringComparer.Ordinal);
        foreach (var input in inputRecords)
        {
            if (input.InputKind == "ROOT" && (input.RootInput is null ||
                    input.ParentRoots.Count != 0 || input.WireTable.Length != 0 &&
                    input.RootInput.OptionKind is not (3 or 4)) ||
                input.InputKind == "NESTED" && (input.RootInput is not null ||
                    input.ParentRoots.Count == 0 || input.ParentRoots.Any(key => !rootKeys.Contains(key)) ||
                    input.WireTable.Length != 0) ||
                input.InputKind == "PLATFORM_WIRE" && (input.RootInput is not null ||
                    input.ParentRoots.Count != 0 || input.WireTable.Length == 0))
                throw Bad($"invalid input ownership {input.Symbol}");
            if (input.RootInput is { } rootInput &&
                (!accessorNames.Add(rootInput.AccessorName) ||
                 rootInput.AccessorScope == "public" &&
                 !exportedSymbols.Contains(rootInput.AccessorName)))
                throw Bad($"missing or duplicate root accessor {input.Symbol}");
            if (input.RootInput is { } viewRoot)
            {
                if (viewRoot.MaterializeKind != "PIN_PAIR" &&
                    (viewRoot.ViewCType == input.Symbol) != (viewRoot.ViewProjection is null))
                    throw Bad($"invalid root view conversion {input.Symbol}");
                if (viewRoot.ViewProjection is { } conversion)
                {
                    var sourceNames = input.SourceFields.Select(field => field.Name)
                        .ToHashSet(StringComparer.Ordinal);
                    var viewDeclaration = headers.SelectMany(header => header.Declarations)
                        .SingleOrDefault(item => item.Symbol == viewRoot.ViewCType);
                    if (viewDeclaration is null || viewDeclaration.Kind != "record")
                        throw Bad($"missing root view type {viewRoot.ViewCType}");
                    var viewNames = CDeclarationSyntax.RecordFieldNames(viewDeclaration.C)
                        .ToHashSet(StringComparer.Ordinal);
                    if (conversion.ScalarFields.Any(field =>
                            !sourceNames.Contains(field.SourceField) ||
                            !viewNames.Contains(field.ViewField)) ||
                        conversion.ListFields.Any(field =>
                            !sourceNames.Contains(field.SourceOffset) ||
                            !sourceNames.Contains(field.SourceCount) ||
                            !viewNames.Contains(field.ViewPointer) ||
                            !viewNames.Contains(field.ViewCount) ||
                            !sourceRecordIds.Contains(field.ElementRecordRef)))
                        throw Bad($"invalid root view fields {input.Symbol}");
                }
            }
        }
        var catalogRecords = headers.SelectMany(header => header.Declarations)
            .Where(item => item.CatalogClass != "none").ToArray();
        if (!catalogRecords.Any(item => item.CatalogClass == "CAPABILITY"))
            throw Bad("empty capability source catalog");
        foreach (var mirror in new[] { "RESOURCE", "DEVICE", "BINDING", "MEMORY_REGION",
            "MEMORY_MASTER", "MEMORY_VIEW", "MEMORY_EDGE", "MEMORY_RESERVATION",
            "MEMORY_TRANSPORT_PATH" })
            if (catalogRecords.Count(item => item.CatalogClass == mirror) != 1)
                throw Bad($"missing target mirror {mirror}");
        var sourceConstants = headers.SelectMany(header => header.Constants)
            .ToDictionary(item => item.Key, item => item.Value, StringComparer.Ordinal);
        foreach (var constant in constants)
            sourceConstants.Add(constant.Key, constant.Value);
        var hostEnums = new List<HostEnumDefinition>();
        var enumNames = new HashSet<string>(StringComparer.Ordinal);
        foreach (var entry in root.GetProperty("hostEnums").EnumerateArray())
        {
            var enumName = CIdentifier(Text(entry, "name"));
            if (!enumNames.Add(enumName)) throw Bad($"duplicate Host enum {enumName}");
            var flags = entry.TryGetProperty("flags", out var flagValue) && flagValue.GetBoolean();
            var values = new List<HostEnumValue>();
            var valueNames = new HashSet<string>(StringComparer.Ordinal);
            foreach (var item in entry.GetProperty("values").EnumerateArray())
            {
                var name = CIdentifier(Text(item, "name"));
                var value = item.GetProperty("value").GetUInt32();
                var sourceConstant = item.TryGetProperty("sourceConstant", out var source) ?
                    source.GetString() ?? "" : "";
                if (!valueNames.Add(name) || sourceConstant.Length != 0 &&
                    (!sourceConstants.TryGetValue(sourceConstant, out var sourceValue) || sourceValue != value) ||
                    flags && value != 0 && (value & (value - 1)) != 0)
                    throw Bad($"invalid Host enum {enumName}.{name}");
                values.Add(new(name, value, sourceConstant));
            }
            if (values.Count == 0) throw Bad($"empty Host enum {enumName}");
            hostEnums.Add(new(enumName, flags, values));
        }
        var bindingRoot = root.GetProperty("bindingCatalog");
        var optionTypes = headers.SelectMany(header => header.Declarations)
            .Where(item => item.RecordId.HasValue)
            .Select(item => item.Symbol).ToHashSet(StringComparer.Ordinal);
        var coreBindings = new List<CoreBindingDefinition>();
        var bindingIds = new HashSet<uint>();
        var bindingNames = new HashSet<string>(StringComparer.Ordinal);
        foreach (var item in bindingRoot.GetProperty("core").EnumerateArray())
        {
            var name = CIdentifier(Text(item, "name"));
            var id = item.GetProperty("id").GetUInt32();
            var optionKind = item.GetProperty("optionKind").GetUInt32();
            var optionsType = CIdentifier(Text(item, "optionsType"));
            if (id is 0 or > 10 || !bindingIds.Add(id) || !bindingNames.Add(name) ||
                optionKind is not (1 or 3 or 4) || !optionTypes.Contains(optionsType))
                throw Bad($"invalid core binding {name}");
            coreBindings.Add(new(name, id, optionKind, optionsType));
        }
        if (coreBindings.Count != 10) throw Bad("incomplete core binding catalog");
        var familyBase = bindingRoot.GetProperty("familyBase").GetUInt32();
        var subbindingBase = bindingRoot.GetProperty("subbindingBase").GetUInt32();
        var familyStride = bindingRoot.GetProperty("familyStride").GetUInt32();
        var transportLocalId = bindingRoot.GetProperty("transportPolicyLocalId").GetUInt32();
        var transportType = CIdentifier(Text(bindingRoot, "transportPolicyOptionsType"));
        if (familyBase != 0x10000 || subbindingBase != 0x10000000 ||
            familyStride != 256 || transportLocalId != 255 || !optionTypes.Contains(transportType))
            throw Bad("invalid family binding formula");
        var specialized = new List<SpecializedBindingDefinition>();
        foreach (var item in bindingRoot.GetProperty("specialized").EnumerateArray())
        {
            var name = CIdentifier(Text(item, "name"));
            var kind = Text(item, "kind");
            var familyId = item.GetProperty("familyId").GetUInt32();
            var localId = item.GetProperty("localId").GetUInt32();
            var optionKind = item.GetProperty("optionKind").GetUInt32();
            var optionsType = CIdentifier(Text(item, "optionsType"));
            if (familyId is 0 or > 27 || optionKind != 2 ||
                !optionTypes.Contains(optionsType) || !bindingNames.Add(name) ||
                kind is not ("family_base" or "subbinding") ||
                kind == "family_base" && localId != 0 ||
                kind == "subbinding" && (localId == 0 || localId >= 255))
                throw Bad($"invalid specialized binding {name}");
            var id = kind == "family_base" ? checked(familyBase + familyId) :
                checked(subbindingBase + familyId * familyStride + localId);
            if (!bindingIds.Add(id)) throw Bad($"duplicate binding ID {id}");
            specialized.Add(new(name, kind, familyId, localId, optionKind, optionsType, id));
        }
        var bindingCatalog = new BindingCatalogDefinition(coreBindings, familyBase,
            subbindingBase, familyStride, transportLocalId, transportType, specialized);
        var optionKinds = root.GetProperty("optionKinds").EnumerateObject()
            .ToDictionary(item => CIdentifier(item.Name), item => item.Value.GetUInt32(),
                StringComparer.Ordinal);
        if (optionKinds.Count != 5 ||
            optionKinds.GetValueOrDefault("RESOURCE") != 1 ||
            optionKinds.GetValueOrDefault("DEVICE_DEFAULT") != 2 ||
            optionKinds.GetValueOrDefault("CLOCK_PLAN") != 3 ||
            optionKinds.GetValueOrDefault("CLOCK_OUTPUT") != 4 ||
            optionKinds.GetValueOrDefault("PORT_PRIVATE") != 5)
            throw Bad("invalid platform option kind catalog");
        var resourceKindBindings = new List<ResourceKindBindingDefinition>();
        var seenResourceKinds = new HashSet<uint>();
        foreach (var item in root.GetProperty("resourceKindBindings").EnumerateArray())
        {
            var resourceConstant = CIdentifier(Text(item, "resourceConstant"));
            var bindingName = item.TryGetProperty("bindingName", out var bindingValue) &&
                bindingValue.ValueKind != JsonValueKind.Null ?
                CIdentifier(bindingValue.GetString() ?? "") : null;
            if (!sourceConstants.TryGetValue(resourceConstant, out var resourceKind) ||
                resourceKind is < 1 or > 9 || !seenResourceKinds.Add(resourceKind))
                throw Bad($"invalid resource kind binding {resourceConstant}");
            var selectedBinding = bindingName is null ? null : coreBindings
                .SingleOrDefault(binding => binding.Name == bindingName);
            if (bindingName is not null && (selectedBinding is null ||
                selectedBinding.OptionKind != optionKinds["RESOURCE"]))
                throw Bad($"invalid resource option binding {resourceConstant}");
            resourceKindBindings.Add(new(resourceConstant, resourceKind,
                bindingName, selectedBinding?.Id));
        }
        if (seenResourceKinds.Count != 9 ||
            resourceKindBindings.Single(item => item.ResourceKind == 1).BindingId is not null)
            throw Bad("incomplete resource kind binding catalog");
        var claimRoles = new List<ClaimRoleDefinition>();
        var claimKeys = new HashSet<(uint BindingId, uint WireRole)>();
        var claimTokens = new HashSet<(uint BindingId, string RoleToken)>();
        foreach (var item in root.GetProperty("claimRoles").EnumerateArray())
        {
            var bindingId = item.GetProperty("bindingId").GetUInt32();
            var schemaMajor = checked((ushort)item.GetProperty("schemaMajor").GetUInt32());
            var schemaMinor = checked((ushort)item.GetProperty("schemaMinor").GetUInt32());
            var wireRole = item.GetProperty("wireRole").GetUInt32();
            var roleToken = CIdentifier(Text(item, "roleToken"));
            var resourceConstant = CIdentifier(Text(item, "resourceConstant"));
            var phase = Text(item, "phase");
            var claimUse = Text(item, "claimUse");
            var constraintSource = Text(item, "constraintSource");
            if (schemaMajor != major || schemaMinor > minor || wireRole == 0 ||
                !claimKeys.Add((bindingId, wireRole)) ||
                !claimTokens.Add((bindingId, roleToken)) ||
                headers.SelectMany(header => header.Declarations).All(declaration =>
                    declaration.RootInput?.BindingId != bindingId) ||
                !sourceConstants.TryGetValue(resourceConstant, out var resourceKind) ||
                resourceKindBindings.All(binding => binding.ResourceKind != resourceKind) ||
                phase is not ("SESSION" or "RX_PRODUCER" or "TX_REQUEST" or "PROVIDER_ACTIVE") ||
                claimUse is not ("RUN" or "RETENTION") ||
                constraintSource is not ("FRAME_TARGET" or "DMA_SELECTED_POLICY") ||
                constraintSource == "DMA_SELECTED_POLICY" && resourceKind != 6)
                throw Bad($"invalid claim role {bindingId}:{wireRole}");
            claimRoles.Add(new(bindingId, schemaMajor, schemaMinor,
                wireRole, roleToken, resourceConstant, resourceKind,
                phase, claimUse, constraintSource));
        }
        var hostRoles = new List<HostRoleDefinition>();
        var roleTypes = new HashSet<string>(StringComparer.Ordinal);
        var stableRoleKeys = new HashSet<string>(StringComparer.Ordinal);
        foreach (var item in root.GetProperty("hostRoles").EnumerateArray())
        {
            var roleType = CIdentifier(Text(item, "roleType"));
            var stableRoleKey = Text(item, "stableRoleKey");
            var familyConstant = CIdentifier(Text(item, "familyConstant"));
            var bindingRoleConstant = CIdentifier(Text(item, "bindingRoleConstant"));
            var connectionSelector = item.TryGetProperty("connectionBindingSelector", out var selector) &&
                selector.ValueKind != JsonValueKind.Null ? CIdentifier(selector.GetString() ?? "") : null;
            SourceKey? connectionRecord = item.TryGetProperty("connectionRecord", out var connection) &&
                connection.ValueKind != JsonValueKind.Null ? ReadSourceKey(connection, 0) : null;
            var parentRoleType = item.TryGetProperty("parentRoleType", out var parent) &&
                parent.ValueKind != JsonValueKind.Null ? CIdentifier(parent.GetString() ?? "") : null;
            var explicitPrimary = item.TryGetProperty("primaryBindingId", out var primaryValue) ?
                primaryValue.GetUInt32() : (uint?)null;
            var primarySelector = item.TryGetProperty("primaryBindingSelector", out var primarySelectorValue) ?
                CIdentifier(primarySelectorValue.GetString() ?? "") : "FAMILY_BASE";
            var hasFamily = sourceConstants.TryGetValue(familyConstant, out var familyId);
            var hasBindingRole = sourceConstants.TryGetValue(bindingRoleConstant, out var bindingRole);
            var providerRole = familyId == 0 && bindingRole == 0;
            if (!roleTypes.Add(roleType) || !stableRoleKeys.Add(stableRoleKey) ||
                !Regex.IsMatch(stableRoleKey,
                    @"^[A-Za-z_][A-Za-z0-9_]*(?:\.[A-Za-z_][A-Za-z0-9_]*)+$") ||
                !hasFamily || !hasBindingRole ||
                familyId > 27 || !providerRole && bindingRole != 1 ||
                providerRole && (explicitPrimary != 0 ||
                    connectionSelector is not null || connectionRecord is not null ||
                    parentRoleType is not null || primarySelector != "FAMILY_BASE") ||
                !providerRole && explicitPrimary is not null ||
                primarySelector != "FAMILY_BASE" && primarySelector != "SELECTED_DRIVER" &&
                    specialized.All(binding => binding.Name != primarySelector) ||
                primarySelector == "SELECTED_DRIVER" &&
                    (connectionSelector is not null || parentRoleType is not null) ||
                (connectionSelector is null) != (connectionRecord is null) ||
                connectionRecord is SourceKey sourceKey && !sourceRecordIds.Contains(sourceKey))
                throw Bad($"invalid Host role {roleType}");
            var selected = connectionSelector is null ? null : specialized
                .SingleOrDefault(binding => binding.Name == connectionSelector);
            if (connectionSelector is not null && (selected is null ||
                selected.FamilyId != familyId || selected.OptionKind != optionKinds["DEVICE_DEFAULT"]))
                throw Bad($"invalid Host connection binding {roleType}");
            var specializedPrimary = specialized.SingleOrDefault(binding =>
                binding.Name == primarySelector);
            if (specializedPrimary is not null && specializedPrimary.FamilyId != familyId)
                throw Bad($"invalid Host primary binding {roleType}");
            hostRoles.Add(new(roleType, stableRoleKey, familyId, bindingRole,
                primarySelector,
                providerRole ? 0 : primarySelector == "SELECTED_DRIVER" ? null :
                    specializedPrimary?.BindingId ?? checked(familyBase + familyId),
                selected?.BindingId,
                connectionRecord, parentRoleType));
        }
        if (hostRoles.Count == 0 || hostRoles.Any(role =>
            role.ParentRoleType is string parent && !roleTypes.Contains(parent)))
            throw Bad("incomplete Host role discriminator catalog");
        uint ResolveBinding(string selector, uint familyId, uint primaryBindingId)
        {
            if (selector == "PRIMARY") return primaryBindingId;
            if (selector == "FAMILY_BASE") return checked(familyBase + familyId);
            var selected = specialized.SingleOrDefault(binding => binding.Name == selector);
            if (selected is null || selected.FamilyId != familyId)
                throw Bad($"invalid compiled interface binding selector {selector}");
            return selected.BindingId;
        }
        uint ResolveConstant(JsonElement item, string field, string prefix)
        {
            var symbol = CIdentifier(Text(item, field));
            if (!symbol.StartsWith(prefix, StringComparison.Ordinal) ||
                !sourceConstants.TryGetValue(symbol, out var value) || value == 0)
                throw Bad($"invalid compiled interface constant {symbol}");
            return value;
        }
        var compiledTemplates = new List<CompiledInterfaceTemplateDefinition>();
        var templateKeys = new HashSet<(uint ModuleId, uint BindingId, uint FamilyId, uint Role)>();
        var bindingOwners = new HashSet<(uint FamilyId, uint BindingId)>();
        foreach (var item in root.GetProperty("compiledInterfaceTemplates").EnumerateArray())
        {
            var moduleId = ResolveConstant(item, "moduleConstant", "OS_MODULE_");
            var familyId = ResolveConstant(item, "familyConstant", "OS_FAMILY_");
            var role = ResolveConstant(item, "roleConstant", "OS_DEVICE_ROLE_");
            var primarySelector = CIdentifier(Text(item, "primaryBindingSelector"));
            if (primarySelector == "PRIMARY")
                throw Bad("primary interface binding cannot be relative");
            var bindingId = ResolveBinding(primarySelector, familyId, 0);
            if (role != sourceConstants["OS_DEVICE_ROLE_PRIMARY"] ||
                !templateKeys.Add((moduleId, bindingId, familyId, role)) ||
                !bindingOwners.Add((familyId, bindingId)))
                throw Bad($"duplicate or invalid compiled interface template {bindingId}");
            var entries = new List<CompiledInterfaceEntryDefinition>();
            var seenInterfaces = new HashSet<string>(StringComparer.Ordinal);
            foreach (var declaration in item.GetProperty("interfaces").EnumerateArray())
            {
                var symbol = CIdentifier(Text(declaration, "interfaceSymbol"));
                var identity = interfaces.SingleOrDefault(candidate =>
                    "OS_INTERFACE_" + candidate.Name == symbol);
                var interfaceMajor = checked((ushort)declaration.GetProperty("interfaceMajor").GetUInt32());
                var interfaceMinor = checked((ushort)declaration.GetProperty("interfaceMinor").GetUInt32());
                if (identity is null || !seenInterfaces.Add(Convert.ToHexString(identity.Bytes)) ||
                    interfaceMajor != 1 || interfaceMinor != 0)
                    throw Bad($"invalid compiled interface identity/version {symbol}");
                var profileValue = declaration.GetProperty("profile");
                uint profileBindingId = 0, profileRole = 0;
                SourceKey? profileRoot = null;
                if (profileValue.ValueKind != JsonValueKind.Null)
                {
                    var selector = CIdentifier(Text(profileValue, "bindingSelector"));
                    profileBindingId = ResolveBinding(selector, familyId, bindingId);
                    profileRole = ResolveConstant(profileValue, "roleConstant", "OS_DEVICE_ROLE_");
                    var rootSymbol = CIdentifier(Text(profileValue, "rootSymbol"));
                    var rootDeclaration = inputRecords.SingleOrDefault(record =>
                        record.Symbol == rootSymbol && record.InputKind == "ROOT");
                    if (profileRole != role || rootDeclaration?.RootInput is not { } rootInput ||
                        rootInput.BindingId != profileBindingId ||
                        rootInput.OptionKind != optionKinds["DEVICE_DEFAULT"] ||
                        rootInput.SchemaMajor != interfaceMajor ||
                        rootInput.SchemaMinor > interfaceMinor)
                        throw Bad($"invalid compiled interface profile {rootSymbol}");
                    profileRoot = rootDeclaration.Key;
                }
                var adapter = declaration.GetProperty("adapter");
                var adapterModuleId = ResolveConstant(adapter, "moduleConstant", "OS_MODULE_");
                var adapterBindingId = ResolveBinding(
                    CIdentifier(Text(adapter, "bindingSelector")), familyId, bindingId);
                if (adapterModuleId != moduleId || adapterBindingId != bindingId)
                    throw Bad($"invalid compiled interface adapter {symbol}");
                entries.Add(new(identity.Bytes, interfaceMajor, interfaceMinor,
                    familyId, bindingId, role, profileBindingId, profileRole,
                    profileRoot, adapterModuleId, adapterBindingId));
            }
            compiledTemplates.Add(new(moduleId, bindingId, familyId, role,
                entries.OrderBy(entry => Convert.ToHexString(entry.InterfaceId),
                    StringComparer.Ordinal).ToArray()));
        }
        if (compiledTemplates.Count != 3 || compiledTemplates.Sum(item => item.Entries.Count) != 2 ||
            compiledTemplates.Count(item => item.Entries.Count == 0) != 1)
            throw Bad("incomplete selected core interface templates");
        var spiFamily = sourceConstants["OS_FAMILY_SPI"];
        var uartFamily = sourceConstants["OS_FAMILY_UART"];
        var spiModule = sourceConstants["OS_MODULE_SPI"];
        var uartModule = sourceConstants["OS_MODULE_UART"];
        var spiTargetBinding = specialized.Single(item => item.Name == "SPI_TARGET").BindingId;
        if (!compiledTemplates.Any(item => item.ModuleId == spiModule &&
                item.PrimaryBindingId == familyBase + spiFamily &&
                item.Entries.Count == 0) ||
            !compiledTemplates.Any(item => item.ModuleId == spiModule &&
                item.PrimaryBindingId == spiTargetBinding &&
                item.Entries.Count == 1 &&
                item.Entries[0].InterfaceId.SequenceEqual(
                    interfaces.Single(identity => identity.Name == "SPI").Bytes)) ||
            !compiledTemplates.Any(item => item.ModuleId == uartModule &&
                item.PrimaryBindingId == familyBase + uartFamily &&
                item.Entries.Count == 1 &&
                item.Entries[0].InterfaceId.SequenceEqual(
                    interfaces.Single(identity => identity.Name == "UART").Bytes)))
            throw Bad("selected core interface template tuple differs");
        compiledTemplates = compiledTemplates.OrderBy(item => item.ModuleId)
            .ThenBy(item => item.PrimaryBindingId).ThenBy(item => item.PrimaryFamilyId)
            .ThenBy(item => item.PrimaryRole).ToList();
        var coreSliceLocalIds = new List<CoreSliceLocalIdDefinition>();
        var fixedKeys = new HashSet<(uint BindingId, SourceKey SourceKey)>();
        var fixedValues = new HashSet<(uint BindingId, uint LocalId)>();
        foreach (var item in root.GetProperty("coreSliceLocalIds").EnumerateArray())
        {
            var bindingId = item.GetProperty("bindingId").GetUInt32();
            var key = ReadSourceKey(item.GetProperty("sourceKey"), 0);
            var local = item.GetProperty("sliceRecordId").GetUInt32();
            if (bindingId == 0 || key.NamespaceBindingId != 0 ||
                !sourceRecordIds.Contains(key) || local is 0 or > 0x7fffffff ||
                !fixedKeys.Add((bindingId, key)) ||
                !fixedValues.Add((bindingId, local)))
                throw Bad($"invalid core slice local ID {bindingId}:{key}");
            coreSliceLocalIds.Add(new(bindingId, key, local));
        }
        foreach (var source in inputRecords.Where(item => item.InputKind == "ROOT"))
        {
            var meta = source.RootInput!;
            if (meta.BindingSelectorKind == "transport_family_local")
            {
                if (meta.LocalId != transportLocalId || source.Symbol != transportType ||
                    meta.OptionKind != 2)
                    throw Bad($"invalid transport root selector {source.Symbol}");
                continue;
            }
            var core = coreBindings.FirstOrDefault(item => item.Id == meta.BindingId);
            var special = specialized.FirstOrDefault(item => item.BindingId == meta.BindingId);
            if (core is not null && (core.OptionKind != meta.OptionKind ||
                    core.OptionsType != source.Symbol) ||
                special is not null && (special.OptionKind != meta.OptionKind ||
                    special.OptionsType != source.Symbol) ||
                core is null && special is null &&
                (meta.BindingId <= familyBase || meta.BindingId > familyBase + 27 ||
                 meta.OptionKind != 2))
                throw Bad($"root binding mismatch {source.Symbol}");
        }
        var capacityCatalog = new List<ProfileCapacityDefinition>();
        var capacityKeys = new HashSet<SourceKey>();
        var capacityTypes = new HashSet<string>(StringComparer.Ordinal);
        foreach (var entry in root.GetProperty("profileCapacityCatalog").EnumerateArray())
        {
            var key = ReadSourceKey(entry.GetProperty("sourceKey"), 0);
            var recordClass = Text(entry, "recordClass");
            var cType = CIdentifier(Text(entry, "cType"));
            var platformMetadata = key.NamespaceBindingId == 0 &&
                key.RecordId is 2118 or 2119;
            uint? familyId = platformMetadata ? null : entry.GetProperty("familyId").GetUInt32();
            uint? selectorBindingId = platformMetadata ? null : entry.GetProperty("selectorBindingId").GetUInt32();
            uint? selectorWireRole = platformMetadata ? null : entry.GetProperty("selectorWireRole").GetUInt32();
            var connectionRole = platformMetadata ? null : Text(entry, "hostConnectionRole");
            var variant = platformMetadata ? null : CIdentifier(Text(entry, "profileVariant"));
            if (key.NamespaceBindingId != 0 || key.RecordId is < 2100 or > 2124 ||
                sourceRecordIds.Contains(key) || !capacityKeys.Add(key) ||
                !capacityTypes.Add(cType) || recordClass != "profile_capacity" ||
                !cType.StartsWith("os_", StringComparison.Ordinal) ||
                platformMetadata && new[] { "familyId", "selectorBindingId",
                    "selectorWireRole", "hostConnectionRole", "profileVariant" }
                    .Any(name => entry.TryGetProperty(name, out _)) ||
                !platformMetadata && (interfaces.All(item => item.Id != familyId) ||
                selectorWireRole != sourceConstants["OS_DEVICE_ROLE_PRIMARY"] ||
                selectorBindingId != (variant == "SpiTarget" ?
                    specialized.Single(item => item.Name == "SPI_TARGET").BindingId :
                    checked(familyBase + familyId!.Value)) ||
                connectionRole is not ("NONE" or "SpiTarget") ||
                (connectionRole == "SpiTarget") != (variant == "SpiTarget")))
                throw Bad($"invalid profile capacity record {key}");
            var fields = new List<ProfileCapacityFieldDefinition>();
            var names = new HashSet<string>(StringComparer.Ordinal);
            var paths = new HashSet<string>(StringComparer.Ordinal);
            foreach (var field in entry.GetProperty("fields").EnumerateArray())
            {
                var fieldId = field.GetProperty("fieldId").GetUInt32();
                var cName = CIdentifier(Text(field, "cName"));
                var list = platformMetadata &&
                    (key.RecordId == 2118 && fieldId == 4 ||
                     key.RecordId == 2119 && fieldId == 5);
                var fieldType = list ? null : CIdentifier(Text(field, "cType"));
                var valueKind = field.TryGetProperty("valueKind", out var kindEntry) ?
                    kindEntry.GetString() ?? "" : fieldId == 1 ? "RECORD" : "UNSIGNED";
                SourceKey? elementRef = field.TryGetProperty("elementRecordRef", out var elementEntry) ?
                    ReadSourceKey(elementEntry, 0) : null;
                var hostType = Text(field, "hostType");
                var unit = Text(field, "unit");
                var zeroRule = Text(field, "zeroRule");
                var classification = Text(field, "classification");
                var pathValue = field.TryGetProperty("profilePath", out var pathEntry) &&
                    pathEntry.ValueKind != JsonValueKind.Null ? pathEntry.GetString() : null;
                var pools = field.GetProperty("poolIds").EnumerateArray()
                    .Select(item => item.GetString() ?? "").ToArray();
                var emission = field.TryGetProperty("emissionConstant", out var emissionValue) &&
                    emissionValue.ValueKind != JsonValueKind.Null ?
                    CIdentifier(emissionValue.GetString() ?? "") : null;
                if (fieldId != fields.Count + 1 || !names.Add(cName) ||
                    classification != "profile_capacity" ||
                    fieldId == 1 && (cName != "abi" || fieldType != "os_abi_header" ||
                        pathValue is not null) ||
                    !list && (valueKind != (fieldId == 1 ? "RECORD" : "UNSIGNED") ||
                        elementRef is not null) ||
                    list && (valueKind != "LIST" ||
                        field.TryGetProperty("cType", out _) ||
                        elementRef != new SourceKey(0, key.RecordId == 2118 ? 2119u : 10u)) ||
                    fieldId != 1 && (!list && (fieldType is not ("uint32_t" or "uint64_t") ||
                        hostType != (fieldType == "uint64_t" ? "ulong" : "uint") ||
                        valueKind != "UNSIGNED") ||
                        pathValue is null || !paths.Add(pathValue)) ||
                    unit is not ("none" or "count" or "bytes" or "ns" or "bool" or "scheduler_priority") ||
                    zeroRule is not ("derived" or "derived_alias" or "optional_zero" or
                        "positive_when_selected" or "positive_when_rx" or
                        "positive_when_tx" or "positive_when_data" or
                        "positive_when_rw" or "positive_when_present" or
                        "positive_when_stream" or "positive_when_netdev" or
                        "nonnegative") ||
                    pools.Any(pool => !Regex.IsMatch(pool,
                        "^[a-z][a-z0-9_]*(?:[.][a-z][a-z0-9_]*)+$")) ||
                    pools.Distinct(StringComparer.Ordinal).Count() != pools.Length)
                    throw Bad($"invalid profile capacity field {key}:{fieldId}");
                if (emission is not null &&
                    !emission.StartsWith("OS_CFG_", StringComparison.Ordinal))
                    throw Bad($"invalid capacity emission {key}:{fieldId}");
                fields.Add(new(new(key, fieldId), cName, fieldType,
                    hostType, unit, pathValue, zeroRule, pools, emission,
                    valueKind, elementRef));
            }
            if (fields.Count < 2)
                throw Bad($"empty profile capacity fields {key}");
            capacityCatalog.Add(new(key, cType, familyId,
                selectorBindingId, selectorWireRole, connectionRole,
                variant, fields));
        }
        if (capacityCatalog.Count != 25)
            throw Bad("incomplete formal profile capacity catalog");
        foreach (var record in capacityCatalog.Where(item => item.IsPlatformMetadata))
        {
            var pool = record.Key.RecordId == 2118;
            var expectedNames = pool ? new[] { "abi", "pool_bytes", "max_mappings", "pool_classes" } :
                new[] { "abi", "block_bytes", "block_count", "placement_backing_id", "permitted_path_ids" };
            var expectedPaths = pool ? new string?[] { null, "Pools[0].PoolBytes", "Pools[0].MaxMappings", "Pools[0].PoolClasses" } :
                new string?[] { null, "Pools[0].PoolClasses[j].BlockBytes", "Pools[0].PoolClasses[j].BlockCount",
                    "Pools[0].PoolClasses[j].PlacementBackingId", "Pools[0].PoolClasses[j].PermittedPathIds" };
            if (record.CType != (pool ? "os_pool_capacity" : "os_pool_class_capacity") ||
                !record.Fields.Select(field => field.CName).SequenceEqual(expectedNames) ||
                !record.Fields.Select(field => field.ProfilePath).SequenceEqual(expectedPaths) ||
                record.Fields[1].CType != (pool ? "uint64_t" : "uint32_t") ||
                record.Fields[0].HostType != "OsAbiHeader" ||
                record.Fields[0].ZeroRule != "derived" ||
                record.Fields[^1].HostType != (pool ?
                    "IReadOnlyList<PoolClassInput>" : "IReadOnlyList<uint>") ||
                record.Fields.Skip(2).Where(field => field.ValueKind != "LIST")
                    .Any(field => field.CType != "uint32_t") ||
                record.Fields.Where(field => field.ValueKind == "LIST").Any(field =>
                    field.ElementRecordRef is not SourceKey child ||
                    !capacityKeys.Contains(child) && !primitiveKeys.Contains(child)))
                throw Bad($"invalid platform profile metadata {record.Key}");
        }
        var profileFields = new List<ProductProfileCoreFieldDefinition>();
        var profileNames = new HashSet<string>(StringComparer.Ordinal);
        var profileConstants = new HashSet<string>(StringComparer.Ordinal);
        foreach (var entry in root.GetProperty("productProfileCoreFields").EnumerateArray())
        {
            var profilePath = Text(entry, "path");
            var name = CIdentifier(Text(entry, "name"));
            var jsonType = Text(entry, "jsonType");
            var unit = Text(entry, "unit");
            var constant = CIdentifier(Text(entry, "constant"));
            var required = entry.GetProperty("required").GetBoolean();
            var placement = Text(entry, "placement");
            var validation = Text(entry, "validation");
            var consumer = Text(entry, "consumer");
            var owner = Text(entry, "owner");
            if (profilePath != "Core." + name || !profileNames.Add(name) ||
                !profileConstants.Add(constant) ||
                !constant.StartsWith("OS_CFG_CORE_", StringComparison.Ordinal) ||
                jsonType is not ("u32" or "u64_decimal_string") ||
                unit is not ("bytes" or "scheduler_priority" or "count" or "ns") ||
                placement != "internal" || !required ||
                validation is not ("target_stack_min_align" or "target_sched_range" or
                    "positive" or "finite_positive") ||
                consumer is not ("typed-dispatch" or "typed-engine") ||
                owner != "tooling/01-host-platform-config-compiler.md#15")
                throw Bad($"invalid Core profile field {name}");
            profileFields.Add(new(profilePath, name, jsonType, unit, constant,
                required, placement, validation, consumer, owner));
        }
        if (profileNames.Count != 6 ||
            !profileNames.SetEquals(new[] { "DispatcherStackBytes", "DispatcherPriority",
                "EngineStackBytes", "EnginePriority", "EngineStepsPerRound", "EngineTimeNs" }))
            throw Bad("incomplete D1 Core profile fields");
        return new(major, minor, Text(root, "owner"), opaqueTypes, aliases.ToList(), records, constants, interfaces, functions, primitives, headers, hostEnums, bindingCatalog, optionKinds, resourceKindBindings, claimRoles, hostRoles, compiledTemplates, coreSliceLocalIds, targetFactRoles, capacityCatalog, profileFields);
    }

    private static (uint Width, uint Align) Extent(string type, Dictionary<string, string> aliases,
        Dictionary<string, RecordDefinition> records)
    {
        var bracket = type.IndexOf('[');
        if (bracket >= 0)
        {
            if (!type.EndsWith(']') || !uint.TryParse(type.AsSpan(bracket + 1, type.Length - bracket - 2), out var count) || count == 0)
                throw Bad($"invalid fixed array {type}");
            var element = Extent(type[..bracket], aliases, records);
            return (checked(element.Width * count), element.Align);
        }
        if (aliases.TryGetValue(type, out var scalar)) type = scalar;
        if (Primitives.TryGetValue(type, out var primitive)) return primitive;
        if (records.TryGetValue(type, out var record)) return (record.Size, record.Alignment);
        throw Bad($"unsupported type {type}");
    }

    private static bool ValidAlign(uint alignment) => alignment is 1 or 2 or 4 or 8;
    private static string CIdentifier(string value)
    {
        if (value.Length == 0 || !(value[0] is >= 'A' and <= 'Z' or >= 'a' and <= 'z' or '_') ||
            value.Skip(1).Any(ch => !(ch is >= 'A' and <= 'Z' or >= 'a' and <= 'z' or >= '0' and <= '9' or '_')) ||
            Keywords.Contains(value) || value.StartsWith("__", StringComparison.Ordinal) ||
            value.Length > 1 && value[0] == '_' && char.IsUpper(value[1]))
            throw Bad($"invalid C identifier {value}");
        return value;
    }
    private static string Text(JsonElement item, string property) =>
        item.GetProperty(property).GetString() is { Length: > 0 } value ? value :
        throw Bad($"missing {property}");
    private static SourceKey ReadSourceKey(JsonElement source, uint defaultNamespace)
    {
        var namespaceId = source.TryGetProperty("namespaceBindingId", out var nsValue) ?
            nsValue.GetUInt32() : defaultNamespace;
        var key = new SourceKey(namespaceId, source.GetProperty("recordId").GetUInt32());
        if (!key.IsValid) throw Bad($"invalid source key {key}");
        return key;
    }
    private static InvalidDataException Bad(string message) => new($"OSCFG_SCHEMA_VERSION: {message}");
}
