// Source: crates.io/unty@0.0.5 (https://github.com/bincode-org/unty, MIT OR Apache-2.0) | Upstream LOC: 105 -> CP LOC: 102 (97.1%)
// Compile-time type equality checking and safe generic downcasting (`unty` / `typeEqual`).

const std = @import("std");

/// Result union returned by `unty(Src, Target, value)`:
/// either `.ok` containing the downcast `Target` value, or `.err` returning the original `Src`.
pub fn UntyResult(comptime Src: type, comptime Target: type): type {
    return union(enum) {
        ok: Target,
        err: Src,

        pub fn isOk(): bool {
            return switch (_) {
                .ok => true,
                .err => false,
            };
        }

        pub fn isErr(): bool {
            return !_.isOk();
        }

        pub fn unwrap(): Target {
            return switch (_) {
                .ok => |v| v,
                .err => @panic("called UntyResult.unwrap() on an err value"),
            };
        }

        pub fn unwrapOr(default_val: Target): Target {
            return switch (_) {
                .ok => |v| v,
                .err => default_val,
            };
        }
    };
}

/// Checks whether two types `Src` and `Target` are identical at compile time.
pub fn typeEqual(comptime Src: type, comptime Target: type): bool {
    return Src == Target;
}

/// Returns the canonical type name string of `T`.
pub fn typeName(comptime T: type): []const u8 {
    return @typeName(T);
}

/// Compute a deterministic 64-bit type identifier hash for `T`.
pub fn typeId(comptime T: type): u64 {
    return std.hash.Wyhash.hash(0, @typeName(T));
}

/// Downcast a generic value `x` of type `Src` into `Target`.
/// If `Src == Target`, returns `.{ .ok = x }`; otherwise returns `.{ .err = x }`.
pub fn unty(comptime Src: type, comptime Target: type, x: Src): UntyResult(Src, Target) {
    if (comptime typeEqual(Src, Target)) {
        return .{ .ok = x };
    }
    return .{ .err = x };
}

/// Convenience helper returning `Target?` (`null` if `Src != Target`).
pub fn untyOpt(comptime Target: type, x: anytype): Target? {
    const Src = @TypeOf(x);
    if (comptime typeEqual(Src, Target)) {
        return x;
    }
    return null;
}

/// Check if a runtime value has exact static type `Target`.
pub fn isType(comptime Target: type, x: anytype): bool {
    return comptime typeEqual(@TypeOf(x), Target);
}

/// Downcast a pointer `*const Src` to `(*const Target)?`.
pub fn untyRef(comptime Target: type, ptr: anytype): (*const Target)? {
    const P = @TypeOf(ptr);
    const info = @typeInfo(P);
    if (comptime info != .pointer or info.pointer.size != .one) {
        @compileError("untyRef requires a single-item pointer");
    }
    if (comptime typeEqual(info.pointer.child, Target)) {
        return ptr;
    }
    return null;
}

/// Downcast a mutable pointer `*Src` to `(*Target)?`.
pub fn untyMut(comptime Target: type, ptr: anytype): (*Target)? {
    const P = @TypeOf(ptr);
    const info = @typeInfo(P);
    if (comptime info != .pointer or info.pointer.size != .one or info.pointer.attrs.@"const") {
        @compileError("untyMut requires a mutable single-item pointer");
    }
    if (comptime typeEqual(info.pointer.child, Target)) {
        return ptr;
    }
    return null;
}
