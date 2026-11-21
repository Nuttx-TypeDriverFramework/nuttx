using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig.Compiler;

internal sealed record ProjectedRecord(CanonicalRecordProjection Projection,
    IReadOnlyDictionary<uint, object?> Values);

internal sealed class CanonicalProjector
{
    private readonly IReadOnlyDictionary<SourceKey, CanonicalRecordProjection> projections;
    private readonly SelectedPackageHost? selectedPackage;

    internal CanonicalProjector(SourceCatalog catalog)
    {
        projections = catalog.CanonicalDefaults.ToDictionary(record => record.SourceKey);
        selectedPackage = catalog.SelectedPackage;
    }

    internal ProjectedRecord Project(IConfigRecord record)
    {
        if (record is not IConfigRecordIdentity identity ||
            record is not IConfigRecordValues visitor ||
            !(record is SelectedPackageOptionRecord &&
                identity.SourceKey == selectedPackage?.Root ||
              GeneratedRecordCatalog.TryGet(record.GetType(), out var registeredKey) &&
                registeredKey == identity.SourceKey) ||
            !projections.TryGetValue(identity.SourceKey, out var projection))
            throw new InvalidDataException("OSCFG_SCHEMA_VERSION: unregistered input record");

        var fields = projection.Fields.ToDictionary(field => field.SourceFieldKey.FieldId);
        var values = new Dictionary<uint, object?>();
        visitor.VisitValues((fieldId, value) =>
        {
            if (!fields.ContainsKey(fieldId) || !values.TryAdd(fieldId, value))
                throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: unknown or duplicate source field {identity.SourceKey}:{fieldId}");
        });
        foreach (var field in projection.Fields.Where(item =>
                     item.PresenceFieldId != 0))
        {
            var present = values.TryGetValue(field.SourceFieldKey.FieldId,
                out var value) && value is not null;
            var presence = fields[field.PresenceFieldId];
            if (presence.ValueKind != "BOOL" ||
                field.PresentValue != 1 ||
                field.AbsentEncoding != "ALL_ZERO")
                throw new InvalidDataException(
                    $"OSCFG_SCHEMA_VERSION: unsupported optional record presence {field.SourceFieldKey}");
            values[field.PresenceFieldId] = present;
        }
        foreach (var field in projection.Fields)
        {
            if (field.Required && (!values.TryGetValue(field.SourceFieldKey.FieldId, out var value) || value is null))
                throw new InvalidDataException($"OSCFG_REFERENCE: missing required {identity.SourceKey}:{field.SourceFieldKey.FieldId}");
        }
        return new(projection, values);
    }
}
