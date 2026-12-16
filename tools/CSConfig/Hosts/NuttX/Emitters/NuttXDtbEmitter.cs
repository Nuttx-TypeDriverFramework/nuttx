using CSConfig.Codegen;
using CSConfig.Hardware;
using CSConfig.NuttX.Families;

namespace CSConfig.NuttX;

public static class NuttXDtbEmitter
{
    public static byte[] EmitDtb(HardwareProfile profile, IPlatform platform)
    {
        ArgumentNullException.ThrowIfNull(profile);
        ArgumentNullException.ThrowIfNull(platform);
        byte[] fingerprint = FirmwareFingerprintEmitter.ComputeBytes(profile);
        byte[] mainClockHash = ClockHash.Compute(profile.MainPlatform);
        return EmitDtb(platform, fingerprint, mainClockHash);
    }

    public static byte[] EmitDtb(
        IPlatform platform,
        ReadOnlySpan<byte> firmwareFingerprint,
        ReadOnlySpan<byte> clockHash = default)
    {
        ArgumentNullException.ThrowIfNull(platform);
        using var _ = FamilyDmaValidation.UsePlatformValidationScope(platform.Chip, platform.MemoryWindows);
        return PlatformDtbWriter.Write(platform, firmwareFingerprint, clockHash);
    }

    public static string EmitHex(IPlatform platform, ReadOnlySpan<byte> dtbBytes)
    {
        ArgumentNullException.ThrowIfNull(platform);
        var dtb = platform.Firmware.Dtb;
        string sourceFile = (platform as NuttXPlatform)?.SourceFile ?? platform.Source?.File ?? platform.BoardName;
        if (platform is not NuttXPlatform { IsValidated: true })
            FlashLayoutValidator.ValidateDtbPartition(platform.Chip, dtb, sourceFile);

        if ((ulong)dtbBytes.Length > dtb.Size)
        {
            SourceRef dtbSrc = dtb.Source ?? new SourceRef(sourceFile, nameof(FirmwareDecl.Dtb));
            throw new InvalidDataException(
                $"{dtbSrc.File}:{dtbSrc.Member} OSCFG_CONFIG_MISSING: DTB for '{platform.BoardName}' ({dtbBytes.Length} bytes) exceeds Firmware.Dtb partition size ({dtb.Size} bytes).");
        }

        return IntelHexWriter.Format(dtb.Address, dtbBytes);
    }
}
