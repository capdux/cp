// packages/serde-aux/src/container_attributes.cp — Container-level deserialization helpers
const std = @import("std");
import { JSON, JsonValue } from "cap:json";
import { eqIgnoreCase } from "cap:ascii";
import { SerdeAuxError, AuxResult } from "./error.cp";
import { deserializeJsonPrimitive, convertF64ToNumber } from "./field_attributes.cp";

/// Look up a field in a JSON object without case sensitivity.
pub fn getFieldCaseInsensitive(obj: JsonValue, field_name: []const u8): JsonValue? {
    if (!obj.isObject()) return null;
    const fields = obj.asObject() ?? [];
    let i: usize = 0;
    while (i < fields.len) {
        if (eqIgnoreCase(fields[i].key, field_name)) {
            return fields[i].value;
        }
        i += 1;
    }
    return null;
}

/// Count how many keys in a JSON object match `field_name` case-insensitively.
pub fn countFieldCaseInsensitive(obj: JsonValue, field_name: []const u8): usize {
    if (!obj.isObject()) return 0;
    const fields = obj.asObject() ?? [];
    let count: usize = 0;
    let i: usize = 0;
    while (i < fields.len) {
        if (eqIgnoreCase(fields[i].key, field_name)) {
            count += 1;
        }
        i += 1;
    }
    return count;
}

/// Check whether a JSON object contains a key matching `field_name` case-insensitively.
pub fn hasFieldCaseInsensitive(obj: JsonValue, field_name: []const u8): bool {
    return getFieldCaseInsensitive(obj, field_name) != null;
}

/// Deserializes a struct `T` from a `JsonValue` object without checking field-name case sensitivity.
/// Matches `serde_aux::container_attributes::deserialize_struct_case_insensitive`.
/// Supports primitive fields (ints, floats, bool, `[]const u8`), optional fields, and default field values.
pub fn deserializeStructCaseInsensitive(comptime T: type, obj: JsonValue): AuxResult(T) {
    if (!obj.isObject()) {
        return AuxResult(T).errVal(SerdeAuxError.invalidType("expected JSON object for struct"));
    }
    const ti = @typeInfo(T);
    if (ti != .@"struct") {
        return AuxResult(T).errVal(SerdeAuxError.invalidType("target type must be a struct"));
    }
    let out: T = undefined;
    const st = ti.@"struct";
    inline for (fi of 0..st.field_names.len) {
        const fname = st.field_names[fi];
        const FType = st.field_types[fi];
        const hit = getFieldCaseInsensitive(obj, fname);
        if (val := hit) {
            const fti = @typeInfo(FType);
            if (fti == .optional) {
                if (val.isNull()) {
                    @field(out, fname) = null;
                } else {
                    const Child = fti.optional.child;
                    const res = deserializeJsonPrimitive(Child, val);
                    if (res.isErr()) return AuxResult(T).errVal(res.err);
                    @field(out, fname) = res.value;
                }
            } else {
                const res = deserializeJsonPrimitive(FType, val);
                if (res.isErr()) return AuxResult(T).errVal(res.err);
                @field(out, fname) = res.value;
            }
        } else {
            if (def_ptr := st.field_attrs[fi].default_value_ptr) {
                unsafe {
                    const typed_ptr: *const FType = @ptrCast(@alignCast(def_ptr));
                    @field(out, fname) = typed_ptr.*;
                }
            } else if (@typeInfo(FType) == .optional) {
                @field(out, fname) = null;
            } else {
                return AuxResult(T).errVal(SerdeAuxError.missingField(fname));
            }
        }
    }
    return AuxResult(T).okVal(out);
}

/// Convenience wrapper parsing JSON via `cap:json` and deserializing `T` case-insensitively.
pub fn deserializeStructCaseInsensitiveFromJson(
    comptime T: type,
    allocator: std.mem.Allocator,
    json_src: []const u8,
): AuxResult(T) {
    const val = JSON.parse(allocator, json_src) catch {
        return AuxResult(T).errVal(SerdeAuxError.parseJsonFailed("invalid JSON input"));
    };
    return deserializeStructCaseInsensitive(T, val);
}

/// Deserialize a Zig/CP enum `E` (including enums with negative integer tag values) from an `i64`.
/// Matches `serde_aux::enum_number_declare!`.
pub fn enumFromI64(comptime E: type, raw: i64): AuxResult(E) {
    const ti = @typeInfo(E);
    if (ti != .@"enum") {
        return AuxResult(E).errVal(SerdeAuxError.invalidType("target type must be an enum"));
    }
    const en = ti.@"enum";
    inline for (ei of 0..en.field_names.len) {
        if (@as(i64, @intCast(en.field_values[ei])) == raw) {
            return AuxResult(E).okVal(@enumFromInt(en.field_values[ei]));
        }
    }
    return AuxResult(E).errVal(SerdeAuxError.invalidEnumValue("unknown enum discriminant value"));
}

/// Deserialize an enum `E` (supporting negative tag values) from a `JsonValue` number.
pub fn deserializeEnumFromNumber(comptime E: type, val: JsonValue): AuxResult(E) {
    if (!val.isNumber()) {
        return AuxResult(E).errVal(SerdeAuxError.invalidType("expected integer for enum"));
    }
    const num_res = convertF64ToNumber(i64, val.asNumber() ?? 0.0);
    if (num_res.isErr()) {
        return AuxResult(E).errVal(num_res.err);
    }
    return enumFromI64(E, num_res.value);
}

/// Deserialize an enum `E` from either a numeric `JsonValue` or a case-insensitive variant name string.
pub fn deserializeEnumFromNumberOrName(comptime E: type, val: JsonValue): AuxResult(E) {
    if (val.isNumber()) {
        return deserializeEnumFromNumber(E, val);
    }
    if (val.isString()) {
        const s = val.asString() ?? "";
        const ti = @typeInfo(E);
        if (ti != .@"enum") {
            return AuxResult(E).errVal(SerdeAuxError.invalidType("target type must be an enum"));
        }
        const en = ti.@"enum";
        inline for (ei of 0..en.field_names.len) {
            if (eqIgnoreCase(en.field_names[ei], s)) {
                return AuxResult(E).okVal(@enumFromInt(en.field_values[ei]));
            }
        }
        return AuxResult(E).errVal(SerdeAuxError.invalidEnumValue("unknown enum variant name"));
    }
    return AuxResult(E).errVal(SerdeAuxError.invalidType("expected number or string for enum"));
}

/// Serialize an enum `E` to its signed `i64` discriminant value.
pub fn serializeEnumToNumber(comptime E: type, v: E): i64 {
    return @as(i64, @intCast(@intFromEnum(v)));
}

/// Deserialize an enum `E` directly from a JSON string slice via `cap:json`.
pub fn deserializeEnumFromJson(
    comptime E: type,
    allocator: std.mem.Allocator,
    json_src: []const u8,
): AuxResult(E) {
    const val = JSON.parse(allocator, json_src) catch {
        return AuxResult(E).errVal(SerdeAuxError.parseJsonFailed("invalid JSON input"));
    };
    return deserializeEnumFromNumber(E, val);
}
