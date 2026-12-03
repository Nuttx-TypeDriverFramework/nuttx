using System.Globalization;
using System.Text;
using CSConfig.Hardware;

namespace CSConfig.Codegen;

public sealed class CValueEmitContext
{
    public Func<IDeviceNode, string>? ResolveNodeRef { get; init; }
    public Func<IProviderNode, string>? ResolveProviderRef { get; init; }
    public Func<StorageRequest, string>? ResolveStorageRef { get; init; }
    public Func<CBytes, string>? ResolveBytesRef { get; init; }
}

public static class CValueEmitter
{
    private static readonly UTF8Encoding StrictUtf8 = new(encoderShouldEmitUTF8Identifier: false, throwOnInvalidBytes: true);

    public static string EmitInitializer(CValue value, CValueEmitContext? context = null, int indentLevel = 0)
    {
        ArgumentNullException.ThrowIfNull(value);
        if (indentLevel < 0)
            throw new ArgumentOutOfRangeException(nameof(indentLevel), "Indent level must be non-negative.");

        return value switch
        {
            CInt integer => FormatInt(integer),
            CBool boolean => boolean.Value ? "true" : "false",
            CStr str => EscapeStringLiteral(str.Value),
            CBytes bytes => EmitBytes(bytes, context),
            CIdent ident => FormatIdent(ident),
            CNull => "NULL",
            CRefNode nodeRef => ResolveRef(context?.ResolveNodeRef, nodeRef.Node, "CRefNode"),
            CRefProvider providerRef => ResolveRef(context?.ResolveProviderRef, providerRef.Provider, "CRefProvider"),
            CRefStorage storageRef => ResolveRef(context?.ResolveStorageRef, storageRef.Storage, "CRefStorage"),
            CStruct structVal => EmitStruct(structVal, context, indentLevel),
            CArray arrayVal => EmitArray(arrayVal, context, indentLevel),
            _ => throw new InvalidDataException($"Unsupported CValue subtype '{value.GetType().Name}'.")
        };
    }

    public static string EscapeStringLiteral(string value)
    {
        ArgumentNullException.ThrowIfNull(value);

        byte[] utf8;
        try
        {
            utf8 = StrictUtf8.GetBytes(value);
        }
        catch (EncoderFallbackException ex)
        {
            throw new InvalidDataException("String literal contains invalid Unicode surrogate sequence.", ex);
        }

        var sb = new StringBuilder(utf8.Length + 2);
        sb.Append('"');
        foreach (byte b in utf8)
        {
            switch (b)
            {
                case (byte)'"':
                    sb.Append("\\\"");
                    break;
                case (byte)'\\':
                    sb.Append("\\\\");
                    break;
                case (byte)'?':
                    sb.Append("\\?");
                    break;
                case (byte)'\n':
                    sb.Append("\\n");
                    break;
                case (byte)'\r':
                    sb.Append("\\r");
                    break;
                case (byte)'\t':
                    sb.Append("\\t");
                    break;
                case >= 0x20 and <= 0x7E:
                    sb.Append((char)b);
                    break;
                default:
                    sb.Append('\\');
                    sb.Append((char)('0' + ((b >> 6) & 7)));
                    sb.Append((char)('0' + ((b >> 3) & 7)));
                    sb.Append((char)('0' + (b & 7)));
                    break;
            }
        }
        sb.Append('"');
        return sb.ToString();
    }

    public static bool IsValidIdentifier(string? identifier)
    {
        if (string.IsNullOrEmpty(identifier))
            return false;
        if (!(char.IsAsciiLetter(identifier[0]) || identifier[0] == '_'))
            return false;
        for (int i = 1; i < identifier.Length; i++)
        {
            if (!(char.IsAsciiLetterOrDigit(identifier[i]) || identifier[i] == '_'))
                return false;
        }
        return true;
    }

    private static string FormatInt(CInt integer)
    {
        ulong val = integer.Value;
        switch (integer.Kind)
        {
            case CIntKind.U8:
                if (val > byte.MaxValue)
                    throw new InvalidDataException($"CInt value {val} exceeds U8 range [0, {byte.MaxValue}].");
                return val.ToString(CultureInfo.InvariantCulture) + "u";

            case CIntKind.U16:
                if (val > ushort.MaxValue)
                    throw new InvalidDataException($"CInt value {val} exceeds U16 range [0, {ushort.MaxValue}].");
                return val.ToString(CultureInfo.InvariantCulture) + "u";

            case CIntKind.U32:
                if (val > uint.MaxValue)
                    throw new InvalidDataException($"CInt value {val} exceeds U32 range [0, {uint.MaxValue}].");
                return val.ToString(CultureInfo.InvariantCulture) + "u";

            case CIntKind.U64:
                return val.ToString(CultureInfo.InvariantCulture) + "ULL";

            case CIntKind.Size:
                return val <= uint.MaxValue
                    ? val.ToString(CultureInfo.InvariantCulture) + "u"
                    : val.ToString(CultureInfo.InvariantCulture) + "ULL";

            case CIntKind.UIntPtr:
                return val <= uint.MaxValue
                    ? string.Create(CultureInfo.InvariantCulture, $"0x{val:x8}u")
                    : string.Create(CultureInfo.InvariantCulture, $"0x{val:x16}ULL");

            case CIntKind.Hex32:
                if (val > uint.MaxValue)
                    throw new InvalidDataException($"CInt value 0x{val:x} exceeds Hex32 range.");
                return string.Create(CultureInfo.InvariantCulture, $"0x{val:x8}u");

            case CIntKind.Hex64:
                return string.Create(CultureInfo.InvariantCulture, $"0x{val:x16}ULL");

            case CIntKind.I8:
            {
                long s = unchecked((long)val);
                if (s < sbyte.MinValue || s > sbyte.MaxValue)
                    throw new InvalidDataException($"CInt value {s} exceeds I8 range [{sbyte.MinValue}, {sbyte.MaxValue}].");
                return s.ToString(CultureInfo.InvariantCulture);
            }

            case CIntKind.I16:
            {
                long s = unchecked((long)val);
                if (s < short.MinValue || s > short.MaxValue)
                    throw new InvalidDataException($"CInt value {s} exceeds I16 range [{short.MinValue}, {short.MaxValue}].");
                return s.ToString(CultureInfo.InvariantCulture);
            }

            case CIntKind.I32:
            {
                long s = unchecked((long)val);
                if (s < int.MinValue || s > int.MaxValue)
                    throw new InvalidDataException($"CInt value {s} exceeds I32 range [{int.MinValue}, {int.MaxValue}].");
                return s == int.MinValue
                    ? "(-2147483647 - 1)"
                    : s.ToString(CultureInfo.InvariantCulture);
            }

            case CIntKind.I64:
            {
                long s = unchecked((long)val);
                return s == long.MinValue
                    ? "(-9223372036854775807LL - 1LL)"
                    : s.ToString(CultureInfo.InvariantCulture) + "LL";
            }

            default:
                throw new InvalidDataException($"Unsupported CIntKind '{integer.Kind}'.");
        }
    }

    public static string EmitStaticByteArray(string symbol, CBytes bytes)
    {
        ArgumentNullException.ThrowIfNull(bytes);
        if (!IsValidIdentifier(symbol))
            throw new InvalidDataException($"Invalid C symbol identifier '{symbol}'.");
        bytes.ValidateBounds($"symbol '{symbol}'");
        if (bytes.Data.Length == 0)
            throw new InvalidDataException($"Empty CBytes static array for symbol '{symbol}' is forbidden in ISO C11.");

        var sb = new StringBuilder();
        sb.Append($"static const uint8_t {symbol}[{bytes.Data.Length}u] =\n{{\n");
        for (int i = 0; i < bytes.Data.Length; i += 12)
        {
            sb.Append("  ");
            int end = Math.Min(bytes.Data.Length, i + 12);
            for (int j = i; j < end; j++)
            {
                sb.Append($"0x{bytes.Data[j]:x2}u");
                if (j + 1 < bytes.Data.Length)
                    sb.Append(", ");
            }
            sb.Append('\n');
        }
        sb.Append("};");
        return sb.ToString();
    }

    private static string EmitBytes(CBytes bytes, CValueEmitContext? context)
    {
        bytes.ValidateBounds();
        if (bytes.Data.Length == 0)
            return "{ .data = 0, .len = 0u }";

        if (context?.ResolveBytesRef is { } resolver)
        {
            string sym = ResolveRef(resolver, bytes, "CBytes");
            return string.Create(CultureInfo.InvariantCulture, $"{{ .data = {sym}, .len = {(uint)bytes.Data.Length}u }}");
        }

        var sb = new StringBuilder();
        sb.Append("{ .data = (const uint8_t[]){ ");
        for (int i = 0; i < bytes.Data.Length; i++)
        {
            if (i > 0)
                sb.Append(", ");
            sb.Append($"0x{bytes.Data[i]:x2}u");
        }
        sb.Append(string.Create(CultureInfo.InvariantCulture, $" }}, .len = {(uint)bytes.Data.Length}u }}"));
        return sb.ToString();
    }

    private static string FormatIdent(CIdent ident)
    {
        if (!IsValidIdentifier(ident.Name))
            throw new InvalidDataException($"Invalid C identifier '{ident.Name}'.");
        return ident.Name;
    }

    private static string ResolveRef<T>(Func<T, string>? resolver, T target, string kindName)
    {
        if (resolver is null)
            throw new InvalidOperationException($"No resolver callback configured for {kindName}.");
        string result = resolver(target);
        if (string.IsNullOrWhiteSpace(result))
            throw new InvalidDataException($"Resolver for {kindName} returned an empty C expression.");
        return result.Trim();
    }

    private static string EmitStruct(CStruct structVal, CValueEmitContext? context, int indentLevel)
    {
        if (string.IsNullOrWhiteSpace(structVal.Type.Name) ||
            structVal.Type.Name.IndexOfAny([';', '{', '}', '\r', '\n']) >= 0)
        {
            throw new InvalidDataException($"Invalid C struct type name '{structVal.Type.Name}'.");
        }

        if (structVal.Fields.Count == 0)
            return "{ 0 }";

        string outerIndent = new(' ', indentLevel * 2);
        string innerIndent = new(' ', (indentLevel + 1) * 2);
        var seen = new HashSet<string>(StringComparer.Ordinal);
        var sb = new StringBuilder();
        sb.Append("{\n");

        for (int i = 0; i < structVal.Fields.Count; i++)
        {
            CField field = structVal.Fields[i];
            if (!IsValidIdentifier(field.Name))
                throw new InvalidDataException($"Invalid C field identifier '{field.Name}' in struct '{structVal.Type.Name}'.");
            if (!seen.Add(field.Name))
                throw new InvalidDataException($"Duplicate C field '{field.Name}' in struct '{structVal.Type.Name}'.");

            string fieldVal = EmitInitializer(field.Value, context, indentLevel + 1);
            sb.Append(innerIndent);
            sb.Append('.');
            sb.Append(field.Name);
            sb.Append(" = ");
            sb.Append(fieldVal);
            if (i + 1 < structVal.Fields.Count)
                sb.Append(',');
            sb.Append('\n');
        }

        sb.Append(outerIndent);
        sb.Append('}');
        return sb.ToString();
    }

    private static string EmitArray(CArray arrayVal, CValueEmitContext? context, int indentLevel)
    {
        if (arrayVal.Items.Count == 0)
            throw new InvalidDataException($"Empty CArray for element '{arrayVal.Element.Name}' is forbidden in ISO C11.");

        string outerIndent = new(' ', indentLevel * 2);
        string innerIndent = new(' ', (indentLevel + 1) * 2);
        var sb = new StringBuilder();
        sb.Append("{\n");

        for (int i = 0; i < arrayVal.Items.Count; i++)
        {
            string itemVal = EmitInitializer(arrayVal.Items[i], context, indentLevel + 1);
            sb.Append(innerIndent);
            sb.Append(itemVal);
            if (i + 1 < arrayVal.Items.Count)
                sb.Append(',');
            sb.Append('\n');
        }

        sb.Append(outerIndent);
        sb.Append('}');
        return sb.ToString();
    }
}
