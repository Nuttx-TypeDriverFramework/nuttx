#include"FirmwareV12.EmbedXrpcSerialization.h"

//auto code gen ! DO NOT modify this file!
//自动代码生成,请不要修改本文件!

void ByteArray16_Serialize(SerializationManager *sm,ByteArray16 *obj)
{
if(sm->Buf) SerializeField((uint8_t *)&obj->Len,sm,sizeof(uint32_t),4);
El_Assert(sm->Index<=sm->BufferLen);
El_Assert(obj->Len<=16);
for(uint32_t Content_index=0;Content_index<obj->Len;Content_index++)
{
if(sm->Buf) SerializeField((uint8_t *)&obj->Content[Content_index],sm,sizeof(uint8_t),1);
El_Assert(sm->Index<=sm->BufferLen);
}
}

void ByteArray16_Deserialize(SerializationManager *sm,ByteArray16 *obj,int isIsr)
{
DeserializeField((uint8_t *)&obj->Len,sm,sizeof(uint32_t),4);
El_Assert(obj->Len<=16);
for(uint32_t Content_index=0;Content_index<obj->Len;Content_index++)
{
DeserializeField((uint8_t *)&obj->Content[Content_index],sm,sizeof(uint8_t),1);
}
}

//StructFreeLabel void ByteArray16_FreeData(ByteArray16 *obj)
//StructFreeLabel {
//StructFreeLabel  //ElementTypeFreeLabel for(uint32_t Content_index=0;Content_index<obj->Len;Content_index++)
//StructFreeLabel  //ElementTypeFreeLabel {
//StructFreeLabel  //ElementTypeFreeLabel }
//StructFreeLabel }

void ByteArray32_Serialize(SerializationManager *sm,ByteArray32 *obj)
{
if(sm->Buf) SerializeField((uint8_t *)&obj->Len,sm,sizeof(uint32_t),4);
El_Assert(sm->Index<=sm->BufferLen);
El_Assert(obj->Len<=32);
for(uint32_t Content_index=0;Content_index<obj->Len;Content_index++)
{
if(sm->Buf) SerializeField((uint8_t *)&obj->Content[Content_index],sm,sizeof(uint8_t),1);
El_Assert(sm->Index<=sm->BufferLen);
}
}

void ByteArray32_Deserialize(SerializationManager *sm,ByteArray32 *obj,int isIsr)
{
DeserializeField((uint8_t *)&obj->Len,sm,sizeof(uint32_t),4);
El_Assert(obj->Len<=32);
for(uint32_t Content_index=0;Content_index<obj->Len;Content_index++)
{
DeserializeField((uint8_t *)&obj->Content[Content_index],sm,sizeof(uint8_t),1);
}
}

//StructFreeLabel void ByteArray32_FreeData(ByteArray32 *obj)
//StructFreeLabel {
//StructFreeLabel  //ElementTypeFreeLabel for(uint32_t Content_index=0;Content_index<obj->Len;Content_index++)
//StructFreeLabel  //ElementTypeFreeLabel {
//StructFreeLabel  //ElementTypeFreeLabel }
//StructFreeLabel }

void ByteArray64_Serialize(SerializationManager *sm,ByteArray64 *obj)
{
if(sm->Buf) SerializeField((uint8_t *)&obj->Len,sm,sizeof(uint32_t),4);
El_Assert(sm->Index<=sm->BufferLen);
El_Assert(obj->Len<=64);
for(uint32_t Content_index=0;Content_index<obj->Len;Content_index++)
{
if(sm->Buf) SerializeField((uint8_t *)&obj->Content[Content_index],sm,sizeof(uint8_t),1);
El_Assert(sm->Index<=sm->BufferLen);
}
}

void ByteArray64_Deserialize(SerializationManager *sm,ByteArray64 *obj,int isIsr)
{
DeserializeField((uint8_t *)&obj->Len,sm,sizeof(uint32_t),4);
El_Assert(obj->Len<=64);
for(uint32_t Content_index=0;Content_index<obj->Len;Content_index++)
{
DeserializeField((uint8_t *)&obj->Content[Content_index],sm,sizeof(uint8_t),1);
}
}

//StructFreeLabel void ByteArray64_FreeData(ByteArray64 *obj)
//StructFreeLabel {
//StructFreeLabel  //ElementTypeFreeLabel for(uint32_t Content_index=0;Content_index<obj->Len;Content_index++)
//StructFreeLabel  //ElementTypeFreeLabel {
//StructFreeLabel  //ElementTypeFreeLabel }
//StructFreeLabel }

void ByteArray128_Serialize(SerializationManager *sm,ByteArray128 *obj)
{
if(sm->Buf) SerializeField((uint8_t *)&obj->Len,sm,sizeof(uint32_t),4);
El_Assert(sm->Index<=sm->BufferLen);
El_Assert(obj->Len<=128);
for(uint32_t Content_index=0;Content_index<obj->Len;Content_index++)
{
if(sm->Buf) SerializeField((uint8_t *)&obj->Content[Content_index],sm,sizeof(uint8_t),1);
El_Assert(sm->Index<=sm->BufferLen);
}
}

void ByteArray128_Deserialize(SerializationManager *sm,ByteArray128 *obj,int isIsr)
{
DeserializeField((uint8_t *)&obj->Len,sm,sizeof(uint32_t),4);
El_Assert(obj->Len<=128);
for(uint32_t Content_index=0;Content_index<obj->Len;Content_index++)
{
DeserializeField((uint8_t *)&obj->Content[Content_index],sm,sizeof(uint8_t),1);
}
}

//StructFreeLabel void ByteArray128_FreeData(ByteArray128 *obj)
//StructFreeLabel {
//StructFreeLabel  //ElementTypeFreeLabel for(uint32_t Content_index=0;Content_index<obj->Len;Content_index++)
//StructFreeLabel  //ElementTypeFreeLabel {
//StructFreeLabel  //ElementTypeFreeLabel }
//StructFreeLabel }

void ByteArray256_Serialize(SerializationManager *sm,ByteArray256 *obj)
{
if(sm->Buf) SerializeField((uint8_t *)&obj->Len,sm,sizeof(uint32_t),4);
El_Assert(sm->Index<=sm->BufferLen);
El_Assert(obj->Len<=256);
for(uint32_t Content_index=0;Content_index<obj->Len;Content_index++)
{
if(sm->Buf) SerializeField((uint8_t *)&obj->Content[Content_index],sm,sizeof(uint8_t),1);
El_Assert(sm->Index<=sm->BufferLen);
}
}

void ByteArray256_Deserialize(SerializationManager *sm,ByteArray256 *obj,int isIsr)
{
DeserializeField((uint8_t *)&obj->Len,sm,sizeof(uint32_t),4);
El_Assert(obj->Len<=256);
for(uint32_t Content_index=0;Content_index<obj->Len;Content_index++)
{
DeserializeField((uint8_t *)&obj->Content[Content_index],sm,sizeof(uint8_t),1);
}
}

//StructFreeLabel void ByteArray256_FreeData(ByteArray256 *obj)
//StructFreeLabel {
//StructFreeLabel  //ElementTypeFreeLabel for(uint32_t Content_index=0;Content_index<obj->Len;Content_index++)
//StructFreeLabel  //ElementTypeFreeLabel {
//StructFreeLabel  //ElementTypeFreeLabel }
//StructFreeLabel }

void ByteArray512_Serialize(SerializationManager *sm,ByteArray512 *obj)
{
if(sm->Buf) SerializeField((uint8_t *)&obj->Len,sm,sizeof(uint32_t),4);
El_Assert(sm->Index<=sm->BufferLen);
El_Assert(obj->Len<=512);
for(uint32_t Content_index=0;Content_index<obj->Len;Content_index++)
{
if(sm->Buf) SerializeField((uint8_t *)&obj->Content[Content_index],sm,sizeof(uint8_t),1);
El_Assert(sm->Index<=sm->BufferLen);
}
}

void ByteArray512_Deserialize(SerializationManager *sm,ByteArray512 *obj,int isIsr)
{
DeserializeField((uint8_t *)&obj->Len,sm,sizeof(uint32_t),4);
El_Assert(obj->Len<=512);
for(uint32_t Content_index=0;Content_index<obj->Len;Content_index++)
{
DeserializeField((uint8_t *)&obj->Content[Content_index],sm,sizeof(uint8_t),1);
}
}

//StructFreeLabel void ByteArray512_FreeData(ByteArray512 *obj)
//StructFreeLabel {
//StructFreeLabel  //ElementTypeFreeLabel for(uint32_t Content_index=0;Content_index<obj->Len;Content_index++)
//StructFreeLabel  //ElementTypeFreeLabel {
//StructFreeLabel  //ElementTypeFreeLabel }
//StructFreeLabel }

void ByteArray1024_Serialize(SerializationManager *sm,ByteArray1024 *obj)
{
if(sm->Buf) SerializeField((uint8_t *)&obj->Len,sm,sizeof(uint32_t),4);
El_Assert(sm->Index<=sm->BufferLen);
El_Assert(obj->Len<=1024);
for(uint32_t Content_index=0;Content_index<obj->Len;Content_index++)
{
if(sm->Buf) SerializeField((uint8_t *)&obj->Content[Content_index],sm,sizeof(uint8_t),1);
El_Assert(sm->Index<=sm->BufferLen);
}
}

void ByteArray1024_Deserialize(SerializationManager *sm,ByteArray1024 *obj,int isIsr)
{
DeserializeField((uint8_t *)&obj->Len,sm,sizeof(uint32_t),4);
El_Assert(obj->Len<=1024);
for(uint32_t Content_index=0;Content_index<obj->Len;Content_index++)
{
DeserializeField((uint8_t *)&obj->Content[Content_index],sm,sizeof(uint8_t),1);
}
}

//StructFreeLabel void ByteArray1024_FreeData(ByteArray1024 *obj)
//StructFreeLabel {
//StructFreeLabel  //ElementTypeFreeLabel for(uint32_t Content_index=0;Content_index<obj->Len;Content_index++)
//StructFreeLabel  //ElementTypeFreeLabel {
//StructFreeLabel  //ElementTypeFreeLabel }
//StructFreeLabel }

void RomMetaSectionInfo2_t_Serialize(SerializationManager *sm,RomMetaSectionInfo2_t *obj)
{
if(sm->Buf) SerializeField((uint8_t *)&obj->StartAddress,sm,sizeof(uint32_t),4);
El_Assert(sm->Index<=sm->BufferLen);
if(sm->Buf) SerializeField((uint8_t *)&obj->Length,sm,sizeof(uint32_t),4);
El_Assert(sm->Index<=sm->BufferLen);
//Bins:NoSerialization
}

void RomMetaSectionInfo2_t_Deserialize(SerializationManager *sm,RomMetaSectionInfo2_t *obj,int isIsr)
{
DeserializeField((uint8_t *)&obj->StartAddress,sm,sizeof(uint32_t),4);
DeserializeField((uint8_t *)&obj->Length,sm,sizeof(uint32_t),4);
//Bins:NoSerialization
}

//StructFreeLabel void RomMetaSectionInfo2_t_FreeData(RomMetaSectionInfo2_t *obj)
//StructFreeLabel {
//StructFreeLabel //NoSerializeAttrLabel //Bins:NoSerialization 
//StructFreeLabel }

void RomMetaFirmwareInfo_t_Serialize(SerializationManager *sm,RomMetaFirmwareInfo_t *obj)
{
if(sm->Buf) SerializeField((uint8_t *)&obj->MagicNumber,sm,sizeof(uint32_t),4);
El_Assert(sm->Index<=sm->BufferLen);
if(sm->Buf) SerializeField((uint8_t *)&obj->TableLength,sm,sizeof(uint32_t),4);
El_Assert(sm->Index<=sm->BufferLen);
if(sm->Buf) SerializeField((uint8_t *)&obj->TableCrc,sm,sizeof(uint32_t),4);
El_Assert(sm->Index<=sm->BufferLen);
if(sm->Buf) SerializeField((uint8_t *)&obj->EntryPointOffset,sm,sizeof(uint32_t),4);
El_Assert(sm->Index<=sm->BufferLen);
if(sm->Buf) SerializeField((uint8_t *)&obj->TransferEncryptionAlgorithmType,sm,sizeof(uint32_t),4);
El_Assert(sm->Index<=sm->BufferLen);
//IsDecryptionKey:NoSerialization
ByteArray16_Serialize(sm,&obj->FirmwareName);
ByteArray32_Serialize(sm,&obj->EncryptedAesKey);
//RandomKey:NoSerialization
ByteArray64_Serialize(sm,&obj->ManufacturerVersionString);
if(sm->Buf) SerializeField((uint8_t *)&obj->SectionsCount,sm,sizeof(uint32_t),4);
El_Assert(sm->Index<=sm->BufferLen);
El_Assert(obj->SectionsCount<=32);
for(uint32_t Sections_index=0;Sections_index<obj->SectionsCount;Sections_index++)
{
RomMetaSectionInfo2_t_Serialize(sm,&obj->Sections[Sections_index]);
}
if(sm->Buf) SerializeField((uint8_t *)&obj->FirmwareCrc,sm,sizeof(uint32_t),4);
El_Assert(sm->Index<=sm->BufferLen);
ByteArray32_Serialize(sm,&obj->CMacData);
if(sm->Buf) SerializeField((uint8_t *)&obj->HashAlgorithmType,sm,sizeof(uint32_t),4);
El_Assert(sm->Index<=sm->BufferLen);
ByteArray32_Serialize(sm,&obj->HashData);
if(sm->Buf) SerializeField((uint8_t *)&obj->SignatureAlgorithmType,sm,sizeof(uint32_t),4);
El_Assert(sm->Index<=sm->BufferLen);
ByteArray512_Serialize(sm,&obj->SignatureData);
}

void RomMetaFirmwareInfo_t_Deserialize(SerializationManager *sm,RomMetaFirmwareInfo_t *obj,int isIsr)
{
DeserializeField((uint8_t *)&obj->MagicNumber,sm,sizeof(uint32_t),4);
DeserializeField((uint8_t *)&obj->TableLength,sm,sizeof(uint32_t),4);
DeserializeField((uint8_t *)&obj->TableCrc,sm,sizeof(uint32_t),4);
DeserializeField((uint8_t *)&obj->EntryPointOffset,sm,sizeof(uint32_t),4);
DeserializeField((uint8_t *)&obj->TransferEncryptionAlgorithmType,sm,sizeof(uint32_t),4);
//IsDecryptionKey:NoSerialization
ByteArray16_Deserialize(sm,&obj->FirmwareName,isIsr);
ByteArray32_Deserialize(sm,&obj->EncryptedAesKey,isIsr);
//RandomKey:NoSerialization
ByteArray64_Deserialize(sm,&obj->ManufacturerVersionString,isIsr);
DeserializeField((uint8_t *)&obj->SectionsCount,sm,sizeof(uint32_t),4);
El_Assert(obj->SectionsCount<=32);
for(uint32_t Sections_index=0;Sections_index<obj->SectionsCount;Sections_index++)
{
RomMetaSectionInfo2_t_Deserialize(sm,&obj->Sections[Sections_index],isIsr);
}
DeserializeField((uint8_t *)&obj->FirmwareCrc,sm,sizeof(uint32_t),4);
ByteArray32_Deserialize(sm,&obj->CMacData,isIsr);
DeserializeField((uint8_t *)&obj->HashAlgorithmType,sm,sizeof(uint32_t),4);
ByteArray32_Deserialize(sm,&obj->HashData,isIsr);
DeserializeField((uint8_t *)&obj->SignatureAlgorithmType,sm,sizeof(uint32_t),4);
ByteArray512_Deserialize(sm,&obj->SignatureData,isIsr);
}

//StructFreeLabel void RomMetaFirmwareInfo_t_FreeData(RomMetaFirmwareInfo_t *obj)
//StructFreeLabel {
//StructFreeLabel //NoSerializeAttrLabel //IsDecryptionKey:NoSerialization 
//StructFreeLabel  //FieldNeedFreeMemoryLabel ByteArray16_FreeData(&obj->FirmwareName);
//StructFreeLabel  //FieldNeedFreeMemoryLabel ByteArray32_FreeData(&obj->EncryptedAesKey);
//StructFreeLabel //NoSerializeAttrLabel //RandomKey:NoSerialization 
//StructFreeLabel  //FieldNeedFreeMemoryLabel ByteArray64_FreeData(&obj->ManufacturerVersionString);
//StructFreeLabel  //ElementTypeFreeLabel for(uint32_t Sections_index=0;Sections_index<obj->SectionsCount;Sections_index++)
//StructFreeLabel  //ElementTypeFreeLabel {
//StructFreeLabel  //ElementTypeFreeLabel RomMetaSectionInfo2_t_FreeData(&obj->Sections[Sections_index]);
//StructFreeLabel  //ElementTypeFreeLabel }
//StructFreeLabel  //FieldNeedFreeMemoryLabel ByteArray32_FreeData(&obj->CMacData);
//StructFreeLabel  //FieldNeedFreeMemoryLabel ByteArray32_FreeData(&obj->HashData);
//StructFreeLabel  //FieldNeedFreeMemoryLabel ByteArray512_FreeData(&obj->SignatureData);
//StructFreeLabel }

