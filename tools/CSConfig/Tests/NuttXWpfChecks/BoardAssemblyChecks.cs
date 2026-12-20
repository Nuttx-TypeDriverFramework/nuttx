using System.Diagnostics;
using System.IO;
using System.Text;
using System.Text.Json;
using CSConfig.Hardware;
using CSConfig.Hosting;
using CSConfig.NuttX;

internal static class BoardAssemblyChecks
{
    public static void Run(string cliDllPath)
    {
        string repoRoot = FindRepoRoot();
        string tempRoot = Path.Combine(Path.GetTempPath(), "csconfig-board-dll-checks-" + Guid.NewGuid().ToString("N")[..10]);
        Directory.CreateDirectory(tempRoot);
        try
        {
            string h7Proj = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "host", "Stm32H7Host.csproj");
            string lvglProj = Path.Combine(repoRoot, "modules", "LVGL", "lvgl", "host", "LVGL.lvgl.csproj");
            string at24Proj = Path.Combine(repoRoot, "modules", "Memory", "devices", "at24cxx", "host", "Memory.at24cxx.csproj");
            string panelsProj = Path.Combine(repoRoot, "modules", "Panels", "presets", "host", "Panels.presets.csproj");
            string dotnetProj = Path.Combine(repoRoot, "modules", "DotNet", "typed-sdk", "host", "DotNet.typed-sdk.csproj");

            string minimalDll = BuildTestBoardProject(
                tempRoot,
                "TestBoardMinimal",
                [h7Proj, lvglProj, at24Proj, panelsProj, dotnetProj],
                BuildBoardSource(
                    className: "TestBoardMinimal",
                    includeAt24cxx: false,
                    includeLvgl: false));

            string fullDll = BuildTestBoardProject(
                tempRoot,
                "TestBoardWithLvglAndEeprom",
                [h7Proj, lvglProj, at24Proj, panelsProj, dotnetProj],
                BuildBoardSource(
                    className: "TestBoardWithLvglAndEeprom",
                    includeAt24cxx: true,
                    includeLvgl: true));

            string dupKernelDll = BuildTestBoardProject(
                tempRoot,
                "TestBoardDupKernel",
                [h7Proj, lvglProj, at24Proj, panelsProj, dotnetProj],
                BuildBoardSource(
                    className: "TestBoardDupKernel",
                    includeAt24cxx: false,
                    includeLvgl: false,
                    duplicateKernel: true));

            string wrongChipDll = BuildTestBoardProject(
                tempRoot,
                "TestBoardWrongChipKernel",
                [h7Proj, lvglProj, at24Proj, panelsProj, dotnetProj],
                BuildBoardSource(
                    className: "TestBoardWrongChipKernel",
                    includeAt24cxx: false,
                    includeLvgl: false,
                    wrongChipKernel: true));

            // 1. LoadFromBoardAssembly + CollectActiveModuleIds: referenced but NOT new'd -> NOT active
            var minimalProfile = BoardTreeLoader.LoadFromBoardAssembly(minimalDll);
            Require(minimalProfile.BoardId == "TestBoardMinimal",
                $"Expected BoardId 'TestBoardMinimal', got '{minimalProfile.BoardId}'.");
            Require(minimalProfile.ActiveModules.Contains("ST.stm32h7", StringComparer.Ordinal),
                "Minimal board must activate ST.stm32h7.");
            Require(minimalProfile.ActiveModules.Contains("NuttX.kernel", StringComparer.Ordinal),
                "Minimal board must activate NuttX.kernel.");
            Require(minimalProfile.ActiveModules.Contains("NuttX.apps", StringComparer.Ordinal),
                "Minimal board must activate NuttX.apps.");
            Require(!minimalProfile.ActiveModules.Contains("LVGL.lvgl", StringComparer.Ordinal),
                "Minimal board referenced LVGL.lvgl without 'new' and must NOT activate it.");
            Require(!minimalProfile.ActiveModules.Contains("Memory.at24cxx", StringComparer.Ordinal),
                "Minimal board referenced Memory.at24cxx without 'new' and must NOT activate it.");
            Require(!minimalProfile.ActiveModules.Contains("DotNet.typed-sdk", StringComparer.Ordinal),
                "Minimal board referenced DotNet.typed-sdk without 'new' and must NOT activate it.");
            Require(!minimalProfile.ActiveModules.Contains("Stm32H7Host", StringComparer.Ordinal),
                "Minimal board must resolve SoC peripheral nodes to canonical 'ST.stm32h7', never assembly name 'Stm32H7Host'.");
            Console.WriteLine("BoardAssemblyChecks: minimal board ActiveModules = [" + string.Join(", ", minimalProfile.ActiveModules) + "]");

            // 2. LoadFromBoardAssembly + CollectActiveModuleIds: new'd -> active
            var fullProfile = BoardTreeLoader.LoadFromBoardAssembly(fullDll);
            Require(fullProfile.ActiveModules.Contains("ST.stm32h7", StringComparer.Ordinal),
                "Full board must activate ST.stm32h7.");
            Require(fullProfile.ActiveModules.Contains("NuttX.kernel", StringComparer.Ordinal),
                "Full board must activate NuttX.kernel.");
            Require(fullProfile.ActiveModules.Contains("NuttX.apps", StringComparer.Ordinal),
                "Full board must activate NuttX.apps.");
            Require(fullProfile.ActiveModules.Contains("LVGL.lvgl", StringComparer.Ordinal),
                "Full board instantiated new Lvgl(...) and MUST activate LVGL.lvgl.");
            Require(fullProfile.ActiveModules.Contains("Memory.at24cxx", StringComparer.Ordinal),
                "Full board instantiated new At24cxx(...) and MUST activate Memory.at24cxx.");
            Require(!fullProfile.ActiveModules.Contains("DotNet.typed-sdk", StringComparer.Ordinal),
                "Full board did NOT instantiate DotNetTypedSdk and must NOT activate DotNet.typed-sdk.");
            Console.WriteLine("BoardAssemblyChecks: full board ActiveModules = [" + string.Join(", ", fullProfile.ActiveModules) + "]");

            // 3. Kernel & chip uniqueness validation
            RequireThrowsTopology(
                () => BoardTreeLoader.LoadFromBoardAssembly(dupKernelDll),
                "at most one kernel module instance");
            RequireThrowsTopology(
                () => BoardTreeLoader.LoadFromBoardAssembly(wrongChipDll),
                "does not match board chip");
            Console.WriteLine("BoardAssemblyChecks: kernel & chip uniqueness validation passed.");

            // 4. ConfigWorkspace with --board-dll filters CSConfig.cs menus by ActiveModules and exports NUTTX_HARDWARE_ACTIVE_MODULES
            string inputsJson = WriteTestInputsJson(repoRoot, tempRoot);

            string wsMinimal = Path.Combine(tempRoot, "ws-minimal");
            var sessionMinimal = NuttXWorkspaceService.Instance.ConfigureSelected(wsMinimal, inputsJson, resetOnProfileChange: true, boardDllPath: minimalDll);
            var modelMinimal = sessionMinimal.LoadModel(out _);
            Require(!HasSymbol(modelMinimal, "LVGL"),
                "Minimal workspace with --board-dll must NOT load LVGL.lvgl/CSConfig.cs symbols.");
            Require(!HasSymbol(modelMinimal, "AT24CXX"),
                "Minimal workspace with --board-dll must NOT load Memory.at24cxx/CSConfig.cs symbols.");
            Require(!HasSymbol(modelMinimal, "DOTNET_TYPED_SDK"),
                "Minimal workspace with --board-dll must NOT load DotNet.typed-sdk/CSConfig.cs symbols.");

            string wsFull = Path.Combine(tempRoot, "ws-full");
            var sessionFull = NuttXWorkspaceService.Instance.ConfigureSelected(wsFull, inputsJson, resetOnProfileChange: true, boardDllPath: fullDll);
            var modelFull = sessionFull.LoadModel(out _);
            Require(HasSymbol(modelFull, "LVGL"),
                "Full workspace with --board-dll MUST load LVGL.lvgl/CSConfig.cs symbols.");
            Require(HasSymbol(modelFull, "AT24CXX"),
                "Full workspace with --board-dll MUST load Memory.at24cxx/CSConfig.cs symbols.");
            Require(!HasSymbol(modelFull, "DOTNET_TYPED_SDK"),
                "Full workspace with --board-dll must still exclude uninstantiated DotNet.typed-sdk/CSConfig.cs symbols.");

            var hwFull = NuttXHardwareLoader.Instance.LoadFromWorkspace(sessionFull)
                ?? throw new InvalidOperationException("LoadFromWorkspace returned null for --board-dll workspace.");
            NuttXFirmwareGenerator.Instance.Generate(new FirmwareGenerationRequest(sessionFull, modelFull, hwFull));
            string hwCmakeText = File.ReadAllText(Path.Combine(wsFull, "hardware.cmake"));
            Require(hwCmakeText.Contains("NUTTX_HARDWARE_ACTIVE_MODULES", StringComparison.Ordinal) &&
                    hwCmakeText.Contains("LVGL.lvgl", StringComparison.Ordinal) &&
                    hwCmakeText.Contains("Memory.at24cxx", StringComparison.Ordinal),
                "hardware.cmake must export NUTTX_HARDWARE_ACTIVE_MODULES with active module IDs.");
            string activeModFile = Path.Combine(sessionFull.GeneratedOutputDirectory, "active_modules.txt");
            Require(File.Exists(activeModFile) &&
                    File.ReadAllLines(activeModFile).Contains("LVGL.lvgl", StringComparer.Ordinal),
                "generated/typed/active_modules.txt must list LVGL.lvgl.");
            Console.WriteLine("BoardAssemblyChecks: ConfigWorkspace --board-dll menu filtering and hardware.cmake export passed.");

            // 5. CLI compile-dtb --board-dll <path> --output <out.dtb>
            string outDtb = Path.Combine(tempRoot, "minimal.dtb");
            RunProcess(
                "dotnet",
                [cliDllPath, "--host", typeof(NuttXHostAdapter).Assembly.Location, "compile-dtb", "--board-dll", minimalDll, "--output", outDtb],
                tempRoot);
            Require(File.Exists(outDtb), "compile-dtb --board-dll did not create output .dtb file.");
            byte[] dtbBytes = File.ReadAllBytes(outDtb);
            Require(dtbBytes.Length >= 40 &&
                    dtbBytes[0] == 0xD0 && dtbBytes[1] == 0x0D && dtbBytes[2] == 0xFE && dtbBytes[3] == 0xED,
                "compile-dtb --board-dll output does not start with valid FDT magic 0xd00dfeed.");
            string decodedJson = FdtDecoder.DecodeToJson(dtbBytes);
            Require(decodedJson.Contains("TestBoardMinimal", StringComparison.Ordinal),
                "Decoded DTB JSON does not contain board name TestBoardMinimal.");
            Console.WriteLine($"BoardAssemblyChecks: compile-dtb --board-dll produced valid {dtbBytes.Length}-byte FDT.");

            // 6. CLI compile-dtb --board-dll must reject --sdk and --ref (fail-closed)
            RequireProcessFails(
                "dotnet",
                [cliDllPath, "--host", typeof(NuttXHostAdapter).Assembly.Location, "compile-dtb", "--board-dll", minimalDll, "--sdk", tempRoot, "--output", outDtb],
                tempRoot,
                "--sdk");
            RequireProcessFails(
                "dotnet",
                [cliDllPath, "--host", typeof(NuttXHostAdapter).Assembly.Location, "compile-dtb", "--board-dll", minimalDll, "--ref", minimalDll, "--output", outDtb],
                tempRoot,
                "--ref");
            Console.WriteLine("BoardAssemblyChecks: compile-dtb --board-dll fail-closed rejection of --sdk/--ref passed.");

            // 7. DerivedBoards + Firmware.AlsoSupport activation in CollectActiveModuleIds
            string derivedAndAlsoSupportDll = BuildTestBoardProject(
                tempRoot,
                "TestBoardAlsoSupportAndDerived",
                [h7Proj, lvglProj, at24Proj, panelsProj, dotnetProj],
                BuildAlsoSupportAndDerivedSource());
            var derivedProfile = BoardTreeLoader.LoadFromBoardAssembly(derivedAndAlsoSupportDll);
            Require(derivedProfile.ActiveModules.Contains("Memory.at24cxx", StringComparer.Ordinal),
                "Firmware.AlsoSupport(At24cxx.DriverRef) must activate Memory.at24cxx even when main board has no At24cxx instance.");
            Require(derivedProfile.ActiveModules.Contains("LVGL.lvgl", StringComparer.Ordinal),
                "DerivedBoard instantiating new Lvgl(...) must activate LVGL.lvgl in ActiveModules.");
            Require(!derivedProfile.ActiveModules.Contains("DotNet.typed-sdk", StringComparer.Ordinal),
                "Unreferenced DotNet.typed-sdk must remain inactive.");
            Console.WriteLine("BoardAssemblyChecks: DerivedBoards + Firmware.AlsoSupport activation passed.");

            // 8. IServiceModuleNode.ReferencedDevices missing from board.Devices must fail with OSCFG_TOPOLOGY
            string missingRefDevDll = BuildTestBoardProject(
                tempRoot,
                "TestBoardMissingLvglDisplay",
                [h7Proj, lvglProj, at24Proj, panelsProj, dotnetProj],
                BuildBoardSource(
                    className: "TestBoardMissingLvglDisplay",
                    includeAt24cxx: false,
                    includeLvgl: true,
                    omitDisplayFromDevices: true));
            RequireThrowsTopology(
                () => BoardTreeLoader.LoadFromBoardAssembly(missingRefDevDll),
                "not declared in board");
            Console.WriteLine("BoardAssemblyChecks: IServiceModuleNode.ReferencedDevices missing-device rejection passed.");

            // 9. SdkAssemblyLoadContext dependency DLL change refreshes cache & holds zero Windows file lock
            VerifyDependencyDllCacheRefreshAndNoFileLock(tempRoot, [h7Proj, panelsProj]);
            Console.WriteLine("BoardAssemblyChecks: dependency DLL cache refresh & zero-lock rebuild passed.");
        }
        finally
        {
            TryDeleteDirectory(tempRoot);
        }
    }

    private static string BuildTestBoardProject(
        string tempRoot,
        string projectName,
        IReadOnlyList<string> projectReferences,
        string boardCsSource)
    {
        string projDir = Path.Combine(tempRoot, projectName);
        Directory.CreateDirectory(projDir);
        string csprojPath = Path.Combine(projDir, projectName + ".csproj");
        var refsXml = new StringBuilder();
        foreach (string r in projectReferences)
            refsXml.AppendLine($"    <ProjectReference Include=\"{r}\" />");

        File.WriteAllText(csprojPath, $"""
            <Project Sdk="Microsoft.NET.Sdk">
              <PropertyGroup>
                <TargetFramework>net10.0</TargetFramework>
                <Nullable>enable</Nullable>
                <ImplicitUsings>enable</ImplicitUsings>
              </PropertyGroup>
              <ItemGroup>
            {refsXml}  </ItemGroup>
            </Project>
            """, new UTF8Encoding(false));

        File.WriteAllText(Path.Combine(projDir, "Board.cs"), boardCsSource, new UTF8Encoding(false));

        RunProcess("dotnet", ["build", csprojPath, "--nologo", "-v", "q"], projDir);
        string dllPath = Path.Combine(projDir, "bin", "Debug", "net10.0", projectName + ".dll");
        Require(File.Exists(dllPath), $"Built board DLL not found: {dllPath}");
        return dllPath;
    }

    private static string BuildBoardSource(
        string className,
        bool includeAt24cxx,
        bool includeLvgl,
        bool duplicateKernel = false,
        bool wrongChipKernel = false,
        bool omitDisplayFromDevices = false)
    {
        string at24Decl = includeAt24cxx
            ? """
                    var i2c4 = new I2c("i2c4", mcu.I2C4)
                    {
                        Scl = mcu.PD12, Sda = mcu.PD13, SpeedHz = 400_000,
                        Devices =
                        [
                            new At24cxx("eeprom0") { Spec = At24cxxSpec.BL24C16F }
                        ]
                    };
            """
            : string.Empty;

        string devicesList = omitDisplayFromDevices
            ? "[uart0]"
            : includeAt24cxx
                ? "[uart0, lcd0, i2c4]"
                : "[uart0, lcd0]";

        string aliasesList = omitDisplayFromDevices
            ? """[Alias.Required("console", "uart0")]"""
            : """[Alias.Required("console", "uart0"), Alias.Required("lcd", "lcd0")]""";

        string modulesList;
        if (duplicateKernel)
        {
            modulesList = "[kernel, new NuttXKernel(mcu), apps]";
        }
        else if (wrongChipKernel)
        {
            modulesList = "[new NuttXKernel(ST.STM32.STM32H7.STM32H723.STM32H723ZGT6.Chip), apps]";
        }
        else if (includeLvgl)
        {
            modulesList = "[kernel, apps, new Lvgl(kernel, lcd0)]";
        }
        else
        {
            modulesList = "[kernel, apps]";
        }

        return $$"""
            using CSConfig.Hardware;
            using CSConfig.NuttX;
            using CSConfig.NuttX.Families;
            using LVGL;
            using Memory.Devices.At24cxx;
            using Panels.Presets;
            using ST.STM32.STM32H7;
            using ST.STM32.STM32H7.Host;
            using ST.STM32.STM32H7.STM32H743;

            namespace TestBoards;

            public sealed class {{className}} : BoardDefinition
            {
                private readonly PartSelection mcu;
                private readonly H743ClockPlan clock;
                private readonly IDeviceNode[] devices;
                private readonly IModuleNode[] modules;

                public {{className}}()
                {
                    mcu = STM32H743XIH6.Chip;
                    clock = new H743ClockPlan
                    {
                        HseCrystalHz = 25_000_000,
                        SupplyMode = H743SupplyMode.LdoOnly,
                        Pll1Source = Pll1ClockSource.HseCrystal,
                        Pll1M = 5, Pll1N = 192, Pll1P = 2, Pll1Q = 4,
                        SystemSource = SystemClockSource.Pll1P,
                        CpuDivider = 1, AhbDivider = 2,
                        Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2,
                        I2c4Source = I2c4ClockSource.Hsi,
                    };

                    var kernel = new NuttXKernel(mcu);
                    var apps = new NuttXApps(kernel);

                    var uart0 = new Uart("uart0", mcu.USART1)
                    {
                        Tx = mcu.PA9, Rx = mcu.PA10,
                    };

                    var lcd0 = new Ltdc("lcd0", mcu.LTDC)
                    {
                        Panel = RgbPanels.Wks70Wsv078Wct,
                        Pins = new LtdcPins
                        {
                            Red   = [mcu.PI15, mcu.PJ0,  mcu.PJ1,  mcu.PJ2,  mcu.PJ3,  mcu.PJ4,  mcu.PJ5,  mcu.PJ6],
                            Green = [mcu.PJ7,  mcu.PJ8,  mcu.PJ9,  mcu.PJ10, mcu.PJ11, mcu.PK0,  mcu.PK1,  mcu.PK2],
                            Blue  = [mcu.PJ12, mcu.PJ13, mcu.PJ14, mcu.PJ15, mcu.PK3,  mcu.PK4,  mcu.PK5,  mcu.PK6],
                            Pclk = mcu.PI14, Hsync = mcu.PI12, Vsync = mcu.PI13, Den = mcu.PK7,
                        },
                    };
            {{at24Decl}}
                    devices = {{devicesList}};
                    modules = {{modulesList}};
                }

                public override string Name => "{{className}}";
                public override IChip Chip => mcu;
                public override IClockPlan Clock => clock;
                public override IEnumerable<IDeviceNode> Devices => devices;
                public override IEnumerable<IModuleNode> Modules => modules;
                public override Aliases Aliases => {{aliasesList}};
                public override Chosen Chosen => new() { Console = "uart0" };
                public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x081E0000, 128 * 1024) };
            }
            """;
    }

    private static string WriteTestInputsJson(string repoRoot, string tempRoot)
    {
        string baseline = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h743xi", "configs", "nsh.csconfig");
        string h7Root = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7");
        string lvglRoot = Path.Combine(repoRoot, "modules", "LVGL", "lvgl");
        string at24Root = Path.Combine(repoRoot, "modules", "Memory", "devices", "at24cxx");
        string dotnetRoot = Path.Combine(repoRoot, "modules", "DotNet", "typed-sdk");

        var payload = new
        {
            nuttxRoot = Path.Combine(repoRoot, "nuttx"),
            appsRoot = Path.Combine(repoRoot, "apps"),
            board = new
            {
                id = "ICS.testboard",
                profile = "nsh",
                baseline
            },
            modules = new object[]
            {
                new
                {
                    id = "ST.stm32h7",
                    kind = "soc",
                    version = "1.0.0",
                    root = h7Root,
                    manifest = Path.Combine(h7Root, "module.json"),
                    cmakeTarget = "arch"
                },
                new
                {
                    id = "LVGL.lvgl",
                    kind = "service",
                    version = "9.6.1",
                    root = lvglRoot,
                    manifest = Path.Combine(lvglRoot, "module.json"),
                    cmakeTarget = "LVGL::lvgl"
                },
                new
                {
                    id = "Memory.at24cxx",
                    kind = "driver",
                    version = "1.0.0",
                    root = at24Root,
                    manifest = Path.Combine(at24Root, "module.json"),
                    cmakeTarget = "Memory::at24cxx"
                },
                new
                {
                    id = "DotNet.typed-sdk",
                    kind = "service",
                    version = "1.0.0",
                    root = dotnetRoot,
                    manifest = Path.Combine(dotnetRoot, "module.json"),
                    cmakeTarget = "DotNet::typed-sdk"
                }
            }
        };

        string path = Path.Combine(tempRoot, "csconfig-inputs.json");
        File.WriteAllText(path, JsonSerializer.Serialize(payload, new JsonSerializerOptions { WriteIndented = true }), new UTF8Encoding(false));
        return path;
    }

    private static string FindRepoRoot()
    {
        for (string? cur = Directory.GetCurrentDirectory(); !string.IsNullOrWhiteSpace(cur); cur = Path.GetDirectoryName(cur))
        {
            if (File.Exists(Path.Combine(cur, "nuttx", "CSConfig.cs")) && Directory.Exists(Path.Combine(cur, "modules")))
                return cur;
        }
        for (string? cur = AppContext.BaseDirectory; !string.IsNullOrWhiteSpace(cur); cur = Path.GetDirectoryName(cur))
        {
            if (File.Exists(Path.Combine(cur, "nuttx", "CSConfig.cs")) && Directory.Exists(Path.Combine(cur, "modules")))
                return cur;
        }
        throw new DirectoryNotFoundException("Cannot locate repository root containing nuttx/CSConfig.cs and modules/.");
    }

    private static void RunProcess(string fileName, IReadOnlyList<string> arguments, string workingDirectory)
    {
        var psi = new ProcessStartInfo(fileName)
        {
            WorkingDirectory = workingDirectory,
            UseShellExecute = false,
            RedirectStandardOutput = true,
            RedirectStandardError = true
        };
        foreach (string arg in arguments)
            psi.ArgumentList.Add(arg);

        using var proc = Process.Start(psi) ?? throw new InvalidOperationException($"Failed to start {fileName}");
        string stdout = proc.StandardOutput.ReadToEnd();
        string stderr = proc.StandardError.ReadToEnd();
        proc.WaitForExit();
        if (proc.ExitCode != 0)
        {
            throw new InvalidOperationException(
                $"{fileName} {string.Join(" ", arguments)} exited with code {proc.ExitCode}.\nSTDOUT:\n{stdout}\nSTDERR:\n{stderr}");
        }
    }

    private static bool HasSymbol(CSConfig.Runtime.ConvertedConfig model, string name)
    {
        try
        {
            _ = model.Find(name);
            return true;
        }
        catch (KeyNotFoundException)
        {
            return false;
        }
    }

    private static void Require(bool condition, string message)
    {
        if (!condition)
            throw new InvalidOperationException(message);
    }

    private static void RequireThrowsTopology(Action action, string expectedSubstring)
    {
        try
        {
            action();
        }
        catch (InvalidDataException ex) when (
            ex.Message.Contains("OSCFG_TOPOLOGY", StringComparison.Ordinal) &&
            ex.Message.Contains(expectedSubstring, StringComparison.OrdinalIgnoreCase))
        {
            return;
        }

        throw new InvalidOperationException($"Expected InvalidDataException containing OSCFG_TOPOLOGY and '{expectedSubstring}'.");
    }

    private static void RequireProcessFails(
        string fileName,
        IReadOnlyList<string> arguments,
        string workingDirectory,
        string expectedOutputSubstring)
    {
        var psi = new ProcessStartInfo(fileName)
        {
            WorkingDirectory = workingDirectory,
            UseShellExecute = false,
            RedirectStandardOutput = true,
            RedirectStandardError = true
        };
        foreach (string arg in arguments)
            psi.ArgumentList.Add(arg);

        using var proc = Process.Start(psi) ?? throw new InvalidOperationException($"Failed to start {fileName}");
        string stdout = proc.StandardOutput.ReadToEnd();
        string stderr = proc.StandardError.ReadToEnd();
        proc.WaitForExit();
        string combined = stdout + "\n" + stderr;
        Require(proc.ExitCode != 0 && combined.Contains(expectedOutputSubstring, StringComparison.OrdinalIgnoreCase),
            $"Expected non-zero exit containing '{expectedOutputSubstring}', got exit={proc.ExitCode}.\n{combined}");
    }

    private static string BuildAlsoSupportAndDerivedSource() =>
        """
        using CSConfig.Hardware;
        using CSConfig.NuttX;
        using CSConfig.NuttX.Families;
        using LVGL;
        using Memory.Devices.At24cxx;
        using Panels.Presets;
        using ST.STM32.STM32H7;
        using ST.STM32.STM32H7.Host;
        using ST.STM32.STM32H7.STM32H743;

        namespace TestBoards;

        public class TestBoardAlsoSupportAndDerived : BoardDefinition
        {
            protected readonly PartSelection mcu;
            protected readonly H743ClockPlan clock;
            protected readonly NuttXKernel kernel;
            protected readonly NuttXApps apps;
            protected readonly Uart uart0;
            protected readonly Ltdc lcd0;

            public TestBoardAlsoSupportAndDerived()
            {
                mcu = STM32H743XIH6.Chip;
                clock = new H743ClockPlan
                {
                    HseCrystalHz = 25_000_000,
                    SupplyMode = H743SupplyMode.LdoOnly,
                    Pll1Source = Pll1ClockSource.HseCrystal,
                    Pll1M = 5, Pll1N = 192, Pll1P = 2, Pll1Q = 4,
                    SystemSource = SystemClockSource.Pll1P,
                    CpuDivider = 1, AhbDivider = 2,
                    Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2,
                    I2c4Source = I2c4ClockSource.Hsi,
                };

                kernel = new NuttXKernel(mcu);
                apps = new NuttXApps(kernel);

                uart0 = new Uart("uart0", mcu.USART1)
                {
                    Tx = mcu.PA9, Rx = mcu.PA10,
                };

                lcd0 = new Ltdc("lcd0", mcu.LTDC)
                {
                    Panel = RgbPanels.Wks70Wsv078Wct,
                    Pins = new LtdcPins
                    {
                        Red   = [mcu.PI15, mcu.PJ0,  mcu.PJ1,  mcu.PJ2,  mcu.PJ3,  mcu.PJ4,  mcu.PJ5,  mcu.PJ6],
                        Green = [mcu.PJ7,  mcu.PJ8,  mcu.PJ9,  mcu.PJ10, mcu.PJ11, mcu.PK0,  mcu.PK1,  mcu.PK2],
                        Blue  = [mcu.PJ12, mcu.PJ13, mcu.PJ14, mcu.PJ15, mcu.PK3,  mcu.PK4,  mcu.PK5,  mcu.PK6],
                        Pclk = mcu.PI14, Hsync = mcu.PI12, Vsync = mcu.PI13, Den = mcu.PK7,
                    },
                };
            }

            public override string Name => "TestBoardAlsoSupportAndDerived";
            public override IChip Chip => mcu;
            public override IClockPlan Clock => clock;
            public override IEnumerable<IDeviceNode> Devices => [uart0, lcd0];
            public override IEnumerable<IModuleNode> Modules => [kernel, apps];
            public override Aliases Aliases => [Alias.Required("console", "uart0"), Alias.Required("lcd", "lcd0")];
            public override Chosen Chosen => new() { Console = "uart0" };
            public override FirmwareDecl Firmware => new()
            {
                Dtb = DtbPartition.Flash(0x081E0000, 128 * 1024),
                AlsoSupport = [MtdFamily.Support(At24cxx.DriverRef)],
            };
        }

        public sealed class TestBoardDerivedWithLvgl : DerivedBoard<TestBoardAlsoSupportAndDerived>
        {
            public override string Name => "TestBoardDerivedWithLvgl";
            public override IEnumerable<IModuleNode> Modules =>
                [.. Base.Modules, new Lvgl((NuttXKernel)Base.Modules.First(static m => m is NuttXKernel), Base.Device<Ltdc>("lcd0"))];
        }
        """;

    private static void VerifyDependencyDllCacheRefreshAndNoFileLock(
        string tempRoot,
        IReadOnlyList<string> baseRefs)
    {
        string depDir = Path.Combine(tempRoot, "TestDepLib");
        Directory.CreateDirectory(depDir);
        string depCsproj = Path.Combine(depDir, "TestDepLib.csproj");
        string depCs = Path.Combine(depDir, "DepVersion.cs");
        File.WriteAllText(depCsproj, """
            <Project Sdk="Microsoft.NET.Sdk">
              <PropertyGroup>
                <TargetFramework>net10.0</TargetFramework>
                <Nullable>enable</Nullable>
                <ImplicitUsings>enable</ImplicitUsings>
              </PropertyGroup>
            </Project>
            """, new UTF8Encoding(false));
        File.WriteAllText(depCs, """
            namespace TestDepLib;
            public static class DepVersion { public static string Tag => "v1"; }
            """, new UTF8Encoding(false));

        string boardSource = """
            using CSConfig.Hardware;
            using CSConfig.NuttX;
            using ST.STM32.STM32H7;
            using ST.STM32.STM32H7.Host;
            using ST.STM32.STM32H7.STM32H743;
            using TestDepLib;

            namespace TestBoards;

            public sealed class TestBoardWithCustomDep : BoardDefinition
            {
                private readonly PartSelection mcu = STM32H743XIH6.Chip;
                private readonly H743ClockPlan clock = new()
                {
                    HseCrystalHz = 25_000_000,
                    SupplyMode = H743SupplyMode.LdoOnly,
                    Pll1Source = Pll1ClockSource.HseCrystal,
                    Pll1M = 5, Pll1N = 192, Pll1P = 2, Pll1Q = 4,
                    SystemSource = SystemClockSource.Pll1P,
                    CpuDivider = 1, AhbDivider = 2,
                    Apb1Divider = 2, Apb2Divider = 2, Apb3Divider = 2, Apb4Divider = 2,
                };
                private readonly IDeviceNode[] devices;

                public TestBoardWithCustomDep()
                {
                    devices = [new Uart("uart0", mcu.USART1) { Tx = mcu.PA9, Rx = mcu.PA10 }];
                }

                public override string Name => "Board_" + DepVersion.Tag;
                public override IChip Chip => mcu;
                public override IClockPlan Clock => clock;
                public override IEnumerable<IDeviceNode> Devices => devices;
                public override Aliases Aliases => [Alias.Required("console", "uart0")];
                public override Chosen Chosen => new() { Console = "uart0" };
                public override FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x081E0000, 128 * 1024) };
            }
            """;

        var allRefs = new List<string>(baseRefs) { depCsproj };
        string boardDll = BuildTestBoardProject(tempRoot, "TestBoardWithCustomDep", allRefs, boardSource);
        string boardCsproj = Path.Combine(tempRoot, "TestBoardWithCustomDep", "TestBoardWithCustomDep.csproj");

        var profileV1 = BoardTreeLoader.LoadFromBoardAssembly(boardDll);
        Require(profileV1.BoardId == "Board_v1", $"Expected Board_v1, got '{profileV1.BoardId}'.");

        // Rebuild dependency DLL in-place while process still holds profileV1.
        // Succeeding without MSB3021 proves zero Windows file lock on both board DLL and dependency DLL.
        File.WriteAllText(depCs, """
            namespace TestDepLib;
            public static class DepVersion { public static string Tag => "v2"; }
            """, new UTF8Encoding(false));
        RunProcess("dotnet", ["build", boardCsproj, "--nologo", "-v", "q"], Path.GetDirectoryName(boardCsproj)!);

        var profileV2 = BoardTreeLoader.LoadFromBoardAssembly(boardDll);
        Require(profileV2.BoardId == "Board_v2",
            $"Expected Board_v2 after dependency DLL update (cache refresh), got '{profileV2.BoardId}'.");
    }

    private static void TryDeleteDirectory(string path)
    {
        try
        {
            if (Directory.Exists(path))
                Directory.Delete(path, recursive: true);
        }
        catch
        {
            // Loaded assemblies may still be mapped until process exit on Windows.
        }
    }
}
