using System.Diagnostics.CodeAnalysis;
using System.Globalization;

namespace CSConfig.Hardware;

public static class CValueValidation
{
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

    public static bool TryValidateIntRange(ulong value, CIntKind kind, [NotNullWhen(false)] out string? error)
    {
        error = kind switch
        {
            CIntKind.U8 when value > byte.MaxValue =>
                string.Create(CultureInfo.InvariantCulture, $"CInt value {value} exceeds U8 range [0, {byte.MaxValue}]."),
            CIntKind.U16 when value > ushort.MaxValue =>
                string.Create(CultureInfo.InvariantCulture, $"CInt value {value} exceeds U16 range [0, {ushort.MaxValue}]."),
            CIntKind.U32 when value > uint.MaxValue =>
                string.Create(CultureInfo.InvariantCulture, $"CInt value {value} exceeds U32 range [0, {uint.MaxValue}]."),
            CIntKind.Hex32 when value > uint.MaxValue =>
                string.Create(CultureInfo.InvariantCulture, $"CInt value 0x{value:x} exceeds Hex32 range."),
            CIntKind.I8 when unchecked((long)value) is < sbyte.MinValue or > sbyte.MaxValue =>
                string.Create(CultureInfo.InvariantCulture, $"CInt value {unchecked((long)value)} exceeds I8 range [{sbyte.MinValue}, {sbyte.MaxValue}]."),
            CIntKind.I16 when unchecked((long)value) is < short.MinValue or > short.MaxValue =>
                string.Create(CultureInfo.InvariantCulture, $"CInt value {unchecked((long)value)} exceeds I16 range [{short.MinValue}, {short.MaxValue}]."),
            CIntKind.I32 when unchecked((long)value) is < int.MinValue or > int.MaxValue =>
                string.Create(CultureInfo.InvariantCulture, $"CInt value {unchecked((long)value)} exceeds I32 range [{int.MinValue}, {int.MaxValue}]."),
            CIntKind.U8 or CIntKind.U16 or CIntKind.U32 or CIntKind.Hex32
                or CIntKind.I8 or CIntKind.I16 or CIntKind.I32
                or CIntKind.U64 or CIntKind.I64 or CIntKind.Size
                or CIntKind.UIntPtr or CIntKind.Hex64 => null,
            _ => string.Create(CultureInfo.InvariantCulture, $"Unsupported CIntKind '{kind}'.")
        };
        return error is null;
    }

    public static CIntKind NormalizeIntKind(CIntKind kind) => kind switch
    {
        CIntKind.Hex32 => CIntKind.U32,
        CIntKind.Hex64 => CIntKind.U64,
        _ => kind
    };
}
