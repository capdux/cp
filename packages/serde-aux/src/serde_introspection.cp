// packages/serde-aux/src/serde_introspection.cp — Compile-time struct/enum field introspection & default record construction
const std = @import("std");
import { bytesEq } from "cap:bin";
import { eqIgnoreCase } from "cap:ascii";

/// Returns the static list of field names (for structs) or variant names (for enums).
/// Matches `serde_aux::serde_introspection::serde_introspect`.
pub fn serdeIntrospect(comptime T: type): []const []const u8 {
    const ti = @typeInfo(T);
    switch (ti) {
        .@"struct", .@"enum" => {
            return std.meta.fieldNames(T);
        },
        else => {
            return [];
        },
    }
}

/// Returns the number of fields in struct `T` or variants in enum `T`.
pub fn serdeFieldCount(comptime T: type): usize {
    return serdeIntrospect(T).len;
}

/// Checks whether struct/enum `T` has a field/variant with exact name `name`.
pub fn serdeHasField(comptime T: type, name: []const u8): bool {
    const names = serdeIntrospect(T);
    let i: usize = 0;
    while (i < names.len) {
        if (bytesEq(names[i], name)) return true;
        i += 1;
    }
    return false;
}

/// Checks whether struct/enum `T` has a field/variant matching `name` case-insensitively.
pub fn serdeHasFieldIgnoreCase(comptime T: type, name: []const u8): bool {
    const names = serdeIntrospect(T);
    let i: usize = 0;
    while (i < names.len) {
        if (eqIgnoreCase(names[i], name)) return true;
        i += 1;
    }
    return false;
}

/// Returns the 0-based index of field/variant `name` in `T`, or `null` if not found.
pub fn serdeFieldIndex(comptime T: type, name: []const u8): usize? {
    const names = serdeIntrospect(T);
    let i: usize = 0;
    while (i < names.len) {
        if (bytesEq(names[i], name)) return i;
        i += 1;
    }
    return null;
}

/// Constructs a default instance of struct `T` using each field's declared default value,
/// or zero-initialization when no default value is specified.
/// Matches `serde_aux::serde_introspection::get_default_serde_record`.
pub fn getDefaultSerdeRecord(comptime T: type): T {
    const ti = @typeInfo(T);
    if (ti != .@"struct") {
        return std.mem.zeroes(T);
    }
    let out: T = undefined;
    const st = ti.@"struct";
    inline for (fi of 0..st.field_names.len) {
        const fname = st.field_names[fi];
        const FType = st.field_types[fi];
        if (def_ptr := st.field_attrs[fi].default_value_ptr) {
            unsafe {
                const typed_ptr: *const FType = @ptrCast(@alignCast(def_ptr));
                @field(out, fname) = typed_ptr.*;
            }
        } else if (@typeInfo(FType) == .optional) {
            @field(out, fname) = null;
        } else if (FType == []const u8) {
            @field(out, fname) = "";
        } else if (@typeInfo(FType) == .pointer && @typeInfo(FType).pointer.size == .slice) {
            @field(out, fname) = &.{};
        } else if (@typeInfo(FType) == .@"struct") {
            @field(out, fname) = getDefaultSerdeRecord(FType);
        } else {
            @field(out, fname) = std.mem.zeroes(FType);
        }
    }
    return out;
}
