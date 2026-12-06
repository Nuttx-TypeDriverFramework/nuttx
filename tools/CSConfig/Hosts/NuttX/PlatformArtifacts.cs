using System.Text;
using CSConfig.Codegen;

namespace CSConfig.NuttX;

public static class PlatformArtifacts
{
    private static readonly UTF8Encoding Utf8NoBom = new(encoderShouldEmitUTF8Identifier: false);

    public static string OutputDirectory(string workspaceDirectory) =>
        Path.Combine(Path.GetFullPath(workspaceDirectory), "generated", "typed");

    public static void Write(string outputDirectory, HardwareProfile profile)
    {
        ArgumentNullException.ThrowIfNull(profile);
        string generatedParent = Path.Combine(Path.GetFullPath(outputDirectory), "generated");
        string published = Path.Combine(generatedParent, "typed");
        string lockFile = Path.Combine(generatedParent, ".typed-publish.lock");

        ArtifactStaging.PublishDirectory(published, staging =>
        {
            byte[] fingerprint = FirmwareFingerprintEmitter.ComputeBytes(profile);
            byte[] mainDtb = NuttXDtbEmitter.EmitDtb(profile.MainPlatform, fingerprint);
            string mainHex = NuttXDtbEmitter.EmitHex(profile.MainPlatform, mainDtb);

            File.WriteAllText(
                Path.Combine(staging, "firmware_fingerprint.h"),
                FirmwareFingerprintEmitter.EmitHeader(profile),
                Utf8NoBom);
            File.WriteAllText(
                Path.Combine(staging, "devices.h"),
                DevicesHeaderEmitter.Emit(profile),
                Utf8NoBom);
            File.WriteAllText(
                Path.Combine(staging, "firmware_memory.ld"),
                FirmwareLayoutEmitter.EmitMemory(profile),
                Utf8NoBom);
            File.WriteAllText(
                Path.Combine(staging, "firmware_layout.ld"),
                FirmwareLayoutEmitter.Emit(profile),
                Utf8NoBom);
            File.WriteAllText(
                Path.Combine(staging, "typed_firmware.c"),
                TypedFirmwareEmitter.Emit(profile, mainDtb, fingerprint),
                Utf8NoBom);
            File.WriteAllText(
                Path.Combine(staging, "onchip_heap_spec.json"),
                OnChipHeapSpecEmitter.Emit(profile),
                Utf8NoBom);
            File.WriteAllBytes(Path.Combine(staging, "board.dtb"), mainDtb);
            File.WriteAllText(Path.Combine(staging, "board-dtb.hex"), mainHex, Utf8NoBom);

            foreach (var derived in profile.DerivedBoards)
            {
                string stem = HardwareProfile.SanitizeFileName(derived.Platform.BoardName);
                byte[] derivedDtb = NuttXDtbEmitter.EmitDtb(derived.Platform, fingerprint);
                string derivedHex = NuttXDtbEmitter.EmitHex(derived.Platform, derivedDtb);
                File.WriteAllBytes(Path.Combine(staging, stem + ".dtb"), derivedDtb);
                File.WriteAllText(Path.Combine(staging, stem + "-dtb.hex"), derivedHex, Utf8NoBom);
            }
        }, lockFilePath: lockFile, retireOnFailure: true);
    }

    public static void WriteDtbBundle(string dtbDirectory, HardwareProfile profile)
    {
        ArgumentNullException.ThrowIfNull(profile);
        string published = Path.GetFullPath(dtbDirectory);
        string parent = Path.GetDirectoryName(published) ?? published;
        string lockFile = Path.Combine(parent, ".dtb-publish.lock");

        ArtifactStaging.PublishDirectory(published, staging =>
        {
            byte[] fingerprint = FirmwareFingerprintEmitter.ComputeBytes(profile);
            string mainStem = HardwareProfile.SanitizeFileName(profile.MainPlatform.BoardName);
            byte[] mainDtb = NuttXDtbEmitter.EmitDtb(profile.MainPlatform, fingerprint);
            string mainHex = NuttXDtbEmitter.EmitHex(profile.MainPlatform, mainDtb);

            File.WriteAllBytes(Path.Combine(staging, mainStem + ".dtb"), mainDtb);
            File.WriteAllText(Path.Combine(staging, mainStem + "-dtb.hex"), mainHex, Utf8NoBom);
            if (!string.Equals(mainStem, "board", StringComparison.OrdinalIgnoreCase))
            {
                File.WriteAllBytes(Path.Combine(staging, "board.dtb"), mainDtb);
                File.WriteAllText(Path.Combine(staging, "board-dtb.hex"), mainHex, Utf8NoBom);
            }

            foreach (var derived in profile.DerivedBoards)
            {
                string stem = HardwareProfile.SanitizeFileName(derived.Platform.BoardName);
                byte[] derivedDtb = NuttXDtbEmitter.EmitDtb(derived.Platform, fingerprint);
                string derivedHex = NuttXDtbEmitter.EmitHex(derived.Platform, derivedDtb);
                File.WriteAllBytes(Path.Combine(staging, stem + ".dtb"), derivedDtb);
                File.WriteAllText(Path.Combine(staging, stem + "-dtb.hex"), derivedHex, Utf8NoBom);
            }
        }, lockFilePath: lockFile, retireOnFailure: true);
    }

    public static void Invalidate(string outputDirectory)
    {
        string generatedParent = Path.Combine(Path.GetFullPath(outputDirectory), "generated");
        string published = Path.Combine(generatedParent, "typed");
        string lockFile = Path.Combine(generatedParent, ".typed-publish.lock");
        ArtifactStaging.InvalidateDirectory(published, lockFilePath: lockFile);
    }
}
