using System;
using System.Reflection;
using System.Collections.Generic;
using EmbedXrpc;
using System.Threading.Tasks;
using UInt8 = System.Byte;
using Int8 = System.SByte;
// auto code gen ! DO NOT modify this file!
//C# Code Generater Version:5.1.2.0
namespace David.Common.UpdateFileV12
{
public class AlgorithmType
{
public const UInt32 AlgorithmType_None=0;
public const UInt32 AlgorithmType_Crc=1;
public const UInt32 AlgorithmType_Aes128=2;
public const UInt32 AlgorithmType_Sha1=3;
public const UInt32 AlgorithmType_Sha256=4;
public const UInt32 AlgorithmType_Sha384=5;
public const UInt32 AlgorithmType_Sha512=6;
public const UInt32 AlgorithmType_Rsa_Pss=7;
public const UInt32 AlgorithmType_Rsa_Pkcs1=8;
public const UInt32 AlgorithmType_Cbc=20;
public const UInt32 AlgorithmType_Ecb=21;
public const UInt32 AlgorithmType_Cmac=22;
}
public class ByteArray16:IEmbedXrpcSerialization
{
public const int ByteArray16_Len_FieldNumber=1;
[FieldNumber( 1) ] 
[ArrayLenFieldFlag( false ) ]
public UInt32 Len{get;set;}


public const int ByteArray16_Content_FieldNumber=2;
[ArrayProperty(LenFieldName = "Len")]
[FieldNumber( 2) ] 
public byte[] Content{get;set;}=new byte[0];


public void Serialize(SerializationManager sm)
{
byte[] bytes=null;
if(sm.Buf!=null) sm.SerializeField(Len,typeof(System.UInt32),4);
if(Len>(UInt32)(16)) throw new OverflowException();
for(UInt32 Content_index=0;Content_index<Len;Content_index++)
{
if(sm.Buf!=null) sm.SerializeField(Content[Content_index],typeof(System.Byte),1);
}
}

public void Deserialize(SerializationManager sm)
{
Len=(UInt32)sm.DeserializeField(typeof(System.UInt32),4);
if(Len>(UInt32)(16)) throw new OverflowException();
Content=new byte[Len];
for(UInt32 Content_index=0;Content_index<Len;Content_index++)
{
Content[Content_index]=(byte)sm.DeserializeField(typeof(System.Byte),1);
}
}

}
public class ByteArray32:IEmbedXrpcSerialization
{
public const int ByteArray32_Len_FieldNumber=1;
[FieldNumber( 1) ] 
[ArrayLenFieldFlag( false ) ]
public UInt32 Len{get;set;}


public const int ByteArray32_Content_FieldNumber=2;
[ArrayProperty(LenFieldName = "Len")]
[FieldNumber( 2) ] 
public byte[] Content{get;set;}=new byte[0];


public void Serialize(SerializationManager sm)
{
byte[] bytes=null;
if(sm.Buf!=null) sm.SerializeField(Len,typeof(System.UInt32),4);
if(Len>(UInt32)(32)) throw new OverflowException();
for(UInt32 Content_index=0;Content_index<Len;Content_index++)
{
if(sm.Buf!=null) sm.SerializeField(Content[Content_index],typeof(System.Byte),1);
}
}

public void Deserialize(SerializationManager sm)
{
Len=(UInt32)sm.DeserializeField(typeof(System.UInt32),4);
if(Len>(UInt32)(32)) throw new OverflowException();
Content=new byte[Len];
for(UInt32 Content_index=0;Content_index<Len;Content_index++)
{
Content[Content_index]=(byte)sm.DeserializeField(typeof(System.Byte),1);
}
}

}
public class ByteArray64:IEmbedXrpcSerialization
{
public const int ByteArray64_Len_FieldNumber=1;
[FieldNumber( 1) ] 
[ArrayLenFieldFlag( false ) ]
public UInt32 Len{get;set;}


public const int ByteArray64_Content_FieldNumber=2;
[ArrayProperty(LenFieldName = "Len")]
[FieldNumber( 2) ] 
public byte[] Content{get;set;}=new byte[0];


public void Serialize(SerializationManager sm)
{
byte[] bytes=null;
if(sm.Buf!=null) sm.SerializeField(Len,typeof(System.UInt32),4);
if(Len>(UInt32)(64)) throw new OverflowException();
for(UInt32 Content_index=0;Content_index<Len;Content_index++)
{
if(sm.Buf!=null) sm.SerializeField(Content[Content_index],typeof(System.Byte),1);
}
}

public void Deserialize(SerializationManager sm)
{
Len=(UInt32)sm.DeserializeField(typeof(System.UInt32),4);
if(Len>(UInt32)(64)) throw new OverflowException();
Content=new byte[Len];
for(UInt32 Content_index=0;Content_index<Len;Content_index++)
{
Content[Content_index]=(byte)sm.DeserializeField(typeof(System.Byte),1);
}
}

}
public class ByteArray128:IEmbedXrpcSerialization
{
public const int ByteArray128_Len_FieldNumber=1;
[FieldNumber( 1) ] 
[ArrayLenFieldFlag( false ) ]
public UInt32 Len{get;set;}


public const int ByteArray128_Content_FieldNumber=2;
[ArrayProperty(LenFieldName = "Len")]
[FieldNumber( 2) ] 
public byte[] Content{get;set;}=new byte[0];


public void Serialize(SerializationManager sm)
{
byte[] bytes=null;
if(sm.Buf!=null) sm.SerializeField(Len,typeof(System.UInt32),4);
if(Len>(UInt32)(128)) throw new OverflowException();
for(UInt32 Content_index=0;Content_index<Len;Content_index++)
{
if(sm.Buf!=null) sm.SerializeField(Content[Content_index],typeof(System.Byte),1);
}
}

public void Deserialize(SerializationManager sm)
{
Len=(UInt32)sm.DeserializeField(typeof(System.UInt32),4);
if(Len>(UInt32)(128)) throw new OverflowException();
Content=new byte[Len];
for(UInt32 Content_index=0;Content_index<Len;Content_index++)
{
Content[Content_index]=(byte)sm.DeserializeField(typeof(System.Byte),1);
}
}

}
public class ByteArray256:IEmbedXrpcSerialization
{
public const int ByteArray256_Len_FieldNumber=1;
[FieldNumber( 1) ] 
[ArrayLenFieldFlag( false ) ]
public UInt32 Len{get;set;}


public const int ByteArray256_Content_FieldNumber=2;
[ArrayProperty(LenFieldName = "Len")]
[FieldNumber( 2) ] 
public byte[] Content{get;set;}=new byte[0];


public void Serialize(SerializationManager sm)
{
byte[] bytes=null;
if(sm.Buf!=null) sm.SerializeField(Len,typeof(System.UInt32),4);
if(Len>(UInt32)(256)) throw new OverflowException();
for(UInt32 Content_index=0;Content_index<Len;Content_index++)
{
if(sm.Buf!=null) sm.SerializeField(Content[Content_index],typeof(System.Byte),1);
}
}

public void Deserialize(SerializationManager sm)
{
Len=(UInt32)sm.DeserializeField(typeof(System.UInt32),4);
if(Len>(UInt32)(256)) throw new OverflowException();
Content=new byte[Len];
for(UInt32 Content_index=0;Content_index<Len;Content_index++)
{
Content[Content_index]=(byte)sm.DeserializeField(typeof(System.Byte),1);
}
}

}
public class ByteArray512:IEmbedXrpcSerialization
{
public const int ByteArray512_Len_FieldNumber=1;
[FieldNumber( 1) ] 
[ArrayLenFieldFlag( false ) ]
public UInt32 Len{get;set;}


public const int ByteArray512_Content_FieldNumber=2;
[ArrayProperty(LenFieldName = "Len")]
[FieldNumber( 2) ] 
public byte[] Content{get;set;}=new byte[0];


public void Serialize(SerializationManager sm)
{
byte[] bytes=null;
if(sm.Buf!=null) sm.SerializeField(Len,typeof(System.UInt32),4);
if(Len>(UInt32)(512)) throw new OverflowException();
for(UInt32 Content_index=0;Content_index<Len;Content_index++)
{
if(sm.Buf!=null) sm.SerializeField(Content[Content_index],typeof(System.Byte),1);
}
}

public void Deserialize(SerializationManager sm)
{
Len=(UInt32)sm.DeserializeField(typeof(System.UInt32),4);
if(Len>(UInt32)(512)) throw new OverflowException();
Content=new byte[Len];
for(UInt32 Content_index=0;Content_index<Len;Content_index++)
{
Content[Content_index]=(byte)sm.DeserializeField(typeof(System.Byte),1);
}
}

}
public class ByteArray1024:IEmbedXrpcSerialization
{
public const int ByteArray1024_Len_FieldNumber=1;
[FieldNumber( 1) ] 
[ArrayLenFieldFlag( false ) ]
public UInt32 Len{get;set;}


public const int ByteArray1024_Content_FieldNumber=2;
[ArrayProperty(LenFieldName = "Len")]
[FieldNumber( 2) ] 
public byte[] Content{get;set;}=new byte[0];


public void Serialize(SerializationManager sm)
{
byte[] bytes=null;
if(sm.Buf!=null) sm.SerializeField(Len,typeof(System.UInt32),4);
if(Len>(UInt32)(1024)) throw new OverflowException();
for(UInt32 Content_index=0;Content_index<Len;Content_index++)
{
if(sm.Buf!=null) sm.SerializeField(Content[Content_index],typeof(System.Byte),1);
}
}

public void Deserialize(SerializationManager sm)
{
Len=(UInt32)sm.DeserializeField(typeof(System.UInt32),4);
if(Len>(UInt32)(1024)) throw new OverflowException();
Content=new byte[Len];
for(UInt32 Content_index=0;Content_index<Len;Content_index++)
{
Content[Content_index]=(byte)sm.DeserializeField(typeof(System.Byte),1);
}
}

}
public class RomMetaSectionInfo2_t:IEmbedXrpcSerialization
{
public const int RomMetaSectionInfo2_t_StartAddress_FieldNumber=1;
[FieldNumber( 1) ] 
[ArrayLenFieldFlag( false ) ]
public UInt32 StartAddress{get;set;}


public const int RomMetaSectionInfo2_t_Length_FieldNumber=2;
[FieldNumber( 2) ] 
[ArrayLenFieldFlag( false ) ]
public UInt32 Length{get;set;}


public const int RomMetaSectionInfo2_t_Bins_FieldNumber=3;
[NoSerialization]
[ArrayProperty(LenFieldName = "")]
[FieldNumber( 3) ] 
public byte[] Bins{get;set;}=new byte[1];


public void Serialize(SerializationManager sm)
{
byte[] bytes=null;
if(sm.Buf!=null) sm.SerializeField(StartAddress,typeof(System.UInt32),4);
if(sm.Buf!=null) sm.SerializeField(Length,typeof(System.UInt32),4);
//Bins:NoSerialization
}

public void Deserialize(SerializationManager sm)
{
StartAddress=(UInt32)sm.DeserializeField(typeof(System.UInt32),4);
Length=(UInt32)sm.DeserializeField(typeof(System.UInt32),4);
//Bins:NoSerialization
}

}
public class RomMetaFirmwareInfo_t:IEmbedXrpcSerialization
{
public const int RomMetaFirmwareInfo_t_MagicNumber_FieldNumber=1;
[FieldNumber( 1) ] 
[ArrayLenFieldFlag( false ) ]
public UInt32 MagicNumber{get;set;}


public const int RomMetaFirmwareInfo_t_TableLength_FieldNumber=2;
[FieldNumber( 2) ] 
[ArrayLenFieldFlag( false ) ]
public UInt32 TableLength{get;set;}


public const int RomMetaFirmwareInfo_t_TableCrc_FieldNumber=3;
[FieldNumber( 3) ] 
[ArrayLenFieldFlag( false ) ]
public UInt32 TableCrc{get;set;}


public const int RomMetaFirmwareInfo_t_EntryPointOffset_FieldNumber=4;
[FieldNumber( 4) ] 
[ArrayLenFieldFlag( false ) ]
public UInt32 EntryPointOffset{get;set;}


public const int RomMetaFirmwareInfo_t_TransferEncryptionAlgorithmType_FieldNumber=5;
[FieldNumber( 5) ] 
[ArrayLenFieldFlag( false ) ]
public UInt32 TransferEncryptionAlgorithmType{get;set;}


public const int RomMetaFirmwareInfo_t_IsDecryptionKey_FieldNumber=6;
[NoSerialization]
[FieldNumber( 6) ] 
[ArrayLenFieldFlag( false ) ]
public bool IsDecryptionKey{get;set;}


public const int RomMetaFirmwareInfo_t_FirmwareName_FieldNumber=7;
[FieldNumber( 7) ] 
public ByteArray16 FirmwareName{get;set;}=new ByteArray16();


public const int RomMetaFirmwareInfo_t_EncryptedAesKey_FieldNumber=8;
[FieldNumber( 8) ] 
public ByteArray32 EncryptedAesKey{get;set;}=new ByteArray32();


public const int RomMetaFirmwareInfo_t_RandomKey_FieldNumber=9;
[NoSerialization]
[FieldNumber( 9) ] 
public ByteArray32 RandomKey{get;set;}=new ByteArray32();


public const int RomMetaFirmwareInfo_t_ManufacturerVersionString_FieldNumber=10;
[FieldNumber( 10) ] 
public ByteArray64 ManufacturerVersionString{get;set;}=new ByteArray64();


public const int RomMetaFirmwareInfo_t_SectionsCount_FieldNumber=11;
[FieldNumber( 11) ] 
[ArrayLenFieldFlag( false ) ]
public UInt32 SectionsCount{get;set;}


public const int RomMetaFirmwareInfo_t_Sections_FieldNumber=12;
[ArrayProperty(LenFieldName = "SectionsCount")]
[FieldNumber( 12) ] 
public RomMetaSectionInfo2_t[] Sections{get;set;}=new RomMetaSectionInfo2_t[0];


public const int RomMetaFirmwareInfo_t_FirmwareCrc_FieldNumber=13;
[FieldNumber( 13) ] 
[ArrayLenFieldFlag( false ) ]
public UInt32 FirmwareCrc{get;set;}


public const int RomMetaFirmwareInfo_t_CMacData_FieldNumber=14;
[FieldNumber( 14) ] 
public ByteArray32 CMacData{get;set;}=new ByteArray32();


public const int RomMetaFirmwareInfo_t_HashAlgorithmType_FieldNumber=15;
[FieldNumber( 15) ] 
[ArrayLenFieldFlag( false ) ]
public UInt32 HashAlgorithmType{get;set;}


public const int RomMetaFirmwareInfo_t_HashData_FieldNumber=16;
[FieldNumber( 16) ] 
public ByteArray32 HashData{get;set;}=new ByteArray32();


public const int RomMetaFirmwareInfo_t_SignatureAlgorithmType_FieldNumber=17;
[FieldNumber( 17) ] 
[ArrayLenFieldFlag( false ) ]
public UInt32 SignatureAlgorithmType{get;set;}


public const int RomMetaFirmwareInfo_t_SignatureData_FieldNumber=18;
[FieldNumber( 18) ] 
public ByteArray512 SignatureData{get;set;}=new ByteArray512();


public void Serialize(SerializationManager sm)
{
byte[] bytes=null;
if(sm.Buf!=null) sm.SerializeField(MagicNumber,typeof(System.UInt32),4);
if(sm.Buf!=null) sm.SerializeField(TableLength,typeof(System.UInt32),4);
if(sm.Buf!=null) sm.SerializeField(TableCrc,typeof(System.UInt32),4);
if(sm.Buf!=null) sm.SerializeField(EntryPointOffset,typeof(System.UInt32),4);
if(sm.Buf!=null) sm.SerializeField(TransferEncryptionAlgorithmType,typeof(System.UInt32),4);
//IsDecryptionKey:NoSerialization
FirmwareName.Serialize(sm);
EncryptedAesKey.Serialize(sm);
//RandomKey:NoSerialization
ManufacturerVersionString.Serialize(sm);
if(sm.Buf!=null) sm.SerializeField(SectionsCount,typeof(System.UInt32),4);
if(SectionsCount>(UInt32)(32)) throw new OverflowException();
for(UInt32 Sections_index=0;Sections_index<SectionsCount;Sections_index++)
{
Sections[Sections_index].Serialize(sm);
}
if(sm.Buf!=null) sm.SerializeField(FirmwareCrc,typeof(System.UInt32),4);
CMacData.Serialize(sm);
if(sm.Buf!=null) sm.SerializeField(HashAlgorithmType,typeof(System.UInt32),4);
HashData.Serialize(sm);
if(sm.Buf!=null) sm.SerializeField(SignatureAlgorithmType,typeof(System.UInt32),4);
SignatureData.Serialize(sm);
}

public void Deserialize(SerializationManager sm)
{
MagicNumber=(UInt32)sm.DeserializeField(typeof(System.UInt32),4);
TableLength=(UInt32)sm.DeserializeField(typeof(System.UInt32),4);
TableCrc=(UInt32)sm.DeserializeField(typeof(System.UInt32),4);
EntryPointOffset=(UInt32)sm.DeserializeField(typeof(System.UInt32),4);
TransferEncryptionAlgorithmType=(UInt32)sm.DeserializeField(typeof(System.UInt32),4);
//IsDecryptionKey:NoSerialization
FirmwareName=new ByteArray16();
FirmwareName.Deserialize(sm);
EncryptedAesKey=new ByteArray32();
EncryptedAesKey.Deserialize(sm);
//RandomKey:NoSerialization
ManufacturerVersionString=new ByteArray64();
ManufacturerVersionString.Deserialize(sm);
SectionsCount=(UInt32)sm.DeserializeField(typeof(System.UInt32),4);
if(SectionsCount>(UInt32)(32)) throw new OverflowException();
Sections=new RomMetaSectionInfo2_t[SectionsCount];
for(UInt32 Sections_index=0;Sections_index<SectionsCount;Sections_index++)
{
Sections[Sections_index]=new RomMetaSectionInfo2_t();
Sections[Sections_index].Deserialize(sm);
}
FirmwareCrc=(UInt32)sm.DeserializeField(typeof(System.UInt32),4);
CMacData=new ByteArray32();
CMacData.Deserialize(sm);
HashAlgorithmType=(UInt32)sm.DeserializeField(typeof(System.UInt32),4);
HashData=new ByteArray32();
HashData.Deserialize(sm);
SignatureAlgorithmType=(UInt32)sm.DeserializeField(typeof(System.UInt32),4);
SignatureData=new ByteArray512();
SignatureData.Deserialize(sm);
}

}
}
