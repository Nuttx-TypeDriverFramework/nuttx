#:project ../Runtime/CSConfig.Runtime.csproj
using CSConfig.Runtime;

if (args.Length < 1) throw new ArgumentException("Supply the NuttX source root.");
string nuttxRoot = Path.GetFullPath(args[0]);
string repoRoot = Path.GetFullPath(Path.Combine(nuttxRoot, ".."));
string boardManifest = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "module.json");
string socManifest = Path.Combine(repoRoot, "modules", "ST", "soc", "stm32", "h7", "module.json");
string boardRoot = Path.Combine(repoRoot, "modules", "ICS", "boards", "ics-stm32h723zg", "configs");
string baseDefconfig = Path.Combine(boardRoot, "typed-base", "defconfig");
string dmaDefconfig = Path.Combine(boardRoot, "typed-dma", "defconfig");

var sim = ConvertedConfig.LoadBoard(nuttxRoot, "sim:nsh");
Check(sim.Find("ARCH_BOARD").Value == "sim" && sim.Find("BASE_DEFCONFIG").Value == "sim/nsh" &&
    sim.Find("IDLETHREAD_STACKSIZE").Value == "4096", "sim:nsh defconfig was not applied");
Reject(() => sim.SetValues(new Dictionary<string, string> { ["ARCH_ARM"] = "y" }));
Check(sim.Find("ARCH_SIM").Value == "y", "rejected edit changed the board");

// Gate 3: every .cs file in CSConfig.Runtime and DeviceTree must be 100% chip-neutral and peripheral-neutral.
foreach (string neutralDir in new[]
{
    Path.Combine(nuttxRoot, "tools", "CSConfig", "Runtime"),
    Path.Combine(nuttxRoot, "tools", "DeviceTree")
})
{
    foreach (string csFile in Directory.EnumerateFiles(neutralDir, "*.cs", SearchOption.AllDirectories))
    {
        var segments = Path.GetRelativePath(neutralDir, csFile).Split(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
        if (segments.Any(s => s.Equals("bin", StringComparison.OrdinalIgnoreCase) || s.Equals("obj", StringComparison.OrdinalIgnoreCase)))
            continue;
        string text = File.ReadAllText(csFile);
        Check(!text.Contains("STM32", StringComparison.OrdinalIgnoreCase) &&
              !text.Contains("UartDeviceNode", StringComparison.Ordinal) &&
              !text.Contains("UartCapacities", StringComparison.Ordinal),
            $"Kernel host tool source {csFile} must remain 100% chip-neutral and peripheral-neutral.");
    }
}

{
    var irqHw = BoardTreeLoader.Load(boardManifest, socManifest, "typed-base");
    var dmaHw = BoardTreeLoader.Load(boardManifest, socManifest, "typed-dma");
    Check(irqHw.CpuFlags == "-mcpu=cortex-m7 -mthumb", $"CpuFlags must contain only core + ISA, got '{irqHw.CpuFlags}'");
    Check(irqHw.LinkerScript == "native/scripts/flash.ld" && dmaHw.LinkerScript == "native/scripts/flash.ld",
        $"LinkerScript must equal 'native/scripts/flash.ld', got '{irqHw.LinkerScript}' / '{dmaHw.LinkerScript}'");
    Check(irqHw.BoardHeaderFile == "stm32h7_config.h" && dmaHw.BoardHeaderFile == "stm32h7_config.h",
        $"BoardHeaderFile must equal 'stm32h7_config.h', got '{irqHw.BoardHeaderFile}' / '{dmaHw.BoardHeaderFile}'");

    var irq = ConvertedConfig.LoadBoard(nuttxRoot, "ics-stm32h723zg:typed-base", irqHw, defconfig: baseDefconfig);
    var dma = ConvertedConfig.LoadBoard(nuttxRoot, "ics-stm32h723zg:typed-dma", dmaHw, defconfig: dmaDefconfig);
    Check(irq.Find("OS_UART").Value == "y" && irq.Find("OS_DMA").Value == "n", "IRQ defaults");
    Check(irq.Find("ARCH_CHIP_STM32H723ZG").Value == "y" && irq.Find("ARCH_CHIP_STM32H7").Value == "y" &&
        irq.Find("ARMV7M_SYSTICK").Value == "y" && irq.Find("TIMER").Value == "y" &&
        irq.Find("TIMER_ARCH").Value == "y" && irq.Find("ARM_HAVE_DSP").Value == "y" &&
        irq.Find("ARCH_HAVE_LAZYFPU").Value == "y" && irq.Find("ARCH_HAVE_RAMFUNCS").Value == "y" &&
        irq.Find("ARM_MPU").Value == "y" && irq.Find("ARCH_FPU").Value == "y",
        "Hardware-derived STM32H723ZG identity and HAVE_* capabilities");

    // Stage 2 Read-Only Enforcement: CPU Architecture choice is hardware-locked, while Boot Mode choice is unlocked in CSConfig.
    var cpuChoice = irq.Roots.SelectMany(Flatten).Single(n => n.Kind == "choice" && n.Prompt == "CPU Architecture");
    Check(irq.Session.Find(cpuChoice.SessionKey)?.IsReadOnly == true &&
        cpuChoice.ReadOnlyReason == "由板级设备树 (board.cs) 硬件参数决定",
        "CPU Architecture choice field must be read-only with DeviceTree provenance");
    Reject(() => irq.Session.Edit(cpuChoice.SessionKey, "ARCH_RISCV"));

    // Universal Causal Provenance: Kconfig select rules expose human-readable controlling options and jump targets.
    var archUseMpu = irq.Find("ARCH_USE_MPU");
    Check(archUseMpu.Visible && !archUseMpu.Editable &&
        archUseMpu.ReadOnlyReason.Contains("MPU support (CONFIG_ARM_MPU)", StringComparison.Ordinal) &&
        archUseMpu.ActiveSelectors.Count == 1 &&
        archUseMpu.ActiveSelectors[0].Symbol == "ARM_MPU" &&
        archUseMpu.ActiveSelectors[0].TargetSessionKey == irq.Find("ARM_MPU").SessionKey,
        $"ARCH_USE_MPU must report causal provenance from ARM_MPU (got '{archUseMpu.ReadOnlyReason}')");

    var archIcache = irq.Find("ARCH_ICACHE");
    var archDcache = irq.Find("ARCH_DCACHE");
    Check(archIcache.ReadOnlyReason.Contains("CONFIG_ARMV7M_ICACHE", StringComparison.Ordinal) &&
        archIcache.ActiveSelectors.Any(s => s.Symbol == "ARMV7M_ICACHE" && s.TargetSessionKey == irq.Find("ARMV7M_ICACHE").SessionKey) &&
        archDcache.ReadOnlyReason.Contains("CONFIG_ARMV7M_DCACHE", StringComparison.Ordinal) &&
        archDcache.ActiveSelectors.Any(s => s.Symbol == "ARMV7M_DCACHE" && s.TargetSessionKey == irq.Find("ARMV7M_DCACHE").SessionKey),
        "ARCH_ICACHE and ARCH_DCACHE must report causal provenance from ARMV7M_ICACHE/ARMV7M_DCACHE");

    var unwinderChoice = irq.Roots.SelectMany(Flatten).Single(n => n.Kind == "choice" && n.Prompt == "Choose ARM unwinder");
    var framePointer = irq.Find("FRAME_POINTER");
    Check(framePointer.Visible && !framePointer.Editable &&
        framePointer.ReadOnlyReason.Contains("Choose ARM unwinder: ARM EHABI stack unwinder (CONFIG_UNWINDER_ARM)", StringComparison.Ordinal) &&
        framePointer.ActiveSelectors.Any(s => s.Symbol == "UNWINDER_ARM" && s.TargetSessionKey == unwinderChoice.SessionKey),
        $"FRAME_POINTER must report choice candidate provenance and jump to Choose ARM unwinder (got '{framePointer.ReadOnlyReason}')");

    var archHaveDebug = irq.Find("ARCH_HAVE_DEBUG");
    Check(archHaveDebug.Visible && !archHaveDebug.Editable &&
        archHaveDebug.ReadOnlyReason.Contains("CONFIG_ARCH_ARMV7M", StringComparison.Ordinal),
        $"ARCH_HAVE_DEBUG must report causal provenance from ARCH_ARMV7M (got '{archHaveDebug.ReadOnlyReason}')");

    Check(!irq.Find("OS_UART").Editable &&
        irq.Find("OS_UART").ReadOnlyReason.Contains("当前板级设备树外设运行依赖", StringComparison.Ordinal) &&
        irq.Find("OS_DMA").Editable && irq.Find("OS_DMA").ReadOnlyReason.Length == 0 &&
        !dma.Find("OS_DMA").Editable &&
        dma.Find("OS_DMA").ReadOnlyReason.Contains("当前板级设备树外设运行依赖", StringComparison.Ordinal),
        "DeviceTree peripheral requirements report read-only provenance only when required by the board profile");

    var bootChoice = irq.Roots.SelectMany(Flatten).Single(n => n.Kind == "choice" && n.Prompt == "Boot Mode");
    Check(irq.Session.Find(bootChoice.SessionKey)?.IsReadOnly == false && irq.Find("BOOT_RUNFROMFLASH").Value == "y",
        "Boot Mode choice field must be editable in CSConfig and default to BOOT_RUNFROMFLASH");
    irq.Session.Edit(bootChoice.SessionKey, "BOOT_RUNFROMISRAM");
    Check(irq.Find("BOOT_RUNFROMISRAM").Value == "y" && irq.Find("BOOT_RUNFROMFLASH").Value == "n",
        "Boot Mode choice must allow switching to BOOT_RUNFROMISRAM");
    irq.Session.Edit(bootChoice.SessionKey, "BOOT_RUNFROMFLASH");
    Check(irq.Find("BOOT_RUNFROMFLASH").Value == "y", "Boot Mode choice restored to BOOT_RUNFROMFLASH");

    // Verify ARM and ARMv7-M OS-facing menus wake up when ARCH_ARM=y / ARCH_ARMV7M=y:
    // FPU ABI, silicon errata workarounds, TCM enablement, ELF relocation, RAM vectors/funcs, and CPU caches/MPU are editable in CSConfig,
    // while physical silicon identity, clock frequencies, MPU region count, and primary Flash/SRAM geometry remain locked to DeviceTree.
    Check(!irq.Diagnostics.Any(d => d.Contains("external baseline", StringComparison.OrdinalIgnoreCase)),
        $"Expected zero legacy baseline diagnostics in typed-base/defconfig, got: {string.Join("; ", irq.Diagnostics)}");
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
        Check(!irq.Sources.Contains(prunedDriver, StringComparer.Ordinal), $"Legacy driver sidecar {prunedDriver} must be purged");

    var stackCheck = irq.Find("ARMV7M_STACKCHECK");
    var mpuRegions = irq.Find("ARM_MPU_NREGIONS");
    var hardfaultAlert = irq.Find("DEBUG_HARDFAULT_ALERT");
    var boardctl = irq.Find("BOARDCTL");
    Check(stackCheck.Visible && stackCheck.Editable, "ARMV7M_STACKCHECK menu option woke up and is editable");
    Check(mpuRegions.Visible && !mpuRegions.Editable && mpuRegions.Value == "16", "ARM_MPU_NREGIONS is locked to Cortex-M7 DeviceTree default 16");
    Check(hardfaultAlert.Visible && hardfaultAlert.Editable, "ARM fault debug menu options woke up");
    Check(boardctl.Visible && boardctl.Editable, "Board-common BOARDCTL menu options woke up");
    Check(irq.Find("UNWINDER_ARM").Value == "y", "ARM unwinder choice woke up");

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
        var node = irq.Find(editableSym);
        bool sessionEditable = irq.Session.Find(node.SessionKey)?.IsReadOnly == false;
        Check(node.Visible && node.Editable && sessionEditable && node.Value == expectedDefault,
            $"{editableSym} must be editable (!IsReadOnly) in CSConfig with default '{expectedDefault}' (got Visible={node.Visible}, Editable={node.Editable}, SessionEditable={sessionEditable}, Value='{node.Value}')");
    }

    irq.SetValues(new Dictionary<string, string>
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
    Check(irq.Find("ARMV7M_DCACHE_WRITETHROUGH").Value == "y" &&
        irq.Find("ARM_FPU_ABI_SOFT").Value == "y" &&
        irq.Find("ARMV7M_BASEPRI_WAR").Value == "y" &&
        irq.Find("ARMV7M_TARGET2_PREL").Value == "n" &&
        irq.Find("ARCH_SIZET_LONG").Value == "y" &&
        irq.Find("ARMV7M_ITCM").Value == "y" &&
        irq.Find("ARMV7M_DTCM").Value == "y" &&
        irq.Find("ARCH_RAMVECTORS").Value == "y",
        "Unlocked FPU ABI, errata, ELF relocation, size_t, TCM, and RAM vectors policies toggled in CSConfig");
    irq.SetValues(new Dictionary<string, string> { ["ARMV7M_DCACHE"] = "n", ["ARCH_FPU"] = "n" });
    Check(irq.Find("ARCH_DCACHE").Value == "n" && !irq.Find("ARMV7M_DCACHE_WRITETHROUGH").Visible && !irq.Find("ARCH_DPFPU").Visible,
        "Disabling ARMV7M_DCACHE/ARCH_FPU clears dependent cache/DPFPU options");
    irq.SetValues(new Dictionary<string, string> { ["ARM_MPU"] = "n" });
    Check(irq.Find("ARCH_USE_MPU").Value == "n", "Disabling ARM_MPU clears ARCH_USE_MPU");
    irq.SetValues(new Dictionary<string, string>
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
    })
    {
        var node = irq.Find(lockedSym);
        Check(!node.Editable && node.Value == expectedVal &&
            (!node.Visible || node.ReadOnlyReason == "由板级设备树 (board.cs) 硬件参数决定"),
            $"{lockedSym} must be locked to DeviceTree value '{expectedVal}' with hardware provenance (got Editable={node.Editable}, Value='{node.Value}', Reason='{node.ReadOnlyReason}')");
    }
    Reject(() => irq.SetValues(new Dictionary<string, string> { ["ARM_THUMB"] = "n" }));
    Reject(() => irq.SetValues(new Dictionary<string, string> { ["NCPUS"] = "2" }));
    Reject(() => irq.SetValues(new Dictionary<string, string> { ["ARM_MPU_NREGIONS"] = "8" }));
    Reject(() => irq.SetValues(new Dictionary<string, string> { ["RAM_START"] = "0x20000000" }));
    Reject(() => irq.SetValues(new Dictionary<string, string> { ["FLASH_SIZE"] = "524288" }));

    // Also verify mutating CPU Architecture from inside an active transaction/Changed handler is rejected and rolls back.
    var stackCheckItem = irq.Session.FindItem(stackCheck.SessionKey)!;
    EventHandler mutateLockedChoiceInBatch = (_, _) => irq.Session.Edit(cpuChoice.SessionKey, "ARCH_RISCV");
    stackCheckItem.Changed += mutateLockedChoiceInBatch;
    try
    {
        Reject(() => irq.Session.Edit(stackCheck.SessionKey, "true"));
        Check(irq.Find("ARCH_ARM").Value == "y" && irq.Find("ARMV7M_STACKCHECK").Value == "n",
            "Rejected nested choice mutation must roll back cleanly");
    }
    finally
    {
        stackCheckItem.Changed -= mutateLockedChoiceInBatch;
    }

    irq.SetValue(stackCheck, "y");
    Check(irq.Find("ARMV7M_STACKCHECK").Value == "y" && irq.Find("ARMV7M_STACKCHECK_BREAKPOINT").Editable,
        "Enabling ARMV7M_STACKCHECK wakes up ARMV7M_STACKCHECK_BREAKPOINT");
    irq.SetValue(stackCheck, "n");

    string uartHeader = Path.GetTempFileName();
    try
    {
        irq.ExportHeader(uartHeader);
        string header = File.ReadAllText(uartHeader);
        Check(header.Contains("#define CONFIG_OS_UART 1") && !header.Contains("#define CONFIG_OS_DMA 1") &&
            header.Contains("#define CONFIG_OS_CONSOLE 1") &&
            header.Contains("#define CONFIG_INIT_ENTRYPOINT nsh_main") &&
            header.Contains("#define CONFIG_TESTING_TYPED_UART 1") &&
            header.Contains("#undef CONFIG_BOARD_MEMORY_RANGE") &&
            header.Contains("__INCLUDE_NUTTX_CONFIG_H") &&
            irq.Find("OS_CONSOLE").Editable, "IRQ configuration header");
    }
    finally { File.Delete(uartHeader); }
    irq.SetValue(irq.Find("OS_DMA"), "y");
    Check(dma.Find("OS_DMA").Value == "y" && dma.Find("BASE_DEFCONFIG").Value == "ics-stm32h723zg/typed-dma", "DMA author policy and #include defconfig");
    Reject(() => dma.SetValue(dma.Find("OS_DMA"), "n"));
    Check(dma.Find("OS_DMA").Value == "y", "rejected edit changed required DMA");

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
                internal RootMenu()
                {
                    Enabled = this.Config("MINI_ENABLED", "Enabled", true);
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

        // 1st load: cold compile & writes stat file with EXT|-1 (no ExternalSymbols.txt).
        Check(ConvertedConfig.Load(miniRepo.FullName).Find("MINI_TIMEOUT").Value == "10", "Initial load without ExternalSymbols.txt");
        // 2nd load: hits TryLoadViaFastStat with EXT|-1.
        Check(ConvertedConfig.Load(miniRepo.FullName).Find("MINI_TIMEOUT").Value == "10", "Warm fast-stat load without ExternalSymbols.txt");
        // 3rd load after in-place edit: must NOT short-circuit on EXT|-1 or stale repo cache!
        File.WriteAllText(appSidecar, AppCode(42));
        File.SetLastWriteTimeUtc(appSidecar, DateTime.UtcNow.AddSeconds(2));
        Check(ConvertedConfig.Load(miniRepo.FullName).Find("MINI_TIMEOUT").Value == "42",
            "Fast-stat and in-process reload must detect CSConfig.cs edits even when ExternalSymbols.txt is absent");
    }
    finally { miniRepo.Delete(true); }

    Console.WriteLine("sim board identity, 100% peripheral-neutral contracts, locked hardware choices, fast-stat reload without ExternalSymbols.txt, in-process H723 IRQ/DMA profiles, and ARM/ARMv7-M menu wake-up passed.");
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
