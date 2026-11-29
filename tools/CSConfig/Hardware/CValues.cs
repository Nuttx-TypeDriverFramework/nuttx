namespace CSConfig.Hardware;

public sealed record CType(string Name, string Header);

public enum CIntKind
{
    U8,
    I8,
    U16,
    I16,
    U32,
    I32,
    U64,
    I64,
    Size,
    UIntPtr,
    Hex32,
    Hex64
}

public abstract record CValue
{
    private protected CValue() { }
}

public sealed record CInt(ulong Value, CIntKind Kind = CIntKind.U32) : CValue;
public sealed record CBool(bool Value) : CValue;
public sealed record CStr(string Value) : CValue;
public sealed record CIdent(string Name, string? Header = null, ulong? NumericValue = null, CIntKind NumericKind = CIntKind.U32) : CValue;
public sealed record CField(string Name, CValue Value);
public sealed record CStruct(CType Type, IReadOnlyList<CField> Fields) : CValue;
public sealed record CArray(CType Element, IReadOnlyList<CValue> Items) : CValue;

public sealed record CNull : CValue
{
    public static readonly CNull Value = new();
}

public sealed record CRefNode(IDeviceNode Node) : CValue;
public sealed record CRefProvider(IProviderNode Provider) : CValue;
public sealed record CRefStorage(StorageRequest Storage) : CValue;

public sealed record CObjectDecl(string Symbol, CStruct Value);
