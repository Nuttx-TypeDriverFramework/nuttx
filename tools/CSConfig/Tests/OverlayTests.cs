#:project ../Config/CSConfig.Config.csproj
#:project ../Hardware/CSConfig.Hardware.csproj
#:project ../Codegen/CSConfig.Codegen.csproj
#:project ../Hosting/CSConfig.Hosting.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
#:project ../../../../modules/ST/soc/stm32/h7/host/Stm32H7Host.csproj
#:property PublishAot=false
using System.Diagnostics;
using System.Reflection;
using System.Reflection.Metadata;
using System.Reflection.PortableExecutable;
using System.Runtime.CompilerServices;
using System.Runtime.Loader;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;
using CSConfig.Codegen;
using CSConfig.Config;
using CSConfig.Hardware;
using CSConfig.Hosting;
using CSConfig.NuttX;
using CSConfig.NuttX.Families;
using CSConfig.NuttX.Families.Usb;
using CSConfig.Runtime;
using ST.STM32.STM32H7;
using ST.STM32.STM32H7.Host;
using ST.STM32.STM32H7.STM32H723;

string repoRoot = ResolveRepoRoot(args);
string h723BoardManifest = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "module.json");
string h723SocManifest = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "module.json");
var rootTemp = Directory.CreateTempSubdirectory("csconfig-overlay-tests-");

try
{
    Console.WriteLine("=== [1/7] Recursive ArtifactStaging.PublishDirectory & InvalidateDirectory ===");
    RunArtifactStagingTests(Path.Combine(rootTemp.FullName, "staging"));

    Console.WriteLine("=== [2/7] Dual Pure-IL/R2R Cache, Warm-Cache BoardTreeLoader, board-sdk/ & Recursive FirmwareGenerator ===");
    string publishedSdkDir = RunBoardSdkAndCacheTests(
        Path.Combine(rootTemp.FullName, "sdk-cache"),
        repoRoot,
        h723BoardManifest,
        h723SocManifest,
        out byte[] h723BaseDtb,
        out byte[] h723DerivedDtb,
        out HardwareProfile h723Profile);

    Console.WriteLine("=== [3/7] SdkAssemblyLoadContext Multi-Hash & PluginLoadContext vs --host none Isolation ===");
    RunAlcIsolationTests(Path.Combine(rootTemp.FullName, "alc"), publishedSdkDir, repoRoot);

    Console.WriteLine("=== [4/7] ClockHash Consistency, g_os_aliases .compatible & STM32H7_PIN_SPEC_EXTI Bit 22 ===");
    RunWireContractTests(h723Profile, h723BaseDtb, h723DerivedDtb);

    Console.WriteLine("=== [5/7] Standalone compile-dtb CLI (--host none, auto-discover, --host nuttx, --help, errors) ===");
    RunCliAndStandaloneTests(Path.Combine(rootTemp.FullName, "cli"), repoRoot, publishedSdkDir, h723BaseDtb);

    Console.WriteLine("=== [6/7] Exhaustive --base-board OverlayDefinition Positive & Negative Validation Matrix ===");
    RunOverlayValidationMatrix(Path.Combine(rootTemp.FullName, "matrix"), publishedSdkDir, h723BaseDtb);

    Console.WriteLine("=== [7/7] Cross-Release Portability & Malformed Overlay FdtDecoder Guards ===");
    RunCrossReleaseAndFdtDecoderTests();

    Console.WriteLine("ALL OverlayTests (7/7 groups) PASSED.");
}
finally
{
    TryDeleteDirectory(rootTemp.FullName);
}

static void RunArtifactStagingTests(string workDir)
{
    string published = Path.Combine(workDir, "published");
    string lockFile = Path.Combine(workDir, "pub.lock");

    // 1. Initial recursive publish (top-level + nested subdirs).
    ArtifactStaging.PublishDirectory(published, stage =>
    {
        File.WriteAllText(Path.Combine(stage, "top.txt"), "top-v1\n", new UTF8Encoding(false));
        Directory.CreateDirectory(Path.Combine(stage, "board-sdk", "nested"));
        File.WriteAllBytes(Path.Combine(stage, "board-sdk", "a.dll"), [1, 2, 3, 4]);
        File.WriteAllText(Path.Combine(stage, "board-sdk", "nested", "b.txt"), "nested-v1\n", new UTF8Encoding(false));
    }, lockFile);

    Check(File.ReadAllText(Path.Combine(published, "top.txt")) == "top-v1\n", "Recursive publish missed top.txt.");
    Check(File.ReadAllBytes(Path.Combine(published, "board-sdk", "a.dll")).SequenceEqual(new byte[] { 1, 2, 3, 4 }),
        "Recursive publish missed board-sdk/a.dll.");
    Check(File.ReadAllText(Path.Combine(published, "board-sdk", "nested", "b.txt")) == "nested-v1\n",
        "Recursive publish missed board-sdk/nested/b.txt.");
    Check(Directory.GetDirectories(workDir, ".published-*").Length == 0 &&
          Directory.GetDirectories(workDir).Length == 1,
        "PublishDirectory left temporary staging directory behind.");

    // 2. Write-If-Changed preserves exact mtime on both top-level and nested unchanged files.
    DateTime topMtime = File.GetLastWriteTimeUtc(Path.Combine(published, "top.txt"));
    DateTime nestedMtime = File.GetLastWriteTimeUtc(Path.Combine(published, "board-sdk", "a.dll"));
    Thread.Sleep(35);
    ArtifactStaging.PublishDirectory(published, stage =>
    {
        File.WriteAllText(Path.Combine(stage, "top.txt"), "top-v1\n", new UTF8Encoding(false));
        Directory.CreateDirectory(Path.Combine(stage, "board-sdk", "nested"));
        File.WriteAllBytes(Path.Combine(stage, "board-sdk", "a.dll"), [1, 2, 3, 4]);
        File.WriteAllText(Path.Combine(stage, "board-sdk", "nested", "b.txt"), "nested-v1\n", new UTF8Encoding(false));
    }, lockFile);

    Check(File.GetLastWriteTimeUtc(Path.Combine(published, "top.txt")) == topMtime,
        "Unchanged top-level file mtime must be preserved.");
    Check(File.GetLastWriteTimeUtc(Path.Combine(published, "board-sdk", "a.dll")) == nestedMtime,
        "Unchanged nested file mtime must be preserved.");

    // 3. Stale nested file removal + bottom-up empty subdirectory pruning.
    ArtifactStaging.PublishDirectory(published, stage =>
    {
        File.WriteAllText(Path.Combine(stage, "top.txt"), "top-v1\n", new UTF8Encoding(false));
        Directory.CreateDirectory(Path.Combine(stage, "board-sdk"));
        File.WriteAllBytes(Path.Combine(stage, "board-sdk", "a.dll"), [9, 8, 7, 6]);
    }, lockFile);

    Check(!File.Exists(Path.Combine(published, "board-sdk", "nested", "b.txt")),
        "Stale nested file must be deleted.");
    Check(!Directory.Exists(Path.Combine(published, "board-sdk", "nested")),
        "Empty stale subdirectory must be pruned bottom-up.");
    Check(File.ReadAllBytes(Path.Combine(published, "board-sdk", "a.dll")).SequenceEqual(new byte[] { 9, 8, 7, 6 }),
        "Modified nested file must be updated.");

    // 4. File-vs-directory collision replacement (both directions).
    ArtifactStaging.PublishDirectory(published, stage =>
    {
        Directory.CreateDirectory(Path.Combine(stage, "top.txt"));
        File.WriteAllText(Path.Combine(stage, "top.txt", "child.txt"), "now-dir\n", new UTF8Encoding(false));
        File.WriteAllText(Path.Combine(stage, "board-sdk"), "now-file\n", new UTF8Encoding(false));
    }, lockFile);

    Check(Directory.Exists(Path.Combine(published, "top.txt")) &&
          File.ReadAllText(Path.Combine(published, "top.txt", "child.txt")) == "now-dir\n",
        "Replacing existing file with directory failed.");
    Check(File.Exists(Path.Combine(published, "board-sdk")) &&
          File.ReadAllText(Path.Combine(published, "board-sdk")) == "now-file\n",
        "Replacing existing directory with file failed.");

    // 5. InvalidateDirectory removes nested tree completely.
    ArtifactStaging.InvalidateDirectory(published, lockFile);
    Check(!Directory.Exists(published), "InvalidateDirectory must remove published directory recursively.");
}

static string RunBoardSdkAndCacheTests(
    string workDir,
    string repoRoot,
    string boardManifest,
    string socManifest,
    out byte[] h723BaseDtb,
    out byte[] h723DerivedDtb,
    out HardwareProfile h723Profile)
{
    string? prevCache = CSConfigCache.ActiveWorkspaceCacheDir;
    string isolatedCache = Path.Combine(workDir, ".cache");
    CSConfigCache.ActiveWorkspaceCacheDir = isolatedCache;
    try
    {
        // Cold load populates dual pure-IL + R2R cache and SdkAssemblies.
        var coldProfile = BoardTreeLoader.Load(boardManifest, socManifest);
        h723Profile = coldProfile;

        string[] expectedDlls =
        [
            "ICS.stm32h723zg.board.dll",
            "Memory.w25qxx.device.dll",
            "Network.yt8512h.device.dll",
            "ST.stm32h7.soc.dll"
        ];
        Check(coldProfile.SdkAssemblies.Select(a => a.FileName).OrderBy(n => n, StringComparer.Ordinal).SequenceEqual(expectedDlls, StringComparer.Ordinal),
            $"Cold load SdkAssemblies mismatch: [{string.Join(", ", coldProfile.SdkAssemblies.Select(a => a.FileName))}].");

        // Verify every published SDK DLL is strictly pure-IL (ILOnly set, ManagedNativeHeader absent -> NOT R2R).
        var coldBytes = new Dictionary<string, byte[]>(StringComparer.Ordinal);
        foreach (var sdk in coldProfile.SdkAssemblies)
        {
            Check(File.Exists(sdk.SourcePath), $"SDK source path does not exist: {sdk.SourcePath}");
            AssertPureIlAssembly(sdk.SourcePath, expectedSimpleName: Path.GetFileNameWithoutExtension(sdk.FileName));
            coldBytes[sdk.FileName] = File.ReadAllBytes(sdk.SourcePath);
        }

        // Verify main-vs-derived split: ICS.stm32h723zg.board.dll contains ONLY IcsStm32H723ZgBoard
        // (never IcsStm32H723ZgBoardB) AND declares InternalsVisibleTo("ICS.stm32h723zg.derived").
        string boardDllPath = coldProfile.SdkAssemblies.Single(a => a.FileName == "ICS.stm32h723zg.board.dll").SourcePath;
        AssertBoardDllMainOnlyAndIvt(boardDllPath, "IcsStm32H723ZgBoard", "IcsStm32H723ZgBoardB", "ICS.stm32h723zg.derived");
        Check(coldProfile.DerivedBoards.Count == 1 && coldProfile.DerivedBoards[0].Board.Name == "ics-stm32h723zg-b",
            "Derived board ics-stm32h723zg-b must still load via DerivedAlc with InternalsVisibleTo.");

        // Warm load hits TryHitSocStat + cache and still returns byte-identical pure-IL SdkAssemblies.
        var warmProfile = BoardTreeLoader.Load(boardManifest, socManifest);
        Check(warmProfile.SdkAssemblies.Count == expectedDlls.Length,
            "Warm cache hit must still populate all SdkAssemblies.");
        foreach (var sdk in warmProfile.SdkAssemblies)
        {
            byte[] warmData = File.ReadAllBytes(sdk.SourcePath);
            Check(warmData.SequenceEqual(coldBytes[sdk.FileName]),
                $"Warm load pure-IL SDK '{sdk.FileName}' differed from cold load.");
        }

        // Deleting pure-IL SoC DLL while keeping R2R DLL must cause TryHitSocStat to miss and rebuild both cleanly!
        string socIlPath = warmProfile.SdkAssemblies.Single(a => a.FileName == "ST.stm32h7.soc.dll").SourcePath;
        File.Delete(socIlPath);
        Check(!File.Exists(socIlPath), "Sanity check: failed to delete soc pure-IL DLL.");
        var rebuiltProfile = BoardTreeLoader.Load(boardManifest, socManifest);
        string rebuiltSocIlPath = rebuiltProfile.SdkAssemblies.Single(a => a.FileName == "ST.stm32h7.soc.dll").SourcePath;
        Check(File.Exists(rebuiltSocIlPath), "BoardTreeLoader must rebuild missing pure-IL SoC DLL on TryHitSocStat miss.");
        AssertPureIlAssembly(rebuiltSocIlPath, "ST.stm32h7.soc");

        // Publish artifacts via PlatformArtifacts.Write AND WriteDtbBundle, verifying board-sdk/*.dll.
        string outDir = Path.Combine(workDir, "ws");
        PlatformArtifacts.Write(outDir, warmProfile);
        string genTyped = Path.Combine(outDir, "generated", "typed");
        string genSdkDir = Path.Combine(genTyped, "board-sdk");
        Check(Directory.Exists(genSdkDir), "PlatformArtifacts.Write must publish generated/typed/board-sdk/.");
        Check(Directory.GetFiles(genSdkDir).Select(Path.GetFileName).OrderBy(n => n, StringComparer.Ordinal).SequenceEqual(expectedDlls, StringComparer.Ordinal),
            "generated/typed/board-sdk/ contents mismatch.");

        string bundleDir = Path.Combine(workDir, "dtb-bundle");
        PlatformArtifacts.WriteDtbBundle(bundleDir, warmProfile);
        string bundleSdkDir = Path.Combine(bundleDir, "board-sdk");
        Check(Directory.Exists(bundleSdkDir) &&
              Directory.GetFiles(bundleSdkDir).Select(Path.GetFileName).OrderBy(n => n, StringComparer.Ordinal).SequenceEqual(expectedDlls, StringComparer.Ordinal),
            "PlatformArtifacts.WriteDtbBundle must publish dtb/board-sdk/*.dll.");

        // In-memory profile (empty SdkAssemblies) must omit board-sdk/ cleanly.
        string memOutDir = Path.Combine(workDir, "in-mem-ws");
        var inMemProfile = HardwareProfile.From(warmProfile.MainBoard, mainSourceFile: "devicetree/board.cs");
        Check(inMemProfile.SdkAssemblies.Count == 0, "In-memory HardwareProfile.From must default to empty SdkAssemblies.");
        PlatformArtifacts.Write(memOutDir, inMemProfile);
        Check(!Directory.Exists(Path.Combine(memOutDir, "generated", "typed", "board-sdk")),
            "In-memory profile with empty SdkAssemblies must omit board-sdk/.");

        // Recursive NuttXFirmwareGenerator.Generate() & ComputeInputsDigest() drift detection on board-sdk/*.dll.
        string fwWsDir = Path.Combine(workDir, "fw-gen-ws");
        Directory.CreateDirectory(fwWsDir);
        var loadedHw = NuttXHardwareLoader.Instance.Load(new HardwareLoadRequest(
            BoardManifestPath: boardManifest,
            SocManifestPath: socManifest,
            ConfigName: "ics-stm32h723zg:nsh"));
        string baselinePath = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "configs", "nsh.csconfig");
        var model = BoardProfiles.LoadBoard(Path.Combine(repoRoot, "nuttx"), "ics-stm32h723zg:nsh", warmProfile, baseline: baselinePath);
        Check(model.Find("OS_PLATFORM_OVERLAY_MAX_BYTES").Value == "16384" &&
              model.Find("OS_PLATFORM_OVERLAY_MAX_DEVICES").Value == "64",
            "Sidecar CSConfig.cs must expose OS_PLATFORM_OVERLAY_MAX_BYTES=16384 and OS_PLATFORM_OVERLAY_MAX_DEVICES=64.");
        var session = new TestWorkspaceSession(fwWsDir, repoRoot);
        var genResult = NuttXFirmwareGenerator.Instance.Generate(new FirmwareGenerationRequest(session, model, loadedHw));
        Check(genResult.GeneratedFiles.Any(f => f.Replace('\\', '/').EndsWith("board-sdk/ICS.stm32h723zg.board.dll", StringComparison.Ordinal)),
            "NuttXFirmwareGenerator.Generate() must include board-sdk/*.dll in GeneratedFiles.");

        string digest1 = NuttXFirmwareGenerator.Instance.ComputeInputsDigest(session);
        string fwSdkBoardDll = Path.Combine(PlatformArtifacts.OutputDirectory(fwWsDir), "board-sdk", "ICS.stm32h723zg.board.dll");
        byte[] origBoardDll = File.ReadAllBytes(fwSdkBoardDll);
        File.WriteAllBytes(fwSdkBoardDll, [.. origBoardDll, 0x00]);
        string digest2 = NuttXFirmwareGenerator.Instance.ComputeInputsDigest(session);
        Check(!string.Equals(digest1, digest2, StringComparison.Ordinal),
            "ComputeInputsDigest must detect byte drift inside generated/typed/board-sdk/*.dll.");

        h723BaseDtb = File.ReadAllBytes(Path.Combine(genTyped, "board.dtb"));
        h723DerivedDtb = File.ReadAllBytes(Path.Combine(genTyped, "ics-stm32h723zg-b.dtb"));

        // Copy published board-sdk to a stable directory outside the isolated cache for downstream tests.
        string stableSdkDir = Path.Combine(workDir, "published-sdk");
        Directory.CreateDirectory(stableSdkDir);
        foreach (string f in Directory.GetFiles(genSdkDir))
            File.Copy(f, Path.Combine(stableSdkDir, Path.GetFileName(f)), overwrite: true);
        return stableSdkDir;
    }
    finally
    {
        CSConfigCache.ActiveWorkspaceCacheDir = prevCache;
    }
}

static void RunAlcIsolationTests(string workDir, string publishedSdkDir, string repoRoot)
{
    Directory.CreateDirectory(workDir);

    // 1. Two distinct pure-IL assemblies with identical simple name ("DualTest.board") loaded simultaneously
    // into SdkAssemblyLoadContext must NOT collide and must return distinct types.
    byte[] EmitMiniBoard(string boardName)
    {
        string src = $$"""
            using System.Collections.Generic;
            using CSConfig.Hardware;
            namespace DualBoardTest;
            public sealed class MiniChip : IChip
            {
                public string Name => "MINI_PART";
                public string Architecture => "arm";
                public IReadOnlyDictionary<string, string> Identity { get; } = new Dictionary<string, string>();
                public IReadOnlyList<MemoryWindow> MemoryWindows { get; } = [new("RAM", 0x20000000UL, 0x20000000UL, 65536UL, 1UL, MemoryAccess.ReadWrite, CachePolicy.None, 0u)];
                public IReadOnlyList<IProviderNode> Providers => [];
            }
            public sealed record MiniClk : IClockPlan
            {
                public ulong SystemClockHz => 100_000_000UL;
                public CValue Config => new CInt(100_000_000UL, CIntKind.U32);
                public void Validate(ValidationContext ctx, IChip chip) { }
            }
            public sealed class MiniBoard : BoardDefinition
            {
                public override string Name => "{{boardName}}";
                public override IChip Chip { get; } = new MiniChip();
                public override IClockPlan Clock { get; } = new MiniClk();
                public override IEnumerable<IDeviceNode> Devices => [];
                public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x20000000, 16 * 1024) };
            }
            """;
        using var ms = new MemoryStream();
        RoslynCompiler.EmitAssemblyFromFiles(
            "DualTest.board",
            [("board.cs", src)],
            [typeof(IChip).Assembly.Location],
            ms);
        return ms.ToArray();
    }

    byte[] peA = EmitMiniBoard("dual-a");
    byte[] peB = EmitMiniBoard("dual-b");
    string hashA = SdkAssemblyLoadContext.ComputeBytesHash(peA);
    string hashB = SdkAssemblyLoadContext.ComputeBytesHash(peB);
    Check(hashA != hashB, "Distinct boards must yield distinct byte hashes.");

    var (asmA, _) = SdkAssemblyLoadContext.GetOrLoadBoardFromBytes(AssemblyLoadContext.Default, peA, hashA, []);
    var (asmB, _) = SdkAssemblyLoadContext.GetOrLoadBoardFromBytes(AssemblyLoadContext.Default, peB, hashB, []);
    Check(!ReferenceEquals(asmA, asmB), "Two different hashes of same assembly name must load in isolated ALCs.");
    var boardA = (BoardDefinition)Activator.CreateInstance(asmA.GetType("DualBoardTest.MiniBoard")!)!;
    var boardB = (BoardDefinition)Activator.CreateInstance(asmB.GetType("DualBoardTest.MiniBoard")!)!;
    Check(boardA.Name == "dual-a" && boardB.Name == "dual-b",
        "Isolated BoardAlcs must instantiate independent BoardDefinition types.");

    // 1b. SdkAssemblyLoadContext.LoadOverlayFromBytes simple-name collision guard & pinning precedence (P2-1).
    {
        string peAPath = Path.Combine(workDir, "dual_a_ref.dll");
        File.WriteAllBytes(peAPath, peA);
        byte[] ovRefPe;
        using (var ms = new MemoryStream())
        {
            RoslynCompiler.EmitAssemblyFromFiles(
                "DualTest.overlay",
                [("ov.cs", """
                    using System;
                    using DualBoardTest;
                    public static class DualOverlayProbe
                    {
                        public static Type BaseBoardType => typeof(MiniBoard);
                    }
                    """ + "\n")],
                [typeof(IChip).Assembly.Location, peAPath],
                ms,
                systemReferencesOnly: true);
            ovRefPe = ms.ToArray();
        }
        string ovHash = SdkAssemblyLoadContext.ComputeBytesHash(ovRefPe);

        // Collision between baseBoardAssembly (asmA) and distinct pinnedDeps entry (asmB) sharing "DualTest.board".
        bool threwBaseCollision = false;
        try
        {
            _ = SdkAssemblyLoadContext.LoadOverlayFromBytes(
                AssemblyLoadContext.Default,
                ovRefPe,
                ovHash + "-collision",
                asmA,
                [asmB]);
        }
        catch (InvalidDataException ex)
        {
            Check(ex.Message.Contains("collides on simple name with base board assembly", StringComparison.Ordinal),
                $"Unexpected base/pinnedDeps collision message: {ex.Message}");
            threwBaseCollision = true;
        }
        Check(threwBaseCollision, "LoadOverlayFromBytes must reject distinct pinnedDeps assembly colliding with baseBoardAssembly.");

        // Duplicate simple name across distinct pinnedDeps entries must also throw InvalidDataException.
        byte[] otherBoardPe = EmitMiniBoard("dual-other");
        var (otherAsm, _) = SdkAssemblyLoadContext.GetOrLoadBoardFromBytes(
            AssemblyLoadContext.Default,
            otherBoardPe,
            SdkAssemblyLoadContext.ComputeBytesHash(otherBoardPe),
            []);
        string distinctDepPath = Path.Combine(workDir, "distinct_base.dll");
        using (var fs = File.Create(distinctDepPath))
        {
            RoslynCompiler.EmitAssemblyFromFiles(
                "DistinctBase.board",
                [("db.cs", "public static class DistinctBaseMarker {}\n")],
                [],
                fs,
                systemReferencesOnly: true);
        }
        byte[] distinctBaseBytes = File.ReadAllBytes(distinctDepPath);
        var (distinctBaseAsm, _) = SdkAssemblyLoadContext.GetOrLoadBoardFromBytes(
            AssemblyLoadContext.Default,
            distinctBaseBytes,
            SdkAssemblyLoadContext.ComputeBytesHash(distinctBaseBytes),
            []);

        bool threwDupPinned = false;
        try
        {
            _ = SdkAssemblyLoadContext.LoadOverlayFromBytes(
                AssemblyLoadContext.Default,
                ovRefPe,
                ovHash + "-dup-dep",
                distinctBaseAsm,
                [asmA, otherAsm]);
        }
        catch (InvalidDataException ex)
        {
            Check(ex.Message.Contains("Duplicate pinned dependency assembly simple name", StringComparison.Ordinal),
                $"Unexpected duplicate pinnedDeps message: {ex.Message}");
            threwDupPinned = true;
        }
        Check(threwDupPinned, "LoadOverlayFromBytes must reject distinct pinnedDeps entries sharing a simple name.");

        // Same reference in pinnedDeps as baseBoardAssembly is allowed and resolves to exact baseBoardAssembly type.
        Assembly loadedOv = SdkAssemblyLoadContext.LoadOverlayFromBytes(
            AssemblyLoadContext.Default,
            ovRefPe,
            ovHash + "-same-ref",
            asmA,
            [asmA]);
        Type resolvedBaseType = (Type)loadedOv.GetType("DualOverlayProbe")!.GetProperty("BaseBoardType")!.GetValue(null)!;
        Check(ReferenceEquals(resolvedBaseType, asmA.GetType("DualBoardTest.MiniBoard")),
            "OverlayAlc must resolve base board types to exact pinned baseBoardAssembly instance.");
    }

    // 2. PluginLoadContext (CSConfig.NuttX.dll loaded via HostPluginLoader) vs AssemblyLoadContext.Default (--host none).
    string pluginArtifacts = Path.Combine(workDir, "plugin-artifacts");
    RunProcessOrThrow(
        "dotnet",
        ["build", Path.Combine(repoRoot, "nuttx", "tools", "CSConfig", "Hosts", "NuttX", "CSConfig.NuttX.csproj"),
         "-c", "Debug", $"-p:ArtifactsPath={pluginArtifacts}", "--nologo", "-v", "quiet"],
        repoRoot);

    string pluginDll = Path.Combine(pluginArtifacts, "bin", "CSConfig.NuttX", "debug", "CSConfig.NuttX.dll");
    var pluginAdapter = HostPluginLoader.TryDiscover(pluginDll)
        ?? throw new InvalidOperationException($"HostPluginLoader failed to discover {pluginDll}.");
    var pluginPolicy = pluginAdapter.FirmwareGenerator.CreateDtbCompilePolicy()
        ?? throw new InvalidOperationException("NuttX plugin must provide an IDtbCompilePolicy.");
    Check(!ReferenceEquals(pluginPolicy.HostLoadContext, AssemblyLoadContext.Default),
        "HostPluginLoader must load CSConfig.NuttX into a dedicated PluginLoadContext.");

    // Load the exact same ST.stm32h7.soc.dll under PluginLoadContext AND verify it binds against the plugin's CSConfig.NuttX!
    string socDll = Path.Combine(publishedSdkDir, "ST.stm32h7.soc.dll");
    byte[] socBytes = File.ReadAllBytes(socDll);
    string socHash = SdkAssemblyLoadContext.ComputeBytesHash(socBytes);
    var socUnderDefault = SdkAssemblyLoadContext.GetOrLoadSdkFromBytes(AssemblyLoadContext.Default, "soc", socBytes, socHash, []);
    var socUnderPlugin = SdkAssemblyLoadContext.GetOrLoadSdkFromBytes(pluginPolicy.HostLoadContext, "soc", socBytes, socHash, []);
    Check(!ReferenceEquals(socUnderDefault, socUnderPlugin),
        "SdkAssemblyLoadContext must isolate identical SDK bytes across distinct parentHostAlc instances.");

    // Compile a real STM32H723 overlay using the plugin-hosted IDtbCompilePolicy to verify end-to-end PluginLoadContext type identity!
    string ovSrc = Path.Combine(workDir, "plugin_overlay.cs");
    File.WriteAllText(ovSrc, """
        using System.Collections.Generic;
        using CSConfig.Hardware;
        using ST.STM32.STM32H7;
        using ST.STM32.STM32H7.Host;
        using ST.STM32.STM32H7.STM32H723;

        public sealed class PluginTestOverlay : OverlayDefinition
        {
            public override string Name => "plugin-test-overlay";
            public override IEnumerable<IDeviceNode> GetDevices(BoardDefinition baseBoard)
            {
                var h7 = (PartSelection)baseBoard.Chip;
                yield return Gpio.Led("plug_led", h7.PB0.ActiveHigh());
            }
            public override Aliases GetAliases(BoardDefinition baseBoard) => [Alias.Bind("plug_led_alias", "plug_led")];
        }
        """ + "\n", new UTF8Encoding(false));

    string pluginOvDtb = Path.Combine(workDir, "plugin_overlay.dtb");
    var pluginRes = StandaloneDtbCompiler.Compile(new DtbCompileRequest(
        SourcePath: ovSrc,
        OutputDtbPath: pluginOvDtb,
        BaseBoardDllPath: Path.Combine(publishedSdkDir, "ICS.stm32h723zg.board.dll"),
        Policy: pluginPolicy));
    Check(pluginRes.IsOverlay && File.Exists(pluginOvDtb), "PluginLoadContext overlay compile failed.");
}

static void RunWireContractTests(HardwareProfile profile, byte[] baseDtb, byte[] derivedDtb)
{
    // 1. ClockHash parity across all 4 emit sites: BuildBundle (main + derived), EmitDtb, ValidateDtbBudget, Fingerprint.
    byte[] expectedClockHash = ClockHash.Compute(profile.MainPlatform);
    string expectedClockHex = Convert.ToHexStringLower(expectedClockHash);
    Check(expectedClockHash.Length == 32 && expectedClockHex != new string('0', 64),
        "ClockHash.Compute must produce 32 non-zero bytes.");

    using (var baseDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(baseDtb)))
    using (var derivedDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(derivedDtb)))
    {
        var baseProps = baseDoc.RootElement.GetProperty("root").GetProperty("properties");
        var derivedProps = derivedDoc.RootElement.GetProperty("root").GetProperty("properties");

        string? baseClockHex = baseProps.GetProperty("clock-hash").GetProperty("hex").GetString();
        string? derivedClockHex = derivedProps.GetProperty("clock-hash").GetProperty("hex").GetString();
        Check(baseClockHex == expectedClockHex,
            $"Base DTB clock-hash mismatch: got '{baseClockHex}', expected '{expectedClockHex}'.");
        Check(derivedClockHex == expectedClockHex,
            $"Derived DTB clock-hash must match mainPlatform clock-hash: got '{derivedClockHex}', expected '{expectedClockHex}'.");
    }

    byte[] directDerivedDtb = NuttXDtbEmitter.EmitDtb(profile, profile.DerivedBoards[0].Platform);
    Check(directDerivedDtb.SequenceEqual(derivedDtb),
        "NuttXDtbEmitter.EmitDtb(profile, derivedPlatform) must match PlatformArtifacts.BuildBundle byte-for-byte.");

    // 2. g_os_aliases[] C emission appends .compatible as the LAST field (.compatible = NULL for family aliases,
    //    .compatible = "<compat>" for NoneFamily SupportsAlias=true aliases).
    string h723FwC = TypedFirmwareEmitter.Emit(profile, (uint)baseDtb.Length);
    Check(h723FwC.Contains("{ .alias = \"debug\", .family = OS_FAMILY_UART, .optional = false, .target = NULL, .compatible = NULL }", StringComparison.Ordinal),
        "g_os_aliases[] must emit .compatible = NULL as the last field on family aliases.");

    var noneAliasProfile = HardwareProfile.From(new NoneAliasCompatBoard());
    byte[] noneAliasDtb = PlatformDtbWriter.Write(
        noneAliasProfile.MainPlatform,
        FirmwareFingerprintEmitter.ComputeBytes(noneAliasProfile),
        ClockHash.Compute(noneAliasProfile.MainPlatform));
    string noneAliasFwC = TypedFirmwareEmitter.Emit(noneAliasProfile, (uint)noneAliasDtb.Length);
    Check(noneAliasFwC.Contains(".alias = \"custom_ctl\",\n    .family = OS_FAMILY_NONE,\n    .optional = false,\n    .target = NULL,\n    .compatible = \"test,none-alias-compat\"", StringComparison.Ordinal),
        $"g_os_aliases[] must emit .compatible = \"test,none-alias-compat\" last for none-family alias:\n{noneAliasFwC}");

    // 3. STM32H7_PIN_SPEC_EXTI bit 22 & ReservedMask = 0xFF800000 across PinSpec, Gpio, and Sdmmc.
    Check(Stm32H7PinSpec.ExtiBit == (1u << 22) && Stm32H7PinSpec.ExtiBit == 0x00400000u,
        $"Expected Stm32H7PinSpec.ExtiBit == 0x00400000, got 0x{Stm32H7PinSpec.ExtiBit:X8}.");
    Check(Stm32H7PinSpec.ReservedMask == 0xFF800000u,
        $"Expected Stm32H7PinSpec.ReservedMask == 0xFF800000, got 0x{Stm32H7PinSpec.ReservedMask:X8}.");

    var h7 = STM32H723ZGT6.Chip;
    var clk = CreateH723ClockPlan();

    var irqGpio = new Gpio("g_irq", h7.PB5.ActiveHigh(), GpioMode.Input(GpioPull.Down, irq: new())).Bind(h7, clk);
    var noIrqGpio = new Gpio("g_plain", h7.PB6.ActiveHigh(), GpioMode.Input(GpioPull.Down)).Bind(h7, clk);
    uint irqPinSpec = ExtractFirstPinSpec(irqGpio);
    uint plainPinSpec = ExtractFirstPinSpec(noIrqGpio);
    Check(Stm32H7PinSpec.Exti(irqPinSpec) && (irqPinSpec & Stm32H7PinSpec.ReservedMask) == 0u,
        $"Gpio with EnableIrq=true must set bit 22 EXTI (got 0x{irqPinSpec:X8}).");
    Check(!Stm32H7PinSpec.Exti(plainPinSpec),
        $"Gpio with EnableIrq=false must leave bit 22 EXTI clear (got 0x{plainPinSpec:X8}).");

    var removableSd = new Sdmmc("sd_rem", h7.SDMMC2)
    {
        Ck = h7.PD6, Cmd = h7.PA0,
        Data = [h7.PB14, h7.PB15, h7.PG11, h7.PG12],
        CardDetect = h7.PD12.ActiveLow(),
        WriteProtect = h7.PD11.ActiveLow(),
        Media = SdmmcMediaPolicy.SdOnly,
    }.Bind(h7, clk);
    uint[] remPins = ExtractAllPinSpecs(removableSd);
    uint remHwCd = ExtractHwU32Field(removableSd, "cd_pin");
    uint remHwWp = ExtractHwU32Field(removableSd, "wp_pin");
    Check(Stm32H7PinSpec.Exti(remHwCd) && remPins.Contains(remHwCd),
        $"Removable Sdmmc must set EXTI bit 22 identically in HwConfig.cd_pin (0x{remHwCd:X8}) and Resources pins[].");
    Check(!Stm32H7PinSpec.Exti(remHwWp) && remPins.Contains(remHwWp),
        $"Sdmmc wp_pin must keep EXTI bit 22 clear in both HwConfig.wp_pin (0x{remHwWp:X8}) and Resources pins[].");

    var fixedSd = new Sdmmc("sd_fix", h7.SDMMC2)
    {
        Ck = h7.PD6, Cmd = h7.PA0,
        Data = [h7.PB14, h7.PB15, h7.PG11, h7.PG12],
        CardDetect = h7.PD12.ActiveLow(),
        Removable = false,
        Media = SdmmcMediaPolicy.SdOnly,
    }.Bind(h7, clk);
    uint[] fixPins = ExtractAllPinSpecs(fixedSd);
    uint fixHwCd = ExtractHwU32Field(fixedSd, "cd_pin");
    Check(!Stm32H7PinSpec.Exti(fixHwCd) && fixPins.Contains(fixHwCd),
        $"Non-removable Sdmmc must leave EXTI bit 22 clear identically in HwConfig.cd_pin (0x{fixHwCd:X8}) and Resources pins[].");

    // 4. PlatformDtbWriter.Write IsCompiled guard:
    //    CompileBoardDevices runs once when IsCompiled == false and is skipped when IsCompiled == true.
    {
        var uncompiledChip = new CompileCountingChip();
        _ = PlatformDtbWriter.Write(new CompileGuardPlatform(uncompiledChip, isCompiled: false));
        Check(uncompiledChip.CompileBoardDevicesCalls == 1,
            $"PlatformDtbWriter.Write must invoke Chip.CompileBoardDevices once when IsCompiled == false (got {uncompiledChip.CompileBoardDevicesCalls}).");

        var compiledChip = new CompileCountingChip();
        _ = PlatformDtbWriter.Write(new CompileGuardPlatform(compiledChip, isCompiled: true));
        Check(compiledChip.CompileBoardDevicesCalls == 0,
            $"PlatformDtbWriter.Write must skip Chip.CompileBoardDevices when IsCompiled == true (got {compiledChip.CompileBoardDevicesCalls}).");

        var bpChip = new CompileCountingChip();
        var bpCtx = new ValidationContext();
        var bp = BoardPlatform.TryCreate(new CompileCountingBoard(bpChip), isDerived: false, "guard.cs", null, bpCtx)
            ?? throw new InvalidOperationException("Failed to create CompileCountingBoard platform.");
        bp.ValidateInto(bpCtx);
        bpCtx.ThrowIfErrors();
        Check(bp.IsCompiled && bpChip.CompileBoardDevicesCalls == 1,
            $"BoardPlatform.ValidateInto must set IsCompiled=true after 1 CompileBoardDevices call (IsCompiled={bp.IsCompiled}, calls={bpChip.CompileBoardDevicesCalls}).");
        _ = PlatformDtbWriter.Write(bp);
        Check(bpChip.CompileBoardDevicesCalls == 1,
            $"PlatformDtbWriter.Write(validatedBoardPlatform) must not re-run CompileBoardDevices (got {bpChip.CompileBoardDevicesCalls}).");

        // 4b. BoardPlatform.IsCompiled MUST stay false when CompileBoardDevices records an error without throwing,
        //     so a subsequent direct PlatformDtbWriter.Write(bp) re-runs compilation and fails closed.
        var failChip = new FailingCompileChip();
        var failCtx = new ValidationContext();
        var failBp = BoardPlatform.TryCreate(new FailingCompileBoard(failChip), isDerived: false, "fail_compile.cs", null, failCtx)
            ?? throw new InvalidOperationException("Failed to create FailingCompileBoard platform.");
        failBp.Validate(failCtx);
        Check(failCtx.HasErrors && !failBp.IsCompiled && failChip.CompileBoardDevicesCalls == 1,
            $"BoardPlatform.IsCompiled must stay false on CompileBoardDevices error (HasErrors={failCtx.HasErrors}, IsCompiled={failBp.IsCompiled}, calls={failChip.CompileBoardDevicesCalls}).");

        InvalidDataException? failWriteEx = null;
        try
        {
            _ = PlatformDtbWriter.Write(failBp);
        }
        catch (InvalidDataException ex)
        {
            failWriteEx = ex;
        }
        Check(failWriteEx is not null &&
              failWriteEx.Message.Contains("OSCFG_VALUE_RANGE", StringComparison.Ordinal) &&
              failWriteEx.Message.Contains("Simulated compile error", StringComparison.Ordinal) &&
              failChip.CompileBoardDevicesCalls == 2,
            $"Direct PlatformDtbWriter.Write(failedBp) must re-run CompileBoardDevices and fail closed (calls={failChip.CompileBoardDevicesCalls}, ex={failWriteEx?.Message ?? "<none>"}).");
    }

    // 5. ComputeEarlyBootFingerprint reuses already-validated NuttXPlatform via HardwareProfile.FromValidatedMain (zero duplicate CompileBoardDevices).
    {
        var fpChip = new CompileCountingChip();
        var fpBoard = new CompileCountingBoard(fpChip);
        var fpCtx = new ValidationContext();
        IPlatform fpPlat = NuttXDtbCompilePolicy.Instance.CreateBasePlatform(fpBoard, "fp_reuse.cs", null, fpCtx, out _)
            ?? throw new InvalidOperationException("Failed to create CompileCountingBoard NuttXPlatform.");
        NuttXDtbCompilePolicy.Instance.ValidateBasePlatformInto(fpPlat, fpCtx);
        fpCtx.ThrowIfErrors();
        Check(fpChip.CompileBoardDevicesCalls == 1,
            $"Expected 1 CompileBoardDevices call after base validation, got {fpChip.CompileBoardDevicesCalls}.");

        byte[]? reusedFp = NuttXDtbCompilePolicy.Instance.ComputeEarlyBootFingerprint(fpBoard, fpPlat, "fp_reuse.cs", null, fpCtx);
        fpCtx.ThrowIfErrors();
        Check(reusedFp is { Length: 32 }, "ComputeEarlyBootFingerprint must return 32-byte fingerprint.");
        Check(fpChip.CompileBoardDevicesCalls == 1,
            $"ComputeEarlyBootFingerprint must reuse validated NuttXPlatform without re-invoking CompileBoardDevices (got {fpChip.CompileBoardDevicesCalls}).");

        var freshProfile = HardwareProfile.From(new CompileCountingBoard(new CompileCountingChip()), mainSourceFile: "fp_reuse.cs");
        byte[] freshFp = FirmwareFingerprintEmitter.ComputeBytes(freshProfile);
        Check(reusedFp!.SequenceEqual(freshFp),
            "HardwareProfile.FromValidatedMain fingerprint must match HardwareProfile.From byte-for-byte.");
    }

    // 6. CValueHasher ref differentiation across CRefNode, CRefProvider, and CRefStorage.
    {
        static string HashCValue(CValue? val)
        {
            using var sha = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
            CValueHasher.AppendCValue(sha, val);
            return Convert.ToHexStringLower(sha.GetHashAndReset());
        }

        var devA = new NeutralStorageNode("alpha", new StorageRequest("buf_a", 64u, 4u));
        var devB = new NeutralStorageNode("beta", new StorageRequest("buf_b", 64u, 4u));
        string hNodeA = HashCValue(new CRefNode(devA));
        string hNodeB = HashCValue(new CRefNode(devB));
        string hNodeNull = HashCValue(new CRefNode(null!));
        Check(hNodeA != hNodeB && hNodeA != hNodeNull && hNodeB != hNodeNull,
            "CValueHasher must distinguish distinct CRefNode targets and null.");

        var provA = new FakeProviderNode("prov_alpha", ResourceKind.Clock);
        var provB = new FakeProviderNode("prov_beta", ResourceKind.Clock);
        string hProvA = HashCValue(new CRefProvider(provA));
        string hProvB = HashCValue(new CRefProvider(provB));
        string hProvNull = HashCValue(new CRefProvider(null!));
        Check(hProvA != hProvB && hProvA != hProvNull && hProvB != hProvNull,
            "CValueHasher must distinguish distinct CRefProvider symbols and null.");

        var stBase = new StorageRequest("ring", 256u, 32u, "D2_SRAM");
        string hStBase = HashCValue(new CRefStorage(stBase));
        string hStTrim = HashCValue(new CRefStorage(new StorageRequest("ring", 256u, 32u, "  D2_SRAM  ")));
        string hStDiffName = HashCValue(new CRefStorage(new StorageRequest("ring2", 256u, 32u, "D2_SRAM")));
        string hStDiffBytes = HashCValue(new CRefStorage(new StorageRequest("ring", 512u, 32u, "D2_SRAM")));
        string hStDiffAlign = HashCValue(new CRefStorage(new StorageRequest("ring", 256u, 64u, "D2_SRAM")));
        string hStDiffDom = HashCValue(new CRefStorage(new StorageRequest("ring", 256u, 32u, "D3_SRAM4")));
        string hStNoDom = HashCValue(new CRefStorage(new StorageRequest("ring", 256u, 32u, null)));
        string hStNull = HashCValue(new CRefStorage(null!));
        Check(hStBase == hStTrim, "CValueHasher must trim CRefStorage MemoryDomain consistently.");
        var distinctStorageHashes = new HashSet<string>(StringComparer.Ordinal)
        {
            hStBase, hStDiffName, hStDiffBytes, hStDiffAlign, hStDiffDom, hStNoDom, hStNull
        };
        Check(distinctStorageHashes.Count == 7,
            "CValueHasher must distinguish CRefStorage by nullity, Name, Bytes, Align, and MemoryDomain.");

        var sameNameDev = new NeutralStorageNode("shared_sym", new StorageRequest("shared_sym", 0u, 0u));
        var sameNameProv = new FakeProviderNode("shared_sym", ResourceKind.Pin);
        var crossTypeHashes = new HashSet<string>(StringComparer.Ordinal)
        {
            HashCValue(new CRefNode(sameNameDev)),
            HashCValue(new CRefProvider(sameNameProv)),
            HashCValue(new CRefStorage(new StorageRequest("shared_sym", 0u, 0u))),
            HashCValue(new CStr("shared_sym")),
            HashCValue(CNull.Value)
        };
        Check(crossTypeHashes.Count == 5,
            "CValueHasher must assign distinct type tags to CRefNode, CRefProvider, CRefStorage, CStr, and CNull.");

        // 6b. ClockHash.Compute & CValueHasher fail-closed guards on malformed CValue (never NRE / ArgumentNullException).
        var clockHashType = new CType("struct test_clk_cfg", "<test_clk.h>");
        var clockElemType = new CType("uint32_t", "<stdint.h>");
        var clockNonScalarElemType = new CType("struct custom_elem", "<test_clk.h>");
        foreach (var (caseLabel, badClockCfg, expectedCat) in new (string, CValue, string)[]
        {
            ("CStr(null)", new CStr(null!), "OSCFG_CONFIG_MISSING"),
            ("CStr(NUL)", new CStr("a\0b"), "OSCFG_CONFIG_MISSING"),
            ("CStr(C0Bell)", new CStr("bell\x07"), "OSCFG_CONFIG_MISSING"),
            ("CStr(C0Esc)", new CStr("esc\x1b"), "OSCFG_CONFIG_MISSING"),
            ("CStr(LoneSurrogate)", new CStr("\uD800"), "OSCFG_CONFIG_MISSING"),
            ("CIdent(null)", new CIdent(null!), "OSCFG_CONFIG_MISSING"),
            ("CInt(U8Overflow)", new CInt(300UL, CIntKind.U8), "OSCFG_CONFIG_MISSING"),
            ("CStruct(nullFields)", new CStruct(clockHashType, null!), "OSCFG_CONFIG_MISSING"),
            ("CStruct(nullFieldEntry)", new CStruct(clockHashType, [null!]), "OSCFG_CONFIG_MISSING"),
            ("CStruct(nullType)", new CStruct(null!, []), "OSCFG_CONFIG_MISSING"),
            ("CStruct(dupField)", new CStruct(clockHashType, [new CField("a", new CInt(1u, CIntKind.U32)), new CField("a", new CInt(2u, CIntKind.U32))]), "OSCFG_CONFIG_MISSING"),
            ("CArray(nullItems)", new CArray(clockElemType, null!), "OSCFG_CONFIG_MISSING"),
            ("CArray(nullElement)", new CArray(null!, []), "OSCFG_CONFIG_MISSING"),
            ("CArray(emptyNonScalar)", new CArray(clockNonScalarElemType, []), "OSCFG_CONFIG_MISSING"),
            ("CBytes(exceedsMax)", new CBytes(new byte[10], MaxBytes: 4u), "OSCFG_VALUE_RANGE"),
        })
        {
            var badClockPlat = new CustomClockPlatform(NeutralStorageChip.Instance, badClockCfg);
            InvalidDataException? caught = null;
            try
            {
                _ = ClockHash.Compute(badClockPlat);
            }
            catch (InvalidDataException ex)
            {
                caught = ex;
            }
            Check(caught is not null && caught.Message.Contains(expectedCat, StringComparison.Ordinal),
                $"[ClockHash/{caseLabel}] Expected structured InvalidDataException ({expectedCat}), got: {caught?.Message ?? "<none>"}");
        }

        // 6c. DtbWriter strict UTF-8 & C0 control-character rejection (matching C dtb_decode.c is_clean_cstring).
        foreach (var (label, action, expectedSubstr) in new (string, Action, string)[]
        {
            ("PropertyString(LoneSurrogate)", () =>
            {
                var w = new DtbWriter();
                w.BeginNode("");
                w.PropertyString("bad", "\uD800");
            }, "invalid Unicode surrogate"),
            ("PropertyString(C0Bell)", () =>
            {
                var w = new DtbWriter();
                w.BeginNode("");
                w.PropertyString("bad", "x\x07y");
            }, "disallowed ASCII control"),
            ("PropertyString(C0Esc)", () =>
            {
                var w = new DtbWriter();
                w.BeginNode("");
                w.PropertyString("bad", "x\x1by");
            }, "disallowed ASCII control"),
            ("PropertyStringList(LoneSurrogate)", () =>
            {
                var w = new DtbWriter();
                w.BeginNode("");
                w.PropertyStringList("bad", ["ok", "\uDC00"]);
            }, "invalid Unicode surrogate"),
            ("PropertyStringList(C0Control)", () =>
            {
                var w = new DtbWriter();
                w.BeginNode("");
                w.PropertyStringList("bad", ["ok", "a\x01b"]);
            }, "disallowed ASCII control"),
            ("BeginNode(LoneSurrogate)", () =>
            {
                var w = new DtbWriter();
                w.BeginNode("");
                w.BeginNode("\uD800");
            }, "invalid Unicode surrogate")
        })
        {
            InvalidDataException? caught = null;
            try { action(); }
            catch (InvalidDataException ex) { caught = ex; }
            Check(caught is not null && caught.Message.Contains(expectedSubstr, StringComparison.OrdinalIgnoreCase),
                $"[DtbWriter/{label}] Expected InvalidDataException containing '{expectedSubstr}', got: {caught?.Message ?? "<none>"}");
        }
        Check(CValueValidation.TryValidateStrictUtf8String("line1\tcol2\r\nline2", out _),
            "Tab/CR/LF must remain valid in CValueValidation.TryValidateStrictUtf8String (matching C is_clean_cstring).");

        // 6d. ClaimDeviceResources null/empty ResourceKey.Domain/Key & empty Chip.Architecture guards (P2-2, P3-2).
        {
            var claimProv = new FakeProviderNode("claim_prov", ResourceKind.Pin);
            var claimChip = new SingleProviderChip(claimProv);
            var claimCtx = new ValidationContext();
            var badClaimDev = new MalformedCValueNode(
                "bad_claim_dev",
                resources:
                [
                    new ResourceUse(
                        claimProv,
                        CNull.Value,
                        [new ResourceKey(null!, "PA0"), new ResourceKey("pin", "  ")])
                ]);
            var claimBp = BoardPlatform.TryCreate(
                new CustomDeviceListBoard(claimChip, [badClaimDev]),
                isDerived: false,
                sourceFile: "bad_claim.cs",
                sourceRootDirectory: null,
                claimCtx);
            claimBp?.Validate(claimCtx);
            Check(claimCtx.HasErrors &&
                  claimCtx.Errors.Count(e => e.Category == "OSCFG_TOPOLOGY" && e.Format().Contains("null or empty ResourceKey", StringComparison.Ordinal)) == 2,
                $"Null/empty ResourceKey.Domain/Key must emit 2 structured OSCFG_TOPOLOGY diagnostics without NRE, got: {string.Join("; ", claimCtx.Errors.Select(e => e.Format()))}");

            var emptyArchChip = new EmptyArchChip();
            var emptyArchCtx = new ValidationContext();
            var emptyArchBp = BoardPlatform.TryCreate(new CustomDeviceListBoard(emptyArchChip, []), isDerived: false, sourceFile: "empty_arch.cs", sourceRootDirectory: null, emptyArchCtx);
            Check(emptyArchBp is null && emptyArchCtx.Errors.Any(e => e.Category == "OSCFG_TOPOLOGY" && e.Format().Contains("Architecture", StringComparison.Ordinal)),
                "BoardPlatform.TryCreate must reject empty Chip.Architecture with OSCFG_TOPOLOGY.");

            InvalidDataException? writerArchEx = null;
            try
            {
                _ = PlatformDtbWriter.Write(new RawMultiDevicePlatform(emptyArchChip, []));
            }
            catch (InvalidDataException ex)
            {
                writerArchEx = ex;
            }
            Check(writerArchEx is not null && writerArchEx.Message.Contains("Architecture", StringComparison.Ordinal),
                "PlatformDtbWriter.Write must reject empty Chip.Architecture with InvalidDataException.");

            // Null element inside Chip.MemoryWindows must be rejected cleanly with OSCFG_DMA_DOMAIN (never NRE).
            var nullWinChip = new NullWindowChip();
            var nullWinCtx = new ValidationContext();
            var nullWinBp = BoardPlatform.TryCreate(new CustomDeviceListBoard(nullWinChip, []), isDerived: false, sourceFile: "null_win.cs", sourceRootDirectory: null, nullWinCtx);
            Check(nullWinBp is null && nullWinCtx.Errors.Any(e => e.Category == "OSCFG_DMA_DOMAIN" && e.Format().Contains("MemoryWindows", StringComparison.Ordinal)),
                "BoardPlatform.TryCreate must reject null entry inside Chip.MemoryWindows with OSCFG_DMA_DOMAIN.");
            InvalidDataException? writerWinEx = null;
            try
            {
                _ = PlatformDtbWriter.Write(new RawMultiDevicePlatform(nullWinChip, []));
            }
            catch (InvalidDataException ex)
            {
                writerWinEx = ex;
            }
            Check(writerWinEx is not null && writerWinEx.Message.Contains("OSCFG_DMA_DOMAIN", StringComparison.Ordinal),
                "PlatformDtbWriter.Write must reject null entry inside MemoryWindows with InvalidDataException.");

            // Main-board HardwareProfile.From(...) invalid alias must emit exactly 1 diagnostic (no duplicate from AliasCollector),
            // even when aliases are constructed in a helper method whose [CallerMemberName] is not "Aliases".
            InvalidDataException? mainAliasEx = null;
            try
            {
                _ = HardwareProfile.From(new InvalidMainAliasBoard());
            }
            catch (InvalidDataException ex)
            {
                mainAliasEx = ex;
            }
            Check(mainAliasEx is not null, "HardwareProfile.From must reject main-board SupportsAlias=false alias.");
            int mainAliasLines = mainAliasEx!.Message.Split('\n', StringSplitOptions.RemoveEmptyEntries).Length;
            int mainAliasHits = mainAliasEx.Message.Split("OSCFG_ALIAS", StringSplitOptions.None).Length - 1;
            Check(mainAliasLines == 1 && mainAliasHits == 1,
                $"Main-board invalid alias must emit exactly 1 OSCFG_ALIAS diagnostic (no duplicate from AliasCollector), got lines={mainAliasLines}, hits={mainAliasHits}:\n{mainAliasEx.Message}");

            InvalidDataException? helperAliasEx = null;
            try
            {
                _ = HardwareProfile.From(new HelperBuiltInvalidAliasBoard());
            }
            catch (InvalidDataException ex)
            {
                helperAliasEx = ex;
            }
            Check(helperAliasEx is not null, "HardwareProfile.From must reject helper-built invalid main-board alias.");
            int helperAliasLines = helperAliasEx!.Message.Split('\n', StringSplitOptions.RemoveEmptyEntries).Length;
            Check(helperAliasLines == 1 && helperAliasEx.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal),
                $"Helper-built main-board invalid alias must emit exactly 1 OSCFG_TOPOLOGY diagnostic (no duplicate from AliasCollector), got lines={helperAliasLines}:\n{helperAliasEx.Message}");

            // FdtDecoder must reject malformed base DTB 'is-derived' (wrong byte length or value > 1).
            var badDerivedLenW = new DtbWriter();
            badDerivedLenW.BeginNode("");
            badDerivedLenW.PropertyU32("format-version", PlatformDtbWriter.FormatVersion);
            badDerivedLenW.PropertyU32("crc32", 0u);
            badDerivedLenW.Property("is-derived", [0x00, 0x01]);
            badDerivedLenW.EndNode();
            byte[] badDerivedLenDtb = badDerivedLenW.Finish();
            PlatformDtbWriter.StampRootCrc32(badDerivedLenDtb);
            ExpectInvalidOverlayFdt(badDerivedLenDtb, "is-derived-bad-len", "is-derived");

            var badDerivedValW = new DtbWriter();
            badDerivedValW.BeginNode("");
            badDerivedValW.PropertyU32("format-version", PlatformDtbWriter.FormatVersion);
            badDerivedValW.PropertyU32("crc32", 0u);
            badDerivedValW.PropertyU32("is-derived", 2u);
            badDerivedValW.EndNode();
            byte[] badDerivedValDtb = badDerivedValW.Finish();
            PlatformDtbWriter.StampRootCrc32(badDerivedValDtb);
            ExpectInvalidOverlayFdt(badDerivedValDtb, "is-derived-bad-val", "is-derived");

            // SdkAssemblyLoadContext.GetOrLoadSdkFromBytes must reject incoming PE bytes whose simple name collides with a pinned dependency.
            byte[] stubDllBytes;
            using (var ms = new MemoryStream())
            {
                RoslynCompiler.EmitAssemblyFromFiles(
                    typeof(IChip).Assembly.GetName().Name!,
                    [("CollidePinned.cs", "namespace CollidePinnedTest; public static class Dummy { }\n")],
                    [],
                    ms,
                    systemReferencesOnly: true);
                stubDllBytes = ms.ToArray();
            }
            InvalidDataException? sdkCollideEx = null;
            try
            {
                _ = SdkAssemblyLoadContext.GetOrLoadSdkFromBytes(
                    AssemblyLoadContext.Default,
                    "ref",
                    stubDllBytes,
                    SdkAssemblyLoadContext.ComputeBytesHash(stubDllBytes),
                    [typeof(IChip).Assembly]);
            }
            catch (InvalidDataException ex)
            {
                sdkCollideEx = ex;
            }
            Check(sdkCollideEx is not null && sdkCollideEx.Message.Contains("collides with pinned dependency", StringComparison.Ordinal),
                $"SdkAssemblyLoadContext.GetOrLoadSdkFromBytes must reject simple-name collision with pinned dependency, got: {sdkCollideEx?.Message ?? "<none>"}");
        }
    }

    // 7. Direct PlatformDtbWriter.WriteOverlay & Write InitLevel monotonicity guards (P2-3, C<->C# wire parity).
    {
        static void ExpectWriterTopologyError(Action action, string label, string expectedSubstr, string expectedCategory = "OSCFG_TOPOLOGY")
        {
            try
            {
                action();
            }
            catch (InvalidDataException ex)
            {
                Check(ex.Message.Contains(expectedCategory, StringComparison.Ordinal) &&
                      ex.Message.Contains(expectedSubstr, StringComparison.OrdinalIgnoreCase),
                    $"[{label}] Expected {expectedCategory} containing '{expectedSubstr}', got: {ex.Message}");
                return;
            }
            throw new InvalidOperationException($"[{label}] Expected InvalidDataException ({expectedCategory}), but writer succeeded.");
        }

        var baseBus = new LevelGraphNode("base_bus", InitLevel.Bus);
        var baseExt = new LevelGraphNode("base_ext", InitLevel.External);
        var basePlat = new RawMultiDevicePlatform(NeutralStorageChip.Instance, [baseBus, baseExt]);

        // 7a. WriteOverlay: inverted InitLevel on overlay parent (parent External=40, child Bus=30).
        var ovParentExt = new LevelGraphNode("ov_parent_ext", InitLevel.External);
        var ovChildBus = new LevelGraphNode("ov_child_bus", InitLevel.Bus, parent: ovParentExt);
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.WriteOverlay(basePlat, [ovParentExt, ovChildBus], Aliases.Empty),
            "WriteOverlay inverted overlay parent",
            "cannot precede parent");

        // 7b. WriteOverlay: inverted InitLevel on base parent (base parent External=40, overlay child Bus=30).
        var ovChildOfBaseExt = new LevelGraphNode("ov_child_base", InitLevel.Bus, parent: baseExt);
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.WriteOverlay(basePlat, [ovChildOfBaseExt], Aliases.Empty),
            "WriteOverlay inverted base parent",
            "cannot precede parent");

        // 7c. WriteOverlay: inverted InitLevel on overlay CRefNode target (target External=40, referrer Bus=30).
        var ovRefTargetExt = new LevelGraphNode("ov_ref_tgt", InitLevel.External);
        var ovReferrerBus = new LevelGraphNode("ov_ref_src", InitLevel.Bus, refTarget: ovRefTargetExt);
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.WriteOverlay(basePlat, [ovRefTargetExt, ovReferrerBus], Aliases.Empty),
            "WriteOverlay inverted overlay CRefNode",
            "cannot precede referenced device");

        // 7d. WriteOverlay: inverted InitLevel on base CRefNode target (base target External=40, overlay referrer Bus=30).
        var ovReferrerBaseExt = new LevelGraphNode("ov_ref_base", InitLevel.Bus, refTarget: baseExt);
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.WriteOverlay(basePlat, [ovReferrerBaseExt], Aliases.Empty),
            "WriteOverlay inverted base CRefNode",
            "cannot precede referenced device");

        // 7e. WriteOverlay positive control: monotonic parent & CRefNode (Bus -> External, External -> External).
        var okOvChild = new LevelGraphNode("ov_ok_child", InitLevel.External, parent: baseBus, refTarget: baseExt);
        byte[] okOvBytes = PlatformDtbWriter.WriteOverlay(basePlat, [okOvChild], Aliases.Empty);
        Check(okOvBytes.Length > 40, "WriteOverlay positive monotonic InitLevel control must succeed.");

        // 7f. Write (base DTB): inverted InitLevel on parent (parent External=40, child Bus=30).
        var fullParentExt = new LevelGraphNode("full_parent_ext", InitLevel.External);
        var fullChildBus = new LevelGraphNode("full_child_bus", InitLevel.Bus, parent: fullParentExt);
        var badParentPlat = new RawMultiDevicePlatform(NeutralStorageChip.Instance, [fullParentExt, fullChildBus]);
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.Write(badParentPlat),
            "Write inverted parent",
            "cannot precede parent");

        // 7g. Write (base DTB): inverted InitLevel on CRefNode target (target External=40, referrer Bus=30).
        var fullRefTargetExt = new LevelGraphNode("full_ref_tgt", InitLevel.External);
        var fullReferrerBus = new LevelGraphNode("full_ref_src", InitLevel.Bus, refTarget: fullRefTargetExt);
        var badRefPlat = new RawMultiDevicePlatform(NeutralStorageChip.Instance, [fullRefTargetExt, fullReferrerBus]);
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.Write(badRefPlat),
            "Write inverted CRefNode",
            "cannot precede referenced device");

        // 7h. Write positive control: monotonic parent (Bus -> External).
        var okFullChild = new LevelGraphNode("full_ok_child", InitLevel.External, parent: baseBus, refTarget: baseExt);
        byte[] okFullBytes = PlatformDtbWriter.Write(new RawMultiDevicePlatform(NeutralStorageChip.Instance, [baseBus, baseExt, okFullChild]));
        Check(okFullBytes.Length > 40, "Write positive monotonic InitLevel control must succeed.");

        // 7i. Direct API null-Source IDeviceNode & null device entry must throw structured InvalidDataException (never NullReferenceException).
        var nullSrcBadName = new NullSourceDeviceNode("bad-name");
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.Write(new RawMultiDevicePlatform(NeutralStorageChip.Instance, [nullSrcBadName])),
            "Write null Source invalid name",
            "must be a valid C identifier");
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.WriteOverlay(basePlat, [nullSrcBadName], Aliases.Empty),
            "WriteOverlay null Source invalid name",
            "must be a valid C identifier");
        var nullSrcBadProv = new NullSourceDeviceNode("good_name", unknownProvider: true);
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.Write(new RawMultiDevicePlatform(NeutralStorageChip.Instance, [nullSrcBadProv])),
            "Write null Source unknown provider",
            "references unknown provider");
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.WriteOverlay(basePlat, [nullSrcBadProv], Aliases.Empty),
            "WriteOverlay null Source unknown provider",
            "references unknown provider");
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.Write(new RawMultiDevicePlatform(NeutralStorageChip.Instance, [null!])),
            "Write null device entry",
            "must not contain null entries");

        // 7j. Direct PlatformDtbWriter guards: CRefNode(null!), CRefProvider(null!), null ResourceUse, null CValue must never throw NRE/ArgumentNullException.
        var nullRefNodeDev = new MalformedCValueNode("bad_ref_node", hwConfig: new CStruct(LevelGraphNode.HwType, [new CField("ref_dev", new CRefNode(null!))]));
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.Write(new RawMultiDevicePlatform(NeutralStorageChip.Instance, [nullRefNodeDev])),
            "Write CRefNode(null)",
            "CRefNode references unknown device");
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.WriteOverlay(basePlat, [nullRefNodeDev], Aliases.Empty),
            "WriteOverlay CRefNode(null)",
            "CRefNode references unknown device");

        var nullRefProvDev = new MalformedCValueNode("bad_ref_prov", hwConfig: new CStruct(LevelGraphNode.HwType, [new CField("ref_dev", new CRefProvider(null!))]));
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.Write(new RawMultiDevicePlatform(NeutralStorageChip.Instance, [nullRefProvDev])),
            "Write CRefProvider(null)",
            "CRefProvider references unknown provider");
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.WriteOverlay(basePlat, [nullRefProvDev], Aliases.Empty),
            "WriteOverlay CRefProvider(null)",
            "CRefProvider references unknown provider");

        var emptyProvSymDev = new MalformedCValueNode("bad_prov_sym", hwConfig: new CStruct(LevelGraphNode.HwType, [new CField("ref_dev", new CRefProvider(new FakeProviderNode(null!, ResourceKind.Clock)))]));
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.Write(new RawMultiDevicePlatform(NeutralStorageChip.Instance, [emptyProvSymDev])),
            "Write CRefProvider(null Symbol)",
            "CRefProvider references unknown provider");
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.WriteOverlay(basePlat, [emptyProvSymDev], Aliases.Empty),
            "WriteOverlay CRefProvider(null Symbol)",
            "references unknown provider");

        var nullFieldValDev = new MalformedCValueNode("bad_null_val", hwConfig: new CStruct(LevelGraphNode.HwType, [new CField("ref_dev", null!)]));
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.Write(new RawMultiDevicePlatform(NeutralStorageChip.Instance, [nullFieldValDev])),
            "Write null CField value",
            "must not be null",
            "OSCFG_CONFIG_MISSING");
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.WriteOverlay(basePlat, [nullFieldValDev], Aliases.Empty),
            "WriteOverlay null CField value",
            "must not be null",
            "OSCFG_CONFIG_MISSING");

        var nullResEntryDev = new MalformedCValueNode("bad_null_res", resources: [null!]);
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.Write(new RawMultiDevicePlatform(NeutralStorageChip.Instance, [nullResEntryDev])),
            "Write null ResourceUse entry",
            "references unknown provider");
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.WriteOverlay(basePlat, [nullResEntryDev], Aliases.Empty),
            "WriteOverlay null ResourceUse entry",
            "references unknown provider");

        // 7k. Direct PlatformDtbWriter P3-1 guards: null provider, null base device, IMemoryWindowContributor in WriteOverlay.
        var nullProvPlat = new RawMultiDevicePlatform(NeutralStorageChip.Instance, [baseBus], providersOverride: [null!]);
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.Write(nullProvPlat),
            "Write null provider entry",
            "Provider list must not contain null entries");
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.WriteOverlay(nullProvPlat, [okOvChild], Aliases.Empty),
            "WriteOverlay null provider entry",
            "Provider list must not contain null entries");

        var nullBaseDevPlat = new RawMultiDevicePlatform(NeutralStorageChip.Instance, [baseBus, null!]);
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.WriteOverlay(nullBaseDevPlat, [okOvChild], Aliases.Empty),
            "WriteOverlay null base device entry",
            "Base platform devices must not contain null entries");

        var memWinOverlayBus = new MemWindowBusOverlayNode("ov_memwin_bus");
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.WriteOverlay(basePlat, [memWinOverlayBus], Aliases.Empty),
            "WriteOverlay IMemoryWindowContributor with InitLevel.Bus",
            "IMemoryWindowContributor");

        // 7l. Direct PlatformDtbWriter.Write & WriteOverlay malformed CValue guards (never NRE / ArgumentNullException).
        var writerStructType = new CType("struct writer_malformed_cfg", "<writer_malformed.h>");
        var writerScalarElem = new CType("uint32_t", "<stdint.h>");
        var writerNonScalarElem = new CType("struct writer_elem", "<writer_malformed.h>");
        foreach (var (caseLabel, badHwConfig) in new (string, CValue)[]
        {
            ("CStr(null)", new CStruct(writerStructType, [new CField("s", new CStr(null!))])),
            ("CStr(NUL)", new CStruct(writerStructType, [new CField("s", new CStr("a\0b"))])),
            ("CStr(LoneSurrogate)", new CStruct(writerStructType, [new CField("s", new CStr("\uD800"))])),
            ("CIdent(null)", new CStruct(writerStructType, [new CField("id", new CIdent(null!))])),
            ("CInt(U8Overflow)", new CStruct(writerStructType, [new CField("v", new CInt(300UL, CIntKind.U8))])),
            ("CStruct(nullFields)", new CStruct(writerStructType, null!)),
            ("CStruct(nullFieldEntry)", new CStruct(writerStructType, [null!])),
            ("CStruct(nullType)", new CStruct(null!, [])),
            ("CArray(nullItems)", new CStruct(writerStructType, [new CField("a", new CArray(writerScalarElem, null!))])),
            ("CArray(nullElement)", new CStruct(writerStructType, [new CField("a", new CArray(null!, []))])),
            ("CArray(emptyNonScalar)", new CStruct(writerStructType, [new CField("a", new CArray(writerNonScalarElem, []))])),
        })
        {
            var badNode = new MalformedCValueNode("ov_bad_cval", hwConfig: badHwConfig);
            ExpectWriterTopologyError(
                () => PlatformDtbWriter.Write(new RawMultiDevicePlatform(NeutralStorageChip.Instance, [badNode])),
                $"Write/{caseLabel}",
                "OSCFG_CONFIG_MISSING",
                "OSCFG_CONFIG_MISSING");
            ExpectWriterTopologyError(
                () => PlatformDtbWriter.WriteOverlay(basePlat, [badNode], Aliases.Empty),
                $"WriteOverlay/{caseLabel}",
                "OSCFG_CONFIG_MISSING",
                "OSCFG_CONFIG_MISSING");
        }

        // 7m. Direct PlatformDtbWriter.WriteOverlay enforces full overlay alias/device collision parity with StandaloneDtbCompiler.
        var optWrongFam = new FamilyRef(
            "opt_wrong_fam",
            "OPT_WRONG_FAM",
            new CType("struct owf_dev", "<owf.h>"),
            new CType("struct owf_cfg", "<owf.h>"),
            "<owf.h>",
            "<owf.h>");
        var aliasBasePlat = new AliasAwareBasePlatform(
            NeutralStorageChip.Instance,
            [baseBus],
            [Alias.Required("bound_base", "base_bus")],
            [("opt_slot", LevelGraphNode.Fam), ("opt_wrong", optWrongFam)]);
        var ovPeerA = new LevelGraphNode("ov_peer_a", InitLevel.External);
        var ovPeerB = new LevelGraphNode("ov_peer_b", InitLevel.External);
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.WriteOverlay(aliasBasePlat, [ovPeerA], [Alias.Bind("bound_base", "ov_peer_a")]),
            "WriteOverlay alias collides bound base alias",
            "already-bound base board alias");
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.WriteOverlay(aliasBasePlat, [ovPeerA], [Alias.Bind("base_bus", "ov_peer_a")]),
            "WriteOverlay alias collides base device name",
            "existing base device name",
            "OSCFG_CONFLICT");
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.WriteOverlay(aliasBasePlat, [ovPeerA, ovPeerB], [Alias.Bind("ov_peer_b", "ov_peer_a")]),
            "WriteOverlay alias collides peer overlay device name",
            "another overlay device name",
            "OSCFG_CONFLICT");
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.WriteOverlay(aliasBasePlat, [new LevelGraphNode("bound_base", InitLevel.External)], Aliases.Empty),
            "WriteOverlay device collides bound base alias",
            "already-bound base board alias",
            "OSCFG_CONFLICT");
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.WriteOverlay(aliasBasePlat, [new LevelGraphNode("opt_slot", InitLevel.External)], Aliases.Empty),
            "WriteOverlay device collides unbound optional base alias without BindSelf",
            "unbound optional base alias",
            "OSCFG_CONFLICT");
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.WriteOverlay(aliasBasePlat, [ovPeerA], [Alias.Required("bad_req", "ov_peer_a")]),
            "WriteOverlay rejects Alias.Required",
            "Alias.Bind");
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.WriteOverlay(aliasBasePlat, [ovPeerA], [Alias.Bind("opt_wrong", "ov_peer_a")]),
            "WriteOverlay rejects unbound optional alias family mismatch",
            "expected family",
            "OSCFG_CONFIG_MISSING");
        byte[] bindSelfDirectDtb = PlatformDtbWriter.WriteOverlay(
            aliasBasePlat,
            [new LevelGraphNode("opt_slot", InitLevel.External)],
            [.. Alias.BindSelf("opt_slot")]);
        Check(bindSelfDirectDtb.Length > 40, "WriteOverlay positive Alias.BindSelf on matching unbound optional alias must succeed.");

        // 7n. Direct PlatformDtbWriter.Write / WriteOverlay and ClockHash.Compute validate root metadata upfront (never NRE / ANE).
        foreach (var (metaLabel, badMetaPlat) in new (string, IPlatform)[]
        {
            ("null-Chip", new MalformedMetaPlatform("bad-meta", chip: null, clock: new NeutralStorageClock(), isCompiled: false)),
            ("null-Clock", new MalformedMetaPlatform("bad-meta", chip: NeutralStorageChip.Instance, clock: null, isCompiled: true)),
            ("null-ChipName", new MalformedMetaPlatform("bad-meta", chip: new NullMetaChip(name: null, arch: "riscv"), clock: new NeutralStorageClock(), isCompiled: true)),
            ("null-ChipArch", new MalformedMetaPlatform("bad-meta", chip: new NullMetaChip(name: "SOC", arch: null), clock: new NeutralStorageClock(), isCompiled: true)),
            ("null-BoardName", new MalformedMetaPlatform(null!, chip: NeutralStorageChip.Instance, clock: new NeutralStorageClock(), isCompiled: true))
        })
        {
            ExpectWriterTopologyError(
                () => PlatformDtbWriter.Write(badMetaPlat),
                $"Write/{metaLabel}",
                "OSCFG_TOPOLOGY");
            ExpectWriterTopologyError(
                () => PlatformDtbWriter.WriteOverlay(badMetaPlat, [ovPeerA], Aliases.Empty),
                $"WriteOverlay/{metaLabel}",
                "OSCFG_TOPOLOGY");
            if (metaLabel != "null-BoardName")
            {
                ExpectWriterTopologyError(
                    () => ClockHash.Compute(badMetaPlat),
                    $"ClockHash.Compute/{metaLabel}",
                    "OSCFG_TOPOLOGY");
            }
        }

        // 7o. Invalid InitLevel enum values rejected everywhere (BoardPlatform, StandaloneDtbCompiler, PlatformDtbWriter Write/WriteOverlay).
        var undefLvl25 = new LevelGraphNode("bad_lvl_25", (InitLevel)25);
        var undefLvl0 = new LevelGraphNode("bad_lvl_0", (InitLevel)0);
        foreach (var badLvlNode in new[] { undefLvl25, undefLvl0 })
        {
            var lvlCtx = new ValidationContext();
            var lvlPlat = BoardPlatform.TryCreate(
                new CustomDeviceListBoard(NeutralStorageChip.Instance, [badLvlNode]),
                isDerived: false, "bad_lvl.cs", null, lvlCtx);
            Check(lvlPlat is not null, "BoardPlatform.TryCreate with bad InitLevel should instantiate for ValidateInto.");
            lvlPlat!.ValidateInto(lvlCtx);
            Check(lvlCtx.HasErrors && lvlCtx.Errors.Any(e => e.Category == "OSCFG_TOPOLOGY" && e.Description.Contains("undefined InitLevel", StringComparison.Ordinal)),
                $"BoardPlatform.ValidateInto must reject undefined InitLevel {(int)badLvlNode.Level}.");

            ExpectWriterTopologyError(
                () => PlatformDtbWriter.Write(new RawMultiDevicePlatform(NeutralStorageChip.Instance, [badLvlNode])),
                $"Write/undef-InitLevel-{(int)badLvlNode.Level}",
                "undefined InitLevel");
            ExpectWriterTopologyError(
                () => PlatformDtbWriter.WriteOverlay(basePlat, [badLvlNode], Aliases.Empty),
                $"WriteOverlay/undef-InitLevel-{(int)badLvlNode.Level}",
                "undefined InitLevel");
        }
        var undefOvEx = ExpectInProcessInvalidData(() =>
            StandaloneDtbCompiler.CompileOverlayInProcess(
                new NeutralStorageBoard([new NeutralStorageNode("base_ok", new StorageRequest("ok_b", 64u, 4u, "MAIN_RAM"))]),
                new DelegateOverlay("ov-undef-lvl", _ => [new LevelGraphNode("ov_bad_lvl", (InitLevel)25)]),
                policy: null));
        Check(undefOvEx.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal) &&
              undefOvEx.Message.Contains("undefined InitLevel", StringComparison.Ordinal),
            $"StandaloneDtbCompiler must reject undefined InitLevel in overlay: {undefOvEx.Message}");

        // Referenced base device with undefined InitLevel in direct WriteOverlay must fail cleanly.
        var badBaseLvlPlat = new RawMultiDevicePlatform(NeutralStorageChip.Instance, [undefLvl25]);
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.WriteOverlay(badBaseLvlPlat, [new LevelGraphNode("ov_child_badbase", InitLevel.External, parent: undefLvl25)], Aliases.Empty),
            "WriteOverlay/ref-base-undef-InitLevel",
            "undefined InitLevel");

        // 7p. Direct PlatformDtbWriter device & referenced /base-devices identity guards (never NRE / empty strings).
        var otherFam = new FamilyRef("other_fam", "OTHER_FAM", new CType("struct o_dev", "<o.h>"), new CType("struct o_cfg", "<o.h>"), "<o.h>", "<o.h>");
        var emptyCompatDrv = new DriverRef("sym_ok", "", "<o.h>", "CFG_OK", LevelGraphNode.Fam);
        var emptySymDrv = new DriverRef("", "demo,ok", "<o.h>", "CFG_OK", LevelGraphNode.Fam);
        var mismatchFamDrv = new DriverRef("sym_mis", "demo,mis", "<o.h>", "CFG_MIS", otherFam);
        foreach (var (idLabel, badIdNode) in new (string, IDeviceNode)[]
        {
            ("null-Driver", new MalformedIdentityNode("bad_drv", driver: null, family: LevelGraphNode.Fam)),
            ("null-Family", new MalformedIdentityNode("bad_fam", driver: LevelGraphNode.Drv, family: null)),
            ("empty-Compatible", new MalformedIdentityNode("bad_compat", driver: emptyCompatDrv, family: LevelGraphNode.Fam)),
            ("empty-Symbol", new MalformedIdentityNode("bad_sym", driver: emptySymDrv, family: LevelGraphNode.Fam)),
            ("mismatch-DriverFamily", new MalformedIdentityNode("bad_mis", driver: mismatchFamDrv, family: LevelGraphNode.Fam))
        })
        {
            ExpectWriterTopologyError(
                () => PlatformDtbWriter.Write(new RawMultiDevicePlatform(NeutralStorageChip.Instance, [badIdNode])),
                $"Write/{idLabel}",
                "OSCFG_TOPOLOGY");
            ExpectWriterTopologyError(
                () => PlatformDtbWriter.WriteOverlay(basePlat, [badIdNode], Aliases.Empty),
                $"WriteOverlay/{idLabel}",
                "OSCFG_TOPOLOGY");
            var badRefBasePlat = new RawMultiDevicePlatform(NeutralStorageChip.Instance, [badIdNode]);
            ExpectWriterTopologyError(
                () => PlatformDtbWriter.WriteOverlay(badRefBasePlat, [new LevelGraphNode("ov_ref_bad_base", InitLevel.External, parent: badIdNode)], Aliases.Empty),
                $"WriteOverlay-RefBase/{idLabel}",
                "OSCFG_TOPOLOGY");
        }
        var badBaseNameNode = new MalformedIdentityNode("bad-base-name", driver: LevelGraphNode.Drv, family: LevelGraphNode.Fam);
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.WriteOverlay(
                new RawMultiDevicePlatform(NeutralStorageChip.Instance, [badBaseNameNode]),
                [new LevelGraphNode("ov_ref_bad_name", InitLevel.External, parent: badBaseNameNode)],
                Aliases.Empty),
            "WriteOverlay-RefBase/bad-C-ident-name",
            "valid C identifier");

        // 7q. Unified MemoryWindow validation on BOTH Chip.MemoryWindows (zero external windows) AND direct PlatformDtbWriter.Write.
        var baseWin = new MemoryWindow("RAM", 0x20000000UL, 0x20000000UL, 0x10000UL, 1UL, MemoryAccess.ReadWrite, CachePolicy.None, 0u);
        foreach (var (mwLabel, badWindows) in new (string, MemoryWindow[])[]
        {
            ("null-Name", [new MemoryWindow(null!, 0x20000000UL, 0x20000000UL, 0x1000UL, 1UL, MemoryAccess.ReadWrite, CachePolicy.None, 0u)]),
            ("empty-Name", [new MemoryWindow("", 0x20000000UL, 0x20000000UL, 0x1000UL, 1UL, MemoryAccess.ReadWrite, CachePolicy.None, 0u)]),
            ("zero-Size", [new MemoryWindow("ZERO", 0x20000000UL, 0x20000000UL, 0UL, 1UL, MemoryAccess.ReadWrite, CachePolicy.None, 0u)]),
            ("addr-Overflow32", [new MemoryWindow("OVF", 0xFFFFF000UL, 0xFFFFF000UL, 0x2000UL, 1UL, MemoryAccess.ReadWrite, CachePolicy.None, 0u)]),
            ("bad-CachePolicy", [new MemoryWindow("CP", 0x20000000UL, 0x20000000UL, 0x1000UL, 1UL, MemoryAccess.ReadWrite, (CachePolicy)99, 0u)]),
            ("nonPow2-CacheLine", [new MemoryWindow("CL", 0x20000000UL, 0x20000000UL, 0x1000UL, 1UL, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 24u)]),
            ("dup-NameCI", [baseWin, new MemoryWindow("ram", 0x30000000UL, 0x30000000UL, 0x1000UL, 1UL, MemoryAccess.ReadWrite, CachePolicy.None, 0u)]),
            ("overlap-CpuBase", [baseWin, new MemoryWindow("RAM2", 0x20008000UL, 0x20008000UL, 0x10000UL, 1UL, MemoryAccess.ReadWrite, CachePolicy.None, 0u)])
        })
        {
            var badWinChip = new CustomWindowsChip(badWindows);
            ExpectWriterTopologyError(
                () => PlatformDtbWriter.Write(new RawMultiDevicePlatform(badWinChip, [])),
                $"Write-MemWin/{mwLabel}",
                "OSCFG_DMA_DOMAIN",
                "OSCFG_DMA_DOMAIN");

            var mwCtx = new ValidationContext();
            var mwPlat = BoardPlatform.TryCreate(
                new CustomDeviceListBoard(badWinChip, []),
                isDerived: false, "bad_mw.cs", null, mwCtx);
            Check(mwPlat is not null, $"BoardPlatform.TryCreate for Chip.MemoryWindows/{mwLabel} should return instance.");
            mwPlat!.ValidateInto(mwCtx);
            Check(mwCtx.HasErrors && mwCtx.Errors.Any(e => e.Category == "OSCFG_DMA_DOMAIN"),
                $"BoardPlatform.ValidateInto must reject malformed Chip.MemoryWindows ({mwLabel}) even with 0 ExternalMemoryWindows.");
        }

        // 7r. Unbound Firmware.OptionalAliases colliding with a base device name must be rejected on BOTH main board and direct WriteOverlay.
        var optCollideMainEx = ExpectInProcessInvalidData(() =>
            _ = HardwareProfile.From(new OptionalAliasCollidesBaseDeviceBoard()));
        Check(optCollideMainEx.Message.Contains("OSCFG_CONFLICT", StringComparison.Ordinal) &&
              optCollideMainEx.Message.Contains("collides with base board device", StringComparison.Ordinal),
            $"Main board unbound OptionalAliases colliding with base device name must fail OSCFG_CONFLICT:\n{optCollideMainEx.Message}");
        var brokenOptBasePlat = new AliasAwareBasePlatform(
            NeutralStorageChip.Instance,
            [baseBus],
            Aliases.Empty,
            [("base_bus", LevelGraphNode.Fam)]);
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.WriteOverlay(brokenOptBasePlat, [ovPeerA], [Alias.Bind("base_bus", "ov_peer_a")]),
            "WriteOverlay alias collides base device name even when listed in OptionalAliases",
            "existing base device name",
            "OSCFG_CONFLICT");

        // 7s. Invalid-cast AliasOptionality enum value rejected on main board (BoardPlatform + HardwareProfile/AliasCollector).
        var badOptEnumCtx = new ValidationContext();
        var badOptEnumBoard = new InvalidAliasOptionalityBoard();
        var badOptEnumPlat = BoardPlatform.TryCreate(badOptEnumBoard, isDerived: false, "bad_opt_enum.cs", null, badOptEnumCtx);
        Check(badOptEnumPlat is not null, "BoardPlatform.TryCreate should return instance for InvalidAliasOptionalityBoard.");
        badOptEnumPlat!.ValidateInto(badOptEnumCtx);
        Check(badOptEnumCtx.HasErrors && badOptEnumCtx.Errors.Any(e => e.Category == "OSCFG_TOPOLOGY"),
            "BoardPlatform.ValidateInto must reject undefined AliasOptionality enum value on main board.");
        var badOptEnumProfEx = ExpectInProcessInvalidData(() => _ = HardwareProfile.From(badOptEnumBoard));
        Check(badOptEnumProfEx.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal),
            $"HardwareProfile.From must reject undefined AliasOptionality enum value: {badOptEnumProfEx.Message}");

        // 7t. Null return from PlatformDeviceTransform / IDtbCompilePolicy.CompileOverlayDevices never masks diagnostics with raw NRE.
        var nullTransformCtx = new ValidationContext();
        var nullTransformPlat = BoardPlatform.TryCreate(
            new CustomDeviceListBoard(NeutralStorageChip.Instance, []),
            isDerived: false, "null_b3.cs", null, nullTransformCtx,
            phaseB3Transform: (_, _, _) => null!);
        Check(nullTransformPlat is null &&
              nullTransformCtx.HasErrors &&
              nullTransformCtx.Errors.Any(e => e.Category == "OSCFG_TOPOLOGY"),
            "BoardPlatform.TryCreate must handle null return from phaseB3Transform cleanly without raw NRE.");

        var nullPolicyEx = ExpectInProcessInvalidData(() =>
            StandaloneDtbCompiler.CompileOverlayInProcess(
                new NeutralStorageBoard([new NeutralStorageNode("base_ok", new StorageRequest("ok_b", 64u, 4u, "MAIN_RAM"))]),
                new DelegateOverlay("ov-null-policy", _ => [new NeutralStorageNode("ov_ok", new StorageRequest("ok_o", 64u, 4u, "MAIN_RAM"))]),
                policy: new NullReturningOverlayPolicy()));
        Check(nullPolicyEx.Message.Contains("OSCFG_VALUE_RANGE", StringComparison.Ordinal) &&
              nullPolicyEx.Message.Contains("Recorded before null return", StringComparison.Ordinal),
            $"Null-returning CompileOverlayDevices must surface recorded diagnostics instead of raw NRE: {nullPolicyEx.Message}");

        // 7u. [U1-F1] Untrimmed / control-char MemoryWindow.Name rejected consistently across BoardPlatform, BuildMergedMemoryWindows, and PlatformDtbWriter.Write.
        foreach (var (wsLabel, badWinName) in new[] { ("leading-trailing-ws", " AXI_SRAM "), ("newline-ctrl", "AXI_SRAM\n"), ("tab-ctrl", "AXI\tSRAM") })
        {
            var badWsWin = new MemoryWindow(badWinName, 0x20000000UL, 0x20000000UL, 0x10000UL, 1UL, MemoryAccess.ReadWrite, CachePolicy.None, 0u);
            var badWsChip = new CustomWindowsChip([badWsWin]);

            var mergedErrs = new List<string>();
            _ = BoardPlatform.BuildMergedMemoryWindows(badWsChip, [], mergedErrs);
            Check(mergedErrs.Count > 0, $"BuildMergedMemoryWindows must reject MemoryWindow.Name ({wsLabel}).");

            var wsCtx = new ValidationContext();
            var wsPlat = BoardPlatform.TryCreate(new CustomDeviceListBoard(badWsChip, []), isDerived: false, "ws_win.cs", null, wsCtx);
            Check(wsPlat is not null, $"BoardPlatform.TryCreate for {wsLabel} should return instance.");
            wsPlat!.ValidateInto(wsCtx);
            Check(wsCtx.HasErrors && wsCtx.Errors.Any(e => e.Category == "OSCFG_DMA_DOMAIN"),
                $"BoardPlatform.ValidateInto must reject MemoryWindow.Name ({wsLabel}).");

            ExpectWriterTopologyError(
                () => PlatformDtbWriter.Write(new RawMultiDevicePlatform(badWsChip, [])),
                $"Write-MemWin/{wsLabel}",
                "OSCFG_DMA_DOMAIN",
                "OSCFG_DMA_DOMAIN");
        }

        // 7v. [U1-F2] Direct PlatformDtbWriter.Write enforces provider ReferenceEquals (imposter provider with same Symbol & different Kind rejected).
        var realClkProv = new FakeProviderNode("clk_prov", ResourceKind.Clock);
        var imposterIrqProv = new FakeProviderNode("clk_prov", ResourceKind.Irq);
        var provChip = new SingleProviderChip(realClkProv);
        var imposterResNode = new MalformedCValueNode("imp_res_dev", resources: [new ResourceUse(imposterIrqProv, CNull.Value, [])]);
        var imposterRefNode = new MalformedCValueNode("imp_ref_dev", hwConfig: new CStruct(writerStructType, [new CField("p", new CRefProvider(imposterIrqProv))]));
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.Write(new RawMultiDevicePlatform(provChip, [imposterResNode])),
            "Write/imposter-provider-resource",
            "unknown provider");
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.Write(new RawMultiDevicePlatform(provChip, [imposterRefNode])),
            "Write/imposter-provider-CRefProvider",
            "unknown provider");

        // 7w. [U1-F3] Phase B3 / Step 4 returning a node with null Driver/Family produces structured OSCFG_TOPOLOGY (never raw NRE).
        var nullDrvB3Ctx = new ValidationContext();
        var nullDrvB3Plat = BoardPlatform.TryCreate(
            new CustomDeviceListBoard(NeutralStorageChip.Instance, []),
            isDerived: false, "null_drv_b3.cs", null, nullDrvB3Ctx,
            phaseB3Transform: (_, _, _) => [new MalformedIdentityNode("bad_b3_drv", driver: null, family: LevelGraphNode.Fam)]);
        Check(nullDrvB3Plat is null && nullDrvB3Ctx.Errors.Any(e => e.Category == "OSCFG_TOPOLOGY"),
            "Phase B3 returning null-Driver node must fail cleanly with OSCFG_TOPOLOGY (no NRE).");

        var nullDrvStep4Ex = ExpectInProcessInvalidData(() =>
            StandaloneDtbCompiler.CompileOverlayInProcess(
                new NeutralStorageBoard([new NeutralStorageNode("base_ok", new StorageRequest("ok_b", 64u, 4u, "MAIN_RAM"))]),
                new DelegateOverlay("ov-null-drv-step4", _ => [new NeutralStorageNode("ov_ok", new StorageRequest("ok_o", 64u, 4u, "MAIN_RAM"))]),
                policy: new MalformedReturningOverlayPolicy()));
        Check(nullDrvStep4Ex.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal) &&
              nullDrvStep4Ex.Message.Contains("non-null Driver", StringComparison.Ordinal),
            $"Step 4 returning null-Driver node must fail cleanly with OSCFG_TOPOLOGY: {nullDrvStep4Ex.Message}");

        // 7x. [U1-F4] CheckRawNode normalizes domain exceptions thrown by raw overlay node getters.
        var throwingGetterEx = ExpectInProcessInvalidData(() =>
            StandaloneDtbCompiler.CompileOverlayInProcess(
                new NeutralStorageBoard([new NeutralStorageNode("base_ok", new StorageRequest("ok_b", 64u, 4u, "MAIN_RAM"))]),
                new DelegateOverlay("ov-throwing-getter", _ => [new ThrowingRawOverlayNode()]),
                policy: null));
        Check(throwingGetterEx.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal) &&
              throwingGetterEx.Message.Contains("Boom in Level getter", StringComparison.Ordinal),
            $"CheckRawNode must normalize throwing getter into OSCFG_TOPOLOGY diagnostic: {throwingGetterEx.Message}");

        // 7y. [U1-F5] Public BuildMergedMemoryWindows rejects invalid chip.AddressBits (e.g., 0, 16) cleanly.
        foreach (int badBits in new[] { 0, 16, -1 })
        {
            var addrErrs = new List<string>();
            _ = BoardPlatform.BuildMergedMemoryWindows(new BadAddressBitsChip(badBits), [], addrErrs);
            Check(addrErrs.Count == 1 && addrErrs[0].Contains("AddressBits must be 32 or 64", StringComparison.Ordinal),
                $"BuildMergedMemoryWindows must reject AddressBits={badBits} with single error, got [{string.Join("; ", addrErrs)}].");
        }

        // 7z. [U1-F6] Direct PlatformDtbWriter.Write rejects SupportsAlias=false and undefined AliasOptionality.
        var noAliasTarget = new CustomNoneAliasNode("no_alias_dev", "test,no-alias", supportsAlias: false);
        var noAliasPlat = new AliasAwareBasePlatform(
            NeutralStorageChip.Instance,
            [noAliasTarget],
            [Alias.Required("bad_na", "no_alias_dev")],
            []);
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.Write(noAliasPlat),
            "Write/SupportsAlias-false",
            "SupportsAlias=false",
            "OSCFG_ALIAS");
        var badOptWritePlat = new AliasAwareBasePlatform(
            NeutralStorageChip.Instance,
            [baseBus],
            [new AliasEntry("bad_opt", "base_bus", (AliasOptionality)99, new SourceRef("w.cs", "Aliases"))],
            []);
        ExpectWriterTopologyError(
            () => PlatformDtbWriter.Write(badOptWritePlat),
            "Write/undefined-AliasOptionality",
            "undefined AliasOptionality");

        // 7aa. [U2-F1] --host nuttx overlay unknown provider emits exactly 1 OSCFG_TOPOLOGY (no cascading OSCFG_CONFIG_MISSING),
        //      and derived imposter / null-Symbol provider never crashes with ArgumentNullException or NullReferenceException.
        var unkProvEx = ExpectInProcessInvalidData(() =>
            StandaloneDtbCompiler.CompileOverlayInProcess(
                new OverlayMatrixBaseBoard(),
                new DelegateOverlay("ov-unk-prov", _ =>
                [
                    new UnknownProviderOverlayNode("ov_unk_prov", new FakeProviderNode("nonexistent_prov", ResourceKind.Clock))
                ]),
                NuttXDtbCompilePolicy.Instance));
        int unkProvLines = unkProvEx.Message.Split('\n', StringSplitOptions.RemoveEmptyEntries).Length;
        Check(unkProvLines == 1 &&
              unkProvEx.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal) &&
              !unkProvEx.Message.Contains("OSCFG_CONFIG_MISSING", StringComparison.Ordinal),
            $"Overlay unknown provider under --host nuttx must emit exactly 1 OSCFG_TOPOLOGY without cascading OSCFG_CONFIG_MISSING, got lines={unkProvLines}:\n{unkProvEx.Message}");

        var nullSymDerivedEx = ExpectInProcessInvalidData(() =>
            _ = HardwareProfile.From(
                new OverlayMatrixBaseBoard(),
                [(new DerivedBadProviderBoard(new NullSymbolProviderNode()), "devicetree/derived/null_sym.cs")]));
        Check(nullSymDerivedEx.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal),
            $"Derived null-Symbol provider must fail with OSCFG_TOPOLOGY (not ArgumentNullException): {nullSymDerivedEx.Message}");

        var imposterDerivedEx = ExpectInProcessInvalidData(() =>
            _ = HardwareProfile.From(
                new OverlayMatrixBaseBoard(),
                [(new DerivedBadProviderBoard(new ImposterNullConfigTypeProviderNode("stm32h7_rcc_provider")), "devicetree/derived/imposter_prov.cs")]));
        Check(imposterDerivedEx.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal),
            $"Derived imposter provider with null ConfigType must fail cleanly with OSCFG_TOPOLOGY (not NRE): {imposterDerivedEx.Message}");

        // 7ab. [U3-F1 & U3-F2] Direct IChip.CompileOverlayDevices detects base InternalFlash sector overlap with freshCtx,
        //      and Stm32H7PinSpec.Pack rejects undefined PinPull / PinSpeed enum casts.
        {
            var h7Chip = STM32H723ZGT6.Chip;
            var baseCtxFlash = new ValidationContext();
            var baseFlashPlat = NuttXDtbCompilePolicy.Instance.CreateBasePlatform(
                new OverlayMatrixBaseBoard(), "base_flash.cs", null, baseCtxFlash, out _);
            Check(baseFlashPlat is not null, "OverlayMatrixBaseBoard CreateBasePlatform must succeed.");
            NuttXDtbCompilePolicy.Instance.ValidateBasePlatformInto(baseFlashPlat!, baseCtxFlash);
            Check(!baseCtxFlash.HasErrors, "OverlayMatrixBaseBoard ValidateBasePlatformInto must succeed.");

            var freshCtx = new ValidationContext();
            var overlappingOvFlash = new InternalFlash("ov_flash_overlap", h7Chip.FLASH)
            {
                Region = FlashRegion.Range(0x08080000u, 128u * 1024u)
            };
            h7Chip.CompileOverlayDevices(baseFlashPlat!, [overlappingOvFlash], freshCtx);
            Check(freshCtx.Errors.Any(e => e.Category == "OSCFG_RESOURCE_CONFLICT"),
                "Direct IChip.CompileOverlayDevices with fresh ValidationContext must catch base-vs-overlay InternalFlash sector overlap.");

            ExpectWriterTopologyError(
                () => _ = Stm32H7PinSpec.Pack(0u, 0u, Stm32H7GpioPinMode.Input, (PinPull)99, PinSpeed.Low),
                "Stm32H7PinSpec.Pack/undefined-PinPull",
                "OSCFG_PIN_CONFLICT",
                "OSCFG_PIN_CONFLICT");
            ExpectWriterTopologyError(
                () => _ = Stm32H7PinSpec.Pack(0u, 0u, Stm32H7GpioPinMode.Input, PinPull.None, (PinSpeed)99),
                "Stm32H7PinSpec.Pack/undefined-PinSpeed",
                "OSCFG_PIN_CONFLICT",
                "OSCFG_PIN_CONFLICT");
        }

        // 7ac. [Finding 2 & 4] Domain exceptions from OverlayDefinition.Name, phaseB3Transform, IDtbCompilePolicy callbacks,
        //      IExtraConfigNode.ExtraConfigSymbols, and IDmaRegionConsumer.DmaRegionBudgets are normalized into OSCFG_* diagnostics.
        {
            var baseBoardForNorm = new NeutralStorageBoard([new NeutralStorageNode("base_ok", new StorageRequest("ok_b", 64u, 4u, "MAIN_RAM"))]);
            var validOvNode = new NeutralStorageNode("ov_ok", new StorageRequest("ok_o", 64u, 4u, "MAIN_RAM"));

            var badNameEx = ExpectInProcessInvalidData(() =>
                StandaloneDtbCompiler.CompileOverlayInProcess(baseBoardForNorm, new ThrowingNameOverlay(), policy: null));
            Check(badNameEx.Message.Contains(":Name OSCFG_TOPOLOGY:", StringComparison.Ordinal) &&
                  badNameEx.Message.Contains("Boom in overlay Name", StringComparison.Ordinal),
                $"Throwing OverlayDefinition.Name must normalize to ':Name OSCFG_TOPOLOGY:': {badNameEx.Message}");

            var throwB3Ctx = new ValidationContext();
            var throwB3Plat = BoardPlatform.TryCreate(
                new CustomDeviceListBoard(NeutralStorageChip.Instance, []),
                isDerived: false, "throw_b3.cs", null, throwB3Ctx,
                phaseB3Transform: (_, _, _) => throw new InvalidDataException("Boom in phaseB3Transform"));
            Check(throwB3Plat is null &&
                  throwB3Ctx.Errors.Any(e => e.Category == "OSCFG_TOPOLOGY" && e.Description.Contains("Boom in phaseB3Transform", StringComparison.Ordinal)),
                "Throwing phaseB3Transform must normalize into OSCFG_TOPOLOGY diagnostic.");

            var throwCompilePolEx = ExpectInProcessInvalidData(() =>
                StandaloneDtbCompiler.CompileOverlayInProcess(
                    baseBoardForNorm,
                    new DelegateOverlay("ov-pol-throw-c", _ => [validOvNode]),
                    policy: new ThrowingOverlayPolicy(throwInCompile: true)));
            Check(throwCompilePolEx.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal) &&
                  throwCompilePolEx.Message.Contains("Boom in CompileOverlayDevices", StringComparison.Ordinal),
                $"Throwing policy.CompileOverlayDevices must normalize: {throwCompilePolEx.Message}");

            var throwValPolEx = ExpectInProcessInvalidData(() =>
                StandaloneDtbCompiler.CompileOverlayInProcess(
                    baseBoardForNorm,
                    new DelegateOverlay("ov-pol-throw-v", _ => [validOvNode]),
                    policy: new ThrowingOverlayPolicy(throwInCompile: false)));
            Check(throwValPolEx.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal) &&
                  throwValPolEx.Message.Contains("Boom in ValidateOverlay", StringComparison.Ordinal),
                $"Throwing policy.ValidateOverlay must normalize: {throwValPolEx.Message}");

            var throwExtraEx = ExpectInProcessInvalidData(() =>
                StandaloneDtbCompiler.CompileOverlayInProcess(
                    new OverlayMatrixBaseBoard(),
                    new DelegateOverlay("ov-extra-throw", _ => [new ThrowingExtraConfigGpioNode("ov_bad_extra")]),
                    policy: NuttXDtbCompilePolicy.Instance));
            Check(throwExtraEx.Message.Contains("OSCFG_CONFIG_MISSING", StringComparison.Ordinal) &&
                  throwExtraEx.Message.Contains("Boom in ExtraConfigSymbols", StringComparison.Ordinal),
                $"Throwing IExtraConfigNode.ExtraConfigSymbols must normalize: {throwExtraEx.Message}");

            var throwBudgetEx = ExpectInProcessInvalidData(() =>
                _ = HardwareProfile.From(new ThrowingDmaBudgetBoard()));
            Check(throwBudgetEx.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal) &&
                  throwBudgetEx.Message.Contains("Boom in DmaRegionBudgets", StringComparison.Ordinal),
                $"Throwing IDmaRegionConsumer.DmaRegionBudgets must normalize: {throwBudgetEx.Message}");
        }

        // 7ad. [Finding 3] Malformed IProviderNode (undefined ResourceKind or control-char Symbol) rejected in BOTH BoardPlatform and PlatformDtbWriter.
        foreach (var (pLabel, badProv) in new (string, IProviderNode)[]
        {
            ("undef-ResourceKind", new FakeProviderNode("bad_kind_prov", (ResourceKind)99)),
            ("ctrl-char-Symbol", new FakeProviderNode("prov\u0001bad", ResourceKind.Clock)),
            ("newline-Symbol", new FakeProviderNode("prov\nbad", ResourceKind.Clock))
        })
        {
            var badProvChip = new SingleProviderChip(badProv);
            var badProvCtx = new ValidationContext();
            var badProvPlat = BoardPlatform.TryCreate(new CustomDeviceListBoard(badProvChip, []), isDerived: false, "bad_prov.cs", null, badProvCtx);
            Check(badProvPlat is not null, $"BoardPlatform.TryCreate for {pLabel} should instantiate.");
            badProvPlat!.ValidateInto(badProvCtx);
            Check(badProvCtx.HasErrors && badProvCtx.Errors.Any(e => e.Category == "OSCFG_TOPOLOGY"),
                $"BoardPlatform.ValidateInto must reject malformed IProviderNode ({pLabel}).");

            ExpectWriterTopologyError(
                () => PlatformDtbWriter.Write(new RawMultiDevicePlatform(badProvChip, [])),
                $"Write-Provider/{pLabel}",
                "OSCFG_TOPOLOGY");
            ExpectWriterTopologyError(
                () => PlatformDtbWriter.WriteOverlay(new RawMultiDevicePlatform(badProvChip, []), [ovPeerA], Aliases.Empty),
                $"WriteOverlay-Provider/{pLabel}",
                "OSCFG_TOPOLOGY");
        }

        // 7ae. [P2-1] SdkAssemblyLoadContext public loaders reject null pinnedDeps elements (ArgumentNullException, never NRE)
        //      and duplicate simple-name pinnedDeps with distinct instances (InvalidDataException, never silent overwrite).
        {
            byte[] EmitMiniPe(string asmName, string code)
            {
                using var ms = new MemoryStream();
                RoslynCompiler.EmitAssemblyFromFiles(asmName, [("t.cs", code)], [], ms, systemReferencesOnly: true);
                return ms.ToArray();
            }

            byte[] peTarget = EmitMiniPe("PinTargetDemo", "namespace PT; public static class A { }\n");
            byte[] peDupV1 = EmitMiniPe("PinDupDemo", "namespace PD; public static class V1 { }\n");
            byte[] peDupV2 = EmitMiniPe("PinDupDemo", "namespace PD; public static class V2 { }\n");

            bool threwNullDep = false;
            try
            {
                _ = SdkAssemblyLoadContext.GetOrLoadSdkFromBytes(
                    AssemblyLoadContext.Default, "soc", peTarget, SdkAssemblyLoadContext.ComputeBytesHash(peTarget), [null!]);
            }
            catch (ArgumentNullException)
            {
                threwNullDep = true;
            }
            Check(threwNullDep, "GetOrLoadSdkFromBytes with [null!] pinnedDeps must throw ArgumentNullException (not NRE).");

            var asmV1 = SdkAssemblyLoadContext.GetOrLoadSdkFromBytes(
                AssemblyLoadContext.Default, "ref", peDupV1, SdkAssemblyLoadContext.ComputeBytesHash(peDupV1), []);
            var asmV2 = SdkAssemblyLoadContext.GetOrLoadSdkFromBytes(
                AssemblyLoadContext.Default, "ref", peDupV2, SdkAssemblyLoadContext.ComputeBytesHash(peDupV2), []);
            Check(!ReferenceEquals(asmV1, asmV2), "Distinct PE bytes must produce distinct Assembly instances.");

            var dupPinEx = ExpectInProcessInvalidData(() =>
                _ = SdkAssemblyLoadContext.GetOrLoadBoardFromBytes(
                    AssemblyLoadContext.Default, peTarget, SdkAssemblyLoadContext.ComputeBytesHash(peTarget) + "-dup", [asmV1, asmV2]));
            Check(dupPinEx.Message.Contains("Duplicate pinned dependency assembly simple name", StringComparison.Ordinal),
                $"GetOrLoadBoardFromBytes with duplicate simple-name pinnedDeps must fail closed: {dupPinEx.Message}");
        }

        // 7af. [P2-2] StandaloneDtbCompiler coalesces null originalToBoundMap from custom IDtbCompilePolicy and normalizes
        //      domain exceptions from CreateBasePlatform, ValidateBasePlatformInto, and EnterValidationScope.
        {
            var baseB = new NeutralStorageBoard([new NeutralStorageNode("base_ok", new StorageRequest("ok_b", 64u, 4u, "MAIN_RAM"))]);
            var ovB = new DelegateOverlay("ov-policy-hooks", _ => [new NeutralStorageNode("ov_ok", new StorageRequest("ok_o", 64u, 4u, "MAIN_RAM"))]);

            byte[] nullRemapDtb = StandaloneDtbCompiler.CompileOverlayInProcess(
                baseB, ovB, new HookProbeOverlayPolicy(PolicyHookBehavior.NullRemap));
            Check(nullRemapDtb.Length > 40, "Custom policy returning originalToBoundMap=null must coalesce cleanly without NRE.");

            foreach (var (hookLabel, behavior, expectedText) in new[]
            {
                ("CreateBasePlatform", PolicyHookBehavior.ThrowInCreate, "Boom in CreateBasePlatform"),
                ("ValidateBasePlatformInto", PolicyHookBehavior.ThrowInValidateBase, "Boom in ValidateBasePlatformInto"),
                ("EnterValidationScope(base)", PolicyHookBehavior.ThrowInScopeBase, "Boom in EnterValidationScope(base)"),
                ("EnterValidationScope(overlay)", PolicyHookBehavior.ThrowInScopeOverlay, "Boom in EnterValidationScope(overlay)")
            })
            {
                var hookEx = ExpectInProcessInvalidData(() =>
                    _ = StandaloneDtbCompiler.CompileOverlayInProcess(baseB, ovB, new HookProbeOverlayPolicy(behavior)));
                Check(hookEx.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal) &&
                      hookEx.Message.Contains(expectedText, StringComparison.Ordinal),
                    $"Policy hook {hookLabel} exception must normalize to OSCFG_TOPOLOGY: {hookEx.Message}");
            }
        }

        // 7ag. [P2-3] Throwing Clock.Config (ArgumentException & InvalidDataException) produces a single normalized diagnostic (no crash, no duplicate).
        foreach (var (clkLabel, throwArgEx) in new[] { ("ArgumentException", true), ("InvalidDataException", false) })
        {
            var clkEx = ExpectInProcessInvalidData(() => _ = HardwareProfile.From(new ThrowingClockConfigBoard(throwArgEx)));
            int lines = clkEx.Message.Split('\n', StringSplitOptions.RemoveEmptyEntries).Length;
            Check(lines == 1 &&
                  clkEx.Message.Contains("OSCFG_CONFIG_MISSING", StringComparison.Ordinal) &&
                  clkEx.Message.Contains("Boom in Clock.Config", StringComparison.Ordinal),
                $"Throwing Clock.Config ({clkLabel}) must emit exactly 1 normalized OSCFG_CONFIG_MISSING (got lines={lines}):\n{clkEx.Message}");
        }

        // 7ah. [P2-4] NuttXDtbCompilePolicy.ValidateOverlay -> HardwareProfile.DeriveRequirements handles IDeviceNode with Source == null without NRE,
        //      and HardwareProfile.From rejects raw Source == null cleanly with OSCFG_TOPOLOGY.
        {
            var mainNullSrcBoard = new NullSourceDeviceMainBoard();
            var nullSrcPlat = new RawSingleDevicePlatform(STM32H723ZGT6.Chip, new NullSourceValidGpioNode("null_src_led"));
            var ovCtxNullSrc = new ValidationContext();
            NuttXDtbCompilePolicy.Instance.ValidateOverlay(
                nullSrcPlat, mainNullSrcBoard, [], Aliases.Empty, "null-src-ov", "null_src_ov.cs", null, ovCtxNullSrc);
            Check(!ovCtxNullSrc.HasErrors,
                "NuttXDtbCompilePolicy.ValidateOverlay (DeriveRequirements) must handle base IDeviceNode with Source == null without NRE.");

            var nullSrcEx = ExpectInProcessInvalidData(() => _ = HardwareProfile.From(mainNullSrcBoard));
            Check(nullSrcEx.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal) &&
                  nullSrcEx.Message.Contains("Source must not be null", StringComparison.Ordinal),
                $"HardwareProfile.From must reject raw Source == null cleanly: {nullSrcEx.Message}");
        }

        // 7ai. [U1-1] PlatformGraphBinder.Bind (Pass 2) and RemapOnly normalize domain exceptions from Parent, DeclaredReferences, and Bind().
        {
            foreach (var (modeLabel, mode) in new[]
            {
                ("Bind/Parent", GraphBindThrowMode.ThrowParent),
                ("Bind/DeclaredReferences", GraphBindThrowMode.ThrowDeclaredRefs),
                ("Bind/InvalidData", GraphBindThrowMode.ThrowBindInvalidData),
                ("Bind/Argument", GraphBindThrowMode.ThrowBindArgument)
            })
            {
                var bindCtx = new ValidationContext();
                var bound = PlatformGraphBinder.Bind(
                    [new ThrowingGraphBindableNode("bad_bind", mode)],
                    NeutralStorageChip.Instance,
                    new NeutralStorageClock(),
                    "graph_throw.cs",
                    sourceRootDir: null,
                    bindCtx);
                Check(bound is null && bindCtx.HasErrors,
                    $"[PlatformGraphBinder/{modeLabel}] Must return null and record normalized diagnostic without throwing.");
                Check(bindCtx.Errors.Any(e => e.Description.Contains("Boom in graph", StringComparison.Ordinal)),
                    $"[PlatformGraphBinder/{modeLabel}] Diagnostic must preserve message: {string.Join("; ", bindCtx.Errors.Select(e => e.Format()))}");
            }

            var depOrig = new NeutralStorageNode("dep_orig", new StorageRequest("d0", 32u, 4u, "MAIN_RAM"));
            var depNew = new NeutralStorageNode("dep_new", new StorageRequest("d1", 32u, 4u, "MAIN_RAM"));
            var replacements = new Dictionary<IDeviceNode, IDeviceNode>(ReferenceEqualityComparer.Instance) { [depOrig] = depNew };

            foreach (var (remapLabel, mode) in new[]
            {
                ("RemapOnly/Parent", GraphBindThrowMode.ThrowParent),
                ("RemapOnly/DeclaredReferences", GraphBindThrowMode.ThrowDeclaredRefs),
                ("RemapOnly/Bind", GraphBindThrowMode.ThrowBindOnRemap)
            })
            {
                var badNode = new ThrowingGraphBindableNode("bad_remap", mode, depOrig);
                var remapCtx = new ValidationContext();
                var remapped = PlatformGraphBinder.RemapOnly(
                    [depOrig, badNode],
                    replacements,
                    NeutralStorageChip.Instance,
                    new NeutralStorageClock(),
                    remapCtx);
                Check(remapped.Count == 2 && ReferenceEquals(remapped[1], badNode) && remapCtx.HasErrors,
                    $"[PlatformGraphBinder/{remapLabel}] Must record normalized diagnostic and keep original node cleanly.");
                Check(remapCtx.Errors.Any(e => e.Description.Contains("Boom in graph", StringComparison.Ordinal)),
                    $"[PlatformGraphBinder/{remapLabel}] Diagnostic must preserve message: {string.Join("; ", remapCtx.Errors.Select(e => e.Format()))}");
            }
        }

        // 7aj. [U1-2] StorageRequest.Name and MemoryDomain validate strict UTF-8 & C0 control chars (incl. \v / \f) in BOTH BoardPlatform and PlatformDtbWriter.
        foreach (var (stLabel, badSt) in new[]
        {
            ("Name/C0Bell", new StorageRequest("ring\u0007", 64u, 4u, "MAIN_RAM")),
            ("Name/LoneSurrogate", new StorageRequest("ring\uD800", 64u, 4u, "MAIN_RAM")),
            ("MemoryDomain/C0Bell", new StorageRequest("ring_ok", 64u, 4u, "MAIN\u0007")),
            ("MemoryDomain/LoneSurrogate", new StorageRequest("ring_ok", 64u, 4u, "MAIN\uD800")),
            ("MemoryDomain/VerticalTabOnly", new StorageRequest("ring_ok", 64u, 4u, "\v")),
            ("MemoryDomain/FormFeedOnly", new StorageRequest("ring_ok", 64u, 4u, "\f")),
            ("MemoryDomain/WrappedVerticalTabFormFeed", new StorageRequest("ring_ok", 64u, 4u, "\vMAIN_RAM\f"))
        })
        {
            var badStNode = new NeutralStorageNode("st_hygiene", badSt);
            var badStBoard = new NeutralStorageBoard([badStNode]);
            var bpCtx = new ValidationContext();
            var bp = BoardPlatform.TryCreate(badStBoard, isDerived: false, "st_hygiene.cs", null, bpCtx);
            Check(bp is not null, $"[StorageHygiene/{stLabel}] BoardPlatform.TryCreate should construct before ValidateInto.");
            bp!.ValidateInto(bpCtx);
            Check(bpCtx.Errors.Any(e => e.Category == "OSCFG_CONFIG_MISSING"),
                $"[StorageHygiene/{stLabel}] BoardPlatform.ValidateInto must report OSCFG_CONFIG_MISSING before serialization; got: {string.Join("; ", bpCtx.Errors.Select(e => e.Format()))}");

            var writerEx = ExpectInProcessInvalidData(() =>
                _ = PlatformDtbWriter.Write(new RawSingleDevicePlatform(NeutralStorageChip.Instance, badStNode)));
            Check(writerEx.Message.Contains("OSCFG_CONFIG_MISSING", StringComparison.Ordinal) &&
                  writerEx.Message.Contains("neutral_storage.cs:st_hygiene", StringComparison.Ordinal),
                $"[StorageHygiene/{stLabel}] Direct PlatformDtbWriter.Write must report OSCFG_CONFIG_MISSING with source ref: {writerEx.Message}");
        }

        // 7aj-b. [F1] Explicit CRefStorage.MemoryDomain on a chip with zero MemoryWindows must fail closed with OSCFG_DMA_DOMAIN in BOTH BoardPlatform and direct PlatformDtbWriter.Write/WriteOverlay.
        {
            var zeroWinChip = new CustomWindowsChip([]);
            var zeroWinNode = new NeutralStorageNode("st_zero_win", new StorageRequest("buf", 256u, 32u, "NO_SUCH_RAM"));
            var zeroWinBoard = new CustomDeviceListBoard(zeroWinChip, [zeroWinNode]);
            var zwCtx = new ValidationContext();
            var zwPlat = BoardPlatform.TryCreate(zeroWinBoard, isDerived: false, "zero_win.cs", null, zwCtx);
            Check(zwPlat is not null, "[ZeroMemoryWindows] BoardPlatform.TryCreate should construct before ValidateInto.");
            zwPlat!.ValidateInto(zwCtx);
            Check(zwCtx.Errors.Count == 1 && zwCtx.Errors[0].Category == "OSCFG_DMA_DOMAIN" &&
                  zwCtx.Errors[0].Description.Contains("NO_SUCH_RAM", StringComparison.Ordinal),
                $"[ZeroMemoryWindows] Explicit MemoryDomain with empty MemoryWindows must emit 1 OSCFG_DMA_DOMAIN; got: {string.Join("; ", zwCtx.Errors.Select(e => e.Format()))}");

            var zwDirectEx = ExpectInProcessInvalidData(() =>
                _ = PlatformDtbWriter.Write(new RawSingleDevicePlatform(zeroWinChip, zeroWinNode)));
            Check(zwDirectEx.Message.Contains("OSCFG_DMA_DOMAIN", StringComparison.Ordinal) &&
                  zwDirectEx.Message.Contains("neutral_storage.cs:st_zero_win", StringComparison.Ordinal),
                $"[ZeroMemoryWindows] Direct PlatformDtbWriter.Write must fail closed with OSCFG_DMA_DOMAIN + source ref: {zwDirectEx.Message}");

            var zwBasePlat = new RawSingleDevicePlatform(zeroWinChip, new NeutralStorageNode("base_no_dom", new StorageRequest("base_buf", 64u, 4u)));
            var zwOvEx = ExpectInProcessInvalidData(() =>
                _ = PlatformDtbWriter.WriteOverlay(zwBasePlat, [zeroWinNode], Aliases.Empty));
            Check(zwOvEx.Message.Contains("OSCFG_DMA_DOMAIN", StringComparison.Ordinal) &&
                  zwOvEx.Message.Contains("neutral_storage.cs:st_zero_win", StringComparison.Ordinal),
                $"[ZeroMemoryWindows] Direct PlatformDtbWriter.WriteOverlay must fail closed with OSCFG_DMA_DOMAIN + source ref: {zwOvEx.Message}");
        }

        // 7aj-c. Direct PlatformDtbWriter.Write & WriteOverlay fail-closed MemoryDomain checks (unknown, read-only, oversized) + canonical domain casing.
        {
            var directBasePlat = new RawSingleDevicePlatform(
                NeutralStorageChip.Instance,
                new NeutralStorageNode("base_ok_dom", new StorageRequest("ok_buf", 64u, 4u, "MAIN_RAM")));

            foreach (var (caseLabel, req) in new (string, StorageRequest)[]
            {
                ("UnknownDomain", new StorageRequest("unk_buf", 64u, 4u, "NO_SUCH_DOMAIN")),
                ("ReadOnlyDomain", new StorageRequest("ro_buf", 64u, 4u, "ROM_RO")),
                ("OversizedDomain", new StorageRequest("big_buf", 262_145u, 4u, "MAIN_RAM"))
            })
            {
                var badNode = new NeutralStorageNode($"bad_{caseLabel.ToLowerInvariant()}", req);
                var writeEx = ExpectInProcessInvalidData(() =>
                    _ = PlatformDtbWriter.Write(new RawSingleDevicePlatform(NeutralStorageChip.Instance, badNode)));
                Check(writeEx.Message.Contains("OSCFG_DMA_DOMAIN", StringComparison.Ordinal) &&
                      writeEx.Message.Contains($"neutral_storage.cs:{badNode.Name}", StringComparison.Ordinal),
                    $"[DirectWrite/{caseLabel}] Must fail closed with OSCFG_DMA_DOMAIN + source ref: {writeEx.Message}");

                var ovEx = ExpectInProcessInvalidData(() =>
                    _ = PlatformDtbWriter.WriteOverlay(directBasePlat, [badNode], Aliases.Empty));
                Check(ovEx.Message.Contains("OSCFG_DMA_DOMAIN", StringComparison.Ordinal) &&
                      ovEx.Message.Contains($"neutral_storage.cs:{badNode.Name}", StringComparison.Ordinal),
                    $"[DirectWriteOverlay/{caseLabel}] Must fail closed with OSCFG_DMA_DOMAIN + source ref: {ovEx.Message}");
            }

            // Positive: case-insensitive MemoryDomain (" main_ram ") emits canonical "MAIN_RAM" in both Write and WriteOverlay.
            var lowerNode = new NeutralStorageNode("lower_dom", new StorageRequest("lower_buf", 64u, 4u, " main_ram "));
            byte[] writeCanonicalDtb = PlatformDtbWriter.Write(new RawSingleDevicePlatform(NeutralStorageChip.Instance, lowerNode));
            using (var wDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(writeCanonicalDtb)))
            {
                string emittedDom = wDoc.RootElement.GetProperty("root").GetProperty("nodes")
                    .GetProperty("devices").GetProperty("nodes").GetProperty("lower_dom")
                    .GetProperty("nodes").GetProperty("hw-config").GetProperty("nodes").GetProperty("buf")
                    .GetProperty("properties").GetProperty("memory-domain").GetProperty("value").GetString()!;
                Check(emittedDom == "MAIN_RAM",
                    $"[DirectWrite/CanonicalDomain] Expected canonical 'MAIN_RAM', got '{emittedDom}'.");
            }

            byte[] ovCanonicalDtb = PlatformDtbWriter.WriteOverlay(directBasePlat, [lowerNode], Aliases.Empty);
            using (var oDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(ovCanonicalDtb)))
            {
                string emittedDom = oDoc.RootElement.GetProperty("root").GetProperty("nodes")
                    .GetProperty("devices").GetProperty("nodes").GetProperty("lower_dom")
                    .GetProperty("nodes").GetProperty("hw-config").GetProperty("nodes").GetProperty("buf")
                    .GetProperty("properties").GetProperty("memory-domain").GetProperty("value").GetString()!;
                Check(emittedDom == "MAIN_RAM",
                    $"[DirectWriteOverlay/CanonicalDomain] Expected canonical 'MAIN_RAM', got '{emittedDom}'.");
            }
        }

        // 7aj-d. [D1/T1] Direct PlatformDtbWriter.Write rejects external RW CRefStorage.MemoryDomain outside Chip.MemoryWindows
        //        with OSCFG_DMA_DOMAIN + source ref, while PlatformDtbWriter.WriteOverlay accepts that exact external RW domain!
        {
            var extSdramWin = new MemoryWindow(
                "FMC_SDRAM1",
                0xC000_0000UL,
                0xC000_0000UL,
                32UL * 1024UL * 1024UL,
                0x01UL,
                MemoryAccess.ReadWrite,
                CachePolicy.WriteBack,
                32u);
            var mergedWithExt = NeutralStorageChip.Instance.MemoryWindows.Concat([extSdramWin]).ToArray();
            var extStorageDev = new NeutralStorageNode("ext_sdram_dev", new StorageRequest("ext_buf", 1024u, 32u, "FMC_SDRAM1"));
            var baseWithExtPlat = new RawMultiDevicePlatform(
                NeutralStorageChip.Instance,
                [extStorageDev],
                memoryWindowsOverride: mergedWithExt);

            var extWriteEx = ExpectInProcessInvalidData(() => _ = PlatformDtbWriter.Write(baseWithExtPlat));
            Check(extWriteEx.Message.Contains("OSCFG_DMA_DOMAIN", StringComparison.Ordinal) &&
                  extWriteEx.Message.Contains("neutral_storage.cs:ext_sdram_dev", StringComparison.Ordinal) &&
                  extWriteEx.Message.Contains("FMC_SDRAM1", StringComparison.Ordinal),
                $"[DirectWrite/ExternalRWDomain] Must fail closed with OSCFG_DMA_DOMAIN + source ref: {extWriteEx.Message}");

            var okBaseWithExtPlat = new RawMultiDevicePlatform(
                NeutralStorageChip.Instance,
                [new NeutralStorageNode("base_onchip", new StorageRequest("ok_buf", 64u, 4u, "MAIN_RAM"))],
                memoryWindowsOverride: mergedWithExt);
            byte[] ovExtDtb = PlatformDtbWriter.WriteOverlay(okBaseWithExtPlat, [extStorageDev], Aliases.Empty);
            using var ovExtDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(ovExtDtb));
            string ovExtDom = ovExtDoc.RootElement.GetProperty("root").GetProperty("nodes")
                .GetProperty("devices").GetProperty("nodes").GetProperty("ext_sdram_dev")
                .GetProperty("nodes").GetProperty("hw-config").GetProperty("nodes").GetProperty("buf")
                .GetProperty("properties").GetProperty("memory-domain").GetProperty("value").GetString()!;
            Check(ovExtDom == "FMC_SDRAM1",
                $"[DirectWriteOverlay/ExternalRWDomain] Overlay must permit external RW domain 'FMC_SDRAM1', got '{ovExtDom}'.");
        }

        // 7ak. [U1-3] ClockHash.Compute rejects null clock value and CValueHasher rejects null CField.Value / CArray items (never hashing as tag 0u).
        {
            var nullClockEx = ExpectInProcessInvalidData(() =>
                _ = ClockHash.Compute(new CustomClockPlatform(NeutralStorageChip.Instance, null!)));
            Check(nullClockEx.Message.Contains("OSCFG_CONFIG_MISSING", StringComparison.Ordinal),
                $"ClockHash.Compute(null clock config) must fail closed with OSCFG_CONFIG_MISSING: {nullClockEx.Message}");

            var hashType = new CType("struct test_hash_cfg", "<test_hash.h>");
            var elemType = new CType("uint32_t", "<stdint.h>");

            var nullFieldValEx = ExpectInProcessInvalidData(() =>
            {
                using var sha = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
                CValueHasher.AppendCValue(sha, new CStruct(hashType, [new CField("x", null!)]));
            });
            Check(nullFieldValEx.Message.Contains("OSCFG_CONFIG_MISSING", StringComparison.Ordinal),
                $"CValueHasher CStruct null field value must fail closed with OSCFG_CONFIG_MISSING: {nullFieldValEx.Message}");

            var nullArrItemEx = ExpectInProcessInvalidData(() =>
            {
                using var sha = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
                CValueHasher.AppendCValue(sha, new CArray(elemType, [null!]));
            });
            Check(nullArrItemEx.Message.Contains("OSCFG_CONFIG_MISSING", StringComparison.Ordinal),
                $"CValueHasher CArray null element must fail closed with OSCFG_CONFIG_MISSING: {nullArrItemEx.Message}");

            foreach (var (hLabel, badReq) in new[]
            {
                ("Name/C0Bell", new StorageRequest("ring\u0007", 64u, 4u, "MAIN_RAM")),
                ("Name/Tab", new StorageRequest("rx\tring", 64u, 4u, "MAIN_RAM")),
                ("Name/Lf", new StorageRequest("rx\nring", 64u, 4u, "MAIN_RAM")),
                ("Name/Cr", new StorageRequest("rx\rring", 64u, 4u, "MAIN_RAM")),
                ("Name/Del", new StorageRequest("rx\u007Fring", 64u, 4u, "MAIN_RAM")),
                ("Name/WhitespaceOnly", new StorageRequest("   ", 64u, 4u, "MAIN_RAM")),
                ("MemoryDomain/C0Vt", new StorageRequest("ring_ok", 64u, 4u, "\vMAIN_RAM\f")),
                ("MemoryDomain/BareFf", new StorageRequest("ring_ok", 64u, 4u, "\f")),
                ("MemoryDomain/Tab", new StorageRequest("ring_ok", 64u, 4u, "MAIN\tRAM")),
                ("MemoryDomain/BareTab", new StorageRequest("ring_ok", 64u, 4u, "\t")),
                ("MemoryDomain/Lf", new StorageRequest("ring_ok", 64u, 4u, "MAIN\nRAM")),
                ("MemoryDomain/Cr", new StorageRequest("ring_ok", 64u, 4u, "MAIN\rRAM")),
                ("MemoryDomain/Del", new StorageRequest("ring_ok", 64u, 4u, "MAIN_RAM\u007F"))
            })
            {
                var badHashEx = ExpectInProcessInvalidData(() =>
                {
                    using var sha = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
                    CValueHasher.AppendCValue(sha, new CRefStorage(badReq));
                });
                Check(badHashEx.Message.Contains("OSCFG_CONFIG_MISSING", StringComparison.Ordinal),
                    $"CValueHasher CRefStorage ({hLabel}) must fail closed with OSCFG_CONFIG_MISSING: {badHashEx.Message}");
            }
        }

        // 7al & 7am. [U1-4 & U1-5] Unloaded non-TPA Policy.AdditionalReferencePaths collision fail-closed + ReflectionTypeLoadException wrapping.
        {
            string tempDir = Path.Combine(Path.GetTempPath(), "csconfig_u1_4_5_" + Guid.NewGuid().ToString("N"));
            Directory.CreateDirectory(tempDir);
            AssemblyLoadContext? isolatedHostAlc = null;
            try
            {
                string dirA = Path.Combine(tempDir, "dirA");
                string dirB = Path.Combine(tempDir, "dirB");
                Directory.CreateDirectory(dirA);
                Directory.CreateDirectory(dirB);

                string vendorA = Path.Combine(dirA, "UnloadedVendorPolicy.dll");
                string vendorB = Path.Combine(dirB, "UnloadedVendorPolicy.dll");
                string vendorDeviceB = Path.Combine(dirB, "UnloadedVendorPolicy.device.dll");

                static void EmitSimpleDll(string outPath, string asmName, string source, IReadOnlyList<string>? extraRefs = null)
                {
                    using var fs = new FileStream(outPath, FileMode.Create, FileAccess.Write, FileShare.None);
                    RoslynCompiler.EmitAssemblyFromFiles(
                        asmName,
                        [(Path.GetFileNameWithoutExtension(outPath) + ".cs", source)],
                        extraRefs ?? [],
                        fs,
                        systemReferencesOnly: true);
                }

                EmitSimpleDll(vendorA, "UnloadedVendorPolicy", "namespace VendorPolicy { public static class Marker { public const int V = 1; } }");
                EmitSimpleDll(vendorB, "UnloadedVendorPolicy", "namespace VendorPolicy { public static class Marker { public const int V = 2; } }");
                File.Copy(vendorB, vendorDeviceB, overwrite: true);

                string boardCs = Path.Combine(tempDir, "neutral_policy_board.cs");
                File.WriteAllText(boardCs, """
                    using CSConfig.Hardware;
                    public sealed class PolicyCheckChip : IChip
                    {
                        public static readonly PolicyCheckChip Instance = new();
                        public string Name => "POLICY_SOC";
                        public string Architecture => "riscv";
                        public IReadOnlyDictionary<string, string> Identity => new Dictionary<string, string> { ["part"] = "POLICY_SOC" };
                        public IReadOnlyList<MemoryWindow> MemoryWindows => [new MemoryWindow("MAIN_RAM", 0x20000000, 0x20000000, 0x10000, 0, MemoryAccess.ReadWrite, CachePolicy.None, 0)];
                        public IReadOnlyList<IProviderNode> Providers => [];
                    }
                    public sealed class PolicyCheckClock : IClockPlan
                    {
                        public static readonly PolicyCheckClock Instance = new();
                        public ulong SystemClockHz => 100_000_000UL;
                        public CValue Config => new CStruct(new CType("struct p_clk", "<p.h>"), [new CField("hz", new CInt(100_000_000UL, CIntKind.U32))]);
                        public void Validate(ValidationContext ctx, IChip chip) { }
                    }
                    public sealed class PolicyCheckBoard : BoardDefinition
                    {
                        public override string Name => "policy-check-board";
                        public override IChip Chip => PolicyCheckChip.Instance;
                        public override IClockPlan Clock => PolicyCheckClock.Instance;
                        public override IEnumerable<IDeviceNode> Devices => [];
                        public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x08000000, 16 * 1024) };
                    }
                    """);

                string outDtb = Path.Combine(tempDir, "policy_check.dtb");

                // 7al-1: Policy ref dirA/UnloadedVendorPolicy.dll vs --ref dirB/UnloadedVendorPolicy.dll -> must fail closed.
                var refCollisionEx = ExpectInProcessInvalidData(() =>
                    _ = StandaloneDtbCompiler.Compile(new DtbCompileRequest(
                        SourcePath: boardCs,
                        OutputDtbPath: outDtb,
                        ExtraReferenceDlls: [vendorB],
                        Policy: new AdditionalRefHostPolicy([vendorA]))));
                Check(refCollisionEx.Message.Contains("collides with host policy reference", StringComparison.Ordinal),
                    $"[U1-4/--ref] Distinct path colliding with unloaded Policy ref must fail closed: {refCollisionEx.Message}");

                // 7al-2: Policy ref dirA/UnloadedVendorPolicy.dll vs device SDK DLL dirB/UnloadedVendorPolicy.device.dll -> must fail closed.
                var devCollisionEx = ExpectInProcessInvalidData(() =>
                    _ = StandaloneDtbCompiler.Compile(new DtbCompileRequest(
                        SourcePath: boardCs,
                        OutputDtbPath: outDtb,
                        ExtraReferenceDlls: [vendorDeviceB],
                        Policy: new AdditionalRefHostPolicy([vendorA]))));
                Check(devCollisionEx.Message.Contains("collides with host policy reference", StringComparison.Ordinal),
                    $"[U1-4/.device.dll] Device SDK DLL colliding with unloaded Policy ref must fail closed: {devCollisionEx.Message}");

                // 7al-3: Duplicate simple name with distinct paths within Policy.AdditionalReferencePaths -> must fail closed.
                var dupPolicyEx = ExpectInProcessInvalidData(() =>
                    _ = StandaloneDtbCompiler.Compile(new DtbCompileRequest(
                        SourcePath: boardCs,
                        OutputDtbPath: outDtb,
                        Policy: new AdditionalRefHostPolicy([vendorA, vendorB]))));
                Check(dupPolicyEx.Message.Contains("Duplicate host policy reference simple name", StringComparison.Ordinal),
                    $"[U1-4/dup-policy] Duplicate policy simple name with distinct paths must fail closed: {dupPolicyEx.Message}");

                // 7al-4: Positive control: exact same path in Policy.AdditionalReferencePaths and --ref loads via parentHostAlc cleanly.
                isolatedHostAlc = new AssemblyLoadContext("IsolatedVendorPolicyHostAlc", isCollectible: true);
                var okRes = StandaloneDtbCompiler.Compile(new DtbCompileRequest(
                    SourcePath: boardCs,
                    OutputDtbPath: outDtb,
                    ExtraReferenceDlls: [vendorA],
                    Policy: new AdditionalRefHostPolicy([vendorA], isolatedHostAlc)));
                Check(okRes.DtbBytes.Length > 40,
                    "[U1-4/same-path] Matching --ref and Policy.AdditionalReferencePaths path must compile cleanly via parentHostAlc.");

                // 7am: [U1-5] ReflectionTypeLoadException from base .board.dll missing a dependency is wrapped cleanly with OSCFG_TOPOLOGY + LoaderExceptions.
                string missingDepDll = Path.Combine(tempDir, "MissingBoardDep.dll");
                string brokenBoardDll = Path.Combine(tempDir, "BrokenDep.board.dll");
                EmitSimpleDll(missingDepDll, "MissingBoardDep", "namespace MissingDepNs { public abstract class MissingBase {} }");
                EmitSimpleDll(
                    brokenBoardDll,
                    "BrokenDep.board",
                    "public sealed class BrokenBoardType : MissingDepNs.MissingBase {}",
                    [typeof(IChip).Assembly.Location, missingDepDll]);

                string dummyOvCs = Path.Combine(tempDir, "dummy_ov.cs");
                File.WriteAllText(dummyOvCs, """
                    using CSConfig.Hardware;
                    public sealed class DummyOv : OverlayDefinition
                    {
                        public override string Name => "dummy-ov";
                        public override IEnumerable<IDeviceNode> GetDevices(BoardDefinition baseBoard) => [];
                    }
                    """);

                var rtleEx = ExpectInProcessInvalidData(() =>
                    _ = StandaloneDtbCompiler.Compile(new DtbCompileRequest(
                        SourcePath: dummyOvCs,
                        OutputDtbPath: Path.Combine(tempDir, "dummy_ov.dtb"),
                        BaseBoardDllPath: brokenBoardDll,
                        Policy: null)));
                Check(rtleEx.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal) &&
                      rtleEx.Message.Contains("MissingBoardDep", StringComparison.Ordinal),
                    $"[U1-5] ReflectionTypeLoadException must wrap as OSCFG_TOPOLOGY with LoaderExceptions details: {rtleEx.Message}");
            }
            finally
            {
                isolatedHostAlc?.Unload();
                try { Directory.Delete(tempDir, recursive: true); } catch { }
            }
        }

        // 7an. [U2-1 & U2-2] NuttXDtbCompilePolicy.ValidateOverlay, StorageLayoutBuilder, I2cFamily, and DisplayFamily null/exception guards.
        {
            var baseH723Board = new STM32H723ZGT6BaseForPolicyTests();
            var baseBpCtx = new ValidationContext();
            var baseBp = BoardPlatform.TryCreate(baseH723Board, isDerived: false, "base_policy.cs", null, baseBpCtx);
            Check(baseBp is not null && !baseBpCtx.HasErrors, "Base H723 board for U2-1 policy test must create cleanly.");

            var throwHwNode = new ThrowingCfgGpioNode("ov_throw_hw", throwHw: true, throwFam: false);
            var throwFamNode = new ThrowingCfgGpioNode("ov_throw_fam", throwHw: false, throwFam: true);
            var nullResStorageNode = new NullResStorageGpioNode("ov_null_rs");
            var nullStorageItemNode = new NullStorageItemGpioNode("ov_null_st_item");

            var polCtx = new ValidationContext();
            NuttXDtbCompilePolicy.Instance.ValidateOverlay(
                baseBp!,
                baseH723Board,
                [throwHwNode, throwFamNode, nullResStorageNode, nullStorageItemNode],
                Aliases.Empty,
                "u2-1-ov",
                "u2_1_ov.cs",
                null,
                polCtx);

            Check(polCtx.Errors.Any(e => e.Category == "OSCFG_CONFIG_MISSING" && e.Description.Contains("Boom in HwConfig", StringComparison.Ordinal)),
                $"[U2-1/HwConfig] Must normalize throwing HwConfig getter inside ValidateOverlay: {string.Join("; ", polCtx.Errors.Select(e => e.Format()))}");
            Check(polCtx.Errors.Any(e => e.Category == "OSCFG_CONFIG_MISSING" && e.Description.Contains("Boom in FamilyConfig", StringComparison.Ordinal)),
                $"[U2-1/FamilyConfig] Must normalize throwing FamilyConfig getter inside ValidateOverlay: {string.Join("; ", polCtx.Errors.Select(e => e.Format()))}");
            Check(polCtx.Errors.Count == 2 &&
                  !polCtx.Errors.Any(e => e.Format().Contains("ov_null_rs", StringComparison.Ordinal) ||
                                          e.Format().Contains("ov_null_st_item", StringComparison.Ordinal)),
                $"[U2-1/NullResourcesStorage] Expected exactly 2 errors (throwing nodes only) and zero errors for null Resources/Storage (got {polCtx.Errors.Count}): {string.Join("; ", polCtx.Errors.Select(e => e.Format()))}");

            // Base platform containing an IDeviceNode with Resources == null must not throw ANE in DeriveRequirements -> DeviceUsesDma.
            var baseNullResCtx = new ValidationContext();
            NuttXDtbCompilePolicy.Instance.ValidateOverlay(
                new RawDevicesPlatform(STM32H723ZGT6.Chip, [nullResStorageNode]),
                baseH723Board,
                [],
                Aliases.Empty,
                "base-null-res-ov",
                "base_null_res_ov.cs",
                null,
                baseNullResCtx);
            Check(!baseNullResCtx.HasErrors,
                $"[F1/BaseNullResources] ValidateOverlay/DeriveRequirements must handle base device with Resources == null without ANE: {string.Join("; ", baseNullResCtx.Errors.Select(e => e.Format()))}");

            // StorageLayoutBuilder.ValidateBoardDomainBudgets handles null Resources, null Storage, and null Storage items cleanly.
            var nullStorageBudgetCtx = new ValidationContext();
            var slbType = typeof(HardwareProfile).Assembly.GetType("CSConfig.NuttX.StorageLayoutBuilder")
                ?? throw new InvalidDataException("Missing internal type CSConfig.NuttX.StorageLayoutBuilder.");
            var validateDomainBudgets = slbType.GetMethod("ValidateBoardDomainBudgets", System.Reflection.BindingFlags.Public | System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Static)
                ?? throw new InvalidDataException("Missing StorageLayoutBuilder.ValidateBoardDomainBudgets method.");
            validateDomainBudgets.Invoke(null, [
                new RawDevicesPlatform(STM32H723ZGT6.Chip,
                    [new NullResStorageFamilyNode("uart_null_rs", UartFamily.Ref), new NullStorageItemFamilyNode("uart_null_st", UartFamily.Ref)]),
                nullStorageBudgetCtx,
                "null_storage_budget.cs",
                null
            ]);
            Check(!nullStorageBudgetCtx.HasErrors,
                "[U2-1/StorageLayoutBuilder] ValidateBoardDomainBudgets must handle null Resources, null Storage, and null Storage items cleanly.");

            // [U2-2] I2cFamily.ValidateBoard with II2cBus.Source == null + exceeding MaxSessions.
            var nullSrcI2cBus = new NullSourceI2cBusNode("i2c_null_src", maxSessions: 1u);
            var i2cSlave1 = new MinimalI2cSlaveNode("slave1", nullSrcI2cBus, 1u);
            var i2cSlave2 = new MinimalI2cSlaveNode("slave2", nullSrcI2cBus, 1u);
            var i2cCtx = new ValidationContext();
            I2cFamily.Package.ValidateBoard(
                new RawDevicesPlatform(STM32H723ZGT6.Chip, [nullSrcI2cBus, i2cSlave1, i2cSlave2]),
                i2cCtx);
            Check(i2cCtx.Errors.Any(e => e.Category == "OSCFG_CONFIG_MISSING" && e.Description.Contains("MaxSessions", StringComparison.Ordinal)),
                $"[U2-2/I2cFamily] Null II2cBus.Source must report OSCFG_CONFIG_MISSING without ANE: {string.Join("; ", i2cCtx.Errors.Select(e => e.Format()))}");

            // [U2-2] DisplayFamily.ValidateDisplayBandwidth with IDisplayNode.Source == null (both Error >90% and Warning >75%).
            var nullSrcDisp = new NullSourceDisplayNode("disp_null_src", pixelClockHz: 50_000_000u, DisplayPixelFormat.Argb8888);
            var dispErrCtx = new ValidationContext();
            DisplayFamily.ValidateDisplayBandwidth(nullSrcDisp, ramBusWidthBits: 16u, ramClockHz: 100_000_000UL, dispErrCtx);
            Check(dispErrCtx.Errors.Any(e => e.Category == "OSCFG_DISPLAY_BANDWIDTH"),
                $"[U2-2/DisplayFamily/Error] Null IDisplayNode.Source must report error without ANE: {string.Join("; ", dispErrCtx.Errors.Select(e => e.Format()))}");

            var dispWarnCtx = new ValidationContext();
            DisplayFamily.ValidateDisplayBandwidth(nullSrcDisp, ramBusWidthBits: 32u, ramClockHz: 95_000_000UL, dispWarnCtx);
            Check(!dispWarnCtx.HasErrors && dispWarnCtx.Warnings.Any(w => w.Category == "OSCFG_DISPLAY_BANDWIDTH"),
                $"[U2-2/DisplayFamily/Warning] Null IDisplayNode.Source must report warning without ANE: {string.Join("; ", dispWarnCtx.Diagnostics.Select(d => d.Format()))}");
        }

        // 7ao. [F2] Type discovery ignores open generic helpers (!ContainsGenericParameters) and normalizes MissingMethodException / MemberAccessException.
        {
            string tempDir = Path.Combine(Path.GetTempPath(), "csconfig_f2_" + Guid.NewGuid().ToString("N"));
            Directory.CreateDirectory(tempDir);
            try
            {
                const string basePreamble = """
                    using CSConfig.Hardware;
                    public sealed class F2Chip : IChip
                    {
                        public static readonly F2Chip Instance = new();
                        public string Name => "F2_SOC";
                        public string Architecture => "riscv";
                        public IReadOnlyDictionary<string, string> Identity => new Dictionary<string, string> { ["part"] = "F2_SOC" };
                        public IReadOnlyList<MemoryWindow> MemoryWindows => [new MemoryWindow("MAIN_RAM", 0x20000000, 0x20000000, 0x10000, 0, MemoryAccess.ReadWrite, CachePolicy.None, 0)];
                        public IReadOnlyList<IProviderNode> Providers => [];
                    }
                    public sealed class F2Clock : IClockPlan
                    {
                        public static readonly F2Clock Instance = new();
                        public ulong SystemClockHz => 100_000_000UL;
                        public CValue Config => new CStruct(new CType("struct f2_clk", "<f2.h>"), [new CField("hz", new CInt(100_000_000UL, CIntKind.U32))]);
                        public void Validate(ValidationContext ctx, IChip chip) { }
                    }
                    """;

                // 1. Open generic non-abstract helper BoardDefinition base class must be ignored (not counted as a 2nd board).
                string genericBoardCs = Path.Combine(tempDir, "generic_board.cs");
                string genericBoardDll = Path.Combine(tempDir, "F2Generic.board.dll");
                File.WriteAllText(genericBoardCs, basePreamble + """
                    public class HelperBoardBase<T> : BoardDefinition
                    {
                        public override string Name => "helper-base";
                        public override IChip Chip => F2Chip.Instance;
                        public override IClockPlan Clock => F2Clock.Instance;
                        public override IEnumerable<IDeviceNode> Devices => [];
                        public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x08000000, 16 * 1024) };
                    }
                    public sealed class ConcreteF2Board : HelperBoardBase<int>
                    {
                        public override string Name => "f2-concrete-board";
                    }
                    """);
                var boardRes = StandaloneDtbCompiler.Compile(new DtbCompileRequest(
                    SourcePath: genericBoardCs,
                    OutputDtbPath: Path.Combine(tempDir, "generic_board.dtb"),
                    EmitBoardDllPath: genericBoardDll));
                Check(boardRes.DtbBytes.Length > 40 && File.Exists(genericBoardDll),
                    "[F2/GenericBoardHelper] Non-abstract open generic BoardDefinition helper must be ignored cleanly.");

                // 2. Open generic non-abstract helper OverlayDefinition base class must be ignored.
                string genericOvCs = Path.Combine(tempDir, "generic_ov.cs");
                File.WriteAllText(genericOvCs, """
                    using CSConfig.Hardware;
                    public sealed class F2DummyDev : IDeviceNode
                    {
                        private static readonly FamilyRef Fam = new("f2_fam", "F2_FAM", new CType("struct f2_dev", "<f2.h>"), new CType("struct f2_fam_cfg", "<f2.h>"), "<f2.h>", "<f2.h>");
                        private static readonly DriverRef Drv = new("f2_drv", "f2,drv", "<f2.h>", "F2_DRV", Fam);
                        public string Name => "f2_dev0";
                        public IDeviceNode? Parent => null;
                        public FamilyRef Family => Fam;
                        public DriverRef Driver => Drv;
                        public InitLevel Level => InitLevel.Bus;
                        public SourceRef Source => new("generic_ov.cs", "f2_dev0");
                        public IEnumerable<ResourceUse> Resources => [];
                        public IEnumerable<StorageRequest> Storage => [];
                        public CValue FamilyConfig => CNull.Value;
                        public CValue HwConfig => CNull.Value;
                        public void Validate(ValidationContext ctx) { }
                    }
                    public class HelperOverlayBase<T> : OverlayDefinition
                    {
                        public override string Name => "helper-ov";
                        public override IEnumerable<IDeviceNode> GetDevices(BoardDefinition baseBoard) => [new F2DummyDev()];
                    }
                    public sealed class ConcreteF2Overlay : HelperOverlayBase<int>
                    {
                        public override string Name => "f2-concrete-ov";
                    }
                    """);
                var ovRes = StandaloneDtbCompiler.Compile(new DtbCompileRequest(
                    SourcePath: genericOvCs,
                    OutputDtbPath: Path.Combine(tempDir, "generic_ov.dtb"),
                    BaseBoardDllPath: genericBoardDll));
                Check(ovRes.DtbBytes.Length > 40,
                    "[F2/GenericOverlayHelper] Non-abstract open generic OverlayDefinition helper must be ignored cleanly.");

                // 3. BoardDefinition with parameterized-only primary constructor must normalize MissingMethodException -> OSCFG_TOPOLOGY.
                string paramBoardCs = Path.Combine(tempDir, "param_board.cs");
                File.WriteAllText(paramBoardCs, basePreamble + """
                    public sealed class ParamCtorBoard(int x) : BoardDefinition
                    {
                        public override string Name => $"param-board-{x}";
                        public override IChip Chip => F2Chip.Instance;
                        public override IClockPlan Clock => F2Clock.Instance;
                        public override IEnumerable<IDeviceNode> Devices => [];
                        public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x08000000, 16 * 1024) };
                    }
                    """);
                var paramBoardEx = ExpectInProcessInvalidData(() =>
                    _ = StandaloneDtbCompiler.Compile(new DtbCompileRequest(
                        SourcePath: paramBoardCs,
                        OutputDtbPath: Path.Combine(tempDir, "param_board.dtb"))));
                Check(paramBoardEx.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal) &&
                      paramBoardEx.Message.Contains("public parameterless constructor", StringComparison.Ordinal),
                    $"[F2/ParamCtorBoard] Parameterized-only BoardDefinition ctor must normalize to OSCFG_TOPOLOGY: {paramBoardEx.Message}");

                // 4. OverlayDefinition with parameterized-only constructor & internal parameterless constructor must normalize -> OSCFG_TOPOLOGY.
                foreach (var (ovLabel, ovSrc) in new[]
                {
                    ("ParamCtorOverlay", """
                        using CSConfig.Hardware;
                        public sealed class ParamCtorOverlay(int x) : OverlayDefinition
                        {
                            public override string Name => $"param-ov-{x}";
                            public override IEnumerable<IDeviceNode> GetDevices(BoardDefinition baseBoard) => [];
                        }
                        """),
                    ("InternalCtorOverlay", """
                        using CSConfig.Hardware;
                        public sealed class InternalCtorOverlay : OverlayDefinition
                        {
                            internal InternalCtorOverlay() { }
                            public override string Name => "internal-ov";
                            public override IEnumerable<IDeviceNode> GetDevices(BoardDefinition baseBoard) => [];
                        }
                        """)
                })
                {
                    string badOvCs = Path.Combine(tempDir, ovLabel + ".cs");
                    File.WriteAllText(badOvCs, ovSrc);
                    var badOvEx = ExpectInProcessInvalidData(() =>
                        _ = StandaloneDtbCompiler.Compile(new DtbCompileRequest(
                            SourcePath: badOvCs,
                            OutputDtbPath: Path.Combine(tempDir, ovLabel + ".dtb"),
                            BaseBoardDllPath: genericBoardDll)));
                    Check(badOvEx.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal) &&
                          badOvEx.Message.Contains("public parameterless constructor", StringComparison.Ordinal),
                        $"[F2/{ovLabel}] Non-public/parameterized OverlayDefinition ctor must normalize to OSCFG_TOPOLOGY: {badOvEx.Message}");
                }
            }
            finally
            {
                try { Directory.Delete(tempDir, recursive: true); } catch { }
            }
        }
    }
}

static InvalidDataException ExpectInProcessInvalidData(Action action)
{
    try
    {
        action();
    }
    catch (InvalidDataException ex)
    {
        return ex;
    }
    throw new InvalidOperationException("Expected InvalidDataException but call succeeded.");
}

static void RunCliAndStandaloneTests(string workDir, string repoRoot, string publishedSdkDir, byte[] h723BaseDtb)
{
    Directory.CreateDirectory(workDir);

    // Build CSConfig.Cli + CSConfig.NuttX into a temporary runnable directory (outside source tree!).
    string cliArtifacts = Path.Combine(workDir, "cli-artifacts");
    RunProcessOrThrow(
        "dotnet",
        ["build", Path.Combine(repoRoot, "nuttx", "tools", "CSConfig", "Cli", "CSConfig.Cli.csproj"),
         "-c", "Debug", $"-p:ArtifactsPath={cliArtifacts}", "--nologo", "-v", "quiet"],
        repoRoot);
    RunProcessOrThrow(
        "dotnet",
        ["build", Path.Combine(repoRoot, "nuttx", "tools", "CSConfig", "Hosts", "NuttX", "CSConfig.NuttX.csproj"),
         "-c", "Debug", $"-p:ArtifactsPath={cliArtifacts}", "--nologo", "-v", "quiet"],
        repoRoot);

    string cliOut = Path.Combine(cliArtifacts, "bin", "CSConfig.Cli", "debug");
    string nuttxOut = Path.Combine(cliArtifacts, "bin", "CSConfig.NuttX", "debug");
    string cliHostsDir = Path.Combine(cliOut, "hosts", "nuttx");
    Directory.CreateDirectory(cliHostsDir);
    foreach (string f in Directory.GetFiles(nuttxOut))
        File.Copy(f, Path.Combine(cliHostsDir, Path.GetFileName(f)), overwrite: true);

    string cliDll = Path.Combine(cliOut, "CSConfig.Cli.dll");

    // 1. csconfig --host nuttx compile-dtb --help
    var helpRes = RunProcess("dotnet", [cliDll, "--host", "nuttx", "compile-dtb", "--help"], workDir);
    Check(helpRes.ExitCode == 0 &&
          helpRes.Stdout.Contains("--source", StringComparison.Ordinal) &&
          helpRes.Stdout.Contains("--base-board", StringComparison.Ordinal) &&
          helpRes.Stdout.Contains("--sdk", StringComparison.Ordinal) &&
          helpRes.Stdout.Contains("--ref", StringComparison.Ordinal) &&
          helpRes.Stdout.Contains("--output", StringComparison.Ordinal) &&
          helpRes.Stdout.Contains("--emit-board-dll", StringComparison.Ordinal),
        $"compile-dtb --help failed (rc={helpRes.ExitCode}):\n{helpRes.Stdout}\n{helpRes.Stderr}");

    // 2. Pure OS-neutral --host none full board DTB (+ --emit-board-dll) and overlay DTB (--base-board).
    string neutralDir = Path.Combine(workDir, "neutral");
    Directory.CreateDirectory(neutralDir);
    string neutralBoardCs = Path.Combine(neutralDir, "neutral_board.cs");
    File.WriteAllText(neutralBoardCs, """
        using System.Collections.Generic;
        using CSConfig.Hardware;

        namespace NeutralDemo;

        public sealed class NeutralChip : IChip
        {
            public static readonly NeutralChip Instance = new();
            public string Name => "NEUTRAL_SOC";
            public string Architecture => "riscv";
            public IReadOnlyDictionary<string, string> Identity { get; } = new Dictionary<string, string> { ["ram_base"] = "0x80000000", ["ram_bytes"] = "262144" };
            public IReadOnlyList<MemoryWindow> MemoryWindows { get; } =
            [
                new("MAIN_RAM", 0x80000000UL, 0x80000000UL, 262144UL, 0x01UL, MemoryAccess.ReadWrite, CachePolicy.None, 0u)
            ];
            public IReadOnlyList<IProviderNode> Providers => [];
        }

        public sealed record NeutralClock : IClockPlan
        {
            public ulong SystemClockHz => 120_000_000UL;
            public CValue Config => new CInt(120_000_000UL, CIntKind.U32);
            public void Validate(ValidationContext ctx, IChip chip) { }
        }

        public sealed record NeutralSensor : DeviceNode
        {
            public uint Channel { get; }
            public NeutralSensor(string name, uint channel) : base(name, "neutral_board.cs", name) => Channel = channel;
            private static readonly CType HwType = new("struct s_hw", "<s.h>");
            public static readonly FamilyRef Fam = new("sensor", "NEUTRAL_SENSOR", new CType("struct s_dev", "<s.h>"), new CType("struct s_cfg", "<s.h>"), "<s.h>", "<s.h>");
            public static readonly DriverRef Drv = new("neutral_sensor_drv", "demo,neutral-sensor", "<s.h>", "NEUTRAL_SENSOR_DRV", Fam,
                new CStruct(HwType, [new CField("ch", new CInt(0, CIntKind.U32))]));
            public override FamilyRef Family => Fam;
            public override DriverRef Driver => Drv;
            public override InitLevel Level => InitLevel.External;
            public override IEnumerable<ResourceUse> Resources => [];
            public override CValue FamilyConfig => CNull.Value;
            public override CValue HwConfig => new CStruct(HwType, [new CField("ch", new CInt(Channel, CIntKind.U32))]);
            public override void Validate(ValidationContext ctx)
            {
                ctx.Claim(new ResourceKey("channel", Channel.ToString()), Source, Name);
            }
        }

        public sealed class NeutralBaseBoard : BoardDefinition
        {
            public static readonly FamilyRef ActuatorFam = new("actuator", "NEUTRAL_ACTUATOR", new CType("struct a_dev", "<a.h>"), new CType("struct a_cfg", "<a.h>"), "<a.h>", "<a.h>");
            public override string Name => "neutral-demo";
            public override IChip Chip => NeutralChip.Instance;
            public override IClockPlan Clock { get; } = new NeutralClock();
            public override IEnumerable<IDeviceNode> Devices => [new NeutralSensor("sens0", 0)];
            public override Aliases Aliases => [Alias.Required("primary_sensor", "sens0")];
            public override FirmwareDecl Firmware => new()
            {
                Dtb = DtbPartition.Flash(0x80030000, 16 * 1024),
                OptionalAliases = [("aux_actuator", ActuatorFam)]
            };
        }
        """ + "\n", new UTF8Encoding(false));

    string neutralBaseDtbPath = Path.Combine(neutralDir, "neutral.dtb");
    string neutralBoardDllPath = Path.Combine(neutralDir, "Neutral.demo.board.dll");
    var neutralBaseRes = RunProcess("dotnet", [
        cliDll, "--host", "none", "compile-dtb",
        "--source", neutralBoardCs,
        "--output", neutralBaseDtbPath,
        "--emit-board-dll", neutralBoardDllPath
    ], workDir);
    Check(neutralBaseRes.ExitCode == 0 && File.Exists(neutralBaseDtbPath) && File.Exists(neutralBoardDllPath),
        $"--host none compile-dtb board failed (rc={neutralBaseRes.ExitCode}):\n{neutralBaseRes.Stdout}\n{neutralBaseRes.Stderr}");
    AssertPureIlAssembly(neutralBoardDllPath, "Neutral.demo.board");

    string neutralBaseClockHex;
    using (var doc = JsonDocument.Parse(FdtDecoder.DecodeToJson(File.ReadAllBytes(neutralBaseDtbPath))))
    {
        var props = doc.RootElement.GetProperty("root").GetProperty("properties");
        Check(!props.TryGetProperty("firmware-fingerprint", out _),
            "--host none early-boot full DTB must omit firmware-fingerprint.");
        neutralBaseClockHex = props.GetProperty("clock-hash").GetProperty("hex").GetString()!;
        Check(neutralBaseClockHex.Length == 64 && neutralBaseClockHex != new string('0', 64),
            "--host none full DTB must emit 32-byte clock-hash.");
    }

    // Compile pure OS-neutral overlay against Neutral.demo.board.dll (self-contained, no *.soc.dll needed!).
    string neutralOverlayCs = Path.Combine(neutralDir, "neutral_overlay.cs");
    File.WriteAllText(neutralOverlayCs, """
        using System.Collections.Generic;
        using CSConfig.Hardware;
        using NeutralDemo;

        public sealed class NeutralAuxOverlay : OverlayDefinition
        {
            public override string Name => "neutral-aux";
            public override IEnumerable<IDeviceNode> GetDevices(BoardDefinition baseBoard) =>
                [new NeutralSensor("sens1", 1)];
            public override Aliases GetAliases(BoardDefinition baseBoard) =>
                [Alias.Bind("aux_sensor", "sens1")];
        }
        """ + "\n", new UTF8Encoding(false));

    string neutralOverlayDtbPath = Path.Combine(neutralDir, "neutral_overlay.dtb");
    var neutralOvRes = RunProcess("dotnet", [
        cliDll, "--host", "none", "compile-dtb",
        "--source", neutralOverlayCs,
        "--base-board", neutralBoardDllPath,
        "--output", neutralOverlayDtbPath
    ], workDir);
    Check(neutralOvRes.ExitCode == 0 && File.Exists(neutralOverlayDtbPath),
        $"--host none compile-dtb overlay failed (rc={neutralOvRes.ExitCode}):\n{neutralOvRes.Stdout}\n{neutralOvRes.Stderr}");

    using (var doc = JsonDocument.Parse(FdtDecoder.DecodeToJson(File.ReadAllBytes(neutralOverlayDtbPath))))
    {
        var root = doc.RootElement.GetProperty("root");
        var props = root.GetProperty("properties");
        Check(props.GetProperty("is-overlay").GetProperty("value").GetUInt32() == 1u &&
              props.GetProperty("clock-hash").GetProperty("hex").GetString() == neutralBaseClockHex &&
              !props.TryGetProperty("firmware-fingerprint", out _) &&
              !props.TryGetProperty("is-derived", out _) &&
              !root.GetProperty("nodes").TryGetProperty("memory-windows", out _) &&
              !root.GetProperty("nodes").TryGetProperty("chosen", out _) &&
              root.GetProperty("nodes").GetProperty("aliases").GetProperty("properties").GetProperty("aux_sensor").GetProperty("value").GetString() == "sens1",
            "Neutral overlay DTB wire format check failed.");
    }

    // Pure OS-neutral --host none negative: unbound OptionalAliases FamilyRef mismatch must be rejected in neutral mode!
    string neutralBadOptAliasCs = Path.Combine(neutralDir, "neutral_bad_opt_alias.cs");
    File.WriteAllText(neutralBadOptAliasCs, """
        using System.Collections.Generic;
        using CSConfig.Hardware;
        using NeutralDemo;

        public sealed class NeutralBadOptAliasOverlay : OverlayDefinition
        {
            public override string Name => "neutral-bad-opt-alias";
            public override IEnumerable<IDeviceNode> GetDevices(BoardDefinition baseBoard) =>
                [new NeutralSensor("sens2", 2)];
            public override Aliases GetAliases(BoardDefinition baseBoard) =>
                [Alias.Bind("aux_actuator", "sens2")];
        }
        """ + "\n", new UTF8Encoding(false));

    var neutralBadOptAliasRes = RunProcess("dotnet", [
        cliDll, "--host", "none", "compile-dtb",
        "--source", neutralBadOptAliasCs,
        "--base-board", neutralBoardDllPath,
        "--output", Path.Combine(neutralDir, "neutral_bad_opt_alias.dtb")
    ], workDir);
    string neutralBadOptAliasOut = neutralBadOptAliasRes.Stderr + neutralBadOptAliasRes.Stdout;
    Check(neutralBadOptAliasRes.ExitCode != 0 &&
          neutralBadOptAliasOut.Contains("OSCFG_CONFIG_MISSING", StringComparison.Ordinal) &&
          neutralBadOptAliasOut.Contains("expected family 'actuator'", StringComparison.Ordinal),
        $"--host none must reject unbound OptionalAliases FamilyRef mismatch (rc={neutralBadOptAliasRes.ExitCode}):\n{neutralBadOptAliasOut}");

    // 3. Real STM32H723 overlay via CLI with BOTH omitted --host (auto-discover NuttX) AND explicit --host nuttx,
    //    WITHOUT passing --sdk (proving sibling auto-discovery from --base-board directory!).
    string h7OvCs = Path.Combine(workDir, "h7_customer_overlay.cs");
    File.WriteAllText(h7OvCs, """
        using System.Collections.Generic;
        using CSConfig.Hardware;
        using CSConfig.NuttX.Families;
        using Memory.Devices.W25qxx;
        using ST.STM32.STM32H7;
        using ST.STM32.STM32H7.Host;
        using ST.STM32.STM32H7.STM32H723;

        public sealed class CustomerH7Overlay : OverlayDefinition
        {
            public override string Name => "customer-h7-ext";
            public override IEnumerable<IDeviceNode> GetDevices(BoardDefinition baseBoard)
            {
                var h7 = (PartSelection)baseBoard.Chip;
                return
                [
                    Gpio.Led("cust_led0", h7.PB0.ActiveHigh()),
                    new Gpio("cust_btn0", h7.PC8.ActiveLow(), GpioMode.Input(GpioPull.Up, irq: new())),
                    new Spi("spi_ext", h7.SPI1)
                    {
                        Sck = h7.PB3, Miso = h7.PB4, Mosi = h7.PB5,
                        Transfer = Io.Dma(rx: h7.DMA2.Stream0, tx: h7.DMA2.Stream1),
                        Devices = [new W25qxx("ext_flash") { Cs = h7.PD7.ActiveLow() }]
                    }
                ];
            }

            public override Aliases GetAliases(BoardDefinition baseBoard) =>
            [
                Alias.Bind("storage", "ext_flash"),
                Alias.Bind("cust_led", "cust_led0")
            ];
        }
        """ + "\n", new UTF8Encoding(false));

    string baseBoardDll = Path.Combine(publishedSdkDir, "ICS.stm32h723zg.board.dll");
    string autoDtb = Path.Combine(workDir, "h7_auto.dtb");
    string explicitDtb = Path.Combine(workDir, "h7_nuttx.dtb");

    var autoRes = RunProcess("dotnet", [
        cliDll, "compile-dtb",
        "--source", h7OvCs,
        "--base-board", baseBoardDll,
        "--output", autoDtb
    ], workDir);
    Check(autoRes.ExitCode == 0 && File.Exists(autoDtb),
        $"Auto-discovered host compile-dtb failed (rc={autoRes.ExitCode}):\n{autoRes.Stdout}\n{autoRes.Stderr}");

    var explicitRes = RunProcess("dotnet", [
        cliDll, "--host", "nuttx", "compile-dtb",
        "--source", h7OvCs,
        "--base-board", baseBoardDll,
        "--output", explicitDtb
    ], workDir);
    Check(explicitRes.ExitCode == 0 && File.Exists(explicitDtb),
        $"--host nuttx compile-dtb failed (rc={explicitRes.ExitCode}):\n{explicitRes.Stdout}\n{explicitRes.Stderr}");
    Check(File.ReadAllBytes(autoDtb).SequenceEqual(File.ReadAllBytes(explicitDtb)),
        "Auto-discovered host and explicit --host nuttx must produce byte-identical overlay DTB.");

    // Verify customer overlay DTB matches base clock-hash and exact FDT structure.
    string h7BaseClockHex;
    using (var baseDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(h723BaseDtb)))
        h7BaseClockHex = baseDoc.RootElement.GetProperty("root").GetProperty("properties").GetProperty("clock-hash").GetProperty("hex").GetString()!;

    using (var ovDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(File.ReadAllBytes(explicitDtb))))
    {
        var root = ovDoc.RootElement.GetProperty("root");
        var props = root.GetProperty("properties");
        var nodes = root.GetProperty("nodes");
        Check(props.GetProperty("format-version").GetProperty("value").GetUInt32() == 2u &&
              props.GetProperty("is-overlay").GetProperty("value").GetUInt32() == 1u &&
              props.GetProperty("clock-hash").GetProperty("hex").GetString() == h7BaseClockHex &&
              props.GetProperty("board").GetProperty("value").GetString() == "ics-stm32h723zg" &&
              props.GetProperty("part").GetProperty("value").GetString() == "STM32H723ZGT6" &&
              props.GetProperty("architecture").GetProperty("value").GetString() == "arm" &&
              props.GetProperty("compatible").GetProperty("value").GetString() == "arm,STM32H723ZGT6" &&
              !props.TryGetProperty("firmware-fingerprint", out _) &&
              !props.TryGetProperty("is-derived", out _) &&
              !nodes.TryGetProperty("memory-windows", out _) &&
              !nodes.TryGetProperty("chosen", out _),
            "H723 customer overlay root properties mismatch.");

        var devNodes = nodes.GetProperty("devices").GetProperty("nodes");
        Check(nodes.GetProperty("devices").GetProperty("properties").GetProperty("count").GetProperty("value").GetUInt32() == 4u &&
              devNodes.TryGetProperty("cust_led0", out _) &&
              devNodes.TryGetProperty("cust_btn0", out _) &&
              devNodes.TryGetProperty("spi_ext", out _) &&
              devNodes.TryGetProperty("ext_flash", out _),
            "H723 customer overlay devices mismatch.");

        var aliases = nodes.GetProperty("aliases").GetProperty("properties");
        Check(aliases.GetProperty("storage").GetProperty("value").GetString() == "ext_flash" &&
              aliases.GetProperty("cust_led").GetProperty("value").GetString() == "cust_led0",
            "H723 customer overlay aliases mismatch.");
    }

    // 4. --host nuttx early-boot full board DTB includes BOTH firmware-fingerprint AND clock-hash.
    string fullH7BoardCs = Path.Combine(workDir, "early_h7_board.cs");
    File.WriteAllText(fullH7BoardCs, """
        using System.Collections.Generic;
        using CSConfig.Hardware;
        using ST.STM32.STM32H7;
        using ST.STM32.STM32H7.Host;
        using ST.STM32.STM32H7.STM32H723;

        public sealed class EarlyH7StandaloneBoard : BoardDefinition
        {
            private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
            public override string Name => "early-h7-standalone";
            public override IChip Chip => H723;
            public override IClockPlan Clock { get; } = new H723ClockPlan
            {
                HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
                Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
                CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2,
            };
            public override IEnumerable<IDeviceNode> Devices => [new Uart("uart0", H723.USART1) { Tx = H723.PA9, Rx = H723.PA10 }];
            public override Chosen Chosen => new() { Console = "uart0" };
            public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
        }
        """ + "\n", new UTF8Encoding(false));

    string earlyH7Dtb = Path.Combine(workDir, "early_h7.dtb");
    var earlyH7Res = RunProcess("dotnet", [
        cliDll, "--host", "nuttx", "compile-dtb",
        "--source", fullH7BoardCs,
        "--sdk", publishedSdkDir,
        "--output", earlyH7Dtb
    ], workDir);
    Check(earlyH7Res.ExitCode == 0 && File.Exists(earlyH7Dtb),
        $"--host nuttx early-boot compile-dtb failed (rc={earlyH7Res.ExitCode}):\n{earlyH7Res.Stdout}\n{earlyH7Res.Stderr}");
    using (var earlyDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(File.ReadAllBytes(earlyH7Dtb))))
    {
        var props = earlyDoc.RootElement.GetProperty("root").GetProperty("properties");
        Check(props.GetProperty("firmware-fingerprint").GetProperty("hex").GetString()!.Length == 64 &&
              props.GetProperty("clock-hash").GetProperty("hex").GetString()!.Length == 64 &&
              !props.TryGetProperty("is-overlay", out _),
            "Early-boot NuttX standalone DTB must include both firmware-fingerprint and clock-hash.");
    }

    // 5. CLI error guards: mutual exclusion (--base-board + --emit-board-dll), missing *.soc.dll, duplicate *.soc.dll.
    var mutexRes = RunProcess("dotnet", [
        cliDll, "--host", "nuttx", "compile-dtb",
        "--source", h7OvCs,
        "--base-board", baseBoardDll,
        "--emit-board-dll", Path.Combine(workDir, "bad.board.dll"),
        "--output", Path.Combine(workDir, "bad.dtb")
    ], workDir);
    Check(mutexRes.ExitCode != 0 && (mutexRes.Stderr + mutexRes.Stdout).Contains("--emit-board-dll", StringComparison.Ordinal),
        "Combining --base-board and --emit-board-dll must fail with clear argument error.");

    string missingSocDir = Path.Combine(workDir, "missing-soc");
    Directory.CreateDirectory(missingSocDir);
    File.Copy(baseBoardDll, Path.Combine(missingSocDir, "ICS.stm32h723zg.board.dll"));
    var missingSocRes = RunProcess("dotnet", [
        cliDll, "--host", "nuttx", "compile-dtb",
        "--source", h7OvCs,
        "--base-board", Path.Combine(missingSocDir, "ICS.stm32h723zg.board.dll"),
        "--output", Path.Combine(workDir, "miss.dtb")
    ], workDir);
    Check(missingSocRes.ExitCode != 0 && (missingSocRes.Stderr + missingSocRes.Stdout).Contains(".soc.dll", StringComparison.Ordinal),
        "Missing sibling *.soc.dll for SoC-dependent board must fail cleanly.");

    string dupSocDir = Path.Combine(workDir, "dup-soc");
    Directory.CreateDirectory(dupSocDir);
    File.Copy(Path.Combine(publishedSdkDir, "ST.stm32h7.soc.dll"), Path.Combine(dupSocDir, "A.soc.dll"));
    File.Copy(Path.Combine(publishedSdkDir, "ST.stm32h7.soc.dll"), Path.Combine(dupSocDir, "B.soc.dll"));
    var dupSocRes = RunProcess("dotnet", [
        cliDll, "--host", "nuttx", "compile-dtb",
        "--source", h7OvCs,
        "--base-board", baseBoardDll,
        "--sdk", dupSocDir,
        "--output", Path.Combine(workDir, "dup.dtb")
    ], workDir);
    Check(dupSocRes.ExitCode != 0 && (dupSocRes.Stderr + dupSocRes.Stdout).Contains("Multiple SoC SDK", StringComparison.Ordinal),
        "Duplicate *.soc.dll in --sdk must fail cleanly.");

    // 5b. --base-board whose assembly simple name collides with CSConfig.Hardware must fail cleanly (never silently dropped).
    string collideBaseDir = Path.Combine(workDir, "collide-base-core");
    Directory.CreateDirectory(collideBaseDir);
    string collideBaseDll = Path.Combine(collideBaseDir, "CSConfig.Hardware.board.dll");
    using (var fs = File.Create(collideBaseDll))
    {
        RoslynCompiler.EmitAssemblyFromFiles(
            typeof(IChip).Assembly.GetName().Name!,
            [("CollideBaseBoard.cs", """
                using System.Collections.Generic;
                using CSConfig.Hardware;

                public sealed class CollideBaseBoard : BoardDefinition
                {
                    public override string Name => "collide-base";
                    public override IChip Chip => null!;
                    public override IClockPlan Clock => null!;
                    public override IEnumerable<IDeviceNode> Devices => [];
                    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x80000000, 16 * 1024) };
                }
                """ + "\n")],
            [typeof(IChip).Assembly.Location],
            fs,
            systemReferencesOnly: true);
    }
    var collideBaseRes = RunProcess("dotnet", [
        cliDll, "--host", "none", "compile-dtb",
        "--source", neutralOverlayCs,
        "--base-board", collideBaseDll,
        "--output", Path.Combine(collideBaseDir, "collide.dtb")
    ], workDir);
    string collideBaseOut = collideBaseRes.Stderr + collideBaseRes.Stdout;
    Check(collideBaseRes.ExitCode != 0 &&
          collideBaseOut.Contains("collides with a core/host/SDK/runtime assembly", StringComparison.Ordinal),
        $"--base-board colliding with CSConfig.Hardware must fail with collision error (rc={collideBaseRes.ExitCode}):\n{collideBaseOut}");

    // 5c. --host none collision guards: --emit-board-dll CSConfig.Config.dll, fake .soc.dll named CSConfig.Hardware, and --ref System.Runtime.dll must fail closed (no CS1704 or silent substitution).
    {
        var collideEmitRes = RunProcess("dotnet", [
            cliDll, "--host", "none", "compile-dtb",
            "--source", neutralBoardCs,
            "--emit-board-dll", Path.Combine(collideBaseDir, "CSConfig.Config.dll"),
            "--output", Path.Combine(collideBaseDir, "collide_emit.dtb")
        ], workDir);
        string collideEmitOut = collideEmitRes.Stderr + collideEmitRes.Stdout;
        Check(collideEmitRes.ExitCode != 0 &&
              collideEmitOut.Contains("collides with a referenced/SDK/core/runtime assembly simple name", StringComparison.Ordinal) &&
              !collideEmitOut.Contains("CS1704", StringComparison.Ordinal),
            $"--emit-board-dll CSConfig.Config.dll must fail closed (rc={collideEmitRes.ExitCode}):\n{collideEmitOut}");

        string fakeSocDir = Path.Combine(collideBaseDir, "fake-soc-core");
        Directory.CreateDirectory(fakeSocDir);
        string fakeSocDll = Path.Combine(fakeSocDir, "Fake.soc.dll");
        using (var fs = File.Create(fakeSocDll))
        {
            RoslynCompiler.EmitAssemblyFromFiles(
                typeof(IChip).Assembly.GetName().Name!,
                [("FakeSoc.cs", "namespace FakeSocCollision; public static class Stub { }\n")],
                [],
                fs,
                systemReferencesOnly: true);
        }
        var fakeSocRes = RunProcess("dotnet", [
            cliDll, "--host", "none", "compile-dtb",
            "--source", neutralBoardCs,
            "--sdk", fakeSocDir,
            "--output", Path.Combine(fakeSocDir, "fake_soc.dtb")
        ], workDir);
        string fakeSocOut = fakeSocRes.Stderr + fakeSocRes.Stdout;
        Check(fakeSocRes.ExitCode != 0 &&
              fakeSocOut.Contains("collides with already-loaded core/host/runtime assembly", StringComparison.Ordinal),
            $"Fake .soc.dll with simple name CSConfig.Hardware must fail closed instead of substituting host assembly (rc={fakeSocRes.ExitCode}):\n{fakeSocOut}");

        string fakeBclRefDll = Path.Combine(collideBaseDir, "FakeSystemRuntime.dll");
        using (var fs = File.Create(fakeBclRefDll))
        {
            RoslynCompiler.EmitAssemblyFromFiles(
                "System.Runtime",
                [("FakeBcl.cs", "namespace FakeBclCollision; public static class Stub { }\n")],
                [],
                fs,
                systemReferencesOnly: true);
        }
        var fakeBclRes = RunProcess("dotnet", [
            cliDll, "--host", "none", "compile-dtb",
            "--source", neutralBoardCs,
            "--ref", fakeBclRefDll,
            "--output", Path.Combine(collideBaseDir, "fake_bcl.dtb")
        ], workDir);
        string fakeBclOut = fakeBclRes.Stderr + fakeBclRes.Stdout;
        Check(fakeBclRes.ExitCode != 0 &&
              fakeBclOut.Contains("collides with", StringComparison.Ordinal) &&
              !fakeBclOut.Contains("CS1704", StringComparison.Ordinal),
            $"--ref with simple name System.Runtime must fail closed without CS1704 (rc={fakeBclRes.ExitCode}):\n{fakeBclOut}");

        // 5d. [Finding 1] Unloaded core TPA assembly (CSConfig.Codegen) must be rejected deterministically across --emit-board-dll, --base-board, and --ref.
        var emitCodegenRes = RunProcess("dotnet", [
            cliDll, "--host", "none", "compile-dtb",
            "--source", neutralBoardCs,
            "--emit-board-dll", Path.Combine(collideBaseDir, "CSConfig.Codegen.dll"),
            "--output", Path.Combine(collideBaseDir, "emit_codegen.dtb")
        ], workDir);
        string emitCodegenOut = emitCodegenRes.Stderr + emitCodegenRes.Stdout;
        Check(emitCodegenRes.ExitCode != 0 &&
              emitCodegenOut.Contains("collides with a referenced/SDK/core/runtime assembly simple name", StringComparison.Ordinal),
            $"--emit-board-dll CSConfig.Codegen.dll must fail closed even when CSConfig.Codegen is not loaded (rc={emitCodegenRes.ExitCode}):\n{emitCodegenOut}");

        string spoofCodegenDll = Path.Combine(collideBaseDir, "SpoofCodegen.dll");
        using (var fs = File.Create(spoofCodegenDll))
        {
            RoslynCompiler.EmitAssemblyFromFiles(
                "CSConfig.Codegen",
                [("SpoofCodegen.cs", "namespace SpoofCodegenNs; public static class Stub { }\n")],
                [],
                fs,
                systemReferencesOnly: true);
        }
        var baseCodegenRes = RunProcess("dotnet", [
            cliDll, "--host", "none", "compile-dtb",
            "--source", neutralOverlayCs,
            "--base-board", spoofCodegenDll,
            "--output", Path.Combine(collideBaseDir, "base_codegen.dtb")
        ], workDir);
        string baseCodegenOut = baseCodegenRes.Stderr + baseCodegenRes.Stdout;
        Check(baseCodegenRes.ExitCode != 0 &&
              baseCodegenOut.Contains("collides with a core/host/SDK/runtime assembly", StringComparison.Ordinal),
            $"--base-board with simple name CSConfig.Codegen must fail closed (rc={baseCodegenRes.ExitCode}):\n{baseCodegenOut}");

        var refCodegenRes = RunProcess("dotnet", [
            cliDll, "--host", "none", "compile-dtb",
            "--source", neutralBoardCs,
            "--ref", spoofCodegenDll,
            "--output", Path.Combine(collideBaseDir, "ref_codegen.dtb")
        ], workDir);
        string refCodegenOut = refCodegenRes.Stderr + refCodegenRes.Stdout;
        Check(refCodegenRes.ExitCode != 0 &&
              refCodegenOut.Contains("collides with", StringComparison.Ordinal) &&
              !refCodegenOut.Contains("CS1704", StringComparison.Ordinal),
            $"--ref with simple name CSConfig.Codegen must fail closed (rc={refCodegenRes.ExitCode}):\n{refCodegenOut}");
    }

    // 6. Multi---ref topological sort & deterministic output: a_sensor.dll references z_common.dll
    //    (alphabetical name order puts a_sensor BEFORE z_common; both CLI orders must succeed & match byte-for-byte).
    string multiRefDir = Path.Combine(workDir, "multi-ref");
    Directory.CreateDirectory(multiRefDir);
    string zCommonDll = Path.Combine(multiRefDir, "z_common.dll");
    string aSensorDll = Path.Combine(multiRefDir, "a_sensor.dll");
    string hwDll = typeof(IChip).Assembly.Location;

    using (var fs = File.Create(zCommonDll))
    {
        RoslynCompiler.EmitAssemblyFromFiles(
            "z_common",
            [("z_common.cs", """
                namespace MultiRefCommon;

                public static class SensorDefaults
                {
                    public const uint BaseChannel = 7u;
                    public static uint ComputeChannel(uint offset) => BaseChannel + offset;
                }
                """ + "\n")],
            [hwDll],
            fs,
            systemReferencesOnly: true);
    }

    using (var fs = File.Create(aSensorDll))
    {
        RoslynCompiler.EmitAssemblyFromFiles(
            "a_sensor",
            [("a_sensor.cs", """
                using System.Collections.Generic;
                using CSConfig.Hardware;
                using MultiRefCommon;

                namespace MultiRefSensor;

                public sealed record DerivedSensorNode : DeviceNode
                {
                    private static readonly CType HwType = new("struct mr_hw", "<mr.h>");
                    public static readonly FamilyRef Fam = new("sensor", "MR_SENSOR", new CType("struct mr_dev", "<mr.h>"), new CType("struct mr_cfg", "<mr.h>"), "<mr.h>", "<mr.h>");
                    public static readonly DriverRef Drv = new("mr_sensor_drv", "demo,mr-sensor", "<mr.h>", "MR_SENSOR_DRV", Fam,
                        new CStruct(HwType, [new CField("ch", new CInt(0, CIntKind.U32))]));

                    public uint Offset { get; }
                    public DerivedSensorNode(string name, uint offset) : base(name, "a_sensor.cs", name) => Offset = offset;
                    public override FamilyRef Family => Fam;
                    public override DriverRef Driver => Drv;
                    public override InitLevel Level => InitLevel.External;
                    public override IEnumerable<ResourceUse> Resources => [];
                    public override CValue FamilyConfig => CNull.Value;
                    public override CValue HwConfig => new CStruct(HwType, [new CField("ch", new CInt(SensorDefaults.ComputeChannel(Offset), CIntKind.U32))]);
                    public override void Validate(ValidationContext ctx) { }
                }
                """ + "\n")],
            [hwDll, zCommonDll],
            fs,
            systemReferencesOnly: true);
    }

    string multiRefOverlayCs = Path.Combine(multiRefDir, "multi_ref_overlay.cs");
    File.WriteAllText(multiRefOverlayCs, """
        using System.Collections.Generic;
        using CSConfig.Hardware;
        using MultiRefSensor;

        public sealed class MultiRefOverlay : OverlayDefinition
        {
            public override string Name => "multi-ref-ov";
            public override IEnumerable<IDeviceNode> GetDevices(BoardDefinition baseBoard) =>
                [new DerivedSensorNode("ref_sens", 3u)];
        }
        """ + "\n", new UTF8Encoding(false));

    string multiRefFwdDtb = Path.Combine(multiRefDir, "fwd.dtb");
    string multiRefRevDtb = Path.Combine(multiRefDir, "rev.dtb");

    var fwdRes = RunProcess("dotnet", [
        cliDll, "--host", "none", "compile-dtb",
        "--source", multiRefOverlayCs,
        "--base-board", neutralBoardDllPath,
        "--ref", zCommonDll,
        "--ref", aSensorDll,
        "--output", multiRefFwdDtb
    ], workDir);
    Check(fwdRes.ExitCode == 0 && File.Exists(multiRefFwdDtb),
        $"Multi---ref (z_common then a_sensor) failed (rc={fwdRes.ExitCode}):\n{fwdRes.Stdout}\n{fwdRes.Stderr}");

    var revRes = RunProcess("dotnet", [
        cliDll, "--host", "none", "compile-dtb",
        "--source", multiRefOverlayCs,
        "--base-board", neutralBoardDllPath,
        "--ref", aSensorDll,
        "--ref", zCommonDll,
        "--output", multiRefRevDtb
    ], workDir);
    Check(revRes.ExitCode == 0 && File.Exists(multiRefRevDtb),
        $"Multi---ref reversed (a_sensor then z_common) failed (rc={revRes.ExitCode}):\n{revRes.Stdout}\n{revRes.Stderr}");

    byte[] fwdBytes = File.ReadAllBytes(multiRefFwdDtb);
    byte[] revBytes = File.ReadAllBytes(multiRefRevDtb);
    Check(fwdBytes.SequenceEqual(revBytes),
        "Multi---ref forward and reversed CLI orders must produce byte-identical overlay DTB.");
    using (var mrDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(fwdBytes)))
    {
        uint ch = mrDoc.RootElement.GetProperty("root").GetProperty("nodes").GetProperty("devices")
            .GetProperty("nodes").GetProperty("ref_sens").GetProperty("nodes").GetProperty("hw-config")
            .GetProperty("properties").GetProperty("ch").GetProperty("value").GetUInt32();
        Check(ch == 10u, $"Expected MultiRefSensor ch=10 (7+3), got {ch}.");
    }

    // 7. Cyclic --ref assembly references must fail with a clear cycle diagnostic.
    string cycDir = Path.Combine(workDir, "cyclic-ref");
    Directory.CreateDirectory(cycDir);
    string cycADll = Path.Combine(cycDir, "cyc_a.dll");
    string cycBDll = Path.Combine(cycDir, "cyc_b.dll");
    string cycBStubDll = Path.Combine(cycDir, "cyc_b_stub.dll");
    using (var fs = File.Create(cycBStubDll))
    {
        RoslynCompiler.EmitAssemblyFromFiles("cyc_b", [("b.cs", "namespace Cyc; public static class B { public static int V => 1; }\n")], [], fs, systemReferencesOnly: true);
    }
    using (var fs = File.Create(cycADll))
    {
        RoslynCompiler.EmitAssemblyFromFiles("cyc_a", [("a.cs", "namespace Cyc; public static class A { public static int X => B.V; }\n")], [cycBStubDll], fs, systemReferencesOnly: true);
    }
    using (var fs = File.Create(cycBDll))
    {
        RoslynCompiler.EmitAssemblyFromFiles("cyc_b", [("b.cs", "namespace Cyc; public static class B { public static int V => 1; public static int Y => A.X; }\n")], [cycADll], fs, systemReferencesOnly: true);
    }
    var cycRes = RunProcess("dotnet", [
        cliDll, "--host", "none", "compile-dtb",
        "--source", neutralOverlayCs,
        "--base-board", neutralBoardDllPath,
        "--ref", cycADll,
        "--ref", cycBDll,
        "--output", Path.Combine(cycDir, "cyc.dtb")
    ], workDir);
    Check(cycRes.ExitCode != 0 && (cycRes.Stderr + cycRes.Stdout).Contains("Cyclic assembly reference", StringComparison.Ordinal),
        $"Cyclic --ref must fail with clear cycle diagnostic, got rc={cycRes.ExitCode}:\n{cycRes.Stdout}\n{cycRes.Stderr}");

    // 8. CLI --host none must override CSCONFIG_HOST_PLUGIN (both valid NuttX plugin path and nonexistent path).
    {
        string envOverrideDtb = Path.Combine(neutralDir, "neutral_env_override.dtb");
        var envWithPlugin = new Dictionary<string, string?>
        {
            [HostPluginLoader.PluginEnvironmentVariable] = Path.Combine(cliHostsDir, "CSConfig.NuttX.dll")
        };
        var overrideRes = RunProcess("dotnet", [
            cliDll, "--host", "none", "compile-dtb",
            "--source", neutralBoardCs,
            "--output", envOverrideDtb
        ], workDir, envWithPlugin);
        Check(overrideRes.ExitCode == 0 && File.Exists(envOverrideDtb),
            $"--host none compile-dtb with CSCONFIG_HOST_PLUGIN set failed (rc={overrideRes.ExitCode}):\n{overrideRes.Stdout}\n{overrideRes.Stderr}");
        Check(File.ReadAllBytes(envOverrideDtb).SequenceEqual(File.ReadAllBytes(neutralBaseDtbPath)),
            "--host none with CSCONFIG_HOST_PLUGIN set must produce the exact neutral DTB without host plugin interference.");

        string envBadPluginDtb = Path.Combine(neutralDir, "neutral_env_bad_plugin.dtb");
        var envWithBadPlugin = new Dictionary<string, string?>
        {
            [HostPluginLoader.PluginEnvironmentVariable] = Path.Combine(workDir, "nonexistent-host-plugin.dll")
        };
        var overrideBadRes = RunProcess("dotnet", [
            cliDll, "--host", "none", "compile-dtb",
            "--source", neutralBoardCs,
            "--output", envBadPluginDtb
        ], workDir, envWithBadPlugin);
        Check(overrideBadRes.ExitCode == 0 && File.Exists(envBadPluginDtb),
            $"--host none must bypass invalid CSCONFIG_HOST_PLUGIN env var (rc={overrideBadRes.ExitCode}):\n{overrideBadRes.Stdout}\n{overrideBadRes.Stderr}");

        // 8b. Program.TryHost fail-closed semantics on explicit CSCONFIG_HOST_PLUGIN (P2-2).
        string emptyPluginDir = Path.Combine(workDir, "empty-host-plugin-dir");
        Directory.CreateDirectory(emptyPluginDir);

        var envUnknownId = new Dictionary<string, string?>
        {
            [HostPluginLoader.PluginEnvironmentVariable] = "nonexistent_host_id"
        };
        var unknownEnvRes = RunProcess("dotnet", [
            cliDll, "compile-dtb",
            "--source", neutralBoardCs,
            "--output", Path.Combine(neutralDir, "env_unknown_fail.dtb")
        ], workDir, envUnknownId);
        string unknownEnvOut = unknownEnvRes.Stderr + unknownEnvRes.Stdout;
        Check(unknownEnvRes.ExitCode != 0 && unknownEnvOut.Contains("nonexistent_host_id", StringComparison.Ordinal),
            $"CSCONFIG_HOST_PLUGIN=nonexistent_host_id must fail closed on compile-dtb (rc={unknownEnvRes.ExitCode}):\n{unknownEnvOut}");

        var envEmptyDir = new Dictionary<string, string?>
        {
            [HostPluginLoader.PluginEnvironmentVariable] = emptyPluginDir
        };
        var emptyDirEnvRes = RunProcess("dotnet", [
            cliDll, "compile-dtb",
            "--source", neutralBoardCs,
            "--output", Path.Combine(neutralDir, "env_emptydir_fail.dtb")
        ], workDir, envEmptyDir);
        string emptyDirEnvOut = emptyDirEnvRes.Stderr + emptyDirEnvRes.Stdout;
        Check(emptyDirEnvRes.ExitCode != 0 && emptyDirEnvOut.Contains("was not found", StringComparison.Ordinal),
            $"CSCONFIG_HOST_PLUGIN=<empty-dir> must fail closed on compile-dtb (rc={emptyDirEnvRes.ExitCode}):\n{emptyDirEnvOut}");

        string envNoneDtb = Path.Combine(neutralDir, "neutral_env_none.dtb");
        var envNone = new Dictionary<string, string?>
        {
            [HostPluginLoader.PluginEnvironmentVariable] = "none"
        };
        var envNoneRes = RunProcess("dotnet", [
            cliDll, "compile-dtb",
            "--source", neutralBoardCs,
            "--output", envNoneDtb
        ], workDir, envNone);
        Check(envNoneRes.ExitCode == 0 && File.Exists(envNoneDtb) &&
              File.ReadAllBytes(envNoneDtb).SequenceEqual(File.ReadAllBytes(neutralBaseDtbPath)),
            $"CSCONFIG_HOST_PLUGIN=none must cleanly select OS-neutral mode (rc={envNoneRes.ExitCode}):\n{envNoneRes.Stdout}\n{envNoneRes.Stderr}");

        // Explicit --host none must still override invalid CSCONFIG_HOST_PLUGIN host id and empty dir.
        string overrideUnknownDtb = Path.Combine(neutralDir, "neutral_override_unknown_id.dtb");
        var overrideUnknownRes = RunProcess("dotnet", [
            cliDll, "--host", "none", "compile-dtb",
            "--source", neutralBoardCs,
            "--output", overrideUnknownDtb
        ], workDir, envUnknownId);
        Check(overrideUnknownRes.ExitCode == 0 && File.Exists(overrideUnknownDtb),
            $"--host none must override CSCONFIG_HOST_PLUGIN=nonexistent_host_id (rc={overrideUnknownRes.ExitCode}):\n{overrideUnknownRes.Stdout}\n{overrideUnknownRes.Stderr}");

        string overrideEmptyDirDtb = Path.Combine(neutralDir, "neutral_override_emptydir.dtb");
        var overrideEmptyDirRes = RunProcess("dotnet", [
            cliDll, "--host", "none", "compile-dtb",
            "--source", neutralBoardCs,
            "--output", overrideEmptyDirDtb
        ], workDir, envEmptyDir);
        Check(overrideEmptyDirRes.ExitCode == 0 && File.Exists(overrideEmptyDirDtb),
            $"--host none must override CSCONFIG_HOST_PLUGIN=<empty-dir> (rc={overrideEmptyDirRes.ExitCode}):\n{overrideEmptyDirRes.Stdout}\n{overrideEmptyDirRes.Stderr}");
    }

    // 9. CLI decode-dtb --host none (even when CSCONFIG_HOST_PLUGIN points to a missing plugin).
    {
        var envWithBadPlugin = new Dictionary<string, string?>
        {
            [HostPluginLoader.PluginEnvironmentVariable] = Path.Combine(workDir, "nonexistent-host-plugin.dll")
        };
        var decodeRes = RunProcess("dotnet", [
            cliDll, "--host", "none", "decode-dtb", neutralOverlayDtbPath
        ], workDir, envWithBadPlugin);
        Check(decodeRes.ExitCode == 0,
            $"decode-dtb --host none failed (rc={decodeRes.ExitCode}):\n{decodeRes.Stdout}\n{decodeRes.Stderr}");
        using var decDoc = JsonDocument.Parse(decodeRes.Stdout);
        var root = decDoc.RootElement.GetProperty("root");
        Check(root.GetProperty("properties").GetProperty("is-overlay").GetProperty("value").GetUInt32() == 1u &&
              root.GetProperty("nodes").GetProperty("aliases").GetProperty("properties").GetProperty("aux_sensor").GetProperty("value").GetString() == "sens1",
            "decode-dtb --host none JSON output mismatch.");
    }

    // 10. CLI export-standalone --host none: authoring-example & standalone CSConfig.cs dir succeed; compiled rejects --host none.
    {
        string authHeader = Path.Combine(neutralDir, "authoring_none.h");
        var authRes = RunProcess("dotnet", [
            cliDll, "--host", "none", "export-standalone",
            "--source", "authoring-example",
            "--output", authHeader
        ], workDir);
        Check(authRes.ExitCode == 0 && File.Exists(authHeader) && File.ReadAllText(authHeader).Length > 0,
            $"export-standalone --host none --source authoring-example failed (rc={authRes.ExitCode}):\n{authRes.Stdout}\n{authRes.Stderr}");

        string standaloneDir = Path.Combine(neutralDir, "standalone-cfg");
        Directory.CreateDirectory(standaloneDir);
        File.WriteAllText(Path.Combine(standaloneDir, "CSConfig.cs"), """
            using CSConfig.Runtime;

            namespace StandaloneHostNoneTest;

            public sealed class DemoMenu : Menu
            {
                public Config<bool> Feature { get; private set; } = null!;

                public DemoMenu()
                {
                    Feature = this.Config<bool>("DEMO_FEATURE")
                        .Prompt("Demo feature")
                        .Default(true);
                }
            }
            """ + "\n", new UTF8Encoding(false));
        string standaloneHeader = Path.Combine(neutralDir, "standalone_none.h");
        var dirRes = RunProcess("dotnet", [
            cliDll, "--host", "none", "export-standalone",
            "--source", standaloneDir,
            "--output", standaloneHeader
        ], workDir);
        Check(dirRes.ExitCode == 0 && File.Exists(standaloneHeader) &&
              File.ReadAllText(standaloneHeader).Contains("DEMO_FEATURE", StringComparison.Ordinal),
            $"export-standalone --host none --source <standalone-dir> failed (rc={dirRes.ExitCode}):\n{dirRes.Stdout}\n{dirRes.Stderr}");

        var compiledNoneRes = RunProcess("dotnet", [
            cliDll, "--host", "none", "export-standalone",
            "--source", "compiled",
            "--output", Path.Combine(neutralDir, "compiled_none_bad.h")
        ], workDir);
        Check(compiledNoneRes.ExitCode != 0 &&
              (compiledNoneRes.Stderr + compiledNoneRes.Stdout).Contains("--host none", StringComparison.Ordinal),
            $"export-standalone --host none --source compiled must fail cleanly (rc={compiledNoneRes.ExitCode}):\n{compiledNoneRes.Stdout}\n{compiledNoneRes.Stderr}");

        // 10b. CSCONFIG_HOST_PLUGIN 3-mode parity across export-standalone and RequireHost commands:
        //      - invalid env host id fails closed with selector name across authoring-example, standalone-dir, compiled, and RequireHost
        //      - CSCONFIG_HOST_PLUGIN=none succeeds on authoring-example & standalone-dir, and fails cleanly with 'none' rejection on compiled & RequireHost
        var envBogusHost = new Dictionary<string, string?>
        {
            [HostPluginLoader.PluginEnvironmentVariable] = "nonexistent_host_id"
        };
        var envNoneHost = new Dictionary<string, string?>
        {
            [HostPluginLoader.PluginEnvironmentVariable] = "none"
        };

        var bogusAuthRes = RunProcess("dotnet", [
            cliDll, "export-standalone",
            "--source", "authoring-example",
            "--output", Path.Combine(neutralDir, "bogus_env_auth.h")
        ], workDir, envBogusHost);
        Check(bogusAuthRes.ExitCode != 0 &&
              (bogusAuthRes.Stderr + bogusAuthRes.Stdout).Contains("nonexistent_host_id", StringComparison.Ordinal),
            $"CSCONFIG_HOST_PLUGIN=nonexistent_host_id on export-standalone authoring-example must fail closed (rc={bogusAuthRes.ExitCode}):\n{bogusAuthRes.Stdout}\n{bogusAuthRes.Stderr}");

        var bogusDirRes = RunProcess("dotnet", [
            cliDll, "export-standalone",
            "--source", standaloneDir,
            "--output", Path.Combine(neutralDir, "bogus_env_dir.h")
        ], workDir, envBogusHost);
        Check(bogusDirRes.ExitCode != 0 &&
              (bogusDirRes.Stderr + bogusDirRes.Stdout).Contains("nonexistent_host_id", StringComparison.Ordinal),
            $"CSCONFIG_HOST_PLUGIN=nonexistent_host_id on export-standalone <standalone-dir> must fail closed (rc={bogusDirRes.ExitCode}):\n{bogusDirRes.Stdout}\n{bogusDirRes.Stderr}");

        var bogusCompiledRes = RunProcess("dotnet", [
            cliDll, "export-standalone",
            "--source", "compiled",
            "--output", Path.Combine(neutralDir, "bogus_env_compiled.h")
        ], workDir, envBogusHost);
        Check(bogusCompiledRes.ExitCode != 0 &&
              (bogusCompiledRes.Stderr + bogusCompiledRes.Stdout).Contains("nonexistent_host_id", StringComparison.Ordinal),
            $"CSCONFIG_HOST_PLUGIN=nonexistent_host_id on export-standalone compiled must fail closed with selector name (rc={bogusCompiledRes.ExitCode}):\n{bogusCompiledRes.Stdout}\n{bogusCompiledRes.Stderr}");

        var bogusReqCmdRes = RunProcess("dotnet", [
            cliDll, "export-header",
            "--workspace", Path.Combine(neutralDir, "missing-ws")
        ], workDir, envBogusHost);
        Check(bogusReqCmdRes.ExitCode != 0 &&
              (bogusReqCmdRes.Stderr + bogusReqCmdRes.Stdout).Contains("nonexistent_host_id", StringComparison.Ordinal),
            $"CSCONFIG_HOST_PLUGIN=nonexistent_host_id on RequireHost command must report selector name (rc={bogusReqCmdRes.ExitCode}):\n{bogusReqCmdRes.Stdout}\n{bogusReqCmdRes.Stderr}");

        string envNoneAuthHeader = Path.Combine(neutralDir, "env_none_auth.h");
        var envNoneAuthRes = RunProcess("dotnet", [
            cliDll, "export-standalone",
            "--source", "authoring-example",
            "--output", envNoneAuthHeader
        ], workDir, envNoneHost);
        Check(envNoneAuthRes.ExitCode == 0 && File.Exists(envNoneAuthHeader),
            $"CSCONFIG_HOST_PLUGIN=none on export-standalone authoring-example must succeed (rc={envNoneAuthRes.ExitCode}):\n{envNoneAuthRes.Stdout}\n{envNoneAuthRes.Stderr}");

        string envNoneDirHeader = Path.Combine(neutralDir, "env_none_dir.h");
        var envNoneDirRes = RunProcess("dotnet", [
            cliDll, "export-standalone",
            "--source", standaloneDir,
            "--output", envNoneDirHeader
        ], workDir, envNoneHost);
        Check(envNoneDirRes.ExitCode == 0 && File.Exists(envNoneDirHeader),
            $"CSCONFIG_HOST_PLUGIN=none on export-standalone <standalone-dir> must succeed (rc={envNoneDirRes.ExitCode}):\n{envNoneDirRes.Stdout}\n{envNoneDirRes.Stderr}");

        var envNoneCompiledRes = RunProcess("dotnet", [
            cliDll, "export-standalone",
            "--source", "compiled",
            "--output", Path.Combine(neutralDir, "env_none_compiled_bad.h")
        ], workDir, envNoneHost);
        Check(envNoneCompiledRes.ExitCode != 0 &&
              (envNoneCompiledRes.Stderr + envNoneCompiledRes.Stdout).Contains("CSCONFIG_HOST_PLUGIN=none", StringComparison.Ordinal),
            $"CSCONFIG_HOST_PLUGIN=none on export-standalone compiled must reject 'none' cleanly (rc={envNoneCompiledRes.ExitCode}):\n{envNoneCompiledRes.Stdout}\n{envNoneCompiledRes.Stderr}");

        var envNoneReqCmdRes = RunProcess("dotnet", [
            cliDll, "export-header",
            "--workspace", Path.Combine(neutralDir, "missing-ws")
        ], workDir, envNoneHost);
        Check(envNoneReqCmdRes.ExitCode != 0 &&
              (envNoneReqCmdRes.Stderr + envNoneReqCmdRes.Stdout).Contains("CSCONFIG_HOST_PLUGIN=none", StringComparison.Ordinal),
            $"CSCONFIG_HOST_PLUGIN=none on RequireHost command must reject 'none' cleanly (rc={envNoneReqCmdRes.ExitCode}):\n{envNoneReqCmdRes.Stdout}\n{envNoneReqCmdRes.Stderr}");
    }

    // 11. Invalid --host <missing> rejection across compile-dtb and export-standalone.
    {
        var missingHostCompile = RunProcess("dotnet", [
            cliDll, "--host", "does-not-exist-plugin", "compile-dtb",
            "--source", neutralBoardCs,
            "--output", Path.Combine(neutralDir, "missing_host.dtb")
        ], workDir);
        Check(missingHostCompile.ExitCode != 0 &&
              (missingHostCompile.Stderr + missingHostCompile.Stdout).Contains("does-not-exist-plugin", StringComparison.Ordinal),
            $"Invalid --host <missing> compile-dtb must fail cleanly (rc={missingHostCompile.ExitCode}):\n{missingHostCompile.Stdout}\n{missingHostCompile.Stderr}");

        var missingHostAuth = RunProcess("dotnet", [
            cliDll, "--host", "does-not-exist-plugin", "export-standalone",
            "--source", "authoring-example",
            "--output", Path.Combine(neutralDir, "missing_host_auth.h")
        ], workDir);
        Check(missingHostAuth.ExitCode != 0 &&
              (missingHostAuth.Stderr + missingHostAuth.Stdout).Contains("does-not-exist-plugin", StringComparison.Ordinal),
            $"Invalid --host <missing> export-standalone must fail cleanly (rc={missingHostAuth.ExitCode}):\n{missingHostAuth.Stdout}\n{missingHostAuth.Stderr}");
    }

    // 12. Out-of-process --host none unified Kahn topological sort across *.soc.dll, *.device.dll, and --ref:
    //     (a) Pure-neutral MyCommon.dll <- Demo.neutral.soc.dll <- Demo.ext.device.dll (and device -> MyCommon),
    //         compiled & executed end-to-end with --host none compile-dtb for both base board and overlay!
    {
        string crossDir = Path.Combine(workDir, "neutral-sdk-dag");
        string crossSdkDir = Path.Combine(crossDir, "sdk");
        string crossRefDir = Path.Combine(crossDir, "refs");
        Directory.CreateDirectory(crossSdkDir);
        Directory.CreateDirectory(crossRefDir);

        string myCommonDll = Path.Combine(crossRefDir, "MyCommon.dll");
        string demoSocDll = Path.Combine(crossSdkDir, "Demo.neutral.soc.dll");
        string demoDevDll = Path.Combine(crossSdkDir, "Demo.ext.device.dll");

        using (var fs = File.Create(myCommonDll))
        {
            RoslynCompiler.EmitAssemblyFromFiles(
                "MyCommon",
                [("MyCommon.cs", """
                    namespace NeutralCommonLib;

                    public static class CommonMath
                    {
                        public const uint SocBaseMagic = 100u;
                        public static uint Combine(uint a, uint b) => SocBaseMagic + (a * 10u) + b;
                    }
                    """ + "\n")],
                [hwDll],
                fs,
                systemReferencesOnly: true);
        }

        using (var fs = File.Create(demoSocDll))
        {
            RoslynCompiler.EmitAssemblyFromFiles(
                "Demo.neutral.soc",
                [("DemoSoc.cs", """
                    using System.Collections.Generic;
                    using CSConfig.Hardware;
                    using NeutralCommonLib;

                    namespace DemoNeutralSoc;

                    public sealed class DemoSocChip : IChip
                    {
                        public static readonly DemoSocChip Instance = new();
                        public string Name => "DEMO_NEUTRAL_SOC";
                        public string Architecture => "riscv";
                        public IReadOnlyDictionary<string, string> Identity { get; } = new Dictionary<string, string>
                        {
                            ["ram_base"] = "0x80000000",
                            ["ram_bytes"] = "262144"
                        };
                        public IReadOnlyList<MemoryWindow> MemoryWindows { get; } =
                        [
                            new("MAIN_RAM", 0x80000000UL, 0x80000000UL, 262144UL, 0x01UL, MemoryAccess.ReadWrite, CachePolicy.None, 0u)
                        ];
                        public IReadOnlyList<IProviderNode> Providers => [];
                    }

                    public sealed record DemoSocClock : IClockPlan
                    {
                        public ulong SystemClockHz => 160_000_000UL;
                        public CValue Config => new CInt(CommonMath.Combine(1u, 6u), CIntKind.U32);
                        public void Validate(ValidationContext ctx, IChip chip) { }
                    }

                    public sealed record DemoSocBus : DeviceNode
                    {
                        private static readonly CType HwType = new("struct demo_bus_hw", "<demo_bus.h>");
                        public static readonly FamilyRef Fam = new("bus", "DEMO_BUS", new CType("struct demo_bus_dev", "<demo_bus.h>"), new CType("struct demo_bus_cfg", "<demo_bus.h>"), "<demo_bus.h>", "<demo_bus.h>");
                        public static readonly DriverRef Drv = new("demo_bus_drv", "demo,soc-bus", "<demo_bus.h>", "DEMO_BUS_DRV", Fam,
                            new CStruct(HwType, [new CField("bus_id", new CInt(0u, CIntKind.U32))]));

                        public uint BusId { get; }
                        public DemoSocBus(string name, uint busId) : base(name, "DemoSoc.cs", name) => BusId = busId;
                        public override FamilyRef Family => Fam;
                        public override DriverRef Driver => Drv;
                        public override InitLevel Level => InitLevel.Bus;
                        public override IEnumerable<ResourceUse> Resources => [];
                        public override CValue FamilyConfig => CNull.Value;
                        public override CValue HwConfig => new CStruct(HwType, [new CField("bus_id", new CInt(CommonMath.Combine(BusId, 0u), CIntKind.U32))]);
                        public override void Validate(ValidationContext ctx) { }
                    }
                    """ + "\n")],
                [hwDll, myCommonDll],
                fs,
                systemReferencesOnly: true);
        }

        using (var fs = File.Create(demoDevDll))
        {
            RoslynCompiler.EmitAssemblyFromFiles(
                "Demo.ext.device",
                [("DemoDevice.cs", """
                    using System.Collections.Generic;
                    using CSConfig.Hardware;
                    using DemoNeutralSoc;
                    using NeutralCommonLib;

                    namespace DemoExtDevice;

                    public sealed record DemoAttachedSensor : DeviceNode, IBindableDeviceNode
                    {
                        private static readonly CType HwType = new("struct demo_ext_hw", "<demo_ext.h>");
                        public static readonly FamilyRef Fam = new("ext_sensor", "DEMO_EXT_SENSOR", new CType("struct demo_ext_dev", "<demo_ext.h>"), new CType("struct demo_ext_cfg", "<demo_ext.h>"), "<demo_ext.h>", "<demo_ext.h>");
                        public static readonly DriverRef Drv = new("demo_ext_drv", "demo,ext-sensor", "<demo_ext.h>", "DEMO_EXT_DRV", Fam,
                            new CStruct(HwType, [new CField("addr", new CInt(0u, CIntKind.U32))]));

                        public DemoSocBus? ParentBus { get; init; }
                        protected override IDeviceNode? ParentNode => ParentBus;
                        public uint Slot { get; }

                        public DemoAttachedSensor(string name, DemoSocBus parentBus, uint slot) : base(name, "DemoDevice.cs", name)
                        {
                            ParentBus = parentBus;
                            Slot = slot;
                        }

                        public IDeviceNode Bind(NodeBindContext ctx) =>
                            this with { ParentBus = ParentBus is not null ? (DemoSocBus)ctx.Resolve(ParentBus) : null };

                        public override FamilyRef Family => Fam;
                        public override DriverRef Driver => Drv;
                        public override InitLevel Level => InitLevel.External;
                        public override IEnumerable<ResourceUse> Resources => [];
                        public override CValue FamilyConfig => CNull.Value;
                        public override CValue HwConfig => new CStruct(HwType,
                            [new CField("addr", new CInt(CommonMath.Combine(ParentBus?.BusId ?? 0u, Slot), CIntKind.U32))]);
                        public override void Validate(ValidationContext ctx) { }
                    }
                    """ + "\n")],
                [hwDll, myCommonDll, demoSocDll],
                fs,
                systemReferencesOnly: true);
        }

        string demoBaseCs = Path.Combine(crossDir, "demo_base.cs");
        File.WriteAllText(demoBaseCs, """
            using System.Collections.Generic;
            using CSConfig.Hardware;
            using DemoNeutralSoc;

            public sealed class DemoNeutralBaseBoard : BoardDefinition
            {
                public override string Name => "demo-neutral-sdk";
                public override IChip Chip => DemoSocChip.Instance;
                public override IClockPlan Clock { get; } = new DemoSocClock();
                public override IEnumerable<IDeviceNode> Devices => [new DemoSocBus("bus0", 2u)];
                public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x80030000, 16 * 1024) };
            }
            """ + "\n", new UTF8Encoding(false));

        string demoBaseDtb = Path.Combine(crossDir, "demo_base.dtb");
        string demoBaseDll = Path.Combine(crossSdkDir, "Demo.base.board.dll");
        var demoBaseRes = RunProcess("dotnet", [
            cliDll, "--host", "none", "compile-dtb",
            "--source", demoBaseCs,
            "--sdk", crossSdkDir,
            "--ref", myCommonDll,
            "--output", demoBaseDtb,
            "--emit-board-dll", demoBaseDll
        ], workDir);
        Check(demoBaseRes.ExitCode == 0 && File.Exists(demoBaseDtb) && File.Exists(demoBaseDll),
            $"--host none pure-neutral SDK+ref base board compile failed (rc={demoBaseRes.ExitCode}):\n{demoBaseRes.Stdout}\n{demoBaseRes.Stderr}");

        string demoOvCs = Path.Combine(crossDir, "demo_ov.cs");
        File.WriteAllText(demoOvCs, """
            using System.Collections.Generic;
            using CSConfig.Hardware;
            using DemoExtDevice;
            using DemoNeutralSoc;

            public sealed class DemoNeutralOverlay : OverlayDefinition
            {
                public override string Name => "demo-neutral-ov";
                public override IEnumerable<IDeviceNode> GetDevices(BoardDefinition baseBoard) =>
                    [new DemoAttachedSensor("ext0", baseBoard.Device<DemoSocBus>("bus0"), 5u)];
                public override Aliases GetAliases(BoardDefinition baseBoard) =>
                    [Alias.Bind("ext_main", "ext0")];
            }
            """ + "\n", new UTF8Encoding(false));

        string demoOvDtb = Path.Combine(crossDir, "demo_ov.dtb");
        var demoOvRes = RunProcess("dotnet", [
            cliDll, "--host", "none", "compile-dtb",
            "--source", demoOvCs,
            "--base-board", demoBaseDll,
            "--sdk", crossSdkDir,
            "--ref", myCommonDll,
            "--output", demoOvDtb
        ], workDir);
        Check(demoOvRes.ExitCode == 0 && File.Exists(demoOvDtb),
            $"--host none pure-neutral SDK+ref overlay compile failed (rc={demoOvRes.ExitCode}):\n{demoOvRes.Stdout}\n{demoOvRes.Stderr}");

        using var demoBaseDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(File.ReadAllBytes(demoBaseDtb)));
        using var demoOvDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(File.ReadAllBytes(demoOvDtb)));
        string demoBaseClockHex = demoBaseDoc.RootElement.GetProperty("root").GetProperty("properties").GetProperty("clock-hash").GetProperty("hex").GetString()!;
        var demoOvRoot = demoOvDoc.RootElement.GetProperty("root");
        uint extAddr = demoOvRoot.GetProperty("nodes").GetProperty("devices").GetProperty("nodes")
            .GetProperty("ext0").GetProperty("nodes").GetProperty("hw-config")
            .GetProperty("properties").GetProperty("addr").GetProperty("value").GetUInt32();
        Check(demoOvRoot.GetProperty("properties").GetProperty("is-overlay").GetProperty("value").GetUInt32() == 1u &&
              demoOvRoot.GetProperty("properties").GetProperty("clock-hash").GetProperty("hex").GetString() == demoBaseClockHex &&
              demoOvRoot.GetProperty("nodes").GetProperty("base-devices").GetProperty("nodes").TryGetProperty("bus0", out _) &&
              extAddr == 125u, // 100 + (2 * 10) + 5
            $"Pure-neutral SDK+ref overlay DTB mismatch (extAddr={extAddr}).");

        // Emitted board/overlay assembly simple-name collision against referenced SDK/--ref assembly must fail cleanly (never shadow pinned dep).
        {
            var collideBoardRes = RunProcess("dotnet", [
                cliDll, "--host", "none", "compile-dtb",
                "--source", demoBaseCs,
                "--sdk", crossSdkDir,
                "--ref", myCommonDll,
                "--emit-board-dll", Path.Combine(crossDir, "MyCommon.dll"),
                "--output", Path.Combine(crossDir, "collide_board.dtb")
            ], workDir);
            Check(collideBoardRes.ExitCode != 0 &&
                  (collideBoardRes.Stderr + collideBoardRes.Stdout).Contains("collides with a referenced/SDK/core/runtime assembly simple name", StringComparison.Ordinal),
                $"--emit-board-dll colliding with --ref simple name must fail cleanly (rc={collideBoardRes.ExitCode}):\n{collideBoardRes.Stdout}\n{collideBoardRes.Stderr}");

            string collideOverlayRefDll = Path.Combine(crossRefDir, "demo_ov.overlay.dll");
            using (var fs = File.Create(collideOverlayRefDll))
            {
                RoslynCompiler.EmitAssemblyFromFiles(
                    "demo_ov.overlay",
                    [("CollideOverlay.cs", "namespace CollideOvRef; public static class Stub { }\n")],
                    [],
                    fs,
                    systemReferencesOnly: true);
            }
            var collideOvRes = RunProcess("dotnet", [
                cliDll, "--host", "none", "compile-dtb",
                "--source", demoOvCs,
                "--base-board", demoBaseDll,
                "--sdk", crossSdkDir,
                "--ref", myCommonDll,
                "--ref", collideOverlayRefDll,
                "--output", Path.Combine(crossDir, "collide_ov.dtb")
            ], workDir);
            Check(collideOvRes.ExitCode != 0 &&
                  (collideOvRes.Stderr + collideOvRes.Stdout).Contains("collides with a referenced/SDK/base-board/runtime assembly simple name", StringComparison.Ordinal),
                $"Emitted overlay assembly name colliding with --ref simple name must fail cleanly (rc={collideOvRes.ExitCode}):\n{collideOvRes.Stdout}\n{collideOvRes.Stderr}");
        }

        // (b) Real STM32H7 Board-SDK out-of-process with --host none + --ref CSConfig.NuttX.dll:
        //     CSConfig.NuttX.dll must load BEFORE ST.stm32h7.soc.dll and *.device.dll with ZERO FileNotFoundException!
        string nuttxRefDll = Path.Combine(cliHostsDir, "CSConfig.NuttX.dll");
        string h7NoneDir = Path.Combine(workDir, "h7-host-none");
        Directory.CreateDirectory(h7NoneDir);
        string h7NoneBaseCs = Path.Combine(h7NoneDir, "h7_none_base.cs");
        File.WriteAllText(h7NoneBaseCs, """
            using System.Collections.Generic;
            using CSConfig.Hardware;
            using CSConfig.NuttX.Families;
            using Memory.Devices.W25qxx;
            using ST.STM32.STM32H7;
            using ST.STM32.STM32H7.Host;
            using ST.STM32.STM32H7.STM32H723;

            public sealed class H7HostNoneBaseBoard : BoardDefinition
            {
                private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
                public override string Name => "h7-host-none-base";
                public override IChip Chip => H723;
                public override IClockPlan Clock { get; } = new H723ClockPlan
                {
                    HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
                    Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
                    CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2,
                };
                public override IEnumerable<IDeviceNode> Devices =>
                [
                    new Uart("uart0", H723.USART1)
                    {
                        Tx = H723.PA9, Rx = H723.PA10,
                        RxIo = Io.Dma(H723.DMA1.Stream0), TxIo = Io.Dma(H723.DMA1.Stream1),
                    }
                ];
                public override Aliases Aliases => [Alias.Required("debug", "uart0")];
                public override Chosen Chosen => new() { Console = "uart0" };
                public override FirmwareDecl Firmware => new()
                {
                    Dtb = DtbPartition.Flash(0x080E0000, 64 * 1024),
                    AlsoSupport = [Spi.Support(transport: TransportMode.Dma), W25qxx.Support()],
                    OptionalAliases = [("storage", MtdFamily.Ref)]
                };
            }
            """ + "\n", new UTF8Encoding(false));

        string h7NoneBaseDtb = Path.Combine(h7NoneDir, "h7_none_base.dtb");
        string h7NoneBaseDll = Path.Combine(h7NoneDir, "H7.none.board.dll");
        var h7NoneBaseRes = RunProcess("dotnet", [
            cliDll, "--host", "none", "compile-dtb",
            "--source", h7NoneBaseCs,
            "--sdk", publishedSdkDir,
            "--ref", nuttxRefDll,
            "--output", h7NoneBaseDtb,
            "--emit-board-dll", h7NoneBaseDll
        ], workDir);
        Check(h7NoneBaseRes.ExitCode == 0 && File.Exists(h7NoneBaseDtb) && File.Exists(h7NoneBaseDll),
            $"--host none real STM32H7 base board compile with --ref CSConfig.NuttX.dll failed (rc={h7NoneBaseRes.ExitCode}):\n{h7NoneBaseRes.Stdout}\n{h7NoneBaseRes.Stderr}");

        string h7NoneOvDtb = Path.Combine(h7NoneDir, "h7_none_ov.dtb");
        var h7NoneOvRes = RunProcess("dotnet", [
            cliDll, "--host", "none", "compile-dtb",
            "--source", h7OvCs,
            "--base-board", h7NoneBaseDll,
            "--sdk", publishedSdkDir,
            "--ref", nuttxRefDll,
            "--output", h7NoneOvDtb
        ], workDir);
        Check(h7NoneOvRes.ExitCode == 0 && File.Exists(h7NoneOvDtb),
            $"--host none real STM32H7 overlay compile with --ref CSConfig.NuttX.dll failed (rc={h7NoneOvRes.ExitCode}):\n{h7NoneOvRes.Stdout}\n{h7NoneOvRes.Stderr}");

        using (var bDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(File.ReadAllBytes(h7NoneBaseDtb))))
        using (var oDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(File.ReadAllBytes(h7NoneOvDtb))))
        {
            string bClk = bDoc.RootElement.GetProperty("root").GetProperty("properties").GetProperty("clock-hash").GetProperty("hex").GetString()!;
            var oRoot = oDoc.RootElement.GetProperty("root");
            Check(oRoot.GetProperty("properties").GetProperty("is-overlay").GetProperty("value").GetUInt32() == 1u &&
                  oRoot.GetProperty("properties").GetProperty("clock-hash").GetProperty("hex").GetString() == bClk &&
                  oRoot.GetProperty("nodes").GetProperty("devices").GetProperty("nodes").TryGetProperty("ext_flash", out _) &&
                  oRoot.GetProperty("nodes").GetProperty("aliases").GetProperty("properties").GetProperty("storage").GetProperty("value").GetString() == "ext_flash",
                "--host none real STM32H7 overlay DTB verification failed.");
        }

        // Also verify real published ICS.stm32h723zg.board.dll under --host none + --ref CSConfig.NuttX.dll loads with ZERO FileNotFoundException
        // (cleanly reaching BoardPlatform's Chosen.Policies semantic check rather than failing assembly resolution).
        var icsNoneRes = RunProcess("dotnet", [
            cliDll, "--host", "none", "compile-dtb",
            "--source", h7OvCs,
            "--base-board", baseBoardDll,
            "--sdk", publishedSdkDir,
            "--ref", nuttxRefDll,
            "--output", Path.Combine(h7NoneDir, "ics_none_ov.dtb")
        ], workDir);
        string icsNoneOut = icsNoneRes.Stderr + icsNoneRes.Stdout;
        Check(!icsNoneOut.Contains("FileNotFoundException", StringComparison.Ordinal) &&
              icsNoneOut.Contains("Unrecognized Chosen policy", StringComparison.Ordinal),
            $"--host none with published ICS.stm32h723zg.board.dll + --ref CSConfig.NuttX.dll must load without FileNotFoundException and reach semantic policy check:\n{icsNoneOut}");

        // (c) Cyclic dependency across *.soc.dll <-> *.device.dll <-> --ref must be rejected cleanly!
        string cycCrossDir = Path.Combine(workDir, "cyclic-sdk-cross");
        string cycCrossSdkDir = Path.Combine(cycCrossDir, "sdk");
        Directory.CreateDirectory(cycCrossSdkDir);
        string cycSocStub = Path.Combine(cycCrossDir, "CycCross.soc.stub.dll");
        string cycSocDll = Path.Combine(cycCrossSdkDir, "CycCross.soc.dll");
        string cycDevDll = Path.Combine(cycCrossSdkDir, "CycCross.device.dll");
        string cycRefDll = Path.Combine(cycCrossDir, "CycCross.helper.dll");

        using (var fs = File.Create(cycSocStub))
            RoslynCompiler.EmitAssemblyFromFiles("CycCross.soc", [("s.cs", "namespace CycX; public static class S { public static int V => 1; }\n")], [], fs, systemReferencesOnly: true);
        using (var fs = File.Create(cycRefDll))
            RoslynCompiler.EmitAssemblyFromFiles("CycCross.helper", [("h.cs", "namespace CycX; public static class H { public static int V => S.V; }\n")], [cycSocStub], fs, systemReferencesOnly: true);
        using (var fs = File.Create(cycDevDll))
            RoslynCompiler.EmitAssemblyFromFiles("CycCross.device", [("d.cs", "namespace CycX; public static class D { public static int V => H.V; }\n")], [cycRefDll], fs, systemReferencesOnly: true);
        using (var fs = File.Create(cycSocDll))
            RoslynCompiler.EmitAssemblyFromFiles("CycCross.soc", [("s.cs", "namespace CycX; public static class S { public static int V => D.V; }\n")], [cycDevDll], fs, systemReferencesOnly: true);

        var cycCrossRes = RunProcess("dotnet", [
            cliDll, "--host", "none", "compile-dtb",
            "--source", neutralOverlayCs,
            "--base-board", neutralBoardDllPath,
            "--sdk", cycCrossSdkDir,
            "--ref", cycRefDll,
            "--output", Path.Combine(cycCrossDir, "cyc_cross.dtb")
        ], workDir);
        string cycCrossOut = cycCrossRes.Stderr + cycCrossRes.Stdout;
        Check(cycCrossRes.ExitCode != 0 && cycCrossOut.Contains("Cyclic assembly reference", StringComparison.Ordinal),
            $"3-way cycle across .soc.dll/.device.dll/--ref must fail cleanly (rc={cycCrossRes.ExitCode}):\n{cycCrossOut}");

        // (d) Duplicate simple name across .device.dll and --ref must be rejected cleanly!
        string dupNameRef = Path.Combine(cycCrossDir, "dup_ext_copy.dll");
        File.Copy(demoDevDll, dupNameRef, overwrite: true);
        var dupNameRes = RunProcess("dotnet", [
            cliDll, "--host", "none", "compile-dtb",
            "--source", demoOvCs,
            "--base-board", demoBaseDll,
            "--sdk", crossSdkDir,
            "--ref", myCommonDll,
            "--ref", dupNameRef,
            "--output", Path.Combine(cycCrossDir, "dup_name.dtb")
        ], workDir);
        string dupNameOut = dupNameRes.Stderr + dupNameRes.Stdout;
        Check(dupNameRes.ExitCode != 0 && dupNameOut.Contains("Duplicate SDK/reference assembly simple name", StringComparison.Ordinal),
            $"Duplicate simple name across .device.dll and --ref must fail cleanly (rc={dupNameRes.ExitCode}):\n{dupNameOut}");

        // (e) P2-1: Duplicate simple name across --base-board and --ref (or *.device.dll) -> clean InvalidDataException (no CS1704),
        //     and corrupt/non-.NET --base-board -> clean InvalidDataException (no BadImageFormatException).
        string dupBaseRef = Path.Combine(cycCrossDir, "dup_base_copy.dll");
        File.Copy(demoBaseDll, dupBaseRef, overwrite: true);

        bool threwDupBaseRef = false;
        try
        {
            _ = StandaloneDtbCompiler.Compile(new DtbCompileRequest(
                SourcePath: demoOvCs,
                OutputDtbPath: Path.Combine(cycCrossDir, "dup_base_inproc.dtb"),
                BaseBoardDllPath: demoBaseDll,
                SdkDirectory: crossSdkDir,
                ExtraReferenceDlls: [myCommonDll, dupBaseRef]));
        }
        catch (InvalidDataException ex)
        {
            Check(ex.Message.Contains("Duplicate SDK/reference assembly simple name", StringComparison.Ordinal) &&
                  ex.Message.Contains("base-board", StringComparison.Ordinal) &&
                  !ex.Message.Contains("CS1704", StringComparison.Ordinal),
                $"Unexpected --base-board vs --ref collision error: {ex.Message}");
            threwDupBaseRef = true;
        }
        Check(threwDupBaseRef, "Duplicate simple name across --base-board and --ref must throw clean InvalidDataException.");

        var dupBaseCliRes = RunProcess("dotnet", [
            cliDll, "--host", "none", "compile-dtb",
            "--source", demoOvCs,
            "--base-board", demoBaseDll,
            "--sdk", crossSdkDir,
            "--ref", myCommonDll,
            "--ref", dupBaseRef,
            "--output", Path.Combine(cycCrossDir, "dup_base_cli.dtb")
        ], workDir);
        string dupBaseCliOut = dupBaseCliRes.Stderr + dupBaseCliRes.Stdout;
        Check(dupBaseCliRes.ExitCode != 0 &&
              dupBaseCliOut.Contains("Duplicate SDK/reference assembly simple name", StringComparison.Ordinal) &&
              !dupBaseCliOut.Contains("CS1704", StringComparison.Ordinal),
            $"CLI duplicate simple name across --base-board and --ref must fail cleanly without CS1704 (rc={dupBaseCliRes.ExitCode}):\n{dupBaseCliOut}");

        string dupBaseSdkDir = Path.Combine(cycCrossDir, "dup-base-sdk");
        Directory.CreateDirectory(dupBaseSdkDir);
        File.Copy(demoSocDll, Path.Combine(dupBaseSdkDir, Path.GetFileName(demoSocDll)), overwrite: true);
        File.Copy(demoBaseDll, Path.Combine(dupBaseSdkDir, "Shadowed.device.dll"), overwrite: true);
        bool threwDupBaseDev = false;
        try
        {
            _ = StandaloneDtbCompiler.Compile(new DtbCompileRequest(
                SourcePath: demoOvCs,
                OutputDtbPath: Path.Combine(cycCrossDir, "dup_base_dev.dtb"),
                BaseBoardDllPath: demoBaseDll,
                SdkDirectory: dupBaseSdkDir,
                ExtraReferenceDlls: [myCommonDll]));
        }
        catch (InvalidDataException ex)
        {
            Check(ex.Message.Contains("Duplicate SDK/reference assembly simple name", StringComparison.Ordinal) &&
                  ex.Message.Contains("base-board", StringComparison.Ordinal),
                $"Unexpected --base-board vs *.device.dll collision error: {ex.Message}");
            threwDupBaseDev = true;
        }
        Check(threwDupBaseDev, "Duplicate simple name across --base-board and *.device.dll must throw clean InvalidDataException.");

        string corruptBaseDll = Path.Combine(cycCrossDir, "corrupt.board.dll");
        File.WriteAllText(corruptBaseDll, "NOT_A_VALID_PE_IMAGE_AT_ALL", new UTF8Encoding(false));
        bool threwCorruptBase = false;
        try
        {
            _ = StandaloneDtbCompiler.Compile(new DtbCompileRequest(
                SourcePath: neutralOverlayCs,
                OutputDtbPath: Path.Combine(cycCrossDir, "corrupt_inproc.dtb"),
                BaseBoardDllPath: corruptBaseDll));
        }
        catch (InvalidDataException ex)
        {
            Check(ex.Message.Contains("is not a valid .NET assembly", StringComparison.Ordinal),
                $"Unexpected corrupt --base-board message: {ex.Message}");
            threwCorruptBase = true;
        }
        Check(threwCorruptBase, "Corrupt/non-.NET --base-board must throw clean InvalidDataException (not BadImageFormatException).");

        var corruptBaseCliRes = RunProcess("dotnet", [
            cliDll, "--host", "none", "compile-dtb",
            "--source", neutralOverlayCs,
            "--base-board", corruptBaseDll,
            "--output", Path.Combine(cycCrossDir, "corrupt_cli.dtb")
        ], workDir);
        string corruptBaseCliOut = corruptBaseCliRes.Stderr + corruptBaseCliRes.Stdout;
        Check(corruptBaseCliRes.ExitCode != 0 &&
              corruptBaseCliOut.Contains("is not a valid .NET assembly", StringComparison.Ordinal) &&
              !corruptBaseCliOut.Contains("BadImageFormatException", StringComparison.Ordinal),
            $"CLI corrupt --base-board must fail cleanly without BadImageFormatException (rc={corruptBaseCliRes.ExitCode}):\n{corruptBaseCliOut}");
    }
}

static void RunOverlayValidationMatrix(string workDir, string publishedSdkDir, byte[] h723BaseDtb)
{
    Directory.CreateDirectory(workDir);
    string baseBoardDll = Path.Combine(publishedSdkDir, "ICS.stm32h723zg.board.dll");
    var policy = NuttXDtbCompilePolicy.Instance;
    var h7 = STM32H723ZGT6.Chip;

    byte[] CompilePublishedH723Overlay(string caseName, string sourceText)
    {
        string srcPath = Path.Combine(workDir, $"{caseName}.cs");
        string outPath = Path.Combine(workDir, $"{caseName}.dtb");
        File.WriteAllText(srcPath, sourceText, new UTF8Encoding(false));
        return StandaloneDtbCompiler.Compile(new DtbCompileRequest(
            SourcePath: srcPath,
            OutputDtbPath: outPath,
            BaseBoardDllPath: baseBoardDll,
            Policy: policy)).DtbBytes;
    }

    void ExpectPublishedH723Error(string caseName, string sourceText, string expectedCategory, string? expectedSubstr = null)
    {
        try
        {
            _ = CompilePublishedH723Overlay(caseName, sourceText);
        }
        catch (InvalidDataException ex)
        {
            Check(ex.Message.Contains(expectedCategory, StringComparison.Ordinal),
                $"[{caseName}] Expected category '{expectedCategory}', got:\n{ex.Message}");
            if (expectedSubstr is not null)
            {
                Check(ex.Message.Contains(expectedSubstr, StringComparison.OrdinalIgnoreCase),
                    $"[{caseName}] Expected substring '{expectedSubstr}', got:\n{ex.Message}");
            }
            return;
        }
        throw new InvalidOperationException($"[{caseName}] Expected InvalidDataException ({expectedCategory}), but overlay compiled.");
    }

    void ExpectInProcessError(BoardDefinition baseBoard, OverlayDefinition overlay, string caseName, string expectedCategory, string? expectedSubstr = null)
    {
        try
        {
            _ = StandaloneDtbCompiler.CompileOverlayInProcess(baseBoard, overlay, policy);
        }
        catch (InvalidDataException ex)
        {
            Check(ex.Message.Contains(expectedCategory, StringComparison.Ordinal),
                $"[{caseName}] Expected category '{expectedCategory}', got:\n{ex.Message}");
            if (expectedSubstr is not null)
            {
                Check(ex.Message.Contains(expectedSubstr, StringComparison.OrdinalIgnoreCase),
                    $"[{caseName}] Expected substring '{expectedSubstr}', got:\n{ex.Message}");
            }
            return;
        }
        throw new InvalidOperationException($"[{caseName}] Expected InvalidDataException ({expectedCategory}), but overlay compiled.");
    }

    // === POSITIVE 1: Base-parent resolution (I2c3 + At24cxx) AND transitive Phase B3 clone (Sdmmc sd0) ===
    {
        var baseBoard = new OverlayMatrixBaseBoard();
        byte[] ovBytes = StandaloneDtbCompiler.CompileOverlayInProcess(
            baseBoard,
            new DelegateOverlay("base-parent-and-b3", b =>
            {
                var i2cParent = b.Device<I2c>("i2c3");
                var sdParent = b.Device<Sdmmc>("sd0"); // Phase B3 cloned by PosixVfs.Block("sd0")!
                return
                [
                    new FakeI2cSlaveNode("eeprom0", 0x50) { Parent = i2cParent },
                    new RefNodeChildDevice("sd_observer", sdParent)
                ];
            }),
            policy);

        using var doc = JsonDocument.Parse(FdtDecoder.DecodeToJson(ovBytes));
        var baseDevs = doc.RootElement.GetProperty("root").GetProperty("nodes").GetProperty("base-devices");
        Check(baseDevs.GetProperty("properties").GetProperty("count").GetProperty("value").GetUInt32() == 2u,
            "Overlay referencing base i2c3 and Phase-B3-cloned sd0 must emit /base-devices count=2.");
        var baseNodes = baseDevs.GetProperty("nodes");
        Check(baseNodes.GetProperty("i2c3").GetProperty("properties").GetProperty("family").GetProperty("value").GetString() == "i2c" &&
              baseNodes.GetProperty("i2c3").GetProperty("properties").GetProperty("compatible").GetProperty("value").GetString() == "st,stm32h7-i2c" &&
              baseNodes.GetProperty("sd0").GetProperty("properties").GetProperty("family").GetProperty("value").GetString() == "block" &&
              baseNodes.GetProperty("sd0").GetProperty("properties").GetProperty("compatible").GetProperty("value").GetString() == "st,stm32h7-sdmmc",
            "/base-devices entries must carry exact family & compatible.");
    }

    // === POSITIVE 2: Dynamic CRefStorage with D2_SRAM, D3_SRAM4, and omitted MemoryDomain ===
    {
        var baseBoard = new OverlayMatrixBaseBoard();
        byte[] ovBytes = StandaloneDtbCompiler.CompileOverlayInProcess(
            baseBoard,
            new DelegateOverlay("dynamic-storage-domains", _ =>
            [
                // D2_SRAM (DMA1 reachable, NOT default AXI_SRAM -> allowed under EnterValidationScope(isOverlay: true)!)
                new DomainBlockProbeNode("blk_d2", h7, bounceMemoryDomain: "D2_SRAM", dmaMasterId: h7.DMA1.MasterId, bounceSectors: 8u),
                // D3_SRAM4 (BDMA reachable)
                new DomainBlockProbeNode("blk_d3", h7, bounceMemoryDomain: "D3_SRAM4", dmaMasterId: h7.BDMA.MasterId, bounceSectors: 8u),
                // Omitted MemoryDomain (null -> must stay omitted in FDT!)
                new DomainBlockProbeNode("blk_default_dom", h7, bounceMemoryDomain: null, dmaMasterId: h7.DMA1.MasterId, bounceSectors: 8u)
            ]),
            policy);

        using var doc = JsonDocument.Parse(FdtDecoder.DecodeToJson(ovBytes));
        var devs = doc.RootElement.GetProperty("root").GetProperty("nodes").GetProperty("devices").GetProperty("nodes");
        var d2StorageProps = devs.GetProperty("blk_d2").GetProperty("nodes").GetProperty("family-config")
            .GetProperty("nodes").GetProperty("bounce_buf").GetProperty("properties");
        Check(d2StorageProps.GetProperty("memory-domain").GetProperty("value").GetString() == "D2_SRAM",
            "Explicit D2_SRAM memory-domain must be emitted on overlay CRefStorage.");

        var d3StorageProps = devs.GetProperty("blk_d3").GetProperty("nodes").GetProperty("family-config")
            .GetProperty("nodes").GetProperty("bounce_buf").GetProperty("properties");
        Check(d3StorageProps.GetProperty("memory-domain").GetProperty("value").GetString() == "D3_SRAM4",
            "Explicit D3_SRAM4 memory-domain must be emitted on overlay CRefStorage.");

        var defaultStorageProps = devs.GetProperty("blk_default_dom").GetProperty("nodes").GetProperty("family-config")
            .GetProperty("nodes").GetProperty("bounce_buf").GetProperty("properties");
        Check(!defaultStorageProps.TryGetProperty("memory-domain", out _),
            "Omitted (null) MemoryDomain on overlay CRefStorage must remain omitted in FDT.");
    }

    // === POSITIVE 2b: Overlay CRefStorage.MemoryDomain allows external base SDRAM & default AXI_SRAM ===
    {
        var extBase = new OverlayExtSdramBaseBoard(useDma: true);
        byte[] ovExtBytes = StandaloneDtbCompiler.CompileOverlayInProcess(
            extBase,
            new DelegateOverlay("overlay-ext-sdram", _ =>
            [
                new NuttXOverlayStorageProbeNode("ov_sdram_buf", new StorageRequest("ov_sdram_buf", 4096u, 32u, "FMC_SDRAM1")),
                new NuttXOverlayStorageProbeNode("ov_d2_buf", new StorageRequest("ov_d2_buf", 1024u, 32u, "D2_SRAM"))
            ]),
            policy);
        using var extDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(ovExtBytes));
        var extDevs = extDoc.RootElement.GetProperty("root").GetProperty("nodes").GetProperty("devices").GetProperty("nodes");
        Check(extDevs.GetProperty("ov_sdram_buf").GetProperty("nodes").GetProperty("hw-config")
                  .GetProperty("nodes").GetProperty("buf").GetProperty("properties")
                  .GetProperty("memory-domain").GetProperty("value").GetString() == "FMC_SDRAM1",
            "Runtime overlay CRefStorage must allow DMA-reachable external RW window FMC_SDRAM1.");

        // Non-DMA base board still allows explicit default kernel RAM ('AXI_SRAM') on overlay CRefStorage.
        var irqExtBase = new OverlayExtSdramBaseBoard(useDma: false);
        byte[] ovAxiBytes = StandaloneDtbCompiler.CompileOverlayInProcess(
            irqExtBase,
            new DelegateOverlay("overlay-irq-axi", _ =>
            [
                new NuttXOverlayStorageProbeNode("ov_axi_buf", new StorageRequest("ov_axi_buf", 512u, 32u, "AXI_SRAM"))
            ]),
            policy);
        Check(ovAxiBytes.Length > 0, "Overlay CRefStorage targeting default AXI_SRAM must succeed even without OS_DMA.");
    }

    // === NEGATIVE 1b: Overlay CRefStorage rejects CPU-only DTCM/ITCM (MasterMask == 0) & non-default domain without OS_DMA ===
    {
        var extBaseDma = new OverlayExtSdramBaseBoard(useDma: true);
        foreach (string cpuOnlyDom in new[] { "DTCM", "ITCM" })
        {
            InvalidDataException? caught = null;
            try
            {
                _ = StandaloneDtbCompiler.CompileOverlayInProcess(
                    extBaseDma,
                    new DelegateOverlay($"overlay-bad-{cpuOnlyDom}", _ =>
                    [
                        new NuttXOverlayStorageProbeNode("ov_cpu_only", new StorageRequest("ov_cpu_only", 256u, 32u, cpuOnlyDom))
                    ]),
                    policy);
            }
            catch (InvalidDataException ex)
            {
                caught = ex;
            }
            Check(caught is not null, $"Overlay CRefStorage targeting {cpuOnlyDom} must fail.");
            int count = caught!.Message.Split("OSCFG_DMA_DOMAIN", StringSplitOptions.None).Length - 1;
            Check(count == 1 && caught.Message.Contains("MasterMask=0x0", StringComparison.Ordinal),
                $"Overlay CRefStorage targeting {cpuOnlyDom} must emit exactly 1 OSCFG_DMA_DOMAIN (MasterMask=0x0), got {count}:\n{caught.Message}");
        }

        var extBaseNoDma = new OverlayExtSdramBaseBoard(useDma: false);
        foreach (string nonDefaultDom in new[] { "D2_SRAM", "FMC_SDRAM1" })
        {
            InvalidDataException? caught = null;
            try
            {
                _ = StandaloneDtbCompiler.CompileOverlayInProcess(
                    extBaseNoDma,
                    new DelegateOverlay($"overlay-nodma-{nonDefaultDom}", _ =>
                    [
                        new NuttXOverlayStorageProbeNode("ov_nodma_dom", new StorageRequest("ov_nodma_dom", 256u, 32u, nonDefaultDom))
                    ]),
                    policy);
            }
            catch (InvalidDataException ex)
            {
                caught = ex;
            }
            Check(caught is not null, $"Overlay CRefStorage targeting {nonDefaultDom} without OS_DMA must fail.");
            int count = caught!.Message.Split("OSCFG_DMA_DOMAIN", StringSplitOptions.None).Length - 1;
            Check(count == 1 && caught.Message.Contains("requires OS_DMA", StringComparison.Ordinal),
                $"Overlay CRefStorage targeting {nonDefaultDom} without OS_DMA must emit exactly 1 OSCFG_DMA_DOMAIN (requires OS_DMA), got {count}:\n{caught.Message}");
        }
    }

    // === POSITIVE 3: Overlay FDCAN placed after base Message RAM without mutating base offsets ===
    {
        var baseBoard = new OverlayMatrixBaseBoard();
        var baseProfile = HardwareProfile.From(baseBoard);
        var baseCan0 = baseProfile.MainPlatform.Devices.OfType<Fdcan>().Single(d => d.Name == "can0");
        ushort baseCan0OffsetBefore = baseCan0.MessageRamOffset;
        ushort baseCan0WordsBefore = baseCan0.MessageRamWords;

        byte[] ovBytes = StandaloneDtbCompiler.CompileOverlayInProcess(
            baseBoard,
            new DelegateOverlay("fdcan-overlay", _ =>
            [
                new Fdcan("can2", h7.FDCAN3)
                {
                    Tx = h7.PG9, Rx = h7.PG10,
                    BitRate = CanBitRate.FdBrs(500_000, dataBps: 2_000_000)
                }
            ]),
            policy);

        Check(baseCan0.MessageRamOffset == baseCan0OffsetBefore && baseCan0.MessageRamWords == baseCan0WordsBefore,
            "Overlay FDCAN compilation must never mutate base FDCAN Message RAM offset/words.");

        using var doc = JsonDocument.Parse(FdtDecoder.DecodeToJson(ovBytes));
        var can2Hw = doc.RootElement.GetProperty("root").GetProperty("nodes").GetProperty("devices")
            .GetProperty("nodes").GetProperty("can2").GetProperty("nodes").GetProperty("hw-config").GetProperty("properties");
        uint can2Offset = can2Hw.GetProperty("msg_ram_offset").GetProperty("value").GetUInt32();
        Check(can2Offset >= (uint)(baseCan0OffsetBefore + baseCan0WordsBefore),
            $"Overlay can2 msg_ram_offset ({can2Offset}) must start at/after base can0 end ({baseCan0OffsetBefore + baseCan0WordsBefore}).");
    }

    // === POSITIVE 3b: FDCAN Message RAM front/middle/tail gap placement ===
    {
        var setLayout = typeof(Fdcan).GetMethod("SetCompiledMessageRamLayout", BindingFlags.Instance | BindingFlags.NonPublic)
            ?? throw new InvalidOperationException("Fdcan.SetCompiledMessageRamLayout not found.");

        var baseMid = new Fdcan("base_mid", h7.FDCAN1)
        {
            Tx = h7.PB9, Rx = h7.PB8,
            BitRate = CanBitRate.Classic(500_000)
        };
        var baseHi = new Fdcan("base_hi", h7.FDCAN2)
        {
            Tx = h7.PB13, Rx = h7.PB12,
            BitRate = CanBitRate.Classic(500_000)
        };
        // Occupy [400..800) and [1200..1600), leaving front gap [0..400), middle gap [800..1200), tail [1600..2559).
        setLayout.Invoke(baseMid, [400u, 400u]);
        setLayout.Invoke(baseHi, [1200u, 400u]);

        var gapBase = new FdcanGapBasePlatform(h7, [baseMid, baseHi]);

        // ov_front: 16 + 16 + 32*4 + 16*4 = 224W -> fits front gap [0..400) -> offset 0, remaining front [224..400) = 176W.
        var ovFront = new Fdcan("ov_front", h7.FDCAN1)
        {
            Tx = h7.PA12, Rx = h7.PA11,
            BitRate = CanBitRate.Classic(500_000),
            StdFilters = 16, ExtFilters = 8, HwRxFifo0Depth = 32, HwTxFifoDepth = 16
        };
        // ov_mid: 16 + 16 + 40*4 + 24*4 = 288W -> too big for remaining front (176W), fits middle gap [800..1200) -> offset 800.
        var ovMid = new Fdcan("ov_mid", h7.FDCAN2)
        {
            Tx = h7.PB6, Rx = h7.PB5,
            BitRate = CanBitRate.Classic(500_000),
            StdFilters = 16, ExtFilters = 8, HwRxFifo0Depth = 40, HwTxFifoDepth = 24
        };
        // ov_tail: 32 + 32 + 32*18 + 16*18 = 928W -> too big for front/middle gaps, lands at tail offset 1600.
        var ovTail = new Fdcan("ov_tail", h7.FDCAN3)
        {
            Tx = h7.PG9, Rx = h7.PG10,
            BitRate = CanBitRate.FdBrs(500_000, dataBps: 2_000_000)
        };

        var gapCtx = new ValidationContext();
        h7.CompileOverlayDevices(gapBase, [ovFront, ovMid, ovTail], gapCtx);
        Check(!gapCtx.HasErrors,
            $"FDCAN gap placement failed unexpectedly: {string.Join("; ", gapCtx.Errors.Select(e => e.Format()))}");
        Check(ovFront.MessageRamOffset == 0u, $"Expected ov_front at front gap offset 0, got {ovFront.MessageRamOffset}.");
        Check(ovMid.MessageRamOffset == 800u, $"Expected ov_mid at middle gap offset 800, got {ovMid.MessageRamOffset}.");
        Check(ovTail.MessageRamOffset == 1600u, $"Expected ov_tail at tail offset 1600, got {ovTail.MessageRamOffset}.");
    }

    // === POSITIVE 3c: Step 4 runs inside EnterValidationScope(isOverlay: true) BEFORE Phase B4 ===
    {
        var probePolicy = new Step4ScopeProbePolicy();
        byte[] ovBytes = StandaloneDtbCompiler.CompileOverlayInProcess(
            new IrqOnlyOverlayBaseBoard(),
            new DelegateOverlay("step4-before-b4", _ => [new UncompiledPlaceholderNode("ph0")]),
            probePolicy);
        Check(probePolicy.ScopeWasActiveInCompileOverlay,
            "EnterValidationScope(isOverlay: true) must already be active during policy.CompileOverlayDevices.");
        Check(probePolicy.ScopeWasActiveInValidateOverlay,
            "EnterValidationScope(isOverlay: true) must remain active during policy.ValidateOverlay.");
        using var doc = JsonDocument.Parse(FdtDecoder.DecodeToJson(ovBytes));
        Check(doc.RootElement.GetProperty("root").GetProperty("nodes").GetProperty("devices")
            .GetProperty("nodes").TryGetProperty("ph0", out _),
            "Post-Step-4 compiled replacement device must serialize cleanly.");
    }

    // === POSITIVE 4: Overlay InternalFlash non-overlapping base InternalFlash and Firmware.Dtb ===
    {
        var baseBoard = new OverlayMatrixBaseBoard();
        byte[] ovBytes = StandaloneDtbCompiler.CompileOverlayInProcess(
            baseBoard,
            new DelegateOverlay("iflash-overlay", _ =>
            [
                new InternalFlash("ov_flash", h7.FLASH)
                {
                    Region = FlashRegion.Range(0x080A0000u, 128u * 1024u)
                }
            ]),
            policy);
        using var doc = JsonDocument.Parse(FdtDecoder.DecodeToJson(ovBytes));
        var hw = doc.RootElement.GetProperty("root").GetProperty("nodes").GetProperty("devices")
            .GetProperty("nodes").GetProperty("ov_flash").GetProperty("nodes").GetProperty("hw-config").GetProperty("properties");
        Check(hw.GetProperty("region_base").GetProperty("value").GetUInt32() == 0x080A0000u,
            "Overlay InternalFlash must serialize resolved region_base.");
    }

    // === POSITIVE 5: Standalone overlay UsbDev + nested UsbSerial ===
    {
        var baseBoard = new OverlayMatrixBaseBoard(includeUsb: false);
        byte[] ovBytes = StandaloneDtbCompiler.CompileOverlayInProcess(
            baseBoard,
            new DelegateOverlay("standalone-usb-overlay", _ =>
            [
                new UsbDev("usb_ov", h7.USB1_OTG_HS)
                {
                    Phy = UsbPhy.EmbeddedFs(dm: h7.PA11, dp: h7.PA12, transfer: Io.Dma()),
                    Identity = new(0x1209, 0x7231, 0x0100, "ICS", "Overlay USB", "OV-001"),
                    Functions = [new UsbSerial("ov_cdc0") { InterfaceName = "Overlay VCOM" }]
                }
            ]),
            policy);
        using var doc = JsonDocument.Parse(FdtDecoder.DecodeToJson(ovBytes));
        var devs = doc.RootElement.GetProperty("root").GetProperty("nodes").GetProperty("devices").GetProperty("nodes");
        Check(devs.TryGetProperty("usb_ov", out _) && devs.TryGetProperty("ov_cdc0", out _),
            "Standalone overlay UsbDev + UsbSerial must compile and serialize.");
    }

    // === NEGATIVE 1: Unreachable memory domain (DTCM for DMA1) ===
    ExpectInProcessError(
        new OverlayMatrixBaseBoard(),
        new DelegateOverlay("bad-dtcm-domain", _ =>
        [
            new DomainBlockProbeNode("blk_dtcm", h7, bounceMemoryDomain: "DTCM", dmaMasterId: h7.DMA1.MasterId, bounceSectors: 8u)
        ]),
        "UnreachableDomain-DTCM",
        "OSCFG_DMA_DOMAIN");

    // === NEGATIVE 2: Combined base + overlay SRAM/DMA domain budget overflow ===
    // (a) Auto-managed on-chip DMA window (D3_SRAM4): owned exclusively by OSCFG_MEMORY_BUDGET (zero duplicate OSCFG_DMA_DOMAIN)
    ExpectInProcessError(
        new OverlayMatrixBaseBoard(),
        new DelegateOverlay("d3-budget-overflow", _ =>
        [
            // D3_SRAM4 is 16 KB on H723; requesting 12 KB (24 sectors) + 8 KB (16 sectors) = 20 KB > 16 KB!
            new DomainBlockProbeNode("d3_big1", h7, bounceMemoryDomain: "D3_SRAM4", dmaMasterId: h7.BDMA.MasterId, bounceSectors: 24u),
            new DomainBlockProbeNode("d3_big2", h7, bounceMemoryDomain: "D3_SRAM4", dmaMasterId: h7.BDMA.MasterId, bounceSectors: 16u)
        ]),
        "CombinedDomainBudgetOverflow",
        "OSCFG_MEMORY_BUDGET");

    // (b) ManualHeapWindows-opted-out window (D3_SRAM4 in ManualHeapWindows): combined overflow still caught by StorageLayoutBuilder -> OSCFG_DMA_DOMAIN
    ExpectInProcessError(
        new OverlayMatrixBaseBoard(manualHeapWindows: ["D3_SRAM4"]),
        new DelegateOverlay("d3-manual-budget-overflow", _ =>
        [
            new DomainBlockProbeNode("d3_man1", h7, bounceMemoryDomain: "D3_SRAM4", dmaMasterId: h7.BDMA.MasterId, bounceSectors: 24u),
            new DomainBlockProbeNode("d3_man2", h7, bounceMemoryDomain: "D3_SRAM4", dmaMasterId: h7.BDMA.MasterId, bounceSectors: 16u)
        ]),
        "CombinedManualDomainBudgetOverflow",
        "OSCFG_DMA_DOMAIN");

    // === NEGATIVE 3: Pin conflict with base board (PE3 used by base led0 on ICS.stm32h723zg) ===
    ExpectPublishedH723Error(
        "neg_pin_conflict",
        """
        using System.Collections.Generic;
        using CSConfig.Hardware;
        using ST.STM32.STM32H7;
        using ST.STM32.STM32H7.Host;
        using ST.STM32.STM32H7.STM32H723;
        public sealed class PinConflictOv : OverlayDefinition
        {
            public override IEnumerable<IDeviceNode> GetDevices(BoardDefinition b) =>
                [Gpio.Led("dup_led", ((PartSelection)b.Chip).PE3.ActiveHigh())];
        }
        """,
        "OSCFG_PIN_CONFLICT");

    // === NEGATIVE 4: EXTI conflict with base Gpio IRQ (key0 = PE2 -> EXTI2; PA2? used; PB2? used; PF2? used; PG2? used -> test in-process with PA2 vs PE2!) ===
    ExpectInProcessError(
        new OverlayMatrixBaseBoard(),
        new DelegateOverlay("neg-exti-gpio", _ =>
        [
            // Base key0 is PE2 (EXTI2); overlay PA2 IRQ also claims EXTI2!
            new Gpio("btn_exti2", h7.PA2.ActiveLow(), GpioMode.Input(GpioPull.Up, irq: new()))
        ]),
        "ExtiConflict-BaseGpio",
        "OSCFG_PIN_CONFLICT",
        "EXTI2");

    // === NEGATIVE 5: EXTI conflict with base removable Sdmmc CD pin (PD12 -> EXTI12 vs PE12 IRQ on real H723!) ===
    ExpectPublishedH723Error(
        "neg_exti_sdmmc_cd",
        """
        using System.Collections.Generic;
        using CSConfig.Hardware;
        using CSConfig.NuttX.Families;
        using ST.STM32.STM32H7;
        using ST.STM32.STM32H7.Host;
        using ST.STM32.STM32H7.STM32H723;
        public sealed class SdmmcExtiConflictOv : OverlayDefinition
        {
            public override IEnumerable<IDeviceNode> GetDevices(BoardDefinition b) =>
                [new Gpio("pe12_irq", ((PartSelection)b.Chip).PE12.ActiveLow(), GpioMode.Input(GpioPull.Up, irq: new()))];
        }
        """,
        "OSCFG_PIN_CONFLICT",
        "EXTI12");

    // === NEGATIVE 6: DMA stream conflict with base (DMA1.Stream0 used by base uart0) ===
    ExpectPublishedH723Error(
        "neg_dma_conflict",
        """
        using System.Collections.Generic;
        using CSConfig.Hardware;
        using CSConfig.NuttX.Families;
        using ST.STM32.STM32H7;
        using ST.STM32.STM32H7.Host;
        using ST.STM32.STM32H7.STM32H723;
        public sealed class DmaConflictOv : OverlayDefinition
        {
            public override IEnumerable<IDeviceNode> GetDevices(BoardDefinition b)
            {
                var h7 = (PartSelection)b.Chip;
                return [new Spi("spi_bad_dma", h7.SPI1) { Sck = h7.PB3, Miso = h7.PB4, Mosi = h7.PB5, Transfer = Io.Dma(rx: h7.DMA1.Stream0, tx: h7.DMA2.Stream1) }];
            }
        }
        """,
        "OSCFG_DMA_EXHAUSTED",
        "DMA1.S0");

    // === NEGATIVE 7: IRQ conflict with base (USART1_IRQn claimed by base uart0) ===
    ExpectInProcessError(
        new OverlayMatrixBaseBoard(),
        new DelegateOverlay("neg-irq-conflict", _ =>
        [
            new Uart("uart_dup_irq", h7.USART1) { Tx = h7.PB6, Rx = h7.PB7 }
        ]),
        "IrqConflict-Base",
        "OSCFG_CLOCK_CONFLICT",
        "irq");

    // === NEGATIVE 8: FDCAN Message RAM overflow (base can0 + overlay can2 + can3 > 2559 words) & total == breakdown sum ===
    {
        InvalidDataException? fdcanOverflowEx = null;
        try
        {
            _ = StandaloneDtbCompiler.CompileOverlayInProcess(
                new OverlayMatrixBaseBoard(),
                new DelegateOverlay("neg-fdcan-msgram-overflow", _ =>
                [
                    new Fdcan("can2", h7.FDCAN2)
                    {
                        Tx = h7.PB13, Rx = h7.PB12,
                        BitRate = CanBitRate.FdBrs(500_000, dataBps: 2_000_000),
                        HwRxFifo0Depth = 64, HwTxFifoDepth = 32, StdFilters = 128, ExtFilters = 64
                    },
                    new Fdcan("can3", h7.FDCAN3)
                    {
                        Tx = h7.PG9, Rx = h7.PG10,
                        BitRate = CanBitRate.FdBrs(500_000, dataBps: 2_000_000),
                        HwRxFifo0Depth = 64, HwTxFifoDepth = 32, StdFilters = 128, ExtFilters = 64
                    }
                ]),
                policy);
        }
        catch (InvalidDataException ex)
        {
            fdcanOverflowEx = ex;
        }
        Check(fdcanOverflowEx is not null && fdcanOverflowEx.Message.Contains("OSCFG_MEMORY_BUDGET", StringComparison.Ordinal),
            $"[FdcanMessageRamOverflow] Expected OSCFG_MEMORY_BUDGET, got: {fdcanOverflowEx?.Message ?? "<no exception>"}");
        string firstLine = fdcanOverflowEx!.Message.Split('\n')[0];
        var totalMatch = Regex.Match(firstLine, @"\((\d+)W total:\s*(?<items>[^;]+);");
        Check(totalMatch.Success, $"[FdcanMessageRamOverflow] Expected '(...W total: ...;)' in diagnostic:\n{firstLine}");
        ulong reportedTotal = ulong.Parse(totalMatch.Groups[1].Value);
        ulong breakdownSum = 0UL;
        foreach (Match item in Regex.Matches(totalMatch.Groups["items"].Value, @"=(\d+)W"))
            breakdownSum += ulong.Parse(item.Groups[1].Value);
        Check(reportedTotal == breakdownSum,
            $"[FdcanMessageRamOverflow] Reported total ({reportedTotal}W) must equal breakdown sum ({breakdownSum}W) in:\n{firstLine}");
    }

    // === NEGATIVE 9a & 9b: InternalFlash overlapping base InternalFlash OR Firmware.Dtb ===
    ExpectInProcessError(
        new OverlayMatrixBaseBoard(),
        new DelegateOverlay("neg-iflash-base-overlap", _ =>
        [
            new InternalFlash("ov_flash_dup", h7.FLASH) { Region = FlashRegion.Range(0x08080000u, 128u * 1024u) }
        ]),
        "InternalFlash-BaseOverlap",
        "OSCFG_RESOURCE_CONFLICT");

    ExpectInProcessError(
        new OverlayMatrixBaseBoard(),
        new DelegateOverlay("neg-iflash-dtb-overlap", _ =>
        [
            new InternalFlash("ov_flash_dtb", h7.FLASH) { Region = FlashRegion.Range(0x080E0000u, 128u * 1024u) }
        ]),
        "InternalFlash-DtbOverlap",
        "OSCFG_RESOURCE_CONFLICT");

    // === NEGATIVE 10: Overlay USB function parented to base UsbDev (must stop after Step 4 with zero cascading OSCFG_CONFIG_MISSING!) ===
    InvalidDataException? usbBaseParentEx = null;
    try
    {
        _ = StandaloneDtbCompiler.CompileOverlayInProcess(
            new OverlayMatrixBaseBoard(includeUsb: true),
            new DelegateOverlay("neg-usb-base-parent", b =>
            [
                new UsbSerial("ov_cdc_bad") { Parent = b.Device<UsbDev>("usb0"), InterfaceName = "Bad Parent" }
            ]),
            policy);
    }
    catch (InvalidDataException ex)
    {
        usbBaseParentEx = ex;
    }
    Check(usbBaseParentEx is not null &&
          usbBaseParentEx.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal) &&
          !usbBaseParentEx.Message.Contains("OSCFG_CONFIG_MISSING", StringComparison.Ordinal) &&
          !usbBaseParentEx.Message.Contains("has not been compiled", StringComparison.Ordinal),
        $"[UsbFunction-BaseParent] Expected OSCFG_TOPOLOGY without cascading OSCFG_CONFIG_MISSING, got:\n{usbBaseParentEx?.Message ?? "<none>"}");

    // === NEGATIVE 11: Overlay FmcSdram / OspiFlash (IMemoryWindowContributor / InitLevel.SocCore) ===
    ExpectInProcessError(
        new OverlayMatrixBaseBoard(),
        new DelegateOverlay("neg-ospi-soccore", _ =>
        [
            new OspiFlash("ov_ospi", h7.OCTOSPI1)
            {
                Ncs = h7.PG6, Clk = h7.PB2,
                Data = [h7.PF8, h7.PF9, h7.PF7, h7.PF6],
                Profile = new QuadNorSpec(
                    Name: "TestNor64Mb", ExpectedJedecId: 0x00EF4020u,
                    TotalBytes: 64u * 1024u * 1024u, EraseSize: 4096u, BlockEraseSize: 65536u, PageSize: 256u,
                    QuadReadCmd: 0x6C, QuadReadDummy: 8, QuadProgCmd: 0x34, SectorEraseCmd: 0x21, BlockEraseCmd: 0xDC,
                    VolatileQeWrite: true, MaxHz: 104_000_000u)
            }
        ]),
        "OspiFlash-NoOverlay",
        "OSCFG_TOPOLOGY");

    // === NEGATIVE 12: Overlay Ltdc rejected by Stm32H7Chip.CompileOverlayDevices (single OSCFG_TOPOLOGY, zero contradictory OSCFG_CLOCK_CONFLICT!) ===
    foreach (var (baseLabel, baseBoard) in new (string, BoardDefinition)[]
    {
        ("OverlayMatrixBaseBoard", new OverlayMatrixBaseBoard()),
        ("NoPll3BaseBoard", new IrqOnlyOverlayBaseBoard()),
        ("Pll3LockedMismatchBaseBoard", new Pll3LockedMismatchBaseBoard())
    })
    {
        InvalidDataException? ltdcEx = null;
        try
        {
            _ = StandaloneDtbCompiler.CompileOverlayInProcess(
                baseBoard,
                new DelegateOverlay("neg-ltdc-overlay", _ =>
                [
                    new Ltdc("ov_lcd", h7.LTDC)
                    {
                        Pins = new LtdcPins
                        {
                            Pclk = h7.PG7, Hsync = h7.PC6, Vsync = h7.PA4, Den = h7.PF10,
                            Red = [h7.PC10, h7.PB0, h7.PA11, h7.PA12, h7.PB1, h7.PG6],
                            Green = [h7.PE5, h7.PE6, h7.PA6, h7.PG10, h7.PB10, h7.PB11],
                            Blue = [h7.PG11, h7.PG12, h7.PA3, h7.PB8, h7.PB9, h7.PD6]
                        },
                        Panel = new RgbPanel(
                            Name: "Demo", Width: 480, Height: 272,
                            Hsw: 4, Hbp: 43, Hfp: 8,
                            Vsh: 4, Vbp: 12, Vfp: 8,
                            PclkMinHz: 15_000_000, PclkTypHz: 20_000_000, PclkMaxHz: 25_000_000,
                            DefaultFormat: DisplayPixelFormat.Rgb565)
                    }
                ]),
                policy);
        }
        catch (InvalidDataException ex)
        {
            ltdcEx = ex;
        }
        Check(ltdcEx is not null &&
              ltdcEx.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal) &&
              ltdcEx.Message.Contains("LTDC", StringComparison.Ordinal) &&
              !ltdcEx.Message.Contains("OSCFG_CLOCK_CONFLICT", StringComparison.Ordinal),
            $"[Ltdc-RejectedInOverlay/{baseLabel}] Expected OSCFG_TOPOLOGY without contradictory OSCFG_CLOCK_CONFLICT, got:\n{ltdcEx?.Message ?? "<none>"}");
    }

    // === NEGATIVE 13: Alias.Required & Alias.Optional rejected (Alias.Bind-only) ===
    ExpectInProcessError(
        new OverlayMatrixBaseBoard(),
        new DelegateOverlay("neg-alias-required", _ => [Gpio.Led("ov_led", h7.PB0.ActiveHigh())],
            _ => [Alias.Required("bad_req", "ov_led")]),
        "AliasRequired-Rejected",
        "OSCFG_TOPOLOGY",
        "Alias.Bind");

    ExpectInProcessError(
        new OverlayMatrixBaseBoard(),
        new DelegateOverlay("neg-alias-optional", _ => [Gpio.Led("ov_led", h7.PB0.ActiveHigh())],
            _ => [Alias.Optional("bad_opt", "ov_led")]),
        "AliasOptional-Rejected",
        "OSCFG_TOPOLOGY",
        "Alias.Bind");

    // === NEGATIVE 14a/b/c/d/e/f + BindSelf positive: Alias collisions, base target, wrong family, SupportsAlias=false ===
    ExpectInProcessError(
        new OverlayMatrixBaseBoard(),
        new DelegateOverlay("neg-alias-bound-base", _ => [Gpio.Led("ov_led", h7.PB0.ActiveHigh())],
            _ => [Alias.Bind("debug", "ov_led")]),
        "Alias-CollidesBoundBase",
        "OSCFG_TOPOLOGY");

    ExpectInProcessError(
        new OverlayMatrixBaseBoard(),
        new DelegateOverlay("neg-alias-target-base", _ => [Gpio.Led("ov_led", h7.PB0.ActiveHigh())],
            _ => [Alias.Bind("new_alias", "uart0")]),
        "Alias-TargetsBaseDevice",
        "OSCFG_TOPOLOGY");

    ExpectInProcessError(
        new OverlayMatrixBaseBoard(),
        new DelegateOverlay("neg-alias-wrong-family", _ => [Gpio.Led("ov_led", h7.PB0.ActiveHigh())],
            _ => [Alias.Bind("storage", "ov_led")]), // "storage" OptionalAlias requires MtdFamily!
        "Alias-WrongFamily",
        "OSCFG_CONFIG_MISSING",
        "expected family 'mtd'");

    ExpectInProcessError(
        new OverlayMatrixBaseBoard(),
        new DelegateOverlay("neg-alias-unsupported", _ => [new CustomNoneAliasNode("ov_noalias", "test,expected-compat", supportsAlias: false)],
            _ => [Alias.Bind("noalias_bind", "ov_noalias")]),
        "Alias-SupportsAliasFalse",
        "OSCFG_ALIAS");

    ExpectInProcessError(
        new OverlayMatrixBaseBoard(),
        new DelegateOverlay("neg-alias-collides-base-dev", _ => [Gpio.Led("ov_led", h7.PB0.ActiveHigh())],
            _ => [Alias.Bind("uart0", "ov_led")]),
        "Alias-CollidesBaseDeviceName",
        "OSCFG_CONFLICT",
        "base device name");

    ExpectInProcessError(
        new OverlayMatrixBaseBoard(),
        new DelegateOverlay("neg-alias-collides-peer-dev",
            _ => [Gpio.Led("ov_led1", h7.PB0.ActiveHigh()), Gpio.Led("ov_led2", h7.PB1.ActiveHigh())],
            _ => [Alias.Bind("ov_led2", "ov_led1")]),
        "Alias-CollidesPeerOverlayDeviceName",
        "OSCFG_CONFLICT",
        "another overlay device name");

    {
        byte[] selfAliasDtb = StandaloneDtbCompiler.CompileOverlayInProcess(
            new OverlayMatrixBaseBoard(),
            new DelegateOverlay("pos-alias-bind-self", _ => [Gpio.Led("ov_led", h7.PB0.ActiveHigh())],
                _ => [.. Alias.BindSelf("ov_led")]),
            policy);
        using var doc = JsonDocument.Parse(FdtDecoder.DecodeToJson(selfAliasDtb));
        var aliases = doc.RootElement.GetProperty("root").GetProperty("nodes").GetProperty("aliases").GetProperty("properties");
        Check(aliases.GetProperty("ov_led").GetProperty("value").GetString() == "ov_led",
            "Alias.BindSelf (aname == target) must be accepted and emitted in /aliases.");
    }

    // === NEGATIVE 14g/h/i/j + POSITIVE BindSelf("storage") on MtdFamily device ===
    ExpectInProcessError(
        new OverlayMatrixBaseBoard(),
        new DelegateOverlay("neg-dev-collides-bound-alias", _ => [Gpio.Led("debug", h7.PB0.ActiveHigh())]),
        "OverlayDevice-CollidesBoundBaseAlias",
        "OSCFG_CONFLICT",
        "already-bound base board alias");

    ExpectInProcessError(
        new OverlayMatrixBaseBoard(),
        new DelegateOverlay("neg-dev-collides-opt-alias", _ =>
        [
            new InternalFlash("storage", h7.FLASH) { Region = FlashRegion.Range(0x080A0000u, 128u * 1024u) }
        ]),
        "OverlayDevice-CollidesUnboundOptionalAlias",
        "OSCFG_CONFLICT",
        "BindSelf");

    {
        byte[] storageSelfDtb = StandaloneDtbCompiler.CompileOverlayInProcess(
            new OverlayMatrixBaseBoard(),
            new DelegateOverlay(
                "pos-storage-bind-self",
                _ => [new InternalFlash("storage", h7.FLASH) { Region = FlashRegion.Range(0x080A0000u, 128u * 1024u) }],
                _ => [.. Alias.BindSelf("storage")]),
            policy);
        using var doc = JsonDocument.Parse(FdtDecoder.DecodeToJson(storageSelfDtb));
        var aliases = doc.RootElement.GetProperty("root").GetProperty("nodes").GetProperty("aliases").GetProperty("properties");
        Check(aliases.GetProperty("storage").GetProperty("value").GetString() == "storage",
            "Alias.BindSelf(\"storage\") on MtdFamily device named \"storage\" must succeed and emit /aliases/storage.");
    }

    // === NEGATIVE 14k/14l: Failing Alias.BindSelf("storage") must emit ONLY root-cause error (ZERO contradictory OSCFG_CONFLICT!) ===
    foreach (var (modeLabel, modePolicy) in new (string, IDtbCompilePolicy?)[] { ("NuttX", policy), ("Neutral", null) })
    {
        // Family mismatch on Alias.BindSelf("storage"): Gpio != Mtd -> ONLY OSCFG_CONFIG_MISSING, NEVER OSCFG_CONFLICT / "BindSelf"!
        InvalidDataException? famEx = null;
        try
        {
            _ = StandaloneDtbCompiler.CompileOverlayInProcess(
                modePolicy is null
                    ? new NeutralBindSelfBaseBoard()
                    : new OverlayMatrixBaseBoard(),
                new DelegateOverlay(
                    "neg-bindself-wrong-family",
                    _ => modePolicy is null
                        ? [new NeutralStorageNode("storage", new StorageRequest("st0", 64u, 4u, "MAIN_RAM"))]
                        : [Gpio.Led("storage", h7.PB0.ActiveHigh())],
                    _ => [.. Alias.BindSelf("storage")]),
                modePolicy);
        }
        catch (InvalidDataException ex)
        {
            famEx = ex;
        }
        Check(famEx is not null &&
              famEx.Message.Contains("OSCFG_CONFIG_MISSING", StringComparison.Ordinal) &&
              !famEx.Message.Contains("OSCFG_CONFLICT", StringComparison.Ordinal) &&
              !famEx.Message.Contains("BindSelf", StringComparison.Ordinal),
            $"[{modeLabel}:BindSelf-WrongFamily] Expected ONLY OSCFG_CONFIG_MISSING without contradictory OSCFG_CONFLICT, got:\n{famEx?.Message ?? "<no exception>"}");

        // SupportsAlias == false on Alias.BindSelf("storage") -> ONLY 1 OSCFG_ALIAS, NEVER OSCFG_CONFLICT / "BindSelf"!
        InvalidDataException? noAliasEx = null;
        try
        {
            _ = StandaloneDtbCompiler.CompileOverlayInProcess(
                modePolicy is null
                    ? new NeutralBindSelfBaseBoard()
                    : new OverlayMatrixBaseBoard(),
                new DelegateOverlay(
                    "neg-bindself-noalias",
                    _ => [new CustomNoneAliasNode("storage", "test,expected-compat", supportsAlias: false)],
                    _ => [.. Alias.BindSelf("storage")]),
                modePolicy);
        }
        catch (InvalidDataException ex)
        {
            noAliasEx = ex;
        }
        int aliasErrCount = noAliasEx?.Message.Split("OSCFG_ALIAS", StringSplitOptions.None).Length - 1 ?? 0;
        Check(noAliasEx is not null &&
              aliasErrCount == 1 &&
              noAliasEx.Message.Contains("SupportsAlias=false", StringComparison.Ordinal) &&
              !noAliasEx.Message.Contains("OSCFG_CONFLICT", StringComparison.Ordinal) &&
              !noAliasEx.Message.Contains("BindSelf", StringComparison.Ordinal),
            $"[{modeLabel}:BindSelf-SupportsAliasFalse] Expected exactly 1 OSCFG_ALIAS and ZERO contradictory OSCFG_CONFLICT, got (count={aliasErrCount}):\n{noAliasEx?.Message ?? "<no exception>"}");
    }

    // === NEGATIVE 14m: Null / undeclared CRefStorage on overlay under --host nuttx emits EXACTLY 1 OSCFG_TOPOLOGY (no duplicate) ===
    foreach (var (caseLabel, req, expectedSubstr) in new (string, StorageRequest?, string)[]
    {
        ("NuttXOverlay-NullCRefStorage", null, "null StorageRequest"),
        ("NuttXOverlay-UndeclaredCRefStorage", new StorageRequest("orphan_st", 64u, 32u), "undeclared storage")
    })
    {
        InvalidDataException? stEx = null;
        try
        {
            _ = StandaloneDtbCompiler.CompileOverlayInProcess(
                new OverlayMatrixBaseBoard(),
                new DelegateOverlay($"neg-{caseLabel.ToLowerInvariant()}", _ =>
                    [new NuttXOverlayStorageProbeNode("ov_st_bad", req!, declareInStorage: false)]),
                policy);
        }
        catch (InvalidDataException ex)
        {
            stEx = ex;
        }
        int topoCount = stEx?.Message.Split("OSCFG_TOPOLOGY", StringSplitOptions.None).Length - 1 ?? 0;
        Check(stEx is not null &&
              topoCount == 1 &&
              stEx.Message.Contains(expectedSubstr, StringComparison.OrdinalIgnoreCase),
            $"[{caseLabel}] Expected exactly 1 OSCFG_TOPOLOGY ({expectedSubstr}), got count={topoCount}:\n{stEx?.Message ?? "<no exception>"}");
    }

    ExpectInProcessError(
        new OverlayMatrixBaseBoard(extraBaseAlias: "foo-bar"),
        new DelegateOverlay("neg-snake-base-vs-overlay", _ => [Gpio.Led("ov_led", h7.PB0.ActiveHigh())],
            _ => [Alias.Bind("foo_bar", "ov_led")]),
        "SnakeAlias-BaseVsOverlay",
        "OSCFG_TOPOLOGY",
        "g_os_alias_foo_bar");

    ExpectInProcessError(
        new OverlayMatrixBaseBoard(),
        new DelegateOverlay(
            "neg-snake-peer-overlay",
            _ => [Gpio.Led("ov_led1", h7.PB0.ActiveHigh()), Gpio.Led("ov_led2", h7.PB1.ActiveHigh())],
            _ => [Alias.Bind("a-b", "ov_led1"), Alias.Bind("a_b", "ov_led2")]),
        "SnakeAlias-PeerOverlay",
        "OSCFG_TOPOLOGY",
        "g_os_alias_a_b");

    // === NEGATIVE 15: Missing driver (not in base IncludedDrivers / AlsoSupport) ===
    ExpectPublishedH723Error(
        "neg_missing_driver",
        """
        using System.Collections.Generic;
        using CSConfig.Hardware;
        using ST.STM32.STM32H7;
        using ST.STM32.STM32H7.Host;
        using ST.STM32.STM32H7.STM32H723;
        public sealed class MissingDriverOv : OverlayDefinition
        {
            public override IEnumerable<IDeviceNode> GetDevices(BoardDefinition b)
            {
                var h7 = (PartSelection)b.Chip;
                return [new InternalFlash("unbuilt_flash", h7.FLASH) { Region = FlashRegion.Range(0x080A0000u, 128u * 1024u) }];
            }
        }
        """,
        "OSCFG_CONFIG_MISSING");

    // === NEGATIVE 16: DMA device in overlay when base firmware has !RequiresDma ===
    ExpectInProcessError(
        new IrqOnlyOverlayBaseBoard(),
        new DelegateOverlay("neg-dma-on-nodma-base", _ =>
        [
            new Uart("uart_dma", h7.USART2)
            {
                Tx = h7.PD5, Rx = h7.PA3,
                RxIo = Io.Dma(h7.DMA1.Stream0), TxIo = Io.Dma(h7.DMA1.Stream1)
            }
        ]),
        "DmaOnNoDmaBase",
        "OSCFG_CONFIG_MISSING",
        "OS_DMA");

    // === NEGATIVE 17: Schema mismatch on overlay device ===
    ExpectInProcessError(
        new OverlayMatrixBaseBoard(),
        new DelegateOverlay("neg-schema-mismatch", _ => [new BadSchemaOverlayNode("bad_schema")]),
        "SchemaMismatch",
        "OSCFG_CONFIG_MISSING",
        "unexpected_field");

    // === NEGATIVE 18: Empty overlay (0 devices) ===
    ExpectInProcessError(
        new OverlayMatrixBaseBoard(),
        new DelegateOverlay("neg-empty", _ => []),
        "EmptyOverlay",
        "OSCFG_TOPOLOGY");

    // === NEGATIVE 19: Re-declaring an existing base device name ===
    ExpectInProcessError(
        new OverlayMatrixBaseBoard(),
        new DelegateOverlay("neg-redeclare-base", _ => [Gpio.Led("uart0", h7.PB0.ActiveHigh())]),
        "RedeclareBaseDeviceName",
        "OSCFG_TOPOLOGY");

    // === NEGATIVE 20: Combined base + overlay I2c bus MaxSessions overflow (via combined ValidateBoard) ===
    ExpectInProcessError(
        new OverlayMatrixBaseBoard(i2cMaxSessions: 1),
        new DelegateOverlay("neg-i2c-max-sessions", b =>
        {
            var i2c = b.Device<I2c>("i2c3");
            return
            [
                new FakeI2cSlaveNode("ee1", 0x50) { Parent = i2c },
                new FakeI2cSlaveNode("ee2", 0x51) { Parent = i2c }
            ];
        }),
        "CombinedI2cMaxSessions",
        "OSCFG_CONFIG_MISSING");

    // === NEGATIVE 21: Base-vs-overlay conflicting CIdent numeric macro value ===
    {
        // Positive control: matching CIdent numeric value (0x11) succeeds.
        byte[] okMacroDtb = StandaloneDtbCompiler.CompileOverlayInProcess(
            new CIdentMacroBaseBoard(),
            new DelegateOverlay("cident-match-ok", _ => [new MacroIdentNode("ov_macro_ok", 0x11UL)]),
            policy);
        Check(okMacroDtb.Length > 0, "Matching base-vs-overlay CIdent numeric macro must compile.");

        // Negative: contradicting CIdent numeric value (0x22 vs base 0x11) must be rejected.
        ExpectInProcessError(
            new CIdentMacroBaseBoard(),
            new DelegateOverlay("neg-cident-conflict", _ => [new MacroIdentNode("ov_macro_conflict", 0x22UL)]),
            "BaseVsOverlayCIdentConflict",
            "OSCFG_CONFIG_MISSING",
            "TEST_SHARED_MACRO");
    }

    // === NEGATIVE 22: IRQ-mode UsbDev overlay & CanBusNodeBase RxRingMemoryDomain domain validation ===
    {
        foreach (var (domain, label, expectedSubstr) in new (string, string, string)[]
        {
            ("FLASH", "UsbDev-Irq-ReadOnlyDomain", "not read-write"),
            ("NONEXISTENT", "UsbDev-Irq-UnknownDomain", "was not found")
        })
        {
            InvalidDataException? caught = null;
            try
            {
                _ = StandaloneDtbCompiler.CompileOverlayInProcess(
                    new OverlayMatrixBaseBoard(includeUsb: false),
                    new DelegateOverlay($"neg-usb-irq-{domain.ToLowerInvariant()}", _ =>
                    [
                        new UsbDev("usb_irq_bad", h7.USB1_OTG_HS)
                        {
                            Phy = UsbPhy.EmbeddedFs(dm: h7.PA11, dp: h7.PA12), // defaults to TransportMode.Irq
                            BufferMemoryDomain = domain,
                            Identity = new(0x1209, 0x7231, 0x0100, "ICS", "IRQ Bad Domain", "OV-IRQ"),
                            Functions = [new UsbSerial("ov_cdc_bad") { InterfaceName = "Bad VCOM" }]
                        }
                    ]),
                    policy);
            }
            catch (InvalidDataException ex)
            {
                caught = ex;
            }
            Check(caught is not null &&
                  caught.Message.Contains("OSCFG_DMA_DOMAIN", StringComparison.Ordinal) &&
                  caught.Message.Contains(expectedSubstr, StringComparison.OrdinalIgnoreCase),
                $"[{label}] Expected OSCFG_DMA_DOMAIN ({expectedSubstr}), got: {caught?.Message ?? "<no exception>"}");
            int domainErrCount = caught!.Message.Split("OSCFG_DMA_DOMAIN", StringSplitOptions.None).Length - 1;
            Check(domainErrCount == 1,
                $"[{label}] Expected exactly 1 deduplicated OSCFG_DMA_DOMAIN error, got {domainErrCount}:\n{caught.Message}");
        }

        foreach (var (domain, label, expectedSubstr) in new (string, string, string)[]
        {
            ("FLASH", "Can-ReadOnlyDomain", "not read-write"),
            ("NONEXISTENT", "Can-UnknownDomain", "was not found")
        })
        {
            InvalidDataException? caught = null;
            try
            {
                _ = StandaloneDtbCompiler.CompileOverlayInProcess(
                    new OverlayMatrixBaseBoard(),
                    new DelegateOverlay($"neg-can-dom-{domain.ToLowerInvariant()}", _ =>
                    [
                        new DomainCanProbeNode("can_bad_dom", domain)
                    ]),
                    policy);
            }
            catch (InvalidDataException ex)
            {
                caught = ex;
            }
            Check(caught is not null &&
                  caught.Message.Contains("OSCFG_DMA_DOMAIN", StringComparison.Ordinal) &&
                  caught.Message.Contains(expectedSubstr, StringComparison.OrdinalIgnoreCase),
                $"[{label}] Expected OSCFG_DMA_DOMAIN ({expectedSubstr}), got: {caught?.Message ?? "<no exception>"}");
            int domainErrCount = caught!.Message.Split("OSCFG_DMA_DOMAIN", StringSplitOptions.None).Length - 1;
            Check(domainErrCount == 1,
                $"[{label}] Expected exactly 1 deduplicated OSCFG_DMA_DOMAIN error across RX ring + std/ext filter shadows, got {domainErrCount}:\n{caught.Message}");
        }

        // Neutral & NuttX overlay null CRefNode / CRefProvider / null CValue / null ResourceUse.Provider.Symbol must emit structured errors (never NRE / ArgumentNullException).
        foreach (var (modeLabel, modePolicy) in new (string, IDtbCompilePolicy?)[] { ("Neutral", null), ("NuttX", policy) })
        {
            var baseB = modePolicy is null ? (BoardDefinition)new NeutralBindSelfBaseBoard() : new OverlayMatrixBaseBoard();
            foreach (var (caseLabel, node, expectedCat) in new (string, IDeviceNode, string)[]
            {
                ("NullCRefNode", new MalformedCValueNode("ov_null_rn", hwConfig: new CStruct(LevelGraphNode.HwType, [new CField("ref_dev", new CRefNode(null!))])), "OSCFG_TOPOLOGY"),
                ("NullCRefProvider", new MalformedCValueNode("ov_null_rp", hwConfig: new CStruct(LevelGraphNode.HwType, [new CField("ref_dev", new CRefProvider(null!))])), "OSCFG_TOPOLOGY"),
                ("NullFieldValue", new MalformedCValueNode("ov_null_fv", hwConfig: new CStruct(LevelGraphNode.HwType, [new CField("ref_dev", null!)])), "OSCFG_CONFIG_MISSING"),
                ("NullResProvSymbol", new MalformedCValueNode("ov_null_rps", resources: [new ResourceUse(new FakeProviderNode(null!, ResourceKind.Clock), CNull.Value, [])]), "OSCFG_TOPOLOGY")
            })
            {
                InvalidDataException? caught = null;
                try
                {
                    _ = StandaloneDtbCompiler.CompileOverlayInProcess(
                        baseB,
                        new DelegateOverlay($"neg-{modeLabel}-{caseLabel}", _ => [node]),
                        modePolicy);
                }
                catch (InvalidDataException ex)
                {
                    caught = ex;
                }
                Check(caught is not null && caught.Message.Contains(expectedCat, StringComparison.Ordinal),
                    $"[{modeLabel}/{caseLabel}] Expected structured InvalidDataException ({expectedCat}), got: {caught?.Message ?? "<no exception>"}");
            }
        }

        // Exact single-diagnostic ownership across --host none & --host nuttx (boards & overlays) for:
        //   - unknown non-null CRefNode(orphan) & CRefNode(null!) (EXACTLY 1 OSCFG_TOPOLOGY, zero duplicate!)
        //   - CRefProvider(null!) & unknown CRefProvider (EXACTLY 1 OSCFG_TOPOLOGY)
        //   - CStr(null!), CStr("a\0b"), CStr("\uD800"), CIdent(null!), CInt out-of-range,
        //     CStruct(type, null!), CStruct(type, [null!]), CStruct(null!, []), CStruct dup field,
        //     CArray(elem, null!), CArray(null!, []), CArray(nonScalar, []) (EXACTLY 1 OSCFG_CONFIG_MISSING)
        {
            static string[] SplitDiagnosticLines(string msg) =>
                msg.Split(["\r\n", "\n"], StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries);

            var orphanNode = new OverlayCValueProbeNode("orphan_dev", OverlayCValueProbeNode.MakeValidConfig());
            var nonScalarElem = new CType("struct ov_non_scalar", "<arch/chip/stm32h7_gpio.h>");
            var unknownProv = new FakeProviderNode("unknown_cval_prov", ResourceKind.Clock);

            var singleDiagCases = new (string Label, Func<IDeviceNode> MakeNode, string ExpectedCat)[]
            {
                ("UnknownNonNullCRefNode", () => new OverlayCValueProbeNode("ov_unk_rn", OverlayCValueProbeNode.MakeValidConfig(refNode: new CRefNode(orphanNode))), "OSCFG_TOPOLOGY"),
                ("NullCRefNode", () => new OverlayCValueProbeNode("ov_null_rn1", OverlayCValueProbeNode.MakeValidConfig(refNode: new CRefNode(null!))), "OSCFG_TOPOLOGY"),
                ("NullCRefProvider", () => new OverlayProvProbeNode("ov_null_rp1", new CRefProvider(null!)), "OSCFG_TOPOLOGY"),
                ("UnknownCRefProvider", () => new OverlayProvProbeNode("ov_unk_rp1", new CRefProvider(unknownProv)), "OSCFG_TOPOLOGY"),
                ("CStr(null)", () => new OverlayCValueProbeNode("ov_str_null", OverlayCValueProbeNode.MakeValidConfig(strField: new CStr(null!))), "OSCFG_CONFIG_MISSING"),
                ("CStr(NUL)", () => new OverlayCValueProbeNode("ov_str_nul", OverlayCValueProbeNode.MakeValidConfig(strField: new CStr("a\0b"))), "OSCFG_CONFIG_MISSING"),
                ("CStr(LoneSurrogate)", () => new OverlayCValueProbeNode("ov_str_surr", OverlayCValueProbeNode.MakeValidConfig(strField: new CStr("\uD800"))), "OSCFG_CONFIG_MISSING"),
                ("CIdent(null)", () => new OverlayCValueProbeNode("ov_id_null", OverlayCValueProbeNode.MakeValidConfig(identField: new CIdent(null!))), "OSCFG_CONFIG_MISSING"),
                ("CInt(U8Overflow)", () => new OverlayCValueProbeNode("ov_int_ovf", OverlayCValueProbeNode.MakeValidConfig(u8Field: new CInt(300UL, CIntKind.U8))), "OSCFG_CONFIG_MISSING"),
                ("CStruct(nullFields)", () => new OverlayCValueProbeNode("ov_st_nfields", new CStruct(OverlayCValueProbeNode.HwType, null!)), "OSCFG_CONFIG_MISSING"),
                ("CStruct(nullFieldEntry)", () => new OverlayCValueProbeNode("ov_st_nentry", new CStruct(OverlayCValueProbeNode.HwType, [null!])), "OSCFG_CONFIG_MISSING"),
                ("CStruct(nullType)", () => new OverlayCValueProbeNode("ov_st_ntype", new CStruct(null!, [])), "OSCFG_CONFIG_MISSING"),
                ("CStruct(dupField)", () => new OverlayCValueProbeNode("ov_st_dup", new CStruct(OverlayCValueProbeNode.HwType, [new CField("dup", new CInt(1u)), new CField("dup", new CInt(2u))])), "OSCFG_CONFIG_MISSING"),
                ("CArray(nullItems)", () => new OverlayCValueProbeNode("ov_arr_nitems", OverlayCValueProbeNode.MakeValidConfig(arrField: new CArray(OverlayCValueProbeNode.ScalarElemType, null!))), "OSCFG_CONFIG_MISSING"),
                ("CArray(nullElement)", () => new OverlayCValueProbeNode("ov_arr_nelem", OverlayCValueProbeNode.MakeValidConfig(arrField: new CArray(null!, []))), "OSCFG_CONFIG_MISSING"),
                ("CArray(emptyNonScalar)", () => new OverlayCValueProbeNode("ov_arr_empty", OverlayCValueProbeNode.MakeValidConfig(arrField: new CArray(nonScalarElem, []))), "OSCFG_CONFIG_MISSING"),
            };

            // Positive baseline control: valid OverlayCValueProbeNode succeeds in both --host none and --host nuttx overlays!
            foreach (var (modeLabel, modePolicy) in new (string, IDtbCompilePolicy?)[] { ("Neutral", null), ("NuttX", policy) })
            {
                var baseB = modePolicy is null ? (BoardDefinition)new NeutralBindSelfBaseBoard() : new OverlayMatrixBaseBoard();
                byte[] okBytes = StandaloneDtbCompiler.CompileOverlayInProcess(
                    baseB,
                    new DelegateOverlay($"pos-cval-{modeLabel}", _ => [new OverlayCValueProbeNode("ov_cval_ok", OverlayCValueProbeNode.MakeValidConfig())]),
                    modePolicy);
                Check(okBytes.Length > 40, $"[{modeLabel}] Valid OverlayCValueProbeNode control must compile cleanly.");
            }

            foreach (var (caseLabel, makeNode, expectedCat) in singleDiagCases)
            {
                // (a) --host none & --host nuttx runtime overlays -> EXACTLY 1 structured diagnostic line!
                foreach (var (modeLabel, modePolicy) in new (string, IDtbCompilePolicy?)[] { ("NeutralOverlay", null), ("NuttXOverlay", policy) })
                {
                    var baseB = modePolicy is null ? (BoardDefinition)new NeutralBindSelfBaseBoard() : new OverlayMatrixBaseBoard();
                    InvalidDataException? caught = null;
                    try
                    {
                        _ = StandaloneDtbCompiler.CompileOverlayInProcess(
                            baseB,
                            new DelegateOverlay($"sdiag-{modeLabel}-{caseLabel}", _ => [makeNode()]),
                            modePolicy);
                    }
                    catch (InvalidDataException ex)
                    {
                        caught = ex;
                    }
                    Check(caught is not null, $"[{modeLabel}/{caseLabel}] Expected InvalidDataException ({expectedCat}), but compile succeeded.");
                    string[] lines = SplitDiagnosticLines(caught!.Message);
                    Check(lines.Length == 1 && lines[0].Contains(expectedCat, StringComparison.Ordinal),
                        $"[{modeLabel}/{caseLabel}] Expected EXACTLY 1 {expectedCat} diagnostic, got {lines.Length}:\n{caught.Message}");
                }

                // (b) --host none early-boot BoardPlatform.ValidateInto -> EXACTLY 1 structured error!
                {
                    var neutralBoard = new NeutralStorageBoard([makeNode()]);
                    var bCtx = new ValidationContext();
                    var bp = BoardPlatform.TryCreate(neutralBoard, isDerived: false, "cval_early_board.cs", null, bCtx)
                        ?? throw new InvalidOperationException($"[NeutralBoard/{caseLabel}] TryCreate unexpectedly returned null.");
                    bp.ValidateInto(bCtx);
                    Check(bCtx.Errors.Count == 1 && bCtx.Errors[0].Category == expectedCat,
                        $"[NeutralBoard/{caseLabel}] Expected EXACTLY 1 {expectedCat} error, got {bCtx.Errors.Count}: {string.Join("; ", bCtx.Errors.Select(e => e.Format()))}");
                }

                // (c) --host nuttx early-boot HardwareProfile.From -> EXACTLY 1 structured diagnostic line!
                {
                    var nuttxBoard = new NuttXCValueMainBoard(makeNode());
                    InvalidDataException? caught = null;
                    try
                    {
                        _ = HardwareProfile.From(nuttxBoard, mainSourceFile: "cval_nuttx_main.cs");
                    }
                    catch (InvalidDataException ex)
                    {
                        caught = ex;
                    }
                    Check(caught is not null, $"[NuttXBoard/{caseLabel}] Expected InvalidDataException ({expectedCat}), but HardwareProfile.From succeeded.");
                    string[] lines = SplitDiagnosticLines(caught!.Message);
                    Check(lines.Length == 1 && lines[0].Contains(expectedCat, StringComparison.Ordinal),
                        $"[NuttXBoard/{caseLabel}] Expected EXACTLY 1 {expectedCat} diagnostic, got {lines.Length}:\n{caught.Message}");
                }
            }

            // (d) Clock.Config malformed CValue validation in BOTH BoardPlatform.ValidateInto (--host none)
            //     and HardwareProfile.From (--host nuttx) -> EXACTLY 1 OSCFG_CONFIG_MISSING (zero duplicates!).
            var clkStructType = new CType("struct bad_clk_cfg", "<bad_clk.h>");
            foreach (var (caseLabel, badClockVal) in new (string, CValue)[]
            {
                ("Clock.CStr(null)", new CStr(null!)),
                ("Clock.CIdent(null)", new CIdent(null!)),
                ("Clock.CInt(U8Overflow)", new CInt(300UL, CIntKind.U8)),
                ("Clock.CStruct(nullFields)", new CStruct(clkStructType, null!)),
            })
            {
                var badClkBoard = new MalformedClockConfigBoard(badClockVal);
                var nCtx = new ValidationContext();
                var nBp = BoardPlatform.TryCreate(badClkBoard, isDerived: false, "bad_clk.cs", null, nCtx)
                    ?? throw new InvalidOperationException($"[Neutral/{caseLabel}] TryCreate returned null.");
                nBp.ValidateInto(nCtx);
                Check(nCtx.Errors.Count == 1 && nCtx.Errors[0].Category == "OSCFG_CONFIG_MISSING",
                    $"[Neutral/{caseLabel}] Expected EXACTLY 1 OSCFG_CONFIG_MISSING, got {nCtx.Errors.Count}: {string.Join("; ", nCtx.Errors.Select(e => e.Format()))}");

                InvalidDataException? nxCaught = null;
                try
                {
                    _ = HardwareProfile.From(new MalformedClockConfigBoard(badClockVal), mainSourceFile: "bad_clk_nx.cs");
                }
                catch (InvalidDataException ex)
                {
                    nxCaught = ex;
                }
                Check(nxCaught is not null, $"[NuttX/{caseLabel}] Expected InvalidDataException (OSCFG_CONFIG_MISSING).");
                string[] nxLines = SplitDiagnosticLines(nxCaught!.Message);
                Check(nxLines.Length == 1 && nxLines[0].Contains("OSCFG_CONFIG_MISSING", StringComparison.Ordinal),
                    $"[NuttX/{caseLabel}] Expected EXACTLY 1 OSCFG_CONFIG_MISSING diagnostic, got {nxLines.Length}:\n{nxCaught.Message}");
            }
        }
    }

    // === NEGATIVE 23: Neutral (--host none / policy: null) CRefStorage validation on early-boot boards, overlays & PlatformDtbWriter ===
    {
        // Positive control: valid CRefStorage succeeds in both neutral board and neutral overlay.
        {
            var validBoard = new NeutralStorageBoard([new NeutralStorageNode("base_ok", new StorageRequest("ok_base", 64u, 4u, "MAIN_RAM"))]);
            var bpCtx = new ValidationContext();
            var bp = BoardPlatform.TryCreate(validBoard, isDerived: false, "neutral_storage.cs", null, bpCtx)
                ?? throw new InvalidOperationException("Failed to create NeutralStorageBoard.");
            bp.ValidateInto(bpCtx);
            bpCtx.ThrowIfErrors();
            byte[] validBaseDtb = PlatformDtbWriter.Write(bp);
            Check(validBaseDtb.Length > 0, "Valid neutral CRefStorage board must serialize cleanly.");

            byte[] validOvDtb = StandaloneDtbCompiler.CompileOverlayInProcess(
                validBoard,
                new DelegateOverlay("neutral-storage-ok", _ => [new NeutralStorageNode("ov_ok", new StorageRequest("ok_ov", 64u, 4u, "MAIN_RAM"))]),
                policy: null);
            Check(validOvDtb.Length > 0, "Valid neutral CRefStorage overlay must serialize cleanly.");
        }

        var malformedCases = new (string Label, StorageRequest Req, bool DeclareInStorage, string ExpectedCategory)[]
        {
            ("EmptyName", new StorageRequest("", 64u, 4u), true, "OSCFG_CONFIG_MISSING"),
            ("WhitespaceName", new StorageRequest("   ", 64u, 4u), true, "OSCFG_CONFIG_MISSING"),
            ("NameTab", new StorageRequest("rx\tring", 64u, 4u), true, "OSCFG_CONFIG_MISSING"),
            ("NameLf", new StorageRequest("rx\nring", 64u, 4u), true, "OSCFG_CONFIG_MISSING"),
            ("NameCr", new StorageRequest("rx\rring", 64u, 4u), true, "OSCFG_CONFIG_MISSING"),
            ("NameDel", new StorageRequest("rx\u007Fring", 64u, 4u), true, "OSCFG_CONFIG_MISSING"),
            ("DomainTab", new StorageRequest("ok_buf", 64u, 4u, "\tMAIN_RAM"), true, "OSCFG_CONFIG_MISSING"),
            ("DomainBareTab", new StorageRequest("ok_buf", 64u, 4u, "\t"), true, "OSCFG_CONFIG_MISSING"),
            ("DomainLf", new StorageRequest("ok_buf", 64u, 4u, "MAIN\nRAM"), true, "OSCFG_CONFIG_MISSING"),
            ("DomainCr", new StorageRequest("ok_buf", 64u, 4u, "MAIN\rRAM"), true, "OSCFG_CONFIG_MISSING"),
            ("DomainDel", new StorageRequest("ok_buf", 64u, 4u, "MAIN_RAM\u007F"), true, "OSCFG_CONFIG_MISSING"),
            ("ZeroBytes", new StorageRequest("zero_buf", 0u, 4u), true, "OSCFG_CONFIG_MISSING"),
            ("NonPow2Align", new StorageRequest("bad_align", 64u, 3u), true, "OSCFG_DMA_DOMAIN"),
            ("UnknownDomain", new StorageRequest("unk_dom", 64u, 4u, "NO_SUCH_RAM"), true, "OSCFG_DMA_DOMAIN"),
            ("ReadOnlyDomain", new StorageRequest("ro_dom", 64u, 4u, "ROM_RO"), true, "OSCFG_DMA_DOMAIN"),
            ("UndeclaredStorage", new StorageRequest("orphan_buf", 64u, 4u, "MAIN_RAM"), false, "OSCFG_TOPOLOGY"),
        };

        var cleanNeutralBase = new NeutralStorageBoard([new NeutralStorageNode("base_ok", new StorageRequest("ok_base", 64u, 4u, "MAIN_RAM"))]);

        foreach (var (label, req, declareInStorage, expectedCat) in malformedCases)
        {
            // (a) Neutral early-boot board via BoardPlatform.ValidateInto
            var badBoard = new NeutralStorageBoard([new NeutralStorageNode("bad_dev", req, declareInStorage)]);
            var bCtx = new ValidationContext();
            var bp = BoardPlatform.TryCreate(badBoard, isDerived: false, "neutral_bad.cs", null, bCtx)
                ?? throw new InvalidOperationException($"[Board:{label}] TryCreate unexpectedly returned null.");
            bp.ValidateInto(bCtx);
            Check(bCtx.Errors.Any(e => e.Category == expectedCat),
                $"[NeutralBoard:{label}] Expected {expectedCat}, got: {string.Join("; ", bCtx.Errors.Select(e => e.Format()))}");

            // (b) Neutral runtime overlay via StandaloneDtbCompiler.CompileOverlayInProcess(..., policy: null)
            InvalidDataException? ovEx = null;
            try
            {
                _ = StandaloneDtbCompiler.CompileOverlayInProcess(
                    cleanNeutralBase,
                    new DelegateOverlay($"neutral-bad-{label.ToLowerInvariant()}", _ => [new NeutralStorageNode("ov_bad", req, declareInStorage)]),
                    policy: null);
            }
            catch (InvalidDataException ex)
            {
                ovEx = ex;
            }
            Check(ovEx is not null && ovEx.Message.Contains(expectedCat, StringComparison.Ordinal),
                $"[NeutralOverlay:{label}] Expected {expectedCat}, got: {ovEx?.Message ?? "<no exception>"}");
        }

        // (c) Direct PlatformDtbWriter.Write defensive CRefStorage serialization guards
        foreach (var (label, req, expectedCat) in new (string, StorageRequest?, string)[]
        {
            ("Writer-NullStorage", null, "OSCFG_TOPOLOGY"),
            ("Writer-EmptyName", new StorageRequest("", 64u, 4u), "OSCFG_CONFIG_MISSING"),
            ("Writer-WhitespaceName", new StorageRequest("   ", 64u, 4u), "OSCFG_CONFIG_MISSING"),
            ("Writer-NameTab", new StorageRequest("rx\tring", 64u, 4u), "OSCFG_CONFIG_MISSING"),
            ("Writer-NameLf", new StorageRequest("rx\nring", 64u, 4u), "OSCFG_CONFIG_MISSING"),
            ("Writer-NameCr", new StorageRequest("rx\rring", 64u, 4u), "OSCFG_CONFIG_MISSING"),
            ("Writer-NameDel", new StorageRequest("rx\u007Fring", 64u, 4u), "OSCFG_CONFIG_MISSING"),
            ("Writer-DomainTab", new StorageRequest("ok_buf", 64u, 4u, "\tMAIN_RAM"), "OSCFG_CONFIG_MISSING"),
            ("Writer-DomainLf", new StorageRequest("ok_buf", 64u, 4u, "MAIN\nRAM"), "OSCFG_CONFIG_MISSING"),
            ("Writer-DomainCr", new StorageRequest("ok_buf", 64u, 4u, "MAIN\rRAM"), "OSCFG_CONFIG_MISSING"),
            ("Writer-DomainDel", new StorageRequest("ok_buf", 64u, 4u, "MAIN_RAM\u007F"), "OSCFG_CONFIG_MISSING"),
            ("Writer-ZeroBytes", new StorageRequest("zero", 0u, 4u), "OSCFG_CONFIG_MISSING"),
            ("Writer-NonPow2Align", new StorageRequest("bad_align", 64u, 3u), "OSCFG_DMA_DOMAIN")
        })
        {
            var rawPlat = new RawSingleDevicePlatform(NeutralStorageChip.Instance, new NeutralStorageNode("raw_bad", req!, declareInStorage: true));
            InvalidDataException? writerEx = null;
            try
            {
                _ = PlatformDtbWriter.Write(rawPlat);
            }
            catch (InvalidDataException ex)
            {
                writerEx = ex;
            }
            Check(writerEx is not null && writerEx.Message.Contains(expectedCat, StringComparison.Ordinal),
                $"[{label}] PlatformDtbWriter.Write must reject malformed CRefStorage with {expectedCat}, got: {writerEx?.Message ?? "<no exception>"}");
        }

        // (d) Single-line strict-UTF-8 guard on BoardName across BoardPlatform.ValidateInto & direct PlatformDtbWriter.Write
        foreach (var (label, badBoardName) in new[]
        {
            ("BoardName-Tab", "bad\tboard"),
            ("BoardName-Lf", "bad\nboard"),
            ("BoardName-Cr", "bad\rboard"),
            ("BoardName-Del", "bad\u007Fboard")
        })
        {
            var badNameBoard = new NeutralStorageBoard([], badBoardName);
            var bnCtx = new ValidationContext();
            var bnBp = BoardPlatform.TryCreate(badNameBoard, isDerived: false, "bad_board_name.cs", null, bnCtx)
                ?? throw new InvalidOperationException($"[{label}] TryCreate unexpectedly returned null.");
            bnBp.ValidateInto(bnCtx);
            Check(bnCtx.Errors.Any(e => e.Category == "OSCFG_TOPOLOGY"),
                $"[{label}] BoardPlatform.ValidateInto must reject control chars in BoardName with OSCFG_TOPOLOGY, got: {string.Join("; ", bnCtx.Errors.Select(e => e.Format()))}");

            InvalidDataException? writerNameEx = null;
            try
            {
                _ = PlatformDtbWriter.Write(new RawMultiDevicePlatform(NeutralStorageChip.Instance, [], boardNameOverride: badBoardName));
            }
            catch (InvalidDataException ex)
            {
                writerNameEx = ex;
            }
            Check(writerNameEx is not null && writerNameEx.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal),
                $"[{label}] PlatformDtbWriter.Write must reject control chars in BoardName with OSCFG_TOPOLOGY, got: {writerNameEx?.Message ?? "<none>"}");
        }
    }
}

static void RunCrossReleaseAndFdtDecoderTests()
{
    var h7 = STM32H723ZGT6.Chip;
    var policy = NuttXDtbCompilePolicy.Instance;

    // 1. Two firmware releases sharing identical board identity & clock tree, differing in AlsoSupport drivers ->
    //    DIFFERENT firmware-fingerprint, IDENTICAL clock-hash, overlay matches BOTH releases!
    var rel1 = new CrossReleaseBaseBoard(includeExtraDriver: false);
    var rel2 = new CrossReleaseBaseBoard(includeExtraDriver: true);
    var prof1 = HardwareProfile.From(rel1);
    var prof2 = HardwareProfile.From(rel2);

    byte[] fp1 = FirmwareFingerprintEmitter.ComputeBytes(prof1);
    byte[] fp2 = FirmwareFingerprintEmitter.ComputeBytes(prof2);
    byte[] ch1 = ClockHash.Compute(prof1.MainPlatform);
    byte[] ch2 = ClockHash.Compute(prof2.MainPlatform);

    Check(!fp1.SequenceEqual(fp2), "Two firmware releases with different AlsoSupport drivers must have distinct firmware-fingerprints.");
    Check(ch1.SequenceEqual(ch2), "Two firmware releases with identical board & clock tree must share identical clock-hash.");

    byte[] ovDtb = StandaloneDtbCompiler.CompileOverlayInProcess(
        rel1,
        new DelegateOverlay("cross-release-ov", _ => [Gpio.Led("rel_led", h7.PB0.ActiveHigh())]),
        policy);

    using (var doc = JsonDocument.Parse(FdtDecoder.DecodeToJson(ovDtb)))
    {
        var props = doc.RootElement.GetProperty("root").GetProperty("properties");
        Check(!props.TryGetProperty("firmware-fingerprint", out _),
            "Overlay DTB must NOT carry firmware-fingerprint (cross-release portability).");
        Check(props.GetProperty("clock-hash").GetProperty("hex").GetString() == Convert.ToHexStringLower(ch2),
            "Overlay DTB clock-hash must match release 2's clock-hash.");
    }

    // 2. Malformed overlay FDT guards in FdtDecoder (with positive baseline control first):
    using (var validDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(BuildRawOverlayDtb())))
    {
        Check(validDoc.RootElement.GetProperty("root").GetProperty("properties")
                  .GetProperty("is-overlay").GetProperty("value").GetUInt32() == 1u,
            "Baseline synthetic overlay DTB must decode cleanly with is-overlay=1.");
    }

    //    - is-overlay=0 (must omit property on base DTB) -> reject
    //    - is-overlay=2 -> reject
    //    - is-overlay=1 missing clock-hash -> reject
    //    - is-overlay=1 with firmware-fingerprint -> reject
    //    - is-overlay=1 with is-derived=1 -> reject
    //    - is-overlay=1 with /memory-windows -> reject
    //    - is-overlay=1 with /chosen -> reject
    //    - is-overlay=1 with short clock-hash (16 bytes) -> reject
    ExpectInvalidOverlayFdt(BuildRawOverlayDtb(isOverlayValue: 0u), "is-overlay=0", "Invalid root 'is-overlay' value 0");
    ExpectInvalidOverlayFdt(BuildRawOverlayDtb(isOverlayValue: 2u), "is-overlay=2", "Invalid root 'is-overlay' value 2");
    ExpectInvalidOverlayFdt(BuildRawOverlayDtb(includeClockHash: false), "overlay missing clock-hash", "must contain root 'clock-hash'");
    ExpectInvalidOverlayFdt(BuildRawOverlayDtb(includeFingerprint: true), "overlay with firmware-fingerprint", "must not contain root 'firmware-fingerprint'");
    ExpectInvalidOverlayFdt(BuildRawOverlayDtb(includeIsDerived: true), "overlay with is-derived", "must not contain root 'is-derived'");
    ExpectInvalidOverlayFdt(BuildRawOverlayDtb(includeMemoryWindows: true), "overlay with /memory-windows", "'/memory-windows' or '/chosen'");
    ExpectInvalidOverlayFdt(BuildRawOverlayDtb(includeChosen: true), "overlay with /chosen", "'/memory-windows' or '/chosen'");
    ExpectInvalidOverlayFdt(BuildRawOverlayDtb(clockHashLen: 16), "overlay with 16-byte clock-hash", "Invalid root 'clock-hash' property length 16");
    ExpectInvalidOverlayFdt(BuildRawOverlayDtb(includeFormatVersion: false), "overlay missing format-version", "missing 'format-version'");
    ExpectInvalidOverlayFdt(BuildRawOverlayDtb(includeFormatVersion: false, includeIsOverlay: false), "base platform FDT missing format-version", "missing 'format-version'");
}

static byte[] BuildRawOverlayDtb(
    bool includeFingerprint = false,
    bool includeIsDerived = false,
    bool includeMemoryWindows = false,
    bool includeChosen = false,
    int clockHashLen = 32,
    uint isOverlayValue = 1u,
    bool includeClockHash = true,
    bool includeFormatVersion = true,
    bool includeIsOverlay = true)
{
    var w = new DtbWriter();
    w.BeginNode("");
    if (includeFormatVersion)
        w.PropertyU32("format-version", 2u);
    w.PropertyU32("crc32", 0u);
    if (includeIsOverlay)
        w.PropertyU32("is-overlay", isOverlayValue);
    if (includeClockHash)
        w.Property("clock-hash", Enumerable.Repeat((byte)0xA5, clockHashLen).ToArray());
    if (includeFingerprint)
        w.Property("firmware-fingerprint", Enumerable.Repeat((byte)0x5A, 32).ToArray());
    if (includeIsDerived)
        w.PropertyU32("is-derived", 1u);
    w.PropertyString("compatible", "arm,STM32H723ZGT6");
    w.PropertyString("board", "test");
    w.PropertyString("part", "STM32H723ZGT6");
    w.PropertyString("architecture", "arm");
    w.BeginNode("providers");
    w.PropertyU32("count", 0u);
    w.EndNode();
    w.BeginNode("devices");
    w.PropertyU32("count", 0u);
    w.EndNode();
    if (includeMemoryWindows)
    {
        w.BeginNode("memory-windows");
        w.PropertyU32("count", 0u);
        w.EndNode();
    }
    if (includeChosen)
    {
        w.BeginNode("chosen");
        w.PropertyString("console", "uart0");
        w.EndNode();
    }
    w.EndNode();
    byte[] raw = w.Finish();
    PlatformDtbWriter.StampRootCrc32(raw);
    return raw;
}

static void ExpectInvalidOverlayFdt(byte[] malformed, string label, string expectedMessageSubstr)
{
    try
    {
        _ = FdtDecoder.DecodeToJson(malformed);
    }
    catch (InvalidDataException ex)
    {
        Check(ex.Message.Contains(expectedMessageSubstr, StringComparison.Ordinal),
            $"FdtDecoder rejected ({label}) with unexpected message (expected '{expectedMessageSubstr}'): {ex.Message}");
        return;
    }
    throw new InvalidOperationException($"FdtDecoder must reject malformed overlay ({label}) with InvalidDataException.");
}

static void AssertPureIlAssembly(string dllPath, string expectedSimpleName)
{
    using var fs = new FileStream(dllPath, FileMode.Open, FileAccess.Read, FileShare.Read);
    using var pe = new PEReader(fs);
    var cor = pe.PEHeaders.CorHeader
        ?? throw new InvalidOperationException($"Assembly '{dllPath}' has no COR20 header.");
    Check((cor.Flags & CorFlags.ILOnly) != 0, $"SDK assembly '{dllPath}' must have CorFlags.ILOnly set (flags={cor.Flags}).");
    Check(cor.ManagedNativeHeaderDirectory.Size == 0,
        $"SDK assembly '{dllPath}' must NOT contain ReadyToRun ManagedNativeHeader (size={cor.ManagedNativeHeaderDirectory.Size}).");
    var mr = pe.GetMetadataReader();
    string asmName = mr.GetString(mr.GetAssemblyDefinition().Name);
    Check(string.Equals(asmName, expectedSimpleName, StringComparison.Ordinal),
        $"Expected assembly simple name '{expectedSimpleName}', got '{asmName}' in '{dllPath}'.");
}

static void AssertBoardDllMainOnlyAndIvt(string boardDllPath, string expectedMainType, string forbiddenDerivedType, string expectedIvtTarget)
{
    using var fs = new FileStream(boardDllPath, FileMode.Open, FileAccess.Read, FileShare.Read);
    using var pe = new PEReader(fs);
    var mr = pe.GetMetadataReader();

    var typeNames = new HashSet<string>(StringComparer.Ordinal);
    foreach (var tdHandle in mr.TypeDefinitions)
        typeNames.Add(mr.GetString(mr.GetTypeDefinition(tdHandle).Name));

    Check(typeNames.Contains(expectedMainType), $"Main board DLL missing type '{expectedMainType}'.");
    Check(!typeNames.Contains(forbiddenDerivedType),
        $"Main board DLL must NOT contain derived board type '{forbiddenDerivedType}'.");

    bool foundIvt = false;
    foreach (var caHandle in mr.GetAssemblyDefinition().GetCustomAttributes())
    {
        var ca = mr.GetCustomAttribute(caHandle);
        string? attrTypeName = null;
        if (ca.Constructor.Kind == HandleKind.MemberReference)
        {
            var mref = mr.GetMemberReference((MemberReferenceHandle)ca.Constructor);
            if (mref.Parent.Kind == HandleKind.TypeReference)
                attrTypeName = mr.GetString(mr.GetTypeReference((TypeReferenceHandle)mref.Parent).Name);
        }
        if (attrTypeName == nameof(InternalsVisibleToAttribute))
        {
            var reader = mr.GetBlobReader(ca.Value);
            ushort prolog = reader.ReadUInt16();
            if (prolog == 1)
            {
                string? target = reader.ReadSerializedString();
                if (string.Equals(target, expectedIvtTarget, StringComparison.Ordinal))
                    foundIvt = true;
            }
        }
    }
    Check(foundIvt, $"Main board DLL missing [assembly: InternalsVisibleTo(\"{expectedIvtTarget}\")].");
}

static uint ExtractFirstPinSpec(IDeviceNode node) => ExtractAllPinSpecs(node)[0];

static uint[] ExtractAllPinSpecs(IDeviceNode node)
{
    var specs = new List<uint>();
    foreach (var r in node.Resources)
    {
        if (r.Provider.Kind != ResourceKind.Pin || r.Config is not CStruct cs)
            continue;
        var pinsField = cs.Fields.FirstOrDefault(f => f.Name == "pins");
        if (pinsField?.Value is CArray arr)
        {
            foreach (var elem in arr.Items)
            {
                if (elem is CInt ci)
                    specs.Add(checked((uint)ci.Value));
            }
        }
    }
    Check(specs.Count > 0, $"Device '{node.Name}' emitted zero GPIO pin specs.");
    return specs.ToArray();
}

static uint ExtractHwU32Field(IDeviceNode node, string fieldName)
{
    if (node.HwConfig is CStruct cs && cs.Fields.FirstOrDefault(f => f.Name == fieldName)?.Value is CInt ci)
        return checked((uint)ci.Value);
    throw new InvalidOperationException($"Device '{node.Name}' HwConfig missing u32 field '{fieldName}'.");
}

static H723ClockPlan CreateH723ClockPlan() => new()
{
    HseCrystalHz = 8_000_000,
    Pll1Source = Pll1ClockSource.HseCrystal,
    Pll1M = 4, Pll1N = 275, Pll1P = 1,
    Pll2M = 4, Pll2N = 200, Pll2P = 8, Pll2Q = 5, Pll2R = 2,
    SdmmcSource = SdmmcClockSource.Pll2R,
    AdcSource = AdcClockSource.Pll2P,
    FdcanSource = FdcanClockSource.Pll2Q,
    FmcSource = FmcClockSource.D1Hclk,
    OspiSource = OspiClockSource.Pll2R,
    I2c1235Source = I2c1235ClockSource.Hsi,
    UsbSource = UsbClockSource.Hsi48,
    SystemSource = SystemClockSource.Pll1P,
    CpuDivider = 1, AhbDivider = 2,
    Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
};

static (int ExitCode, string Stdout, string Stderr) RunProcess(
    string fileName,
    IReadOnlyList<string> arguments,
    string workingDir,
    IReadOnlyDictionary<string, string?>? envOverrides = null)
{
    var psi = new ProcessStartInfo(fileName)
    {
        WorkingDirectory = workingDir,
        UseShellExecute = false,
        CreateNoWindow = true,
        RedirectStandardOutput = true,
        RedirectStandardError = true
    };
    if (envOverrides is not null)
    {
        foreach (var (k, v) in envOverrides)
        {
            if (v is null)
                psi.Environment.Remove(k);
            else
                psi.Environment[k] = v;
        }
    }
    foreach (string a in arguments)
        psi.ArgumentList.Add(a);
    using var proc = Process.Start(psi) ?? throw new InvalidOperationException($"Failed to start '{fileName}'.");
    string stdout = proc.StandardOutput.ReadToEnd();
    string stderr = proc.StandardError.ReadToEnd();
    proc.WaitForExit();
    return (proc.ExitCode, stdout, stderr);
}

static void RunProcessOrThrow(string fileName, IReadOnlyList<string> arguments, string workingDir)
{
    var (rc, stdout, stderr) = RunProcess(fileName, arguments, workingDir);
    if (rc != 0)
        throw new InvalidOperationException($"Command failed (rc={rc}): {fileName} {string.Join(" ", arguments)}\n{stdout}\n{stderr}");
}

static string ResolveRepoRoot(string[] cliArgs)
{
    if (cliArgs.Length >= 1 && Directory.Exists(Path.Combine(cliArgs[0], "modules")))
        return Path.GetFullPath(cliArgs[0]);
    string cur = Directory.GetCurrentDirectory();
    for (string? dir = cur; !string.IsNullOrWhiteSpace(dir); dir = Path.GetDirectoryName(dir))
    {
        if (Directory.Exists(Path.Combine(dir, "modules")) && Directory.Exists(Path.Combine(dir, "nuttx")))
            return dir;
    }
    throw new DirectoryNotFoundException("Cannot resolve repository root.");
}

static void Check(bool cond, string msg)
{
    if (!cond)
        throw new InvalidOperationException("OverlayTests FAILED: " + msg);
}

static void TryDeleteDirectory(string path)
{
    try { if (Directory.Exists(path)) Directory.Delete(path, recursive: true); }
    catch (IOException) { }
    catch (UnauthorizedAccessException) { }
}

sealed class DelegateOverlay(
    string name,
    Func<BoardDefinition, IEnumerable<IDeviceNode>> getDevices,
    Func<BoardDefinition, Aliases>? getAliases = null) : OverlayDefinition
{
    public override string Name => name;
    public override IEnumerable<IDeviceNode> GetDevices(BoardDefinition baseBoard) => getDevices(baseBoard);
    public override Aliases GetAliases(BoardDefinition baseBoard) => getAliases?.Invoke(baseBoard) ?? Aliases.Empty;
}

sealed class TestWorkspaceSession(string workspaceDir, string sourceRoot) : IWorkspaceSession
{
    public string WorkspaceDirectory => workspaceDir;
    public string SourceRoot => sourceRoot;
    public string Profile => "ics-stm32h723zg:nsh";
    public string UserConfigFile => Path.Combine(workspaceDir, "product.csconfig");
    public string? SnapshotFile => null;
    public string? BaselineFile => null;
    public string HeaderFile => Path.Combine(workspaceDir, "config.h");
    public string? ResolvedConfigFile => Path.Combine(workspaceDir, ".config");
    public string? HardwareMetadataFile => null;
    public string GeneratedOutputDirectory => PlatformArtifacts.OutputDirectory(workspaceDir);
    public string SourceSummary => "overlay-tests";
    public bool HasHardware => true;
    public ProjectIdentity? Project => null;
    public string? ResolveSource(string key) => null;
    public void RequireRegisteredProject() => throw new NotSupportedException();
    public IDisposable LockPublication() => ConfigWorkspace.LockPublication(workspaceDir);
    public ConvertedConfig LoadModel(out IReadOnlyList<string> warnings, string? userFile = null, bool loadDefaultUserFile = true) =>
        throw new NotSupportedException();
    public void SaveUserConfig(ConvertedConfig model, string? path = null) => throw new NotSupportedException();
    public void SaveBaseline(ConvertedConfig model, string? path = null) => throw new NotSupportedException();
}

sealed class OverlayMatrixBaseBoard(bool includeUsb = true, uint i2cMaxSessions = 4, string? extraBaseAlias = null, IReadOnlyList<string>? manualHeapWindows = null) : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        Pll2M = 4, Pll2N = 200, Pll2P = 8, Pll2Q = 5, Pll2R = 2,
        Pll3M = 4, Pll3N = 100, Pll3P = 2, Pll3Q = 4, Pll3R = 10,
        SdmmcSource = SdmmcClockSource.Pll2R,
        FdcanSource = FdcanClockSource.Pll2Q,
        OspiSource = OspiClockSource.Pll2R,
        I2c1235Source = I2c1235ClockSource.Hsi,
        UsbSource = UsbClockSource.Hsi48,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };

    public override string Name => "overlay-matrix-base";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var list = new List<IDeviceNode>
            {
                new Uart("uart0", H723.USART1)
                {
                    Tx = H723.PA9, Rx = H723.PA10,
                    RxIo = Io.Dma(H723.DMA1.Stream0), TxIo = Io.Dma(H723.DMA1.Stream1)
                },
                new Sdmmc("sd0", H723.SDMMC2)
                {
                    Ck = H723.PD6, Cmd = H723.PA0,
                    Data = [H723.PB14, H723.PB15, H723.PG11, H723.PG12],
                    CardDetect = H723.PD12.ActiveLow(),
                    Media = SdmmcMediaPolicy.SdOnly
                },
                new I2c("i2c3", H723.I2C3)
                {
                    Scl = H723.PA8, Sda = H723.PC9, SpeedHz = 400_000,
                    MaxSessions = i2cMaxSessions,
                    Transfer = Io.Dma(rx: H723.DMA1.Stream4, tx: H723.DMA1.Stream5)
                },
                Gpio.Button("key0", H723.PE2.ActiveLow()),
                new Fdcan("can0", H723.FDCAN1)
                {
                    Tx = H723.PB9, Rx = H723.PB8,
                    BitRate = CanBitRate.FdBrs(500_000, dataBps: 2_000_000)
                },
                new InternalFlash("base_flash", H723.FLASH)
                {
                    Region = FlashRegion.Range(0x08080000u, 128u * 1024u)
                }
            };
            if (includeUsb)
            {
                list.Add(new UsbDev("usb0", H723.USB1_OTG_HS)
                {
                    Phy = UsbPhy.EmbeddedFs(dm: H723.PA11, dp: H723.PA12, transfer: Io.Dma()),
                    Identity = new(0x1209, 0x7230, 0x0101, "ICS", "Base USB", "BASE-001"),
                    Functions = [new UsbSerial("usb_cdc0") { InterfaceName = "Base VCOM" }]
                });
            }
            return list;
        }
    }

    public override Aliases Aliases => extraBaseAlias is null
        ? [Alias.Required("debug", "uart0"), Alias.Required("sdcard", "sd0")]
        : [Alias.Required("debug", "uart0"), Alias.Required("sdcard", "sd0"), Alias.Required(extraBaseAlias, "key0")];
    public override Chosen Chosen => new() { Console = "uart0", Policies = [PosixVfs.Block("sd0")] };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 64 * 1024),
        ManualHeapWindows = manualHeapWindows ?? [],
        AlsoSupport =
        [
            new DriverSupport(FakeI2cSlaveNode.Drv),
            UsbDev.Support(),
            UsbSerialFamily.Support(),
            new DriverSupport(RefNodeChildDevice.Drv),
            BlockFamily.Support(DomainBlockProbeNode.Drv, transport: TransportMode.Dma),
            new DriverSupport(CustomNoneAliasNode.DrvExpected),
            new DriverSupport(BadSchemaOverlayNode.Drv),
            new DriverSupport(Ltdc.DriverRef),
            new DriverSupport(OspiFlash.DriverRef),
            CanFamily.Support(DomainCanProbeNode.Drv),
            new DriverSupport(NuttXOverlayStorageProbeNode.Drv),
            new DriverSupport(OverlayCValueProbeNode.Drv),
            new DriverSupport(OverlayProvProbeNode.Drv),
        ],
        OptionalAliases =
        [
            ("storage", MtdFamily.Ref)
        ]
    };
}

sealed class IrqOnlyOverlayBaseBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override string Name => "irq-only-overlay-base";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
        [new Uart("uart0", H723.USART1) { Tx = H723.PA9, Rx = H723.PA10 }];
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

sealed class OverlayExtSdramBaseBoard(bool useDma) : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override string Name => useDma ? "overlay-ext-sdram-dma-base" : "overlay-ext-sdram-irq-base";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IReadOnlyList<MemoryWindow> ExternalMemoryWindows =>
    [
        new("FMC_SDRAM1", 0xC0000000UL, 0xC0000000UL, 32UL * 1024UL * 1024UL,
            PartSelection.FmcMastersMask, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 32u)
    ];
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Uart("uart0", H723.USART1)
        {
            Tx = H723.PA9, Rx = H723.PA10,
            TxIo = useDma ? Io.Dma(H723.DMA1.Stream1) : Io.Irq,
            RxIo = useDma ? Io.Dma(H723.DMA1.Stream0) : Io.Irq
        }
    ];
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        AlsoSupport = [new DriverSupport(NuttXOverlayStorageProbeNode.Drv)]
    };
}

sealed class CrossReleaseBaseBoard(bool includeExtraDriver) : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override string Name => "cross-release-board";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Uart("uart0", H723.USART1) { Tx = H723.PA9, Rx = H723.PA10 },
        Gpio.Led("base_led", H723.PE3.ActiveHigh())
    ];
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        AlsoSupport = includeExtraDriver ? [Spi.Support()] : []
    };
}

sealed class NoneAliasCompatBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override string Name => "none-alias-compat-board";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices => [new CustomNoneAliasNode("ctl0", "test,none-alias-compat", supportsAlias: true)];
    public override Aliases Aliases => [Alias.Required("custom_ctl", "ctl0")];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

sealed record RefNodeChildDevice : DeviceNode, IBindableDeviceNode
{
    private static readonly CStruct Schema = new(
        new CType("struct test_ref_child_cfg", "<arch/chip/stm32h7_gpio.h>"),
        [new CField("target", new CRefNode(null!))]);

    public static readonly DriverRef Drv = new(
        Symbol: "test_ref_child_driver",
        Compatible: "test,ref-child",
        Header: "<arch/chip/stm32h7_gpio.h>",
        ConfigSymbol: "STM32H7_GPIO_DRIVER",
        Family: NoneFamily.Ref,
        ConfigSchema: Schema);

    public IDeviceNode Target { get; init; }

    public RefNodeChildDevice(string name, IDeviceNode target) : base(name, "overlay.cs", name)
    {
        Target = target;
    }

    public IEnumerable<IDeviceNode> DeclaredReferences => [Target];
    public IDeviceNode Bind(NodeBindContext ctx) => this with { Target = ctx.Resolve(Target) };

    public override FamilyRef Family => NoneFamily.Ref;
    public override DriverRef Driver => Drv;
    public override InitLevel Level => InitLevel.External;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue FamilyConfig => CNull.Value;
    public override CValue HwConfig => new CStruct(Schema.Type, [new CField("target", new CRefNode(Target))]);
    public override void Validate(ValidationContext ctx) { }
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed record DomainBlockProbeNode : BlockNodeBase
{
    private static readonly CStruct Schema = new(
        new CType("struct test_domain_blk_cfg", "<arch/chip/stm32h7_sdmmc.h>"),
        [new CField("tag", new CInt(0u, CIntKind.U32))]);

    public static readonly DriverRef Drv = new(
        Symbol: "test_domain_blk_driver",
        Compatible: "test,domain-blk",
        Header: "<arch/chip/stm32h7_sdmmc.h>",
        ConfigSymbol: "STM32H7_SDMMC",
        Family: BlockFamily.Ref,
        ConfigSchema: Schema,
        SupportsPoll: true,
        SupportsIrq: true,
        SupportsDma: true);

    private readonly IChip chip;
    private readonly uint dmaMasterId;

    public DomainBlockProbeNode(string name, IChip chip, string? bounceMemoryDomain, uint dmaMasterId, uint bounceSectors = 8u)
        : base(name)
    {
        this.chip = chip;
        this.dmaMasterId = dmaMasterId;
        BounceMemoryDomain = bounceMemoryDomain;
        BounceSectors = bounceSectors;
        MaxHz = 25_000_000u;
    }

    public override DriverRef Driver => Drv;
    public override TransportMode Transport => TransportMode.Dma;
    protected override IChip? Chip => chip;
    protected override uint? TxDmaMasterId => dmaMasterId;
    protected override uint? RxDmaMasterId => dmaMasterId;
    protected override uint TxDmaMaxStepBytes => 65536u;
    protected override uint RxDmaMaxStepBytes => 65536u;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue HwConfig => new CStruct(Schema.Type, [new CField("tag", new CInt(1u, CIntKind.U32))]);
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed record CustomNoneAliasNode : DeviceNode, IDeviceNode
{
    private static readonly CStruct Schema = new(
        new CType("struct test_none_alias_cfg", "<arch/chip/stm32h7_gpio.h>"),
        [new CField("id", new CInt(0u, CIntKind.U32))]);

    public static readonly DriverRef DrvExpected = new(
        Symbol: "test_none_expected_drv",
        Compatible: "test,expected-compat",
        Header: "<arch/chip/stm32h7_gpio.h>",
        ConfigSymbol: "STM32H7_GPIO_DRIVER",
        Family: NoneFamily.Ref,
        ConfigSchema: Schema);

    public static readonly DriverRef DrvCompat = new(
        Symbol: "test_none_compat_drv",
        Compatible: "test,none-alias-compat",
        Header: "<arch/chip/stm32h7_gpio.h>",
        ConfigSymbol: "STM32H7_GPIO_DRIVER",
        Family: NoneFamily.Ref,
        ConfigSchema: Schema);

    public string CompatibleName { get; }
    private readonly bool supportsAlias;

    public CustomNoneAliasNode(string name, string compatibleName, bool supportsAlias = true)
        : base(name, "overlay.cs", name)
    {
        CompatibleName = compatibleName;
        this.supportsAlias = supportsAlias;
    }

    public override FamilyRef Family => NoneFamily.Ref;
    public override DriverRef Driver => CompatibleName switch
    {
        "test,expected-compat" => DrvExpected,
        _ => DrvCompat
    };
    public bool SupportsAlias => supportsAlias;
    bool IDeviceNode.SupportsAlias => supportsAlias;
    public override InitLevel Level => InitLevel.External;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue FamilyConfig => CNull.Value;
    public override CValue HwConfig => new CStruct(Schema.Type, [new CField("id", new CInt(1u, CIntKind.U32))]);
    public override void Validate(ValidationContext ctx) { }
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed record BadSchemaOverlayNode : DeviceNode
{
    private static readonly CStruct ExpectedSchema = new(
        new CType("struct test_bad_schema_cfg", "<arch/chip/stm32h7_gpio.h>"),
        [new CField("expected_u32", new CInt(0u, CIntKind.U32))]);

    public static readonly DriverRef Drv = new(
        Symbol: "test_bad_schema_drv",
        Compatible: "test,bad-schema",
        Header: "<arch/chip/stm32h7_gpio.h>",
        ConfigSymbol: "STM32H7_GPIO_DRIVER",
        Family: NoneFamily.Ref,
        ConfigSchema: ExpectedSchema);

    public BadSchemaOverlayNode(string name) : base(name, "overlay.cs", name) { }

    public override FamilyRef Family => NoneFamily.Ref;
    public override DriverRef Driver => Drv;
    public override InitLevel Level => InitLevel.External;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue FamilyConfig => CNull.Value;
    // Deliberately emit wrong field name & type vs Driver.ConfigSchema!
    public override CValue HwConfig => new CStruct(ExpectedSchema.Type, [new CField("unexpected_field", new CStr("boom"))]);
    public override void Validate(ValidationContext ctx) { }
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed record FakeI2cSlaveNode : DeviceNode, II2cDeviceNode, IBindableDeviceNode
{
    private static readonly CStruct Schema = new(
        new CType("struct test_i2c_slave_cfg", "<arch/chip/stm32h7_gpio.h>"),
        [new CField("addr", new CInt(0u, CIntKind.U16))]);

    public static readonly DriverRef Drv = new(
        Symbol: "test_i2c_slave_drv",
        Compatible: "test,i2c-slave",
        Header: "<arch/chip/stm32h7_gpio.h>",
        ConfigSymbol: "STM32H7_I2C",
        Family: NoneFamily.Ref,
        ConfigSchema: Schema);

    public ushort Address { get; }
    public IDeviceNode? Parent { get; init; }
    IDeviceNode? IDeviceNode.Parent => Parent;

    public FakeI2cSlaveNode(string name, ushort address) : base(name, "overlay.cs", name)
    {
        Address = address;
    }

    public IDeviceNode Bind(NodeBindContext ctx)
    {
        var eff = ctx.AssignedParent ?? Parent;
        return this with { Parent = eff is not null ? ctx.Resolve(eff) : null };
    }

    public override FamilyRef Family => NoneFamily.Ref;
    public override DriverRef Driver => Drv;
    public override InitLevel Level => InitLevel.External;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue FamilyConfig => CNull.Value;
    public override CValue HwConfig => new CStruct(Schema.Type, [new CField("addr", new CInt(Address, CIntKind.U16))]);

    public override void Validate(ValidationContext ctx)
    {
        if (Parent is II2cBus bus)
            bus.ValidateSlave(Address, 400_000u, Source, ctx);
    }

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed class CIdentMacroBaseBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override string Name => "cident-macro-base";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Uart("uart0", H723.USART1) { Tx = H723.PA9, Rx = H723.PA10 },
        new MacroIdentNode("base_macro_dev", 0x11UL)
    ];
    public override Chosen Chosen => new() { Console = "uart0" };
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

sealed record MacroIdentNode : DeviceNode
{
    private static readonly CStruct Schema = new(
        new CType("struct test_macro_ident_cfg", "<arch/chip/stm32h7_gpio.h>"),
        [new CField("flag", new CInt(0u, CIntKind.U32))]);

    public static readonly DriverRef Drv = new(
        Symbol: "test_macro_ident_drv",
        Compatible: "test,macro-ident",
        Header: "<arch/chip/stm32h7_gpio.h>",
        ConfigSymbol: "STM32H7_GPIO_DRIVER",
        Family: NoneFamily.Ref,
        ConfigSchema: Schema);

    public ulong MacroValue { get; }

    public MacroIdentNode(string name, ulong macroValue) : base(name, "overlay.cs", name)
    {
        MacroValue = macroValue;
    }

    public override FamilyRef Family => NoneFamily.Ref;
    public override DriverRef Driver => Drv;
    public override InitLevel Level => InitLevel.External;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue FamilyConfig => CNull.Value;
    public override CValue HwConfig => new CStruct(
        Schema.Type,
        [new CField("flag", new CIdent("TEST_SHARED_MACRO", "<arch/chip/stm32h7_gpio.h>", MacroValue, CIntKind.U32))]);
    public override void Validate(ValidationContext ctx) { }
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed class FdcanGapBasePlatform(IChip chip, IReadOnlyList<IDeviceNode> devices) : IPlatform
{
    public string BoardName => "fdcan-gap-base";
    public bool IsDerived => false;
    public bool IsCompiled => true;
    public SourceRef? Source => new("board.cs", nameof(BoardDefinition));
    public IChip Chip => chip;
    public IClockPlan Clock { get; } = new H723ClockPlan
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        Pll2M = 4, Pll2N = 200, Pll2P = 8, Pll2Q = 5, Pll2R = 2,
        FdcanSource = FdcanClockSource.Pll2Q,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
    public IReadOnlyList<IDeviceNode> Devices => devices;
    public IReadOnlyList<IProviderNode> Providers => chip.Providers;
    public IReadOnlyList<MemoryWindow> MemoryWindows => chip.MemoryWindows;
    public Aliases Aliases => Aliases.Empty;
    public Chosen Chosen { get; } = new();
    public IReadOnlyList<DriverRef> IncludedDrivers => [Fdcan.DriverRef];
    public IReadOnlyList<FamilyRef> IncludedFamilies => [CanFamily.Ref];
    public void Validate(ValidationContext ctx) { }
}

sealed record UncompiledPlaceholderNode : DeviceNode
{
    private static readonly CStruct Schema = new(
        new CType("struct test_step4_cfg", "<arch/chip/stm32h7_gpio.h>"),
        [new CField("ready", new CInt(0u, CIntKind.U32))]);

    public static readonly DriverRef Drv = new(
        Symbol: "test_step4_drv",
        Compatible: "test,step4-placeholder",
        Header: "<arch/chip/stm32h7_gpio.h>",
        ConfigSymbol: "STM32H7_GPIO_DRIVER",
        Family: NoneFamily.Ref,
        ConfigSchema: Schema);

    private readonly bool isCompiled;

    public UncompiledPlaceholderNode(string name, bool isCompiled = false) : base(name, "overlay.cs", name)
    {
        this.isCompiled = isCompiled;
    }

    public UncompiledPlaceholderNode ToCompiled() => new(Name, isCompiled: true);

    public override FamilyRef Family => NoneFamily.Ref;
    public override DriverRef Driver => Drv;
    public override InitLevel Level => InitLevel.External;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue FamilyConfig => CNull.Value;
    // Returns null before Step 4 compilation; would fail if Phase B4 ran before Step 4!
    public override CValue HwConfig => isCompiled
        ? new CStruct(Schema.Type, [new CField("ready", new CInt(1u, CIntKind.U32))])
        : null!;
    public override void Validate(ValidationContext ctx) { }
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed class Step4ScopeProbePolicy : IDtbCompilePolicy
{
    private int overlayScopeDepth;
    public bool ScopeWasActiveInCompileOverlay { get; private set; }
    public bool ScopeWasActiveInValidateOverlay { get; private set; }

    public AssemblyLoadContext HostLoadContext => AssemblyLoadContext.Default;
    public IReadOnlyList<string> AdditionalReferencePaths => [];

    public IDisposable? EnterValidationScope(IPlatform platform, bool isOverlay)
    {
        if (!isOverlay)
            return null;
        overlayScopeDepth++;
        return new ScopeExit(() => overlayScopeDepth--);
    }

    public IPlatform? CreateBasePlatform(
        BoardDefinition baseBoard,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx,
        out IReadOnlyDictionary<IDeviceNode, IDeviceNode> originalToBoundMap)
    {
        var bp = BoardPlatform.TryCreate(baseBoard, isDerived: false, sourceFile, sourceRootDirectory, ctx);
        originalToBoundMap = bp?.OriginalToBoundMap
            ?? new Dictionary<IDeviceNode, IDeviceNode>(ReferenceEqualityComparer.Instance);
        return bp;
    }

    public void ValidateBasePlatformInto(IPlatform basePlatform, ValidationContext ctx)
    {
        if (basePlatform is BoardPlatform bp)
            bp.ValidateInto(ctx);
        else
            basePlatform.Validate(ctx);
    }

    public IReadOnlyList<IDeviceNode> CompileOverlayDevices(
        IPlatform basePlatform,
        IReadOnlyList<IDeviceNode> overlayDevices,
        Aliases overlayAliases,
        string overlayName,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx)
    {
        ScopeWasActiveInCompileOverlay = overlayScopeDepth > 0;
        return overlayDevices
            .Select(static d => d is UncompiledPlaceholderNode ph ? (IDeviceNode)ph.ToCompiled() : d)
            .ToArray();
    }

    public void ValidateOverlay(
        IPlatform basePlatform,
        BoardDefinition baseBoard,
        IReadOnlyList<IDeviceNode> overlayDevices,
        Aliases overlayAliases,
        string overlayName,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx)
    {
        ScopeWasActiveInValidateOverlay = overlayScopeDepth > 0;
    }

    public byte[]? ComputeEarlyBootFingerprint(
        BoardDefinition board,
        IPlatform platform,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx) => null;

    private sealed class ScopeExit(Action onDispose) : IDisposable
    {
        private bool disposed;
        public void Dispose()
        {
            if (!disposed)
            {
                disposed = true;
                onDispose();
            }
        }
    }
}

sealed record DomainCanProbeNode : CanBusNodeBase
{
    private static readonly CStruct Schema = new(
        new CType("struct test_domain_can_cfg", "<arch/chip/stm32h7_fdcan.h>"),
        [
            new CField("std_shadow", new CRefStorage(new StorageRequest("proto_std", 64u, 32u))),
            new CField("ext_shadow", new CRefStorage(new StorageRequest("proto_ext", 64u, 32u)))
        ]);

    public static readonly DriverRef Drv = new(
        Symbol: "test_domain_can_driver",
        Compatible: "test,domain-can",
        Header: "<arch/chip/stm32h7_fdcan.h>",
        ConfigSymbol: "STM32H7_FDCAN",
        Family: CanFamily.Ref,
        ConfigSchema: Schema,
        SupportsPoll: true,
        SupportsIrq: true,
        SupportsDma: false);

    private readonly string? rxDomain;
    private StorageRequest? stdShadow;
    private StorageRequest? extShadow;

    public DomainCanProbeNode(string name, string? rxRingMemoryDomain) : base(name)
    {
        rxDomain = rxRingMemoryDomain;
    }

    private StorageRequest StdShadowStorage =>
        StorageRequest.GetOrRebuild(ref stdShadow, $"{Name}_std_filters", 64u, 32u, RxRingMemoryDomain);

    private StorageRequest ExtShadowStorage =>
        StorageRequest.GetOrRebuild(ref extShadow, $"{Name}_ext_filters", 64u, 32u, RxRingMemoryDomain);

    public override DriverRef Driver => Drv;
    public override uint NominalBps => 500_000u;
    public override uint DataBps => 500_000u;
    public override byte MaxPayloadBytes => 8;
    public override bool FdEnabled => false;
    public override bool BrsEnabled => false;
    public override TransportMode Transport => TransportMode.Irq;
    protected override string? RxRingMemoryDomain => rxDomain;
    public override IEnumerable<ResourceUse> Resources => [];
    public override IEnumerable<StorageRequest> Storage => [.. base.Storage, StdShadowStorage, ExtShadowStorage];
    public override CValue HwConfig => new CStruct(Schema.Type,
    [
        new CField("std_shadow", new CRefStorage(StdShadowStorage)),
        new CField("ext_shadow", new CRefStorage(ExtShadowStorage))
    ]);
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed class NeutralStorageChip : IChip
{
    public static readonly NeutralStorageChip Instance = new();
    public string Name => "NEUTRAL_STORAGE_SOC";
    public string Architecture => "riscv";
    public IReadOnlyDictionary<string, string> Identity { get; } = new Dictionary<string, string>
    {
        ["ram_base"] = "0x80000000",
        ["ram_bytes"] = "262144"
    };
    public IReadOnlyList<MemoryWindow> MemoryWindows { get; } =
    [
        new("MAIN_RAM", 0x80000000UL, 0x80000000UL, 262144UL, 0x01UL, MemoryAccess.ReadWrite, CachePolicy.None, 0u),
        new("ROM_RO", 0x08000000UL, 0x08000000UL, 131072UL, 0x01UL, MemoryAccess.ReadExecute, CachePolicy.None, 0u)
    ];
    public IReadOnlyList<IProviderNode> Providers => [];
}

sealed record NeutralStorageClock : IClockPlan
{
    public ulong SystemClockHz => 120_000_000UL;
    public CValue Config => new CInt(120_000_000UL, CIntKind.U32);
    public void Validate(ValidationContext ctx, IChip chip) { }
}

sealed record NeutralStorageNode : DeviceNode
{
    private static readonly CType HwType = new("struct neutral_st_hw", "<neutral_st.h>");
    public static readonly FamilyRef Fam = new("neutral_st", "NEUTRAL_ST", new CType("struct nst_dev", "<neutral_st.h>"), new CType("struct nst_cfg", "<neutral_st.h>"), "<neutral_st.h>", "<neutral_st.h>");
    public static readonly DriverRef Drv = new("neutral_st_drv", "demo,neutral-st", "<neutral_st.h>", "NEUTRAL_ST_DRV", Fam,
        new CStruct(HwType, [new CField("buf", new CRefStorage(new StorageRequest("proto", 64u, 4u)))]));

    private readonly StorageRequest request;
    private readonly bool declareInStorage;

    public NeutralStorageNode(string name, StorageRequest request, bool declareInStorage = true)
        : base(name, "neutral_storage.cs", name)
    {
        this.request = request;
        this.declareInStorage = declareInStorage;
    }

    public override FamilyRef Family => Fam;
    public override DriverRef Driver => Drv;
    public override InitLevel Level => InitLevel.External;
    public override IEnumerable<ResourceUse> Resources => [];
    public override IEnumerable<StorageRequest> Storage => declareInStorage && request is not null ? [request] : [];
    public override CValue FamilyConfig => CNull.Value;
    public override CValue HwConfig => new CStruct(HwType, [new CField("buf", new CRefStorage(request))]);
    public override void Validate(ValidationContext ctx) { }
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed class NeutralStorageBoard(IReadOnlyList<IDeviceNode> devices, string boardName = "neutral-storage-board") : BoardDefinition
{
    public override string Name => boardName;
    public override IChip Chip => NeutralStorageChip.Instance;
    public override IClockPlan Clock { get; } = new NeutralStorageClock();
    public override IEnumerable<IDeviceNode> Devices => devices;
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x08000000, 16 * 1024) };
}

sealed class RawSingleDevicePlatform(IChip chip, IDeviceNode device) : IPlatform
{
    public string BoardName => "raw-single-dev";
    public bool IsDerived => false;
    public bool IsCompiled => true;
    public SourceRef? Source => new("raw.cs", "RawSingleDevicePlatform");
    public IChip Chip => chip;
    public IClockPlan Clock { get; } = new NeutralStorageClock();
    public FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x08000000, 16 * 1024) };
    public IReadOnlyList<IDeviceNode> Devices { get; } = [device];
    public IReadOnlyList<IProviderNode> Providers => chip.Providers;
    public IReadOnlyList<MemoryWindow> MemoryWindows => chip.MemoryWindows;
    public Aliases Aliases => Aliases.Empty;
    public Chosen Chosen { get; } = new();
    public IReadOnlyList<DriverRef> IncludedDrivers => [device.Driver];
    public IReadOnlyList<FamilyRef> IncludedFamilies => [device.Family];
    public void Validate(ValidationContext ctx) { }
}

sealed class CompileCountingChip : IChip
{
    public int CompileBoardDevicesCalls { get; private set; }
    public string Name => "COUNT_SOC";
    public string Architecture => "riscv";
    public IReadOnlyDictionary<string, string> Identity { get; } = new Dictionary<string, string>();
    public IReadOnlyList<MemoryWindow> MemoryWindows { get; } =
    [
        new("RAM", 0x80000000UL, 0x80000000UL, 65536UL, 1UL, MemoryAccess.ReadWrite, CachePolicy.None, 0u)
    ];
    public IReadOnlyList<IProviderNode> Providers => [];
    public void CompileBoardDevices(IPlatform platform, ValidationContext ctx) => CompileBoardDevicesCalls++;
}

sealed class CompileCountingBoard(CompileCountingChip chip) : BoardDefinition
{
    public override string Name => "compile-counting-board";
    public override IChip Chip => chip;
    public override IClockPlan Clock { get; } = new NeutralStorageClock();
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x80000000, 16 * 1024) };
}

sealed class CompileGuardPlatform(CompileCountingChip chip, bool isCompiled) : IPlatform
{
    public string BoardName => "compile-guard-board";
    public bool IsDerived => false;
    public bool IsCompiled => isCompiled;
    public SourceRef? Source => new("guard.cs", "CompileGuardPlatform");
    public IChip Chip => chip;
    public IClockPlan Clock { get; } = new NeutralStorageClock();
    public FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x80000000, 16 * 1024) };
    public IReadOnlyList<IDeviceNode> Devices => [];
    public IReadOnlyList<IProviderNode> Providers => [];
    public IReadOnlyList<MemoryWindow> MemoryWindows => chip.MemoryWindows;
    public Aliases Aliases => Aliases.Empty;
    public Chosen Chosen { get; } = new();
    public IReadOnlyList<DriverRef> IncludedDrivers => [];
    public IReadOnlyList<FamilyRef> IncludedFamilies => [];
    public void Validate(ValidationContext ctx) { }
}

sealed class FakeProviderNode(string symbol, ResourceKind kind) : IProviderNode
{
    public string Symbol => symbol;
    public string Header => "<fake_prov.h>";
    public ResourceKind Kind => kind;
    public CType ConfigType => new("struct fake_prov_cfg", Header);
}

sealed class NeutralBindSelfBaseBoard : BoardDefinition
{
    private static readonly FamilyRef ExpectedFam = new(
        "expected_mtd",
        "EXPECTED_MTD",
        new CType("struct em_dev", "<em.h>"),
        new CType("struct em_cfg", "<em.h>"),
        "<em.h>",
        "<em.h>");

    public override string Name => "neutral-bindself-base";
    public override IChip Chip => NeutralStorageChip.Instance;
    public override IClockPlan Clock { get; } = new NeutralStorageClock();
    public override IEnumerable<IDeviceNode> Devices =>
        [new NeutralStorageNode("base_ok", new StorageRequest("ok_base", 64u, 4u, "MAIN_RAM"))];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x08000000, 16 * 1024),
        OptionalAliases = [("storage", ExpectedFam)]
    };
}

sealed record NuttXOverlayStorageProbeNode : DeviceNode
{
    private static readonly CStruct Schema = new(
        new CType("struct test_ov_st_probe_cfg", "<arch/chip/stm32h7_gpio.h>"),
        [new CField("buf", new CRefStorage(new StorageRequest("proto_buf", 64u, 32u)))]);

    public static readonly DriverRef Drv = new(
        Symbol: "test_ov_st_probe_drv",
        Compatible: "test,ov-st-probe",
        Header: "<arch/chip/stm32h7_gpio.h>",
        ConfigSymbol: "STM32H7_GPIO_DRIVER",
        Family: NoneFamily.Ref,
        ConfigSchema: Schema);

    private readonly StorageRequest request;
    private readonly bool declareInStorage;

    public NuttXOverlayStorageProbeNode(string name, StorageRequest request, bool declareInStorage = true)
        : base(name, "overlay.cs", name)
    {
        this.request = request;
        this.declareInStorage = declareInStorage;
    }

    public override FamilyRef Family => NoneFamily.Ref;
    public override DriverRef Driver => Drv;
    public override InitLevel Level => InitLevel.External;
    public override IEnumerable<ResourceUse> Resources => [];
    public override IEnumerable<StorageRequest> Storage => declareInStorage && request is not null ? [request] : [];
    public override CValue FamilyConfig => CNull.Value;
    public override CValue HwConfig => new CStruct(Schema.Type, [new CField("buf", new CRefStorage(request))]);
    public override void Validate(ValidationContext ctx) { }
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed record LevelGraphNode : DeviceNode
{
    public static readonly CType HwType = new("struct level_graph_hw", "<level_graph.h>");
    public static readonly FamilyRef Fam = new(
        "level_graph",
        "LEVEL_GRAPH",
        new CType("struct lg_dev", "<level_graph.h>"),
        new CType("struct lg_cfg", "<level_graph.h>"),
        "<level_graph.h>",
        "<level_graph.h>");
    public static readonly DriverRef Drv = new(
        "level_graph_drv",
        "demo,level-graph",
        "<level_graph.h>",
        "LEVEL_GRAPH_DRV",
        Fam,
        new CStruct(HwType, [new CField("ref_dev", CNull.Value)]));

    private readonly InitLevel level;
    private readonly IDeviceNode? parent;
    private readonly IDeviceNode? refTarget;

    public LevelGraphNode(string name, InitLevel level, IDeviceNode? parent = null, IDeviceNode? refTarget = null)
        : base(name, "level_graph.cs", name)
    {
        this.level = level;
        this.parent = parent;
        this.refTarget = refTarget;
    }

    protected override IDeviceNode? ParentNode => parent;
    public override FamilyRef Family => Fam;
    public override DriverRef Driver => Drv;
    public override InitLevel Level => level;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue FamilyConfig => CNull.Value;
    public override CValue HwConfig => new CStruct(
        HwType,
        [new CField("ref_dev", refTarget is not null ? new CRefNode(refTarget) : CNull.Value)]);
    public override void Validate(ValidationContext ctx) { }
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed class RawMultiDevicePlatform(
    IChip chip,
    IReadOnlyList<IDeviceNode> devices,
    IReadOnlyList<IProviderNode>? providersOverride = null,
    IReadOnlyList<MemoryWindow>? memoryWindowsOverride = null,
    string boardNameOverride = "raw-multi-dev") : IPlatform
{
    public string BoardName => boardNameOverride;
    public bool IsDerived => false;
    public bool IsCompiled => true;
    public SourceRef? Source => new("raw_multi.cs", nameof(RawMultiDevicePlatform));
    public IChip Chip => chip;
    public IClockPlan Clock { get; } = new NeutralStorageClock();
    public FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x08000000, 16 * 1024) };
    public IReadOnlyList<IDeviceNode> Devices => devices;
    public IReadOnlyList<IProviderNode> Providers => providersOverride ?? chip.Providers;
    public IReadOnlyList<MemoryWindow> MemoryWindows => memoryWindowsOverride ?? chip.MemoryWindows;
    public Aliases Aliases => Aliases.Empty;
    public Chosen Chosen { get; } = new();
    public IReadOnlyList<DriverRef> IncludedDrivers => devices.Where(static d => d is not null).Select(d => d.Driver).Distinct().ToArray();
    public IReadOnlyList<FamilyRef> IncludedFamilies => devices.Where(static d => d is not null).Select(d => d.Family).Distinct().ToArray();
    public void Validate(ValidationContext ctx) { }
}

sealed class NullSourceDeviceNode(string name, bool unknownProvider = false) : IDeviceNode
{
    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => LevelGraphNode.Fam;
    public DriverRef Driver => LevelGraphNode.Drv;
    public InitLevel Level => InitLevel.Bus;
    public SourceRef Source => null!;
    public IEnumerable<ResourceUse> Resources =>
        unknownProvider ? [new ResourceUse(new FakeProviderNode("unknown_prov", ResourceKind.Clock), CNull.Value, [])] : [];
    public IEnumerable<StorageRequest> Storage => [];
    public CValue FamilyConfig => CNull.Value;
    public CValue HwConfig => CNull.Value;
    public void Validate(ValidationContext ctx) { }
}

sealed class MalformedCValueNode(
    string name,
    CValue? hwConfig = null,
    IReadOnlyList<ResourceUse>? resources = null) : IDeviceNode
{
    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => LevelGraphNode.Fam;
    public DriverRef Driver => LevelGraphNode.Drv;
    public InitLevel Level => InitLevel.Bus;
    public SourceRef Source => new("malformed_cval.cs", name);
    public IEnumerable<ResourceUse> Resources => resources ?? [];
    public IEnumerable<StorageRequest> Storage => [];
    public CValue FamilyConfig => CNull.Value;
    public CValue HwConfig => hwConfig ?? CNull.Value;
    public void Validate(ValidationContext ctx) { }
}

sealed class FailingCompileChip : IChip
{
    public int CompileBoardDevicesCalls { get; private set; }
    public string Name => "FAIL_COMPILE_SOC";
    public string Architecture => "riscv";
    public IReadOnlyDictionary<string, string> Identity { get; } = new Dictionary<string, string>();
    public IReadOnlyList<MemoryWindow> MemoryWindows { get; } =
    [
        new("RAM", 0x80000000UL, 0x80000000UL, 65536UL, 1UL, MemoryAccess.ReadWrite, CachePolicy.None, 0u)
    ];
    public IReadOnlyList<IProviderNode> Providers => [];
    public void CompileBoardDevices(IPlatform platform, ValidationContext ctx)
    {
        CompileBoardDevicesCalls++;
        ctx.Error(new SourceRef("fail_compile.cs", nameof(CompileBoardDevices)), "OSCFG_VALUE_RANGE",
            "Simulated compile error without throw.");
    }
}

sealed class FailingCompileBoard(FailingCompileChip chip) : BoardDefinition
{
    public override string Name => "fail-compile-board";
    public override IChip Chip => chip;
    public override IClockPlan Clock { get; } = new NeutralStorageClock();
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x80000000, 16 * 1024) };
}

sealed record CustomClockPlan(CValue ConfigValue) : IClockPlan
{
    public ulong SystemClockHz => 120_000_000UL;
    public CValue Config => ConfigValue;
    public void Validate(ValidationContext ctx, IChip chip) { }
}

sealed class CustomClockPlatform(IChip chip, CValue clockConfig) : IPlatform
{
    public string BoardName => "custom-clock-plat";
    public bool IsDerived => false;
    public bool IsCompiled => true;
    public SourceRef? Source => new("custom_clock.cs", nameof(CustomClockPlatform));
    public IChip Chip => chip;
    public IClockPlan Clock { get; } = new CustomClockPlan(clockConfig);
    public FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x08000000, 16 * 1024) };
    public IReadOnlyList<IDeviceNode> Devices => [];
    public IReadOnlyList<IProviderNode> Providers => chip.Providers;
    public IReadOnlyList<MemoryWindow> MemoryWindows => chip.MemoryWindows;
    public Aliases Aliases => Aliases.Empty;
    public Chosen Chosen { get; } = new();
    public IReadOnlyList<DriverRef> IncludedDrivers => [];
    public IReadOnlyList<FamilyRef> IncludedFamilies => [];
    public void Validate(ValidationContext ctx) { }
}

sealed class MalformedClockConfigBoard(CValue clockConfig) : BoardDefinition
{
    public override string Name => "malformed-clock-board";
    public override IChip Chip => STM32H723ZGT6.Chip;
    public override IClockPlan Clock { get; } = new CustomClockPlan(clockConfig);
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

sealed class MemWindowBusOverlayNode(string name) : IDeviceNode, IMemoryWindowContributor
{
    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => LevelGraphNode.Fam;
    public DriverRef Driver => LevelGraphNode.Drv;
    public InitLevel Level => InitLevel.Bus;
    public SourceRef Source => new("memwin_ov.cs", name);
    public IEnumerable<ResourceUse> Resources => [];
    public IEnumerable<StorageRequest> Storage => [];
    public CValue FamilyConfig => CNull.Value;
    public CValue HwConfig => CNull.Value;
    public IEnumerable<MemoryWindow> MemoryWindows =>
        [new("OV_EXT_RAM", 0x90000000UL, 0x90000000UL, 65536UL, 1UL, MemoryAccess.ReadWrite, CachePolicy.None, 0u)];
    public void Validate(ValidationContext ctx) { }
}

sealed record OverlayCValueProbeNode : DeviceNode
{
    public static readonly CType HwType = new("struct test_ov_cval_probe_cfg", "<arch/chip/stm32h7_gpio.h>");
    public static readonly CType ScalarElemType = new("uint32_t", "<stdint.h>");

    private static readonly CStruct Schema = MakeValidConfig(refNode: new CRefNode(null!));

    public static readonly DriverRef Drv = new(
        Symbol: "test_ov_cval_probe_drv",
        Compatible: "test,ov-cval-probe",
        Header: "<arch/chip/stm32h7_gpio.h>",
        ConfigSymbol: "STM32H7_GPIO_DRIVER",
        Family: NoneFamily.Ref,
        ConfigSchema: Schema);

    private readonly CValue hwConfig;

    public OverlayCValueProbeNode(string name, CValue hwConfig) : base(name, "overlay_cval.cs", name)
    {
        this.hwConfig = hwConfig;
    }

    public static CStruct MakeValidConfig(
        CValue? strField = null,
        CValue? identField = null,
        CValue? u8Field = null,
        CValue? refNode = null,
        CValue? arrField = null) =>
        new(HwType,
        [
            new CField("str_f", strField ?? new CStr("ok")),
            new CField("ident_f", identField ?? new CIdent("OK_IDENT")),
            new CField("u8_f", u8Field ?? new CInt(1u, CIntKind.U8)),
            new CField("ref_node", refNode ?? CNull.Value),
            new CField("arr_f", arrField ?? new CArray(ScalarElemType, [new CInt(1u, CIntKind.U32)]))
        ]);

    public override FamilyRef Family => NoneFamily.Ref;
    public override DriverRef Driver => Drv;
    public override InitLevel Level => InitLevel.External;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue FamilyConfig => CNull.Value;
    public override CValue HwConfig => hwConfig;
    public override void Validate(ValidationContext ctx) { }
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed record OverlayProvProbeNode : DeviceNode
{
    private static readonly CType HwType = new("struct test_ov_prov_probe_cfg", "<arch/chip/stm32h7_gpio.h>");
    private static readonly CStruct Schema = new(HwType, [new CField("prov", new CRefProvider(null!))]);

    public static readonly DriverRef Drv = new(
        Symbol: "test_ov_prov_probe_drv",
        Compatible: "test,ov-prov-probe",
        Header: "<arch/chip/stm32h7_gpio.h>",
        ConfigSymbol: "STM32H7_GPIO_DRIVER",
        Family: NoneFamily.Ref,
        ConfigSchema: Schema);

    private readonly CValue provValue;

    public OverlayProvProbeNode(string name, CValue provValue) : base(name, "overlay_prov.cs", name)
    {
        this.provValue = provValue;
    }

    public override FamilyRef Family => NoneFamily.Ref;
    public override DriverRef Driver => Drv;
    public override InitLevel Level => InitLevel.External;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue FamilyConfig => CNull.Value;
    public override CValue HwConfig => new CStruct(HwType, [new CField("prov", provValue)]);
    public override void Validate(ValidationContext ctx) { }
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed class NuttXCValueMainBoard(IDeviceNode probeNode) : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override string Name => "nuttx-cval-main";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices => [probeNode];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

sealed class CustomDeviceListBoard(IChip chip, IReadOnlyList<IDeviceNode> devices) : BoardDefinition
{
    public override string Name => "custom-dev-list-board";
    public override IChip Chip => chip;
    public override IClockPlan Clock { get; } = new NeutralStorageClock();
    public override IEnumerable<IDeviceNode> Devices => devices;
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x08000000, 16 * 1024) };
}

sealed class EmptyArchChip : IChip
{
    public string Name => "EMPTY_ARCH_SOC";
    public string Architecture => "";
    public IReadOnlyDictionary<string, string> Identity => NeutralStorageChip.Instance.Identity;
    public IReadOnlyList<MemoryWindow> MemoryWindows => NeutralStorageChip.Instance.MemoryWindows;
    public IReadOnlyList<IProviderNode> Providers => NeutralStorageChip.Instance.Providers;
}

sealed class SingleProviderChip(IProviderNode provider) : IChip
{
    public string Name => "SINGLE_PROV_SOC";
    public string Architecture => "riscv";
    public IReadOnlyDictionary<string, string> Identity => NeutralStorageChip.Instance.Identity;
    public IReadOnlyList<MemoryWindow> MemoryWindows => NeutralStorageChip.Instance.MemoryWindows;
    public IReadOnlyList<IProviderNode> Providers { get; } = [provider];
}

sealed class NullWindowChip : IChip
{
    public string Name => "NULL_WIN_SOC";
    public string Architecture => "riscv";
    public IReadOnlyDictionary<string, string> Identity => NeutralStorageChip.Instance.Identity;
    public IReadOnlyList<MemoryWindow> MemoryWindows { get; } = [null!];
    public IReadOnlyList<IProviderNode> Providers => NeutralStorageChip.Instance.Providers;
}

sealed class InvalidMainAliasBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override string Name => "invalid-main-alias-board";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
        [new CustomNoneAliasNode("internal_ctl", "test,none-no-alias", supportsAlias: false)];
    public override Aliases Aliases => [Alias.Required("bad_alias", "internal_ctl")];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

sealed class HelperBuiltInvalidAliasBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override string Name => "helper-built-invalid-alias-board";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices => [];
    public override Aliases Aliases => BuildAliases();
    private static Aliases BuildAliases() => [Alias.Required("missing_tgt", "no_such_dev")];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

sealed class Pll3LockedMismatchBaseBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        Pll3M = 4, Pll3N = 100, Pll3P = 2, Pll3Q = 4, Pll3R = 4, // 50 MHz PLL3R, out of range for 15..25 MHz RGB panel
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override string Name => "pll3-locked-mismatch-base";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        AlsoSupport = [new DriverSupport(Ltdc.DriverRef)]
    };
}

sealed class AliasAwareBasePlatform(
    IChip chip,
    IReadOnlyList<IDeviceNode> devices,
    Aliases aliases,
    IReadOnlyList<(string Alias, FamilyRef Family)> optionalAliases) : IPlatform
{
    public string BoardName => "alias-aware-base";
    public bool IsDerived => false;
    public bool IsCompiled => true;
    public SourceRef? Source => new("alias_base.cs", nameof(AliasAwareBasePlatform));
    public IChip Chip => chip;
    public IClockPlan Clock { get; } = new NeutralStorageClock();
    public FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x08000000, 16 * 1024),
        OptionalAliases = optionalAliases
    };
    public IReadOnlyList<IDeviceNode> Devices => devices;
    public IReadOnlyList<IProviderNode> Providers => chip.Providers;
    public IReadOnlyList<MemoryWindow> MemoryWindows => chip.MemoryWindows;
    public Aliases Aliases => aliases;
    public Chosen Chosen { get; } = new();
    public IReadOnlyList<DriverRef> IncludedDrivers => devices.Select(d => d.Driver).Distinct().ToArray();
    public IReadOnlyList<FamilyRef> IncludedFamilies => devices.Select(d => d.Family).Distinct().ToArray();
    public void Validate(ValidationContext ctx) { }
}

sealed class NullMetaChip(string? name, string? arch) : IChip
{
    public string Name => name!;
    public string Architecture => arch!;
    public IReadOnlyDictionary<string, string> Identity => NeutralStorageChip.Instance.Identity;
    public IReadOnlyList<MemoryWindow> MemoryWindows => NeutralStorageChip.Instance.MemoryWindows;
    public IReadOnlyList<IProviderNode> Providers => NeutralStorageChip.Instance.Providers;
}

sealed class MalformedMetaPlatform(string boardName, IChip? chip, IClockPlan? clock, bool isCompiled) : IPlatform
{
    public string BoardName => boardName;
    public bool IsDerived => false;
    public bool IsCompiled => isCompiled;
    public SourceRef? Source => null;
    public IChip Chip => chip!;
    public IClockPlan Clock => clock!;
    public FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x08000000, 16 * 1024) };
    public IReadOnlyList<IDeviceNode> Devices => [];
    public IReadOnlyList<IProviderNode> Providers => [];
    public IReadOnlyList<MemoryWindow> MemoryWindows => [];
    public Aliases Aliases => Aliases.Empty;
    public Chosen Chosen { get; } = new();
    public IReadOnlyList<DriverRef> IncludedDrivers => [];
    public IReadOnlyList<FamilyRef> IncludedFamilies => [];
    public void Validate(ValidationContext ctx) { }
}

sealed class MalformedIdentityNode(string name, DriverRef? driver, FamilyRef? family) : IDeviceNode
{
    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => family!;
    public DriverRef Driver => driver!;
    public InitLevel Level => InitLevel.Bus;
    public SourceRef Source => new("malformed_id.cs", name);
    public IEnumerable<ResourceUse> Resources => [];
    public IEnumerable<StorageRequest> Storage => [];
    public CValue FamilyConfig => CNull.Value;
    public CValue HwConfig => CNull.Value;
    public void Validate(ValidationContext ctx) { }
}

sealed class CustomWindowsChip(IReadOnlyList<MemoryWindow> windows) : IChip
{
    public string Name => "CUSTOM_WIN_SOC";
    public string Architecture => "riscv";
    public IReadOnlyDictionary<string, string> Identity => NeutralStorageChip.Instance.Identity;
    public IReadOnlyList<MemoryWindow> MemoryWindows => windows;
    public IReadOnlyList<IProviderNode> Providers => NeutralStorageChip.Instance.Providers;
}

sealed class OptionalAliasCollidesBaseDeviceBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override string Name => "opt-alias-base-dev-collision";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices => [Gpio.Led("storage", H723.PB0.ActiveHigh())];
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024),
        OptionalAliases = [("storage", GpioFamily.Ref)]
    };
}

sealed class InvalidAliasOptionalityBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override string Name => "invalid-alias-optionality-board";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices => [Gpio.Led("led0", H723.PB0.ActiveHigh())];
    public override Aliases Aliases => [new AliasEntry("led", "led0", (AliasOptionality)99, new SourceRef("bad_opt.cs", "Aliases"))];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

sealed class NullReturningOverlayPolicy : IDtbCompilePolicy
{
    public AssemblyLoadContext HostLoadContext => AssemblyLoadContext.Default;
    public IReadOnlyList<string> AdditionalReferencePaths => [];
    public IPlatform? CreateBasePlatform(
        BoardDefinition baseBoard,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx,
        out IReadOnlyDictionary<IDeviceNode, IDeviceNode> originalToBoundMap)
    {
        var bp = BoardPlatform.TryCreate(baseBoard, isDerived: false, sourceFile, sourceRootDirectory, ctx);
        originalToBoundMap = bp?.OriginalToBoundMap
            ?? new Dictionary<IDeviceNode, IDeviceNode>(ReferenceEqualityComparer.Instance);
        return bp;
    }
    public void ValidateBasePlatformInto(IPlatform basePlatform, ValidationContext ctx)
    {
        if (basePlatform is BoardPlatform bp)
            bp.ValidateInto(ctx);
        else
            basePlatform.Validate(ctx);
    }
    public IReadOnlyList<IDeviceNode> CompileOverlayDevices(
        IPlatform basePlatform,
        IReadOnlyList<IDeviceNode> overlayDevices,
        Aliases overlayAliases,
        string overlayName,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx)
    {
        ctx.Error(new SourceRef(sourceFile, nameof(CompileOverlayDevices)), "OSCFG_VALUE_RANGE", "Recorded before null return.");
        return null!;
    }
    public void ValidateOverlay(
        IPlatform basePlatform,
        BoardDefinition baseBoard,
        IReadOnlyList<IDeviceNode> overlayDevices,
        Aliases overlayAliases,
        string overlayName,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx) { }
    public byte[]? ComputeEarlyBootFingerprint(
        BoardDefinition board,
        IPlatform platform,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx) => null;
}

sealed class MalformedReturningOverlayPolicy : IDtbCompilePolicy
{
    public AssemblyLoadContext HostLoadContext => AssemblyLoadContext.Default;
    public IReadOnlyList<string> AdditionalReferencePaths => [];
    public IPlatform? CreateBasePlatform(
        BoardDefinition baseBoard,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx,
        out IReadOnlyDictionary<IDeviceNode, IDeviceNode> originalToBoundMap)
    {
        var bp = BoardPlatform.TryCreate(baseBoard, isDerived: false, sourceFile, sourceRootDirectory, ctx);
        originalToBoundMap = bp?.OriginalToBoundMap
            ?? new Dictionary<IDeviceNode, IDeviceNode>(ReferenceEqualityComparer.Instance);
        return bp;
    }
    public void ValidateBasePlatformInto(IPlatform basePlatform, ValidationContext ctx)
    {
        if (basePlatform is BoardPlatform bp)
            bp.ValidateInto(ctx);
        else
            basePlatform.Validate(ctx);
    }
    public IReadOnlyList<IDeviceNode> CompileOverlayDevices(
        IPlatform basePlatform,
        IReadOnlyList<IDeviceNode> overlayDevices,
        Aliases overlayAliases,
        string overlayName,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx) => [new MalformedIdentityNode("bad_step4_drv", driver: null, family: LevelGraphNode.Fam)];
    public void ValidateOverlay(
        IPlatform basePlatform,
        BoardDefinition baseBoard,
        IReadOnlyList<IDeviceNode> overlayDevices,
        Aliases overlayAliases,
        string overlayName,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx) { }
    public byte[]? ComputeEarlyBootFingerprint(
        BoardDefinition board,
        IPlatform platform,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx) => null;
}

sealed class ThrowingRawOverlayNode : IDeviceNode
{
    public string Name => "throwing_raw";
    public IDeviceNode? Parent => null;
    public FamilyRef Family => LevelGraphNode.Fam;
    public DriverRef Driver => LevelGraphNode.Drv;
    public InitLevel Level => throw new InvalidDataException("Boom in Level getter");
    public SourceRef Source => new("throwing_raw.cs", "ThrowingRawOverlayNode");
    public IEnumerable<ResourceUse> Resources => [];
    public IEnumerable<StorageRequest> Storage => [];
    public CValue FamilyConfig => CNull.Value;
    public CValue HwConfig => CNull.Value;
    public void Validate(ValidationContext ctx) { }
}

sealed class BadAddressBitsChip(int bits) : IChip
{
    public string Name => "BAD_BITS_SOC";
    public string Architecture => "riscv";
    public int AddressBits => bits;
    public IReadOnlyDictionary<string, string> Identity => NeutralStorageChip.Instance.Identity;
    public IReadOnlyList<MemoryWindow> MemoryWindows => NeutralStorageChip.Instance.MemoryWindows;
    public IReadOnlyList<IProviderNode> Providers => NeutralStorageChip.Instance.Providers;
}

sealed record UnknownProviderOverlayNode : DeviceNode
{
    private static readonly Gpio ValidGpioTemplate = Gpio.Led("tpl_led", STM32H723ZGT6.Chip.PB0.ActiveHigh());
    private readonly IProviderNode provider;
    public UnknownProviderOverlayNode(string name, IProviderNode provider) : base(name, "unk_prov.cs", name)
    {
        this.provider = provider;
    }
    public override FamilyRef Family => ValidGpioTemplate.Family;
    public override DriverRef Driver => ValidGpioTemplate.Driver;
    public override InitLevel Level => ValidGpioTemplate.Level;
    public override IEnumerable<ResourceUse> Resources => [new ResourceUse(provider, CNull.Value, [])];
    public override CValue FamilyConfig => ValidGpioTemplate.FamilyConfig;
    public override CValue HwConfig => ValidGpioTemplate.HwConfig;
    public override void Validate(ValidationContext ctx) { }
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed class NullSymbolProviderNode : IProviderNode
{
    public string Symbol => null!;
    public string Header => "<null_sym.h>";
    public ResourceKind Kind => ResourceKind.Clock;
    public CType ConfigType => new("struct null_sym_cfg", Header);
}

sealed class ImposterNullConfigTypeProviderNode(string symbol) : IProviderNode
{
    public string Symbol => symbol;
    public string Header => "<imposter.h>";
    public ResourceKind Kind => ResourceKind.Clock;
    public CType ConfigType => null!;
}

sealed class DerivedBadProviderBoard(IProviderNode badProvider) : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1,
        Pll2M = 4, Pll2N = 200, Pll2P = 8, Pll2Q = 5, Pll2R = 2,
        Pll3M = 4, Pll3N = 100, Pll3P = 2, Pll3Q = 4, Pll3R = 10,
        SdmmcSource = SdmmcClockSource.Pll2R,
        FdcanSource = FdcanClockSource.Pll2Q,
        OspiSource = OspiClockSource.Pll2R,
        I2c1235Source = I2c1235ClockSource.Hsi,
        UsbSource = UsbClockSource.Hsi48,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override string Name => "derived-bad-provider";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices =>
    [
        new Uart("uart0", H723.USART1) { Tx = H723.PA9, Rx = H723.PA10 },
        new Sdmmc("sd0", H723.SDMMC2) { Ck = H723.PD6, Cmd = H723.PA0, Data = [H723.PB14, H723.PB15, H723.PG11, H723.PG12], CardDetect = H723.PD12.ActiveLow(), Media = SdmmcMediaPolicy.SdOnly },
        new UnknownProviderOverlayNode("bad_prov_dev", badProvider)
    ];
    public override Aliases Aliases => [Alias.Bind("debug", "uart0"), Alias.Bind("sdcard", "sd0")];
    public override Chosen Chosen => new() { Console = "uart0", Policies = [PosixVfs.Block("sd0")] };
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

sealed class ThrowingNameOverlay : OverlayDefinition
{
    public override string Name => throw new InvalidDataException("Boom in overlay Name");
    public override IEnumerable<IDeviceNode> GetDevices(BoardDefinition baseBoard) =>
        [new NeutralStorageNode("ov_ok", new StorageRequest("ok_o", 64u, 4u, "MAIN_RAM"))];
}

sealed class ThrowingOverlayPolicy(bool throwInCompile) : IDtbCompilePolicy
{
    public AssemblyLoadContext HostLoadContext => AssemblyLoadContext.Default;
    public IReadOnlyList<string> AdditionalReferencePaths => [];
    public IPlatform? CreateBasePlatform(
        BoardDefinition baseBoard,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx,
        out IReadOnlyDictionary<IDeviceNode, IDeviceNode> originalToBoundMap)
    {
        var bp = BoardPlatform.TryCreate(baseBoard, isDerived: false, sourceFile, sourceRootDirectory, ctx);
        originalToBoundMap = bp?.OriginalToBoundMap
            ?? new Dictionary<IDeviceNode, IDeviceNode>(ReferenceEqualityComparer.Instance);
        return bp;
    }
    public void ValidateBasePlatformInto(IPlatform basePlatform, ValidationContext ctx)
    {
        if (basePlatform is BoardPlatform bp)
            bp.ValidateInto(ctx);
        else
            basePlatform.Validate(ctx);
    }
    public IReadOnlyList<IDeviceNode> CompileOverlayDevices(
        IPlatform basePlatform,
        IReadOnlyList<IDeviceNode> overlayDevices,
        Aliases overlayAliases,
        string overlayName,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx)
    {
        if (throwInCompile)
            throw new ArgumentException("Boom in CompileOverlayDevices");
        return overlayDevices;
    }
    public void ValidateOverlay(
        IPlatform basePlatform,
        BoardDefinition baseBoard,
        IReadOnlyList<IDeviceNode> overlayDevices,
        Aliases overlayAliases,
        string overlayName,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx)
    {
        if (!throwInCompile)
            throw new InvalidDataException("Boom in ValidateOverlay");
    }
    public byte[]? ComputeEarlyBootFingerprint(
        BoardDefinition board,
        IPlatform platform,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx) => null;
}

sealed record ThrowingExtraConfigGpioNode : DeviceNode, IExtraConfigNode
{
    private static readonly Gpio ValidGpioTemplate = Gpio.Led("tpl_extra", STM32H723ZGT6.Chip.PB0.ActiveHigh());
    public ThrowingExtraConfigGpioNode(string name) : base(name, "throw_extra.cs", name) { }
    public override FamilyRef Family => ValidGpioTemplate.Family;
    public override DriverRef Driver => ValidGpioTemplate.Driver;
    public override InitLevel Level => ValidGpioTemplate.Level;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue FamilyConfig => ValidGpioTemplate.FamilyConfig;
    public override CValue HwConfig => ValidGpioTemplate.HwConfig;
    public IReadOnlyList<string> ExtraConfigSymbols => throw new ArgumentException("Boom in ExtraConfigSymbols");
    public override void Validate(ValidationContext ctx) { }
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed record ThrowingDmaBudgetNode : DeviceNode, IDmaRegionConsumer
{
    private static readonly Gpio ValidGpioTemplate = Gpio.Led("tpl_budget", STM32H723ZGT6.Chip.PB0.ActiveHigh());
    public ThrowingDmaBudgetNode(string name) : base(name, "throw_budget.cs", name) { }
    public override FamilyRef Family => ValidGpioTemplate.Family;
    public override DriverRef Driver => ValidGpioTemplate.Driver;
    public override InitLevel Level => ValidGpioTemplate.Level;
    public override IEnumerable<ResourceUse> Resources => [];
    public override CValue FamilyConfig => ValidGpioTemplate.FamilyConfig;
    public override CValue HwConfig => ValidGpioTemplate.HwConfig;
    public IReadOnlyList<DmaRegionBudget> DmaRegionBudgets => throw new ArgumentException("Boom in DmaRegionBudgets");
    public override void Validate(ValidationContext ctx) { }
    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);
}

sealed class ThrowingDmaBudgetBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override string Name => "throwing-dma-budget-board";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices => [new ThrowingDmaBudgetNode("bad_budget_dev")];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

enum PolicyHookBehavior
{
    NullRemap,
    ThrowInCreate,
    ThrowInValidateBase,
    ThrowInScopeBase,
    ThrowInScopeOverlay
}

sealed class HookProbeOverlayPolicy(PolicyHookBehavior behavior) : IDtbCompilePolicy
{
    public AssemblyLoadContext HostLoadContext => AssemblyLoadContext.Default;
    public IReadOnlyList<string> AdditionalReferencePaths => [];

    public IDisposable? EnterValidationScope(IPlatform platform, bool isOverlay)
    {
        if (!isOverlay && behavior == PolicyHookBehavior.ThrowInScopeBase)
            throw new ArgumentException("Boom in EnterValidationScope(base)");
        if (isOverlay && behavior == PolicyHookBehavior.ThrowInScopeOverlay)
            throw new InvalidDataException("Boom in EnterValidationScope(overlay)");
        return null;
    }

    public IPlatform? CreateBasePlatform(
        BoardDefinition baseBoard,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx,
        out IReadOnlyDictionary<IDeviceNode, IDeviceNode> originalToBoundMap)
    {
        if (behavior == PolicyHookBehavior.ThrowInCreate)
            throw new ArgumentException("Boom in CreateBasePlatform");
        var bp = BoardPlatform.TryCreate(baseBoard, isDerived: false, sourceFile, sourceRootDirectory, ctx);
        originalToBoundMap = behavior == PolicyHookBehavior.NullRemap
            ? null!
            : (bp?.OriginalToBoundMap ?? new Dictionary<IDeviceNode, IDeviceNode>(ReferenceEqualityComparer.Instance));
        return bp;
    }

    public void ValidateBasePlatformInto(IPlatform basePlatform, ValidationContext ctx)
    {
        if (behavior == PolicyHookBehavior.ThrowInValidateBase)
            throw new KeyNotFoundException("Boom in ValidateBasePlatformInto");
        if (basePlatform is BoardPlatform bp)
            bp.ValidateInto(ctx);
        else
            basePlatform.Validate(ctx);
    }

    public IReadOnlyList<IDeviceNode> CompileOverlayDevices(
        IPlatform basePlatform,
        IReadOnlyList<IDeviceNode> overlayDevices,
        Aliases overlayAliases,
        string overlayName,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx) => overlayDevices;

    public void ValidateOverlay(
        IPlatform basePlatform,
        BoardDefinition baseBoard,
        IReadOnlyList<IDeviceNode> overlayDevices,
        Aliases overlayAliases,
        string overlayName,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx) { }

    public byte[]? ComputeEarlyBootFingerprint(
        BoardDefinition board,
        IPlatform platform,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx) => null;
}

sealed class ThrowingClockPlan(bool throwArgEx) : IClockPlan
{
    public ulong SystemClockHz => 550_000_000UL;
    public CValue Config => throw (throwArgEx
        ? new ArgumentException("Boom in Clock.Config")
        : new InvalidDataException("Boom in Clock.Config"));
    public void Validate(ValidationContext ctx, IChip chip) { }
}

sealed class ThrowingClockConfigBoard(bool throwArgEx) : BoardDefinition
{
    public override string Name => "throwing-clock-config-board";
    public override IChip Chip => STM32H723ZGT6.Chip;
    public override IClockPlan Clock { get; } = new ThrowingClockPlan(throwArgEx);
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

sealed class NullSourceValidGpioNode(string name) : IDeviceNode
{
    private static readonly Gpio ValidTemplate = Gpio.Led("tpl_null_src", STM32H723ZGT6.Chip.PB0.ActiveHigh());
    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => ValidTemplate.Family;
    public DriverRef Driver => ValidTemplate.Driver;
    public InitLevel Level => ValidTemplate.Level;
    public SourceRef Source => null!;
    public IEnumerable<ResourceUse> Resources => [];
    public IEnumerable<StorageRequest> Storage => [];
    public CValue FamilyConfig => ValidTemplate.FamilyConfig;
    public CValue HwConfig => ValidTemplate.HwConfig;
    public void Validate(ValidationContext ctx) { }
}

sealed class NullSourceDeviceMainBoard : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override string Name => "null-source-main";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices => [new NullSourceValidGpioNode("null_src_led")];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

enum GraphBindThrowMode
{
    ThrowParent,
    ThrowDeclaredRefs,
    ThrowBindInvalidData,
    ThrowBindArgument,
    ThrowBindOnRemap
}

sealed class ThrowingGraphBindableNode(string name, GraphBindThrowMode mode, IDeviceNode? dep = null) : IDeviceNode, IBindableDeviceNode
{
    public string Name => name;
    public IDeviceNode? Parent => mode == GraphBindThrowMode.ThrowParent
        ? throw new InvalidDataException("Boom in graph Parent")
        : dep;
    public FamilyRef Family => LevelGraphNode.Fam;
    public DriverRef Driver => LevelGraphNode.Drv;
    public InitLevel Level => InitLevel.Bus;
    public SourceRef Source => new("graph_throw.cs", name);
    public IEnumerable<ResourceUse> Resources => [];
    public IEnumerable<StorageRequest> Storage => [];
    public CValue FamilyConfig => CNull.Value;
    public CValue HwConfig => CNull.Value;
    public void Validate(ValidationContext ctx) { }
    public IEnumerable<IDeviceNode> DeclaredReferences => mode == GraphBindThrowMode.ThrowDeclaredRefs
        ? throw new ArgumentException("Boom in graph DeclaredReferences")
        : (dep is not null ? [dep] : []);
    public IDeviceNode Bind(NodeBindContext ctx) => mode switch
    {
        GraphBindThrowMode.ThrowBindInvalidData => throw new InvalidDataException("Boom in graph Bind"),
        GraphBindThrowMode.ThrowBindArgument => throw new ArgumentException("Boom in graph Bind"),
        GraphBindThrowMode.ThrowBindOnRemap when ctx.IsRemapOnly => throw new InvalidDataException("Boom in graph RemapOnly.Bind"),
        _ => new ThrowingGraphBindableNode(name, mode, dep)
    };
}

sealed class AdditionalRefHostPolicy(IReadOnlyList<string> additionalRefs, AssemblyLoadContext? alc = null) : IDtbCompilePolicy
{
    public AssemblyLoadContext HostLoadContext => alc ?? AssemblyLoadContext.Default;
    public IReadOnlyList<string> AdditionalReferencePaths => additionalRefs;
    public IPlatform? CreateBasePlatform(
        BoardDefinition baseBoard,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx,
        out IReadOnlyDictionary<IDeviceNode, IDeviceNode> originalToBoundMap)
    {
        var bp = BoardPlatform.TryCreate(baseBoard, isDerived: false, sourceFile, sourceRootDirectory, ctx);
        originalToBoundMap = bp?.OriginalToBoundMap
            ?? new Dictionary<IDeviceNode, IDeviceNode>(ReferenceEqualityComparer.Instance);
        return bp;
    }
    public void ValidateBasePlatformInto(IPlatform basePlatform, ValidationContext ctx)
    {
        if (basePlatform is BoardPlatform bp)
            bp.ValidateInto(ctx);
        else
            basePlatform.Validate(ctx);
    }
    public IReadOnlyList<IDeviceNode> CompileOverlayDevices(
        IPlatform basePlatform,
        IReadOnlyList<IDeviceNode> overlayDevices,
        Aliases overlayAliases,
        string overlayName,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx) => overlayDevices;
    public void ValidateOverlay(
        IPlatform basePlatform,
        BoardDefinition baseBoard,
        IReadOnlyList<IDeviceNode> overlayDevices,
        Aliases overlayAliases,
        string overlayName,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx) { }
    public byte[]? ComputeEarlyBootFingerprint(
        BoardDefinition board,
        IPlatform platform,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx) => null;
}

sealed class STM32H723ZGT6BaseForPolicyTests : BoardDefinition
{
    private static readonly PartSelection H723 = STM32H723ZGT6.Chip;
    private static readonly H723ClockPlan Clk = new()
    {
        HseCrystalHz = 8_000_000, Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4, Pll1N = 275, Pll1P = 1, SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1, AhbDivider = 2, Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2
    };
    public override string Name => "h723-policy-base";
    public override IChip Chip => H723;
    public override IClockPlan Clock => Clk;
    public override IEnumerable<IDeviceNode> Devices => [Gpio.Led("base_led", H723.PB0.ActiveHigh())];
    public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
}

sealed class ThrowingCfgGpioNode(string name, bool throwHw, bool throwFam) : IDeviceNode
{
    private static readonly Gpio ValidTemplate = Gpio.Led("tpl_throw_cfg", STM32H723ZGT6.Chip.PB1.ActiveHigh());
    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => ValidTemplate.Family;
    public DriverRef Driver => ValidTemplate.Driver;
    public InitLevel Level => ValidTemplate.Level;
    public SourceRef Source => new("throw_cfg.cs", name);
    public IEnumerable<ResourceUse> Resources => [];
    public IEnumerable<StorageRequest> Storage => [];
    public CValue FamilyConfig => throwFam
        ? throw new ArgumentException("Boom in FamilyConfig")
        : ValidTemplate.FamilyConfig;
    public CValue HwConfig => throwHw
        ? throw new InvalidDataException("Boom in HwConfig")
        : ValidTemplate.HwConfig;
    public void Validate(ValidationContext ctx) { }
}

sealed class NullResStorageGpioNode(string name) : IDeviceNode
{
    private static readonly Gpio ValidTemplate = Gpio.Led("tpl_null_rs", STM32H723ZGT6.Chip.PB2.ActiveHigh());
    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => ValidTemplate.Family;
    public DriverRef Driver => ValidTemplate.Driver;
    public InitLevel Level => ValidTemplate.Level;
    public SourceRef Source => new("null_rs.cs", name);
    public IEnumerable<ResourceUse> Resources => null!;
    public IEnumerable<StorageRequest> Storage => null!;
    public CValue FamilyConfig => ValidTemplate.FamilyConfig;
    public CValue HwConfig => ValidTemplate.HwConfig;
    public void Validate(ValidationContext ctx) { }
}

sealed class NullStorageItemGpioNode(string name) : IDeviceNode
{
    private static readonly Gpio ValidTemplate = Gpio.Led("tpl_null_st", STM32H723ZGT6.Chip.PB3.ActiveHigh());
    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => ValidTemplate.Family;
    public DriverRef Driver => ValidTemplate.Driver;
    public InitLevel Level => ValidTemplate.Level;
    public SourceRef Source => new("null_st.cs", name);
    public IEnumerable<ResourceUse> Resources => [];
    public IEnumerable<StorageRequest> Storage => [null!];
    public CValue FamilyConfig => ValidTemplate.FamilyConfig;
    public CValue HwConfig => ValidTemplate.HwConfig;
    public void Validate(ValidationContext ctx) { }
}

sealed class NullResStorageFamilyNode(string name, FamilyRef family) : IDeviceNode
{
    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => family;
    public DriverRef Driver => LevelGraphNode.Drv;
    public InitLevel Level => InitLevel.Bus;
    public SourceRef Source => new("null_rs_fam.cs", name);
    public IEnumerable<ResourceUse> Resources => null!;
    public IEnumerable<StorageRequest> Storage => null!;
    public CValue FamilyConfig => CNull.Value;
    public CValue HwConfig => CNull.Value;
    public void Validate(ValidationContext ctx) { }
}

sealed class NullStorageItemFamilyNode(string name, FamilyRef family) : IDeviceNode
{
    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => family;
    public DriverRef Driver => LevelGraphNode.Drv;
    public InitLevel Level => InitLevel.Bus;
    public SourceRef Source => new("null_st_fam.cs", name);
    public IEnumerable<ResourceUse> Resources => [];
    public IEnumerable<StorageRequest> Storage => [null!];
    public CValue FamilyConfig => CNull.Value;
    public CValue HwConfig => CNull.Value;
    public void Validate(ValidationContext ctx) { }
}

sealed class RawDevicesPlatform(IChip chip, IReadOnlyList<IDeviceNode> devices) : IPlatform
{
    public string BoardName => "raw-devices-plat";
    public bool IsDerived => false;
    public bool IsCompiled => true;
    public SourceRef? Source => null;
    public IChip Chip => chip;
    public IClockPlan Clock { get; } = new NeutralStorageClock();
    public FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x08000000, 16 * 1024) };
    public IReadOnlyList<IDeviceNode> Devices => devices;
    public IReadOnlyList<IProviderNode> Providers => chip.Providers;
    public IReadOnlyList<MemoryWindow> MemoryWindows => chip.MemoryWindows;
    public Aliases Aliases => Aliases.Empty;
    public Chosen Chosen { get; } = new();
    public IReadOnlyList<DriverRef> IncludedDrivers => [];
    public IReadOnlyList<FamilyRef> IncludedFamilies => [];
    public void Validate(ValidationContext ctx) { }
}

sealed class NullSourceI2cBusNode(string name, uint maxSessions) : II2cBus
{
    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => I2cFamily.Ref;
    public DriverRef Driver => LevelGraphNode.Drv;
    public InitLevel Level => InitLevel.Bus;
    public SourceRef Source => null!;
    public IEnumerable<ResourceUse> Resources => [];
    public IEnumerable<StorageRequest> Storage => [];
    public CValue FamilyConfig => CNull.Value;
    public CValue HwConfig => CNull.Value;
    public uint SpeedHz => 400_000u;
    public uint MaxSessions => maxSessions;
    public bool AutoRecover => true;
    public ResourceKey ClaimSlaveAddress(ushort addr, SourceRef owner) => new("i2c-addr", $"{name}:{addr}");
    public void ValidateSlave(ushort addr, uint maxHz, SourceRef owner, ValidationContext ctx) { }
    public void ValidateSlaveRange(ushort baseAddr, uint addrCount, uint maxHz, SourceRef owner, ValidationContext ctx) { }
    public void Validate(ValidationContext ctx) { }
}

sealed class MinimalI2cSlaveNode(string name, II2cBus parent, uint sessions) : II2cDeviceNode
{
    public string Name => name;
    public IDeviceNode? Parent => parent;
    public FamilyRef Family => LevelGraphNode.Fam;
    public DriverRef Driver => LevelGraphNode.Drv;
    public InitLevel Level => InitLevel.External;
    public SourceRef Source => new("i2c_slave.cs", name);
    public IEnumerable<ResourceUse> Resources => [];
    public IEnumerable<StorageRequest> Storage => [];
    public CValue FamilyConfig => CNull.Value;
    public CValue HwConfig => CNull.Value;
    public uint RequiredI2cSessions => sessions;
    public void Validate(ValidationContext ctx) { }
}

sealed class NullSourceDisplayNode(string name, uint pixelClockHz, DisplayPixelFormat format) : IDisplayNode
{
    public string Name => name;
    public IDeviceNode? Parent => null;
    public FamilyRef Family => DisplayFamily.Ref;
    public DriverRef Driver => LevelGraphNode.Drv;
    public InitLevel Level => InitLevel.Bus;
    public SourceRef Source => null!;
    public IEnumerable<ResourceUse> Resources => [];
    public IEnumerable<StorageRequest> Storage => [];
    public CValue FamilyConfig => CNull.Value;
    public CValue HwConfig => CNull.Value;
    public ushort Width => 1024;
    public ushort Height => 600;
    public uint PixelClockHz => pixelClockHz;
    public DisplayPixelFormat DefaultFormat => format;
    public bool UsesHardwareScanout => true;
    public DisplayBacklight Backlight => DisplayBacklight.None;
    public IGpioNode? ResetPin => null;
    public uint DefaultBrightnessPpm => 800_000u;
    public uint DefaultBackgroundRgb888 => 0u;
    public ushort ResetPulseMs => 10;
    public ushort ResetSettleMs => 120;
    public byte PowerOnBlankFrames => 2;
    public byte MaxLayers => 1;
    public void Validate(ValidationContext ctx) { }
}
