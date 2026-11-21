import tempfile
import json
import subprocess
import sys
import unittest
from pathlib import Path

from convert import authored_symbols, declared_type, expression, has_menu_constructor, logical_source, parse_file, physical_source, source_code, tokens, type_name, validate_names


class ConvertChecks(unittest.TestCase):
    def test_constructor_only_module_registration(self):
        for body in ["internal sealed class Radio {\n    internal Radio(IMenu menu) {}\n}",
                     "internal class Radio(IMenu menu) {}"]:
            source = "namespace Sample;\n" + body
            self.assertEqual(declared_type(Path("CSConfig.cs"), source), "Sample.Radio")
            self.assertTrue(has_menu_constructor("Sample.Radio", source))

    def test_submenus_own_their_fields_and_preserve_declaration_order(self):
        rows = 'config NET_STATISTICS\n bool "Statistics"\nmenu "Network Topologies"\n'
        rows += 'config NET_STAR\n bool "Enable star topology"\nif NET_STAR\nchoice\n prompt "Node role"\n'
        rows += 'config NET_STARPOINT\n bool "Point"\nconfig NET_STARHUB\n bool "Hub"\nendchoice\nendif\nendmenu\n'
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "Kconfig"
            path.write_text(rows)
            lines = {}
            code = source_code("nuttx/net/Kconfig", "Team.NetworkMenu", list(parse_file(path)), locations=lines)
        self.assertEqual(declared_type(path, code), "Team.NetworkMenu")
        self.assertTrue(has_menu_constructor("Team.NetworkMenu", code))
        root, child = code.split("internal sealed class NetworkTopologiesMenu : Menu")
        self.assertIn("public NetworkTopologiesMenu Topologies", root)
        self.assertNotIn("EnableStar", root)
        self.assertIn("public Config<bool> EnableStar", child)
        self.assertIn("public Choice<NodeRole> Role", child)
        self.assertIn("public enum NodeRole { Point, Hub }", child)
        self.assertIn("if (EnableStar.Value)", child)
        self.assertIn("Topologies = this.Add(new NetworkTopologiesMenu());", code.splitlines()[lines[3]-1])

    def test_enum_projection_keeps_duplicate_positions_and_scalar_children(self):
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "Kconfig"
            path.write_text('choice\n prompt "Bus mode"\nconfig BUS_SPI\n bool "SPI"\n'
                            'config BUS_I2C\n bool "I2C"\nif EXTRA\nconfig BUS_SPI\n bool "Other SPI"\n'
                            'endif\nconfig BUS_DIV\n int "Divisor"\nendchoice\n')
            code = source_code("nuttx/Kconfig", "Team.Settings", list(parse_file(path)), {'"EXTRA"':'bool'})
            self.assertEqual(code.count('choice.Option(BusMode.Spi, "BUS_SPI"'), 2)
            self.assertIn('public Config<int> BusDiv', code)
            self.assertEqual(dict(authored_symbols(code)), {"BUS_SPI":"bool", "BUS_I2C":"bool", "BUS_DIV":"int"})
            self.assertIn('public enum BusMode { Spi, I2c }', code)
            path.write_text('choice\n tristate "Modules"\nconfig DRIVER_A\n tristate "Driver A"\nendchoice\n')
            with self.assertRaisesRegex(ValueError, "multiple module values"):
                source_code("nuttx/Kconfig", "Team.Settings", list(parse_file(path)))

    def test_native_catalog_infers_literal_overloads(self):
        code = 'menu.Config("SWITCH", "Use it", true); menu.Config("LIMIT", "Max", 99); menu.Config<string>("LABEL");'
        self.assertEqual(dict(authored_symbols(code)), {"SWITCH": "bool", "LIMIT": "int", "LABEL": "string"})

    def test_physical_source_names(self):
        for key, name in (("Kconfig", "CSConfig.cs"), ("Kconfig.spi", "CSConfig.spi.cs"),
                          ("Kconfig-uart", "CSConfig-uart.cs")):
            self.assertEqual(physical_source("nuttx/test/" + key), "nuttx/test/" + name)
            self.assertEqual(logical_source("nuttx/test/" + name), "nuttx/test/" + key)

    def test_path_names_and_collisions(self):
        self.assertEqual(type_name("nuttx/wireless/Kconfig"), "Nuttx.ConfigDescriptions.Nuttx.Wireless.Kconfig")
        self.assertEqual(type_name("apps/9-axis/Kconfig.spi"), "Nuttx.ConfigDescriptions.Apps._9Axis.KconfigSpi")
        for left, right in (("Kconfig.spi", "Kconfig-spi"), ("Kconfig.SPI", "Kconfig.spi")):
            paths = ["nuttx/" + left, "nuttx/" + right]
            with self.assertRaises(ValueError) as error:
                validate_names([(p, type_name(p)) for p in paths])
            for path in paths:
                self.assertIn(path, str(error.exception))

    def test_handwritten_and_edited_files_survive_import_and_index(self):
        script = Path(__file__).with_name("convert.py")
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            index = root / "nuttx/tools/CSConfig/Convert/SidecarIndex.g.cs"
            index.parent.mkdir(parents=True)
            example = index.parents[1] / "AuthoringDemo/Examples/Region/CSConfig.cs"
            example.parent.mkdir(parents=True)
            example.write_text("// An authoring example is not a product module.", encoding="utf-8")
            apps = root / "apps"
            apps.mkdir()
            original = root / "nuttx/Kconfig"
            original.write_text("config ORIGINAL\n bool\n", encoding="utf-8")
            manual = apps / "CSConfig.cs"
            body = ("namespace MyTeam.Config;\ninternal static class BoardOptions\n{\n"
                    "    internal static void Define(CSConfig.Runtime.IMenu menu) { }\n}\n")
            manual.write_text(body, encoding="utf-8")
            run = [sys.executable, "-B", str(script), "--root", str(root)]
            subprocess.run(run, capture_output=True, check=True)
            self.assertIn('add("apps/CSConfig.cs", global::MyTeam.Config.BoardOptions.Define);', index.read_text())
            imported = original.with_name("CSConfig.cs")
            edited = imported.read_text().replace("ORIGINAL", "MY_OPTION")
            previous = imported.with_name("Kconfig.cs")
            imported.rename(previous)
            raw = edited.replace("\n", "\r\n").encode("utf-8-sig")
            previous.write_bytes(raw)
            imported.write_bytes(b"independent edit")
            conflict = subprocess.run(run, capture_output=True, text=True)
            self.assertNotEqual(conflict.returncode, 0)
            self.assertIn("neither was overwritten", conflict.stderr)
            self.assertEqual(previous.read_bytes(), raw)
            self.assertEqual(imported.read_bytes(), b"independent edit")
            imported.unlink()
            result = subprocess.run(run, capture_output=True, text=True, check=True)
            self.assertIn("Preserving existing C# description", result.stderr)
            self.assertFalse(previous.exists())
            self.assertEqual(imported.read_bytes(), raw)
            self.assertEqual(manual.read_text(), body)
            self.assertIn("nuttx/CSConfig.cs", json.loads(index.with_name("SidecarSourceMap.json").read_text()))
            self.assertIn('key is not ("nuttx/CSConfig.cs")', index.read_text())
            original.write_text("unsupported legacy input", encoding="utf-8")
            subprocess.run([*run, "--index-only", "--check"], capture_output=True, check=True)

    def test_relations_negation_and_boolean_precedence(self):
        self.assertEqual(expression(tokens('!A = "foo" || B && (C != 0x12)')),
            'static c => c.Or(c.Not(c.Eq(c.Symbol("A"), c.Literal("foo"))), '
            'c.And(c.Symbol("B"), c.Ne(c.Symbol("C"), c.Literal("0x12"))))')
        self.assertEqual(expression(tokens('!A = "foo" || B && (C != 0x12)')).native,
            'static c => !(c["A"] == c.Literal("foo")) | c["B"] & c["C"] != c.Literal("0x12")')

    def test_typed_scope_and_ordered_defaults(self):
        with tempfile.TemporaryDirectory() as temporary:
            file = Path(temporary) / "Kconfig"
            file.write_text('choice\n prompt "Output"\n default A if B\nconfig A\n bool "A"\nendchoice\n'
                            'if A\nconfig LEVEL\n int "Level"\n default 3 if B\n default 1\nendif\n')
            mapping = {}
            code = source_code("nuttx/Kconfig", "Example.Config", list(parse_file(file)),
                               shared_types={'"B"': 'bool'}, locations=mapping)
        self.assertIn('public Choice<Output> SelectedOutput', code)
        self.assertIn('SelectedOutput = this.Choice<Output>(choice =>', code)
        self.assertIn('choice.Default(Output.A, when: static () => Symbols.B.Value)', code)
        self.assertIn('choice.Option(Output.A, "A", "A")', code)
        self.assertIn('if (SelectedOutput.Is(Output.A))', code)
        self.assertIn('this.Config<int>("LEVEL")', code)
        self.assertLess(code.index('.Default(3, when:'), code.index('.Default(1)'))
        self.assertNotIn('.Add(', code)
        self.assertNotIn("line:", code)
        self.assertNotIn("Kconfig", code)
        self.assertEqual(sorted(mapping), list(range(1, 13)))
        self.assertIn("if (SelectedOutput.Is(Output.A))", code.splitlines()[mapping[7]-1])
        self.assertEqual(code.splitlines()[mapping[12]-1].strip(), "}")

    def test_native_dependencies_and_conditional_assignments_map_to_original_lines(self):
        with tempfile.TemporaryDirectory() as temporary:
            file = Path(temporary) / "Kconfig"
            file.write_text('config SOURCE\n tristate "Source"\n depends on READY\n depends on MODULE_GATE\n'
                            ' select TARGET if ENABLE\n select OTHER\nconfig TARGET\n bool\n'
                            'config OTHER\n tristate\nconfig SOURCE\n tristate "Second"\n')
            mapping = {}
            code = source_code("nuttx/Kconfig", "Example.Settings", list(parse_file(file)),
                               shared_types={'"READY"': 'bool', '"MODULE_GATE"': 'Tristate', '"ENABLE"': 'bool'},
                               locations=mapping)
        lines = code.splitlines()
        for original, expected in [(1, 'Source = this.Config<Tristate>("SOURCE")'), (3, 'if (Symbols.Ready.Value)'),
                                   (4, 'if (Symbols.ModuleGate.Raw)'), (5, 'Symbols.Target.Value = true;'),
                                   (6, 'Symbols.Other.Value = Tristate.Yes;'), (11, 'Source2 = this.Config<Tristate>("SOURCE")')]:
            self.assertEqual(lines[mapping[original] - 1].strip(), expected)
        self.assertIn('if (Symbols.Source.Raw)', code)
        self.assertIn('if (Symbols.Enable.Value)', code)
        self.assertLess(mapping[3], mapping[4])
        self.assertLess(mapping[4], mapping[1])
        self.assertLess(mapping[1], mapping[5])
        self.assertLess(mapping[5], mapping[11])
        self.assertNotIn('.Select(', code)
        self.assertNotIn('.DependsOn(', code)

    def test_statement_locations_quoted_strings_help_and_continuations(self):
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "Kconfig"
            path.write_text('config A\n\tstring "a # b" if B\n'
                            '\tdefault "literal if x" if B && \\\n\t\t!C # inline comment\n'
                            '\thelp\n\t\tFirst line\n\n\t\tSecond line\n'
                            'source "arch/Kconfig"\n', encoding="utf-8")
            result = list(parse_file(path))
        self.assertEqual([(n, k) for n, k, _ in result],
                         [(1, "config"), (2, "string"), (3, "default"), (5, "help"), (9, "source")])
        self.assertEqual(result[1][2]["text"], '"a # b"')
        self.assertEqual(result[2][2]["value"], 'static c => c.Literal("literal if x")')
        self.assertEqual(result[2][2]["condition"], 'static c => c.And(c.Symbol("B"), c.Not(c.Symbol("C")))')
        self.assertEqual(result[3][2]["text"], r'"First line\n\nSecond line"')

    def test_unknown_statement_fails_at_source_line(self):
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "Kconfig"
            path.write_text("config A\n\tunknown B\n", encoding="utf-8")
            with self.assertRaisesRegex(ValueError, r"Kconfig:2: unsupported statement"):
                list(parse_file(path))


if __name__ == "__main__":
    unittest.main()

