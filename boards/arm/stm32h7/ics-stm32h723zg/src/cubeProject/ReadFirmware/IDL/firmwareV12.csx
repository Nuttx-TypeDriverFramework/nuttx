using System;
using EmbedXrpcIdlParser;



[FileName("firmwareV12.csx")]

public struct ByteArray16
{
    uint Len;
    [MaxCount(IsFixed = true, MaxCount = 16, LenFieldName = "Len")]
    byte[] Content;
}
[FileName("firmwareV12.csx")]

public struct ByteArray32
{
    uint Len;
    [MaxCount(IsFixed = true, MaxCount = 32, LenFieldName = "Len")]
    byte[] Content;
}
[FileName("firmwareV12.csx")]

public struct ByteArray64
{
    uint Len;
    [MaxCount(IsFixed = true, MaxCount = 64, LenFieldName = "Len")]
    byte[] Content;
}


[FileName("firmwareV12.csx")]
public struct ByteArray128
{
    uint Len;
    [MaxCount(IsFixed = true, MaxCount = 128, LenFieldName = "Len")]
    byte[] Content;
}

[FileName("firmwareV12.csx")]
public struct ByteArray256
{
    uint Len;
    [MaxCount(IsFixed = true, MaxCount = 256, LenFieldName = "Len")]
    byte[] Content;
}

[FileName("firmwareV12.csx")]
public struct ByteArray512
{
    uint Len;
    [MaxCount(IsFixed = true, MaxCount = 512, LenFieldName = "Len")]
    byte[] Content;
}

[FileName("firmwareV12.csx")]
public struct ByteArray1024
{
    uint Len;
    [MaxCount(IsFixed = true, MaxCount = 1024, LenFieldName = "Len")]
    byte[] Content;
}


[FileName("firmwareV12.csx")]

struct RomMetaSectionInfo2_t
{
    uint StartAddress;
    uint Length;
    [NoSerialization]
    byte[] Bins;
}



[FileName("firmwareV12.csx")]

struct RomMetaFirmwareInfo_t
{
    uint MagicNumber;
    uint TableLength;
    uint TableCrc;
    uint EntryPointOffset;//相对于原始的BIN来说的
    uint TransferEncryptionAlgorithmType;//如果加密APP（说明不为none）则使用SymmetricKey 比如 aes128 cbc 现阶段先不用~
    /// <summary>
    /// 该字段不参与序列化和反序列化,仅仅作为编程语言的内部使用
    /// 比如当SymmetricAlgorithmKey字段被解密时，可以IsDecryptionKey字段置为true
    /// 这样方便代码里后续使用，更多的场景在于在单片机那边可以用这个变量，
    /// </summary>
    [NoSerialization]
    bool IsDecryptionKey;

    ByteArray16 FirmwareName;
    /// <summary>
    /// 这个KEY已经被加密过了！ 需要Force+Default IV/Key=>正在解密固件的KEY
    /// </summary>
    ByteArray32 EncryptedAesKey;

    [NoSerialization]
    ByteArray32 RandomKey;

    ByteArray64 ManufacturerVersionString;

    uint SectionsCount;
    [MaxCount(IsFixed = true, MaxCount = 32, LenFieldName = "SectionsCount")]
    RomMetaSectionInfo2_t[] Sections;

    uint FirmwareCrc;
    ByteArray32 CMacData;

    uint HashAlgorithmType;
    ByteArray32 HashData;

    uint SignatureAlgorithmType;
    ByteArray512 SignatureData;
}

[FileName("firmwareV12.csx")]
[ConstValue]
struct AlgorithmType
{
    public const uint AlgorithmType_None = 0;
    public const uint AlgorithmType_Crc = 1;
    public const uint AlgorithmType_Aes128 = 2;
    public const uint AlgorithmType_Sha1 = 3;
    public const uint AlgorithmType_Sha256 = 4;
    public const uint AlgorithmType_Sha384 = 5;
    public const uint AlgorithmType_Sha512 = 6;
    public const uint AlgorithmType_Rsa_Pss = 7;
    public const uint AlgorithmType_Rsa_Pkcs1 = 8;

    public const uint AlgorithmType_Cbc=20;
    public const uint AlgorithmType_Ecb=21;
    public const uint AlgorithmType_Cmac=22;
}



[FileName("firmwareV12.csx")]
public class OptionProcess : IOptionProcess
{
    public GenerationOption Process()
    {
        GenerationOption option = new GenerationOption();
        option.OutPutFileName = "FirmwareV12";
        option.CSharpNameSpace = "David.Common.UpdateFileV12";
        return option;
    }
}