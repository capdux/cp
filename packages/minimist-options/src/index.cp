// Source: npm/minimist-options@4.1.0 (https://github.com/vadimdemedes/minimist-options, MIT) | Upstream LOC: 117 -> CP LOC: 136 (116.2%)
const std = @import("std");
import { strEq } from "cap:ascii";

pub const OptionsError = error { InvalidOptionType, DefaultTypeMismatch, OutOfMemory };

pub const PRIMITIVE_TYPES: [3]string = ["string", "boolean", "number"];
pub const ARRAY_TYPES: [3]string = ["string-array", "boolean-array", "number-array"];
pub const AVAILABLE_TYPES: [7]string = ["string", "boolean", "number", "array", "string-array", "boolean-array", "number-array"];

pub enum DefaultKind { str, boolean, num, str_array, bool_array, num_array, empty_array }

pub struct DefaultValue {
    pub kind: DefaultKind,
    pub str_val: string = "",
    pub bool_val: bool = false,
    pub num_val: f64 = 0.0,
    pub str_list: []const string = [],
    pub bool_list: []const bool = [],
    pub num_list: []const f64 = [],

    pub static fn fromStr(v: string): DefaultValue { return DefaultValue { kind: DefaultKind.str, str_val: v }; }
    pub static fn fromBool(v: bool): DefaultValue { return DefaultValue { kind: DefaultKind.boolean, bool_val: v }; }
    pub static fn fromNum(v: f64): DefaultValue { return DefaultValue { kind: DefaultKind.num, num_val: v }; }
    pub static fn fromStrArray(v: []const string): DefaultValue { return DefaultValue { kind: if (v.len == 0) DefaultKind.empty_array else DefaultKind.str_array, str_list: v }; }
    pub static fn fromBoolArray(v: []const bool): DefaultValue { return DefaultValue { kind: if (v.len == 0) DefaultKind.empty_array else DefaultKind.bool_array, bool_list: v }; }
    pub static fn fromNumArray(v: []const f64): DefaultValue { return DefaultValue { kind: if (v.len == 0) DefaultKind.empty_array else DefaultKind.num_array, num_list: v }; }
    pub static fn emptyArray(): DefaultValue { return DefaultValue { kind: DefaultKind.empty_array }; }
}

pub struct OptionSpec {
    pub key: string,
    pub type_name: string? = null,
    pub default_val: DefaultValue? = null,
    pub aliases: []const string = [],
}

pub struct BuildOptionsInput {
    pub options: []const OptionSpec = [],
    pub stop_early: bool = false,
    pub double_dash: bool = false,
    pub has_unknown: bool = false,
}

pub struct ArrayOption { pub key: string, pub element_type: string? = null }
pub struct DefaultEntry { pub key: string, pub value: DefaultValue }
pub struct AliasEntry { pub alias: string, pub target: string }

pub struct MinimistOptions {
    pub strings: std.ArrayListUnmanaged(string),
    pub booleans: std.ArrayListUnmanaged(string),
    pub numbers: std.ArrayListUnmanaged(string),
    pub arrays: std.ArrayListUnmanaged(ArrayOption),
    pub defaults: std.ArrayListUnmanaged(DefaultEntry),
    pub aliases: std.ArrayListUnmanaged(AliasEntry),
    pub stop_early: bool,
    pub double_dash: bool,
    pub has_unknown: bool,

    pub static fn empty(): MinimistOptions {
        return MinimistOptions {
            strings: .empty, booleans: .empty, numbers: .empty,
            arrays: .empty, defaults: .empty, aliases: .empty,
            stop_early: false, double_dash: false, has_unknown: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.strings.deinit(alloc); _.booleans.deinit(alloc); _.numbers.deinit(alloc);
        _.arrays.deinit(alloc); _.defaults.deinit(alloc); _.aliases.deinit(alloc);
    }
}

pub fn isAvailableType(t: string): bool {
    for (i of 0..AVAILABLE_TYPES.len) { if (strEq(t, AVAILABLE_TYPES[i])) return true; }
    return false;
}

pub fn isArrayType(t: string): bool {
    for (i of 0..ARRAY_TYPES.len) { if (strEq(t, ARRAY_TYPES[i])) return true; }
    return false;
}

pub fn resolveDefaultType(v: DefaultValue): string {
    if (v.kind == DefaultKind.str) return "string";
    if (v.kind == DefaultKind.boolean) return "boolean";
    if (v.kind == DefaultKind.num) return "number";
    if (v.kind == DefaultKind.str_array) return "string-array";
    if (v.kind == DefaultKind.bool_array) return "boolean-array";
    if (v.kind == DefaultKind.num_array) return "number-array";
    return "array";
}

pub fn normalizeExpectedType(type_name: string, default_val: DefaultValue): string {
    const inferred = if (strEq(type_name, "array")) "string-array" else type_name;
    if (isArrayType(inferred) && default_val.kind == DefaultKind.empty_array) return "array";
    return inferred;
}

pub fn buildOptions(alloc: std.mem.Allocator, input: BuildOptionsInput): !MinimistOptions {
    let res = MinimistOptions.empty();
    errdefer res.deinit(alloc);
    res.stop_early = input.stop_early;
    res.double_dash = input.double_dash;
    res.has_unknown = input.has_unknown;

    for (i of 0..input.options.len) {
        const spec = input.options[i];
        const key = if (strEq(spec.key, "arguments")) "_" else spec.key;

        if (t := spec.type_name) {
            if (!isAvailableType(t)) return OptionsError.InvalidOptionType;
            if (strEq(t, "string")) { try res.strings.append(alloc, key); }
            else if (strEq(t, "boolean")) { try res.booleans.append(alloc, key); }
            else if (strEq(t, "number")) { try res.numbers.append(alloc, key); }
            else if (strEq(t, "array")) { try res.arrays.append(alloc, ArrayOption { key: key, element_type: null }); }
            else if (strEq(t, "string-array")) { try res.arrays.append(alloc, ArrayOption { key: key, element_type: "string" }); }
            else if (strEq(t, "boolean-array")) { try res.arrays.append(alloc, ArrayOption { key: key, element_type: "boolean" }); }
            else if (strEq(t, "number-array")) { try res.arrays.append(alloc, ArrayOption { key: key, element_type: "number" }); }
        }

        if (dv := spec.default_val) {
            const def_type = resolveDefaultType(dv);
            if (t := spec.type_name) {
                const expected = normalizeExpectedType(t, dv);
                if (!strEq(expected, def_type)) return OptionsError.DefaultTypeMismatch;
            }
            try res.defaults.append(alloc, DefaultEntry { key: key, value: dv });
        }

        for (ai of 0..spec.aliases.len) {
            try res.aliases.append(alloc, AliasEntry { alias: spec.aliases[ai], target: key });
        }
    }
    return res;
}
