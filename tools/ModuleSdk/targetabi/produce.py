#!/usr/bin/env python3
"""Emit and execute the selected target C layout probe before Host P0/P6."""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys


MAGIC = 0x594C544E
HEADER_BYTES = 32
ROW_BYTES = 24
KINDS = {"TYPE": 1, "FIELD": 2, "POOL": 3, "CONSTANT": 4}
PLACEMENTS = {"INTERNAL_CRITICAL": 1, "INTERNAL_OTHER": 2,
              "EXTERNAL_READY": 3, "ROM": 4}
NAME = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*$")
CTYPE = re.compile(r"^(?:struct |union )?[A-Za-z_][A-Za-z0-9_]*$")
MANIFEST_SET = re.compile(r"^set\(([A-Za-z_][A-Za-z0-9_]*) \[(=*)\[(.*)\]\2\]\)$")


class ProbeError(Exception):
    pass


def fail(message: str) -> None:
    raise ProbeError(message)


def identity(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def write_text(path: Path, value: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(path.name + ".tmp")
    temporary.write_text(value, encoding="utf-8", newline="\n")
    temporary.replace(path)


def load_json(path: Path) -> dict:
    try:
        value = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError) as error:
        fail(f"cannot read {path}: {error}")
    if not isinstance(value, dict) or value.get("formatVersion") != 1:
        fail(f"{path}: expected formatVersion 1 object")
    return value


def selected_manifest(path: Path) -> dict[str, str]:
    result: dict[str, str] = {}
    for number, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        match = MANIFEST_SET.fullmatch(line)
        if match is None:
            fail(f"{path}:{number}: unsupported generated manifest syntax")
        key, _, value = match.groups()
        if key in result:
            fail(f"{path}:{number}: duplicate selected key {key}")
        result[key] = value
    return result


def selected_modules(pins: dict[str, str]) -> list[dict]:
    try:
        count = int(pins["NUTTX_SELECTED_COUNT"])
    except (KeyError, ValueError):
        fail("selected manifest has no valid module count")
    if count < 2 or pins.get("NUTTX_SELECTED_SDK_ABI") != "1" or \
            pins.get("NUTTX_SELECTED_SCHEMA_ABI") != "1":
        fail("selected manifest ABI or BOARD/SOC count differs from SDK v1")
    modules = []
    for index in range(count):
        prefix = f"NUTTX_SELECTED_{index}_"
        def pinned(field: str) -> str:
            value = pins.get(prefix + field, "")
            if not value:
                fail(f"selected module {index} lacks {field}")
            return value
        module = {key: pinned(key) for key in
                  ("TARGET", "VERSION", "KIND", "PACKAGE_CONFIG",
                   "METADATA", "SCHEMA_DIR", "SOURCE_DIR")}
        for field in ("PACKAGE_CONFIG", "METADATA", "SCHEMA_DIR", "SOURCE_DIR"):
            path = Path(module[field]).resolve()
            if not path.is_absolute() or not path.exists():
                fail(f"selected {module['TARGET']} {field} missing: {path}")
            module[field] = str(path)
        metadata = load_json(Path(module["METADATA"]))
        if metadata.get("target") != module["TARGET"] or \
                metadata.get("version") != module["VERSION"] or \
                metadata.get("kind") != module["KIND"] or \
                metadata.get("sdkAbi") != 1 or metadata.get("schemaAbi") != 1:
            fail(f"selected metadata pin differs for {module['TARGET']}")
        root = Path(module["METADATA"]).parent.resolve()
        if (root / metadata.get("sourceDir", "")).resolve() != Path(module["SOURCE_DIR"]) or \
                (root / metadata.get("schemaDir", "")).resolve() != Path(module["SCHEMA_DIR"]):
            fail(f"selected source/schema pin differs for {module['TARGET']}")
        if module["KIND"] == "BOARD":
            linker_pin = Path(pinned("LINKER_SCRIPT"))
            if not linker_pin.is_absolute():
                fail(f"selected Board linker script is not absolute: {linker_pin}")
            linker = linker_pin.resolve()
            declared = (root / metadata.get("linkerScript", "")).resolve()
            if linker != declared or not linker.is_file():
                fail(f"selected Board linker script differs from module metadata: {linker}")
            module["LINKER_SCRIPT"] = str(linker)
        if module["KIND"] == "SOC":
            chip = (root / metadata.get("socSourceRoot", "")).resolve()
            include = (root / metadata.get("socIncludeRoot", "")).resolve()
            if chip != Path(module["SOURCE_DIR"]) or not chip.is_dir() or \
                    not include.is_dir():
                fail(f"selected SoC private include roots differ: {module['TARGET']}")
            module["SOC_SOURCE_ROOT"] = str(chip)
            module["SOC_INCLUDE_ROOT"] = str(include)
        module["metadataObject"] = metadata
        module["root"] = str(root)
        module["inventory"] = str(Path(module["SCHEMA_DIR"],
                                       "target-abi-inventory.json").resolve())
        if not Path(module["inventory"]).is_file():
            fail(f"selected {module['TARGET']} lacks target-abi-inventory.json")
        module["instances"] = str(Path(module["SCHEMA_DIR"],
                                       "target-instances.json").resolve())
        if not Path(module["instances"]).is_file():
            fail(f"selected {module['TARGET']} lacks target-instances.json")
        modules.append(module)
    return modules


def resolved_path(base: Path, relative: str, label: str) -> Path:
    path = Path(relative)
    result = (path if path.is_absolute() else base / path).resolve()
    if not result.is_file():
        fail(f"{label} missing: {result}")
    return result


def checked_id(value: object, label: str) -> int:
    if not isinstance(value, int) or isinstance(value, bool) or not 0 < value <= 0xFFFFFFFF:
        fail(f"{label} must be a nonzero u32")
    return value


def selected_config(path: Path) -> set[str]:
    return {match.group(1) for line in path.read_text(encoding="utf-8").splitlines()
            if (match := re.fullmatch(r"(CONFIG_[A-Za-z0-9_]+)=y", line))}


def row_enabled(row: dict, enabled: set[str], profile: dict) -> bool:
    def profile_count(path: str) -> int:
        if not isinstance(path, str) or not path:
            fail("TargetAbi row has invalid positive profile path")
        value: object = profile
        for part in path.split("."):
            if not NAME.fullmatch(part) or not isinstance(value, dict) or part not in value:
                fail(f"TargetAbi selected profile lacks {path}")
            value = value[part]
        if not isinstance(value, int) or isinstance(value, bool) or value < 0:
            fail(f"TargetAbi selected profile {path} is not a count")
        return value

    for field in ("enabledIf", "disabledIf"):
        values = row.get(field, [])
        if not isinstance(values, list) or any(not isinstance(value, str) or
                                              not re.fullmatch(r"CONFIG_[A-Za-z0-9_]+", value)
                                              for value in values):
            fail(f"TargetAbi row has invalid {field}")
    profile_array = row.get("enabledIfProfileArray")
    if profile_array is not None:
        if not NAME.fullmatch(profile_array) or not isinstance(profile.get(profile_array), list):
            fail(f"TargetAbi row has invalid selected profile array {profile_array}")
        if not profile[profile_array]:
            return False
    positive = row.get("enabledIfProfilePositive")
    if positive is not None:
        if profile_count(positive) == 0:
            return False
    any_positive = row.get("enabledIfProfileAnyPositive")
    if any_positive is not None:
        if not isinstance(any_positive, list) or not any_positive:
            fail("TargetAbi row has invalid positive profile path list")
        if all(profile_count(path) == 0 for path in any_positive):
            return False
    return all(value in enabled for value in row.get("enabledIf", [])) and \
           all(value not in enabled for value in row.get("disabledIf", []))


def normalize_row(raw: dict, base: Path, origin: str, module: dict | None) -> dict:
    if not isinstance(raw, dict):
        fail(f"{origin}: row is not an object")
    row = dict(raw)
    kind = row.get("kind")
    if kind not in KINDS:
        fail(f"{origin}: unknown row kind {kind}")
    row["id"] = checked_id(row.get("id"), f"{origin} id")
    row["parentId"] = row.get("parentId", 0)
    if not isinstance(row["parentId"], int) or not 0 <= row["parentId"] <= 0xFFFFFFFF:
        fail(f"{origin}: parentId is not u32")
    if not isinstance(row.get("name"), str) or not row["name"]:
        fail(f"{origin}: row name missing")
    if kind in ("TYPE", "FIELD") or (kind == "POOL" and row["parentId"] != 0):
        if not CTYPE.fullmatch(row.get("cType", "")):
            fail(f"{origin}: invalid C type")
    if kind == "FIELD" and not NAME.fullmatch(row.get("field", "")):
        fail(f"{origin}: invalid C field")
    if kind == "CONSTANT" and module is not None:
        native = row.get("nativeScalarRef")
        if not 0x1000 <= row["id"] < 0x10000 or not isinstance(native, dict):
            fail(f"{origin}: native scalar needs explicit v1 ID 0x1000..0xffff")
        if native.get("cType") not in ("uint8_t", "uint16_t", "uint32_t",
                                        "uint64_t", "int32_t") or \
                not NAME.fullmatch(native.get("macro", "")) or \
                native.get("wordPart") not in ("whole", "low", "high"):
            fail(f"{origin}: invalid native scalar type/macro/wordPart")
        if (native["cType"] == "uint64_t" and native["wordPart"] == "whole") or \
                (native["cType"] != "uint64_t" and native["wordPart"] != "whole"):
            fail(f"{origin}: uint64_t needs low/high, narrower type needs whole")
        header = resolved_path(base, native.get("header", ""),
                               f"{origin} native scalar header")
        if not re.search(r"^\s*#\s*define\s+" + re.escape(native["macro"]) + r"(?:\s|$)",
                         header.read_text(encoding="utf-8", errors="replace"), re.M):
            fail(f"{origin}: native macro {native['macro']} is absent from {header}")
        row["ownerHeader"] = str(header)
        native["header"] = str(header)
        key = row.get("sourceFieldKey")
        if not isinstance(key, dict) or not isinstance(key.get("sourceKey"), dict):
            fail(f"{origin}: native scalar lacks SourceFieldKey")
        source = key["sourceKey"]
        for value in (source.get("namespaceBindingId"), source.get("recordId"),
                      key.get("fieldId")):
            if not isinstance(value, int) or isinstance(value, bool) or \
                    not 0 <= value <= 0xFFFFFFFF:
                fail(f"{origin}: native scalar has invalid SourceFieldKey")
        if source["recordId"] == 0 or key["fieldId"] == 0 or \
                not isinstance(row.get("stableName"), str) or not row["stableName"]:
            fail(f"{origin}: native scalar has incomplete source/stable name")
        binding = row.get("bindingId")
        if binding is not None and (not isinstance(binding, int) or
                                    not 0 < binding <= 0xFFFFFFFF):
            fail(f"{origin}: native scalar bindingId is invalid")
    if kind == "POOL":
        if row.get("placement") not in PLACEMENTS:
            fail(f"{origin}: unknown placement")
        for required in ("chargeMode", "budgetGroupId", "countFormula",
                         "profileFieldPath", "sourceFile", "site"):
            if not isinstance(row.get(required), str) or not row[required]:
                fail(f"{origin}: pool lacks {required}")
        if row["chargeMode"] not in ("detail", "upperBound", "reference"):
            fail(f"{origin}: unknown chargeMode")
        if row.get("siteKind", "symbol") not in ("symbol", "linkSection"):
            fail(f"{origin}: unknown siteKind")
        if row["parentId"] == 0 and row.get("cType") not in (None, "uint8_t"):
            fail(f"{origin}: byte span POOL must use uint8_t or omit cType")
        if row["chargeMode"] == "reference" and \
                not isinstance(row.get("detailIds"), list):
            fail(f"{origin}: reference pool needs detailIds")
        source = resolved_path(base, row["sourceFile"], f"{origin} source")
        if row["site"] not in source.read_text(encoding="utf-8", errors="replace"):
            fail(f"{origin}: site {row['site']} not found in {source}")
        row["sourceFile"] = str(source)
    if kind != "CONSTANT":
        header = resolved_path(base, row.get("ownerHeader", ""), f"{origin} header")
        row["ownerHeader"] = str(header)
        if "product_profile.h" in header.as_posix():
            fail(f"{origin}: target layout owner depends on P6 product profile")
    row["origin"] = origin
    row["moduleTarget"] = module["TARGET"] if module else "NuttxSDK::CoreSource"
    return row


def merge_rows(registry: dict, core: Path, modules: list[dict],
               enabled: set[str], profile: dict) -> list[dict]:
    if registry.get("wire") != {"magic": MAGIC, "headerBytes": HEADER_BYTES,
                                  "rowBytes": ROW_BYTES, "kinds": KINDS,
                                  "placements": PLACEMENTS}:
        fail("SDK TargetAbi registry wire definition differs from v1")
    rows = [normalize_row(raw, core, "SDK registry", None)
            for raw in registry.get("rows", []) if row_enabled(raw, enabled, profile)]
    for module in modules:
        inventory = load_json(Path(module["inventory"]))
        if inventory.get("moduleTarget") != module["TARGET"] or \
                inventory.get("moduleVersion") != module["VERSION"] or \
                inventory.get("complete") is not True or \
                not isinstance(inventory.get("rows"), list):
            fail(f"{module['TARGET']}: inventory is not a complete pinned v1 owner list")
        module["inventoryObject"] = inventory
        for raw in inventory["rows"]:
            if not row_enabled(raw, enabled, profile):
                continue
            projected = dict(raw)
            if projected.get("ownerHeader", "").startswith("sdk:"):
                projected["ownerHeader"] = str(
                    core / projected["ownerHeader"][4:])
            rows.append(normalize_row(projected, Path(module["root"]),
                                      module["TARGET"], module))
    by_id = {}
    for row in rows:
        if row["id"] in by_id:
            fail(f"TargetAbi ID {row['id']} duplicated by {row['origin']} and "
                 f"{by_id[row['id']]['origin']}")
        by_id[row["id"]] = row
        prefix = {"TYPE": 0x00010000, "FIELD": 0x00020000,
                  "POOL": 0x00030000}.get(row["kind"])
        if prefix is not None and row["id"] >> 16 != prefix >> 16:
            fail(f"{row['origin']}: {row['kind']} ID outside its v1 range")
    for constant_id in range(1, 9):
        if by_id.get(constant_id, {}).get("kind") != "CONSTANT":
            fail(f"SDK registry lacks constant ID {constant_id}")
    for row in rows:
        if row["kind"] == "CONSTANT" and row["id"] not in range(1, 9) and \
                not 0x1000 <= row["id"] < 0x10000:
            fail("TargetAbi native CONSTANT ID is outside explicit v1 range")
    for row in rows:
        kind = row["kind"]
        parent = by_id.get(row["parentId"])
        if kind in ("TYPE", "CONSTANT") and row["parentId"] != 0:
            fail(f"{row['name']}: TYPE/CONSTANT parent must be zero")
        if kind == "FIELD" and (parent is None or parent["kind"] != "TYPE" or
                                parent["cType"] != row["cType"]):
            fail(f"{row['name']}: FIELD parent is not its emitted TYPE")
        if kind == "POOL" and row["parentId"] != 0 and \
                (parent is None or parent["kind"] != "TYPE" or
                 parent["cType"] != row["cType"]):
            fail(f"{row['name']}: typed POOL parent is not its emitted TYPE")
        if kind == "POOL" and row.get("detailIds"):
            if any(by_id.get(item, {}).get("kind") != "POOL" for item in row["detailIds"]):
                fail(f"{row['name']}: detailIds must reference emitted POOL rows")
    for owner in registry.get("requiredOwnerHeaders", []):
        header = resolved_path(core, owner, "required SDK owner header")
        if not any(row.get("ownerHeader") == str(header) for row in rows):
            fail(f"required SDK owner header has no TargetAbi row: {header}")
    if len(rows) > (0xFFFFFFFF - HEADER_BYTES) // ROW_BYTES:
        fail("TargetAbi row count exceeds the u32 section length")
    return sorted(rows, key=lambda row: row["id"])


def merge_record_arrays(modules: list[dict], schema: dict) -> list[dict]:
    arrays = []
    for module in modules:
        selected = module["inventoryObject"].get("recordArrays", [])
        if not isinstance(selected, list):
            fail(f"{module['TARGET']}: recordArrays must be an array")
        for raw in selected:
            if module["KIND"] != "BOARD" or not isinstance(raw, dict) or \
                    raw.get("cType") != "os_pin_setting" or \
                    not isinstance(raw.get("stableName"), str) or \
                    not isinstance(raw.get("name"), str):
                fail(f"{module['TARGET']}: unsupported v1 record array descriptor")
            checked_id(raw.get("arrayId"), "record array ID")
            checked_id(raw.get("bindingId"), "record array binding")
            key = raw.get("listSourceFieldKey")
            element = raw.get("elementSourceKey")
            if key != {"sourceKey": {"namespaceBindingId": 0, "recordId": 1235},
                       "fieldId": 5} or \
                    element != {"namespaceBindingId": 0, "recordId": 1233}:
                fail(f"{module['TARGET']}: PIN record array source identity differs")
            header = resolved_path(Path(module["root"]), raw.get("header", ""),
                                   "selected record array owner header")
            if not header.is_relative_to(Path(module["root"])):
                fail(f"{module['TARGET']}: record array header escapes its module")
            source = header.read_text(encoding="utf-8", errors="replace")
            for name in (raw.get("initializerMacro"), raw.get("countMacro")):
                if not isinstance(name, str) or not NAME.fullmatch(name) or \
                        not re.search(r"^\s*#\s*define\s+" + re.escape(name) +
                                      r"(?:\s|$)", source, re.M):
                    fail(f"{module['TARGET']}: record array macro missing")
            declarations = [item for owner in schema.get("headers", [])
                            for item in owner.get("declarations", [])
                            if item.get("namespaceBindingId") == 0 and
                            item.get("recordId") == 1233]
            if len(declarations) != 1 or declarations[0].get("symbol") != "os_pin_setting":
                fail("PIN element record has no unique schema declaration")
            fields = declarations[0].get("sourceFields", [])
            if len(fields) != 8 or any(field.get("id") != i or
                                       field.get("cType") != "uint32_t" or
                                       not NAME.fullmatch(field.get("name", ""))
                                       for i, field in enumerate(fields, 1)):
                fail("PIN element schema is not eight ordered u32 fields")
            arrays.append({**raw, "moduleTarget": module["TARGET"],
                           "header": str(header),
                           "fields": [{"fieldId": field["id"],
                                       "name": field["name"],
                                       "cType": field["cType"]}
                                      for field in fields]})
    if len(arrays) > 1 or len({item["arrayId"] for item in arrays}) != len(arrays) or \
            len({(item["moduleTarget"], item["bindingId"], item["stableName"],
                  json.dumps(item["listSourceFieldKey"], sort_keys=True))
                 for item in arrays}) != len(arrays):
        fail("selected record array ID or owner/list identity duplicated")
    return arrays


def selected_input_groups(document: dict, schema: dict, module: dict
                          ) -> tuple[list[tuple[str, dict]], list[dict]]:
    groups = [("facts", group) for group in document["facts"]]
    array_refs: list[dict] = []
    groups.extend(("memoryHooks", {"stableName": item.get("stableName"),
                                    "fields": [item]})
                  for item in document.get("memoryHooks", []))
    for stage in ("bootOnly", "ready", "dynamicMax"):
        groups.extend(("reportEnvelope", {"stableName": item.get("stableName"),
                                           "fields": [item]})
                      for item in document.get("reportEnvelope", {}).get(stage, []))
    for resource in document.get("resources", []):
        groups.append(("resources", {"stableName": resource.get("stableName"),
                                     "fields": [resource.get(key)
                                                for key in ("resourceId", "providerIndex", "flags")]}))
    for chip_select in document.get("spiChipSelects", []):
        groups.append(("spiChipSelects", {"stableName": chip_select.get("stableName"),
                                           "fields": chip_select.get("fields")}))

    def default_tree(node: dict, parent_name: str, binding: int,
                     nested: bool, category: str) -> None:
        if not isinstance(node, dict) or not isinstance(node.get("fields"), list):
            fail(f"{module['TARGET']}: malformed selected default tree")
        name = node.get("stableName")
        if nested and (not isinstance(name, str) or not name):
            fail(f"{module['TARGET']}: nested default needs unique stableName")
        name = name or parent_name
        scalar_fields = []
        for entry in node["fields"]:
            if not isinstance(entry, dict):
                fail(f"{module['TARGET']}: malformed selected default field")
            value = entry.get("value")
            if isinstance(value, dict) and value.get("kind") in ("literal", "nativeScalarRef"):
                scalar_fields.append(entry)
            elif isinstance(value, dict) and value.get("kind") == "nativeRecordArrayRef":
                array_refs.append({"moduleTarget": module["TARGET"],
                                   "stableName": name, "bindingId": binding,
                                   "sourceFieldKey": entry.get("sourceFieldKey"),
                                   "arrayId": value.get("arrayId")})
            elif isinstance(value, dict):
                default_tree(value, name, binding, True, category)
            elif isinstance(value, list):
                for child in value:
                    default_tree(child, name, binding, True, category)
            elif value is not None:
                fail(f"{module['TARGET']}: unsupported selected default value")
        if scalar_fields:
            groups.append((category, {"stableName": name,
                                      "bindingId": binding,
                                      "fields": scalar_fields}))

    for instance in document["instances"]:
        if not isinstance(instance, dict) or not isinstance(instance.get("bindingId"), int):
            fail(f"{module['TARGET']}: invalid compiled instance")
        binding = instance["bindingId"]
        if binding not in {item.get("bindingId") for item in
                           module["metadataObject"].get("bindings", [])}:
            fail(f"{module['TARGET']}: instance binding not compiled")
        for claim in instance.get("requiredResources", []):
            groups.append(("requiredResources", {"stableName": claim.get("stableName"),
                                                  "bindingId": binding,
                                                  "fields": [claim.get("resourceId"),
                                                             claim.get("parameter")]}))
        for capacity in instance.get("capabilityFacts", []):
            groups.append(("capabilityFacts", {"stableName": capacity.get("stableName"),
                                               "bindingId": binding,
                                               "fields": capacity.get("fields")}))
        if "defaultTemplate" in instance:
            default_tree(instance["defaultTemplate"], instance.get("stableName", ""),
                         binding, False, "defaultTemplate")
    for resource in document.get("resources", []):
        if "optionTemplate" not in resource:
            continue
        kinds = [item for item in schema.get("resourceKindBindings", [])
                 if item.get("resourceConstant") == resource.get("resourceConstant")]
        if len(kinds) != 1:
            fail(f"{module['TARGET']}: resource option kind is not selected")
        bindings = [item for item in schema.get("bindingCatalog", {}).get("core", [])
                    if item.get("name") == kinds[0]["bindingName"]]
        if len(bindings) != 1:
            fail(f"{module['TARGET']}: resource option binding is ambiguous")
        binding = bindings[0]["id"]
        node = resource["optionTemplate"]
        key = node.get("sourceKey", {}) if isinstance(node, dict) else {}
        roots = [item for header in schema.get("headers", [])
                 for item in header.get("declarations", [])
                 if item.get("namespaceBindingId") == key.get("namespaceBindingId")
                 and item.get("recordId") == key.get("recordId")
                 and item.get("inputKind") == "ROOT"]
        if len(roots) != 1 or roots[0].get("root", {}).get(
                "bindingSelector", {}).get("bindingId") != binding:
            fail(f"{module['TARGET']}: resource option ROOT/binding differs")
        default_tree(node, resource.get("stableName", ""), binding, False,
                     "optionTemplate")
    declarations = [item for header in schema.get("headers", [])
                    for item in header.get("declarations", [])]
    for clock in document.get("clockTemplates", []):
        key = clock.get("sourceKey", {})
        matches = [item for item in declarations
                   if item.get("namespaceBindingId") == key.get("namespaceBindingId")
                   and item.get("recordId") == key.get("recordId")
                   and item.get("inputKind") == "ROOT"]
        if len(matches) != 1 or matches[0].get("root", {}).get(
                "bindingSelector", {}).get("kind") != "fixed":
            fail(f"{module['TARGET']}: clock ROOT lacks unique fixed binding")
        binding = matches[0]["root"]["bindingSelector"]["bindingId"]
        default_tree(clock, clock.get("stableName", ""), binding, False,
                     "clockTemplates")
    return groups, array_refs


def validate_instances(modules: list[dict], rows: list[dict], schema: dict,
                       record_arrays: list[dict]) -> None:
    native_rows = [row for row in rows if "nativeScalarRef" in row]
    consumed: set[int] = set()
    consumed_arrays: set[int] = set()
    for module in modules:
        document = load_json(Path(module["instances"]))
        if document.get("moduleTarget") != module["TARGET"] or \
                not isinstance(document.get("instances"), list) or \
                not isinstance(document.get("facts"), list):
            fail(f"{module['TARGET']}: invalid target-instances owner/arrays")
        module["instancesObject"] = document
        bindings = {item.get("bindingId") for item in
                    module["metadataObject"].get("bindings", [])}
        seen_groups: set[tuple] = set()
        hooks = document.get("memoryHooks", [])
        envelope = document.get("reportEnvelope", {})
        if not isinstance(hooks, list) or not isinstance(envelope, dict) or \
                any(not isinstance(item, dict) for item in hooks) or \
                any(not isinstance(envelope.get(stage, []), list)
                    for stage in ("bootOnly", "ready", "dynamicMax")) or \
                any(not isinstance(item, dict)
                    for stage in ("bootOnly", "ready", "dynamicMax")
                    for item in envelope.get(stage, [])):
            fail(f"{module['TARGET']}: invalid static hook/report envelope shape")
        groups, array_refs = selected_input_groups(document, schema, module)
        for reference in array_refs:
            matches = [item for item in record_arrays
                       if item["moduleTarget"] == reference["moduleTarget"] and
                       item["stableName"] == reference["stableName"] and
                       item["bindingId"] == reference["bindingId"] and
                       item["arrayId"] == reference["arrayId"] and
                       item["listSourceFieldKey"] == reference["sourceFieldKey"]]
            if len(matches) != 1 or matches[0]["arrayId"] in consumed_arrays:
                fail(f"{module['TARGET']}: native array reference is not unique")
            consumed_arrays.add(matches[0]["arrayId"])
        for category, group in groups:
                if not isinstance(group, dict) or \
                        not isinstance(group.get("stableName"), str) or \
                        not group["stableName"] or \
                        not isinstance(group.get("fields"), list) or \
                        not group["fields"]:
                    fail(f"{module['TARGET']}: empty named {category} record")
                binding = group.get("bindingId")
                if binding is not None and category not in ("clockTemplates", "optionTemplate") and binding not in bindings:
                    fail(f"{module['TARGET']}: instance binding not compiled")
                if category in ("facts", "memoryHooks", "reportEnvelope", "resources") and binding is not None:
                    fail(f"{module['TARGET']}: static facts cannot invent a device binding")
                source_keys: set[tuple[int, int]] = set()
                field_ids: set[int] = set()
                for field in group["fields"]:
                    key = field.get("sourceFieldKey", {})
                    source = key.get("sourceKey", {})
                    ns, record, field_id = (source.get("namespaceBindingId"),
                                            source.get("recordId"), key.get("fieldId"))
                    if any(not isinstance(value, int) or isinstance(value, bool) or
                           not 0 <= value <= 0xFFFFFFFF
                           for value in (ns, record, field_id)) or \
                            record == 0 or field_id == 0:
                        fail(f"{module['TARGET']}: invalid SourceFieldKey")
                    if category in ("facts", "memoryHooks", "reportEnvelope", "resources") and ns != 0:
                        fail(f"{module['TARGET']}: static facts need pinned core SourceKey")
                    source_keys.add((ns, record))
                    if field_id in field_ids:
                        fail(f"{module['TARGET']}: duplicate field in one source record")
                    field_ids.add(field_id)
                    value = field.get("value")
                    if not isinstance(value, dict) or value.get("kind") not in (
                            "literal", "nativeScalarRef"):
                        fail(f"{module['TARGET']}: invalid typed source value")
                    if value["kind"] == "literal":
                        scalar_type = value.get("type")
                        scalar = value.get("value")
                        integer_bounds = {
                            "u8": (0, 0xFF), "u16": (0, 0xFFFF),
                            "u32": (0, 0xFFFFFFFF),
                            "u64": (0, 0xFFFFFFFFFFFFFFFF),
                            "i32": (-0x80000000, 0x7FFFFFFF),
                            "i64": (-0x8000000000000000, 0x7FFFFFFFFFFFFFFF)
                        }
                        integer = None
                        if isinstance(scalar, int) and not isinstance(scalar, bool):
                            integer = scalar
                        elif scalar_type in ("u64", "i64") and isinstance(scalar, str) and \
                                re.fullmatch(r"-?[0-9]+", scalar):
                            integer = int(scalar)
                        valid = (scalar_type == "bool" and isinstance(scalar, bool)) or \
                                (scalar_type == "string" and isinstance(scalar, str)) or \
                                (scalar_type in integer_bounds and integer is not None and
                                 integer_bounds[scalar_type][0] <= integer <=
                                 integer_bounds[scalar_type][1])
                        if not valid:
                            fail(f"{module['TARGET']}: invalid literal tag/value")
                        continue
                    header = resolved_path(Path(module["root"]), value.get("header", ""),
                                           f"{module['TARGET']} native scalar header")
                    macro, ctype = value.get("macro"), value.get("cType")
                    matches = [row for row in native_rows
                               if row["moduleTarget"] == module["TARGET"] and
                               row.get("stableName") == group["stableName"] and
                               row.get("bindingId") == binding and
                               row.get("sourceFieldKey") == key and
                               row["nativeScalarRef"]["header"] == str(header) and
                               row["nativeScalarRef"]["macro"] == macro and
                               row["nativeScalarRef"]["cType"] == ctype]
                    parts = {row["nativeScalarRef"]["wordPart"] for row in matches}
                    needed = {"low", "high"} if ctype == "uint64_t" else {"whole"}
                    if len(matches) != len(needed) or parts != needed:
                        fail(f"{module['TARGET']}: native scalar has no exact probe ID projection")
                    consumed.update(row["id"] for row in matches)
                if len(source_keys) != 1:
                    fail(f"{module['TARGET']}: one named facts/instance row mixes SourceKeys")
                group_key = (category, group["stableName"], binding,
                             next(iter(source_keys)))
                if group_key in seen_groups:
                    fail(f"{module['TARGET']}: duplicate named facts/instance identity")
                seen_groups.add(group_key)
    if consumed != {row["id"] for row in native_rows}:
        fail("selected NativeScalarRef inventory contains unreferenced CONSTANT IDs")
    if consumed_arrays != {item["arrayId"] for item in record_arrays}:
        fail("selected record array inventory contains unreferenced array IDs")


def c_expression(row: dict) -> tuple[str, str, str]:
    kind = row["kind"]
    if kind == "CONSTANT":
        if "nativeScalarRef" in row:
            native = row["nativeScalarRef"]
            macro = native["macro"]
            ctype = native["cType"]
            part = native["wordPart"]
            if part == "whole":
                return f"((uint32_t)(({ctype})({macro})))", "0", "0"
            if part == "low":
                return f"((uint32_t)(((uint64_t)({macro})) & UINT64_C(0xffffffff)))", "0", "0"
            return f"((uint32_t)(((uint64_t)({macro})) >> 32))", "0", "0"
        return row["expression"], "0", "0"
    ctype = row.get("cType", "")
    if kind == "TYPE":
        return f"sizeof({ctype})", f"_Alignof({ctype})", "0"
    if kind == "FIELD":
        field = row["field"]
        return (f"sizeof((({ctype} *)0)->{field})",
                f"_Alignof(__typeof__((({ctype} *)0)->{field}))",
                f"offsetof({ctype}, {field})")
    if row["parentId"] == 0:
        return "1", "1", str(PLACEMENTS[row["placement"]])
    return (f"((sizeof({ctype}) + _Alignof({ctype}) - 1) / "
            f"_Alignof({ctype}) * _Alignof({ctype}))",
            f"_Alignof({ctype})", str(PLACEMENTS[row["placement"]]))


def emit_source(rows: list[dict], record_arrays: list[dict]) -> str:
    headers = sorted({row["ownerHeader"] for row in rows if row.get("ownerHeader")} |
                     {item["header"] for item in record_arrays})
    includes = "\n".join(f'#include "{Path(header).as_posix()}"' for header in headers)
    entries = []
    bounds = []
    for row in rows:
        size, align, offset = c_expression(row)
        native = row.get("nativeScalarRef")
        if native is not None and native["wordPart"] == "whole":
            bound = {"uint8_t": "UINT8_MAX", "uint16_t": "UINT16_MAX",
                     "uint32_t": "UINT32_MAX"}.get(native["cType"])
            if bound is not None:
                bounds.append(f'_Static_assert((uint64_t)({native["macro"]}) '
                              f'<= {bound}, "TargetAbi native {row["id"]} truncates");')
        for label, expression in (("size", size), ("align", align),
                                  ("offset", offset)):
            bounds.append(f'_Static_assert(({expression}) <= UINT32_MAX, '
                          f'"TargetAbi {row["id"]} {label} exceeds u32");')
        entries.append(f"  {{{KINDS[row['kind']]}, 0, {row['id']}u, "
                       f"{row['parentId']}u, {size}, {align}, {offset}}},")
    source = """/* Generated from the one SDK TargetAbi registry and selected owner inventories. */
#include <nuttx/config.h>
#include <nuttx/irq.h>
#include <sys/types.h>
#include <stddef.h>
#include <stdint.h>
""" + includes + """

struct target_abi_row
{
  uint16_t kind;
  uint16_t flags;
  uint32_t id;
  uint32_t parent_id;
  uint32_t size;
  uint32_t align;
  uint32_t offset;
};
struct target_abi_header
{
  uint32_t magic, version, header_bytes, row_bytes;
  uint32_t row_count, endian_sentinel, pointer_bits, u64_align;
};
_Static_assert(sizeof(struct target_abi_header) == 32, "TargetAbi header size");
_Static_assert(sizeof(struct target_abi_row) == 24, "TargetAbi row size");
_Static_assert(offsetof(struct target_abi_row, id) == 4, "TargetAbi ID offset");
_Static_assert(offsetof(struct target_abi_row, offset) == 20, "TargetAbi offset");

""" + "\n".join(bounds) + """

__attribute__((used, section(".nuttx_layout"), aligned(4)))
const struct
{
  struct target_abi_header header;
  struct target_abi_row rows[""" + str(len(rows)) + """ ];
} g_nuttx_target_abi_layout =
{
  {0x594c544eu, 1u, 32u, 24u, """ + str(len(rows)) + """u,
   0x01020304u, sizeof(void *) * 8u, _Alignof(uint64_t)},
  {
""" + "\n".join(entries) + """
  }
};
_Static_assert(sizeof(g_nuttx_target_abi_layout) == 32 + 24 * """ + \
        str(len(rows)) + """, "TargetAbi section has no padding");
"""
    if not record_arrays:
        return source
    array = record_arrays[0]
    fields = array["fields"]
    descriptors = ",\n".join(
        f"    {{{field['fieldId']}u, offsetof(os_pin_setting, {field['name']}), "
        f"sizeof(((os_pin_setting *)0)->{field['name']})}}"
        for field in fields)
    assertions = "\n".join(
        f'_Static_assert(offsetof(os_pin_setting, {field["name"]}) == '
        f'{(field["fieldId"] - 1) * 4}u && '
        f'sizeof(((os_pin_setting *)0)->{field["name"]}) == 4u, '
        f'"PIN field {field["fieldId"]} layout");'
        for field in fields)
    return source + f"""
struct target_record_array_field
{{
  uint32_t field_id, offset, size;
}};
struct target_record_array_header
{{
  uint32_t magic, version, header_bytes, array_id;
  uint32_t list_namespace, list_record, list_field;
  uint32_t element_namespace, element_record;
  uint32_t count, stride, endian_sentinel, field_count;
  struct target_record_array_field fields[8];
}};
_Static_assert(sizeof(struct target_record_array_header) == 148,
               "PIN array header size");
_Static_assert(offsetof(struct target_record_array_header, fields) == 52,
               "PIN field descriptors offset");
_Static_assert(sizeof(os_pin_setting) == 32 && _Alignof(os_pin_setting) == 4,
               "PIN element target shape");
{assertions}
__attribute__((used, section(".nuttx_record_array"), aligned(4)))
const struct
{{
  struct target_record_array_header header;
  os_pin_setting values[{array['countMacro']}];
}} g_nuttx_record_array =
{{
  {{0x5252414eu, 1u, 148u, {array['arrayId']}u,
    0u, 1235u, 5u, 0u, 1233u,
    {array['countMacro']}, sizeof(os_pin_setting), 0x01020304u, 8u,
    {{
{descriptors}
    }} }},
  {{{array['initializerMacro']}}}
}};
_Static_assert({array['countMacro']} > 0u, "PIN selected count");
_Static_assert(offsetof(typeof(g_nuttx_record_array), values) == 148u,
               "PIN array values offset");
_Static_assert(sizeof(g_nuttx_record_array) == 148u + sizeof(g_nuttx_record_array.values),
               "PIN array section has no padding");
"""


def rsp_quote(arg: str) -> str:
    return '"' + arg.replace('\\', '\\\\').replace('"', '\\"') + '"'


def tool_path(value: str, label: str) -> str:
    found = shutil.which(value)
    if found is None:
        fail(f"{label} not found: {value}")
    return str(Path(found).resolve())


def tool_info(path: str, triple: bool = False) -> dict:
    version = subprocess.run([path, "--version"], capture_output=True,
                             text=True, check=False)
    if version.returncode != 0:
        fail(f"tool --version failed: {path}")
    result = {"path": path, "version": version.stdout.splitlines()[0]}
    if triple:
        machine = subprocess.run([path, "-dumpmachine"], capture_output=True,
                                 text=True, check=False)
        if machine.returncode != 0 or not machine.stdout.strip():
            fail(f"compiler target triple unavailable: {path}")
        result["triple"] = machine.stdout.strip()
    return result


def parse_layout(data: bytes, rows: list[dict]) -> tuple[str, list[dict]]:
    if len(data) < HEADER_BYTES:
        fail("TargetAbi section lacks its 32-byte header")
    if data[20:24] == b"\x04\x03\x02\x01":
        endian, byte_order = "<", "little"
    elif data[20:24] == b"\x01\x02\x03\x04":
        endian, byte_order = ">", "big"
    else:
        fail("TargetAbi endian sentinel is invalid")
    header = struct.unpack_from(endian + "8I", data)
    if header[:4] != (MAGIC, 1, HEADER_BYTES, ROW_BYTES) or \
            header[5] != 0x01020304 or header[4] != len(rows) or \
            len(data) != HEADER_BYTES + ROW_BYTES * len(rows):
        fail("TargetAbi section framing/count/length differs from registry")
    actual = {}
    for index in range(len(rows)):
        kind, flags, row_id, parent_id, size, align, offset = struct.unpack_from(
            endian + "HHIIIII", data, HEADER_BYTES + ROW_BYTES * index)
        if flags != 0 or kind not in KINDS.values() or row_id in actual:
            fail(f"TargetAbi row {index} has invalid flags/kind/duplicate ID")
        actual[row_id] = {"kind": kind, "id": row_id, "parentId": parent_id,
                          "size": size, "align": align, "offset": offset}
    if set(actual) != {row["id"] for row in rows}:
        fail("TargetAbi extracted IDs differ from selected owner inventory")
    for expected in rows:
        observed = actual[expected["id"]]
        if observed["kind"] != KINDS[expected["kind"]] or \
                observed["parentId"] != expected["parentId"]:
            fail(f"TargetAbi row {expected['id']} kind/parent differs from registry")
        size, align, offset = (observed[key] for key in ("size", "align", "offset"))
        if expected["kind"] == "CONSTANT":
            if align != 0 or offset != 0:
                fail(f"TargetAbi constant {expected['id']} has nonzero reserved value")
        elif expected["kind"] == "TYPE":
            if size == 0 or align == 0 or offset != 0:
                fail(f"TargetAbi TYPE {expected['id']} has invalid layout")
        elif expected["kind"] == "FIELD":
            parent = actual[expected["parentId"]]
            if size == 0 or align == 0 or offset > parent["size"] or \
                    size > parent["size"] - offset:
                fail(f"TargetAbi FIELD {expected['id']} escapes parent TYPE")
        elif expected["kind"] == "POOL":
            if offset != PLACEMENTS[expected["placement"]] or align == 0 or \
                    (expected["parentId"] == 0 and (size != 1 or align != 1)):
                fail(f"TargetAbi POOL {expected['id']} has invalid placement/stride")
            if expected["parentId"] != 0:
                parent = actual[expected["parentId"]]
                stride = ((parent["size"] + parent["align"] - 1) //
                          parent["align"]) * parent["align"]
                if size != stride or align != parent["align"]:
                    fail(f"TargetAbi POOL {expected['id']} differs from parent TYPE stride")
    if actual[1]["size"] != header[6] or actual[2]["size"] != header[7]:
        fail("TargetAbi header pointer/u64 facts differ from constant rows")
    return byte_order, [actual[row["id"]] for row in rows]


def parse_record_array(data: bytes, selected: dict) -> dict:
    if len(data) < 148:
        fail("PIN record array section lacks its 148-byte header")
    if data[44:48] == b"\x04\x03\x02\x01":
        endian, byte_order = "<", "little"
    elif data[44:48] == b"\x01\x02\x03\x04":
        endian, byte_order = ">", "big"
    else:
        fail("PIN record array endian sentinel is invalid")
    header = struct.unpack_from(endian + "13I", data)
    count = header[9]
    if not count or header != (0x5252414E, 1, 148, selected["arrayId"],
                  0, 1235, 5, 0, 1233, count, 32, 0x01020304, 8) or \
            len(data) != 148 + header[9] * header[10]:
        fail("PIN record array framing/source/count/stride differs")
    fields = []
    for index, expected in enumerate(selected["fields"]):
        field_id, offset, size = struct.unpack_from(endian + "3I", data,
                                                     52 + 12 * index)
        if (field_id, offset, size) != (expected["fieldId"], 4 * index, 4):
            fail(f"PIN record array field {index} differs from target schema")
        fields.append({"fieldId": field_id, "offset": offset, "size": size})
    pins = set()
    for index in range(header[9]):
        values = struct.unpack_from(endian + "8I", data, 148 + index * 32)
        if values[0] == 0 or values[0] in pins or values[7] != 0:
            fail(f"PIN record array row {index} has invalid pin/reserved value")
        pins.add(values[0])
    return {"count": header[9], "stride": header[10],
            "byteOrder": byte_order, "fields": fields}


def dep_headers(depfile: Path) -> list[dict]:
    text = depfile.read_text(encoding="utf-8", errors="replace")
    text = text.replace("\\\n", " ")
    prefix = "target_abi_probe.o:"
    if not text.startswith(prefix):
        fail("TargetAbi compiler depfile has no selected probe target")
    names = re.findall(r"(?:\\ |[^\s])+", text[len(prefix):])
    paths = []
    for name in names:
        path = Path(name.replace("\\ ", " ")).resolve()
        if not path.is_file():
            fail(f"TargetAbi compiler dependency disappeared: {path}")
        paths.append({"path": str(path), "identity": identity(path)})
    return sorted(paths, key=lambda item: item["path"])


def main() -> None:
    parser = argparse.ArgumentParser()
    for required in ("registry", "selected-manifest", "core", "build-dir",
                     "compiler", "objcopy", "resolved-config", "config-header"):
        parser.add_argument("--" + required, required=True)
    parser.add_argument("--cc-arg", action="append", default=[])
    parser.add_argument("--include", action="append", default=[])
    args = parser.parse_args()
    core = Path(args.core).resolve()
    build = Path(args.build_dir).resolve()
    output = build / "targetabi"
    output.mkdir(parents=True, exist_ok=True)
    registry_path = Path(args.registry).resolve()
    manifest_path = Path(args.selected_manifest).resolve()
    config_path = Path(args.resolved_config).resolve()
    header_path = Path(args.config_header).resolve()
    for path in (registry_path, manifest_path, config_path, header_path):
        if not path.is_file():
            fail(f"TargetAbi required input missing: {path}")
    pins = selected_manifest(manifest_path)
    if Path(pins.get("NUTTX_SELECTED_CORE_SOURCE", "")).resolve() != core:
        fail("selected SDK core source differs from current probe source")
    modules = selected_modules(pins)
    boards = [module for module in modules if module["KIND"] == "BOARD"]
    socs = [module for module in modules if module["KIND"] == "SOC"]
    if len(boards) != 1:
        fail("TargetAbi requires one selected Board linker script")
    if len(socs) != 1:
        fail("TargetAbi requires one selected SoC private include owner")
    linker_script = Path(boards[0]["LINKER_SCRIPT"])
    registry = load_json(registry_path)
    schema_path = core / "tools/PlatformConfigSchema/schema/abi.schema.json"
    schema = json.loads(schema_path.read_text(encoding="utf-8"))
    profile_path = Path(pins.get("NUTTX_SELECTED_PROFILE", "")).resolve()
    if not profile_path.is_file():
        fail(f"selected product profile missing: {profile_path}")
    try:
        profile = json.loads(profile_path.read_text(encoding="utf-8"))
    except (OSError, ValueError) as error:
        fail(f"selected product profile cannot be read: {error}")
    if not isinstance(profile, dict):
        fail("selected product profile must be a JSON object")
    rows = merge_rows(registry, core, modules, selected_config(config_path), profile)
    record_arrays = merge_record_arrays(modules, schema)
    validate_instances(modules, rows, schema, record_arrays)
    source = output / "target_abi_probe.c"
    obj = output / "target_abi_probe.o"
    rsp = output / "probe.rsp"
    depfile = output / "probe.d"
    layout = output / "target-abi.layout"
    sidecar = output / "target-abi.provenance.json"
    expected = output / "target-abi.expected.json"
    write_text(source, emit_source(rows, record_arrays))
    write_text(expected, json.dumps({"formatVersion": 1, "rows": rows,
                                     "recordArrays": record_arrays},
                                    indent=2, ensure_ascii=False) + "\n")
    compiler = tool_path(args.compiler, "selected C compiler")
    objcopy = tool_path(args.objcopy, "selected objcopy")
    cc = tool_info(compiler, triple=True)
    copy = tool_info(objcopy)
    include_paths = [str(Path(item).resolve()).replace("\\", "/")
                     for item in args.include]
    if len(include_paths) != 2:
        fail("TargetAbi expects generated-build and core include roots")
    include_paths[1:1] = [socs[0]["SOC_SOURCE_ROOT"].replace("\\", "/"),
                           socs[0]["SOC_INCLUDE_ROOT"].replace("\\", "/")]
    include_args = ["-I" + item for item in include_paths]
    compiler_args = [*args.cc_arg, *include_args, "-D__NuttX__", "-D__KERNEL__",
                     "-fno-lto", "-MMD", "-MT", "target_abi_probe.o",
                     "-MF", str(depfile), "-c",
                     str(source), "-o", str(obj)]
    response_utf8 = "\n".join(rsp_quote(arg)
                              for arg in compiler_args) + "\n"
    write_text(rsp, response_utf8)
    compile_argv = [compiler, "@" + str(rsp)]
    compile_run = subprocess.run(compile_argv, cwd=build, capture_output=True,
                                 text=True, check=False)
    if compile_run.returncode != 0:
        fail("TargetAbi target C probe failed before Host P0:\n" +
             compile_run.stdout + compile_run.stderr)
    copy_argv = [objcopy, "--dump-section", f".nuttx_layout={layout}", str(obj)]
    copy_run = subprocess.run(copy_argv, cwd=build, capture_output=True,
                              text=True, check=False)
    if copy_run.returncode != 0 or not layout.is_file() or layout.stat().st_size == 0:
        fail("TargetAbi objcopy did not extract a nonempty .nuttx_layout:\n" +
             copy_run.stdout + copy_run.stderr)
    byte_order, observed = parse_layout(layout.read_bytes(), rows)
    array_observed = []
    for selected in record_arrays:
        array_file = output / "target-abi.record-array"
        array_copy = [objcopy, "--dump-section",
                      f".nuttx_record_array={array_file}", str(obj)]
        array_run = subprocess.run(array_copy, cwd=build,
                                   capture_output=True, text=True, check=False)
        if array_run.returncode != 0 or not array_file.is_file():
            fail("TargetAbi objcopy did not extract PIN array:\n" +
                 array_run.stdout + array_run.stderr)
        actual = parse_record_array(array_file.read_bytes(), selected)
        array_observed.append({**selected, "observed": {
            **actual, "path": str(array_file),
            "identity": identity(array_file)}, "objcopyArgv": array_copy})
    headers = dep_headers(depfile)
    if any("generated/typed/product_profile.h" in item["path"].replace("\\", "/")
           for item in headers):
        fail("TargetAbi probe depends on P6 product_profile.h")
    included_headers = {Path(item["path"]) for item in headers}
    for array in record_arrays:
        if Path(array["header"]) not in included_headers:
            fail("PIN target probe did not include the selected module's record array header")
    cc.update({"abiFlags": args.cc_arg, "argv": compile_argv,
               "responseFile": str(rsp), "responseUtf8": response_utf8})
    copy.update({"argv": copy_argv})
    side = {
        "formatVersion": 1,
        "layoutFile": str(layout), "layoutId": identity(layout),
        "byteOrder": byte_order,
        "targetIdentity": {"board": pins.get("NUTTX_SELECTED_BOARD"),
                           "config": pins.get("NUTTX_SELECTED_CONFIG"),
                           "arch": next((m["metadataObject"].get("archId")
                                         for m in modules if m["KIND"] == "SOC"), None),
                           "chip": next((m["metadataObject"].get("chipId")
                                         for m in modules if m["KIND"] == "SOC"), None)},
        "linkerScript": {"path": str(linker_script),
                         "identity": identity(linker_script)},
        "sdkAbi": int(pins["NUTTX_SELECTED_SDK_ABI"]),
        "schemaAbi": int(pins["NUTTX_SELECTED_SCHEMA_ABI"]),
        "modules": [{"target": m["TARGET"], "version": m["VERSION"],
                     "metadata": m["METADATA"],
                     "metadataIdentity": identity(Path(m["METADATA"])),
                     "packageConfig": m["PACKAGE_CONFIG"],
                     "sourceDir": m["SOURCE_DIR"], "schemaDir": m["SCHEMA_DIR"]}
                    for m in modules],
        "compiler": cc, "objcopy": copy,
        "config": {"path": str(config_path), "identity": identity(config_path),
                   "headerPath": str(header_path),
                   "headerIdentity": identity(header_path)},
        "selectedManifest": {"path": str(manifest_path),
                             "identity": identity(manifest_path)},
        "selectedProfile": {"path": str(profile_path),
                            "identity": identity(profile_path)},
        "registry": {"path": str(registry_path),
                     "identity": identity(registry_path)},
        "sourceSchema": {"path": str(schema_path),
                         "identity": identity(schema_path)},
        "inventories": [{"moduleTarget": m["TARGET"], "path": m["inventory"],
                         "identity": identity(Path(m["inventory"]))}
                        for m in modules],
        "targetInstances": [{"moduleTarget": m["TARGET"], "path": m["instances"],
                             "identity": identity(Path(m["instances"]))}
                            for m in modules],
        "recordArrays": array_observed,
        "depfile": {"path": str(depfile), "headers": headers},
        "rows": [{**{key: value for key, value in row.items()
                     if key not in ("expression",)},
                  "observed": observed[index]}
                 for index, row in enumerate(rows)]
    }
    write_text(sidecar, json.dumps(side, indent=2, ensure_ascii=False) + "\n")
    write_text(output / "dependencies.txt", "\n".join(
        [str(registry_path), str(schema_path), str(manifest_path), str(config_path),
         str(header_path), str(profile_path), str(linker_script)] +
        [m["inventory"] for m in modules] +
        [m["instances"] for m in modules] +
        [item["observed"]["path"] for item in array_observed] +
        [item["path"] for item in headers]) + "\n")
    print(str(layout))
    print(str(sidecar))


if __name__ == "__main__":
    try:
        main()
    except ProbeError as error:
        print(f"TargetAbi: {error}", file=sys.stderr)
        sys.exit(2)
