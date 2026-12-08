// Source: crates.io/as-slice@0.2.1 (https://github.com/japaric/as-slice, MIT OR Apache-2.0) | Upstream LOC: 94 -> CP LOC: 103 (109.6%)
// `AsSlice` and `AsMutSlice` compile-time slice view utilities for slices, fixed arrays, and pointers.

const std = @import("std");

/// Resolve the underlying element type of a slice, fixed array, or pointer-to-array/slice.
pub fn Element(comptime T: type): type {
    const info = @typeInfo(T);
    switch (info) {
        .array => |a| return a.child,
        .pointer => |p| {
            switch (p.size) {
                .slice => return p.child,
                .one => {
                    const child_info = @typeInfo(p.child);
                    switch (child_info) {
                        .array => |a| return a.child,
                        .pointer => |inner| {
                            if (inner.size == .slice) return inner.child;
                        },
                        else => {},
                    }
                },
                else => {},
            }
        },
        else => {},
    }
    @compileError("type does not support AsSlice");
}

/// Returns true if `T` can be viewed as an immutable slice.
pub fn isSliceable(comptime T: type): bool {
    const info = @typeInfo(T);
    switch (info) {
        .array => return true,
        .pointer => |p| {
            if (p.size == .slice) return true;
            if (p.size == .one) {
                const c = @typeInfo(p.child);
                if (c == .array) return true;
                if (c == .pointer and c.pointer.size == .slice) return true;
            }
            return false;
        },
        else => return false,
    }
}

/// Returns true if `T` can be viewed as a mutable slice.
pub fn isMutSliceable(comptime T: type): bool {
    const info = @typeInfo(T);
    switch (info) {
        .pointer => |p| {
            if (p.attrs.@"const") return false;
            if (p.size == .slice) return true;
            if (p.size == .one) {
                const c = @typeInfo(p.child);
                if (c == .array) return true;
                if (c == .pointer and c.pointer.size == .slice and !c.pointer.attrs.@"const") return true;
            }
            return false;
        },
        else => return false,
    }
}

/// View a slice, pointer-to-array, or pointer-to-slice as an immutable slice `[]const Element(T)`.
pub fn asSlice(value: anytype): []const Element(@TypeOf(value)) {
    const T = @TypeOf(value);
    const info = @typeInfo(T);
    switch (info) {
        .pointer => |p| {
            if (p.size == .slice) return value;
            if (p.size == .one) {
                const c = @typeInfo(p.child);
                if (c == .array) return value[0..];
                if (c == .pointer and c.pointer.size == .slice) return value.*;
            }
        },
        else => {},
    }
    @compileError("asSlice expects a slice or pointer to array/slice");
}

/// View a mutable slice, pointer-to-array, or pointer-to-slice as `[]Element(T)`.
pub fn asMutSlice(value: anytype): []Element(@TypeOf(value)) {
    const T = @TypeOf(value);
    const info = @typeInfo(T);
    switch (info) {
        .pointer => |p| {
            if (p.attrs.@"const") @compileError("asMutSlice requires a mutable pointer/slice");
            if (p.size == .slice) return value;
            if (p.size == .one) {
                const c = @typeInfo(p.child);
                if (c == .array) return value[0..];
                if (c == .pointer and c.pointer.size == .slice and !c.pointer.attrs.@"const") return value.*;
            }
        },
        else => {},
    }
    @compileError("asMutSlice expects a mutable slice or pointer to array/slice");
}
