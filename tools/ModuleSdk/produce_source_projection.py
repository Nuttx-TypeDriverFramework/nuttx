"""Emit the compiled P:1 C projection for one explicitly selected module pin."""

import argparse
import hashlib
import json
import pathlib
import re

from module_metadata import read_metadata


def require(condition, message):
    if not condition:
        raise ValueError("source projection: " + message)


def macro(header, name):
    found = re.search(r"^#define\s+" + name + r"\s+(\w+)\s*$", header,
                      re.MULTILINE)
    require(found is not None, "missing package schema macro " + name)
    return found.group(1)


def package_calls(header, name, count):
    lines = header.splitlines()
    for index, line in enumerate(lines):
        match = re.fullmatch(r"\s*#define\s+" + re.escape(name) +
                             r"\(X\)\s*(.*)", line)
        if match is None:
            continue
        body = []
        value = match.group(1)
        while True:
            continued = value.rstrip().endswith("\\")
            body.append(value.rstrip().removesuffix("\\"))
            if not continued:
                break
            index += 1
            require(index < len(lines), "unterminated " + name)
            value = lines[index]
        joined = " ".join(body)
        calls = re.findall(r"\bX\(([^()]*)\)", joined)
        require(calls and re.sub(r"\bX\([^()]*\)", "", joined).strip() == "",
                "unsupported " + name + " syntax")
        arguments = [[part.strip() for part in call.split(",")]
                     for call in calls]
        require(all(len(row) == count for row in arguments),
                name + " field shape differs")
        return arguments
    raise ValueError("source projection: missing " + name)


def unsigned_literal(value):
    require(re.fullmatch(r"(?:0[xX][0-9A-Fa-f]+|[0-9]+)[uU]", value) is not None,
            "only simple unsigned C literals are supported")
    number = int(value[:-1], 0)
    require(number < 1 << 32, "unsigned field value exceeds u32")
    return number


def asserted_number(header, expression):
    found = re.findall(r"_Static_assert\s*\(\s*" + expression +
                       r"\s*==\s*([0-9]+)[uU]\s*,", header)
    require(len(found) == 1, "missing or duplicate C layout assertion")
    return int(found[0])


def package_layout(header, options_type, abi_fields):
    struct = re.search(r"typedef\s+struct\s+" + re.escape(options_type) +
                       r"\s*\{([^{}]*)\}\s*" + re.escape(options_type) +
                       r"\s*;", header, re.DOTALL)
    require(struct is not None, "options type is not a restricted named struct")
    declarations = re.findall(r"\b(os_abi_header|uint8_t|uint16_t|uint32_t|uint64_t)"
                              r"\s+([A-Za-z_][A-Za-z0-9_]*)\s*;", struct.group(1))
    require(declarations and re.sub(
        r"\b(?:os_abi_header|uint8_t|uint16_t|uint32_t|uint64_t)\s+"
        r"[A-Za-z_][A-Za-z0-9_]*\s*;", "", struct.group(1)).strip() == "",
        "options struct contains unsupported declarations")
    widths = {"uint8_t": 1, "uint16_t": 2, "uint32_t": 4, "uint64_t": 8,
              "os_abi_header": sum((4, 2, 2))}
    size = asserted_number(header, r"sizeof\(" + re.escape(options_type) + r"\)")
    alignment = asserted_number(header, r"_Alignof\(" +
                                re.escape(options_type) + r"\)")
    require(size != 0 and alignment != 0 and alignment & (alignment - 1) == 0,
            "invalid asserted options extent")
    layout = {}
    for c_type, member in declarations:
        require(member not in layout, "duplicate options member")
        offset = asserted_number(header, r"offsetof\(" +
            re.escape(options_type) + r"\s*,\s*" + re.escape(member) + r"\)")
        width = widths[c_type]
        require(offset <= size and width <= size - offset,
                "asserted field exceeds options extent")
        layout[member] = (c_type, offset, width)
    ordered = sorted((offset, offset + width) for _, offset, width in layout.values())
    require(all(ordered[i][1] <= ordered[i + 1][0]
                for i in range(len(ordered) - 1)),
            "asserted options fields overlap")
    require(widths["os_abi_header"] == sum(
        {"u32": 4, "u16": 2}[field["type"]] for field in abi_fields),
        "core ABI field widths changed")
    return size, alignment, layout


def selected_pins(manifest):
    pins = {}
    for line in manifest.read_text(encoding="utf-8").splitlines():
        match = re.fullmatch(
            r"set\(([A-Za-z_][A-Za-z0-9_]*) \[=*\[(.*?)\]=*\]\)",
            line.strip())
        if match:
            require(match.group(1) not in pins, "duplicate selected manifest pin")
            pins[match.group(1)] = match.group(2)
    require(pins.get("NUTTX_SELECTED_SDK_ABI") == "1" and
            pins.get("NUTTX_SELECTED_SCHEMA_ABI") == "1",
            "selected manifest ABI differs")
    count = int(pins.get("NUTTX_SELECTED_COUNT", "0"))
    require(count >= 2, "selected manifest lacks Board/SoC pins")
    selected = []
    for index in range(count):
        prefix = f"NUTTX_SELECTED_{index}_"
        metadata = pathlib.Path(pins[prefix + "METADATA"]).resolve(strict=True)
        require(metadata.name == "module.json", "selected metadata is not module.json")
        data = read_metadata(metadata)
        require(data["target"] == pins[prefix + "TARGET"] and
                data["kind"] == pins[prefix + "KIND"],
                "selected metadata identity differs from pin")
        selected.append((metadata, data))
    return selected


def imported_abi(core_schema):
    schema = json.loads(core_schema.read_text(encoding="utf-8"))
    records = schema["records"]
    matches = [record for record in records
               if record.get("namespaceBindingId") == 0 and
               record.get("id") == 5]
    require(len(matches) == 1, "core SourceKey(0,5) missing")
    record = matches[0]
    require(record["name"] == "os_abi_header" and record["size"] == 8 and
            record["align"] == 4, "core ABI shape changed")
    fields = record["fields"]
    require([(f["id"], f["name"], f["type"], f["offset"]) for f in fields] ==
            [(1, "abi_size", "u32", 0), (2, "abi_major", "u16", 4),
             (3, "abi_minor", "u16", 6)], "core ABI fields changed")
    return fields


def interface_literal(types_header, symbol):
    found = re.search(r"static const os_interface_id\s+" + re.escape(symbol) +
                      r"\s*=\s*\{\s*\{([^}]+)\}\s*\};", types_header)
    require(found is not None, "interface literal absent from generated types.h")
    values = [int(value.strip(), 16) for value in found.group(1).split(",")]
    require(len(values) == 16 and all(0 <= value < 256 for value in values),
            "interface literal is not 16 bytes")
    return bytes(values)


def define_number(header, symbol):
    found = re.search(r"^#define\s+" + re.escape(symbol) +
                      r"\s+(0x[0-9A-Fa-f]+|[0-9]+)[uU]?\s*$", header,
                      re.MULTILINE)
    require(found is not None, "missing generated numeric symbol " + symbol)
    return int(found.group(1), 0)


def parent_binding(core_schema, binding, device_header):
    role_name = binding["parentConnectionRole"]
    if role_name is None:
        return None
    roles = [role for role in core_schema["hostRoles"]
             if role["roleType"] == role_name]
    require(len(roles) == 1, "parent connection role is not in core schema")
    role = roles[0]
    selector = role["connectionBindingSelector"]
    catalog = core_schema["bindingCatalog"]
    selected = [item for item in catalog["specialized"]
                if item["name"] == selector]
    require(len(selected) == 1, "parent binding selector is not unique")
    item = selected[0]
    require(item["familyId"] == binding["parentFamilyId"] and
            define_number(device_header, role["bindingRoleConstant"]) ==
            binding["parentBindingRole"], "parent family/role differs")
    if item["kind"] == "subbinding":
        return (catalog["subbindingBase"] + item["familyId"] *
                catalog["familyStride"] + item["localId"])
    if item["kind"] == "family_base":
        return catalog["familyBase"] + item["familyId"]
    raise ValueError("source projection: unsupported parent binding selector")


def merged_interfaces(core, package):
    require(core.get("formatVersion") == 1 and
            isinstance(core.get("indices"), list) and
            isinstance(core.get("entries"), list),
            "core interface manifest shape differs")
    groups = []
    covered = set()
    for index in core["indices"]:
        first, count = index["first"], index["count"]
        require(type(first) is int and type(count) is int and
                0 <= first <= len(core["entries"]) and
                0 <= count <= len(core["entries"]) - first,
                "core interface slice out of bounds")
        for position in range(first, first + count):
            require(position not in covered, "core interface slices overlap")
            covered.add(position)
        groups.append((index, core["entries"][first:first + count]))
    require(len(covered) == len(core["entries"]),
            "core interface rows lack template owner")
    if package is not None:
        groups.append((package["index"], [package["entry"]]))
    groups.sort(key=lambda pair: tuple(pair[0][name] for name in
                ("moduleId", "primaryBindingId", "primaryFamilyId",
                 "primaryRole")))
    indices = []
    entries = []
    seen_bindings = set()
    for index, group in groups:
        binding_key = (index["primaryFamilyId"], index["primaryBindingId"])
        require(binding_key not in seen_bindings,
                "selected ROM has ambiguous family/binding")
        seen_bindings.add(binding_key)
        group = sorted(group, key=lambda row: row["interfaceIdHex"])
        require(len({row["interfaceIdHex"] for row in group}) == len(group),
                "selected ROM duplicates interface ID")
        copied = dict(index)
        copied["first"] = len(entries)
        copied["count"] = len(group)
        indices.append(copied)
        entries.extend(group)
    return {"formatVersion": 1, "selectedPackageCount": int(package is not None),
            "indices": indices, "entries": entries}


def rom_source(manifest):
    row_lines = []
    for row in manifest["entries"]:
        literal = row["interfaceIdHex"].removeprefix("0x")
        require(re.fullmatch(r"[0-9A-Fa-f]{32}", literal) is not None,
                "interface ID is not 16 bytes")
        bytes_c = ", ".join(f"0x{literal[i:i + 2].lower()}" for i in range(0, 32, 2))
        nums = [row[name] for name in
                ("interfaceMajor", "interfaceMinor", "familyId", "bindingId",
                 "bindingRole", "profileBindingId", "profileRole",
                 "profileNamespaceBindingId", "profileRecordId",
                 "adapterModuleId", "adapterBindingId")]
        require(all(type(value) is int and 0 <= value < 1 << 32
                    for value in nums), "interface entry number invalid")
        row_lines.append("  { { { " + bytes_c + " } }, " +
                         ", ".join(f"{value}u" for value in nums) + " },")
    index_lines = []
    for index in manifest["indices"]:
        nums = [index[name] for name in
                ("moduleId", "primaryBindingId", "primaryFamilyId",
                 "primaryRole", "first", "count")]
        require(all(type(value) is int and 0 <= value < 1 << 32
                    for value in nums), "interface index number invalid")
        index_lines.append("  { " + ", ".join(f"{value}u" for value in nums) + " },")
    require(index_lines, "selected ROM has no templates")
    return '''static const struct os_compiled_interface_entry product_interfaces[] =
{
@ROWS@
};
static const struct os_compiled_interface_template_index product_templates[] =
{
@INDICES@
};
const struct os_compiled_interface_entry *
os_typed_product_interface_entries(uint32_t *count)
{
  if (count != NULL)
    {
      *count = sizeof(product_interfaces) / sizeof(product_interfaces[0]);
    }
  return product_interfaces;
}
const struct os_compiled_interface_template_index *
os_typed_product_interface_template_indices(uint32_t *count)
{
  if (count != NULL)
    {
      *count = sizeof(product_templates) / sizeof(product_templates[0]);
    }
  return product_templates;
}'''.replace("@ROWS@", "\n".join(row_lines)).replace(
       "@INDICES@", "\n".join(index_lines))


def selected_host_projection(metadata, data, binding, header, options_type,
                             schema_header, core, core_schema, parent_id,
                             module_id, schema_header_sha256):
    target_name = re.fullmatch(r"([A-Za-z][A-Za-z0-9_]*)::Driver",
                               data["target"])
    require(target_name is not None, "unsupported package Host target name")
    prefix = target_name.group(1)
    require(data.get("hostProject") == f"host/{prefix}.Host.csproj",
            "selected package Host project differs from target name")
    abi_fields = imported_abi(core_schema)
    size, alignment, layout = package_layout(header, options_type, abi_fields)
    declarations = package_calls(header, "OS_PACKAGE_OPTIONS_FIELDS", 11)
    enum_calls = package_calls(header, "OS_PACKAGE_ENUM_VALUES", 3)
    require(len(enum_calls) == 1, "this package shape needs one enum value")
    enum_field = unsigned_literal(enum_calls[0][0])
    enum_name, enum_symbol = enum_calls[0][1:]
    require(re.fullmatch(r"[A-Za-z][A-Za-z0-9_]*", enum_name) is not None and
            re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", enum_symbol) is not None,
            "invalid package enum name or symbol")
    macro_value = re.findall(r"^#define\s+" + re.escape(enum_symbol) +
                             r"\s+((?:0[xX][0-9A-Fa-f]+|[0-9]+)[uU])\s*$",
                             header, re.MULTILINE)
    require(len(macro_value) == 1, "enum symbol needs one simple u32 literal")
    enum_value = unsigned_literal(macro_value[0])
    root = binding["inputRoot"]
    imported = {"namespaceBindingId": binding["bindingId"],
                "recordId": (1 << 31) | 5}
    projected_fields = []
    seen = set()
    for args in declarations:
        field_id = unsigned_literal(args[0])
        member = args[1]
        require(field_id not in seen and member in layout,
                "duplicate or unknown package field")
        seen.add(field_id)
        c_type, offset, width = layout[member]
        require(args[2].startswith("OS_TYPED_VALUE_") and
                args[3].startswith("OS_TYPED_DTB_"),
                "unsupported package field kind")
        kind = args[2].removeprefix("OS_TYPED_VALUE_")
        mode = args[3].removeprefix("OS_TYPED_DTB_")
        property_name = None if args[4] == "NULL" else json.loads(args[4])
        require(property_name is None or isinstance(property_name, str),
                "invalid package DTB property")
        must_zero = unsigned_literal(args[5])
        flags = unsigned_literal(args[6])
        require(must_zero <= 1 and flags <= 7,
                "invalid package field flags")
        element = imported if args[8] == "OS_PACKAGE_IMPORTED_ABI_RECORD_ID" else None
        writable = kind == "ENUM" and mode == "PROPERTY"
        allowed = ([{"name": enum_name, "value": enum_value}]
                   if writable and field_id == enum_field else [])
        if kind == "RECORD":
            require(mode == "ABI" and c_type == "os_abi_header" and
                    element == imported and offset == 0 and width == 8 and
                    not must_zero and not (flags & 1) and
                    args[7] == "OS_PACKAGE_BINDING_NAMESPACE",
                    "unsupported package ABI field")
            generated_default = {"kind": "abiHeader", "abiSize": size,
                                 "abiMajor": binding["schemaMajor"],
                                 "abiMinor": binding["schemaMinor"]}
        elif writable:
            require(c_type == "uint32_t" and width == 4 and
                    property_name is not None and allowed and
                    not must_zero and (flags & 1) != 0 and element is None,
                    "unsupported package writable enum")
            generated_default = None
        elif kind == "RUNTIME_ONLY":
            require(mode == "DERIVED" and c_type == "uint32_t" and
                    width == 4 and property_name is None and must_zero == 1 and
                    element is None,
                    "unsupported package generated field")
            generated_default = {"kind": "u32", "value": 0}
        else:
            raise ValueError("source projection: unsupported package field")
        projected_fields.append({
            "fieldId": field_id, "sourceName": member,
            "canonicalField": member, "canonicalOffset": offset,
            "canonicalWidth": width, "valueKind": kind,
            "dtbMode": mode, "dtbProperty": property_name,
            "hostWritable": writable, "required": bool(flags & 1),
            "mustZero": bool(must_zero), "elementRecordRef": element,
            "allowedValues": allowed, "generatedDefault": generated_default,
        })
    require(len(projected_fields) == len(layout) and
            [field["fieldId"] for field in projected_fields] ==
            sorted(seen) and
            sum(field["hostWritable"] for field in projected_fields) == 1,
            "package fields do not cover one supported root")
    device_header = (core_schema.parents[3] /
        "include/nuttx/typed/device.h").read_text(encoding="utf-8")
    child_roles = [role for role in core["hostRoles"]
        if role.get("primaryBindingSelector") == "SELECTED_DRIVER" and
           define_number(device_header, role["familyConstant"]) ==
               binding["familyId"] and
           define_number(device_header, role["bindingRoleConstant"]) ==
               binding["bindingRole"]]
    parent_roles = [role for role in core["hostRoles"]
        if role["roleType"] == binding["parentConnectionRole"]]
    require(len(child_roles) == 1 and len(parent_roles) == 1,
            "selected child/parent Host roles are not unique")
    package = {
        "moduleTarget": data["target"],
        "moduleVersion": data["version"],
        "moduleMetadataPath": str(metadata),
        "hostProject": data["hostProject"],
        "binding": {
            **{name: binding[name] for name in (
                "bindingId", "familyId", "bindingRole", "optionKind",
                "schemaMajor", "schemaMinor", "inputRoot", "parentFamilyId",
                "parentBindingRole", "parentConnectionRole", "connectionRecord",
                "adapterHeader", "adapterSymbol", "adapterSignature")},
            "parentBindingId": parent_id,
            "executionRoute": binding.get("executionRoute"),
            "bindingFlags": 1 if binding.get("executionRoute") ==
                "FORWARDED" else 0,
        },
        "root": {
            "sourceKey": root, "cType": options_type,
            "schemaMajor": binding["schemaMajor"],
            "schemaMinor": binding["schemaMinor"],
            "canonicalSize": size, "canonicalAlignment": alignment,
            "fixedSizeOnly": True, "pointerFree": True,
            "validatorSymbol": macro(header, "OS_PACKAGE_OPTIONS_VALIDATE"),
            "schemaHeader": schema_header.relative_to(metadata.parent).as_posix(),
            "schemaHeaderSha256": schema_header_sha256,
            "fields": projected_fields,
        },
        "imports": [{"sourceKey": {"namespaceBindingId": 0, "recordId": 5},
                     "localKey": imported}],
        "projectionSlice": {"recordFirst": 0, "recordCount": 2,
                            "fieldFirst": 0,
                            "fieldCount": len(projected_fields) + len(abi_fields)},
        "interfaceTemplateKey": {"moduleId": module_id,
            "primaryBindingId": binding["bindingId"],
            "primaryFamilyId": binding["familyId"],
            "primaryRole": binding["bindingRole"]},
    }
    names = {"prefix": prefix, "namespace": prefix + ".Host",
             "options": prefix + "Options", "enum": prefix + "Model",
             "childRole": child_roles[0]["roleType"],
             "parentRole": parent_roles[0]["roleType"]}
    return package, names


def generated_host_dto(package, names):
    binding = package["binding"]
    root = package["root"]["sourceKey"]
    writable = [field for field in package["root"]["fields"]
                if field["hostWritable"]]
    require(len(writable) == 1 and len(writable[0]["allowedValues"]) == 1 and
            writable[0]["valueKind"] == "ENUM",
            "typed Host template supports one writable enum/u32 field")
    enum_value = writable[0]["allowedValues"][0]
    member = writable[0]["sourceName"]
    property_name = member[0].upper() + member[1:]
    require(re.fullmatch(r"[A-Za-z][A-Za-z0-9_]*", property_name) is not None,
            "unsupported generated Host property name")
    return f'''/* Generated from selected module.json and package options schema. */
using System;
using Nuttx.PlatformConfig;
using Nuttx.PlatformConfig.Schema;

namespace {names["namespace"]};

public enum {names["enum"]} : uint
{{
    {enum_value["name"]} = {enum_value["value"]}u
}}

public readonly record struct {names["options"]}({names["enum"]} {property_name})
    : ISelectedPackageOptionValues
{{
    public uint BindingId => {binding["bindingId"]}u;
    public ContractVersion Schema => new({binding["schemaMajor"]},
        {binding["schemaMinor"]});
    public SourceKey Root => new({root["namespaceBindingId"]}u,
        {root["recordId"]}u);

    public void VisitWritableValues(Action<SourceFieldKey, uint> emit)
    {{
        ArgumentNullException.ThrowIfNull(emit);
        emit(new SourceFieldKey(Root, {writable[0]["fieldId"]}u),
            (uint){property_name});
    }}
}}

public static partial class {names["prefix"]}
{{
    public static GeneratedPackageBinding SelectedBinding {{ get; }} = new(
        {json.dumps(package["moduleTarget"])},
        {json.dumps(package["moduleVersion"])},
        {binding["bindingId"]}u, {binding["familyId"]}u,
        {binding["bindingRole"]}u,
        new SourceKey({root["namespaceBindingId"]}u, {root["recordId"]}u),
        typeof({names["childRole"]}), typeof({names["parentRole"]}));
}}
'''


def empty_package_manifests(data):
    instances = {"formatVersion": 1, "moduleTarget": data["target"],
                 "moduleVersion": data["version"], "instances": [],
                 "facts": [], "memoryHooks": []}
    inventory = {"formatVersion": 1, "moduleTarget": data["target"],
                 "moduleVersion": data["version"], "complete": True,
                 "rows": []}
    return {
        "target-instances.json": json.dumps(instances, indent=2) + "\n",
        "target-abi-inventory.json": json.dumps(inventory, indent=2) + "\n",
    }


HEADER = r'''/* Generated from the selected module.json and package/core C schema. */
#ifndef __GENERATED_PRODUCT_SOURCE_EXTENSION_H
#define __GENERATED_PRODUCT_SOURCE_EXTENSION_H

#include <nuttx/typed/platform.h>
#include <generated/typed/typed_source_projection.h>

@PACKAGE_FORWARD@

struct os_typed_source_catalog_view;
struct os_compiled_interface_entry;
struct os_compiled_interface_template_index;

os_result os_typed_product_binding_get(uint32_t binding_id,
                                       os_platform_binding_entry *out);
os_result os_typed_product_catalog_for_binding(uint32_t binding_id,
    const struct os_typed_source_catalog_view **out);
os_result os_typed_product_parent_constraint_get(uint32_t binding_id,
    uint32_t *out_family, uint32_t *out_binding, uint32_t *out_role);
const struct os_compiled_interface_entry *
os_typed_product_interface_entries(uint32_t *count);
const struct os_compiled_interface_template_index *
os_typed_product_interface_template_indices(uint32_t *count);
@PACKAGE_GETTER@

#endif
'''

SOURCE = r'''/* Generated from the selected module.json and package/core C schema. */
#include <generated/typed/product_source_extension.h>
#include <@SCHEMA_HEADER@>
#include <drivers/typed/config/internal.h>
#include <drivers/typed/core/internal.h>
#include <nuttx/typed/device.h>
#include <stddef.h>
#include <string.h>

#define PACKAGE_BINDING_ID @BINDING@u
#define PACKAGE_FAMILY_ID @FAMILY@u
#define PACKAGE_ROLE @ROLE@u
#define PACKAGE_OPTION_KIND @OPTION_KIND@u
#define PACKAGE_SCHEMA_MAJOR @MAJOR@u
#define PACKAGE_SCHEMA_MINOR @MINOR@u
#define PACKAGE_ROOT_ID @ROOT_ID@u
#define PACKAGE_ROOT_NAMESPACE @ROOT_NAMESPACE@u
#define OS_PACKAGE_BINDING_NAMESPACE PACKAGE_BINDING_ID

_Static_assert(OS_PACKAGE_ROOT_RECORD_ID == PACKAGE_ROOT_ID,
               "module root differs from package schema");
_Static_assert(OS_PACKAGE_IMPORTED_ABI_RECORD_ID == UINT32_C(@IMPORTED_ABI_ID@),
               "imported core ABI record id changed");
@ABI_ASSERTS@

#define PACKAGE_COUNT_FIELD(...) + 1u
enum { PACKAGE_LOCAL_FIELDS = 0u OS_PACKAGE_OPTIONS_FIELDS(PACKAGE_COUNT_FIELD) };
#undef PACKAGE_COUNT_FIELD

#define PACKAGE_FIELD(id, member, kind, mode, property, zero, flags_value, \
                      nested_namespace, nested, nested_type, nested_kind) \
  { .field_id = id, \
    .runtime_offset = offsetof(OS_PACKAGE_OPTIONS_TYPE, member), \
    .runtime_width = sizeof(((OS_PACKAGE_OPTIONS_TYPE *)0)->member), \
    .canonical_offset = offsetof(OS_PACKAGE_OPTIONS_TYPE, member), \
    .canonical_width = sizeof(((OS_PACKAGE_OPTIONS_TYPE *)0)->member), \
    .value_kind = kind, .element_namespace_binding_id = nested_namespace, \
    .element_record_id = nested, \
    .element_size = (nested) == 0u ? 0u : sizeof(nested_type), \
    .element_alignment = (nested) == 0u ? 0u : _Alignof(nested_type), \
    .element_value_kind = nested_kind, \
    .dtb_mode = mode, .dtb_property = property, .must_zero = zero, \
    .flags = flags_value },

static const struct os_typed_source_field package_fields[] =
{
  OS_PACKAGE_OPTIONS_FIELDS(PACKAGE_FIELD)
@ABI_FIELDS@
};
#undef PACKAGE_FIELD

static const struct os_typed_source_record package_records[] =
{
  { PACKAGE_ROOT_NAMESPACE, PACKAGE_ROOT_ID,
    sizeof(OS_PACKAGE_OPTIONS_TYPE), _Alignof(OS_PACKAGE_OPTIONS_TYPE),
    sizeof(OS_PACKAGE_OPTIONS_TYPE), _Alignof(OS_PACKAGE_OPTIONS_TYPE),
    0u, PACKAGE_LOCAL_FIELDS, OS_TYPED_INPUT_ROOT },
  { PACKAGE_BINDING_ID, OS_PACKAGE_IMPORTED_ABI_RECORD_ID,
    sizeof(os_abi_header), _Alignof(os_abi_header),
    sizeof(os_abi_header), _Alignof(os_abi_header),
    PACKAGE_LOCAL_FIELDS, @ABI_FIELD_COUNT@u, OS_TYPED_INPUT_NESTED }
};

static const struct os_typed_source_root package_roots[] =
{
  { PACKAGE_ROOT_NAMESPACE, PACKAGE_ROOT_ID, PACKAGE_BINDING_ID, 0u,
    PACKAGE_OPTION_KIND, PACKAGE_SCHEMA_MAJOR, PACKAGE_SCHEMA_MINOR,
    sizeof(OS_PACKAGE_OPTIONS_TYPE), _Alignof(OS_PACKAGE_OPTIONS_TYPE),
    1u, 1u, 1u }
};

static const uint32_t package_record_count =
    sizeof(package_records) / sizeof(package_records[0]);
static const uint32_t package_field_count =
    sizeof(package_fields) / sizeof(package_fields[0]);
static const uint32_t package_root_count =
    sizeof(package_roots) / sizeof(package_roots[0]);

static os_result package_result(uint32_t code)
{
  os_result result = { code, OS_DOMAIN_PLATFORM, 0u, 0u };
  return result;
}

static os_result package_validate(uint32_t binding_id, os_typed_source_key key,
                                  const void *view, uint32_t view_bytes)
{
  if (binding_id != PACKAGE_BINDING_ID ||
      key.namespace_binding_id != PACKAGE_ROOT_NAMESPACE ||
      key.record_id != PACKAGE_ROOT_ID)
    {
      return package_result(OS_UNSUPPORTED);
    }
  return OS_PACKAGE_OPTIONS_VALIDATE(view, view_bytes,
                                     PACKAGE_SCHEMA_MAJOR,
                                     PACKAGE_SCHEMA_MINOR);
}

static os_result package_materialize(uint32_t binding_id,
    os_typed_source_key key, const void *canonical_block,
    uint32_t byte_length, os_typed_arena_alloc_fn alloc,
    void *alloc_context, const void **out_view, uint32_t *out_view_bytes)
{
  void *owned;
  os_result result;
  if (alloc == NULL || out_view == NULL || out_view_bytes == NULL)
    {
      return package_result(OS_INVALID_ARGUMENT);
    }
  result = package_validate(binding_id, key, canonical_block, byte_length);
  if (result.code != OS_OK)
    {
      return result;
    }
  result = alloc(alloc_context, sizeof(OS_PACKAGE_OPTIONS_TYPE),
                 _Alignof(OS_PACKAGE_OPTIONS_TYPE), &owned);
  if (result.code != OS_OK)
    {
      return result;
    }
  memcpy(owned, canonical_block, sizeof(OS_PACKAGE_OPTIONS_TYPE));
  *out_view = owned;
  *out_view_bytes = sizeof(OS_PACKAGE_OPTIONS_TYPE);
  return package_result(OS_OK);
}

static const struct os_typed_source_catalog_view package_view =
{
  package_records, &package_record_count,
  package_fields, &package_field_count,
  package_roots, &package_root_count,
  package_materialize, package_validate
};

os_result os_typed_product_catalog_for_binding(uint32_t binding_id,
    const struct os_typed_source_catalog_view **out)
{
  if (out == NULL)
    {
      return package_result(OS_INVALID_ARGUMENT);
    }
  if (binding_id != PACKAGE_BINDING_ID)
    {
      return package_result(OS_NOT_FOUND);
    }
  *out = &package_view;
  return package_result(OS_OK);
}

os_result os_typed_product_binding_get(uint32_t binding_id,
                                       os_platform_binding_entry *out)
{
  os_platform_binding_entry row;
  if (out == NULL || out->abi.abi_size < sizeof(*out) ||
      out->abi.abi_major != 1u)
    {
      return package_result(OS_INVALID_ARGUMENT);
    }
  if (binding_id != PACKAGE_BINDING_ID)
    {
      return package_result(OS_NOT_FOUND);
    }
  memset(&row, 0, sizeof(row));
  row.abi.abi_size = sizeof(row);
  row.abi.abi_major = 1u;
  row.binding_id = PACKAGE_BINDING_ID;
  row.family_id = PACKAGE_FAMILY_ID;
  row.binding_major = PACKAGE_SCHEMA_MAJOR;
  row.binding_minor = PACKAGE_SCHEMA_MINOR;
  row.record_size = sizeof(OS_PACKAGE_OPTIONS_TYPE);
  row.record_alignment = _Alignof(OS_PACKAGE_OPTIONS_TYPE);
  row.option_kind = PACKAGE_OPTION_KIND;
  row.projection_record_first = 0u;
  row.projection_record_count = sizeof(package_records) / sizeof(package_records[0]);
  row.projection_field_first = 0u;
  row.projection_field_count = sizeof(package_fields) / sizeof(package_fields[0]);
  row.flags = @BINDING_FLAGS@;
  *out = row;
  return package_result(OS_OK);
}

@PARENT_CONSTRAINT@

@INTERFACE_ROM@

os_result @GETTER@(os_descriptor_id descriptor,
                  OS_PACKAGE_OPTIONS_TYPE *out)
{
  struct os_typed_registration_info info;
  const void *view;
  uint32_t default_index;
  uint32_t view_bytes;
  os_typed_source_key key = { PACKAGE_ROOT_NAMESPACE, PACKAGE_ROOT_ID };
  os_result result;
  if (out == NULL)
    {
      return package_result(OS_INVALID_ARGUMENT);
    }
  result = os_typed_registry_registration_info(descriptor, &info);
  if (result.code != OS_OK)
    {
      return result;
    }
  if (info.binding_id != PACKAGE_BINDING_ID ||
      info.family_id != PACKAGE_FAMILY_ID || info.role != PACKAGE_ROLE ||
      info.snapshot == NULL)
    {
      return package_result(OS_TYPE_MISMATCH);
    }
  result = os_typed_config_snapshot_default_find(info.snapshot, info.device_id,
      PACKAGE_BINDING_ID, PACKAGE_ROLE, &default_index);
  if (result.code != OS_OK)
    {
      return result;
    }
  result = os_typed_config_snapshot_typed_get(info.snapshot, default_index,
      PACKAGE_BINDING_ID, key, &view, &view_bytes);
  if (result.code != OS_OK)
    {
      return result;
    }
  result = package_validate(PACKAGE_BINDING_ID, key, view, view_bytes);
  if (result.code == OS_OK)
    {
      memcpy(out, view, sizeof(*out));
    }
  return result;
}
'''

CORE_ONLY_SOURCE = r'''/* Generated from the selected core interface manifest. */
#include <generated/typed/product_source_extension.h>
#include <drivers/typed/core/internal.h>

static os_result product_result(uint32_t code)
{
  os_result result = { code, OS_DOMAIN_PLATFORM, 0u, 0u };
  return result;
}
os_result os_typed_product_binding_get(uint32_t binding_id,
                                       os_platform_binding_entry *out)
{
  (void)binding_id;
  return product_result(out == NULL ? OS_INVALID_ARGUMENT : OS_NOT_FOUND);
}
os_result os_typed_product_catalog_for_binding(uint32_t binding_id,
    const struct os_typed_source_catalog_view **out)
{
  (void)binding_id;
  return product_result(out == NULL ? OS_INVALID_ARGUMENT : OS_NOT_FOUND);
}
os_result os_typed_product_parent_constraint_get(uint32_t binding_id,
    uint32_t *out_family, uint32_t *out_binding, uint32_t *out_role)
{
  (void)binding_id;
  return product_result(out_family == NULL || out_binding == NULL ||
                        out_role == NULL ? OS_INVALID_ARGUMENT : OS_NOT_FOUND);
}
@INTERFACE_ROM@
'''

PARENT_CONSTRAINT = r'''os_result os_typed_product_parent_constraint_get(
    uint32_t binding_id, uint32_t *out_family, uint32_t *out_binding,
    uint32_t *out_role)
{
  if (out_family == NULL || out_binding == NULL || out_role == NULL)
    {
      return package_result(OS_INVALID_ARGUMENT);
    }
  if (binding_id != PACKAGE_BINDING_ID)
    {
      return package_result(OS_NOT_FOUND);
    }
  *out_family = @PARENT_FAMILY@u;
  *out_binding = @PARENT_BINDING@u;
  *out_role = @PARENT_ROLE@u;
  return package_result(OS_OK);
}'''

DRIVER_BINDINGS = r'''/* Derived from the selected module.json; native may include this. */
#ifndef __GENERATED_PRODUCT_DRIVER_BINDINGS_H
#define __GENERATED_PRODUCT_DRIVER_BINDINGS_H
#include <stdint.h>
@BINDING_DEFINE@
#endif
'''


def main():
    parser = argparse.ArgumentParser()
    selection = parser.add_mutually_exclusive_group()
    selection.add_argument("--metadata", type=pathlib.Path)
    selection.add_argument("--selected-manifest", type=pathlib.Path)
    parser.add_argument("--core-schema", type=pathlib.Path, required=True)
    parser.add_argument("--core-interfaces", type=pathlib.Path)
    parser.add_argument("--out-dir", type=pathlib.Path, required=True)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--prepare-package-host", action="store_true")
    args = parser.parse_args()
    require(not args.prepare_package_host or
            (args.metadata is not None and not args.check),
            "package preparation needs explicit metadata and writable output")
    core_schema = args.core_schema.resolve(strict=True)
    nuttx = core_schema.parents[3]
    core = json.loads(core_schema.read_text(encoding="utf-8"))
    core_interfaces = args.core_interfaces or (
        nuttx / "generated/typed/core_interface_templates.json")
    core_manifest = json.loads(core_interfaces.read_text(encoding="utf-8"))
    if args.selected_manifest is not None:
        selected = selected_pins(args.selected_manifest.resolve(strict=True))
    elif args.metadata is not None:
        metadata = args.metadata.resolve(strict=True)
        data = read_metadata(metadata)
        require(data["kind"] == "DRIVER", "explicit metadata is not DRIVER")
        selected = [(metadata, data)]
    else:
        selected = []
    drivers = [(path, data) for path, data in selected
               if data["kind"] == "DRIVER"]
    require(not any(data["bindings"] for _, data in selected
                    if data["kind"] in ("FS", "NET", "SERVICE")),
            "selected non-DRIVER external binding is unsupported")
    require(len(drivers) <= 1, "more than one external DRIVER package selected")
    package = None
    host_projection = {"formatVersion": 1, "selectedPackageCount": 0,
                       "packages": []}
    package_sources = {}
    values = {}
    if drivers:
        metadata, data = drivers[0]
        require(len(data["bindings"]) == 1,
                "selected DRIVER must have one supported binding")
        binding = data["bindings"][0]
        require(binding["adapterSignature"] == "EXTERNAL_PARENT_OPTIONS_V1" and
                binding["inputRoot"]["namespaceBindingId"] ==
                binding["bindingId"] and binding["inputRoot"]["recordId"] != 0,
                "selected DRIVER has no supported local P:1 root")
        schema_headers = list((metadata.parent / data["schemaDir"]).glob(
            "*_options.h"))
        require(len(schema_headers) == 1,
                "selected DRIVER schemaDir must contain one options header")
        schema_header = schema_headers[0]
        header_bytes = schema_header.read_bytes()
        header_text = header_bytes.decode("utf-8")
        require("OS_PACKAGE_OPTIONS_FIELDS(X)" in header_text,
                "package field macro missing")
        options_type = macro(header_text, "OS_PACKAGE_OPTIONS_TYPE")
        require(re.search(r"typedef\s+struct\s+" + re.escape(options_type) +
                          r"\s*\{", header_text) is not None,
                "options type must be named for generated forward declaration")
        validator = macro(header_text, "OS_PACKAGE_OPTIONS_VALIDATE")
        declarations = package_calls(header_text,
                                     "OS_PACKAGE_OPTIONS_FIELDS", 11)
        imported_count = 0
        for arguments in declarations:
            namespace, record_id, element_type, element_kind = arguments[7:11]
            if record_id == "0u":
                require(namespace == "0u",
                        "nonzero namespace without nested record")
            else:
                require(namespace == "OS_PACKAGE_BINDING_NAMESPACE" and
                        record_id == "OS_PACKAGE_IMPORTED_ABI_RECORD_ID" and
                        element_type == "os_abi_header" and
                        element_kind == "OS_TYPED_VALUE_RECORD",
                        "non-ABI nested record is not supported by this producer")
                imported_count += 1
        require(imported_count == 1,
                "package must import one core ABI record")
        interface_symbol = macro(header_text, "OS_PACKAGE_INTERFACE_ID")
        module_symbol = macro(header_text, "OS_PACKAGE_MODULE_ID")
        getter_prefix = binding["adapterSymbol"].removesuffix(
            "_register_instance")
        require(getter_prefix != binding["adapterSymbol"],
                "adapter symbol must end in _register_instance")
        getter = "os_typed_" + getter_prefix + "_options_get"
        module_id = define_number(
            (nuttx / "include/nuttx/typed/diagnostics.h").read_text(
                encoding="utf-8"), module_symbol)
        parent_id = parent_binding(core, binding,
            (nuttx / "include/nuttx/typed/device.h").read_text(
                encoding="utf-8"))
        require(parent_id is not None, "external parent binding missing")
        literal = interface_literal(
            (nuttx / "include/nuttx/typed/types.h").read_text(
                encoding="utf-8"), interface_symbol)
        entry = {
            "interfaceIdHex": literal.hex(),
            "interfaceMajor": int(macro(header_text,
                                        "OS_PACKAGE_INTERFACE_MAJOR").rstrip("u")),
            "interfaceMinor": int(macro(header_text,
                                        "OS_PACKAGE_INTERFACE_MINOR").rstrip("u")),
            "familyId": binding["familyId"],
            "bindingId": binding["bindingId"],
            "bindingRole": binding["bindingRole"],
            "profileBindingId": binding["bindingId"],
            "profileRole": binding["bindingRole"],
            "profileNamespaceBindingId":
                binding["inputRoot"]["namespaceBindingId"],
            "profileRecordId": binding["inputRoot"]["recordId"],
            "adapterModuleId": module_id,
            "adapterBindingId": binding["bindingId"],
            "profileValidatorSymbol": validator,
            "bindingFlags": 1 if binding.get("executionRoute") ==
                "FORWARDED" else 0,
        }
        package = {
            "entry": entry,
            "index": {"moduleId": module_id,
                      "primaryBindingId": binding["bindingId"],
                      "primaryFamilyId": binding["familyId"],
                      "primaryRole": binding["bindingRole"],
                      "first": 0, "count": 1},
        }
        fields = imported_abi(core_schema)
        abi_asserts = "\n".join(
            f'_Static_assert(offsetof(os_abi_header, {f["name"]}) == '
            f'{f["offset"]}u, "imported ABI field {f["name"]}");'
            for f in fields)
        abi_fields = "\n".join(
            '  { .field_id = ' + str(f["id"]) + 'u, '
            '.runtime_offset = offsetof(os_abi_header, ' + f["name"] + '), '
            '.runtime_width = sizeof(((os_abi_header *)0)->' + f["name"] + '), '
            '.canonical_offset = offsetof(os_abi_header, ' + f["name"] + '), '
            '.canonical_width = sizeof(((os_abi_header *)0)->' + f["name"] + '), '
            '.value_kind = OS_TYPED_VALUE_UNSIGNED, '
            '.dtb_mode = OS_TYPED_DTB_DERIVED, '
            '.flags = OS_TYPED_FIELD_OPTIONAL | '
            'OS_TYPED_FIELD_INPUT_DEFAULT },'
            for f in fields)
        values = {
            "SCHEMA_HEADER": schema_header.name,
            "OPTIONS_TYPE": options_type,
            "GETTER": getter,
            "BINDING": binding["bindingId"],
            "FAMILY": binding["familyId"],
            "ROLE": binding["bindingRole"],
            "OPTION_KIND": binding["optionKind"],
            "MAJOR": binding["schemaMajor"],
            "MINOR": binding["schemaMinor"],
            "ROOT_ID": binding["inputRoot"]["recordId"],
            "ROOT_NAMESPACE": binding["inputRoot"]["namespaceBindingId"],
            "IMPORTED_ABI_ID": f"0x{(1 << 31) | 5:08x}",
            "ABI_FIELD_COUNT": len(fields),
            "ABI_ASSERTS": abi_asserts,
            "ABI_FIELDS": abi_fields,
            "PARENT_FAMILY": binding["parentFamilyId"],
            "PARENT_BINDING": parent_id,
            "PARENT_ROLE": binding["parentBindingRole"],
            "BINDING_FLAGS": ("OS_PLATFORM_BINDING_FLAG_FORWARDED"
                              if binding.get("executionRoute") == "FORWARDED"
                              else "0u"),
        }
        host_package, host_names = selected_host_projection(
            metadata, data, binding, header_text, options_type,
            schema_header, core, core_schema, parent_id, module_id,
            hashlib.sha256(header_bytes).hexdigest())
        host_projection["selectedPackageCount"] = 1
        host_projection["packages"] = [host_package]
        host_directory = metadata.parent / pathlib.Path(data["hostProject"]).parent
        host_source = (host_directory /
            f"Generated{host_names['prefix']}Options.g.cs")
        package_sources[host_source] = generated_host_dto(host_package, host_names)
        package_sources.update({metadata.parent / data["schemaDir"] / name: content
            for name, content in empty_package_manifests(data).items()})
    manifest = merged_interfaces(core_manifest, package)
    if package is not None:
        parent_template = [index for index in manifest["indices"]
            if index["primaryFamilyId"] == values["PARENT_FAMILY"] and
               index["primaryBindingId"] == values["PARENT_BINDING"] and
               index["primaryRole"] == values["PARENT_ROLE"]]
        require(len(parent_template) == 1,
                "selected parent role has no unique compiled template")
    values["INTERFACE_ROM"] = rom_source(manifest)
    values["PACKAGE_FORWARD"] = (
        f"struct {values['OPTIONS_TYPE']};"
        if package is not None else "")
    values["PACKAGE_GETTER"] = (
        f"os_result {values['GETTER']}(os_descriptor_id descriptor, "
        f"struct {values['OPTIONS_TYPE']} *out);"
        if package is not None else "")
    parent_source = PARENT_CONSTRAINT if package else ""
    for key, value in values.items():
        parent_source = parent_source.replace("@" + key + "@", str(value))
    values["PARENT_CONSTRAINT"] = parent_source
    name = getter_prefix.upper() if package else ""
    binding_define = (f"#define OS_PRODUCT_{name}_BINDING_ID "
                      f"UINT32_C(0x{binding['bindingId']:08x})"
                      if package else "")
    output = args.out_dir.resolve()
    rendered = {}
    for name, template in (("product_source_extension.h", HEADER),
                           ("product_source_extension.c",
                            SOURCE if package else CORE_ONLY_SOURCE),
                           ("product_driver_bindings.h", DRIVER_BINDINGS)):
        template = template.replace("@BINDING_DEFINE@", binding_define)
        for key, value in values.items():
            template = template.replace("@" + key + "@", str(value))
        require(re.search(r"@[A-Z_]+@", template) is None,
                "unresolved generated source placeholder")
        rendered[name] = template
    rendered["product_interface_templates.json"] = json.dumps(
        manifest, indent=2) + "\n"
    rendered["product_host_projection.json"] = json.dumps(
        host_projection, indent=2) + "\n"
    if package_sources:
        if args.prepare_package_host:
            for path, content in package_sources.items():
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(content, encoding="utf-8", newline="\n")
        else:
            for path, content in package_sources.items():
                require(path.read_text(encoding="utf-8") == content,
                        "pre-generated package source differs: " + str(path))
    if args.check:
        for name, content in rendered.items():
            require((output / name).read_text(encoding="utf-8") == content,
                    "generated output differs: " + name)
    else:
        output.mkdir(parents=True, exist_ok=True)
        for name, content in rendered.items():
            (output / name).write_text(content, encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
