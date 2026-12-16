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
    shutil.rmtree(boards / "boards/ics-stm32h743xi", ignore_errors=True)
    package = boards / "csconfig-package.json"
    package.write_text(
        json.dumps({
            "id": "LabBoards",
            "kind": "modules",
            "version": "1.0.0",
            "displayName": "Laboratory boards",
            "modules": ["boards/laboratory-product"],
        }, indent=2) + "\n",
        encoding="utf-8",
    )
    manifest = board / "module.json"
    spec = json.loads(manifest.read_text(encoding="utf-8"))
    spec.update(id="LabBoards.lab-h723", deviceTreeAuthor="devicetree/lab.cs")
    manifest.write_text(json.dumps(spec, indent=2) + "\n", encoding="utf-8")
    entry = board / "devicetree/lab.cs"
    shutil.rmtree(board / "devicetree/derived", ignore_errors=True)
    (board / "devicetree/board.cs").rename(entry)
    entry.write_text(
        entry.read_text(encoding="utf-8")
        .replace('Name => "ics-stm32h723zg"', 'Name => "lab-h723"')
        .replace('"uart1"', '"lab_uart"'),
        encoding="utf-8",
    )
    return board


class SelectedBoardTest(unittest.TestCase):
    def test_native_rule_snapshot_uses_published_module_path(self):
        sdk = MODULES.parent
        cli = [sys.executable, "-B", str(CSCONFIG / "ProjectInit/project.py")]
        with tempfile.TemporaryDirectory() as tmp:
            work = Path(tmp)
            boards = work / "board package checkout"
            board_dir = install_lab_board(boards)
            soc = work / "chip checkout"
            driver = work / "driver checkout"
            phy = work / "phy checkout"
            shutil.copytree(MODULES / "ST", soc, ignore=shutil.ignore_patterns("bin", "obj", "__pycache__"))
            shutil.copytree(MODULES / "Memory", driver, ignore=shutil.ignore_patterns("bin", "obj", "__pycache__"))
            shutil.copytree(MODULES / "Network", phy, ignore=shutil.ignore_patterns("bin", "obj", "__pycache__"))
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
            subprocess.run([*cli, "register", sdk / "nuttx", sdk / "apps", boards, soc, driver, phy],
                           env=env, check=True)
            subprocess.run([*cli, "init", project, "--kernel", "NuttX-ICS", "--apps", "NuttX-Apps",
                            "--board", "LabBoards.lab-h723", "--config", "nsh"], env=env, check=True)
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
            self.assertEqual(saved_doc["kind"], "product")
            self.assertNotIn("formatVersion", saved_doc)
            self.assertNotIn("profile", saved_doc)
            self.assertNotIn("snapshot", saved_doc)
            self.assertNotIn("definitionId", saved_doc["project"])
            self.assertEqual(saved_doc["project"]["board"], {"id": "LabBoards.lab-h723", "profile": "nsh"})
            # External save-user ("Save As...") must not pollute build/config-snapshot.json (U6-F2).
            self.assertFalse((build / "config-snapshot.json").exists())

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
            self.assertEqual(hw_vars["NUTTX_HARDWARE_SOC_DEFINES"], "STM32H723xx")
            self.assertNotIn("NUTTX_HARDWARE_CMSIS_PART_DEFINE", hw_vars)
            self.assertEqual(hw_vars["NUTTX_HARDWARE_LINKER_ENTRY_SYMBOL"], "start")
            self.assertEqual(hw_vars["NUTTX_HARDWARE_CPU_FLAGS"], "-mcpu=cortex-m7 -mthumb")
            self.assertEqual(hw_vars["NUTTX_HARDWARE_LINKER_SCRIPT"], "native/scripts/flash.ld")
            self.assertNotIn("NUTTX_HARDWARE_BOARD_HEADER", hw_vars)
            self.assertEqual([k for k in hw_vars if k.startswith("NUTTX_HARDWARE_ID_")], [])
            self.assertEqual(len(hw_vars["NUTTX_HARDWARE_FINGERPRINT"]), 64)
            self.assertEqual(
                sorted(p.name for p in published.iterdir()),
                ["board-dtb.hex", "board-sdk", "board.dtb", "default_dtb.c", "devices.h", "firmware_fingerprint.h", "firmware_layout.ld", "firmware_memory.ld", "onchip_heap_spec.json", "typed_firmware.c"],
            )
            self.assertEqual(
                sorted(p.name for p in (published / "board-sdk").iterdir()),
                ["LabBoards.lab-h723.board.dll", "Memory.w25qxx.device.dll", "Network.yt8512h.device.dll", "ST.stm32h7.soc.dll"],
            )

            decoded_file = work / "decoded-dtb.json"
            subprocess.run([str(runtime), "decode-dtb", str(published / "board.dtb"),
                            "--output", str(decoded_file)], env=env, check=True)
            decoded = json.loads(decoded_file.read_text(encoding="utf-8"))
            self.assertNotIn("earlyHeader", decoded)
            self.assertEqual(decoded["header"]["magic"], "0xd00dfeed")
            self.assertNotIn("clock-config", decoded["root"]["properties"])
            self.assertNotIn("system-clock-hz", decoded["root"]["properties"])
            self.assertEqual(decoded["root"]["properties"]["format-version"]["value"], 2)
            self.assertEqual(len(decoded["root"]["properties"]["firmware-fingerprint"]["hex"]), 64)
            self.assertNotEqual(decoded["root"]["properties"]["firmware-fingerprint"]["hex"], "0" * 64)
            self.assertEqual(decoded["root"]["properties"]["board"]["value"], "lab-h723")
            self.assertIn("lab_uart", decoded["root"]["nodes"]["devices"]["nodes"])

            subprocess.run(cfg_export, env=env, check=True)
            diag_doc = json.loads((build / "config-snapshot.json").read_text(encoding="utf-8"))
            rule = diag_doc["symbols"]["CONFIG_SOURCE_REQUIRED"]
            self.assertEqual(rule["reasons"][0]["location"], "modules/ST.stm32h7/source-check/CSConfig.cs:11")
            config = build / ".config"
            header = build / "include/nuttx/config.h"
            self.assertIn("CONFIG_SYSTEM_DD=y", config.read_text())
            self.assertIn("#define CONFIG_OS_UART 1", header.read_text())
            self.assertIn("#define CONFIG_STM32H7_UART 1", header.read_text())
            self.assertIn("#define CONFIG_OS_DMA 1", header.read_text())

            edits = work / "software-edits.json"
            edits.write_text(json.dumps({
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
            self.assertIn("CONFIG_ARMV7M_DCACHE_WRITETHROUGH=y", config.read_text())
            self.assertIn("CONFIG_ARM_FPU_ABI_SOFT=y", config.read_text())
            self.assertIn("CONFIG_ARMV7M_BASEPRI_WAR=y", config.read_text())
            self.assertIn("CONFIG_ARMV7M_ITCM=y", config.read_text())
            self.assertNotIn("CONFIG_SYSTEM_DD_STATS=y", config.read_text())
            self.assertNotIn("#define CONFIG_SYSTEM_DD 1", header.read_text())
            self.assertIn("#define CONFIG_ARMV7M_DCACHE_WRITETHROUGH 1", header.read_text())
            self.assertIn("#define CONFIG_ARM_FPU_ABI_SOFT 1", header.read_text())
            self.assertIn("#define CONFIG_ARMV7M_BASEPRI_WAR 1", header.read_text())
            self.assertIn("#define CONFIG_ARMV7M_ITCM 1", header.read_text())

            direct_dt = [str(runtime), "export-devicetree", "--workspace", str(build)]
            expected_dtb = (published / "board.dtb").read_bytes()
            (published / "board.dtb").write_bytes(b"corrupted")
            subprocess.run(direct_dt, env=env, check=True)
            self.assertEqual((published / "board.dtb").read_bytes(), expected_dtb)
            (published / "board.dtb").unlink()
            subprocess.run(direct_dt, env=env, check=True)
            self.assertEqual((published / "board.dtb").read_bytes(), expected_dtb)

            # Adding a derived board emits <derived>.dtb alongside board.dtb
            derived_dir = board_dir / "devicetree/derived"
            derived_dir.mkdir(parents=True, exist_ok=True)
            (derived_dir / "board_b.cs").write_text("""using CSConfig.Hardware;
using CSConfig.NuttX.Families;
using ST.STM32.STM32H7;
using ST.STM32.STM32H7.Host;

namespace ICS.Boards;

public sealed class LabBoardB : DerivedBoard<IcsStm32H723ZgBoard>
{
    public override string Name => "lab-h723-b";
    public override IEnumerable<IDeviceNode> Devices
    {
        get
        {
            var h7 = (PartSelection)Chip;
            return
            [
                Base.Device("uart0"),
                Base.Device("sd0"),
                new Uart("uart2", h7.USART3)
                {
                    Tx = h7.PB10, Rx = h7.PB11,
                    Line = UartFamily.Line(9600, UartParity.Even),
                },
            ];
        }
    }
    public override Aliases Aliases => [Alias.Bind("debug", "uart0"), Alias.Bind("modbus", "uart2"), Alias.Bind("sdcard", "sd0")];
    public override Chosen Chosen => new() { Console = "uart0", Policies = [PosixVfs.Block("sd0")] };
}
""", encoding="utf-8")
            subprocess.run(["cmake", "-S", project, "-B", build, "-G", "Ninja"], env=env, check=True)
            subprocess.run([str(runtime), "save-user", "--workspace", str(build),
                            "--output", str(build / "product.csconfig"), "--edits", str(edits)],
                           env=env, check=True)
            subprocess.run(dt_export, env=env, check=True)
            self.assertEqual(
                sorted(p.name for p in published.iterdir()),
                ["board-dtb.hex", "board-sdk", "board.dtb", "default_dtb.c", "derived_constants_check.c", "devices.h", "firmware_fingerprint.h", "firmware_layout.ld", "firmware_memory.ld",
                 "lab-h723-b-dtb.hex", "lab-h723-b.dtb", "onchip_heap_spec.json", "typed_firmware.c"],
            )
            decoded_b = work / "decoded-b.json"
            subprocess.run([str(runtime), "decode-dtb", str(published / "lab-h723-b.dtb"),
                            "--output", str(decoded_b)], env=env, check=True)
            self.assertEqual(json.loads(decoded_b.read_text(encoding="utf-8"))["root"]["properties"]["board"]["value"],
                             "lab-h723-b")

            user = build / "product.csconfig"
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
            driver_pkg = work / "driver checkout"
            phy_pkg = work / "phy checkout"
            shutil.copytree(MODULES / "ICS", board_pkg, ignore=shutil.ignore_patterns("bin", "obj"))
            shutil.copytree(MODULES / "ST", soc_pkg, ignore=shutil.ignore_patterns("bin", "obj", "__pycache__"))
            shutil.copytree(MODULES / "Memory", driver_pkg, ignore=shutil.ignore_patterns("bin", "obj", "__pycache__"))
            shutil.copytree(MODULES / "Network", phy_pkg, ignore=shutil.ignore_patterns("bin", "obj", "__pycache__"))
            env = dict(os.environ, CSCONFIG_REGISTRY_ROOT=str(work / "registry"))
            project = work / "product"
            build = work / "product build"
            subprocess.run([*cli, "register", sdk / "nuttx", sdk / "apps", board_pkg, soc_pkg, driver_pkg, phy_pkg],
                           env=env, check=True)
            subprocess.run([*cli, "init", project, "--kernel", "NuttX-ICS", "--apps", "NuttX-Apps",
                            "--board", "ICS.stm32h723zg", "--config", "nsh"], env=env, check=True)
            subprocess.run(["cmake", "-G", "Ninja", "-S", str(project), "-B", str(build)], env=env, check=True)

            self.assertFalse((build / "board-tree").exists())
            self.assertFalse((build / "hardware.cmake").exists())
            self.assertFalse((build / "generated/typed").exists())

            runtime = Path((build / "csconfig-host.txt").read_text(encoding="utf-8").strip())
            subprocess.run(["cmake", "--build", str(build), "--target", "devicetree"], env=env, check=True)
            hw_vars = parse_hardware_cmake(build / "hardware.cmake")
            self.assertEqual((hw_vars["NUTTX_HARDWARE_PART"], hw_vars["NUTTX_HARDWARE_PACKAGE"], hw_vars["NUTTX_HARDWARE_CPU"]),
                             ("STM32H723ZGT6", "LQFP144", "cortex-m7"))
            self.assertEqual(hw_vars["NUTTX_HARDWARE_LINKER_SCRIPT"], "native/scripts/flash.ld")
            self.assertNotIn("NUTTX_HARDWARE_BOARD_HEADER", hw_vars)
            self.assertEqual([k for k in hw_vars if k.startswith("NUTTX_HARDWARE_ID_")], [])
            self.assertEqual(len(hw_vars["NUTTX_HARDWARE_FINGERPRINT"]), 64)
            gen = build / "generated/typed"
            self.assertEqual(
                sorted(p.name for p in gen.iterdir()),
                ["board-dtb.hex", "board-sdk", "board.dtb", "default_dtb.c", "derived_constants_check.c", "devices.h", "firmware_fingerprint.h", "firmware_layout.ld", "firmware_memory.ld",
                 "ics-stm32h723zg-b-dtb.hex", "ics-stm32h723zg-b.dtb", "onchip_heap_spec.json", "typed_firmware.c"],
            )
            self.assertEqual(
                sorted(p.name for p in (gen / "board-sdk").iterdir()),
                ["ICS.stm32h723zg.board.dll", "Memory.w25qxx.device.dll", "Network.yt8512h.device.dll", "ST.stm32h7.soc.dll"],
            )

            decoded_path = work / "decoded.json"
            subprocess.run([str(runtime), "decode-dtb", str(gen / "board.dtb"), "--output", str(decoded_path)],
                           env=env, check=True)
            decoded = json.loads(decoded_path.read_text(encoding="utf-8"))
            self.assertNotIn("earlyHeader", decoded)
            self.assertEqual(decoded["header"]["magic"], "0xd00dfeed")
            self.assertNotIn("clock-config", decoded["root"]["properties"])
            self.assertNotIn("system-clock-hz", decoded["root"]["properties"])
            self.assertEqual(decoded["root"]["properties"]["format-version"]["value"], 2)
            self.assertEqual(len(decoded["root"]["properties"]["firmware-fingerprint"]["hex"]), 64)
            self.assertNotEqual(decoded["root"]["properties"]["firmware-fingerprint"]["hex"], "0" * 64)
            self.assertEqual(decoded["root"]["properties"]["board"]["value"], "ics-stm32h723zg")
            self.assertEqual(decoded["root"]["nodes"]["chosen"]["properties"]["console"]["value"], "uart0")
            self.assertEqual(decoded["root"]["nodes"]["aliases"]["properties"]["debug"]["value"], "uart0")
            self.assertEqual(decoded["root"]["nodes"]["aliases"]["properties"]["modbus"]["value"], "uart1")
            self.assertEqual(decoded["root"]["nodes"]["aliases"]["properties"]["sdcard"]["value"], "sd0")
            devices = decoded["root"]["nodes"]["devices"]["nodes"]
            self.assertEqual(devices["uart0"]["nodes"]["family-config"]["nodes"]["dma"]["properties"]["rx_mode"]["value"], 2)
            self.assertEqual(devices["uart0"]["nodes"]["family-config"]["nodes"]["dma"]["properties"]["tx_mode"]["value"], 2)
            self.assertEqual(devices["uart1"]["nodes"]["family-config"]["nodes"]["dma"]["properties"]["rx_mode"]["value"], 2)
            self.assertEqual(devices["sd0"]["nodes"]["family-config"]["properties"]["vfs_path"]["value"], "/dev/sd0")

            # Mutating board.cs updates board.dtb cleanly.
            author = board_pkg / "boards/ics-stm32h723zg/devicetree/board.cs"
            valid = author.read_text(encoding="utf-8")
            uart1_body = (
                "Tx = H723.PD5, Rx = H723.PA3,\n"
                "                    RxIo = Io.Dma(H723.DMA1.Stream2), TxIo = Io.Dma(H723.DMA1.Stream3),"
            )
            self.assertIn("Rx = H723.PA10", valid)
            self.assertIn(uart1_body, valid)
            author.write_text(
                valid.replace("Rx = H723.PA10", "Rx = H723.PB7")
                .replace(
                    uart1_body,
                    "Tx = H723.PD5, Rx = H723.PA3,\n"
                    "                    Line = UartFamily.Line(460800),\n"
                    "                    RxIo = Io.Dma(H723.DMA1.Stream2), TxIo = Io.Dma(H723.DMA1.Stream3),",
                ),
                encoding="utf-8",
            )
            subprocess.run(["cmake", "--build", str(build), "--target", "devicetree"], env=env, check=True)
            subprocess.run([str(runtime), "decode-dtb", str(gen / "board.dtb"), "--output", str(decoded_path)],
                           env=env, check=True)
            updated = json.loads(decoded_path.read_text(encoding="utf-8"))
            self.assertEqual(
                updated["root"]["nodes"]["devices"]["nodes"]["uart1"]["nodes"]["family-config"]["nodes"]["initial_line"]["properties"]["baudrate"]["value"],
                460800,
            )

            for replacement, diagnostic in (
                (('Console = "uart0"', 'Console = "missing_uart"'), "devicetree/board.cs:Chosen OSCFG_TOPOLOGY"),
                ((uart1_body,
                  "Tx = H723.PD5, Rx = H723.PA3,\n"
                  "                    Line = UartFamily.Line(8300000),\n"
                  "                    RxIo = Io.Dma(H723.DMA1.Stream2), TxIo = Io.Dma(H723.DMA1.Stream3),"),
                 "OSCFG_CLOCK_CONFLICT: UART 'uart1' baudrate error for 8300000 bps exceeds 2%"),
                ((uart1_body,
                  "Tx = H723.PD5, Rx = H723.PA3,\n"
                  "                    RxMode = UartRx.Delimited(0), RxIo = Io.Irq, TxIo = Io.Irq,"),
                 "devicetree/board.cs:Devices OSCFG_CONFIG_MISSING"),
                ((uart1_body,
                  "Tx = H723.PD5, Rx = H723.PA3,\n"
                  "                    RxIo = Io.Dma(H723.BDMA.Channel0), TxIo = Io.Dma(H723.BDMA.Channel1),"),
                 "devicetree/board.cs:Devices OSCFG_DMA_DOMAIN"),
                ((uart1_body,
                  "Tx = H723.PD5, Rx = H723.PA3,\n"
                  "                    RxIo = Io.Dma(null), TxIo = Io.Dma(null),"),
                 "error CS"),
                (('Name => "ics-stm32h723zg";', 'Name => "ics-stm32h723zg"; public string ConfigName => "x";'), "devicetree/board.cs:ConfigName OSCFG_TOPOLOGY: ConfigName branching is forbidden"),
            ):
                mutated = valid.replace(*replacement)
                self.assertNotEqual(mutated, valid, f"Mutation did not change board.cs: {replacement[0]}")
                author.write_text(mutated, encoding="utf-8")
                failed = subprocess.run(["cmake", "--build", str(build), "--target", "devicetree"],
                                        env=env, capture_output=True, text=True)
                self.assertNotEqual(failed.returncode, 0, f"Expected failure for {diagnostic}, output: {failed.stdout}{failed.stderr}")
                self.assertIn(diagnostic, failed.stdout + failed.stderr)

            for source_dir in ("board checkout", "soc checkout", "driver checkout", "phy checkout"):
                for folder in ("bin", "obj"):
                    self.assertFalse(any((work / source_dir).rglob(folder)))

    def test_external_workspace_firmware_binding_without_pregenerated_devicetree(self):
        sdk = MODULES.parent
        cli = [sys.executable, "-B", str(CSCONFIG / "ProjectInit/project.py")]
        with tempfile.TemporaryDirectory() as tmp:
            work = Path(tmp)
            board_pkg = work / "board checkout"
            soc_pkg = work / "soc checkout"
            driver_pkg = work / "driver checkout"
            phy_pkg = work / "phy checkout"
            shutil.copytree(MODULES / "ICS", board_pkg, ignore=shutil.ignore_patterns("bin", "obj"))
            shutil.copytree(MODULES / "ST", soc_pkg, ignore=shutil.ignore_patterns("bin", "obj", "__pycache__"))
            shutil.copytree(MODULES / "Memory", driver_pkg, ignore=shutil.ignore_patterns("bin", "obj", "__pycache__"))
            shutil.copytree(MODULES / "Network", phy_pkg, ignore=shutil.ignore_patterns("bin", "obj", "__pycache__"))
            env = dict(os.environ, CSCONFIG_REGISTRY_ROOT=str(work / "registry"))
            project = work / "product"
            ext_ws = work / "ext-ws"
            fw_build = work / "fw-build"

            subprocess.run([*cli, "register", sdk / "nuttx", sdk / "apps", board_pkg, soc_pkg, driver_pkg, phy_pkg],
                           env=env, check=True)
            subprocess.run([*cli, "init", project, "--kernel", "NuttX-ICS", "--apps", "NuttX-Apps",
                            "--board", "ICS.stm32h723zg", "--config", "nsh"], env=env, check=True)
            subprocess.run(["cmake", "-G", "Ninja", "-S", str(project), "-B", str(ext_ws)], env=env, check=True)

            runtime = Path((ext_ws / "csconfig-host.txt").read_text(encoding="utf-8").strip())
            subprocess.run([str(runtime), "save-user", "--workspace", str(ext_ws),
                            "--output", str(ext_ws / "product.csconfig")], env=env, check=True)

            self.assertFalse((ext_ws / "hardware.cmake").exists())
            self.assertFalse((ext_ws / "generated/typed").exists())
            self.assertFalse((ext_ws / "include/nuttx/config.h").exists())

            subprocess.run([
                "cmake", "-G", "Ninja", "-S", str(sdk), "-B", str(fw_build),
                f"-DCSCONFIG_WORKSPACE={ext_ws}", "-DICS_BOARD_CONFIG=nsh"
            ], env=env, check=True)

            targets_out = subprocess.run(
                ["ninja", "-C", str(fw_build), "-t", "targets", "all"],
                env=env, check=True, capture_output=True, text=True
            ).stdout
            for required_target in ("menuconfig:", "dtb:", "devicetree:", "config-header:", "firmware-sync:"):
                self.assertIn(required_target, targets_out)

            sync_out = subprocess.run(
                ["cmake", "--build", str(fw_build), "--target", "firmware-sync"],
                env=env, check=True, capture_output=True, text=True
            )
            self.assertNotIn("Re-running CMake", sync_out.stdout + sync_out.stderr)
            self.assertTrue((ext_ws / "hardware.cmake").is_file())
            self.assertTrue((ext_ws / "generated/typed/board.dtb").is_file())
            self.assertTrue((ext_ws / "generated/typed/board-dtb.hex").is_file())
            self.assertTrue((ext_ws / "generated/typed/typed_firmware.c").is_file())
            self.assertTrue((ext_ws / "generated/typed/default_dtb.c").is_file())
            self.assertTrue((ext_ws / "generated/typed/derived_constants_check.c").is_file())
            self.assertTrue((ext_ws / "generated/typed/devices.h").is_file())
            self.assertTrue((ext_ws / "generated/typed/firmware_fingerprint.h").is_file())
            self.assertTrue((ext_ws / "generated/typed/firmware_layout.ld").is_file())
            self.assertTrue((ext_ws / "generated/typed/firmware_memory.ld").is_file())
            self.assertTrue((ext_ws / "generated/typed/onchip_heap_spec.json").is_file())
            self.assertTrue((ext_ws / "include/nuttx/config.h").is_file())
            self.assertTrue((fw_build / "dtb/ics-stm32h723zg.dtb").is_file())
            self.assertFalse((fw_build / "dtb/board.dtb").exists())
            self.assertFalse((fw_build / "dtb/board-dtb.hex").exists())
            self.assertTrue((fw_build / "firmware-inputs.stamp").is_file())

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


if __name__ == "__main__":
    unittest.main()
