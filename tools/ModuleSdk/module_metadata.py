"""Validate the sole package author declaration and emit its CMake projection.

This is a packaging tool. It never probes the host, configures firmware, or
infers a package identity from a native target name.
"""

import argparse
import json
import os
import pathlib
import re

COMMON = {"formatVersion", "target", "kind", "version", "sdkAbi", "schemaAbi",
          "sourceDir", "nativeTarget", "depends", "hostProject", "schemaDir",
          "kconfig", "bindings"}
SOC = {"socSelectionKconfig", "socAliasKconfig", "socSelectionSymbol",
       "siliconSelectionSymbol",
       "socSourceRoot", "socIncludeRoot", "hostShapeSource",
       "archId", "chipId"}
BOARD = {"boardConfigRoot", "linkerDir", "linkerScript", "toolchainFile",
         "deviceTreeAuthor",
         "bootOpsRegisterHeader", "bootOpsRegisterSymbol", "heapAdmitHeader",
         "heapAdmitPrecheckSymbol", "heapAdmitApplySymbol",
         "heapAdmitPostcheckSymbol", "internalUsageHeader",
         "internalOccupiedSymbol"}
REQUIRED = COMMON - {"hostProject", "kconfig", "schemaDir"}
BOARD_OPTIONAL = {"heapAdmitHeader", "heapAdmitPrecheckSymbol",
                  "heapAdmitApplySymbol", "heapAdmitPostcheckSymbol",
                  "internalUsageHeader", "internalOccupiedSymbol",
                  "deviceTreeAuthor"}
PATHS = {"sourceDir": "dir", "hostProject": "file", "schemaDir": "dir",
         "kconfig": "file", "socSelectionKconfig": "file",
         "socAliasKconfig": "file", "socSourceRoot": "dir",
         "socIncludeRoot": "dir", "hostShapeSource": "file",
         "boardConfigRoot": "dir",
         "linkerDir": "dir", "linkerScript": "file", "toolchainFile": "file",
         "bootOpsRegisterHeader": "file", "heapAdmitHeader": "file",
         "internalUsageHeader": "file", "deviceTreeAuthor": "file"}
BINDING = {"bindingId", "familyId", "bindingRole", "optionKind", "schemaMajor",
           "schemaMinor", "inputRoot", "parentFamilyId", "parentBindingRole",
           "parentConnectionRole", "connectionRecord", "adapterHeader",
           "adapterSymbol", "adapterSignature", "executionRoute",
           "kconfigSymbol", "capacityRoots"}
BINDING_REQUIRED = BINDING - {"executionRoute"}
SOURCE_KEY = {"namespaceBindingId", "recordId"}
DEPENDENCY = {"target", "package", "version"}
NAME = re.compile(r"^[A-Za-z][A-Za-z0-9_]*::[A-Za-z][A-Za-z0-9_]*$")
SYMBOL = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*$")
VERSION = re.compile(r"^[0-9]+\.[0-9]+\.[0-9]+(?:-[0-9A-Za-z.-]+)?(?:\+[0-9A-Za-z.-]+)?$")


def fail(message):
    raise ValueError("module.json: " + message)


def exact_keys(value, required, allowed, context):
    if not isinstance(value, dict) or required - value.keys() or value.keys() - allowed:
        fail(f"{context} keys: missing {sorted(required - value.keys()) if isinstance(value, dict) else sorted(required)}, "
             f"unknown {sorted(value.keys() - allowed) if isinstance(value, dict) else []}")


def number(value, bits, context):
    if type(value) is not int or not 0 <= value < 1 << bits:
        fail(f"{context} must be unsigned {bits}-bit integer")


def source_key(value, context):
    exact_keys(value, SOURCE_KEY, SOURCE_KEY, context)
    number(value["namespaceBindingId"], 32, context + ".namespaceBindingId")
    number(value["recordId"], 32, context + ".recordId")


def checked_path(root, value, kind, context):
    if not isinstance(value, str) or not value or pathlib.PurePath(value).is_absolute() or ".." in pathlib.PurePath(value).parts:
        fail(f"{context} must be a package-relative path")
    path = (root / value).resolve(strict=True)
    if not path.is_relative_to(root) or (path.is_dir() if kind == "file" else not path.is_dir()):
        fail(f"{context} has wrong type or escapes package: {value}")


def read_metadata(path):
    path = path.resolve(strict=True)
    root = path.parent
    data = json.loads(path.read_text(encoding="utf-8"))
    kind = data.get("kind") if isinstance(data, dict) else None
    if kind not in ("SOC", "BOARD", "DRIVER", "FS", "NET", "SERVICE"):
        fail("unsupported kind")
    extra = SOC if kind == "SOC" else BOARD if kind == "BOARD" else set()
    legacy_soc = {"kconfig", "socSelectionKconfig", "socAliasKconfig",
                  "socSelectionSymbol", "siliconSelectionSymbol"}
    mandatory = REQUIRED | ((SOC - legacy_soc) if kind == "SOC" else
                            BOARD - BOARD_OPTIONAL if kind == "BOARD" else set())
    if kind != "BOARD":
        mandatory.add("schemaDir")
    if kind == "BOARD" and "deviceTreeAuthor" not in data:
        mandatory.add("kconfig")
    exact_keys(data, mandatory, COMMON | extra, "top level")
    if data["formatVersion"] != 1 or type(data["formatVersion"]) is not int:
        fail("formatVersion must be 1")
    if not NAME.fullmatch(data["target"]) or not NAME.fullmatch(data["nativeTarget"]):
        fail("target and nativeTarget must be namespaced CMake names")
    if not VERSION.fullmatch(data["version"]):
        fail("version must be semver")
    number(data["sdkAbi"], 16, "sdkAbi")
    number(data["schemaAbi"], 16, "schemaAbi")
    if not isinstance(data["depends"], list):
        fail("depends must be an array")
    dependency_targets = set()
    for index, dependency in enumerate(data["depends"]):
        exact_keys(dependency, DEPENDENCY, DEPENDENCY, f"depends[{index}]")
        if any(not isinstance(dependency[key], str) for key in DEPENDENCY) or \
                not NAME.fullmatch(dependency["target"]) or dependency["target"] == data["target"] or \
                not SYMBOL.fullmatch(dependency["package"]) or \
                not VERSION.fullmatch(dependency["version"]) or \
                dependency["target"] in dependency_targets:
            fail(f"depends[{index}] has invalid or duplicate identity")
        dependency_targets.add(dependency["target"])
    if kind == "BOARD" and len(data["depends"]) != 1:
        fail("BOARD must depend on exactly one SOC")
    for key, path_kind in PATHS.items():
        if key in data:
            checked_path(root, data[key], path_kind, key)
    if kind == "SOC":
        if legacy_soc & data.keys() and not legacy_soc <= data.keys():
            fail("SOC legacy Kconfig fields must be complete")
        if "socSelectionSymbol" in data:
            if not SYMBOL.fullmatch(data["socSelectionSymbol"]) or data["socSelectionSymbol"].startswith("CONFIG_"):
                fail("socSelectionSymbol must name a Kconfig symbol without CONFIG_")
            if not isinstance(data["siliconSelectionSymbol"], str) or \
                    not SYMBOL.fullmatch(data["siliconSelectionSymbol"]) or \
                    data["siliconSelectionSymbol"].startswith("CONFIG_"):
                fail("siliconSelectionSymbol must name an exact Kconfig symbol without CONFIG_")
        for key in ("archId", "chipId"):
            if not isinstance(data[key], str) or not SYMBOL.fullmatch(data[key]):
                fail(key + " must be an identifier")
    if kind == "BOARD":
        heap_fields = {"heapAdmitHeader", "heapAdmitPrecheckSymbol",
                       "heapAdmitApplySymbol", "heapAdmitPostcheckSymbol"}
        internal_fields = {"internalUsageHeader", "internalOccupiedSymbol"}
        if (heap_fields & data.keys() and not heap_fields <= data.keys()) or \
                (internal_fields & data.keys() and not internal_fields <= data.keys()) or \
                (heap_fields & data.keys() and not internal_fields <= data.keys()):
            fail("BOARD heap admit and internal usage exports must be complete")
        for header_key, symbol_keys in (
                ("bootOpsRegisterHeader", ("bootOpsRegisterSymbol",)),
                ("heapAdmitHeader", ("heapAdmitPrecheckSymbol",
                                     "heapAdmitApplySymbol",
                                     "heapAdmitPostcheckSymbol")),
                ("internalUsageHeader", ("internalOccupiedSymbol",))):
            if header_key not in data:
                continue
            header = (root / data[header_key]).read_text(
                encoding="utf-8", errors="replace")
            for symbol_key in symbol_keys:
                symbol = data[symbol_key]
                if not isinstance(symbol, str) or not SYMBOL.fullmatch(symbol) or \
                        not re.search(r"\b" + re.escape(symbol) + r"\s*\(", header):
                    fail(f"{symbol_key} is not declared by {header_key}")
    if not isinstance(data["bindings"], list):
        fail("bindings must be an array")
    ids = set()
    for index, binding in enumerate(data["bindings"]):
        context = f"bindings[{index}]"
        exact_keys(binding, BINDING_REQUIRED, BINDING, context)
        for key in ("bindingId", "familyId", "bindingRole", "optionKind",
                    "parentFamilyId", "parentBindingRole"):
            number(binding[key], 32, context + "." + key)
        for key in ("schemaMajor", "schemaMinor"):
            number(binding[key], 16, context + "." + key)
        if binding["bindingId"] in ids:
            fail("duplicate bindingId")
        ids.add(binding["bindingId"])
        source_key(binding["inputRoot"], context + ".inputRoot")
        if binding["connectionRecord"] is not None:
            source_key(binding["connectionRecord"], context + ".connectionRecord")
        if not isinstance(binding["capacityRoots"], list):
            fail(context + ".capacityRoots must be array")
        for j, value in enumerate(binding["capacityRoots"]):
            source_key(value, f"{context}.capacityRoots[{j}]")
        for key in ("parentConnectionRole", "kconfigSymbol"):
            if binding[key] is not None and (not isinstance(binding[key], str) or not SYMBOL.fullmatch(binding[key])):
                fail(context + "." + key + " must be token or null")
        if not SYMBOL.fullmatch(binding["adapterSymbol"]):
            fail(context + ".adapterSymbol must be C identifier")
        if binding["adapterSignature"] not in ("BSP_FIXED_V1", "EXTERNAL_PARENT_OPTIONS_V1"):
            fail(context + ".adapterSignature unsupported")
        if "executionRoute" in binding and (binding["executionRoute"] != "FORWARDED" or
                binding["familyId"] != 12 or binding["parentFamilyId"] == 0 or
                binding["adapterSignature"] != "EXTERNAL_PARENT_OPTIONS_V1"):
            fail(context + ".executionRoute requires parented MTD external adapter")
        checked_path(root, binding["adapterHeader"], "file", context + ".adapterHeader")
    return data


def cmake_quote(value):
    if not isinstance(value, str) or any(c in value for c in ('"', '\\', '\n', ';')):
        fail("CMake projection contains unsafe literal")
    if '$' in value and not (value.startswith('${_module_root}/') or value == '${_module_package_config}'):
        fail("CMake projection contains unknown expansion")
    return '"' + value + '"'


def emit_register(data):
    fields = [("TARGET", data["target"]), ("KIND", data["kind"]),
              ("VERSION", data["version"]),
              ("PACKAGE_CONFIG", "${_module_package_config}"),
              ("METADATA", "${_module_root}/module.json"),
              ("SDK_ABI", str(data["sdkAbi"])),
              ("SCHEMA_ABI", str(data["schemaAbi"]))]
    for json_key, cmake_key in (("sourceDir", "SOURCE_DIR"),
                                 ("nativeTarget", "NATIVE_TARGET"),
                                 ("hostProject", "HOST_PROJECT"),
                                 ("schemaDir", "SCHEMA_DIR"),
                                 ("kconfig", "KCONFIG"),
                                 ("deviceTreeAuthor", "DEVICE_TREE_AUTHOR"),
                                 ("socSelectionKconfig", "SOC_SELECTION_KCONFIG"),
                                 ("socAliasKconfig", "SOC_ALIAS_KCONFIG"),
                                 ("socSelectionSymbol", "SOC_SELECTION_SYMBOL"),
                                 ("siliconSelectionSymbol", "SILICON_SELECTION_SYMBOL"),
                                 ("socSourceRoot", "SOC_SOURCE_ROOT"),
                                 ("socIncludeRoot", "SOC_INCLUDE_ROOT"),
                                 ("hostShapeSource", "HOST_SHAPE_SOURCE"),
                                 ("archId", "ARCH_ID"), ("chipId", "CHIP_ID"),
                                 ("boardConfigRoot", "BOARD_CONFIG_ROOT"),
                                 ("linkerDir", "LINKER_DIR"),
                                 ("linkerScript", "LINKER_SCRIPT"),
                                 ("bootOpsRegisterHeader", "BOOT_OPS_REGISTER_HEADER"),
                                 ("bootOpsRegisterSymbol", "BOOT_OPS_REGISTER_SYMBOL"),
                                 ("heapAdmitHeader", "HEAP_ADMIT_HEADER"),
                                 ("heapAdmitPrecheckSymbol", "HEAP_ADMIT_PRECHECK_SYMBOL"),
                                 ("heapAdmitApplySymbol", "HEAP_ADMIT_APPLY_SYMBOL"),
                                 ("heapAdmitPostcheckSymbol", "HEAP_ADMIT_POSTCHECK_SYMBOL"),
                                 ("internalUsageHeader", "INTERNAL_USAGE_HEADER"),
                                 ("internalOccupiedSymbol", "INTERNAL_OCCUPIED_SYMBOL"),
                                 ("toolchainFile", "TOOLCHAIN_FILE")):
        if json_key in data:
            value = data[json_key]
            if json_key in PATHS:
                value = "${_module_root}/" + value
            fields.append((cmake_key, value))
    lines = ["# Generated from module.json; do not edit.\n"]
    if data["depends"]:
        suffix = data["target"].replace("::", "_")
        lines.append("set(_module_root_" + suffix + " \"${_module_root}\")\n")
        lines.append("set(_module_package_config_" + suffix + " \"${_module_package_config}\")\n")
        lines.append("include(CMakeFindDependencyMacro)\n")
        for dependency in data["depends"]:
            lines.append("find_dependency(" + dependency["package"] + " " +
                         dependency["version"] + " CONFIG REQUIRED)\n")
        lines.append("set(_module_root \"${_module_root_" + suffix + "}\")\n")
        lines.append("set(_module_package_config \"${_module_package_config_" + suffix + "}\")\n")
        lines.append("unset(_module_root_" + suffix + ")\n")
        lines.append("unset(_module_package_config_" + suffix + ")\n")
    lines.append("nuttx_sdk_register_module(\n")
    lines.extend("  " + key + " " + cmake_quote(value) + "\n" for key, value in fields)
    if data["depends"]:
        for key, property_name in (("DEPENDS", "target"),
                                   ("DEPENDENCY_PACKAGES", "package"),
                                   ("DEPENDENCY_VERSIONS", "version")):
            lines.append("  " + key + " " + " ".join(
                cmake_quote(value[property_name]) for value in data["depends"]) + "\n")
    lines.append(")\n")
    return "".join(lines)


def verify_registration(metadata, data, fields):
    root = metadata.resolve(strict=True).parent
    names = {"TARGET": "target", "KIND": "kind", "VERSION": "version",
             "SDK_ABI": "sdkAbi", "SCHEMA_ABI": "schemaAbi",
             "SOURCE_DIR": "sourceDir", "NATIVE_TARGET": "nativeTarget",
             "DEPENDS": "depends", "DEPENDENCY_PACKAGES": "depends",
             "DEPENDENCY_VERSIONS": "depends", "HOST_PROJECT": "hostProject",
             "SCHEMA_DIR": "schemaDir", "KCONFIG": "kconfig",
             "DEVICE_TREE_AUTHOR": "deviceTreeAuthor",
             "SOC_SELECTION_KCONFIG": "socSelectionKconfig",
             "SOC_ALIAS_KCONFIG": "socAliasKconfig",
             "SOC_SELECTION_SYMBOL": "socSelectionSymbol",
             "SILICON_SELECTION_SYMBOL": "siliconSelectionSymbol",
             "SOC_SOURCE_ROOT": "socSourceRoot",
             "SOC_INCLUDE_ROOT": "socIncludeRoot",
             "HOST_SHAPE_SOURCE": "hostShapeSource", "ARCH_ID": "archId",
             "CHIP_ID": "chipId", "BOARD_CONFIG_ROOT": "boardConfigRoot",
             "LINKER_DIR": "linkerDir", "LINKER_SCRIPT": "linkerScript",
             "BOOT_OPS_REGISTER_HEADER": "bootOpsRegisterHeader",
             "BOOT_OPS_REGISTER_SYMBOL": "bootOpsRegisterSymbol",
             "HEAP_ADMIT_HEADER": "heapAdmitHeader",
             "HEAP_ADMIT_PRECHECK_SYMBOL": "heapAdmitPrecheckSymbol",
             "HEAP_ADMIT_APPLY_SYMBOL": "heapAdmitApplySymbol",
             "HEAP_ADMIT_POSTCHECK_SYMBOL": "heapAdmitPostcheckSymbol",
             "INTERNAL_USAGE_HEADER": "internalUsageHeader",
             "INTERNAL_OCCUPIED_SYMBOL": "internalOccupiedSymbol",
             "TOOLCHAIN_FILE": "toolchainFile"}
    received = {}
    for field in fields:
        key, separator, value = field.partition("=")
        if not separator or key not in names or key in received:
            fail("invalid or duplicate registration field " + key)
        received[key] = value
    if set(received) != set(names):
        fail("registration fields incomplete")
    for cmake_key, json_key in names.items():
        value = data.get(json_key)
        if cmake_key in ("DEPENDS", "DEPENDENCY_PACKAGES", "DEPENDENCY_VERSIONS"):
            property_name = {"DEPENDS": "target", "DEPENDENCY_PACKAGES": "package",
                             "DEPENDENCY_VERSIONS": "version"}[cmake_key]
            expected = "|".join(item[property_name] for item in value)
        elif json_key in PATHS and value is not None:
            expected = str((root / value).resolve(strict=True)).replace("\\", "/")
        elif value is None:
            expected = ""
        else:
            expected = str(value)
        actual = received[cmake_key].replace("\\", "/")
        if json_key in PATHS and value is not None:
            actual = os.path.normcase(actual)
            expected = os.path.normcase(expected)
        if actual != expected:
            fail("generated registration differs from metadata at " + cmake_key)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("metadata", type=pathlib.Path)
    parser.add_argument("--register", type=pathlib.Path)
    parser.add_argument("--version", action="store_true")
    parser.add_argument("--field", action="append", default=[])
    args = parser.parse_args()
    data = read_metadata(args.metadata)
    if args.version:
        print(data["version"])
    if args.register:
        args.register.write_text(emit_register(data), encoding="utf-8", newline="\n")
    if args.field:
        verify_registration(args.metadata, data, args.field)


if __name__ == "__main__":
    main()
