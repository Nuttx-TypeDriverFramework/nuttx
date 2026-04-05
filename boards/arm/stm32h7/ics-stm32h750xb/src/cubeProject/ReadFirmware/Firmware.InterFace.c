#include "FirmwareV12.EmbedXrpcSerialization.h"
#include "SoftCrc32.h"
#include "Firmware.Port.h"
#include "mbedtls/cmac.h"
#include "mbedtls/sha1.h"
#include "mbedtls/sha256.h"
#include "mbedtls/sha512.h"
#include <../library/psa_crypto_rsa.h>
#include "Firmware.Interface.h"
RomMetaFirmwareInfo_t BootManagerFirmware;
RomMetaFirmwareInfo_t BootFirmware;
RomMetaFirmwareInfo_t AppFirmware;
bool IsReadBootManagerFirmwareSuccess;
bool IsReadBootFirmwareSuccess;
bool IsReadAppFirmwareSuccess;

int mbedtls_result = 0;

bool CheckFirmwareHeader(RomMetaFirmwareInfo_t *fw)
{
    if (fw->MagicNumber != Firmware_Magic_Number)
    {
        return false;
    }
    if(fw->TableLength>4096)
    {
        return false;
    }   

    //校验header crc
    CrcCalculate_t crcer;
    Crc32Init(&crcer, Crc32_InitValue);
    Crc32Compute(&crcer, (uint8_t *)(fw)+12, fw->TableLength - 12);
    Crc32Finish(&crcer);
    if (fw->TableCrc != crcer.CurrentValue)
    {
        return false;
    }
    return true;
}

bool GetRomMetaFirmwareInfo(RomMetaFirmwareInfo_t *fw, uint32_t startAddressOfFirmware)
{
    bool readTableResult = False;
    ReadPFlashBeforeHook();
    El_Memset(fw, 0, sizeof(RomMetaFirmwareInfo_t));

    // 判断 table length
    RomMetaFirmwareInfo_t *tempbt = (RomMetaFirmwareInfo_t *)startAddressOfFirmware;
    /*if (tempbt->TableLength > 4096)
    {
        goto exit;
    }

    CrcCalculate_t crcer;
    Crc32Init(&crcer, Crc32_InitValue);
    Crc32Compute(&crcer, (uint8_t *)(startAddressOfFirmware + 12), tempbt->TableLength - 12);
    Crc32Finish(&crcer);
    // 判断 table crc
    if (tempbt->TableCrc != crcer.CurrentValue)
    {
        goto exit;
    }
    */
   if(CheckFirmwareHeader(tempbt)==false)
       goto exit;

    // 反序列话table
    uint8_t *lfBins = (uint8_t *)(startAddressOfFirmware);
    SerializationManager sm;
    El_Memset(&sm, 0, sizeof(SerializationManager));
    sm.Buf = lfBins;
    RomMetaFirmwareInfo_t_Deserialize(&sm, fw, 0); // 反序列化到bigtable

    mbedtls_aes_context aes_ctx;

    mbedtls_aes_init(&aes_ctx);
    mbedtls_result = mbedtls_aes_setkey_dec(&aes_ctx, Force, ForceLen * 8);
    mbedtls_aes_crypt_ecb(&aes_ctx, MBEDTLS_AES_DECRYPT, fw->EncryptedAesKey.Content, fw->RandomKey.Content);
    fw->RandomKey.Len = fw->EncryptedAesKey.Len;
    fw->IsDecryptionKey = true;
    mbedtls_aes_free(&aes_ctx);
    readTableResult = True;
exit:
    ReadPFlashAfterHook();
    return readTableResult;
}

bool ReadAllRomMetaFirmwareInfos(void)
{
    //IsReadBootManagerFirmwareSuccess = GetRomMetaFirmwareInfo(&BootManagerFirmware, BootManagerPackedImageStartAddress);
    IsReadAppFirmwareSuccess = GetRomMetaFirmwareInfo(&AppFirmware, AppImagePackedStartAddress);
    return true;
}

#if 1
bool CheckFirmware(RomMetaFirmwareInfo_t *fw, uint32_t algorithmType, uint32_t offset)
{
    bool checkFirmwareResult = false;
    ReadPFlashBeforeHook();
    if (fw->MagicNumber != Firmware_Magic_Number)
    {
        goto exit;
    }
    if (fw->IsDecryptionKey == false)
    {
        goto exit;
    }
    if (algorithmType == CheckFirmware_AlgorithmType_Crc)
    {
        CrcCalculate_t crcer;
        Crc32Init(&crcer, Crc32_InitValue);
        for (size_t i = 0; i < fw->SectionsCount; i++)
        {
            Crc32Compute(&crcer, (uint8_t *)(fw->Sections[i].StartAddress + offset), fw->Sections[i].Length);
        }
        Crc32Finish(&crcer);

        if (crcer.CurrentValue != fw->FirmwareCrc)
        {
            goto exit;
        }
        else
        {
            checkFirmwareResult = true;
            goto exit;
        }
    }
    else if (algorithmType == CheckFirmware_AlgorithmType_Cmac)
    {
        mbedtls_cipher_type_t cipher_type = MBEDTLS_CIPHER_AES_128_ECB;
        const mbedtls_cipher_info_t *cipher_info = mbedtls_cipher_info_from_type(cipher_type);
        mbedtls_cipher_context_t ctx;
        uint8_t compute_data[32];
        memset(compute_data, 0, sizeof(compute_data));
        mbedtls_cipher_init(&ctx);
        mbedtls_result = mbedtls_cipher_setup(&ctx, cipher_info);
        mbedtls_result = mbedtls_cipher_cmac_starts(&ctx, fw->RandomKey.Content, fw->RandomKey.Len * 8);
        for (size_t i = 0; i < fw->SectionsCount; i++)
        {
            mbedtls_result = mbedtls_cipher_cmac_update(&ctx, (const unsigned char *)(fw->Sections[i].StartAddress), fw->Sections[i].Length);
        }
        mbedtls_result = mbedtls_cipher_cmac_finish(&ctx, compute_data);
        if (memcmp(compute_data, fw->CMacData.Content, fw->CMacData.Len) == 0)
        {
            checkFirmwareResult=true;
        }
        goto exit;
    }
    else if (algorithmType == CheckFirmware_AlgorithmType_Signature || algorithmType == CheckFirmware_AlgorithmType_Hash)
    {
        uint8_t hashData[0x20];
        uint32_t hashDataLen = 0;
        mbedtls_md_type_t mdtype;
        if (fw->HashAlgorithmType == AlgorithmType_Sha1)
        {
            mbedtls_sha1_context shaContext;
            mbedtls_sha1_init(&shaContext);
            mbedtls_sha1_starts(&shaContext);
            for (size_t i = 0; i < fw->SectionsCount; i++)
            {
                mbedtls_sha1_update(&shaContext, (uint8_t *)(fw->Sections[i].StartAddress + offset), fw->Sections[i].Length);
            }
            mbedtls_sha1_finish(&shaContext, hashData);
            mbedtls_sha1_free(&shaContext);
            hashDataLen = 16;
            mdtype = MBEDTLS_MD_SHA1;
        }
        else if (fw->HashAlgorithmType == AlgorithmType_Sha256)
        {
            mbedtls_sha256_context shaContext;
            mbedtls_sha256_init(&shaContext);
            mbedtls_sha256_starts(&shaContext, false);
            for (size_t i = 0; i < fw->SectionsCount; i++)
            {
                mbedtls_sha256_update(&shaContext, (uint8_t *)(fw->Sections[i].StartAddress + offset), fw->Sections[i].Length);
            }
            mbedtls_sha256_finish(&shaContext, hashData);
            mbedtls_sha256_free(&shaContext);
            hashDataLen = 0x20;
            mdtype = MBEDTLS_MD_SHA256;
        }
        else if ((fw->HashAlgorithmType == AlgorithmType_Sha384) || (fw->HashAlgorithmType == AlgorithmType_Sha512))
        {
            mbedtls_sha512_context shaContext;
            mbedtls_sha512_init(&shaContext);
            if (fw->HashAlgorithmType == AlgorithmType_Sha384)
            {
                mbedtls_sha512_starts(&shaContext, true);
                hashDataLen = 48;
                mdtype = MBEDTLS_MD_SHA384;
            }
            else
            {
                mbedtls_sha512_starts(&shaContext, false);
                hashDataLen = 64;
                mdtype = MBEDTLS_MD_SHA512;
            }
            for (size_t i = 0; i < fw->SectionsCount; i++)
            {
                mbedtls_sha512_update(&shaContext, (uint8_t *)(fw->Sections[i].StartAddress + offset), fw->Sections[i].Length);
            }
            mbedtls_sha512_finish(&shaContext, hashData);
            mbedtls_sha512_free(&shaContext);
        }
        else
        {
            goto exit;
        }
        if (hashDataLen != fw->HashData.Len)
        {
            goto exit;
        }
        if (memcmp(hashData, fw->HashData.Content, hashDataLen) != 0)
        {
            goto exit;
        }
        checkFirmwareResult=true;
        // hash
        if (algorithmType == CheckFirmware_AlgorithmType_Signature)
        {
            checkFirmwareResult=false;
            if (fw->SignatureAlgorithmType == AlgorithmType_Rsa_Pkcs1)
            {
                mbedtls_rsa_context rsaContext;
                mbedtls_rsa_init(&rsaContext);
                mbedtls_result = mbedtls_rsa_import_raw(&rsaContext,
                                                        (unsigned char const *)Firmware_PublicKey_N, Firmware_PublicKey_N_Len,

                                                        NULL, 0, // Rsa_P,sizeof(Rsa_P),
                                                        NULL, 0, // Rsa_Q, sizeof(Rsa_Q),
                                                        NULL, 0, // Rsa_D, sizeof(Rsa_D),

                                                        (unsigned char const *)Firmware_PublicKey_E, Firmware_PublicKey_E_Len);
                El_Assert(mbedtls_result == 0);
                mbedtls_result = mbedtls_rsa_check_pubkey(&rsaContext);
                El_Assert(mbedtls_result == 0);
                mbedtls_result = mbedtls_rsa_complete(&rsaContext);
                El_Assert(mbedtls_result == 0);
                mbedtls_result = mbedtls_rsa_set_padding(&rsaContext, MBEDTLS_RSA_PKCS_V15, mdtype);
                El_Assert(mbedtls_result == 0);
                mbedtls_result = mbedtls_rsa_pkcs1_verify(&rsaContext,
                                                          mdtype,
                                                          hashDataLen,
                                                          hashData,
                                                          fw->SignatureData.Content);
                El_Assert(mbedtls_result == 0);
                mbedtls_rsa_free(&rsaContext);
                if (mbedtls_result == 0)
                {
                    checkFirmwareResult = true;
                    goto exit;
                }
            }
            else
            {
                // pss先不做
                goto exit;
            }
        }
    }
    else
    {
        El_Assert(0); // 暂不支持其他的 后续那个项目用在做。
    }
exit:
    ReadPFlashAfterHook();
    return checkFirmwareResult;
}
#endif

int DecryptFirmwareEngineInit(DecryptFirmwareEngine_t *engine, uint32_t startAddressOfFirmware)
{
    bool readTableResult = False;
    readTableResult = GetRomMetaFirmwareInfo( &engine->Table,startAddressOfFirmware);
    if (readTableResult == False)
    {
        return -1;
    }

    mbedtls_aes_init(&engine->AesObject);
    mbedtls_aes_setkey_dec(&engine->AesObject, engine->Table.RandomKey.Content, engine->Table.RandomKey.Len * 8);
    engine->IvLength = engine->Table.RandomKey.Len;
    memcpy(engine->Iv, engine->Table.RandomKey.Content, engine->IvLength);
    return 0;
}
int DecryptFirmwareEngineUpdate(DecryptFirmwareEngine_t *engine, uint32_t length, uint8_t *cipherText, uint8_t *plainText)
{
    if (engine->Table.IsDecryptionKey == false)
    {
        return -1;
    }

    if (engine->Table.TransferEncryptionAlgorithmType == AlgorithmType_None)
    {
        memcpy(plainText, cipherText, length);
        return 0;
    }
    if ((length % engine->Table.RandomKey.Len) != 0)
    {
        return -1;
    }
    if (engine->Table.TransferEncryptionAlgorithmType == AlgorithmType_Ecb)
    {
        int cnt = length / engine->Table.RandomKey.Len;
        for (int i = 0; i < cnt; i++)
        {
            mbedtls_result = mbedtls_aes_crypt_ecb(&engine->AesObject, MBEDTLS_AES_DECRYPT, cipherText + i * 16, plainText + i * 16);
            if (mbedtls_result != 0)
                return mbedtls_result;
        }
        return 0;
    }
    else if (engine->Table.TransferEncryptionAlgorithmType == AlgorithmType_Cbc)
    {
        mbedtls_result = mbedtls_aes_crypt_cbc(&engine->AesObject, MBEDTLS_AES_DECRYPT, length, engine->Iv, cipherText, plainText);
        if (mbedtls_result != 0)
            return mbedtls_result;
        return 0;
    }
    return -1;
}
int DecryptFirmwareEngineFinish(DecryptFirmwareEngine_t *engine)
{
    mbedtls_aes_free(&engine->AesObject);
    return 0;
}
