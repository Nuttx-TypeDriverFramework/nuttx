using CSConfig.Codegen;
using CSConfig.Hardware;
using CSConfig.NuttX.Families;

namespace CSConfig.NuttX;

internal sealed class FirmwareEmitContext
{
    public required HardwareProfile Profile { get; init; }
    public required IPlatform Main { get; init; }
    public required IReadOnlyList<CObjectDecl> FirmwareObjects { get; init; }
    public required IReadOnlyDictionary<DriverRef, StructSchema?> DriverSchemas { get; init; }
    public required IReadOnlyDictionary<FamilyRef, StructSchema?> FamilySchemas { get; init; }
    public required IReadOnlyDictionary<string, StructSchema?> ProviderSchemas { get; init; }
    public required uint DeviceCapacity { get; init; }
    public required uint ResourceCapacity { get; init; }
    public required uint ConfigArenaBytes { get; init; }
    public required FirmwareStorageLayout StorageLayout { get; init; }
    public required IReadOnlyList<FirmwareAliasSpec> Aliases { get; init; }
    public required IReadOnlyList<DriverRef> SortedDrivers { get; init; }
    public required IReadOnlyList<FamilyRef> OrderedFamilies { get; init; }
    public required IReadOnlyList<IProviderNode> SortedProviders { get; init; }
    public required IReadOnlyList<MemoryWindow> OrderedMemoryWindows { get; init; }
    public required IReadOnlyDictionary<string, (ulong Value, CIntKind Kind)> MainNumericIdents { get; init; }
    public required IReadOnlyList<string> MainNumericIdentHeaders { get; init; }

    public static FirmwareEmitContext Create(HardwareProfile profile)
    {
        ArgumentNullException.ThrowIfNull(profile);
        var main = profile.MainPlatform;
        using var _ = FamilyDmaValidation.UsePlatformValidationScope(main.Chip, main.MemoryWindows);

        var rawObjects = main.Chip.BuildFirmwareObjects(main, main.Devices);
        var seenObjSymbols = new HashSet<string>(StringComparer.Ordinal);
        var validatedObjects = new List<CObjectDecl>(rawObjects.Count);
        foreach (var obj in rawObjects)
        {
            if (obj is null || obj.Value is null || !CValueValidation.IsValidIdentifier(obj.Symbol))
            {
                throw new InvalidDataException(
                    $"OSCFG_CONFIG_MISSING: Invalid firmware C object symbol '{obj?.Symbol ?? "<null>"}'.");
            }
            if (!seenObjSymbols.Add(obj.Symbol))
            {
                throw new InvalidDataException(
                    $"OSCFG_CONFIG_MISSING: Duplicate firmware C object symbol '{obj.Symbol}'.");
            }
            validatedObjects.Add(obj);
        }
        validatedObjects.Sort(static (a, b) => StringComparer.Ordinal.Compare(a.Symbol, b.Symbol));

        var driverSchemas = SchemaExtractor.BuildFirmwareDriverSchemas(main);
        var familySchemas = SchemaExtractor.BuildFirmwareFamilySchemas(main);
        var providerSchemas = SchemaExtractor.BuildFirmwareProviderSchemas(main);

        uint deviceCapacity = ArenaBudgetEstimator.ComputeFirmwareDeviceCapacity(main, profile.GetFamilyCapacity);
        uint resourceCapacity = ArenaBudgetEstimator.ComputeFirmwareResourceCapacity(main, deviceCapacity);
        uint configArenaBytes = ArenaBudgetEstimator.ComputeFirmwareConfigArenaBytes(
            main,
            deviceCapacity,
            resourceCapacity,
            profile.GetFamilyCapacity,
            driverSchemas,
            familySchemas,
            providerSchemas);

        var storageLayout = StorageLayoutBuilder.BuildFirmwareStorageLayout(main, profile.GetFamilyCapacity);
        var aliases = AliasCollector.CollectFirmwareAliases(main);

        var sortedDrivers = main.IncludedDrivers
            .OrderBy(d => d.Compatible, StringComparer.Ordinal)
            .ThenBy(d => d.Symbol, StringComparer.Ordinal)
            .ToArray();

        var orderedFamilies = main.IncludedFamilies
            .Where(fam => !NoneFamily.IsNoneFamily(fam))
            .OrderBy(fam => NuttXFamilyRegistry.GetInitOrder(fam.Name))
            .ThenBy(fam => fam.Name, StringComparer.Ordinal)
            .ToArray();

        var sortedProviders = main.Providers
            .OrderBy(p => p.Symbol, StringComparer.Ordinal)
            .ToArray();

        var orderedMemoryWindows = main.MemoryWindows
            .OrderBy(w => w.CpuBase)
            .ThenBy(w => w.DmaBase)
            .ThenBy(w => w.Size)
            .ThenBy(w => w.Name, StringComparer.Ordinal)
            .ToArray();

        var identIncludes = new IncludeCollector();
        var mainNumericIdents = ConstantAssertEmitter.CollectMainNumericIdents(main, validatedObjects, identIncludes);

        return new FirmwareEmitContext
        {
            Profile = profile,
            Main = main,
            FirmwareObjects = validatedObjects,
            DriverSchemas = driverSchemas,
            FamilySchemas = familySchemas,
            ProviderSchemas = providerSchemas,
            DeviceCapacity = deviceCapacity,
            ResourceCapacity = resourceCapacity,
            ConfigArenaBytes = configArenaBytes,
            StorageLayout = storageLayout,
            Aliases = aliases,
            SortedDrivers = sortedDrivers,
            OrderedFamilies = orderedFamilies,
            SortedProviders = sortedProviders,
            OrderedMemoryWindows = orderedMemoryWindows,
            MainNumericIdents = mainNumericIdents,
            MainNumericIdentHeaders = identIncludes.GetOrderedHeaders()
        };
    }
}
