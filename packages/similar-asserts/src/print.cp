// Object printing utilities for `similar-asserts`.
// Ported 1:1 from Rust `similar-asserts` 2.0.0 (`src/print.rs`).

const std = @import("std");
import { formatSerdeDebug } from "./serde_impl.cp";

/// Defines how an object is printed for diffing.
pub enum PrintMode {
    /// Regular compact print mode.
    Default,
    /// Expanded multi-line pretty print mode (returns `null` for plain strings).
    Expanded,
}

/// Returns `true` if `T` is a UTF-8 string slice or string literal pointer (`[]const u8`, `[]u8`, `*const [N]u8`).
pub fn isStringType(comptime T: type): bool {
    const info = @typeInfo(T);
    switch (info) {
        .pointer => |ptr| {
            if (ptr.size == .slice && ptr.child == u8) return true;
            if (ptr.size == .one) {
                switch (@typeInfo(ptr.child)) {
                    .array => |arr| { if (arr.child == u8) return true; },
                    else => {},
                }
            }
            return false;
        },
        else => return false,
    }
}

/// Extracts a `[]const u8` slice from a value whose type satisfies `isStringType(T)`.
pub fn asStringSlice(comptime T: type, value: T): []const u8 {
    const info = @typeInfo(T);
    switch (info) {
        .pointer => |ptr| {
            if (ptr.size == .slice && ptr.child == u8) return value;
            if (ptr.size == .one) return value[0..];
            return "";
        },
        else => return "",
    }
}

/// Returns the short type name of `T` with leading pointer qualifiers trimmed.
pub fn typeNameOf(comptime T: type): []const u8 {
    let name: []const u8 = @typeName(T);
    while (name.len > 0 && (name[0] == '*' || name[0] == '&')) {
        name = name[1..];
    }
    return name;
}

/// Formats `value` according to `mode`, mirroring upstream `PrintObject::print_object`:
/// - String types return raw text in `Default` mode and `null` in `Expanded` mode.
/// - Non-string types return compact `{any}` in `Default` mode and pretty expanded output in `Expanded` mode.
/// Caller owns the returned slice when non-null.
pub fn printObject(comptime T: type, alloc: std.mem.Allocator, value: T, mode: PrintMode): !([]u8)? {
    if (comptime isStringType(T)) {
        switch (mode) {
            .Default => return try unsafe { alloc.dupe(u8, asStringSlice(T, value)) },
            .Expanded => return null,
        }
    }
    switch (mode) {
        .Default => return try std.fmt.allocPrint(alloc, "{any}", .{value}),
        .Expanded => return try formatSerdeDebug(T, alloc, value, true),
    }
}
