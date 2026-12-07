// Source: npm/is-data-descriptor@2.1.3 (https://github.com/inspect-js/is-data-descriptor, MIT) | Upstream LOC: 41 -> CP LOC: 42 (102.4%)
const std = @import("std");

pub enum JsType {
    undefined_val, null_val, boolean_val, number_val,
    string_val, function_val, object_val, array_val,
}

pub struct PropEntry {
    pub key: []const u8,
    pub value_type: JsType,
}

pub struct NamedDescriptor {
    pub name: []const u8,
    pub entries: []const PropEntry,
}

pub fn isObject(kind: JsType): bool { return kind == .object_val; }

pub fn isDataDescriptor(entries: []const PropEntry): bool {
    let has_value = false;
    for (entry of entries) {
        if (std.mem.eql(u8, entry.key, "value")) {
            has_value = true;
        } else if (std.mem.eql(u8, entry.key, "configurable") || std.mem.eql(u8, entry.key, "enumerable") || std.mem.eql(u8, entry.key, "writable")) {
            if (entry.value_type != .boolean_val) return false;
        } else {
            return false;
        }
    }
    return has_value;
}

pub fn isDataDescriptorVal(kind: JsType, entries: []const PropEntry): bool {
    return isObject(kind) && isDataDescriptor(entries);
}

pub fn isDataDescriptorProp(own_props: []const NamedDescriptor, key: []const u8): bool {
    for (d of own_props) { if (std.mem.eql(u8, d.name, key)) return isDataDescriptor(d.entries); }
    return false;
}
