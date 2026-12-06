using System.Text;
using CSConfig.Hardware;

namespace CSConfig.NuttX;

internal static class CValueValidator
{
    private static readonly UTF8Encoding StrictUtf8 = new(encoderShouldEmitUTF8Identifier: false, throwOnInvalidBytes: true);

    public static void ValidateCValue(
        CValue? value,
        SourceRef source,
        string subjectLabel,
        IReadOnlySet<IDeviceNode>? validDevices,
        IReadOnlyDictionary<string, IProviderNode>? validProviders,
        IReadOnlySet<StorageRequest>? validStorage,
        Dictionary<string, (ulong Value, CIntKind Kind)>? numericIdents,
        ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(source);
        ArgumentNullException.ThrowIfNull(ctx);

        if (value is null)
        {
            ctx.Error(source, "OSCFG_CONFIG_MISSING", $"{subjectLabel} must not be null.");
            return;
        }

        switch (value)
        {
            case CInt i:
                if (!CValueValidation.TryValidateIntRange(i.Value, i.Kind, out string? intErr))
                    ctx.Error(source, "OSCFG_CONFIG_MISSING", $"{subjectLabel}: {intErr}");
                break;

            case CBool:
            case CNull:
                break;

            case CStr s:
                if (s.Value is null || s.Value.Contains('\0'))
                {
                    ctx.Error(source, "OSCFG_CONFIG_MISSING", $"{subjectLabel} contains null or embedded NUL string.");
                }
                else
                {
                    try { _ = StrictUtf8.GetBytes(s.Value); }
                    catch (EncoderFallbackException)
                    {
                        ctx.Error(source, "OSCFG_CONFIG_MISSING", $"{subjectLabel} contains invalid Unicode surrogate sequence.");
                    }
                }
                break;

            case CBytes bytes:
                if (!bytes.TryValidateBounds(out string? bytesErr))
                    ctx.Error(source, "OSCFG_VALUE_RANGE", $"{subjectLabel}: {bytesErr}");
                break;

            case CIdent id:
                if (!CValueValidation.IsValidIdentifier(id.Name))
                {
                    ctx.Error(source, "OSCFG_CONFIG_MISSING", $"{subjectLabel} has invalid C identifier '{id.Name}'.");
                }
                else if (id.NumericValue is ulong num)
                {
                    if (!CValueValidation.TryValidateIntRange(num, id.NumericKind, out string? identErr))
                        ctx.Error(source, "OSCFG_CONFIG_MISSING", $"{subjectLabel}: {identErr}");
                    if (numericIdents is not null)
                    {
                        if (numericIdents.TryGetValue(id.Name, out var existing))
                        {
                            if (existing.Value != num || existing.Kind != id.NumericKind)
                            {
                                ctx.Error(source, "OSCFG_CONFIG_MISSING",
                                    $"{subjectLabel}: conflicting numeric values for CIdent '{id.Name}' ({existing.Value}:{existing.Kind} vs {num}:{id.NumericKind}).");
                            }
                        }
                        else
                        {
                            numericIdents[id.Name] = (num, id.NumericKind);
                        }
                    }
                }
                break;

            case CRefNode rn:
                if (validDevices is not null && !validDevices.Contains(rn.Node))
                {
                    ctx.Error(source, "OSCFG_TOPOLOGY",
                        $"{subjectLabel}: CRefNode references unknown device '{rn.Node.Name}'.");
                }
                break;

            case CRefProvider rp:
                if (validProviders is not null &&
                    (!validProviders.TryGetValue(rp.Provider.Symbol, out var reg) || !ReferenceEquals(reg, rp.Provider)))
                {
                    ctx.Error(source, "OSCFG_TOPOLOGY",
                        $"{subjectLabel}: CRefProvider references unknown provider '{rp.Provider.Symbol}'.");
                }
                break;

            case CRefStorage rs:
                if (validStorage is not null && !validStorage.Contains(rs.Storage))
                {
                    ctx.Error(source, "OSCFG_TOPOLOGY",
                        $"{subjectLabel}: CRefStorage references undeclared storage '{rs.Storage.Name}'.");
                }
                break;

            case CStruct st:
                if (string.IsNullOrWhiteSpace(st.Type.Name) || st.Type.Name.IndexOfAny([';', '{', '}', '\r', '\n']) >= 0)
                {
                    ctx.Error(source, "OSCFG_CONFIG_MISSING",
                        $"{subjectLabel} has invalid C struct type name '{st.Type.Name}'.");
                }
                var seenFields = new HashSet<string>(StringComparer.Ordinal);
                foreach (var field in st.Fields)
                {
                    if (!CValueValidation.IsValidIdentifier(field.Name))
                    {
                        ctx.Error(source, "OSCFG_CONFIG_MISSING",
                            $"{subjectLabel}: invalid C field identifier '{field.Name}' in struct '{st.Type.Name}'.");
                    }
                    else if (!seenFields.Add(field.Name))
                    {
                        ctx.Error(source, "OSCFG_CONFIG_MISSING",
                            $"{subjectLabel}: duplicate C field '{field.Name}' in struct '{st.Type.Name}'.");
                    }
                    ValidateCValue(field.Value, source, $"{subjectLabel}.{field.Name}", validDevices, validProviders, validStorage, numericIdents, ctx);
                }
                break;

            case CArray arr:
                if (arr.Items.Count == 0 && !SchemaExtractor.TryInferScalarArrayElement(arr.Element.Name, out _, out _))
                {
                    ctx.Error(source, "OSCFG_CONFIG_MISSING",
                        $"{subjectLabel}: empty CArray for element '{arr.Element.Name}' is forbidden in ISO C11.");
                }
                for (int i = 0; i < arr.Items.Count; i++)
                    ValidateCValue(arr.Items[i], source, $"{subjectLabel}[{i}]", validDevices, validProviders, validStorage, numericIdents, ctx);
                break;

            default:
                ctx.Error(source, "OSCFG_CONFIG_MISSING",
                    $"{subjectLabel}: unsupported CValue subtype '{value.GetType().Name}'.");
                break;
        }
    }
}
