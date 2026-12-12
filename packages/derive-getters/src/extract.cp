// Struct extraction and raw Rust `struct` declaration parsing helpers mirroring `derive_getters::extract`.

const std = @import("std");
import { DeriveGettersError, StructIs } from "./faultmsg.cp";
import { DataKind, DeriveInput, FieldInput } from "./getters.cp";

/// Validate that `input` represents a struct (named or unnamed) and return its `DataKind`,
/// returning the appropriate `DeriveGettersError` for enums, unions, or unit structs.
pub fn validateNamedStruct(input: DeriveInput): !DataKind {
    return switch (input.data_kind) {
        .NamedStruct => .NamedStruct,
        .UnnamedStruct => DeriveGettersError.NotNamedStructUnnamed,
        .UnitStruct => DeriveGettersError.NotNamedStructUnit,
        .Enum => DeriveGettersError.NotNamedStructEnum,
        .Union => DeriveGettersError.NotNamedStructUnion,
    };
}

/// Validate that `input` can derive `Dissolve` (named or unnamed tuple struct, not unit/enum/union).
pub fn validateDissolveStruct(input: DeriveInput): !DataKind {
    return switch (input.data_kind) {
        .NamedStruct => .NamedStruct,
        .UnnamedStruct => .UnnamedStruct,
        .UnitStruct => DeriveGettersError.UnitStruct,
        .Enum => DeriveGettersError.NotNamedStructEnum,
        .Union => DeriveGettersError.NotNamedStructUnion,
    };
}

/// Check whether a raw attribute string is an inner attribute (`#![...]`), which is rejected.
pub fn isInnerAttribute(raw_attr: []const u8): bool {
    const t = std.mem.trim(u8, raw_attr, " \t\r\n");
    return std.mem.startsWith(u8, t, "#![");
}

/// Strip outer `#[...]` wrapper if present, returning the inner attribute body.
pub fn stripOuterAttrBrackets(raw_attr: []const u8): ![]const u8 {
    const t = std.mem.trim(u8, raw_attr, " \t\r\n");
    if (t.len == 0) return DeriveGettersError.EmptyAttribute;
    if (std.mem.startsWith(u8, t, "#![")) return DeriveGettersError.InnerAttribute;
    if (std.mem.startsWith(u8, t, "#[") and t[t.len - 1] == ']') {
        const inner = std.mem.trim(u8, t[2 .. t.len - 1], " \t\r\n");
        if (inner.len == 0) return DeriveGettersError.EmptyAttribute;
        return inner;
    }
    return t;
}

/// Return true if `ident` is a valid Rust identifier (ASCII letters, digits, `_`, not starting with digit).
pub fn isValidRustIdent(ident: []const u8): bool {
    if (ident.len == 0) return false;
    const first = ident[0];
    if (!((first >= 'a' and first <= 'z') or (first >= 'A' and first <= 'Z') or first == '_')) {
        return false;
    }
    let i: usize = 1;
    while (i < ident.len) {
        const c = ident[i];
        const ok = (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9') or c == '_';
        if (!ok) return false;
        i += 1;
    }
    return true;
}

/// Describe the non-named-struct kind for diagnostic reporting.
pub fn structIsForDataKind(kind: DataKind): StructIs? {
    return switch (kind) {
        .NamedStruct => null,
        .UnnamedStruct => .Unnamed,
        .UnitStruct => .Unit,
        .Enum => .Enum,
        .Union => .Union,
    };
}

/// Collect all field names of a named struct into an owned slice.
pub fn collectFieldNames(allocator: std.mem.Allocator, fields: []const FieldInput): ![][]const u8 {
    let out: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < fields.len) {
        const name = fields[i].name orelse return DeriveGettersError.UnnamedField;
        try out.append(allocator, name);
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}
