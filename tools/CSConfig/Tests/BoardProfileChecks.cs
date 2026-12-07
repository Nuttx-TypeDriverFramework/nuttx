#:project ../Config/CSConfig.Config.csproj
#:project ../Hosting/CSConfig.Hosting.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
using System.Text.Json;
using CSConfig.Config;
using CSConfig.Hardware;
using CSConfig.Hosting;
using CSConfig.NuttX;
using CSConfig.Runtime;

if (args.Length < 1) throw new ArgumentException("Supply the NuttX source root.");
var host = new NuttXHostAdapter();
string nuttxRoot = Path.GetFullPath(args[0]);
string repoRoot = Path.GetFullPath(Path.Combine(nuttxRoot, ".."));
string boardManifest = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "module.json");
string socManifest = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "module.json");
string boardRoot = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "configs");
string baseBaseline = Path.Combine(boardRoot, "nsh.csconfig");

var sim = BoardProfiles.LoadBoard(nuttxRoot, "sim:nsh");
Check(sim.Find("ARCH_BOARD").Value == "sim" && sim.Find("BASE_DEFCONFIG").Value == "sim/nsh" &&
    sim.Find("IDLETHREAD_STACKSIZE").Value == "4096", "sim:nsh defconfig was not applied");
Reject(() => sim.SetValues(new Dictionary<string, string> { ["ARCH_ARM"] = "y" }));
Check(sim.Find("ARCH_SIM").Value == "y", "rejected edit changed the board");

// Gate 3: every .cs file in Config, Hardware, Codegen, Hosting, Cli, and Wpf must be 100% chip-neutral and peripheral-neutral.
foreach (string neutralDir in new[]
{
    Path.Combine(nuttxRoot, "tools", "CSConfig", "Config"),
    Path.Combine(nuttxRoot, "tools", "CSConfig", "Hardware"),
    Path.Combine(nuttxRoot, "tools", "CSConfig", "Codegen"),
    Path.Combine(nuttxRoot, "tools", "CSConfig", "Hosting"),
    Path.Combine(nuttxRoot, "tools", "CSConfig", "Cli"),
    Path.Combine(nuttxRoot, "tools", "CSConfig", "Wpf")
})
{
    foreach (string csFile in Directory.EnumerateFiles(neutralDir, "*.cs", SearchOption.AllDirectories))
    {
        var segments = Path.GetRelativePath(neutralDir, csFile).Split(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
        if (segments.Any(s => s.Equals("bin", StringComparison.OrdinalIgnoreCase) || s.Equals("obj", StringComparison.OrdinalIgnoreCase)))
            continue;
        string text = File.ReadAllText(csFile);
        Check(!text.Contains("STM32", StringComparison.OrdinalIgnoreCase) &&
              !text.Contains("SDMMC", StringComparison.OrdinalIgnoreCase) &&
              !text.Contains("os_block", StringComparison.OrdinalIgnoreCase) &&
              !text.Contains("os_mtd", StringComparison.OrdinalIgnoreCase) &&
              !text.Contains("UartDeviceNode", StringComparison.Ordinal) &&
              !text.Contains("UartCapacities", StringComparison.Ordinal),
            $"Kernel host tool source {csFile} must remain 100% chip-neutral and peripheral-neutral.");
    }
}

{
    var profile = BoardTreeLoader.Load(boardManifest, socManifest);
    Check(profile.CpuFlags == "-mcpu=cortex-m7 -mthumb", $"CpuFlags must contain only core + ISA, got '{profile.CpuFlags}'");
    Check(profile.LinkerScript == "native/scripts/flash.ld",
        $"LinkerScript must equal 'native/scripts/flash.ld', got '{profile.LinkerScript}'");

    var loaded = host.Hardware.Load(new HardwareLoadRequest(boardManifest, socManifest, "nsh"));
    var facts = loaded.Facts;
    Check(facts.ViewSummary is { } summary &&
          summary.MainBoardName == "ics-stm32h723zg" &&
          summary.ChipName == "STM32H723ZGT6" &&
          summary.ConsoleDevice == "uart0" &&
          summary.Devices.Count == 43 &&
          summary.Aliases.Count(a => !a.IsOptional) == 3 &&
          summary.Aliases.Count(a => a.IsOptional && a.Alias == "dac") == 1 &&
          summary.Aliases.Count(a => a.IsOptional && a.Alias == "timer") == 1 &&
          summary.Aliases.Count(a => a.IsOptional && a.Alias == "cap0") == 1 &&
          summary.Aliases.Count(a => a.IsOptional && a.Alias == "storage") == 1 &&
          summary.Aliases.Count(a => a.IsOptional && a.Alias == "usb0") == 1 &&
          summary.Aliases.Count(a => a.IsOptional && a.Alias == "usb_net0") == 1 &&
          summary.Aliases.Count(a => a.IsOptional && a.Alias == "led0") == 1 &&
          summary.Aliases.Count(a => a.IsOptional && a.Alias == "key0") == 1 &&
          summary.Aliases.Count(a => a.IsOptional && a.Alias == "phy_rst") == 1 &&
          summary.Aliases.Count(a => a.IsOptional && a.Alias == "i2c3") == 1 &&
          summary.Aliases.Count(a => a.IsOptional && a.Alias == "pwm0") == 1 &&
          summary.Aliases.Count(a => a.IsOptional && a.Alias == "pwm1") == 1 &&
          summary.Aliases.Count(a => a.IsOptional && a.Alias == "pwm2") == 1 &&
          summary.Aliases.Count(a => a.IsOptional && a.Alias == "vrefint") == 1 &&
          summary.Aliases.Count(a => a.IsOptional && a.Alias == "chip_temp") == 1 &&
          summary.Aliases.Count(a => a.IsOptional && a.Alias == "vbat_div4") == 1 &&
          summary.Aliases.Count(a => a.IsOptional && a.Alias == "wave_in") == 1 &&
          summary.Aliases.Count(a => a.IsOptional && a.Alias == "can0") == 1 &&
          summary.Aliases.Count(a => a.IsOptional && a.Alias == "can1") == 1 &&
          summary.DerivedBoards.Count == 1 &&
          summary.AlsoSupportedDrivers.Count == 2,
        $"HardwareViewSummary must reflect v2 BoardDefinition devices (got {facts.ViewSummary?.Devices.Count}), aliases, derived board B, and AlsoSupport");

    var cfg = BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", profile, baseline: baseBaseline);
    var realDiags = cfg.Diagnostics.Where(d => !d.Contains("optional C# module mount ", StringComparison.Ordinal)).ToArray();
    Check(realDiags.Length == 0,
        $"Expected zero warnings/conflicts loading ics-stm32h723zg:nsh baseline, got: {string.Join("; ", realDiags)}");

    // Self-developed hardware boards reject legacy text defconfig and hardware-locked baseline overrides
    string legacyDefconfigPath = Path.Combine(Path.GetTempPath(), $"csconfig-legacy-{Guid.NewGuid():N}.defconfig");
    string badHwBaselinePath = Path.Combine(Path.GetTempPath(), $"csconfig-badhw-{Guid.NewGuid():N}.csconfig");
    try
    {
        File.WriteAllText(legacyDefconfigPath, "CONFIG_EXPERIMENTAL=y\n");
        ExpectInvalidData(() => BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", profile, baseline: legacyDefconfigPath), ".csconfig");
        File.WriteAllText(badHwBaselinePath, """{"kind":"baseline","values":{"CONFIG_ARCH_ARM":true}}""");
        ExpectInvalidData(() => BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", profile, baseline: badHwBaselinePath), "hardware-locked");
        File.WriteAllText(badHwBaselinePath, """{"kind":"baseline","values":{"CONFIG_OS_UART":true}}""");
        ExpectInvalidData(() => BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", profile, baseline: badHwBaselinePath), "hardware-locked");
        File.WriteAllText(badHwBaselinePath, """{"kind":"baseline","values":{"CONFIG_ARCH_RISCV":true}}""");
        ExpectInvalidData(() => BoardProfiles.LoadBoard(nuttxRoot, "ics-stm32h723zg:nsh", profile, baseline: badHwBaselinePath), "hardware-locked");
    }
    finally
    {
        if (File.Exists(legacyDefconfigPath)) File.Delete(legacyDefconfigPath);
        if (File.Exists(badHwBaselinePath)) File.Delete(badHwBaselinePath);
    }
    Check(cfg.Find("OS_UART").Value == "y" &&
          cfg.Find("STM32H7_UART").Value == "y" &&
          cfg.Find("OS_BLOCK").Value == "y" &&
          cfg.Find("OS_SDMMC").Value == "y" &&
          cfg.Find("STM32H7_SDMMC").Value == "y" &&
          cfg.Find("OS_USB_DEV").Value == "y" &&
          cfg.Find("STM32H7_USB_DEVICE").Value == "y" &&
          cfg.Find("STM32H7_FMC_SDRAM").Value == "y" &&
          cfg.Find("OS_GPIO").Value == "y" &&
          cfg.Find("STM32H7_GPIO_DRIVER").Value == "y" &&
          cfg.Find("OS_I2C").Value == "y" &&
          cfg.Find("STM32H7_I2C").Value == "y" &&
          cfg.Find("OS_PWM").Value == "y" &&
          cfg.Find("STM32H7_TIM").Value == "y" &&
          cfg.Find("STM32H7_PWM").Value == "y" &&
          cfg.Find("OS_USB_SERIAL").Value == "y" &&
          cfg.Find("OS_USB_BULK").Value == "y" &&
          cfg.Find("OS_USB_MSC").Value == "y" &&
          cfg.Find("OS_USB_NET").Value == "y" &&
          cfg.Find("NET").Value == "y" &&
          cfg.Find("NET_ETHERNET").Value == "y" &&
          cfg.Find("OS_DMA").Value == "y" &&
          cfg.Find("FS_FAT").Value == "y" &&
          cfg.Find("FS_LARGEFILE").Value == "y" &&
          cfg.Find("MBR_PARTITION").Value == "y" &&
          cfg.Find("FSUTILS_MKFATFS").Value == "y" &&
          cfg.Find("SYSTEM_DD_STACKSIZE").Value == "8192" &&
          cfg.Find("TESTING_TYPED_SDMMC_TEST").Value == "y" &&
          cfg.Find("TESTING_TYPED_SDMMC_TEST_STACKSIZE").Value == "8192" &&
          cfg.Find("TESTING_TYPED_USB_TEST").Value == "y" &&
          cfg.Find("TESTING_TYPED_GPIO_TEST").Value == "y" &&
          cfg.Find("TESTING_TYPED_I2C_TEST").Value == "y" &&
          cfg.Find("TESTING_TYPED_PWM_TEST").Value == "y",
        "Board device tree and defconfig must require UART, SDMMC, 4-in-1 USB, NET, OS_DMA, FAT, and typed test apps");
    Check(cfg.Find("ARCH_CHIP_STM32H723ZG").Value == "y" && cfg.Find("ARCH_CHIP_STM32H7").Value == "y" &&
        cfg.Find("ARMV7M_SYSTICK").Value == "y" && cfg.Find("TIMER").Value == "y" &&
        cfg.Find("TIMER_ARCH").Value == "y" && cfg.Find("ARM_HAVE_DSP").Value == "y" &&
        cfg.Find("ARCH_HAVE_LAZYFPU").Value == "y" && cfg.Find("ARCH_HAVE_RAMFUNCS").Value == "y" &&
        cfg.Find("ARM_MPU").Value == "y" && cfg.Find("ARCH_FPU").Value == "y",
        "Hardware-derived STM32H723ZG identity and HAVE_* capabilities");

    // Stage 2 Read-Only Enforcement: CPU Architecture choice is hardware-locked, while Boot Mode choice is unlocked in CSConfig.
    var cpuChoice = cfg.Roots.SelectMany(Flatten).Single(n => n.Kind == "choice" && n.Prompt == "CPU Architecture");
    Check(cfg.Session.Find(cpuChoice.SessionKey)?.IsReadOnly == true &&
        cpuChoice.ReadOnlyReason == "由板级设备树 (board.cs) 硬件参数决定",
        "CPU Architecture choice field must be read-only with DeviceTree provenance");
    Reject(() => cfg.Session.Edit(cpuChoice.SessionKey, "ARCH_RISCV"));

    // Universal Causal Provenance: Kconfig select rules expose human-readable controlling options and jump targets.
    var archUseMpu = cfg.Find("ARCH_USE_MPU");
    Check(archUseMpu.Visible && !archUseMpu.Editable &&
        archUseMpu.ReadOnlyReason.Contains("MPU support (CONFIG_ARM_MPU)", StringComparison.Ordinal) &&
        archUseMpu.ActiveSelectors.Count == 1 &&
        archUseMpu.ActiveSelectors[0].Symbol == "ARM_MPU" &&
        archUseMpu.ActiveSelectors[0].TargetSessionKey == cfg.Find("ARM_MPU").SessionKey,
        $"ARCH_USE_MPU must report causal provenance from ARM_MPU (got '{archUseMpu.ReadOnlyReason}')");

    var archIcache = cfg.Find("ARCH_ICACHE");
    var archDcache = cfg.Find("ARCH_DCACHE");
    Check(archIcache.ReadOnlyReason.Contains("CONFIG_ARMV7M_ICACHE", StringComparison.Ordinal) &&
        archIcache.ActiveSelectors.Any(s => s.Symbol == "ARMV7M_ICACHE" && s.TargetSessionKey == cfg.Find("ARMV7M_ICACHE").SessionKey) &&
        archDcache.ReadOnlyReason.Contains("CONFIG_ARMV7M_DCACHE", StringComparison.Ordinal) &&
        archDcache.ActiveSelectors.Any(s => s.Symbol == "ARMV7M_DCACHE" && s.TargetSessionKey == cfg.Find("ARMV7M_DCACHE").SessionKey),
        "ARCH_ICACHE and ARCH_DCACHE must report causal provenance from ARMV7M_ICACHE/ARMV7M_DCACHE");

    var unwinderChoice = cfg.Roots.SelectMany(Flatten).Single(n => n.Kind == "choice" && n.Prompt == "Choose ARM unwinder");
    var framePointer = cfg.Find("FRAME_POINTER");
    Check(framePointer.Visible && !framePointer.Editable &&
        framePointer.ReadOnlyReason.Contains("Choose ARM unwinder: ARM EHABI stack unwinder (CONFIG_UNWINDER_ARM)", StringComparison.Ordinal) &&
        framePointer.ActiveSelectors.Any(s => s.Symbol == "UNWINDER_ARM" && s.TargetSessionKey == unwinderChoice.SessionKey),
        $"FRAME_POINTER must report choice candidate provenance and jump to Choose ARM unwinder (got '{framePointer.ReadOnlyReason}')");

    var archHaveDebug = cfg.Find("ARCH_HAVE_DEBUG");
    Check(archHaveDebug.Visible && !archHaveDebug.Editable &&
        archHaveDebug.ReadOnlyReason.Contains("CONFIG_ARCH_ARMV7M", StringComparison.Ordinal),
        $"ARCH_HAVE_DEBUG must report causal provenance from ARCH_ARMV7M (got '{archHaveDebug.ReadOnlyReason}')");

    Check(!cfg.Find("OS_UART").Editable &&
        cfg.Find("OS_UART").ReadOnlyReason.Contains("当前板级设备树外设运行依赖", StringComparison.Ordinal) &&
        !cfg.Find("OS_DMA").Editable &&
        cfg.Find("OS_DMA").ReadOnlyReason.Contains("当前板级设备树外设运行依赖", StringComparison.Ordinal),
        "DeviceTree peripheral requirements report read-only provenance when required by board.cs");

    var bootChoice = cfg.Roots.SelectMany(Flatten).Single(n => n.Kind == "choice" && n.Prompt == "Boot Mode");
    Check(cfg.Session.Find(bootChoice.SessionKey)?.IsReadOnly == false && cfg.Find("BOOT_RUNFROMFLASH").Value == "y",
        "Boot Mode choice field must be editable in CSConfig and default to BOOT_RUNFROMFLASH");
    cfg.Session.Edit(bootChoice.SessionKey, "BOOT_RUNFROMISRAM");
    Check(cfg.Find("BOOT_RUNFROMISRAM").Value == "y" && cfg.Find("BOOT_RUNFROMFLASH").Value == "n",
        "Boot Mode choice must allow switching to BOOT_RUNFROMISRAM");
    cfg.Session.Edit(bootChoice.SessionKey, "BOOT_RUNFROMFLASH");
    Check(cfg.Find("BOOT_RUNFROMFLASH").Value == "y", "Boot Mode choice restored to BOOT_RUNFROMFLASH");

    Check(!cfg.Diagnostics.Any(d => d.Contains("external baseline", StringComparison.OrdinalIgnoreCase)),
        $"Expected zero legacy baseline diagnostics in typed-base/defconfig, got: {string.Join("; ", cfg.Diagnostics)}");
    foreach (string prunedDriver in new[]
    {
        "nuttx/drivers/serial/CSConfig.cs",
        "nuttx/drivers/timers/CSConfig.cs",
        "nuttx/drivers/ioexpander/CSConfig.cs",
        "nuttx/drivers/rpmsg/CSConfig.cs",
        "nuttx/drivers/rptun/CSConfig.cs",
        "nuttx/drivers/virtio/CSConfig.cs",
        "nuttx/drivers/vhost/CSConfig.cs"
    })
        Check(!cfg.Sources.Contains(prunedDriver, StringComparer.Ordinal), $"Legacy driver sidecar {prunedDriver} must be purged");

    var stackCheck = cfg.Find("ARMV7M_STACKCHECK");
    var mpuRegions = cfg.Find("ARM_MPU_NREGIONS");
    var hardfaultAlert = cfg.Find("DEBUG_HARDFAULT_ALERT");
    var boardctl = cfg.Find("BOARDCTL");
    Check(stackCheck.Visible && stackCheck.Editable, "ARMV7M_STACKCHECK menu option woke up and is editable");
    Check(mpuRegions.Visible && !mpuRegions.Editable && mpuRegions.Value == "16", "ARM_MPU_NREGIONS is locked to Cortex-M7 DeviceTree default 16");
    Check(hardfaultAlert.Visible && hardfaultAlert.Editable, "ARM fault debug menu options woke up");
    Check(boardctl.Visible && boardctl.Editable, "Board-common BOARDCTL menu options woke up");
    Check(cfg.Find("UNWINDER_ARM").Value == "y", "ARM unwinder choice woke up");

    foreach (var (editableSym, expectedDefault) in new (string, string)[]
    {
        ("ARM_MPU", "y"),
        ("ARM_MPU_RESET", "y"),
        ("ARM_MPU_EARLY_RESET", "n"),
        ("ARMV7M_ICACHE", "y"),
        ("ARMV7M_DCACHE", "y"),
        ("ARMV7M_DCACHE_WRITETHROUGH", "n"),
        ("ARM_FPU_ABI_SOFT", "n"),
        ("ARCH_FPU", "y"),
        ("ARCH_DPFPU", "y"),
        ("ARCH_LAZYFPU", "n"),
        ("ARM_DSP", "y"),
        ("ARMV7M_BASEPRI_WAR", "n"),
        ("ARMV7M_TARGET2_PREL", "y"),
        ("ARCH_SIZET_LONG", "n"),
        ("ARMV7M_ITCM", "n"),
        ("ARMV7M_DTCM", "n"),
        ("ARCH_RAMFUNCS", "n"),
        ("ARCH_RAMVECTORS", "n"),
        ("BOARD_MEMORY_RANGE", ""),
    })
    {
        var node = cfg.Find(editableSym);
        bool sessionEditable = cfg.Session.Find(node.SessionKey)?.IsReadOnly == false;
        Check(node.Visible && node.Editable && sessionEditable && node.Value == expectedDefault,
            $"{editableSym} must be editable (!IsReadOnly) in CSConfig with default '{expectedDefault}' (got Visible={node.Visible}, Editable={node.Editable}, SessionEditable={sessionEditable}, Value='{node.Value}')");
    }

    cfg.SetValues(new Dictionary<string, string>
    {
        ["ARMV7M_DCACHE_WRITETHROUGH"] = "y",
        ["ARM_FPU_ABI_SOFT"] = "y",
        ["ARMV7M_BASEPRI_WAR"] = "y",
        ["ARMV7M_TARGET2_PREL"] = "n",
        ["ARCH_SIZET_LONG"] = "y",
        ["ARMV7M_ITCM"] = "y",
        ["ARMV7M_DTCM"] = "y",
        ["ARCH_RAMVECTORS"] = "y",
    });
    Check(cfg.Find("ARMV7M_DCACHE_WRITETHROUGH").Value == "y" &&
        cfg.Find("ARM_FPU_ABI_SOFT").Value == "y" &&
        cfg.Find("ARMV7M_BASEPRI_WAR").Value == "y" &&
        cfg.Find("ARMV7M_TARGET2_PREL").Value == "n" &&
        cfg.Find("ARCH_SIZET_LONG").Value == "y" &&
        cfg.Find("ARMV7M_ITCM").Value == "y" &&
        cfg.Find("ARMV7M_DTCM").Value == "y" &&
        cfg.Find("ARCH_RAMVECTORS").Value == "y",
        "Unlocked FPU ABI, errata, ELF relocation, size_t, TCM, and RAM vectors policies toggled in CSConfig");
    cfg.SetValues(new Dictionary<string, string> { ["ARMV7M_DCACHE"] = "n", ["ARCH_FPU"] = "n" });
    Check(cfg.Find("ARCH_DCACHE").Value == "n" && !cfg.Find("ARMV7M_DCACHE_WRITETHROUGH").Visible && !cfg.Find("ARCH_DPFPU").Visible,
        "Disabling ARMV7M_DCACHE/ARCH_FPU clears dependent cache/DPFPU options");
    cfg.SetValues(new Dictionary<string, string> { ["ARM_MPU"] = "n" });
    Check(cfg.Find("ARCH_USE_MPU").Value == "n", "Disabling ARM_MPU clears ARCH_USE_MPU");
    cfg.SetValues(new Dictionary<string, string>
    {
        ["ARM_MPU"] = "y",
        ["ARMV7M_DCACHE"] = "y",
        ["ARMV7M_DCACHE_WRITETHROUGH"] = "n",
        ["ARCH_FPU"] = "y",
        ["ARM_FPU_ABI_SOFT"] = "n",
        ["ARMV7M_BASEPRI_WAR"] = "n",
        ["ARMV7M_TARGET2_PREL"] = "y",
        ["ARCH_SIZET_LONG"] = "n",
        ["ARMV7M_ITCM"] = "n",
        ["ARMV7M_DTCM"] = "n",
        ["ARCH_RAMVECTORS"] = "n",
    });

    foreach (var (lockedSym, expectedVal) in new (string, string)[]
    {
        ("ARM_THUMB", "y"),
        ("NCPUS", "1"),
        ("ENDIAN_BIG", "n"),
        ("ARM_MPU_NREGIONS", "16"),
        ("ARCH_CPUINFO_FREQ_KHZ", "550000"),
        ("BOARD_LOOPSPERMSEC", "5000"),
        ("RAM_START", "0x24000000"),
        ("RAM_SIZE", "327680"),
        ("FLASH_START", "0x08000000"),
        ("FLASH_SIZE", "1048576"),
        ("OS_DCACHE_LINE_BYTES", "32"),
    })
    {
        var node = cfg.Find(lockedSym);
        Check(!node.Editable && node.Value == expectedVal &&
            (!node.Visible || node.ReadOnlyReason == "由板级设备树 (board.cs) 硬件参数决定"),
            $"{lockedSym} must be locked to DeviceTree value '{expectedVal}' with hardware provenance (got Editable={node.Editable}, Value='{node.Value}', Reason='{node.ReadOnlyReason}')");
    }
    Reject(() => cfg.SetValues(new Dictionary<string, string> { ["ARM_THUMB"] = "n" }));
    Reject(() => cfg.SetValues(new Dictionary<string, string> { ["NCPUS"] = "2" }));
    Reject(() => cfg.SetValues(new Dictionary<string, string> { ["ARM_MPU_NREGIONS"] = "8" }));
    Reject(() => cfg.SetValues(new Dictionary<string, string> { ["RAM_START"] = "0x20000000" }));
    Reject(() => cfg.SetValues(new Dictionary<string, string> { ["FLASH_SIZE"] = "524288" }));

    var stackCheckItem = cfg.Session.FindItem(stackCheck.SessionKey)!;
    EventHandler mutateLockedChoiceInBatch = (_, _) => cfg.Session.Edit(cpuChoice.SessionKey, "ARCH_RISCV");
    stackCheckItem.Changed += mutateLockedChoiceInBatch;
    try
    {
        Reject(() => cfg.Session.Edit(stackCheck.SessionKey, "true"));
        Check(cfg.Find("ARCH_ARM").Value == "y" && cfg.Find("ARMV7M_STACKCHECK").Value == "n",
            "Rejected nested choice mutation must roll back cleanly");
    }
    finally
    {
        stackCheckItem.Changed -= mutateLockedChoiceInBatch;
    }

    cfg.SetValue(stackCheck, "y");
    Check(cfg.Find("ARMV7M_STACKCHECK").Value == "y" && cfg.Find("ARMV7M_STACKCHECK_BREAKPOINT").Editable,
        "Enabling ARMV7M_STACKCHECK wakes up ARMV7M_STACKCHECK_BREAKPOINT");
    cfg.SetValue(stackCheck, "n");

    string uartHeader = Path.GetTempFileName();
    try
    {
        host.ConfigExporter.Export(cfg, new ConfigExportOptions(uartHeader));
        string header = File.ReadAllText(uartHeader);
        Check(header.Contains("#define CONFIG_OS_UART 1") &&
            header.Contains("#define CONFIG_STM32H7_UART 1") &&
            header.Contains("#define CONFIG_OS_BLOCK 1") &&
            header.Contains("#define CONFIG_OS_SDMMC 1") &&
            header.Contains("#define CONFIG_STM32H7_SDMMC 1") &&
            header.Contains("#define CONFIG_OS_DMA 1") &&
            header.Contains("#define CONFIG_OS_CONSOLE 1") &&
            header.Contains("#define CONFIG_OS_DCACHE_LINE_BYTES 32") &&
            header.Contains("#define CONFIG_INIT_ENTRYPOINT nsh_main") &&
            header.Contains("#define CONFIG_FS_FAT 1") &&
            header.Contains("#define CONFIG_FS_LARGEFILE 1") &&
            header.Contains("#define CONFIG_TESTING_TYPED_UART 1") &&
            header.Contains("#define CONFIG_TESTING_TYPED_SDMMC_TEST 1") &&
            header.Contains("#undef CONFIG_BOARD_MEMORY_RANGE") &&
            header.Contains("__INCLUDE_NUTTX_CONFIG_H") &&
            cfg.Find("OS_CONSOLE").Editable, "Configuration header export");
    }
    finally { File.Delete(uartHeader); }

    Reject(() => cfg.SetValue(cfg.Find("OS_DMA"), "n"));
    Check(cfg.Find("OS_DMA").Value == "y", "rejected edit changed required DMA");

    // Roslyn BoardTreeLoader negative checks: reject ConfigName and DerivedBoard<T> Firmware shadowing.
    var negBoardDir = Directory.CreateTempSubdirectory("csconfig-board-neg-");
    try
    {
        string boardSrcDir = Path.GetDirectoryName(boardManifest)!;
        string negManifest = Path.Combine(negBoardDir.FullName, "module.json");
        string negDtDir = Path.Combine(negBoardDir.FullName, "devicetree");
        string negDerivedDir = Path.Combine(negDtDir, "derived");
        Directory.CreateDirectory(negDerivedDir);
        File.Copy(boardManifest, negManifest);
        string originalBoardCs = File.ReadAllText(Path.Combine(boardSrcDir, "devicetree", "board.cs"));
        string negBoardCsPath = Path.Combine(negDtDir, "board.cs");

        // 1. ConfigName rejection (members, types, delegates, local functions) & comment/string non-false-positive
        string[] configNameSnippets =
        [
            "\n// test\nstatic class BadHelper { public static string ConfigName => \"typed-base\"; }\n",
            "\ninternal sealed class ConfigName { }\n",
            "\ninternal struct ConfigName { }\n",
            "\ninternal delegate string ConfigName();\n",
            "\npublic static class HelperLF { public static string Fn() { static string ConfigName() => \"x\"; return \"ok\"; } }\n"
        ];
        foreach (string snippet in configNameSnippets)
        {
            File.WriteAllText(negBoardCsPath, originalBoardCs + snippet);
            ExpectInvalidData(() => BoardTreeLoader.Load(negManifest, socManifest), "devicetree/board.cs:");
        }

        File.WriteAllText(negBoardCsPath, originalBoardCs + "\n// ConfigName in comment\nstatic class OkCommentLiteral { public const string S = \"ConfigName\"; }\n");
        _ = BoardTreeLoader.Load(negManifest, socManifest);

        // 2. DerivedBoard<T> Firmware property shadowing rejection
        File.WriteAllText(negBoardCsPath, originalBoardCs);
        string badDerivedPath = Path.Combine(negDerivedDir, "shadow_prop.cs");
        File.WriteAllText(badDerivedPath, """
            using CSConfig.Hardware;
            namespace ICS.Boards;
            public sealed class ShadowPropBoard : DerivedBoard<IcsStm32H723ZgBoard>
            {
                public override string Name => "shadow-prop";
                public new FirmwareDecl Firmware => new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
            }
            """);
        ExpectInvalidData(() => BoardTreeLoader.Load(negManifest, socManifest), "devicetree/derived/shadow_prop.cs:Firmware OSCFG_TOPOLOGY:");
        File.Delete(badDerivedPath);

        // 3. DerivedBoard<T> Firmware field shadowing rejection
        string badFieldPath = Path.Combine(negDerivedDir, "shadow_field.cs");
        File.WriteAllText(badFieldPath, """
            using CSConfig.Hardware;
            namespace ICS.Boards;
            public sealed class ShadowFieldBoard : DerivedBoard<IcsStm32H723ZgBoard>
            {
                public override string Name => "shadow-field";
                private readonly FirmwareDecl Firmware = new() { Dtb = DtbPartition.Flash(0x080E0000, 16 * 1024) };
            }
            """);
        ExpectInvalidData(() => BoardTreeLoader.Load(negManifest, socManifest), "devicetree/derived/shadow_field.cs:Firmware OSCFG_TOPOLOGY:");
        File.Delete(badFieldPath);

        // 4. [P1-6 / v2 Spec §6.4 Step 4] Headless derived board (Chosen.Console = null) passes Gate 1 & omits chosen/console from DTB
        string headlessPath = Path.Combine(negDerivedDir, "headless_prod.cs");
        File.WriteAllText(headlessPath, """
            using CSConfig.Hardware;
            namespace ICS.Boards;
            public sealed class HeadlessProdBoard : DerivedBoard<IcsStm32H723ZgBoard>
            {
                public override string Name => "ics-stm32h723zg-headless";
                public override Chosen Chosen => new() { Console = null };
            }
            """);
        var headlessProfile = BoardTreeLoader.Load(negManifest, socManifest);
        headlessProfile.Validate();
        var headlessDerived = headlessProfile.DerivedBoards.Single(d => d.Platform.BoardName == "ics-stm32h723zg-headless");
        Check(string.IsNullOrWhiteSpace(headlessDerived.Platform.Chosen.Console),
            "Headless derived board must keep Chosen.Console == null.");
        byte[] fpMain = FirmwareFingerprintEmitter.ComputeBytes(profile);
        byte[] fpWithHeadless = FirmwareFingerprintEmitter.ComputeBytes(headlessProfile);
        Check(fpMain.SequenceEqual(fpWithHeadless),
            "Gate 1: adding a headless derived board (Chosen.Console = null) must not change firmware fingerprint.");
        byte[] mainDtbBytes = PlatformDtbWriter.Write(headlessProfile.MainPlatform, fpWithHeadless);
        byte[] headlessDtbBytes = PlatformDtbWriter.Write(headlessDerived.Platform, fpWithHeadless);
        string headlessFwC = TypedFirmwareEmitter.Emit(headlessProfile, (uint)mainDtbBytes.Length);
        Check(headlessFwC.Contains("g_stm32h7_early_uart_config", StringComparison.Ordinal),
            "Main firmware must still include Stage-0 early console config when a derived board is headless.");
        using var headlessDoc = JsonDocument.Parse(FdtDecoder.DecodeToJson(headlessDtbBytes));
        var headlessChosenProps = headlessDoc.RootElement
            .GetProperty("root").GetProperty("nodes").GetProperty("chosen").GetProperty("properties");
        Check(!headlessChosenProps.TryGetProperty("console", out _) &&
              !headlessChosenProps.TryGetProperty("console-phandle", out _),
            "Headless derived board DTB must omit chosen/console and chosen/console-phandle.");
    }
    finally { negBoardDir.Delete(true); }

    // Verify fast-stat cache detects in-place CSConfig.cs edits in-process even when ExternalSymbols.txt is absent.
    var miniRepo = Directory.CreateTempSubdirectory("csconfig-faststat-noext-");
    try
    {
        string miniNuttx = Path.Combine(miniRepo.FullName, "nuttx");
        string miniApps = Path.Combine(miniRepo.FullName, "apps", "demo");
        Directory.CreateDirectory(miniNuttx);
        Directory.CreateDirectory(miniApps);
        File.WriteAllText(Path.Combine(miniNuttx, "CSConfig.cs"), """
            using CSConfig.Runtime;
            namespace Mini.Kernel;
            internal sealed class RootMenu : Menu
            {
                public Config<bool> Enabled { get; }
                public Config<string> Arch { get; }
                public Config<string> ArchChip { get; }
                public Config<string> ArchBoard { get; }
                public Config<string> BaseDefconfig { get; }
                internal RootMenu()
                {
                    Enabled = this.Config("MINI_ENABLED", "Enabled", true);
                    Arch = this.Config("ARCH", "Arch", "sim");
                    ArchChip = this.Config("ARCH_CHIP", "Chip", "sim");
                    ArchBoard = this.Config("ARCH_BOARD", "Board", "sim");
                    BaseDefconfig = this.Config("BASE_DEFCONFIG", "Base defconfig", "sim/nsh");
                    this.Mount(ConfigMount.Applications);
                }
            }
            """);
        string appSidecar = Path.Combine(miniApps, "CSConfig.cs");
        string AppCode(int defVal) => $$"""
            using CSConfig.Runtime;
            namespace Mini.Apps;
            internal sealed class DemoMenu : Menu
            {
                public Config<int> Timeout { get; }
                internal DemoMenu() : base("Demo")
                {
                    Timeout = this.Config("MINI_TIMEOUT", "Timeout", {{defVal}});
                }
            }
            """;
        File.WriteAllText(appSidecar, AppCode(10));

        Check(host.Workspace.LoadCatalog(miniRepo.FullName).Find("MINI_TIMEOUT").Value == "10", "Initial load without ExternalSymbols.txt");
        Check(host.Workspace.LoadCatalog(miniRepo.FullName).Find("MINI_TIMEOUT").Value == "10", "Warm fast-stat load without ExternalSymbols.txt");
        File.WriteAllText(appSidecar, AppCode(42));
        File.SetLastWriteTimeUtc(appSidecar, DateTime.UtcNow.AddSeconds(2));
        Check(host.Workspace.LoadCatalog(miniRepo.FullName).Find("MINI_TIMEOUT").Value == "42",
            "Fast-stat and in-process reload must detect CSConfig.cs edits even when ExternalSymbols.txt is absent");

        // Verify source-tree ConfigWorkspace.Open -> LoadModel (used by menuconfig / sync-build)
        // automatically refreshes both edited CSConfig.cs items and newly created CSConfig.cs files
        // without requiring a prior manual CMake reconfigure.
        string miniDefconfig = Path.Combine(miniNuttx, "boards", "sim", "sim", "sim", "configs", "nsh", "defconfig");
        Directory.CreateDirectory(Path.GetDirectoryName(miniDefconfig)!);
        File.WriteAllText(miniDefconfig, "CONFIG_MINI_ENABLED=y\n");
        string miniWsDir = Path.Combine(miniRepo.FullName, "ws");
        Directory.CreateDirectory(miniWsDir);
        string miniInputs = Path.Combine(miniWsDir, "csconfig-inputs.json");
        var miniInputsJson = new System.Text.Json.Nodes.JsonObject
        {
            ["nuttxRoot"] = miniNuttx,
            ["appsRoot"] = Path.Combine(miniRepo.FullName, "apps"),
            ["board"] = new System.Text.Json.Nodes.JsonObject
            {
                ["id"] = "sim",
                ["profile"] = "nsh",
                ["baseline"] = miniDefconfig,
                ["module"] = null
            },
            ["modules"] = new System.Text.Json.Nodes.JsonArray()
        };
        File.WriteAllText(miniInputs, miniInputsJson.ToJsonString());
        host.Workspace.ConfigureSelected(miniWsDir, miniInputs, resetOnProfileChange: true);

        File.WriteAllText(appSidecar, """
            using CSConfig.Runtime;
            namespace Mini.Apps;
            internal sealed class DemoMenu : Menu
            {
                public Config<int> Timeout { get; }
                public Config<string> newconfig { get; private set; } = null!;
                internal DemoMenu() : base("Demo")
                {
                    Timeout = this.Config("MINI_TIMEOUT", "Timeout", 42);
                    newconfig = this.Config<string>("newconfig").Prompt("提示").Default("哈哈哈哈哈");
                }
            }
            """);
        File.SetLastWriteTimeUtc(appSidecar, DateTime.UtcNow.AddSeconds(4));

        var reopenedWs = host.Workspace.Open(miniWsDir);
        var refreshedModel = reopenedWs.LoadModel(out _, loadDefaultUserFile: false);
        var addedItem = refreshedModel.Find("newconfig");
        Check(addedItem.Prompt == "提示" && addedItem.Value == "哈哈哈哈哈",
            "Opening workspace after editing CSConfig.cs must immediately include newly added config items");
        reopenedWs.SaveUserConfig(refreshedModel);
        Check(File.Exists(reopenedWs.UserConfigFile),
            "Saving user config after in-process workspace catalog refresh must succeed without stale catalog mismatch");

        string newPkgDir = Path.Combine(miniRepo.FullName, "apps", "extra_pkg");
        Directory.CreateDirectory(newPkgDir);
        string newPkgSidecar = Path.Combine(newPkgDir, "CSConfig.cs");
        File.WriteAllText(newPkgSidecar, """
            using CSConfig.Runtime;
            namespace Mini.Apps.Extra;
            internal sealed class ExtraMenu : Menu
            {
                public Config<bool> ExtraFlag { get; }
                internal ExtraMenu() : base("Extra")
                {
                    ExtraFlag = this.Config("MINI_EXTRA_FLAG", "Extra Flag", true);
                }
            }
            """);
        Directory.SetLastWriteTimeUtc(Path.Combine(miniRepo.FullName, "apps"), DateTime.UtcNow.AddSeconds(6));
        File.SetLastWriteTimeUtc(newPkgSidecar, DateTime.UtcNow.AddSeconds(6));

        var reopenedWs2 = host.Workspace.Open(miniWsDir);
        var refreshedModel2 = reopenedWs2.LoadModel(out _);
        Check(refreshedModel2.Find("MINI_EXTRA_FLAG").Value == "y" && refreshedModel2.Find("newconfig").Value == "哈哈哈哈哈",
            "Opening workspace after creating a brand-new CSConfig.cs directory must auto-discover and compile it");
    }
    finally
    {
        CSConfigCache.ActiveWorkspaceCacheDir = null;
        try { miniRepo.Delete(true); }
        catch (IOException) { }
        catch (UnauthorizedAccessException) { }
    }

    // Multi-Arch / Synthetic 32-bit RISC-V SoC check: zero nuttx/ edits needed for non-ST, non-ARM SoCs!
    {
        var rvBoard = new SyntheticRiscv32Board();
        var rvProfile = HardwareProfile.From(rvBoard, mainSourceFile: "devicetree/board.cs");
        Check(rvProfile.ArchKconfigSymbol == "ARCH_RISCV",
            $"RISC-V ArchKconfigSymbol must be ARCH_RISCV, got '{rvProfile.ArchKconfigSymbol}'");
        Check(rvProfile.AddressBits == 32, $"RISC-V AddressBits must be 32, got {rvProfile.AddressBits}");
        Check(rvProfile.SocCompileDefinitions.SequenceEqual(["ESP32P4"]),
            "RISC-V SocCompileDefinitions must equal [ESP32P4]");
        Check(rvProfile.LinkerEntrySymbol == "__start",
            $"RISC-V LinkerEntrySymbol must be '__start', got '{rvProfile.LinkerEntrySymbol}'");
        Check(rvProfile.LinkerFlashEndSymbol == "_etext",
            $"RISC-V LinkerFlashEndSymbol must be '_etext', got '{rvProfile.LinkerFlashEndSymbol}'");
        Check(rvProfile.ConfigSymbols["ARCH"].Value == "risc-v" &&
              rvProfile.ConfigSymbols["ARCH_RISCV"].Value == "y" &&
              !rvProfile.ConfigSymbols.ContainsKey("ARCH_RISC-V"),
            "RISC-V ConfigSymbols must emit ARCH=risc-v and ARCH_RISCV=y (never ARCH_RISC-V)");

        var rvFacts = NuttXHardwareLoader.CreateFacts(rvProfile);
        Check(rvFacts.ModuleFilter is not null &&
              rvFacts.ModuleFilter("nuttx/arch/CSConfig.cs") &&
              rvFacts.ModuleFilter("nuttx/arch/risc-v/CSConfig.cs") &&
              rvFacts.ModuleFilter("nuttx/arch/risc-v/src/common/CSConfig.cs") &&
              rvFacts.ModuleFilter("nuttx/arch/risc-v/src/rv32imafc/CSConfig.cs") &&
              !rvFacts.ModuleFilter("nuttx/arch/arm/CSConfig.cs") &&
              !rvFacts.ModuleFilter("nuttx/arch/arm/src/armv7-m/CSConfig.cs"),
            "NuttXHardwareLoader ModuleFilter must allow nuttx/arch/risc-v/src/common/** and hide arm");

        string rvMemoryLd = FirmwareLayoutEmitter.EmitMemory(rvProfile);
        Check(rvMemoryLd.Contains("flash", StringComparison.Ordinal) &&
              rvMemoryLd.Contains("ORIGIN = 0x40000000, LENGTH = 0x01000000", StringComparison.Ordinal) &&
              rvMemoryLd.Contains("sram", StringComparison.Ordinal) &&
              rvMemoryLd.Contains("ORIGIN = 0x4ff00000, LENGTH = 0x000c0000", StringComparison.Ordinal) &&
              rvMemoryLd.Contains("lp_sram", StringComparison.Ordinal),
            $"RISC-V firmware_memory.ld mismatch:\n{rvMemoryLd}");

        string rvLayoutLd = FirmwareLayoutEmitter.Emit(rvProfile);
        Check(rvLayoutLd.Contains("DEFINED(_etext)", StringComparison.Ordinal) &&
              !rvLayoutLd.Contains("_eronly", StringComparison.Ordinal),
            $"RISC-V firmware_layout.ld must use LinkerFlashEndSymbol '_etext':\n{rvLayoutLd}");

        // Transport-agnostic /dev/console: OS_CONSOLE must be enabled by TYPED_DRIVER_FRAMEWORK + DEV_CONSOLE WITHOUT OS_UART!
        var rvCfg = BoardProfiles.LoadBoard(nuttxRoot, "esp32p4-eval:nsh", rvProfile);
        Check(rvCfg.Find("OS_UART").Value == "n" &&
              rvCfg.Find("OS_CONSOLE").Value == "y",
            $"OS_CONSOLE must default to 'y' without OS_UART (got OS_UART='{rvCfg.Find("OS_UART").Value}', OS_CONSOLE='{rvCfg.Find("OS_CONSOLE").Value}')");

        // 32-bit AddressBits overflow enforcement on non-ARM (RV32) external memory window
        ExpectInvalidData(() => HardwareProfile.From(new SyntheticRiscv32OverflowBoard()), "exceeds addressable space");
        // Invalid AddressBits (e.g. 16) rejected
        ExpectInvalidData(() => HardwareProfile.From(new SyntheticBadAddressBitsBoard()), "AddressBits must be 32 or 64");

        // Scoped DiscoverPromptlessDriverSymbols must ignore unselected vendor repos under modules/
        var scopeDir = Directory.CreateTempSubdirectory("csconfig-promptless-scope-");
        try
        {
            string selMod = Path.Combine(scopeDir.FullName, "modules", "SelectedVendor", "soc");
            string unselMod = Path.Combine(scopeDir.FullName, "modules", "UnselectedVendor", "soc");
            Directory.CreateDirectory(selMod);
            Directory.CreateDirectory(unselMod);
            File.WriteAllText(Path.Combine(selMod, "CSConfig.cs"), """
                using CSConfig.Runtime;
                internal sealed class SelMenu : Menu
                {
                    internal SelMenu() { this.Config<bool>("SELECTED_VENDOR_DRV").Default(false); }
                }
                """);
            File.WriteAllText(Path.Combine(unselMod, "CSConfig.cs"), """
                using CSConfig.Runtime;
                internal sealed class UnselMenu : Menu
                {
                    internal UnselMenu() { this.Config<bool>("UNSELECTED_VENDOR_DRV").Default(false); }
                }
                """);
            var scoped = BoardProfiles.DiscoverPromptlessDriverSymbols(
                scopeDir.FullName,
                [("modules/SelectedVendor.soc", selMod)]);
            Check(scoped.Any(s => s.Symbol == "SELECTED_VENDOR_DRV") &&
                  !scoped.Any(s => s.Symbol == "UNSELECTED_VENDOR_DRV"),
                "Scoped DiscoverPromptlessDriverSymbols must NOT scan unselected vendor repos under modules/");
        }
        finally { scopeDir.Delete(true); }

        // Emitter v3 hardware.cmake purity & formatting gate for both H723 and H743
        var hwGenDir = Directory.CreateTempSubdirectory("csconfig-hwcmake-v3-");
        try
        {
            foreach (string boardId in new[] { "ics-stm32h723zg", "ics-stm32h743xi" })
            {
                string manifest = Path.Combine(repoRoot, "modules", "ICS", "boards", boardId, "module.json");
                var loadedHw = host.Hardware.Load(new HardwareLoadRequest(manifest, socManifest, "nsh"));
                string wsDir = Path.Combine(hwGenDir.FullName, boardId);
                string dtbOutDir = Path.Combine(wsDir, "dtb");
                Directory.CreateDirectory(wsDir);
                var wsStub = new StubFirmwareWorkspaceSession(wsDir);
                NuttXFirmwareGenerator.Instance.Generate(
                    new FirmwareGenerationRequest(wsStub, null!, loadedHw, dtbOutDir));

                string hwCmakePath = Path.Combine(wsDir, "hardware.cmake");
                string hwText = File.ReadAllText(hwCmakePath);
                Check(!hwText.Contains('\r'), $"{boardId} hardware.cmake must use LF only.");
                string[] hwLines = hwText.Split('\n', StringSplitOptions.RemoveEmptyEntries);
                Check(hwLines.Length == 19, $"{boardId} hardware.cmake expected 19 lines, got {hwLines.Length}:\n{hwText}");
                foreach (string line in hwLines)
                {
                    Check(line.Length <= 120, $"{boardId} hardware.cmake line exceeds 120 cols: {line}");
                    Check(!line.EndsWith(' ') && !line.EndsWith('\t'), $"{boardId} hardware.cmake has trailing whitespace: '{line}'");
                }
                Check(!hwText.Contains("NUTTX_HARDWARE_ID_", StringComparison.Ordinal) &&
                      !hwText.Contains("NUTTX_HARDWARE_BOARD_HEADER", StringComparison.Ordinal),
                    $"{boardId} hardware.cmake must omit legacy NUTTX_HARDWARE_ID_* and NUTTX_HARDWARE_BOARD_HEADER:\n{hwText}");
                Check(!File.Exists(Path.Combine(dtbOutDir, "board.dtb")) &&
                      !File.Exists(Path.Combine(dtbOutDir, "board-dtb.hex")) &&
                      File.Exists(Path.Combine(dtbOutDir, boardId + ".dtb")),
                    $"{boardId} dtb/ bundle must emit {boardId}.dtb and omit redundant board.dtb/board-dtb.hex.");
            }
        }
        finally { hwGenDir.Delete(true); }
    }

    Console.WriteLine("sim board identity, 100% peripheral-neutral contracts, locked hardware choices, Roslyn ConfigName/Firmware guards, fast-stat reload, synthetic 32-bit RISC-V SoC, and H723 board profile passed.");
}

static IEnumerable<ConfigNode> Flatten(ConfigNode node) =>
    new[] { node }.Concat(node.Children.SelectMany(Flatten));

static void Check(bool result, string message)
{
    if (!result) throw new InvalidDataException(message);
}

static void Reject(Action action)
{
    try { action(); }
    catch (ArgumentException) { return; }
    throw new InvalidDataException("Expected an invalid board edit to be rejected.");
}

static void ExpectInvalidData(Action action, string expectedSubstring)
{
    try { action(); }
    catch (InvalidDataException ex) when (ex.Message.Contains(expectedSubstring, StringComparison.Ordinal)) { return; }
    throw new InvalidDataException($"Expected InvalidDataException containing '{expectedSubstring}'.");
}

sealed record SyntheticRiscvClockPlan : IClockPlan
{
    public ulong SystemClockHz => 400_000_000UL;
    public CValue Config => new CInt(SystemClockHz, CIntKind.U32);
    public void Validate(ValidationContext ctx, IChip chip) { }
}

sealed class SyntheticRiscv32Chip(int addressBits = 32) : IChip
{
    public string Name => "ESP32P4";
    public string Architecture => "risc-v";
    public string ArchConfigSymbol => "ARCH_RISCV";
    public int AddressBits => addressBits;
    public IReadOnlyList<string> SocCompileDefinitions { get; } = ["ESP32P4"];
    public string? LinkerEntrySymbol => "__start";
    public string LinkerFlashEndSymbol => "_etext";
    public IReadOnlyDictionary<string, string> Identity { get; } = new Dictionary<string, string>(StringComparer.Ordinal)
    {
        ["chip_id"] = "esp32p4",
        ["nuttx_part"] = "ESP32P4",
        ["arch_family"] = "rv32imafc",
        ["flash_base"] = "0x40000000",
        ["flash_bytes"] = "16777216",
        ["ram_base"] = "0x4ff00000",
        ["ram_bytes"] = "786432"
    };
    public IReadOnlyList<MemoryWindow> MemoryWindows { get; } =
    [
        new MemoryWindow("FLASH", 0x40000000UL, 0x40000000UL, 16UL * 1024UL * 1024UL, 0x01UL, MemoryAccess.ReadExecute, CachePolicy.WriteThrough, 64),
        new MemoryWindow("HP_SRAM", 0x4FF00000UL, 0x4FF00000UL, 768UL * 1024UL, 0x03UL, MemoryAccess.ReadWrite, CachePolicy.WriteBack, 64),
        new MemoryWindow("LP_SRAM", 0x50108000UL, 0x50108000UL, 32UL * 1024UL, 0x01UL, MemoryAccess.ReadWrite, CachePolicy.None, 0)
    ];
    public IReadOnlyList<IProviderNode> Providers => [];
}

sealed class SyntheticRiscv32Board : BoardDefinition
{
    public override string Name => "esp32p4-eval";
    public override IChip Chip { get; } = new SyntheticRiscv32Chip();
    public override IClockPlan Clock { get; } = new SyntheticRiscvClockPlan();
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware { get; } = new() { Dtb = DtbPartition.Flash(0x40F00000UL, 64 * 1024) };
}

sealed class SyntheticRiscv32OverflowBoard : BoardDefinition
{
    public override string Name => "esp32p4-overflow";
    public override IChip Chip { get; } = new SyntheticRiscv32Chip();
    public override IClockPlan Clock { get; } = new SyntheticRiscvClockPlan();
    public override IEnumerable<IDeviceNode> Devices => [];
    public override IReadOnlyList<MemoryWindow> ExternalMemoryWindows =>
    [
        new MemoryWindow("TOO_HIGH", 0xFFFF_FF00UL, 0xFFFF_FF00UL, 0x200UL, 0x01UL, MemoryAccess.ReadWrite, CachePolicy.None, 0)
    ];
    public override FirmwareDecl Firmware { get; } = new() { Dtb = DtbPartition.Flash(0x40F00000UL, 64 * 1024) };
}

sealed class SyntheticBadAddressBitsBoard : BoardDefinition
{
    public override string Name => "esp32p4-badbits";
    public override IChip Chip { get; } = new SyntheticRiscv32Chip(addressBits: 16);
    public override IClockPlan Clock { get; } = new SyntheticRiscvClockPlan();
    public override IEnumerable<IDeviceNode> Devices => [];
    public override FirmwareDecl Firmware { get; } = new() { Dtb = DtbPartition.Flash(0x40F00000UL, 64 * 1024) };
}

sealed class StubFirmwareWorkspaceSession(string wsDir) : IWorkspaceSession
{
    public string WorkspaceDirectory => wsDir;
    public string SourceRoot => wsDir;
    public string Profile => "nsh";
    public string UserConfigFile => Path.Combine(wsDir, "product.csconfig");
    public string? SnapshotFile => null;
    public string? BaselineFile => null;
    public string HeaderFile => Path.Combine(wsDir, "config.h");
    public string? ResolvedConfigFile => null;
    public string? HardwareMetadataFile => Path.Combine(wsDir, "hardware.cmake");
    public string GeneratedOutputDirectory => Path.Combine(wsDir, "generated", "typed");
    public string SourceSummary => wsDir;
    public bool HasHardware => true;
    public ProjectIdentity? Project => null;
    public string? ResolveSource(string key) => null;
    public void RequireRegisteredProject() { }
    public IDisposable LockPublication() => throw new NotSupportedException();
    public ConvertedConfig LoadModel(out IReadOnlyList<string> warnings, string? userFile = null, bool loadDefaultUserFile = true) => throw new NotSupportedException();
    public void SaveUserConfig(ConvertedConfig model, string? path = null) => throw new NotSupportedException();
    public void SaveBaseline(ConvertedConfig model, string? path = null) => throw new NotSupportedException();
}
