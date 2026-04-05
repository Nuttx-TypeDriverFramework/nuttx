#ifndef FirmwareV12_EmbedXrpcSerialization_H
#define FirmwareV12_EmbedXrpcSerialization_H
#include"FirmwareV12.h"

//auto code gen ! DO NOT modify this file!
//自动代码生成,请不要修改本文件!

#ifdef  __cplusplus
extern "C" {
#endif

#ifndef offsetof
#define offsetof(s, m) (size_t)((char*)(&((s*)0)->m))
#endif
void ByteArray16_Serialize(SerializationManager *sm,ByteArray16 *obj);

void ByteArray16_Deserialize(SerializationManager *sm,ByteArray16 *obj,int isIsr);

//StructFreeLabel void ByteArray16_FreeData(ByteArray16 *obj);

void ByteArray32_Serialize(SerializationManager *sm,ByteArray32 *obj);

void ByteArray32_Deserialize(SerializationManager *sm,ByteArray32 *obj,int isIsr);

//StructFreeLabel void ByteArray32_FreeData(ByteArray32 *obj);

void ByteArray64_Serialize(SerializationManager *sm,ByteArray64 *obj);

void ByteArray64_Deserialize(SerializationManager *sm,ByteArray64 *obj,int isIsr);

//StructFreeLabel void ByteArray64_FreeData(ByteArray64 *obj);

void ByteArray128_Serialize(SerializationManager *sm,ByteArray128 *obj);

void ByteArray128_Deserialize(SerializationManager *sm,ByteArray128 *obj,int isIsr);

//StructFreeLabel void ByteArray128_FreeData(ByteArray128 *obj);

void ByteArray256_Serialize(SerializationManager *sm,ByteArray256 *obj);

void ByteArray256_Deserialize(SerializationManager *sm,ByteArray256 *obj,int isIsr);

//StructFreeLabel void ByteArray256_FreeData(ByteArray256 *obj);

void ByteArray512_Serialize(SerializationManager *sm,ByteArray512 *obj);

void ByteArray512_Deserialize(SerializationManager *sm,ByteArray512 *obj,int isIsr);

//StructFreeLabel void ByteArray512_FreeData(ByteArray512 *obj);

void ByteArray1024_Serialize(SerializationManager *sm,ByteArray1024 *obj);

void ByteArray1024_Deserialize(SerializationManager *sm,ByteArray1024 *obj,int isIsr);

//StructFreeLabel void ByteArray1024_FreeData(ByteArray1024 *obj);

void RomMetaSectionInfo2_t_Serialize(SerializationManager *sm,RomMetaSectionInfo2_t *obj);

void RomMetaSectionInfo2_t_Deserialize(SerializationManager *sm,RomMetaSectionInfo2_t *obj,int isIsr);

//StructFreeLabel void RomMetaSectionInfo2_t_FreeData(RomMetaSectionInfo2_t *obj);

void RomMetaFirmwareInfo_t_Serialize(SerializationManager *sm,RomMetaFirmwareInfo_t *obj);

void RomMetaFirmwareInfo_t_Deserialize(SerializationManager *sm,RomMetaFirmwareInfo_t *obj,int isIsr);

//StructFreeLabel void RomMetaFirmwareInfo_t_FreeData(RomMetaFirmwareInfo_t *obj);

#ifdef  __cplusplus
}
#endif


#endif
