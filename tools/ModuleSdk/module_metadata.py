"""Validate the sole package author declaration and emit its CMake projection.

This is a packaging tool. It never probes the host, configures firmware, or
infers a package identity from a native target name.
"""

import argparse
import json
import os
import pathlib
import re

COMMON = {"formatVersion", "target", "kind", "version", "sdkAbi",
          "sourceDir", "nativeTarget", "depends", "hostProject"}
SOC = {"socSourceRoot", "socIncludeRoot", "deviceTreeRoot",
       "boardHeader", "deviceTreeOutputs", "archId", "chipId"}
SOC_OPTIONAL = {"boardHeader", "deviceTreeOutputs"}
BOARD = {"boardConfigRoot", "linkerScript", "toolchainFile",
         "deviceTreeAuthor", "boardHeader", "deviceTreeOutputs"}
REQUIRED = COMMON - {"hostProject"}
BOARD_OPTIONAL = {"boardHeader", "deviceTreeOutputs"}
PATHS = {"sourceDir": "dir", "hostProject": "file",
         "socSourceRoot": "dir", "socIncludeRoot": "dir",
         "deviceTreeRoot": "dir", "boardConfigRoot": "dir",
         "linkerScript": "file", "toolchainFile": "file",
         "deviceTreeAuthor": "file"}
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
    mandatory = REQUIRED | ((SOC - SOC_OPTIONAL) if kind == "SOC" else
                            BOARD - BOARD_OPTIONAL if kind == "BOARD" else set())
    if kind == "SOC" and "hostProject" in data:
        mandatory.update(("boardHeader", "deviceTreeOutputs"))
    exact_keys(data, mandatory, COMMON | extra, "top level")
    if "deviceTreeOutputs" in data:
        outputs = data["deviceTreeOutputs"]
        if not isinstance(outputs, list) or not outputs or any(not isinstance(name, str)
                or not re.fullmatch(r"[A-Za-z0-9_.-]+(?:/[A-Za-z0-9_.-]+)*", name)
                or ".." in pathlib.PurePosixPath(name).parts for name in outputs):
            fail("deviceTreeOutputs must list relative generated files")
        if "boardHeader" not in data or not isinstance(data["boardHeader"], str) or \
                not re.fullmatch(r"[A-Za-z0-9_.-]+[.]h", data["boardHeader"]) or \
                ("generated/typed/" + data["boardHeader"] not in outputs):
            fail("boardHeader must name a header in deviceTreeOutputs")
    elif "boardHeader" in data:
        if not isinstance(data["boardHeader"], str) or not re.fullmatch(r"[A-Za-z0-9_.-]+[.]h", data["boardHeader"]):
            fail("boardHeader must name a relative header file")
    if data["formatVersion"] != 1 or type(data["formatVersion"]) is not int:
        fail("formatVersion must be 1")
    if not NAME.fullmatch(data["target"]) or not NAME.fullmatch(data["nativeTarget"]):
        fail("target and nativeTarget must be namespaced CMake names")
    if not VERSION.fullmatch(data["version"]):
        fail("version must be semver")
    number(data["sdkAbi"], 16, "sdkAbi")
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
        for key in ("archId", "chipId"):
            if not isinstance(data[key], str) or not SYMBOL.fullmatch(data[key]):
                fail(key + " must be an identifier")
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
              ("SDK_ABI", str(data["sdkAbi"]))]
    for json_key, cmake_key in (("sourceDir", "SOURCE_DIR"),
                                 ("nativeTarget", "NATIVE_TARGET"),
                                 ("hostProject", "HOST_PROJECT"),
                                 ("deviceTreeAuthor", "DEVICE_TREE_AUTHOR"),
                                 ("socSourceRoot", "SOC_SOURCE_ROOT"),
                                 ("socIncludeRoot", "SOC_INCLUDE_ROOT"),
                                 ("deviceTreeRoot", "DEVICE_TREE_ROOT"),
                                 ("archId", "ARCH_ID"), ("chipId", "CHIP_ID"),
                                 ("boardConfigRoot", "BOARD_CONFIG_ROOT"),
                                 ("linkerScript", "LINKER_SCRIPT"),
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
             "SDK_ABI": "sdkAbi",
             "SOURCE_DIR": "sourceDir", "NATIVE_TARGET": "nativeTarget",
             "DEPENDS": "depends", "DEPENDENCY_PACKAGES": "depends",
             "DEPENDENCY_VERSIONS": "depends", "HOST_PROJECT": "hostProject",
             "DEVICE_TREE_AUTHOR": "deviceTreeAuthor",
             "SOC_SOURCE_ROOT": "socSourceRoot",
             "SOC_INCLUDE_ROOT": "socIncludeRoot",
             "DEVICE_TREE_ROOT": "deviceTreeRoot", "ARCH_ID": "archId",
             "CHIP_ID": "chipId", "BOARD_CONFIG_ROOT": "boardConfigRoot",
             "LINKER_SCRIPT": "linkerScript",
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
