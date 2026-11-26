"""Build the real H723 board author in-process against a separately located SoC checkout."""
import json
import os
import re
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest


CSCONFIG = Path(__file__).resolve().parents[1]
MODULES = CSCONFIG.parents[2] / "modules"


def parse_hardware_cmake(path: Path) -> dict[str, str]:
    values = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        m = re.match(r"^set\(([A-Z0-9_]+)\s+\[(=+)\[(.*)\]\2\]\)$", line.strip())
        if m:
            values[m.group(1)] = m.group(3)
    return values


def install_lab_board(boards):
    shutil.copytree(MODULES / "ICS", boards, ignore=shutil.ignore_patterns("bin", "obj"))
    board = boards / "boards/laboratory-product"
    (boards / "boards/ics-stm32h723zg").rename(board)
    package = boards / "csconfig-package.json"
    spec = json.loads(package.read_text())
    spec.update(id="LabBoards", displayName="Laboratory boards")
    spec["modules"][0].update(id="lab-h723", manifest="boards/laboratory-product/module.json")
    package.write_text(json.dumps(spec))
    manifest = board / "module.json"
    spec = json.loads(manifest.read_text())
    spec.update(target="LabModules::ReferenceBoard", deviceTreeAuthor="devicetree/lab.cs")
    manifest.write_text(json.dumps(spec))
    entry = board / "devicetree/lab.cs"
    (board / "devicetree/board.cs").rename(entry)
    entry.write_text(entry.read_text().replace('BoardName = "ics-stm32h723zg"',
                     'BoardName = "lab-h723"').replace('"/dev/uart1"', '"/dev/lab-uart"'))
    baseline = board / "configs/typed-base/defconfig"
    baseline.write_text(baseline.read_text().replace("ICS_STM32H723ZG", "LAB_H723")
                        .replace("ics-stm32h723zg", "lab-h723"))
    return board


class SelectedBoardTest(unittest.TestCase):
    def test_native_rule_snapshot_uses_published_module_path(self):
        sdk = MODULES.parent
        cli = [sys.executable, "-B", str(CSCONFIG / "ProjectInit/project.py")]
        with tempfile.TemporaryDirectory() as tmp:
            work = Path(tmp)
            boards = work / "board package checkout"
            install_lab_board(boards)
            soc = work / "chip checkout"
            shutil.copytree(MODULES / "ST", soc, ignore=shutil.ignore_patterns("bin", "obj", "__pycache__"))
            emitter = soc / "soc/stm32/h7/host/export/Stm32H7ConfigEmitter.cs"
            emitter.write_text(emitter.read_text().replace("/* STM32H7 silicon, clock tree",
                                                           "/* relocated soc: STM32H7 silicon, clock tree"))
            author = soc / "soc/stm32/h7/source-check/CSConfig.cs"
            author.parent.mkdir()
            author.write_text("""using CSConfig.Runtime;
namespace Test.Source;
internal sealed class NativeRule : Menu
{
    public Config<bool> Enabled { get; }
    public Config<bool> Required { get; }
    internal NativeRule() : base("Native")
    {
        Enabled = this.Config("SOURCE_ENABLED", "Enabled", true);
        Required = this.Config("SOURCE_REQUIRED", "Required", false);
        if (Enabled.Value)
            Symbols.SourceRequired.Value = true;
    }
}
""", encoding="utf-8")
            env = dict(os.environ, CSCONFIG_REGISTRY_ROOT=str(work / "registry"))
            project = work / "product"
            build = work / "build"
            subprocess.run([*cli, "register", sdk / "nuttx", sdk / "apps", boards, soc],
                           env=env, check=True)
            subprocess.run([*cli, "init", project, "--kernel", "NuttX-ICS", "--apps", "NuttX-Apps",
                            "--board", "LabBoards/lab-h723", "--config", "typed-base"], env=env, check=True)
            subprocess.run(["cmake", "-S", project, "-B", build, "-G", "Ninja"], env=env, check=True)

            runtime = Path((build / "csconfig-host.txt").read_text(encoding="utf-8").strip())
            self.assertTrue(runtime.is_file())
            self.assertTrue(runtime.resolve().is_relative_to((build / "tools/csconfig").resolve()))
            self.assertFalse((build / "board-tree").exists())
            self.assertFalse((build / "hardware.cmake").exists())
            self.assertFalse((build / "generated/typed").exists())
            self.assertFalse((build / "include/nuttx/config.h").exists())

            snapshot = work / "product.csconfig"
            subprocess.run([str(runtime), "save-user", "--workspace", str(build), "--output", str(snapshot)],
                           env=env, check=True)
            saved_doc = json.loads(snapshot.read_text(encoding="utf-8"))
            rule = saved_doc["symbols"]["CONFIG_SOURCE_REQUIRED"]
            self.assertEqual(rule["reasons"][0]["location"], "modules/ST/stm32h7/source-check/CSConfig.cs:11")
            self.assertEqual(saved_doc["project"]["board"]["module"], "LabBoards")

            published = build / "generated/typed"
            dt_export = ["cmake", "--build", str(build), "--target", "devicetree"]
            cfg_export = ["cmake", "--build", str(build), "--target", "config-header"]
            subprocess.run(dt_export, env=env, check=True)
            self.assertFalse((build / "include/nuttx/config.h").exists())
            self.assertFalse((build / ".config").exists())

            hw_cmake = build / "hardware.cmake"
            self.assertTrue(hw_cmake.is_file())
            hw_vars = parse_hardware_cmake(hw_cmake)
            self.assertEqual(hw_vars["NUTTX_HARDWARE_BOARD"], "lab-h723")
            self.assertEqual(hw_vars["NUTTX_HARDWARE_ARCH"], "arm")
            self.assertEqual(hw_vars["NUTTX_HARDWARE_ARCH_FAMILY"], "armv7-m")
            self.assertEqual(hw_vars["NUTTX_HARDWARE_CMSIS_PART_DEFINE"], "STM32H723xx")
            self.assertEqual(hw_vars["NUTTX_HARDWARE_CPU_FLAGS"], "-mcpu=cortex-m7 -mthumb")
            self.assertEqual(hw_vars["NUTTX_HARDWARE_LINKER_SCRIPT"], "native/scripts/flash.ld")
            self.assertEqual(hw_vars["NUTTX_HARDWARE_BOARD_HEADER"], "stm32h7_config.h")
            initial_graph = (published / "platform_description.c").read_text(encoding="utf-8")
            self.assertIn('"/dev/lab-uart"', initial_graph)

            subprocess.run(cfg_export, env=env, check=True)
            config = build / ".config"
            header = build / "include/nuttx/config.h"
            self.assertIn("CONFIG_SYSTEM_DD=y", config.read_text())
            self.assertIn("#define CONFIG_OS_UART 1", header.read_text())
            self.assertNotIn("#define CONFIG_OS_DMA 1", header.read_text())

            edits = work / "software-edits.json"
            edits.write_text(json.dumps({
                "CONFIG_OS_DMA": "y",
                "CONFIG_SYSTEM_DD": "n",
                "CONFIG_ARMV7M_DCACHE_WRITETHROUGH": "y",
                "CONFIG_ARM_FPU_ABI_SOFT": "y",
                "CONFIG_ARMV7M_BASEPRI_WAR": "y",
                "CONFIG_ARMV7M_ITCM": "y"
            }))
            subprocess.run([str(runtime), "save-user", "--workspace", str(build),
                            "--output", str(build / "product.csconfig"), "--edits", str(edits)],
                           env=env, check=True)
            subprocess.run(dt_export, env=env, check=True)
            subprocess.run(cfg_export, env=env, check=True)
            self.assertIn("CONFIG_OS_DMA=y", config.read_text())
            self.assertIn("CONFIG_ARMV7M_DCACHE_WRITETHROUGH=y", config.read_text())
            self.assertIn("CONFIG_ARM_FPU_ABI_SOFT=y", config.read_text())
            self.assertIn("CONFIG_ARMV7M_BASEPRI_WAR=y", config.read_text())
            self.assertIn("CONFIG_ARMV7M_ITCM=y", config.read_text())
            self.assertNotIn("CONFIG_SYSTEM_DD_STATS=y", config.read_text())
            self.assertNotIn("#define CONFIG_SYSTEM_DD 1", header.read_text())
            self.assertIn("#define CONFIG_OS_DMA 1", header.read_text())
            self.assertIn("#define CONFIG_ARMV7M_DCACHE_WRITETHROUGH 1", header.read_text())
            self.assertIn("#define CONFIG_ARM_FPU_ABI_SOFT 1", header.read_text())
            self.assertIn("#define CONFIG_ARMV7M_BASEPRI_WAR 1", header.read_text())
            self.assertIn("#define CONFIG_ARMV7M_ITCM 1", header.read_text())
            self.assertEqual(sorted(p.name for p in published.iterdir()),
                             ["platform_description.c", "product_profile.h", "stm32h7_config.h"])
            expected_header = (published / "stm32h7_config.h").read_bytes()
            self.assertIn(b"/* relocated soc: STM32H7 silicon, clock tree", expected_header)
            self.assertIn(b"#define DT_STM32H7_PLL1_M ", expected_header)

            direct_dt = [str(runtime), "export-devicetree", "--workspace", str(build)]
            board_header = published / "stm32h7_config.h"
            board_header.write_text("#error intentionally replaced board header\n")
            subprocess.run(direct_dt, env=env, check=True)
            self.assertEqual(board_header.read_bytes(), expected_header)
            board_header.unlink()
            subprocess.run(direct_dt, env=env, check=True)
            self.assertEqual(board_header.read_bytes(), expected_header)

            edits = work / "edits.json"
            user = build / "product.csconfig"
            edits.write_text(json.dumps({"CONFIG_BOOT_SOURCE_EXTERNAL": "y"}))
            subprocess.run([str(runtime), "save-user", "--workspace", str(build),
                            "--output", str(user), "--edits", str(edits)], env=env, check=True)
            subprocess.run(direct_dt, env=env, check=True)
            self.assertEqual(sorted(p.name for p in published.iterdir()),
                             ["board.dtb", "stm32h7_config.h"])
            self.assertEqual((published / "stm32h7_config.h").read_bytes(), expected_header)
            dtb = (published / "board.dtb").read_bytes()
            self.assertEqual(dtb[:4], bytes.fromhex("d00dfeed"))
            for field in (b"pll-input-divider", b"clock.PLL", b"clock.SYSCLK", b"clock.AHB", b"clock.APB", b"vendor-hal", b"baud-rate"):
                self.assertNotIn(field, dtb)
            for field in (b"clock-resource-id", b"clock-provider-id", b"kernel-hz", b"st,serial-config-v1"):
                self.assertIn(field, dtb)

            decoded_file = work / "decoded-dtb.json"
            subprocess.run([str(runtime), "decode-dtb", str(published / "board.dtb"),
                            "--output", str(decoded_file)], env=env, check=True)
            decoded = json.loads(decoded_file.read_text(encoding="utf-8"))
            self.assertEqual(decoded["header"]["magic"], "0xd00dfeed")
            self.assertEqual(decoded["root"]["properties"]["board"]["value"], "lab-h723")

            edits.write_text(json.dumps({"CONFIG_BOOT_SOURCE_BUILTIN": "y", "CONFIG_EXPORT_DTB": "y"}))
            subprocess.run([str(runtime), "save-user", "--workspace", str(build),
                            "--user-config", str(user), "--output", str(user), "--edits", str(edits)],
                           env=env, check=True)
            subprocess.run(direct_dt, env=env, check=True)
            self.assertEqual(sorted(p.name for p in published.iterdir()),
                             ["board.dtb", "platform_description.c", "product_profile.h", "stm32h7_config.h"])

            emitter.write_text(emitter.read_text().replace("relocated soc: STM32H7", "updated soc: STM32H7"))
            subprocess.run(dt_export, env=env, check=True)
            self.assertIn(b"updated soc: STM32H7", (published / "stm32h7_config.h").read_bytes())
            user.write_text("{")
            self.assertNotEqual(subprocess.run(dt_export, env=env, capture_output=True).returncode, 0)
            self.assertFalse(published.exists())

    def test_separate_board_and_soc_hosts(self):
        sdk = MODULES.parent
        cli = [sys.executable, "-B", str(CSCONFIG / "ProjectInit/project.py")]
        with tempfile.TemporaryDirectory() as tmp:
            work = Path(tmp)
            board_pkg = work / "board checkout"
            soc_pkg = work / "soc checkout"
            shutil.copytree(MODULES / "ICS", board_pkg, ignore=shutil.ignore_patterns("bin", "obj"))
            shutil.copytree(MODULES / "ST", soc_pkg, ignore=shutil.ignore_patterns("bin", "obj", "__pycache__"))
            env = dict(os.environ, CSCONFIG_REGISTRY_ROOT=str(work / "registry"))
            project = work / "product"
            build = work / "product build"
            subprocess.run([*cli, "register", sdk / "nuttx", sdk / "apps", board_pkg, soc_pkg],
                           env=env, check=True)
            subprocess.run([*cli, "init", project, "--kernel", "NuttX-ICS", "--apps", "NuttX-Apps",
                            "--board", "ICS/ics-stm32h723zg", "--config", "typed-base"], env=env, check=True)
            subprocess.run(["cmake", "-G", "Ninja", "-S", str(project), "-B", str(build)], env=env, check=True)

            self.assertFalse((build / "board-tree").exists())
            self.assertFalse((build / "hardware.cmake").exists())
            self.assertFalse((build / "generated/typed").exists())

            subprocess.run(["cmake", "--build", str(build), "--target", "devicetree"], env=env, check=True)
            hw_vars = parse_hardware_cmake(build / "hardware.cmake")
            self.assertEqual((hw_vars["NUTTX_HARDWARE_PART"], hw_vars["NUTTX_HARDWARE_PACKAGE"], hw_vars["NUTTX_HARDWARE_CPU"]),
                             ("STM32H723ZGT6", "LQFP144", "cortex-m7"))
            self.assertEqual(hw_vars["NUTTX_HARDWARE_LINKER_SCRIPT"], "native/scripts/flash.ld")
            self.assertEqual(hw_vars["NUTTX_HARDWARE_BOARD_HEADER"], "stm32h7_config.h")
            gen = build / "generated/typed"
            self.assertEqual(sorted(p.name for p in gen.iterdir()),
                             ["platform_description.c", "product_profile.h", "stm32h7_config.h"])
            cfg_header = gen / "stm32h7_config.h"
            header = cfg_header.read_text()
            self.assertIn("#define DT_STM32H7_EARLY_CONSOLE_BAUD 115200u", header)
            self.assertIn("#define DT_STM32H7_FLASH_BYTES UINT32_C(1048576)", header)
            self.assertNotIn("DT_BOARD_UART_APP_ROWS", header)
            self.assertNotIn("DT_BOARD_UART_COUNT", header)
            self.assertRegex(header, r"#define\s+DT_STM32H7_EXT_IRQ_COUNT\s+164\b")
            self.assertNotIn("DT_STM32H7_ENABLE_ITCM", header)
            self.assertNotIn("DT_STM32H7_FPU", header)
            self.assertIn("#define DT_STM32H7_PLL1_N 275u", header)
            profile_header = gen / "product_profile.h"
            self.assertIn("#define OS_CFG_MAX_DEVICES 2u", profile_header.read_text())
            self.assertIn("#define OS_CFG_UARTS_COUNT 2u", profile_header.read_text())
            self.assertIn("#define OS_CFG_UART_RX_POOL_BYTES 256u", profile_header.read_text())
            graph = gen / "platform_description.c"
            graph_text = graph.read_text()
            self.assertIn('.path = "/dev/uart0"', graph_text)
            self.assertIn('.path = "/dev/uart1"', graph_text)
            self.assertIn('"st,stm32h7-uart"', graph_text)
            self.assertIn("OS_TRANSPORT_MODE_IRQ", graph_text)

            # A relocated SoC/board pair can tune defaults and override one port independently.
            defaults = soc_pkg / "soc/stm32/h7/host/UartDefaults.cs"
            defaults.write_text(defaults.read_text().replace("RxRingBytes = 256", "RxRingBytes = 384"))
            author = board_pkg / "boards/ics-stm32h723zg/devicetree/board.cs"
            author.write_text(author.read_text().replace('Path = "/dev/uart0"', 'RxRingBytes = 512, Path = "/dev/uart0"')
                              .replace("var primary = new BoardUart(transport)", "var primary = new BoardUart(UartTransport.Dma)")
                              .replace("Apb1Divider = 2", "Apb1Divider = 4")
                              .replace("Rx = chip.PA10", "Rx = chip.PB7").replace("/dev/uart0", "/dev/service-uart")
                              .replace("Tx: chip.DMA1.Stream1)", "Tx: chip.DMA1.Stream1, TxPriority: Stm32H7DmaPriority.High)"))
            subprocess.run(["cmake", "--build", str(build), "--target", "devicetree"], env=env, check=True)
            updated_header = cfg_header.read_text()
            self.assertRegex(updated_header, r"#define\s+DT_STM32H7_EXT_IRQ_COUNT\s+164\b")
            self.assertIn("#define DT_STM32H7_APB1_PRESCALER RCC_APB1_DIV4", updated_header)
            self.assertIn("#define OS_CFG_UART_RX_POOL_BYTES 512u", profile_header.read_text())
            source = graph.read_text()
            self.assertIn('.path = "/dev/service-uart"', source)
            self.assertNotIn('"/dev/uart0"', source)
            self.assertIn(".Priority = DMA_PRIORITY_HIGH", source)
            self.assertIn(".port = GPIOB", source)
            self.assertIn(".Pin = GPIO_PIN_7", source)

            valid = author.read_text()
            # Nonconsole disable removes every row; switching to USART2 selects its own clock/baud/pins.
            author.write_text(valid.replace('Path = "/dev/uart1"', 'Enabled = false, Path = "/dev/uart1"'))
            subprocess.run(["cmake", "--build", str(build), "--target", "devicetree"], env=env, check=True)
            self.assertNotIn("/dev/uart1", graph.read_text())
            author.write_text(valid.replace("Console = chip.USART1", "Console = chip.USART2")
                              .replace('Path = "/dev/uart1", Line = Line(115200)', 'Path = "/dev/uart1", Line = Line(460800)')
                              .replace("[primary, auxiliary]", "[auxiliary, primary]"))
            subprocess.run(["cmake", "--build", str(build), "--target", "devicetree"], env=env, check=True)
            self.assertIn("#define DT_STM32H7_EARLY_CONSOLE_BAUD 460800u", cfg_header.read_text())

            # Exercise explicit APB1 ExpectedKernelHz on USART2 with DMA2 streams.
            other = valid.replace("var auxiliary = new BoardUart(transport)", "var auxiliary = new BoardUart(UartTransport.Dma)")
            other = other.replace('Path = "/dev/uart1"', 'KernelSource = UartClockSource.Pclk1, ExpectedKernelHz = 68_750_000, Path = "/dev/uart1"')
            author.write_text(other.replace("chip.DMA1.Stream2", "chip.DMA2.Stream2").replace("chip.DMA1.Stream3", "chip.DMA2.Stream3"))
            subprocess.run(["cmake", "--build", str(build), "--target", "devicetree"], env=env, check=True)
            self.assertIn("#define DT_STM32H7_USART234578_KERNEL_HZ UINT32_C(68750000)", cfg_header.read_text())
            self.assertIn(".controller = DMA2", graph.read_text())
            self.assertIn(".Request = DMA_REQUEST_USART2_RX", graph.read_text())

            for replacement, diagnostic in (
                (("Path = ", "Enabled = false, Path = "), "requires an enabled console"),
                (('Path = "/dev/uart1", Line = Line(115200)', 'Path = "/dev/uart1", Line = Line(4150000)'), "baud error exceeds two percent"),
                (("RxRingBytes = 512", "RxRingBytes = 255"), "OSCFG_BUDGET"),
                (("Instance = chip.USART2, Tx = chip.PD5, Rx = chip.PA3",
                  "Instance = chip.USART6, Tx = chip.PC6, Rx = chip.PC7, KernelSource = UartClockSource.Hsi, ExpectedKernelHz = 64_000_000"), "sharing an RCC mux"),
            ):
                author.write_text(valid.replace(*replacement))
                failed = subprocess.run(["cmake", "--build", str(build), "--target", "devicetree"],
                                        env=env, capture_output=True, text=True)
                self.assertNotEqual(failed.returncode, 0)
                self.assertIn(diagnostic, failed.stdout + failed.stderr)
            for source_dir in ("board checkout", "soc checkout"):
                for folder in ("bin", "obj"):
                    self.assertFalse(any((work / source_dir).rglob(folder)))

    def test_external_workspace_firmware_binding_without_pregenerated_devicetree(self):
        sdk = MODULES.parent
        cli = [sys.executable, "-B", str(CSCONFIG / "ProjectInit/project.py")]
        with tempfile.TemporaryDirectory() as tmp:
            work = Path(tmp)
            board_pkg = work / "board checkout"
            soc_pkg = work / "soc checkout"
            shutil.copytree(MODULES / "ICS", board_pkg, ignore=shutil.ignore_patterns("bin", "obj"))
            shutil.copytree(MODULES / "ST", soc_pkg, ignore=shutil.ignore_patterns("bin", "obj", "__pycache__"))
            env = dict(os.environ, CSCONFIG_REGISTRY_ROOT=str(work / "registry"))
            project = work / "product"
            ext_ws = work / "ext-ws"
            fw_build = work / "fw-build"

            subprocess.run([*cli, "register", sdk / "nuttx", sdk / "apps", board_pkg, soc_pkg],
                           env=env, check=True)
            subprocess.run([*cli, "init", project, "--kernel", "NuttX-ICS", "--apps", "NuttX-Apps",
                            "--board", "ICS/ics-stm32h723zg", "--config", "typed-base"], env=env, check=True)
            subprocess.run(["cmake", "-G", "Ninja", "-S", str(project), "-B", str(ext_ws)], env=env, check=True)

            runtime = Path((ext_ws / "csconfig-host.txt").read_text(encoding="utf-8").strip())
            subprocess.run([str(runtime), "save-user", "--workspace", str(ext_ws),
                            "--output", str(ext_ws / "product.csconfig")], env=env, check=True)

            # Neither hardware.cmake, generated/typed, nor config.h exists prior to binding firmware!
            self.assertFalse((ext_ws / "hardware.cmake").exists())
            self.assertFalse((ext_ws / "generated/typed").exists())
            self.assertFalse((ext_ws / "include/nuttx/config.h").exists())

            subprocess.run([
                "cmake", "-G", "Ninja", "-S", str(sdk), "-B", str(fw_build),
                f"-DCSCONFIG_WORKSPACE={ext_ws}", "-DICS_BOARD_CONFIG=typed-base"
            ], env=env, check=True)

            targets_out = subprocess.run(
                ["ninja", "-C", str(fw_build), "-t", "targets", "all"],
                env=env, check=True, capture_output=True, text=True
            ).stdout
            for required_target in ("menuconfig:", "devicetree:", "config-header:", "ics-h723-typed-uart-sync:"):
                self.assertIn(required_target, targets_out)

            # Build-time sync-build populates external workspace artifacts + relocated verification without pre-running devicetree
            sync_out = subprocess.run(
                ["cmake", "--build", str(fw_build), "--target", "ics-h723-typed-uart-sync"],
                env=env, check=True, capture_output=True, text=True
            )
            self.assertNotIn("Re-running CMake", sync_out.stdout + sync_out.stderr)
            self.assertTrue((ext_ws / "hardware.cmake").is_file())
            self.assertTrue((ext_ws / "generated/typed/platform_description.c").is_file())
            self.assertTrue((ext_ws / "include/nuttx/config.h").is_file())
            self.assertTrue((fw_build / "ics-h723-typed-uart-inputs.stamp").is_file())

            # Editing product.csconfig must NOT trigger outer Re-running CMake on firmware build
            edits = work / "edits.json"
            edits.write_text(json.dumps({"CONFIG_ARMV7M_DCACHE_WRITETHROUGH": "y"}), encoding="utf-8")
            subprocess.run([str(runtime), "save-user", "--workspace", str(ext_ws),
                            "--user-config", str(ext_ws / "product.csconfig"),
                            "--output", str(ext_ws / "product.csconfig"),
                            "--edits", str(edits)], env=env, check=True)
            cfg_out = subprocess.run(
                ["cmake", "--build", str(fw_build), "--target", "config-header"],
                env=env, check=True, capture_output=True, text=True
            )
            self.assertNotIn("Re-running CMake", cfg_out.stdout + cfg_out.stderr)
            self.assertIn("#define CONFIG_ARMV7M_DCACHE_WRITETHROUGH 1",
                          (ext_ws / "include/nuttx/config.h").read_text(encoding="utf-8"))

            # Relocated hardware divergence is caught by sync-build against firmware board/soc packages
            author = board_pkg / "boards/ics-stm32h723zg/devicetree/board.cs"
            author.write_text(author.read_text().replace("/dev/uart0", "/dev/diverged-uart"), encoding="utf-8")
            ext_ws_diverged = work / "ext-ws-diverged"
            subprocess.run(["cmake", "-G", "Ninja", "-S", str(project), "-B", str(ext_ws_diverged)], env=env, check=True)
            rt_div = Path((ext_ws_diverged / "csconfig-host.txt").read_text(encoding="utf-8").strip())
            subprocess.run([str(rt_div), "save-user", "--workspace", str(ext_ws_diverged),
                            "--output", str(ext_ws_diverged / "product.csconfig")], env=env, check=True)
            fw_build_div = work / "fw-build-diverged"
            subprocess.run([
                "cmake", "-G", "Ninja", "-S", str(sdk), "-B", str(fw_build_div),
                f"-DCSCONFIG_WORKSPACE={ext_ws_diverged}", "-DICS_BOARD_CONFIG=typed-base"
            ], env=env, check=True)
            failed_sync = subprocess.run(
                ["cmake", "--build", str(fw_build_div), "--target", "ics-h723-typed-uart-sync"],
                env=env, capture_output=True, text=True
            )
            self.assertNotEqual(failed_sync.returncode, 0)
            self.assertIn("CSConfig hardware device tree differs from the relocated firmware packages",
                          failed_sync.stdout + failed_sync.stderr)


if __name__ == "__main__":
    unittest.main()
