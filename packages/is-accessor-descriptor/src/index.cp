// Source: npm/is-accessor-descriptor@3.0.6 (https://github.com/inspect-js/is-accessor-descriptor, MIT) | Upstream LOC: 53 -> CP LOC: 56 (105.7%)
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

pub fn isAccessorDescriptor(entries: []const PropEntry): bool {
    let has_get = false;
    let has_set = false;
    let has_enum = false;
    let has_conf = false;
    for (entry of entries) {
        if (std.mem.eql(u8, entry.key, "get")) {
            has_get = true;
            if (entry.value_type != .undefined_val && entry.value_type != .function_val) return false;
        } else if (std.mem.eql(u8, entry.key, "set")) {
            has_set = true;
            if (entry.value_type != .undefined_val && entry.value_type != .function_val) return false;
        } else if (std.mem.eql(u8, entry.key, "enumerable")) {
            has_enum = true;
            if (entry.value_type != .boolean_val) return false;
        } else if (std.mem.eql(u8, entry.key, "configurable")) {
            has_conf = true;
            if (entry.value_type != .boolean_val) return false;
        } else {
            return false;
        }
    }
    return (has_get || has_set) && (has_enum || has_conf);
}

pub fn isAccessorDescriptorVal(kind: JsType, entries: []const PropEntry): bool {
    return isObject(kind) && isAccessorDescriptor(entries);
}

pub fn isAccessorDescriptorProp(own_props: []const NamedDescriptor, proto_props: []const NamedDescriptor, key: []const u8, check_proto: bool): bool {
    for (d of own_props) { if (std.mem.eql(u8, d.name, key)) return isAccessorDescriptor(d.entries); }
    if (check_proto) {
        for (d of proto_props) { if (std.mem.eql(u8, d.name, key)) return isAccessorDescriptor(d.entries); }
    }
    return false;
}
