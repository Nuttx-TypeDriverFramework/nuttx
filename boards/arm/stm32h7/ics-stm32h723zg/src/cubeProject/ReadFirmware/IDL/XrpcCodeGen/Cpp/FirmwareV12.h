#ifndef FirmwareV12_H
#define FirmwareV12_H
#include"EmbedSerialization.h"

//auto code gen ! DO NOT modify this file!
//自动代码生成,请不要修改本文件!

#ifdef  __cplusplus
extern "C" {
#endif

#define AlgorithmType_None 0
#define AlgorithmType_Crc 1
#define AlgorithmType_Aes128 2
#define AlgorithmType_Sha1 3
#define AlgorithmType_Sha256 4
#define AlgorithmType_Sha384 5
#define AlgorithmType_Sha512 6
#define AlgorithmType_Rsa_Pss 7
#define AlgorithmType_Rsa_Pkcs1 8
#define AlgorithmType_Cbc 20
#define AlgorithmType_Ecb 21
#define AlgorithmType_Cmac 22
typedef struct ByteArray16
{
uint32_t Len;   //FieldNumber:1     
uint8_t Content[16];   //FieldNumber:2     
}ByteArray16;
#define ByteArray16_Len_FieldNumber  1
#define ByteArray16_Content_FieldNumber  2


typedef struct ByteArray32
{
uint32_t Len;   //FieldNumber:1     
uint8_t Content[32];   //FieldNumber:2     
}ByteArray32;
#define ByteArray32_Len_FieldNumber  1
#define ByteArray32_Content_FieldNumber  2


typedef struct ByteArray64
{
uint32_t Len;   //FieldNumber:1     
uint8_t Content[64];   //FieldNumber:2     
}ByteArray64;
#define ByteArray64_Len_FieldNumber  1
#define ByteArray64_Content_FieldNumber  2


typedef struct ByteArray128
{
uint32_t Len;   //FieldNumber:1     
uint8_t Content[128];   //FieldNumber:2     
}ByteArray128;
#define ByteArray128_Len_FieldNumber  1
#define ByteArray128_Content_FieldNumber  2


typedef struct ByteArray256
{
uint32_t Len;   //FieldNumber:1     
uint8_t Content[256];   //FieldNumber:2     
}ByteArray256;
#define ByteArray256_Len_FieldNumber  1
#define ByteArray256_Content_FieldNumber  2


typedef struct ByteArray512
{
uint32_t Len;   //FieldNumber:1     
uint8_t Content[512];   //FieldNumber:2     
}ByteArray512;
#define ByteArray512_Len_FieldNumber  1
#define ByteArray512_Content_FieldNumber  2


typedef struct ByteArray1024
{
uint32_t Len;   //FieldNumber:1     
uint8_t Content[1024];   //FieldNumber:2     
}ByteArray1024;
#define ByteArray1024_Len_FieldNumber  1
#define ByteArray1024_Content_FieldNumber  2


typedef struct RomMetaSectionInfo2_t
{
uint32_t StartAddress;   //FieldNumber:1     
uint32_t Length;   //FieldNumber:2     
uint8_t Bins[1];   //FieldNumber:3     NoSerialization
}RomMetaSectionInfo2_t;
#define RomMetaSectionInfo2_t_StartAddress_FieldNumber  1
#define RomMetaSectionInfo2_t_Length_FieldNumber  2
#define RomMetaSectionInfo2_t_Bins_FieldNumber  3


typedef struct RomMetaFirmwareInfo_t
{
uint32_t MagicNumber;   //FieldNumber:1     
uint32_t TableLength;   //FieldNumber:2     
uint32_t TableCrc;   //FieldNumber:3     
uint32_t EntryPointOffset;   //FieldNumber:4     
uint32_t TransferEncryptionAlgorithmType;   //FieldNumber:5     
bool IsDecryptionKey;   //FieldNumber:6     NoSerialization
ByteArray16 FirmwareName;   //FieldNumber:7     
ByteArray32 EncryptedAesKey;   //FieldNumber:8     
ByteArray32 RandomKey;   //FieldNumber:9     NoSerialization
ByteArray64 ManufacturerVersionString;   //FieldNumber:10     
uint32_t SectionsCount;   //FieldNumber:11     
RomMetaSectionInfo2_t Sections[32];   //FieldNumber:12     
uint32_t FirmwareCrc;   //FieldNumber:13     
ByteArray32 CMacData;   //FieldNumber:14     
uint32_t HashAlgorithmType;   //FieldNumber:15     
ByteArray32 HashData;   //FieldNumber:16     
uint32_t SignatureAlgorithmType;   //FieldNumber:17     
ByteArray512 SignatureData;   //FieldNumber:18     
}RomMetaFirmwareInfo_t;
#define RomMetaFirmwareInfo_t_MagicNumber_FieldNumber  1
#define RomMetaFirmwareInfo_t_TableLength_FieldNumber  2
#define RomMetaFirmwareInfo_t_TableCrc_FieldNumber  3
#define RomMetaFirmwareInfo_t_EntryPointOffset_FieldNumber  4
#define RomMetaFirmwareInfo_t_TransferEncryptionAlgorithmType_FieldNumber  5
#define RomMetaFirmwareInfo_t_IsDecryptionKey_FieldNumber  6
#define RomMetaFirmwareInfo_t_FirmwareName_FieldNumber  7
#define RomMetaFirmwareInfo_t_EncryptedAesKey_FieldNumber  8
#define RomMetaFirmwareInfo_t_RandomKey_FieldNumber  9
#define RomMetaFirmwareInfo_t_ManufacturerVersionString_FieldNumber  10
#define RomMetaFirmwareInfo_t_SectionsCount_FieldNumber  11
#define RomMetaFirmwareInfo_t_Sections_FieldNumber  12
#define RomMetaFirmwareInfo_t_FirmwareCrc_FieldNumber  13
#define RomMetaFirmwareInfo_t_CMacData_FieldNumber  14
#define RomMetaFirmwareInfo_t_HashAlgorithmType_FieldNumber  15
#define RomMetaFirmwareInfo_t_HashData_FieldNumber  16
#define RomMetaFirmwareInfo_t_SignatureAlgorithmType_FieldNumber  17
#define RomMetaFirmwareInfo_t_SignatureData_FieldNumber  18


#ifdef  __cplusplus
}
#endif


#endif
