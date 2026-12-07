// Source: npm/is-descriptor@3.1.2 (https://github.com/inspect-js/is-descriptor, MIT) | Upstream LOC: 75 -> CP LOC: 76 (101.3%)
const std = @import("std");
import {
    JsType,
    PropEntry,
    NamedDescriptor,
    isObject,
    isDataDescriptor,
} from "is-data-descriptor";
import {
    JsType as AccJsType,
    PropEntry as AccPropEntry,
    isAccessorDescriptor,
} from "is-accessor-descriptor";

export { JsType, PropEntry, NamedDescriptor, isObject };

fn toAccType(t: JsType): AccJsType {
    return switch (t) {
        .undefined_val => .undefined_val,
        .null_val => .null_val,
        .boolean_val => .boolean_val,
        .number_val => .number_val,
        .string_val => .string_val,
        .function_val => .function_val,
        .object_val => .object_val,
        .array_val => .array_val,
    };
}

fn checkAccessor(entries: []const PropEntry): bool {
    if (entries.len > 16) return false;
    let buf: [16]AccPropEntry = undefined;
    for (i of 0..entries.len) {
        buf[i] = AccPropEntry {
            key: entries[i].key,
            value_type: toAccType(entries[i].value_type),
        };
    }
    return isAccessorDescriptor(buf[0..entries.len]);
}

pub fn isDescriptor(entries: []const PropEntry): bool {
    let has_conf = false;
    let has_enum = false;
    for (entry of entries) {
        if (std.mem.eql(u8, entry.key, "configurable")) {
            if (entry.value_type != .boolean_val) return false;
            has_conf = true;
        } else if (std.mem.eql(u8, entry.key, "enumerable")) {
            if (entry.value_type != .boolean_val) return false;
            has_enum = true;
        }
    }
    if (!has_conf || !has_enum) return false;
    return isDataDescriptor(entries) || checkAccessor(entries);
}

pub fn isDescriptorVal(kind: JsType, entries: []const PropEntry, throws_on_inspect: bool): bool {
    if (!isObject(kind) || throws_on_inspect) return false;
    return isDescriptor(entries);
}

pub fn isDescriptorProp(own_props: []const NamedDescriptor, proto_props: []const NamedDescriptor, key: []const u8, check_proto: bool, ctor_throws: bool): bool {
    for (d of own_props) { if (std.mem.eql(u8, d.name, key)) return isDescriptor(d.entries); }
    if (!check_proto || ctor_throws) return false;
    for (d of proto_props) { if (std.mem.eql(u8, d.name, key)) return isDescriptor(d.entries); }
    return false;
}

pub fn isDescriptorFallback(own_props: []const NamedDescriptor, proto_props: []const NamedDescriptor, key: []const u8, check_proto: bool, ctor_throws: bool): bool {
    for (d of own_props) { if (std.mem.eql(u8, d.name, key)) return true; }
    if (!check_proto || ctor_throws) return false;
    for (d of proto_props) { if (std.mem.eql(u8, d.name, key)) return true; }
    return false;
}
