using System;
using David.Common.UpdateFileV13;
using BinMake;
public class GenerateS19Option:IGenerateS19OptionV13
{
    public FirmwareInfo GetFirmwareInfo()
    {
        FirmwareInfo fi = new FirmwareInfo();
        fi.FirmwareName="App";
        fi.EntryPointOffset = 0x0;
        fi.ManufacturerVersion = new byte[] { 6,5,4,3,2,1 };
        fi.TransferEncryptionAlgorithmName = "none";
        fi.Force = new byte[] {  0xAA, 0xEE, 0x2E, 0x9B, 0xAA, 0xD1, 0xB5, 0x72, 0xF1, 0x29, 0xEC, 0xDF, 0x12, 0xA0, 0x65, 0xA8};
        fi.HashAlgorithmName="SHA256";
        fi.SignatureAlgorithmName="RSA_PKCS1";
        fi.SignaturePrivateKeyFile="Rsa2048Key.brkey"; //当前目录下的Rsa2048Key.brkey文件
        return fi;
    }
}