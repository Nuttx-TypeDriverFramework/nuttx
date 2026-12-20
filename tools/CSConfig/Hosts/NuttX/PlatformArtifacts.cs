using System.Text;
using CSConfig.Codegen;
using CSConfig.Hardware;

namespace CSConfig.NuttX;

public sealed record DerivedDtbArtifact(string FileStem, byte[] DtbBytes, string IntelHex);

public sealed class FirmwareArtifactBundle
{
    public HardwareProfile Profile { get; }
    public byte[] Fingerprint { get; }
    public string FingerprintHex { get; }
    public byte[] MainDtb { get; }
    public string MainHex { get; }
    public IReadOnlyList<DerivedDtbArtifact> Derived { get; }
    internal FirmwareEmitContext Context { get; }

    internal FirmwareArtifactBundle(
        HardwareProfile profile,
        byte[] fingerprint,
        string fingerprintHex,
        byte[] mainDtb,
        string mainHex,
        IReadOnlyList<DerivedDtbArtifact> derived,
        FirmwareEmitContext context)
    {
        ArgumentNullException.ThrowIfNull(profile);
        ArgumentNullException.ThrowIfNull(fingerprint);
        ArgumentNullException.ThrowIfNull(fingerprintHex);
        ArgumentNullException.ThrowIfNull(mainDtb);
        ArgumentNullException.ThrowIfNull(mainHex);
        ArgumentNullException.ThrowIfNull(derived);
        ArgumentNullException.ThrowIfNull(context);
        Profile = profile;
        Fingerprint = fingerprint;
        FingerprintHex = fingerprintHex;
        MainDtb = mainDtb;
        MainHex = mainHex;
        Derived = derived;
        Context = context;
    }
}

public static class PlatformArtifacts
{
    private static readonly UTF8Encoding Utf8NoBom = new(encoderShouldEmitUTF8Identifier: false);

    public static string OutputDirectory(string workspaceDirectory) =>
        Path.Combine(Path.GetFullPath(workspaceDirectory), "generated", "typed");

    public static FirmwareArtifactBundle BuildBundle(HardwareProfile profile)
    {
        ArgumentNullException.ThrowIfNull(profile);
        var ctx = FirmwareEmitContext.Create(profile);
        byte[] fingerprint = FirmwareFingerprintEmitter.ComputeBytes(ctx);
        string fingerprintHex = Convert.ToHexStringLower(fingerprint);
        byte[] mainClockHash = ClockHash.Compute(profile.MainPlatform);
        byte[] mainDtb = NuttXDtbEmitter.EmitDtb(profile.MainPlatform, fingerprint, mainClockHash);
        string mainHex = NuttXDtbEmitter.EmitHex(profile.MainPlatform, mainDtb);

        var derivedList = new List<DerivedDtbArtifact>(profile.DerivedBoards.Count);
        foreach (var derived in profile.DerivedBoards)
        {
            string stem = HardwareProfile.SanitizeFileName(derived.Platform.BoardName);
            byte[] derivedDtb = NuttXDtbEmitter.EmitDtb(derived.Platform, fingerprint, mainClockHash);
            string derivedHex = NuttXDtbEmitter.EmitHex(derived.Platform, derivedDtb);
            derivedList.Add(new DerivedDtbArtifact(stem, derivedDtb, derivedHex));
        }

        return new FirmwareArtifactBundle(
            profile,
            fingerprint,
            fingerprintHex,
            mainDtb,
            mainHex,
            derivedList,
            ctx);
    }

    public static void Write(string outputDirectory, HardwareProfile profile)
    {
        ArgumentNullException.ThrowIfNull(profile);
        Write(outputDirectory, BuildBundle(profile));
    }

    public static void Write(string outputDirectory, FirmwareArtifactBundle bundle)
    {
        ArgumentNullException.ThrowIfNull(bundle);
        string published = OutputDirectory(outputDirectory);

        ArtifactStaging.PublishDirectory(published, staging =>
        {
            string mainSourceFile = (bundle.Profile.MainPlatform as NuttXPlatform)?.SourceFile
                ?? bundle.Profile.MainPlatform.Source?.File
                ?? "board.cs";

            File.WriteAllText(
                Path.Combine(staging, "firmware_fingerprint.h"),
                FirmwareFingerprintEmitter.EmitHeader(bundle.Fingerprint),
                Utf8NoBom);
            File.WriteAllText(
                Path.Combine(staging, "devices.h"),
                DevicesHeaderEmitter.Emit(bundle.Context),
                Utf8NoBom);
            File.WriteAllText(
                Path.Combine(staging, "firmware_memory.ld"),
                FirmwareLayoutEmitter.EmitMemory(bundle.Profile),
                Utf8NoBom);
            File.WriteAllText(
                Path.Combine(staging, "firmware_layout.ld"),
                FirmwareLayoutEmitter.Emit(bundle.Profile),
                Utf8NoBom);
            File.WriteAllText(
                Path.Combine(staging, "typed_firmware.c"),
                TypedFirmwareEmitter.Emit(bundle.Context, checked((uint)bundle.MainDtb.Length)),
                Utf8NoBom);
            File.WriteAllText(
                Path.Combine(staging, "default_dtb.c"),
                DefaultDtbEmitter.Emit(bundle.MainDtb, mainSourceFile),
                Utf8NoBom);

            if (DerivedConstantsCheckEmitter.Emit(bundle.Context) is { } derivedChecks)
            {
                File.WriteAllText(
                    Path.Combine(staging, "derived_constants_check.c"),
                    derivedChecks,
                    Utf8NoBom);
            }

            File.WriteAllText(
                Path.Combine(staging, "onchip_heap_spec.json"),
                OnChipHeapSpecEmitter.Emit(bundle.Profile),
                Utf8NoBom);
            File.WriteAllText(
                Path.Combine(staging, "active_modules.txt"),
                bundle.Profile.ActiveModules.Count > 0
                    ? string.Join("\n", bundle.Profile.ActiveModules) + "\n"
                    : string.Empty,
                Utf8NoBom);
            File.WriteAllBytes(Path.Combine(staging, "board.dtb"), bundle.MainDtb);
            File.WriteAllText(Path.Combine(staging, "board-dtb.hex"), bundle.MainHex, Utf8NoBom);

            foreach (var derived in bundle.Derived)
            {
                File.WriteAllBytes(Path.Combine(staging, derived.FileStem + ".dtb"), derived.DtbBytes);
                File.WriteAllText(Path.Combine(staging, derived.FileStem + "-dtb.hex"), derived.IntelHex, Utf8NoBom);
            }

            WriteSdkAssemblies(staging, bundle.Profile.SdkAssemblies);
        }, retireOnFailure: true);
    }

    public static void WriteDtbBundle(string dtbDirectory, HardwareProfile profile)
    {
        ArgumentNullException.ThrowIfNull(profile);
        WriteDtbBundle(dtbDirectory, BuildBundle(profile));
    }

    public static void WriteDtbBundle(string dtbDirectory, FirmwareArtifactBundle bundle)
    {
        ArgumentNullException.ThrowIfNull(bundle);
        ArtifactStaging.PublishDirectory(dtbDirectory, staging =>
        {
            string mainStem = HardwareProfile.SanitizeFileName(bundle.Profile.MainPlatform.BoardName);
            File.WriteAllBytes(Path.Combine(staging, mainStem + ".dtb"), bundle.MainDtb);
            File.WriteAllText(Path.Combine(staging, mainStem + "-dtb.hex"), bundle.MainHex, Utf8NoBom);

            foreach (var derived in bundle.Derived)
            {
                File.WriteAllBytes(Path.Combine(staging, derived.FileStem + ".dtb"), derived.DtbBytes);
                File.WriteAllText(Path.Combine(staging, derived.FileStem + "-dtb.hex"), derived.IntelHex, Utf8NoBom);
            }

            WriteSdkAssemblies(staging, bundle.Profile.SdkAssemblies);
        }, retireOnFailure: true);
    }

    private static void WriteSdkAssemblies(string stagingDirectory, IReadOnlyList<SdkAssemblyArtifact> sdkAssemblies)
    {
        if (sdkAssemblies.Count == 0)
            return;

        string sdkDir = Path.Combine(stagingDirectory, "board-sdk");
        Directory.CreateDirectory(sdkDir);
        foreach (var artifact in sdkAssemblies)
        {
            if (string.IsNullOrWhiteSpace(artifact.FileName) || string.IsNullOrWhiteSpace(artifact.SourcePath))
                continue;
            File.Copy(artifact.SourcePath, Path.Combine(sdkDir, artifact.FileName), overwrite: true);
        }
    }

    public static void Invalidate(string outputDirectory)
    {
        ArtifactStaging.InvalidateDirectory(OutputDirectory(outputDirectory));
    }
}
